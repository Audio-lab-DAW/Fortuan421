// Fortuan Native: the parts only the Generate window has (Ilja's picks of 26 Dec 2026: LY2 KD2 DR1 CT3 TK1 PC0 BT3).
//   Drop      a drop-down: its name at the left, what is chosen at the right, an arrow
//   Tick      a button with its name and a tick box
//   StepRow   one round of steps: click one to set it by hand, drag to set several
//   LayerRow  the row of one drum: a press on it picks it for the settings of one drum
//   BusyPad   calm to busy, tight to loose, with one hand
//   Ends      a slider with two ends, for a range
// Painted on changes only, no timers (docs/perf/cpu-rules.md).
#pragma once
#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

#include "core/safe_text.h"
#include "core/text.h"
#include "core/ui/widgets.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "yoga/Yoga.h"

namespace fn::ai::parts {
using ui::Ctx;
using ui::Label;
using ui::Theme;
using ui::View;

inline SkPaint ink(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
inline SkColor well(const Theme& t) { return t.light ? ui::shade(t.line, -0.06f) : t.display; }  // as a slider's
inline void say(SkCanvas* c, const Ctx& x, const std::string& s, float px, float base, SkColor col) {
  SkFont f = x.text.ui();
  f.setSize(11.5f);
  utf8::draw(c, s, px, base, f, ink(col));
}
inline float wide(const Ctx& x, const std::string& s) { SkFont f = x.text.ui(); f.setSize(11.5f); return utf8::width(f, s); }

class Drop : public ui::Button {
 public:
  Drop(std::string name, std::function<void()> click) : Button("", std::move(click)), fName(std::move(name)) {
    justify(3).gap(8).padding(3, 9);
    YGNodeStyleSetPadding(node(), YGEdgeRight, 24);
    YGNodeStyleSetMinHeight(node(), 24);
    Label* n = add<Label>(fName, 2, Label::Lab);
    n->oneLine().shrink(0);
    orderChildren({n, fLabel});
    fLabel->shrink(1);
  }
  std::string describe() const override { return fName + ": " + fLabel->text(); }
  void paintOver(SkCanvas* c, const Ctx& x) override {
    const float ax = bounds().right() - 13, ay = bounds().centerY();
    SkPathBuilder p;
    p.moveTo(ax - 3.6f, ay - 1.8f).lineTo(ax, ay + 1.8f).lineTo(ax + 3.6f, ay - 1.8f);
    SkPaint s = ink(enabled() ? x.th.lab : x.th.dis);
    s.setStyle(SkPaint::kStroke_Style);
    s.setStrokeWidth(1.5f);
    c->drawPath(p.detach(), s);
  }

 private:
  std::string fName;
};

class Tick : public ui::Button {
 public:
  Tick(std::string name, std::function<void(bool)> change) : Button(std::move(name)) {
    justify(3).padding(3, 9);
    YGNodeStyleSetPadding(node(), YGEdgeRight, 31);
    YGNodeStyleSetMinHeight(node(), 24);
    onClick = [this, change] { set(!fTicked); change(fTicked); };
  }
  void set(bool on) { if (on != fTicked) { fTicked = on; invalidate(); } }
  bool ticked() const { return fTicked; }
  void paintOver(SkCanvas* c, const Ctx& x) override {
    const float s = ui::Toggle::kSide;
    ui::drawTick(c, x.th, SkRect::MakeXYWH(std::round(bounds().right() - 9 - s), std::round(bounds().centerY() - s / 2), s, s), fTicked ? 1.f : 0.f, hovered() && enabled());
  }

 private:
  bool fTicked = false;
};

class StepRow : public View {
 public:
  explicit StepRow(std::function<void(int, bool)> set) : fSet(std::move(set)) {
    height(22);
    cursor = fn::Cursor::Point;
  }
  // perBeat: how many steps make a beat, every second beat has a lighter ground
  void show(std::vector<bool> v, double perBeat, bool on) {
    if (v == fV && perBeat == fPer && on == fOn) return;
    fV = std::move(v);
    fPer = perBeat;
    fOn = on;
    invalidate();
  }
  const std::vector<bool>& steps() const { return fV; }
  void paint(SkCanvas* c, const Ctx& x) override {
    if (fV.empty()) return;
    const Theme& t = x.th;
    const float w = bounds().width() / (float)fV.size(), q = ui::ctlCorner(3), in = fV.size() > 20 ? .5f : 1;
    for (size_t i = 0; i < fV.size(); ++i) {
      const bool odd = fPer > 0 && (int)std::floor((double)i / fPer + 1e-6) % 2;
      SkColor col = fV[i] ? (fOn ? t.accent : ui::mix(t.accent, well(t), .35f)) : odd ? ui::mix(t.ink, well(t), .07f) : well(t);
      if ((int)i == fHot) col = ui::mix(t.ink, col, .16f);
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH((float)i * w + in, 1, w - 2 * in, bounds().height() - 2), q, q), ink(col));
    }
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    const int n = (int)fV.size();
    if (!n) return false;
    const int at = std::clamp((int)std::floor(p.x() / std::max(1.f, bounds().width()) * (float)n), 0, n - 1);
    if (e.kind == PointerEvent::Move) {
      if (fDrag) { if (fV[(size_t)at] != fTo) fSet(at, fTo); }
      hot(at);
      return fDrag;
    }
    if (e.kind == PointerEvent::Down && e.button == 0) {
      fDrag = true;
      fTo = !fV[(size_t)at];
      fSet(at, fTo);
      return true;
    }
    if (e.kind == PointerEvent::Up && fDrag) { fDrag = false; return true; }
    return false;
  }
  void hoverChanged() override { if (!hovered()) hot(-1); }
  std::string hintAt(SkPoint) const override { return "Click a step: on or off · Drag: several"; }
  std::string describe() const override { return "steps"; }

 private:
  void hot(int i) { if (i != fHot) { fHot = i; invalidate(); } }
  std::function<void(int, bool)> fSet;
  std::vector<bool> fV;
  double fPer = 4;
  bool fOn = true, fDrag = false, fTo = false;
  int fHot = -1;
};

class LayerRow : public View {
 public:
  explicit LayerRow(std::function<void()> pick) : fPick(std::move(pick)) { row().alignItems(1).gap(8).padding(2, 6); }
  void setPicked(bool on) { if (on != fPicked) { fPicked = on; invalidate(); } }
  bool picked() const { return fPicked; }
  void paint(SkCanvas* c, const Ctx& x) override {
    if (!fPicked && !hovered()) return;
    const float q = ui::ctlCorner(3);
    c->drawRRect(SkRRect::MakeRectXY(bounds(), q, q), ink(ui::quietFace(x.th, fPicked)));
  }
  void hoverChanged() override { invalidate(); }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Down && e.button == 0) { fPick(); return true; }
    return e.kind == PointerEvent::Up;
  }

 private:
  std::function<void()> fPick;
  bool fPicked = false;
};

class BusyPad : public View {
 public:
  explicit BusyPad(std::function<void(float, float)> move) : fMove(std::move(move)) {
    height(92);
    cursor = fn::Cursor::Cross;
  }
  void show(float x, float y) { if (!fDrag && (x != fX || y != fY)) { fX = x; fY = y; invalidate(); } }
  float restX = .5f, restY = 0;  // where a double-click puts it
  bool held() const { return fDrag; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& t = x.th;
    const SkRect b = bounds();
    const float q = ui::ctlCorner(3);
    c->drawRRect(SkRRect::MakeRectXY(b, q, q), ink(well(t)));
    const SkPaint line = ink(ui::withAlpha(t.ink, .1f));
    c->drawRect(SkRect::MakeXYWH(std::round(b.centerX()), b.top(), 1, b.height()), line);
    c->drawRect(SkRect::MakeXYWH(b.left(), std::round(b.centerY()), b.width(), 1), line);
    say(c, x, "Calm", 8, b.bottom() - 9, t.lab);
    say(c, x, "Busy", b.right() - 8 - wide(x, "Busy"), b.bottom() - 9, t.lab);
    say(c, x, "Loose", 8, 17, t.lab);
    const SkPoint d = dot();
    if (fDrag) {
      const SkPaint a = ink(ui::withAlpha(t.accent, .45f));
      c->drawRect(SkRect::MakeXYWH(d.x() - .5f, b.top(), 1, b.height()), a);
      c->drawRect(SkRect::MakeXYWH(b.left(), d.y() - .5f, b.width(), 1), a);
    }
    c->drawCircle(d, hovered() || fDrag ? 6.5f : 5.5f, ink(enabled() ? t.accent : t.dis));
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down && e.button == 0) {
      if (e.clicks >= 2) { to(restX, restY); return true; }
      fDrag = true;
      follow(p);
      return true;
    }
    if (!fDrag) return false;
    if (e.kind == PointerEvent::Move) follow(p);
    if (e.kind == PointerEvent::Up) { fDrag = false; invalidate(); }
    return true;
  }
  bool key(const KeyEvent& e) override {
    const float k = e.mods & kShift ? .01f : .05f;
    const float dx = e.key == Key::Right ? k : e.key == Key::Left ? -k : 0, dy = e.key == Key::Up ? k : e.key == Key::Down ? -k : 0;
    if (!dx && !dy) return false;
    to(fX + dx, fY + dy);
    return true;
  }
  bool canFocus() const override { return true; }
  void hoverChanged() override { invalidate(); }
  std::string hintAt(SkPoint) const override { return "Right: busier · Up: looser timing · Double-click: as the style plays it"; }
  std::string describe() const override { return "Busy and loose"; }

 private:
  static constexpr float kIn = 8;
  SkPoint dot() const { return {kIn + fX * (bounds().width() - 2 * kIn), bounds().height() - kIn - fY * (bounds().height() - 2 * kIn)}; }
  void follow(SkPoint p) { to((p.x() - kIn) / std::max(1.f, bounds().width() - 2 * kIn), (bounds().height() - kIn - p.y()) / std::max(1.f, bounds().height() - 2 * kIn)); }
  void to(float x, float y) {
    x = std::clamp(x, 0.f, 1.f);
    y = std::clamp(y, 0.f, 1.f);
    if (x == fX && y == fY) return;
    fX = x;
    fY = y;
    invalidate();
    fMove(fX, fY);
  }
  std::function<void(float, float)> fMove;
  float fX = .5f, fY = 0;
  bool fDrag = false;
};

class Ends : public View {
 public:
  Ends(std::string name, std::function<void(float, float)> move) : fName(std::move(name)), fMove(std::move(move)) {
    height(24);
    cursor = fn::Cursor::SizeH;
  }
  void show(float lo, float hi, std::string read) {
    if (lo == fLo && hi == fHi && read == fRead) return;
    fLo = lo;
    fHi = hi;
    fRead = std::move(read);
    invalidate();
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& t = x.th;
    const SkRect b = bounds();
    const float q = ui::ctlCorner(3);
    const bool hot = hovered() || fEnd;
    c->save();
    c->clipRRect(SkRRect::MakeRectXY(b, q, q), true);
    c->drawRect(b, ink(well(t)));
    const float l = b.width() * fLo, r = b.width() * fHi;
    c->drawRect(SkRect::MakeLTRB(l, 0, std::max(l + 2, r), b.bottom()), ink(ui::mix(t.accent, well(t), hot ? .44f : .34f)));
    if (hot) for (float e : {l, r}) c->drawRect(SkRect::MakeXYWH(std::clamp(e - .75f, 0.f, b.width() - 1.5f), 0, 1.5f, b.bottom()), ink(t.ink));
    c->restore();
    const float base = b.centerY() + 4.1f;
    say(c, x, fName, 8, base, t.ink);
    say(c, x, fRead, b.right() - 8 - wide(x, fRead), base, t.ink);
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    const float f = std::clamp(p.x() / std::max(1.f, bounds().width()), 0.f, 1.f);
    if (e.kind == PointerEvent::Down && e.button == 0) {
      fEnd = std::fabs(f - fLo) <= std::fabs(f - fHi) ? 1 : 2;  // the end that is closer
      fMove(fEnd == 1 ? f : fLo, fEnd == 2 ? f : fHi);
      return true;
    }
    if (!fEnd) return false;
    if (e.kind == PointerEvent::Move) fMove(fEnd == 1 ? f : fLo, fEnd == 2 ? f : fHi);
    if (e.kind == PointerEvent::Up) { fEnd = 0; invalidate(); }
    return true;
  }
  bool key(const KeyEvent& e) override {  // both ends together, a note at a time
    const float d = e.key == Key::Right || e.key == Key::Up ? step : e.key == Key::Left || e.key == Key::Down ? -step : 0;
    if (!d || fLo + d < -1e-4f || fHi + d > 1 + 1e-4f) return d != 0;
    fMove(fLo + d, fHi + d);
    return true;
  }
  float step = .02f;
  bool canFocus() const override { return true; }
  void hoverChanged() override { invalidate(); }
  std::string hintAt(SkPoint) const override { return "Drag an end · Arrow keys: move both"; }
  std::string describe() const override { return fName; }

 private:
  std::string fName, fRead;
  std::function<void(float, float)> fMove;
  float fLo = 0, fHi = 1;
  int fEnd = 0;
};
}  // namespace fn::ai::parts
