// Fortuan Native (task W1-C): a time range over tracks and automation lanes, as the song sees it.
#pragma once
#include <map>
#include <string>
#include <vector>

#include "song/song.h"

namespace fn::song {

struct RangeSel {
  double a = 0, b = 0;
  std::vector<int> tracks;         // whose clips are in it
  std::vector<std::string> pids;   // parameter lanes in it (S.pauto ids)
};

// what a range held: beats from its start
struct RangeData {
  double len = 0;
  double at = 0;  // of several ranges: how far it began behind the first of them
  struct Row { int track = 0; bool audio = false; std::vector<fm::Value> clips; };
  struct Lane { int track = -1; std::string pid; std::vector<Pt> pts; };  // a dot at 0 and at len always
  std::vector<Row> rows;
  std::vector<Lane> lanes;
  bool empty() const { return rows.empty() && lanes.empty(); }
};

// several ranges at once. Two that lie over each other on one track count once there
std::vector<RangeSel> rangesApart(const std::vector<RangeSel>& in);
// a lane with hole.a..hole.b taken out and `piece` (`len` beats, from 0) laid in at `at`, inside the hole
std::vector<Pt> layLane(const std::vector<Pt>& lane, const std::vector<Pt>& piece, double len, double at, double holeA, double holeB);

// Shift on a range's edge: the range as it was when the drag began, already split at its edges
struct RangeStretch {
  RangeSel r;
  Song::Stretch clips;                                  // the clips inside
  std::map<int, std::vector<fm::Value>> rest;           // what else is on those tracks
  std::map<std::string, std::vector<Pt>> lanes, inner;  // by pid: the whole lane, and its part inside from 0
  bool ok() const { return !clips.was.empty() || !inner.empty(); }
};

}  // namespace fn::song
