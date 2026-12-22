// Fortuan Native: the Mouth Kit's seven pads (the old app's vxkDev). The song keeps them in inst.vp[7] {type, name, tune, dec, tone,
// lvl, pan, mute, kp}, inst.vsel = the pad selected last. The dials Tune, Decay and Level show and change the selected pad.
#pragma once
#include <string>

#include "devices/catalog.h"
#include "devices/pictures.h"
#include "include/core/SkCanvas.h"

namespace fn::dev::mouth {
constexpr int kPads = 7;
const char* name(int pad);                          // "closed hat"
extern const int kNotes[kPads];                     // the note that plays each pad
inline bool padKey(const DeviceState& s, const std::string& k) { return s.inst && s.type == "vxkit" && (k == "tune" || k == "dec" || k == "lvl"); }

int selected(const DeviceState& s);
void load(DeviceState& s);                          // the selected pad -> the dials
void store(DeviceState& s);                         // and back into the list
void select(DeviceState& s, int pad);
std::string liveKey(const DeviceState& s, const std::string& k);  // the engine's name for a pad's dial: "v3.tune"

int hit(SkSize z, SkPoint p);                       // the pad under the pointer, -1 = none
void paint(SkCanvas* c, SkSize z, const PicArgs& a);
void light(SkCanvas* c, SkSize z, const PicArgs& a);  // over it: the pads that were just hit (a.heard)
}  // namespace fn::dev::mouth
