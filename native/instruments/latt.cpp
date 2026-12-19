// Lattice ('latt'), task LTC (19 Dec 2026): the mass-spring grid instrument (snares, skins, plates, rattles). The sound is
// native/engine/core/latt_core.h (shared with the effect, dev_latt.h); this file maps the instrument's knobs, notes and the
// pitch wheel onto it. The web engine plays the same samples (index.html's latCore, tools/edits/lat/lat_core.js).
// Check: tools/native-lab/lat_check.py (in ci_local). Display report on "di" (64 numbers, see latt_core.h).
#include "instrument.h"
#include "../engine/core/latt_core.h"

namespace al {
namespace inst {
namespace {

class Lattice : public Instrument {
public:
    Lattice() {
        for (const ParamInfo& pi : params()) vals_[pi.key] = pi.def;   // every key exists: a live set() never allocates
        core_.pmFn = &Lattice::pmThunk; core_.pmCtx = this;
    }
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = [] {
            std::vector<ParamInfo> v;
            static const char* const lab[latt::kNPar] = {"Tension", "Stiffness", "Decay", "High damping", "Rattle", "Gap", "Strike x", "Strike y", "Pick-up x",
                "Pick-up y", "Hardness", "Pressure", "Bow speed", "Noise", "Width", "Voices", "Tune", "Fine", "Key note", "Mix", "Volume"};
            static const char* const unit[latt::kNPar] = {"%", "%", "s", "%", "%", "%", "%", "%", "%", "%", "%", "%", "%", "dB", "%", "", "st", "ct", "", "%", "dB"};
            for (int k = 0; k < latt::kNPar; k++) v.push_back({latt::PAR[k].key, lab[k], unit[k], latt::PAR[k].lo, latt::PAR[k].hi, latt::PAR[k].def});
            return v;
        }();
        return P;
    }
    void prepare(double sampleRate) override { Instrument::prepare(sampleRate); }
    void setText(const std::string& key, const std::string& v) override { core_.setText(key, v); }
    void setExtra(const std::string& key, double v) override { core_.setSelIdx(key, v); }
    void changed(const std::string& key) override { core_.setNum(key, get(key)); }
    void settle() override { core_.touch(); }
    bool wantsInput() const override { return core_.wantsInput(); }
    void input(const float* x, int n) override { core_.input(x, n); }
    int drRead(float* o, uint32_t& seq) const override {
        if (core_.drSeq == 0) return 0;
        seq = core_.drSeq; for (int k = 0; k < latt::kDrN; k++) o[k] = core_.drV[k]; return latt::kDrN;
    }

protected:
    void reset() override {
        // the knobs as set (prepare() may come after setJson): hand them to the core again, then start clean
        for (const ParamInfo& pi : params()) core_.setNum(pi.key, get(pi.key));
        core_.prepare(sr_); pitchModReset();
    }
    void onNoteOn(int pitch, double vel) override { core_.noteOn(pitch, vel); }
    void onNoteOff(int pitch) override { core_.noteOff(pitch); }
    void onAllOff() override { core_.allOff(); }
    void renderSpan(float* L, float* R, int n) override { core_.render(L, R, n); }

private:
    latt::Core core_;
    static double pmThunk(void* c) { Lattice* s = static_cast<Lattice*>(c); return s->pitchMod(s->sr_ / latt::kBlk); }
};

}  // namespace
REGISTER_AL_INSTRUMENT("latt", Lattice);

}  // namespace inst
}  // namespace al
