// Fortuan Native: what a Morph pad shows (song/morph.h): its dots, each with a colour, the pad tinted by how much each of them counts at
// that place, and the finger. Drag anywhere: the finger; drag a dot: its place; double-click: what sounds now becomes a dot there.
// It is drawn when something changes, and while a lane or a modulator moves the finger.
#pragma once
#include <functional>
#include <string>

#include "core/ui/widgets.h"
#include "include/core/SkImage.h"
#include "song/morph.h"

namespace fn::dev {

SkColor morphColor(int dot);

class MorphField : public ui::View {
 public:
  explicit MorphField(float h = 160);
  static float widthFor(float h) { return h * 1.5f; }
  void setMod(const fm::Value& m);
  void setFinger(double x, double y);           // where it is heard now
  SkPoint finger() const { return {(float)fX, (float)fY}; }
  std::function<void(double x, double y, int phase)> onFinger;     // phase 0 press, 1 moves, 2 let go
  std::function<void(int dot, double x, double y)> onDot;          // a dot is moved
  std::function<void(int dot, double x, double y, double fx, double fy)> onKeep;  // dot -1: a new one there; fx, fy: where the finger was heard
  std::function<void(int dot, SkPoint at)> onMenu;                 // right click; -1 = beside the dots
  uint64_t drawn = 0;
  SkPoint toView(double x, double y) const;     // a place on the pad, 0..1, y upwards
  void toPad(SkPoint p, double& x, double& y) const;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;
  void hoverChanged() override;
  std::string describe() const override { return "morph pad"; }

 private:
  int hit(SkPoint p) const;
  float fH;
  fm::Value fMod;
  al::morph::Pad fPad;
  sk_sp<SkImage> fTint;                         // the colours between the dots, made again when a dot moves
  double fX = .5, fY = .5, fWasX = .5, fWasY = .5;  // fWas: before the last press
  int fHand = -1, fOver = -1;                   // the dot in the hand
  bool fDrag = false, fMoved = false;
};

// a small still of it for a slot
void drawMorphMini(SkCanvas* c, const SkRect& r, const fm::Value& mod, SkColor col, float alpha);

}  // namespace fn::dev
