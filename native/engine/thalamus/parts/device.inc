// 421Thalamus (libthalamus), part of thalamus/engine.cpp: included there in order, not compiled alone (task NUI1).
static void closeDeviceLocked(bool releaseHog);
static void closeDevice(bool releaseHog) { std::lock_guard<std::mutex> g(E.devLock); closeDeviceLocked(releaseHog); }
static void closeDeviceLocked(bool releaseHog) {
    if (E.isOpen) { E.stream.stop(); E.isOpen = false; }
    if (releaseHog && E.hog && E.dev) { int o; std::string e; setHog(E.dev, false, o, e); E.hog = false; }
}
static void resetCounters() {
    E.stream.callbacks = 0; E.stream.framesTotal = 0; E.stream.overloads = 0; E.stream.clockSkips = 0; E.stream.minFrames = 0xffffffffu; E.stream.maxFrames = 0; E.stream.worstNs = 0; E.stream.sumNs = 0; E.peak = 0;
    E.worstGapUs = 0; E.ring.fillMinResetReq = true;   // task NB-R5
}
// task NB-N1c: the user's reports 6 and 7 found the iFi Gryphon at 16-bit integer on the wire (set so in Audio MIDI
// Setup): macOS turned the float mix into 16 bits before the DAC. With "bits":"deepest" the engine sets the deepest
// integer format the device offers at the rate it runs, mixed by the system or (with "integer":true) not, and keeps it
// after a rate change. Returns the notes for the answer. Called with the device lock held.
static std::string applyDeepest(uint32_t dev) {
    double r = deviceInfo(dev).rate; bool mix = E.deepMixable.load();
    int b = deepestIntegerBits(dev, r, mix);
    if (b <= 0) return "no " + std::string(mix ? "" : "unmixed ") + "integer format at " + jnum(r) + " Hz, the device runs " + deviceInfo(dev).physicalFormat + "; ";
    std::string now, e;
    if (!setIntegerFormat(dev, r, b, mix, now, e)) return std::to_string(b) + "-bit integer not set, the device runs " + now + (e.empty() ? "" : " (" + e + ")") + "; ";
    return "";
}
// task NB 1.03: a device name compared without case, punctuation or spacing ("ZOOM AMS-24" = "Zoom AMS 24")
static std::string nbNormName(const std::string& s) {
    std::string o; bool sp = false;
    for (unsigned char c : s) { if (std::isalnum(c)) { if (sp && !o.empty()) o += ' '; o += (char)std::tolower(c); sp = false; } else sp = true; }
    return o;
}
// an output whose name is the chosen one: the same name without case, punctuation or spacing, also once the system's label
// extras are off ("Default - " in front, "(Built-in)", "(Bluetooth)", "(Virtual)", a USB id at the end). Never a part of a
// name: "Speakers 2" is another device than "Speakers". For a device whose uid changed (another port, a re-pair) or one
// the page knew only by name.
static uint32_t nbDeviceByName(const std::string& name) {
    std::string bare = name;
    if (bare.rfind("Default - ", 0) == 0) bare = bare.substr(10);
    while (!bare.empty() && bare.back() == ' ') bare.pop_back();
    if (!bare.empty() && bare.back() == ')') { size_t o = bare.rfind('('); if (o != std::string::npos && o > 0) bare = bare.substr(0, o); }
    const std::string n = nbNormName(name), nb = nbNormName(bare);
    if (n.empty() && nb.empty()) return 0;
    uint32_t hit = 0;
    for (auto& d : listDevices()) {
        if (d.outChannels < 1) continue;
        const std::string m = nbNormName(d.name); if (m.empty()) continue;
        if (m == n) return d.id;
        if (m == nb && !hit) hit = d.id;
    }
    return hit;
}
// the output a strict open asks for, as the device list is now (0: not there)
static uint32_t nbChosenNow(const Msg& m) {
    if (!m.has("uid") || m.str("uid").empty()) return defaultOutputDevice();
    uint32_t d = deviceByUid(m.str("uid"));
    if (!d && !m.str("name").empty()) d = nbDeviceByName(m.str("name"));
    return d;
}
static thread_local bool nbRetrying = false;   // the waiting thread's own open: keeps the first deadline
// Bluetooth speakers and headphones when no buffer was chosen (Ilja, 24 Dec: a stutter at every press of the volume keys). While the
// Mac sends a new volume to his speaker, its driver keeps every program waiting, measured 13 to 27 ms: longer than the usual 512
// samples (11.6 ms) last, so a turn was missed each time. 1024 (or the most the device takes) adds 12 ms to a delay of 150 ms or more.
static void steadyBuffer(uint32_t dev) {
    const DeviceInfo d = deviceInfo(dev);
    if (d.transport.rfind("Bluetooth", 0) != 0 || !d.bufferMax) return;
    const uint32_t want = std::min<uint32_t>(1024, d.bufferMax);
    if (d.buffer >= want) return;
    uint32_t now = 0; std::string e; setDeviceBuffer(dev, want, now, e);
}
// a chosen size, held within what the card takes (many Mac outputs stop at 4096, Windows' shared mode often has one size)
static std::string chosenBuffer(uint32_t dev, uint32_t want) {
    const DeviceInfo d = deviceInfo(dev);
    const uint32_t take = d.bufferMax && d.bufferMax >= d.bufferMin ? std::min(std::max(want, d.bufferMin), d.bufferMax) : want;
    uint32_t now = 0; std::string e; const bool ok = setDeviceBuffer(dev, take, now, e);
    return ok && take == want ? "" : "buffer not set to " + std::to_string(want) + ", the device takes " + std::to_string(d.bufferMin) + " to " + std::to_string(d.bufferMax) + " and runs " + std::to_string(now) + " frames; ";
}
static std::string openDevice(const Msg& m) {
    auto t0 = std::chrono::steady_clock::now();
    if (!nbRetrying) { std::lock_guard<std::mutex> g(E.pendLock); E.pending = false; E.pendGen++; }   // task NB 1.03: any new open ends a wait
    uint32_t want = 0; std::string bad; double x = 0;
    if (m.has("id") && !m.has("uid") && !numArg(m, "id", 1, 4294967295.0, true, x, bad)) return "\"ok\":false,\"error\":" + jstr(bad);
    if (m.has("buffer") && !numArg(m, "buffer", 1, 65536, true, x, bad)) return "\"ok\":false,\"error\":" + jstr(bad);
    const bool deepest = m.str("bits") == "deepest" || m.flag("deepest", false);   // task NB-N1c
    if (m.has("bits") && !deepest && !numArg(m, "bits", 8, 32, true, x, bad)) return "\"ok\":false,\"error\":" + jstr(bad);
    if (m.has("rate") && !numArg(m, "rate", 0, 10000000, false, x, bad)) return "\"ok\":false,\"error\":" + jstr(bad);
    std::lock_guard<std::mutex> dl(E.devLock);
    if (m.has("uid")) want = deviceByUid(m.str("uid"));
    else if (m.has("id")) want = (uint32_t)m.num("id");
    else want = defaultOutputDevice();
    // task NB N0 (the user, 3 Dec: the Zoom chosen, 421Brain played through the Mac's speakers): with "strict" the engine
    // plays on exactly the output named by uid or nowhere. A chosen output that is missing closes the old one (never a
    // silent fallback to another device) and the answer says why in one sentence; "uid":"" (or none) is the system default.
    const bool strict = m.flag("strict", false);
    if (strict) { std::lock_guard<std::mutex> g(E.chLock); E.chosenUid = m.str("uid"); E.chosenDefault = !m.has("uid") || m.str("uid").empty(); E.chosenName = m.str("name"); }
    if (strict && !want && m.has("uid") && !m.str("uid").empty() && !m.str("name").empty()) want = nbDeviceByName(m.str("name"));   // task NB 1.03: the uid changed
    if (strict && !want) {
        E.strictRefusals++; stopRamp(); closeDeviceLocked(true); E.dev = 0;
        std::string nm = m.str("name").empty() ? m.str("uid") : m.str("name");
        if (nm.rfind("missing:", 0) == 0) nm = nm.substr(8);
        const bool chosen = m.has("uid") && !m.str("uid").empty();
        const std::string why = chosen ? "\u201c" + nm + "\u201d is not connected or is switched off, so 421Thalamus plays nowhere until it is back or another output is chosen" : "this computer has no output device yet, so 421Thalamus plays nowhere until one is there";
        // task NB 1.03: wait for it (USB, Bluetooth and virtual outputs can appear seconds after the app starts)
        if (!nbRetrying) {
            { std::lock_guard<std::mutex> g(E.pendLock); E.pendMsg = m; E.pending = true; E.pendSaidMissing = false; E.pendFrom = std::chrono::steady_clock::now(); E.pendUntil = E.pendFrom + std::chrono::seconds(10); }
            E.pendCv.notify_all();
            say("{\"ev\":\"chosen-output\",\"state\":\"waiting\",\"name\":" + jstr(chosen ? nm : std::string()) + "}");
        }
        else { std::lock_guard<std::mutex> g(E.pendLock); E.pending = true; }
        return "\"ok\":false,\"waiting\":true,\"error\":" + jstr(why) + "," + statusJson();
    }
    if (!want) return "\"ok\":false,\"error\":\"no such device\"";
    std::string notes, err; lowForget();
    if (want != E.dev) stopRamp();
    closeDeviceLocked(want != E.dev || !m.flag("exclusive"));
    E.dev = want; E.devGone = false; E.fallback = m.flag("fallback", true);
    DeviceInfo before = deviceInfo(want);
    if (before.outChannels < 1) return "\"ok\":false,\"error\":\"this device has no outputs\"";
    if (m.flag("exclusive") && !E.hog) { int owner = -1; std::string e; bool ok = setHog(want, true, owner, e); E.hog = ok; if (!ok) notes += "exclusive use not taken (" + (e.empty() ? "held by process " + std::to_string(owner) : e) + "); "; }
    double rate = m.num("rate", 0);
    if (rate > 0 && rate != before.rate) { double now = 0; std::string e; if (!setDeviceRate(want, rate, now, e)) notes += "rate not set, the device runs " + jnum(now) + " Hz" + (e.empty() ? "" : " (" + e + ")") + "; "; }
    E.wantDeepest = deepest; E.deepMixable = !m.flag("integer");
    if (deepest) notes += applyDeepest(want);
    else if (m.has("bits")) {
        double r2 = deviceInfo(want).rate; std::string now, e;
        if (!setPhysicalFormat(want, r2, (int)m.num("bits"), !m.flag("integer"), now, e)) notes += "format not set, the device runs " + now + (e.empty() ? "" : " (" + e + ")") + "; ";
    }
    E.deepBits = deepestIntegerBits(want, deviceInfo(want).rate, E.deepMixable.load());
    E.steady = !m.has("buffer");
    if (E.steady) steadyBuffer(want);
    else notes += chosenBuffer(want, (uint32_t)m.num("buffer"));
    E.rate = deviceInfo(want).rate;
    if (NPR.sec() > 0 && NPR.from.load() == 0) NPR.set(NPR.sec(), E.rate.load());   // task RECB: the sound buffer at the device's rate
    if (E.source.load() == 3) E.rateOk = E.pageRate.load() == E.rate.load();   // another device or rate: the contract is checked again
    if (E.graph && E.graph->sr != E.rate.load() && E.doc.head) notes += "project reloaded at the device's rate: " + loadAgain(true) + "; ";   // task NB
    resetCounters();
    { double v0 = -1; if (getVolume(want, v0)) { std::lock_guard<std::mutex> g(E.ceilLock); if (!E.ceiling.count(want)) E.ceiling[want] = v0; } }
    E.stream.dither16 = m.flag("dither", false);   // task NB-R4 (review C7): off unless asked for
    E.nonFinite = 0; E.clipped = 0;
    bool ok = E.stream.start(want, render, nullptr, err);
    E.isOpen = ok;
    E.watcher.watchDevice(want);
    { std::lock_guard<std::mutex> g(E.watchM); E.volSaid = -2; E.muteSaid = -1; E.bufSaid = deviceBuffer(want); }   // task VKS: a new device says its first real change
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return std::string("\"ok\":") + tf(ok) + ",\"error\":" + jstr(err) + ",\"notes\":" + jstr(notes) + ",\"tookMilliseconds\":" + jnum(ms) + "," + statusJson();
}

// task NB-R4 (review C7), as a worker since NB-R4b: start the stream again so it writes the new layout (never the old
// bytes into a new format). Several changes in a row give one restart once the device lock is free.
static void formatWorker() {
    std::unique_lock<std::mutex> lk(E.fmtM);
    for (;;) {
        E.fmtCv.wait(lk, [] { return !E.fmtRun || E.fmtReq || E.deepReq; });
        if (!E.fmtRun) break;
        const bool deep = E.deepReq; E.deepReq = false;
        E.fmtReq = false; lk.unlock();
        if (deep) {   // task NB-N1c: the rate changed from outside; the deepest integer format at the new rate
            std::lock_guard<std::mutex> g(E.devLock);
            if (E.dev && E.wantDeepest.load()) {
                std::string n = applyDeepest(E.dev);
                E.deepBits = deepestIntegerBits(E.dev, deviceInfo(E.dev).rate, E.deepMixable.load());
                say("{\"ev\":\"deepest\",\"onTheWire\":" + jstr(deviceInfo(E.dev).physicalFormat) + ",\"notes\":" + jstr(n) + "}");
            }
        }
        {
            std::lock_guard<std::mutex> g(E.devLock);
            if (E.isOpen) {
                std::string now = virtualFormatText(E.dev);
                if (now == E.stream.formatText) E.watchSame++;   // task VKS: the same format again: the stream keeps running, nothing to say
                else {
                    bool d16 = E.stream.dither16; E.stream.stop(); E.stream.dither16 = d16;
                    std::string err; bool ok = E.stream.start(E.dev, render, nullptr, err); E.isOpen = ok; E.formatRestarts++;
                    say("{\"ev\":\"format\",\"handedToUs\":" + jstr(E.stream.formatText) + ",\"restarted\":" + tf(ok) + ",\"error\":" + jstr(err) + "}");
                }
            }
        }
        lk.lock();
    }
}

// task NB 1.03: the waiting thread. Every 250 ms for 10 s, and on every device-list change after that, it looks for the
// chosen output; when it is there it opens it with the page's own message (rate, buffer, bits, exclusive) and says so.
static void nbPendWorker() {
    std::unique_lock<std::mutex> lk(E.pendLock);
    while (E.pendRun) {
        E.pendCv.wait_for(lk, std::chrono::milliseconds(250));
        if (!E.pendRun) break;
        if (!E.pending) { E.pendWake = false; continue; }
        const auto now = std::chrono::steady_clock::now();
        const bool woke = E.pendWake; E.pendWake = false;
        if (now >= E.pendUntil && !woke) {
            if (!E.pendSaidMissing) {
                E.pendSaidMissing = true; Msg m = E.pendMsg; lk.unlock();
                std::string nm = m.str("name").empty() ? m.str("uid") : m.str("name"); if (nm.rfind("missing:", 0) == 0) nm = nm.substr(8);
                const bool chosen = m.has("uid") && !m.str("uid").empty();
                say("{\"ev\":\"chosen-output\",\"state\":\"missing\",\"name\":" + jstr(chosen ? nm : std::string()) + ",\"error\":" + jstr(chosen ? "\u201c" + nm + "\u201d is not connected or is switched off, so 421Thalamus plays nowhere until it is back or another output is chosen" : "this computer has no output device yet, so 421Thalamus plays nowhere until one is there") + "}");
                lk.lock();
            }
            continue;
        }
        Msg m = E.pendMsg; const uint64_t gen = E.pendGen; const auto from = E.pendFrom;
        lk.unlock();
        bool there = nbChosenNow(m) != 0;
        std::string r;
        if (there) {
            bool still; { std::lock_guard<std::mutex> g(E.pendLock); still = E.pending && E.pendGen == gen; }
            if (still) { nbRetrying = true; r = openDevice(m); nbRetrying = false; }
        }
        lk.lock();
        if (!r.empty() && E.pendGen == gen && r.rfind("\"ok\":true", 0) == 0) {
            E.pending = false; E.pendOpened++;
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
            lk.unlock();
            say("{\"ev\":\"chosen-output\",\"state\":\"open\",\"waitedMilliseconds\":" + jnum(std::round(ms)) + "," + r + "}");
            lk.lock();
        }
    }
}

static void watched(const std::string& w) {
    if (w == "devices" || w == "alive" || w == "default-output") {   // task NB 1.03: the waiting open looks again (not on this thread)
        { std::lock_guard<std::mutex> g(E.pendLock); if (E.pending) E.pendWake = true; } E.pendCv.notify_all();
    }
    if (w == "volume" || w == "mute") {
        if (E.ramping.load()) return;   // task NB-R4: the ramp's own steps; one event comes when it ends
        double v = -1; getVolume(E.dev, v); bool mu = false; getMute(E.dev, mu);
        {   // task VKS: one volume step arrives once per channel element; only a new level or mute is said
            std::lock_guard<std::mutex> g(E.watchM);
            if (v == E.volSaid && (int)mu == E.muteSaid) { E.watchSame++; return; }
            E.volSaid = v; E.muteSaid = (int)mu;
        }
        raiseCeiling(E.dev, v);         // a level set outside the engine (the user in Audio MIDI Setup, the DAC's knob reported back)
        say("{\"ev\":\"volume\",\"value\":" + jnum(v) + ",\"mute\":" + tf(mu) + "}");
    }
    else if (w == "format") {
        // task NB-R4 (review C7): another program, Audio MIDI Setup or a re-plug changed the format: start the stream
        // again so it writes the new layout (never the old bytes into a new format). Not on the listener's thread.
        E.fmtAsked++;
        { std::lock_guard<std::mutex> g(E.fmtM); E.fmtReq = true; } E.fmtCv.notify_one();   // task NB-R4b: never waits here
    }
    else if (w == "rate") {
        // task NB-R2: the device changed rate (the user, Audio MIDI Setup, another program). While the page sends at the
        // old rate the device plays silence; the page is told to make its context again at the new rate and send
        // "source" again. If the device comes back to the page's rate, sound resumes by itself.
        const double r = deviceRate(E.dev);
        if (r > 0 && r == E.rate.load()) { E.watchSame++; return; }   // task VKS: a repeat at the same rate changes nothing
        E.rate = r;
        if (E.steady.load()) steadyBuffer(E.dev);   // a headset back from its call mode had a smaller buffer there
        if (E.wantDeepest.load()) { { std::lock_guard<std::mutex> g(E.fmtM); E.deepReq = true; } E.fmtCv.notify_one(); }   // task NB-N1c, not on this thread
        else E.deepBits = deepestIntegerBits(E.dev, r, E.deepMixable.load());
        bool sock = E.source.load() == 3; double pr = E.pageRate.load(); bool ok = !sock || pr == r; bool was = E.rateOk.exchange(ok);
        say("{\"ev\":\"rate\",\"value\":" + jnum(r) + (sock ? ",\"pageRate\":" + jnum(pr) + ",\"soundPaused\":" + tf(!ok) + ",\"resumed\":" + tf(ok && !was) : std::string()) + "}");
    }
    else if (w == "buffer") {   // task VKS: said only when the size really changed
        const uint32_t b = deviceBuffer(E.dev);
        { std::lock_guard<std::mutex> g(E.watchM); if (b == E.bufSaid) { E.watchSame++; return; } E.bufSaid = b; }
        say("{\"ev\":\"buffer\",\"value\":" + std::to_string(b) + "}");
    }
    else if (w == "exclusive") { say("{\"ev\":\"exclusive\",\"owner\":" + std::to_string(deviceOwner(E.dev)) + "}"); }
    else if (w == "default-output") { say("{\"ev\":\"default-output\",\"id\":" + std::to_string(defaultOutputDevice()) + ",\"name\":" + jstr(deviceInfo(defaultOutputDevice()).name) + "}"); }
    else if (w == "devices" || w == "alive") {
        const bool here = deviceThere(E.dev);
        E.devGone = !here && E.dev != 0;
        say(std::string("{\"ev\":\"devices\",\"ourDeviceStillThere\":") + tf(here || !E.dev) + "}");
    }
}
// The computer's notices come on Core Audio's own thread, several for each volume step (Ilja, 23 Dec: the sound still stuttered
// when the Mac's volume changed). Nothing is asked of the devices there: the notice is only written down, and this thread
// looks once for equal ones that wait.
static void watchWorker() {
    std::unique_lock<std::mutex> lk(E.noteM);
    for (;;) {
        E.noteCv.wait(lk, [] { return !E.noteRun || !E.notes.empty(); });
        if (!E.noteRun) return;
        const std::string w = E.notes.front(); E.notes.erase(E.notes.begin());
        lk.unlock(); watched(w); lk.lock();
    }
}
static void onWatch(void*, const char* what, uint32_t) {
    { std::lock_guard<std::mutex> g(E.noteM); if (std::find(E.notes.begin(), E.notes.end(), what) != E.notes.end()) { E.watchSame++; return; } E.notes.push_back(what); }
    E.noteCv.notify_one();
}

