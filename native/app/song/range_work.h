// Fortuan Native: the song's clips and lanes while one edit of a time range works on them (song/arrange_range.cpp,
// song/range_shape.cpp). Everything is worked out from `root` and `lanes`, and written once.
#pragma once
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "song/arrange_range.h"
#include "song/song.h"

namespace fn::song {

struct RangeWork {
  const Song& s;
  fm::Value root;
  const std::unordered_map<std::string, std::vector<Pt>>* base;  // the automation it begins from
  std::map<int, std::vector<fm::Value>> cl;
  std::map<std::string, std::vector<Pt>> pa;
  std::map<int, std::set<std::string>> show;  // lanes that get shown
  RangeWork(const Song& song, const fm::Value& r) : s(song), root(r), base(&song.pauto) {}
  RangeWork(const Song& song, const fm::Value& r, const std::unordered_map<std::string, std::vector<Pt>>& lanes) : s(song), root(r), base(&lanes) {}

  std::vector<fm::Value>& clips(int track);
  std::vector<Pt>& lane(const std::string& pid);
  void write(fm::Tx& t);
  void clear(const RangeSel& r);
  RangeData take(const RangeSel& r, bool held = true);        // held: the locked clips too (a copy)
  void put(const RangeData& d, double at, int dt);
  void follow(const RangeSel& r, double from, double by);     // what is at `from` or later on its rows goes by that much
};
std::string textOf(const fm::Value& v);

}  // namespace fn::song
