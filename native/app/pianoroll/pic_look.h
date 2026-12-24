// Fortuan Native (task WLP stream 5): the floating bar of the editors inside clips, in the web app's look (pic.css / #wzBar):
// dark rounded bar, pill buttons, amber "on" state, small line icons. In the flat look (docs/native-ui/design-language.md) the
// bar is a solid panel and its pills are the app's usual keys, the accent while on. Used by the bars of sound clips
// (arrange/warp_bar.cpp, arrange/audio_bar.cpp, rest/pitch_bar.cpp, rest/clip_modes.cpp); the note editor's keys derive from PicPill.
#pragma once
#include <functional>
#include <algorithm>
#include <string>
#include <vector>

#include "arrange/draw_util.h"
#include "core/ui/materials.h"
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
    glows = false;
    outset = 2;  // the light a key beside it throws on its edge
    fLabel->colorFn = [this](const Theme& t) {
      if (!enabled()) return t.dis;
      if (t.flat) return fOn || (danger && hovered()) ? t.onAccent : t.btnInk;
      return fOn ? pageC(kOnInk) : danger ? pageC(0xffffd9d9) : pageC(kPillInk);
    };
  }
  bool danger = false;
  float padL = 0, padR = 0;
  float minW = 0;  // a text that changes while a slider moves: the bar keeps its places
  float wantW() { return fLabel->hidden() ? 24.f : std::max(minW, padL + fLabel->measure(1e4f, false, 1e4f, false).width() + padR); }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect b = bounds().makeInset(0.5f, 0.5f);
    if (x.th.flat) {
      Lit light(this, c, x);
      if (fOn && enabled()) light.lamp(bounds(), x.th.onTop);
      light.ready();
      light.button(bounds(), keyFace(x.th));
    } else {
      SkColor bg = fOn ? pageC(kOnBg) : pageC(kPillBg), edge = fOn ? pageC(kOnEdge) : pageC(kPillEdge);
      if (hovered() && enabled()) bg = danger ? pageC(0x40ff5a5a) : fOn ? pageC(0x47ffd35a) : pageC(0x1cffffff);
      if (hovered() && danger) edge = pageC(0x99ff7878);
      if (fPressed && hovered()) bg = pageC(0x2effffff);
      c->drawRoundRect(b, 11, 11, fillP(bg));
      c->drawRoundRect(b, 11, 11, picStroke(edge, 1));
    }
    const SkColor ink = fLabel->colorFn(x.th);
    if (fIc != Ic::None) picIcon(c, fIc, fLabel->hidden() ? b.centerX() : b.left() + 12, b.centerY(), ink);
    if (fDrop) {
      SkPath v;
      const float vx = b.right() - 10, vy = b.centerY();
      v.moveTo(vx - 3, vy - 1.5f); v.lineTo(vx, vy + 1.5f); v.lineTo(vx + 3, vy - 1.5f);
      c->drawPath(v, picStroke(withAlpha(ink, 0.8f), 1.3f));
    }
  }

 protected:
  // the plain key: the accent while on, the record red under the pointer on one that closes or takes away
  Face keyFace(const Theme& th) const {
    const bool hot = hovered() && enabled(), warn = danger && hot;
    Face f{fOn || warn, hot, fPressed && hovered(), !enabled()};
    if (warn) f.onColor = mix(th.rec, th.btnBot, 0.6f);
    return f;
  }
  Ic fIc;
  bool fDrop;
};

class PicSep : public View {
 public:
  PicSep() { width(1); height(16); margin(0); YGNodeStyleSetMargin(node(), YGEdgeHorizontal, 3); }
  void paint(SkCanvas* c, const Ctx&) override { c->drawRect(bounds(), fillP(cardEdge(pageC(0x1fffffff)))); }
  bool hitSelf(SkPoint) const override { return false; }
};

// the bar itself behind its keys: round with a dark edge under it, in the flat look a solid panel in one thin line
inline void paintPicBar(SkCanvas* c, const SkRect& all) {
  const SkRect b = all.makeInset(0.5f, 0.5f);
  const float r = cardCorner(16);
  if (!flatLook()) c->drawRoundRect(b.makeOffset(0, 3).makeOutset(1, 1), 17, 17, fillP(0x59000000));
  c->drawRoundRect(b, r, r, fillP(cardBody(kBarBg)));
  c->drawRoundRect(b, r, r, picStroke(winEdge(kBarEdge), 1));
}

// the round bar's width from its pills and separators (the bar lays out with Yoga too; this is for placing it first)
inline float picBarWidth(const std::vector<PicPill*>& pills, int seps) {
  float w = 12 + 7.f * seps;
  int n = seps;
  for (PicPill* p : pills) if (!p->hidden()) { w += p->wantW(); ++n; }
  return w + 4.f * std::max(0, n - 1) + 1;
}

}  // namespace fn::ui
