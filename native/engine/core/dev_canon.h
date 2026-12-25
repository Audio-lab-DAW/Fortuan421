// Note devices that play by themselves, after the song's notes (25 Dec 2026): the Canon ('ncan').
// They stand in the chain like every note device (dev_midifx.h) and take their notes from core/song_notes.h.
//
// CANON. One melody read by up to four heads. The first is the melody as it is written; each other one has its own speed,
// direction, height, level and start, and may turn the melody upside down. Where a head stands follows from the song's beat
// alone, so playback, an export and a start in the middle give the same notes.
//   cn   from the scene (model/scene.h canonNotes): {"ph": [[P, s,l,p,v, s,l,p,v, ...], ...], "sg": [start, len, phrase, ...]}
//        the phrases of the track's clips (P beats long) and where in the song each is played; repeats beside each other
//        are one piece, so a slow head can go on through them
// Without a clip under it, the Canon keeps what is played live for one phrase and plays from that.
#pragma once
#include <array>
#include <memory>
#include <vector>
#include "dev_midifx.h"
#include "dev_notefx3.h"
#include "song_notes.h"

namespace al {
namespace midi {

struct Canon : NoteFx {
    static constexpr int kHeads = 3, kNotes = 4096, kPhrases = 512, kPieces = 1024, kLive = 128, kPage = 28;
    struct N { double s, l; uint8_t p; float v; };
    struct Phrase { double P = 4, longest = 0; int at = 0, n = 0; };          // its notes stand in fwd[at..at+n), sorted by start
    struct Piece { double start = 0, len = 0; int ph = 0; };
    struct Head { bool on = false; double speed = 1, lv = 1, wait = 0; int dir = 0, up = 0; bool mirror = false; };

    explicit Canon(RenderContext& c) : NoteFx(c), fwd(kNotes + 2 * kLive), rev(kNotes + 2 * kLive), song(std::make_unique<SongNotes>()) {}
    void reset() override { NoteFx::reset(); done = -1e18; nRec = 0; win = LLONG_MIN; live[0].len = live[1].len = 0; for (auto& x : pos) x = -1; }
    long memory(const Ctx& x) const override {   // the longest note a head can still be holding
        double m = 0; for (int i = 0; i < nPh; i++) m = std::max(m, ph[i].longest);
        double slow = 1; for (auto& h : hd) if (h.on) slow = std::min(slow, h.speed);
        return (long)(std::min(32.0, m * std::max(1.0, gate) / slow) / x.bpf) + 1;
    }
    bool busy() const override {
        if (NoteFx::busy()) return true;
        const double b = beatAt(clock); if (live[0].len > 0 || live[1].len > 0) return true;
        return c.rolling && nPc && b < pc[nPc - 1].start + pc[nPc - 1].len + maxWait;
    }

    void ready() override { readNotes(); parse(); }
    void set(const JValue& np) override {
        Processor::set(np); bool notes = np.t != JValue::Object; for (auto& kv : np.o) notes |= kv.first == "cn" || kv.first == "phrase";
        if (notes) readNotes();
        parse();
    }
    // for the picture: [0] beats of the phrase (0: none), [1..4] where the heads are (0..1, -1: silent), [5] how many notes,
    // [6] the first one of this page, then start*64 + length and pitch of each
    int drRead(float* o, uint32_t& seq) const override {
        seq = ++told; const Phrase* f = showing >= 0 ? &ph[showing] : nullptr;
        o[0] = f ? (float)f->P : 0; for (int i = 0; i < 4; i++) o[1 + i] = pos[i]; const int n = f ? f->n : 0; o[5] = (float)n;
        const int pages = std::max(1, (n + kPage - 1) / kPage), at = (int)(told % (uint32_t)pages) * kPage; o[6] = (float)at; int k = 7;
        for (int i = at; i < n && i < at + kPage; i++) { const N& x = fwd[(size_t)(f->at + i)]; o[k++] = (float)x.s; o[k++] = (float)(x.p * 1024 + std::min(1023, (int)std::lround(x.l * 32))); }
        return k;
    }
    // where a head that has read x beats of a phrase of P stands, 0..P (for the picture too)
    static double place(double x, double P, int dir) {
        const double c = std::floor(x / P), u = x - c * P;
        return dir == 1 || (dir == 2 && std::fmod(c, 2.0) != 0) ? P - u : u;
    }

 protected:
    std::vector<N> fwd, rev;   // rev: the same notes as read from the end to the start
    std::array<Phrase, kPhrases + 2> ph; std::array<Piece, kPieces> pc; int nPh = 0, nPc = 0;
    std::unique_ptr<SongNotes> song; Head hd[kHeads];
    double gate = 1, drift = 0, phrase = 0, done = -1e18, maxWait = 0; bool thru = true; int keep = 2;
    // played live: the notes of this phrase's time, and up to two that are being played from
    struct Rec { double on, len; int p; double v; }; Rec rec[kLive]; int nRec = 0; long long win = LLONG_MIN; Piece live[2];
    float pos[4] = {-1, -1, -1, -1}; int showing = -1; mutable uint32_t told = 0;

    static double speedOf(const std::string& s) {
        static const struct { const char* k; double v; } T[] = {{"1/4", .25}, {"1/3", 1.0 / 3}, {"1/2", .5}, {"2/3", 2.0 / 3}, {"3/4", .75}, {"1", 1}, {"5/4", 1.25}, {"4/3", 4.0 / 3}, {"3/2", 1.5}, {"2", 2}, {"3", 3}, {"4", 4}};
        for (auto& t : T) if (s == t.k) return t.v;
        return 1;
    }
    void sortPhrase(Phrase& f) {
        auto* a = &fwd[(size_t)f.at]; auto* b = &rev[(size_t)f.at]; f.longest = 0;
        for (int i = 0; i < f.n; i++) { b[i] = a[i]; b[i].s = std::max(0.0, f.P - a[i].s - a[i].l); f.longest = std::max(f.longest, a[i].l); }
        auto less = [](const N& x, const N& y) { return x.s != y.s ? x.s < y.s : x.p < y.p; };
        std::sort(a, a + f.n, less); std::sort(b, b + f.n, less);
    }
    void readNotes() {
        const double cut = noteBeats(text("phrase", "clip")); phrase = cut; nPh = nPc = 0; int used = 0;
        const JValue& cn = p.at("cn"); if (cn.t != JValue::Object) return;
        for (auto& f : cn["ph"].a) {
            if (nPh >= kPhrases) break;
            Phrase& q = ph[(size_t)nPh]; q = Phrase(); q.at = used; if (!f.a.empty()) q.P = std::max(.25, f.a[0].num(4)); if (cut > 0) q.P = std::min(q.P, cut);
            for (size_t i = 1; i + 3 < f.a.size() && used < kNotes; i += 4) {
                N x{f.a[i].num(), std::max(1e-3, f.a[i + 1].num(.25)), (uint8_t)std::max(0, std::min(127, (int)f.a[i + 2].num(60))), (float)f.a[i + 3].num(.8)};
                if (x.s < 0 || x.s >= q.P - 1e-6) continue;
                x.l = std::min(x.l, q.P - x.s); fwd[(size_t)used++] = x; q.n++;
            }
            sortPhrase(q); nPh++;
        }
        const auto& g = cn["sg"].a;
        for (size_t i = 0; i + 2 < g.size() && nPc < kPieces; i += 3) { const int f = (int)g[i + 2].num(); if (f >= 0 && f < nPh && g[i + 1].num() > 0) pc[(size_t)nPc++] = {g[i].num(), g[i + 1].num(), f}; }
    }
    void parse() override {
        song->read(p); thru = !p.at("thru").t || flag("thru"); gate = num("gate", 100, 10, 200) / 100; drift = num("drift", 0, 0, 4) / 100; keep = whole("keep", 2, 1, 16);
        maxWait = 0;
        for (int i = 0; i < kHeads; i++) {
            char k[8]; auto key = [&](const char* s) { std::snprintf(k, sizeof k, "%s%d", s, i + 2); return (const char*)k; };
            Head& h = hd[i]; h.on = flag(key("on")); h.speed = speedOf(text(key("sp"), "1")) * (1 + drift * (i + 1)); h.lv = num(key("lv"), 80, 0, 100) / 100;
            const std::string d = text(key("dir"), "fwd"); h.dir = d == "back" ? 1 : d == "pend" ? 2 : 0;
            h.up = whole(key("up"), 0, -36, 36); h.wait = noteBeats(text(key("wait"), "off")); h.mirror = flag(key("mir")); if (h.on) maxWait = std::max(maxWait, h.wait);
        }
        const double cut = noteBeats(text("phrase", "clip")); if (cut != phrase) readNotes();
    }

    bool startsOver() const override { return !nRec && !(live[0].len > 0) && !(live[1].len > 0); }
    void freeStart() override { done = -1e18; nRec = 0; win = LLONG_MIN; live[0].len = live[1].len = 0; }
    int pieceAt(double b) const { for (int i = 0; i < nPc; i++) if (b >= pc[(size_t)i].start - 1e-6 && b < pc[(size_t)i].start + pc[(size_t)i].len - 1e-6) return i; return -1; }
    void keyOn(long t, int k, double v, long len) override {
        if (thru) sound(t, k, v, len, k, 0, k);
        const double b = beatAt(t); if (nRec < kLive && !(c.rolling && pieceAt(b) >= 0)) rec[nRec++] = {b, -1, k, v};
    }
    void keyOff(long t, int k) override {
        release(t, k); for (int i = nRec; i-- > 0;) if (rec[i].p == k && rec[i].len < 0) { rec[i].len = std::max(.02, beatAt(t) - rec[i].on); break; }
    }

    double livePhrase() const { return phrase > 0 ? phrase : 8; }
    // the end of a phrase's time: what was played in it is what the heads read from now on
    void liveWindow(double b) {
        const double P = livePhrase(); const long long w = (long long)std::floor(b / P + 1e-7);
        if (w == win || (win != LLONG_MIN && w == win - 1)) return;
        const double from = (double)win * P, to = from + P; const bool first = win == LLONG_MIN, next = !first && w == win + 1; win = w; if (first) return;
        int kept = 0;
        if (next && nRec) {
            const int slot = live[0].len > 0 && live[0].start + live[0].len > to ? 1 : 0;
            Phrase& q = ph[(size_t)(kPhrases + slot)]; q = Phrase(); q.P = P; q.at = kNotes + slot * kLive;
            for (int i = 0; i < nRec; i++) { const double s = rec[i].on - from; if (s < -.2) continue;
                if (s >= P - .12) { rec[kept++] = rec[i]; continue; }   // a little before the line: it is the first note of the next one
                fwd[(size_t)(q.at + q.n++)] = {std::max(0.0, s), std::min(P - std::max(0.0, s), rec[i].len > 0 ? rec[i].len : P), (uint8_t)rec[i].p, (float)rec[i].v}; }
            sortPhrase(q); live[slot] = {to, keep * P, kPhrases + slot};
            Piece& old = live[1 - slot]; if (old.len > 0) old.len = std::max(0.0, std::min(old.len, to - old.start));   // the new one takes over
        }
        nRec = kept; for (auto& x : live) if (x.len > 0 && b >= x.start + x.len + maxWait) x.len = 0;
    }

    void blockStart() override {
        const double b0 = beatAt(clock); double a = b0 - 1e-7; const double z = b0 + (double)c.Q * c.bpf - 1e-7;
        if (done > a - .02 && done < a + .02) a = done;
        done = z; if (a >= z) return;
        liveWindow(b0); for (auto& x : pos) x = -1;
        showing = -1;
        for (int i = 0; i < nPc; i++) { const Piece& g = pc[(size_t)i]; if (g.start >= z) break; if (g.start + g.len + maxWait > a) piece(g, a, z); }
        end = z; const double line = (double)(win + 1) * livePhrase() - 1e-7;
        for (auto& g : live) if (g.len > 0) piece(g, a, std::min(z, line));
    }
    // the line between two phrases of live playing, at its own frame
    double end = 0;
    long nextOwn() override { return win != LLONG_MIN ? (long)std::ceil(timeOf((double)(win + 1) * livePhrase()) - 1e-3) : kNever; }
    void own(long) override { const double at = (double)(win + 1) * livePhrase(); liveWindow(at); for (auto& g : live) if (g.len > 0) piece(g, at - 1e-7, end); }
    void piece(const Piece& g, double a, double z) {
        const Phrase& f = ph[(size_t)g.ph];
        if (a >= g.start - 1e-6 && a < g.start + g.len) { pos[0] = (float)(place(a - g.start, f.P, 0) / f.P); showing = g.ph; }
        for (int i = 0; i < kHeads; i++) {
            const Head& h = hd[i]; if (!h.on || !(h.lv > .005) || !f.n) continue;
            const double s0 = g.start + h.wait, lo = std::max(a, s0 - 1e-7), hi = std::min(z, s0 + g.len - 1e-6); if (lo >= hi) continue;
            const double x0 = (lo - s0) * h.speed, x1 = (hi - s0) * h.speed; if (showing < 0) showing = g.ph;
            pos[i + 1] = (float)(place(std::max(0.0, x0), f.P, h.dir) / f.P);
            for (double cy = std::floor((x0 + 1e-9) / f.P); cy * f.P < x1; cy += 1) {
                const bool back = h.dir == 1 || (h.dir == 2 && std::fmod(std::fabs(cy), 2.0) != 0);
                const N* n = &(back ? rev : fwd)[(size_t)f.at]; const N* e = n + f.n;
                const N* k = std::lower_bound(n, e, x0 - cy * f.P, [](const N& q, double v) { return q.s < v; });
                for (; k < e && cy * f.P + k->s < x1; ++k) {
                    const double at = s0 + (cy * f.P + k->s) / h.speed;
                    int q = k->p; if (h.mirror) q = 2 * (int)fwd[(size_t)f.at].p - q;
                    q = SongNotes::snap(q + h.up, song->landing(at)); while (q < 0) q += 12; while (q > 127) q -= 12;
                    const double L = std::min(k->l / h.speed * gate, s0 + g.len - at);
                    later(std::max(clock, (long)std::ceil(timeOf(at) - 1e-3)), clock, q, k->v * h.lv, frames(L), -1, 0, -1, true);
                }
            }
        }
    }
};

}  // namespace midi
}  // namespace al
