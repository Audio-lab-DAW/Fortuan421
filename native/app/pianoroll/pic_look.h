// Fortuan Native (task WLP stream 5): the round floating bar of the editors inside clips, in the web app's look
// (pic.css / #wzBar): dark rounded bar, pill buttons, amber "on" state, small line icons. Used by the note editor inside
// MIDI clips (pianoroll/in_clip.cpp) and the warp bar of audio clips (arrange/warp_bar.cpp).
#pragma once
#include <functional>
#include <algorithm>
#include <string>
#include <vector>

#include "arrange/draw_util.h"
#include "core/ui/widgets.h"
#include "include/core/SkPath.h"
#include "yoga/Yoga.h"

namespace fn::ui {

// the page's #pr.pic>.prbar colours
inline constexpr SkColor kBarBg = 0xf01a1f30, kBarEdge = 0x24ffffff, kPillInk = 0xffcfd6e6, kPillBg = 0x0dffffff, kPillEdge = 0x14ffffff,
                  kOnInk = 0xffffe39a, kOnBg = 0x33ffd35a, kOnEdge = 0x99ffd35a, kAmber = 0xffffd35a;

enum class Ic { None, Select, Pencil, Brush, Velocity, Eraser, Scissors, Mute, Hand, Phones, Magnet, Lock, Chord, Bars, Quantize, Dots,
                Link, Ghost, Mic, Note, Close, Window, Zoom, Speaker, Fold, Down, Loop, Keys, Mirror, Reverse, Legato, Longer, Shorter, Glide };

SkPaint picStroke(SkColor c, float w = 1.4f);
// a small line icon in a 14 x 14 box around (cx, cy)
void picIcon(SkCanvas* c, Ic ic, float cx, float cy, SkColor ink);

// a pill of the round bar: an icon, a text, or both; `drop` adds the drop-down chevron
class PicPill : public Button {
 public:
  PicPill(Ic ic, std::string text, bool drop, std::function<void()> click) : Button(std::move(text), std::move(click)), fIc(ic), fDrop(drop) {
    YGNodeStyleSetMinHeight(node(), 22);
    height(22);
    const bool hasText = !fLabel->text().empty();
    padding(0, 0);
    padL = ic != Ic::None ? (hasText ? 24.f : 0.f) : 9.f;
    padR = hasText ? (drop ? 18.f : 9.f) : 0.f;
    YGNodeStyleSetPadding(node(), YGEdgeLeft, padL);
    YGNodeStyleSetPadding(node(), YGEdgeRight, padR);
    if (!hasText) { width(24); fLabel->setHidden(true); }
    fLabel->colorFn = [this](const Theme& t) { return !enabled() ? t.dis : fOn ? pageC(kOnInk) : danger ? pageC(0xffffd9d9) : pageC(kPillInk); };
  }
  bool danger = false;
  float padL = 0, padR = 0;
  float minW = 0;  // a text that changes while a slider moves: the bar keeps its places
  float wantW() { return fLabel->hidden() ? 24.f : std::max(minW, padL + fLabel->measure(1e4f, false, 1e4f, false).width() + padR); }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect b = bounds().makeInset(0.5f, 0.5f);
    SkColor bg = fOn ? pageC(kOnBg) : pageC(kPillBg), edge = fOn ? pageC(kOnEdge) : pageC(kPillEdge);
    if (hovered() && enabled()) bg = danger ? pageC(0x40ff5a5a) : fOn ? pageC(0x47ffd35a) : pageC(0x1cffffff);
    if (hovered() && danger) edge = pageC(0x99ff7878);
    if (fPressed && hovered()) bg = pageC(0x2effffff);
    c->drawRoundRect(b, 11, 11, fillP(bg));
    c->drawRoundRect(b, 11, 11, picStroke(edge, 1));
    const SkColor ink = !enabled() ? x.th.dis : fOn ? pageC(kOnInk) : danger ? pageC(0xffffd9d9) : pageC(kPillInk);
    if (fIc != Ic::None) picIcon(c, fIc, fLabel->hidden() ? b.centerX() : b.left() + 12, b.centerY(), ink);
    if (fDrop) {
      SkPath v;
      const float vx = b.right() - 10, vy = b.centerY();
      v.moveTo(vx - 3, vy - 1.5f); v.lineTo(vx, vy + 1.5f); v.lineTo(vx + 3, vy - 1.5f);
      c->drawPath(v, picStroke(withAlpha(ink, 0.8f), 1.3f));
    }
  }

 protected:
  Ic fIc;
  bool fDrop;
};

class PicSep : public View {
 public:
  PicSep() { width(1); height(16); margin(0); YGNodeStyleSetMargin(node(), YGEdgeHorizontal, 3); }
  void paint(SkCanvas* c, const Ctx&) override { c->drawRect(bounds(), fillP(pageC(0x1fffffff))); }
  bool hitSelf(SkPoint) const override { return false; }
};

// the round bar itself (the page's .prbar under #pr.pic)
class PicBar : public View {
 public:
  PicBar() { row().alignItems(1).gap(4).padding(4, 6); }
  bool flat = false;  // it stands in a window: a sunk-in strip of the window, no shadow of its own
  void paint(SkCanvas* c, const Ctx&) override {
    const SkRect b = bounds().makeInset(0.5f, 0.5f);
    if (flat) {
      c->drawRoundRect(b, 15, 15, fillP(pageC(0x38000000)));
      c->drawRoundRect(b, 15, 15, picStroke(pageC(0x12ffffff), 1));
      return;
    }
    SkPaint sh = fillP(0x59000000);
    c->drawRoundRect(b.makeOffset(0, 3).makeOutset(1, 1), 17, 17, sh);
    c->drawRoundRect(b, 16, 16, fillP(pageC(kBarBg)));
    c->drawRoundRect(b, 16, 16, picStroke(pageC(kBarEdge), 1));
  }
};


// the round bar's width from its pills and separators (the bar lays out with Yoga too; this is for placing it first)
inline float picBarWidth(const std::vector<PicPill*>& pills, int seps) {
  float w = 12 + 7.f * seps;
  int n = seps;
  for (PicPill* p : pills) if (!p->hidden()) { w += p->wantW(); ++n; }
  return w + 4.f * std::max(0, n - 1) + 1;
}

}  // namespace fn::ui
