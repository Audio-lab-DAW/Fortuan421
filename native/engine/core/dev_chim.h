// Chimera ('chim'), 25 Dec 2026: two sounds melted into one. Each is taken apart into its colour (which frequencies are loud), its
// rhythm (how loud, when, band by band) and its notes (the fine lines under the colour), and each of the three is mixed on its own.
//
// The second sound is another track (the key input, p.sc) or one of our own animals (chim_sets.inc): presets of our instruments
// that play two bars on the song's beat, in the song's notes.
// What was compared for it stands in the pull request of 25 Dec 2026:
//   colour  an all-pole model of 48 poles on 0 to 18.75 kHz, its autocorrelation widened by 60 Hz (Detail) so that it does not climb
//           onto single partials. It finds a known colour again within 1.9 dB (voices) and 2.9 dB (bodies) from 80 to 400 Hz and in
//           noise; a true envelope that knows the pitch: 6.9 and 6.7, a moving average: 3.8 and 4.4
//   rhythm  a point's colour over its own mean of the last sounding 0.4 s; then the whole follows the wanted loudness curve sample by
//           sample, which gives a hit back the start that a window smears
//   notes   Glide: optimal transport between spectra (Henderson and Solomon, 2019, arXiv 1906.06763) with two changes. The lines are
//           compared without their colour and weighted by 1 / f^2, so a harmonic tone looks the same at every pitch; and a line that
//           is gliding used up is not split. So partial 1 goes to partial 1, 2 to 2, and half way between two tones there is one clean
//           tone, half way between two chords a chord. Around a hit, and for "Fade", the two are cross-faded instead
// The colour and the rhythm are read in 43 ms, the lines in 85 ms (their two windows share a middle, and of the long one only the
// inner half is laid), so low chords come apart into their notes.
// Late by 76 ms, "quick" 41 ms; with "Fade" 55 and 30 ms.
// Real-time rules: the animals are played in ready() on the loading thread; process() does not allocate or lock.
// Report (drRead): see report().
#pragma once
#include "dev_tala.h"

namespace al {
namespace chim {

using spk::cl;
constexpr double kPi = 3.14159265358979323846;

struct Call { const char* set; float beat; int part, degree; float len, vel; };   // degree: steps in the song's notes above the part's first note; kHit: as it is
constexpr int kHit = -99;
inline const std::vector<tala::SetPart>& animalParts() {
    static const std::vector<tala::SetPart> P = {
#define CHIM_PARTS
#include "chim_sets.inc"
#undef CHIM_PARTS
    };
    return P;
}
inline const std::vector<Call>& animalCalls() {
    static const std::vector<Call> C = {
#define CHIM_CALLS
#include "chim_sets.inc"
#undef CHIM_CALLS
    };
    return C;
}

// One of our animals: its parts as sound at the song's rate, and what it plays in eight beats. Shared by all that use it.
struct Animal {
    struct Part { std::vector<float> l, r; int each = 0, notes = 0, note[8] = {}; bool pitched = false; };
    std::vector<Part> parts; std::vector<Call> calls;
    static std::shared_ptr<const Animal> get(const std::string& set, double rate) {
        static std::mutex m; static std::map<std::string, std::weak_ptr<const Animal>> have; static std::shared_ptr<const Animal> last[4]; static int at = 0;
        std::lock_guard<std::mutex> g(m); const std::string id = set + "/" + std::to_string((int)rate); if (auto a = have[id].lock()) return a;
        std::vector<const tala::SetPart*> P; for (const auto& p : animalParts()) if (set == p.set) P.push_back(&p);
        if (P.empty()) return nullptr;
        std::vector<tala::Take> T = tala::playParts(P); auto A = std::make_shared<Animal>();
        for (size_t i = 0; i < P.size(); i++) {
            Part q; q.notes = P[i]->notes; q.pitched = P[i]->pitched; std::copy(P[i]->note, P[i]->note + 8, q.note); q.each = (int)std::floor(P[i]->sec * rate);
            const size_t N = T[i].l.size(), M = (size_t)q.each * (size_t)q.notes;
            for (auto x : {std::make_pair(&T[i].l, &q.l), std::make_pair(&T[i].r, &q.r)}) { if (rate == 48000 || !N) *x.second = *x.first; else { x.second->resize(M); dsp::resample(x.first->data(), N, 1, 48000, rate, x.second->data(), M); } x.second->resize(M, 0.f); }
            A->parts.push_back(std::move(q));
        }
        for (const Call& c : animalCalls()) if (set == c.set) A->calls.push_back(c);
        std::shared_ptr<const Animal> r = A; have[id] = r; last[at++ & 3] = r; return r;
    }
};

struct Chimera : Processor {
    static constexpr int kJ = 112, kO = 48, kVoices = 16;
    static constexpr double kBeats = 8;
    RenderContext& ctx; double sr;
    int W = 2048, H = 256, E = 336, lat = 2384, K = 800, J = 0, N2 = 1024, V = 4096, NV = 2048, S = 1024, NT = 2048;   // window, hop, the loudness curve's reach, delay, the model's bins, points; the long window of the notes' transport, how much earlier it begins, and its bins up to 11 kHz
    bool track = false, fade = false; std::shared_ptr<const Animal> beast; SongNotes notes;
    // spectra
    dsp::ComplexFft<float> fft; dsp::ComplexFft<double> both; std::vector<double> m1, m2, cosT, sinT;
    dsp::ComplexFft<float> fftV; std::vector<float> winV, outV, vAr, vAi, vBr, vBi, vYr, vYi; std::vector<float> win, aR, aI, bR, bI, yR, yI, PA, PB, g1, g2, g3;
    std::vector<float> hz; struct Tie { int j; float u; }; std::vector<Tie> tie, tieV; double lagW[kO + 1];
    double lA[kJ], lB[kJ], mA[kJ], mB[kJ], lT[kJ], tmp[kJ], held[kJ]; int warmA = 0, warmB = 0; double topA = 0, topB = 0;   // colours in log amplitude; their means in power
    // time
    std::vector<float> inL, inR, kL, kR, oL_, oR_; int M = 0; long long now = 0, done = 0;
    struct Sum { double ear, plain; }; std::vector<Sum> sA, sB, sY; std::vector<float> topIn, topKey, topOut;   // sums of the energy; peaks of every 64 samples
    dsp::Biquad wA[4], wB[4], wY[4];
    double hopA = 0, hopB = 0, longA = 0, longB = 0, secA = 0, secB = 0; long long lastHeard = -1000000000;   // the two sounds' long-term loudness
    spk::Hits hitA, hitB; struct Hit { long long at, told; } hits[8]; int hitN = 0;
    double gain = 1, gGoal = 1, gSm = .05, sm = 0; int step = 4;
    // settings
    double colour = 1, rhythm = 1, note = 0, breath = 0, size = 0, detail = 80, smooth = 0, keepHz = 0, mix = 1; int lastPv = -1;
    double detailS = 80, colourS = 1, rhythmS = 1, rhythmF = 1, noteS = 0, breathS = 0, sizeS = 0, mixS = 1, keepAt = 20, keepOn = 0, svG = 0; tala::Talavera::Lr lo[2], hw[2];
    // the notes' transport
    struct Lump { int a, b, p; double f, m, ph, lf; }; std::vector<Lump> la, lb; struct Line { double f, th; }; std::vector<Line> line, before; int nBefore = 0;
    struct Side { std::vector<float> lr, li, rr, ri, plr, pli, prr, pri; } sa, sb; std::vector<float> uR, uI, vR, vI, T, PV; bool ranBefore = false;
    // the animal
    struct Voice { bool on = false; const Animal::Part* p = nullptr; double x = 0, end = 0, step = 1; float g = 0; long left = 0, wait = 0; float env = 0; } vo[kVoices]; double u0 = 0; bool gridOn = false;
    float rep[64] = {}; uint32_t rs = 0; double pkO = 0;

    explicit Chimera(RenderContext& c) : ctx(c), sr(c.sampleRate) { dsp::sincBank(); }
    static double num(const Params& p, const char* k, double d) { const double x = p.num(k); return std::isfinite(x) ? x : d; }
    int lookAhead() const override { return lat; }
    bool runsOnSilence() const override { return true; }
    double tailSleepSec() const override { return 2; }

    void ready() override {
        const bool quick = p.orStr("resp", "best") == "quick"; const std::string who = p.orStr("tiles", "speak"); fade = p.orStr("meet", "glide") == "fade"; track = who == "track";
        W = spk::sized(quick ? 1024 : 2048, sr); H = W / 8; N2 = W / 2; K = quick ? 512 : 1024; E = (int)std::lround((quick ? .009 : .012) * sr); V = fade ? W : 2 * W; NV = V / 2; S = (V - W) / 2; NT = std::min(NV, (int)std::ceil(11200 * V / sr)); lat = W + S + E;
        fft.init((size_t)W); both.init((size_t)(2 * K)); m1.assign((size_t)(2 * K), 0.0); m2 = m1;
        win.resize((size_t)W); for (int i = 0; i < W; i++) win[(size_t)i] = (float)(.5 - .5 * std::cos(2 * kPi * i / W));
        fftV.init((size_t)V); winV.resize((size_t)V); for (int i = 0; i < V; i++) winV[(size_t)i] = (float)(.5 - .5 * std::cos(2 * kPi * i / V)); outV.resize((size_t)W); for (int i = 0; i < W; i++) outV[(size_t)i] = win[(size_t)i] * win[(size_t)i] / (3 * std::max(1e-6f, winV[(size_t)(i + S)]));
        for (auto* v : {&vAr, &vAi, &vBr, &vBi, &vYr, &vYi}) v->assign((size_t)V, 0.f);
        for (auto* v : {&aR, &aI, &bR, &bI, &yR, &yI}) v->assign((size_t)W, 0.f);
        for (auto* v : {&PA, &PB, &g1, &g2}) v->assign((size_t)N2 + 4, 0.f);
        for (auto* v : {&g3, &uR, &uI, &vR, &vI, &T, &PV}) v->assign((size_t)NV + 4, 0.f);
        for (Side* s : {&sa, &sb}) for (auto* v : {&s->lr, &s->li, &s->rr, &s->ri, &s->plr, &s->pli, &s->prr, &s->pri}) v->assign((size_t)NV + 4, 0.f);
        la.reserve((size_t)NV); lb.reserve((size_t)NV); line.resize((size_t)V + 8); before = line;
        // the points where the colour is read: three to each of the ear's bands
        hz.clear(); auto erb = [](double f) { return 21.4 * std::log10(1 + .00437 * f); }; for (double e = erb(45); (int)hz.size() < kJ; e += 1 / 3.) { const double f = (std::pow(10, e / 21.4) - 1) / .00437; if (f > 18000) break; hz.push_back((float)f); } J = (int)hz.size();
        auto ties = [&](std::vector<Tie>& t, int w) { t.resize((size_t)w / 2 + 1); for (int k = 0, j = 0; k <= w / 2; k++) { const double f = k * sr / w; while (j + 2 < J && hz[(size_t)j + 1] <= f) j++; t[(size_t)k] = {j, (float)cl((f - hz[(size_t)j]) / (hz[(size_t)j + 1] - hz[(size_t)j]), 0, 1)}; } };
        ties(tie, W); ties(tieV, V); cosT.assign((size_t)((kO + 1) * kJ), 0.0); sinT = cosT;
        for (int o = 0; o <= kO; o++) for (int j = 0; j < J; j++) { const double w = kPi * std::min(K * 25 / 32 - .0, hz[(size_t)j] * W / sr) / K * o; cosT[(size_t)(o * kJ + j)] = std::cos(w); sinT[(size_t)(o * kJ + j)] = -std::sin(w); }
        for (int j = 0; j < kJ; j++) { mA[j] = mB[j] = 1e-12; held[j] = -14; }
        M = 1; while (M < lat + 2 * V + 4096) M <<= 1; for (auto* v : {&inL, &inR, &kL, &kR, &oL_, &oR_}) v->assign((size_t)M, 0.f); for (auto* v : {&sA, &sB, &sY}) v->assign((size_t)M, Sum{0, 0}); for (auto* v : {&topIn, &topKey, &topOut}) v->assign((size_t)(M >> 6), 0.f);
        for (dsp::Biquad* k : {wA, wA + 2, wB, wB + 2, wY, wY + 2}) dsp::kWeighting(sr, k[0], k[1]);
        hitA.init(sr); hitB.init(sr); for (Hit& h : hits) h = {-1000000000, 0}; step = std::max(2, (int)std::lround(4 * sr / 48000)); gSm = 1 - std::exp(-1 / (.0007 * sr)); sm = 1 - std::exp(-1 / (.02 * sr));
        if (!track) { beast = Animal::get(who, sr); if (!beast) beast = Animal::get("speak", sr); }
        apply(true);
    }
    void apply(bool first = false) {
        lastPv = pv; notes.read(p); auto pct = [&](const char* k, double d) { return cl(num(p, k, d), 0, 100) / 100; };
        colour = pct("colour", 100); rhythm = pct("rhythm", 100); note = pct("note", 0); breath = pct("breath", 40); mix = pct("mix", 100); size = cl(num(p, "size", 0), -12, 12); smooth = cl(num(p, "smooth", 0), 0, 500); keepHz = cl(num(p, "keep", 0), 0, 600);
        detail = cl(num(p, "detail", 80), 0, 100); if (first) widen(detail);
        if (first) { colourS = colour; rhythmS = rhythmF = rhythm; noteS = note; breathS = breath; sizeS = size; mixS = track || beast ? mix : 0; keepAt = std::max(20.0, keepHz); svG = std::tan(kPi * keepAt / sr); keepOn = keepHz > 0 ? 1 : 0; }
    }

    void widen(double d) { detailS = d; const double wide = 60 * std::exp2((80 - d) / 25); for (int o = 0; o <= kO; o++) { const double x = 2 * kPi * wide * o / (2 * K * sr / W); lagW[o] = std::exp(-.5 * x * x); } }
    // ---- the colours of both spectra (power per bin) at the points, as log amplitude. Above 18.75 kHz the last value stands on, so
    // the model is the same at every rate
    void envelopes() {
        const int top = K * 25 / 32; for (int k = 0; k <= K; k++) { const size_t c = (size_t)std::min(k, top); m1[(size_t)k] = PA[c]; m2[(size_t)k] = PB[c]; if (k && k < K) { m1[(size_t)(2 * K - k)] = PA[c]; m2[(size_t)(2 * K - k)] = PB[c]; } }
        both.run(m1.data(), m2.data(), true); poles(m1.data(), lA); poles(m2.data(), lB);
    }
    void poles(const double* ac, double* l) const {
        double r[kO + 1], a[kO + 1] = {1}, b[kO + 1]; for (int o = 0; o <= kO; o++) r[o] = ac[o] * lagW[o];
        r[0] = r[0] * (1 + 1e-7) + 1e-16; double e = r[0];
        for (int i = 1; i <= kO; i++) { double q = r[i]; for (int k = 1; k < i; k++) q += a[k] * r[i - k]; const double m = -q / e; for (int k = 1; k < i; k++) b[k] = a[k] + m * a[i - k]; for (int k = 1; k < i; k++) a[k] = b[k]; a[i] = m; e *= std::max(1e-12, 1 - m * m); }
        double re[kJ] = {}, im[kJ] = {};
        for (int o = 0; o <= kO; o++) { const double x = a[o]; const double *c = &cosT[(size_t)(o * kJ)], *d = &sinT[(size_t)(o * kJ)]; for (int j = 0; j < J; j++) { re[j] += x * c[j]; im[j] += x * d[j]; } }
        const double le = .5 * std::log(e); for (int j = 0; j < J; j++) l[j] = le - .5 * std::log(re[j] * re[j] + im[j] * im[j] + 1e-30);
    }
    // its mean over the last 0.4 s that sounded
    void mean(const double* l, double* m, double all, double& top, int& warm) {
        top = std::max(all, top * std::exp(-H / (4 * sr))); if (all < 1e-10 || all < top * 1e-4) return;
        warm = std::min(warm + 1, 1 << 20); const double a = std::max(1.0 / warm, 1 - std::exp(-H / (.4 * sr))); for (int j = 0; j < J; j++) m[j] += (std::exp(2 * l[j]) - m[j]) * a;
    }
    double level(const double* l, double from, double to) const { double s = 0; int n = 0; for (int j = 0; j < J; j++) if (hz[(size_t)j] >= from && hz[(size_t)j] < to) { s += std::exp(2 * l[j]); n++; } return .5 * std::log(s / std::max(1, n) + 1e-14); }
    void spread(const double* at, std::vector<float>& g, const std::vector<Tie>& ti) const { float v[kJ]; for (int j = 0; j < J; j++) v[j] = (float)at[j]; for (size_t k = 0; k < ti.size(); k++) { const Tie t = ti[k]; g[k] = v[t.j] + t.u * (v[t.j + 1] - v[t.j]); } }

    void frame() {
        const int mask = M - 1; const long long s0 = now - S - W; const float nn = 1.f / ((float)W * W);
        for (int i = 0; i < W; i++) { const size_t w = (size_t)((s0 + i) & mask); aR[(size_t)i] = inL[w] * win[(size_t)i]; aI[(size_t)i] = inR[w] * win[(size_t)i]; bR[(size_t)i] = kL[w] * win[(size_t)i]; bI[(size_t)i] = kR[w] * win[(size_t)i]; }
        fft.run(aR.data(), aI.data(), false); fft.run(bR.data(), bI.data(), false); double ta = 0, tb = 0;
        for (int k = 0; k <= N2; k++) {
            const size_t c = (size_t)k, q = k ? (size_t)(W - k) : 0;
            PA[c] = nn * (aR[c] * aR[c] + aI[c] * aI[c] + aR[q] * aR[q] + aI[q] * aI[q]); PB[c] = nn * (bR[c] * bR[c] + bI[c] * bI[c] + bR[q] * bR[q] + bI[q] * bI[q]);
        }
        for (int k = 0; k <= N2; k++) { ta += PA[(size_t)k]; tb += PB[(size_t)k]; }
        const double fs = 1 - std::exp(-H / (.02 * sr)); auto go = [&](double& s, double t) { s += (t - s) * fs; if (std::fabs(t - s) < 1e-5) s = t; };
        go(colourS, colour); go(rhythmF, rhythm); go(noteS, note); go(breathS, breath); go(sizeS, size); if (detailS != detail) { double d = detailS; go(d, detail); widen(d); }
        std::fill(yR.begin(), yR.end(), 0.f); std::fill(yI.begin(), yI.end(), 0.f);
        if (ta < 1e-14 && tb < 1e-14) { nBefore = 0; ranBefore = false; report(false); return; }
        envelopes(); mean(lA, mA, ta, topA, warmA); mean(lB, mB, tb, topB, warmB);
        if (smooth > 0) { const double a = 1 - std::exp(-H / (smooth * .001 * sr)); for (int j = 0; j < J; j++) { held[j] += (lB[j] - held[j]) * a; lB[j] = held[j]; } } else std::memcpy(held, lB, sizeof held);
        // the colour that is wanted: each part of it from the one or the other
        const double even = .5 * std::log((longA + 1e-12) / (longB + 1e-12));   // B as loud as A in the long run
        for (int j = 0; j < J; j++) {
            const double a = .5 * std::log(mA[j] + 1e-16), b = .5 * std::log(mB[j] + 1e-16), fa = std::max(-6.0, lA[j] - a), fb = std::max(-6.0, lB[j] - b);
            lT[j] = (warmB ? colourS * (b + even) + (1 - colourS) * a : a) + rhythmF * fb + (1 - rhythmF) * fa;
        }
        if (sizeS != 0) { const double r = std::exp2(-sizeS / 12); for (int j = 0, q = 0; j < J; j++) { const double f = cl(hz[(size_t)j] * r, hz[0], hz[(size_t)J - 1]); while (q + 2 < J && hz[(size_t)q + 1] <= f) q++; const double u = (f - hz[(size_t)q]) / (hz[(size_t)q + 1] - hz[(size_t)q]); tmp[j] = lT[q] + u * (lT[q + 1] - lT[q]); } std::memcpy(lT, tmp, sizeof lT); }
        // gains. A sound's own noise floor is not pulled up: 48 dB below its mean it stays where it is
        double ga[kJ], gb[kJ], wa[kJ], wb[kJ], gt[kJ]; const double hiss = breathS * cl((level(lB, 4000, 9000) - level(lB, 300, 3000) + 1) / 1.5, 0, 1);
        const double lim = 3.9; const bool gliding = noteS > 0 && noteS < 1 && !fade; double glide = gliding ? cl(std::min(noteS, 1 - noteS) / .04, 0, 1) : 0;
        if (gliding) for (const Hit& h : hits) glide = std::min(glide, cl(std::fabs((double)(s0 + W / 2 - h.at)) / (W * .5) - .5, 0, 1));
                for (int j = 0; j < J; j++) {
            const double fa = std::max(lA[j], .5 * std::log(mA[j] + 1e-16) - 5.5), fb = std::max(lB[j], .5 * std::log(mB[j] + 1e-16) - 5.5);
            const double gl = glide * cl((11000 - hz[(size_t)j]) / 2000, 0, 1), rest = std::sqrt(1 - gl * gl);   // where no ear hears a pitch any more the lines are cross-faded
            const double n = gl > 0 ? noteS : 1 - (1 - noteS) * (1 - hiss * cl((hz[(size_t)j] - 2500) / 2500, 0, 1)), an = n * kPi / 2;
            ga[j] = rest * std::cos(an) * std::exp(std::min(lT[j] - fa, lim)); gb[j] = n > 0 ? rest * std::sin(an) * std::exp(std::min(lT[j] - fb, lim + std::max(0.0, even))) : 0; wa[j] = std::exp(-fa); wb[j] = std::exp(-fb); gt[j] = gl * std::exp(lT[j]);
        }
        spread(ga, g1, tie); spread(gb, g2, tie);
        for (int k = 0; k <= N2; k++) { const size_t c = (size_t)k; const float a = g1[c], b = g2[c]; yR[c] = a * aR[c] + b * bR[c]; yI[c] = a * aI[c] + b * bI[c]; }
        for (int k = 1; k < N2; k++) { const size_t c = (size_t)k, q = (size_t)(W - k); const float a = g1[c], b = g2[c]; yR[q] = a * aR[q] + b * bR[q]; yI[q] = a * aI[q] + b * bI[q]; }
        if (gliding) transport(wa, wb, gt, now - V); else { nBefore = 0; ranBefore = false; }
        fft.run(yR.data(), yI.data(), true);
        for (int i = 0; i < W; i++) { const size_t w = (size_t)((s0 + i) & mask); const float g = win[(size_t)i] * (1 / 3.f); oL_[w] += yR[(size_t)i] * g; oR_[w] += yI[(size_t)i] * g; }
        report(true);
    }

    // ---- the notes' transport
    // one side: left and right without their colour, turned to the window's middle; its lumps (a line and what lies around it)
    void side(Side& s, const std::vector<float>& xr, const std::vector<float>& xi, const double* white, std::vector<Lump>& o) {
        std::vector<float>& P = PV;
        std::swap(s.lr, s.plr); std::swap(s.li, s.pli); std::swap(s.rr, s.prr); std::swap(s.ri, s.pri); spread(white, g3, tieV);
        for (int k = 0; k <= NT; k++) { const size_t c = (size_t)k, q = k ? (size_t)(V - k) : 0; const float g = (k & 1 ? -.5f : .5f) * g3[c]; s.lr[c] = g * (xr[c] + xr[q]); s.li[c] = g * (xi[c] - xi[q]); s.rr[c] = g * (xi[c] + xi[q]); s.ri[c] = g * (xr[q] - xr[c]); P[c] = xr[c] * xr[c] + xi[c] * xi[c] + xr[q] * xr[q] + xi[q] * xi[q]; }
        o.clear(); double tot = 0; float mx = 0; for (int k = 1; k < NT; k++) { T[(size_t)k] = P[(size_t)k] * g3[(size_t)k] * g3[(size_t)k] / ((float)k * k); mx = std::max(mx, T[(size_t)k]); }
        int from = 1, pk = -1; const float* p = P.data();
        for (int k = 2; k < NT - 2; k++) if (p[k] > p[k - 1] && p[k] >= p[k + 1] && p[k] > p[k - 2] && p[k] > p[k + 2] && T[(size_t)k] > mx * 1e-8f) { if (pk >= 0) { int v = pk; for (int q = pk; q <= k; q++) if (p[q] < p[v]) v = q; o.push_back({from, v, pk, 0, 0, 0}); from = v; } pk = k; }
        if (pk >= 0) o.push_back({from, NT - 1, pk, 0, 0, 0});
        const double adv = 2 * kPi * H / V;
        for (Lump& l : o) {
            const size_t c = (size_t)l.p; const bool left = s.lr[c] * s.lr[c] + s.li[c] * s.li[c] >= s.rr[c] * s.rr[c] + s.ri[c] * s.ri[c];
            const float u = left ? s.lr[c] : s.rr[c], v = left ? s.li[c] : s.ri[c]; l.ph = std::atan2(v, u); bool told = false;
            // its frequency: how far its phase went since the last frame; for a new line the top of the parabola through three bins
            if (ranBefore) { const float a = left ? s.plr[c] : s.prr[c], b = left ? s.pli[c] : s.pri[c]; if (a * a + b * b > 1e-20f) { const double o = std::remainder(std::atan2(v * a - u * b, u * a + v * b) - adv * l.p, 2 * kPi) / adv; if (std::fabs(o) < .8) { l.f = l.p + o; told = true; } } }
            if (!told) { const double x = std::log(p[l.p - 1] + 1e-30), y = std::log(p[l.p] + 1e-30), z = std::log(p[l.p + 1] + 1e-30), d = x - 2 * y + z; l.f = l.p + (d < -1e-9 ? cl(.5 * (x - z) / d, -.5, .5) : 0); }
            l.lf = std::log(l.f);
            for (int k = l.a; k < l.b; k++) l.m += T[(size_t)k]; tot += l.m;
        }
        for (Lump& l : o) l.m /= tot + 1e-30;
    }
    void put(const Side& s, const Lump& l, double d, double turn, double g) {   // a lump moved by d bins (cubic), turned and scaled
        const int di = (int)std::floor(-d); const float u = (float)(-d - di), c = (float)(g * std::cos(turn)), e = (float)(g * std::sin(turn));
        const float w0 = u * (-.5f + u * (1 - .5f * u)), w1 = 1 + u * u * (-2.5f + 1.5f * u), w2 = u * (.5f + u * (2 - 1.5f * u)), w3 = u * u * (-.5f + .5f * u);
        const int a = std::max(std::max(1, 1 - di), (int)std::ceil(l.a + d)), b = std::min(std::min(NT, NT - 1 - di), (int)std::ceil(l.b + d));
        auto at = [&](const std::vector<float>& x, int q) { const float* z = &x[(size_t)(q - 1)]; return w0 * z[0] + w1 * z[1] + w2 * z[2] + w3 * z[3]; };
        for (int k = a; k < b; k++) { const int q = k + di; const float x = at(s.lr, q), y = at(s.li, q), z = at(s.rr, q), w = at(s.ri, q); uR[(size_t)k] += c * x - e * y; uI[(size_t)k] += e * x + c * y; vR[(size_t)k] += c * z - e * w; vI[(size_t)k] += e * z + c * w; }
    }
    static double share(double part, double moved) { return part > .999 ? 1 : std::pow(part, 1 - .5 * cl(std::fabs(moved) / 2, 0, 1)); }
    void transport(const double* wa, const double* wb, const double* gt, long long s0) {
        const int mask = M - 1; for (int i = 0; i < V; i++) { const size_t w = (size_t)((s0 + i) & mask), c = (size_t)i; vAr[c] = inL[w] * winV[c]; vAi[c] = inR[w] * winV[c]; vBr[c] = kL[w] * winV[c]; vBi[c] = kR[w] * winV[c]; }
        fftV.run(vAr.data(), vAi.data(), false); fftV.run(vBr.data(), vBi.data(), false); side(sa, vAr, vAi, wa, la); side(sb, vBr, vBi, wb, lb); const double n = noteS;
        for (auto* v : {&uR, &uI, &vR, &vI}) std::fill(v->begin(), v->end(), 0.f);
        if (la.empty() || lb.empty()) { for (const Lump& l : la) put(sa, l, 0, 0, 1 - n); for (const Lump& l : lb) put(sb, l, 0, 0, n); nBefore = 0; }
        else {
            size_t i = 0, j = 0; double ra = la[0].m, rb = lb[0].m, ra0 = ra, rb0 = rb; int nl = 0, q = 0; const int most = (int)line.size(); const double adv = 2 * kPi * H / V;
            while (i < la.size() && j < lb.size() && nl < most) {
                const double mm = std::min(ra, rb); const Lump &A = la[i], &B = lb[j];
                if (mm > 1e-10) {
                    const double f = std::exp((1 - n) * A.lf + n * B.lf), da = f - A.f, db = f - B.f; double th;
                    while (q + 1 < nBefore && std::fabs(before[(size_t)q + 1].f - f) <= std::fabs(before[(size_t)q].f - f)) q++;
                    if (nBefore && std::fabs(before[(size_t)q].f - f) < 1.5) th = before[(size_t)q].th + adv * .5 * (f + before[(size_t)q].f); else th = n < .5 ? A.ph : B.ph;
                    th = std::remainder(th, 2 * kPi); line[(size_t)nl++] = {f, th};
                    // a line that goes to several places shares its energy; where they are still one line, its amplitude
                    put(sa, A, da, th - A.ph, (1 - n) * share(mm / A.m, da)); put(sb, B, db, th - B.ph, n * share(mm / B.m, db));
                }
                const bool ea = ra - mm <= .65 * ra0, eb = rb - mm <= .65 * rb0;   // gliding used up: done with it, so the next lines meet as a pair again
                if (ea) { if (++i < la.size()) ra0 = ra = la[i].m; } else ra -= mm;
                if (eb) { if (++j < lb.size()) rb0 = rb = lb[j].m; } else rb -= mm;
            }
            std::swap(before, line); nBefore = nl;
        }
        ranBefore = true; spread(gt, g3, tieV); std::fill(vYr.begin(), vYr.end(), 0.f); std::fill(vYi.begin(), vYi.end(), 0.f);
        for (int k = 1; k < NT; k++) { const size_t c = (size_t)k, q = (size_t)(V - k); const float g = (k & 1 ? -1.f : 1.f) * g3[c], a = uR[c] * g, b = uI[c] * g, x = vR[c] * g, y = vI[c] * g; vYr[c] = a - y; vYi[c] = b + x; vYr[q] = a + y; vYi[q] = x - b; }
        fftV.run(vYr.data(), vYi.data(), true); for (int i = 0; i < W; i++) { const size_t w = (size_t)((s0 + S + i) & mask), c = (size_t)(i + S); oL_[w] += vYr[c] * outV[(size_t)i]; oR_[w] += vYi[c] * outV[(size_t)i]; }
    }

    // ---- the animal: two bars on the song's beat
    void sing(int n, long long at) {
        const int mask = M - 1; const double bpm = std::max(1.0, (double)ctx.bpm), du = bpm / 60 / sr, z = ctx.beat0, f0 = winStart + winOff + winShift, b0 = z + f0 * du; const bool jump = !gridOn || std::fabs(b0 - u0) > 1e-3 * std::max(1.0, bpm / 60);
        if (jump) for (Voice& v : vo) v.left = std::min(v.left, (long)(.01 * sr));
        const double b1 = z + (f0 + n) * du; u0 = b1; gridOn = true;
        for (const Call& c : beast->calls) {
            const double first = c.beat + kBeats * std::ceil((b0 - c.beat) / kBeats - 1e-9);
            if (jump && first - kBeats + c.len > b0 + .02 && first > b0 + 1e-6) start(c, first - kBeats, 0, (b0 - (first - kBeats)) / du, bpm);
            for (double b = first; b < b1 - 1e-9; b += kBeats) start(c, b, (int)cl(std::ceil((b - b0) / du - 1e-6), 0, n - 1), 0, bpm);
        }
        const dsp::SincBank& sb = dsp::sincBank();
        for (int i = 0; i < n; i++) { kL[(size_t)((at + i) & mask)] = 0; kR[(size_t)((at + i) & mask)] = 0; }
        const float up = (float)(1 / (.002 * sr)), dn = (float)(1 / (.012 * sr));
        for (Voice& v : vo) {
            if (!v.on) continue; int i = (int)std::min<long>(n, v.wait); v.wait -= i; const int band = dsp::SincBank::band(v.step);
            for (; i < n; i++) {
                if (v.left > 0) { v.left--; v.env = std::min(1.f, v.env + up); } else { v.env -= dn; if (v.env <= 0) { v.on = false; break; } }
                if (v.x >= v.end) { v.on = false; break; }
                const double fl = std::floor(v.x); const long long q = (long long)fl - (dsp::SincBank::ZC - 1); float l = 0, r = 0; const float* t = sb.taps(band, v.x - fl);
                if (q >= 0 && q + dsp::SincBank::TAPS <= (long long)v.p->l.size()) { const float *pl = &v.p->l[(size_t)q], *pr = &v.p->r[(size_t)q]; for (int k = 0; k < dsp::SincBank::TAPS; k++) { l += t[k] * pl[k]; r += t[k] * pr[k]; } }
                v.x += v.step; const size_t w = (size_t)((at + i) & mask); kL[w] += l * v.g * v.env; kR[w] += r * v.g * v.env;
            }
        }
    }
    void start(const Call& c, double beat, int wait, double into, double bpm) {
        const Animal::Part& q = beast->parts[(size_t)c.part]; if (q.l.empty()) return; int k = 0; double st = 1;
        if (q.pitched && c.degree != kHit) { const int want = SongNotes::walk(q.note[0], c.degree, notes.at(beat)); for (int i = 1; i < q.notes; i++) if (std::abs(q.note[i] - want) < std::abs(q.note[k] - want)) k = i; st = std::exp2((want - q.note[k]) / 12.0); }
        else k = (int)((uint32_t)std::llround(beat * 4) % (uint32_t)q.notes);
        Voice* v = &vo[0]; for (Voice& o : vo) { if (!o.on) { v = &o; break; } if (o.left < v->left) v = &o; }
        const double lead = .008 * sr; *v = Voice(); v->on = true; v->p = &q; v->x = (double)q.each * k + lead + into * st; v->end = (double)q.each * (k + 1) - 2; v->step = st; v->g = c.vel; v->left = std::lround(std::max(0.0, c.len * 60 / bpm * sr - into)); v->wait = wait;
        if (v->x >= v->end) v->on = false;
    }

    // ---- time
    static Sum add(const Sum& s, dsp::Biquad* k, double l, double r) { const double a = k[1].run(k[0].run(l)), b = k[3].run(k[2].run(r)); return {s.ear + a * a + b * b, s.plain + l * l + r * r}; }
    void hit(long long at) { hits[hitN] = {at, now}; hitN = (hitN + 1) & 7; }
    void loudness(double e, double& m, double& sec) { if (e < 1e-9 || e < m * 1e-3) return; sec += H / sr; m += (e - m) * std::max(H / sr / sec, 1 - std::exp(-H / (3 * sr))); }
    int winShift = 0;
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (lastPv != pv) apply();
        const int kp0 = keyPos; for (int d = 0; d < n;) { const int m = std::min(n - d, H - (int)(now % H)); winShift = d; keyPos = kp0 + d; part(L + d, R + d, oL + d, oR + d, m); d += m; } keyPos = kp0;
    }
    void part(const float* L, const float* R, float* oL, float* oR, int n) {   // never across the place of a frame
        const int mask = M - 1; const long long first = now;
        if (!track) { if (beast) sing(n, now); } else { const float *a = keyL ? keyL + keyPos : nullptr, *b = keyR ? keyR + keyPos : a; for (int i = 0; i < n; i++) { const size_t w = (size_t)((now + i) & mask); kL[w] = a && std::isfinite(a[i]) ? a[i] : 0.f; kR[w] = b && std::isfinite(b[i]) ? b[i] : 0.f; } }
        for (int i = 0; i < n; i++) {
            const size_t w = (size_t)(now & mask), v = (size_t)((now - 1) & mask); const float l = std::isfinite(L[i]) ? L[i] : 0.f, r = std::isfinite(R[i]) ? R[i] : 0.f; inL[w] = l; inR[w] = r;
            { const size_t c = w >> 6; if (!(w & 63)) topIn[c] = topKey[c] = 0; topIn[c] = std::max(topIn[c], std::max(std::fabs(l), std::fabs(r))); topKey[c] = std::max(topKey[c], std::max(std::fabs(kL[w]), std::fabs(kR[w]))); }
            sA[w] = add(sA[v], wA, l, r); sB[w] = add(sB[v], wB, kL[w], kR[w]); int at = 0;
            if (hitA.feed(.5f * (l + r), at)) hit(now + 1 - at - std::lround(.001 * sr)); if (hitB.feed(.5f * (kL[w] + kR[w]), at)) hit(now + 1 - at - std::lround(.001 * sr));
            now++;
        }
        const bool have = beast || (track && keyL); const double mixT = have ? mix : 0, kt = keepHz > 0 ? 1 : 0; double pk = 0;
        for (int i = 0; i < n; i++) {
            const long long d = first + i - lat; float x = 0, z = 0; double wl = 0, wr = 0; if (d >= 0) { const size_t q = (size_t)(d & mask); x = inL[q]; z = inR[q]; wl = oL_[q]; wr = oR_[q]; }
            rhythmS += (rhythm - rhythmS) * sm; if (std::fabs(rhythm - rhythmS) < 1e-5) rhythmS = rhythm;
            if (d >= 0 && d % step == 0) curve(d);
            gain += (gGoal - gain) * gSm; wl *= gain; wr *= gain;
            mixS += (mixT - mixS) * sm; if (std::fabs(mixT - mixS) < 1e-5) mixS = mixT;
            if (kt > 0 && keepOn == 0) keepAt = std::max(20.0, keepHz);
            if (kt > 0 && keepAt != keepHz) { keepAt += (std::max(20.0, keepHz) - keepAt) * sm; if (std::fabs(keepAt - keepHz) < .01) keepAt = keepHz; svG = kPi * keepAt / sr; svG += svG * svG * svG / 3; }
            keepOn += (kt - keepOn) * sm; if (std::fabs(kt - keepOn) < 1e-5) keepOn = kt;
            if (keepOn > 0) {   // Keep lows: under this place the first sound itself (4th-order Linkwitz-Riley)
                using Tv = tala::Talavera; const double a = Tv::svLow(lo[0], 1, Tv::svLow(lo[0], 0, x, svG), svG), b = Tv::svLow(lo[1], 1, Tv::svLow(lo[1], 0, z, svG), svG), c = Tv::svHigh(hw[0], 1, Tv::svHigh(hw[0], 0, wl, svG), svG), f = Tv::svHigh(hw[1], 1, Tv::svHigh(hw[1], 0, wr, svG), svG);
                wl += keepOn * (a + c - wl); wr += keepOn * (b + f - wr);
            }
            pk = std::max(pk, std::max(std::fabs(wl), std::fabs(wr)));
            if (mixS == 0) { oL[i] = x; oR[i] = z; } else {
                double c = mixS == 1 ? 1 : 1 / std::sqrt(mixS * mixS + (1 - mixS) * (1 - mixS)); c = 1 + (c - 1) * noteS;   // with the first sound's notes the two are alike, with the second's strangers
                oL[i] = (float)(c * (x + mixS * (wl - x))); oR[i] = (float)(c * (z + mixS * (wr - z)));
            }
        }
        pkO = std::max(pkO * std::exp(-n / (.15 * sr)), pk); if (keepOn == 0 && kt == 0) { std::memset(lo, 0, sizeof lo); std::memset(hw, 0, sizeof hw); }
        // the frame that ends here; what it changes is heard later, so the sound is the same at every block size
        const size_t e = (size_t)((now - 1) & mask), s = (size_t)((first - 1) & mask); hopA += sA[e].ear - sA[s].ear; hopB += sB[e].ear - sB[s].ear;
        if (now % H == 0) {
            const double ea = hopA / H; loudness(ea, longA, secA); loudness(hopB / H, longB, secB); if (ea > longA * 1e-5 && ea > 1e-11) lastHeard = now; hopA = hopB = 0;
            frame();
            for (; done < now - S - W + H; done++) { if (done < 0) { done = -1; continue; } const size_t q = (size_t)(done & mask); sY[q] = add(sY[(size_t)((done - 1) & mask)], wY, oL_[q], oR_[q]); const size_t c = q >> 6; if (!(q & 63)) topOut[c] = 0; topOut[c] = std::max(topOut[c], std::max(std::fabs(oL_[q]), std::fabs(oR_[q]))); }
            for (int q = 0; q < H; q++) { const size_t z = (size_t)((now + q) & mask); oL_[z] = oR_[z] = 0; }   // the ring is empty where the next frames begin
        }
    }
    // the gain that brings the melted sound onto the wanted loudness curve around a place; the stretch measured stops at a hit
    void curve(long long d) {
        const int mask = M - 1; long long a0 = d - E, b0 = d + E - 1; for (const Hit& h : hits) if (h.told <= d + lat) { if (h.at <= d && h.at > a0) a0 = h.at; if (h.at > d && h.at - 1 < b0) b0 = h.at - 1; }
        const size_t a = (size_t)((std::max(0LL, a0) - 1) & mask), b = (size_t)(b0 & mask); const double w = 1.0 / (double)(b0 - a0 + 1), even = (longA + 1e-12) / (longB + 1e-12), fl = 1e-5 * longA + 1e-14, r = rhythmS;
        auto got = [&](const std::vector<Sum>& s, bool ear) { return std::max(0.0, ear ? s[b].ear - s[a].ear : s[b].plain - s[a].plain) * w; };
        auto want = [&](bool ear) { const double x = got(sA, ear) + fl, y = got(sB, ear) * even + fl; return std::max(0.0, (r == 0 ? x : r == 1 ? y : std::exp((1 - r) * std::log(x) + r * std::log(y))) - fl); };
        double g = std::min(8.0, std::sqrt(want(true) / (got(sY, true) + 1e-10))); g = std::min(g, 1.25 * std::sqrt(want(false) / (got(sY, false) + 1e-10)));
        // no peak higher than the two sounds have around here
        float pi = 0, po = 0; const long long k0 = std::max(0LL, d - E / 4) >> 6, k1 = (d + E - 64) >> 6; const size_t km = (size_t)(M >> 6) - 1; for (long long k = k0; k <= k1; k++) { const size_t c = (size_t)k & km; pi = std::max(pi, std::max(topIn[c], topKey[c] * (float)std::sqrt(even))); po = std::max(po, topOut[c]); }
        if (po * g > 1.1 * pi) g = 1.1 * pi / po;
        // it sounds only while the first sound is there: 0.4 s after its end the second one is let go too
        const double since = (double)(d - lastHeard) / sr; if (since > .1) g *= std::max(0.0, 1 - (since - .1) / .4);
        gGoal = g;
    }
    void flushTiny() override { for (dsp::Biquad* k : {wA, wB, wY}) for (int i = 0; i < 4; i++) k[i].flushState(); for (auto* s : {lo, hw}) for (int c = 0; c < 2; c++) for (double& x : s[c].z) z(x); z(gain); }
    // three animals, each as 16 bands from 60 Hz to 14 kHz in dB below its loudest (first, second, melted), then their three levels
    // in dB and the output's peak
    void report(bool on) {
        rs++; if (!on) { for (int i = 0; i < 48; i++) rep[i] = -60; rep[48] = rep[49] = rep[50] = -100; return; }
        const double even = .5 * std::log((longA + 1e-12) / (longB + 1e-12)); const double* l[3] = {lA, lB, lT};
        for (int s = 0; s < 3; s++) { double v[16], mx = -99; for (int i = 0; i < 16; i++) { const int a = 2 + i * (J - 6) / 16, b = 2 + (i + 1) * (J - 6) / 16; double e = 0; for (int j = a; j < b; j++) e += std::exp(2 * l[s][j]) * hz[(size_t)j]; v[i] = 4.3429 * std::log(e / (b - a) + 1e-14); mx = std::max(mx, v[i]); } for (int i = 0; i < 16; i++) rep[s * 16 + i] = (float)std::max(-60.0, v[i] - mx); rep[48 + s] = (float)(mx + (s == 1 ? 8.686 * even : 0)); }
    }
    int drRead(float* o, uint32_t& seq) const override { std::memcpy(o, rep, sizeof(float) * 51); o[51] = (float)pkO; seq = rs; return 52; }
};

}  // namespace chim
}  // namespace al
