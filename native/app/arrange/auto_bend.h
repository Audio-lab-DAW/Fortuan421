// Fortuan Native: the Bend band of the Automation editor. It lies right under the line it bends, on the same time, and is worked
// like an equalizer: a click on it makes a dot, a dot is pulled up or down and moved along; the wheel, or its two small marks,
// make it wider or narrower; a right-click says what kind it is (a hill, a spike, all before or after it, bigger or smaller
// moves); a double-click takes it away. The sum of all dots is drawn as one line. The sums are in auto_shapes.cpp.
#pragma once
#include "arrange/auto_shapes.h"
#include "core/ui/widgets.h"

namespace fn::ui {

class AutoEditor;

class BendBand : public View {
 public:
  static constexpr float kH = 56;
  static constexpr size_t kMost = 8;
  explicit BendBand(AutoEditor* e);
  bool canFocus() const override { return true; }
  std::string describe() const override { return "Bend band"; }
  std::string hintAt(SkPoint p) const override;
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  bool key(const KeyEvent& e) override;
  int picked() const { return fPick; }
  SkPoint spot(size_t i) const;             // where a dot is drawn
  void menu(int dot, SkPoint at);           // at: in window points

 private:
  std::vector<AutoBend>& all() const;
  float xOf(double u) const;                // 0..1 of the range -> its own points
  double uOf(float x) const;
  float yOf(double amt) const { return 5 + float(1 - amt) / 2 * (kH - 10); }
  double amtOf(float y) const { return std::clamp(1.0 - (y - 5) / (kH - 10) * 2, -1.0, 1.0); }
  int hit(SkPoint p, int* side) const;      // side: -1 / 1 = the mark of its width on that side, 0 = the dot
  void moved(bool done);
  void take(int i);
  AutoEditor* fE;
  int fPick = -1, fSide = 0;
  bool fHeld = false;
};

}  // namespace fn::ui
