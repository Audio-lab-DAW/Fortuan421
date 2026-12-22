// Fortuan Native (task WLP stream 1): the web app's tab bar, transport bar and Map in the native app (see frame_bars.h).
// Colours and sizes are the page's (8264f85b, measured in the page with Fractals open at 1440 x 900).
#include "arrange/frame_bars.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <unordered_map>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkGradientShader.h"
#include "include/utils/SkParsePath.h"
#include "core/ui/materials.h"
#include "mixer/mixer.h"
#include "yoga/Yoga.h"

namespace fn::ui {

namespace {

// ---------------------------------------------------------------------------------------------- the page's icons
const Icon kSamples{16, {{"M2 8v0M4.4 5.5v5M6.8 3v10M9.2 6v4M11.6 4.5v7M14 7.2v1.6", 1.5f}}};
const Icon kMagnet{16, {{"M4.3 3v5.6a3.7 3.7 0 0 0 7.4 0V3", 3.2f}}};
const Icon kOverlap{16, {{"M3 2.5h5a1.5 1.5 0 0 1 1.5 1.5v4a1.5 1.5 0 0 1-1.5 1.5h-5a1.5 1.5 0 0 1-1.5-1.5v-4a1.5 1.5 0 0 1 1.5-1.5z", 1.2f},
                         {"M8 6.5h5a1.5 1.5 0 0 1 1.5 1.5v4a1.5 1.5 0 0 1-1.5 1.5h-5a1.5 1.5 0 0 1-1.5-1.5v-4a1.5 1.5 0 0 1 1.5-1.5z", 1.2f}}};
const Icon kChevron{10, {{"M2.5 4l2.5 2.5L7.5 4", 1.4f}}};
const Icon kMouseL{10, {{"M5 1h0a4 4 0 0 1 4 4v4a4 4 0 0 1-4 4h0a4 4 0 0 1-4-4V5a4 4 0 0 1 4-4z", 1.1f}, {"M5 1v5H1V5a4 4 0 0 1 4-4z", 0}}};
const Icon kMouseR{10, {{"M5 1h0a4 4 0 0 1 4 4v4a4 4 0 0 1-4 4h0a4 4 0 0 1-4-4V5a4 4 0 0 1 4-4z", 1.1f}, {"M5 1v5h4V5a4 4 0 0 0-4-4z", 0}}};
const Icon kPointer{16, {{"M4 2l8.2 7.2-3.6.4 2.1 4.1-1.7.9-2.1-4.2L4 13z", 0}}};
const Icon kScissors{16, {{"M5 4.5a1.8 1.8 0 1 1-3.6 0a1.8 1.8 0 1 1 3.6 0zM5 11.5a1.8 1.8 0 1 1-3.6 0a1.8 1.8 0 1 1 3.6 0zM4.6 5.6 14 11M4.6 10.4 14 5", 1.4f}}};
const Icon kWarpTool{16, {{"M2 13V3M14 13V3M5 8h6M7 6l-2 2 2 2M9 6l2 2-2 2", 1.4f}}};
const Icon kPitchTool{16, {{"M2 11c2 0 2-6 4-6s2 6 4 6 2-6 4-6", 1.5f}}};
const Icon kMenuTool{16, {{"M3 4h10M3 8h10M3 12h10", 1.4f}}};
const Icon kUndo{16, {{"M5.5 4 2.5 7l3 3", 1.7f}, {"M3 7h6.5a3.5 3.5 0 0 1 0 7H8", 1.7f}}};
const Icon kRedo{16, {{"M10.5 4 13.5 7l-3 3", 1.7f}, {"M13 7H6.5a3.5 3.5 0 0 0 0 7H8", 1.7f}}};
const Icon kTime{16, {{"M2.6 8A5.4 5.4 0 1 0 4.2 4.2", 1.6f}, {"M1.8 2.6v2.6h2.6", 1.6f}, {"M8 5v3.2l2.1 1.4", 1.6f}}};
const Icon kHelp{16, {{"M14.2 8a6.2 6.2 0 1 1-12.4 0a6.2 6.2 0 1 1 12.4 0z", 1.5f}, {"M6.1 6.3a1.9 1.9 0 1 1 2.7 1.7c-.5.3-.8.6-.8 1.2v.3M8 11.6v.1", 1.6f}}};
const Icon kBell{20, {{"M5 14V9a5 5 0 0 1 10 0v5l1.5 2h-13zM8.5 17.5h3", 1.6f}}};
const Icon kAuto{16, {{"M2 12l3.5-5 3 3L14 3", 1.7f}}};
const Icon kArchive{16, {{"M2 3.5h12v3H2zM3 6.5v6.5h10V6.5M6.5 9h3", 1.4f}}};
const Icon kAxolotl{20, {{"M5.3 9.6Q3.5 8.3 3.4 6.1M4.8 11.3Q2.7 10.9 1.7 9.2M5.3 13.2Q3.3 13.9 2 13M14.7 9.6Q16.5 8.3 16.6 6.1M15.2 11.3Q17.3 10.9 18.3 9.2M14.7 13.2Q16.7 13.9 18 13", 1.4f},
                         {"M15.2 11.4a5.2 3.9 0 1 1-10.4 0a5.2 3.9 0 1 1 10.4 0z", 1.6f},
                         {"M8.75 10.9a.85 .85 0 1 1-1.7 0a.85 .85 0 1 1 1.7 0zM12.95 10.9a.85 .85 0 1 1-1.7 0a.85 .85 0 1 1 1.7 0z", 0},
                         {"M8.8 12.9q1.2.7 2.4 0", 1.1f}}};
const Icon kLocL{16, {{"M3 2h2v12H3zM5 2l8 0-8 6z", 0}}};
const Icon kLocR{16, {{"M11 2h2v12h-2zM11 2H3l8 6z", 0}}};
const Icon kHome{16, {{"M3.5 3v10M12.5 3.5 6 8l6.5 4.5z", 1.6f}}};
const Icon kCycle{16, {{"M2.5 12.5h9.2a2.3 2.3 0 0 0 2.3-2.3V7.6a2.3 2.3 0 0 0-2.3-2.3H4.6a2.3 2.3 0 0 0-2.3 2.3v1.6", 1.7f}, {"M9.6 3.2l2.3 2.1-2.3 2.1", 1.7f}}};
const Icon kStop{16, {{"M5 4h6a1 1 0 0 1 1 1v6a1 1 0 0 1-1 1H5a1 1 0 0 1-1-1V5a1 1 0 0 1 1-1z", 1.8f}}};
const Icon kPlay{16, {{"M5 3.4v9.2l7.6-4.6z", 1.6f}}};
const Icon kRec{16, {{"M12.6 8a4.6 4.6 0 1 1-9.2 0a4.6 4.6 0 1 1 9.2 0z", 1.8f}}};
const Icon kCapture{20, {{"M4.2 7.2A6.8 6.8 0 1 1 3.3 11", 1.8f}, {"M2.6 4.4l1.6 2.9 3-1.2", 1.8f}, {"M13.1 10.6a2.9 2.9 0 1 1-5.8 0a2.9 2.9 0 1 1 5.8 0z", 0}}};
const Icon kKeys{20, {{"M3.3 4h13.4a1.8 1.8 0 0 1 1.8 1.8v8.4a1.8 1.8 0 0 1-1.8 1.8H3.3a1.8 1.8 0 0 1-1.8-1.8V5.8A1.8 1.8 0 0 1 3.3 4z", 1.5f},
                      {"M4 6.6h1.8v1.6H4zM6.9 6.6h1.8v1.6H6.9zM9.8 6.6h1.8v1.6H9.8zM12.7 6.6h1.8v1.6h-1.8zM5.4 9.2h1.8v1.6H5.4zM8.3 9.2h1.8v1.6H8.3zM11.2 9.2h1.8v1.6h-1.8zM14.1 9.2h1.8v1.6h-1.8zM6.2 11.9h7.6v1.6H6.2z", 0}}};
const Icon kMetro{16, {{"M6 2.5h4l2.6 11H3.4z", 1.5f}, {"M8 10.5 12 3.5", 1.5f}}};
const Icon kFollow{16, {{"M2.5 8h9M8.5 4.5 12 8l-3.5 3.5M13.5 3v10", 1.6f}}};
const Icon kScope{24, {{"M5.5 4h13a3 3 0 0 1 3 3v10a3 3 0 0 1-3 3h-13a3 3 0 0 1-3-3V7a3 3 0 0 1 3-3z", 2, 0.55f}, {"M5 16c2 0 2.5-7 5-7s2.5 5 4.5 5 2-3 4.5-3", 2}}};
const Icon kMixer{24, {{"M6 4v16M12 4v16M18 4v16", 2}, {"M4.5 13h3a1 1 0 0 1 1 1v1a1 1 0 0 1-1 1h-3a1 1 0 0 1-1-1v-1a1 1 0 0 1 1-1zM10.5 7h3a1 1 0 0 1 1 1v1a1 1 0 0 1-1 1h-3a1 1 0 0 1-1-1V8a1 1 0 0 1 1-1zM16.5 11h3a1 1 0 0 1 1 1v1a1 1 0 0 1-1 1h-3a1 1 0 0 1-1-1v-1a1 1 0 0 1 1-1z", 0}}};
const Icon kDock{16, {{"M2.5 3.5h11v9h-11zM6 3.5v9", 1.4f}}};

const SkPath& parsed(const char* d) {
  static std::unordered_map<const char*, SkPath> cache;
  auto it = cache.find(d);
  if (it != cache.end()) return it->second;
  SkPath p = SkParsePath::FromSVGString(d).value_or(SkPath());
  return cache.emplace(d, p).first->second;
}

void vgrad(SkPaint& p, const SkRect& r, SkColor a, SkColor b) {
  SkPoint pts[2] = {{0, r.top()}, {0, r.bottom()}};
  SkColor cs[2] = {a, b};
  p.setShader(SkGradientShader::MakeLinear(pts, cs, nullptr, 2, SkTileMode::kClamp));
}

void marginTop(View* v, float t) { YGNodeStyleSetMargin(v->node(), YGEdgeTop, t); }

// bars. beats. sixteenths. ticks, the page's locator format ("  1. 1. 1.   0")
std::string barsText(double beat) {
  beat = std::max(0.0, beat);
  const int bar = int(beat / 4) + 1, bt = int(std::fmod(beat, 4)) + 1;
  const double six = std::fmod(beat, 1) * 4;
  const int s = int(six) + 1, ticks = int((six - std::floor(six)) * 240);
  char t[48];
  std::snprintf(t, sizeof t, "%3d. %d. %d. %3d", bar, bt, s, ticks);
  return t;
}

SkColor kInkLcd = 0xffcfe6ff;

}  // namespace
// a chip of the Map's toggle rows (the page's .lfwb button: a small box with a tick and a caps label)
class MapToggle : public View {
 public:
  MapToggle(std::string label, bool* v, std::function<void()> changed, std::string t) : fLabel(std::move(label)), fV(v), fChanged(std::move(changed)) {
    tip = std::move(t);
    height(14);
    width(16 + 5.2f * (float)fLabel.size() + 6);
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    SkRect b = bounds();
    c->drawRRect(SkRRect::MakeRectXY(b, 3, 3), fillP(SkColorSetARGB(hovered() ? 160 : 115, 0, 0, 0)));
    SkRect box = SkRect::MakeXYWH(3, 3, 8, 8);
    c->drawRRect(SkRRect::MakeRectXY(box, 2, 2), fillP(SkColorSetARGB(*fV ? 90 : 40, 255, 255, 255)));
    if (*fV) {
      SkPath p;
      p.moveTo(4.6f, 7.2f);
      p.lineTo(6.4f, 9);
      p.lineTo(9.6f, 4.8f);
      SkPaint s = lineP(SkColorSetARGB(220, 12, 14, 16), 1.3f);
      s.setAntiAlias(true);
      c->drawPath(p, s);
    }
    SkFont f = x.text.inter(600, 7);
    std::string up = fLabel;
    for (char& ch : up) ch = (char)std::toupper((unsigned char)ch);
    c->drawSimpleText(up.data(), up.size(), SkTextEncoding::kUTF8, 14, 10, f, fillP(SkColorSetARGB(*fV ? 140 : 90, 255, 255, 255)));
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down) return true;
    if (e.kind == PointerEvent::Up && bounds().contains(p.x(), p.y())) { *fV = !*fV; invalidate(); if (fChanged) fChanged(); }
    return true;
  }
  std::string describe() const override { return fLabel; }

 private:
  std::string fLabel;
  bool* fV;
  std::function<void()> fChanged;
};
namespace {

// the song tab (the page's .ptab.on): the song's name, ✕ = a new song (the start screen)
class SongTab : public View {
 public:
  explicit SongTab(ArrangeScreen* s) : fS(s) {
    row();
    alignItems(1);
    height(24);
    YGNodeStyleSetPadding(node(), YGEdgeLeft, 10);
    YGNodeStyleSetPadding(node(), YGEdgeRight, 24);
    tip = "The song that is open. ✕ starts a new one";
  }
  Label* name = nullptr;
  void paint(SkCanvas* c, const Ctx& x) override {
    SkRect b = bounds();
    SkRRect rr;
    SkVector rad[4] = {{7, 7}, {7, 7}, {0, 0}, {0, 0}};
    rr.setRectRadii(b, rad);
    c->drawRRect(rr, fillP(0xff1f2226));
    c->save();
    c->clipRRect(rr, true);
    c->drawRect(SkRect::MakeLTRB(b.left(), b.top(), b.right(), b.top() + 1.25f), fillP(0xff4c8dff));
    c->restore();
    SkRect xr = closeRect();
    if (fXHover) c->drawRRect(SkRRect::MakeRectXY(xr, 4, 4), fillP(SkColorSetARGB(30, 255, 255, 255)));
    SkPaint xp = lineP(fXHover ? 0xffdcdee6 : 0xff8b8e97, 1.2f);
    xp.setAntiAlias(true);
    xp.setStrokeCap(SkPaint::kRound_Cap);
    const float cx = xr.centerX(), cy = xr.centerY();
    c->drawLine(cx - 3, cy - 3, cx + 3, cy + 3, xp);
    c->drawLine(cx + 3, cy - 3, cx - 3, cy + 3, xp);
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    bool in = closeRect().contains(p.x(), p.y());
    if (in != fXHover) { fXHover = in; invalidate(); }
    if (e.kind == PointerEvent::Down) return true;
    if (e.kind == PointerEvent::Up && in && fS->runCmd) fS->runCmd("project.new");
    return true;
  }
  void hoverChanged() override { if (!hovered()) fXHover = false; invalidate(); }

 private:
  SkRect closeRect() const { SkRect b = bounds(); return SkRect::MakeXYWH(b.right() - 21, b.centerY() - 8, 16, 16); }
  ArrangeScreen* fS;
  bool fXHover = false;
};

// the orbit logo of the page's transport (#bLogo): rings, a gold planet, a blue moon
void drawLogo(SkCanvas* c, const SkRect& r) {
  const float cx = r.centerX(), cy = r.centerY();
  SkPaint ring = lineP(0xff6f86b8, 1.2f);
  ring.setAntiAlias(true);
  c->drawCircle(cx, cy, 11, ring);
  ring.setColor(0xff4d5f86);
  c->drawCircle(cx, cy, 7, ring);
  c->drawCircle(cx, cy, 3.2f, fillP(0xffc8a24a));
  c->drawCircle(cx + 5.5f, cy + 9.4f, 2.3f, fillP(0xfff5c84c));
  c->drawCircle(cx - 10.8f, cy - 1.8f, 1.6f, fillP(0xff8fb4ff));
}

std::vector<MenuItem> menuOf(std::initializer_list<std::pair<const char*, std::function<void()>>> l) {
  std::vector<MenuItem> v;
  for (auto& [t, f] : l) { MenuItem m; m.label = t; m.run = f; v.push_back(m); }
  return v;
}

}  // namespace

// ============================================================================================ drawing helpers

void drawIcon(SkCanvas* c, const Icon& ic, const SkRect& r, SkColor col) {
  c->save();
  c->translate(r.left(), r.top());
  const float k = std::min(r.width(), r.height()) / ic.box;
  c->scale(k, k);
  for (const IconPart& part : ic.parts) {
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(col);
    if (part.alpha < 1) p.setAlphaf(p.getAlphaf() * part.alpha);
    if (part.stroke > 0) {
      p.setStroke(true);
      p.setStrokeWidth(part.stroke);
      p.setStrokeCap(SkPaint::kRound_Cap);
      p.setStrokeJoin(SkPaint::kRound_Join);
    }
    c->drawPath(parsed(part.d), p);
  }
  c->restore();
}

void drawLcd(SkCanvas* c, const SkRect& r, float radius) {
  SkRRect rr = SkRRect::MakeRectXY(r, radius, radius);
  SkPaint p;
  p.setAntiAlias(true);
  vgrad(p, r, 0xff0c0d12, 0xff08090c);
  c->drawRRect(rr, p);
  // the page's inset shadow at the top and the 1 px light under the bottom edge
  c->save();
  c->clipRRect(rr, true);
  SkPaint sh;
  vgrad(sh, SkRect::MakeLTRB(r.left(), r.top(), r.right(), r.top() + 5), SkColorSetARGB(110, 0, 0, 0), SK_ColorTRANSPARENT);
  c->drawRect(SkRect::MakeLTRB(r.left(), r.top(), r.right(), r.top() + 5), sh);
  c->restore();
  SkPaint edge = lineP(SkColorSetARGB(9, 255, 255, 255), 1);
  edge.setAntiAlias(true);
  c->drawRRect(SkRRect::MakeRectXY(r.makeOffset(0, 0.5f), radius, radius), edge);
}

// ============================================================================================ WebButton / WebGroup

WebButton::WebButton(std::string text, const Icon* icon, std::function<void()> onClick) : Button(std::move(text), std::move(onClick)), fIcon(icon) {
  fLabel->setHidden(true);
  outset = 0;
}

float WebButton::lampPower = 0.8f;

WebButton::~WebButton() {
  if (window() && fLamp) window()->materials().light.removeLamp(fLamp);
}

// task WLP (Ilja 22 Dec): the web app's light engine, about 20% dimmer: a button that is on is a lamp in its own colour,
// and every button nearby catches a thin band of that light on the edge facing it. A lamp only relights the buttons in
// its reach, and only when it turns on or off (the CPU rules: no frames while nothing changes).
void WebButton::light(SkCanvas* c, bool on, float rad) {
  Window* w = window();
  if (!w || style == Lcd) return;
  const float pw = on && lampPower > 0 ? lampPower : 0.f;
  const SkRect r = winRect();
  if (pw != fPower || (fLamp && w->materials().light.lamp(fLamp) &&
                       (std::fabs(w->materials().light.lamp(fLamp)->at.x() - r.centerX()) > 0.5f ||
                        std::fabs(w->materials().light.lamp(fLamp)->at.y() - r.centerY()) > 0.5f))) {
    if (!fLamp && pw > 0) {
      Lamp l;
      l.at = {r.centerX(), r.centerY()};
      l.color = litTop ? mix(litTop, SK_ColorWHITE, 0.8f) : SkColorSetRGB(76, 141, 255);
      l.power = pw;
      l.spread = 26;
      fLamp = w->materials().light.addLamp(l);
    } else if (fLamp) {
      w->materials().light.move(fLamp, {r.centerX(), r.centerY()});
      w->materials().light.setPower(fLamp, pw);
    }
    fPower = pw;
  }
  if (lampPower > 0)
    w->materials().light.band(c, this, SkRRect::MakeRectXY(bounds(), std::max(rad, 4.f), std::max(rad, 4.f)), true, 1.2f, fLamp);
}

void WebButton::paint(SkCanvas* c, const Ctx& x) {
  SkRect b = bounds();
  const bool on = onFn ? onFn() : fOn;
  const bool hot = hovered() && enabled(), down = fPressed && hovered();
  const float rad = style == Lcd ? 9 : style == Plain ? 4 : 0;
  if (style == Lcd) {
    drawLcd(c, b, 6);
  } else if (style == Plain) {
    flatFace(c, x.th, b, {false, hot, down, false, 0, rad});
  } else if (!first) {
    c->drawRect(SkRect::MakeXYWH(0, 1, 1, b.height() - 2), fillP(SkColorSetARGB(13, 255, 255, 255)));  // the page's inset hairline
  }
  if (on && litTop) {
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(litBot ? mix(litTop, litBot, 0.5f) : litTop);
    c->drawRRect(SkRRect::MakeRectXY(b.makeInset(style == Seg ? 0.5f : 0, style == Seg ? 0.5f : 0), std::max(rad, 4.f), std::max(rad, 4.f)), p);
  } else if (on && style != Lcd) {
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(SkColorSetARGB(56, 76, 141, 255));
    c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), std::max(rad, 4.f), std::max(rad, 4.f)), p);
  }
  if ((hot || down) && style == Seg) c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), 4, 4), fillP(SkColorSetARGB(down ? 28 : 16, 255, 255, 255)));
  light(c, on, rad);
  SkColor ic = on && onInk ? onInk : ink;
  if (!enabled()) ic = withAlpha(ic, 0.4f);
  std::string t = showText ? fLabel->text() : std::string();
  if (caps) for (char& ch : t) ch = (char)std::toupper((unsigned char)ch);
  SkFont f = x.text.inter(textWeight, textSize);
  if (caps) f.setSize(textSize);
  float tw = t.empty() ? 0 : f.measureText(t.data(), t.size(), SkTextEncoding::kUTF8) + (caps ? 1.2f * t.size() : 0);
  const float is = fIcon ? 15.f : 0, gap = fIcon && !t.empty() ? 5.f : 0, cw = chevron ? 13.f : 0;
  float total = is + gap + tw + cw;
  float x0 = std::round(b.centerX() - total / 2);
  if (extra) extra(c, x, b);
  if (fIcon) { drawIcon(c, *fIcon, SkRect::MakeXYWH(x0, b.centerY() - 7.5f, 15, 15), ic); x0 += is + gap; }
  if (!t.empty()) {
    SkColor tc = fIcon ? textInk : ic;
    if (!enabled()) tc = withAlpha(tc, 0.4f);
    if (caps) {
      float xx = x0;
      for (char ch : t) { c->drawSimpleText(&ch, 1, SkTextEncoding::kUTF8, xx, b.centerY() + textSize * 0.36f, f, fillP(on && onInk ? onInk : tc)); xx += f.measureText(&ch, 1, SkTextEncoding::kUTF8) + 1.2f; }
    } else {
      c->drawSimpleText(t.data(), t.size(), SkTextEncoding::kUTF8, x0, b.centerY() + textSize * 0.36f, f, fillP(tc));
    }
    x0 += tw;
  }
  if (chevron) drawIcon(c, kChevron, SkRect::MakeXYWH(x0 + 1, b.centerY() - 6, 12, 12), ic);
}

void WebGroup::paint(SkCanvas* c, const Ctx& x) {
  SkRect b = bounds();
  SkPaint p;
  p.setAntiAlias(true);
  const float r = fTop ? 6 : 4;
  p.setColor(fTop ? 0xff212229 : 0xff30313a);
  c->drawRRect(SkRRect::MakeRectXY(b, r, r), p);
  SkPaint hi = lineP(SkColorSetARGB(fTop ? 10 : 18, 255, 255, 255), 1);
  hi.setAntiAlias(true);
  c->drawLine(b.left() + r, b.top() + 0.5f, b.right() - r, b.top() + 0.5f, hi);
  SkPaint e = lineP(SkColorSetARGB(120, 0, 0, 0), 1);
  e.setAntiAlias(true);
  c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), r, r), e);
}

// ============================================================================================ read-outs

void LocatorLcd::paint(SkCanvas* c, const Ctx& x) {
  SkRect b = bounds();
  drawLcd(c, b);
  drawIcon(c, fEnd ? kLocR : kLocL, SkRect::MakeXYWH(7, b.centerY() - 7, 14, 14), kInkLcd);
  song::Song* S = fS->song();
  double beat = 0;
  if (S) {
    const bool range = S->loopB > S->loopA;
    beat = fEnd ? (range ? S->loopB : S->endBeat) : (range ? S->loopA : 0);
  }
  std::string t = barsText(beat);
  SkFont f = x.text.mono();
  f.setSize(11.5f);
  f.setEmbolden(true);
  float w = f.measureText(t.data(), t.size(), SkTextEncoding::kUTF8);
  c->drawSimpleText(t.data(), t.size(), SkTextEncoding::kUTF8, b.right() - 8 - w, b.centerY() + 4.3f, f, fillP(withAlpha(kInkLcd, S && S->loopOn ? 1.f : 0.8f)));
}

bool LocatorLcd::pointer(const PointerEvent& e, SkPoint p) {
  song::Song* S = fS->song();
  if (!S) return false;
  if (e.kind == PointerEvent::Down) {
    fY0 = p.y();
    const bool range = S->loopB > S->loopA;
    fB0 = fEnd ? (range ? S->loopB : std::ceil(S->endBeat / 4) * 4) : (range ? S->loopA : 0);
    return true;
  }
  if (e.kind == PointerEvent::Move && window() && window()->captured() == this) {
    const double bars = std::round((fY0 - p.y()) / 6);
    double a = S->loopB > S->loopA ? S->loopA : 0, z = S->loopB > S->loopA ? S->loopB : std::ceil(S->endBeat / 4) * 4;
    if (fEnd) z = std::max(a + 4, fB0 + bars * 4); else a = std::clamp(fB0 + bars * 4, 0.0, z - 4);
    if (a != S->loopA || z != S->loopB) {
      S->setLoop(S->loopOn, a, z, true);
      fS->engine().setLoop(S->loopOn, a, z);
      invalidate();
      fS->timeline()->invalidate();
      fS->ruler()->invalidate();
    }
    return true;
  }
  if (e.kind == PointerEvent::Up) { S->endGesture(); fS->edited(false); return true; }
  return false;
}

void TempoLcd::paint(SkCanvas* c, const Ctx& x) {
  if (editing()) { NumberField::paint(c, x); return; }
  SkRect b = bounds();
  drawLcd(c, b);
  char t[32];
  const double v = value();
  if (std::fabs(v - std::round(v)) < 1e-6) std::snprintf(t, sizeof t, "%d", (int)std::lround(v)); else std::snprintf(t, sizeof t, "%.2f", v);
  SkFont f = x.text.mono();
  f.setSize(11);
  f.setEmbolden(true);
  float w = f.measureText(t, std::strlen(t), SkTextEncoding::kUTF8);
  c->drawSimpleText(t, std::strlen(t), SkTextEncoding::kUTF8, b.centerX() - w / 2, b.centerY() + 4, f, fillP(kInkLcd));
}

void ArrClock::set(double beat, double bpm) {
  beat = std::max(0.0, beat);
  std::string a = barsText(beat);
  double s = beat * 60 / std::max(1.0, bpm);
  char t[40];
  const int ms = int(std::fmod(s, 1) * 1000), sec = int(s) % 60, mn = int(s / 60) % 60, hr = int(s / 3600);
  std::snprintf(t, sizeof t, "%02d:%02d:%02d.%03d", hr, mn, sec, ms);
  const int six = int(std::fmod(beat, 4) * 4);
  if (fBars != a || fTime != t || six != fSix) { fBars = a; fTime = t; fSix = six; invalidate(); }
}

void ArrClock::paint(SkCanvas* c, const Ctx& x) {
  if (fBars.empty()) set(0, 120);
  SkRect b = bounds();
  SkRect bar = SkRect::MakeXYWH(0, 0, 140, b.height()), tm = SkRect::MakeLTRB(145, 0, b.width(), b.height());
  drawLcd(c, bar);
  drawLcd(c, tm);
  SkFont lab = x.text.inter(700, 8.5f);
  c->drawSimpleText("BAR", 3, SkTextEncoding::kUTF8, 9, 15, lab, fillP(0xfff5a742));
  SkFont f = x.text.mono();
  f.setSize(12);
  f.setEmbolden(true);
  float w = f.measureText(fBars.data(), fBars.size(), SkTextEncoding::kUTF8);
  c->drawSimpleText(fBars.data(), fBars.size(), SkTextEncoding::kUTF8, bar.right() - 10 - w, 15, f, fillP(kInkLcd));
  // the sixteenths of the bar under the numbers; the one playing now is lit
  const float rx0 = 9, rx1 = bar.right() - 10, y = b.height() - 5;
  c->drawLine(rx0, y + 0.5f, rx1, y + 0.5f, lineP(SkColorSetARGB(60, 255, 255, 255)));
  for (int i = 0; i <= 16; ++i) {
    float tx = std::round(rx0 + (rx1 - rx0) * i / 16.f) + 0.5f;
    float h = i % 4 == 0 ? 4.f : 2.f;
    c->drawLine(tx, y - h + 0.5f, tx, y + 0.5f, lineP(i == fSix ? 0xfff5a742 : SkColorSetARGB(i % 4 == 0 ? 150 : 90, 255, 255, 255)));
  }
  SkFont tf = x.text.mono();
  tf.setSize(11);
  tf.setEmbolden(true);
  float tw = tf.measureText(fTime.data(), fTime.size(), SkTextEncoding::kUTF8);
  c->drawSimpleText(fTime.data(), fTime.size(), SkTextEncoding::kUTF8, tm.centerX() - tw / 2, tm.centerY() + 4, tf, fillP(kInkLcd));
}

void CpuMeter::paint(SkCanvas* c, const Ctx& x) {
  SkRect b = bounds();
  drawLcd(c, b, 6);
  if (hovered()) c->drawRRect(SkRRect::MakeRectXY(b, 6, 6), fillP(SkColorSetARGB(12, 255, 255, 255)));
  SkFont lab = x.text.inter(600, 9);
  float lx = 11;
  for (char ch : std::string("CPU")) { c->drawSimpleText(&ch, 1, SkTextEncoding::kUTF8, lx, b.centerY() + 3.5f, lab, fillP(0xff8a8f9c)); lx += lab.measureText(&ch, 1, SkTextEncoding::kUTF8) + 1.4f; }
  const SkColor col = fV < 0 ? 0xff8a8f9c : fV >= 85 ? 0xffff6b6b : fV >= 60 ? 0xfff5c84c : 0xff3ecf8e;
  std::string v = fV < 0 ? "-" : std::to_string(fV);  // - = no sound engine to measure
  SkFont f = x.text.mono();
  f.setSize(12);
  f.setEmbolden(true);
  SkFont u = x.text.inter(600, 8);
  float vw = f.measureText(v.data(), v.size(), SkTextEncoding::kUTF8), uw = u.measureText("%", 1, SkTextEncoding::kUTF8);
  float vx = b.right() - 9 - uw - 1 - vw;
  c->drawSimpleText(v.data(), v.size(), SkTextEncoding::kUTF8, vx, b.centerY() + 4.3f, f, fillP(col));
  c->drawSimpleText("%", 1, SkTextEncoding::kUTF8, vx + vw + 1, b.centerY() + 4.3f, u, fillP(withAlpha(col, 0.8f)));
}

void CpuMeter::sample(bool playing) {
  if (!read || !window() || (fAt >= 0 && window()->now() - fAt < 0.95)) return;
  fAt = window()->now();
  set(read());
  fLeft = playing ? 3 : std::max(0, fLeft - 1);  // after Stop: a few more readings, then the window rests again
  if (fLeft > 0) wakeAt(fAt + 1);
}

// ============================================================================================ the top tab bar

namespace {
class TopBar : public View {
 public:
  TopBar() { row(); alignItems(0); height(27); YGNodeStyleSetPadding(node(), YGEdgeLeft, 8); YGNodeStyleSetPadding(node(), YGEdgeRight, 10); gap(4); outset = 0; }
  void paint(SkCanvas* c, const Ctx& x) override {
    SkPaint p;
    p.setColor(0xff14161a);
    c->drawRect(bounds(), p);
  }
};

class BottomBar : public View {  // the transport bar's outer strip: the page's floating, rounded glass bar
 public:
  BottomBar() { row(); alignItems(1); gap(4); height(39); YGNodeStyleSetPadding(node(), YGEdgeLeft, 6); YGNodeStyleSetPadding(node(), YGEdgeRight, 6); }
  void paint(SkCanvas* c, const Ctx& x) override {
    SkRect b = bounds();
    SkRRect rr = SkRRect::MakeRectXY(b, 12, 12);
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(0xff212328);
    c->drawRRect(rr, p);
    SkPaint hi = lineP(SkColorSetARGB(22, 255, 255, 255), 1);
    hi.setAntiAlias(true);
    c->drawRRect(rr.makeOffset(0, 0), hi);
    c->drawLine(b.left() + 12, b.top() + 1.5f, b.right() - 12, b.top() + 1.5f, lineP(SkColorSetARGB(14, 255, 255, 255)));
  }
  bool hitSelf(SkPoint) const override { return true; }
};

class BottomHolder : public View {  // transport bar + Map, under the devices dock
 public:
  void paint(SkCanvas* c, const Ctx& x) override { c->drawRect(bounds(), fillP(0xff121417)); }
};
}  // namespace

void ArrangeScreen::buildTopBar() {
  View* bar = add<TopBar>();
  fTopBar = bar;
  auto* tab = bar->add<SongTab>(this);
  marginTop(tab, 3);
  fName = tab->add<Label>("No song open", 1, Label::Custom, 400);
  fName->colorFn = [](const Theme&) { return SK_ColorWHITE; };
  fName->lines(1);
  tab->name = fName;
  // ＋: a new song or open one (the page's #pAdd)
  auto* plus = bar->add<WebButton>("", nullptr);
  plus->style = WebButton::Plain;
  plus->ink = 0xffdcdee6;
  plus->textSize = 13;
  plus->textWeight = 400;
  plus->width(22);
  plus->height(18);
  marginTop(plus, 4);
  plus->tip = "New project or open a song";
  plus->extra = [](SkCanvas* c, const Ctx&, const SkRect& b) {
    SkPaint p = lineP(0xffdcdee6, 1.4f);
    p.setAntiAlias(true);
    p.setStrokeCap(SkPaint::kRound_Cap);
    c->drawLine(b.centerX() - 4.5f, b.centerY(), b.centerX() + 4.5f, b.centerY(), p);
    c->drawLine(b.centerX(), b.centerY() - 4.5f, b.centerX(), b.centerY() + 4.5f, p);
  };
  plus->onClick = [this, plus] {
    SkRect r = plus->winRect();
    openMenu(*window(), menuOf({{"New project…", [this] { if (runCmd) runCmd("project.new"); }}, {"Open…", [this] { if (onOpenFile) onOpenFile(); }}}),
             {r.left(), r.bottom() + 2});
  };
  auto group = [&](float w) {
    auto* g = bar->add<WebGroup>(true);
    g->width(w);
    g->height(20);
    marginTop(g, 3);
    return g;
  };
  // Samples (the devices dock's Samples drawer)
  WebGroup* gs = group(83);
  auto* smp = gs->add<WebButton>("Samples", &kSamples, [this] { if (onSamples) onSamples(); });
  smp->first = true;
  smp->grow();
  smp->tip = "Samples: your own samples and loops. Drag one onto the timeline or into the Sampler";
  userBar = bar->add<View>();  // task NGP5: My toolbar (the Workshop's command buttons)
  userBar->row().alignItems(1).gap(4);
  userBar->height(24);
  userBar->setHidden(true);
  View* sp = bar->add<View>();
  sp->width(10);
  fStatus = bar->add<Label>("", 1, Label::Custom, 400);
  fStatus->colorFn = [](const Theme&) { return 0xff7d8292; };
  fStatus->lines(1);
  fStatus->shrink(1);
  fStatus->grow();
  marginTop(fStatus, 7);
  // Grid (the one snap setting)
  WebGroup* gg = group(81);
  fSnapBtn = gg->add<WebButton>("Grid", &kMagnet);
  auto* snapB = static_cast<WebButton*>(fSnapBtn);
  snapB->first = true;
  snapB->chevron = true;
  snapB->grow();
  snapB->tip = "Snap: what clips, loop edges, the playhead and automation lock to when you drag. Shift while dragging places freely";
  snapB->extra = [this](SkCanvas* c, const Ctx&, const SkRect& b) {
    if (snap != "Off" && snap != "off") c->drawCircle(b.right() - 6, b.top() + 5, 2, fillP(0xff4cc9f0));
  };
  fSnapBtn->onClick = [this] {
    if (runCmd && cmdOn) { runCmd("snap.menu"); return; }
    std::vector<MenuItem> items;
    for (const char* s : {"Off", "1 bar", "1/2", "1/4", "1/8", "1/16", "1/32"}) {
      MenuItem m;
      m.label = s;
      m.check = true;
      m.checked = snap == s;
      std::string v = s;
      m.run = [this, v] { snap = v; fSnapBtn->invalidate(); };
      items.push_back(m);
    }
    SkRect r = fSnapBtn->winRect();
    openMenu(*window(), items, {r.left(), r.bottom() + 2});
  };
  // Overlap (the page's drag mode): the native app has the plain overlap only, for now
  WebGroup* go = group(95);
  auto* ov = go->add<WebButton>("Overlap", &kOverlap);
  ov->first = true;
  ov->chevron = true;
  ov->grow();
  ov->tip = "Drag mode: what happens when you drop a clip on another one";
  ov->onClick = [this, ov] {
    std::vector<MenuItem> items;
    const char* nm[4] = {"Overlap: clips can lie on top of each other", "No overlap", "X-fade", "Shuffle"};
    for (int i = 0; i < 4; ++i) {
      MenuItem m;
      m.label = nm[i];
      m.check = true;
      m.checked = i == 0;
      m.disabled = i > 0;
      items.push_back(m);
    }
    SkRect r = ov->winRect();
    openMenu(*window(), items, {r.left(), r.bottom() + 2});
  };
  // the two tool picks: left-click tool, right-click tool
  WebGroup* gt = group(107);
  auto toolIcon = [this]() -> const Icon* {
    return tool == Tool::Scissors ? &kScissors : tool == Tool::Warp ? &kWarpTool : tool == Tool::Pitch ? &kPitchTool : &kPointer;
  };
  auto* tl = gt->add<WebButton>("", nullptr);
  fToolBtn = tl;
  tl->first = true;
  tl->grow();
  tl->tip = "Left-click tool: Pointer, Scissors (C), Warp, Pitch";
  tl->extra = [toolIcon](SkCanvas* c, const Ctx&, const SkRect& b) {
    drawIcon(c, kMouseL, SkRect::MakeXYWH(b.left() + 1, b.centerY() - 7, 10, 14), 0xff8a8e99);
    drawIcon(c, *toolIcon(), SkRect::MakeXYWH(b.left() + 18, b.centerY() - 7.5f, 15, 15), 0xff8a8e99);
    drawIcon(c, kChevron, SkRect::MakeXYWH(b.left() + 36, b.centerY() - 6, 12, 12), 0xff8a8e99);
  };
  tl->onClick = [this, tl] {
    std::vector<MenuItem> items;
    auto add = [&](const char* label, bool checked, std::function<void()> run) {
      MenuItem m; m.label = label; m.check = true; m.checked = checked; m.run = std::move(run); items.push_back(m);
    };
    add("Pointer", tool == Tool::Pointer, [this] { setTool(Tool::Pointer); });
    add("Scissors (C)", tool == Tool::Scissors, [this] { setTool(Tool::Scissors); });
    add("Warp", tool == Tool::Warp, [this] { if (runCmd) runCmd("wz.tool"); else setTool(Tool::Warp); frameStateChanged(); });
    add("Pitch", tool == Tool::Pitch, [this] { if (runCmd) runCmd("cpt.tool"); else setTool(Tool::Pitch); frameStateChanged(); });
    SkRect r = tl->winRect();
    openMenu(*window(), items, {r.left(), r.bottom() + 2});
  };
  auto* tr = gt->add<WebButton>("", nullptr);
  fToolR = tr;
  tr->grow();
  tr->tip = "Right-click tool: the menu";
  tr->extra = [](SkCanvas* c, const Ctx&, const SkRect& b) {
    drawIcon(c, kMouseR, SkRect::MakeXYWH(b.left() + 2, b.centerY() - 7, 10, 14), 0xff8a8e99);
    drawIcon(c, kMenuTool, SkRect::MakeXYWH(b.left() + 19, b.centerY() - 7.5f, 15, 15), 0xff8a8e99);
    drawIcon(c, kChevron, SkRect::MakeXYWH(b.left() + 37, b.centerY() - 6, 12, 12), 0xff8a8e99);
  };
  tr->onClick = [this, tr] {
    MenuItem m;
    m.label = "Menu";
    m.check = true;
    m.checked = true;
    SkRect r = tr->winRect();
    openMenu(*window(), {m}, {r.left(), r.bottom() + 2});
  };
  // automation recording (Read / Touch / Latch) and the archive
  WebGroup* ga = group(118);
  auto* ar = ga->add<WebButton>("Read", &kAuto, [this] { setAutoRec(autoRec == AutoRec::Off ? AutoRec::Touch : autoRec == AutoRec::Touch ? AutoRec::Latch : AutoRec::Off); });
  fRecBtn = ar;
  ar->first = true;
  ar->width(76);
  ar->onInk = 0xffff8a8a;
  ar->litTop = SkColorSetARGB(60, 255, 90, 90);
  ar->tip = "Automation recording: Read, Touch (writes while you hold a knob), Latch (keeps writing until Stop)";
  auto* arch = ga->add<WebButton>("", &kArchive, [this] { SkRect r = fArchBtn->winRect(); archiveMenu({r.left(), r.bottom() + 2}); });
  fArchBtn = arch;
  arch->grow();
  arch->tip = "Archived tracks and automation";
  arch->showText = false;
  arch->extra = [this](SkCanvas* c, const Ctx& x, const SkRect& b) {
    if (!fSong || fSong->arch.empty()) return;
    std::string n = std::to_string(fSong->arch.size());
    SkFont f = x.text.inter(700, 8);
    c->drawCircle(b.right() - 7, b.top() + 5, 5, fillP(0xff4c8dff));
    float w = f.measureText(n.data(), n.size(), SkTextEncoding::kUTF8);
    c->drawSimpleText(n.data(), n.size(), SkTextEncoding::kUTF8, b.right() - 7 - w / 2, b.top() + 8, f, fillP(SK_ColorWHITE));
  };
  WebGroup* gf = group(32);
  auto* fol = gf->add<WebButton>("", &kFollow, [this] { follow = !follow; frameStateChanged(); });
  fFollowBtn = fol;
  fol->first = true;
  fol->grow();
  fol->ink = 0xffc9ccd4;
  fol->onInk = 0xff6aa8ff;
  fol->onFn = [this] { return follow; };
  fol->tip = "Follow: the view follows the playhead";
  // undo / redo
  WebGroup* gu = group(64);
  auto* un = gu->add<WebButton>("", &kUndo, [this] { undo(); });
  fUndoBtn = un;
  un->first = true;
  un->grow();
  un->ink = 0xffcfd3db;
  auto* re = gu->add<WebButton>("", &kRedo, [this] { redo(); });
  fRedoBtn = re;
  re->grow();
  re->ink = 0xffcfd3db;
  // Time Machine (lit, the page's .tmic)
  WebGroup* gm = group(32);
  auto* tm = gm->add<WebButton>("", &kTime, [this] { if (onTimeMachine) onTimeMachine(); });
  tm->first = true;
  tm->grow();
  tm->ink = 0xffd9c6ff;
  tm->onFn = [] { return true; };
  tm->litTop = SkColorSetARGB(70, 181, 131, 255);
  tm->litBot = SkColorSetARGB(45, 76, 141, 255);
  tm->tip = "Time Machine: every saved version of this song on a timeline. Go back to any point, or fork from it";
  // help and notices
  WebGroup* gh = group(36);
  auto* hp = gh->add<WebButton>("", &kHelp);
  hp->first = true;
  hp->grow();
  hp->tip = "Help: tour, lessons, shortcuts, what is new";
  hp->onClick = [this, hp] {
    SkRect r = hp->winRect();
    auto R = [this](const char* id) { return [this, id] { if (runCmd) runCmd(id); }; };
    openMenu(*window(), menuOf({{"Guided tour", R("help.tour")}, {"Lessons…", R("help.lessons")}, {"Keyboard shortcuts", R("help.shortcuts")},
                                {"Command palette", R("help.palette")}, {"What is new", R("help.whatsNew")}}),
             {r.right() - 180, r.bottom() + 2});
  };
  WebGroup* gb = group(32);
  auto* bell = gb->add<WebButton>("", &kBell, [this] { if (runCmd) runCmd("view.notifications"); });
  bell->first = true;
  bell->grow();
  bell->tip = "Recent notifications";
  // the buttons that sit in the bottom bar now: made in buildBottom()
}

// ============================================================================================ the bottom bar + Map

void ArrangeScreen::buildBottom() {
  auto holder = std::make_unique<BottomHolder>();
  View* h = holder.get();
  h->padding(0, 0);
  // the transport bar
  View* outer = h->add<View>();
  outer->height(47);
  outer->padding(4, 10);
  View* bar = outer->add<BottomBar>();
  fTransport = bar;
  auto group = [&](float w) {
    auto* g = bar->add<WebGroup>(false);
    g->width(w);
    g->height(28);
    return g;
  };
  auto plain = [&](const char* text, const Icon* ic, float w, std::function<void()> click) {
    auto* b = bar->add<WebButton>(text, ic, std::move(click));
    b->style = WebButton::Plain;
    b->width(w);
    b->height(30);
    return b;
  };
  // logo: Settings and export
  auto* logo = plain("", nullptr, 36, nullptr);
  logo->tip = "Fortuan: settings and export";
  logo->extra = [](SkCanvas* c, const Ctx&, const SkRect& b) { drawLogo(c, b); };
  logo->onClick = [this, logo] {
    SkRect r = logo->winRect();
    auto R = [this](const char* id) { return [this, id] { if (runCmd) runCmd(id); }; };
    openMenu(*window(), menuOf({{"Settings…", R("view.settings")}, {"Export…", R("project.export")}, {"Save", R("project.save")},
                                {"Save as…", R("project.saveAs")}, {"What is new", R("help.whatsNew")}}),
             {r.left(), r.top() - 150});
  };
  auto* ai = plain("", &kAxolotl, 34, [this] { if (runCmd) runCmd("help.assistant"); });
  ai->ink = 0xff7c8190;
  ai->tip = "Axolotl, the assistant";
  fLocL = bar->add<LocatorLcd>(this, false);
  fLocL->tip = "Loop start (left locator). Drag up or down: whole bars";
  fLocR = bar->add<LocatorLcd>(this, true);
  fLocR->tip = "Loop end (right locator). Drag up or down: whole bars";
  // transport
  WebGroup* gt = group(162);
  auto tbtn = [&](const Icon* ic, SkColor ink, std::function<void()> f) {
    auto* b = gt->add<WebButton>("", ic, std::move(f));
    b->showText = false;  // the screen still writes "▶ Play" / "❚❚ Stop" into the play button's label
    b->width(32);
    b->height(26);
    b->ink = ink;
    return b;
  };
  auto* home = tbtn(&kHome, 0xffc9ccd4, [this] { locate(0); });
  fHomeBtn = home;
  home->first = true;
  home->tip = "Go to start (Home)";
  auto* loop = tbtn(&kCycle, 0xffc9ccd4, [this] { toggleLoop(); });
  fLoopBtn = loop;
  loop->onInk = 0xff6aa8ff;
  loop->tip = "Cycle: loop the loop range (L)";
  auto* stopB = tbtn(&kStop, 0xffc9ccd4, [this] { if (playing()) stop(); else locate(0); });
  fStopBtn = stopB;
  stopB->onFn = [this] { return !playing(); };
  stopB->onInk = 0xff0f1013;
  stopB->litTop = 0xff9da1aa;
  stopB->litBot = 0xff7c808a;
  stopB->tip = "Stop. Press again to go to the start";
  auto* playB = tbtn(&kPlay, 0xff3ecf8e, [this] { togglePlay(); });
  fPlayBtn = playB;
  playB->litTop = SkColorSetARGB(70, 62, 207, 142);
  playB->tip = "Play / stop (Space)";
  auto* recB = tbtn(&kRec, 0xffff5a5a, [this] { if (runCmd) runCmd("transport.record"); });
  recB->tip = "Record (R): arm a track first";
  // capture and the keyboard piano
  WebGroup* gc = group(76);
  auto* cap = gc->add<WebButton>("", nullptr, [this] { if (runCmd) runCmd("capture.window"); });
  cap->first = true;
  cap->grow();
  cap->ink = 0xff4cc9f0;
  cap->tip = "Capture what you just played. Right-click: history";
  cap->onRightClick = [this] { if (runCmd) runCmd("capture.history"); };
  cap->extra = [](SkCanvas* c, const Ctx&, const SkRect& b) {
    drawIcon(c, kCapture, SkRect::MakeXYWH(b.left() + 7, b.centerY() - 8, 16, 16), 0xff4cc9f0);
    SkRect box = SkRect::MakeLTRB(b.left() + 30, b.top() + 3, b.right() - 4, b.bottom() - 3);
    drawLcd(c, box, 5);
    for (int i = 1; i < 4; ++i) c->drawLine(box.left() + box.width() * i / 4, box.top() + 3, box.left() + box.width() * i / 4, box.bottom() - 3, lineP(SkColorSetARGB(25, 255, 255, 255)));
    c->drawCircle(box.right() - 4, box.top() + 4, 1.8f, fillP(0xffff5a5a));
  };
  WebGroup* gk = group(34);
  auto* kb = gk->add<WebButton>("", &kKeys, [this] { if (runCmd) runCmd("view.keyboard"); frameStateChanged(); });
  kb->first = true;
  kb->grow();
  kb->ink = 0xff4cc9f0;
  kb->onFn = [this] { return cmdOn && cmdOn("view.keyboard"); };
  kb->tip = "Computer keyboard piano";
  // tempo, metronome, position, time
  fTempo = bar->add<TempoLcd>();
  fTempo->step = 0.5;
  fTempo->onChange = [this](double v) { setBpm(v); };
  fTempo->tip = "Tempo (drag, or double-click to type)";
  WebGroup* gm = group(26);
  auto* click = gm->add<WebButton>("", &kMetro, [this] { if (runCmd) runCmd("transport.metronome"); frameStateChanged(); });
  click->first = true;
  click->grow();
  click->ink = 0xfff5c84c;
  click->onFn = [this] { return cmdOn && cmdOn("transport.metronome"); };
  click->litTop = SkColorSetARGB(55, 245, 200, 76);
  click->tip = "Metronome. Right-click: count-in and tap tempo";
  click->onRightClick = [this, click] {
    SkRect r = click->winRect();
    std::vector<MenuItem> items;
    MenuItem ci;
    ci.label = "Count-in";
    ci.check = true;
    ci.checked = cmdOn && cmdOn("transport.countIn");
    ci.run = [this] { if (runCmd) runCmd("transport.countIn"); };
    items.push_back(ci);
    MenuItem tap;
    tap.label = "Tap tempo";
    tap.run = [this] { if (runCmd) runCmd("transport.tapTempo"); };
    items.push_back(tap);
    openMenu(*window(), items, {r.left(), r.top() - 64});
  };
  fClock = bar->add<ArrClock>();
  bar->add<View>()->grow();
  // the Arrangement / Clips / Live switch and the loop dock (native, Ilja kept them)
  WebGroup* gv = group(168);
  const char* mn[3] = {"Arrange", "Clips", "Live"};
  const float mw[3] = {60, 42, 36};
  for (int i = 0; i < 3; ++i) {
    auto* b = gv->add<WebButton>(mn[i], nullptr, [this, i] { setMode(Mode(i)); });
    fModeBtn[i] = b;
    b->first = i == 0;
    b->width(mw[i]);
    b->ink = 0xffaeb3bf;
    b->onInk = SK_ColorWHITE;
    b->textSize = 11;
    b->setOn(i == 0);
  }
  fModeBtn[0]->tip = "The arrangement";
  fModeBtn[1]->tip = "The clip launcher: scenes down, tracks across (Tab)";
  fModeBtn[2]->tip = "Live: one playhead loops a page of bars";
  auto* dk = gv->add<WebButton>("", &kDock, [this] { setDock(!fDockOn); });
  fDockBtn = dk;
  dk->grow();
  dk->ink = 0xffaeb3bf;
  dk->onInk = SK_ColorWHITE;
  dk->tip = "The loop dock left of the song start: loops that play on their own";
  auto* mapB = group(34)->add<WebButton>("", &kScope, [this] { toggleMap(); });
  mapB->first = true;
  mapB->grow();
  mapB->ink = 0xffdcdee6;
  mapB->onFn = [this] { return fMap && !fMap->hidden(); };
  mapB->tip = "The Map: stereo picture, spectrum, the song's wave, levels and the song overview";
  auto* lat = plain("Latency", nullptr, 66, nullptr);
  fLatBtn = lat;
  lat->caps = true;
  lat->textSize = 9;
  lat->textWeight = 700;
  lat->ink = 0xff6f7482;
  lat->onInk = 0xffe6f1ff;
  lat->litTop = SkColorSetARGB(90, 59, 120, 224);
  lat->tip = "For playing live: draws the arrangement simply; meters are never slowed";
  lat->onClick = [this, lat] {
    std::vector<MenuItem> items;
    const char* nm[3] = {"Off", "Auto (clip and Live views, playing loops)", "On"};
    for (int i = 0; i < 3; ++i) {
      MenuItem m; m.label = nm[i]; m.check = true; m.checked = latency == i;
      m.run = [this, i] { setLatency(i); };
      items.push_back(m);
    }
    SkRect r = lat->winRect();
    openMenu(*window(), items, {r.left(), r.top() - 76});
  };
  // the native Mixer button (Ilja kept it)
  WebGroup* gx = group(70);
  auto* mx = gx->add<WebButton>("Mixer", &kMixer, [this] { toggleMixer(); });
  fMixerBtn = mx;
  mx->first = true;
  mx->grow();
  mx->ink = 0xffdcdee6;
  mx->textInk = 0xffdcdee6;
  mx->onInk = SK_ColorWHITE;
  mx->tip = "Show / hide the Mixer (X)";
  fCpu = bar->add<CpuMeter>();
  fCpu->tip = "CPU: how much of its time 421Thalamus needs to make the sound. Near 100 % the sound breaks up. Click for the CPU and frame box";
  fCpu->onClick = [this] { if (runCmd) runCmd("view.cpu"); };
  // the Map
  fMap = h->add<ArrMapPanel>(this);
  fBottom = h;
  fBottomOwn = std::move(holder);
}

void ArrangeScreen::toggleMap() {
  if (!fMap) return;
  fMap->setHidden(!fMap->hidden());
  if (fBottom) fBottom->relayout();
  frameStateChanged();
}

void ArrangeScreen::frameStateChanged() {
  if (fTopBar) fTopBar->invalidate();
  if (fTransport) fTransport->invalidate();
  if (fRecBtn) fRecBtn->setText(autoRec == AutoRec::Off ? "Read" : autoRec == AutoRec::Touch ? "Touch" : "Latch");
}

// ============================================================================================ Map

namespace {
// a drop-down chip of the Map ("Playhead End", "Line")
class MapChoice : public View {
 public:
  MapChoice(std::function<std::string()> text, std::function<std::vector<MenuItem>()> items, std::string t) : fText(std::move(text)), fItems(std::move(items)) {
    tip = std::move(t);
    height(14);
    fit();
  }
  void fit() { width(5.2f * (float)fText().size() + 18); invalidate(); }
  void paint(SkCanvas* c, const Ctx& x) override {
    c->drawRRect(SkRRect::MakeRectXY(bounds(), 3, 3), fillP(SkColorSetARGB(hovered() ? 160 : 115, 0, 0, 0)));
    std::string up = fText();
    for (char& ch : up) ch = (char)std::toupper((unsigned char)ch);
    const SkColor col = SkColorSetARGB(hovered() ? 220 : 140, 255, 255, 255);
    c->drawSimpleText(up.data(), up.size(), SkTextEncoding::kUTF8, 5, 10, x.text.inter(600, 7), fillP(col));
    SkPath p;
    const float ax = bounds().width() - 9;
    p.moveTo(ax, 5.5f);
    p.lineTo(ax + 5, 5.5f);
    p.lineTo(ax + 2.5f, 9);
    p.close();
    c->drawPath(p, fillP(col));
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Down) { SkRect r = winRect(); openMenu(*window(), fItems(), {r.left(), r.bottom() + 4}); }
    return true;
  }
  std::string describe() const override { return fText(); }

 private:
  std::function<std::string()> fText;
  std::function<std::vector<MenuItem>()> fItems;
};

class MapPane : public View {  // one pane of the Map: its own dark face; a hairline on its right
 public:
  explicit MapPane(bool line = true) : fLine(line) { clips = true; outset = 0; }
  void paint(SkCanvas* c, const Ctx& x) override {
    c->drawRect(bounds(), fillP(0xff0c0e10));
    if (fLine) c->drawRect(SkRect::MakeLTRB(bounds().right() - 1, 0, bounds().right(), bounds().height()), fillP(0xff1d2024));
    if (onPaint) onPaint(c, x, bounds());
  }
  void paintOver(SkCanvas* c, const Ctx& x) override { if (onOver) onOver(c, x, bounds()); }
  bool hitSelf(SkPoint) const override { return false; }
  std::function<void(SkCanvas*, const Ctx&, const SkRect&)> onPaint, onOver;

 private:
  bool fLine;
};

float dbOf(float lin) { return lin > 1e-6f ? 20 * std::log10(lin) : -200; }
// the levels' scale: -60..+3 dB, the page's tick marks at 0, -12, -24, -48
float levelY(float db, float top, float bot) { return bot - (std::clamp(db, -60.f, 3.f) + 60) / 63 * (bot - top); }
float meterPos(float lin) { return std::clamp((dbOf(lin) + 60) / 63, 0.f, 1.f); }
}  // namespace

ArrMapPanel::ArrMapPanel(ArrangeScreen* s) : fS(s) {
  row();
  height(panelHeight);
  YGNodeStyleSetPadding(node(), YGEdgeTop, 3);  // the grip: drag to make the Map taller or shorter
  clips = true;
  outset = 0;
  tip = "";
  auto chips = [](View* pane) {
    View* r = pane->add<View>();
    r->row().gap(3);
    r->height(14);
    YGNodeStyleSetMargin(r->node(), YGEdgeLeft, 3);
    YGNodeStyleSetMargin(r->node(), YGEdgeTop, 3);
    return r;
  };
  auto over = [&chips](View* pane) {  // a chip row that lies over the picture
    View* r = chips(pane);
    YGNodeStyleSetPositionType(r->node(), YGPositionTypeAbsolute);
    YGNodeStyleSetPosition(r->node(), YGEdgeLeft, 0);
    YGNodeStyleSetPosition(r->node(), YGEdgeTop, 0);
    return r;
  };
  auto inv = [this] { sync(true); };
  // stereo picture
  auto* st = add<MapPane>();
  fStereo = st;
  st->width(110);
  View* cs = chips(st);
  cs->add<MapToggle>("H", &heatStereo, inv, "Heat map colours (off: white)");
  cs->add<MapToggle>("G", &gridStereo, inv, "The cross and the L and R marks");
  cs->add<MapToggle>("N", &numsStereo, inv, "The correlation number");
  fScope = st->add<MeterView>(MeterView::Scope, 90, 86);
  YGNodeStyleSetMargin(fScope->node(), YGEdgeLeft, 10);
  st->onPaint = [this](SkCanvas* c, const Ctx&, const SkRect& b) {
    if (!gridStereo) return;
    const float cx = b.centerX(), cy = 14 + (b.height() - 14) / 2, r = std::min(b.width(), b.height() - 14) / 2 - 6;
    SkPaint g = lineP(SkColorSetARGB(28, 255, 255, 255));
    c->drawLine(cx - r, cy, cx + r, cy, g);
    c->drawLine(cx, cy - r, cx, cy + r, g);
    SkPaint d = lineP(SkColorSetARGB(18, 255, 255, 255));
    c->drawLine(cx - r * 0.7f, cy - r * 0.7f, cx + r * 0.7f, cy + r * 0.7f, d);
    c->drawLine(cx - r * 0.7f, cy + r * 0.7f, cx + r * 0.7f, cy - r * 0.7f, d);
  };
  st->onOver = [this](SkCanvas* c, const Ctx& x, const SkRect& b) {
    if (!gridStereo && !numsStereo) return;
    SkFont f = x.text.mono();
    f.setSize(8);
    const float cx = b.centerX(), cy = 14 + (b.height() - 14) / 2, r = std::min(b.width(), b.height() - 14) / 2 - 6;
    if (gridStereo) {
      c->drawSimpleText("L", 1, SkTextEncoding::kUTF8, cx - r * 0.7f - 8, cy - r * 0.7f + 2, f, fillP(SkColorSetARGB(90, 255, 255, 255)));
      c->drawSimpleText("R", 1, SkTextEncoding::kUTF8, cx + r * 0.7f + 3, cy - r * 0.7f + 2, f, fillP(SkColorSetARGB(90, 255, 255, 255)));
    }
    if (numsStereo && fS->playing()) {
      char t[16];
      std::snprintf(t, sizeof t, "%+.2f", fCorr);
      c->drawSimpleText(t, std::strlen(t), SkTextEncoding::kUTF8, b.right() - 30, b.bottom() - 4, f, fillP(fCorr < 0 ? 0xffff6b6b : SkColorSetARGB(130, 255, 255, 255)));
    }
  };
  // spectrum: the line (task MWV: as in the web app), or the scrolling picture
  auto* sp = add<MapPane>();
  fSpec = sp;
  sp->grow(385);
  fSpecV = sp->add<MapSpectrum>();
  fSpecV->grow();
  fSpecV->widthPct(100);
  fSpecV->onMenu = [this](SkPoint at) { specMenu(at); };
  YGNodeStyleSetMargin(fSpecV->node(), YGEdgeRight, 1);
  fSpecH = sp->add<HistoryView>(HistoryView::Spectrum, 60, 30);
  fSpecH->grow();
  fSpecH->widthPct(100);
  fSpecH->setHidden(true);
  YGNodeStyleSetMargin(fSpecH->node(), YGEdgeTop, 19);
  YGNodeStyleSetMargin(fSpecH->node(), YGEdgeRight, 1);
  View* cp = over(sp);
  cp->add<MapToggle>("Grid", &fSpecV->grid, inv, "The frequency lines");
  cp->add<MapToggle>("Avg", &fSpecV->hold, inv, "The dotted average and hold line");
  cp->add<MapToggle>("Track", &trackSpec, inv, "The spectrum of the selected track, and of the tracks of selected clips, in its own colour under the master line");
  sp->onOver = [this](SkCanvas* c, const Ctx& x, const SkRect& b) {
    if (!fSpecV->grid || !scrollSpec) return;
    SkFont f = x.text.mono();
    f.setSize(8);
    const float top = 19, bot = b.height();
    const char* hz[4] = {"10k", "1k", "100", ""};
    for (int i = 1; i < 4; ++i) {
      float y = top + (bot - top) * i / 4;
      c->drawLine(0, y + 0.5f, b.width() - 1, y + 0.5f, lineP(SkColorSetARGB(20, 255, 255, 255)));
      c->drawSimpleText(hz[i - 1], std::strlen(hz[i - 1]), SkTextEncoding::kUTF8, b.width() - 24, y - 2, f, fillP(SkColorSetARGB(70, 255, 255, 255)));
    }
  };
  // the song's wave: scrolls with the playhead (task MWV)
  auto* wv = add<MapPane>();
  fWave = wv;
  wv->grow(632);
  fWaveV = wv->add<MapWave>(fS);
  fWaveV->grow();
  fWaveV->widthPct(100);
  fWaveV->onMenu = [this](SkPoint at) { waveMenu(at); };
  fWaveV->onKeep = [this] { if (onState) onState(state()); };
  YGNodeStyleSetMargin(fWaveV->node(), YGEdgeRight, 1);
  View* cw = over(wv);
  cw->add<MapToggle>("Heat", &fWaveV->heat, inv, "Heat map colours: blue is quiet, yellow and orange are loud (off: white)");
  cw->add<MapToggle>("Beat", &fWaveV->beatLines, inv, "The beat lines");
  cw->add<MapToggle>("Bars", &fWaveV->barLines, inv, "The bar lines and bar numbers");
  cw->add<MapToggle>("Clip", &fWaveV->clipMarks, inv, "Mark where the sound clips");
  cw->add<MapToggle>("Follow", &fWaveV->follow, [this] { fWaveV->setFollow(fWaveV->follow); sync(true); },
                     "Follow the playhead: the wave scrolls with it, also when you move it or jump back (off: the view stays put; drag to move it)");
  fPlaceBtn = cw->add<MapChoice>([this] { return std::string("Playhead ") + MapWave::placeName(fWaveV->place); }, [this] { return placeItems(); },
                                 "Where the playhead sits on the wave: at the end, in the middle or at the beginning, or hidden");
  fStyleBtn = cw->add<MapChoice>([this] { return std::string(MapWave::styleName(fWaveV->style)); }, [this] { return styleItems(); },
                                 "Waveform style: line, small bars or a hairline outline (the heat map stays on all of them)");
  // levels: dBFS L R, LUFS M S I
  auto* lv = add<MapPane>();
  fLevels = lv;
  lv->width(115);
  lv->row();
  fL = lv->add<MeterView>(MeterView::Bar, 14, 70);
  fR = lv->add<MeterView>(MeterView::Bar, 14, 70);
  YGNodeStyleSetMargin(fL->node(), YGEdgeLeft, 21);
  YGNodeStyleSetMargin(fL->node(), YGEdgeTop, 22);
  YGNodeStyleSetMargin(fR->node(), YGEdgeLeft, 3);
  YGNodeStyleSetMargin(fR->node(), YGEdgeTop, 22);
  lv->onPaint = [this](SkCanvas* c, const Ctx& x, const SkRect& b) {
    SkFont h = x.text.mono();
    h.setSize(8.5f);
    const SkColor lab = SkColorSetARGB(150, 255, 255, 255);
    c->drawSimpleText("dBFS", 4, SkTextEncoding::kUTF8, 3, 11, h, fillP(lab));
    c->drawSimpleText("LUFS", 4, SkTextEncoding::kUTF8, 59, 11, h, fillP(lab));
    const float top = 22, bot = 92;
    SkFont sf = x.text.mono();
    sf.setSize(7.5f);
    for (int db : {0, -12, -24, -48}) {
      std::string t = std::to_string(db);
      c->drawSimpleText(t.data(), t.size(), SkTextEncoding::kUTF8, 1, levelY((float)db, top, bot) + 3, sf, fillP(SkColorSetARGB(120, 255, 255, 255)));
    }
    // the peak number over L R
    char pk[16];
    if (fPeakDb < -100) std::snprintf(pk, sizeof pk, "-∞"); else std::snprintf(pk, sizeof pk, "%.1f", fPeakDb);
    float pw = sf.measureText(pk, std::strlen(pk), SkTextEncoding::kUTF8);
    c->drawSimpleText(pk, std::strlen(pk), SkTextEncoding::kUTF8, 52 - pw, 20, sf, fillP(fPeakDb > 0 ? 0xffff6b6b : SkColorSetARGB(210, 255, 255, 255)));
    // the wells behind L R
    for (float wx : {21.f, 38.f}) c->drawRect(SkRect::MakeXYWH(wx, top, 14, bot - top), fillP(0xff1a1d21));
    // LUFS M S I: dark wells with a green line at the loudness
    const float lv3[3] = {fLufsM, fLufsS, fLufsI};
    for (int i = 0; i < 3; ++i) {
      SkRect w = SkRect::MakeXYWH(59 + i * 18.f, top, 14, bot - top);
      c->drawRect(w, fillP(0xff1a1d21));
      if (lv3[i] > -69) {
        float y = levelY(lv3[i] + 14, top, bot);  // the page shows LUFS on the dBFS scale moved by 14 (-14 LUFS at 0 dB's place)
        c->drawRect(SkRect::MakeLTRB(w.left(), y - 1, w.right(), y + 1), fillP(0xff3ecf8e));
      }
    }
    SkFont lf = x.text.mono();
    lf.setSize(8.5f);
    const char* ls[5] = {"L", "R", "M", "S", "I"};
    const float lx[5] = {25, 42, 63, 81, 99};
    for (int i = 0; i < 5; ++i) c->drawSimpleText(ls[i], 1, SkTextEncoding::kUTF8, lx[i], b.height() - 4, lf, fillP(SkColorSetARGB(150, 255, 255, 255)));
  };
  // the song overview + automation strip
  auto* ovp = add<MapPane>(false);
  fOvPane = ovp;
  ovp->width(198);
  fS->fOverview = ovp->add<ArrOverview>(fS);
}

std::vector<MenuItem> ArrMapPanel::placeItems() {
  std::vector<MenuItem> v;
  static const char* l[4] = {"End: most of the strip shows what just played", "Middle", "Beginning: near the left edge", "Off: no playhead line on the wave"};
  for (int i = 0; i < 4; ++i) {
    MenuItem m;
    m.label = l[i];
    m.check = true;
    m.checked = fWaveV->place == i;
    m.run = [this, i] { fWaveV->place = (MapWave::Place)i; sync(true); };
    v.push_back(std::move(m));
  }
  return v;
}

std::vector<MenuItem> ArrMapPanel::styleItems() {
  std::vector<MenuItem> v;
  static const char* l[3] = {"Line: one line going up and down", "Bars: small vertical bars", "Outline: a hairline outline of the wave"};
  for (int i = 0; i < 3; ++i) {
    MenuItem m;
    m.label = l[i];
    m.check = true;
    m.checked = fWaveV->style == i;
    m.run = [this, i] { fWaveV->style = (MapWave::Style)i; sync(true); };
    v.push_back(std::move(m));
  }
  return v;
}

namespace {
MenuItem mapSwitch(const char* label, bool* v, std::function<void()> done) {
  MenuItem m;
  m.label = label;
  m.check = true;
  m.checked = *v;
  m.run = [v, done = std::move(done)] { *v = !*v; done(); };
  return m;
}
}  // namespace

void ArrMapPanel::waveMenu(SkPoint at) {
  auto done = [this] { sync(true); };
  std::vector<MenuItem> v{mapSwitch("Heat map colours", &fWaveV->heat, done), mapSwitch("Beat lines", &fWaveV->beatLines, done),
                          mapSwitch("Bar lines and numbers", &fWaveV->barLines, done), mapSwitch("Clip marks", &fWaveV->clipMarks, done),
                          mapSwitch("Follow the playhead", &fWaveV->follow, [this] { fWaveV->setFollow(fWaveV->follow); sync(true); }), {"-"}};
  MenuItem p;
  p.label = "Playhead on the wave";
  p.kids = placeItems();
  MenuItem st;
  st.label = "Waveform style";
  st.kids = styleItems();
  MenuItem z;
  z.label = "Reset zoom";
  z.run = [this] { fWaveV->zoom = 1; sync(true); };
  v.push_back(std::move(p));
  v.push_back(std::move(st));
  v.push_back(std::move(z));
  openMenu(*window(), std::move(v), at);
}

void ArrMapPanel::specMenu(SkPoint at) {
  auto done = [this] { sync(true); };
  openMenu(*window(), {mapSwitch("Frequency lines", &fSpecV->grid, done), mapSwitch("Average and hold line", &fSpecV->hold, done),
                       mapSwitch("Selected tracks in their colours", &trackSpec, done), {"-"},
                       mapSwitch("Scrolling picture instead of the line", &scrollSpec, done)}, at);
}

// the views take the switches; `keep`: changed by hand, so the settings remember it
void ArrMapPanel::sync(bool keep) {
  fScope->dots = heatStereo ? MeterView::Dots::Heat : MeterView::Dots::White;
  if (fSpecH->hidden() == scrollSpec) { fSpecH->setHidden(!scrollSpec); fSpecV->setHidden(scrollSpec); relayout(); }
  if (!trackSpec) { fSpecV->sources({}); fS->engine().watch({}); }
  fWaveV->changed();
  fWaveV->playheadMoved();
  static_cast<MapChoice*>(fPlaceBtn)->fit();
  static_cast<MapChoice*>(fStyleBtn)->fit();
  relayout();
  invalidate();
  if (keep && onState) onState(state());
}

std::string ArrMapPanel::state() const {
  char t[96];
  const MapWave& w = *fWaveV;
  std::snprintf(t, sizeof t, "1 %d%d%d %d%d%d%d %d%d%d%d%d %d %d %.4f", heatStereo, gridStereo, numsStereo, fSpecV->grid, fSpecV->hold, trackSpec, scrollSpec,
                w.heat, w.beatLines, w.barLines, w.clipMarks, w.follow, (int)w.place, (int)w.style, w.zoom);
  return t;
}

void ArrMapPanel::applyState(const std::string& s) {
  int a[12], place = 0, style = 0;
  double z = 1;
  if (std::sscanf(s.c_str(), "1 %1d%1d%1d %1d%1d%1d%1d %1d%1d%1d%1d%1d %d %d %lf", a, a + 1, a + 2, a + 3, a + 4, a + 5, a + 6, a + 7, a + 8, a + 9, a + 10, a + 11,
                  &place, &style, &z) != 15) return;
  MapWave& w = *fWaveV;
  bool* v[12] = {&heatStereo, &gridStereo, &numsStereo, &fSpecV->grid, &fSpecV->hold, &trackSpec, &scrollSpec, &w.heat, &w.beatLines, &w.barLines, &w.clipMarks, &w.follow};
  for (int i = 0; i < 12; ++i) *v[i] = a[i] != 0;
  w.place = (MapWave::Place)std::clamp(place, 0, 3);
  w.style = (MapWave::Style)std::clamp(style, 0, 2);
  w.zoom = std::isfinite(z) ? std::clamp(z, 0.08, 60.0) : 1;
  sync(false);
}

void ArrMapPanel::playheadMoved() { if (!hidden()) fWaveV->playheadMoved(); }

SkRect ArrMapPanel::levelsRect() const {
  SkRect f = fLevels->frame();
  return SkRect::MakeLTRB(f.left(), f.top(), f.right(), f.bottom());
}

bool ArrMapPanel::wantsScopes() const { return !hidden(); }

void ArrMapPanel::master(const song::Meter& m) {
  if (hidden()) return;
  fL->setLevel(meterPos(m.l));
  fR->setLevel(meterPos(m.r));
  // task MWV: the wave, the spectrum and the stereo dots are drawn from the master's own samples
  const double t = window() ? now() : 0;
  fWaveV->record(m.pcm, m.rate, fS->playing(), t);
  if (scrollSpec) {
    std::vector<int8_t> sc;
    if (m.pcm.size() >= 512) { sc.resize(512); const float k = 127.f / (32767 * std::max(1e-4f, std::max(m.l, m.r)));
      for (size_t i = 0; i < 512; ++i) sc[i] = (int8_t)std::clamp((int)std::lround(m.pcm[m.pcm.size() - 512 + i] * k), -127, 127); }
    fSpecH->push(m.l, m.r, sc);
  } else {
    fSpecV->feed("@master", m.pcm, 2, m.rate, t);
    if (song::Song* s = fS->song(); s && trackSpec) {
      std::vector<MapSpectrum::Source> src;
      auto addTrack = [&](const song::Track& q) {
        for (auto& o : src) if (o.id == q.id) return;
        if (src.size() < 3) src.push_back({q.id, q.color});
      };
      if (fS->selTrack >= 0 && fS->selTrack < (int)s->tracks.size()) addTrack(s->tracks[fS->selTrack]);
      for (auto& id : fS->sel) { int a, b; if (s->findClip(id, a, b)) addTrack(s->tracks[a]); }
      std::vector<std::string> ids;
      for (auto& o : src) ids.push_back(o.id);
      fSpecV->sources(src);
      fS->engine().watch(ids);
      for (auto& [id, v] : m.watched) fSpecV->feed(id, v, 1, m.rate, t);
    }
  }
  std::vector<SkPoint> pts;
  const size_t frames = std::min<size_t>(m.pcm.size() / 2, 1024);
  for (size_t f = m.pcm.size() / 2 - frames; f < m.pcm.size() / 2; f += 2) {
    const float L = m.pcm[2 * f] / 32767.f, R = m.pcm[2 * f + 1] / 32767.f, sd = (R - L) * 0.7071f, md = (L + R) * 0.7071f;
    if (std::max(std::fabs(sd), std::fabs(md)) >= 1e-4f) pts.push_back({sd * 1.25f, md * 1.25f});
  }
  fScope->setScope(pts);
  const float pk = std::max(dbOf(m.l), dbOf(m.r));
  bool lufs = m.lufsM != fLufsM || m.lufsS != fLufsS;
  if (m.lufsS > -69) { fISum += m.lufsS; ++fIN; }
  const float li = fIN ? float(fISum / fIN) : -70;
  if (std::fabs(li - fLufsI) > 0.05f) lufs = true;
  fLufsM = m.lufsM;
  fLufsS = m.lufsS;
  fLufsI = li;
  const bool peak = pk > fPeakDb + 0.05f;
  if (peak) fPeakDb = pk;
  if (std::fabs(m.corr - fCorr) > 0.01f) { fCorr = m.corr; if (numsStereo) fStereo->invalidate(SkRect::MakeLTRB(60, 80, 110, 110)); }
  if (lufs || peak) fLevels->invalidate();
}

void ArrMapPanel::songChanged() {
  fWaveV->clear();
  fSpecV->clear();
  fSpecH->clear();
  fLufsM = fLufsS = fLufsI = -70;
  fISum = 0;
  fIN = 0;
  fPeakDb = -200;
  invalidate();
}

void ArrMapPanel::paint(SkCanvas* c, const Ctx& x) {
  c->drawRect(bounds(), fillP(0xff0c0e10));
  c->drawRect(SkRect::MakeWH(bounds().width(), 3), fillP(0xff15171a));
  const float cx = bounds().centerX();
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(cx - 20, 1, 40, 2), 1, 1), fillP(SkColorSetARGB(hovered() ? 90 : 40, 255, 255, 255)));
}

void ArrMapPanel::paintOver(SkCanvas* c, const Ctx& x) {}

bool ArrMapPanel::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down && e.clicks == 2 && p.y() < 4) { panelHeight = 110; height(panelHeight); relayout(); return true; }
  if (e.kind == PointerEvent::Down && p.y() < 4) {
    fResize = true;
    fY0 = winRect().top() + p.y();
    fH0 = panelHeight;
    return true;
  }
  if (e.kind == PointerEvent::Move && fResize) {
    const float wy = winRect().top() + p.y();
    panelHeight = std::clamp(fH0 - (wy - fY0), 70.f, 320.f);
    height(panelHeight);
    relayout();
    return true;
  }
  if (e.kind == PointerEvent::Up && fResize) { fResize = false; return true; }
  return false;
}

}  // namespace fn::ui
