// Fortuan Native: the Push tutorial (Ilja, 25 Dec 2026: "teaches you how to use this step by step", "pick certain specific features
// that you would like to learn by themselves"; docs/native-ui/push.md). You learn by doing: every step is one thing to do on the
// Push itself. What to press blinks there, the display says it in one line, and the step waits until you have done it. Nothing is
// ever blocked: you can play on, skip, go back, let it show you, or leave. The last lesson of a chapter asks for the same things
// without lights, which is what makes them stay.
#pragma once
#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "ctl/push_pics.h"

namespace fn::ctl {

class Hub;
class Push1;

struct LearnStep {
  enum Do {
    Press,     // press and let go ids[0]; with two ids the first one is held meanwhile
    Hold,      // hold ids[0] for a moment, then let go
    HoldTurn,  // hold ids[0], turn the dial ids[1]
    HoldPad,   // hold ids[0], press a pad of `pads`
    HoldAny,   // hold ids[0], press any other button
    Turn,      // turn the dial ids[0] n clicks
    Pads,      // press n different pads of `pads`
    PadHold,   // hold a pad of `pads` for a moment
    PadTurn,   // hold a pad of `pads`, turn the dial ids[0]
    PadPads,   // hold the pad `first`, press n pads of `pads`
    Strip,     // slide over the touch strip
    Light      // the light check
  } act = Press;
  std::vector<std::string> ids;  // controls as in push_map.h
  const char* say;               // what to do, at most 58 letters: also a line of the Push's display
  const char* why;               // what it does, one or two sentences
  uint64_t pads = 0;             // bit 0 = bottom left
  int n = 1;
  int first = -1;
};
struct Lesson {
  const char* id;
  const char* title;
  pic::Id pic;
  int chapter;
  pic::Id at;                    // the page it starts on, None = wherever you are
  std::vector<LearnStep> steps;
  bool recall = false;           // from memory: the lights wait
};
const std::vector<Lesson>& lessons();
const std::vector<const char*>& lessonChapters();
const Lesson* lessonFor(const std::string& control);  // the one that teaches this control best, null = none

class PushLearn {
 public:
  explicit PushLearn(Hub& hub);
  ~PushLearn();
  std::function<void()> onChange;
  std::function<void(double due)> wakeAt;  // hub time

  bool start(const std::string& id);     // false = no Push
  void stop();
  const Lesson* lesson() const { return fL; }
  int step() const { return fStep; }
  const LearnStep* now() const { return fL && fStep < (int)fL->steps.size() ? &fL->steps[(size_t)fStep] : nullptr; }
  bool finished() const { return fL && fStep >= (int)fL->steps.size(); }
  bool right() const { return fDoneT >= 0; }   // this step is done, the next one comes in a moment
  bool showing() const { return !fPlay.empty(); }
  int count() const;                           // of the n of this step
  bool lights() const;                         // what to press is lit (a recall step shows it only after a while, or when asked)
  std::vector<std::string> marks() const;      // the controls to light in the picture, by id
  void skip();
  void back();
  void show();                                 // does it for you, then it is your turn
  void light();                                // a recall step: show me where
  void tick(double now);

  bool done(const std::string& id) const { return fDone.count(id) > 0; }
  int doneCount() const { return (int)fDone.size(); }
  const Lesson* next() const;                  // the first one not done yet, null = all are
  void forget();                               // begin again
  void pushChanged();                          // a Push came or went

 private:
  void enter(int step);
  void hook(bool on);
  void hint();
  void ok();
  void button(int cc, bool down);
  void pad(int i, bool down);
  void turn(int cc);
  bool holds(size_t i) const;
  int ccOf(size_t i) const;
  void later(double after, std::function<void(Push1&)> f);
  void ask();
  Hub& fHub;
  Push1* fP = nullptr;
  const Lesson* fL = nullptr;
  int fStep = 0, fTurns = 0;
  std::set<int> fDown, fPads, fSeen;
  bool fReady = false;                         // held long enough, or turned: it counts when it is let go
  double fHoldT = -1, fDoneT = -1, fStepT = 0;
  bool fCheered = false, fLit = false;
  std::vector<std::pair<double, std::function<void(Push1&)>>> fPlay;
  std::set<std::string> fDone;
};

}  // namespace fn::ctl
