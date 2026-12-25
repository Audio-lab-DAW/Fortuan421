// Fortuan Native: a song made of what was played in Live (Ilja, 25 Dec 2026, extra LX3): the parts one after the other as they were
// heard, held tracks round their own part, rules, mutes, turned knobs and what each part brings along written out as clips and
// automation. It is a plain song: no part beside it, nothing of Live. The song played from is only read.
#pragma once
#include <string>
#include <vector>

#include "song/live_log.h"

namespace fn::song {

struct LiveTake {
  struct Piece { double t = 0, a = 0, b = 0, la = 0, to = 0; int stretch = 0, state = 0; };  // song beats a..b, heard from tick t on, at beat `to` of the take
  fm::Value root;              // the new song, null = nothing was played
  double beats = 0;            // how long it is
  int parts = 0;               // how many parts it goes through
  std::vector<Piece> pieces;
  std::vector<TempoMap> tempo;  // of every state
  double beatOf(double tick) const;  // a tick's place in the take
};

// from tick t0 to t1. t0 is moved to a bar line of the part that played there: the last one, or the next when it is less than a
// beat away. A bit left over after the last bar line (less than half a beat) is left out
LiveTake makeTake(const LiveLog& log, double t0, double t1);

}  // namespace fn::song
