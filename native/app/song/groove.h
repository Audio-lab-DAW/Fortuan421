// Fortuan Native: grooves of a clip (24 Dec 2026). A groove says for each 1/16 of one, two or four bars how much earlier or
// later it plays and how loud it is. It is read out of a clip, notes or audio (grooveFrom), kept in the song's own list
// (S.grooves), and put on any clip as a setting:
//   MIDI clip   c.groove  = {name, d, tm, ac, off}   timing and accents, 0..1 (missing = 1); off = 1: for now it moves nothing
//   audio clip  c.warp.gr = the same                 it is the clip's Quantize (c.warp.qg, qa) with other lines
// Nothing has to be "committed": the notes and the hits really are where the groove puts them, and each keeps where it came
// from, so Amount moves them live and taking the groove off puts them back, at any time later. A note keeps it in
// n.gr = [d, f, dv, v]: d = how far back its own place is (beats), f = its place inside its 1/16 as the groove left it,
// dv = its own velocity less the one it has now, v = the velocity the groove gave it. A note that was dragged by whole 1/16
// still has the same f and keeps the way back; one that was placed anew by hand or quantized is at its own place there.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "../../model/store.h"
#include "song/tempo.h"

namespace fn::song {

struct Groove {
  std::string name;
  std::vector<double> t, v;  // per 1/16: shift in 1/16, velocity factor
  std::vector<char> hit;     // the clip it was read from played something there (the others are filled in)
  int bar = 16;              // 1/16 in one bar
  int steps() const { return (int)t.size(); }
  bool empty() const { return t.empty(); }
  bool moves() const;        // some step is early or late
  bool same(const Groove& o) const { return t == o.t && v == o.v && bar == o.bar; }
  static Groove from(const fm::Value& g);  // an entry of S.grooves, or c.groove
  fm::Value value() const;                 // {name, d}
};

// how far a clip's groove goes, 0..1; off = it stays on the clip but moves nothing (the Groove window's Before)
struct GrooveSet { double timing = 1, accents = 1; bool off = false; };

struct GrooveHit { double beat, vel; };  // song beat, velocity or loudness (only the relation between them counts)

// "" = read, else why not, in words. `anchor` = the song beat the clip starts at: its bar is the groove's first
std::string grooveFrom(const std::vector<GrooveHit>& hits, const SigMap& sigs, double anchor, double end, const std::string& name, Groove& out);

// which 1/16 of the groove a song beat belongs to, and the song beat the groove has it on. false = it stands between them (a
// triplet, a flam) and is left alone
struct GroovePlace { int step = 0; double line = 0, to = 0; };
bool groovePlace(const Groove& g, const SigMap& sigs, double anchor, double beat, GroovePlace& out);

// beats -> milliseconds in words for pictures and lines: "18 ms later", "on the grid"
std::string grooveMs(double ms);

}  // namespace fn::song
