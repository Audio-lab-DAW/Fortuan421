// Fortuan Native: Smart snap, the sums (no drawing, no song): which grid step a zoom asks for, and which of several places
// something in the hand goes to. The arrangement (arrange/snap.cpp) and the note editor (pianoroll/note_snap.cpp) share it.
#pragma once
#include <string>
#include <vector>

namespace fn::ui {

// a place that pulls: a clip's edge, the loop, the playhead, a marker or a section
struct SnapSpot {
  double at = 0;
  int track = -1;     // the clip's track, -1 = a place of the whole song
  std::string word;   // what a line to it says; empty for clips (the line ends at them)
};

namespace smart {

constexpr double kLine = 11.3;  // points between two lines from which they are clearly there

// the finest step whose lines are clearly there. thin: sixteenths and finer too. fine: how many points 1/32 and 1/64 need.
// triplet: the same ladder in triplets. most: the coarsest step.
// line: from how many points on a line is drawn
double step(double ppb, bool thin, double fine, bool triplet = false, double most = 4, double line = kLine);

// how near (points) a place has to be to pull: never more than a third of the way to the next line
double reach(double stepPx);

// do two places look like one at this step? Then the grid line counts
bool same(double px, double stepPx);

struct Pick {
  double at = 0;      // where it goes
  int which = -1;     // which of the pulls won, -1 = the base
};
// raw: where the hand is; base: where the grid (or the kept timing) puts it; pulls: other places, each a place for the same
// point. The nearest wins; from far away, where the lines are close together, a pull wins before the grid
Pick pick(double raw, double base, const std::vector<double>& pulls, double ppb, double stepPx);

// something that was off the grid before the drag: its start on the line, or as far beside it as it was? off = that distance in
// beats, line = the line near raw, kept = that place with the distance. Seen apart both hold and the nearer one wins; too close
// to tell apart, up to 40 ms is played timing and stays, more is an accident and goes to the line
double keepOrLine(double raw, double line, double kept, double off, double ppb, double msPerBeat);

// where a recording begins to sound after silence, in bins; -1 = it sounds from its start on, or comes in slowly. mm: pairs of
// lowest and highest sample, a..b the bins to look at, secs: one bin's length
int firstHit(const std::vector<short>& mm, int a, int b, double secs);

}  // namespace smart
}  // namespace fn::ui
