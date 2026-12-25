// Fortuan Native: the Morph pad of a device in a song, a modulator {type: "morph", dev, p: {...}, routes: [{pid, d: 1}]}: up to five
// settings of one device as dots on a pad, one finger between them. How much each dot counts: engine/core/morph.h.
//   p: px, py (the finger, knobs like any other), amt, dots: [{x, y, name, v: {dial: 0..1 of its travel}, s: {choice: value}}], and
//      o: {v, s}: the device's own settings that the dots count from, those it had when the first dot was made
//   routes: one for every dial that is not the same in all dots, made by mpStore and mpWithout, never by hand
// A dial then stands at its own setting + (what the dots give - o). So a dial turned by hand moves the whole pad's sound with it, and
// a lane or another modulator still works on it. A choice (a filter's type) is the one of the closest dot, unless it was changed by hand.
#pragma once
#include <string>
#include <vector>

#include "../engine/core/morph.h"
#include "value.h"

namespace fn::song {

constexpr size_t kMpDots = al::morph::MOST;
inline bool isMp(const fm::Value& mod) { return mod.get("type").str() == "morph"; }
fm::Value mpDefaults();
al::morph::Pad mpPad(const fm::Value& p);
void mpWeights(const fm::Value& p, double x, double y, double* w);        // w[kMpDots]
double mpValue(const fm::Value& mod, const std::string& pid, double x, double y);  // what is added to that knob, Amount in it
void mpReach(const fm::Value& mod, const std::string& pid, double& lo, double& hi);
std::string mpKey(const fm::Value& mod, const std::string& pid);          // the knob's key in the dots
// the choices of its device that differ between the dots, as entries of the engine's list; pad: the modulator's own entry without its dots' values
struct MpChoice { std::string key; std::vector<fm::Value> vals; };
std::vector<MpChoice> mpChoices(const fm::Value& track, const fm::Value& mod);
bool mpLive(const std::string& type, const std::string& key);             // a choice that an effect takes while it plays

// What the device sounds like now becomes a dot: a new one at (x, y), or number `dot` again. The device's own dials go back to what the
// dots count from and the finger goes to the dot, so nothing changes in the sound.
// fx, fy: where the finger is heard now. Returns the song's track with the change; null: no room, no device
fm::Value mpStore(const fm::Value& tracks, int ti, const std::string& mod, int dot, double x, double y, double fx, double fy);
// ready-made pads: five dots in the corners and the middle, from the device's presets or from its sound now
struct MpFillKind { std::string id, name, tip; };
const std::vector<MpFillKind>& mpFills();
fm::Value mpFill(const fm::Value& tracks, int ti, const std::string& mod, const std::string& kind);  // the track; null: nothing to fill it with
fm::Value mpWithout(const fm::Value& track, const std::string& mod, size_t dot);
fm::Value mpDotSet(const fm::Value& p, size_t dot, const char* key, fm::Value v);  // its place or its name

}  // namespace fn::song
