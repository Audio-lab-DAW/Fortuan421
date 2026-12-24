// Lattice ('latt') as an effect in a track's chain, task LTC (19 Dec 2026): the track's sound (mono: the mean of L and R)
// rings the mass-spring grid of latt_core.h at Key note (Mode Effect, Exciter Audio), Mix against the dry sound. The web
// engine's worklet 'al-latt-fx' plays the same samples (index.html, block 'task LTC'). Display report: the core's 64 numbers.
// "sd": 1 in the settings (every Lattice since 1.853): the dry sound stays stereo; one from an older song folds it to mono.
// Real-time rules: settings read only when a message arrived (pv); no allocation, lock or system call in process().
#pragma once
#include <cmath>
#include "device.h"
#include "dry_mix.h"
#include "latt_core.h"

namespace al {
namespace lattdev {

struct Lattice : Processor {
    latt::Core core; DryMix dry; double sr, mix = 1; int lastPv = -1; bool own = false; float m[4096];
    explicit Lattice(RenderContext& c) : sr(c.sampleRate) { core.prepare(sr); }
    void apply() {
        for (int k = 0; k < latt::kNPar; k++) { const double x = p.num(latt::PAR[k].key); if (std::isfinite(x)) core.setNum(latt::PAR[k].key, x); }
        static const char* const S[] = {"grid", "gshape", "edge", "rtype", "exc", "knote", "hifi"};
        for (const char* k : S) { const JValue& x = p.at(k); if (x.t == JValue::String) core.setText(k, x.s); }
        core.forceEffect(); usedKN = -2;
        own = p.num("sd") == 1;
        if (own) { mix = std::max(0.0, std::min(100.0, p.nnNum("mix", 100))) / 100; core.setNum("mix", 100); }
    }
    // Pitch from "MIDI track" (task KIN's notes, scene_load.h): the newest note of that track retunes the surface; "Song key": the page
    // writes the key's note into knote itself (in the app: the scene, native/model/scene.h bodyKey)
    int usedKN = -2;
    void followNotes() {
        if (keyNote == usedKN) return; usedKN = keyNote;
        if (keyNote >= 0 && p.is("ksrc", "MIDI track")) core.setNum("knote", keyNote);
    }
    void ready() override { apply(); lastPv = pv; }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (lastPv != pv) { apply(); lastPv = pv; }
        followNotes();
        for (int i0 = 0; i0 < n; i0 += 4096) {
            const int k = std::min(4096, n - i0);
            for (int i = 0; i < k; i++) m[i] = (float)((L[i0 + i] + (R ? R[i0 + i] : L[i0 + i])) * 0.5f);
            if (own) dry.take(L + i0, R ? R + i0 : nullptr, k);
            core.input(m, k); core.render(oL + i0, oR + i0, k);
            if (own) dry.give(oL + i0, oR + i0, k, mix);
        }
    }
    void flushTiny() override {}
    int drRead(float* o, uint32_t& seq) const override {
        if (core.drSeq == 0) return 0;
        seq = core.drSeq; for (int k = 0; k < latt::kDrN; k++) o[k] = core.drV[k]; return latt::kDrN;
    }
    bool runsOnSilence() const override { return true; }
    double tailSleepSec() const override { return std::max(3.0, 1.5 * core.loss() + 1); }
};

}  // namespace lattdev
}  // namespace al
