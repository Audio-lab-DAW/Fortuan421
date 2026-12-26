// Fortuan Native: a modulator's own dials as knobs (25 Dec 2026; Ilja: every dial can be modulated). Their ids are
//   m:<track>:<modulator>:<key>          a dial of the modulator: its p's key
//   m:<track>:<modulator>:d@<knob id>    how far it moves that knob; c@ the shift of a Sigil's, Weather's or Web's output, s@ how far ahead it is (not a Web's)
// so a lane can hold them and another modulator can move them like any knob of a device. The engine gets what moves them inside the
// modulator's own entry ("pm", song/knobs.cpp modsJson; engine/core/mod_graph.h addSource).
//
// A copy of another modulator (25 Dec 2026): {of: "<its id>", type: the same, p: {how: "later" | "up" | "fast", by: 0..1}, routes}.
// It has the first one's settings as they are now, also while something moves them, and differs in one thing: how. All that reads a
// modulator's settings asks modReal() for them. A modulator may keep how and by without of: the first one was removed.
#pragma once
#include <string>
#include <vector>

#include "devices/catalog.h"
#include "../engine/core/lfo_shop.h"
#include "value.h"

namespace fn::song {

struct ModDial {
  dev::ParamDef def;
  const char* eng;            // the engine's name for it (al::ModGraph::dialNames)
  bool notes = false;         // a note length: whole steps through modNotes()
};
const std::vector<ModDial>& modDials(const std::string& type);         // none for a Vector Map
const ModDial* modDial(const std::string& type, const std::string& key);  // also d@, c@ and s@
struct NoteLen { const char* name; double beats; };
const std::vector<NoteLen>& modNotes(const std::string& type);         // the order its Rate dial goes through them
double noteNorm(const std::string& type, double beats);                // the next one's place on the dial, 0..1
int noteAt(const std::string& type, double n);
bool modDialShows(const fm::Value& mod, const ModDial& d);             // a Rate in Hz only while it is not in time with the song
std::string modTypeName(const std::string& type);

int modIndex(const fm::Value& mods, const std::string& id);
int modSeed(const fm::Value& mod);                                     // of its chance; without one of its own from its id
int modSourceOf(const fm::Value& mods, const fm::Value& mod);          // the place of the one it is a copy of, -1 = it is no copy
fm::Value modReal(const fm::Value& mods, const fm::Value& mod);        // with the settings that hold for it: for a copy the first one's, and "from" = that one's id
fm::Value modsReal(const fm::Value& mods);                             // all of them
fm::Value modsWithout(const fm::Value& mods, size_t i);                // one is removed: its copies keep what they have and stand alone
void modsAlone(const fm::Value& all, std::vector<fm::Value>& kept);     // some of them go elsewhere: a copy whose first one stays behind stands alone
bool modCopies(const std::string& type);                               // can it have copies?
double modLater(const std::string& type);                              // the most a copy can be later: cycles, for one that follows notes or sound seconds
al::shop::Par modShop(const fm::Value& mod);                           // the tools behind its wave: p's f1, a1, f2, a2
double modDialValue(const fm::Value& mod, const std::string& key);
fm::Value modDialSet(const fm::Value& mod, const std::string& key, double v);
std::string modPid(const std::string& track, const std::string& mod, const std::string& key);
bool modPidParts(const std::string& pid, std::string& track, std::string& mod, std::string& key);
size_t modMost(const fm::Value& mod);                                  // so many outputs at most: Vector Map, Sigil, Weather eight, Web sixteen
bool modFull(const fm::Value& mod);
// would the modulator, moving pid, be moved by itself in the end?
bool modLoops(const fm::Value& mods, const std::string& mod, const std::string& pid);

}  // namespace fn::song
