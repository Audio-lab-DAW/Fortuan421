// The Stage's room in the native engine ("Space" on the Mixer's Stage, 23 Dec 2026; docs/stage-space.md).
//
// Two devices, both put into the scene by the song model alone (native/model/scene.h), never by hand and in no browser:
//
//   'stage'      one sound in the room, the last device of a placed track (after its own devices and its trim/width):
//                the direct sound from where the sound stands, and the room's first echoes for that spot (al_stage.h:
//                Placer). It keeps the sound as loud as it was. Settings, all numbers so each of them changes live:
//                x, y, z (metres from the listener's ears: right, front, up), w (0..1, how much of its own width it keeps),
//                amt (dB, this sound's share of the room), and the room: room, wall (their places in al_stage_room.h's
//                lists), size, tail (%), ramt (dB, the room's amount), out (0 speakers, 1 headphones).
//                It also says how much of its output the room's ring gets (stageSend): the bus graph reads that as the
//                level of the track's send to the ring (a scene input with "sp": true, mix/bus_graph.h).
//   'stagetail'  the room's ring for the whole song, on the hidden return '@space' (al_stage.h: Tail). In: what the
//                placed sounds send. Out: the ring alone. Settings: room, wall, size, tail, ramt, out.
//
// Neither is late (no look-ahead). A placed track that is silent rests like any other device; the ring rests once it has
// rung out. Nothing changes in a step: a place glides, walls, tail length and amounts fade over (about 20 ms); another
// room, size or speakers/headphones fades a sound out and in again (about 12 ms each way) and lets the ring run out (30 ms)
// and fill again.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include "../../dsp/al_stage.h"
#include "../../dsp/al_stage_head.h"
#include "device.h"

namespace al {
namespace stagedev {

inline int placeIn(double v, int n, int def) { return std::isfinite(v) ? std::max(0, std::min(n - 1, (int)std::lround(v))) : def; }
inline double within(double v, double lo, double hi, double def) { return std::isfinite(v) ? std::max(lo, std::min(hi, v)) : def; }

// the room, as both devices read it
inline stage::TailSet roomOf(const Params& p) {
    stage::TailSet s; int rooms = 0, walls = 0; stage::rooms(rooms); stage::wallMaterials(walls);
    s.room = placeIn(p.nnNum("room", 1), rooms, 1);
    s.wall = placeIn(p.nnNum("wall", 0), walls, 0);
    s.size = within(p.nnNum("size", 1), 0.5, 2, 1);
    s.tail = within(p.nnNum("tail", 100), 50, 200, 100) / 100;
    s.amtDb = within(p.nnNum("ramt", 0), -24, 12, 0);
    s.headphones = p.nnNum("out", 0) >= 0.5;
    return s;
}

struct Place : Processor {
    static constexpr int kBlock = 64;
    const double sr;
    stage::Placer pl;
    stage::PlaceSet cur, want;
    bool dirty = true, made = false, pending = false;
    // another room: the output fades out (fadePos runs from fadeLen to 0, an S curve), the room is changed while one block
    // is silent (the echoes cross over to their new times in it), and the output fades in again
    int fadeLen = 576, fadePos = 576, fadeDir = 0, hold = 0;
    int quiet = 0, mem = 0;                     // frames of silence in (counted to just past mem), and how long the echoes remember
    std::atomic<float> send{0.f};

    explicit Place(RenderContext& c) : sr(c.sampleRate) {
        stage::headPrepare(sr);                 // the measured ears for this rate (made once, on the loading thread)
        pl.prepare(sr, stage::headEars);
        mem = (int)(0.3 * sr);
        fadeLen = fadePos = std::max(2, (int)std::lround(0.012 * sr / kBlock)) * kBlock;
    }
    stage::PlaceSet read() const {
        const stage::TailSet r = roomOf(p);
        stage::PlaceSet s;
        s.room = r.room; s.wall = r.wall; s.size = r.size; s.tail = r.tail; s.roomAmtDb = r.amtDb; s.headphones = r.headphones;
        s.x = within(p.nnNum("x", 0), -60, 60, 0); s.y = within(p.nnNum("y", 2), -60, 60, 2); s.z = within(p.nnNum("z", 0), -10, 40, 0);
        s.width = within(p.nnNum("w", 1), 0, 1, 1);
        s.amtDb = within(p.nnNum("amt", 0), -24, 12, 0);
        return s;
    }
    void apply() {
        const stage::PlaceSet s = read();
        dirty = false;
        if (!made) { pl.set(s); cur = s; made = true; send.store((float)pl.late, std::memory_order_relaxed); return; }
        if (pending) { want = s; return; }
        const bool shape = s.room != cur.room || s.size != cur.size || s.headphones != cur.headphones;
        if (shape && quiet <= mem) { want = s; pending = true; fadeDir = -1; return; }   // something rings: out, change, in
        pl.set(s); cur = s;
        if (quiet > mem) pl.jump();             // nothing rings: it stands there at once (no slide into the next note)
    }
    void ready() override { apply(); }
    void set(const JValue& np) override { Processor::set(np); dirty = true; }
    float stageSend() const override { return send.load(std::memory_order_relaxed); }
    void flushTiny() override {}                // the call runs with tiny numbers flushed (NodeFloatState)

    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        NodeFloatState fz;
        if (!R) R = L;
        for (int at = 0; at < n; at += kBlock) {
            const int m = std::min((int)kBlock, n - at);
            if (dirty) apply();
            float a[kBlock], b[kBlock], pk = 0;
            for (int i = 0; i < m; i++) { a[i] = L[at + i]; b[i] = R[at + i]; pk = std::max(pk, std::max(std::fabs(a[i]), std::fabs(b[i]))); }
            if (pk > 1e-9f) quiet = 0; else if (quiet <= mem) quiet += m;
            float* xl = oL + at; float* xr = oR + at;
            pl.process(a, b, xl, xr, m);
            if (hold > 0) {                     // the silent block in which the room was changed
                for (int i = 0; i < m; i++) xl[i] = xr[i] = 0;
                if (--hold == 0) fadeDir = pending ? -1 : 1;
            } else if (fadeDir != 0) {
                for (int i = 0; i < m; i++) {
                    fadePos = std::max(0, std::min(fadeLen, fadePos + fadeDir));
                    const float g = 0.5f - 0.5f * std::cos(3.14159265f * (float)fadePos / (float)fadeLen);
                    xl[i] *= g; xr[i] *= g;
                }
                if (fadeDir < 0 && fadePos <= 0) { pl.set(want); cur = want; pending = false; fadeDir = 0; hold = 1; }
                else if (fadeDir > 0 && fadePos >= fadeLen) fadeDir = 0;
            }
        }
        send.store((float)pl.late, std::memory_order_relaxed);
    }
};

struct Ring : Processor {
    const double sr;
    stage::Tail tail;
    bool dirty = true;
    explicit Ring(RenderContext& c) : sr(c.sampleRate) { tail.prepare(sr); }
    void apply() { dirty = false; tail.set(roomOf(p)); }
    void ready() override { apply(); }
    void set(const JValue& np) override { Processor::set(np); dirty = true; }
    bool runsOnSilence() const override { return true; }                 // the ring goes on after the sounds stop
    double tailSleepSec() const override { return std::max(3.0, (double)tail.ringLen / sr + 0.5); }
    void flushTiny() override {}
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        NodeFloatState fz;
        if (!R) R = L;
        if (dirty) apply();
        tail.process(L, R, oL, oR, n);
    }
};

}  // namespace stagedev
}  // namespace al
