// SPDX-License-Identifier: GPL-3.0-or-later
// Carousel ('carou', 25 Dec 2026, Ilja's pick I1): strings, bells, bars, skins or glasses stand in a circle, a drum turns inside, and
// its pins touch whatever they pass. Every pin has its own speed and lets its own number of places go by, so a few pins play figures
// that take minutes to come round again. Turned fast, or with rosin on the pins, the plucks become a bow.
//
// The sound, and why it is made this way (the lab numbers stand in the pull request):
//   - what stands in the ring is a set of ringing tones worked out from the thing itself (carou_ring.h): exact in pitch and ring time
//     at every rate, it can be touched at any place, touched again while it rings, retuned, damped and rubbed;
//   - fast plucks against real friction: 30 plucks a second are a rattle at 30 Hz, friction is one steady tone with the overtones of a
//     bowed string. So from about 12 touches a second at a place the pins begin to rub, from 20 they only rub;
//   - the pin that comes back may brush the string before it plucks it again, the wooden case rings along, the works click.
//
// Time: where the drum stands is worked out from the song's beat ("Turns with: the song") or from the first key, never from what was
// played before, and everything left to chance hangs on the pin and the number of its touch: an export is what was heard. It renders in
// pieces of 32 samples counted from the first key: the same bits for every block size.
#include <array>
#include <cstring>
#include "../dsp/al_dsp.h"
#include "../engine/core/chance.h"
#include "../engine/core/song_notes.h"
#include "carou_ring.h"
#include "space.h"
#include "instrument.h"

namespace al {
namespace inst {
namespace {

using namespace carou;
struct Glide { double v = 0, t = 0; void go(double c) { v = t + (v - t) * c; if (std::fabs(v - t) < 1e-9) v = t; } };

enum K { TURN, PINS, GAP, ACC, LOOSE, MISS, R1, R2, R3, R4, R5, K1, K2, K3, K4, K5, RUB, PRESS, STRS, REACH,
         S1, S2, S3, S4, S5, S6, S7, S8, S9, S10, S11, S12, RING, BRIGHT, HARD, PLACE, STIFF, DAMP, BEND, WEAR, TICK, CASE, SIZE, DRONE,
         WIDTH, WHIRL, SPACE, REL, VSENS, TUNE, FINE, GAIN, kN };
constexpr int kPins = 5, kRing = 12, kLow = 12, kThings = 26, kQueue = 64;

// how one key fills the ring, in semitones from it (it goes on an octave higher); 0: the end
const int kTun[][9] = {{0, 12, -1}, {0, 7, 12, -1}, {0, 3, 5, 7, 10, 12, -1}, {0, 2, 4, 7, 9, 12, -1}, {0, 4, 7, 12, -1}, {0, 3, 7, 12, -1}, {0, 5, 7, 12, -1}, {0, 4, 7, 11, 12, -1}, {0, 3, 7, 10, 12, -1}};
const char* kTunN[] = {"oct", "fifth", "pentmin", "pentmaj", "maj", "min", "sus", "maj7", "min7"};
const char* kStuffN[] = {"string", "comb", "bell", "wood", "skin", "glass"};
const double kStuffRing[] = {1, .9, 1.5, .28, .3, 1.3}, kStuffLevel[] = {1, 1.25, .8, 1.35, 1.1, 1};
const double kAcc[kPins] = {0, .55, .35, .7, .5};

class Carousel : public Instrument {
public:
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = {
            {"turn", "Turn", "rounds/bar", .05, 64, .5}, {"pins", "Pins", "", 1, 5, 2}, {"gap", "Pins apart", "", 0, 11, 3}, {"acc", "Accent", "%", 0, 100, 40},
            {"loose", "Loose", "%", 0, 100, 10}, {"miss", "Gaps", "%", 0, 100, 0},
            {"r1", "Speed 1", "x", .1, 4, 1}, {"r2", "Speed 2", "x", .1, 4, .5}, {"r3", "Speed 3", "x", .1, 4, .75}, {"r4", "Speed 4", "x", .1, 4, 1.25}, {"r5", "Speed 5", "x", .1, 4, .25},
            {"k1", "Skip 1", "", 0, 7, 0}, {"k2", "Skip 2", "", 0, 7, 1}, {"k3", "Skip 3", "", 0, 7, 0}, {"k4", "Skip 4", "", 0, 7, 2}, {"k5", "Skip 5", "", 0, 7, 0},
            {"rub", "Rosin", "%", 0, 100, 0}, {"press", "Pressure", "%", 0, 100, 40}, {"strs", "Places", "", 3, 12, 8}, {"reach", "Reach", "oct", 1, 4, 2},
            {"s1", "String 1", "st", -13, 12, 0}, {"s2", "String 2", "st", -13, 12, 0}, {"s3", "String 3", "st", -13, 12, 0}, {"s4", "String 4", "st", -13, 12, 0},
            {"s5", "String 5", "st", -13, 12, 0}, {"s6", "String 6", "st", -13, 12, 0}, {"s7", "String 7", "st", -13, 12, 0}, {"s8", "String 8", "st", -13, 12, 0},
            {"s9", "String 9", "st", -13, 12, 0}, {"s10", "String 10", "st", -13, 12, 0}, {"s11", "String 11", "st", -13, 12, 0}, {"s12", "String 12", "st", -13, 12, 0},
            {"ring", "Ring", "s", .05, 20, 2.2}, {"bright", "Bright", "%", 0, 100, 60}, {"hard", "Pin", "%", 0, 100, 65}, {"place", "Where", "%", 3, 50, 16}, {"stiff", "Stiffness", "%", 0, 100, 5},
            {"damp", "Brush", "%", 0, 100, 0}, {"bend", "Pitch fall", "%", 0, 100, 0}, {"wear", "Out of tune", "ct", 0, 50, 3},
            {"tick", "Works", "%", 0, 100, 10}, {"case", "Case", "%", 0, 100, 30}, {"size", "Case size", "%", 0, 100, 45}, {"drone", "Drone", "%", 0, 100, 0},
            {"width", "Width", "%", 0, 100, 85}, {"whirl", "Round you", "%", -100, 100, 0}, {"space", "Space", "%", 0, 100, 20},
            {"rel", "Let go", "s", .02, 15, .6}, {"vsens", "Velocity", "%", 0, 100, 60}, {"tune", "Tune", "st", -24, 24, 0}, {"fine", "Fine", "ct", -100, 100, 0}, {"gain", "Volume", "dB", -24, 12, 0}};
        return P;
    }
    Carousel() { for (const ParamInfo& q : params()) vals_[q.key] = q.def; }
    void setText(const std::string& key, const std::string& v) override {
        if (key == "mat" || key == "mat2") { int s = key == "mat2" ? -1 : 0; for (int i = 0; i < STUFFS; i++) if (v == kStuffN[i]) s = i; (key == "mat" ? mat_ : mat2_) = s; }
        else if (key == "pin") hit_ = v == "hit";
        else if (key == "tun") { tun_ = 0; for (int i = 0; i < 9; i++) if (v == kTunN[i]) tun_ = i; }
        else if (key == "ord") ord_ = v == "wave" ? 1 : v == "zig" ? 2 : v == "star" ? 3 : v == "mixed" ? 4 : 0;
        else if (key == "fill") gaps_ = v == "keys";
        else if (key == "dir") dir_ = v == "back" ? 1 : v == "both" ? 2 : 0;
        else if (key == "start") fromKey_ = v == "key";
        else if (key == "src") own_ = v.empty() || v == "off";
    }
    bool liveText(const std::string& key, const std::string&) const override {
        for (const char* k : {"mat", "mat2", "pin", "tun", "ord", "fill", "dir", "start"}) if (key == k) return true;
        return false;
    }
    void setJson(const JValue& o) override { Params q; q.v = o; notes_.read(q); Instrument::setJson(o); }   // the song's notes (song_notes.h)
    void songBeat(double beat, double bpf, bool rolling) override {
        if (rolling && rolling_ && nk_ && !fromKey_ && std::fabs(beat - (beat_ + at_ * bpf_)) > 1e-3) again_ = true;   // the song jumped
        if (rolling != rolling_ && !fromKey_) again_ = true;
        beat_ = beat; bpf_ = bpf; rolling_ = rolling; at_ = 0;
    }
    bool chases() const override { return true; }
    int drRead(float* o, uint32_t& seq) const override { if (!seq_) return 0; seq = seq_; std::memcpy(o, dr_, sizeof dr_); return kSay; }

protected:
    static constexpr int kSay = 32;
    void reset() override {
        for (Thing& t : th_) t.clear();
        for (Slot& s : sl_) s = Slot();
        room_.prepare(sr_); pitchModReset(); settle(); nk_ = 0; pos_ = CT; clock_ = 0; seq_ = 0; say_ = 0; pm_ = 1; nq_ = 0; auto_ = 0; tick_ = 0; hpL_[0] = hpL_[1] = hpR_[0] = hpR_[1] = 0;
        for (int i = 0; i < 8; i++) { cs_[i][0] = cs_[i][1] = 0; }
        for (int i = 0; i < kPins; i++) pin_[i] = Pin();
        std::memset(oL_, 0, sizeof oL_); std::memset(oR_, 0, sizeof oR_); std::memset(oS_, 0, sizeof oS_); kc_ = 1 - std::exp(-1 / (.01 * sr_)); awake_ = false; beat_ = 0; bpf_ = 0; at_ = 0;
    }
    void settle() override { const auto& P = params(); for (int i = 0; i < kN; i++) g_[i].v = g_[i].t = p(P[i].key); gain_ = gainT(); space_ = p("space") / 100; }
    void changed(const std::string& key) override { const auto& P = params(); for (int i = 0; i < kN; i++) if (P[i].key == key) { g_[i].t = p(key); return; } }

    void onNoteOn(int pitch, double vel) override {
        for (int i = 0; i < nk_; i++) if (key_[i] == pitch) { drop(i); break; }
        if (nk_ >= 16) drop(0);
        int i = nk_++; while (i > 0 && key_[i - 1] > pitch) { key_[i] = key_[i - 1]; kv_[i] = kv_[i - 1]; i--; }
        key_[i] = pitch; kv_[i] = vel;
        if (nk_ == 1) {                                         // the first key sets the drum going
            again_ = true; if (fromKey_ || !rolling_) clock_ = 0;
            if (!awake_) { awake_ = true; pos_ = CT; noise_ = 0x2545F491u; settle(); say_ = 0; }
        }
    }
    void onNoteOff(int pitch) override { for (int i = 0; i < nk_; i++) if (key_[i] == pitch) { drop(i); return; } }
    void onAllOff() override { nk_ = 0; nq_ = 0; hush_ = true; }

    void renderSpan(float* L, float* R, int n) override {
        double send[CT], ret[CT];
        for (int i = 0; i < n;) {
            if (!awake_ && !room_.ringing()) { for (int k = i; k < n; k++) { L[k] = R[k] = 0; pitchMod(sr_); } at_ += n - i; for (Glide& g : g_) g.v = g.t; pos_ = CT; return; }
            if (pos_ >= CT) { tick(); pos_ = 0; }
            const int m = std::min(n - i, CT - pos_);
            for (int k = 0; k < m; k++) { L[i + k] = (float)oL_[pos_ + k]; R[i + k] = (float)oR_[pos_ + k]; send[k] = oS_[pos_ + k]; pm_ = pitchMod(sr_); }
            const double st = g_[SPACE].t / 100; for (int k = 0; k < m; k++) { space_ += (st - space_) * kc_; ret[k] = space_ < 1e-5 ? 0 : space_ * 1.5; }
            room_.process(send, ret, L + i, R + i, m);
            const double gt = gainT(); for (int k = 0; k < m; k++) { gain_ += (gt - gain_) * kc_; L[i + k] *= (float)gain_; R[i + k] *= (float)gain_; }
            i += m; pos_ += m; at_ += m;
        }
    }

private:
    struct Slot { int now = -1; int pitch = -999, stuff = 0; double vel = 0, env = 0; Make made; bool fresh = true; };
    struct Pin { double off = 0, rate = 0; long next = 0; };                  // its touches: at + rate x beats; next: the number of the next one
    struct Late { int slot, pin; double in, vel; };

    double gainT() const { return std::pow(10.0, p("gain") / 20) * .5; }
    void drop(int i) { for (int j = i + 1; j < nk_; j++) { key_[j - 1] = key_[j]; kv_[j - 1] = kv_[j]; } nk_--; }

    // the notes round the ring, 0: an empty place
    void tuneRing(int S) {
        int up[kRing] = {}; double v[kRing] = {}; int n = 0;
        for (int i = 0; i < kRing; i++) { want_[i] = 0; wvel_[i] = 0; }
        if (!nk_) return;
        const double beat = beat_ + at_ * bpf_; int bits = own_ ? 0 : notes_.at(beat); if (bits == 0xFFF) bits = 0;
        if (bits && __builtin_popcount((unsigned)bits) > 5) bits = SongNotes::five((uint16_t)bits, notes_.root);     // a whole scale rings together: five of its notes always go with each other
        const int reach = 12 * (int)std::lround(g_[REACH].t);
        auto fold = [&](int q, int low) { while (q > low + reach) q -= reach; return q; };
        const int cnt = gaps_ ? std::min(S, nk_) : S;
        if (bits) {
            if (nk_ == 1) for (int i = 0; i < cnt; i++) { up[n] = fold(SongNotes::walk(key_[0], i, (uint16_t)bits), key_[0]); v[n++] = kv_[0]; }
            else for (int i = 0; i < cnt; i++) { up[n] = fold(SongNotes::snap(key_[i % nk_], (uint16_t)bits) + 12 * (i / nk_), key_[0]); v[n++] = kv_[i % nk_]; }
        } else if (nk_ == 1) {
            const int* T = kTun[tun_]; int len = 0; while (T[len] >= 0) len++;
            for (int i = 0; i < cnt; i++) { up[n] = fold(key_[0] + T[i % (len - 1)] + 12 * (i / (len - 1)), key_[0]); v[n++] = kv_[0]; }
        } else for (int i = 0; i < cnt; i++) { up[n] = fold(key_[i % nk_] + 12 * (i / nk_), key_[0]); v[n++] = kv_[i % nk_]; }
        low_ = up[0];                                           // a place told to go under -12 stands empty
        for (int i = 0; i < n; i++) {                            // who stands where
            int at = i;
            if (ord_ == 1) at = i * 2 < n ? i * 2 : 2 * n - 1 - 2 * i; else if (ord_ == 2) at = i & 1 ? (n + 1) / 2 + i / 2 : i / 2; else if (ord_ == 3) { int k = n > 8 ? 5 : 3; while (n % k == 0) k++; at = i * k % n; }
            else if (ord_ == 4) { static const int mix[12] = {0, 7, 3, 10, 5, 1, 8, 4, 11, 2, 9, 6}; int c = 0; at = 0; for (int q = 0; q < 12; q++) if (mix[q] < n && c++ == i) at = mix[q]; }
            const int place = gaps_ && n < S ? i * S / n : i;
            if (g_[S1 + place].t < -12.5) continue;
            want_[place] = up[(int)clampd(at, 0, n - 1)]; wvel_[place] = v[(int)clampd(at, 0, n - 1)];
        }
    }
    Make makeOf(int i, double pitch) const {
        Make m; const bool other = mat2_ >= 0 && i < kLow && (i & 1);
        m.stuff = i == kLow ? (int)STRING : other ? mat2_ : mat_;
        const double st = pitch + (i < kLow ? std::lround(g_[S1 + i].t) : 0) + g_[TUNE].v + g_[FINE].v / 100 + (2 * chance((unsigned)i + 3, 77) - 1) * g_[WEAR].v / 100;
        m.hz = clampd(440 * std::exp2((st - 69) / 12), 16, 9000); m.ring = (i == kLow ? 3 : g_[RING].v * kStuffRing[m.stuff]); m.bright = (i == kLow ? 55 : g_[BRIGHT].v) / 100; m.place = g_[PLACE].v / 100; m.stiff = i == kLow ? 0 : g_[STIFF].v / 100;
        m.pull = hit_ ? 0 : 1; m.id = (unsigned)i; return m;
    }
    static bool same(const Make& a, const Make& b) { return a.stuff == b.stuff && a.hz == b.hz && a.ring == b.ring && a.bright == b.bright && a.place == b.place && a.stiff == b.stiff && a.pull == b.pull; }

    // the thing at place i with the note it should have: the one that rings there, or a new one while the old rings out
    Thing* at(int i, int pitch) {
        Slot& s = sl_[i]; const Make m = makeOf(i, pitch);
        if (s.now < 0 || s.pitch != pitch || s.stuff != m.stuff) {
            int b = -1; for (int k = 0; k < kThings; k++) if (!held(k) && (b < 0 || !th_[k].on || (th_[b].on && th_[k].lvl < th_[b].lvl))) { b = k; if (!th_[k].on) break; }
            s.now = b; s.pitch = pitch; s.stuff = m.stuff; s.fresh = true; th_[b].clear(); th_[b].make(m, sr_); s.made = m;
        } else if (!same(m, s.made)) { th_[s.now].make(m, sr_); s.made = m; }
        return &th_[s.now];
    }
    bool held(int k) const { for (const Slot& s : sl_) if (s.now == k) return true; return false; }

    void touch(int i, int pin, double vel) {
        if (i < 0 || !want_[i] ) return;
        Thing* t = at(i, want_[i]); stand(i, sl_[i].fresh); sl_[i].fresh = false;
        const double hd = g_[HARD].v / 100, sec = .0062 * std::pow(.022, hd) * std::pow(261.63 / t->hz, .35) * (1.35 - .7 * vel);
        t->strike(vel * vel * kStuffLevel[t->m.stuff], clampd(sec, .00008, .02));
        tick_ += vel * g_[TICK].v / 100; (void)pin;
    }
    // where it stands: the ring round the listener, the far side a little softer
    void stand(int i, bool now) {
        const int S = std::max(3, (int)std::lround(g_[STRS].t)); const double a = kTau * (i == kLow ? 0 : (i + .5) / S - whirl_), wide = g_[WIDTH].v / 100;
        const double pan = i == kLow ? 0 : std::sin(a) * wide, lv = i == kLow ? .8 * std::pow(g_[DRONE].v / 100, 1.5) : .86 + .14 * std::cos(a) * wide;
        if (sl_[i].now >= 0) th_[sl_[i].now].stand(pan, wide * (i == kLow ? .3 : .35), lv, now);
    }

    void tick() {
        const double c = std::exp(-CT / (.012 * sr_)); for (Glide& g : g_) g.go(c);
        for (int k = 0; k < CT; k++) { oL_[k] = oR_[k] = 0; noise_ = noise_ * 1664525u + 1013904223u; nz_[k] = noise_ / 2147483648.0 - 1; }
        const int S = (int)std::lround(g_[STRS].t), P = (int)std::lround(g_[PINS].t); const double vs = g_[VSENS].v / 100;
        const bool song = rolling_ && !fromKey_; const double bpf = rolling_ && bpf_ > 0 ? bpf_ : bpm_ / 60 / sr_, b0 = song ? beat_ + at_ * bpf_ : clock_, b1 = b0 + CT * bpf;
        tuneRing(S);
        double often = 0; for (int q = 0; q < P; q++) often += g_[TURN].v / 4 * g_[R1 + q].v / (1 + std::lround(g_[K1 + q].t));
        often *= bpf * sr_; const double au = clampd((often - 12) / 8, 0, 1); auto_ += (au * au * (3 - 2 * au) - auto_) * (1 - c);
        const double rosin = std::max(g_[RUB].v / 100, auto_), pluck = 1 - rosin * (.94 + .06 * auto_);
        whirl_ = nk_ ? std::fmod(g_[WHIRL].v / 100 * g_[TURN].t / 4 * b0, 1.0) : whirl_;
        double brush[kRing] = {}, bow[kRing] = {}, mean = 0;
        for (int q = 0; q < kPins; q++) {
            Pin& Q = pin_[q]; const int skip = 1 + (int)std::lround(g_[K1 + q].t), sign = dir_ == 1 || (dir_ == 2 && (q & 1)) ? -1 : 1, first = q * (int)std::lround(g_[GAP].t);
            const double rate = g_[TURN].v / 4 * g_[R1 + q].v * S;                   // touches a beat, before what it lets go by
            if (again_) { Q.off = 0; Q.rate = rate; Q.next = (long)std::ceil(b0 * rate - 1e-6); }
            Q.off += b0 * (Q.rate - rate); Q.rate = rate;                            // a dial that turns goes on from where the pin stands
            const double m0 = b0 * rate + Q.off, m1 = b1 * rate + Q.off; stood_[q] = sign * m0 + first;
            auto place = [&](long m) { return (int)((((sign * m + first) % S) + S) % S); };
            if (q >= P || !nk_) { Q.next = std::max(Q.next, (long)std::ceil(m1 - 1e-9)); continue; }
            for (int guard = 0; Q.next < m1 - 1e-9 && guard < 40; guard++) {
                const long m = Q.next++; if (m % skip) continue;
                const unsigned who = (unsigned)q * 97 + 5, no = (unsigned)m;
                if (chance(who + 1, no) * 100 < g_[MISS].v || pluck < 1e-3) continue;
                const double lo = g_[LOOSE].v / 100; const int i = place(m); if (!want_[i]) continue;
                const double vel = (1 - vs + vs * wvel_[i]) * (1 - g_[ACC].v / 100 * kAcc[q]) * (1 - .45 * lo * chance(who + 2, no)) * std::sqrt(pluck);
                const double in = (m - m0) / std::max(1e-12, m1 - m0) * CT + lo * .035 * sr_ * chance(who + 3, no);
                if (nq_ < kQueue) late_[nq_++] = {i, q, std::floor(std::max(0.0, in) + 1e-3), vel};   // a whole sample, the same however the beat was rounded
            }
            // the pin just before a place brushes it; on it, it bows it
            const double nextT = (Q.next - m0) / std::max(1e-12, m1 - m0) * CT / sr_; if (g_[DAMP].v > .5 && nextT < .01403 && Q.next % skip == 0) { double& d = brush[place(Q.next)]; d = std::max(d, g_[DAMP].v / 100); }
            if (rosin > 1e-3) {
                const long n0 = (long)std::floor(m0);
                for (long m = n0 - 1; m <= n0 + 2; m++) { if (m < 0 || m % skip) continue; const double d = std::fabs(m0 - m); if (d < 1.15) { const double w = std::cos(d / 1.15 * kTau / 4); double& e = bow[place(m)]; e = std::max(e, w * w); } }
                mean += .5 / skip;
            }
        }
        again_ = false; clock_ += CT * bpf;
        // the touches that fall into this piece, each on its own sample
        int cut = 0; double cuts[kQueue + 1];
        for (int k = 0; k < nq_; k++) if (late_[k].in < CT) cuts[cut++] = late_[k].in;
        std::sort(cuts, cuts + cut); cuts[cut] = CT;
        mean = std::min(1.0, mean);
        for (int i = 0; i < kRing; i++) {
            const bool is = i < S && want_[i];
            const double e = is && rosin > 1e-3 ? rosin * (bow[i] + (mean - bow[i]) * auto_) : 0;
            sl_[i].env += (e - sl_[i].env) * (1 - std::exp(-CT / (.016 * sr_)));
            if (sl_[i].env < 1e-4 && e == 0) sl_[i].env = 0;
            if (is) sl_[i].vel = 1 - vs + vs * wvel_[i];
            if (sl_[i].env > 0 && is && (sl_[i].now < 0 || sl_[i].pitch != want_[i])) { at(i, want_[i]); stand(i, true); sl_[i].fresh = false; }
            else if (sl_[i].now >= 0) { if (want_[i] && sl_[i].pitch == want_[i]) at(i, sl_[i].pitch); stand(i, false); }
        }
        const double dr = nk_ && g_[DRONE].v > .5 ? 1 : 0; Slot& low = sl_[kLow]; low.env += (dr - low.env) * (1 - std::exp(-CT / (.09 * sr_))); if (low.env < 1e-4 && dr == 0) low.env = 0;
        if (dr > 0) { int q = low_; while (q >= 48) q -= 12; at(kLow, q); if (low.fresh) { stand(kLow, true); low.fresh = false; } }
        if (low.now >= 0) stand(kLow, false);
        for (int part = 0, from = 0; part <= cut; part++) {
            const int to = (int)std::min<double>(CT, cuts[part]); if (to > from) { ring(from, to - from, brush, vs); from = to; }
            if (part < cut) for (int k = 0; k < nq_; k++) if (late_[k].in >= 0 && late_[k].in == cuts[part]) { touch(late_[k].slot, late_[k].pin, late_[k].vel); late_[k].in = -1; }
        }
        int kept = 0; for (int k = 0; k < nq_; k++) if (late_[k].in >= 0) { late_[kept] = late_[k]; late_[kept++].in -= CT; } nq_ = kept;
        hush_ = false;
        box();
        bool any = nk_ > 0 || nq_ > 0; for (const Thing& t : th_) any |= t.on;
        double e = 0; for (auto& s : cs_) e += s[0] * s[0] + s[1] * s[1];
        if (!any && e < 1e-20 && tick_ < 1e-9) { awake_ = false; for (int i = 0; i < 8; i++) cs_[i][0] = cs_[i][1] = 0; hpL_[0] = hpL_[1] = hpR_[0] = hpR_[1] = 0; for (Slot& s : sl_) s = Slot(); tick_ = 0; auto_ = 0; }
        tell(S, P, rosin);
    }
    void ring(int from, int n, const double* brush, double) {
        const double rel = clampd(g_[REL].v, .02, 15), prs = .05 + .42 * g_[PRESS].v / 100;
        for (int k = 0; k < kThings; k++) {
            Thing& t = th_[k]; int i = -1; for (int q = 0; q <= kLow; q++) if (sl_[q].now == k) i = q;
            if (i < 0 && !t.on) continue;
            const bool lives = i >= 0 && nk_ && (i == kLow || sl_[i].pitch == want_[i]);
            double damp = hush_ ? .01 : !nk_ ? rel : !lives ? std::min(rel, 1.0) : 0, rub = 0, v = t.m.stuff == STRING ? .036 : .15;
            if (i >= 0 && i < kLow) { if (brush[i] > 0) { const double d = .5 * std::pow(.03, brush[i]); damp = damp > 0 ? std::min(damp, d) : d; } if (lives) { rub = sl_[i].env * prs * std::pow(220 / t.hz, .4); v *= (.35 + .65 * sl_[i].env) * sl_[i].vel; } }
            else if (i == kLow) { rub = .33 * low() * std::pow(110 / t.hz, .3); }
            t.bend += (std::min(1.0, t.lvl * .8) - t.bend) * (1 - std::exp(-n / (.006 * sr_)));
            const double pm = pm_ * (1 + .16 * g_[BEND].v / 100 * t.bend * t.bend);
            t.run(pm, damp, rub, v, nz_ + from, oL_ + from, oR_ + from, n);
        }
    }
    double low() const { return sl_[kLow].env; }
    // the wooden case under the ring: eight of its own low tones, and what the works knock into it. Then the room's share, and what a
    // steady pull leaves as an offset is taken out
    void box() {
        static const double F[8] = {1, 1.47, 2.09, 2.56, 3.3, 4.71, 7.1, 11.3}, T[8] = {.1, .085, .075, .06, .05, .04, .028, .018}, G[8] = {1, .8, -.7, .75, -.6, .5, -.45, .4}, W[8] = {0, .4, -.5, .6, -.6, .5, -.7, .7};
        const double cs = g_[CASE].v / 100, base = 340 * std::pow(.26, g_[SIZE].v / 100), td = std::exp(-1 / (.0011 * sr_));
        double in[CT]; for (int k = 0; k < CT; k++) { tick_ *= td; if (tick_ < 1e-9) tick_ = 0; in[k] = .5 * (oL_[k] + oR_[k]) * cs + tick_ * nz_[k] * 1.6; }
        double cl[CT], cr[CT]; for (int k = 0; k < CT; k++) { const double tk = tick_ > 0 ? 0 : 0; cl[k] = cr[k] = tk; }
        for (int i = 0; i < 8; i++) {
            const double r = std::exp(-6.9078 / (T[i] * sr_)), w = kTau * std::min(base * F[i], .4 * sr_) / sr_, c = r * std::cos(w), s = r * std::sin(w), gi = 2 * (1 - r) * G[i] * 1.5, l = std::sqrt(.5 * (1 - W[i])) * 1.4142, rr = std::sqrt(.5 * (1 + W[i])) * 1.4142;
            double x = cs_[i][0], y = cs_[i][1];
            for (int k = 0; k < CT; k++) { const double nx = c * x - s * y + gi * in[k]; y = s * x + c * y; x = nx; cl[k] += l * y; cr[k] += rr * y; }
            cs_[i][0] = std::fabs(x) + std::fabs(y) < 1e-14 ? 0 : x; cs_[i][1] = cs_[i][0] == 0 ? 0 : y;
        }
        const double hp = std::exp(-kTau * 18 / sr_), dry = 1 - .25 * cs;
        for (int k = 0; k < CT; k++) {
            const double l = oL_[k] * dry + cl[k], r = oR_[k] * dry + cr[k];
            hpL_[1] = l - hpL_[0] + hp * hpL_[1]; hpL_[0] = l; hpR_[1] = r - hpR_[0] + hp * hpR_[1]; hpR_[0] = r;
            oL_[k] = hpL_[1]; oR_[k] = hpR_[1]; oS_[k] = .5 * (hpL_[1] + hpR_[1]);
        }
    }
    // for the picture: how many places, pins and how much they rub; where each pin stands (in places); then every place's note and how loud it is
    void tell(int S, int P, double rosin) {
        if ((say_ -= CT) > 0) return;
        say_ = (long)(sr_ / 40);
        dr_[0] = (float)S; dr_[1] = (float)P; dr_[2] = (float)rosin; for (int q = 0; q < kPins; q++) dr_[3 + q] = (float)(stood_[q] - S * std::floor(stood_[q] / S));
        for (int i = 0; i < kRing; i++) { dr_[8 + i] = i < S && want_[i] ? (float)(want_[i] + std::lround(g_[S1 + i].t)) : 0.f; dr_[20 + i] = sl_[i].now >= 0 ? (float)std::min(1.0, th_[sl_[i].now].lvl) : 0.f; }
        seq_++;
    }

    Thing th_[kThings]; Slot sl_[kRing + 1]; Pin pin_[kPins]; Late late_[kQueue]; int nq_ = 0;
    std::array<Glide, kN> g_; SpaceRoom room_; SongNotes notes_;
    int key_[17] = {}, nk_ = 0, want_[kRing] = {}, low_ = 48, mat_ = 0, mat2_ = -1, tun_ = 0, ord_ = 0, dir_ = 0, pos_ = CT; double kv_[17] = {}, wvel_[kRing] = {};
    bool hit_ = false, gaps_ = false, fromKey_ = false, own_ = true, rolling_ = false, again_ = false, awake_ = false, hush_ = false;
    double beat_ = 0, bpf_ = 0, clock_ = 0, pm_ = 1, auto_ = 0, whirl_ = 0, tick_ = 0, gain_ = 1, space_ = 0, kc_ = .01, stood_[kPins] = {}, cs_[8][2] = {}, hpL_[2] = {}, hpR_[2] = {}; long at_ = 0, say_ = 0;
    double oL_[CT] = {}, oR_[CT] = {}, oS_[CT] = {}, nz_[CT] = {}; uint32_t noise_ = 1;
    float dr_[kSay] = {}; uint32_t seq_ = 0;
};

}  // namespace
REGISTER_AL_INSTRUMENT("carou", Carousel);

}  // namespace inst
}  // namespace al
