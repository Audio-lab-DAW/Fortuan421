// The Space reverb ('reverb'): a room that grows with its Decay, built on what the Mixer's Stage taught
// (docs/stage-space.md, docs/reverb-ring.md). Ilja, 24 Dec 2026: "use what you learned here to implement it into
// other devices like Reverb".
//
// Before, this was a convolution with decaying noise: smooth, but no room in it (no first echoes, the same ring
// length at every frequency, a sound panned left rang only on the left) and 1 to 16 % of a core. Now:
//   - Decay is how long the room rings in the mids, and how large it is: 0.3 s is a booth 3 m wide, 2.2 s a hall of
//     16 by 22 by 9 m, from 3.3 s on the largest hall (24 by 32 by 13 m) with ever harder walls.
//   - The first echoes are placed one by one from the room's mirror pictures (Allen and Berkley 1979) for a left and
//     a right source in front of the listener, each echo with its delay, its wall losses, the direction it left the
//     source in and the side it arrives from; what the walls scatter goes through a short sparse filter of random
//     signs, a different one per side.
//   - The ring is the Stage's feedback delay network (dsp/al_ring.h): 32 lines (16 in the light form), dense from its
//     first moment, as loud against the first echoes as the room's size and ring length make it.
//   - Damp is where the highs begin to die sooner: at that frequency the room rings half as long as in the mids,
//     above it a third as long (from 12 kHz up to 20 kHz the knob lets go: at 20 kHz nothing is damped).
//   - Loudness: the wet sound is as loud as the old device's was for the same Decay (as a loudness meter hears music
//     through it), so every preset and every song keeps its balance; the old one's level changed with the sample
//     rate (3 dB less at 96 kHz), this one's does not.
// Pre-delay (free or a note length), Low cut, Duck, Mix and the output gain are the old ones; Mix keeps its law
// (dry 1 - mix/200, wet 1.4 mix/100). No latency any more (the old one held a render quantum off the grid), every
// knob glides, a new Decay fades in 20 to 40 ms without a click, and the cost is about a tenth.
// _sq (the song's High quality / Eco): "classic" or "eco" is the light form (16 lines, echoes off two walls at most).
#pragma once
#include <cmath>
#include <string>
#include <vector>
#include "../../dsp/al_dsp.h"
#include "../../dsp/al_ring.h"
#include "dev_tdelay.h"
#include "device.h"

namespace al {
namespace rvb {

// The old device's loudness, which this one keeps. Its tail was noise as long as 1.1 x Decay + 0.1 s, scaled to a
// fixed power per sample (the web's ConvolverNode did that), so one impulse into one side gave a wet sound of this
// energy before the wet gain, whatever Damp said (measured at 48 kHz, 0.3 to 8 s, within 0.1 dB) ...
inline double oldWetEnergy(double decay) { return 0.0644 * (1.1 * decay + 0.1); }
// ... and that noise had passed a one-pole low pass at 20 kHz, so its mids stood 0.6 dB above an even spectrum's
// and its top octave 0.4 dB below: its power at f Hz against an even spectrum of the same energy
inline double oldWetTone(double f) { const double a = 0.0729328; return (1 - a * a) / (1 - 2 * a * std::cos(6.283185307179586 * std::min(f, 24000.0) / 48000.0) + a * a); }
// how much of a sound a wall scatters instead of mirroring (mid and high sound)
constexpr double kScatter = 0.45;

// The room a decay time stands for
struct DecayRoom {
    stage::Room rm;                 // its sides, its listener and its mirror pictures are used
    double T = 2.2, f2 = 6000, hiRatio = 0.3, dS = 1, rhoMid = 0.9, rhoHi = 0.8;
    void make(double decay, double damp) {
        T = dsp::clampd(decay, 0.1, 60.0);
        const double w = dsp::clampd(3 + 7 * (T - 0.3), 3.0, 24.0);
        rm.w = w; rm.d = 1.35 * w; rm.h = dsp::clampd(0.55 * w, 2.4, 13.0); rm.open = false;
        rm.ear.x = 0.027 * rm.w; rm.ear.y = -0.041 * rm.d; rm.ear.z = stage::kEar;
        rm.V = rm.w * rm.d * rm.h; rm.S = 2 * (rm.w * rm.d + rm.w * rm.h + rm.d * rm.h);
        rm.tMix = (20.0 * rm.V / rm.S + 12.0) * 0.001;
        f2 = dsp::clampd(damp, 1000.0, 20000.0);
        const double u = dsp::clampd((f2 - 12000.0) / 8000.0, 0.0, 1.0);
        hiRatio = 0.3 + 0.7 * u * u * (3 - 2 * u);
        // what the walls must swallow for this ring length (Eyring), in the mids and at 6 kHz
        auto rho = [&](double t) { return std::sqrt(std::exp(-0.161 * rm.V / (rm.S * t))); };
        rhoMid = rho(T); rhoHi = rho(rtAt(6000));
        dS = 0.4 * rm.d;            // the sources: four tenths of the room's length in front of the listener
    }
    // seconds to fall 60 dB at f Hz, as the ring's losses play it
    double rtAt(double f) const { const double q = (f / f2) * (f / f2); return T / (1 + (1 / hiRatio - 1) * q / (1 + q)); }
};

// The first echoes of the left and the right source, ready to play: a list of delays, each with its share on the left
// and on the right line of the echoes that met as many walls as it did (one, two or three). All echoes of one such
// group lost the same highs to the walls and were scattered as much, so that is worked once per group, not per echo.
struct EarlyPlan {
    static constexpr int kTaps = 24, kOrders = 3;
    struct Tap { int delay = 0, order = 0; float gl = 0, gr = 0; };
    Tap tap[2][kTaps]; int n[2] = {0, 0};
    float hf[kOrders] = {1, 1, 1}, mir[kOrders] = {1, 1, 1}, sct[kOrders] = {0, 0, 0};   // per group: highs kept, mirrored share, scattered share (amplitudes)
    double energy = 0, energyK[kOrders] = {0, 0, 0};      // of one source's echoes against its direct sound: all, and per group

    void make(const DecayRoom& R, double sr, int maxOrder, double tEnd) {
        energy = 0;
        for (double& v : energyK) v = 0;
        for (int k = 0; k < kOrders; k++) { hf[k] = (float)std::pow(R.rhoHi / R.rhoMid, k + 1); const double m = std::pow(1 - kScatter, k + 1); mir[k] = (float)std::sqrt(m); sct[k] = (float)std::sqrt(1 - m); }
        for (int src = 0; src < 2; src++) {
            stage::Vec p; p.x = (src ? 0.5 : -0.5) * R.dS; p.y = 0.866 * R.dS; p.z = 0.3;
            p = R.rm.inside(p);
            const double r0 = stage::len(p);
            stage::Image im[stage::kMaxImages]; const int ni = R.rm.images(p, maxOrder, im);
            struct Cand { double g, tau, lat; int order; } c[stage::kMaxImages]; int nc = 0;
            for (int i = 0; i < ni; i++) {
                const stage::Image& e = im[i]; const double tau = (e.dist - r0) / stage::kSpeed;
                if (tau >= tEnd || tau < 0 || e.order > kOrders) continue;
                // the direction it left the source in, against the way the source faces (the listener): a voice, an
                // instrument or a loudspeaker sends less sideways and backwards
                const double cs = (e.at.x * e.flip[0] * p.x + e.at.y * e.flip[1] * p.y + e.at.z * e.flip[2] * p.z) / (e.dist * r0);
                const double dir = std::max(0.0, 1 - stage::kDirK[1] + stage::kDirK[1] * cs);
                // an echo within a few milliseconds of the dry sound would colour it (a comb): it is let in softly;
                // the last ones before the ring has formed hand over to it
                const double soon = std::min(1.0, tau / 0.008), x = (tau / tEnd - 0.6) / 0.4, late = x <= 0 ? 1 : std::cos(1.5707963267948966 * x);
                Cand& k = c[nc++];
                k.g = r0 / e.dist * std::pow(R.rhoMid, e.order) * dir * soon * late; k.tau = tau; k.lat = e.at.x / e.dist; k.order = e.order;
            }
            // the loudest ones
            for (int a = 0; a < nc; a++) for (int b = a + 1; b < nc; b++) if (c[b].g > c[a].g) std::swap(c[a], c[b]);
            n[src] = std::min(nc, (int)kTaps);
            for (int i = 0; i < n[src]; i++) {
                Tap& t = tap[src][i]; const Cand& k = c[i];
                t.delay = (int)std::lround(k.tau * sr); t.order = k.order - 1;
                const double a = (k.lat + 1) * 0.7853981633974483;
                t.gl = (float)(k.g * std::cos(a)); t.gr = (float)(k.g * std::sin(a));
                energy += 0.5 * k.g * k.g; energyK[t.order] += 0.5 * k.g * k.g;
            }
        }
    }
};

struct SpaceReverb : Processor {
    static constexpr int kChunk = 64, kBus = 2 * EarlyPlan::kOrders, kVel = 14, kFadeE = 16 * kChunk;      // kFadeE: samples a new room's echoes take to fade in
    RenderContext& ctx; const double sr;
    ring::Ring rg;
    stage::Mirror pre[2], ein[2], sbuf[2];
    dsp::Svf hp[2];
    DecayRoom room;
    EarlyPlan ea, eb; int eFade = 0; bool eMore = false;      // eb fades in over ea; eMore: the room moved on meanwhile
    float dark[kBus] = {}, darkK = 1;           // per line of echoes: the low pass of what the walls dulled
    int velD[2][kVel]; float velG[2][kVel], velU[2][kVel];
    // what the knobs ask (read at the start of a call), and where the sound is on its way there
    bool dirty = true, first = true, light = false;
    double decay = 2.2, damp = 6000, lowcut = 120, duck = 0, lastLow = -1;
    double gEarly = 0, gRing = 0;               // the echoes' and the ring's gain (the wet sound's loudness is in both)
    ring::Set rs; ring::Plan rp; double ringE = 0, lvE = 0, lvK[EarlyPlan::kOrders] = {}, lvHf[EarlyPlan::kOrders] = {};   // what level() works from
    float gE = 0, gR = 0, gK = 0;
    dsp::Smoother wetS, dryS;
    int pd = 0, pdOld = 0, pdWant = 0; double pdX = 1, pdStep = 0;
    double dEnv = 0, dG = 1;
    long quiet = 0, earlyLen = 0; bool asleep = true;

    explicit SpaceReverb(RenderContext& c) : ctx(c), sr(c.sampleRate) {
        rg.prepare(sr, 0.40, 0.05, 0);
        for (auto& m : pre) m.init((int)(1.02 * sr) + kChunk + 8);
        for (auto& m : ein) m.init((int)(0.20 * sr) + kChunk + 8);
        for (auto& m : sbuf) m.init((int)(0.045 * sr) + kChunk + 8);
        wetS.setTime(10, sr); dryS.setTime(10, sr);
        gK = (float)(1 - std::exp(-1 / (0.010 * sr))); pdStep = 1 / (0.03 * sr);
        // what the walls scatter: a sparse filter of random signs, fading, a different one per side (its length: velvet()).
        // Not any draw will do: most colour the sound (one had no lows at all, another a 5 dB hole). These two, out of
        // 400 000, are even within 0.6 dB in every octave from far below one cycle per filter length to far above its
        // tap rate, and have little in common.
        for (int s = 0; s < 2; s++) {
            stage::Rng rng(s ? 0x25439u : 0x24CF0u); double e = 0;
            for (int k = 0; k < kVel; k++) { velU[s][k] = (float)((k + rng.uni()) / kVel); velG[s][k] = (float)(rng.sign() * std::exp(-2.5 * k / kVel)); e += (double)velG[s][k] * velG[s][k]; }
            for (int k = 0; k < kVel; k++) velG[s][k] = (float)(velG[s][k] / std::sqrt(e));
        }
        velvet(0.012);
    }
    // the scatter filter over `sec` seconds (a larger room's walls smear an echo longer)
    void velvet(double sec) { for (int s = 0; s < 2; s++) for (int k = 0; k < kVel; k++) velD[s][k] = (int)(velU[s][k] * std::min(0.04, std::max(0.004, sec)) * sr); }
    bool runsOnSilence() const override { return true; }      // the room rings on after the input stops
    double tailSleepSec() const override { return 3; }
    void set(const JValue& np) override { Processor::set(np); dirty = true; }
    void flushTiny() override { z(dEnv); }

    static double num(double v, double d, double lo, double hi) { return std::isfinite(v) ? dsp::clampd(v, lo, hi) : d; }

    // the knobs, read once per call when something changed
    void targets() {
        const double dec = num(p.num("decay"), 2.2, 0.1, 60), dmp = num(p.num("damp"), 6000, 1000, 20000);
        const JValue& q = p.at("_sq"); const std::string nq = q.t == JValue::String ? q.s : std::string();
        const bool lt = nq == "classic" || nq == "eco";      // (the ring fades out and starts anew for the other form, the echoes fade over)
        const double lc = num(p.num("lowcut"), 120, 20, 1000);
        { const double dk = p.nnNum("duck", 0) / 100; duck = std::isfinite(dk) ? dsp::clampd(dk, 0, 1) : 0; }
        const double mix = num(p.num("mix"), 25, 0, 100);
        if (first) { wetS.snap(mix / 100 * 1.4); dryS.snap(1 - mix / 200); } else { wetS.set(mix / 100 * 1.4); dryS.set(1 - mix / 200); }
        if (first || dec != decay || dmp != damp || lt != light) { decay = dec; damp = dmp; light = lt; lowcut = lc; build(); }
        else if (lc != lowcut) { lowcut = lc; level(); }
        first = false;
    }
    // the room for this Decay and Damp: its ring, its first echoes and how loud each is
    void build() {
        room.make(decay, damp);
        ring::Set s;
        s.lines = light ? 16 : 32; s.seed = 3;
        s.tMin = dsp::clampd(0.5 * room.rm.tMix, 0.008, 0.060); s.tMax = std::min(0.39, 6.5 * s.tMin); s.dif = dsp::clampd(0.9 * s.tMin, 0.006, 0.045);
        s.rt[0] = s.rt[1] = room.T; s.rt[2] = room.T * room.hiRatio; s.f2 = room.f2;
        rg.set(s);
        const ring::Plan pl = rg.planOf(s);
        const double start = pl.firstSec(sr) + 0.5 * s.dif;
        // the first echoes: at once while nothing sounds, else faded in over the old room's (one fade at a time)
        EarlyPlan now; EarlyPlan& e = asleep ? ea : eFade > 0 ? now : eb;
        e.make(room, sr, light ? 2 : 3, 1.25 * room.rm.tMix);
        if (asleep) eFade = 0; else if (eFade > 0) eMore = true; else eFade = kFadeE;
        // The ring against the direct sound of a source dS metres away: the room's whole diffuse sound, 16 pi T / (0.161 V)
        // for a source 1 m away that sends the same everywhere; a source that faces the listener gives the walls less;
        // what falls before the ring has begun belongs to the first echoes.
        ringE = 16 * stage::kPi * room.T / (0.161 * room.rm.V) * room.dS * room.dS * stage::dirPower(1) * std::exp(-13.815510557964274 * start / room.T);
        rs = s; rp = pl; lvE = e.energy;
        for (int k = 0; k < EarlyPlan::kOrders; k++) { lvK[k] = e.energyK[k]; lvHf[k] = e.hf[k]; }
        level();
        darkK = (float)(1 - std::exp(-2 * stage::kPi * std::min(room.f2, 0.45 * sr) / sr));
        earlyLen = (long)((1.25 * room.rm.tMix + 0.075) * sr);
        if (asleep) velvet(0.35 * room.rm.tMix);
        if (asleep) { gE = (float)gEarly; gR = (float)gRing; }
    }

    // how loud the echoes and the ring are
    void level() {
        const double midE = std::max(1e-9, rp.energy(rs, sr, 1));
        // Loudness. The old tail was nearly as loud at every frequency; this room's highs die sooner, so its steady
        // sound has less top. What that takes from the loudness of music is given back to the whole wet sound: a
        // preset is as loud as it was, and a little warmer. Loudness as a meter hears it (the K curve of ITU-R
        // BS.1770) for a sound with music's long-term spectrum (even per octave up to 1 kHz, 3 dB an octave less
        // above), behind the low cut. `was`: the old device's sum, `has`: this one's at the same energy.
        double has = 0, was = 0;
        for (int j = 0; j < 18; j++) {
            const double f = 45 * std::pow(2.0, 0.5 * j);                    // 45 Hz to 16 kHz in half octaves
            const double a = (f / 1681.0) * (f / 1681.0), b = std::pow(f / 38.0, 4), c = (f / lowcut) * (f / lowcut);
            const double wt = (1 + 1.5118864 * a / (1 + a)) * b / (1 + b) / std::max(1.0, f / 1000) * c * c / ((1 - c) * (1 - c) + c / 1.2589254);
            const double x = (f / room.f2) * (f / room.f2);
            double ee = 0; for (int k = 0; k < EarlyPlan::kOrders; k++) ee += lvK[k] * (1 + lvHf[k] * lvHf[k] * x) / (1 + x);
            has += wt * (ee + ringE * rp.energyFor(sr, room.rtAt(f)) / midE); was += wt * (lvE + ringE) * oldWetTone(f);
        }
        const double all = std::sqrt(oldWetEnergy(room.T) / std::max(1e-9, lvE + ringE) * was / std::max(1e-9, has));
        gEarly = all; gRing = all * std::sqrt(ringE / midE);
    }

    void process(const float* iL, const float* iR, float* oL, float* oR, int n) override {
        NodeFloatState fz_;
        if (dirty || first) { targets(); dirty = false; }
        // pre-delay: the knob, or a note length at the song's tempo (at most 1 s)
        {
            double sec = num(p.nnNum("predelay", 0), 0, 0, 1000) / 1000;
            const JValue& ps = p.at("psync");
            if (ps.t == JValue::String && ps.s != "free") { const double m = tdl::TDelay::syncs(ps.s); if (m > 0) sec = std::min(1.0, m * 60 / std::max(1.0, double(ctx.bpm))); }
            pdWant = (int)std::lround(std::min(1.0, sec) * sr);
        }
        // the low cut: 12 dB an octave, with the old device's 1 dB rise at the corner
        if (lowcut != lastLow) { for (auto& f : hp) f.set(lowcut, 1.1220185, sr, dsp::Svf::HP); lastLow = lowcut; }
        if (!iR) iR = iL;
        // in pieces of at most 64 samples; a fade ends where a piece ends, so the sound does not depend on the call's length
        for (int at = 0; at < n;) {
            int m = std::min((int)kChunk, n - at);
            if (eFade > 0) m = std::min(m, eFade);
            chunk(iL + at, iR + at, oL + at, oR + at, m);
            at += m;
        }
    }

  private:
    // the lines of echoes (left and right for each number of walls met): every tap's run of past sound times its share
    void echoes(const EarlyPlan& e, float bus[kBus][kChunk], int n) const {
        for (int b = 0; b < kBus; b++) for (int t = 0; t < n; t++) bus[b][t] = 0;
        for (int src = 0; src < 2; src++) for (int i = 0; i < e.n[src]; i++) {
            const EarlyPlan::Tap& tp = e.tap[src][i]; const float* r = ein[src].past(n + tp.delay);
            float* yl = bus[2 * tp.order]; float* yr = bus[2 * tp.order + 1]; const float gl = tp.gl, gr = tp.gr;
            if (gl > 1e-6f) for (int t = 0; t < n; t++) yl[t] += gl * r[t];
            if (gr > 1e-6f) for (int t = 0; t < n; t++) yr[t] += gr * r[t];
        }
    }

    void chunk(const float* iL, const float* iR, float* oL, float* oR, int n) {
        float peak = 0; for (int t = 0; t < n; t++) peak = std::max(peak, std::max(std::fabs(iL[t]), std::fabs(iR[t])));
        if (asleep) { pd = pdOld = pdWant; pdX = 1; gE = (float)gEarly; gR = (float)gRing; }      // nothing rings: every knob is where it is asked
        if (peak > 1e-7f) { quiet = 0; asleep = false; }
        if (asleep) {      // the dry sound alone
            for (int t = 0; t < n; t++) { wetS.tick(); const float g = (float)dryS.tick(); oL[t] = iL[t] * g; oR[t] = iR[t] * g; }
            return;
        }
        float x[2][kChunk], wet[2][kChunk];
        // pre-delay (a new length fades in over 30 ms), then the low cut
        if (pdX >= 1 && pd != pdWant) { pdOld = pd; pd = pdWant; pdX = 0; }
        const double x0 = pdX;
        for (int ch = 0; ch < 2; ch++) {
            const float* in = ch ? iR : iL;
            pre[ch].write(in, n);
            const float* a = pre[ch].past(n + pd); dsp::Svf& f = hp[ch];
            if (x0 < 1) {
                const float* b = pre[ch].past(n + pdOld); double xf = x0;
                for (int t = 0; t < n; t++) { xf = std::min(1.0, xf + pdStep); f.tick(b[t] + (a[t] - b[t]) * xf); x[ch][t] = (float)f.hp; }
            } else for (int t = 0; t < n; t++) { f.tick(a[t]); x[ch][t] = (float)f.hp; }
        }
        if (x0 < 1) pdX = std::min(1.0, x0 + pdStep * n);
        // the first echoes
        ein[0].write(x[0], n); ein[1].write(x[1], n);
        float bus[kBus][kChunk]; float eMix = 0;      // eMix: how far the new room's echoes are in
        echoes(ea, bus, n);
        if (eFade > 0) {      // a new room's echoes fade in over the old room's
            float nb[kBus][kChunk]; echoes(eb, nb, n);
            const float f0 = (float)(kFadeE - eFade) / (float)kFadeE, df = 1.f / (float)kFadeE;
            for (int b = 0; b < kBus; b++) for (int t = 0; t < n; t++) bus[b][t] += (nb[b][t] - bus[b][t]) * (f0 + df * (float)(t + 1));
            eMix = f0 + df * (float)n;
            if ((eFade -= n) <= 0) { eFade = 0; eMix = 0; ea = eb; if (eMore) { eMore = false; eb.make(room, sr, light ? 2 : 3, 1.25 * room.rm.tMix); eFade = kFadeE; } }
        }
        // per group: the highs the walls took; then its mirrored share straight out, its scattered share through the sparse filter
        float hf[EarlyPlan::kOrders], mir[EarlyPlan::kOrders], sct[EarlyPlan::kOrders];
        for (int k = 0; k < EarlyPlan::kOrders; k++) { hf[k] = ea.hf[k] + (eb.hf[k] - ea.hf[k]) * eMix; mir[k] = ea.mir[k] + (eb.mir[k] - ea.mir[k]) * eMix; sct[k] = ea.sct[k] + (eb.sct[k] - ea.sct[k]) * eMix; }
        for (int s = 0; s < 2; s++) {
            float sc[kChunk]; float* w = wet[s];
            for (int t = 0; t < n; t++) w[t] = sc[t] = 0;
            for (int k = 0; k < EarlyPlan::kOrders; k++) {
                const float* y = bus[2 * k + s]; float d = dark[2 * k + s]; const float h = hf[k], m = mir[k], c = sct[k];
                for (int t = 0; t < n; t++) { d += darkK * (y[t] - d); const float v = d + h * (y[t] - d); w[t] += m * v; sc[t] += c * v; }
                dark[2 * k + s] = d;
            }
            sbuf[s].write(sc, n);
            for (int k = 0; k < kVel; k++) { const float* r = sbuf[s].past(n + velD[s][k]); const float g = velG[s][k]; for (int t = 0; t < n; t++) w[t] += g * r[t]; }
        }
        // the ring
        float rl[kChunk], rr[kChunk];
        rg.process(x[0], x[1], rl, rr, n);
        // out: the wet sound's level, the duck, the mix
        const double ca = std::exp(-1 / (.003 * sr)), cr = std::exp(-1 / (.25 * sr)), cg = std::exp(-1 / (.002 * sr));
        const bool ducking = duck > 0 || dG < .99999;
        float outPeak = 0;
        for (int t = 0; t < n; t++) {
            gE += gK * ((float)gEarly - gE); gR += gK * ((float)gRing - gR);
            double wl = (double)wet[0][t] * gE + (double)rl[t] * gR, wr = (double)wet[1][t] * gE + (double)rr[t] * gR;
            outPeak = std::max(outPeak, (float)std::max(std::fabs(wl), std::fabs(wr)));
            if (ducking) {      // the dry sound's level lowers the wet sound (3 ms up, 250 ms down)
                const double xa = std::fabs((double)iL[t]), xb = std::fabs((double)iR[t]), m = xa > xb ? xa : xb;
                dEnv = m > dEnv ? dEnv * ca + m * (1 - ca) : dEnv * cr + m * (1 - cr);
                const double tg = 1 - duck * std::min(1.0, dEnv * 3); dG = tg + (dG - tg) * cg;
                wl *= dG; wr *= dG;
            }
            const double gw = wetS.tick(), gd = dryS.tick();
            oL[t] = (float)(iL[t] * gd + wl * gw); oR[t] = (float)(iR[t] * gd + wr * gw);
        }
        if (!ducking) { dEnv = 0; dG = 1; }
        if (peak <= 1e-7f && outPeak < 1e-7f) {
            quiet += n;
            if (quiet > earlyLen + pd + (long)(0.05 * sr) && rg.sleeping()) {
                asleep = true; quiet = 0;
                for (auto& m : pre) m.clear();
                for (auto& m : ein) m.clear();
                for (auto& m : sbuf) m.clear();
                for (auto& f : hp) f.reset();
                for (float& d : dark) d = 0;
                dEnv = 0; dG = 1;
                if (eFade > 0) { ea = eb; eFade = 0; if (eMore) { eMore = false; ea.make(room, sr, light ? 2 : 3, 1.25 * room.rm.tMix); } }
            }
        } else quiet = 0;
    }
};

}  // namespace rvb
}  // namespace al
