// Fortuan Native (task NUI stage 12): the app's Push window. Mirrors what the Push 1 shows, cell for cell (the 4x68 LCD
// with its bar glyphs, the 64 pads, the button rows, the rate column) from Push1's sent state, and a click on a pad or a
// button goes through the same path as the hardware. Repaints only when the Push's lights or screen changed (Hub::pushPaint).
#pragma once
#include <functional>

#include "core/ui/view.h"

namespace fn::ctl {

class Hub;
class Push1;

class PushView : public ui::View {
 public:
  explicit PushView(Hub& hub);
  ~PushView() override;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint local) override;
  bool scroll(const ScrollEvent& e, SkPoint local) override;  // over the display: the knob above that column
  std::string describe() const override { return "Push 1"; }
  float cornerRadius() const override { return 10; }
  void hubChanged();  // a Push came or went

 private:
  struct Hit { int kind = -1, i = 0; };  // kind 0 pad, 1 button cc, 2 tab, 3 a tab's switch, 4 knob (its column of the display)
  Hit hitAt(SkPoint p) const;
  Push1* push() const;
  Hub& fHub;
  Hit fDown;
  SkPoint fAt{0, 0};  // where the dragged knob's last click was
  float fWheel = 0;
};

// parts of the picture the Push editor shows too
SkColor pushButtonColor(int cc, uint8_t v);
void paintPushScreen(SkCanvas* c, const SkRect& lcd, const Push1* push, const ui::Ctx& x);

// Opens the Push window as a floating layer (once); returns it.
ui::View* openPushWindow(ui::Window& w, Hub& hub);

}  // namespace fn::ctl
