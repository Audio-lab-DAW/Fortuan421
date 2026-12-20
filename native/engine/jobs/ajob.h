// task CPP (Ilja, 20 Dec 2026): analysis and render jobs that the page used to compute itself, run by 421Thalamus.
//   {"cmd":"ajob","kind":"wave","in":"/.../<key>.wav","out":"/.../job-<n>.f32","n":<bins>,"peaks":true,"bands":true,"fc0":200,"fc1":2500}
// The command answers at once that the job is queued ("queued":true) only when it carries no "req"; with "req" the answer comes
// when the job is done: {"re":"ajob","req":..,"ok":true,"kind":"wave","ms":12.3,"parts":[["P",4000],["C0",4000],...]}.
// The out file holds the parts one after another as little-endian 32-bit floats, in the order "parts" names them.
// Jobs run on their own threads at a low priority (never the device's or the playback thread), one queue, kAjThreads at
// once. Each kind's maths is a port of the page's function, to the bit (native/tests/ajob_check.cpp, tools/native-lab/ajob_same_check.js).
#pragma once
#include <chrono>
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
    Out o;
    if (kind == "wave") {
        if (m.flag("peaks", true)) { const int N = (int)m.num("pn", 2000); if (N < 1 || N > 1000000) return "\"ok\":false,\"error\":\"pn\"";
            Peaks P = peaks(chs, len, N); o.add("P", P.P); for (size_t c = 0; c < P.C.size(); c++) o.add("C" + std::to_string(c), P.C[c]); }
        if (m.flag("bands", false)) { const int N = (int)m.num("n", 2000); if (N < 1 || N > 4000000) return "\"ok\":false,\"error\":\"n\"";
            Bands B = bands(chs, len, sr, N, m.num("fc0", 200), m.num("fc1", 2500));
            for (size_t c = 0; c < B.ch.size(); c++) o.add("B" + std::to_string(c), B.ch[c]);
            for (size_t c = 0; c < B.rch.size(); c++) o.add("R" + std::to_string(c), B.rch[c]);
            o.add("BM", B.mono); o.add("RM", B.rmono); }
    } else return "\"ok\":false,\"error\":" + q("unknown kind " + kind);
    if (!writeParts(out, o, err)) return "\"ok\":false,\"error\":" + q(err);
    std::string parts = "[";
    for (size_t i = 0; i < o.parts.size(); i++) parts += (i ? ",[" : "[") + q(o.parts[i].first) + "," + std::to_string(o.parts[i].second.size()) + "]";
    parts += "]";
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    char b[64]; snprintf(b, sizeof b, "%.3f", ms);
    return "\"ok\":true,\"kind\":" + q(kind) + ",\"frames\":" + std::to_string(len) + ",\"ch\":" + std::to_string(nc) + ",\"sr\":" + std::to_string(sr) +
           ",\"ms\":" + b + ",\"parts\":" + parts;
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
