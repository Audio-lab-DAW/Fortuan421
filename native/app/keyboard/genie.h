// Fortuan Native: a window that is sucked into its button when it is hidden and flows out of it when it comes back (Ilja,
// 6 Dec 2026: "like it's getting sucked inside of the button"; the button gets a little brighter as it arrives and settles).
// It draws a picture of the window, bent like a funnel, as an overlay: nothing under it is painted again.
#pragma once
#include "core/ui/view.h"
#include "include/core/SkImage.h"
#include "include/core/SkPicture.h"

namespace fn::ui {

class Genie : public View {
 public:
  struct Times { double in, out, settle; };
  Genie(Times t = {kIn, kOut, kSettle});
  static constexpr double kIn = 0.56, kOut = 0.48, kSettle = 0.26;  // seconds: into the button, out of it, the button's light after
  // `win` keeps its place in the tree; while it flows out it is invisible (alpha 0) and takes presses already
  void start(View* win, sk_sp<SkPicture> pic, SkRect from, SkRect button, bool in);
  bool stop();  // true = one was running
  bool running() const { return fPic != nullptr; }
  static SkPoint at(const SkRect& from, const SkRect& button, float u, float v, float t);  // where a point (0..1) of the window is at t (0..1)
  static float glow(float sec, bool in, float inLen = (float)kIn, float settle = (float)kSettle);  // the button's light, 0..1
  void paintOverlay(SkCanvas* c, const Ctx& x) override;
  bool tick(double now) override;
  bool hitSelf(SkPoint) const override { return false; }
  void covers(std::vector<SkRRect>&) const override {}  // hides no moving line
  std::string describe() const override { return "genie"; }

 private:
  void stands();
  Times fTimes;
  View* fWin2 = nullptr;
  sk_sp<SkPicture> fPic;
  sk_sp<SkImage> fImg;
  SkRect fFrom = SkRect::MakeEmpty(), fTo = SkRect::MakeEmpty();
  bool fIn = true;
  double fT0 = -1;
  float fSec = 0;
};

}  // namespace fn::ui
