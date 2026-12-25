// Fortuan Native: the Weather modulator in a song, {type: "weather", p: {...}, routes: [{pid, d, c, s, at}]}: one small sky that moves
// several knobs together. The sky is the engine's (engine/core/weather.h); here are its settings.
//   p: sky (its number), syn, sync (beats for one low), hz, rt, lo (drops not quite on their grid), dg (that grid, beats), and its dials
//   a route: d how far, c a shift, s how far ahead (in lows), at: which value
#pragma once
#include <string>
#include <utility>
#include <vector>

#include "../engine/core/weather.h"
#include "value.h"

namespace fn::song {

struct WtValue { const char *id, *name, *tip; };
extern const WtValue kWtValues[al::weather::VALUES];                   // in the engine's order
const std::vector<std::pair<std::string, std::string>>& wtPresets();  // id, name

inline bool isWt(const fm::Value& mod) { return mod.get("type").str() == "weather"; }
fm::Value wtDefaults(const std::string& preset);                       // a whole p
fm::Value wtWith(const fm::Value& p, const std::string& preset);
al::weather::Look wtLook(const fm::Value& p);
int wtSky(const fm::Value& p);
struct WtOut { int at = 0; double d = .35, c = 0, s = 0; };
WtOut wtOut(const fm::Value& mod, size_t route);
double wtWay(const fm::Value& p, double beat, double sec);             // how many lows have passed, as far as the settings alone tell
double wtValue(const fm::Value& mod, const WtOut& o, double beat, double sec);
// its single drops between two beats, as notes in the song's key: a new clip on that track. The dials as they stand, without their
// lanes. Returns the clip, "" when nothing falls; *why says so
class Song;
std::string wtNotes(Song& s, int track, const fm::Value& mod, double from, double to, std::string* why);
fm::Value wtFix(const fm::Value& mod);                                 // every output says what it follows

}  // namespace fn::song
