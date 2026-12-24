// Fortuan Native (task W1-C): song time as a list of pieces, and the values the time edits share with song/edit.cpp.
#pragma once
#include <vector>

#include "song/song.h"

namespace fn::song {

// the song's beats [a, b) go to `to`; copy = a second copy of beats another piece also keeps
struct TimeSeg {
  double a = 0, b = 0, to = 0;
  bool copy = false;
};
constexpr double kSongEnd = 1e9;  // `b` of the last piece: everything after `a`

// a clip value cut `loc` beats after its start: left keeps the id, right gets a new one (fades, envelopes, notes offset follow)
void cutClipValue(const fm::Value& clip, double loc, fm::Value& left, fm::Value& right);
fm::Value pointsValue(const std::vector<Pt>& pts);
std::vector<Pt> pointsOf(const fm::Value& pts);  // read, in time order
// t.tv with the clips, takes and automation of the versions that wait laid out anew; null = nothing in them (song/track_versions.cpp)
fm::Value relayVersions(const fm::Value& track, const std::vector<TimeSeg>& segs);

// one track's clips laid out as the pieces say: cut at the pieces' edges, first use of a clip keeps its id
std::vector<fm::Value> relayClips(const std::vector<fm::Value>& clips, const std::vector<TimeSeg>& segs);
// a lane's dots (song beats) after the pieces were laid out anew; the line sounds the same inside every piece
std::vector<Pt> relayPoints(std::vector<Pt> pts, const std::vector<TimeSeg>& segs);
// the pieces that move (or copy) the block [a, b) so that it starts where beat `to` is now; empty = nothing to do
std::vector<TimeSeg> blockSegs(double a, double b, double to, bool copy);

}  // namespace fn::song
