// The mix measurements (Mix check, task W1-E): what one offline pass of the mixer notes down about every track, so that no
// tool has to render tracks one by one. Header only: 421Thalamus fills it in the measuring export ('bounce' with
// "measure"), the app reads it back, the tests feed it by hand.
//
// Per track, after its devices and before its fader: the level of every device's output, loudness and peak over time, a
// spectrum over time (mid and side apart), and the low end as a slow mono wave (kick and bass). After the fader and the pan:
// loudness and peak over time, which is the track's share of the mix. "@master" is the mix itself.
#pragma once
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace al::mm {

constexpr int kBandsN = 40;                 // log-spaced
constexpr double kLoHz = 20, kHiHz = 20000;
constexpr double kPeakSec = 0.05, kPowSec = 0.1, kSpecSec = 0.25;
constexpr int kFft = 8192;
constexpr double kWaveRate = 12000, kWaveSec = 16;  // short passes keep the sound itself too (which tracks cancel each other)
constexpr double kLowRate = 1000;           // the low wave's frames per second (about: the rate over a whole number)
inline double bandHz(double i) { return kLoHz * std::pow(kHiHz / kLoHz, i / kBandsN); }   // i = 0..kBandsN: the edges
inline float toDb(double power) { return power > 1e-14 ? (float)(10 * std::log10(power)) : -140.f; }

struct Slot {                               // one point in the device chain
    std::string id, type;                   // the device's id and type; the first slot is the way into the devices ("", "in")
    float peak = 0;                         // linear
    double power = 0;                       // mean square (left + right) / 2
};
struct Track {
    std::string id;
    std::vector<Slot> slots;                // [0] = into the devices, then after each device that is on
    std::vector<float> peak;                // per kPeakSec: sample peak, before the fader (linear)
    std::vector<float> out;                 // per kPeakSec: sample peak, after fader and pan
    std::vector<float> pow, powOut;         // per kPowSec: K-weighted power, left + right (loudness = -0.691 + 10 log10)
    std::vector<float> mid, side;           // per kSpecSec x kBandsN: dB per band, before the fader
    std::vector<int16_t> low;               // the wave below about 200 Hz, mono, before the fader; 16384 = 1.0
    double lowRate = kLowRate;
    std::vector<int16_t> wave;              // short passes only: the sound after fader and pan, left right left right; 16384 = 1.0
    double waveRate = kWaveRate;
    int specs() const { return (int)(mid.size() / kBandsN); }
};
struct Result {
    double seconds = 0, rate = 0;
    std::vector<Track> tracks;              // "@master" last
    const Track* find(const std::string& id) const { for (auto& t : tracks) if (t.id == id) return &t; return nullptr; }
};

// ---- the readings
struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    double run(double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
};
inline Biquad kShelf(double sr) {           // BS.1770, any rate
    const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196, K = std::tan(M_PI * f0 / sr);
    const double Vh = std::pow(10, G / 20), Vb = std::pow(Vh, 0.4996667741545416), a0 = 1 + K / Q + K * K;
    Biquad b; b.b0 = (Vh + Vb * K / Q + K * K) / a0; b.b1 = 2 * (K * K - Vh) / a0; b.b2 = (Vh - Vb * K / Q + K * K) / a0;
    b.a1 = 2 * (K * K - 1) / a0; b.a2 = (1 - K / Q + K * K) / a0; return b;
}
inline Biquad kHigh(double sr) {
    const double f0 = 38.13547087602444, Q = 0.5003270373238773, K = std::tan(M_PI * f0 / sr), a0 = 1 + K / Q + K * K;
    Biquad b; b.b0 = 1; b.b1 = -2; b.b2 = 1; b.a1 = 2 * (K * K - 1) / a0; b.a2 = (1 - K / Q + K * K) / a0; return b;
}
inline Biquad lowPass(double sr, double f0, double Q) {
    const double w = 2 * M_PI * f0 / sr, c = std::cos(w), al = std::sin(w) / (2 * Q), a0 = 1 + al;
    Biquad b; b.b0 = b.b2 = (1 - c) / 2 / a0; b.b1 = (1 - c) / a0; b.a1 = -2 * c / a0; b.a2 = (1 - al) / a0; return b;
}

// loudness (LUFS) of a run of power blocks [from, to) as BS.1770 gates it: 400 ms windows, -70 and -10 LU gates
inline double lufs(const std::vector<float>& pow, size_t from = 0, size_t to = (size_t)-1) {
    to = std::min(to, pow.size());
    if (from >= to) return -120;
    auto L = [](double p) { return -0.691 + 10 * std::log10(std::max(p, 1e-12)); };
    std::vector<double> z;
    if (to - from < 4) { double s = 0; for (size_t i = from; i < to; i++) s += pow[i]; z.push_back(s / (double)(to - from)); }
    else for (size_t i = from; i + 4 <= to; i++) z.push_back(((double)pow[i] + pow[i + 1] + pow[i + 2] + pow[i + 3]) / 4);
    double s = 0; int c = 0;
    for (double p : z) if (L(p) > -70) { s += p; c++; }
    if (!c) return -120;
    const double rel = L(s / c) - 10; s = 0; c = 0;
    for (double p : z) if (L(p) > -70 && L(p) > rel) { s += p; c++; }
    return c ? L(s / c) : -120;
}

// one spectrum's plan (tables), shared by every track of a pass
struct Fft {
    std::vector<std::complex<float>> tw; std::vector<uint32_t> rev; std::vector<float> win;
    double norm = 1;
    std::vector<int> bin0, bin1;            // the bins of each band
    explicit Fft(double sr) : tw(kFft / 2), rev(kFft), win(kFft), bin0(kBandsN), bin1(kBandsN) {
        double w2 = 0;
        for (int i = 0; i < kFft / 2; i++) tw[i] = std::polar(1.f, (float)(-2 * M_PI * i / kFft));
        int bits = 0; while ((1 << bits) < kFft) bits++;
        for (uint32_t i = 0; i < (uint32_t)kFft; i++) { uint32_t r = 0; for (int b = 0; b < bits; b++) if (i & (1u << b)) r |= 1u << (bits - 1 - b); rev[i] = r; }
        for (int i = 0; i < kFft; i++) { win[i] = (float)(0.5 - 0.5 * std::cos(2 * M_PI * i / kFft)); w2 += (double)win[i] * win[i]; }
        norm = 2.0 / (w2 * kFft);           // a band's sum is the mean square of what lies in it
        for (int b = 0; b < kBandsN; b++) {
            bin0[b] = std::max(1, (int)std::ceil(bandHz(b) * kFft / sr - 0.5));
            bin1[b] = std::min(kFft / 2 - 1, (int)std::ceil(bandHz(b + 1) * kFft / sr - 0.5) - 1);
        }
    }
    void run(std::vector<std::complex<float>>& x) const {
        for (int i = 0; i < kFft; i++) if ((uint32_t)i < rev[i]) std::swap(x[i], x[rev[i]]);
        for (int len = 2; len <= kFft; len <<= 1) {
            const int h = len / 2, st = kFft / len;
            for (int i = 0; i < kFft; i += len) for (int k = 0; k < h; k++) {
                const std::complex<float> t = tw[k * st], v = x[i + k + h], u = x[i + k];
                const std::complex<float> m(v.real() * t.real() - v.imag() * t.imag(), v.real() * t.imag() + v.imag() * t.real());
                x[i + k] = u + m; x[i + k + h] = u - m;
            }
        }
    }
};

// Collects one track. pre() takes the sound before the fader, post() after it, both in blocks of any size, every sample once.
class Meter {
public:
    // `secs`: how long the pass is. Up to 3 s the sound is kept as it is, up to 40 s its first kWaveSec at about kWaveRate
    Meter(std::string id, double sr, std::shared_ptr<const Fft> fft, double secs = 0) : fSr(sr), fFft(std::move(fft)), fX(kFft) {
        t.id = std::move(id);
        nPk = std::max(1, (int)std::lround(sr * kPeakSec)); nPw = std::max(1, (int)std::lround(sr * kPowSec)); nSp = std::max(1, (int)std::lround(sr * kSpecSec));
        dec = std::max(1, (int)std::lround(sr / kLowRate)); t.lowRate = sr / dec;
        for (auto& c : k) { c[0] = kShelf(sr); c[1] = kHigh(sr); }
        lp[0] = lowPass(sr, 200, 0.5412); lp[1] = lowPass(sr, 200, 1.3066);
        rM.resize(kFft); rS.resize(kFft);
        if (secs > 0 && secs <= 40) {
            decW = secs <= 3 ? 1 : std::max(1, (int)std::lround(sr / kWaveRate)); t.waveRate = sr / decW; maxW = (size_t)(kWaveSec * t.waveRate) * 2;
            for (auto& c : wl) { c[0] = lowPass(sr, t.waveRate * .4, 0.5412); c[1] = lowPass(sr, t.waveRate * .4, 1.3066); }
        }
    }
    Track t;
    void pre(const float* L, const float* R, int n) {
        for (int i = 0; i < n; i++) {
            const float l = fin(L[i]), r = fin(R[i]);
            pk = std::max(pk, std::max(std::fabs(l), std::fabs(r)));
            if (++cPk == nPk) { t.peak.push_back(pk); pk = 0; cPk = 0; }
            pw += weigh(0, l) + weigh(1, r);
            if (++cPw == nPw) { t.pow.push_back((float)(pw / nPw)); pw = 0; cPw = 0; }
            const float m = (l + r) * .5f, s = (l - r) * .5f;
            rM[at] = m; rS[at] = s; at = (at + 1) & (kFft - 1); loud = std::max(loud, std::max(std::fabs(m), std::fabs(s)));
            if (++cSp == nSp) { spectrum(); cSp = 0; }
            const double y = lp[1].run(lp[0].run(m));
            if (++cLo == dec) { cLo = 0; t.low.push_back((int16_t)std::lround(std::clamp(y, -1.99, 1.99) * 16384)); }
        }
    }
    void post(const float* L, const float* R, int n) {
        for (int i = 0; i < n; i++) {
            const float l = fin(L[i]), r = fin(R[i]);
            pkO = std::max(pkO, std::max(std::fabs(l), std::fabs(r)));
            if (++cPkO == nPk) { t.out.push_back(pkO); pkO = 0; cPkO = 0; }
            pwO += weigh(2, l) + weigh(3, r);
            if (++cPwO == nPw) { t.powOut.push_back((float)(pwO / nPw)); pwO = 0; cPwO = 0; }
            if (t.wave.size() < maxW) {
                double a = l, b = r;
                if (decW > 1) { a = wl[0][1].run(wl[0][0].run(a)); b = wl[1][1].run(wl[1][0].run(b)); }
                if (++cW == decW) { cW = 0; for (double v : {a, b}) t.wave.push_back((int16_t)std::lround(std::clamp(v, -1.99, 1.99) * 16384)); }
            }
        }
    }
    // the sound at a point of the chain (0 = into the devices, k = after slot k - 1)
    void slot(size_t i, const float* L, const float* R, int n) {
        if (i >= t.slots.size()) return;
        Slot& s = t.slots[i]; float p = s.peak; double e = 0;
        for (int j = 0; j < n; j++) { const float l = fin(L[j]), r = fin(R[j]); p = std::max(p, std::max(std::fabs(l), std::fabs(r))); e += (double)l * l + (double)r * r; }
        s.peak = p; s.power += e / 2; if (i == 0) nSlot += n;
    }
    // the last, unfinished blocks count too (a loop is rarely a whole number of them)
    Track& finish() {
        if (cPk > nPk / 4) t.peak.push_back(pk);
        if (cPkO > nPk / 4) t.out.push_back(pkO);
        if (cPw > nPw / 2) t.pow.push_back((float)(pw / cPw));
        if (cPwO > nPw / 2) t.powOut.push_back((float)(pwO / cPwO));
        if (cSp > nSp / 2 || (t.mid.empty() && cSp)) spectrum();
        for (auto& s : t.slots) s.power /= (double)std::max<long long>(1, nSlot);
        return t;
    }

private:
    static float fin(float v) { return std::isfinite(v) ? v : 0.f; }
    double weigh(int c, float x) { if (x == 0.f && quiet(k[c][0]) && quiet(k[c][1])) return 0; const double y = k[c][1].run(k[c][0].run(x)); return y * y; }
    static bool quiet(Biquad& b) { if (std::fabs(b.z1) + std::fabs(b.z2) > 1e-9) return false; b.z1 = b.z2 = 0; return true; }
    void spectrum() {
        const size_t o = t.mid.size(); t.mid.resize(o + kBandsN, -140.f); t.side.resize(o + kBandsN, -140.f);
        const bool sound = loud > 1e-6f || held > 0; held = loud > 1e-6f ? 1 + kFft / nSp : std::max(0, held - 1); loud = 0;
        if (!sound) return;                 // silence costs no transform
        for (int i = 0; i < kFft; i++) { const int j = (at + i) & (kFft - 1); fX[i] = {rM[j] * fFft->win[i], rS[j] * fFft->win[i]}; }
        fFft->run(fX);                      // both real waves in one transform
        double eM[kBandsN], eS[kBandsN];
        auto bin = [&](int q, double& m, double& s) {
            const std::complex<float> a = fX[q], b = std::conj(fX[kFft - q]);
            m += std::norm((a + b) * .5f); s += std::norm((a - b) * .5f);
        };
        for (int b = 0; b < kBandsN; b++) {
            eM[b] = eS[b] = 0;
            if (bandHz(b + 1) > fSr / 2) continue;   // above what the rate can hold
            for (int q = fFft->bin0[b]; q <= fFft->bin1[b]; q++) bin(q, eM[b], eS[b]);
            if (fFft->bin1[b] < fFft->bin0[b]) {   // a band narrower than a bin: its share of the bin it lies in
                const double c = std::sqrt(bandHz(b) * bandHz(b + 1)) * kFft / fSr, w = (bandHz(b + 1) - bandHz(b)) * kFft / fSr;
                bin(std::max(1, (int)std::lround(c)), eM[b], eS[b]); eM[b] *= w; eS[b] *= w;
            }
            t.mid[o + b] = toDb(eM[b] * fFft->norm); t.side[o + b] = toDb(eS[b] * fFft->norm);
        }
    }
    double fSr; std::shared_ptr<const Fft> fFft; std::vector<std::complex<float>> fX;
    std::vector<float> rM, rS; int at = 0, held = 0; float loud = 0;
    Biquad k[4][2], lp[2], wl[2][2]; int decW = 1, cW = 0; size_t maxW = 0;
    int nPk, nPw, nSp, dec, cPk = 0, cPw = 0, cSp = 0, cLo = 0, cPkO = 0, cPwO = 0;
    float pk = 0, pkO = 0; double pw = 0, pwO = 0; long long nSlot = 0;
};

// ---- the file between the engine and the app (made and read by the same program: no byte order to care for)
constexpr char kMagic[8] = {'F', 'N', 'M', 'I', 'X', 'M', '0', '2'};
inline bool write(const std::string& path, const Result& r) {
    FILE* f = std::fopen(path.c_str(), "wb"); if (!f) return false;
    bool ok = std::fwrite(kMagic, 1, 8, f) == 8;
    auto raw = [&](const void* p, size_t n) { ok = ok && (!n || std::fwrite(p, 1, n, f) == n); };
    auto u = [&](uint64_t v) { raw(&v, 8); };
    auto str = [&](const std::string& s) { u(s.size()); raw(s.data(), s.size()); };
    auto vec = [&](const auto& v) { u(v.size()); raw(v.data(), v.size() * sizeof v[0]); };
    raw(&r.seconds, 8); raw(&r.rate, 8); u(r.tracks.size());
    for (auto& t : r.tracks) {
        str(t.id); u(t.slots.size());
        for (auto& s : t.slots) { str(s.id); str(s.type); raw(&s.peak, 4); raw(&s.power, 8); }
        vec(t.peak); vec(t.out); vec(t.pow); vec(t.powOut); vec(t.mid); vec(t.side); vec(t.low); raw(&t.lowRate, 8); vec(t.wave); raw(&t.waveRate, 8);
    }
    return std::fclose(f) == 0 && ok;
}
inline bool read(const std::string& path, Result& r) {
    FILE* f = std::fopen(path.c_str(), "rb"); if (!f) return false;
    std::fseek(f, 0, SEEK_END); const uint64_t size = (uint64_t)std::max(0L, std::ftell(f)); std::fseek(f, 0, SEEK_SET);
    char m[8]; bool ok = std::fread(m, 1, 8, f) == 8 && !std::memcmp(m, kMagic, 8);
    auto raw = [&](void* p, size_t n) { ok = ok && (!n || std::fread(p, 1, n, f) == n); };
    auto u = [&](uint64_t each) { uint64_t v = 0; raw(&v, 8); if (!ok || v > size / each) { ok = false; v = 0; } return v; };   // no count larger than the file
    auto str = [&](std::string& s) { s.resize(u(1)); raw(s.data(), s.size()); };
    auto vec = [&](auto& v) { v.resize(u(sizeof v[0])); raw(v.data(), v.size() * sizeof v[0]); };
    r = Result(); raw(&r.seconds, 8); raw(&r.rate, 8); r.tracks.resize(u(8));
    for (auto& t : r.tracks) {
        if (!ok) break;
        str(t.id); t.slots.resize(u(8));
        for (auto& s : t.slots) { str(s.id); str(s.type); raw(&s.peak, 4); raw(&s.power, 8); }
        vec(t.peak); vec(t.out); vec(t.pow); vec(t.powOut); vec(t.mid); vec(t.side); vec(t.low); raw(&t.lowRate, 8); vec(t.wave); raw(&t.waveRate, 8);
    }
    std::fclose(f); if (!ok) r = Result(); return ok;
}

}  // namespace al::mm
