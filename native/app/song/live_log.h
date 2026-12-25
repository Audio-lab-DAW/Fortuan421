// Fortuan Native: what Live plays, written down while it plays (Ilja, 25 Dec 2026, extras LX2 and LX3; docs/native-ui/live-engine.md,
// "Recording"). One look a frame, taken with the look LivePlay takes anyway. Times are ticks: beats since Live runs, on the
// engine's straight line, which no jump and no round interrupts. song/live_take.h makes a song of it.
#pragma once
#include <map>
#include <string>
#include <vector>

#include "song/live_play.h"
#include "song/song.h"

namespace fn::song {

struct LiveLog {
  struct Stretch {        // one part (or a stretch between two) in your ears, as many rounds as it had
    double t = 0;         // the tick it begins at
    std::string part;     // its id, "" = between two parts
    double a = 0, b = 0;  // its edges in song beats
    double from = 0;      // the beat it begins at: a, or somewhere inside after a jump
    double la = 0, lb = 0, lf = 0;  // the same three on the engine's line
    uint32_t no = 0;      // LivePlay's number
  };
  struct Held {           // a track that went on round a part of its own
    std::string track, part;
    double t0 = 0, t1 = -1;  // t1 < 0: it still is
    double a = 0, b = 0, la = 0, lb = 0;
    double base = 0;      // a tick at which a round of it begins
    uint32_t no = 0;      // LivePlay's number of the part it is held in
    int round = 1;        // which round of it began at base
  };
  struct State {          // the song from this tick on
    double t = 0;
    fm::Value root;
    std::string track;    // not empty: only this track's clips count from t on (a layer: it was heard from its round's beginning)
  };
  struct Turn {           // a control turned by hand: 0..1 of its travel
    std::string pid;
    double t = 0, v = 0;
    int run = 0;          // one press to its release
    bool back = false;    // let go, and the control goes back to where the song has it (the Fill)
  };

  std::vector<Stretch> main;
  std::vector<Held> held;
  std::vector<State> states;
  std::vector<Turn> turns;
  double end = 0;         // the last tick seen

  bool empty() const { return main.empty(); }
  double begin() const { return main.empty() ? 0 : main.front().t; }
  // where the main line stands at a tick (song beats); start = the tick its round began at, i = the stretch
  double placeAt(double tick, double* start = nullptr, int* i = nullptr) const;
  int roundAt(const Stretch& s, double tick) const;  // which round of the stretch, 1 = the first
  int roundAt(const Held& h, double tick) const;
  // the last tick not after `by` at which the main line stood at this beat (-1 = it did not)
  double tickOf(double beat, double by) const;
};

class LiveLogger {
 public:
  LiveLog log;
  void clear();                                       // another song, or a new start
  void started(double beat);                          // Play: the next look begins a new log at this beat
  void jumped(double beat);                           // a click somewhere else while it plays
  // every frame while Live plays, after LivePlay::update(). busy: something is being dragged, the song is not looked at
  void follow(const Song& s, const LivePlay& p, bool busy);
  void turned(const std::string& pid, double v, int phase);  // 0 press, 1 move, 2 release, 3 a single step, 4 release and back to the song's own value
  void layer(const fm::Value& root, const std::string& track, double from);  // a layer was written that was heard from this tick on

 private:
  double fStart = -1;       // the beat Play began at, -1 = not told
  double fJump = -1;        // the beat of a jump the engine has not come to yet
  bool fNew = true;
  int fRun = 0;
  std::map<std::string, std::pair<int, double>> fHands;  // what is in a hand now (a macro moves several): its run, its place
  double fLast = 0;
};

}  // namespace fn::song
