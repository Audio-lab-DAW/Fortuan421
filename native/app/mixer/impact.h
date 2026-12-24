// Performance impact in the Mixer (Ilja, 24 Dec 2026: "just like Ableton has ... but better, show more information in a
// simple way"): how much of the processor every channel needs, at the foot of the channel (docs/native-ui/mixer.md,
// "Performance impact"). The numbers are 421Thalamus' own times (song::Engine::trackLoads), read twice a second and only
// while somebody looks at them: no timer of its own, nothing at all while it is off.
#pragma once

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "include/core/SkColor.h"
#include "song/engine.h"

namespace fn::ui {

class Impact {
 public:
  using Load = song::Engine::TrackLoad;
  std::function<bool(std::map<std::string, Load>&)> read;  // the engine's trackLoads (tests put their own numbers in)
  std::function<long long()> gaps;                         // how often the sound came too late so far (Engine::dropouts)
  // takes a new reading, at most twice a second (hurry: now). true = there are new numbers
  bool step(double now, bool hurry = false);
  const Load* of(const std::string& id) const { auto it = fNow.find(id); return it == fNow.end() ? nullptr : &it->second; }
  int lately() const { return fGaps; }  // gaps in the sound during the last ten seconds
  int reads = 0;                        // tests

  // One processor core = 100 %. Below 15 % a channel is no reason to worry, over 40 % it is the one to look at.
  static int heat(double pct) { return pct >= 40 ? 2 : pct >= 15 ? 1 : 0; }
  static SkColor colour(int heat);
  static std::string text(double pct);  // "0.4%", "12%"

 private:
  std::map<std::string, Load> fNow;
  double fAt = -9, fGapAt = -99;
  long long fGapSeen = -1;
  int fGaps = 0;
};

}  // namespace fn::ui
