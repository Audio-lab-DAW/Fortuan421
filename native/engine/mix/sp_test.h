// The Stage's test sound in the engine (dsp/al_stage_test.h; docs/stage-space.md, "Test sounds"): one of six sounds of the
// room's own stands in the room where the listener puts it, or goes round the listener, so a room can be heard without the
// song. It has a room of its own (a placed sound and a ring, the same code a placed track plays through), so it sounds
// whether the song's Space is on or off and whether the song plays or not, and it is added to what the device plays past
// every meter, as the previews are: exports, bounces and meters never hear it.
//   {"cmd":"roomtest","on":true,"sound":"clap","x":0,"y":3,"z":0,"round":false,"turn":8,"db":-6,
//    "room":"hall","wall":"wood","size":1,"tail":100,"amt":0,"out":"speakers","again":false}
//   {"cmd":"roomtest","on":false}          the sound fades out (6 ms); what rings in the room rings out
//   {"cmd":"roomtest","peek":true}         changes nothing: "live" (it sounds, the room's ring included) and where it is now
// A line with "on":true and other values moves the sound or changes the room while it plays (nothing changes in a step);
// another "sound", or "again":true, starts the loop from its beginning. The app that links the engine calls
// thal::roomTest / roomTestWhere.
// Hand-over without a lock: the values are single numbers the device's thread reads; the player and its loops are made on
// the caller's thread (they allocate) and handed over as one pointer. A player for another sample rate replaces the old
// one, which is freed once the device's thread has let go of it.
#pragma once
#include <atomic>
#include <chrono>
#include <string>
#include <thread>
#include <vector>
#include "../../dsp/al_stage_head.h"
#include "../../dsp/al_stage_test.h"
#include "../core/device.h"

namespace al { namespace sptest {

struct Want {
    bool on = false, again = false;
    int sound = 0;
    stage::TestSet set;
};

struct Player {
    static constexpr int kSounds = 6;
    struct Dsp { stage::RoomTest t; std::vector<float> loop[kSounds]; bool have[kSounds] = {}; double sr = 0; };

    std::atomic<Dsp*> use{nullptr};
    std::atomic<bool> busy{false};          // the device's thread is inside mix()
    std::atomic<uint32_t> gen{0}, startGen{0};
    std::atomic<bool> on{false}, hp{false}, round{false};
    std::atomic<int> sound{0}, room{1}, wall{0};
    std::atomic<float> x{0}, y{2}, z{0}, size{1}, tail{1}, amt{0}, turn{8}, db{-6};
    // for the caller: it sounds (the room's ring included), and where it is now
    std::atomic<bool> live{false};
    std::atomic<float> nowX{0}, nowY{2}, nowZ{0};
    std::atomic<uint64_t> starts{0};
    // the device's thread only
    uint32_t seenGen = 0, seenStart = 0;

    ~Player() { delete use.load(); }

    // the caller's thread (one at a time). rate: the device's rate. "" or what is wrong.
    std::string apply(const Want& w, double rate) {
        if (!w.on) { on.store(false); gen++; return ""; }
        if (!(rate >= 8000 && rate <= 768000)) return "no output is open";
        const int k = std::max(0, std::min(kSounds - 1, w.sound));
        Dsp* d = use.load(); Dsp* old = nullptr; bool fresh = false;
        if (!d || d->sr != rate) {
            old = d; d = new Dsp(); d->sr = rate; fresh = true;
            stage::headPrepare(rate);       // the measured ears for this rate (allocates: here, never on the device's thread)
            d->t.prepare(rate, stage::headEars);
        }
        if (!d->have[k]) { d->loop[k] = stage::testSoundLoop(k, rate); d->have[k] = true; }
        const stage::TestSet& s = w.set;
        const bool begin = fresh || w.again || !on.load() || sound.load() != k;
        x.store((float)s.x); y.store((float)s.y); z.store((float)s.z); round.store(s.round); turn.store((float)s.turnSec); db.store((float)s.gainDb);
        room.store(s.room.room); wall.store(s.room.wall); size.store((float)s.room.size); tail.store((float)s.room.tail); amt.store((float)s.room.amtDb); hp.store(s.room.headphones);
        sound.store(k);
        if (!live.load()) { nowX.store((float)s.x); nowY.store((float)s.y); nowZ.store((float)s.z); }   // until the device's thread says where it is
        if (fresh) {
            use.store(d);
            // the device's thread may still be inside mix() with the old player: wait for it to come out (a few ms at most)
            for (int i = 0; i < 200 && busy.load(); i++) std::this_thread::sleep_for(std::chrono::milliseconds(1));
            if (!busy.load()) delete old;   // else it is left alone (a few megabytes, once): never freed under a running callback
        }
        if (begin) { startGen++; starts++; }
        on.store(true); gen++;
        return "";
    }

    // the device's thread, once per callback: adds the test sound to what the device plays
    void mix(float* L, float* R, int n, double rate) {
        if (!on.load(std::memory_order_relaxed) && !live.load(std::memory_order_relaxed)) return;
        busy.store(true);
        Dsp* d = use.load();
        // the device was opened again at another rate: the sound stops (the caller sees it in roomTestWhere and asks again)
        if (!d || d->sr != rate) { on.store(false); live.store(false, std::memory_order_relaxed); busy.store(false); return; }
        NodeFloatState fz;
        const bool want = on.load(std::memory_order_relaxed);
        const uint32_t g = gen.load();       // not relaxed: what the caller wrote before it (the numbers, a loop) is read after it
        if (g != seenGen || !d->t.made) {
            seenGen = g;
            stage::TestSet s;
            s.x = x.load(std::memory_order_relaxed); s.y = y.load(std::memory_order_relaxed); s.z = z.load(std::memory_order_relaxed);
            s.round = round.load(std::memory_order_relaxed); s.turnSec = turn.load(std::memory_order_relaxed); s.gainDb = db.load(std::memory_order_relaxed);
            s.room.room = room.load(std::memory_order_relaxed); s.room.wall = wall.load(std::memory_order_relaxed);
            s.room.size = size.load(std::memory_order_relaxed); s.room.tail = tail.load(std::memory_order_relaxed);
            s.room.amtDb = amt.load(std::memory_order_relaxed); s.room.headphones = hp.load(std::memory_order_relaxed);
            d->t.set(s);
            if (!want) d->t.stop();
        }
        const uint32_t sg = startGen.load();
        if (want && sg != seenStart) { seenStart = sg; d->t.start(&d->loop[std::max(0, std::min(kSounds - 1, sound.load()))]); }
        if (d->t.sounding()) {
            d->t.mix(L, R, n);
            for (int i = 0; i < n; i++) { L[i] = std::max(-1.f, std::min(1.f, L[i])); R[i] = std::max(-1.f, std::min(1.f, R[i])); }   // held at full scale, as the previews are
            nowX.store((float)d->t.now.x, std::memory_order_relaxed); nowY.store((float)d->t.now.y, std::memory_order_relaxed); nowZ.store((float)d->t.now.z, std::memory_order_relaxed);
        }
        live.store(d->t.sounding(), std::memory_order_relaxed);
        busy.store(false);
    }
};

}}  // namespace al::sptest
