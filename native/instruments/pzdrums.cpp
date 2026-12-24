// The drum designers (presets "zsnare", "zclap", "zhat", "ztom"), native (task NI). Written fresh in C++ on native/dsp
// after the app's PZR recipes (lane L's SND-8a: B20 band-limited hat squares with an anti-aliased drive, B21 "Vel to
// tone" and "Variation"). As in the app, a hit is rendered once per setting (normalised to 0.95, the last 4 ms faded)
// and played per note at velocity x Level x 1.1:
//   snare  a two-sine body with a pitch drop, high-passed noise (Noise colour, Snap, Noise decay), a rattle band, a click
//   clap   Hands bursts of band-passed noise, Spread apart, the last one the Tail, a little Room
//   hat    six band-limited metal squares (Pitch) and Noise, Low cut, a Tone band, Decay, Drive (ADAA tanh)
//   tom    a sine with a pitch drop, a fifth (Skin), a click and noise; the Tom follows the key (C3 = the set pitch)
// Vel to tone: a soft low pass that closes on quiet hits (22 kHz x 0.04^(Vel to tone x (1 - velocity))). Variation:
// four takes of the hit (other noise, a pitch 0.2 to 0.4 % off) chosen per hit, never the same take twice in a row.
// A hat chokes the hat before it in 4 ms. H20: Level glides (5 ms); a sound knob turned while a hit sounds renders the
// new hit and crossfades the sounding one into it at the same place (6 ms, at most every 25 ms), as the Kick does.
//
// Where a hit is made (task SE1, 23 Dec 2026). A hit used to be rendered whole at the note that first needed it, in the
// middle of the sound: a Tom on a new key cost 14 ms in one block of 2.7 ms. Now:
//   - the Tom renders only as far as it plays (TomGen). The level needs the hit's peak: the start is rendered until the
//     rest provably stays under the peak found (every part of the Tom only falls), a few ms of sound; same samples as before;
//   - with Variation on, the four takes of Snare, Clap and Hat are made when the settings arrive (the control side);
//   - a setting is looked up once per hit, not by name for every sample (PzPar).
#include <cmath>
#include <map>
#include <memory>
#include <vector>
#include "../dsp/al_dsp.h"
#include "instrument.h"

namespace al {
namespace inst {

namespace {
enum PzTy { pzSnare, pzClap, pzHat, pzTom };

// the app's pzRng (xorshift32, output in [-1, 1))
struct PzRng {
    int32_t s;
    explicit PzRng(int seed) : s(seed ? seed : 1) {}
    double next() {
        s ^= (int32_t)((uint32_t)s << 13); s ^= (int32_t)((uint32_t)s >> 17); s ^= (int32_t)((uint32_t)s << 5);
        return ((double)(uint32_t)s / 4294967296.0) * 2 - 1;
    }
};
struct PzLp { double a = 0, y = 0; PzLp(double f, double sr) { a = 1 - std::exp(-dsp::kTau * std::min(f, sr * .45) / sr); } double tick(double x) { y += a * (x - y); return y; } };
struct PzBp {   // band pass with 0 dB at the centre (the app's pzSVF)
    dsp::Svf f; PzBp(double fc, double q, double sr) { f.set(std::min(fc, sr * .45), std::max(.3, q), sr); }
    double tick(double x) { return f.tickMode(x, dsp::Svf::BP); }
};
inline double pzDrive(double x, double k) { if (k <= 0) return x; const double g = 1 + k / 22; return std::tanh(x * g) / std::tanh(g); }

// a setting by name, looked up in the map once per place in the code that asks for it (the same text in the code is the
// same address every time, so the address is the key), not for every sample
struct PzPar {
    const std::map<std::string, double>& P;
    mutable const char* k[40]; mutable double v[40]; mutable int n = 0;
    explicit PzPar(const std::map<std::string, double>& p) : P(p) {}
    double operator()(const char* key) const {
        for (int i = 0; i < n; i++) if (k[i] == key) return v[i];
        const auto it = P.find(key); const double x = it == P.end() ? 0.0 : it->second;
        if (n < 40) { k[n] = key; v[n] = x; n++; }
        return x;
    }
};

// The Tom, one sample at a time: a sine with a pitch drop, a fifth (Skin), a click and noise.
struct TomGen {
    double sr, tune, sweep, body, skin, click, noise, dec, drive; long n, i = 0;
    PzRng R; PzLp hp; double p1 = 0, p2 = 0;
    TomGen(const std::map<std::string, double>& P, double sr_, int sd, double rate) : sr(sr_), R(17 + sd * 7919), hp(2500, sr_) {
        const PzPar g(P);
        tune = g("tune") * rate; sweep = g("sweep"); body = g("body"); skin = g("skin"); click = g("click"); noise = g("noise"); dec = g("dec"); drive = g("drive");
        n = (long)std::ceil(sr * (dec * 1.3 + .06));
    }
    double one() {
        const double t = i++ / sr, fm = tune * (1 + sweep / 100 * 1.8 * std::exp(-t / (.03 + sweep / 100 * .03)));
        p1 += dsp::kTau * fm / sr; p2 += dsp::kTau * fm * 1.5 / sr;
        const double e = std::exp(-t / (dec * .4 + .01)), nz = R.next(); const double h = nz - hp.tick(nz);
        const double ck = h * std::exp(-t / .004) * click / 100;
        return pzDrive(std::sin(p1) * e * body / 100 + std::sin(p2) * e * e * .25 * skin / 100 + ck * .6 + R.next() * .1 * noise / 100 * std::exp(-t / (dec * .2 + .01)), drive);
    }
    // no sample from number j on is louder than this: each part at its envelope (the sines at most 1, the high-passed noise
    // at most 2, the noise at most 1); the envelopes only fall and the drive keeps the order
    double ceilFrom(long j) const {
        const double t = j / sr, e = std::exp(-t / (dec * .4 + .01));
        return pzDrive(e * body / 100 + e * e * .25 * skin / 100 + 2 * std::exp(-t / .004) * click / 100 * .6 + .1 * noise / 100 * std::exp(-t / (dec * .2 + .01)), drive);
    }
};

// A rendered hit. Whole (Snare, Clap, Hat) or made as far as it is played (the Tom): need() before reading.
struct Hit {
    std::vector<float> whole; std::unique_ptr<float[]> part; const float* d = nullptr; size_t n = 0, done = 0;
    std::unique_ptr<TomGen> gen; double nm = 1; long fd = 0;
    explicit Hit(std::vector<float>&& w) : whole(std::move(w)), d(whole.data()), n(whole.size()), done(whole.size()) {}
    Hit(const std::map<std::string, double>& P, double sr, int sd, double rate) : gen(new TomGen(P, sr, sd, rate)) {
        TomGen& G = *gen; n = (size_t)std::max(0L, G.n); part.reset(new float[n + 1]); d = part.get();
        fd = std::min((long)n, (long)std::floor(sr * .004));
        // the start, until the rest cannot hold the peak (asked every 32 samples; a silent Tom ends at once)
        std::vector<double> head; head.reserve(4096); double pk = 0;
        while ((size_t)G.i < n) {
            if (!(G.i & 31) && G.i) { const double c = G.ceilFrom(G.i); if (c * 1.000001 < pk || c == 0) break; }
            const double x = G.one(); head.push_back(x); pk = std::max(pk, std::fabs(x));
        }
        nm = pk > 0 ? .95 / pk : 1;
        for (size_t k = 0; k < head.size(); k++) put(k, head[k]);
        done = head.size();
        if (done >= n) gen.reset();
    }
    void put(size_t k, double x) {   // normalised to 0.95, the last 4 ms faded (the app's pzBuf)
        float o = (float)(x * nm);
        if (k + (size_t)fd >= n) o *= (float)(long)(n - 1 - k) / fd;
        part[k] = o;
    }
    void need(size_t upto) {
        if (done >= n) return;
        upto = std::min(n, upto);
        while (done < upto) { put(done, gen->one()); done++; }
        if (done >= n) gen.reset();
    }
    size_t size() const { return n; }
};
using HitBuf = std::shared_ptr<Hit>;

std::vector<float> renderPz(PzTy ty, const std::map<std::string, double>& P, double sr, int sd, double rate) {
    const PzPar g(P);
    // every setting once, by name; the loops below use the numbers (the same values, so the same samples as before)
    const double g_bd = g("bd"), g_bl = g("bl"), g_body = g("body"), g_bursts = g("bursts"), g_click = g("click"), g_dec = g("dec"), g_drive = g("drive"), g_freq = g("freq"), g_hp = g("hp"), g_nd = g("nd"), g_nhp = g("nhp"), g_nlp = g("nlp"), g_noise = g("noise"), g_pitch = g("pitch"), g_q = g("q"), g_rattle = g("rattle"), g_room = g("room"), g_snap = g("snap"), g_spread = g("spread"), g_sweep = g("sweep"), g_tail = g("tail"), g_tone = g("tone"), g_tune = g("tune");
    std::vector<double> d;
    if (ty == pzSnare) {
        const double tune = g_tune * rate, L = g_dec * 1.3 + .06; const long n = (long)std::ceil(sr * L); d.assign(n, 0);
        const double bl = P.count("bl") ? g_bl / 100 : 1;   // Body length: the body alone dies sooner or later; Decay stays the length of the hit
        // Noise top: a 12 dB low pass on the noise alone, off at 16 kHz (the noise as it always was)
        const bool topOn = P.count("nlp") && g_nlp < 15999; dsp::Svf top; if (topOn) top.set(std::min(g_nlp, sr * .45), .7, sr);
        PzRng R(7 + sd * 7919); PzLp hp(g_nhp, sr), lp(std::min(16000.0, g_nhp * 3 + 4000), sr); PzBp bp(g_nhp * 1.6, .9, sr);
        double p1 = 0, p2 = 0;
        for (long i = 0; i < n; i++) {
            const double t = i / sr, fm = tune * (1 + g_sweep / 100 * 2.6 * std::exp(-t / .014));
            p1 += dsp::kTau * fm / sr; p2 += dsp::kTau * fm * 1.62 / sr;
            const double body = (std::sin(p1) * .85 + std::sin(p2) * .3 * g_tone / 100) * std::exp(-t / (g_dec * .34 * bl + .008));
            const double nz = R.next(); const double h = nz - hp.tick(nz); const double b = lp.tick(h);
            double nraw = b * .7 + bp.tick(nz) * .5 * g_rattle / 100;
            if (topOn) nraw = top.tickMode(nraw, dsp::Svf::LP);
            const double nf = nraw * std::min(1.0, t / .0006) * std::exp(-t / (g_nd * .45 + .01));
            const double ck = R.next() * std::exp(-t / .0016) * g_click / 100;
            d[i] = pzDrive(body * g_body / 100 * 1.1 + nf * g_snap / 100 * 1.2 + ck * .9, g_drive);
        }
    } else if (ty == pzClap) {
        const int nb = (int)std::lround(g_bursts); const double sp = g_spread / 1000 / rate, freq = g_freq * rate;
        const double L = nb * sp + g_tail * 1.5 + .1; const long n = (long)std::ceil(sr * L); d.assign(n, 0);
        PzRng R(11 + sd * 7919); PzBp bp(freq, g_q, sr), bp2(freq * 1.9, 1.2, sr); PzLp lp(freq * 3.5, sr);
        const double last = (nb - 1) * sp;
        for (long i = 0; i < n; i++) {
            const double t = i / sr; double env = 0;
            for (int k = 0; k < nb; k++) {
                const double tk = k * sp * (1 + .12 * std::sin(k * 5.1)), dt = t - tk;
                if (dt < 0) continue;
                if (k < nb - 1) env += std::exp(-dt / (g_bd / 1000 + .0008)) * (dt < .0006 ? dt / .0006 : 1) * .8;
                else env += std::exp(-dt / (g_tail * .4 + .01)) * (dt < .0008 ? dt / .0008 : 1);
            }
            const double nz = R.next(); const double a = lp.tick(bp.tick(nz) + bp2.tick(nz) * .35);
            d[i] = pzDrive(a * env, g_drive) + (t > last ? nz * .05 * std::exp(-(t - last) / (g_room * .5 + .01)) * g_room / 100 : 0);
        }
    } else if (ty == pzHat) {
        const double L = g_dec * 1.5 + .05; const long n = (long)std::ceil(sr * L); d.assign(n, 0);
        PzRng R(13 + sd * 7919); PzLp hp(g_hp, sr); PzBp bp(g_tone, 1.1, sr);
        static const double fr0[6] = {205.3, 304.4, 369.6, 522.7, 540, 800};
        dsp::Osc o[6];
        for (int k = 0; k < 6; k++) { o[k].setFreq(fr0[k] * g_pitch / 9 * rate, sr); o[k].reset(0); }
        // the drive: ADAA tanh at 2x (the app's B20 shaper), the level kept by 1 / tanh(gain)
        const double gk = 1 + g_drive / 22, tgk = std::tanh(gk);
        dsp::Adaa sh; sh.setCurve(dsp::Adaa::Tanh);
        dsp::Oversample2x<> os;
        const bool drv = g_drive > 0;
        for (long i = 0; i < n; i++) {
            const double t = i / sr; double m = 0;
            for (int k = 0; k < 6; k++) m += o[k].tick(dsp::Osc::Square) * (k % 2 ? .8 : 1);
            m /= 5;
            const double nz = R.next(); double x = m * (1 - g_noise / 100) + nz * g_noise / 100;
            x = x - hp.tick(x); x = x * .6 + bp.tick(x) * 1.3;
            const double env = std::exp(-t / (g_dec * .45 + .003)) * (t < .0004 ? t / .0004 : 1);
            if (drv) d[i] = os.process(x * env * gk, [&](double a) { return sh.tick(a); }) / tgk;
            else d[i] = x * env;
        }
    } else {
        TomGen G(P, sr, sd, rate); d.assign(std::max(0L, G.n), 0);
        for (double& x : d) x = G.one();
    }
    // normalise to 0.95 and fade the last 4 ms (the app's pzBuf)
    double pk = 0; for (double x : d) pk = std::max(pk, std::fabs(x));
    const double nm = pk > 0 ? .95 / pk : 1; const long fd = std::min((long)d.size(), (long)std::floor(sr * .004));
    std::vector<float> out(d.size());
    for (size_t i = 0; i < d.size(); i++) out[i] = (float)(d[i] * nm);
    for (long i = 0; i < fd; i++) out[out.size() - 1 - i] *= (float)i / fd;
    return out;
}
}  // namespace

class PzDrum : public Instrument {
public:
    explicit PzDrum(PzTy ty) : ty_(ty) {}
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> S = {
            {"tune", "Tune", "Hz", 100, 420, 190}, {"sweep", "Pitch drop", "%", 0, 100, 45}, {"body", "Body", "%", 0, 100, 70},
            {"tone", "Overtone", "%", 0, 100, 50}, {"snap", "Snap", "%", 0, 100, 75}, {"nhp", "Noise colour", "Hz", 600, 9000, 2200},
            {"nd", "Noise decay", "s", .04, .6, .16}, {"rattle", "Rattle", "%", 0, 100, 35}, {"click", "Click", "%", 0, 100, 35},
            {"dec", "Decay", "s", .06, .8, .2}, {"drive", "Drive", "%", 0, 100, 15}, {"gain", "Level", "x%", 0, 1, .8},
            {"vt", "Vel to tone", "%", 0, 100, 0}, {"rr", "Variation", "%", 0, 100, 0}, {"bl", "Body length", "%", 2, 200, 100}, {"nlp", "Noise top", "Hz", 2000, 16000, 16000}};
        static const std::vector<ParamInfo> C = {
            {"bursts", "Hands", "", 2, 8, 4}, {"spread", "Spread", "ms", 5, 24, 11}, {"bd", "Burst", "ms", 2, 20, 6},
            {"tail", "Tail", "s", .04, .7, .18}, {"freq", "Tone", "Hz", 600, 4000, 1500}, {"q", "Focus", "", .4, 6, 1.6},
            {"room", "Room", "%", 0, 100, 30}, {"drive", "Drive", "%", 0, 100, 12}, {"gain", "Level", "x%", 0, 1, .8},
            {"vt", "Vel to tone", "%", 0, 100, 0}, {"rr", "Variation", "%", 0, 100, 0}};
        static const std::vector<ParamInfo> H = {
            {"pitch", "Pitch", "", 4, 20, 9}, {"tone", "Tone", "Hz", 3000, 14000, 8000}, {"hp", "Low cut", "Hz", 2000, 12000, 6500},
            {"noise", "Noise", "%", 0, 100, 20}, {"dec", "Decay", "s", .015, 1.2, .08}, {"drive", "Drive", "%", 0, 100, 10},
            {"gain", "Level", "x%", 0, 1, .7}, {"vt", "Vel to tone", "%", 0, 100, 0}, {"rr", "Variation", "%", 0, 100, 0}};
        static const std::vector<ParamInfo> T = {
            {"tune", "Tune", "Hz", 60, 520, 120}, {"sweep", "Pitch drop", "%", 0, 100, 40}, {"body", "Body", "%", 0, 100, 90},
            {"skin", "Skin", "%", 0, 100, 30}, {"click", "Click", "%", 0, 100, 30}, {"noise", "Noise", "%", 0, 100, 10},
            {"dec", "Decay", "s", .08, 1.4, .4}, {"drive", "Drive", "%", 0, 100, 10}, {"gain", "Level", "x%", 0, 1, .8},
            {"vt", "Vel to tone", "%", 0, 100, 0}, {"rr", "Variation", "%", 0, 100, 0}};
        return ty_ == pzSnare ? S : ty_ == pzClap ? C : ty_ == pzHat ? H : T;
    }
    void setJson(const JValue& o) override { Instrument::setJson(o); cache_.clear(); warm(); }   // control side: render now

protected:
    void reset() override {
        for (V& v : v_) v.on = false;
        gS_.setTime(5, sr_); gS_.snap(p("gain")); morph_ = false; since_ = 1L << 30; hits_ = 0; lastSd_ = -1; cache_.clear();
        warm();
    }
    void settle() override { gS_.snap(p("gain")); morph_ = false; }
    void changed(const std::string& key) override {
        if (key == "gain") { gS_.set(p("gain")); return; }
        if (key == "vt") { for (V& v : v_) if (v.on) setTone(v); return; }   // Vel to tone: the sounding hits' filter follows
        if (key == "rr") return;   // the next hit
        dirty_ = true; morph_ = true;
    }
    void onNoteOn(int pitch, double vel) override {
        // Variation: one of four takes, from a hash of the hit's number, never the same take twice in a row
        int sd = 0; double rate = 1;
        const double rr = p("rr");
        if (rr > 0) {
            const uint32_t h = (uint32_t)(++hits_) * 0x9E3779B1u;
            sd = (int)((h >> 27) & 3);
            if (sd == lastSd_) sd = (sd + 1) & 3;
            lastSd_ = sd;
            static const double dr[4] = {0, .004, -.003, .002};
            rate = 1 + dr[sd] * rr / 100;
        }
        const int semis = ty_ == pzTom ? pitch - 60 : 0;   // the Tom follows the key
        HitBuf h = hitFor(semis, sd);
        // a hat chokes the hat before it (4 ms)
        if (ty_ == pzHat) for (V& v : v_) if (v.on && !v.fade) v.fade = v.fadeN = std::max(1, (int)(.004 * sr_));
        V* slot = nullptr;
        for (V& v : v_) if (!v.on) { slot = &v; break; }
        if (!slot) { slot = &v_[0]; for (V& v : v_) if (v.pos > slot->pos) slot = &v; }
        V& v = *slot;
        v = V(); v.on = true; v.buf = h; v.pos = 0; v.rate = rate; v.vel = vel; v.semis = semis; v.sd = sd;
        setTone(v);
        morph_ = false;
    }
    void onNoteOff(int) override {}   // a hit plays to its end
    void onAllOff() override { for (V& v : v_) if (v.on && !v.fade) v.fade = v.fadeN = std::max(1, (int)(.005 * sr_)); }
    void renderSpan(float* L, float* R, int n) override {
        if (morph_ && since_ >= (long)(.025 * sr_)) {
            morph_ = false;
            bool any = false; for (V& v : v_) any = any || (v.on && !v.fade);
            if (any) { remorph(); since_ = 0; }
        }
        since_ += n;
        for (V& v : v_) if (v.on) v.buf->need((size_t)(v.pos + v.rate * n) + 3);   // the Tom: made as far as this block reads
        for (int i = 0; i < n; i++) {
            double s = 0;
            for (V& v : v_) {
                if (!v.on) continue;
                const float* b = v.buf->d;
                // Variation's take plays a little off speed (linear read)
                const size_t i0 = (size_t)v.pos; if (i0 + 1 >= v.buf->size()) { v.on = false; v.buf.reset(); continue; }
                const double f = v.pos - (double)i0;
                double x = b[i0] + (b[i0 + 1] - b[i0]) * f;
                // Vel to tone: the low pass blends in and its corner moves in about 6 ms (a knob turned while it sounds)
                if (v.lpOn || v.w > 0) {
                    const double tw = v.lpOn ? 1 : 0;
                    if (v.fq != v.fqT || v.w != tw) {
                        v.fq = v.fqT + (v.fq - v.fqT) * kC; if (std::fabs(v.fq - v.fqT) < .5) v.fq = v.fqT;
                        v.w = tw + (v.w - tw) * kC; if (std::fabs(v.w - tw) < 1e-4) v.w = tw;
                        v.lp.set(v.fq, .5, sr_);
                    }
                    x += (v.lp.tickMode(x, dsp::Svf::LP) - x) * v.w;
                }
                x *= v.vel * 1.1;
                if (v.fin) { x *= 1.0 - (double)v.fin / v.finN; v.fin--; }
                if (v.fade) { x *= (double)v.fade / v.fadeN; if (--v.fade == 0) { v.on = false; v.buf.reset(); } }
                v.pos += v.rate;
                s += x;
            }
            const double g = gS_.tick();
            L[i] = R[i] = (float)(s * g);
        }
    }

private:
    struct V {
        bool on = false, lpOn = false; HitBuf buf; double pos = 0, rate = 1, vel = 1, fq = 20000, fqT = 20000, w = 0; int semis = 0, sd = 0, fade = 0, fadeN = 1, fin = 0, finN = 1;
        dsp::Svf lp;
    };
    void setTone(V& v) {
        const double vt = p("vt");
        const double fq = 22000 * std::pow(.04, vt / 100 * (1 - dsp::clampd(v.vel, 0, 1)));
        v.lpOn = vt > 0 && fq < 20000;
        v.fqT = std::min(20000.0, fq);
        if (!v.on || v.buf == nullptr || v.pos == 0) { v.fq = v.fqT; v.w = v.lpOn ? 1 : 0; v.lp.set(v.fq, .5, sr_); }   // a new hit: at once (Q 0.5, the app's)
    }
    std::map<std::string, double> vals() const { std::map<std::string, double> m; for (const ParamInfo& pi : params()) m[pi.key] = p(pi.key); return m; }
    // the hits a note can ask for without a new key: the plain one, with Variation on its four takes (the Tom makes its own
    // as it plays)
    void warm() { hitFor(0, 0); if (ty_ != pzTom && p("rr") > 0) for (int sd = 1; sd < 4; sd++) hitFor(0, sd); }
    HitBuf hitFor(int semis, int sd) {
        if (dirty_) { cache_.clear(); dirty_ = false; }
        const int key = semis * 4 + sd;
        auto it = cache_.find(key);
        if (it != cache_.end()) return it->second;
        if (cache_.size() > 64) cache_.clear();
        const double rate = std::exp2(semis / 12.0);
        if (ty_ == pzTom) return cache_[key] = std::make_shared<Hit>(vals(), sr_, sd, rate);
        return cache_[key] = std::make_shared<Hit>(renderPz(ty_, vals(), sr_, sd, rate));
    }
    // a sound knob moved while hits sound: each goes on in the new hit from the same place, crossfaded in 6 ms
    void remorph() {
        const int xf = std::max(1, (int)(.006 * sr_));
        for (V& x : v_) {
            if (!x.on || x.fade) continue;
            HitBuf h = hitFor(x.semis, x.sd);
            if (h == x.buf) continue;
            V* slot = nullptr;
            for (V& y : v_) if (!y.on) { slot = &y; break; }
            if (!slot) continue;
            *slot = x; slot->buf = h; slot->fin = slot->finN = xf; slot->fade = 0; slot->on = slot->pos + 1 < (double)h->size();
            x.fade = x.fadeN = xf;
        }
    }
    static constexpr double kC = .9965;   // about 6 ms at 48 kHz
    PzTy ty_;
    V v_[8];
    std::map<int, HitBuf> cache_;
    bool dirty_ = true, morph_ = false;
    long since_ = 1L << 30; uint32_t hits_ = 0; int lastSd_ = -1;
    dsp::Smoother gS_;
};

namespace {
struct ZSnare : PzDrum { ZSnare() : PzDrum(pzSnare) {} };
struct ZClap : PzDrum { ZClap() : PzDrum(pzClap) {} };
struct ZHat : PzDrum { ZHat() : PzDrum(pzHat) {} };
struct ZTom : PzDrum { ZTom() : PzDrum(pzTom) {} };
}  // namespace
REGISTER_AL_INSTRUMENT("zsnare", ZSnare);
REGISTER_AL_INSTRUMENT("zclap", ZClap);
REGISTER_AL_INSTRUMENT("zhat", ZHat);
REGISTER_AL_INSTRUMENT("ztom", ZTom);

}  // namespace inst
}  // namespace al
