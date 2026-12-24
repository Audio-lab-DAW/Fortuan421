// Filament ('fila') and Resonant Matter ('rmat') as effects in a track's chain: the track's sound (mono: the mean of L and R) rings
// the string, tube or body of native/instruments/fila.cpp and rmat.cpp in Mode Effect at Note, Mix against the dry sound.
// Two marks the app writes into a device's settings say what it may do (native/app/devices/catalog.cpp, DeviceState::fresh):
//   "kv": 1  Pitch from works: with "MIDI track" the newest note of that track retunes the body (scene_load.h noteNames, as Lattice
//            and Comb); "Song key" is written into knote by the scene (native/model/scene.h bodyKey)
//   "sd": 1  the dry sound stays stereo and the body rings out to its end when the input falls silent
// A Filament without them is one from an older song and plays the same samples as the old web engine's 'al-fila-fx' (check:
// tools/native-lab/fila_fx_check.py): the dry sound in mono, at rest after 3 s of silent input (the shell's rule). Both marks:
// tools/native-lab/body_fx_check.py. Display report: the instrument's 64 numbers.
// Real-time rules: the instrument is made with the device (loading thread); settings are read only when a message arrived (pv);
// no allocation, lock or system call in process().
#pragma once
#include <algorithm>
#include <memory>
#include "device.h"
#include "dry_mix.h"
#include "../../instruments/instrument.h"

namespace al {
namespace filadev {

struct Body : Processor {
    std::unique_ptr<inst::Instrument> I;   // null only in a tool linked without the instruments: the sound then passes
    DryMix dry;
    double sr, note = 0, tune = 0, fine = 0, next = -1, mix = 1, hiss = -90, still = 0;
    int lastPv = -1, usedKN = -2;
    bool own = false, follows = false, hushed = false;
    float m[4096];
    Body(RenderContext& c, const char* type) : I(inst::makeInstrument(type)), sr(c.sampleRate) { if (I) I->prepare(c.sampleRate); }
    void apply(bool retune) {
        own = p.num("sd") == 1; follows = p.num("kv") == 1 && p.is("ksrc", "MIDI track");
        I->setJson(p.v); I->setText("mode", "Effect");
        if (own) {
            I->setText("exc", "Audio");   // the track's sound is what excites it: a bow would drone on by itself
            mix = I->get("mix") / 100; I->set("mix", 100);
            hiss = I->get("noise"); hushed = false;
        }
        if (follows && keyNote >= 0) I->set("knote", keyNote);
        const double n = I->get("knote"), t = I->get("tune"), f = I->get("fine");
        if (retune && (n != note || t != tune || f != fine)) I->noteOn(0, (int)std::lround(n), 1);   // the ringing string takes the new pitch
        note = n; tune = t; fine = f; usedKN = keyNote;
    }
    void ready() override { if (I) apply(false); lastPv = pv; }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (!I) { for (int i = 0; i < n; i++) { const float l = L[i], r = R ? R[i] : l; oL[i] = l; oR[i] = r; } return; }
        if (lastPv != pv) { apply(lastPv >= 0); lastPv = pv; }
        if (follows && keyNote != usedKN) {
            usedKN = keyNote;
            if (keyNote >= 0 && keyNote != note) { note = keyNote; I->set("knote", note); I->noteOn(0, keyNote, 1); }
        }
        const double at = winStart + winOff;
        if (next >= 0 && at != next) I->wake();   // the shell left it out while the input was silent
        next = at + n;
        for (int i0 = 0; i0 < n; i0 += 4096) {
            const int k = std::min(4096, n - i0);
            for (int i = 0; i < k; i++) m[i] = (float)(((double)L[i0 + i] + (R ? R[i0 + i] : L[i0 + i])) * 0.5);
            if (own) { hush(k); dry.take(L + i0, R ? R + i0 : nullptr, k); }
            I->input(m, k); I->process(oL + i0, oR + i0, k);
            if (own) dry.give(oL + i0, oR + i0, k, mix);
        }
    }
    // Noise blows on the body by itself: it stops half a second after the sound does, and the body then rings out
    void hush(int k) {
        if (hiss <= -89) return;
        bool silent = true;
        for (int i = 0; i < k && silent; i++) silent = m[i] == 0;
        still = silent ? still + k : 0;
        const bool h = still > 0.5 * sr;
        if (h != hushed) { hushed = h; I->set("noise", h ? -90 : hiss); }
    }
    void flushTiny() override {}
    int drRead(float* o, uint32_t& seq) const override { return I ? I->drRead(o, seq) : 0; }
    bool runsOnSilence() const override { return own; }
    double tailSleepSec() const override { return own ? 3 : 0; }   // seconds under -140 dB after which it rests
};
struct Filament : Body { explicit Filament(RenderContext& c) : Body(c, "fila") {} };
struct Matter : Body { explicit Matter(RenderContext& c) : Body(c, "rmat") {} };

}  // namespace filadev
}  // namespace al
