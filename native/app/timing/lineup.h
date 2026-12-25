// Fortuan Native: how far each word of a second recording is from the same word of the lead, for "Line up with the lead"
// (timing/lineup_window.cpp, song/tempo_follow.cpp). Works for doubles, backing vocals, a DI and an amp: loudness, tone and
// where the sound rises are matched over time. Pure logic: no window, no song.
#pragma once
#include <vector>

#include "timing/frames.h"

namespace fn::timing {

// one place in the second recording that has a twin in the lead
struct Pull {
  double from = 0, to = 0;  // seconds, both counted from the start of the frames
  bool start = true;        // where a word starts (false: where it ends)
};

// lead and second hold the same stretch of the song with the same hop; reach = how far apart the same word may be (seconds)
std::vector<Pull> lineUp(const Frames& lead, const Frames& second, double reach);

// where the sound is, as [from, to) in frames: words, phrases of a guitar
std::vector<std::pair<int, int>> wordsIn(const Frames& f);

}  // namespace fn::timing
