// Fortuan Native: the one control of the Automation editor (arrange/auto_editor.h). A tile is a small picture of what it does to
// a line, and under it a control that shows at a glance how it is moved (Ilja's pick of 26 Dec 2026): a track with a handle, a
// small dial, or a bar that fills with the name and the value inside. At rest the picture is grey and says "off"; moved, the change
// is drawn in the accent over the line as it was. It is dragged from where it stands (nothing jumps to the pointer), slowly near
// its rest and faster further out, and it holds a little at round values. Shift: ten times finer. Double-click: back to rest.
// A click on the value types it (core/ui/type_value.h). A tile that does one thing at a click is drawn as a button.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/widgets.h"

namespace fn::ui {

class AutoTile : public View {
 public:
  static constexpr float kW = 86, kH = 66, kSmall = 58, kLow = 53;  // kLow: under a group's name (setLow)
  struct Way {                       // from the hand to the value
    double lo = 0, hi = 1, rest = 0;
    double power = 1;                // over 1: finer near the rest
    std::vector<double> holds;       // round values it holds at a little, also what its right-click menu offers
    std::vector<double> steps;       // only these values, from left to right (then the others count for nothing)
  };
  AutoTile(std::string name, std::string tip, Way way, double* value);
  // a tile that is on or off, or does one thing at each click
  AutoTile(std::string name, std::string tip, std::function<bool()> on, std::function<void()> click);

  std::function<std::string(double)> say;             // the value in words
  std::function<void()> onChange, onDone;             // the value moved; the hand let go
  // the picture: values 0..1 from left to right, as the line was and as it is with this control (was may stay empty)
  std::function<void(std::vector<float>& was, std::vector<float>& now)> picture;
  bool dots = false;                                  // the picture shows `now` as dots with lines between them
  bool always = false;                                // it has no rest: never drawn as off
  bool tells = false;                                 // at rest it says its value, not "off"
  // what stands under the picture. Auto: a dial where the rest lies between the two ends, else a bar that fills
  enum Look { Auto, Handle, Turn, Bar };
  Look look = Auto;
  bool turned = false;                                // the dial the other way round: to the right the value goes down
  Look shown() const { return look != Auto ? look : fWay.steps.empty() && fWay.rest > fWay.lo && fWay.rest < fWay.hi ? Turn : Bar; }
  SkRect control() const;
  void setLow() { fUp = kH - kLow; height(kLow); }     // a lower picture, so that a name fits over it in the same height                             // the handle's track, the dial or the bar, in its own points

  // a span: two values, dragged up and down in the picture (the top, the bottom, or both by the middle)
  double* low = nullptr;                              // then `value` is the top one

  double value() const { return fV ? *fV : 0; }
  bool off() const;
  void set(double v);                                 // as the hand does: calls onChange when it is another value
  void setWay(Way w) { fWay = std::move(w); refresh(); }
  void refresh();                                     // the value or what the picture shows changed
  double place(double v) const;                       // -1..1 (0..1 when the rest is at one end), 0 = its rest
  double at(double place) const;
  const std::string& name() const { return fName; }
  bool held() const { return fHeld; }

  bool canFocus() const override { return true; }
  std::string describe() const override { return fName; }
  std::string hintAt(SkPoint) const override;
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool key(const KeyEvent& e) override;

 private:
  SkRect well() const { return SkRect::MakeWH(bounds().width(), low ? 40 : fClick ? 34 : 26 - fUp); }
  bool two() const { return fWay.steps.empty() && fWay.rest > fWay.lo && fWay.rest < fWay.hi; }
  float where() const;                                // 0..1 along the control, from its left or lowest end
  int spanPart(float y) const;                        // 1 the top, 2 the bottom, 3 both
  void drag(double by);
  double place01(double p) const { return !fWay.steps.empty() || fWay.rest <= fWay.lo ? p : fWay.rest >= fWay.hi ? p - 1 : p * 2 - 1; }  // its whole travel as 0..1
  void done() { if (onDone) onDone(); }
  std::string fName;
  Way fWay;
  double* fV = nullptr;
  std::function<bool()> fOn;
  std::function<void()> fClick;
  SkRect number() const;
  void type();                                        // a click on its value
  bool fHeld = false, fMoved = false, fOnNumber = false;
  double fP = 0, fHi0 = 0, fLo0 = 0;                  // the place of the hand, which goes on where the value holds
  int fPart = 0;
  SkPoint fAt{0, 0};
  std::vector<float> fWas, fNow;
  bool fDrawn = false;
  float fUp = 0;                                      // how much lower its picture is
};

}  // namespace fn::ui
