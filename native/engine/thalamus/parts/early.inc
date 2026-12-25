// 421Thalamus (libthalamus), part of thalamus/engine.cpp: included there in order, not compiled alone.
// Recordings start before you pressed Record (alengine 1.77, Ilja, 24 Dec 2026). While audio tracks are armed the app sends
// {"cmd":"early","sec":0..120,"tracks":"[{id, ch}]"[,"uid":input]}: the last sec seconds of their input channels are kept (mix/early_ring.h);
// 0 or no tracks = nothing is kept, no memory, and the input closes when nobody else uses it. A Bluetooth input is never opened for
// this: its headphones would fall to telephone quality.
// A track of 'record' with "early":true gets what was kept in front of its first take: the WAV begins that much earlier, "pre" in the answer
// says how many frames come before "beat". {"cmd":"early","keep":"[{id, ch}]","dir":folder} writes what was just played as files of its own:
// {"takes":[{id, path, frames, rate[, beat]}]}, without the silence around it; "beat" (where its first frame was heard) only when the song played.
// Checks: tools/native-lab/nb_early_check.py.
static bool earlyCh(const JValue& t, int& c0, int& c1) {   // as 'record' reads a track's channels
    const JValue& ch = t["ch"]; c0 = 0; c1 = -1;
    if (ch.t == JValue::Array && !ch.a.empty()) { c0 = (int)ch.a[0].num(0); c1 = ch.a.size() > 1 ? (int)ch.a[1].num(0) : -1; } else if (ch.t == JValue::Number) c0 = (int)ch.n;
    if (c1 < 0 || (E.input.channels == 1 && c0 == 0 && c1 == 1)) c1 = c0;
    return c0 >= 0 && c1 >= 0 && c0 < std::min(E.input.channels, (int)EarlyRing::CH) && c1 < std::min(E.input.channels, (int)EarlyRing::CH);
}
static std::string earlyKeep(const JValue& tracks, const std::string& dir) {
    if (dir.empty()) return "\"ok\":false,\"error\":\"no folder for the sound (dir)\"";
    static int kept = 0; std::string out; const uint32_t sr = (uint32_t)std::llround(gEar.rate); kept++;
    const uint64_t end = gEar.w.load(), sw = gEar.songW.load(); const double sb = gEar.songBeat.load(), perBeat = E.outFpb.load() * (E.rate.load() > 0 ? gEar.rate / E.rate.load() : 1);
    for (auto& t : tracks.a) {
        int c0, c1; if (t["id"].str().empty() || !earlyCh(t, c0, c1)) continue;
        std::vector<float> st; const size_t n = gEar.before(end, c0, c1, st);
        size_t a = 0, b = n; const float quiet = 0.0016f; const size_t room = sr / 4;   // -56 dB; a quarter of a second stays around the sound
        while (a < n && std::max(std::fabs(st[2 * a]), std::fabs(st[2 * a + 1])) < quiet) a++;
        while (b > a && std::max(std::fabs(st[2 * b - 2]), std::fabs(st[2 * b - 1])) < quiet) b--;
        if (b <= a) continue;
        a = a > room ? a - room : 0; b = std::min(n, b + room);
        std::string safe; for (char c : t["id"].str()) safe += (isalnum((unsigned char)c) || c == '-' || c == '_') ? c : '_';
        const std::string path = dir + "/kept-" + std::to_string(kept) + "-" + safe + ".wav";
        FILE* f = fopen(path.c_str(), "wb"); if (!f) return "\"ok\":false,\"error\":" + jstr("cannot write " + path);
        recHeader(f, sr, b - a); const bool ok = fwrite(st.data() + 2 * a, sizeof(float), 2 * (b - a), f) == 2 * (b - a); fclose(f);
        if (!ok) return "\"ok\":false,\"error\":\"the disk refused the sound\"";
        const uint64_t first = end - n + a; std::string beat;
        if (std::isfinite(sb) && sw > first && perBeat > 0) beat = ",\"beat\":" + jnum(sb - (double)(sw - first) / perBeat);
        out += std::string(out.empty() ? "" : ",") + "{\"id\":" + jstr(t["id"].str()) + ",\"path\":" + jstr(path) + ",\"frames\":" + std::to_string(b - a) + ",\"rate\":" + std::to_string(sr) + beat + "}";
    }
    return "\"ok\":true,\"takes\":[" + out + "]";
}
static std::string earlyCmd(const Msg& m) {
    JValue a; std::string err;
    if (m.has("keep")) {
        if (!parseJson(m.str("keep"), a, err) || a.t != JValue::Array) return "\"ok\":false,\"error\":\"keep: a list of {id, ch}\"";
        std::lock_guard<std::mutex> l(gEar.m); return earlyKeep(a, m.str("dir"));
    }
    const int sec = (int)std::lround(std::max(0.0, std::min(120.0, m.num("sec", 0))));
    if (m.has("tracks") && (!parseJson(m.str("tracks"), a, err) || a.t != JValue::Array)) return "\"ok\":false,\"error\":\"tracks: a list of {id, ch}\"";
    auto off = [&](const std::string& r) { gEarWant = false; { std::lock_guard<std::mutex> l(gEar.m); gEar.set(0, 0, 0); } inputIdle(); return r; };
    if (!sec || a.a.empty()) return off("\"ok\":true,\"sec\":0");
    const std::string uid = m.str("uid");
    const uint32_t dev = uid == "computer" ? 0 : uid.empty() ? defaultInputDevice() : deviceByUid(uid);
    if (dev && deviceInfo(dev).transport.rfind("Bluetooth", 0) == 0) return off("\"ok\":true,\"sec\":0,\"why\":\"bluetooth\"");
    gEarWant = true; gEarUid = uid;
    if (!E.recRun.load() && (!E.inOn.load() || (gInUid != uid && !E.monWant.load() && !gHear.on.load()))) {
        Msg on; on.v["on"] = "true"; if (!uid.empty()) on.v["uid"] = uid;
        const std::string r = inputCmd(on); if (r.compare(0, 9, "\"ok\":true") != 0) return off(r);
    }
    uint64_t ch = 0; for (auto& t : a.a) { int c0, c1; if (earlyCh(t, c0, c1)) ch |= 1ull << c0 | 1ull << c1; }
    std::lock_guard<std::mutex> l(gEar.m);
    if (!gEar.set(sec, E.input.rate, ch)) { gEar.set(0, 0, 0); return "\"ok\":false,\"error\":\"not enough memory to keep the sound\""; }
    gEar.on = ch != 0 && E.inOn.load() && gInUid == uid;
    int n = 0; for (uint64_t x = ch; x; x &= x - 1) n++;
    return "\"ok\":true,\"sec\":" + std::to_string(gEar.sec) + ",\"channels\":" + std::to_string(n) + ",\"kept\":" + jnum(gEar.rate > 0 ? std::min((double)gEar.sec, (double)(gEar.w.load() - gEar.base.load()) / gEar.rate) : 0);
}
