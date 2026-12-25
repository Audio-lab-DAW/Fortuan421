// Fortuan Native: what a part of Live brings with it (Ilja, 25 Dec 2026; docs/native-ui/live-stage.md). A part has 8 macros and
// one XY pad of its own; each macro and each side of the pad moves any number of knobs (song/knobs.h ids) between two places.
// When a part takes over, those knobs stand where its macros put them, or glide there (the part's `glide`). The Fill is the
// song's: a set of knobs and where they stand while the Fill key is held.
// In the file: a section's "macros" = 8 of {n, v, to:[{id, a, b}]}, its "xy" = the same twice (left/right, down/up),
// the song's "liveFill" = [{id, v}]. All places are 0..1 of the knob's travel.
// A part's own mix (docs/native-ui/live-part-mix.md), also only while Live is on and gone when it goes off:
//   "snap"   {knob: place}, "t:<track>:mute": 0 or 1       what it holds; a macro on the same knob counts more
//   "lanes"  {knob: dots, beats from the part's start}      Live automation; it counts more than a macro. The typed copy has them
//                                                           as lanes of the song: Song::pauto["live|<knob>"]
//   a macro's "r"                                           its chance: each round of the part it stands somewhere in v - r .. v + r
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "value.h"

namespace fn::song {

struct MacroTo {
  std::string id;             // the knob
  double a = 0, b = 1;        // where it stands with the macro at 0 and at 1
  double at(double v) const { return a + (b - a) * v; }
  bool fixed() const { return b - a < 1e-6 && a - b < 1e-6; }
  double back(double x) const;  // the macro's value that puts the knob there (0..1)
};
struct PartMacro {
  std::string name;
  double v = 0;
  double r = 0;               // chance: half the width of the range it picks from in every round, 0 = it stays at v
  std::vector<MacroTo> to;
  double low() const { return v - r < 0 ? 0 : v - r; }
  double high() const { return v + r > 1 ? 1 : v + r; }
  const MacroTo* find(const std::string& id) const { for (const MacroTo& t : to) if (t.id == id) return &t; return nullptr; }
  bool empty() const { return to.empty() && name.empty(); }
};
// where a macro stands in a round. part: the part's id, m: which macro, pass: al::partPass(number, round), 0 = no round: at v
double macroAt(const PartMacro& m, const std::string& part, int which, uint32_t pass);
uint32_t chanceSalt(const std::string& part, int which);  // which pick is its own (one for all of its knobs)
struct PartPick { double lo = 0, hi = 0; uint32_t n = 0; };  // a knob on such a macro: its places at both ends of the range, and the macro's salt
struct PartMix {              // all a part brings, worked out once
  std::map<std::string, double> brings;  // knob -> place: the snapshot, the macros over it
  std::map<std::string, PartPick> picks; // the ones on a macro with chance
  std::map<std::string, double> snap;    // only the snapshot (without the mutes)
  std::map<std::string, bool> mutes;     // track -> muted
  std::map<std::string, int> macro;      // knob -> the macro that moves it
};
inline bool isPartMute(const std::string& id) { return id.rfind("t:", 0) == 0 && id.size() > 5 && id.compare(id.size() - 5, 5, ":mute") == 0; }
inline const std::string kLiveLane = "live|";            // a Live lane's knob in Song::pauto, and "p:live|<knob>" as a lane's key
inline bool isLiveLane(const std::string& pid) { return pid.rfind(kLiveLane, 0) == 0; }
inline std::string laneKnob(const std::string& pid) { return isLiveLane(pid) ? pid.substr(kLiveLane.size()) : pid; }

struct FillTo { std::string id; double v = 1; };

constexpr int kPartMacros = 8, kPadX = 8, kPadY = 9, kPartHands = 10;  // the places of a part's macros; X and Y are read like two more

// all ten of a section's value
std::vector<PartMacro> readPartMacros(const fm::Value& section);
fm::Value partMacroValue(const PartMacro& m);
// a knob is linked to a macro: what it stands at now stays. The first one takes the macro along, later ones get a range that
// goes through where they are
void linkMacro(PartMacro& m, const std::string& id, double now);

// what the engine's automation list needs to know of Live (Song::AutoArgs::parts)
struct PartsAuto {
  std::map<std::string, double> hand;  // knobs a macro in the hand moves: they follow the hand
  bool fill = false;                   // the Fill key is held
  // where the Fill is heard on a track (its index; the Master: -1): the stretch that goes round there now
  std::function<bool(int track, double& a, double& b)> span;
};

}  // namespace fn::song
