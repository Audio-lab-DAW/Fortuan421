// Fortuan Native: playing new clips into the slots of the Clips view (the old app's task CLV 3).
//   Record   a click on an empty slot of an armed instrument track: from the next launch point the slot plays an empty clip
//            and what you play lands in it. With a fixed length it ends by itself, with Open a second click ends it, rounded
//            up to whole bars. Either way the new clip plays on in time.
//   Overdub  what you play on an armed track goes into the clip it is playing, at its place in the loop.
// Notes come from ArrangeScreen::noteTap (the path of the song's recording, latency included). No timer of its own.
#pragma once
#include <string>
#include <unordered_map>
#include <vector>

#include "song/song.h"

namespace fn::ui {

struct ClipsHost;

class SlotRec {
 public:
  explicit SlotRec(ClipsHost* h) : fH(h) {}
  int bars = 4;            // 0 = Open
  bool overdub = false;

  bool active() const { return !fTrack.empty(); }
  bool on(const std::string& track, const std::string& scene) const { return active() && track == fTrack && scene == fScene; }
  void press(const std::string& track, const std::string& scene);  // starts a take, or ends the one in this slot
  bool note(const std::string& track, int p, float v, bool down, double beat);  // true = taken
  void update(double beat);      // every frame while playing, after the launcher
  void stopped();                // the transport stopped: the take ends as it is
  void drop();                   // forget it (another song)
  std::string look() const;      // what the slot says ("waiting…", "3 / 16 beats"); changes once a beat
  bool running() const { return active() && fPos >= 0; }

 private:
  struct Held { double s, v; };
  double posAt(double beat) const;     // beats since the take began (negative: still waiting)
  std::vector<song::Note> notes(bool all) const;
  void write(bool done);
  void finish();
  ClipsHost* fH;
  std::string fTrack, fScene;
  double fLen = 0, fPos = 0, fLast = 0;   // fLen 0 = open
  bool fGoing = false, fEarly = false;
  std::vector<song::Note> fNotes;
  std::unordered_map<int, Held> fHeld;
  struct Dub { std::string scene; double s, v, beat; };
  std::unordered_map<std::string, Dub> fDub;  // "track|pitch" -> a held overdub note
};

}  // namespace fn::ui
