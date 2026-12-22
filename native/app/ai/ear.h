// Fortuan Native: how the assistant listens. A measured skill runs as one plain function on a job thread: it asks for a render
// of the song (or of a changed copy nobody hears yet), waits for it, measures, tries the next thing, and at the end returns
// what to do on the UI thread. The song itself is only touched there, in one step, so Stop leaves everything as it was.
// Only when asked for, and only while the song does not play.
#pragma once
#include <atomic>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "ai/measure.h"
#include "ai/song_edit.h"

namespace fn::ai {

struct AiServices;

struct MixHeard {                       // the tracks one by one before the master effects, and the mix before and after them
  double from = 0, to = 0;              // beats
  std::string where;                    // "the loop range", "bars 9 to 24"
  std::vector<Heard> tracks;            // the ones that sound
  Heard bus, out;
  std::vector<Clash> clash;             // indices into tracks
  int find(const std::string& id) const { for (size_t i = 0; i < tracks.size(); ++i) if (tracks[i].id == id) return (int)i; return -1; }
};

class Ear {
 public:
  struct Span { double from = 0, to = 0; std::string where; };

  Value song;                           // the song when the question was asked
  double bpm = 120, loopA = 0, loopB = 0, end = 4;  // beats
  bool loop = false;

  // a render, 48 kHz: only these tracks (none = all) through their effects, groups and returns; master = with its effects
  Audio render(const Value& s, const std::vector<std::string>& ids, double from, double to, bool master, double tail = 0);
  bool off() const { return fOff.load(); }     // stopped or not possible: give up, nothing will be changed
  void say(const std::string& progress);       // what the chat shows meanwhile

  std::vector<std::string> sounding(const Edit& e, double from, double to) const;  // tracks that are heard in there
  Span busiest(int bars, const std::vector<std::string>& ids = {}) const;  // the loop, else the bars where most (of them) play
  std::shared_ptr<const MixHeard> mix(int bars = 16);  // kept until the song changes
  Heard bus(const Value& s, const Span& at);   // the mix without the master effects

 private:
  friend class Studio;
  void giveUp(const std::string& why);
  AiServices* fAi = nullptr;
  std::weak_ptr<Ear> fSelf;
  std::atomic<bool> fOff{false};
  std::mutex fM;
  std::condition_variable fCv;
  std::string fWhy, fTold;
  std::shared_ptr<const MixHeard> fMix;
};

double beatSec(const Ear& ear, double beats);  // how long that many beats last
int barOf(double beat);                        // 1 = the first

}  // namespace fn::ai
