// Fortuan Native: "Freeze heavy tracks in the background" (Settings > Performance, off by default). The engine does the work
// (engine/thalamus/parts/freeze.inc): it picks the tracks that cost the most, records them one at a time and plays the
// recordings. This part only says when: a few seconds after the last Play, edit or selection, never while something plays,
// records or loads. The song, its file and what the tracks look like do not change.
#pragma once
#include <memory>
#include <string>

#include "core/ui/view.h"

namespace fn {
class AppCore;
}

namespace fn::rest {

class AutoFreeze : public ui::View {  // a hidden view of the window's root: its wake-ups are the only clock, and it has one only while there is something to do
 public:
  static constexpr double kQuietSec = 4;    // this long after the last thing somebody did
  static inline double share = 0.03;        // tracks that cost more than this share of one processor core
  static constexpr int kMemoryMB = 768, kDiskMB = 2048;
  explicit AutoFreeze(AppCore& app);
  ~AutoFreeze() override;
  static std::string folder();              // the recordings; they go when the switch goes off

  void look();                              // somebody pressed Stop, edited, selected
  void changed();                           // the switch
  int frozen() const { return fFrozen; }    // tracks that play from a recording, as the engine last said
  std::string hint() const;                 // the line under the switch
  void wake(double now) override;

 private:
  bool on() const;
  void clock(double in);
  void step();
  void answer(const std::string& a);
  AppCore& fApp;
  std::shared_ptr<bool> fAlive = std::make_shared<bool>(true);
  bool fPending = false, fRunning = false, fSceneAsked = false, fWasOn = false;
  int fFrozen = 0, fBusy = 0;
  double fQuietAt = 0;
};

}  // namespace fn::rest
