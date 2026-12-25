// Live with parts (25 Dec 2026, docs/native-ui/live-engine.md): where the song stands while Live is on. The part that plays goes
// round; a waiting part takes over at a point of the bar, sample for sample, with nothing loaded and no gap; a held track goes on
// round its own part. This header holds the clock alone (no track, no sound): the thread that renders ahead steps it, every
// queued quantum carries it, and the device's thread follows what it carries, so both paths make the same seam.
//
// Quanta stay whole. A seam `cut` frames into a quantum means: the first `cut` frames are the old place's (old ..), the rest the
// new one's (pos + cut ..). `pos` is always the new place's first frame, so it may lie up to a quantum before a part's start (and
// below 0 when the part starts the song); whoever reads the song's place there takes at least 0.
#pragma once
#include <algorithm>
#include <cstdint>

namespace al {

struct PartNow {
    bool on = false, leave = false, rest = false;   // leave: this quantum lets go of the held tracks, then the song plays as always. rest: a part's rule said stop
    bool chase = false;                             // the seam goes into the middle of something: notes held there start now
    long long pos = 0, a = 0, b = 0;                // the place of this quantum's first frame; the part
    int cut = -1; long long old = 0;                // a seam in this quantum (-1: none)
    uint32_t turn = 0;                              // which switching on of Live this is (PartCfg::turn)
    uint32_t id = 0, pass = 1;                      // which part (the app's own rising number), how many times it plays now
    long long tick = 0, since = 0, glide = 0;       // frames since Live runs (never back), when this part took over, how long its values glide
    uint32_t pid = 0, ppass = 1;                    // the part before: its number, its round when it was left
    long long pa = -1, pb = -1, poff = 0;           // the part before: a track held a moment late goes on in it (its place = pa + (tick - poff) round pb - pa)
    // the last seam, for the screen: what is heard lies behind what is rendered
    long long seamAt = 0, seamFrom = 0, seamTo = 0, seamLen = 0; uint32_t seamId = 0, seamPass = 0;   // seamLen: how long the part before it was
    bool run() const { return on || leave; }
};

struct PartCfg {
    static constexpr int PTS = 1024, HOLDS = 128;
    uint64_t gen = 0;
    uint32_t turn = 0;                              // rises each time Live goes on: the app may count its parts from 1 again
    bool on = false; long long to = -1;             // leaving: on to this place (-1: from where it is)
    uint32_t id = 0; long long a = 0, b = 0;
    struct Next { uint32_t id = 0; long long a = 0, b = 0, glide = 0; bool now = false, stop = false; int pass = 0, n = 0; long long at[PTS]; } next;
    struct Hold { int node = -1; long long a = 0, b = 0; } hold[HOLDS]; int holds = 0;
    const Hold* held(int node) const { for (int i = 0; i < holds; i++) if (hold[i].node == node) return &hold[i]; return nullptr; }
};

inline long long partRound(long long x, long long n) { x %= n; return x < 0 ? x + n : x; }
inline long long partRounds(long long x, long long n) { return (x - partRound(x, n)) / n; }   // the whole rounds in x
// A track is held from here on in the part a..b, in a round of it that began at tick `base`: whose number that round has. It goes on
// counting the rounds of the part it is held in, so what a part counts or picks by its rounds does not start over
inline void partOfHold(const PartNow& s, long long a, long long b, long long base, uint32_t& no, uint32_t& round) {
    const long long n = b - a, half = n / 2;
    auto since = [&](uint32_t id, uint32_t pass, long long began) { no = id; round = (uint32_t)std::max(1LL, pass + partRounds(base - began + half, n)); };
    if (s.a == a && s.b == b) since(s.id, s.pass, s.tick - (s.pos - s.a));
    else if (s.pa == a && s.pb == b) since(s.pid, s.ppass, s.poff);
    else { no = s.id; round = 1; }
}

// the next quantum: s.pos is where it would start if nothing happened
inline void partClock(PartNow& s, const PartCfg& c, int Q) {
    s.cut = -1; s.chase = false;
    if (s.leave) { s.leave = false; return; }
    auto seam = [&](long long at, long long to) {
        const int n = (int)std::max(0LL, at - s.pos);
        s.seamAt = s.tick + n; s.seamFrom = s.pos + n; s.seamTo = to; s.seamLen = s.b - s.a; s.seamId = s.id; s.seamPass = s.pass;
        s.old = s.pos; s.cut = n; s.pos = to - n;
    };
    if (!c.on) {
        if (!s.on) return;
        s.on = false; s.leave = true;
        const long long to = c.to >= 0 ? c.to : s.rest ? s.pos : -1;
        if (to >= 0) { seam(s.pos, to); s.chase = !s.rest && c.to > 0; }
        s.rest = false; return;
    }
    if (!s.on || c.turn != s.turn || c.id > s.id) {   // Live goes on, or the app says where it stands (Play)
        if (!s.on || c.turn != s.turn) { s.since = s.tick; s.pa = s.pb = -1; }
        s.on = true; s.turn = c.turn; s.id = c.id; s.a = c.a; s.b = c.b; s.pass = 1; s.glide = 0; s.rest = false;
    } else if (c.id == s.id) { s.a = c.a; s.b = c.b; }   // its edges were moved
    const auto& x = c.next; const bool waits = x.id > s.id && x.id > c.id;
    const long long e = s.pos + Q;
    auto jump = [&](long long at) {
        if (x.stop) { seam(at, s.b); s.pos = s.b; s.rest = true; s.id = x.id; return; }
        s.pa = s.a; s.pb = s.b; s.poff = s.tick - (s.pos - s.a); s.pid = s.id; s.ppass = s.pass;
        seam(at, x.a);
        s.a = x.a; s.b = x.b; s.id = x.id; s.pass = 1; s.since = s.tick + s.cut; s.glide = x.glide; s.rest = false;
    };
    if (s.rest) { if (waits && !x.stop) { jump(s.pos); s.cut = 0; } return; }
    if (waits && x.now) { jump(s.pos); return; }
    if (waits) {
        const long long* p = std::lower_bound(x.at, x.at + x.n, s.pos);
        if (p < x.at + x.n && *p < e && *p < s.b) { jump(*p); return; }
    }
    if (e <= s.b) return;
    if (waits && (int)s.pass >= std::max(1, x.pass)) { jump(s.b); return; }
    seam(s.b, s.a); s.pass++;
}
// after the quantum was rendered
inline void partWent(PartNow& s, int Q) { if (!s.rest) s.pos += Q; s.tick += Q; }

}  // namespace al
