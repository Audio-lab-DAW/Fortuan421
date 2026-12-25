// Fortuan Native (task NUI stage 12): the controllers in the app. Owns the hub (on the platform's MIDI), ties its wakes to
// the window's frame clock, registers the commands (MIDI learn, stop all controllers, Controllers window, Push window,
// pad pressure) and keeps the Push in step with Settings. AppCore makes one; the song layer gives the ctl::Model.
#pragma once
#include <functional>
#include <memory>

#include "ctl/hub.h"

namespace fn::frame { class AppFrame; }
namespace fn::ui { class Window; class View; }

namespace fn::ctl {

class Controllers {
 public:
  // midi = makePlatformMidi() in the apps, a VirtualMidi in tests, nullptr = none
  Controllers(frame::AppFrame& fr, ui::Window& w, Model& model, std::unique_ptr<MidiSystem> midi);
  ~Controllers();
  Hub& hub() { return *fHub; }
  ui::Window& window() { return fWin; }
  ui::View* openWindow();      // the Controllers window (devices on/off, mappings)
  class PushView* openPush();  // the Push window
  std::function<std::unique_ptr<ui::View>()> livePage;  // its page Live setup (core/live_setup.cpp makes it: it needs the whole app)
  void syncPushList();         // the Presets window opens, follows and closes with the list on the Push
  ui::View* openPushEditor(const std::string& control = "");  // what the Push's buttons do and how they light
  frame::AppFrame& frame() { return fFr; }
  std::function<bool()> padsShown;  // the keyboard piano is open and shows the Push itself: no second window by itself

 private:
  class Clock;
  frame::AppFrame& fFr;
  ui::Window& fWin;
  std::unique_ptr<Clock> fClock;
  std::unique_ptr<Hub> fHub;
  int fObs = 0;
  bool fHadPush = false;
};

}  // namespace fn::ctl
