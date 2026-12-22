// Fortuan Native: what the rows of Settings > Audio do beside the listening stage: the lists of outputs and inputs, the pair
// of outputs, the read-outs under "Running now", the test tone, the measured recording delay, "Stop all sound" and
// "Restart the audio engine". It also follows the computer when its default output changes. No own timer: the read-outs
// are asked for while the page is open, everything else when a row changes or the engine says something.
#pragma once
#include <functional>
#include <string>
#include <vector>

namespace fn {
namespace ui { class ArrangeScreen; class Window; }
namespace frame { class AppFrame; }

class SoundPage {
 public:
  SoundPage(ui::ArrangeScreen& a, frame::AppFrame& f, ui::Window& w, std::function<void(bool say)> openOutput);
  ~SoundPage();
  void changed(const std::string& id);  // a row has a new value
  void findDevices(bool say);
  void panic();
  void restart();
  void toneOn(bool on);
  void measure();
  bool tone() const { return fTone; }
  bool measuring() const { return fMeasuring; }

 private:
  struct Now { bool known = false, open = false; std::string device, wire; double rate = 0, songRate = 0, latency = 0; int buffer = 0, outs = 2, first = 1; long long drops = 0; };
  void event(const std::string& line);
  void askNow(std::function<void()> then = {});
  void sendTone();
  void setLive();
  void command(const char* id, const char* title, const char* keywords, std::function<void()> run);
  std::string measureHint() const;
  ui::ArrangeScreen& fArr;
  frame::AppFrame& fFrame;
  ui::Window& fUi;
  std::function<void(bool)> fOpen;
  std::vector<std::string> fLive;  // the ids of settingLive() that point here
  Now fNow;
  bool fTone = false, fMeasuring = false, fAsking = false, fHeard = false;
  double fExtra = 0, fAskT = -1, fFollowT = -10;
  std::string fMeasured, fTrouble, fDefaultName;
};

}  // namespace fn
