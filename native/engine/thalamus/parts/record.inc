// 421Thalamus (libthalamus), part of thalamus/engine.cpp: included there in order, not compiled alone (task NUI1).
// ---- task NB, recording (alengine 0.12) ----------------------------------------------------------------
static int64_t steadyNs() { return (int64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static void recPushEv(int kind, uint64_t at, double beat, uint64_t early = ~0ull) {   // the input's thread (or the command thread once the input has stopped)
    const uint64_t w = E.evW.load(std::memory_order_relaxed);
    if (w - E.evR.load(std::memory_order_acquire) >= 64) return;
    E.recEv[w % 64].kind = kind; E.recEv[w % 64].at = at; E.recEv[w % 64].beat = beat; E.recEv[w % 64].early = early;
    E.evW.store(w + 1, std::memory_order_release);
}
// the input's thread: a meter, and while armed and playing every frame into the ring
// task CXR (alengine 1.57): the monitoring input at the output's rate when the two differ. Input's thread only; no allocation.
struct CxrRs {
    static constexpr int TAPS = 16, HALF = 8, PH = 256, CAP = 16384 + 64;
    double ratio = 0, pos = HALF - 1; int n = 0; float tab[(PH + 1) * TAPS] = {}; float buf[Eng::MONS][CAP] = {};
    void make(double r) {   // r = input rate / output rate
        ratio = r; pos = HALF - 1; n = 0; for (auto& b : buf) std::fill(b, b + CAP, 0.f);
        const double fc = std::min(1.0, 1.0 / r) * 0.94;   // of the input's Nyquist
        for (int p = 0; p <= PH; p++) {
            const double f = (double)p / PH; double sum = 0; float* t = tab + (size_t)p * TAPS;
            for (int k = 0; k < TAPS; k++) {
                const double x = (k - (HALF - 1)) - f, w = std::fabs(x) >= HALF ? 0.0 : 0.42 + 0.5 * std::cos(3.141592653589793 * x / HALF) + 0.08 * std::cos(2 * 3.141592653589793 * x / HALF);
                const double sx = x == 0 ? 1.0 : std::sin(3.141592653589793 * fc * x) / (3.141592653589793 * fc * x);
                t[k] = (float)(fc * sx * w); sum += t[k];
            }
            if (sum != 0) for (int k = 0; k < TAPS; k++) t[k] = (float)(t[k] / sum);   // unity gain at DC
        }
    }
} gCxr;
std::atomic<uint64_t> gCxrFrames{0}; std::atomic<bool> gCxrReset{true};
// returns false when the ring has no room (the frames are dropped, as without conversion)
static bool cxrPush(const float* const* in, int C, int frames, double ratio) {
    CxrRs& R = gCxr; const int M = Eng::MONS;
    if (gCxrReset.exchange(false, std::memory_order_acq_rel) || std::fabs(R.ratio - ratio) > 1e-9) R.make(ratio);
    if (R.n + frames > CxrRs::CAP) { R.n = 0; R.pos = CxrRs::HALF - 1; }   // cannot happen with the HAL's buffers; start over
    for (int c = 0; c < M; c++) { float* b = R.buf[c] + R.n; if (c < C) std::memcpy(b, in[c], sizeof(float) * (size_t)frames); else std::fill(b, b + frames, 0.f); }
    R.n += frames;
    const uint64_t w0 = E.monW.load(std::memory_order_relaxed), r = E.monR.load(std::memory_order_acquire);
    const int est = (int)std::ceil(frames / ratio) + 2;
    bool room = w0 - r + (uint64_t)est <= Eng::MONCAP; uint64_t w = w0;
    while ((int)R.pos + CxrRs::HALF < R.n) {
        const int i0 = (int)R.pos; const double fr = (R.pos - i0) * CxrRs::PH; const int p = (int)fr; const float a = (float)(fr - p);
        const float* t0 = R.tab + (size_t)p * CxrRs::TAPS; const float* t1 = t0 + CxrRs::TAPS;
        if (room) {
            float* d = E.monRing.data() + (w % Eng::MONCAP) * M;
            for (int c = 0; c < M; c++) {
                if (c >= C) { d[c] = 0.f; continue; }
                const float* x = R.buf[c] + i0 - (CxrRs::HALF - 1); float s = 0.f;
                for (int k = 0; k < CxrRs::TAPS; k++) s += x[k] * (t0[k] + a * (t1[k] - t0[k]));
                d[c] = s;
            }
            w++;
        }
        R.pos += R.ratio;
    }
    const int keep0 = (int)R.pos - (CxrRs::HALF - 1);   // the oldest frame still needed
    if (keep0 > 0) { for (int c = 0; c < M; c++) std::memmove(R.buf[c], R.buf[c] + keep0, sizeof(float) * (size_t)(R.n - keep0)); R.n -= keep0; R.pos -= keep0; }
    if (room) { E.monW.store(w, std::memory_order_release); gCxrFrames.fetch_add(w - w0, std::memory_order_relaxed); }
    return room;
}
// task RECB: the sound buffer (retro) can listen to the input: which device it wants, and whether that one is open now
static std::string gInUid, gRetroUid; static std::atomic<bool> gRetroIn{false}; static std::atomic<int> gRetroC0{0}, gRetroC1{1};
static bool gRecOpened = false;   // record opened the input itself: its end closes it
static al::EarlyRing gEar; static bool gEarWant = false; static std::string gEarUid;   // sound from before Record (early.inc): the app wants it, from this device
static bool retroInput() { return NPR.from.load() == 1 && NPR.sec() > 0; }
// task NTE: Sing to notes hears the input ({"cmd":"hear"}): the input's thread writes a mono ring with the song's beat at each
// buffer's first sample (NAN while it stands still, placed as a take's beat below), hearTake() reads it. No lock, no allocation.
struct HearRing {
    static constexpr uint64_t N = 1 << 17, B = 1024;
    std::atomic<bool> on{false}; std::vector<float> x; struct Blk { int n = 0; double beat = 0; } blk[B];
    std::atomic<uint64_t> w{0}, r{0}, bw{0}, br{0};
    void push(const float* const* in, int ch, int n, double beat) {
        const uint64_t W = w.load(std::memory_order_relaxed), K = bw.load(std::memory_order_relaxed);
        if (ch < 1 || W - r.load(std::memory_order_acquire) + (uint64_t)n > N || K - br.load(std::memory_order_acquire) >= B) return;   // nobody reads: dropped
        const float* a = in[0]; const float* b = ch > 1 ? in[1] : in[0];
        for (int i = 0; i < n; i++) x[(W + (uint64_t)i) % N] = 0.5f * (a[i] + b[i]);
        blk[K % B] = {n, beat};
        w.store(W + (uint64_t)n, std::memory_order_release); bw.store(K + 1, std::memory_order_release);
    }
} gHear;
static void onInput(void*, const float* const* in, int ch, int frames) {
    const int64_t nowNs = steadyNs();
    if (E.inHoldNs.load(std::memory_order_relaxed) > nowNs) return;   // alengine 0.16: a test holds the input back (a stall)
    const int64_t lastNs = E.inLastNs.exchange(nowNs);
    NPX.in(in, ch, frames, nowNs);   // the delay measurement listens
    float pk = E.inPeak.load(std::memory_order_relaxed);
    for (int c = 0; c < ch && c < 8; c++) for (int i = 0; i < frames; i++) { const float a = std::fabs(in[c][i]); if (a > pk) pk = a; }
    E.inPeak.store(pk, std::memory_order_relaxed);
    if (E.monWant.load(std::memory_order_relaxed)) {   // alengine 0.17: input monitoring
        const int C = std::min(ch, E.monCh.load(std::memory_order_relaxed)), M = Eng::MONS; const uint64_t w = E.monW.load(std::memory_order_relaxed), r = E.monR.load(std::memory_order_acquire);
        const double ir = E.input.rate, orr = E.rate.load(std::memory_order_relaxed);
        if (ir > 0 && orr > 0 && std::fabs(ir - orr) > 0.5) { if (!cxrPush(in, C, frames, ir / orr)) E.monDrop += (uint64_t)frames; }   // task CXR: another rate
        else if (w - r + (uint64_t)frames > Eng::MONCAP) E.monDrop += (uint64_t)frames;
        else {
            for (int i = 0; i < frames; i++) { float* d = E.monRing.data() + ((w + (uint64_t)i) % Eng::MONCAP) * M; for (int c = 0; c < M; c++) d[c] = c < C ? in[c][i] : 0.f; }
            E.monW.store(w + (uint64_t)frames, std::memory_order_release);
        }
    }
    if (ch > 0 && gRetroIn.load(std::memory_order_relaxed)) {   // task RECB: Capture's sound buffer on the input
        const int c0 = std::min(gRetroC0.load(std::memory_order_relaxed), ch - 1), c1 = gRetroC1.load(std::memory_order_relaxed);
        const long long pb = E.outPub.load(); double bt = NAN;
        if (E.playing.load() && E.source.load() == 4 && pb >= 0 && E.outFpb.load() > 0) {   // as a take's beat below, at this buffer's end
            const double k = E.input.rate > 0 ? E.rate.load() / E.input.rate : 1.0;
            bt = ((double)pb + (double)(steadyNs() - E.outPubNs.load()) * 1e-9 * E.rate.load() - E.outLat.load() - (double)E.input.latencyFrames * k + frames * k - gRecOffMs.load() * 1e-3 * E.rate.load() - E.graphLead.load()) / E.outFpb.load();
        }
        NPR.feed(1, in[c0], in[c1 < ch ? c1 : c0], frames, bt);
    }
    const long long pub = E.outPub.load();
    uint64_t early = ~0ull;
    if (gEar.on.load(std::memory_order_relaxed)) {   // sound from before Record
        double bt = NAN;
        if (E.playing.load() && E.source.load() == 4 && pub >= 0 && E.seekReq.load() < 0 && E.outFpb.load() > 0) {   // as a take's beat below, at this buffer's end
            const double k = E.input.rate > 0 ? E.rate.load() / E.input.rate : 1.0;
            bt = ((double)pub + (double)(nowNs - E.outPubNs.load()) * 1e-9 * E.rate.load() - E.outLat.load() - (double)E.input.latencyFrames * k + frames * k - gRecOffMs.load() * 1e-3 * E.rate.load() - E.graphLead.load()) / E.outFpb.load();
        }
        gEar.push(in, ch, frames, bt, nowNs); early = gEar.w.load(std::memory_order_relaxed) - (uint64_t)frames;
    }
    if (gHear.on.load(std::memory_order_acquire)) {
        double bt = NAN;
        if (E.playing.load() && E.source.load() == 4 && pub >= 0 && E.seekReq.load() < 0 && E.outFpb.load() > 0) {
            const double k = E.input.rate > 0 ? E.rate.load() / E.input.rate : 1.0;
            bt = ((double)pub + (double)(nowNs - E.outPubNs.load()) * 1e-9 * E.rate.load() - E.outLat.load() - (double)E.input.latencyFrames * k - E.graphLead.load()) / E.outFpb.load();
        }
        gHear.push(in, ch, frames, bt);
    }
    // alengine 0.15: a take starts only once the device has taken the play's seek (seekReq consumed, outPub fresh); a
    // stale outPub from an earlier play (stopped by an export or a reload, not by the callback) placed takes 30 beats late
    const bool want = E.recArmed.load() && E.playing.load() && E.source.load() == 4 && pub >= 0 && E.seekReq.load() < 0 && !exporting() && E.inCap > 0;
    if (!want) { if (E.recOn.load()) { recPushEv(2, E.inW.load(std::memory_order_relaxed), 0); E.recOn = false; } return; }
    if (!E.recOn.load()) {
        // the graph frame the device takes now, less the way out (output latency) and the way in (input latency, this
        // buffer included): the frame that was heard when this buffer's first sample came in; less the lead: the beat
        const double nowFrame = (double)pub + (double)(steadyNs() - E.outPubNs.load()) * 1e-9 * E.rate.load();
        const double f0 = nowFrame - E.outLat.load() - (double)E.input.latencyFrames * (E.input.rate > 0 ? E.rate.load() / E.input.rate : 1.0) - gRecOffMs.load() * 1e-3 * E.rate.load() - E.graphLead.load();
        recPushEv(1, E.inW.load(std::memory_order_relaxed), f0 / E.outFpb.load(), early);
        E.recOn = true;
    }
    uint64_t w = E.inW.load(std::memory_order_relaxed); const uint64_t r = E.inR.load(std::memory_order_acquire);
    if (w - r + (uint64_t)frames > E.inCap) { if (E.inOverruns.load(std::memory_order_relaxed) == E.recOver0.load(std::memory_order_relaxed)) E.recDisk++; E.inOverruns += (uint64_t)frames; return; }   // the writer fell 4 s behind
    E.recOver0.store(E.inOverruns.load(std::memory_order_relaxed), std::memory_order_relaxed);
    {   // alengine 0.16: the input stopped calling for a while (more than 4 buffers): silence for the gap, so what follows stays in place
        const double gap = lastNs > 0 ? (double)(nowNs - lastNs) * 1e-9 * E.input.rate - frames : 0;
        if (gap > 4.0 * frames && E.recOn.load(std::memory_order_relaxed)) {
            const uint64_t g = (uint64_t)std::min(gap, (double)(E.inCap / 2)); const int C0 = E.inCh;
            if (w - r + g + (uint64_t)frames <= E.inCap) { for (uint64_t i = 0; i < g; i++) { float* d = E.inRing.data() + ((w + i) % E.inCap) * (size_t)C0; for (int c = 0; c < C0; c++) d[c] = 0.f; } w += g; E.inGapFill += (int64_t)g; }
        }
    }
    const int C = E.inCh;
    for (int i = 0; i < frames; i++) { float* d = E.inRing.data() + ((w + (uint64_t)i) % E.inCap) * (size_t)C; for (int c = 0; c < C; c++) d[c] = c < ch ? in[c][i] : 0.f; }
    E.inW.store(w + (uint64_t)frames, std::memory_order_release);
}
// a 32-bit float stereo WAV written as it comes; the sizes are filled in when it closes
struct RecFile { FILE* f = nullptr; std::string path, id, name; int c0 = 0, c1 = 0, n = 0; uint64_t frames = 0, pre = 0; double beat = 0; float bpk = 0; int bn = 0; uint64_t b0 = 0, bDone = 0; std::string pk; bool bad = false; };
// alengine 0.16 (R1): the sidecar that lets the shell put back a take after a crash
static void recSide(const RecFile& f, uint32_t sr, bool open) {
    FILE* j = fopen((f.path.substr(0, f.path.size() - 4) + ".json").c_str(), "wb"); if (!j) return;
    std::string proj; { std::lock_guard<std::mutex> g(E.recM); proj = E.recProject; }
    const std::string t = "{\"id\":" + jstr(f.id) + ",\"name\":" + jstr(f.name) + ",\"project\":" + jstr(proj) + ",\"wav\":" + jstr(f.path) + ",\"beat\":" + jnum(f.beat) + ",\"rate\":" + std::to_string(sr) + ",\"take\":" + std::to_string(f.n) + ",\"open\":" + (open ? "true" : "false") + ",\"frames\":" + std::to_string(f.frames) + ",\"pre\":" + std::to_string(f.pre) + ",\"time\":" + std::to_string((long long)time(nullptr)) + "}\n";
    fwrite(t.data(), 1, t.size(), j); fclose(j);
}
static void recHeader(FILE* f, uint32_t sr, uint64_t frames) {
    const uint32_t dl = (uint32_t)std::min<uint64_t>(frames * 8, 0xffffffffull - 36), riff = 36 + dl, fmtLen = 16, byteRate = sr * 8; const uint16_t fmt = 3, ch = 2, align = 8, bits = 32;
    fseek(f, 0, SEEK_SET);
    fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&fmtLen, 4, 1, f); fwrite(&fmt, 2, 1, f); fwrite(&ch, 2, 1, f);
    fwrite(&sr, 4, 1, f); fwrite(&byteRate, 4, 1, f); fwrite(&align, 2, 1, f); fwrite(&bits, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&dl, 4, 1, f);
    fseek(f, 0, SEEK_END);
}
// a take's writer: the sound from before the take goes into the file first; f.pre says how much. A silent beginning stays out.
static void recEarlyWrite(RecFile& f, uint64_t end) {
    std::lock_guard<std::mutex> l(gEar.m);
    std::vector<float> st; const size_t n = gEar.before(end, f.c0, f.c1, st); size_t a = 0;
    while (a < n && std::fabs(st[2 * a]) < 1e-4f && std::fabs(st[2 * a + 1]) < 1e-4f) a++;
    if ((double)(n - a) < 0.02 * gEar.rate) return;
    if (fwrite(st.data() + 2 * a, sizeof(float), 2 * (n - a), f.f) != 2 * (n - a) && !f.bad) { f.bad = true; E.recDisk++; }
    f.pre = f.frames = n - a;
}
// {"cmd":"record","now":true} (alengine 1.80): what is recorded so far is on the disk, as valid files, and the answer lists it as the
// end of the recording would. The writer does it between two pieces, so the files are never read half written.
static std::atomic<int> gRecAsk{0}, gRecTold{0}; static std::string gRecNow;   // gRecNow: under E.recM
static void recWriter() {
    std::vector<RecFile> open; std::vector<float> st; bool firstTake = true; uint64_t dropBase = E.stream.overloads.load();
    const uint32_t sr = (uint32_t)std::llround(E.input.rate > 0 ? E.input.rate : E.rate.load());
    auto lastSay = std::chrono::steady_clock::now(), lastHdr = lastSay; uint64_t stallFlag = 0;
    static const char* HX = "0123456789abcdef";
    auto sayRec = [&](bool force) {   // alengine 0.16: new peak blocks and the counters, about 25 times a second
        const auto now = std::chrono::steady_clock::now();
        if (!force && std::chrono::duration<double>(now - lastSay).count() < 0.04) return;
        lastSay = now;
        std::string t; bool any = false;
        for (auto& f : open) { if (f.pk.empty() && !force) continue; t += std::string(any ? "," : "") + "{\"id\":" + jstr(f.id) + ",\"n\":" + std::to_string(f.n) + ",\"beat\":" + jnum(f.beat) + ",\"rate\":" + std::to_string(sr) + ",\"b0\":" + std::to_string(f.b0) + ",\"pk\":\"" + f.pk + "\"}"; any = true; f.b0 = f.bDone; f.pk.clear(); }
        if (!any && !force) return;
        say("{\"ev\":\"rec\",\"takes\":[" + t + "],\"drop\":" + std::to_string(E.recDrop.load()) + ",\"disk\":" + std::to_string(E.recDisk.load()) + ",\"stall\":" + std::to_string(E.recStall.load()) + ",\"input\":" + std::to_string(E.recInLost.load()) + ",\"frames\":" + std::to_string(E.recFrames.load()) + "}");
    };
    auto closeAll = [&] {
        sayRec(true);
        for (auto& f : open) {
            if (!f.f) continue;
            recHeader(f.f, sr, f.frames); if (fflush(f.f) != 0 || ferror(f.f)) E.recDisk++; fclose(f.f); recSide(f, sr, false);
            std::lock_guard<std::mutex> g(E.recM);
            E.takesJson += std::string(E.takesJson.empty() ? "" : ",") + "{\"id\":" + jstr(f.id) + ",\"path\":" + jstr(f.path) + ",\"beat\":" + jnum(f.beat) + ",\"frames\":" + std::to_string(f.frames) + ",\"pre\":" + std::to_string(f.pre) + ",\"rate\":" + std::to_string(sr) + "}";
            E.takesDone++;
        }
        open.clear();
    };
    for (;;) {
        const bool running = E.recRun.load();
        const uint64_t w = E.inW.load(std::memory_order_acquire);
        uint64_t r = E.inR.load(std::memory_order_relaxed);
        for (;;) {
            const bool hasEv = E.evR.load(std::memory_order_relaxed) < E.evW.load(std::memory_order_acquire);
            Eng::RecEv ev; if (hasEv) ev = E.recEv[E.evR.load(std::memory_order_relaxed) % 64];
            const uint64_t upto = hasEv && ev.at < w ? std::max(ev.at, r) : w;
            if (upto > r && !open.empty()) {
                const size_t n = (size_t)(upto - r); st.resize(n * 2);
                for (auto& f : open) {
                    for (size_t i = 0; i < n; i++) { const float* d = E.inRing.data() + ((r + i) % E.inCap) * (size_t)E.inCh; st[2 * i] = d[f.c0]; st[2 * i + 1] = d[f.c1]; }
                    if (f.f && fwrite(st.data(), sizeof(float), n * 2, f.f) != n * 2 && !f.bad) { f.bad = true; E.recDisk++; }
                    for (size_t i = 0; i < n; i++) {   // peak blocks of 256 frames
                        const float a = std::max(std::fabs(st[2 * i]), std::fabs(st[2 * i + 1])); if (a > f.bpk) f.bpk = a;
                        if (++f.bn == 256) { const int q = (int)std::lround(std::min(1.f, f.bpk) * 255.f); f.pk += HX[q >> 4]; f.pk += HX[q & 15]; f.bpk = 0; f.bn = 0; f.bDone++; }
                    }
                    f.frames += n;
                }
                E.recFrames += n;
            }
            r = upto; E.inR.store(r, std::memory_order_release);
            if (!hasEv || ev.at > r) break;
            if (ev.kind == 1) {
                closeAll();
                std::vector<Eng::RecTrack> tr; std::string dir; int n; bool early;
                { std::lock_guard<std::mutex> g(E.recM); early = firstTake && ev.early != ~0ull; firstTake = false; tr = E.recTracks; dir = E.recDir; n = ++E.takeN; }
                dropBase = E.stream.overloads.load();   // dropouts count from the take's start (the counters run from record on)
                for (auto& t : tr) {
                    RecFile f; f.id = t.id; f.name = t.name; f.n = n; f.c0 = t.c0; f.c1 = t.c1; f.beat = ev.beat;
                    std::string safe; for (char c : t.id) safe += (isalnum((unsigned char)c) || c == '-' || c == '_') ? c : '_';
                    f.path = dir + "/take-" + std::to_string(n) + "-" + safe + ".wav";
                    f.f = fopen(f.path.c_str(), "wb");
                    if (f.f) recHeader(f.f, sr, 0); else E.recDisk++;
                    if (f.f && early && t.early) recEarlyWrite(f, ev.early);
                    recSide(f, sr, true);
                    open.push_back(f);
                }
            } else closeAll();
            E.evR.store(E.evR.load(std::memory_order_relaxed) + 1, std::memory_order_release);
        }
        if (const int ask = gRecAsk.load(std::memory_order_acquire); ask != gRecTold.load(std::memory_order_relaxed)) {
            std::string t;
            for (auto& f : open) if (f.f) { recHeader(f.f, sr, f.frames); if (fflush(f.f) != 0 && !f.bad) { f.bad = true; E.recDisk++; }
                t += std::string(t.empty() ? "" : ",") + "{\"id\":" + jstr(f.id) + ",\"path\":" + jstr(f.path) + ",\"beat\":" + jnum(f.beat) + ",\"frames\":" + std::to_string(f.frames) + ",\"pre\":" + std::to_string(f.pre) + ",\"rate\":" + std::to_string(sr) + "}"; }
            { std::lock_guard<std::mutex> g(E.recM); gRecNow = t; }
            gRecTold.store(ask, std::memory_order_release);
        }
        if (!running && E.evR.load() >= E.evW.load() && E.inR.load() >= E.inW.load()) break;
        if (!open.empty()) {   // alengine 0.16: R7 counters, R1 a valid file on disk every second
            const uint64_t ov = E.stream.overloads.load(); if (ov > dropBase) { E.recDrop += ov - dropBase; dropBase = ov; }
            const int64_t li = E.inLastNs.load(), nowNs = steadyNs();
            const bool want = E.recArmed.load() && E.playing.load() && E.source.load() == 4 && E.inOn.load();
            if (want && li > 0 && nowNs - li > 1000000000LL) {
                if (!stallFlag) { stallFlag = 1; const DeviceInfo di = deviceInfo(E.input.dev); if (di.name.empty() && di.uid.empty()) E.recInLost++; else E.recStall++; }
            } else stallFlag = 0;
            const auto now = std::chrono::steady_clock::now();
            if (std::chrono::duration<double>(now - lastHdr).count() >= 1.0) { lastHdr = now; for (auto& f : open) if (f.f) { recHeader(f.f, sr, f.frames); if (fflush(f.f) != 0 && !f.bad) { f.bad = true; E.recDisk++; } } }
            sayRec(false);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    closeAll();
}
static void inputIdle();
static std::string inputCmd(const Msg& m) {
    if (!m.flag("on")) {
        if (E.recArmed.load() || E.recRun.load()) return "\"ok\":false,\"error\":\"recording: send record off first\"";
        E.monWant = false; if (gHear.on.load()) return "\"ok\":true,\"on\":true"; if (retroInput() || gEarWant) { inputIdle(); return "\"ok\":true,\"on\":true"; } E.monCh = 0; E.input.stop(); E.inOn = false; return "\"ok\":true,\"on\":false";
    }
    if (E.recRun.load()) return "\"ok\":false,\"error\":\"recording: send record off first\"";
    const bool comp = m.str("uid") == "computer";   // task NGP8: the computer's own sound (coreaudio.h, kComputerAudioDevice)
    uint32_t dev = comp ? kComputerAudioDevice : m.has("uid") && !m.str("uid").empty() ? deviceByUid(m.str("uid")) : defaultInputDevice();
    if (!dev) return m.has("uid") && !m.str("uid").empty() ? "\"ok\":false,\"error\":\"the chosen input is not connected\"" : "\"ok\":false,\"error\":\"no input is connected\"";
    std::string err;
    gRetroIn = false;
    { std::lock_guard<std::mutex> l(gEar.m); if (!gEarWant || gEarUid != m.str("uid") || gInUid != gEarUid) gEar.cut(); }
    if (!E.input.start(dev, onInput, nullptr, err)) { E.inOn = false; return "\"ok\":false,\"error\":" + jstr(err); }
    gInUid = m.str("uid");
    if (gEarWant && gInUid == gEarUid) { std::lock_guard<std::mutex> l(gEar.m); if (const uint64_t c = gEar.channels()) gEar.on = gEar.set(gEar.sec, E.input.rate, c); }   // the sound from before Record goes on
    if (retroInput() && gInUid == gRetroUid) gRetroIn = NPR.set(NPR.sec(), E.input.rate);   // the sound buffer goes on, at this input's rate
    E.inOn = true; E.monCh = std::min(E.input.channels, (int)Eng::MONS);   // alengine 0.17: monitoring reads these
    DeviceInfo d = comp ? DeviceInfo() : deviceInfo(dev);
    if (comp) { d.name = "Computer audio"; d.uid = "computer"; }
    const std::string warn = "";
    return "\"ok\":true,\"on\":true,\"device\":" + jstr(d.name) + ",\"uid\":" + jstr(d.uid) + ",\"channels\":" + std::to_string(E.input.channels) + ",\"rate\":" + jnum(E.input.rate) + ",\"latencyFrames\":" + std::to_string(E.input.latencyFrames) + ",\"warning\":" + jstr(warn);
}
// {"cmd":"roundtrip"[,"uid":input][,"ch":0..]}: the way from the output back into the input, measured with six clicks (3 s).
// {"ev":"roundtrip","ok":b,"ms":total,"deviceMs":what the two devices report,"extraMs":the rest: what a take would land late by}
static std::string tripCmd(const Msg& m) {
    if (E.recArmed.load() || E.recRun.load()) return "\"ok\":false,\"error\":\"a take is recording\"";
    if (E.bouncing.load()) return "\"ok\":false,\"error\":\"an export is running\"";
    if (!E.isOpen.load()) return "\"ok\":false,\"error\":\"no output is open\"";
    if (NPX.working.load()) return "\"ok\":false,\"error\":\"it is measuring already\"";
    if (gTripThread.joinable()) gTripThread.join();
    if (E.playing.load()) E.stopReq = true;
    const bool opened = !E.inOn.load();
    if (opened) { Msg on; on.v["on"] = "true"; if (m.has("uid")) on.v["uid"] = m.str("uid"); const std::string r = inputCmd(on); if (r.compare(0, 9, "\"ok\":true") != 0) return r; }
    const DeviceInfo d = deviceInfo(E.dev); const double outR = E.rate.load(), inR = E.input.rate;
    const double dev = (d.latency + d.safetyOffset + d.streamLatency + d.buffer) / outR * 1000 + E.input.latencyFrames / inR * 1000;
    const int ch = m.has("ch") ? (int)m.num("ch", -1) : -1;
    NPX.cancel = false; NPX.working = true;
    gTripThread = std::thread([opened, dev, outR, inR, ch] {
        auto rest = [](int ms) { for (int k = 0; k < ms / 10 && !NPX.cancel.load(); k++) std::this_thread::sleep_for(std::chrono::milliseconds(10)); };
        rest(150);   // the song has faded out
        NPX.arm(outR, inR, ch);
        for (int k = 0; k < 500 && !NPX.done() && !NPX.cancel.load(); k++) rest(10);
        NPX.disarm();
        if (!NPX.cancel.load()) {
            const al::np::RoundTrip::Result r = NPX.measure();
            say(std::string("{\"ev\":\"roundtrip\",\"ok\":") + tf(r.ok) + ",\"ms\":" + jnum(std::round(r.ms * 100) / 100) + ",\"deviceMs\":" + jnum(std::round(dev * 100) / 100) + ",\"extraMs\":" + jnum(std::round((r.ms - dev) * 100) / 100)
                + ",\"spreadMs\":" + jnum(std::round(r.spread * 100) / 100) + ",\"found\":" + std::to_string(r.found) + ",\"level\":" + jnum(r.level) + ",\"error\":" + jstr(r.why) + "}");
        }
        while (opened && !NPX.cancel.load()) {   // the input it opened closes again, unless a track listens to it by now
            std::unique_lock<std::mutex> l(E.cmdM, std::try_to_lock);
            if (!l.owns_lock()) { rest(10); continue; }
            inputIdle();
            break;
        }
        NPX.working = false;
    });
    return "\"ok\":true,\"seconds\":" + jnum(al::np::RoundTrip::SECONDS);
}
// alengine 0.17 (task NB, input monitoring): {"cmd":"monitor","tracks":"[{\"id\":\"t3\",\"ch\":[0,1],\"mode\":\"in\"|\"auto\",
// \"armed\":true}]","uid":"..."} the tracks that listen to the input (opened if needed, like record's); an empty list
// ends monitoring (and closes the input when nothing records).
static void lowTick(bool soon); static void lowMargin(uint32_t outBuf);   // low_buffer.inc
static std::string monitorCmd(const Msg& m, bool addOk = false) {   // task NP 25: addOk for 'vxin'
    JValue a; std::string err;
    const std::string ts = m.has("tracks") ? m.str("tracks") : "[]";
    if (!parseJson(ts, a, err) || a.t != JValue::Array) return "\"ok\":false,\"error\":\"tracks: a list of {id, ch, mode, armed}\"";
    std::vector<Eng::MonSlot> sl;
    for (auto& t : a.a) {
        Eng::MonSlot x; const std::string id = t["id"].str(), md = t["mode"].str("in");
        if (id.empty() || id.size() >= sizeof(x.id)) return "\"ok\":false,\"error\":\"a track without a usable id\"";
        if (md != "in" && md != "auto" && !(addOk && md == "add")) continue;   // "off": not listed
        if (t["gain"].t == JValue::Number) x.gain = (float)std::max(0.0, std::min(4.0, t["gain"].n));   // task NP 25
        memcpy(x.id, id.c_str(), id.size() + 1); x.mode = md == "in" ? 1 : md == "add" ? 3 : 2; x.armed = t["armed"].t == JValue::Bool ? t["armed"].b : false;
        const JValue& ch = t["ch"]; int c0 = 0, c1 = -1;
        if (ch.t == JValue::Array && !ch.a.empty()) { c0 = (int)ch.a[0].num(0); c1 = ch.a.size() > 1 ? (int)ch.a[1].num(0) : -1; } else if (ch.t == JValue::Number) c0 = (int)ch.n;
        if (c1 < 0) c1 = c0;
        if (c0 < 0 || c1 < 0 || c0 > 63 || c1 > 63) return "\"ok\":false,\"error\":\"ch: input channels from 0\"";
        x.c0 = c0; x.c1 = c1; if (sl.size() < 64) sl.push_back(x);
    }
    if (!sl.empty() && !E.inOn.load()) { Msg on; on.v["on"] = "true"; if (m.has("uid")) on.v["uid"] = m.str("uid"); const std::string r = inputCmd(on); if (r.compare(0, 9, "\"ok\":true") != 0) return r; }
    if (E.inOn.load()) for (auto& x : sl) if (x.c1 >= E.input.channels && x.c0 < E.input.channels) x.c1 = x.c0;   // a one-channel microphone: both sides
    const bool rsOn = !sl.empty() && std::fabs(E.input.rate - E.rate.load()) > 0.5;   // task CXR (alengine 1.57): converted on the input's thread, no longer refused
    if (rsOn && !E.monWant.load()) gCxrReset.store(true);
    // the table the device's thread is not reading: wait (at most 400 ms, a big buffer is 186) until it has taken the last one
    const bool live = E.isOpen.load() && E.source.load() == 4;
    for (int i = 0; i < 200 && live && E.monAck.load() != E.monGen.load(); i++) std::this_thread::sleep_for(std::chrono::milliseconds(2));
    const uint32_t ng = E.monGen.load() + 1; const int b = (int)(ng & 1);
    for (size_t i = 0; i < sl.size(); i++) E.monCfg[b][i] = sl[i];
    E.monCnt[b] = (int)sl.size();
    E.monWant = !sl.empty() && E.inOn.load();
    if (E.monWant.load()) lowTick(true);   // the small buffer first
    const DeviceInfo od = E.dev ? deviceInfo(E.dev) : DeviceInfo(); lowMargin(od.buffer);
    E.monGen.store(ng, std::memory_order_release); frzMonitored();
    if (sl.empty()) inputIdle();
    const double rt = E.rate.load() > 0 ? E.rate.load() : 48000;
    const double in = (double)E.input.latencyFrames * (rsOn && E.input.rate > 0 ? rt / E.input.rate : 1.0) + (rsOn ? CxrRs::HALF : 0) + E.monMargin.load();   // "inMs": from the microphone to the instrument
    const double lat = in + (double)(od.latency + od.safetyOffset + od.streamLatency + od.buffer);
    return "\"ok\":true,\"monitoring\":" + std::to_string(sl.size()) + ",\"channels\":" + std::to_string(E.monCh.load()) + ",\"latencyMs\":" + jnum(std::round(lat * 10000.0 / rt) / 10) + ",\"inMs\":" + jnum(std::round(in * 10000.0 / rt) / 10) + ",\"resampled\":" + (rsOn ? "true" : "false") + ",\"inRate\":" + jnum(E.input.rate);
}
// nobody hears, records or monitors the input any more: it closes. Capture's sound buffer gets its own device back.
static void inputIdle() {
    if (gHear.on.load() || E.monWant.load() || E.recArmed.load() || E.recRun.load() || !E.inOn.load()) return;
    if (gEarWant) {   // an armed track's last seconds are kept
        if (gInUid == gEarUid) return;
        Msg on; on.v["on"] = "true"; if (!gEarUid.empty()) on.v["uid"] = gEarUid; inputCmd(on); return;
    }
    if (retroInput()) {
        if (gInUid == gRetroUid) return;
        Msg on; on.v["on"] = "true"; if (!gRetroUid.empty()) on.v["uid"] = gRetroUid; inputCmd(on); return;
    }
    gRetroIn = false; E.monCh = 0; E.input.stop(); E.inOn = false;
}
// task NP 26 (alengine 0.98): {"cmd":"retro","sec":0..600,"peaks":B,"out":path,"n":frames}: sec sets the ring (0 = off; the
// same sec keeps it), peaks answers B peaks oldest to newest, out writes the last n frames as a 32-bit float stereo WAV.
// task RECB: "src":"mix"|"input" (with "uid", "c0", "c1": the device and its channels; the input is opened for it),
// "end":position = where the n frames stop, "since":value,"per":blocks of 128 frames = only the peaks from that value on.
// Answers also "w" (frames written; with "out" also "beat", the song's beat there while it plays), "live" (false = silence, the ring stands still) and "gen" (grows with every new ring).
static std::string retroCmd(const Msg& m) {
    const int src = m.has("src") ? (m.str("src") == "input" ? 1 : 0) : NPR.from.load();
    const int sec = m.has("sec") ? (int)std::lround(std::max(-1.0, std::min(601.0, m.num("sec", 0)))) : NPR.sec();
    if (sec < 0 || sec > 600) return "\"ok\":false,\"error\":\"sec: 0 to 600\"";
    if (src == 1 && sec > 0) {
        gRetroUid = m.has("src") ? m.str("uid") : gRetroUid;
        if (m.has("c0")) { gRetroC0 = std::max(0, std::min(63, (int)m.num("c0", 0))); gRetroC1 = std::max(0, std::min(63, (int)m.num("c1", 1))); }
        if (!E.recRun.load() && (!E.inOn.load() || gInUid != gRetroUid)) {
            Msg on; on.v["on"] = "true"; if (!gRetroUid.empty()) on.v["uid"] = gRetroUid;
            const std::string r = inputCmd(on); if (r.compare(0, 9, "\"ok\":true") != 0) return r;
        }
    }
    const bool was = retroInput();
    const double rate = src == 1 && E.input.rate > 0 ? E.input.rate : E.rate.load() > 0 ? E.rate.load() : 48000;
    if ((m.has("sec") || m.has("src")) && !NPR.listen(src, sec, rate)) return "\"ok\":false,\"error\":\"not enough memory for the sound buffer\"";
    gRetroIn = retroInput() && E.inOn.load() && gInUid == gRetroUid;
    if (was && !retroInput()) inputIdle();
    double bAt = NAN; const uint64_t wAt = m.has("out") ? NPR.at(bAt) : NPR.written();   // the song's beat only for a part to keep
    std::string r = "\"ok\":true,\"sec\":" + std::to_string(NPR.sec()) + ",\"rate\":" + jnum(rate) + ",\"fill\":" + jnum(std::round(NPR.fill() * 10000) / 10000)
        + ",\"w\":" + std::to_string(wAt) + (std::isfinite(bAt) ? ",\"beat\":" + jnum(bAt) : std::string()) + ",\"live\":" + (NPR.live() ? "true" : "false") + ",\"gen\":" + std::to_string(NPR.gen);
    auto list = [&](const std::vector<float>& P) { r += ",\"p\":["; for (size_t i = 0; i < P.size(); i++) { char t[24]; snprintf(t, sizeof t, "%s%.4g", i ? "," : "", (double)P[i]); r += t; } r += "]"; };
    if (m.has("peaks")) list(NPR.peaks((int)std::max(0.0, std::min(4000.0, m.num("peaks", 0)))));
    else if (m.has("since")) { uint64_t first = (uint64_t)std::max(0.0, m.num("since", 0)); const std::vector<float> P = NPR.since(first, std::max(1, (int)m.num("per", 1))); r += ",\"first\":" + std::to_string(first); list(P); }
    if (m.has("out")) {
        const std::string path = m.str("out"); if (path.empty()) return "\"ok\":false,\"error\":\"out: a file\"";
        const double nn = m.num("n", 0), en = m.num("end", -1); if (!std::isfinite(nn) || nn < 0) return "\"ok\":false,\"error\":\"n: frames\"";
        std::vector<float> st; double rr = rate; const size_t n = NPR.last((size_t)std::min(nn, 600.0 * 384000), st, rr, en >= 0 ? (uint64_t)en : ~0ull);
        FILE* f = fopen(path.c_str(), "wb"); if (!f) return "\"ok\":false,\"error\":" + jstr("cannot write " + path);
        recHeader(f, (uint32_t)std::llround(rr), n); const bool ok = fwrite(st.data(), sizeof(float), n * 2, f) == n * 2; fclose(f);
        if (!ok) return "\"ok\":false,\"error\":\"the disk refused the sound buffer\"";
        r += ",\"path\":" + jstr(path) + ",\"frames\":" + std::to_string(n) + ",\"fileRate\":" + jnum(rr);
    }
    return r;
}
// {"cmd":"hear","on":true[,"uid":input]}: opens the input when it is closed; "on":false closes it when nobody else uses it
static std::string hearCmd(const Msg& m) {
    if (!m.flag("on")) {
        gHear.on = false;
        inputIdle();
        return "\"ok\":true,\"on\":false";
    }
    if (gHear.x.empty()) gHear.x.assign(HearRing::N, 0.f);
    if (!E.inOn.load()) { Msg on; on.v["on"] = "true"; if (m.has("uid")) on.v["uid"] = m.str("uid"); const std::string r = inputCmd(on); if (r.compare(0, 9, "\"ok\":true") != 0) return r; }
    gHear.on.store(true, std::memory_order_release);
    return "\"ok\":true,\"on\":true,\"rate\":" + jnum(E.input.rate);
}
static std::string recordCmd(const Msg& m) {
    if (m.flag("now")) {
        if (!E.recRun.load()) return "\"ok\":false,\"error\":\"nothing is recorded\"";
        const int n = gRecAsk.fetch_add(1) + 1;
        for (int i = 0; i < 500 && gRecTold.load(std::memory_order_acquire) < n; i++) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        if (gRecTold.load() < n) return "\"ok\":false,\"error\":\"the disk is too slow\"";
        std::lock_guard<std::mutex> g(E.recM); return "\"ok\":true,\"takes\":[" + gRecNow + "]";
    }
    if (m.flag("off")) {
        E.recArmed = false;
        for (int i = 0; i < 200 && E.recOn.load() && E.inOn.load(); i++) std::this_thread::sleep_for(std::chrono::milliseconds(2));   // the input's thread ends the take
        if (E.recOn.load()) { recPushEv(2, E.inW.load(), 0); E.recOn = false; }   // the input stopped calling: end it here
        E.recRun = false; if (E.recThread.joinable()) E.recThread.join();
        std::string t; { std::lock_guard<std::mutex> g(E.recM); t = E.takesJson; E.takesJson.clear(); }
        if (gRecOpened) { gRecOpened = false; inputIdle(); }
        return "\"ok\":true,\"takes\":[" + t + "],\"overruns\":" + std::to_string(E.inOverruns.load()) + ",\"frames\":" + std::to_string(E.recFrames.load()) + ",\"drop\":" + std::to_string(E.recDrop.load()) + ",\"disk\":" + std::to_string(E.recDisk.load()) + ",\"stall\":" + std::to_string(E.recStall.load()) + ",\"input\":" + std::to_string(E.recInLost.load()) + ",\"gapFrames\":" + std::to_string(E.inGapFill.load());
    }
    bounceYield();   // task W1-E
    if (exportInWay()) return "\"ok\":false,\"exporting\":true,\"error\":\"exporting\"";
    if (E.recRun.load()) return "\"ok\":false,\"error\":\"already recording: send record off first\"";
    // Capture's sound buffer may hold another device open than the one to record
    if (!E.inOn.load() || ((retroInput() || gEarWant) && !E.monWant.load() && m.str("uid") != gInUid)) { Msg on; on.v["on"] = "true"; if (m.has("uid")) on.v["uid"] = m.str("uid"); const std::string r = inputCmd(on); if (r.compare(0, 9, "\"ok\":true") != 0) return r; gRecOpened = true; }
    // an input at another rate than the output (a USB microphone at 44.1 kHz): the take is written at the input's own rate
    const std::string dir = m.str("dir");
    if (dir.empty()) return "\"ok\":false,\"error\":\"no folder for the takes (dir)\"";
    JValue a; std::string err;
    if (!parseJson(m.str("tracks"), a, err) || a.t != JValue::Array || a.a.empty()) return "\"ok\":false,\"error\":\"tracks: a list of {id, ch}\"";
    std::vector<Eng::RecTrack> tr;
    for (auto& t : a.a) {
        Eng::RecTrack x; x.id = t["id"].str(); x.name = t["name"].str(); const JValue& ch = t["ch"];
        if (x.id.empty()) return "\"ok\":false,\"error\":\"a track without id\"";
        int c0 = 0, c1 = -1;
        if (ch.t == JValue::Array && !ch.a.empty()) { c0 = (int)ch.a[0].num(0); c1 = ch.a.size() > 1 ? (int)ch.a[1].num(0) : -1; } else if (ch.t == JValue::Number) c0 = (int)ch.n;
        if (c1 < 0 || (E.input.channels == 1 && c0 == 0 && c1 == 1)) c1 = c0;   // mono (or a one-channel microphone): the same channel on both sides
        if (c0 < 0 || c1 < 0 || c0 >= E.input.channels || c1 >= E.input.channels) return "\"ok\":false,\"error\":" + jstr("track " + x.id + ": the input has " + std::to_string(E.input.channels) + " channels");
        x.c0 = c0; x.c1 = c1; x.early = t["early"].b; tr.push_back(x);
    }
    { const DeviceInfo d = E.dev ? deviceInfo(E.dev) : DeviceInfo(); E.outLat = (double)(d.latency + d.safetyOffset + d.streamLatency + d.buffer); }
    E.inCap = 0;   // the input's thread writes nothing while the ring is replaced
    E.inCh = std::max(1, E.input.channels);
    std::vector<float> ring((size_t)std::max(48000.0, E.input.rate) * 4 * (size_t)E.inCh, 0.f);   // 4 s of every input channel
    E.inRing.swap(ring); E.inW = 0; E.inR = 0; E.evW = 0; E.evR = 0; E.inOverruns = 0; E.recOver0 = 0; E.recFrames = 0; E.recOn = false; E.inGapFill = 0; E.inLastNs = 0;
    E.recDrop = 0; E.recDisk = 0; E.recStall = 0; E.recInLost = 0;
    { std::lock_guard<std::mutex> g(E.recM); E.recTracks = tr;  E.recDir = dir; E.takesJson.clear(); E.recProject = m.str("project"); }
    E.inCap = E.inRing.size() / (size_t)E.inCh;
    E.recRun = true; E.recThread = std::thread(recWriter);
    E.recArmed = true;
    return "\"ok\":true,\"armed\":" + std::to_string(tr.size()) + ",\"channels\":" + std::to_string(E.input.channels) + ",\"rate\":" + jnum(E.input.rate) + ",\"inputLatencyFrames\":" + std::to_string(E.input.latencyFrames) + ",\"outputLatencyFrames\":" + jnum(E.outLat.load());
}
