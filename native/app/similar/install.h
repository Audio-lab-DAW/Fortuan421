// Fortuan Native: similar sounds, wired into the app with one call from AppCore (Ilja, 24 Dec 2026).
//   commands: similar.next / similar.prev (while the lower panel shows a clip: the selected audio clips; while it shows
//             the devices: the track's instrument, a Drum kit all its pads that are not locked), similar.first,
//             similar.keep, similar.pad.next / similar.pad.prev /
//             similar.pad.first / similar.pad.lock (the Drum kit's selected pad)
//   the Drum kit's pads and every instrument's preset pill call fromDock (DevicesDock::onSimilar)
//   the prints the app makes itself are kept in <settings>/similar.json; the ones of the app's own presets and drum
//   sounds come with the app (similar/prints.json, made by fortuan_native_similar_test --prints)
// Nothing here draws or runs by itself: the listener works only after a swap was asked for, only while the song stands,
// and its waiting is a View::wakeAt.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "frame/frame.h"
#include "similar/listener.h"
#include "similar/prints.h"
#include "similar/swap.h"

namespace fn {
class AppCore;
}
namespace fn::sim {

class SimilarFeature : public ui::View {
 public:
  SimilarFeature(AppCore& app, frame::AppFrame& f);
  ~SimilarFeature() override;
  Book book;
  Listener listener;
  Swapper swap;
  // what the commands and the menu bar do
  void run(int dir);        // next (+1) or previous (-1) similar sound
  void runFirst();
  void runKeep();
  void runPad(int what);    // the Drum kit's selected pad: +1 next, -1 previous, 0 back to its first sound, 2 lock on / off
  bool canRun();            // there is something to swap (greys the menu)
  bool padLocked();
  // a swap button in the device panel, see DevicesDock::onSimilar
  void fromDock(const std::string& what, int dir, SkPoint at);
  // the menu of a pad (pad >= 0), of the shown instrument or of the selected audio clips
  std::vector<ui::MenuItem> menuFor(const std::vector<Target>& ts, int pad, bool kit);
  std::vector<ui::MenuItem> clipItems(const std::vector<std::string>& ids);  // for the clip menu: empty when none of them is audio
  void wake(double now) override;
  void close();             // the app closes: the prints are saved, nobody waits any more

 private:
  std::vector<Target> targets(bool* kit, std::string* why);
  int selectedPad();
  AppCore& fApp;
  struct Note { std::string track; int pitch = -1; double on = 0, off = 0; bool sounding = false; } fNote;
  double fPump = -1, fSave = -1;
};

SimilarFeature* installSimilar(AppCore& app, frame::AppFrame& f, ui::Window& w);

}  // namespace fn::sim
