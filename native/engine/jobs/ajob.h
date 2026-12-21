// task CPP (Ilja, 20 Dec 2026): analysis and render jobs that the page used to compute itself, run by 421Thalamus.
//   {"cmd":"ajob","kind":"wave","in":"/.../<key>.wav","out":"/.../job-<n>.f32","n":<bins>,"peaks":true,"bands":true,"fc0":200,"fc1":2500}
// The command answers at once that the job is queued ("queued":true) only when it carries no "req"; with "req" the answer comes
// when the job is done: {"re":"ajob","req":..,"ok":true,"kind":"wave","ms":12.3,"parts":[["P",4000],["C0",4000],...]}.
// The out file holds the parts one after another as little-endian 32-bit floats, in the order "parts" names them.
// Jobs run on their own threads at a low priority (never the device's or the playback thread), one queue, kAjThreads at
// once. Each kind's maths is a port of the page's function, to the bit (native/tests/ajob_check.cpp, tools/native-lab/ajob_same_check.js).
#pragma once
#include <chrono>
#include <cmath>
#include <cstring>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#include "../../common/wav.h"
#include "../minijson.h"
#include "aj_cx.h"
#include "aj_listen.h"
#include "aj_pitch.h"
#include "aj_warp.h"
#include "aj_wave.h"
#ifdef __APPLE__
#include <pthread.h>
#include <sys/qos.h>
#elif defined(_WIN32)
#include <windows.h>
#else
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace al {
namespace aj {

struct Out {
    std::vector<std::pair<std::string, std::vector<float>>> parts;
    void add(const std::string& n, const std::vector<float>& v) { parts.emplace_back(n, v); }
};

inline bool writeParts(const std::string& path, const Out& o, std::string& err) {
    FILE* f = fopenUtf8(path, "wb");
    if (!f) { err = "cannot write " + path; return false; }
    bool ok = true;
    for (const auto& p : o.parts) if (!p.second.empty() && fwrite(p.second.data(), sizeof(float), p.second.size(), f) != p.second.size()) ok = false;
    if (fclose(f) != 0) ok = false;
    if (!ok) err = "cannot write " + path;
    return ok;
}

inline std::string q(const std::string& s) {   // a JSON string (the names here are plain)
    std::string r = "\""; for (char c : s) { if (c == '"' || c == '\\') r += '\\'; r += c; } return r + "\"";
}

// a 32-bit float WAV (the shell's wavFloat, or any) read straight into its first two channels, one array each: no whole-file
// copy (a ten-minute stereo file is 230 MB)
inline bool readPlanar(const std::string& path, std::vector<std::vector<float>>& out, int& sr, std::string& err) {
    FILE* f = fopenUtf8(path, "rb");
    if (!f) { err = "cannot open " + path; return false; }
    struct C { FILE* f; ~C() { fclose(f); } } closer{f};
    uint8_t h[12]; if (fread(h, 1, 12, f) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) { err = "not a WAV file"; return false; }
    uint16_t fmt = 0, bits = 0, ch = 0;
    for (;;) {
        uint8_t c[8]; if (fread(c, 1, 8, f) != 8) { err = "no data in WAV file"; return false; }
        uint32_t len; memcpy(&len, c + 4, 4);
        if (!memcmp(c, "fmt ", 4)) {
            if (len < 16) { err = "the WAV file's format chunk is too short"; return false; }
            std::vector<uint8_t> b(len + (len & 1)); if (fread(b.data(), 1, b.size(), f) != b.size()) { err = "short WAV file"; return false; }
            uint32_t r; memcpy(&fmt, &b[0], 2); memcpy(&ch, &b[2], 2); memcpy(&r, &b[4], 4); memcpy(&bits, &b[14], 2); sr = (int)r;
        } else if (!memcmp(c, "data", 4)) {
            if (fmt != 3 || bits != 32 || ch < 1) { err = "only 32-bit float WAV is supported"; return false; }
            const long here = ftell(f); fseek(f, 0, SEEK_END); const long end = ftell(f); fseek(f, here, SEEK_SET);
            const size_t have = end > here ? (size_t)(end - here) : 0, bytes = std::min<size_t>(len, have), frames = bytes / (4u * ch);
            const int nc = std::min<int>(2, ch); out.assign((size_t)nc, std::vector<float>(frames));
            std::vector<float> buf((size_t)ch * 16384); size_t at = 0;
            while (at < frames) {
                const size_t n = std::min<size_t>(16384, frames - at);
                if (fread(buf.data(), 4u * ch, n, f) != n) { err = "short WAV file"; return false; }
                for (int k = 0; k < nc; k++) { float* o = out[k].data() + at; for (size_t i = 0; i < n; i++) o[i] = buf[i * ch + k]; }
                at += n;
            }
            return true;
        } else if (fseek(f, (long)len + (len & 1), SEEK_CUR) != 0) { err = "no data in WAV file"; return false; }
    }
}

// a JSON number as JavaScript would parse it back to the same double; NaN and the infinities as strings (the page reads them with Number)
inline std::string jn(double v) {
    if (std::isnan(v)) return "\"NaN\""; if (std::isinf(v)) return v > 0 ? "\"Infinity\"" : "\"-Infinity\"";
    char b[40]; snprintf(b, sizeof b, "%.17g", v); return b;
}
inline std::string jarr(const std::vector<double>& a) { std::string s = "["; for (size_t i = 0; i < a.size(); i++) { if (i) s += ","; s += jn(a[i]); } return s + "]"; }

// the job itself, on the job's thread: reads, computes, writes; the JSON fields of the answer (without braces)
inline std::string run(const Msg& m) {
    const auto t0 = std::chrono::steady_clock::now();
    const std::string kind = m.str("kind"), in = m.str("in"), out = m.str("out");
    if (in.empty() || out.empty()) return "\"ok\":false,\"error\":\"in and out are needed\"";
    std::vector<std::vector<float>> plan; int sr = 48000; std::string err;
    if (!readPlanar(in, plan, sr, err)) return "\"ok\":false,\"error\":" + q(err);
    const size_t len = plan.empty() ? 0 : plan[0].size(); const int nc = (int)plan.size();
    if (!len || nc < 1) return "\"ok\":false,\"error\":\"the audio is empty\"";
    std::vector<const float*> chs; for (auto& c : plan) chs.push_back(c.data());
    Out o; std::string res;
    if (kind == "wave") {
        if (m.flag("peaks", true)) { const int N = (int)m.num("pn", 2000); if (N < 1 || N > 1000000) return "\"ok\":false,\"error\":\"pn\"";
            Peaks P = peaks(chs, len, N); o.add("P", P.P); for (size_t c = 0; c < P.C.size(); c++) o.add("C" + std::to_string(c), P.C[c]); }
        if (m.flag("bands", false)) { const int N = (int)m.num("n", 2000); if (N < 1 || N > 4000000) return "\"ok\":false,\"error\":\"n\"";
            Bands B = bands(chs, len, sr, N, m.num("fc0", 200), m.num("fc1", 2500));
            for (size_t c = 0; c < B.ch.size(); c++) o.add("B" + std::to_string(c), B.ch[c]);
            for (size_t c = 0; c < B.rch.size(); c++) o.add("R" + std::to_string(c), B.rch[c]);
            o.add("BM", B.mono); o.add("RM", B.rmono); }
    } else if (kind == "hits") {   // stage 2: wrpOnsets + wrpDrum
        const float* x1 = nc > 1 ? chs[1] : chs[0];
        const std::vector<double> on = onsets(chs[0], x1, len, sr);
        res = "{\"ons\":" + jarr(on) + ",\"dr\":" + jn(drum(chs[0], x1, len, sr, on)) + "}";
    } else if (kind == "listen") {   // stage 2: sbxFeat, sbxChroma, ftsbChroma; "len" = the whole buffer's frames (only its start is sent)
        const size_t full = (size_t)std::max<double>((double)len, m.num("len", 0)); const float* X1 = nc > 1 ? chs[1] : nullptr;
        res = "{";
        if (m.flag("feat", true)) { const Feat F = feat(chs[0], X1, full, sr);
            res += "\"feat\":" + (F.ok ? "{\"br\":" + jn(F.br) + ",\"pu\":" + jn(F.pu) + ",\"nz\":" + jn(F.nz) + ",\"lo\":" + jn(F.lo) + ",\"tn\":" + jn(F.tn) + ",\"ai\":" + jn(F.ai) + ",\"fp\":" + jarr(F.fp) + "}" : std::string("null")) + ","; }
        if (m.flag("chroma", true)) { const std::vector<double> c = chroma(chs[0], std::min(len, full), sr); res += "\"chroma\":" + (c.empty() ? std::string("null") : jarr(c)) + ","; }
        if (m.flag("key", true)) { const Key K = key(chs[0], X1, std::min(len, full), sr);
            res += "\"key\":" + (K.ok ? "{\"r\":" + std::to_string(K.r) + ",\"m\":" + std::to_string(K.m) + ",\"c\":" + jn(K.c) + "}" : std::string("null")) + ","; }
        if (res.size() > 1) res.pop_back();
        res += "}";
    } else if (kind == "map") {   // stage 2: the loudness map's cells; a0..a4, b0..b4 = kBiquads(sr) from the page
        const size_t n = (size_t)m.num("n", 0); if (n < 1 || n > 10000000) return "\"ok\":false,\"error\":\"n\"";
        double A[5], B[5]; for (int i = 0; i < 5; i++) { A[i] = m.num(("a" + std::to_string(i)).c_str(), 0); B[i] = m.num(("b" + std::to_string(i)).c_str(), 0); }
        MapCells M = mapCells(chs[0], nc > 1 ? chs[1] : chs[0], nc > 1, len, m.num("off", 0), m.num("spq", 1), n, m.num("k1", 0), m.num("k2", 0), A, B);
        o.add("mn", M.mn); o.add("mx", M.mx); o.add("lo", M.lo); o.add("md", M.md); o.add("hi", M.hi); o.add("ms", M.ms); o.add("pk", M.pk); o.add("cn", M.cn);
    } else if (kind == "warp") {   // stage 3: Smooth / Tones / Texture, Beats, Re-Pitch renders (mode "", "beats", "pitch"; pts "s,t,s,t,...")
        const std::vector<double> pv = numList(m.str("pts"));
        if (pv.size() < 4 || pv.size() % 2) return "\"ok\":false,\"error\":\"pts\"";
        std::vector<Pt> pts; for (size_t i = 0; i + 1 < pv.size(); i += 2) pts.push_back({pv[i], pv[i + 1]});
        if (!(pts.back().t * sr < 2147483647.0) || pts.back().t < 0) return "\"ok\":false,\"error\":\"pts\"";
        WarpOpt wo; wo.g = m.num("g", 0); wo.gs = m.num("gs", 0); wo.f = m.num("f", 0); wo.be = m.num("be", 100); wo.ton = m.flag("ton"); wo.tex = m.flag("tex"); wo.bl = m.str("bl");
        const std::string mode = m.str("mode"); Chs W;
        if (mode == "beats") {
            if (m.has("ons")) { const std::vector<double> on = numList(m.str("ons")); W = beats(chs, len, sr, pts, &on, wo); }
            else { const std::vector<double> on = onsets(chs[0], nc > 1 ? chs[1] : chs[0], len, sr); W = beats(chs, len, sr, pts, &on, wo); res = "{\"ons\":" + jarr(on) + "}"; }
        } else if (mode == "pitch") W = repitch(chs, len, sr, pts);
        else W = smooth(chs, len, sr, pts, wo);
        for (size_t c = 0; c < W.size(); c++) o.add("O" + std::to_string(c), W[c]);
    } else if (kind == "cx") {   // stage 3b: Complex (q 0 Normal, 1 Light, 2 High) as wseCx; st/fm/fk pitch and formants; guard = wrpGuard to the source's peak
        const std::vector<double> pv = numList(m.str("pts"));
        if (pv.size() < 4 || pv.size() % 2 || !(pv[pv.size() - 1] * sr < 2147483647.0)) return "\"ok\":false,\"error\":\"pts\"";
        std::vector<std::pair<double, double>> pts; for (size_t i = 0; i + 1 < pv.size(); i += 2) pts.emplace_back(pv[i], pv[i + 1]);
        std::vector<std::vector<float>> W = cx(chs, len, sr, pts, m.num("st", 0), m.num("fm", 0), m.flag("fk", true), (int)m.num("q", 0));
        if (m.flag("guard", false)) guard(W, peakAbs(chs, len));
        for (size_t c = 0; c < W.size(); c++) o.add("O" + std::to_string(c), W[c]);
    } else if (kind == "a2m") {   // stage 4: a2mCore on the first channel; "sr" overrides the file's rate (the page's rate need not be whole)
        const double r = m.num("sr", sr); A2m A = a2m(chs[0], len, r > 0 ? r : sr);
        o.add("rms", A.rms); o.add("f0", A.f0); o.add("ap", A.ap); o.add("flux", A.flux);
        if (m.flag("all", true)) { o.add("sal", A.sal); o.add("band", A.band); o.add("flat", A.flat); o.add("env", A.env); }
        res = "{\"F\":" + std::to_string(A.F) + ",\"H\":256,\"W\":2048,\"NB\":61,\"EH\":128}";
    } else if (kind == "cpeFind") {   // task NGP8: the Pitch Editor's notes (cpeCurve + cpeSeg) on the first channel: s, e, p per note
        const double r = m.num("sr", sr); A2m A = a2m(chs[0], len, r > 0 ? r : sr);
        const CpeCurve C = cpeCurve(A, 0, 1, r > 0 ? r : sr); const std::vector<CpeFound> N = cpeSeg(C);
        std::vector<float> nl; for (const CpeFound& n : N) { nl.push_back((float)n.s); nl.push_back((float)n.e); nl.push_back((float)n.p); }
        o.add("notes", nl); o.add("cv", C.cv);
        res = "{\"F\":" + std::to_string(C.F) + ",\"notes\":" + std::to_string(N.size()) + ",\"hop\":" + std::to_string(C.hop) + ",\"o0\":" + std::to_string(C.o0) + "}";
    } else if (kind == "cpe") {   // stage 4: the Pitch Editor's render. cv, notes (a,b,p,d,dr,vb,fm,g,np,pl... per note; np -1 = no line), tm (s,o pairs)
        const double r = m.num("sr", sr), hop = m.num("hop", 0), o0 = m.num("o0", 0);
        const std::vector<double> cvd = numList(m.str("cv")), nd = numList(m.str("notes")), tmd = numList(m.str("tm"));
        if (cvd.empty() || !(hop > 0)) return "\"ok\":false,\"error\":\"cv/hop\"";
        std::vector<float> cv(cvd.begin(), cvd.end()); std::vector<CpeNote> notes;
        for (size_t i = 0; i + 9 <= nd.size();) {
            CpeNote n{nd[i], nd[i + 1], nd[i + 2], nd[i + 3], nd[i + 4], nd[i + 5], nd[i + 6], nd[i + 7]}; const double np = nd[i + 8]; i += 9;
            if (np >= 0) { n.hasPl = true; for (long k = 0; k < (long)np && i < nd.size(); k++) n.pl.push_back(nd[i++]); }
            notes.push_back(std::move(n));
        }
        std::vector<std::pair<double, double>> tm; for (size_t i = 0; i + 1 < tmd.size(); i += 2) tm.emplace_back(tmd[i], tmd[i + 1]);
        std::vector<std::vector<float>> W; for (auto* c : chs) W.emplace_back(c, c + len);
        cpeRender(W, r > 0 ? r : sr, cv, hop, o0, notes, tm);
        for (size_t c = 0; c < W.size(); c++) o.add("O" + std::to_string(c), W[c]);
    } else return "\"ok\":false,\"error\":" + q("unknown kind " + kind);
    if (!writeParts(out, o, err)) return "\"ok\":false,\"error\":" + q(err);
    std::string parts = "[";
    for (size_t i = 0; i < o.parts.size(); i++) parts += (i ? ",[" : "[") + q(o.parts[i].first) + "," + std::to_string(o.parts[i].second.size()) + "]";
    parts += "]";
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    char b[64]; snprintf(b, sizeof b, "%.3f", ms);
    return "\"ok\":true,\"kind\":" + q(kind) + ",\"frames\":" + std::to_string(len) + ",\"ch\":" + std::to_string(nc) + ",\"sr\":" + std::to_string(sr) +
           ",\"ms\":" + b + ",\"parts\":" + parts + (res.empty() ? "" : ",\"res\":" + res);
}

inline void lowPriority() {
#ifdef __APPLE__
    pthread_set_qos_class_self_np(QOS_CLASS_UTILITY, 0);
#elif defined(_WIN32)
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
#else
    setpriority(PRIO_PROCESS, (id_t)syscall(SYS_gettid), 10);
#endif
}

// the queue: kAjThreads threads made on the first job, kept for the engine's life (no work = they sleep on the condition)
constexpr int kAjThreads = 2;
struct Runner {
    std::mutex mu; std::condition_variable cv; std::deque<std::function<void()>> q; std::vector<std::thread> th; bool stop = false;
    size_t done = 0, running = 0;
    void push(std::function<void()> f) {
        std::lock_guard<std::mutex> g(mu);
        if (th.empty()) for (int i = 0; i < kAjThreads; i++) th.emplace_back([this] { lowPriority(); loop(); });
        q.push_back(std::move(f)); cv.notify_one();
    }
    void loop() {
        for (;;) {
            std::function<void()> f;
            { std::unique_lock<std::mutex> l(mu); cv.wait(l, [this] { return stop || !q.empty(); }); if (stop && q.empty()) return; f = std::move(q.front()); q.pop_front(); running++; }
            f();
            { std::lock_guard<std::mutex> g(mu); running--; done++; }
        }
    }
    size_t waiting() { std::lock_guard<std::mutex> g(mu); return q.size(); }
    ~Runner() { { std::lock_guard<std::mutex> g(mu); stop = true; } cv.notify_all(); for (auto& t : th) if (t.joinable()) t.join(); }
};
inline Runner& runner() { static Runner r; return r; }

}  // namespace aj
}  // namespace al
