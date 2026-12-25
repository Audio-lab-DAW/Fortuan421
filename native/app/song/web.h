// Fortuan Native: the Web modulator in a song, {type: "web", p: {...}, routes: [{pid, d, c, at, kn}]}: knots on elastic threads, each
// knot moves a knob, up to sixteen. The net is the engine's (engine/core/web.h); here are its settings.
//   p: net orb|rope|mesh|star|ring, num (knots), syn, sync (beats for one swing), hz, by g|n|s (who plucks: the beat, the track's
//      notes, a sound: src), pg (every so many beats, 0 never), pk (which knot, -1 each in turn), and its dials
//   the hand is three knobs of their own: gk (the knot it holds from 1, 0 none), gx, gy (how far it pulls), so a pull can be a lane
//   a route: kn its knot, d how far, c a shift, at d|x|y which value
#pragma once
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "../engine/core/web.h"
#include "value.h"

namespace fn::song {

struct WbName { const char *id, *name, *tip; };
extern const WbName kWbNets[al::web::KINDS];                           // in the engine's order
extern const WbName kWbValues[al::web::VALUES];
const std::vector<std::pair<std::string, std::string>>& wbPresets();  // id, name
constexpr size_t kWbOutputs = al::web::MOST;

inline bool isWb(const fm::Value& mod) { return mod.get("type").str() == "web"; }
fm::Value wbDefaults(const std::string& preset);
fm::Value wbWith(const fm::Value& p, const std::string& preset);
int wbKind(const fm::Value& p);
int wbKnots(const fm::Value& p);
std::shared_ptr<const al::web::Net> wbNet(const fm::Value& p);
al::web::Look wbLook(const fm::Value& p);                              // per: beats, or seconds when it runs free
struct WbOut { int kn = 0, at = 0; double d = .35, c = 0; };
WbOut wbOut(const fm::Value& mod, size_t route);
fm::Value wbFix(const fm::Value& mod);                                 // every output has its knot

}  // namespace fn::song
