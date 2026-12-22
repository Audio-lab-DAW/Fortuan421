// task NB FX run 41 (3 Dec): Fractal ('crk', the pulse-pattern effect; index.html crkCore + CrkFx, v0.191 task P) in the
// native engine. A repeating row of short pulses (one level per step) chops the sound: slow it is a gate, stutter or pump in
// time with the song, fast (up to 4 kHz) the pulse row becomes a tone of its own. The chopping is free of aliasing as in
// the web version: the pulses are band-limited steps and corners (BLEP / BLAMP from one Kaiser-windowed sinc, 32 taps a
// side) and the chopping runs at twice the rate between two 91-tap half-band filters (45 frames of latency, which the
// page's fxLat already reports for delay compensation; at Mix 0 the sound passes untouched and without delay).
// After the chop: a six-stage phaser per side and the 3D depth (one side a little later). Settings changes enter as one
// band-limited jump; Mix and Phaser glide (5 ms); a jump in the song position (loop, locate) restarts the pattern
// cleanly. Ported from the app's own code (no third-party code). The instrument version ('crki') is lane J's.
#pragma once
#include <cmath>
#include <cstdint>
#include <vector>
#include "device.h"
#include "../../dsp/al_dsp.h"

namespace al {
namespace crk {

constexpr int W = 32, QS = 256, TW = 2 * W * QS + 1, HN = 91, HK = 45, LAT = HK;
constexpr double TAU = 6.283185307179586, PI = 3.141592653589793;

struct Tables {
    std::vector<double> S1, S2; double H[HN]; double HE[46];
    static double i0(double x) { double s = 1, t = 1; for (int k = 1; k < 60; k++) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; if (t < 1e-18 * s) break; } return s; }
    Tables() : S1(TW + 1, 0.0), S2(TW + 1, 0.0) {
        { const double fc = .455, be = 10, ib = i0(be); std::vector<double> K(TW);
          for (int i = 0; i < TW; i++) { const double d = (double)i / QS - W, r = d / W, w = i0(be * std::sqrt(std::max(0.0, 1 - r * r))) / ib;
              K[i] = (std::fabs(d) < 1e-12 ? 2 * fc : std::sin(TAU * fc * d) / (PI * d)) * w; }
          double a = 0; for (int i = 1; i < TW; i++) { a += (K[i - 1] + K[i]) * .5 / QS; S1[i] = a; } for (int i = 0; i < TW; i++) S1[i] /= a;
          double b = 0; for (int i = 1; i < TW; i++) { b += (S1[i - 1] + S1[i]) * .5 / QS; S2[i] = b; }
          const double e = (S2[TW - 1] - W) / (2 * W); for (int i = 0; i < TW; i++) S2[i] -= e * ((double)i / QS);
          S1[TW] = S1[TW - 1]; S2[TW] = S2[TW - 1]; }
        { const double be = 9.6, ib = i0(be);
          for (int q = 0; q < HN; q++) { const int n = q - HK; const double r = (double)n / HK, w = i0(be * std::sqrt(std::max(0.0, 1 - r * r))) / ib;
              H[q] = (n == 0 ? .5 : std::sin(PI * n / 2) / (PI * n)) * w; }
          double s = 0; for (double v : H) s += v; for (double& v : H) v /= s;
          for (int r = 0; r < 46; r++) HE[r] = H[2 * r]; }
    }
    static const Tables& get() { static const Tables t; return t; }
    double r1(double d) const { if (d <= -W || d >= W) return 0; const double x = (d + W) * QS; const int i = (int)x; const double f = x - i; return S1[i] + (S1[i + 1] - S1[i]) * f - (d >= 0 ? 1 : 0); }
    double r2(double d) const { if (d <= -W || d >= W) return 0; const double x = (d + W) * QS; const int i = (int)x; const double f = x - i; return S2[i] + (S2[i + 1] - S2[i]) * f - (d > 0 ? d : 0); }
};

struct Up {   // one base sample in, two out
    double x[128] = {0}; int p = 0;
    void push(double v, double* o) { const Tables& T = Tables::get(); p = (p + 1) & 127; x[p] = v; double s = 0; for (int r = 0; r < 46; r++) s += T.HE[r] * x[(p - r) & 127]; o[0] = 2 * s; o[1] = x[(p - 22) & 127]; }
};
struct Down {  // two in (even, odd), one out
    double y[256] = {0}; int p = 0;
    double push(double ye, double yo) { const Tables& T = Tables::get(); int q = (p + 1) & 255; y[q] = ye; q = (q + 1) & 255; y[q] = yo; p = q; const int e = (q - 1) & 255;
        double s = T.H[HK] * y[(e - HK) & 255]; for (int r = 0; r < 46; r++) s += T.HE[r] * y[(e - 2 * r) & 255]; return s; }
};

inline double rnd(int seed, int64_t k, int c) {   // Math.imul hash of crkCore
    uint32_t h = (uint32_t)k * 0x9E3779B1u ^ (uint32_t)seed * 0x85EBCA77u ^ (uint32_t)c * 0xC2B2AE3Du;
    h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15; h *= 0x846ca68bu; h ^= h >> 16; return h / 4294967296.0;
}
inline double sm(double x) { return x <= 0 ? 0 : x >= 1 ? 1 : x * x * (3 - 2 * x); }
inline double Pf(double u, double m) { return (1 - m) * u + m * (.5 - .5 * std::cos(PI * u)); }

struct PatP { int n = 3; double lv[8] = {0}; double d = .45, sh = .15, sw = 0, rl = 0, rt = 0; int seed = 1, md = 0; double spr = 0, esS = 0;
    // task CPD (6 Dec 2026): a pattern drawn with the pen has its own length dd and shape hh per step (index.html crkPD); cd false: Length and Shape for all
    bool cd = false; double dd[8] = {0}, hh[8] = {0};
    // task CPD 2: a freehand drawing (index.html crkPD, "fd": 128 levels as hex) resampled to 32 points per step; nw 0: none
    int nw = 0; double fw[256] = {0}; };
struct Pulse { int64_t k = INT64_MIN; int j = 0; double s = 0, lv = 0, gl = 1, gr = 1, gap = 1, L = 0, e = 0, ef = 0, R = 0, a = 1, evd = -1; double ev[99]; int nev = 0; };   // 99: a drawn step has up to 32 corners

// task CPD 2: the freehand drawing "fd" (128 levels 0..100 as two hex digits each) as nw = 32 n points; the same sums as crkFdA / crkPD
inline int fdDecode(const std::string& s, int n, double* fw) {
    if (s.size() != 256 || n < 1 || n > 8) return 0; double A[128];
    for (int i = 0; i < 128; i++) { int v = 0; for (int c = 0; c < 2; c++) { const char ch = s[2 * i + c]; const int d = ch >= '0' && ch <= '9' ? ch - '0' : ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : ch >= 'A' && ch <= 'F' ? ch - 'A' + 10 : -1; if (d < 0) return 0; v = v * 16 + d; }
        A[i] = std::min(100, v) / 100.0; }
    const int N = 32 * n; for (int m = 0; m < N; m++) { const double u = (double)m * 128 / (double)(32 * n); const int i = (int)std::floor(u); const double f = u - i; fw[m] = A[i % 128] * (1 - f) + A[(i + 1) % 128] * f; }
    return N;
}

struct Pat {
    PatP P; Pulse c[64]; int64_t lastK = INT64_MIN;
    void clear() { for (auto& q : c) q.k = INT64_MIN; lastK = INT64_MIN; }
    void base(int64_t k, Pulse& q) const {
        const int n = P.n; const int j = (int)(((k % n) + n) % n);
        q.k = k; q.j = j; q.s = P.nw ? (double)k : (double)k + ((k & 1) ? P.sw / 3 : 0) + P.rt * .3 * (2 * rnd(P.seed, k, 2) - 1);
        q.lv = P.nw ? 1 : P.lv[j] * (1 - P.rl * rnd(P.seed, k, 1)); q.gl = q.gr = 1; q.gap = 1; q.evd = -1; q.nev = 0;
        if (P.spr > 0 && n > 1) { const double side = (j & 1) ? 1 : -1, w = .5 + .5 * ((double)(j >> 1) / std::max(1, (n - 1) >> 1)), pn = P.spr * side * w, a = (pn + 1) * PI / 4;
            q.gl = std::cos(a) * std::sqrt(2.0); q.gr = std::sin(a) * std::sqrt(2.0); }
    }
    Pulse& get(int64_t k) {
        Pulse& q = c[(uint64_t)k & 63];
        if (q.k == k) return q;
        base(k, q); Pulse nx; base(k + 1, nx); q.gap = std::max(.02, nx.s - q.s);
        const double es = P.esS, D = P.cd ? P.dd[q.j] : P.d, SH = P.cd ? P.hh[q.j] : P.sh;   // task CPD: per step when drawn
        if (P.nw) { q.L = 1; q.e = 0; }   // task CPD 2: a drawn round
        else if (P.md == 0) { const double L = std::max(1e-6, std::min(D, 1.0) * q.gap); double e = std::max(SH * L / 2, es); if (e > L / 2) e = L / 2; q.L = L; q.e = e; }
        else { const double L = std::max(1e-6, D * q.gap); double ef = std::max(es, 0.0); if (ef > L * .5) ef = L * .5; q.L = L; q.ef = ef; q.R = std::max(1e-6, L - ef); q.a = 1 + 5 * SH; }
        return q;
    }
    Pulse& at0(double ph) { const int64_t k0 = (int64_t)std::floor(ph); for (int64_t k = k0 + 1; k >= k0 - 2; k--) { Pulse& q = get(k); if (q.s <= ph) return q; } return get(k0 - 2); }
    Pulse& at(double ph) {
        if (lastK != INT64_MIN) { Pulse& l = get(lastK); if (l.s <= ph && get(lastK + 1).s > ph) return get(lastK); }
        Pulse& q = at0(ph); lastK = q.k; return q;
    }
    double prevEnd(const Pulse& q) { Pulse& p = get(q.k - 1); const double x = p.gap; if (x >= p.ef + p.R) return p.lv; const double u = (x - p.ef) / p.R; return u < 0 ? 0 : p.lv * (1 - std::pow(1 - u, p.a)); }
    double val(Pulse& q, double ph, double dps) {
        const double s = q.s;
        if (P.nw) { const int64_t N = P.nw; const double u = (q.j + (ph - s)) * 32; const int64_t i = (int64_t)std::floor(u); const double f = u - (double)i;   // task CPD 2
            const double a = P.fw[((i % N) + N) % N], b = P.fw[(((i + 1) % N) + N) % N]; return a + (b - a) * f; }
        if (P.md == 0) { const double L = q.L, e = q.e; if (ph < s || ph >= s + L) return 0; if (e <= 0) return q.lv; const double m = sm((e / dps - 16) / 48);
            if (ph < s + e) return q.lv * Pf((ph - s) / e, m); if (ph >= s + (L - e)) return q.lv * Pf((L - (ph - s)) / e, m); return q.lv; }
        if (ph < s) return 0;
        if (ph < s + q.ef) { const int64_t k = q.k; const double pv = prevEnd(q); Pulse& qq = get(k); return pv * (1 - (ph - s) / qq.ef); }
        if (ph >= s + (q.ef + q.R)) return q.lv;
        const double u = (ph - s - q.ef) / q.R; return q.lv * (1 - std::pow(1 - u, q.a));
    }
    // the events of pulse k (jumps dv and slope changes ds), cached per steps-per-sample
    Pulse& evs(int64_t k, double dps) {
        Pulse& q0 = get(k); if (q0.evd == dps) return q0;
        double o[99]; int n = 0;
        if (P.nw) { const int N = P.nw, b = q0.j * 32; for (int m = 0; m < 32; m++) { const int i = b + m; const double v = P.fw[i % N], sa = (P.fw[(i + 1) % N] - v) * 32, sb = (v - P.fw[(i - 1 + N) % N]) * 32, ds = sa - sb;   // task CPD 2: the drawing's corners
            if (ds != 0) { o[n++] = m / 32.0; o[n++] = 0; o[n++] = ds; } } }
        else if (P.md == 0) { const double L = q0.L, e = q0.e, lv = q0.lv;
            if (e / dps < .01) { const double t[6] = {0, lv, 0, L, -lv, 0}; for (double v : t) o[n++] = v; }
            else { const double m = sm((e / dps - 16) / 48), s = lv * (1 - m) / e; const double t[12] = {0, 0, s, e, 0, -s, L - e, 0, -s, L, 0, s}; for (double v : t) o[n++] = v; } }
        else {
            const Pulse qc = q0; Pulse& p = get(k - 1); const Pulse pc = p;
            const double pv = prevEnd(qc);
            double ps = 0; { const double x = pc.gap; if (!(x < pc.ef || x >= pc.ef + pc.R)) { const double u = (x - pc.ef) / pc.R; ps = pc.lv * pc.a * std::pow(1 - u, pc.a - 1) / pc.R; } }
            const double up = qc.lv * qc.a / qc.R;
            if (qc.ef / dps < .01) { o[n++] = 0; o[n++] = -pv; o[n++] = up - ps; }
            else { o[n++] = 0; o[n++] = 0; o[n++] = -pv / qc.ef - ps; o[n++] = qc.ef; o[n++] = 0; o[n++] = up + pv / qc.ef; }
            if (qc.a == 1) { o[n++] = qc.ef + qc.R; o[n++] = 0; o[n++] = -qc.lv / qc.R; }
        }
        Pulse& q = get(k); for (int i = 0; i < n; i++) q.ev[i] = o[i]; q.nev = n; q.evd = dps; return q;
    }
};

struct Gate {
    double L[128] = {0}, R[128] = {0}; int64_t j = 0; bool hasPp = false; double pp = 0, lvL = 0, lvR = 0; Pat Pt;
    void set(const PatP& P) { const double es = Pt.P.esS; Pt.P = P; Pt.P.esS = es; Pt.clear(); }
    void add(double te, double dvl, double dvr, double dsl, double dsr) {
        const Tables& T = Tables::get(); const int64_t a = (int64_t)std::ceil(te - W), b = (int64_t)std::floor(te + W);
        for (int64_t n = a; n <= b; n++) { const double d = (double)n - te, x = (dvl != 0 || dvr != 0) ? T.r1(d) : 0, y = (dsl != 0 || dsr != 0) ? T.r2(d) : 0;
            L[(uint64_t)n & 127] += dvl * x + dsl * y; R[(uint64_t)n & 127] += dvr * x + dsr * y; }
    }
    void step(double ph, double dph, double* out, bool jump, bool soft) {
        const int64_t jj = ++j; const double dd = dph > 0 ? dph : 1e-6;
        if (soft && !jump && hasPp) { Pulse& q = Pt.at(pp); const double gl = q.gl, gr = q.gr, v = Pt.val(q, pp, dd), dl = v * gl - lvL, dr = v * gr - lvR; if (dl != 0 || dr != 0) add((double)jj - .5, dl, dr, 0, 0); }
        if (hasPp && !jump && dph > 0) {
            const double a = pp; int64_t k = Pt.at(a).k;
            for (int guard = 0; guard < 64; guard++) {
                Pulse& q = Pt.evs(k, dph); const double qs = q.s, gl = q.gl, gr = q.gr; double ev[99]; const int ne = q.nev; for (int i = 0; i < ne; i++) ev[i] = q.ev[i];
                for (int i = 0; i < ne; i += 3) { const double x = qs + ev[i]; if (x > a && x <= ph) { const double te = (double)jj - 1 + (x - a) / (ph - a), dv = ev[i + 1], ds = ev[i + 2] * dph; add(te, dv * gl, dv * gr, ds * gl, ds * gr); } }
                if (Pt.get(k + 1).s > ph) break; k++;
            }
        }
        Pulse& q = Pt.at(ph); const double gl = q.gl, gr = q.gr; const double v = Pt.val(q, ph, dd), vl = v * gl, vr = v * gr;
        if (jump && hasPp) { const double dl = vl - lvL, dr = vr - lvR; if (dl != 0 || dr != 0) add((double)jj - .5, dl, dr, 0, 0); }
        L[(uint64_t)jj & 127] += vl; R[(uint64_t)jj & 127] += vr; lvL = vl; lvR = vr; pp = ph; hasPp = true;
        const uint64_t o = (uint64_t)(jj - W - 1) & 127; out[0] = L[o]; out[1] = R[o]; L[o] = 0; R[o] = 0;
    }
};

// speed: 0..60 note lengths (1/1 to 1/64), 60..100 smoothly in Hz up to 4 kHz
inline void rate(double spd, double bpm, bool& sy, double& hz) {
    static const double B[12] = {4, 2, 4.0 / 3, 1, 2.0 / 3, .5, 1.0 / 3, .25, 1.0 / 6, .125, 1.0 / 12, .0625};
    if (spd < 60) { const int i = std::max(0, std::min(11, (int)std::floor(spd / 5))); sy = true; hz = bpm / 60 / B[i]; return; }
    const double r64 = bpm * 16 / 60; sy = false; hz = r64 * std::pow(4000 / r64, std::min(1.0, (spd - 60) / 40));
}

struct Ph {   // six first-order all-passes per side, 180 Hz to 5 kHz, the sides a quarter turn apart
    double z[12] = {0}, fb[2] = {0, 0}, a[2] = {0, 0};
    void co(double phr, double t, double sr) { for (int c = 0; c < 2; c++) { const double u = .5 + .5 * std::sin(TAU * phr * t + c * 1.5707963267948966), f = 180 * std::pow(5000 / 180.0, u), k = std::tan(PI * std::min(f, .45 * sr) / sr); a[c] = (k - 1) / (k + 1); } }
    double run(double x, int c, double f) { const double A = a[c]; const int o = c * 6; double y = x + fb[c] * f; for (int s = 0; s < 6; s++) { const double v = A * y + z[o + s]; z[o + s] = y - A * v; y = v; } fb[c] = y; return (x + y) * .5; }
};

struct Fractal : Processor {
    RenderContext& c;
    Gate G; Up up[2]; Down dn[2]; Ph ps; double hd[2048] = {0}; int hw = 0; double dl[2][64] = {{0}}; int dw = 0;
    bool idle = true, pinit = false, haveP = false, phNull = true; int jmp = 1; double ph = 0, dph = 0, hzG = -1, rhz = -1;
    // the settings (crkBase)
    bool sy = true; double hz = 2, mix = 1, smS = .0006, pha = 0, phr = .3, phf = .4, dep = 0, t0 = 0; PatP pat;
    dsp::Smoother mixS, phaS; int64_t lastF = INT64_MIN; std::string key;
    explicit Fractal(RenderContext& cx) : c(cx) { mixS.setTime(5, cx.sampleRate); phaS.setTime(5, cx.sampleRate); }
    double G_(const char* k, double d) const { const JValue& v = p.at(k); if (v.t == JValue::Null) return d; if (v.t == JValue::String && v.s.empty()) return d; const double x = Params::toNumber(v); return std::isfinite(x) ? x : d; }
    void readP() {
        static const double LD[8] = {35, 100, 65, 100, 50, 100, 75, 100};
        const double bpm = double(c.bpm) > 0 ? double(c.bpm) : 120;
        PatP P; P.n = (int)std::lround(dsp::clampd(G_("ns", 3), 2, 8));
        for (int i = 0; i < 8; i++) { char k[4] = {'l', (char)('1' + i), 0, 0}; P.lv[i] = dsp::clampd(G_(k, LD[i]) / 100, 0, 1); }
        P.d = dsp::clampd(G_("len", 45) / 100, .02, 1); P.sh = dsp::clampd(G_("shp", 15) / 100, 0, 1); P.sw = G_("sw", 0) / 100; P.rl = G_("rl", 0) / 100; P.rt = G_("rt", 0) / 100;
        P.seed = (int)std::lround(G_("seed", 1)); P.md = p.is("md", "s") ? 1 : 0; P.spr = G_("spr", 0) / 100;
        P.cd = std::lround(G_("cd", 0)) == 1;   // task CPD: the drawn lengths and shapes (d1..d8, h1..h8), only with cd 1
        if (P.cd) for (int i = 0; i < 8; i++) { char kd[4] = {'d', (char)('1' + i), 0, 0}, kh[4] = {'h', (char)('1' + i), 0, 0};
            P.dd[i] = dsp::clampd(G_(kd, P.d * 100) / 100, .02, 1); P.hh[i] = dsp::clampd(G_(kh, P.sh * 100) / 100, 0, 1); }
        { const JValue& fd = p.at("fd"); P.nw = fd.t == JValue::String ? fdDecode(fd.s, P.n, P.fw) : 0; }   // task CPD 2: a freehand drawing
        bool nsy; double nhz; rate(G_("spd", 35), bpm, nsy, nhz);
        const double nt0 = -double(c.beat0) * 60 / bpm;
        const bool hard = !haveP || nt0 != t0 || nsy != sy || (nsy && nhz != hz);
        sy = nsy; hz = nhz; t0 = nt0;
        mix = dsp::clampd(G_("mix", 100) / 100, 0, 1); smS = G_("sm", .6) / 1000; pha = G_("pha", 0) / 100; phr = G_("phr", .3); phf = G_("phf", 40) / 100; dep = G_("dep", 0) / 1000;
        if (!std::isfinite(dep) || dep < 0) dep = 0; if (dep > .01) dep = .01;
        pat = P; G.set(P); rhz = -1;
        if (!haveP) { mixS.snap(mix); phaS.snap(pha); }
        if (hard) jmp = 1; else if (jmp != 1) jmp = 2;
        haveP = true;
    }
    int lookAhead() const override { return p.nnNum("mix", 100) > 0 ? LAT : 0; }
    void set(const JValue& np) override { Processor::set(np); readP(); }
    void reset() { G = Gate(); G.set(pat); for (auto& u : up) u = Up(); for (auto& d : dn) d = Down(); phNull = true; dph = 0; hzG = -1; jmp = 1; rhz = -1; ps = Ph(); pinit = false;
        for (double& v : hd) v = 0; hw = 0; for (auto& r : dl) for (double& v : r) v = 0; dw = 0; }
    void rateFor(double h) { if (h != rhz) { rhz = h; G.Pt.P.esS = smS * h; G.Pt.clear(); } }
    double phase(int64_t J, double h) {
        const double sr2 = 2 * c.sampleRate, t = (double)J / sr2 - t0; const bool j1 = jmp == 1 || phNull;
        if (sy) { dph = h / sr2; return t * h; }
        if (j1 || hzG < 0) hzG = h; else hzG += (h - hzG) * (1 - std::exp(-1 / (.01 * sr2)));
        dph = hzG / sr2; if (j1) return t * h; return ph + dph;
    }
    void gate(int64_t J, double* out) { rateFor(hz); const bool hard = jmp == 1, soft = jmp == 2; const double q = phase(J, hz); G.step(q, dph, out, hard && !phNull, soft); ph = q; phNull = false; jmp = 0; }
    void post(double l, double r, int64_t F, double* o, double pa) {
        const double sr = c.sampleRate;
        if (pa > 0) { if ((F & 7) == 0 || !pinit) { ps.co(phr, (double)F / sr - t0, sr); pinit = true; } const double a = ps.run(l, 0, phf), b = ps.run(r, 1, phf); l += (a - l) * pa; r += (b - r) * pa; }
        if (dep > 0) { const int w = hw = (hw + 1) & 2047; hd[w] = r; const double d = dep * sr; const int i = (int)std::floor(d); const double f = d - i; r = hd[(w - i) & 2047] * (1 - f) + hd[(w - i - 1) & 2047] * f; }
        o[0] = l; o[1] = r;
    }
    bool runsOnSilence() const override { return true; }   // the chopped sound and the phaser ring out; the pattern stays in time
    double tailSleepSec() const override { return 3; }   // task NB 1.21: on waking the song frame jumped, so the pattern restarts in time (jmp)
    void process(const float* iL, const float* iR, float* oL, float* oR, int n) override {
        if (!haveP) readP();
        if (mix <= 0 && mixS.v <= 1e-6) { for (int i = 0; i < n; i++) { oL[i] = iL[i]; oR[i] = iR[i]; } idle = true; mixS.snap(0); return; }
        if (idle) { idle = false; reset(); }
        const int64_t f0 = (int64_t)std::llround((double)c.currentFrame);
        if (lastF != INT64_MIN && f0 != lastF) jmp = 1;   // the song jumped (loop, locate): start the pattern there cleanly
        mixS.set(mix); phaS.set(pha);
        double u0[2], u1[2], g[2], o2[2];
        for (int i = 0; i < n; i++) {
            const int64_t F = f0 + i; const double xl = iL[i], xr = iR[i];
            up[0].push(xl, u0); up[1].push(xr, u1);
            gate(2 * F - LAT + W + 1, g); const double el = u0[0] * g[0], er = u1[0] * g[1];
            gate(2 * F - LAT + W + 2, g); const double ol = u0[1] * g[0], orr = u1[1] * g[1];
            const double wl = dn[0].push(el, ol), wr = dn[1].push(er, orr);
            const int w = dw = (dw + 1) & 63; dl[0][w] = xl; dl[1][w] = xr;
            const double m = mixS.tick(), pa = phaS.tick();
            post(wl, wr, F - LAT, o2, pa);
            oL[i] = (float)(dl[0][(w - LAT) & 63] * (1 - m) + o2[0] * m); oR[i] = (float)(dl[1][(w - LAT) & 63] * (1 - m) + o2[1] * m);
        }
        lastF = f0 + n;
        for (double& v : ps.z) if (std::fabs(v) < 1e-30) v = 0;
        for (double& v : ps.fb) if (std::fabs(v) < 1e-30) v = 0;
    }
    void flushTiny() override {}
    std::vector<std::pair<std::string, double>> meters() const override { return {{"hz", hz}, {"latency", idle ? 0.0 : (double)LAT}}; }
};

}  // namespace crk
}  // namespace al
