
// ---- task NUI1: the library's API (thalamus.h) ------------------------------------------------------------------------
namespace thal {
void setSink(std::function<void(const std::string&)> line, std::function<void()> flush) {
    std::lock_guard<std::mutex> g(out::m);
    out::wr = line ? std::move(line) : std::function<void(const std::string&)>(out::stdWrite);
    out::fl = flush ? std::move(flush) : std::function<void()>(out::stdFlush);
}
void say(const std::string& line) { ::say(line); }
bool scannerChild(int argc, char** argv, int& code) {
#ifdef AL_WITH_VST3
    return vst3ScannerChild(argc, argv, code);
#else
    (void)argc; (void)argv; (void)code; return false;
#endif
}
void init(const char* argv0) {
#ifdef AL_WITH_VST3
    vst3Install();
    vst3SetEventOut([](const std::string& l) { ::say(l); });   // task VRC
#ifdef _WIN32
    (void)argv0; E.selfExe = alwin::selfPath();   // task NB N3 W4: the scanner child is this program on Windows too
#else
    { char b[PATH_MAX]; E.selfExe = realpath(argv0, b) ? b : argv0; }
#endif
    plugUiKeySink([](const PlugKey& k) { ::say(plugKeyLine(k)); });   // task NB N1 part 1: keys from a plug-in window to the page
    plugUiSizeSink([](const std::string& k, int w, int h) {   // task NB N1 part 2: a plug-in in the app resized itself
        ::say("{\"ev\":\"editor\",\"key\":" + jstr(k) + ",\"open\":true,\"inApp\":true,\"width\":" + std::to_string(w) + ",\"height\":" + std::to_string(h) + "}");
    });
#else
    (void)argv0;
#endif
}
int hostMain(const std::function<int()>& body) {
#ifdef AL_WITH_VST3
    return plugUiMain(body);   // task NB, 0.9: on the Mac the main thread runs the plug-ins' windows
#else
    return body();
#endif
}
void start() { startEngine(); }
bool command(const std::string& line) { return commandLine(line); }
bool pingLine(const std::string& line) {
    if (line.find("\"ping\"") == std::string::npos) return false;
    Msg m; std::string rq;
    if (!parseMsg(line, m) || m.str("cmd") != "ping") return false;
    double v = 0; std::string e; if (m.has("req") && numArg(m, "req", -9007199254740991.0, 9007199254740991.0, false, v, e)) rq = ",\"req\":" + jnum(v);
    ::say(pingJson(rq)); return true;
}
void shutdown() { shutdownEngine(); }
int selftest() { return ::selftest(); }
std::string devicesLine() {
#ifdef __APPLE__
    const char* backend = "coreaudio";
#elif defined(AL_WASAPI)
    const char* backend = "wasapi";
#else
    const char* backend = "null";
#endif
    return std::string("{\"backend\":\"") + backend + "\",\"defaultOutput\":" + std::to_string(defaultOutputDevice()) + ",\"devices\":" + devicesJson(listDevices()) + "}";
}

// The typed calls hold the command lock, as a command line does (the latency watcher reloads between commands).
std::string loadProject(const std::string& scenePath) {
    std::lock_guard<std::mutex> l(E.cmdM);
    if (E.bouncing.load()) return "\"ok\":false,\"exporting\":true,\"error\":\"exporting\"";   // task NB, export
    return ::loadProject(scenePath);
}
std::string openOutput(const std::string& uid, double rate, int buffer) {
    std::lock_guard<std::mutex> l(E.cmdM);
    Msg m;
    if (!uid.empty()) m.v["uid"] = uid;
    if (rate > 0) m.v["rate"] = jnum(rate);
    if (buffer > 0) m.v["buffer"] = std::to_string(buffer);
    return openDevice(m);
}
void closeOutput() {
    std::lock_guard<std::mutex> l(E.cmdM);
    { std::lock_guard<std::mutex> g(E.pendLock); E.pending = false; E.pendGen++; }   // task NB 1.03: ends a wait
    closeDevice(true);
}
std::string play(double beat, double inMs) {
    if (!(beat >= 0 && beat <= 1e7) || !(inMs >= 0 && inMs <= 30000)) return "\"ok\":false,\"error\":\"beat is 0 to 1e7, inMs 0 to 30000\"";
    std::lock_guard<std::mutex> l(E.cmdM);
    return playAt(beat, inMs);
}
void stop(bool hush) { std::lock_guard<std::mutex> l(E.cmdM); stopNow(hush); }
bool loop(bool on, double aBeat, double bBeat) {
    if (on && !(aBeat >= 0 && bBeat <= 1e7 && bBeat > aBeat)) return false;
    std::lock_guard<std::mutex> l(E.cmdM);
    loopSet(on, aBeat, bBeat); return true;
}
std::string status() {
    std::lock_guard<std::mutex> l(E.cmdM);
    return statusFull();
}
int setParam(uint64_t gen, int handle, double base, double raw, bool hasRaw) {
    std::lock_guard<std::mutex> l(E.cmdM);   // as 'pv' (E.graph is swapped under it); the audio thread reads the table lock-free
    ParamTable* T = E.pvTab.load(std::memory_order_acquire);
    E.pvIn++;
    if (!T || T->graph != E.graph || T->gen != gen) { E.pvStale++; return -1; }
    if (!std::isfinite(base) || (hasRaw && !std::isfinite(raw)) || handle < 0 || handle > 65535) { E.pvBad++; return -2; }
    if (!hasRaw && T->ok(handle) && T->e[handle].map.size() < 2 && T->e[handle].kind != PK_CTL) { E.pvBad++; return -2; }   // as pvPost
    if (!T->post(handle, (float)std::max(0.0, std::min(1.0, base)), raw, hasRaw)) { E.pvUnknown++; return 0; }
    E.pvVals++; return 1;
}
Position position() {
    Position p;
    p.playing = E.playing.load(std::memory_order_relaxed);
    p.frame = E.playFrame.load(std::memory_order_relaxed);
    p.heardFrame = E.outPub.load(std::memory_order_relaxed);
    p.rate = E.rate.load(std::memory_order_relaxed);
    p.framesPerBeat = E.outFpb.load(std::memory_order_relaxed);
    return p;
}
}  // namespace thal
