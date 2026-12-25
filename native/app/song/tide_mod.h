// Fortuan Native: the Tide modulator in a song, {type: "tide", p: {...}, routes: [{pid, d, c, s, at}]}: water with up to eight floats,
// each moves a knob. The water is the engine's (engine/core/tide_mod.h, water.h); here are its settings.
//   p: syn, sync (beats a wave), hz, dir r|l, rt, by n|s (notes or a sound throw the stones), src (that sound's track), key (In key),
//      and its dials (song/mod_dials.cpp): wa waves, ri ripples, de deep, re bounce back, lv level, q steps, ph start, st stones,
//      wh where they fall, sp ring speed, ca calm after, amt
//   a route: d how far, c a shift, s its place between the banks, at h|r|o which value
#pragma once
#include <string>
#include <utility>
#include <vector>

#include "../engine/core/tide_mod.h"
#include "value.h"

namespace fn::song {
struct Knob;

struct TmValue { const char *id, *name, *tip; };
extern const TmValue kTmValues[al::tidemod::VALUES];                  // in the engine's order
const std::vector<std::pair<std::string, std::string>>& tmPresets();  // id, name

inline bool isTm(const fm::Value& mod) { return mod.get("type").str() == "tide"; }
fm::Value tmDefaults(const std::string& preset);                      // a whole p
fm::Value tmWith(const fm::Value& p, const std::string& preset);      // a ready-made water; the sound it hears and In key stay
al::tidemod::Sea tmSea(const fm::Value& p);
struct TmOut { int at = 0; double d = .35, c = 0, s = .5; };
TmOut tmOut(const fm::Value& mod, size_t route);
double tmCycles(const fm::Value& p, double beat, double sec);         // where the water is, as far as the settings alone tell
// what an output gives its knob then, without stones, before In key: -1..1 of the knob's range
double tmValue(const fm::Value& mod, const TmOut& o, double beat, double sec);
fm::Value tmFix(const fm::Value& mod);                                // every output has a value and a place of its own

// In key: the song's scale from its first note (0: the song has none), and how many semitones a knob's range is (0: not a pitch)
void tmSetScale(const fm::Value& prKey);
int tmScale();
double tmSpan(const Knob& k);

}  // namespace fn::song
