// Drum kit (preset "drums"), native (task NB2): 16 pads on the notes 36 to 51 (C1 to D#2), each one of the app's
// pad types (kick, snare, clap, rim, closed hat, open hat, shaker, tom, conga, cowbell, crash, ride, the Kick
// designer pad, empty) with Tune, Decay, Tone, Level and Pan, and the Level of the whole kit. Written fresh in C++
// after the app's padPlay recipes (the same parts: noise, band-limited squares, filters, the same times), so a
// kit sounds like the app's without matching it sample for sample. Kick pads play the Kick designer's hit.
// Task NB slice pads (FT-F23n's 'NB needs'): pad type 'smp' (Slice... > To pads) plays its own sample "f" (scene_load hands it
// over with setPadSample) from s to e seconds, the end pulled in by Decay, 2 ms in and 6 ms out, rate 2^(Tune/12), Level, Pan.
// The cowbell's Tone moves its band (the app's has no tone). A closed or open hat chokes an open hat that still rings (6 ms), as in the app. Notes outside 36..51: silent.
#include <cstdio>
#include <map>
#include "hits.h"
#include "inst_dsp.h"
#include "instrument.h"

namespace al {
namespace inst {

namespace {
enum Ty { tOff, tKick, tSnare, tClap, tRim, tChat, tOhat, tShaker, tTom, tKd, tPerc, tCowbell, tCrash, tRide, tSmp };
Ty tyOf(const std::string& s) {
    static const std::map<std::string, Ty> m = {{"off", tOff}, {"kick", tKick}, {"snare", tSnare}, {"clap", tClap}, {"rim", tRim},
        {"chat", tChat}, {"ohat", tOhat}, {"shaker", tShaker}, {"tom", tTom}, {"kd", tKd}, {"perc", tPerc}, {"cowbell", tCowbell},
        {"crash", tCrash}, {"ride", tRide}, {"smp", tSmp}};
    auto it = m.find(s);
    return it == m.end() ? tOff : it->second;
}
// the Kick designer's presets the kick pads start from (KPRE in the app)
kick::KickParams kpre(const std::string& k) {
    struct R { const char* n; double tune, start, sweep, bend, len, tail, click, drive; const char* ct; bool kt; };
    static const R T[] = {{"psyzap", 30, 3000, .05, 78, .3, 22, 45, 28, "tick", false}, {"psyroll", 31, 2200, .032, 82, .24, 12, 40, 24, "tick", false},
        {"bigroom", 31, 620, .085, 55, .46, 45, 55, 72, "tick", false}, {"techno", 31, 300, .05, 40, .36, 30, 50, 35, "snap", false},
        {"house", 33, 360, .04, 50, .3, 28, 35, 12, "tick", false}, {"melodic", 31, 480, .05, 58, .42, 45, 25, 15, "tick", false},
        {"hardstyle", 30, 1300, .13, 68, .5, 52, 60, 96, "tick", false}, {"trap", 29, 115, .05, 30, 1.6, 88, 12, 22, "knock", true},
        {"deep", 28, 210, .06, 45, .6, 62, 14, 0, "knock", false}, {"lofi", 35, 230, .03, 35, .22, 10, 42, 40, "knock", false}};
    const R* r = &T[4];
    for (const R& x : T) if (k == x.n) r = &x;
    kick::KickParams p;
    p.tune = r->tune; p.start = r->start; p.sweep = r->sweep; p.bend = r->bend; p.len = r->len; p.tail = r->tail;
    p.click = r->click; p.drive = r->drive; p.ctype = r->ct; p.kt = r->kt;
    return p;
}
const char* kPadKeys[] = {"tune", "dec", "tone", "lvl", "pan", "mute"};
}  // namespace

class DrumKit : public Instrument {
public:
    struct Pad {
        Ty type = tOff; std::string kp = "house"; kick::KickParams k = kpre("psyzap");
        double tune = 0, dec = 1, tone = .5, lvl = .8, pan = 0; bool mute = false;
        Hit hit; bool dirty = true;
        double s = 0, e = 0; std::shared_ptr<const std::vector<float>> sL, sR;   // task NB slice pads: 'smp'
    };
    DrumKit() {
        const char* types[16] = {"kick", "rim", "snare", "clap", "snare", "tom", "chat", "tom", "chat", "tom", "ohat", "perc", "shaker", "crash", "cowbell", "ride"};
        for (int i = 0; i < 16; i++) pad_[i].type = tyOf(types[i]);
        // the app's defaultPads()
        pad_[4].tone = .8; pad_[4].tune = 2; pad_[5].tune = -5; pad_[8].dec = .55; pad_[8].tone = .35; pad_[9].tune = 5;
        pad_[13].lvl = .6; pad_[15].lvl = .6;
        for (int i = 0; i < 16; i++) syncVals(i);
    }
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = [] {
            std::vector<ParamInfo> v = {{"gain", "Level", "x%", 0, 1, .9}};
            for (int i = 0; i < 16; i++) {
                const std::string b = "p" + std::to_string(i) + ".", n = "Pad " + std::to_string(i + 1) + " ";
                v.push_back({b + "tune", n + "Tune", "st", -24, 24, 0});
                v.push_back({b + "dec", n + "Decay", "x", .2, 4, 1});
                v.push_back({b + "tone", n + "Tone", "tone", 0, 1, .5});
                v.push_back({b + "lvl", n + "Level", "x%", 0, 1, .8});
                v.push_back({b + "pan", n + "Pan", "pan", -1, 1, 0});
                v.push_back({b + "mute", n + "Mute", "on", 0, 1, 0, false});
            }
            return v;
        }();
        return P;
    }
    void setText(const std::string& key, const std::string& v) override {
        int i; char f[16];
        if (std::sscanf(key.c_str(), "p%d.%15s", &i, f) == 2 && i >= 0 && i < 16) {
            if (std::string(f) == "type") pad_[i].type = tyOf(v);
            else if (std::string(f) == "kp") pad_[i].kp = v;
            pad_[i].dirty = true;
        }
    }
    void setJson(const JValue& o) override {
        Instrument::setJson(o);
        const JValue& ps = o["pads"];
        if (ps.t == JValue::Array)
            for (size_t i = 0; i < ps.a.size() && i < 16; i++) {
                const JValue& q = ps.a[i];
                const std::string b = "p" + std::to_string(i) + ".";
                setText(b + "type", q["type"].str("off"));
                if (q["kp"].t == JValue::String) setText(b + "kp", q["kp"].s);
                pad_[i].s = std::max(0.0, q["s"].num(0)); pad_[i].e = q["e"].num(0);   // task NB slice pads (seconds)
                for (const char* k : kPadKeys) {
                    const JValue& x = q[k];
                    if (x.t == JValue::Number) set(b + k, x.n); else if (x.t == JValue::Bool) set(b + k, x.b ? 1 : 0);
                }
                if (q["k"].t == JValue::Object) {   // the Kick designer pad's own hit
                    const JValue& k = q["k"]; kick::KickParams& kp = pad_[i].k;
                    kp.tune = k["tune"].num(kp.tune); kp.start = k["start"].num(kp.start); kp.sweep = k["sweep"].num(kp.sweep);
                    kp.bend = k["bend"].num(kp.bend); kp.len = k["len"].num(kp.len); kp.tail = k["tail"].num(kp.tail);
                    kp.click = k["click"].num(kp.click); kp.drive = k["drive"].num(kp.drive); kp.ctype = k["ctype"].str(kp.ctype);
                    kp.pc = curveFrom(k["pc"]); kp.ac = curveFrom(k["ac"]);   // task NB (SND-8b)
                    pad_[i].dirty = true;
                }
            }
        for (int i = 0; i < 16; i++) if (pad_[i].dirty) renderPad(i);   // control side: the kick pads' hits now
    }

    // task NB slice pads: pad i's own sample (the page's pads[i].f), read by scene_load at the engine's rate, before the song plays
    void setPadSample(size_t i, std::shared_ptr<const std::vector<float>> L, std::shared_ptr<const std::vector<float>> R) override {
        if (i < 16 && L && !L->empty()) { pad_[i].sL = L; pad_[i].sR = R && R->size() == L->size() ? R : L; }
    }

protected:
    void reset() override {
        hits_.clear();
        for (SV& v : sv_) v.on = false;
        for (DV& v : dv_) v.on = false;
        gS_.init(5, sr_); gS_.snap(p("gain"));
        for (int i = 0; i < 16; i++) { pad_[i].dirty = true; renderPad(i); }
    }
    void settle() override { gS_.snap(p("gain")); }
    void changed(const std::string& key) override {
        if (key == "gain") { gS_.t = p("gain"); return; }
        int i; char f[16];
        if (std::sscanf(key.c_str(), "p%d.%15s", &i, f) != 2 || i < 0 || i >= 16) return;
        Pad& d = pad_[i]; const std::string s = f; const double v = get(key);
        if (s == "tune") d.tune = v; else if (s == "dec") d.dec = v; else if (s == "tone") d.tone = v;
        else if (s == "lvl") d.lvl = v; else if (s == "pan") d.pan = v; else if (s == "mute") d.mute = v >= .5;
        if (s == "tune" || s == "dec" || s == "tone") d.dirty = true;
    }
    void onNoteOn(int pitch, double vel) override {
        const int i = pitch - 36;
        if (i < 0 || i >= 16) return;
        Pad& d = pad_[i];
        if (d.type == tOff || d.mute) return;
        double gl, gr; dsp::panGains(d.pan, gl, gr);
        const double g = d.lvl * vel;   // x the kit's Level at the output (it glides, task NB H20)
        gl *= g; gr *= g;
        if (d.type == tKick || d.type == tKd) {
            if (d.dirty) renderPad(i);   // a setting moved one by one: render now
            hits_.start(d.hit, gl * 1.1, gr * 1.1, (int)(.004 * sr_));
            return;
        }
        if (d.type == tSmp) { startSmp(d, gl, gr); return; }
        if (d.type == tChat || d.type == tOhat)   // hats choke the open hat
            for (DV& v : dv_) if (v.on && v.ty == tOhat && !v.fade) { v.fade = v.fadeN = (int)(.006 * sr_); }
        start(pickVoice(), d, i, gl, gr);
    }
    void onNoteOff(int) override {}   // drums play to their end
    void onAllOff() override {
        for (DV& v : dv_) if (v.on && !v.fade) v.fade = v.fadeN = (int)(.005 * sr_);
        for (auto& x : hits_.v) if (x.on && !x.fade) x.fade = x.fadeN = (int)(.005 * sr_);
        for (SV& v : sv_) if (v.on && !v.fade) v.fade = v.fadeN = (int)(.005 * sr_);
    }
    void renderSpan(float* L, float* R, int n) override {
        for (int i = 0; i < n; i++) L[i] = R[i] = 0;
        for (DV& v : dv_) if (v.on) run(v, L, R, n);
        hits_.add(L, R, n);
        for (SV& v : sv_) if (v.on) runSmp(v, L, R, n);
        for (int i = 0; i < n; i++) { const double g = gS_.tick(); L[i] = (float)(L[i] * g); R[i] = (float)(R[i] * g); }
    }
    dsp::Smooth gS_;

private:
    // one sounding pad
    struct DV {
        bool on = false; Ty ty = tOff; int pad = 0; long n = 0, nEnd = 0, nBody = 0, ng = 0, ng2 = 0;
        double gl = 0, gr = 0, hold = 0, mix = 0, mixN = 0; int fade = 0, fadeN = 0, stage = 0; long nStage = 0;
        double d = 0, f0 = 0, fr = 1, fr2 = 1, cur = 0, cur2 = 0, sph = 0, sph2 = 0;
        dsp::ExpEnv e1, e2; dsp::Noise nz; dsp::Svf f1, f2; dsp::Bell bell; dsp::Osc o[6];
    };
    static constexpr int kVoices = 24;

    void syncVals(int i) {
        const std::string b = "p" + std::to_string(i) + ".";
        vals_[b + "tune"] = pad_[i].tune; vals_[b + "dec"] = pad_[i].dec; vals_[b + "tone"] = pad_[i].tone;
        vals_[b + "lvl"] = pad_[i].lvl; vals_[b + "pan"] = pad_[i].pan; vals_[b + "mute"] = pad_[i].mute ? 1 : 0;
    }
    void renderPad(int i) {
        Pad& d = pad_[i];
        d.dirty = false;
        if (d.type == tKick) {
            kick::KickParams k = kpre(d.kp);
            k.tune += d.tune; k.len = std::min(2.5, k.len * d.dec); k.click = dsp::clamp(k.click * (.3 + d.tone * 1.4), 0, 100); k.kt = false;
            d.hit = renderKickHit(k, sr_, 0);
        } else if (d.type == tKd) {
            kick::KickParams k = d.k;
            k.tune += d.tune; k.len = std::min(2.5, k.len * d.dec); k.kt = false;
            d.hit = renderKickHit(k, sr_, 0);
        } else d.hit.reset();
    }
    DV& pickVoice() {
        DV* best = &dv_[0];
        for (DV& v : dv_) { if (!v.on) return v; if (v.n > best->n) best = &v; }
        return *best;   // all busy: the oldest
    }
    // pitch glide: from a to b in sec (exponential), the oscillators' frequency each sample
    static void glide(DV& v, double a, double b, double sec, double sr) {
        v.cur = a; v.ng = std::max(1L, (long)std::lround(sec * sr)); v.fr = std::pow(b / a, 1.0 / (double)v.ng);
    }
    void start(DV& v, const Pad& d, int pad, double gl, double gr) {
        const double sr = sr_, T = std::pow(2.0, d.tune / 12.0), D = d.dec, tn = d.tone;
        v = DV();
        v.on = true; v.ty = d.type; v.pad = pad; v.gl = gl; v.gr = gr;
        v.nz.seed(0x1234567u + (uint32_t)pad * 7919u + (uint32_t)(++hits_count_) * 104729u);
        auto metal = [&](double f0) { const double r[6] = {2, 3, 4.16, 5.43, 6.79, 8.21}; for (int k = 0; k < 6; k++) { v.o[k] = dsp::Osc(); v.o[k].setFreq(f0 * r[k], sr); v.o[k].ph = .1 * k; } };
        switch (d.type) {
            case tSnare: v.d = .19 * D; v.f1.set(900 + tn * 1800, .707, sr); v.bell.set(4000 + tn * 3000, .8, 4, sr); v.e1.start(.75, .001, v.d, sr);
                v.f0 = 185 * T; v.o[0].setFreq(v.f0 * 1.25, sr); v.o[1].setFreq(330 * T * 1.25, sr); glide(v, 1.25, 1.0, .03, sr);
                v.e2.fall(.9, .001, .09 * std::sqrt(D), sr); v.nBody = (long)(.12 * D * sr); break;
            case tClap: v.d = .24 * D; v.f1.set((900 + tn * 1400) * T, 1.1, sr); v.e1.fall(.95, .08, .0095, sr); v.nStage = (long)(.011 * sr); break;
            case tRim: v.d = .035 * D; v.o[0].setFreq(1650 * T, sr); v.o[1].setFreq(480 * T, sr); v.f1.set((1800 + tn * 1200) * T, 4, sr); v.e1.start(1.2, .001, v.d, sr); break;
            case tChat: case tOhat: { const bool op = d.type == tOhat; v.d = (op ? .42 : .055) * D; metal(40 * T);
                v.f1.set(6500 + tn * 3500, .707, sr); v.f2.set(10000, .7, sr); v.e1.start(op ? .85 : 1, .001, v.d, sr); break; }
            case tShaker: v.d = .1 * D; v.f1.set((5000 + tn * 4000) * T, 1.4, sr); v.e1.start(.7, .018, v.d, sr); break;
            case tTom: v.d = .34 * D; v.f0 = 105 * T; glide(v, 1.7, 1.0, .05, sr); v.e1.start(.9, .001, v.d, sr);
                v.f1.set(1200 + tn * 3000, .707, sr); v.e2.fall(.25, .001, .03, sr); break;
            case tPerc: v.d = .16 * D; v.f0 = 330 * T; glide(v, 1.35, 1.0, .02, sr); v.e1.start(.9, .001, v.d, sr);
                v.f1.set(2500 + tn * 2000, 2, sr); v.e2.fall(.3, .001, .012, sr); break;
            case tCowbell: v.d = .28 * D; v.o[0].setFreq(587 * T, sr); v.o[1].setFreq(845 * T, sr); v.f1.set((800 + (tn - .5) * 500) * T, 2.2, sr);
                v.e1.start(.6, .001, .03, sr, .18); break;
            case tCrash: case tRide: { const bool cr = d.type == tCrash; v.d = (cr ? 1.6 : 1.2) * D; metal(cr ? 60 * T : 90 * T);
                v.f1.set(cr ? 4500 + tn * 3000 : 6000 + tn * 3000, .707, sr); v.mix = cr ? .12 : .2; v.mixN = cr ? .6 : .22;
                v.e1.start(cr ? .7 : .55, cr ? .004 : .001, v.d, sr); break; }
            default: v.on = false; break;
        }
        v.nEnd = (long)((v.d + .05) * sr);
    }
    double metalTick(DV& v) { double s = 0; for (int k = 0; k < 6; k++) s += v.o[k].tick(dsp::Osc::Square); return s; }
    double sine(DV& v, double f) { v.sph += f / sr_; if (v.sph >= 1) v.sph -= 1; return std::sin(dsp::TAU * v.sph); }
    double glideTick(DV& v) { const double c = v.cur; if (v.n < v.ng) v.cur *= v.fr; return c; }
    void run(DV& v, float* L, float* R, int n) {
        const double sr = sr_;
        for (int i = 0; i < n; i++) {
            double s = 0;
            switch (v.ty) {
                case tSnare: {
                    s = v.bell.tick(hp(v.f1, v.nz.next())) * v.e1.tick();
                    const double g = glideTick(v);
                    v.o[0].setFreq(v.f0 * g, sr); v.o[1].setFreq(330.0 / 185.0 * v.f0 * g, sr);
                    if (v.n < v.nBody) s += (v.o[0].tick(dsp::Osc::Triangle) + v.o[1].tick(dsp::Osc::Triangle)) * .5 * v.e2.tick();
                    break;
                }
                case tClap: {
                    double g;
                    if (v.e1.on) { g = v.e1.tick(); v.hold = g; } else g = v.hold;
                    if (v.n + 1 >= v.nStage && v.stage < 3) {
                        v.stage++;
                        if (v.stage < 3) { v.e1.fall(.95, .08, .0095, sr); v.nStage = (long)(.011 * (v.stage + 1) * sr); }
                        else v.e1.fall(.75, .0008, std::max(.01, v.d - .033), sr);
                    }
                    v.f1.tick(v.nz.next()); s = v.f1.bandNorm() * g * 3.0;
                    break;
                }
                case tRim: { v.f1.tick(v.o[0].tick(dsp::Osc::Triangle) + v.o[1].tick(dsp::Osc::Square)); s = v.f1.bandNorm() * v.e1.tick(); break; }
                case tChat: case tOhat: {
                    const double x = hp(v.f1, metalTick(v) * .18 + v.nz.next() * .45);
                    v.f2.tick(x); s = v.f2.bandNorm() * v.e1.tick() * 1.5; break;
                }
                case tShaker: { v.f1.tick(v.nz.next()); s = v.f1.bandNorm() * v.e1.tick(); break; }
                case tTom: {
                    const double y = sine(v, v.f0 * glideTick(v));
                    s = std::tanh(1.6 * y) / std::tanh(1.6) * v.e1.tick() + v.f1.tick(v.nz.next()) * v.e2.tick(); break;
                }
                case tPerc: { s = sine(v, v.f0 * glideTick(v)) * v.e1.tick(); v.f1.tick(v.nz.next()); s += v.f1.bandNorm() * v.e2.tick(); break; }
                case tCowbell: {
                    double g = v.e1.tick();
                    if (!v.e1.on && v.stage == 0) { v.stage = 1; v.e1.fall(.18, .0008, std::max(.01, v.d - .03), sr); }
                    v.f1.tick((v.o[0].tick(dsp::Osc::Square) + v.o[1].tick(dsp::Osc::Square)) * .5); s = v.f1.bandNorm() * g * 1.4; break;
                }
                case tCrash: case tRide: { s = hp(v.f1, metalTick(v) * v.mix + v.nz.next() * v.mixN) * v.e1.tick(); break; }
                default: break;
            }
            if (v.fade) { s *= (double)v.fade / v.fadeN; if (--v.fade == 0) { v.on = false; } }
            L[i] += (float)(s * v.gl); R[i] += (float)(s * v.gr);
            v.n++;
            if (!v.on || v.n >= v.nEnd) { v.on = false; return; }
        }
    }
    static double hp(dsp::Svf& f, double x) { f.tick(x); return f.hp; }

    // ---- task NB slice pads: one sounding slice (pos and end in sample frames of the pad's file, at the engine's rate)
    struct SV {
        bool on = false; std::shared_ptr<const std::vector<float>> L, R; double pos = 0, end = 0, rate = 1, gl = 0, gr = 0;
        long n = 0, nLen = 0, nIn = 1, nOut = 1; int fade = 0, fadeN = 0;
    };
    static constexpr int kSmpVoices = 16;
    void startSmp(const Pad& d, double gl, double gr) {
        if (!d.sL) return;
        const double len = (double)d.sL->size(), s0 = std::min(len, d.s * sr_);
        const double s1 = std::min(len, d.e > 0 ? d.e * sr_ : len), end = std::min(s1, s0 + (s1 - s0) * std::max(.05, d.dec));
        if (!(end > s0 + 1)) return;
        SV* v = &sv_[0];
        for (SV& x : sv_) { if (!x.on) { v = &x; break; } if (x.n > v->n) v = &x; }   // a free voice, else the oldest
        *v = SV();
        v->on = true; v->L = d.sL; v->R = d.sR; v->pos = s0; v->end = end; v->rate = std::pow(2.0, d.tune / 12.0); v->gl = gl; v->gr = gr;
        v->nLen = std::max(1L, (long)((end - s0) / v->rate));
        v->nIn = std::max(1L, (long)(.002 * sr_)); v->nOut = std::max(1L, std::min(v->nLen / 2, (long)(.006 * sr_)));
    }
    void runSmp(SV& v, float* L, float* R, int n) {
        const std::vector<float>& a = *v.L; const std::vector<float>& b = *v.R; const size_t last = a.size() - 1;
        for (int i = 0; i < n; i++) {
            if (v.n >= v.nLen || v.pos >= v.end) { v.on = false; return; }
            const size_t k = (size_t)v.pos; const double f = v.pos - (double)k; const size_t k1 = std::min(last, k + 1);
            const double l = a[k] + (a[k1] - a[k]) * f, r = b[k] + (b[k1] - b[k]) * f;
            double g = std::min(1.0, (double)(v.n + 1) / v.nIn);
            g = std::min(g, (double)(v.nLen - v.n) / v.nOut);
            if (v.fade) { g *= (double)v.fade / v.fadeN; if (--v.fade == 0) v.on = false; }
            L[i] += (float)(l * g * v.gl); R[i] += (float)(r * g * v.gr);
            v.pos += v.rate; v.n++;
            if (!v.on) return;
        }
    }
    SV sv_[kSmpVoices];
    // ---- end task NB slice pads

    Pad pad_[16];
    DV dv_[kVoices];
    HitPlayer hits_;
    uint32_t hits_count_ = 0;
};

REGISTER_AL_INSTRUMENT("drums", DrumKit);

}  // namespace inst
}  // namespace al
