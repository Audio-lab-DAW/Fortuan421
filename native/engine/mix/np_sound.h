// The sound card page's own sounds (Settings > Audio), at the very end of what the device plays: the test tone, the clicks
// that measure the delay from the output back to the input, and the level the output starts at.
//
//   {"cmd":"tone","on":b,"type":"sine|sweep|pink|white|lr","hz":20..20000,"db":-60..0}: plays whether the song plays or not and
//     past every meter. Sweep: 20 Hz to 20 kHz every 8 s. lr: left and right in turn, 0.7 s each. Changes glide (20 ms).
//   {"cmd":"outlevel","level":0..1,"sec":0..60[,"from":0..1]}: the whole output glides to a level (a device that comes back
//     fades in, a new one starts quietly). At level 1 it touches no sample.
//   {"cmd":"roundtrip"}: CLICKS short chirps through the output; the input's callback keeps what comes back; roundtrip()
//     finds each of them again (normalised cross-correlation at the input's own rate) and answers the delay between the
//     two callbacks, the same clock a take is placed by.
//
// Everything runs on the device's threads through atomics: no lock, no allocation. Off, each part is one relaxed load.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

namespace al {
namespace np {

enum { TN_SINE = 0, TN_SWEEP, TN_PINK, TN_WHITE, TN_LR };
inline int toneType(const std::string& s) {
    static const char* N[] = {"sine", "sweep", "pink", "white", "lr"};
    for (int i = 0; i < 5; i++) if (s == N[i]) return i;
    return -1;
}

struct Tone {
    std::atomic<bool> on{false};
    std::atomic<int> type{TN_SINE};
    std::atomic<float> hz{447.f}, gain{.063f};
    std::atomic<bool> live{false};   // sounding, the fade out included

    void mix(float* L, float* R, int n, double rate) {   // the device's thread
        const bool want = on.load(std::memory_order_relaxed);
        if ((!want && !live.load(std::memory_order_relaxed)) || !(rate > 0)) return;
        if (!live.load(std::memory_order_relaxed)) { g = 0; ph = t = 0; f = hz.load(std::memory_order_relaxed); pl = 1; pr = 1; live = true; }
        const int ty = type.load(std::memory_order_relaxed);
        const double c = 1 - std::exp(-1 / (.02 * rate)), tg = want ? gain.load(std::memory_order_relaxed) : 0, fT = hz.load(std::memory_order_relaxed);
        for (int i = 0; i < n; i++) {
            g += (tg - g) * c;
            f += (fT - f) * c;
            double a = 0, b = 0;
            if (ty == TN_PINK || ty == TN_WHITE) { a = noise(0, ty); b = noise(1, ty); }
            else {
                const double hzNow = ty == TN_SWEEP ? 20 * std::pow(1000.0, std::fmod(t, 8.0) / 8) : f;
                a = b = std::sin(ph * 6.283185307179586);
                ph += hzNow / rate; if (ph >= 1) ph -= std::floor(ph);
            }
            const bool left = std::fmod(t, 1.4) < .7;
            pl += ((ty != TN_LR || left ? 1 : 0) - pl) * c * 4; pr += ((ty != TN_LR || !left ? 1 : 0) - pr) * c * 4;
            t += 1 / rate; if (t >= 5600) t -= 5600;   // a whole number of sweeps and of left-right turns
            L[i] += (float)(a * g * pl); R[i] += (float)(b * g * pr);
        }
        if (!want && g < 1e-6) live = false;
    }

private:
    double g = 0, ph = 0, t = 0, f = 447, pl = 1, pr = 1, k[2][7] = {};
    uint32_t seed = 0x2545f491u;
    double noise(int ch, int ty) {
        seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
        const double w = seed / 2147483648.0 - 1; double* b = k[ch];
        if (ty == TN_WHITE) return w * .5;
        b[0] = .99886 * b[0] + w * .0555179; b[1] = .99332 * b[1] + w * .0750759; b[2] = .969 * b[2] + w * .153852;   // Paul Kellet's pink filter
        b[3] = .8665 * b[3] + w * .3104856; b[4] = .55 * b[4] + w * .5329522; b[5] = -.7616 * b[5] - w * .016898;
        const double y = (b[0] + b[1] + b[2] + b[3] + b[4] + b[5] + b[6] + w * .5362) * .11;
        b[6] = w * .115926; return y;
    }
};

struct OutLevel {
    std::atomic<float> to{1.f}, from{-1.f}, sec{0.f};
    std::atomic<uint32_t> gen{0};
    std::atomic<float> now{1.f};
    void set(double level, double seconds, double start = -1) { to = (float)level; sec = (float)seconds; from = (float)start; gen.fetch_add(1, std::memory_order_release); }
    void apply(float* L, float* R, int n, double rate) {   // the device's thread
        const uint32_t q = gen.load(std::memory_order_acquire);
        if (q != seen) {
            seen = q; const double s = sec.load(), f = from.load(); tgt = to.load();
            if (f >= 0) cur = f;
            step = s > 0 && rate > 0 ? std::fabs(tgt - cur) / (s * rate) : 1;
        }
        if (cur == 1 && tgt == 1) return;
        for (int i = 0; i < n; i++) {
            if (cur < tgt) cur = std::min(tgt, cur + step); else if (cur > tgt) cur = std::max(tgt, cur - step);
            L[i] *= (float)cur; R[i] *= (float)cur;
        }
        now.store((float)cur, std::memory_order_relaxed);
    }

private:
    uint32_t seen = 0; double cur = 1, tgt = 1, step = 1;
};

struct RoundTrip {
    static constexpr int CLICKS = 6;
    static constexpr double FIRST = .4, EVERY = .45, WINDOW = .43, LEN = .008, SECONDS = 3.2;
    struct Result { bool ok = false; double ms = 0, spread = 0, level = 0; int found = 0; std::string why; };

    // the command thread; the streams are open. inCh: the input channel to listen to (-1 = all of them, added)
    void arm(double outRate, double inRate, int inCh) {
        disarm();
        oRate = outRate; iRate = inRate; ch = inCh; pulse = chirp(oRate); heard.assign((size_t)(SECONDS * iRate) + 1, 0.f);
        oPos = iPos = 0; oT0 = iT0 = INT64_MAX; finished = false;
        run.store(true);
    }
    void disarm() { run.store(false); while (busyOut.load() || busyIn.load()) std::this_thread::yield(); }
    bool done() const { return finished.load(std::memory_order_acquire); }

    void out(float* L, float* R, int n, int64_t ns) {   // the output's thread: only the clicks sound while it measures
        if (!run.load(std::memory_order_relaxed)) return;
        busyOut.store(true);
        if (run.load()) {
            oT0 = std::min(oT0, ns - (int64_t)(oPos * 1e9 / oRate));
            for (int i = 0; i < n; i++, oPos++) {
                float v = 0;
                for (int c = 0; c < CLICKS; c++) { const int64_t k = oPos - at(c, oRate); if (k >= 0 && k < (int64_t)pulse.size()) v = pulse[(size_t)k] * .35f; }
                L[i] = R[i] = v;
            }
        }
        busyOut.store(false);
    }
    void in(const float* const* x, int channels, int n, int64_t ns) {   // the input's thread
        if (!run.load(std::memory_order_relaxed)) return;
        busyIn.store(true);
        if (run.load()) {
            iT0 = std::min(iT0, ns - (int64_t)(iPos * 1e9 / iRate));
            for (int i = 0; i < n && iPos < (int64_t)heard.size(); i++, iPos++) {
                float v = 0;
                for (int c = 0; c < channels && c < 8; c++) if (ch < 0 || ch == c) v += x[c][i];
                heard[(size_t)iPos] = v;
            }
            if (iPos >= (int64_t)heard.size()) finished.store(true, std::memory_order_release);
        }
        busyIn.store(false);
    }
    // after disarm(): where each click came back
    Result measure() const {
        Result r;
        if (iT0 == INT64_MAX || iPos < (int64_t)(FIRST * iRate)) { r.why = "the input sent no sound"; return r; }
        if (oT0 == INT64_MAX) { r.why = "the output did not run"; return r; }
        const std::vector<float> p = chirp(iRate); const int64_t N = std::min<int64_t>(iPos, (int64_t)heard.size()), M = (int64_t)p.size();
        double pe = 0; for (float v : p) pe += v * v;
        for (int64_t i = 0; i < N; i++) r.level = std::max(r.level, (double)std::fabs(heard[(size_t)i]));
        std::vector<double> ms;
        for (int c = 0; c < CLICKS; c++) {
            const double sent = oT0 * 1e-9 + at(c, oRate) / oRate;                     // the callback clock, seconds
            const int64_t a = std::max<int64_t>(0, (int64_t)std::floor((sent - iT0 * 1e-9) * iRate)), b = std::min(N - M, a + (int64_t)(WINDOW * iRate));
            double best = 0; int64_t bi = -1; std::vector<double> q((size_t)std::max<int64_t>(0, b - a + 1));
            double e = 0; for (int64_t k = 0; k < M && a + k < N; k++) e += heard[(size_t)(a + k)] * (double)heard[(size_t)(a + k)];
            for (int64_t i = a; i <= b; i++) {
                double s = 0; for (int64_t k = 0; k < M; k++) s += heard[(size_t)(i + k)] * (double)p[(size_t)k];
                const double v = e > 1e-10 ? std::fabs(s) / std::sqrt(std::max(e, 1e-12) * pe) : 0;
                q[(size_t)(i - a)] = v; if (v > best) { best = v; bi = i; }
                e += (i + M < N ? heard[(size_t)(i + M)] * (double)heard[(size_t)(i + M)] : 0) - heard[(size_t)i] * (double)heard[(size_t)i];
            }
            if (bi < 0 || best < .35) continue;
            for (int64_t i = a; i < bi; i++) if (q[(size_t)(i - a)] > .8 * best) {      // an echo can be louder than the first arrival
                while (i < bi && q[(size_t)(i + 1 - a)] > q[(size_t)(i - a)]) i++;
                bi = i; break;
            }
            ms.push_back((iT0 * 1e-9 + bi / iRate - sent) * 1000);
        }
        if (r.level < 1e-4) { r.why = "the input is silent"; return r; }
        std::sort(ms.begin(), ms.end());
        if (ms.empty()) { r.why = "the clicks did not come back"; return r; }
        const double mid = ms[ms.size() / 2]; double sum = 0, lo = mid, hi = mid;
        for (double v : ms) if (std::fabs(v - mid) < 1.5) { sum += v; r.found++; lo = std::min(lo, v); hi = std::max(hi, v); }
        r.spread = hi - lo; r.ms = r.found ? sum / r.found : 0;
        r.ok = r.found >= 4; if (!r.ok) r.why = "the clicks came back at different times";
        return r;
    }

private:
    static int64_t at(int c, double rate) { return (int64_t)std::llround((FIRST + EVERY * c) * rate); }
    static std::vector<float> chirp(double rate) {   // 1.5 to 6 kHz in 8 ms, rounded off at both ends
        std::vector<float> p((size_t)(LEN * rate));
        for (size_t i = 0; i < p.size(); i++) {
            const double t = i / rate, w = .5 - .5 * std::cos(6.283185307179586 * i / (double)p.size());
            p[i] = (float)(w * std::sin(6.283185307179586 * (1500 * t + 4500 * t * t / (2 * LEN))));
        }
        return p;
    }
    std::atomic<bool> run{false}, busyOut{false}, busyIn{false};
public:
    std::atomic<bool> finished{false}, cancel{false}, working{false};
private:
    double oRate = 48000, iRate = 48000; int ch = -1;
    int64_t oPos = 0, iPos = 0, oT0 = INT64_MAX, iT0 = INT64_MAX;
    std::vector<float> pulse, heard;
};

}  // namespace np
}  // namespace al
