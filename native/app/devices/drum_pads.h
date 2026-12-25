// Fortuan Native: the Drum kit's 16 pads (the old app's kitDev): what the song keeps per pad, the picture with the pads to click,
// and the pad whose sound the dials show. The song: inst.pads[16] {type, name, tune, dec, tone, lvl, pan, mute, kp (the kick's
// preset), k (a Kick designer's settings), buf / s / e (a slice of a recording), chk (choke: none = only hats stop the open hat,
// "off", "1".."4" = a group whose pads stop each other), lock (true: swapping all pads for similar sounds leaves it
// alone)}, inst.psel = the pad selected last.
// In DeviceState the selected pad's settings are the values "pad:tune"... and the texts "pad:type", "pad:kp".
#pragma once
#include <string>

#include "devices/catalog.h"
#include "devices/pictures.h"
#include "include/core/SkCanvas.h"
#include "value.h"

namespace fn::dev::pads {

struct Type { const char *id, *name; SkColor color; };
const Type& typeOf(const std::string& id);
std::string noteName(int pad);                 // "C1" for the first
inline bool own(const std::string& key) { return key.rfind("pad:", 0) == 0; }

fm::Value list(const DeviceState& s);          // the 16 pads, the default kit when the song has none
int selected(const DeviceState& s);
fm::Value at(const DeviceState& s, int pad);
std::string name(const DeviceState& s, int pad);
bool muted(const DeviceState& s, int pad);

void load(DeviceState& s);                     // the selected pad -> "pad:..." values
void store(DeviceState& s);                    // and back into the list
void select(DeviceState& s, int pad);
void setMuted(DeviceState& s, int pad, bool on);
void rename(DeviceState& s, const std::string& n);
void typed(DeviceState& s);                    // "pad:type" was changed: its name, a kick's preset, a Kick designer's settings
void reset(DeviceState& s);                    // the default sounds on all pads
void stackKick(DeviceState& s);                // a Kick designer on the first pad

int kickPad(const DeviceState& s);             // the pad whose Kick designer shows beside the kit, -1 = none
DeviceState kickOf(const DeviceState& kit);    // that pad's settings as a Kick designer device (id "kd")
fm::Value withKick(const fm::Value& inst, const DeviceState& kick);  // the instrument with them written back

// the picture
constexpr float kWidth = 312;
void paint(SkCanvas* c, SkSize z, const PicArgs& a, int hover);
void light(SkCanvas* c, SkSize z, const PicArgs& a);  // over it: the pads that were just hit (a.heard)
int hit(SkSize z, SkPoint p, bool& mute);      // the pad under the pointer, -1 = none; mute: on its M
int hitPart(SkSize z, SkPoint p, int& part);   // the same; part: 0 the pad, 1 its M, 2 its similar-sound swap box, 3 the left arrow of it
void drawSimilar(SkCanvas* c, SkRect r, SkColor ink, float width);  // the mark of a similar-sound swap: two waves
void drawChevron(SkCanvas* c, SkPoint at, int dir, SkColor ink, float width);  // a small arrow beside it, dir -1 = to the left

}  // namespace fn::dev::pads
