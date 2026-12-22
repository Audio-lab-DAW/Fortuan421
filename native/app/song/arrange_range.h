// Fortuan Native (task W1-C): a time range over tracks and automation lanes, as the song sees it.
#pragma once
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
  struct Row { int track = 0; bool audio = false; std::vector<fm::Value> clips; };
  struct Lane { int track = -1; std::string pid; std::vector<Pt> pts; };  // a dot at 0 and at len always
  std::vector<Row> rows;
  std::vector<Lane> lanes;
  bool empty() const { return rows.empty() && lanes.empty(); }
};

}  // namespace fn::song
