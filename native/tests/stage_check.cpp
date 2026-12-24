// The Stage's room (engine/core/dev_stage.h on dsp/al_stage*.h; docs/stage-space.md), checked the way a listener would
// complain about it:
//   the ring: rings as long as the room's own maths says at 500 Hz, 1 kHz and 2 kHz (three rooms), then falls silent and
//     sleeps; open air has none;
//   a placed sound: as loud with the room as without it; right is right (speakers: level, headphones: the near ear first);
//     the far ring grows with distance; nothing ever becomes infinite, wherever the sound is put and however loud it is;
//   moving a sound, changing the room, the walls or speakers/headphones while a tone plays: no click;
//   a lane that moved a silent sound: its next note comes from the new place at once;
//   the same input twice, or in blocks of 128 or 512 frames: the same bits;
//   the lanes' travel maps to metres and back;
//   through the bus graph (a scene as native/model/scene.h writes it): the placed track and the hidden return play, the
//     track's pan does not turn it and keeps its loudness, a live move is heard, a track without a place sends nothing to the ring.
//   the test sounds (dsp/al_stage_test.h, engine/mix/sp_test.h): each loop at three sample rates, in every room on speakers
//     and headphones, near and far, going round, started, changed and stopped without a step, rung out to silence; the
//     engine's player asked from another thread while the device's thread mixes.
// Run under ASan+UBSan too. Prints one line per check.   build/alstagecheck
#include "../engine/mix/scene_load.h"
#include "../engine/core/dev_stage.h"
#include "../engine/mix/sp_test.h"
#include "../common/wav.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <thread>

using namespace al;
static const double SR = 48000;
static int fails = 0, total = 0;
static void check(const std::string& name, bool ok, double v) { total++; if (!ok) fails++; printf("%s %-78s %.6g\n", ok ? "ok  " : "FAIL", name.c_str(), v); }
static JValue jv(const std::string& s) { JValue v; std::string e; if (!parseJson(s, v, e)) { fprintf(stderr, "bad json %s\n", s.c_str()); exit(2); } return v; }
static double db(double v) { return 10 * std::log10(std::max(v, 1e-30)); }
typedef std::vector<float> Buf;
static double energy(const Buf& a, size_t from = 0, size_t to = 0) { if (!to) to = a.size(); double s = 0; for (size_t i = from; i < to && i < a.size(); i++) s += (double)a[i] * a[i]; return s; }
static bool finite(const Buf& x) { for (float v : x) if (!std::isfinite(v)) return false; return true; }
static double peak(const Buf& x, size_t from = 0) { double p = 0; for (size_t i = from; i < x.size(); i++) p = std::max(p, (double)std::fabs(x[i])); return p; }

static Buf noise(double secs, float amp, uint32_t seed = 12345) {
    Buf t((size_t)(secs * SR)); uint32_t s = seed;
    for (float& v : t) { s = s * 1664525u + 1013904223u; v = amp * ((float)(s >> 8) / 8388608.f - 1.f); }
    return t;
}
static Buf sine(double hz, double secs, double a) {
    Buf t((size_t)(secs * SR)); for (size_t i = 0; i < t.size(); i++) t[i] = (float)(a * std::min(1.0, i / (0.02 * SR)) * std::sin(2 * M_PI * hz * i / SR)); return t;
}
// How far the worst sample lies from a smooth tone: the second difference against the tone's own (1 = a clean sine).
// Measured against the level around that sample, but never against less than a tenth of the loudest: 3 then means a step
// of one hundredth of the tone where it is loud, and of one thousandth of the loudest where it is quiet.
static double clickRatio(const Buf& x, double hz, size_t from) {
    const double w2 = std::pow(2 * M_PI * hz / SR, 2), floor = 0.1 * peak(x, from); double worst = 0;
    if (floor <= 0) return 0;
    for (size_t i = from + 2; i + 1 < x.size(); i++) {
        double pk = floor; for (size_t k = i > 60 ? i - 60 : 0; k < i + 1; k++) pk = std::max(pk, (double)std::fabs(x[k]));
        worst = std::max(worst, std::fabs(x[i] - 2 * x[i - 1] + x[i - 2]) / (pk * w2));
    }
    return worst;
}

static std::string placeJson(int room, int wall, double x, double y, double z, int out = 0, double amt = 0, double ramt = 0, double tail = 100) {
    char b[400]; snprintf(b, sizeof b, "{\"x\":%.9g,\"y\":%.9g,\"z\":%.9g,\"w\":1,\"amt\":%.9g,\"room\":%d,\"wall\":%d,\"size\":1,\"tail\":%.9g,\"ramt\":%.9g,\"out\":%d}", x, y, z, amt, room, wall, tail, ramt, out);
    return b;
}
static std::string ringJson(int room, int wall, int out = 0, double ramt = 0, double tail = 100) {
    char b[300]; snprintf(b, sizeof b, "{\"room\":%d,\"wall\":%d,\"size\":1,\"tail\":%.9g,\"ramt\":%.9g,\"out\":%d}", room, wall, tail, ramt, out);
    return b;
}

// one placed sound and the ring, wired as the bus graph wires them: the sound's output times its send goes into the ring
struct Rig {
    RenderContext c; std::unique_ptr<stagedev::Place> pl; std::unique_ptr<stagedev::Ring> rg; float sendNow = -1;
    Rig(const std::string& p, const std::string& r) {
        c.sampleRate = SR;
        pl.reset(new stagedev::Place(c)); pl->init(jv(p)); pl->ready();
        rg.reset(new stagedev::Ring(c)); rg->init(jv(r)); rg->ready();
    }
    // dry, ring: the two parts of the output, if asked for
    void run(const Buf& inL, const Buf& inR, Buf& oL, Buf& oR, int block, std::function<void(Rig&, size_t)> hook = nullptr, Buf* ringL = nullptr, Buf* dryL = nullptr, Buf* dryR = nullptr) {
        const size_t n = inL.size(); oL.assign(n, 0); oR.assign(n, 0);
        if (ringL) ringL->assign(n, 0);
        if (dryL) dryL->assign(n, 0);
        if (dryR) dryR->assign(n, 0);
        std::vector<float> a(block), b(block), sa(block), sb(block), ra(block), rb(block);
        for (size_t i = 0; i < n; i += block) {
            if (hook) hook(*this, i);
            const int m = (int)std::min<size_t>(block, n - i);
            c.currentFrame = (double)i;
            pl->process(&inL[i], &inR[i], a.data(), b.data(), m);
            const float lv = pl->stageSend(), l0 = sendNow < 0 ? lv : sendNow;
            for (int k = 0; k < m; k++) { const float g = l0 + (lv - l0) * (float)(k + 1) / m; sa[k] = a[k] * g; sb[k] = b[k] * g; }
            sendNow = lv;
            rg->process(sa.data(), sb.data(), ra.data(), rb.data(), m);
            for (int k = 0; k < m; k++) { oL[i + k] = a[k] + ra[k]; oR[i + k] = b[k] + rb[k]; if (ringL) (*ringL)[i + k] = ra[k]; if (dryL) (*dryL)[i + k] = a[k]; if (dryR) (*dryR)[i + k] = b[k]; }
        }
    }
};

// the ring's own decay in one octave: the time for 60 dB, read between -5 and -25 dB of the energy that is left
static double t60(const Buf& ir, double hz) {
    const double w = 2 * M_PI * hz / SR, q = 1.414, al = std::sin(w) / (2 * q), a0 = 1 + al;
    const double b0 = al / a0, b2 = -al / a0, a1 = -2 * std::cos(w) / a0, a2 = (1 - al) / a0;
    std::vector<double> y(ir.size()); double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    for (int pass = 0; pass < 2; pass++) {   // twice: an octave with steep sides
        x1 = x2 = y1 = y2 = 0;
        for (size_t i = 0; i < ir.size(); i++) { const double x = pass ? y[i] : ir[i]; const double v = b0 * x + b2 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = x; y2 = y1; y1 = v; y[i] = v; }
    }
    std::vector<double> left(ir.size() + 1, 0); for (size_t i = ir.size(); i-- > 0;) left[i] = left[i + 1] + y[i] * y[i];
    double t5 = -1, t25 = -1;
    for (size_t i = 0; i < ir.size(); i++) { const double d = db(left[i] / left[0]); if (t5 < 0 && d <= -5) t5 = i / SR; if (t25 < 0 && d <= -25) { t25 = i / SR; break; } }
    return t5 >= 0 && t25 > t5 ? (t25 - t5) * 3 : -1;
}

// the room both devices ended in: the club, on headphones
static bool r_last(Rig& g) { return g.pl->ps.cur.room == 2 && g.pl->ps.cur.headphones && g.rg->tail.cur.room == 2 && g.rg->tail.cur.headphones && !g.rg->tail.pending; }

static std::string dir;
static bool load(const std::string& json, BusGraph& g, std::string& err) {
    const std::string p = dir + "/scene.json"; std::ofstream(p) << json; size_t frames = 0;
    return loadScene(p, g, frames, {}, err);
}
static void render(BusGraph& g, size_t n, Buf& L, Buf& R, std::function<void(size_t)> hook = nullptr) {
    L.clear(); R.clear(); std::vector<float> a(g.quantum), b(g.quantum);
    for (size_t pos = 0; pos < n; pos += g.quantum) {
        if (hook) hook(pos);
        g.renderQuantum(pos, a.data(), b.data());
        L.insert(L.end(), a.begin(), a.end()); R.insert(R.end(), b.begin(), b.end());
    }
}

// ---- the Stage's test sounds ----
static stage::TestSet testSet(int room, int wall, double x, double y, double z, bool hp = false, bool round = false) {
    stage::TestSet s; s.room.room = room; s.room.wall = wall; s.room.headphones = hp; s.x = x; s.y = y; s.z = z; s.round = round; return s;
}
// what the player adds in `secs`, appended to L and R
static void mixTest(stage::RoomTest& t, Buf& L, Buf& R, double secs, int block = 128) {
    const size_t n = (size_t)(secs * SR), at = L.size(); L.resize(at + n, 0.f); R.resize(at + n, 0.f);
    for (size_t i = 0; i < n; i += block) t.mix(&L[at + i], &R[at + i], (int)std::min<size_t>(block, n - i));
}
static double step(const Buf& x, size_t a, size_t b) { double m = 0; for (size_t i = a + 1; i < b && i < x.size(); i++) m = std::max(m, (double)std::fabs(x[i] - x[i - 1])); return m; }

static void testSoundChecks() {
    NodeFloatState fz;      // tiny numbers end as zero, as on the device's thread (sp_test.h)
    int nS = 0; const stage::TestSoundInfo* TS = stage::testSounds(nS);
    const int STUDIO = stage::roomIndex("studio"), HALL = stage::roomIndex("hall"), OPEN = stage::roomIndex("open"), WOOD = stage::wallIndex("wood");
    const int BEAT = stage::testSoundIndex("beat"), KEYS = stage::testSoundIndex("keys"), NOISE = stage::testSoundIndex("noise"), CLICK = stage::testSoundIndex("click");
    check("test sounds: six, found by name", nS == 6 && stage::testSoundIndex("clap") == 0 && BEAT == 1 && KEYS == 3 && CLICK == 5 && stage::testSoundIndex("song") < 0, nS);
    std::vector<Buf> loop((size_t)nS);
    for (int i = 0; i < nS; i++) {
        const double rates[3] = {48000, 44100, 96000}; double lv[3] = {}, endPk = 0, lenErr = 0, pkLo = 9, pkHi = 0; bool ok = true;
        for (int r = 0; r < 3; r++) {
            const Buf a = stage::testSoundLoop(i, rates[r]), b = stage::testSoundLoop(i, rates[r]);
            ok = ok && finite(a) && a == b;
            lenErr = std::max(lenErr, std::fabs(a.size() / rates[r] - TS[i].seconds));
            lv[r] = db(energy(a) / (double)a.size()); pkLo = std::min(pkLo, peak(a)); pkHi = std::max(pkHi, peak(a));
            endPk = std::max(endPk, peak(a, a.size() - (size_t)(0.02 * rates[r])));
            if (r == 0) loop[(size_t)i] = a;
        }
        const std::string nm = std::string("test sound ") + TS[i].id;
        check(nm + ": finite, the same each time, as long as it says, peak 0.4 to 0.96, its last 20 ms silent", ok && lenErr < 1e-4 && pkLo >= 0.4 && pkHi <= 0.96 && endPk < 1e-3, endPk);
        const double off = std::max(std::fabs(lv[1] - lv[0]), std::fabs(lv[2] - lv[0]));
        check(nm + ": as loud at 44.1 and 96 kHz as at 48 kHz (1 dB)", off < 1, off);
    }
    stage::headPrepare(SR);
    auto player = [&](stage::RoomTest& t, const stage::TestSet& s, int sound) { t.prepare(SR, stage::headEars); t.set(s); t.start(&loop[(size_t)sound]); };

    // every room, on speakers and on headphones, standing and going round
    {
        int nR = 0; stage::rooms(nR); bool ok = true; double lo = 9, hi = 0;
        for (int room = 0; room < nR; room++) for (int hp = 0; hp < 2; hp++) for (int rd = 0; rd < 2; rd++) {
            stage::RoomTest t; player(t, testSet(room, WOOD, 1.5, 3, 0.3, hp != 0, rd != 0), BEAT);
            Buf L, R; mixTest(t, L, R, 2.5);
            const double p = std::max(peak(L), peak(R)); ok = ok && finite(L) && finite(R); lo = std::min(lo, p); hi = std::max(hi, p);
        }
        check("test sound, every room, speakers and headphones, standing and going round: finite, heard, under full scale", ok && lo > 0.05 && hi < 0.9, hi);
    }
    // the room keeps a sound's loudness: the burst of noise in the hall against the same burst alone on both speakers
    {
        stage::RoomTest t; stage::TestSet s = testSet(HALL, WOOD, 0, 3, 0); s.gainDb = 0; player(t, s, NOISE);
        Buf L, R; mixTest(t, L, R, 2.0);
        const double got = db((energy(L) + energy(R)) / (2 * energy(loop[(size_t)NOISE])));
        check("test sound: as loud in the room as the sound alone (noise burst, hall, 3 m; within 2 dB)", std::fabs(got) < 2, got);
    }
    // 1 m against 11 m: far away the room's ring is a larger share of what is heard
    {
        double share[2] = {}, late[2] = {};
        for (int k = 0; k < 2; k++) {
            stage::RoomTest t; player(t, testSet(HALL, WOOD, 0, k ? 11 : 1, 0), NOISE);
            Buf L, R; mixTest(t, L, R, 2.0);
            const size_t cut = (size_t)(0.7 * SR);      // the burst ends at 0.45 s: from 0.7 s on only the room is left
            share[k] = db((energy(L, cut) + energy(R, cut)) / (energy(L) + energy(R))); late[k] = t.ps.late();
        }
        check("test sound: at 11 m the room's ring is a larger share of the sound than at 1 m (6 dB or more)", share[1] > share[0] + 6 && late[1] > late[0], share[1] - share[0]);
    }
    // going round: one turn in 4 s, to the right first; with a turn time below zero, the other way
    for (int dir = 0; dir < 2; dir++) {
        stage::RoomTest t; stage::TestSet s = testSet(STUDIO, WOOD, 0, 2.5, 0.4, false, true); s.turnSec = dir ? -4 : 4; player(t, s, KEYS);
        const int B = 128; Buf L((size_t)B), R((size_t)B); int quarters = 0; double rLo = 99, rHi = 0, zOff = 0, turned = 0, eL[2] = {}, eR[2] = {}; stage::Vec was, first; bool fin = true;
        for (int i = 0; i < (int)(4 * SR); i += B) {
            std::fill(L.begin(), L.end(), 0.f); std::fill(R.begin(), R.end(), 0.f); t.mix(L.data(), R.data(), B);
            const stage::Vec p = t.now; const double r = std::sqrt(p.x * p.x + p.y * p.y); fin = fin && finite(L) && finite(R);
            if (i == 0) first = p; else turned += was.y * p.x - was.x * p.y;    // above zero: to the right of where it was, seen from the listener
            was = p; rLo = std::min(rLo, r); rHi = std::max(rHi, r); zOff = std::max(zOff, std::fabs(p.z - 0.4));
            quarters |= 1 << ((p.x >= 0 ? 1 : 0) + (p.y >= 0 ? 2 : 0));
            const int side = p.x < -1.5 ? 0 : p.x > 1.5 ? 1 : -1;
            if (side >= 0) { eL[side] += energy(L); eR[side] += energy(R); }
        }
        const double leftSide = db(eL[0] / eR[0]), rightSide = db(eR[1] / eL[1]);
        if (!dir) {
            check("going round: starts where it stands, passes all four quarters in one turn, keeps its distance (5 cm) and height", fin && std::fabs(first.x) < 0.05 && std::fabs(first.y - 2.5) < 0.05 && quarters == 15 && rLo > 2.45 && rHi < 2.55 && zOff < 0.01 && turned > 0, rHi - rLo);
            check("going round: at the left the left speaker is louder, at the right the right one (6 dB)", leftSide > 6 && rightSide > 6, std::min(leftSide, rightSide));
        } else check("going round the other way: all four quarters, to the left first", fin && quarters == 15 && turned < 0, turned);
    }
    // stopped, started again and changed for another sound while it plays: never a step. Open air: nothing but the sound itself.
    {
        stage::RoomTest t; player(t, testSet(OPEN, WOOD, 0, 2, 0), KEYS);
        Buf L, R; mixTest(t, L, R, 1.0);
        const size_t s0 = L.size(); const double before = step(L, s0 - 9600, s0);
        t.stop(); mixTest(t, L, R, 1.0);
        check("test sound: stopped, it fades without a step and is silent within 150 ms (open air)", step(L, s0, s0 + 9600) <= before * 1.05 && peak(L, s0 + 7200) < 1e-5 && before > 1e-3, step(L, s0, s0 + 9600) / before);
        check("test sound: stopped and faded, nothing is left to mix", !t.sounding(), 0);
        t.start(&loop[(size_t)KEYS]); mixTest(t, L, R, 1.0);
        const size_t s1 = L.size(); t.start(&loop[(size_t)KEYS]); mixTest(t, L, R, 0.2);
        check("test sound: started again while it plays, it fades and begins at its beginning, without a step", step(L, s1, s1 + 2160) <= before * 1.05 && t.src == &loop[(size_t)KEYS] && t.pos > (size_t)(0.1 * SR) && t.pos <= (size_t)(0.2 * SR), (double)t.pos / SR);
        mixTest(t, L, R, 0.8);
        const size_t s2 = L.size(); t.start(&loop[(size_t)CLICK]); mixTest(t, L, R, 0.03);
        const double fade = step(L, s2, L.size()); mixTest(t, L, R, 0.17);
        check("test sound: another sound takes over after the first has faded, without a step", fade <= before * 1.05 && t.src == &loop[(size_t)CLICK] && t.pos > (size_t)(0.1 * SR) && t.pos <= (size_t)(0.2 * SR) && peak(L, s2 + (size_t)(0.03 * SR)) > 0.2, (double)t.pos / SR);
    }
    // stopped in a room: the room rings out, then nothing is left to mix (the engine's player then adds nothing at all)
    {
        stage::RoomTest t; player(t, testSet(STUDIO, WOOD, 1, 3, 0), BEAT);
        Buf L, R; mixTest(t, L, R, 1.5); t.stop();
        const size_t s0 = L.size(); double secs = 0;
        while (t.sounding() && secs < 20) { mixTest(t, L, R, 0.25); secs += 0.25; }
        const double ring = db(energy(L, s0 + 4800, s0 + 19200) / energy(L, s0 - 14400, s0));
        check("test sound: stopped in a room, the room rings on (studio; -60 to -3 dB in the next 0.4 s), then nothing is left to mix (-140 dB) within 8 s", ring > -60 && ring < -3 && secs < 8 && !t.sounding() && peak(L, L.size() - 4800) <= 1e-7, ring);
    }
    // the device's block length: 128 and 512 frames give the same bits; any other length the same sound
    {
        Buf L[3], R[3]; const int blocks[3] = {128, 512, 441};
        for (int k = 0; k < 3; k++) { stage::RoomTest t; player(t, testSet(HALL, WOOD, -2, 4, 0.5), BEAT); mixTest(t, L[k], R[k], 3.0, blocks[k]); }
        double diff = 0; for (size_t i = 0; i < L[0].size(); i++) diff = std::max(diff, (double)std::fabs(L[0][i] - L[2][i]));
        check("test sound: blocks of 128 or 512 frames give the same bits; blocks of 441 the same sound (-80 dB)", L[0] == L[1] && R[0] == R[1] && finite(L[2]) && diff < 1e-4 * peak(L[0]), diff / peak(L[0]));
    }
    // ---- the engine's player (sp_test.h): what the caller's thread asks for, what the device's thread mixes ----
    {
        al::sptest::Player P; al::sptest::Want w; w.on = true; w.sound = BEAT; w.set = testSet(STUDIO, WOOD, 0, 3, 0);
        auto run = [&](double secs, double rate, Buf& L, Buf& R, float bed = 0.f) {
            const size_t n = (size_t)(secs * rate), at = L.size(); L.resize(at + n, bed); R.resize(at + n, bed);
            for (size_t i = 0; i < n; i += 256) P.mix(&L[at + i], &R[at + i], (int)std::min<size_t>(256, n - i), rate);
        };
        Buf L, R; run(0.2, SR, L, R);
        const std::string none = P.apply(w, 0);
        check("player: silent before it is asked; without an open output it says so", peak(L) == 0 && !P.live.load() && none == "no output is open" && !P.on.load(), peak(L));
        const std::string said = P.apply(w, SR); run(1.0, SR, L, R);
        check("player: asked, the sound is heard", said.empty() && peak(L) > 0.05 && finite(L) && finite(R) && P.live.load() && P.starts.load() == 1, peak(L));
        w.set.x = 3; P.apply(w, SR); run(1.0, SR, L, R);
        check("player: put elsewhere while it plays, it glides there and does not begin again", P.starts.load() == 1 && std::fabs(P.nowX.load() - 3) < 0.05, P.nowX.load());
        w.set.x = 30; P.apply(w, SR); run(1.0, SR, L, R);
        check("player: put outside the walls, it is heard and shown just inside them (studio: 4 m to the wall)", P.nowX.load() > 3.4 && P.nowX.load() < 3.9, P.nowX.load());
        w.again = true; P.apply(w, SR); w.again = false; w.sound = 0; P.apply(w, SR);
        check("player: again, or another sound, begins at the beginning", P.starts.load() == 3, (double)P.starts.load());
        w.set.gainDb = 6; P.apply(w, SR); Buf fL, fR; run(1.0, SR, fL, fR, 0.9f);
        check("player: over a song at full scale it never passes full scale", peak(fL) <= 1 && peak(fR) <= 1 && peak(fL) > 0.99, peak(fL));
        Buf xL, xR; run(0.2, 44100, xL, xR);
        check("player: the device opened again at another rate: silent, and it says it stopped", peak(xL) == 0 && !P.live.load() && !P.on.load(), peak(xL));
        w.set.gainDb = -6; P.apply(w, 44100); run(0.5, 44100, xL, xR);
        check("player: asked again at the new rate, it plays", P.live.load() && P.on.load() && peak(xL) > 0.05 && finite(xL), peak(xL));
        w.on = false; P.apply(w, 44100); Buf oL, oR; run(8, 44100, oL, oR);
        check("player: off, the room rings out, then it is exactly silent and adds nothing", !P.live.load() && energy(oL, 4410, 13230) > 0 && peak(oL, (size_t)(7.5 * 44100)) == 0, db(energy(oL, 4410, 13230)));
    }
    // asked from one thread while another mixes, as in the engine: rooms, sounds and the device's rate change (run with sanitizers too)
    {
        al::sptest::Player P; std::atomic<bool> done{false}, bad{false}; std::atomic<long> blocks{0};
        std::thread dev([&] {
            NodeFloatState f2; Buf L(256), R(256); long k = 0;
            while (!done.load()) {
                std::fill(L.begin(), L.end(), 0.f); std::fill(R.begin(), R.end(), 0.f);
                P.mix(L.data(), R.data(), 256, (k++ / 64) % 2 ? 44100.0 : 48000.0);
                if (!finite(L) || !finite(R)) bad.store(true);
                blocks++;
            }
        });
        for (int i = 0; i < 150; i++) {
            al::sptest::Want w; w.on = i % 7 != 6; w.sound = i % 6; w.again = i % 5 == 0;
            w.set = testSet(i % 6, i % 4, (i % 9) - 4, 1 + i % 11, (i % 3) - 1, i % 2 != 0, i % 3 == 0);
            P.apply(w, i % 20 < 10 ? 48000.0 : 44100.0);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        done.store(true); dev.join();
        check("player: asked 150 times from one thread while another mixes: nothing breaks", !bad.load() && blocks.load() > 150, (double)blocks.load());
    }
}


int main() {
    registerCoreDevices();
    int nRooms = 0, nWalls = 0; const stage::RoomDef* rooms = stage::rooms(nRooms); stage::wallMaterials(nWalls);
    const int BOOTH = stage::roomIndex("booth"), STUDIO = stage::roomIndex("studio"), HALL = stage::roomIndex("hall"), CHURCH = stage::roomIndex("church"), OPEN = stage::roomIndex("open");
    const int WOOD = stage::wallIndex("wood"), CONCRETE = stage::wallIndex("concrete"), CURTAINS = stage::wallIndex("curtains");
    check("the rooms and walls are there by name", nRooms == 6 && nWalls == 4 && BOOTH == 0 && STUDIO == 1 && OPEN == 5 && std::string(rooms[HALL].id) == "hall", nRooms);

    // ---- the ring rings as long as the room says ----
    {
        struct T { int room, wall; double secs; const char* name; } tests[] = {{STUDIO, WOOD, 2.5, "studio, wood"}, {HALL, WOOD, 5, "hall, wood"}, {CHURCH, CONCRETE, 9, "church, concrete"}};
        for (const T& t : tests) {
            RenderContext c; c.sampleRate = SR; stagedev::Ring r(c); r.init(jv(ringJson(t.room, t.wall))); r.ready();
            Buf in((size_t)(t.secs * SR), 0.f), oL(in.size()), oR(in.size()); in[0] = 1;
            for (size_t i = 0; i < in.size(); i += 128) r.process(&in[i], &in[i], &oL[i], &oR[i], (int)std::min<size_t>(128, in.size() - i));
            stage::Room rm; rm.make(t.room, t.wall, 1, 1);
            for (double hz : {500.0, 1000.0, 2000.0}) {
                const double got = t60(oL, hz), want = rm.tAt(hz);
                char nm[160]; snprintf(nm, sizeof nm, "ring, %s, %g Hz: %.2f s where the room says %.2f s (within 25 %%)", t.name, hz, got, want);
                check(nm, got > 0 && std::fabs(got / want - 1) < 0.25, got / want);
            }
            check(std::string("ring, ") + t.name + ": finite, and left and right are not the same", finite(oL) && finite(oR) && energy(oL) > 0 && std::fabs(energy(oL) - energy(oR)) / energy(oL) < 0.5 && oL != oR, db(energy(oL)));
        }
    }
    // ---- the ring falls silent and sleeps; open air has no ring ----
    {
        RenderContext c; c.sampleRate = SR; stagedev::Ring r(c); r.init(jv(ringJson(STUDIO, WOOD))); r.ready();
        Buf in = noise(0.5, 0.5f); in.resize((size_t)(8 * SR), 0.f); Buf oL(in.size()), oR(in.size());
        for (size_t i = 0; i < in.size(); i += 128) r.process(&in[i], &in[i], &oL[i], &oR[i], 128);
        const double tsl = r.tailSleepSec();
        check("ring: asleep and exactly silent after the tail (studio)", r.tail.sleeping() && peak(oL, (size_t)((0.5 + tsl) * SR)) == 0, peak(oL, (size_t)((0.5 + tsl) * SR)));
        check("ring: the engine may stop calling it after 3 to 6 s of quiet (studio)", tsl >= 3 && tsl < 6, tsl);
        RenderContext c2; c2.sampleRate = SR; stagedev::Ring o(c2); o.init(jv(ringJson(OPEN, WOOD))); o.ready();
        Buf n2 = noise(1, 0.5f), pL(n2.size()), pR(n2.size());
        for (size_t i = 0; i < n2.size(); i += 128) o.process(&n2[i], &n2[i], &pL[i], &pR[i], 128);
        check("ring: open air has none", peak(pL) == 0 && peak(pR) == 0, peak(pL));
    }
    // ---- a placed sound is as loud with the room as without it ----
    {
        struct T { int room, wall; double x, y, z; const char* name; } tests[] = {
            {STUDIO, WOOD, 0, 2, 0, "studio, 2 m in front"}, {STUDIO, WOOD, -2.5, 1.5, 0.4, "studio, left and near"}, {BOOTH, CURTAINS, 1, 1.2, 0, "booth with curtains"},
            {HALL, WOOD, 3, 5, 0, "hall, 6 m away"}, {CHURCH, CONCRETE, -2, 3, 0, "church, concrete"}};
        for (const T& t : tests) {
            Rig g(placeJson(t.room, t.wall, t.x, t.y, t.z), ringJson(t.room, t.wall));
            Buf a = noise(8, 0.25f, 7), oL, oR;
            g.run(a, a, oL, oR, 128);
            const size_t f0 = (size_t)(5 * SR);
            const double d = db((energy(oL, f0) + energy(oR, f0)) / (2 * energy(a, f0)));
            check(std::string("loudness kept, ") + t.name + " (within 1.5 dB)", finite(oL) && std::fabs(d) < 1.5, d);
        }
        // a wide stereo sound (left and right with nothing in common): whole in the middle; to one side it folds to a
        // point there, as under any pan, and so loses up to half its power
        for (int side = 0; side < 2; side++) {
            Rig g(placeJson(STUDIO, WOOD, side ? -2.5 : 0, side ? 0.3 : 2, 0), ringJson(STUDIO, WOOD));
            Buf a = noise(4, 0.25f, 7), b = noise(4, 0.25f, 99), oL, oR; g.run(a, b, oL, oR, 128);
            const size_t f0 = (size_t)(2 * SR);
            const double d = db((energy(oL, f0) + energy(oR, f0)) / (energy(a, f0) + energy(b, f0)));
            if (!side) check("a wide stereo sound in the middle keeps its loudness (within 1.5 dB)", std::fabs(d) < 1.5, d);
            else check("a wide stereo sound far to one side folds: 1.5 to 3.5 dB less", d < -1.5 && d > -3.5, d);
        }
        Rig g(placeJson(OPEN, WOOD, 4, 3, 0), ringJson(OPEN, WOOD));
        check("open air: nothing is sent to the ring", g.pl->stageSend() == 0, g.pl->stageSend());
        Rig n(placeJson(HALL, WOOD, 0, 2, 0), ringJson(HALL, WOOD)), f(placeJson(HALL, WOOD, 0, 8, 0), ringJson(HALL, WOOD));
        check("the ring's share grows with distance (hall, 8 m against 2 m)", f.pl->stageSend() > 2 * n.pl->stageSend() && n.pl->stageSend() > 0, f.pl->stageSend() / std::max(1e-9f, n.pl->stageSend()));
        Rig q(placeJson(HALL, WOOD, 0, 4, 0, 0, -12), ringJson(HALL, WOOD)), u(placeJson(HALL, WOOD, 0, 4, 0, 0, 0), ringJson(HALL, WOOD));
        check("a sound's own room amount of -12 dB quarters its share of the ring", std::fabs(q.pl->stageSend() / u.pl->stageSend() - 0.251) < 0.05, q.pl->stageSend() / u.pl->stageSend());
    }
    // ---- right is right ----
    {
        Buf a = noise(1, 0.25f, 3), oL, oR, dL, dR;
        Rig s(placeJson(STUDIO, WOOD, 3, 1, 0), ringJson(STUDIO, WOOD)); s.run(a, a, oL, oR, 128, nullptr, nullptr, &dL, &dR);
        check("speakers: a sound on the right is louder on the right (over 6 dB)", db(energy(dR) / energy(dL)) > 6, db(energy(dR) / energy(dL)));
        Rig m(placeJson(STUDIO, WOOD, 0, 2, 0), ringJson(STUDIO, WOOD)); m.run(a, a, oL, oR, 128, nullptr, nullptr, &dL, &dR);
        check("speakers: a sound in the middle is as loud left as right (within 1 dB)", std::fabs(db(energy(dR) / energy(dL))) < 1, db(energy(dR) / energy(dL)));
        Buf click((size_t)(0.2 * SR), 0.f); click[100] = 1;
        Rig h(placeJson(OPEN, WOOD, 3, 0.001, 0, 1), ringJson(OPEN, WOOD, 1)); h.run(click, click, oL, oR, 128, nullptr, nullptr, &dL, &dR);
        size_t iL = 0, iR = 0; for (size_t i = 0; i < dL.size(); i++) { if (std::fabs(dL[i]) > std::fabs(dL[iL])) iL = i; if (std::fabs(dR[i]) > std::fabs(dR[iR])) iR = i; }
        const double ms = ((double)iL - (double)iR) / SR * 1000;
        check("headphones: a sound on the right reaches the right ear first (0.4 to 0.9 ms)", ms > 0.4 && ms < 0.9, ms);
        check("headphones: and is louder there", energy(dR) > 2 * energy(dL), db(energy(dR) / energy(dL)));
        Rig hf(placeJson(STUDIO, WOOD, 0, 2, 0, 1), ringJson(STUDIO, WOOD, 1)); hf.run(a, a, oL, oR, 128);
        const double dh = db((energy(oL) + energy(oR)) / (2 * energy(a)));
        check("headphones: a sound in front keeps its loudness (within 2 dB)", std::fabs(dh) < 2, dh);
    }
    // ---- nothing ever becomes infinite ----
    {
        double worst = 0; bool fin = true;
        const double at[][3] = {{0, 0, 0}, {60, 60, 40}, {-60, -60, -10}, {0.001, 0.001, 0}, {0, -3, 0}, {8.9, 11.9, 9.7}};
        for (int out = 0; out < 2; out++) for (auto& p : at) for (int room : {BOOTH, HALL, OPEN}) {
            Rig g(placeJson(room, CONCRETE, p[0], p[1], p[2], out, 12, 12, 200), ringJson(room, CONCRETE, out, 12, 200));
            Buf a = noise(1.5, 4.f, 5), b = noise(1.5, 4.f, 6), oL, oR; g.run(a, b, oL, oR, 128);
            fin = fin && finite(oL) && finite(oR); worst = std::max(worst, std::max(peak(oL), peak(oR)));
        }
        check("finite and bounded for any place, both outputs, +12 dB room, noise at +12 dB", fin && worst < 200, worst);
        Rig g(placeJson(STUDIO, WOOD, 0, 2, 0), ringJson(STUDIO, WOOD));
        g.pl->set(jv("{\"x\":null,\"y\":\"abc\",\"room\":99,\"wall\":-3,\"tail\":1e9,\"amt\":-1e9}")); g.rg->set(jv("{\"room\":99,\"tail\":-5,\"ramt\":1e9}"));
        Buf a = noise(1, 0.25f), oL, oR; g.run(a, a, oL, oR, 128);
        check("settings that make no sense are taken to the nearest that does", finite(oL) && finite(oR) && peak(oL) < 20, peak(oL));
    }
    // ---- no clicks ----
    {
        const double hz = 440; Buf a = sine(hz, 4, 0.5), oL, oR, ring, dL, dR;
        Rig still(placeJson(HALL, WOOD, 0, 3, 0), ringJson(HALL, WOOD)); still.run(a, a, oL, oR, 128, nullptr, &ring, &dL, &dR);
        const double base = std::max(clickRatio(dL, hz, 9600), clickRatio(dR, hz, 9600));
        Rig mv(placeJson(HALL, WOOD, 0, 3, 0), ringJson(HALL, WOOD));
        mv.run(a, a, oL, oR, 128, [&](Rig& g, size_t i) {   // round the listener at 3 m, once in 2 s: a lane would do the same
            const double ph = 2 * M_PI * (double)i / (2 * SR); char b[120]; snprintf(b, sizeof b, "{\"x\":%.6f,\"y\":%.6f}", 3 * std::sin(ph), 3 * std::cos(ph)); g.pl->set(jv(b)); }, &ring, &dL, &dR);
        const double moved = std::max(clickRatio(dL, hz, 9600), clickRatio(dR, hz, 9600));
        check("a tone that stands still is a clean tone", base < 1.5, base);
        check("a tone moved round the listener stays smooth (no clicks)", moved < 3, moved);
        Rig jump(placeJson(HALL, WOOD, -6, 3, 0), ringJson(HALL, WOOD));
        jump.run(a, a, oL, oR, 128, [&](Rig& g, size_t i) { if (i == 96000) g.pl->set(jv("{\"x\":6,\"y\":8,\"z\":3}")); }, &ring, &dL, &dR);
        const double jumped = std::max(clickRatio(dL, hz, 9600), clickRatio(dR, hz, 9600));
        check("a tone thrown across the hall glides there (no click)", jumped < 3, jumped);
        auto change = [&](const char* name, const std::string& pset, const std::string& rset, double lim, int out0 = 0) {
            Rig g(placeJson(STUDIO, WOOD, 1, 2, 0, out0), ringJson(STUDIO, WOOD, out0)); Buf xL, xR, rg, pL, pR;
            g.run(a, a, xL, xR, 128, [&](Rig& r, size_t i) { if (i == 96000) { r.pl->set(jv(pset)); r.rg->set(jv(rset)); } }, &rg, &pL, &pR);
            const double cr = std::max(std::max(clickRatio(pL, hz, 9600), clickRatio(pR, hz, 9600)), clickRatio(rg, hz, 24000));
            check(name, finite(xL) && cr < lim && energy(pL, 120000) > 0, cr);
        };
        change("another room while a tone plays: no click", "{\"room\":3}", "{\"room\":3}", 3);
        change("other walls while a tone plays: no click", "{\"wall\":1}", "{\"wall\":1}", 3);
        change("speakers to headphones while a tone plays: no click", "{\"out\":1}", "{\"out\":1}", 3);
        change("room amount and tail length while a tone plays: no click", "{\"ramt\":6,\"tail\":180,\"amt\":-6}", "{\"ramt\":6,\"tail\":180}", 3);
        change("headphones back to speakers while a tone plays: no click", "{\"out\":0}", "{\"out\":0}", 3, 1);
        // a slider that is dragged: the tail length and the room's amount change in every block for half a second
        {
            Rig g(placeJson(HALL, CONCRETE, -2, 4, 0), ringJson(HALL, CONCRETE)); Buf xL, xR, rg, pL, pR;
            g.run(a, a, xL, xR, 128, [&](Rig& r, size_t i) {
                if (i < 96000 || i >= 120000) return;
                const double u = (double)(i - 96000) / 24000; char b[120]; snprintf(b, sizeof b, "{\"tail\":%.4f,\"ramt\":%.4f}", 100 + 100 * u, -6 + 12 * u);
                r.pl->set(jv(b)); r.rg->set(jv(b)); }, &rg, &pL, &pR);
            const double cr = std::max(std::max(clickRatio(pL, hz, 9600), clickRatio(pR, hz, 9600)), clickRatio(rg, hz, 24000));
            check("tail length and room amount dragged while a tone plays: no click", finite(xL) && cr < 3, cr);
        }
        // three rooms asked for in a row, faster than one change takes
        {
            Rig g(placeJson(STUDIO, WOOD, 1, 2, 0), ringJson(STUDIO, WOOD)); Buf xL, xR, rg, pL, pR;
            g.run(a, a, xL, xR, 128, [&](Rig& r, size_t i) {
                const char* st = i == 96000 ? "{\"room\":3}" : i == 96000 + 256 ? "{\"room\":4,\"wall\":1}" : i == 96000 + 1280 ? "{\"room\":2,\"out\":1}" : nullptr;
                if (st) { r.pl->set(jv(st)); r.rg->set(jv(st)); } }, &rg, &pL, &pR);
            const double cr = std::max(std::max(clickRatio(pL, hz, 9600), clickRatio(pR, hz, 9600)), clickRatio(rg, hz, 24000));
            check("three rooms in a row, faster than one change takes: no click, and the last one stays", finite(xL) && cr < 3 && r_last(g) && energy(rg, 168000) > 0, cr);
        }
    }
    // ---- a lane that moved a silent sound: the next note comes from the new place at once ----
    {
        Buf a((size_t)(2.5 * SR), 0.f); for (size_t i = (size_t)(2 * SR); i < a.size(); i++) a[i] = (float)(0.5 * std::sin(2 * M_PI * 700 * i / SR));
        for (size_t i = 0; i < 4800; i++) a[i] = (float)(0.5 * std::sin(2 * M_PI * 700 * i / SR));
        Buf oL, oR, ring, dL, dR;
        Rig g(placeJson(OPEN, WOOD, -8, 2, 0), ringJson(OPEN, WOOD));
        g.run(a, a, oL, oR, 128, [&](Rig& r, size_t i) { if (i == 562 * 128) r.pl->set(jv("{\"x\":8}")); }, &ring, &dL, &dR);
        const size_t f0 = (size_t)(2 * SR), f1 = f0 + 480;
        check("first 10 ms of the note after the move: already on the right (over 10 dB)", db(energy(dR, f0, f1) / std::max(1e-30, energy(dL, f0, f1))) > 10, db(energy(dR, f0, f1) / std::max(1e-30, energy(dL, f0, f1))));
        check("before the move it was on the left", db(energy(dL, 0, 4800) / std::max(1e-30, energy(dR, 0, 4800))) > 10, db(energy(dL, 0, 4800) / std::max(1e-30, energy(dR, 0, 4800))));
    }
    // ---- the same bits twice, and in blocks of 128 or 512 ----
    {
        Buf a = noise(1.5, 0.25f, 21), b = noise(1.5, 0.25f, 22), o1, p1, o2, p2, o3, p3;
        for (int out = 0; out < 2; out++) {
            Rig g1(placeJson(HALL, WOOD, 2, 4, 1, out), ringJson(HALL, WOOD, out)), g2(placeJson(HALL, WOOD, 2, 4, 1, out), ringJson(HALL, WOOD, out)), g3(placeJson(HALL, WOOD, 2, 4, 1, out), ringJson(HALL, WOOD, out));
            g1.run(a, b, o1, p1, 128); g2.run(a, b, o2, p2, 128); g3.run(a, b, o3, p3, 512);
            check(out ? "headphones: two runs give the same bits" : "speakers: two runs give the same bits", o1 == o2 && p1 == p2, 0);
            check(out ? "headphones: blocks of 512 give the same bits as 128" : "speakers: blocks of 512 give the same bits as 128", o1 == o3 && p1 == p3, 0);
        }
    }
    // ---- the lanes' travel ----
    {
        double worst = 0; bool mono = true;
        for (int ax = 0; ax < 3; ax++) {
            for (double m : {-18.0, -5.0, -0.3, 0.0, 0.7, 2.0, 9.5, 14.0}) { if (ax == 2 && m < -1.2) continue; worst = std::max(worst, std::fabs(stage::laneToMetres(ax, stage::metresToLane(ax, m)) - m)); }
            for (int i = 1; i <= 100; i++) mono = mono && stage::laneToMetres(ax, i / 100.0) > stage::laneToMetres(ax, (i - 1) / 100.0);
        }
        check("a lane's travel maps to metres and back, and only ever goes one way", worst < 1e-9 && mono, worst);
        check("the middle of a lane is the listener, its bottom the floor", stage::laneToMetres(0, 0.5) == 0 && stage::laneToMetres(1, 0.5) == 0 && std::fabs(stage::laneToMetres(2, 0) + stage::kEar) < 1e-12, stage::laneToMetres(2, 0));
    }

    // ---- through the bus graph ----
    {
        namespace fs = std::filesystem;
        const fs::path d = fs::temp_directory_path() / ("alstage" + std::to_string((unsigned long long)std::chrono::steady_clock::now().time_since_epoch().count()));
        fs::create_directories(d); dir = d.generic_string();
        const int N = 96000;
        { Wav w; w.sr = 48000; w.ch = 2; w.data.resize((size_t)N * 2); Buf a = noise(2, 0.25f, 31); for (int i = 0; i < N; i++) { w.data[i * 2] = a[i]; w.data[i * 2 + 1] = a[i]; } wavWrite(dir + "/a.wav", w); }
        const std::string head = "{\"sr\":48000,\"quantum\":128,\"frames\":96000,\"nodes\":[";
        auto scene = [&](double pan, const std::string& place, bool ring, bool sp) {
            std::string s = head + "{\"id\":\"A\",\"in\":\"a.wav\",\"vol\":1,\"pan\":" + std::to_string(pan) + ",\"fx\":[" + (place.empty() ? "" : "{\"type\":\"stage\",\"id\":\"@stage\",\"p\":" + place + "}") + "]}";
            if (ring) s += ",{\"id\":\"@space\",\"kind\":\"return\",\"vol\":1,\"pan\":0,\"fx\":[{\"type\":\"stagetail\",\"id\":\"@tail\",\"p\":" + ringJson(STUDIO, WOOD) + "}]}";
            s += "],\"inputs\":{\"@master\":[{\"from\":\"A\"}" + std::string(ring ? ",{\"from\":\"@space\"}" : "") + "]";
            if (ring) s += std::string(",\"@space\":[{\"from\":\"A\"") + (sp ? ",\"sp\":true" : ",\"send\":0") + "}]";
            return s + "}}";
        };
        std::string err; Buf L, R, L2, R2, dryL, dryR;
        {
            BusGraph g; const bool ld = load(scene(0, "", false, false), g, err); if (!ld) printf("     %s\n", err.c_str());
            render(g, N, dryL, dryR);
            check("graph: the track alone loads and plays", ld && energy(dryL) > 0, db(energy(dryL)));
        }
        {
            BusGraph g; const bool ld = load(scene(0, placeJson(STUDIO, WOOD, 1.5, 2, 0), true, true), g, err); if (!ld) printf("     %s\n", err.c_str());
            check("graph: a placed track and the room's hidden return load", ld && g.nodes.size() == 2 && g.nodes[0].staged && g.nodes[1].in.size() == 1 && g.nodes[1].in[0].stage, (double)g.nodes.size());
            render(g, N, L, R);
            const double dd = db((energy(L, 48000) + energy(R, 48000)) / (energy(dryL, 48000) + energy(dryR, 48000)));
            check("graph: with the room the song is as loud as without (within 1.5 dB)", finite(L) && std::fabs(dd) < 1.5, dd);
            double ringE = 0; { std::vector<float> a(g.quantum), b(g.quantum); g.renderQuantum(N, a.data(), b.data()); for (int i = 0; i < g.quantum; i++) ringE += (double)g.nodes[1].oL[i] * g.nodes[1].oL[i]; }
            check("graph: the hidden return carries the ring", ringE > 0, db(ringE));
            check("graph: the sound stands right of the middle", energy(R) > 1.3 * energy(L), db(energy(R) / energy(L)));
            // its pan does not turn it; it keeps the loudness the pan gives a sound with Space off (BusGraph::stagePanGain)
            BusGraph p; load(scene(0.8, placeJson(STUDIO, WOOD, 1.5, 2, 0), true, true), p, err); render(p, N, L2, R2);
            const double G = std::sqrt(1 + std::sin(0.8 * 1.5707963267948966)); double off = 0, pk = 0;
            for (size_t i = 0; i < L.size(); i++) { off = std::max({off, std::fabs(L2[i] - G * L[i]), std::fabs(R2[i] - G * R[i])}); pk = std::max(pk, (double)std::fabs(L2[i])); }
            check("graph: a placed track's pan does not turn it, it only lifts it as a pan does", pk > 0 && off < 1e-4 * pk, off / std::max(pk, 1e-30));   // the ring's rounding adds up to about 2e-5
        }
        {
            // Space on and off: a track panned 0.6 to the right, and the same track placed where that pan points
            // (1.5 m right, 2 m in front: 0.6 of its distance to the right), are as loud, and lean as far to the right
            BusGraph a, b; load(scene(0.6, "", false, false), a, err); render(a, N, L, R);
            load(scene(0.6, placeJson(STUDIO, WOOD, 1.5, 2, 0), true, true), b, err); render(b, N, L2, R2);
            const double dd = db((energy(L2, 48000) + energy(R2, 48000)) / (energy(L, 48000) + energy(R, 48000)));
            check("graph: a panned track is as loud with Space on as off (within 0.5 dB)", std::fabs(dd) < 0.5, dd);
            const double lean = db(energy(R2, 48000) / energy(L2, 48000)) - db(energy(R, 48000) / energy(L, 48000));
            check("graph: and it leans as far to the right, less what the room spreads (0 to 4 dB)", lean < 0.2 && lean > -4, lean);
        }
        {
            BusGraph g; load(scene(0, placeJson(STUDIO, WOOD, 1.5, 2, 0), true, true), g, err);
            render(g, N, L, R, [&](size_t pos) { if (pos == 48000) g.nodes[0].chain->slot(0).dev->set(jv("{\"x\":-3}")); });
            check("graph: a live move to the left is heard", energy(L, 72000) > 1.3 * energy(R, 72000) && energy(R, 0, 48000) > 1.3 * energy(L, 0, 48000), db(energy(L, 72000) / energy(R, 72000)));
        }
        {
            BusGraph g; const bool ld = load(scene(0, "", true, true), g, err); render(g, N, L, R);
            double ringE = 0; for (int i = 0; i < g.quantum; i++) ringE += (double)g.nodes[1].oL[i] * g.nodes[1].oL[i];
            check("graph: a track without a place sends nothing to the ring", ld && ringE == 0 && L == dryL, db(ringE));
        }
        std::error_code ec; fs::remove_all(d, ec);
    }
    testSoundChecks();
    printf("\n%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}
