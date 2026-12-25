// Fortuan Native: the Sigil modulator in a song, {type: "sigil", p: {...}, routes: [{pid, d, c, s, at, x}]}: a dot that travels along
// a shape and moves up to eight knobs. The shapes and the movement are the engine's (engine/core/sigil.h); here are its settings.
//   p: syn, sync (beats a lap), hz, dir f|b|p, rt, sa / sb (a shape's id, "own" = the drawing da / db: [x, y, ...] -1..1), and its dials
//   a route: d how far, c a shift, s how far ahead of the dot (laps), at x|y|d|g which value, x: 2^x times as fast
#pragma once
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "../engine/core/sigil.h"
#include "value.h"

namespace fn::song {

struct SgShape { const char *id, *name; };
extern const SgShape kSgShapes[al::sigil::KINDS];                      // in the engine's order
struct SgValue { const char *id, *name, *tip; };
extern const SgValue kSgValues[al::sigil::VALUES];                     // in the engine's order
const std::vector<std::pair<std::string, std::string>>& sgPresets();  // id, name

inline bool isSg(const fm::Value& mod) { return mod.get("type").str() == "sigil"; }
fm::Value sgDefaults(const std::string& preset);                       // a whole p
fm::Value sgWith(const fm::Value& p, const std::string& preset);       // a ready-made movement; own drawings and the sound it hears stay
std::vector<double> sgPoints(const fm::Value& p, char which);          // the own drawing 'a' or 'b'
std::string sgShapeName(const fm::Value& p, char which);               // "" = no second shape
std::shared_ptr<const al::sigil::Path> sgPath(const fm::Value& p, char which);  // null = no second shape
al::sigil::Look sgLook(const fm::Value& p);
int sgDir(const fm::Value& p);
struct SgOut { int at = 0, x = 0; double d = .35, c = 0, s = 0; };
SgOut sgOut(const fm::Value& mod, size_t route);
constexpr int kSgFast = 4;                                             // 2^-4 .. 2^4 times as fast
// where an output's dot is, as far as the settings alone tell: laps with its speed and place ahead, and the turns of the shape
void sgWay(const fm::Value& mod, const SgOut* out, double beat, double sec, double* laps, double* turned);
al::sigil::Pos sgPlace(const fm::Value& mod, const SgOut* out, double beat, double sec);
fm::Value sgFix(const fm::Value& mod);                                 // every output says what it follows
// a line drawn by hand (x, y pairs, -1..1) with only the points it needs, at most al::sigil::MAXPTS
std::vector<double> sgSimple(const std::vector<double>& xy);

}  // namespace fn::song
