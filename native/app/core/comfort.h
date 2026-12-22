// Fortuan Native (task EASE): Settings > Look > Easy on the eyes: Night (brightness and warmth of the whole picture), OLED care
// (dim when nothing happens) and Focus (only the arrangement, the transport and the Map). All off by default.
// Night and the dimming are one colour filter on the frame's last copy to the screen (Window::setVeil): nothing is painted
// again and there is no extra pass. Waiting costs no frames: the platform calls back once (Host::callLater).
#pragma once
#include <functional>
#include <string>

#include "include/core/SkColorFilter.h"

namespace fn {
class AppCore;

class Comfort {
 public:
  explicit Comfort(AppCore& app);
  void apply(const std::string& id = "");  // a setting changed ("" = all of them)
  void input();        // any key, click, move or scroll: the picture is bright again
  void later();        // the time asked for with callLater is over
  void frame();        // once per frame: playing ends the dimming too
  bool night() const;  // Night is on and it is its time of day
  bool idle() const { return fIdle; }
  bool focus() const { return fFocus; }
  void setFocus(bool on);

  std::function<double()> clock;    // seconds that always run on (tests set their own)
  std::function<int()> minuteOfDay;  // local time, 0..1439

  // the picture's filter: bright 0..1, warm 0..1; null = as it is
  static sk_sp<SkColorFilter> filter(float bright, float warm);

 private:
  class Fade;
  void aim(double seconds);  // the filter goes where it belongs now
  void show(float bright, float warm);
  void arm();
  bool busy() const;

  AppCore& fA;
  Fade* fFade = nullptr;
  bool fIdle = false, fFocus = false;
  double fLast = 0, fArmed = -1;  // the last input; when the platform calls back
  float fBright = 1, fWarm = 0;   // shown now
};

}  // namespace fn
