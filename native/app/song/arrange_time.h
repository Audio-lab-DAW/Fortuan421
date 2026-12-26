// Fortuan Native (task W1-C): song time as a list of pieces, and the values the time edits share with song/edit.cpp.
#pragma once
#include <functional>
#include <cmath>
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
bool clipRunsFree(const fm::Value& clip);  // a recording without warp: with tempo changes its offset counts beats of the first tempo
fm::Value clipEnvMoved(fm::Value clip, const std::function<double(double)>& f);  // every dot of its envelopes at f(beat); in edit.cpp
fm::Value pointsValue(const std::vector<Pt>& pts);
std::vector<Pt> pointsOf(const fm::Value& pts);  // read, in time order
// t.tv with the clips, takes and automation of the versions that wait laid out anew; null = nothing in them (song/track_versions.cpp)
fm::Value relayVersions(const fm::Value& track, const std::vector<TimeSeg>& segs);

// one track's clips laid out as the pieces say: cut at the pieces' edges, first use of a clip keeps its id. tempo: a recording is
// cut in seconds, as the engine plays it in a song with tempo changes
std::vector<fm::Value> relayClips(const std::vector<fm::Value>& clips, const std::vector<TimeSeg>& segs, const TempoMap* tempo = nullptr);
std::vector<TempoPt> relayTempo(const TempoMap& m, const std::vector<TimeSeg>& segs);
// a lane's dots (song beats) after the pieces were laid out anew; the line sounds the same inside every piece
std::vector<Pt> relayPoints(std::vector<Pt> pts, const std::vector<TimeSeg>& segs);
// a lane as Live plays it: an edge at every cut (the starts of the parts beside the song), base where a part has no dot (parts.cpp)
std::vector<Pt> partEdgesAt(const std::vector<Pt>& pts, std::vector<al::RandPt>& rnd, double base, std::vector<double> cuts);
// a lane's piece [a, b), its first dot at 0 and its last at b - a; and such a piece laid over a lane at beat `at`. rest = what
// an empty lane plays outside the piece (NaN = the piece's own ends)
std::vector<Pt> takePoints(const std::vector<Pt>& lane, double a, double b);
std::vector<Pt> layPoints(const std::vector<Pt>& lane, const std::vector<Pt>& piece, double at, double len, double rest = NAN);
// loops kept by name (song/kept_loops.cpp). The pieces laid out anew (null = there are none): one opened inside grows, one cut in
// pieces that part stays round its longest, a copy comes only of a whole one. The whole ones in [a, b), from its start. Those laid at `at`
fm::Value relayKept(const fm::Value& loops, const std::vector<TimeSeg>& segs);
std::vector<fm::Value> keptIn(const fm::Value& loops, double a, double b);
fm::Value withKept(const fm::Value& loops, const std::vector<fm::Value>& more, double at);
void tidyPoints(std::vector<Pt>& p, double at);  // the dots at this beat go where the line runs straight through them
// the pieces that move (or copy) the block [a, b) so that it starts where beat `to` is now; empty = nothing to do
std::vector<TimeSeg> blockSegs(double a, double b, double to, bool copy);

}  // namespace fn::song
