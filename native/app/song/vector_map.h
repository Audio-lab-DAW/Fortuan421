// Fortuan Native: the Vector Map modulator in a song, {type: "vmap", p: {...}, routes: [{pid, d, pt, at}]}. The particles are the
// engine's (engine/core/vector_map.h); here are its settings: the web app's keys, ranges and ready-made movements.
#pragma once
#include <string>
#include <utility>
#include <vector>

#include "../engine/core/vector_map.h"
#include "value.h"

namespace fn::song {

struct VmKey { const char *k, *name; double lo, hi, def; char unit; const char* tip; };  // unit: '%', 'n' whole number, 'x' plain (logarithmic)
const std::vector<VmKey>& vmKeys();
const VmKey& vmKey(const std::string& k);
struct VmAttr { const char *id, *name, *tip; };
extern const VmAttr kVmAttrs[5];                                   // in the engine's order (al::vmap::AX ..)
const std::vector<std::pair<std::string, std::string>>& vmPresets();  // id, name
constexpr size_t kVmOutputs = 8;                                   // so many knobs one Vector Map moves

inline bool isVm(const fm::Value& mod) { return mod.get("type").str() == "vmap"; }
fm::Value vmDefaults(const std::string& preset);                   // a whole p
al::vmap::Par vmPar(const fm::Value& mod);
struct VmOut { int pt = 0, at = 0; };                              // the particle, which of its values
VmOut vmOut(const fm::Value& mod, size_t route);
// every output of every Vector Map says which particle and value it follows (a Sigil's: which value): one that does not yet gets the next free one.
// The same list when there is nothing to fill in
fm::Value vmFix(const fm::Value& mods);

}  // namespace fn::song
