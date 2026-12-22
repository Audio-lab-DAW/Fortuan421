// Filament ('fila') as an effect in a track's chain: the track's sound (mono: the mean of L and R) excites the string or tube of
// native/instruments/fila.cpp in Mode Effect at Key note, Mix against the dry sound. The same samples as the old web engine's
// 'al-fila-fx' (check: tools/native-lab/fila_fx_check.py), and like there it rests after 3 s of silent input (the shell's rule), so
// an idle one costs nothing. Display report: the instrument's 64 numbers.
// Real-time rules: the instrument is made with the device (loading thread); settings are read only when a message arrived (pv);
// no allocation, lock or system call in process().
#pragma once
#include <algorithm>
#include <memory>
#include "device.h"
#include "../../instruments/instrument.h"

namespace al {
namespace filadev {

struct Filament : Processor {
    std::unique_ptr<inst::Instrument> I;   // null only in a tool linked without the instruments: the sound then passes
    int lastPv = -1; double note = 0, tune = 0, fine = 0, next = -1; float m[4096];
    explicit Filament(RenderContext& c) : I(inst::makeInstrument("fila")) { if (I) I->prepare(c.sampleRate); }
    void apply(bool retune) {
        I->setJson(p.v); I->setText("mode", "Effect");
        const double n = I->get("knote"), t = I->get("tune"), f = I->get("fine");
        if (retune && (n != note || t != tune || f != fine)) I->noteOn(0, (int)std::lround(n), 1);   // the ringing string takes the new pitch
        note = n; tune = t; fine = f;
    }
    void ready() override { if (I) apply(false); lastPv = pv; }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (!I) { for (int i = 0; i < n; i++) { const float l = L[i], r = R ? R[i] : l; oL[i] = l; oR[i] = r; } return; }
        if (lastPv != pv) { apply(lastPv >= 0); lastPv = pv; }
        const double at = winStart + winOff;
        if (next >= 0 && at != next) I->wake();   // the shell left it out while the input was silent
        next = at + n;
        for (int i0 = 0; i0 < n; i0 += 4096) {
            const int k = std::min(4096, n - i0);
            for (int i = 0; i < k; i++) m[i] = (float)(((double)L[i0 + i] + (R ? R[i0 + i] : L[i0 + i])) * 0.5);
            I->input(m, k); I->process(oL + i0, oR + i0, k);
        }
    }
    void flushTiny() override {}
    int drRead(float* o, uint32_t& seq) const override { return I ? I->drRead(o, seq) : 0; }
};

}  // namespace filadev
}  // namespace al
