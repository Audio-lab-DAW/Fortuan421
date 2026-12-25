// Fortuan Native: Remove silence, the part without a window (Ilja, 24 and 25 Dec 2026; docs/native-ui/clip-editing.md). A sound
// starts at the threshold and is over once it has stayed under the "ends at" level for as long as the shortest pause; some time
// before and after it is kept. What lies between is silence, and one of six things happens to it.
#pragma once
#include <string>
#include <utility>
#include <vector>

#include "clipfx/kind.h"
#include "clipfx/model.h"
#include "song/song.h"

namespace fn::clipfx {

struct SilenceOpts {
  double thrDb = -45;
  double gap = 0.25;               // seconds: shorter pauses are left alone
  double pre = 0.04, post = 0.12;  // seconds kept before and after a sound
  double fade = 0.015;             // seconds, at every cut
  double min = 0.08, hyst = 6;     // set by the kind: shorter sounds go too; a sound is over this many dB under the threshold
  double leave = 0;                // Close gaps: seconds of each pause that stay
  double down = 12;                // Turn down: dB
};
SilenceOpts silenceFor(Kind k);    // the usual settings for a kind, without a threshold

enum class Silence { Cut, Close, Ends, Split, Quiet, Swap };

// the loudest sample of every millisecond of a clip as it plays (warped, without its devices)
struct Loud {
  std::vector<float> peak;
  double block = 0.001, seconds = 0;
  float top(double a, double b) const;  // the loudest between two times
};
Loud loudOf(const Buf& a);

struct Span { double a = 0, b = 0; bool keep = false; };  // seconds from the start
std::vector<Span> silenceFind(const Loud& c, const SilenceOpts& o);  // sounds and pauses in turn, from 0 to the end
// hand: times inside spans that were clicked (twice = as it was); neighbours of one sort come out as one span
std::vector<Span> silenceMade(std::vector<Span> found, const std::vector<double>& hand, Silence what);
// the threshold that splits a recording into quiet and loud (Otsu's way, on its loudness every 10 ms); drums: 16 dB under the hardest hit
double silenceThreshold(const Loud& c, Kind k);

// what a clip becomes
struct SilencePlan {
  std::vector<fm::Value> now;              // empty = it stays as it is
  struct Part { std::string id; double a = 0, b = 0, at = 0; bool keep = true; };  // seconds of the clip, and where it lies now
  std::vector<Part> parts;
  std::vector<song::Song::TryMove> moved, cleared;
  double gone = 0;                         // seconds of silence something happens to
  int stay = 0;                            // parts that stay
};
// ids: names for the new clips, so a part keeps its own while a setting is turned; more are added when they run out
SilencePlan silencePlan(const fm::Value& clip, const ClipJob& j, const std::string& track, const std::vector<Span>& made, const SilenceOpts& o, Silence what,
                        std::vector<std::string>& ids);

// the clip's part of its recording, as it plays before its devices; false = its audio is not there
bool usedPart(ClipModel& m, const fm::Value& clip, Buf& out);

}  // namespace fn::clipfx
