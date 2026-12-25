// Fortuan Native (task WLP stream 1): the web app's tab bar, transport bar and Map in the native app (see frame_bars.h).
// Colours and sizes are the page's (8264f85b, measured in the page with Fractals open at 1440 x 900).
#include "arrange/float_glass.h"
#include "core/live_parts.h"
#include "core/parts_live.h"
#include "arrange/live_row.h"
#include "arrange/frame_bars.h"
#include "arrange/range_box.h"
#include "arrange/live_icons.h"
#include "arrange/mouse_tools.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <unordered_map>

#include "arrange/arrange.h"
#include "pianoroll/piano_roll.h"
#include "arrange/bar_buttons.h"
#include "arrange/bar_parts.h"
#include "arrange/draw_util.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkGradientShader.h"
#include "include/utils/SkParsePath.h"
#include "core/ui/live_sign.h"
#include "core/ui/materials.h"
#include "core/ui/label_text.h"
#include "arrange/loudness.h"
#include "arrange/settings_mark.h"
#include "arrange/song_overview.h"
#include "mixer/mixer.h"
#include "yoga/Yoga.h"
#include "core/safe_text.h"

namespace fn::ui {

namespace {

// ---------------------------------------------------------------------------------------------- the page's icons
const Icon kSamples{16, {{"M2 8v0M4.4 5.5v5M6.8 3v10M9.2 6v4M11.6 4.5v7M14 7.2v1.6", 1.5f}}};
const Icon kOverlap{16, {{"M3 2.5h5a1.5 1.5 0 0 1 1.5 1.5v4a1.5 1.5 0 0 1-1.5 1.5h-5a1.5 1.5 0 0 1-1.5-1.5v-4a1.5 1.5 0 0 1 1.5-1.5z", 1.2f},
                         {"M8 6.5h5a1.5 1.5 0 0 1 1.5 1.5v4a1.5 1.5 0 0 1-1.5 1.5h-5a1.5 1.5 0 0 1-1.5-1.5v-4a1.5 1.5 0 0 1 1.5-1.5z", 1.2f}}};
const Icon kChevron{10, {{"M2.5 4l2.5 2.5L7.5 4", 1.4f}}};
const Icon kMouseL{10, {{"M5 1h0a4 4 0 0 1 4 4v4a4 4 0 0 1-4 4h0a4 4 0 0 1-4-4V5a4 4 0 0 1 4-4z", 1.1f}, {"M5 1v5H1V5a4 4 0 0 1 4-4z", 0}}};
const Icon kMouseR{10, {{"M5 1h0a4 4 0 0 1 4 4v4a4 4 0 0 1-4 4h0a4 4 0 0 1-4-4V5a4 4 0 0 1 4-4z", 1.1f}, {"M5 1v5h4V5a4 4 0 0 0-4-4z", 0}}};
const Icon kPointer{16, {{"M3.6 1.4l9.2 8-4 .5 2.3 4.5-2 1-2.3-4.6-3.2 2.7z", 0}}};  // Select: a full arrow
const Icon kScissors{16, {{"M5 4.5a1.8 1.8 0 1 1-3.6 0a1.8 1.8 0 1 1 3.6 0zM5 11.5a1.8 1.8 0 1 1-3.6 0a1.8 1.8 0 1 1 3.6 0zM4.6 5.6 14 11M4.6 10.4 14 5", 1.4f}}};
const Icon kWarpTool{16, {{"M2 13V3M14 13V3M5 8h6M7 6l-2 2 2 2M9 6l2 2-2 2", 1.4f}}};
const Icon kPitchTool{16, {{"M2 11c2 0 2-6 4-6s2 6 4 6 2-6 4-6", 1.5f}}};
const Icon kPencilTool{16, {{"M3 13l.8-3.2 7.4-7.4 2.4 2.4-7.4 7.4zM9.8 3.8l2.4 2.4", 1.4f}}};
const Icon kGlueTool{16, {{"M1.5 5h5.5v6H1.5zM9 5h5.5v6H9zM7 8h2", 1.4f}}};
const Icon kEraserTool{16, {{"M2.5 10.5l6.5-6.5 4.5 4.5-4.5 4.5H5zM7.5 13h6", 1.4f}}};
const Icon kMuteTool{16, {{"M2.5 6h3l4-3v10l-4-3h-3zM11.5 6l3.5 4M15 6l-3.5 4", 1.4f}}};
const Icon kFadeTool{16, {{"M1.5 13.5C7.5 13.5 8.5 2.5 14.5 2.5M1.5 13.5h13", 1.4f}}};
const Icon kListenTool{16, {{"M3 10V8a5 5 0 0 1 10 0v2M3 9.5h2v4H3zM11 9.5h2v4h-2z", 1.4f}}};
// Marquee: a dashed box with a plus; nothing of it looks like the arrow
const Icon kMarqueeTool{16, {{"M1.7 4.4V1.7h2.7M6.8 1.7h2.4M11.6 1.7h2.7v2.7M14.3 6.8v2.4M14.3 11.6v2.7h-2.7M9.2 14.3H6.8M4.4 14.3H1.7v-2.7M1.7 9.2V6.8M8 5.2v5.6M5.2 8h5.6", 1.5f}}};
const Icon kLassoTool{16, {{"M4.6 10.6C2.8 9.8 1.7 8.4 1.7 6.8c0-2.7 2.9-4.9 6.4-4.9s6.3 2.2 6.3 4.9-2.8 4.9-6.3 4.9c-.6 0-1.2-.1-1.8-.2", 1.4f}, {"M6.4 11.2a1.5 1.5 0 1 1-3 0a1.5 1.5 0 1 1 3 0zM4.6 12.6c0 1-.6 1.6-1.5 2", 1.3f}}};
const Icon kMenuTool{16, {{"M3 4h10M3 8h10M3 12h10", 1.4f}}};
const Icon kUndo{16, {{"M5.5 4 2.5 7l3 3", 1.7f}, {"M3 7h6.5a3.5 3.5 0 0 1 0 7H8", 1.7f}}};
const Icon kRedo{16, {{"M10.5 4 13.5 7l-3 3", 1.7f}, {"M13 7H6.5a3.5 3.5 0 0 0 0 7H8", 1.7f}}};
const Icon kHelp{16, {{"M14.2 8a6.2 6.2 0 1 1-12.4 0a6.2 6.2 0 1 1 12.4 0z", 1.5f}, {"M6.1 6.3a1.9 1.9 0 1 1 2.7 1.7c-.5.3-.8.6-.8 1.2v.3M8 11.6v.1", 1.6f}}};
// an automation line and an arrow back to it
const Icon kBackAuto{16, {{"M2 13l3.5-4 3 2L14 5", 1.7f}, {"M9.5 2.5H4.5a2 2 0 0 0 0 4H6", 1.5f}, {"M7.8 .8 9.8 2.5 7.8 4.2", 1.5f}}};
const Icon kAuto{16, {{"M2 12l3.5-5 3 3L14 3", 1.7f}}};
const Icon kLocL{16, {{"M3 2h2v12H3zM5 2l8 0-8 6z", 0}}};
const Icon kLocR{16, {{"M11 2h2v12h-2zM11 2H3l8 6z", 0}}};
const Icon kHome{16, {{"M3.5 3v10M12.5 3.5 6 8l6.5 4.5z", 1.6f}}};
const Icon kStop{16, {{"M5 4h6a1 1 0 0 1 1 1v6a1 1 0 0 1-1 1H5a1 1 0 0 1-1-1V5a1 1 0 0 1 1-1z", 1.8f}}};
const Icon kPlay{16, {{"M5 3.4v9.2l7.6-4.6z", 1.6f}}};
const Icon kRec{16, {{"M12.6 8a4.6 4.6 0 1 1-9.2 0a4.6 4.6 0 1 1 9.2 0z", 1.8f}}};
const Icon kKeys{20, {{"M3.3 4h13.4a1.8 1.8 0 0 1 1.8 1.8v8.4a1.8 1.8 0 0 1-1.8 1.8H3.3a1.8 1.8 0 0 1-1.8-1.8V5.8A1.8 1.8 0 0 1 3.3 4z", 1.5f},
                      {"M4 6.6h1.8v1.6H4zM6.9 6.6h1.8v1.6H6.9zM9.8 6.6h1.8v1.6H9.8zM12.7 6.6h1.8v1.6h-1.8zM5.4 9.2h1.8v1.6H5.4zM8.3 9.2h1.8v1.6H8.3zM11.2 9.2h1.8v1.6h-1.8zM14.1 9.2h1.8v1.6h-1.8zM6.2 11.9h7.6v1.6H6.2z", 0}}};
const Icon kMetro{16, {{"M6 2.5h4l2.6 11H3.4z", 1.5f}, {"M8 10.5 12 3.5", 1.5f}}};
const Icon kFollow{16, {{"M2.4 2.6h5L4.9 5.8zM4.9 5.8v7.8M8.4 9h5.2M11.2 6.6l2.4 2.4-2.4 2.4", 1.6f}}};  // the playhead and where the view goes
const Icon kSpectrum{20, {{"M2 15c3 0 3-10 6-10s3 7 6 7 2-3 4-3", 1.7f}}};
const Icon kScope{24, {{"M5.5 4h13a3 3 0 0 1 3 3v10a3 3 0 0 1-3 3h-13a3 3 0 0 1-3-3V7a3 3 0 0 1 3-3z", 2, 0.55f}, {"M5 16c2 0 2.5-7 5-7s2.5 5 4.5 5 2-3 4.5-3", 2}}};
// the bar's switches as icons (Ilja, 24 Dec 2026)
const Icon kLiveParts{16, {{"M1.8 5.2h3v5.6h-3zM11.2 5.2h3v5.6h-3z", 1.2f}, {"M6.5 5.2h3v5.6h-3z", 0}}};                      // Live: three parts, the middle one plays
const Icon kModeWrite{16, {{"M3 13l.9-3.3 6.9-6.9 2.4 2.4-6.9 6.9z", 1.4f}, {"M9.4 4.2l2.4 2.4", 1.4f}}};  // a pen: it writes all the time
const Icon kModeTouch{16, {{"M9.6 8a1.6 1.6 0 1 1-3.2 0a1.6 1.6 0 1 1 3.2 0z", 0}, {"M4.6 11.6a5 5 0 0 1 0-7.2M11.4 4.4a5 5 0 0 1 0 7.2", 1.4f}}};  // a touch: only while held
const Icon kModeLatch{16, {{"M4.3 7.4h7.4v5.6H4.3z", 1.4f}, {"M5.9 7.4V5.5a2.1 2.1 0 0 1 4.2 0v1.9", 1.4f}}};  // a lock: it keeps the last value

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

int chroma(SkColor c) {
  const int r = SkColorGetR(c), g = SkColorGetG(c), b = SkColorGetB(c);
  return std::max({r, g, b}) - std::min({r, g, b});
}
void marginTop(View* v, float t) { YGNodeStyleSetMargin(v->node(), YGEdgeTop, t); }

// bars. beats. sixteenths. ticks, the page's locator format ("  1. 1. 1.   0")
std::string barsText(double beat, const song::SigMap* sigs = nullptr) {
  beat = std::max(0.0, beat);
  if (sigs && !sigs->flat()) {  // task RST-A: the bar and the beat of its own time signature
    const song::SigMap::Pos p = sigs->pos(beat);
    const double u = 4.0 / p.sig->d, in = std::max(0.0, p.in), rest = std::fmod(in, u) * 4;
    char t[48];
    std::snprintf(t, sizeof t, "%3d. %d. %d. %3d", p.bar + 1, int(in / u) + 1, int(rest) + 1, int((rest - std::floor(rest)) * 240));
    return t;
  }
  const int bar = int(beat / 4) + 1, bt = int(std::fmod(beat, 4)) + 1;
  const double six = std::fmod(beat, 1) * 4;
  const int s = int(six) + 1, ticks = int((six - std::floor(six)) * 240);
  char t[48];
  std::snprintf(t, sizeof t, "%3d. %d. %d. %3d", bar, bt, s, ticks);
  return t;
}

SkColor kInkLcd = 0xffcfe6ff;
SkColor lcdInk(const Theme& th) { return th.flat ? th.ink : kInkLcd; }  // a read-out's numbers

}  // namespace
// a chip of the Map's toggle rows (the page's .lfwb button: a small box with a tick and a label)
class MapToggle : public View {
 public:
  MapToggle(std::string label, bool* v, std::function<void()> changed, std::string t) : fLabel(std::move(label)), fV(v), fChanged(std::move(changed)) {
    tip = std::move(t);
    cursor = Cursor::Point;
    hitPad = 4;
    height(14);
    width(16 + 5.2f * (float)fLabel.size() + 6);
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    SkRect b = bounds();
    const float s = MapChips::of(this);
    if (x.th.flat) {  // the app's own tick box, small, on the control grey
      const float q = ctlCorner(3);
      c->drawRRect(SkRRect::MakeRectXY(b, q, q), fillP(withAlpha(x.th.strip, s)));
      const SkRect box = SkRect::MakeXYWH(3, 3, 8, 8);
      if (s >= 1) drawTick(c, x.th, box, *fV ? 1 : 0, hovered());
      else if (*fV) c->drawRect(box, fillP(withAlpha(x.th.lab, s)));  // faint: a full or an empty box, no accent
      else c->drawRect(box.makeInset(0.5f, 0.5f), lineP(withAlpha(x.th.lab, s)));
      labelAt(c, x, fLabel, 14, 10.4f, 9, withAlpha(*fV ? x.th.ink : x.th.lab, s), b.right() - 16);
      return;
    }
    c->drawRRect(SkRRect::MakeRectXY(b, 3, 3), fillP(withAlpha(pageC(0xff0c0e10), (hovered() ? 0.63f : 0.45f) * s)));
    SkRect box = SkRect::MakeXYWH(3, 3, 8, 8);
    c->drawRRect(SkRRect::MakeRectXY(box, 2, 2), fillP(pageC(SkColorSetARGB((int)((*fV ? 90 : 40) * s), 255, 255, 255))));
    if (*fV) {
      SkPath p;
      p.moveTo(4.6f, 7.2f);
      p.lineTo(6.4f, 9);
      p.lineTo(9.6f, 4.8f);
      SkPaint k = lineP(pageC(SkColorSetARGB((int)(220 * s), 12, 14, 16)), 1.3f);
      k.setAntiAlias(true);
      c->drawPath(p, k);
    }
    labelAt(c, x, fLabel, 14, 10.4f, 9, pageC(SkColorSetARGB((int)((*fV ? 140 : 90) * s), 255, 255, 255)), b.right() - 16);
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down) return true;
    if (e.kind == PointerEvent::Up && bounds().makeOutset(hitPad, hitPad).contains(p.x(), p.y())) { *fV = !*fV; invalidate(); if (fChanged) fChanged(); }
    return true;
  }
  std::string describe() const override { return fLabel; }

 private:
  std::string fLabel;
  bool* fV;
  std::function<void()> fChanged;
};
namespace {

constexpr float kTabH = 27;  // the song tabs are as high as the bar
// one song tab (the page's .ptab): the song's name, a dot for unsaved changes, ✕. The strip below does the pointer work.
class SongTab : public View {
 public:
  SongTab() {
    cursor = Cursor::Point;
    row();
    alignItems(1);
    height(kTabH);
    shrink(1);
    minWidth(44);
    scrolls = 4;  // a song's name may be shortened
    YGNodeStyleSetMaxWidth(node(), 220);
    YGNodeStyleSetPadding(node(), YGEdgeLeft, 10);
    YGNodeStyleSetPadding(node(), YGEdgeRight, 24);
    name = add<Label>("", 1, Label::Custom, 400);
    name->colorFn = [this](const Theme& th) { return th.flat ? (on ? th.ink : th.lab) : on ? pageC(SK_ColorWHITE) : pageC(0xffaeb1ba); };
    name->lines(1);
    name->shrink(1);
    stand();
  }
  Label* name = nullptr;
  bool on = false, xHover = false;
  // the open song's tab: a cartouche before the name. It turns while the song plays, and its tape is wound as far as the
  // song is; stopped it stands. Always there, so no tab moves when Play is pressed.
  static constexpr float kSignH = 12, kSignL = 10;
  static constexpr float kOnMin = 96;  // the open tab stays wide enough for the sign and a piece of the name
  bool sign = false;
  void setSign(bool s) {
    if (s == sign) return;
    sign = s;
    YGNodeStyleSetPadding(node(), YGEdgeLeft, s ? kSignL + signWidth(Sign::Cartouche, kSignH) + 6 : 10);
    relayout();
  }
  SkRect signBox() const {
    SkRect b = bounds();
    if (!flatLook()) b.fTop += kTop;
    return SkRect::MakeXYWH(kSignL, b.centerY() - kSignH / 2, signWidth(Sign::Cartouche, kSignH), kSignH);
  }
  void drawSignOn(SkCanvas* c, const Theme& th) {
    if (!sign) return;
    const SkRect s = signBox();
    drawSign(c, Sign::Cartouche, {s.left(), s.top()}, kSignH, playing ? th.accent : th.mut, turned, wound);
  }
  bool playing = false;
  double turned = 0;
  float wound = 0;
  void themeChanged() override {
    stand();
    name->setWeight(on && flatLook() ? 600 : 400);
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    if (x.th.flat) {
      paintFlat(c, x.th);
      drawSignOn(c, x.th);
      cross(c);
      return;
    }
    SkRect b = bounds();
    b.fTop += kTop;
    SkRRect rr;
    SkVector rad[4] = {{7, 7}, {7, 7}, {0, 0}, {0, 0}};
    rr.setRectRadii(b, rad);
    c->drawRRect(rr, fillP(on ? shaded(pageC(ArrRuler::kBarTop)) : lit ? pageC(0xff202226) : pageC(0xff1b1d21)));
    if (on) {
      c->save();
      c->clipRRect(rr, true);
      c->drawRect(SkRect::MakeLTRB(b.left(), b.top(), b.right(), b.top() + 1.25f), fillP(pageC(0xff4c8dff)));
      c->restore();
    }
    drawSignOn(c, x.th);
    cross(c);
  }
  bool lit = false;  // the pointer is over it
  bool hitSelf(SkPoint) const override { return false; }
  SkRect closeRect() const {
    SkRect b = bounds();
    if (!flatLook()) b.fTop += kTop;
    return SkRect::MakeXYWH(b.right() - 21, std::round(b.centerY() - 8), 16, 16);
  }
  std::string describe() const override { return "tab " + name->text(); }

 private:
  static constexpr float kTop = 3;  // room over a tab that has round corners
  void stand() { YGNodeStyleSetPadding(node(), YGEdgeTop, flatLook() ? 0 : kTop); relayout(); }
  // The flat look (docs/native-ui/design-language.md): as high as the bar, square. The song that shows is a piece of the
  // song's own ground let into the bar, between two thin lines; the others stand on the bar with one line after them.
  void paintFlat(SkCanvas* c, const Theme& th) {
    const SkRect b = bounds();
    if (on) c->drawRect(b, fillP(shaded(th.bg)));
    else if (lit) c->drawRect(SkRect::MakeLTRB(b.left(), b.top(), b.right(), b.bottom() - 1), fillP(shaded(th.strip)));
    const SkPaint line = fillP(shaded(th.line));
    if (on) c->drawRect(SkRect::MakeXYWH(b.left(), b.top(), 1, b.height()), line);
    c->drawRect(SkRect::MakeXYWH(b.right() - 1, on ? b.top() : b.top() + 7, 1, on ? b.height() : b.height() - 14), line);
  }
  void cross(SkCanvas* c) {
    SkRect xr = closeRect();
    if (xHover) c->drawRRect(SkRRect::MakeRectXY(xr, ctlCorner(4), ctlCorner(4)), fillP(pageC(SkColorSetARGB(30, 255, 255, 255))));
    SkPaint xp = lineP(xHover ? pageC(0xffdcdee6) : flatLook() ? pageTheme().mut : pageC(0xff8b8e97), 1.2f);
    xp.setAntiAlias(true);
    xp.setStrokeCap(SkPaint::kRound_Cap);
    const float cx = xr.centerX(), cy = xr.centerY();
    c->drawLine(cx - 3, cy - 3, cx + 3, cy + 3, xp);
    c->drawLine(cx + 3, cy - 3, cx - 3, cy + 3, xp);
  }
};

// the row of song tabs: click = that song, ✕ = close, double-click = rename, right-click = menu, drag = another place. The
// tab views stay the same ones while songs come and go, so a click can close or move its own tab.
class TabStrip : public View {
 public:
  explicit TabStrip(ArrangeScreen* s) : fS(s) {
    row();
    themeChanged();
    shrink(1);
    height(kTabH);
    tip = "Click: this song. Double-click: rename. Drag: move the tab. Right-click: save, copy, backups. ✕ closes it; unsaved work is kept";
    set({{"No song open", false}}, 0);
  }
  void themeChanged() override { gap(flatLook() ? 0 : 2); }  // flat tabs share the line between them
  Label* set(const std::vector<ArrangeScreen::TabInfo>& t, int shown) {
    while (fTabs.size() < t.size()) fTabs.push_back(add<SongTab>());
    fN = (int)t.size();
    for (size_t i = 0; i < fTabs.size(); ++i) {
      SongTab* v = fTabs[i];
      v->minWidth(fN <= 2 ? 118 : 44);  // one or two songs keep their names readable; many tabs get small (task CTX)
      v->setHidden((int)i >= fN);
      if ((int)i >= fN) continue;
      v->on = (int)i == shown;
      const bool song = v->on && t[i].name != "No song open";
      if (song) v->minWidth(std::max(fN <= 2 ? 118.f : 44.f, SongTab::kOnMin));
      v->setSign(song);
      v->playing = song && fPlays;
      v->wound = fWound;
      v->turned = fRun.turned();
      v->name->setText((t[i].dirty ? "• " : "") + t[i].name);
      v->name->setWeight(v->on && flatLook() ? 600 : 400);
      v->name->refresh();
      v->invalidate();
    }
    relayout();
    return fTabs[std::clamp(shown, 0, (int)fTabs.size() - 1)]->name;
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    const int i = at(p);
    const bool x = i >= 0 && fTabs[i]->closeRect().contains(p.x() - fTabs[i]->frame().left(), p.y());
    hover(i, x);
    auto tell = [&](int tab, ArrangeScreen::TabAct a, int to = -1) {
      const SkRect r = winRect();
      if (fS->onTab) fS->onTab(tab, a, {r.left() + p.x(), r.top() + p.y()}, to);
    };
    if (e.kind == PointerEvent::Down) {
      if (i < 0) return false;
      if (e.button == 1) { tell(i, ArrangeScreen::TabAct::Menu); return true; }
      fDown = i;
      fX = x;
      fX0 = p.x();
      fMoved = false;
      if (!x && e.button == 0) tell(i, e.clicks == 2 ? ArrangeScreen::TabAct::Rename : ArrangeScreen::TabAct::Pick);
      return true;
    }
    if (e.kind == PointerEvent::Move && fDown >= 0 && !fX) {
      if (std::fabs(p.x() - fX0) > 6) fMoved = true;
      if (fMoved && i >= 0 && i != fDown) {  // over another tab's far half: they change places
        const SkRect f = fTabs[i]->frame();
        if (i > fDown ? p.x() > f.centerX() : p.x() < f.centerX()) { const int from = fDown; fDown = i; tell(from, ArrangeScreen::TabAct::Move, i); }
      }
      return true;
    }
    if (e.kind == PointerEvent::Up) {
      const int d = fDown;
      fDown = -1;
      if (d >= 0 && fX && x && i == d) tell(i, ArrangeScreen::TabAct::Close);
      return true;
    }
    return e.kind == PointerEvent::Move;
  }
  void hoverChanged() override { if (!hovered()) hover(-1, false); }
  // from the playhead's step, 30 a second at most: no frames of its own. part = how far the song is, 0..1
  void songAt(double part, double now, bool plays) {
    const bool turns = plays && fRun.step(now), other = plays != fPlays;
    if (!plays) fRun.rest();
    fPlays = plays;
    fWound = (float)part;
    if (!turns && !other) return;
    for (int i = 0; i < fN; ++i) {
      SongTab* v = fTabs[i];
      if (!v->sign) continue;
      const bool moved = other || v->turned != fRun.turned() || std::fabs(v->wound - fWound) > 0.002f;
      v->playing = plays;
      v->turned = fRun.turned();
      if (moved) { v->wound = fWound; v->invalidate(v->signBox()); }
    }
  }
  double turned() const { return fRun.turned(); }
  SkRect signBox() const {
    for (int i = 0; i < fN; ++i)
      if (fTabs[i]->sign) { const SkRect w = fTabs[i]->winRect(); return fTabs[i]->signBox().makeOffset(w.left(), w.top()); }
    return SkRect::MakeEmpty();
  }

 private:
  SignRun fRun;
  bool fPlays = false;
  float fWound = 0;
  int at(SkPoint p) const {
    for (int i = 0; i < fN; ++i) if (fTabs[i]->frame().contains(p.x(), std::clamp(p.y(), 1.f, kTabH - 1))) return i;
    return -1;
  }
  void hover(int i, bool x) {
    for (int k = 0; k < fN; ++k) {
      const bool l = k == i, xh = l && x;
      if (fTabs[k]->lit != l || fTabs[k]->xHover != xh) { fTabs[k]->lit = l; fTabs[k]->xHover = xh; fTabs[k]->invalidate(); }
    }
  }
  ArrangeScreen* fS;
  std::vector<SongTab*> fTabs;
  int fN = 0, fDown = -1;
  bool fX = false, fMoved = false;
  float fX0 = 0;
};

const Icon& toolIcon(ArrangeScreen::Tool t) {
  using T = ArrangeScreen::Tool;
  switch (t) {
    case T::Scissors: return kScissors;
    case T::Warp: return kWarpTool;
    case T::Pitch: return kPitchTool;
    case T::Pencil: return kPencilTool;
    case T::Glue: return kGlueTool;
    case T::Eraser: return kEraserTool;
    case T::Mute: return kMuteTool;
    case T::Fade: return kFadeTool;
    case T::Marquee: return kMarqueeTool;
    case T::Lasso: return kLassoTool;
    case T::Menu: return kMenuTool;
    case T::Listen: return kListenTool;
    default: return kPointer;
  }
}

std::vector<MenuItem> menuOf(std::initializer_list<std::pair<const char*, std::function<void()>>> l) {
  std::vector<MenuItem> v;
  for (auto& [t, f] : l) { MenuItem m; m.label = t; m.run = f; v.push_back(m); }
  return v;
}

}  // namespace

// ============================================================================================ drawing helpers

const Icon& chevronIcon() { return kChevron; }
void drawToolIcon(SkCanvas* c, ArrangeScreen::Tool t, const SkRect& r, SkColor col) { drawIcon(c, toolIcon(t), r, col); }

void drawMouse(SkCanvas* c, const SkRect& r, int button, SkColor col) {
  static const Icon kPlain{10, {kMouseL.parts[0]}};
  drawIcon(c, button == 0 ? kMouseL : button == 1 ? kMouseR : kPlain, r, col);
  if (button < 2) return;
  const float k = r.width() / 10;
  auto bar = [&](float x, float y, float w, float h) { c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(r.left() + x * k, r.top() + y * k, w * k, h * k), w * k / 2, w * k / 2), fillP(col)); };
  if (button == 2) bar(3.9f, 2.4f, 2.2f, 4.2f);                    // the wheel
  else bar(-1.4f, button % 2 ? 7.6f : 4.2f, 1.7f, 2.9f);           // at its side: the lower one is the back button
}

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
  if (flatLook()) {  // sunk is one grey step darker, nothing else
    const float q = ctlCorner(radius);
    c->drawRRect(SkRRect::MakeRectXY(r, q, q), fillP(shaded(pageTheme().display)));
    return;
  }
  SkRRect rr = SkRRect::MakeRectXY(r, radius, radius);
  SkPaint p;
  p.setAntiAlias(true);
  vgrad(p, r, pageC(0xff0c0d12), pageC(0xff08090c));
  c->drawRRect(rr, p);
  // the page's inset shadow at the top and the 1 px light under the bottom edge
  c->save();
  c->clipRRect(rr, true);
  SkPaint sh;
  vgrad(sh, SkRect::MakeLTRB(r.left(), r.top(), r.right(), r.top() + 5), SkColorSetARGB(110, 0, 0, 0), SK_ColorTRANSPARENT);
  c->drawRect(SkRect::MakeLTRB(r.left(), r.top(), r.right(), r.top() + 5), sh);
  c->restore();
  SkPaint edge = lineP(pageC(SkColorSetARGB(9, 255, 255, 255)), 1);
  edge.setAntiAlias(true);
  c->drawRRect(SkRRect::MakeRectXY(r.makeOffset(0, 0.5f), radius, radius), edge);
}

// ============================================================================================ WebButton / WebGroup

WebButton::WebButton(std::string text, const Icon* icon, std::function<void()> onClick) : Button(std::move(text), std::move(onClick)), fIcon(icon) {
  fLabel->setHidden(true);
  outset = 0;
  // the bars' buttons fill their group (20 points in the top bar): Button's own 26-point minimum pushed them out of it,
  // and the top bar cut them off
  YGNodeStyleSetMinHeight(node(), 0);
  YGNodeStyleSetPadding(node(), YGEdgeVertical, 0);
  glows = false;
}

// task WLP / LGT (Ilja 22 Dec): the web app's light engine: a button that is on is a lamp in its own colour and the buttons
// nearby catch its light on the edge facing it. Only where `lit` is set: the bars' buttons are plain (Ilja, 23 Dec).
void WebButton::light(SkCanvas* c, const Ctx& x, bool on, float rad) {
  if (style == Lcd || !lit) return;
  Lit l(this, c, x);
  if (on && enabled()) l.lamp(bounds(), x.th.flat ? flatOn(x.th) : litTop ? withAlpha(mix(litTop, SK_ColorWHITE, 0.8f), 1) : SkColorSetRGB(76, 141, 255));
  l.ready();
  l.edge(bounds(), x.th.flat ? rad : std::max(rad, 4.f));
}

SkRect WebButton::flatCell() const {
  SkRect b = bounds().makeOutset(0, 1);
  if (first) b.fLeft -= 1;
  if (outset >= 1 && parent() && frame().right() > parent()->bounds().right() - 1.5f) b.fRight += 1;  // where that point is redrawn too
  return b;
}

// The face of a bar's button in the flat look. At rest it is its group's control grey, on a bar or in a sunk row nothing; one
// grey lighter under the pointer; one solid colour while it is on.
void WebButton::flatPaint(SkCanvas* c, const Theme& th, bool on) {
  SkRect b = bounds();
  if (style == Lcd) { drawLcd(c, b, 6); return; }
  const bool hot = hovered() && enabled(), down = fPressed && hovered(), alone = style == Plain && ground == Own;
  if (style == Seg && ground == Own) b = flatCell();
  const SkColor rest = shaded(ground == Well ? th.well : th.strip);
  SkColor face = on ? flatOn(th) : ground == Ghost ? rest : hot || down ? mix(rest, th.light ? SK_ColorBLACK : SK_ColorWHITE, 0.94f) : rest;
  if (down) face = mix(face, SK_ColorBLACK, 0.86f);
  if (on || hot || down || alone) c->drawRRect(SkRRect::MakeRectXY(b, ctlCorner(4), ctlCorner(4)), fillP(face));
  if (style == Seg && !first && ground == Own) c->drawRect(SkRect::MakeXYWH(b.left(), b.top(), 1, b.height()), fillP(shaded(th.panel)));
}

SkColor WebButton::flatOn(const Theme& th) const {
  const SkColor own = SkColorSetA(litColor(th, litTop), 255);
  return tinted ? mix(own, shaded(th.strip), 0.24f) : own;
}

void WebButton::drawFlat(SkCanvas* c, const Ctx& x, bool on) {
  flatPaint(c, x.th, on);
  light(c, x, on, ctlCorner(4));
  content(c, x, on);
}

void WebButton::picture(SkCanvas* c, const Ctx&, const SkRect& r, SkColor ink) const {
  if (fIcon) drawIcon(c, *fIcon, r, ink);
}

void WebButton::paint(SkCanvas* c, const Ctx& x) {
  SkRect b = bounds();
  if (style == Lcd && x.th.screen) {  // a read-out is a dark screen in a light theme too
    const ScreenColours dark;
    return paint(c, Ctx{*x.th.screen, x.text, x.now});
  }
  const bool on = onFn ? onFn() : fOn;
  if (x.th.flat) return drawFlat(c, x, on);
  const bool hot = hovered() && enabled(), down = fPressed && hovered();
  const float rad = style == Lcd ? 9 : style == Plain ? 4 : 0;
  if (style == Lcd) {
    drawLcd(c, b, 6);
  } else if (style == Plain) {
    flatFace(c, x.th, b, {false, hot, down, false, false, 0, rad});
  } else if (!first) {
    c->drawRect(SkRect::MakeXYWH(0, 1, 1, b.height() - 2), fillP(pageC(SkColorSetARGB(13, 255, 255, 255))));  // the page's inset hairline
  }
  if (on && litTop) {
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(litBot ? mix(litTop, litBot, 0.5f) : litTop);
    c->drawRRect(SkRRect::MakeRectXY(b.makeInset(style == Seg ? 0.5f : 0, style == Seg ? 0.5f : 0), std::max(rad, 4.f), std::max(rad, 4.f)), p);
  } else if (on && style != Lcd) {
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(pageC(SkColorSetARGB(56, 76, 141, 255)));
    c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), std::max(rad, 4.f), std::max(rad, 4.f)), p);
  }
  if ((hot || down) && style == Seg) c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), 4, 4), fillP(pageC(SkColorSetARGB(down ? 28 : 16, 255, 255, 255))));
  light(c, x, on, rad);
  content(c, x, on);
}

// its icon and words
void WebButton::content(SkCanvas* c, const Ctx& x, bool on) {
  const SkRect b = bounds();
  const bool flat = x.th.flat, solid = flat && on && style != Lcd, art = fIcon || pictured;
  const SkColor onCol = solid ? (signOn ? signOn : inkOn(flatOn(x.th))) : onInk && SkColorGetA(litTop) == 255 ? onInk : pageC(onInk);  // an ink on its own lamp stays
  // flat: writing on a bar is the label grey and comes up to the text's own under the pointer; a colour of its own stays
  const bool quiet = flat && !on && chroma(ink) < 40;
  const SkColor quietInk = hovered() || ground == Own ? x.th.ink : x.th.lab;
  SkColor ic = calmC(on && (onInk || solid) ? onCol : quiet ? quietInk : pageC(ink));
  if (!enabled()) ic = withAlpha(ic, 0.4f);
  if (stacked && art) {
    if (extra) extra(c, x, b);
    const float cx = b.centerX();
    if (!drawWorn(c, worn, SkRect::MakeXYWH(cx - 12, b.centerY() - 13, 24, 15), ic)) picture(c, x, SkRect::MakeXYWH(std::round(cx - 7), b.centerY() - 12, 14, 14), ic);
    if (const std::string& name = fLabel->text(); !name.empty()) {
      const SkFont tf = x.text.inter(600, 7.5f);
      SkColor tc = on && (onInk || solid) ? onCol : flat ? x.th.lab : calmC(pageC(tinyInk));
      if (!enabled()) tc = withAlpha(tc, 0.4f);
      utf8::draw(c, name, std::round(cx - utf8::width(tf, name) / 2), b.centerY() + 10.4f, tf, fillP(tc));
    }
    return;
  }
  std::string t = showText ? fLabel->text() : std::string();
  const SkFont f = x.text.inter(flat && !solid ? 400 : textWeight, textSize);
  float tw = t.empty() ? 0 : utf8::width(f, t);
  const float is = art ? 15.f : 0, gap = art && !t.empty() ? 5.f : 0, cw = chevron ? 13.f : 0;
  float total = is + gap + tw + cw;
  float x0 = std::round(b.centerX() - total / 2);
  if (extra) extra(c, x, b);
  if (art) {
    if (!drawWorn(c, worn, SkRect::MakeXYWH(x0 - 4.5f, b.centerY() - 8, 24, 16), ic)) picture(c, x, SkRect::MakeXYWH(x0, b.centerY() - 7.5f, 15, 15), ic);
    x0 += is + gap;
  }
  if (!t.empty()) {
    SkColor tc = art && !flat ? calmC(pageC(textInk)) : ic;
    if (!enabled()) tc = withAlpha(tc, 0.4f);
    utf8::draw(c, t, x0, b.centerY() + textSize * 0.36f, f, fillP(tc));
    x0 += tw;
  }
  if (chevron) drawIcon(c, kChevron, SkRect::MakeXYWH(x0 + 1, b.centerY() - 6, 12, 12), ic);
}

void WebGroup::paint(SkCanvas* c, const Ctx& x) {
  if (bare && !(x.th.flat && ground == WebButton::Well)) return;
  SkRect b = bounds();
  SkPaint p;
  p.setAntiAlias(true);
  if (x.th.flat) {
    if (ground == WebButton::Ghost) return;
    const float q = ctlCorner(4);
    p.setColor(shaded(ground == WebButton::Well ? x.th.well : x.th.strip));
    c->drawRRect(SkRRect::MakeRectXY(b, q, q), p);
    return;
  }
  if (fTop) {  // flat on the grey bar, as Logic Pro's own buttons over its ruler (Ilja, 23 Dec 2026)
    p.setColor(pageC(0xff363940));
    c->drawRRect(SkRRect::MakeRectXY(b, 5, 5), p);
    return;
  }
  const float r = 4;
  p.setColor(pageC(0xff30313a));  // solid, also on the glass bar (Ilja, 23 Dec 2026: no button or read-out is see-through)
  c->drawRRect(SkRRect::MakeRectXY(b, r, r), p);
  SkPaint hi = lineP(pageC(SkColorSetARGB(18, 255, 255, 255)), 1);
  hi.setAntiAlias(true);
  c->drawLine(b.left() + r, b.top() + 0.5f, b.right() - r, b.top() + 0.5f, hi);
  SkPaint e = lineP(SkColorSetARGB(120, 0, 0, 0), 1);
  e.setAntiAlias(true);
  c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), r, r), e);
}

// ============================================================================================ read-outs

double LocatorLcd::beat() const {
  song::Song* S = fS->song();
  if (!S) return 0;
  bool lOn = false; double lA = S->loopA, lB = S->loopB;
  fS->loopNow(lOn, lA, lB);  // task WLP5c: the in-clip note editor's clip loop shows here too
  const bool range = lB > lA;
  return fEnd ? (range ? lB : S->endBeat) : (range ? lA : 0);
}

// the part of the song the loop starts or ends in (an end on a border belongs to the part before it)
const song::Section* LocatorLcd::part() const {
  song::Song* S = fS->song();
  if (!S) return nullptr;
  const double b = beat() + (fEnd ? -1e-3 : 1e-3);
  for (auto& x : S->sections) if (b >= x.start && b < x.start + x.len) return &x;
  return nullptr;
}

int LocatorLcd::look = LocatorLcd::Dot;

// A quiet read-out (Ilja, 23 Dec): the box stays the dark screen of the other read-outs. The part of the song shows as its
// name in grey with one small mark in its colour; nothing else takes the colour.
void LocatorLcd::paint(SkCanvas* c, const Ctx& x) {
  if (x.th.flat) { paintFlat(c, x); return; }
  SkRect b = bounds();
  drawLcd(c, b);
  song::Song* S = fS->song();
  const song::Section* sec = part();
  const bool named = S && !S->sections.empty();  // a song with parts: one form everywhere, so a drag past the last part moves nothing
  const bool live = loopSpan(fS, 0, 1).on;
  const SkColor grey = pageC(0xff7c8190);
  float left = 7, right = b.right() - 8;
  if (sec && look == Line) {  // a short line in its colour at the outer end
    const float lx = fEnd ? b.right() - 7 : 5;
    SkPaint lp = fillP(sec->color);
    lp.setAntiAlias(true);
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(lx, b.centerY() - 7, 2, 14), 1, 1), lp);
    if (fEnd) right -= 5; else left += 5;
  }
  drawIcon(c, fEnd ? kLocR : kLocL, SkRect::MakeXYWH(left, b.centerY() - 6, 12, 12), sec && look == Flag ? sec->color : withAlpha(grey, live ? 1.f : 0.7f));
  const float textX = left + 18;
  std::string t = barsText(beat(), S ? &S->sigs : nullptr);
  // the text typeface, every digit in a cell of one width (Ilja, 24 Dec 2026: a normal typeface on all the read-outs)
  const float size = named ? 10.5f : 11.5f;
  SkFont f = x.text.inter(600, size);
  float w = utf8::digitsWidth(f, t);
  if (const float room = right - textX; w > room) {  // the small form in a narrow window
    f.setSize(size * room / w);
    w = room;
  }
  utf8::drawDigits(c, t, right - w, named ? b.bottom() - 4.5f : b.centerY() + 4.3f, f, fillP(withAlpha(pageC(kInkLcd), live ? 1.f : 0.8f)));
  if (!sec) return;
  float nx = textX;
  if (look == Dot) {  // one small dot in its colour before the name
    SkPaint dp = fillP(sec->color);
    dp.setAntiAlias(true);
    c->drawCircle(nx + 2.5f, b.top() + 7.5f, 2.5f, dp);
    nx += 9;
  }
  std::string n = sec->name;
  const SkFont nf = x.text.inter(600, 9.5f);
  const float room = right - nx;
  if (utf8::width(nf, n) > room) {
    while (!n.empty() && utf8::width(nf, n + "\u2026") > room) utf8::pop(n);
    n += "\u2026";
  }
  utf8::draw(c, n, nx, b.top() + 11, nf, fillP(pageC(0xffa3aab8)));
}

// The flat look (Ilja's picks of 24 Dec 2026): no box. The part of the song stands in its own colour over the number, as the
// loop's ends keep "the colors of the loop group that they're in"; one thin line before the first and after the last.
void LocatorLcd::paintFlat(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const Theme& th = x.th;
  const song::Song* S = fS->song();
  const song::Section* sec = part();
  const bool live = loopSpan(fS, 0, 1).on;
  if (hovered()) c->drawRRect(SkRRect::MakeRectXY(b.makeInset(fEnd ? 1 : 3, 1), ctlCorner(4), ctlCorner(4)), fillP(shaded(th.strip)));
  c->drawRect(SkRect::MakeXYWH(fEnd ? b.right() - 1 : b.left(), 5, 1, b.height() - 10), fillP(shaded(th.line)));
  const float left = fEnd ? 10 : 14, right = b.right() - 6;
  float nx = left;
  if (sec) {
    SkPaint p = fillP(sec->color);
    p.setAntiAlias(true);
    if (look == Line) { c->drawRect(SkRect::MakeXYWH(nx, b.top() + 5, 2, 8), p); nx += 6; }
    else if (look == Flag) { drawIcon(c, fEnd ? kLocR : kLocL, SkRect::MakeXYWH(nx - 1, b.top() + 4, 10, 10), sec->color); nx += 12; }
    else { c->drawCircle(nx + 2.5f, b.top() + 9, 2.5f, p); nx += 9; }
  }
  std::string n = sec ? sec->name : fEnd ? "Loop end" : "Loop start";
  const SkFont nf = x.text.inter(400, 9.5f);
  if (const float room = right - nx; utf8::width(nf, n) > room) {
    while (!n.empty() && utf8::width(nf, n + "\u2026") > room) utf8::pop(n);
    n += "\u2026";
  }
  utf8::draw(c, n, nx, b.top() + 12.4f, nf, fillP(sec ? sec->color : th.mut));
  std::string t = barsText(beat(), S ? &S->sigs : nullptr);
  t.erase(0, t.find_first_not_of(' '));  // it begins under its name
  SkFont f = x.text.inter(400, 11.5f);
  if (const float w = utf8::digitsWidth(f, t), room = right - left; w > room) f.setSize(11.5f * room / w);
  utf8::drawDigits(c, t, left, b.bottom() - 6, f, fillP(live ? th.ink : th.lab));
}

bool LocatorLcd::pointer(const PointerEvent& e, SkPoint p) {
  song::Song* S = fS->song();
  if (!S) return false;
  if (e.button == 1) {
    if (e.kind == PointerEvent::Up && onMenu && bounds().contains(p.x(), p.y())) onMenu({winRect().left() + p.x(), winRect().top() + p.y()});
    return true;
  }
  if (e.kind == PointerEvent::Down) {
    fY0 = p.y();
    const LoopSpan L = loopSpan(fS, 0, 1);
    fB0 = fEnd ? (L.has ? L.b : S->sigs.barEnd(S->endBeat)) : (L.has ? L.a : 0);
    return true;
  }
  if (e.kind == PointerEvent::Move && window() && window()->captured() == this) {
    const double bars = std::round((fY0 - p.y()) / 6);
    const LoopSpan now = loopSpan(fS, 0, 1);
    double a = now.has ? now.a : 0, z = now.has ? now.b : S->sigs.barEnd(S->endBeat);
    const double L = S->sigs.at(fB0).barLen();  // a bar a step, at least one bar long
    if (fEnd) z = std::max(a + S->sigs.at(a).barLen(), fB0 + bars * L); else a = std::clamp(fB0 + bars * L, 0.0, std::max(0.0, z - L));
    if (!now.has || a != now.a || z != now.b) {
      fS->setLoopNow(now.on, a, z);
      invalidate();
    }
    return true;
  }
  if (e.kind == PointerEvent::Up) { fS->loopDone(); return true; }
  return false;
}

// The ruler glides to the tempo (Ilja, 23 Dec 2026: "the ticks should fluently move"): a click on − or +, a held key, a
// drag or a typed number only set where it goes; each display frame it covers a part of what is left, so quick presses
// run into one another instead of jumping. Only the box itself is painted, and no frame is asked for once it has arrived.
// At rest the number stands alone and large (Ilja, 23 Dec 2026, pick BP5): −, + and the ruler come in under the pointer and
// while the tempo is changed by hand, and the number gets smaller to make room for them.
bool TempoLcd::tick(double now) {
  const bool fade = fOpen.step(now);
  fNow = now;
  const double v = value();
  bool glide = false;
  if (fShown >= 0) {
    const double dt = fTickAt < 0 ? 1 / 60.0 : std::clamp(now - fTickAt, 1 / 240.0, 1 / 20.0);
    fTickAt = now;
    fShown += (v - fShown) * (1 - std::exp(-dt * 16));
    if (std::fabs(v - fShown) < 0.02) { fShown = -1; fTickAt = -1; fDrawn = v; }  // arrived: the next picture is the tempo itself
    glide = fShown >= 0;
  }
  invalidate();
  return fade || glide;
}

void TempoLcd::paint(SkCanvas* c, const Ctx& x) {
  if (editing()) { fShown = -1; NumberField::paint(c, x); return; }
  SkRect b = bounds();
  if (!boxed) drawLcd(c, b);
  const double v = value();
  const bool held = window() && window()->captured() == this;
  const bool want = hovered() || held || fShown >= 0;
  if (fOpen.aim(want ? 1.f : 0.f, want ? 0.16 : 0.26)) animate();
  const float open = [](float k) { k = std::clamp(k, 0.f, 1.f); return k * k * (3 - 2 * k); }(fOpen.at(std::max(fNow, x.now)));
  if (fDrawn >= 0 && fShown < 0 && std::fabs(v - fDrawn) > 0.02) {
    if (want) { fShown = fDrawn; fTickAt = -1; animate(); }  // the tempo moved: glide from where the ruler stood
  }
  const double at = fShown < 0 ? v : fShown;
  fDrawn = at;
  // Every digit has a place that does not depend on the tempo: room for three whole digits (99.500 leaves the first one
  // empty), the point, three smaller and fainter decimals, then BPM. The group stands in the middle of the box.
  char t[32];
  std::snprintf(t, sizeof t, "%.*f", kDecimals, v);
  const std::string_view all = t, whole = all.substr(0, all.find('.')), dec = all.substr(whole.size());
  const bool flat = x.th.flat;
  const SkColor quiet = flat ? x.th.mut : pageC(0xff8fa3bd), ink = lcdInk(x.th);
  const float size = 15 - 3 * open;
  const SkFont f = x.text.inter(flat ? 600 : 700, size), d = x.text.inter(flat ? 500 : 600, size * 0.66f);
  const SkFont u = x.text.inter(flat ? 400 : 600, flat ? 8.f - 1.5f * open : 6.5f);
  const float cell = utf8::digitCell(f), room = cell * 3, dw = utf8::digitsWidth(d, dec), uw = utf8::width(u, "BPM");
  const float x0 = b.centerX() - (room + dw + 2.5f + uw) / 2, base = b.centerY() + 5 - 4.5f * open;
  fPointX = x0 + room;
  utf8::drawDigits(c, whole, fPointX - cell * whole.size(), base, f, fillP(ink));
  const bool fine = fHeld ? fHeld == Decimals : hovered() && fOver == Decimals;  // clearer while the pointer is on them or turns them
  utf8::drawDigits(c, dec, fPointX, base, d, fillP(withAlpha(ink, fine ? 0.95f : 0.6f)));
  utf8::draw(c, "BPM", fPointX + dw + 2.5f, base, u, fillP(flat ? quiet : withAlpha(quiet, 0.8f)));
  if (open <= 0.01f) return;
  // the ruler under the number (Ilja's pick T3, 22 Dec 2026): one tick a BPM, a taller one every five; it scrolls as
  // the tempo changes and the mark in the middle is the tempo. It reaches from the − to the + and fades only in its last
  // points. It stands still while the tempo does: no frames.
  {
    const float l = b.left() + kStepW - 2, r = b.right() - kStepW + 2, cx = b.centerX(), by = b.bottom() - 4.5f;
    c->save();
    c->clipRect(SkRect::MakeLTRB(l, by - 5, r, by + 0.5f));
    const int k0 = (int)std::floor(at - (cx - l) / 5) - 1, k1 = (int)std::ceil(at + (r - cx) / 5) + 1;
    for (int k = std::max(k0, 20); k <= std::min(k1, 999); ++k) {
      const float px = cx + float(k - at) * 5, edge = std::clamp(std::min(px - l, r - px) / 4, 0.f, 1.f);
      const bool tall = k % 5 == 0;
      SkPaint tp = fillP(withAlpha(quiet, (tall ? 1.f : 0.7f) * edge * open));
      tp.setAntiAlias(true);  // between two pixels while it glides
      c->drawRect(SkRect::MakeLTRB(px - 0.5f, by - (tall ? 4.5f : 2.5f), px + 0.5f, by), tp);
    }
    c->restore();
    c->drawRect(SkRect::MakeLTRB(cx - 0.75f, by - 5, cx + 0.75f, by + 0.5f), fillP(withAlpha(x.th.accent, open)));
  }
  // − and +
  for (int k = -1; k <= 1; k += 2) {
    const float cx = k < 0 ? b.left() + kStepW / 2 + 1 : b.right() - kStepW / 2 - 1, cy = b.centerY();
    if (hot == k) c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(cx - 6.5f, cy - 7, cx + 6.5f, cy + 7), ctlCorner(3), ctlCorner(3)), fillP(pageC(SkColorSetARGB(30, 255, 255, 255))));
    SkPaint pn = lineP(withAlpha(hot == k ? pageC(0xffe6f1ff) : quiet, open), 1.4f);
    pn.setAntiAlias(true);
    pn.setStrokeCap(SkPaint::kRound_Cap);
    c->drawLine(cx - 3.5f, cy, cx + 3.5f, cy, pn);
    if (k > 0) c->drawLine(cx, cy - 3.5f, cx, cy + 3.5f, pn);
  }
}

namespace {
// the BAR box: takes the click; everything else goes on to the clock
class BarBox : public View {
 public:
  explicit BarBox(ArrClock* c) : fC(c) { width(ArrClock::kBarW); height(ArrClock::kTall); tip = "Position: bars, beats, sixteenths, ticks. Click: go to a bar. Right-click: how the time is shown"; }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind != PointerEvent::Down || e.button != 0) return false;
    if (fC->onBar) fC->onBar();
    return true;
  }
  std::string describe() const override { return "BAR box"; }

 private:
  ArrClock* fC;
};

}  // namespace

ArrClock::ArrClock() { screen = true; width(kWide); height(kTall); outset = 0; card = 9; fBarBox = add<BarBox>(this); }

void ArrClock::setStacked(bool on) {
  if (on == fStacked) return;
  fStacked = on;
  width(on ? kStack : kWide);
  fBarBox->width(on ? kStack : kBarW);
  invalidate();
}

bool TempoLcd::pointer(const PointerEvent& e, SkPoint p) {
  if (e.button == 1 && onMenu && !editing()) {
    if (e.kind == PointerEvent::Up && bounds().contains(p.x(), p.y())) onMenu({winRect().left() + p.x(), winRect().top() + p.y()});
    return true;
  }
  const int zone = editing() ? 0 : p.x() < kStepW + 2 ? -1 : p.x() > bounds().width() - kStepW - 2 ? 1 : 0;
  if (fHeld && e.kind != PointerEvent::Up && !dragging()) {  // the press ended without its release reaching this box
    fHeld = None;
    if (onDrop) onDrop();
  }
  if (e.kind == PointerEvent::Move && fHeld) {  // one step every two points
    const double by = (fHeld == Whole ? 1 : 0.01) * ((e.mods & kShift) ? 0.1 : 1);
    if (by != fBy) { fFrom = value(); fFromY = p.y(); fBy = by; }  // Shift during the drag: it goes on from here
    const double n = std::round((fFromY - p.y()) / 2), k = std::pow(10, kDecimals);
    setValue(std::round((fFrom + n * by) * k) / k, true);
    return true;
  }
  if (e.kind == PointerEvent::Move || e.kind == PointerEvent::Leave) {
    const int h = e.kind == PointerEvent::Leave ? 0 : zone;
    const Part o = e.kind == PointerEvent::Leave || zone || editing() ? None : p.x() < fPointX ? Whole : Decimals;
    if (h != hot || o != fOver) { hot = h; fOver = o; invalidate(); }
    if (zone == 0 || e.kind == PointerEvent::Leave) return NumberField::pointer(e, p);
    return true;
  }
  if (e.kind == PointerEvent::Up && fHeld) {
    fHeld = None;
    invalidate();
    if (onDrop) onDrop();
    if (value() == fFrom && std::fabs(p.y() - fFromY) < 2) NumberField::key({true, false, Key::Enter, 0});  // a click: type
    return true;
  }
  if (zone != 0 && e.button == 0) {  // − and + go to the next whole BPM
    if (e.kind == PointerEvent::Down) setValue(std::clamp(zone > 0 ? std::floor(value() + 1e-6) + 1 : std::ceil(value() - 1e-6) - 1, 20.0, 999.0), true);
    return true;
  }
  if (e.kind == PointerEvent::Down && e.button == 0 && e.clicks < 2 && !editing()) {
    fHeld = p.x() < fPointX ? Whole : Decimals;
    fFrom = value();
    fFromY = p.y();
    fBy = (fHeld == Whole ? 1 : 0.01) * ((e.mods & kShift) ? 0.1 : 1);
    invalidate();
    if (onGrab) onGrab();
    return true;
  }
  return NumberField::pointer(e, p);
}

bool TempoLcd::dragging() const { return fHeld != None && window() && window()->captured() == this; }

std::string TempoLcd::hintAt(SkPoint p) const {
  if (editing() || p.x() < kStepW + 2 || p.x() > bounds().width() - kStepW - 2) return NumberField::hintAt(p);
  return tip + " · " + (p.x() < fPointX ? "Drag: whole BPM" : "Drag: hundredths of a BPM") + " · Shift: ten times finer · Double-click: type";
}

std::string clockText(double s, const std::string& format) {
  char t[40];
  const int ms = int(std::fmod(s, 1) * 1000), sec = int(s) % 60, mn = int(s / 60);
  if (format == "ms") std::snprintf(t, sizeof t, "%d:%02d.%03d", mn, sec, ms);
  else if (format == "tc") std::snprintf(t, sizeof t, "%02d:%02d:%02d:%02d", mn / 60, mn % 60, sec, int(std::fmod(s, 1) * 30));
  else std::snprintf(t, sizeof t, "%02d:%02d:%02d.%03d", mn / 60, mn % 60, sec, ms);
  return t;
}

void ArrClock::stripRects(SkRect& a, SkRect& b) const {
  const float h = bounds().height();
  a = SkRect::MakeLTRB(7, h - 6, (fStacked ? kStack : kBarW) - 7, h - 2);
  b = fStacked ? a : SkRect::MakeLTRB(kBarW + kBetween + 7, h - 6, kWide - 7, h - 2);  // stacked: one strip for both
}

void ArrClock::playing(bool on) {
  if (fOrbit.aim(on ? 1.f : 0.f, 0.7)) animate();
}

SkRect ArrClock::signRect() const { return fStacked ? SkRect::MakeLTRB(3, 13, 30, 27) : SkRect::MakeXYWH(kBarW + kBetween + 2, 1, 32, 24); }

bool ArrClock::tick(double now) {
  fNow = now;
  const bool turns = fOrbit.pend || fOrbit.w.dur > 0;
  bool more = fOrbit.step(now);
  if (!more) fOrbit.w.dur = 0;
  if (turns) invalidate(signRect());
  if (std::fabs(fPend) < 0.05) { fPos = std::fmod(fPos + fPend + stripSpan(), stripSpan()); fPend = 0; return more; }
  const double st = std::clamp(fPend * 0.22, -3.0, 3.0);
  fPend -= st;
  fPos = std::fmod(fPos + st + stripSpan(), stripSpan());
  SkRect a, b;
  stripRects(a, b);
  invalidate(a);
  invalidate(b);
  return true;
}

void ArrClock::set(double beat, const song::Song* S) {
  beat = std::max(0.0, beat);
  fBeat = beat;
  const bool flat = !S || S->sigs.flat();
  std::string a = barsText(beat, flat ? nullptr : &S->sigs), t = clockText(S ? S->tempo.secOf(beat) : beat / 2, fFormat);
  int six = int(std::fmod(beat, 4) * 4), cells = 16, per = 4;
  if (!flat) {
    const song::SigMap::Pos p = S->sigs.pos(beat);
    six = int(p.in * 4);
    cells = std::max(1, (int)std::lround(p.len * 4));
    per = std::max(1, 16 / p.sig->d);
  }
  if (fBars != a || fTime != t || six != fSix || cells != fCells || per != fPer) { fBars = a; fTime = t; fSix = six; fCells = cells; fPer = per; invalidate(); }
  const double tg = beat * 10;
  const float span = stripSpan();  // one bar on the strips
  if (!flat) {  // other time signatures: straight to the place in the bar
    const float at = std::fmod(float(S->sigs.pos(beat).in * 10), span);
    if (at != fPos) { fPos = at; fPend = 0; SkRect ra, rb; stripRects(ra, rb); invalidate(ra); invalidate(rb); }
  } else if (fPrev >= 0 && tg != fPrev) {
    // while playing the strips move with the clock's numbers (30 a second, no frames of their own); a jump or a scrub
    // rolls the rest out at 3 points a frame
    fPend = std::clamp(fPend + tg - fPrev, -36.0, 36.0);
    const double st = std::clamp(fPend, -6.0, 6.0);
    fPend -= st;
    fPos = std::fmod(fPos + st + span, span);
    SkRect ra, rb;
    stripRects(ra, rb);
    invalidate(ra);
    invalidate(rb);
    if (std::fabs(fPend) >= 0.05) animate();
  }
  fPrev = tg;
}

bool ArrClock::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind != PointerEvent::Down || e.button != 1 || !onMenu) return false;
  onMenu({winRect().left() + p.x(), winRect().top() + p.y()});
  return true;
}

namespace {
// "  1. 1. 1.   0" or "00:01:02.345" in its fields, without the marks between them
std::vector<std::string> fieldsOf(const std::string& t, std::string* marks) {
  std::vector<std::string> out{""};
  for (char ch : t) {
    if (ch == ' ') continue;
    if (ch == '.' || ch == ':') { out.emplace_back(); if (marks) marks->push_back(ch); }
    else out.back().push_back(ch);
  }
  return out;
}
}  // namespace

void ArrClock::paint(SkCanvas* c, const Ctx& x) {
  if (fBars.empty()) set(0, nullptr);
  const SkRect b = bounds();
  const bool flat = x.th.flat;
  const SkColor amber = flat ? x.th.warn : pageC(0xfff5a742), word = flat ? x.th.mut : pageC(0xff7c8190), mark = flat ? x.th.dis : pageC(0xff5d6270), ink = lcdInk(x.th);
  const SkFont num = x.text.inter(600, 12.5f);
  const float turn = Tween::instant ? 0 : (float)std::fmod(fBeat / 16, 1.0);  // once round in four bars
  if (fStacked) {  // PT2: one box, the bars on top and the time under them
    drawLcd(c, SkRect::MakeWH(kStack, b.height()));
    const SkFont lab = x.text.inter(flat ? 600 : 700, 7.5f);
    utf8::draw(c, "BAR", 8, 12, lab, fillP(amber));
    if (!drawWorn(c, worn, SkRect::MakeXYWH(6, 13.5f, 21, 12.5f), ink)) drawTimeSign(c, x, {{16.5f, 19.8f}, {8 + utf8::width(lab, "T+") - utf8::width(lab, "+") / 2, 22.5f - 7.5f * 0.36f}, 3.1f, 7.5f}, fOrbit.at(fNow), turn, amber, ink);
    utf8::drawDigits(c, fBars, kStack - 9 - utf8::digitsWidth(num, fBars), 12.5f, num, fillP(ink));
    const SkFont tf = x.text.inter(600, 10);
    utf8::drawDigits(c, fTime, kStack - 9 - utf8::digitsWidth(tf, fTime), 22.5f, tf, fillP(flat ? x.th.lab : pageC(0xffa9bdd6)));
  } else {  // PT4: two boxes, a word under every number
    const SkRect bar = SkRect::MakeXYWH(0, 0, kBarW, b.height()), tm = SkRect::MakeLTRB(kBarW + kBetween, 0, kWide, b.height());
    drawLcd(c, bar);
    drawLcd(c, tm);
    const SkFont cap = x.text.inter(flat ? 400 : 600, flat ? 7.2f : 6.2f);
    // one row of fields: each number stands over its word, a dim mark between two fields
    auto row = [&](float x0, const std::string& text, const char* const* words, const float* widths, int n) {
      std::string marks;
      const std::vector<std::string> f = fieldsOf(text, &marks);
      float px = x0;
      for (int i = 0; i < n && i < (int)f.size(); ++i) {
        const float w = widths[i];
        const float nw = utf8::digitsWidth(num, f[(size_t)i]), cw = utf8::width(cap, words[i]);  // the word under the middle of its number
        utf8::drawDigits(c, f[(size_t)i], px + w - nw, 14, num, fillP(ink));
        utf8::draw(c, words[i], std::clamp(px + w - nw / 2 - cw / 2, px - 3, px + w - cw + 1), 22.5f, cap, fillP(word));
        px += w;
        if (i + 1 < n && i < (int)marks.size()) { utf8::draw(c, std::string(1, marks[(size_t)i]), px + 1.5f, 14, num, fillP(mark)); px += 7; }
      }
    };
    static const char* const kBarWords[] = {"bar", "beat", "16th", "tick"};
    static const float kBarWide[] = {27, 17, 17, 27};
    row(11, fBars, kBarWords, kBarWide, 4);
    const SkFont tf = x.text.inter(flat ? 600 : 700, 9.5f);
    if (!drawWorn(c, worn, SkRect::MakeXYWH(tm.left() + 6, 4, 25, 17), ink)) drawTimeSign(c, x, {{tm.left() + 18, 12.5f}, {tm.left() + 9 + utf8::width(tf, "T+") - utf8::width(tf, "+") / 2, 14 - 9.5f * 0.36f}, 4.4f, 9.5f}, fOrbit.at(fNow), turn, amber, ink);
    // hours, minutes, seconds and milliseconds; minutes first without hours; frames with timecode
    static const char* const kHms[] = {"h", "min", "sec", "ms"}, * const kMs[] = {"min", "sec", "ms"}, * const kTc[] = {"h", "min", "sec", "fr"};
    static const float kHmsWide[] = {18, 18, 18, 25}, kMsWide[] = {25, 18, 25}, kTcWide[] = {18, 18, 18, 18};
    if (fFormat == "ms") row(tm.left() + 48, fTime, kMs, kMsWide, 3);
    else if (fFormat == "tc") row(tm.left() + 41, fTime, kTc, kTcWide, 4);
    else row(tm.left() + 34, fTime, kHms, kHmsWide, 4);
  }
  // the scrolling tick strips (a long tick = a bar, a short one = a beat)
  SkRect sa, sb;
  stripRects(sa, sb);
  for (const SkRect* rp : {&sa, &sb}) {
    const SkRect& r = *rp;
    if (rp == &sb && fStacked) break;
    c->save();
    c->clipRect(r);
    const float step = fPer * 2.5f;
    const int beats = std::max(1, fCells / fPer);
    for (int k = 0; k < 200; ++k) {
      const float tx = std::round(r.left() - float(fPos) + k * step) + 0.5f;
      if (tx > r.right() + 1) break;
      if (k % beats == 0) c->drawLine(tx, r.bottom() - 4, tx, r.bottom(), lineP(flat ? x.th.mut : pageC(SkColorSetARGB(168, 255, 255, 255))));
      else c->drawLine(tx, r.bottom() - 2.5f, tx, r.bottom(), lineP(flat ? x.th.dis : pageC(SkColorSetARGB(110, 255, 255, 255))));
    }
    c->restore();
  }
}

// no box: the word and the number stand on the bar itself
void CpuMeter::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const float y = b.centerY() + 4;
  const bool hot = hovered();
  const bool flat = x.th.flat;
  const SkColor quiet = flat ? (hot ? x.th.lab : x.th.mut) : pageC(hot ? 0xffc9ccd4 : 0xff8a8f9c);
  const SkColor col = fV < 0 ? quiet : flat && fV < 60 ? (hot ? x.th.ink : x.th.lab) : fV >= 85 ? pageC(0xffff6b6b) : fV >= 60 ? pageC(0xfff5c84c) : pageC(hot ? 0xffffffff : 0xffdcdee6);
  const std::string v = fV < 0 ? "\u2013" : std::to_string(fV) + "%";  // – = no sound engine to measure
  const SkFont lab = x.text.inter(flat ? 400 : 500, 11), num = x.text.inter(flat ? 400 : 600, 11);
  if (!small) utf8::draw(c, "CPU", 6, y, lab, fillP(quiet));
  utf8::draw(c, v, small ? b.centerX() - utf8::width(num, v) / 2 : 6 + utf8::width(lab, "CPU") + 5, y, num, fillP(col));
  const float ax = arrowRect().centerX(), ay = b.centerY();
  const SkColor ac = hot && fHotArrow ? (flat ? x.th.ink : pageC(0xffffffff)) : quiet;
  SkPath a;  // a filled triangle, as on the drop-downs
  a.moveTo(ax - 4, ay - 2);
  a.lineTo(ax + 4, ay - 2);
  a.lineTo(ax, ay + 3);
  a.close();
  c->drawPath(a, fillP(ac));
}

void MidiLights::light(bool out) {
  if (!window() || hidden()) return;
  fAt[out] = window()->now();
  if (fOn[out]) return;  // the wake that is due puts it out, or asks again
  fOn[out] = true;
  invalidate();
  wakeAt(fAt[out] + kLit);
}

void MidiLights::wake(double now) {
  double due = -1;
  for (int i = 0; i < 2; ++i) {
    if (!fOn[i]) continue;
    const double at = fAt[i] + kLit;
    if (now >= at - 0.002) { fOn[i] = false; invalidate(); }
    else due = due < 0 ? at : std::min(due, at);
  }
  if (due > 0) wakeAt(due);
}

void MidiLights::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const bool flat = x.th.flat, hot = hovered();
  const SkColor quiet = flat ? (hot ? x.th.lab : x.th.mut) : pageC(hot ? 0xffc9ccd4 : 0xff8a8f9c);
  const SkFont f = x.text.inter(flat ? 400 : 500, 10);
  for (int i = 0; i < 2; ++i) {
    const float y = b.centerY() + (i ? 6.5f : -6.5f);
    utf8::draw(c, i ? "Out" : "In", 6, y + 3.5f, f, fillP(fOn[i] ? (flat ? x.th.ink : pageC(0xffffffff)) : quiet));
    c->drawCircle(b.right() - 8, y, 2.6f, fillP(fOn[i] ? pageC(0xff3ecf8e) : withAlpha(quiet, 0.35f)));
  }
}

bool CpuMeter::pointer(const PointerEvent& e, SkPoint p) {
  const bool on = arrowRect().contains(p.x(), p.y());
  if (on != fHotArrow) { fHotArrow = on; invalidate(); }
  if (e.button == 0 && e.kind == PointerEvent::Down && on) { fOnArrow = true; return true; }
  if (fOnArrow) {
    if (e.kind == PointerEvent::Up) { fOnArrow = false; if (on && onArrow) onArrow(); }
    return true;
  }
  return Button::pointer(e, p);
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
// the ground of the top bar and its row; in the flat look a panel like the others: the theme's panel grey, ended by one thin line
void topGround(SkCanvas* c, const Theme& th, const SkRect& b) {
  SkPaint p;
  p.setColor(shaded(th.flat ? th.panel : pageC(0xff232529)));
  c->drawRect(b, p);
  if (!th.flat) return;
  p.setColor(shaded(th.line));
  c->drawRect(SkRect::MakeLTRB(b.left(), b.bottom() - 1, b.right(), b.bottom()), p);
}
class TopBar : public View {
 public:
  TopBar() { movesWindow = true; row(); fit(1); alignItems(0); height(27); YGNodeStyleSetPadding(node(), YGEdgeLeft, 8); YGNodeStyleSetPadding(node(), YGEdgeRight, 10); gap(4); outset = 0; }
  void paint(SkCanvas* c, const Ctx& x) override { topGround(c, x.th, bounds()); }
};

// The row the top bar stands in. The window has no title bar, so its own buttons have their room here (setWindowRoom),
// outside the bar: a bar drawn smaller in a narrow window does not go under them.
class TopRow : public View {
 public:
  TopRow() { movesWindow = true; row(); alignItems(2); outset = 0; }
  void paint(SkCanvas* c, const Ctx& x) override { topGround(c, x.th, bounds()); }
};

}  // namespace

namespace {
class FloatRow : public View {  // around the transport bar: the tracks behind it take the clicks
  bool hitSelf(SkPoint) const override { return !FloatHolder::behind(this); }
};
}  // namespace

void ArrangeScreen::shrinkBar(bool on) {
  auto* b = static_cast<BottomBar*>(fTransport);
  if (!b || b->mayFold == on) return;
  b->mayFold = on;
  b->animate();
}

void ArrangeScreen::setTabs(const std::vector<TabInfo>& tabs, int shown) {
  fName = static_cast<TabStrip*>(fTabStrip)->set(tabs, shown);
  if (shown >= 0 && shown < (int)tabs.size()) fTopName->setText((tabs[(size_t)shown].dirty ? "• " : "") + tabs[(size_t)shown].name);
}

void ArrangeScreen::tabSignTo(double beat, double now, bool playing) {
  static_cast<TabStrip*>(fTabStrip)->songAt(std::clamp(beat / std::max(1.0, fSong->endBeat), 0.0, 1.0), now, playing);
}
double ArrangeScreen::tabSignTurned() const { return static_cast<TabStrip*>(fTabStrip)->turned(); }
SkRect ArrangeScreen::tabSignBox() const { return static_cast<TabStrip*>(fTabStrip)->signBox(); }

std::string ArrangeScreen::tabText() const { return fName ? fName->text() : ""; }

void ArrangeScreen::buildTopBar() {
  fTopRow = add<TopRow>();
  auto end = [this] { View* v = fTopRow->add<View>(); v->movesWindow = true; v->width(0); v->shrink(0); v->height(1); return v; };
  fTopLeft = end();
  View* bar = fTopRow->add<TopBar>();
  bar->grow();
  bar->shrink(1);
  fTopName = fTopRow->add<Label>("", 1, Label::Custom, 500);
  fTopName->colorFn = [](const Theme&) { return pageC(0xffaeb1ba); };
  fTopName->center().oneLine();
  fTopName->grow();
  fTopName->shrink(1);
  fTopName->alignSelf(1);
  fTopName->scrolls = 4;  // a song's name may be shortened
  fTopName->setHidden(true);
  fTopRight = end();
  fTopBar = bar;
  auto group = [&](float w) {
    auto* g = bar->add<WebGroup>(true);
    g->ground = WebButton::Ghost;
    g->width(w);
    g->height(20);
    marginTop(g, 3);
    return g;
  };
  // the Browser (devices/dock.h: instruments, effects, presets, samples, favourites and tags) opens right under its button,
  // so the button stands in the corner and never moves with the song tabs (Ilja, 25 Dec 2026)
  WebGroup* gs = group(32);
  auto* smp = fShelfB = gs->add<ShelfButton>("", [this] { if (onSamples) onSamples(); });
  smp->onFn = smp->isOpen = [this] { return cmdOn && cmdOn("view.browser"); };
  smp->first = true;
  smp->grow();
  smp->tip = "Browser: instruments, effects, every preset, your samples, the Stash, your favourites and colour tags. Drop a clip here to put it in the Stash";
  auto* tabs = bar->add<TabStrip>(this);
  fTabStrip = tabs;
  fName = tabs->set({{"No song open", false}}, 0);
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
  plus->ground = WebButton::Ghost;
  plus->extra = [plus](SkCanvas* c, const Ctx& x, const SkRect& b) {
    SkPaint p = lineP(x.th.flat && !plus->hovered() ? x.th.lab : pageC(0xffdcdee6), 1.4f);
    p.setAntiAlias(true);
    p.setStrokeCap(SkPaint::kRound_Cap);
    c->drawLine(b.centerX() - 4.5f, b.centerY(), b.centerX() + 4.5f, b.centerY(), p);
    c->drawLine(b.centerX(), b.centerY() - 4.5f, b.centerX(), b.centerY() + 4.5f, p);
  };
  plus->onClick = [this, plus] {
    SkRect r = plus->winRect();
    openMenu(*window(), menuOf({{"New project…", [this] { if (runCmd) runCmd("project.new"); }}, {"Open…", [this] { if (onOpenFile) onOpenFile(); }},
                                   {"Bring back an unsaved song…", [this] { if (runCmd) runCmd("project.openAutosave"); }},
                                   {"New song", [this] { if (runCmd) runCmd("project.newDefault"); }},
                                   {"Save as template…", [this] { if (runCmd) runCmd("project.saveTemplate"); }},
                                   {"Start me a loop", [this] { if (runCmd) runCmd("project.startLoop"); }}}),
             {r.left(), r.bottom() + 2});
  };
  userBar = bar->add<View>();  // task NGP5: My toolbar (the Workshop's command buttons)
  userBar->row().alignItems(1).gap(4);
  userBar->height(24);
  userBar->setHidden(true);
  View* sp = fTopSpace = bar->add<View>();
  sp->width(10);
  sp->movesWindow = true;
  fStatus = bar->add<HintLine>();
  fStatus->minWidth(112);  // "421Thalamus: ready" stays readable; only a long message is shortened (task CTX)
  // undo / redo
  WebGroup* gu = group(64);
  auto* un = gu->add<WebButton>("", &kUndo, [this] { undo(); });
  fUndoBtn = un;
  un->cmd = "edit.undo";
  un->first = true;
  un->grow();
  un->ink = 0xffcfd3db;
  auto* re = gu->add<WebButton>("", &kRedo, [this] { redo(); });
  fRedoBtn = re;
  re->cmd = "edit.redo";
  un->onRightClick = re->onRightClick = [this] { if (runCmd) runCmd("edit.undoHistory"); };
  re->grow();
  re->ink = 0xffcfd3db;
  // right-click: the list of steps (the web app's Undo, Redo and Time Machine buttons)
  auto steps = [this](WebButton* b, int dir) {
    return [this, b, dir] { SkRect r = b->winRect(); if (onHistory) onHistory({r.left(), r.bottom() + 4}, dir); };
  };
  un->onRightClick = steps(un, -1);
  re->onRightClick = steps(re, 1);
  // Time Machine (lit, the page's .tmic)
  WebGroup* gm = group(32);
  auto* tm = fHistB = gm->add<HistoryButton>([this] { if (onTimeMachine) onTimeMachine(); });
  tm->onRightClick = steps(tm, -1);
  tm->first = true;
  tm->onRightClick = [this] { if (runCmd) runCmd("edit.undoHistory"); };
  tm->grow();
  tm->tip = "Time Machine: every saved version of this song on a timeline. Go back to any point, or fork from it";
  // help and notices
  WebGroup* gh = group(36);
  auto* hp = gh->add<WebButton>("", &kHelp);
  hp->first = true;
  hp->grow();
  fHelpBtn = hp;
  hp->onFn = [this] { return tutorial() != nullptr; };
  hp->tip = "Tutorial mode: point at any button or area and an arrow explains what it does. Right-click: tips, lessons, tour, shortcuts, what is new";
  hp->onClick = [this] { toggleTutorial(); };
  hp->onRightClick = [this, hp] {
    SkRect r = hp->winRect();
    auto R = [this](const char* id) { return [this, id] { if (runCmd) runCmd(id); }; };
    openMenu(*window(), menuOf({{"Tips…", R("help.tips")}, {"Lessons…", R("help.lessons")}, {"Guided tour", R("help.tour")}, {"Keyboard shortcuts", R("help.shortcuts")},
                                {"Command palette", R("help.palette")}, {"What is new", R("help.whatsNew")}, {"Report a problem", R("help.report")}}),
             {r.right() - 180, r.bottom() + 2});
  };
  WebGroup* gb = group(32);
  auto* bell = fBell = gb->add<BellButton>([this] { if (runCmd) runCmd("view.notifications"); });
  bell->first = true;
  bell->grow();
  bell->tip = "Recent notifications. Right-click: which ones show as cards";
  bell->onRightClick = [this, bell] { bellMenu(bell); };
  for (WebButton* b : std::initializer_list<WebButton*>{smp, un, re, tm, hp, bell}) b->ground = WebButton::Ghost;
  // what can be hidden, renamed and moved (bar_menus.cpp, controls.cpp)
  barControl("top.new", "New song button", plus, 22, false, plus);
  barControl("top.samples", "Browser button", smp, 30, false, smp, true);
  barControl("top.undo", "Undo button", un, 31, false, un, true);
  barControl("top.redo", "Redo button", re, 31, false, re, true);
  barControl("top.timeMachine", "Time Machine button", tm, 30, false, tm, true);
  barControl("top.help", "Tutorial mode button", hp, 34, false, hp, true);
  barControl("top.notifications", "Notifications button", bell, 30, false, bell, true);
}

// ============================================================================================ the bottom bar + Map

namespace {
// buttons that float over the arrangement: beside them it takes the pointer. It fills its place and cuts them off at its
// edges; ArrangeScreen::viewChanged moves those on the first track with it (scrollOff)
class FloatTools : public View {
 public:
  FloatTools() {
    row().wrap().alignItems(1);
    YGNodeStyleSetAlignContent(node(), YGAlignFlexStart);
    YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
    for (YGEdge e : {YGEdgeLeft, YGEdgeTop, YGEdgeRight, YGEdgeBottom}) YGNodeStyleSetPosition(node(), e, 0);
    coversMeters = true;
    clips = true;
    outset = 0;
  }
  bool hitSelf(SkPoint) const override { return false; }
  void covers(std::vector<SkRRect>& out) const override {
    const size_t n = out.size();
    for (auto& k : children()) if (!k->hidden()) k->covers(out);
    const SkRect in = winArea();
    for (size_t i = n; i < out.size();) {  // only what is not behind the ruler
      SkRect q = out[i].rect();
      if (in.contains(q)) { ++i; continue; }
      if (q.intersect(in)) out[i++] = SkRRect::MakeRect(q);
      else out.erase(out.begin() + (long)i);
    }
  }
};
}  // namespace

// Over the arrangement (Ilja, 23 Dec 2026). On the left, scrolling with the tracks and going over the time ruler: Arrange / Clips /
// Live, which stand over the ruler from the start, and the header buttons and the archive on top of the first track. Always in reach at the
// right end, under the ruler, while the tracks scroll beneath them: Grid, Overlap, the two tools and Follow. The view switch is a
// layer of its own over all three views, so it stands in the same place in each.
void ArrangeScreen::buildFloats() {
  fHeadTools = fHeaders->parent()->add<FloatTools>();
  fHeadTools->gap(4).padding(4, 0);
  fTools = fTimeline->parent()->add<FloatTools>();
  fTools->justify(2).gap(5).padding(6, 8);
  fModeTools = fLeftV->parent()->parent()->add<FloatTools>();
  fModeTools->padding(kModesY, kModesX);
  auto group = [](View* in, float w) {
    auto* g = in->add<WebGroup>(true);
    g->width(w);
    g->height(20);
    return g;
  };
  fCorner = fHeadTools->add<ArrCorner>(this);
  WebGroup* ga = group(fHeadTools, 42);
  auto* arch = ga->add<BoxButton>([this] { SkRect r = fArchBtn->winRect(); archiveMenu({r.left(), r.bottom() + 2}); });
  fArchBtn = arch;
  arch->first = true;
  arch->grow();
  arch->tip = "Archived tracks and automation";
  arch->showText = false;
  arch->extra = [this](SkCanvas* c, const Ctx& x, const SkRect& b) {
    if (!fSong || fSong->arch.empty()) return;
    std::string n = std::to_string(fSong->arch.size());
    SkFont f = x.text.inter(700, 8);
    c->drawCircle(b.right() - 7, b.top() + 5, 5, fillP(pageC(0xff4c8dff)));
    float w = utf8::width(f, n);
    utf8::draw(c, n, b.right() - 7 - w / 2, b.top() + 8, f, fillP(pageC(SK_ColorWHITE)));
  };
  // which view fills the window: exactly one of the three is on, in solid blue. A second click on Clips or Live goes back
  WebGroup* gv = group(fModeTools, kModesW);
  gv->ground = WebButton::Well;
  const char* mn[3] = {"Arrange", "Clips", "Live"};
  const float mw[3] = {60, 44, 42};
  for (int i = 0; i < 3; ++i) {
    auto* b = gv->add<WebButton>(mn[i], nullptr, [this, i] { setMode(fMode == Mode(i) ? Mode::Arrangement : Mode(i)); });
    fModeBtn[i] = b;
    b->first = true;
    b->ground = WebButton::Well;
    b->width(mw[i]);
    b->ink = 0xffaeb3bf;
    b->litTop = 0xff3d6cc8;
    b->onInk = SK_ColorWHITE;
    b->textSize = 11;
    b->setOn(i == 0);
  }
  fModeBtn[0]->tip = "The arrangement";
  fModeBtn[1]->tip = "The clip launcher: scenes down, tracks across. Click again: back to the arrangement";
  fModeBtn[1]->cmd = "view.clips";
  fModeBtn[2]->tip = "Live: one playhead loops a page of bars. Click again: back to the arrangement";
  gv->setHidden(!liveParts);  // the switch is put away with its views (core/live_parts.h)
  // Grid (the one snap setting)
  WebGroup* gg = group(fTools, 81);
  auto* snapB = fMagnet = gg->add<MagnetButton>("Grid");
  fSnapBtn = snapB;
  snapB->first = true;
  snapB->chevron = true;
  snapB->grow();
  snapB->tip = "Snap: what clips, loop edges, the playhead and automation lock to when you drag. Click to choose, right-click: on or off. A dot means clips also stick to other clip edges. Alt while dragging places freely";
  snapB->extra = [this](SkCanvas* c, const Ctx&, const SkRect& b) {
    if (snapOpt.edges && snapStep() > 0) c->drawCircle(b.right() - 6, b.top() + 5, 2, fillP(pageC(0xff4cc9f0)));
  };
  fSnapBtn->onClick = [this] { const SkRect r = fSnapBtn->winRect(); snapMenu({r.left(), r.bottom() + 2}); };
  fSnapBtn->onRightClick = [this] { if (runCmd) runCmd("snap.toggle"); };
  // Overlap (the page's drag mode): the native app has the plain overlap only, for now
  WebGroup* go = group(fTools, 95);
  auto* ov = go->add<WebButton>("Overlap", &kOverlap);
  ov->first = true;
  ov->chevron = true;
  ov->grow();
  ov->tip = "Drag mode: what happens when you drop a clip on another one";
  ov->onInk = 0xfff5c84c;
  fDragBtn = ov;
  ov->onClick = [this, ov] { dragModeMenu(ov); };
  // the two tool picks: left-click tool, right-click tool (a right-click on one goes back to the Pointer / the Menu)
  WebGroup* gt = group(fTools, 107);
  auto pick = [&](bool right) {
    auto* b = gt->add<WebButton>("", nullptr);
    b->first = !right;
    b->grow(52.5f);  // beside an added tool's button, which is as wide as its key is long
    b->extra = [this, right](SkCanvas* c, const Ctx&, const SkRect& r) {
      const bool on = right ? toolRight != Tool::Menu : tool != Tool::Pointer;
      const float x = r.left() + (right ? 2 : 1);
      const SkColor grey = !flatLook() ? 0 : on ? pageTheme().onAccent : pageTheme().lab;  // the flat look: solid blue while it is not the plain one
      drawIcon(c, right ? kMouseR : kMouseL, SkRect::MakeXYWH(x, r.centerY() - 7, 10, 14), grey ? grey : pageC(0xff8a8e99));
      drawIcon(c, toolIcon(right ? toolRight : tool), SkRect::MakeXYWH(x + 17, r.centerY() - 7.5f, 15, 15), grey ? grey : on ? pageC(0xfff5c84c) : pageC(0xff8a8e99));
      drawIcon(c, kChevron, SkRect::MakeXYWH(x + 35, r.centerY() - 6, 12, 12), grey ? grey : pageC(0xff8a8e99));
    };
    b->onClick = [this, right, b] {
      std::vector<MenuItem> items;
      toolItems(items, right);
      const SkRect r = b->winRect();
      openMenu(*window(), std::move(items), {r.left(), r.bottom() + 2});
    };
    b->onRightClick = [this, right] { if (right) setToolRight(Tool::Menu); else setTool(Tool::Pointer); };
    return b;
  };
  fToolBtn = pick(false);
  fToolBtn->tip = "Left-click tool: Pointer. Scissors is also on C";
  fToolR = pick(true);
  fToolR->tip = "Right-click tool: Menu";
  // the added tools (mouse_tools.cpp): the third button is the first of them, the fourth the second, or, with more, the one used last
  for (int k = 0; k < 2; ++k) {
    auto* b = gt->add<WebButton>("", nullptr);
    b->grow();
    b->extra = [this, k](SkCanvas* c, const Ctx& x, const SkRect& r) { paintMore(c, x, r, k); };
    b->onFn = [this, k] { const int i = moreLit(); return i >= 0 && (k == 0 ? i == 0 : i > 0); };  // solid only while it is held
    b->onClick = b->onRightClick = [this, k, b] { moreMenu(k, b); };
    b->menuMark = false;
    fMoreBtn[k] = b;
  }
  // Follow, last: the view goes with the playhead. While it waits, because you moved the view, a click brings the view back
  WebGroup* gf = group(fTools, 32);
  auto* fol = gf->add<WebButton>("", &kFollow, [this] { if (followRests()) jumpToPlayhead(); else setFollow(!follow); });
  fFollowBtn = fol;
  fol->first = true;
  fol->grow();
  fol->ink = 0xffc9ccd4;
  fol->onInk = 0xff6aa8ff;
  fol->onFn = [this] { return follow && !followRests(); };
  fol->tip = "Follow: the view goes with the playhead. Move the view while the song plays and it waits; a click brings it back. Right-click: how it follows";
  fol->onRightClick = [this, fol] { SkRect r = fol->winRect(); followMenu({r.left(), r.bottom() + 2}); };
  barControl("top.archive", "Archive button", arch, 40, false, arch, true);
  if (liveParts) {
    barControl("view.arrange", "Arrange button", fModeBtn[0], 60, false, fModeBtn[0], true);
    barControl("view.clips", "Clips button", fModeBtn[1], 44, false, fModeBtn[1], true);
    barControl("view.live", "Live button", fModeBtn[2], 42, false, fModeBtn[2], true);
  }
  barControl("top.follow", "Follow button", fol, 30, false, fol, true);
  barControl("top.snap", "Grid button", fSnapBtn, 79, false, fSnapBtn, true);
  barControl("top.drag", "Drag mode button", ov, 93, false, ov, true);
  barControl("top.toolLeft", "Left-click tool", fToolBtn, 52.5f, false, fToolBtn, true);
  barControl("top.toolRight", "Right-click tool", fToolR, 52.5f, false, fToolR, true);
  barControl("top.tool3", "Third mouse tool", fMoreBtn[0], 52.5f, false, fMoreBtn[0], true);
  barControl("top.tool4", "Fourth mouse tool", fMoreBtn[1], 52.5f, false, fMoreBtn[1], true);
  for (Button* b : fMoreBtn) b->setHidden(true);
  for (auto& k : fBarControls) if (k.view == fMoreBtn[0] || k.view == fMoreBtn[1]) k.gone = true;  // until a tool is added
  for (auto& k : fBarControls) if (k.id == "top.drag" || k.id == "top.archive") k.rename = false;  // their text is a state
}

// The transport bar (Ilja's picks of 23 and 24 Dec 2026): one bar of smoked glass with no outline, in three parts with free
// room between them; Settings > Look shows them as three islands. Left: the app's pill, Capture and the assistant. Centre:
// playing (the loop's ends, the transport with the automation pill, tempo with the metronome in it, BAR and T+, the Mixer).
// Right: Low latency mode, the keyboard, loudness, CPU. Capture stands alone between left and centre. What a narrow window has no room for waits
// in a second row that comes up over the bar's middle.
void ArrangeScreen::buildBottom() {
  auto holder = std::make_unique<FloatHolder>();  // transport bar + Map, under the devices dock
  FloatHolder* h = fFoot = holder.get();
  analysers.bottom = h->add<View>();  // a docked analyser above the transport bar
  h->floats(analysers.bottom, [v = analysers.bottom](auto& panels, auto&) { panels.push_back({v->bounds(), 0, pageC(0xff121417), 1}); });
  // the transport bar
  View* outer = h->add<FloatRow>();
  fTransportRow = outer;
  outer->padding(4, 10);  // 50 high with the bar, less when the bar is drawn smaller
  auto* bar = outer->add<BottomBar>();
  fTransport = bar;
  // smoked glass: a black tint one sees through; no rim of light, a dark edge and a soft shadow instead. One pane from
  // edge to edge, or one for each island (Settings > Look > Bar as three islands)
  h->floats(outer, [bar](auto& panels, auto&) {
    const SkRect f = bar->frame();
    const float s = bar->fitScale();
    for (const SkRect& r : bar->isles())
      panels.push_back({SkRect::MakeXYWH(f.left() + r.left() * s, f.top() + r.top() * s, r.width() * s, r.height() * s), BottomBar::kRadius * s, pageC(0xff07080a), 0.42f, true, true});
  });
  h->keeps(bar);
  auto group = [&](float w) {
    auto* g = bar->add<WebGroup>(false);
    g->width(w);
    g->height(28);
    return g;
  };
  // ---- the left island: the app and the assistant
  // logo: a click opens Settings, a right-click the quick actions (as in the web app)
  auto* logo = fMark = bar->add<SettingsMark>([this] { if (runCmd) runCmd("view.settings"); });
  logo->style = WebButton::Plain;
  logo->width(SettingsMark::kWidth);
  logo->height(30);
  logo->tip = "Settings. Right-click: quick actions and Low latency mode. A blue dot: Low latency mode is on";
  logo->onRightClick = [this, logo] { logoMenu(logo); };
  logo->lowLatency = [this] { return latency == 0 ? 0 : latencyActive() ? 2 : 1; };
  // the assistant: a speech bubble with the axolotl in it, bigger than before; under the pointer it says "Ask"
  auto* ai = fAsk = bar->add<AskButton>([this] { if (runCmd) runCmd("help.assistant"); });
  ai->style = WebButton::Plain;
  ai->height(30);
  ai->tip = "Ask Axolotl, the assistant";
  ai->moved = [ai] { FloatHolder::moved(ai); };  // the island grows with it: no layout, its neighbours never move
  bar->stretchy = ai;
  bar->stretchW = [ai] { return ai->shown(); };
  bar->stretchRest = AskButton::kRest;
  bar->stretchLast = [ai](bool last) { ai->setGrows(last); };  // with a part behind it, the bubble keeps its size
  bar->gapL = bar->add<View>();
  bar->gapL->width(BottomBar::kJoin);
  bar->gapL->shrink(0);
  // ---- the parts; the islands they stand on are set below, once all of them are there
  // capture and the keyboard piano
  WebGroup* gc = group(76);
  bar->floater = gc;
  auto* cap = gc->add<CaptureButton>([this] { if (runCmd) runCmd("capture.window"); });
  fCapture = cap;
  cap->first = true;
  cap->grow();
  cap->tip = "Capture: the notes you just played, ready to become a clip. Right-click: what you played before, and the button's picture and place";
  cap->onRightClick = [this, cap] {
    MenuItem h;
    h.label = "What you played before…";
    h.run = [this] { if (runCmd) runCmd("capture.history"); };
    std::vector<MenuItem> m{h};
    addControlItems(m, "transport.capture");
    openBarMenu(cap, std::move(m));
  };
  // two halves (Ilja, 23 Dec 2026): the computer's keys play notes, and the window with the keys shows
  WebGroup* gk = group(58);
  auto* kb = gk->add<View>();
  kb->row().alignItems(3).grow();
  kb->tip = "Computer keyboard piano";
  auto half = [&](WebButton* b, const char* command, const char* tip) {
    b->onClick = [this, command] { if (runCmd) runCmd(command); frameStateChanged(); };
    b->grow();
    b->onInk = 0xff4cc9f0;
    b->onFn = [this, command] { return cmdOn && cmdOn(command); };
    b->tip = tip;
    b->cmd = command;
    return b;
  };
  auto* kbPlay = half(kb->add<WebButton>("", &kKeys), "keyboard.play", "Play notes with the computer's keyboard: on or off, also while the window is hidden");
  kbPlay->first = true;
  fKeysLit = kb->add<KeysButton>(nullptr);
  auto* kbWin = half(fKeysLit, "view.keyboard", "Show or hide the keyboard piano window");
  fKeysB = kbWin;
  fLocL = bar->add<LocatorLcd>(this, false);
  fLocR = bar->add<LocatorLcd>(this, true);
  fLocL->tip = "Loop start, and the part of the song it is in. Drag up or down: whole bars. Right-click: loop a part of the song";
  fLocR->tip = "Loop end, and the part of the song it is in. Drag up or down: whole bars. Right-click: loop a part of the song";
  for (LocatorLcd* l : {fLocL, fLocR}) { l->height(32); l->onMenu = [this, l](SkPoint at) { partsMenu(l, at); }; }
  // transport: Play and Stop are one button (pick TR6), a little wider than its neighbours
  WebGroup* gt = group(136);
  auto tset = [&](WebButton* b, float w, SkColor ink) {
    b->showText = false;  // the screen still writes "▶ Play" / "❚❚ Stop" into the play button's label
    b->outset = 1;        // the flat face is a point bigger than its place in the group (flatCell)
    b->width(w);
    b->height(26);
    b->ink = ink;
    return b;
  };
  auto tbtn = [&](const Icon* ic, SkColor ink, std::function<void()> f) { return tset(gt->add<WebButton>("", ic, std::move(f)), 32, ink); };
  auto* home = tbtn(&kHome, 0xffc9ccd4, [this] { this->home(); });
  fHomeBtn = home;
  home->first = true;
  home->tip = "Go to start";
  home->cmd = "transport.home";
  auto* loop = fLoopSign = gt->add<LoopButton>([this] { toggleLoop(); });
  tset(loop, 32, 0xffc9ccd4);
  fLoopBtn = loop;
  loop->tip = "Cycle: loop the loop range";
  loop->cmd = "transport.loop";
  // stopped: a green triangle. Playing: the square, dark on a green face. Stopped, pressed twice quickly: back to the start
  auto* playB = gt->add<PlayStop>(nullptr);
  tset(playB, 38, 0xff3ecf8e);
  playB->onClick = [this] { if (playing()) stopPress(); else pressPlay(); };
  fPlayBtn = playB;
  playB->litTop = 0xff3ecf8e;
  playB->onInk = 0xff06140d;
  fPlayStop = playB;
  playB->tip = "Play. While the song plays this is Stop. Right-click: the button's flash";
  playB->cmd = "transport.play";
  playB->onRightClick = [this, playB] { playMenu(playB); };
  playB->extra = [this](SkCanvas* c, const Ctx&, const SkRect& b) {
    if (fPlayFlash > 0) c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), ctlCorner(4), ctlCorner(4)), fillP(SkColorSetARGB((int)((calmFlash ? 50 : 150) * fPlayFlash), 255, 255, 255)));
  };
  auto* recB = fRecLit = gt->add<RecordButton>(&kRec, [this] { if (runCmd) runCmd("transport.record"); });
  tset(recB, 32, 0xffff5a5a);
  recB->onFn = [this] { return cmdOn && cmdOn("transport.record"); };
  recB->cmd = "transport.record";
  recB->tip = "Record: onto the armed tracks, or the selected one. With the loop on, every pass becomes a take. Right-click: punch, quantize, takes, record what this computer plays";
  recB->onRightClick = [this, recB] { recordMenu(recB); };
  fRecordB = recB;
  // tempo with the metronome in it (pick BP5), position, time
  auto* tbox = bar->add<TempoBox>();
  auto* click = tbox->add<MetroButton>([this] { if (runCmd) runCmd("transport.metronome"); frameStateChanged(); });
  fMetro = click;
  click->height(32);
  click->onFn = [this] { return cmdOn && cmdOn("transport.metronome"); };
  click->tip = "Metronome. Its arm swings in time while the song plays. Right-click: volume, sound, count-in, tap tempo and the advanced settings";
  click->cmd = "transport.metronome";
  click->onRightClick = [this] { toggleMetroPop(); };
  auto* tempo = tbox->add<TempoLcd>();
  fTempo = tempo;
  tempo->boxed = true;
  fTempo->onChange = [this](double v) { setBpm(v); };
  tempo->onGrab = [this] { fTempoGrab = fBeat; if (fSong) fSong->endGesture(); };
  tempo->onDrop = [this] {
    fTempoGrab = -1;
    if (!fSong) return;
    fSong->endGesture();
    fTempo->setValue(tempoShown(fBeat));
  };
  fTempo->tip = "Tempo. Under the pointer: − and + go to the next whole BPM; drag the whole number or the small decimals, or double-click to type. Right-click: tap tempo, tempo changes, time signature, skip a part";
  tempo->onMenu = [this](SkPoint) {
    std::vector<MenuItem> m;
    if (fSong) {
      // Tap tempo, the simple way (Ilja, 24 Dec 2026): the row stays open and every click on it is a tap; the tempo
      // beside it shows what the taps gave. No window of its own. The metronome's menu has the same as a pad.
      MenuItem tap;
      tap.label = "Tap tempo";
      tap.sub = "Click here in time with the music";
      tap.keep = true;
      tap.shortcut = "=transport.tapTempo";
      tap.run = [this] { if (runCmd) runCmd("transport.tapTempo"); };
      m.push_back(std::move(tap));
      MenuItem l0; l0.label = "-"; m.push_back(l0);
      for (auto& i : tempoItems(fBeat)) m.push_back(std::move(i));
      std::vector<MenuItem> k = skipItems();
      if (!k.empty()) { MenuItem l; l.label = "-"; m.push_back(l); for (auto& i : k) m.push_back(std::move(i)); }
    }
    addControlItems(m, "transport.tempo");
    openBarMenu(fTempo, std::move(m));  // beside the bar, never over the number: tapping shows there
  };
  fClock = bar->add<ArrClock>();
  fClock->tip = "Position and time (T+). Right-click: how the time is shown";
  fClock->onMenu = [this](SkPoint at) {
    std::vector<MenuItem> m;
    MenuItem h;
    h.label = "Time clock shows";
    h.disabled = true;
    m.push_back(h);
    static const char* const kinds[][2] = {{"hms", "Hours, minutes, seconds.milliseconds"}, {"ms", "Minutes and seconds.milliseconds"}, {"tc", "Timecode, 30 frames a second"}};
    for (auto& k : kinds) {
      MenuItem i;
      i.label = k[1];
      i.check = true;
      i.checked = fClock->format() == k[0];
      i.run = [this, f = std::string(k[0])] { if (onClockFormat) onClockFormat(f); else setClockFormat(f); };
      m.push_back(std::move(i));
    }
    addControlItems(m, "transport.clock");
    openMenu(*window(), std::move(m), at);
  };
  fClock->onBar = [this] { askBar(); };
  bar->gapR = bar->add<View>();
  bar->gapR->grow();
  bar->gapR->minWidth(BottomBar::kJoin);
  // Back to automation, Record automation and how it writes, in one pill (pick AU2). A part is there only while it is
  // needed: Back while a lane is off because its knob was moved by hand, the mode while it records.
  auto* ga = bar->add<AutoPill>();
  fAutoGroup = ga;
  // Each part is an icon with its name in very small text under it (Ilja, 24 Dec 2026).
  auto* back = ga->back = ga->add<WebButton>("Back", &kBackAuto, [this] { backToAutomation(); });
  fBackBtn = back;
  back->stacked = true;
  back->onFn = [] { return true; };  // it only shows while it has something to bring back
  back->litTop = 0xffffaa3c;
  back->ink = back->onInk = back->textInk = 0xff17120a;
  auto* ar = ga->arm = fCurve = ga->add<CurveButton>("Auto", [this] { setAutoRec(autoRec == AutoRec::Off ? autoMode : AutoRec::Off); });
  fRecBtn = ar;
  ar->stacked = true;
  ar->ink = 0xffdcdee6;
  ar->onInk = 0xffffb3b3;
  ar->litTop = SkColorSetARGB(60, 255, 90, 90);
  // the automation that plays now, with a red ring at its end: ready. A red dot and "Writing": every control moved while the
  // song plays is written down, and while that happens the dot is a red pen (Ilja, 25 Dec 2026)
  ar->tinted = true;
  ar->tip = "Record automation. When on, moving any control while the song plays writes a lane for it on its track. Right-click: Write, Touch or Latch, and the glide back time";
  ar->onRightClick = [this, ar] {
    std::vector<MenuItem> items = autoMenuItems();
    addControlItems(items, "track.recordAutomation");
    openBarMenu(ar, std::move(items));
  };
  auto* am = ga->mode = ga->add<WebButton>("Touch", &kModeTouch, nullptr);
  fAutoMode = am;
  am->stacked = true;
  am->ink = 0xffc9ccd4;
  am->tip = "How automation is written: Write, Touch or Latch, and the glide back time";
  am->onClick = [this, am] { openBarMenu(am, autoMenuItems()); };
  ga->lanesOff = [this] { return fSong ? std::max(0, fLanesOff) : 0; };
  ga->armed = [this] { return autoRec != AutoRec::Off; };
  ga->userHides = [this](const char* id) { return pref && pref(std::string("ui.hide.") + id) == "1"; };
  ga->resized = [bar] { bar->relayout(); };
  fAutoSync = [ga](bool force) { ga->sync(force); };
  // the Mixer: its window peeks out over the button under the pointer (pick MX3)
  WebGroup* gx = group(78);
  auto* mx = gx->add<MixerButton>(this, [this] { toggleMixer(); });
  mx->onRightClick = [this] { toggleMasterPop(); };
  fMixerBtn = mx;
  mx->first = true;
  mx->grow();
  mx->textInk = 0xffdcdee6;
  mx->onInk = 0xff8fb8ff;
  mx->cmd = "view.mixer";
  mx->tip = "Show / hide the Mixer. Right-click: the master volume. Scroll: turn it up or down";
  // the master's loudness: a button of its own
  WebGroup* gl = group(50);
  gl->bare = true;
  gl->ground = WebButton::Well;
  gl->card = 0;  // quiet: a small number on the bar, like the CPU
  auto* lb = gl->add<LoudButton>(loud, [this] { toggleLoudness(); });
  fLoudBtn = lb;
  lb->first = true;
  lb->ground = WebButton::Well;
  lb->grow();
  fCpu = bar->add<CpuMeter>();
  fCpu->tip = "CPU: how much of its time 421Thalamus needs to make the sound. Near 100 % the sound breaks up. Click for the CPU and frame box; the arrow, or a right-click, for the heaviest tracks and every setting that matters for it";
  fCpu->onClick = [this] { if (runCmd) runCmd("view.cpu"); };
  lb->menuMark = fCpu->menuMark = false;  // plain text on the bar: no corner marks beside it, the tips name the right-click
  fCpu->onRightClick = fCpu->onArrow = [this] { cpuMenu(); };
  // MIDI In / Out Display: there while a MIDI device is on (AppCore says so), its switch is view.midiio
  fMidiLights = bar->add<MidiLights>();
  fMidiLights->tip = "MIDI In / Out: a light when a keyboard or controller sends something, and when Fortuan sends MIDI to a control surface or as clock. Click for Controllers and MIDI mappings";
  fMidiLights->onClick = [this] { if (runCmd) runCmd("ctl.mappings"); };
  // ---- the second row (pick SH5): it comes up beside the bar's middle while the pointer rests on its grip, and stays after
  // a click on the grip. It holds what a narrow window has no room for and, as a Settings choice, the three switches below.
  fShelfOwn = std::make_unique<BarShelf>();
  fShelf = static_cast<BarShelf*>(fShelfOwn.get());
  auto* grip = fShelfGrip = outer->add<ShelfGrip>();
  grip->onClick = [this] { fShelf->pinned = !fShelf->pinned; openShelf(fShelf->pinned); };
  grip->placeNow(SkRect::MakeXYWH(0, 0, ShelfGrip::kW, ShelfGrip::kTall));
  // Spectrum and Low latency mode: icons with their names in very small text. They stand on the bar
  // (Ilja, 24 Dec 2026); Settings > Look can send them to the second row.
  WebGroup* gs = group(50 + 64 + 2);
  auto dress = [](WebButton* b, float w) {
    b->stacked = true;
    b->width(w);
    b->height(26);
    b->ink = 0xffaeb3bf;
    b->onInk = 0xff8fb8ff;
    return b;
  };
  auto chip = [&](const char* text, const Icon* ic, float w, std::function<void()> f) { return dress(gs->add<WebButton>(text, ic, std::move(f)), w); };
  auto* sp = chip("Spectrum", &kSpectrum, 50, [this] { toggleSpectrum(); });
  fSpecBtn = sp;
  sp->first = true;
  sp->onFn = [this] { return analysers.isOpen(); };
  sp->tip = "Spectrum: a see-through spectrum of the master (and the selected track) that floats over everything. Also in the Map's menu";
  fBolt = gs->add<BoltButton>("Low latency", nullptr);
  auto* lat = dress(fBolt, 64);
  fLatBtn = lat;
  lat->menuMark = false;  // its name takes the corner; the tip tells of the right-click
  lat->tip = "Low latency mode, for playing live: the arrangement is drawn simply, meters are never slowed. Right-click: when it acts, the buffer size, and reduced latency when monitoring";
  lat->onClick = [this] { setLatency(latency == 0 ? 2 : 0); };
  lat->onRightClick = [this, lat] {
    std::vector<MenuItem> items = latencyMenu();
    addControlItems(items, "transport.latency");
    openBarMenu(lat, std::move(items));
  };
  if (partsLive) {  // Live, beside Low latency (Ilja, 25 Dec 2026)
    auto* lv = chip("Live", &kLiveParts, 36, [this] { if (runCmd) runCmd("live.on"); });
    fLiveBtn = lv;
    lv->menuMark = false;
    lv->cmd = "live.on";
    lv->tip = "Live: the part you are in goes round until you choose another one, with a click on it or its number key. Right-click: when a part takes over, and what the screen does";
    lv->onRightClick = [this, lv] {
      std::vector<MenuItem> items = liveItems();
      addControlItems(items, "transport.live");
      openBarMenu(lv, std::move(items));
    };
  }
  // on the bar, or in the second row: there while the setting says so, or while a narrow window has no room for them
  fChips = [this, bar, gs] {
    const bool row = fShelfTab || fChipsFolded;
    View* to = row ? fShelf->tray() : static_cast<View*>(bar);
    View* from = gs->parent();
    if (from != to) {
      if (row && pref && fRows.empty()) orderControls();  // the bar's order as built, before a part leaves it
      if (std::unique_ptr<View> own = from->takeChild(gs)) to->addChild(std::move(own));
      if (row) {  // first in the row
        std::vector<View*> order{gs};
        for (auto& k : to->children()) if (k.get() != gs) order.push_back(k.get());
        to->orderChildren(order);
      } else {    // back at its place
        std::vector<View*> order;
        for (View* v : fBarBuilt) if (v->parent() == bar) order.push_back(v);
        bar->orderChildren(order);
        if (pref) orderControls();
      }
      bar->relayout();
    }
    placeBarParts();
  };
  // ---- the Map's tab (picks MP1, then MT1 of 24 Dec): grown out of the bar's edge; its menu holds the Map's other pictures
  fHandleOwn = std::make_unique<MapHandle>();
  auto* mh = fMapHandle = static_cast<MapHandle*>(fHandleOwn.get());
  mh->onClick = [this] { toggleMap(true); };
  mh->onMenu = [this](SkPoint at) { mapMenu(at); };
  mh->tip = "Show or hide the Map: stereo picture, spectrum, the song's wave, levels and the song overview. While the Map is only up under the pointer, a click keeps it. Its height: drag the Map's edge. Right-click: Spectrum, Visualizer";
  mh->cmd = "view.map";
  // ---- a narrow window: these take their small form or go to the second row, one after the other, until the bar fits
  const size_t mixFold = bar->folds.size();
  auto fit = [bar, mx, gx, mixFold] {
    gx->width(mx->room() + 2);
    if (mixFold < bar->folds.size()) bar->folds[mixFold].saves = mx->room(false) - mx->room(true);  // each look has its own width
  };
  fMixerPair = [fit, ga] { fit(); ga->sync(true); };
  bar->folds.push_back({38, [mx, fit](bool on) { mx->small = on; fit(); }});
  fit();
  bar->folds.push_back({ArrClock::kWide - ArrClock::kStack, [this](bool on) { fClock->setStacked(on); }});  // PT4 becomes PT2
  // to the second row and back; Capture is the last to go (Ilja: it stays visible while there is room)
  auto stow = [this, bar](std::vector<View*> vs) {
    return [this, bar, vs](bool on) {
      if (on && pref && fRows.empty()) orderControls();  // the bar's order as built, before a part leaves it
      View* from = on ? (View*)bar : fShelf->tray();
      View* to = on ? fShelf->tray() : (View*)bar;
      for (View* v : vs)
        if (v->parent() == from) if (std::unique_ptr<View> own = from->takeChild(v)) to->addChild(std::move(own));
      if (on) return;
      std::vector<View*> order;  // back at its place
      for (View* v : fBarBuilt) if (v->parent() == bar) order.push_back(v);
      bar->orderChildren(order);
      if (pref) orderControls();
    };
  };
  auto room = [bar](std::vector<View*> vs) {
    return [bar, vs] {
      float w = 0;
      for (View* v : vs) if (v->parent() == bar && !v->hidden()) w += v->frame().width() + 4;
      return w;
    };
  };
  auto away = [&](std::vector<View*> vs, float w) {
    BottomBar::Fold f{w, stow(vs)};
    f.measure = room(vs);
    bar->folds.push_back(std::move(f));
  };
  {
    BottomBar::Fold f{partsLive ? 156.f : 120.f, [this](bool on) { fChipsFolded = on; fChips(); }};
    f.measure = [bar, gs] { return gs->parent() == bar && !gs->hidden() ? gs->frame().width() + 4 : 0.f; };
    bar->folds.push_back(std::move(f));
  }
  away({fMidiLights}, MidiLights::kW + 4);
  away({fCpu}, CpuMeter::kWide + 4);
  away({gl}, 54);
  away({gk}, 62);
  away({fLocL, fLocR}, 256);
  away({gc}, 80);
  bar->folds.back().measure = [bar, gc] { return gc->parent() == bar && !gc->hidden() ? gc->frame().width() + 4 + (bar->floats() ? 14.f : 0.f) : 0.f; };
  // ---- the islands as they come (Ilja, 24 Dec 2026). Settings > Look > Customise the buttons puts a part on another one.
  //   left: the app, the assistant (last: its bubble grows into the free room)
  //   between left and centre, alone in the middle of the free room: Capture (Ilja, 24 Dec 2026)
  //   centre: the loop's ends, the transport with the automation beside Play and Record, tempo, position, the Mixer and
  //           beside it the loudness, which belongs to it (Ilja, 24 Dec 2026)
  //   right: the keyboard piano first, then Low latency mode, CPU
  bar->orderChildren({logo, ai, bar->gapL, gc, fLocL, fLocR, gt, ga, tbox, fClock, gx, gl, bar->gapR, gk, gs, fMidiLights, fCpu});
  for (auto& k : bar->children()) fBarBuilt.push_back(k.get());
  // what can be hidden and renamed, by the old app's names (bar_menus.cpp)
  barControl("transport.logo", "Fortuan menu button", logo, 36, true, logo);
  barControl("transport.assistant", "Assistant button", ai, AskButton::kOpen, false, ai);
  barControl("transport.locatorLeft", "left locator", fLocL, 124);
  barControl("transport.locatorRight", "right locator", fLocR, 124);
  barControl("transport.home", "Go to start button", home, 32, false, home, true);
  barControl("transport.loop", "Loop button", loop, 32, false, loop, true);
  barControl("transport.play", "Play and Stop button", playB, 38, false, playB, true);
  barControl("transport.record", "Record button", recB, 32, true, recB, true);
  barControl("transport.capture", "Capture button", cap, 74, false, cap, true);
  barControl("transport.keyboard", "Keyboard piano button", kb, 56, false, nullptr, true);
  for (auto* b : {kbPlay, kbWin}) {
    b->menuMark = false;
    b->onRightClick = [this, b] {
      std::vector<MenuItem> items;
      addControlItems(items, "transport.keyboard");
      openBarMenu(b, std::move(items));
    };
  }
  // The Spectrum has its own button in the Map's corner (Ilja, 24 Dec 2026: "too
  // much out in the open" on the bar). Customise the buttons can put the Spectrum on the bar.
  // the two stand in one box, which moves as a button group does (and so can be put on another island)
  barControl("transport.metronome", "Metronome button", click, 26, false, click, true);
  barControl("transport.tempo", "tempo box", fTempo, 92, false, nullptr, true);
  barControl("transport.mixer", "Mixer button", mx, 76, false, mx, true);
  barControl("transport.midi", "MIDI In / Out lights", fMidiLights, MidiLights::kW, false, fMidiLights);
  barControl("transport.performance", "performance meter", fCpu, CpuMeter::kWide, true, fCpu);
  barControl("transport.clock", "position and clock", fClock, ArrClock::kWide);
  barControl("top.backToAutomation", "Back to automation button", back, 42, false, back, true);
  barControl("track.recordAutomation", "Record automation button", ar, 62, false, ar, true);
  barControl("transport.spectrum", "Spectrum button", sp, 50, false, sp, true);
  barControl("transport.latency", "Low latency mode button", lat, 64, false, lat, true);
  if (partsLive) barControl("transport.live", "Live button", fLiveBtn, 36, false, fLiveBtn, true);
  barControl("transport.map", "Map handle", mh, MapHandle::kW);
  barControl("transport.loudness", "loudness box", lb, 48, true, nullptr, true);
  for (auto& k : fBarControls) if (k.id == "transport.play" || k.id == "top.backToAutomation" || k.id == "track.recordAutomation" || k.id == "transport.latency" || k.id == "transport.spectrum" || k.id == "transport.live") k.rename = false;  // their text is a state, or the very small name under an icon
  for (auto& k : fBarControls) if (k.id == "transport.spectrum") { k.off = true; k.view->setHidden(true); }
  for (auto& k : fBarControls) if (k.id == "transport.midi") { k.gone = true; k.rename = false; k.view->setHidden(true); }  // until a MIDI device is on
  gs->width(partsLive ? 64 + 36 + 2 : 64 + 2);
  lat->first = true;
  ga->sync(true);
  // the Map
  fMap = h->add<ArrMapPanel>(this);
  // its edge, dragged far past its smallest height and let go there: it hides (pick MR1)
  fMap->onHideDrag = [this] { if (mapShown()) toggleMap(); };
  analysers.opened = [this] { fSpecBtn->invalidate(); fMap->specButton()->invalidate(); };
  fBottom = h;
  analysers.window = [this] { return window(); };
  analysers.engine = [this] { return fEngine.get(); };
  analysers.wakeUp = [this] { animate(); };
  viz.window = analysers.window;
  viz.wakeUp = analysers.wakeUp;
  // "let's have the spectrum button in the Map's menu" (Ilja, 23 Dec 2026)
  viz.panelItems = [this](std::vector<MenuItem>& o) {
    MenuItem m;
    m.label = "Spectrum over everything";
    m.sub = "see-through, of the master and the selected track";
    m.check = true;
    m.checked = analysers.isOpen();
    m.run = [this] { toggleSpectrum(); };
    o.push_back(std::move(m));
  };
  viz.mapItem = [this] {
    MenuItem m;
    m.label = "Map";
    m.sub = "the small picture of the whole song";
    m.check = true;
    m.checked = mapShown();
    m.run = [this] { toggleMap(true); };
    return m;
  };
  auto track = [this](const std::string& id) -> const song::Track* {
    if (fSong) for (auto& t : fSong->tracks) if (t.id == id) return &t;
    return nullptr;
  };
  analysers.tracks = [this] { std::vector<std::string> o; if (fSong) for (auto& t : fSong->tracks) o.push_back(t.id); return o; };
  analysers.trackName = [track](const std::string& id) { auto* t = track(id); return t ? t->name : std::string(); };
  analysers.trackColor = [track](const std::string& id) { auto* t = track(id); return t ? t->color : SkColor(0xff4cc9f0); };
  fBottomOwn = std::move(holder);
}

void ArrangeScreen::mixerLook(const std::string& id) {
  auto* b = static_cast<MixerButton*>(fMixerBtn);
  b->setLook(MixerButton::lookOf(id));
  fMixerPair();
  b->invalidate();
  if (fTransport) fTransport->relayout();
}

void ArrangeScreen::mixerFader(int track, float pos) {
  if (fMixerBtn) static_cast<MixerButton*>(fMixerBtn)->faderMoved(track, fSong ? (int)fSong->tracks.size() : 1, pos);
}

void ArrangeScreen::captureChanged() {
  fCapture->refresh();
  uint32_t keys = 0;
  if (heldNotes) for (int p : heldNotes()) keys |= KeysButton::keyOf(p);
  fKeysLit->hold(keys);
}

// right-click on the loop's start or end: every part of the song, the looped one ticked
void ArrangeScreen::partsMenu(LocatorLcd* l, SkPoint at) {
  std::vector<MenuItem> m;
  if (fSong && !fSong->sections.empty()) {
    MenuItem h;
    h.label = "Loop a part of the song";
    h.head = true;
    m.push_back(h);
    std::vector<int> order(fSong->sections.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = (int)i;
    std::sort(order.begin(), order.end(), [&](int a, int b) { return fSong->sections[a].start < fSong->sections[b].start; });
    for (int i : order) {
      const song::Section& s = fSong->sections[i];
      MenuItem k;
      k.label = s.name;
      k.shortcut = "bar " + std::to_string(fSong->sigs.pos(s.start + 1e-6).bar + 1);
      k.check = true;
      k.checked = sectionLooped(i);
      k.icon = [col = s.color](SkCanvas* c, SkPoint p, SkColor) { c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(p.x() - 5, p.y() - 5, 10, 10), 3, 3), fillP(col)); };
      k.run = [this, i] { loopSection(i); };
      m.push_back(std::move(k));
    }
  }
  MenuItem row;
  row.label = "Song parts over the tracks";
  row.sub = "name and colour the intro, the drop, the break";
  row.check = true;
  row.checked = cmdOn && cmdOn("view.sections");
  row.run = [this] { if (runCmd) runCmd("view.sections"); };
  m.push_back(std::move(row));
  addControlItems(m, controlAt(l));
  openMenu(*window(), std::move(m), at);
}

void ArrangeScreen::toggleLoudness() {
  if (Window* w = window()) LoudWindow::toggle(*w, loud, fBottom && !fBottom->hidden() ? fLoudBtn : nullptr, [this] { analysers.show(); });
}

void ArrangeScreen::toggleSpectrum() {
  const bool sel = fSong && selTrack >= 0 && selTrack < (int)fSong->tracks.size();
  analysers.toggle(sel ? fSong->tracks[(size_t)selTrack].id : "");
}

void ArrangeScreen::showTopBar(bool on) {
  if (!fTopBar || fTopBar->hidden() == !on) return;
  fTopBar->setHidden(!on);
  placeTopRow();
}

void ArrangeScreen::setWindowRoom(float left, float right, float minH) {
  fTopLeft->width(left);
  fTopRight->width(right);
  fTopRow->height(std::max(27.f, minH));
  fTopRoom = left > 0 || right > 0;
  placeTopRow();
}

void ArrangeScreen::placeTopRow() {
  const bool bar = !fTopBar->hidden();
  fTopRow->setHidden(!bar && !fTopRoom);  // Focus: only the window's buttons and the song's name are left
  fTopName->setHidden(bar);
  relayout();
}

void ArrangeScreen::buildTopSlot() { fTopSlot = add<FloatHolder>(); }

void ArrangeScreen::placeFloats() {
  fSongOv->place();
  if (fPiano) fPiano->roomChanged(fTimeline->winRect().width());
  autoPlace();
  if (!fFoot) return;
  setFoot(fFoot->place(hidden() ? nullptr : this));
  placeBarParts();
}

void ArrangeScreen::setSideRoom(float w) {
  if ((w > 0) == !fSideV->hidden() && (w <= 0 || w == fSideV->frame().width())) return;
  fSideV->width(w).setHidden(w <= 0);
  relayout();
}

void ArrangeScreen::setFoot(float h) {
  for (View* v : {(View*)this, fSideV, fLeftV->parent()->parent()->parent(), fLeftV->parent()->parent(), fLeftV->parent(), fLeftV, (View*)fClipsV, (View*)fClipsV->canvas(), (View*)fSongOv, fTools, fModeTools}) v->setUnder(h);
  // scrolled up, the track headers and the buttons on them go over the ruler and its rows, up to the top bar (Ilja, 23 Dec 2026)
  const float over = fMode == Mode::Live ? 0 : ArrRuler::kH + rowsAbove();
  for (View* v : {(View*)fHeaders, (View*)fHeaders->parent(), fHeadTools}) v->setUnder(h, 0, 0, over);
  // sideways the arrangement goes on behind the tracks, to the window's edge
  const float w = fRightV->hidden() ? 0 : fLeftV->frame().width() + fLineV->frame().width(), l = fHdrRight ? 0 : w, r = w - l;
  for (View* v : {fRightV, (View*)fTimeline, (View*)fRangeBox, fTimeline->parent(), fAutoHold}) if (v) v->setUnder(h, l, r);
  for (View* v : {(View*)fLiveRow, (View*)fRuler, (View*)fTempoRow, (View*)sectionRow, (View*)chordRow, arcRow, (View*)fLive}) v->setUnder(0, l, r);
}

void ArrangeScreen::toggleMap(bool slide) {
  if (!fMap) return;
  // up under the pointer already: it only stays, nothing moves. Out of hiding: it slides in
  if (slide && !mapShown() && !fPeek.home) slideMap(); else showMap(!mapShown());
  if (onMapShown) onMapShown(mapShown());
}

void ArrangeScreen::showMap(bool on) {
  if (!fMap || (on == mapShown() && (!fPeek.home || fPeek.slide))) return;  // on its way in already: it goes on
  if (!on) fPeek.armed = false;
  dockMap(on);
  frameStateChanged();
}

void ArrangeScreen::setHeadersRight(bool on) {
  if (on == fHdrRight) return;
  fHdrRight = on;
  View* body = fLeftV->parent();
  YGNodeStyleSetFlexDirection(body->node(), on ? YGFlexDirectionRow : YGFlexDirectionRowReverse);
  YGNodeStyleSetPadding(fLeftV->node(), YGEdgeLeft, on ? 0 : kHeadEdge);
  YGNodeStyleSetPadding(fLeftV->node(), YGEdgeRight, on ? kHeadEdge : 0);
  fModeTools->justify(on ? 2 : 0);  // over the empty end of the ruler, not over bar 1
  fClipsV->modesRight(on);
  body->relayout();
  body->invalidate();
}

void ArrangeScreen::modesScroll() {
  const float y = fMode == Mode::Arrangement ? -std::max(0.f, fV.y0) : 0;
  if (y == fModeTools->scrollOff.fY) return;
  fModeTools->scrollOff.fY = y;
  fModeTools->invalidate();
}

void ArrangeScreen::frameStateChanged() {
  if (fTopBar) fTopBar->invalidate();
  if (fTransport) fTransport->invalidate();
  if (fRecBtn) fRecBtn->setText(autoRec == AutoRec::Off ? "Auto" : "Writing");
  if (fAutoMode) {
    fAutoMode->setText(autoMode == AutoRec::Touch ? "Touch" : autoMode == AutoRec::Latch ? "Latch" : "Write");
    static_cast<WebButton*>(fAutoMode)->setIcon(autoMode == AutoRec::Touch ? &kModeTouch : autoMode == AutoRec::Latch ? &kModeLatch : &kModeWrite);
  }
  if (fAutoSync) fAutoSync(false);
  if (onState) onState();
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
    const float s = MapChips::of(this);
    c->drawRRect(SkRRect::MakeRectXY(bounds(), ctlCorner(3), ctlCorner(3)),
                 fillP(x.th.flat ? withAlpha(hovered() ? mix(x.th.strip, SK_ColorWHITE, 0.94f) : x.th.strip, s) : SkColorSetARGB((int)((hovered() ? 160 : 115) * s), 0, 0, 0)));
    const SkColor col = x.th.flat ? withAlpha(hovered() ? x.th.ink : x.th.lab, s) : SkColorSetARGB((int)((hovered() ? 220 : 140) * s), 255, 255, 255);
    labelAt(c, x, fText(), 5, 10.4f, 9, col, bounds().width() - 16);
    SkPath p;
    const float ax = bounds().width() - 9;
    p.moveTo(ax, 5.5f);
    p.lineTo(ax + 5, 5.5f);
    p.lineTo(ax + 2.5f, 9);
    p.close();
    c->drawPath(p, fillP(col));
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Down) { SkRect r = winRect(); openMenu(*window(), fItems(), {r.left(), r.bottom() + 4}); static_cast<MapChips*>(parent())->heldBy(window()->topLayer()); }
    return true;
  }
  std::string describe() const override { return fText(); }

 private:
  std::function<std::string()> fText;
  std::function<std::vector<MenuItem>()> fItems;
};

class MapPane : public View {  // one pane of the Map: its own dark face; a hairline on its right
 public:
  explicit MapPane(bool line = true) : fLine(line) { screen = clips = true; outset = 0; }
  void paint(SkCanvas* c, const Ctx& x) override {
    c->drawRect(bounds(), fillP(mapGround(x.th)));
    if (fLine) c->drawRect(SkRect::MakeLTRB(bounds().right() - 1, 0, bounds().right(), bounds().height()), fillP(mapLine(x.th)));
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

MapCorner::MapCorner(const Icon* icon, std::function<void()> click) : WebButton("", icon, std::move(click)) {
  style = Plain;
  ground = Ghost;
  menuMark = false;
  coversMeters = true;
  hitPad = kIn + 2;
  width(kW);
  height(kTall);
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(node(), YGEdgeLeft, kIn);
  YGNodeStyleSetPosition(node(), YGEdgeBottom, kIn);
  tip = "Spectrum: a see-through spectrum of the master (and the selected track) that floats over everything. Right-click: what the Map can show";
}

void MapCorner::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const SkRect b = bounds();
  const bool on = onFn && onFn(), hot = hovered();
  if (on || hot) {
    const float q = ctlCorner(4);
    c->drawRRect(SkRRect::MakeRectXY(b, q, q), fillP(on ? (hot ? mix(th.accentFill, SK_ColorWHITE, 0.92f) : th.accentFill) : th.flat ? th.strip : pageC(0xff30313a)));
  }
  drawIcon(c, *icon(), SkRect::MakeXYWH(b.centerX() - 8, b.centerY() - 8, 16, 16), on ? th.onAccent : hot ? th.ink : fClear ? th.lab : withAlpha(th.lab, 0.5f));
}

void MapChips::show(bool on) {
  if (on == fOn) return;
  fOn = on;
  fAt = -1;
  animate();
}

bool MapChips::tick(double now) {
  const float d = fAt < 0 ? 0 : (float)(now - fAt);
  fAt = now;
  fClear = std::clamp(fClear + (fOn ? d / 0.12f : -d / 0.25f), kRest, 1.f);
  invalidate();
  return fClear != (fOn ? 1.f : kRest);
}

void ArrMapPanel::clearOfTab(float under) {
  if (under == fUnderTab) return;
  fUnderTab = under;
  const float at = under > 0 ? std::max(3.f, under - kEdge + 2) : 3;
  // the wave's row alone: the tab is in the middle of the window, and the spectrum has its frequencies written under its row
  YGNodeStyleSetMargin(fChips.back()->node(), YGEdgeTop, at);
  fChips.back()->relayout();
  fWaveV->numbersY = 24 + at;
  fWaveV->invalidate();
}

void ArrMapPanel::pointerAt(SkPoint p, bool inside) {
  constexpr float kNear = 24;  // points around the row
  {  // the edge that sizes the Map lights up under the pointer: not through its tab, a window or a menu over it
    const SkRect r = winRect();
    const float z = kEdge * winScale();
    bool hot = inside && !hidden() && p.x() >= r.left() && p.x() <= r.right() && (fAtTop ? p.y() <= r.bottom() && p.y() > r.bottom() - z : p.y() >= r.top() && p.y() < r.top() + z);
    if (hot) hot = window()->viewAt(p) == this;
    if (hot != fEdgeHot) { fEdgeHot = hot; invalidate(); }
  }
  fCorner->setClear(inside && winRect().contains(p.x(), p.y()));
  for (MapChips* r : fChips) {
    bool on = inside && r->winRect().makeOutset(kNear, kNear).contains(p.x(), p.y());
    if (on) {  // not through a window, a menu or the Mixer that lies over the Map
      const View* v = window()->viewAt(p);
      if (v == (const View*)fS->mapHandle()) v = this;  // its tab lies on it
      while (v && v != this) v = v->parent();
      on = v != nullptr;
    }
    r->show(on || r->held());
  }
}

ArrMapPanel::ArrMapPanel(ArrangeScreen* s) : fS(s) {
  screen = true;
  row();
  fit(1);
  height(panelHeight);
  YGNodeStyleSetPadding(node(), YGEdgeTop, kEdge);  // its edge: drag to make the Map taller or lower
  clips = true;
  outset = 0;
  tip = "";
  auto chips = [this](View* pane) {
    auto* r = pane->add<MapChips>();
    fChips.push_back(r);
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
    YGNodeStyleSetMaxWidthPercent(r->node(), 98);  // a narrow pane: the switches go on in a second line
    YGNodeStyleSetHeightAuto(r->node());
    r->wrap();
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
  // the scope, spectrum and wave are dark screens in every theme (the theme's display colour): plain white lines on them
  st->onPaint = [this](SkCanvas* c, const Ctx&, const SkRect& b) {
    if (!gridStereo) return;
    const float cx = b.centerX(), cy = 14 + (b.height() - 14) / 2, r = std::min(b.width(), b.height() - 14) / 2 - 6;
    SkPaint g = lineP(pageC(SkColorSetARGB(28, 255, 255, 255)));
    c->drawLine(cx - r, cy, cx + r, cy, g);
    c->drawLine(cx, cy - r, cx, cy + r, g);
    SkPaint d = lineP(pageC(SkColorSetARGB(18, 255, 255, 255)));
    c->drawLine(cx - r * 0.7f, cy - r * 0.7f, cx + r * 0.7f, cy + r * 0.7f, d);
    c->drawLine(cx - r * 0.7f, cy + r * 0.7f, cx + r * 0.7f, cy - r * 0.7f, d);
  };
  st->onOver = [this](SkCanvas* c, const Ctx& x, const SkRect& b) {
    if (!gridStereo && !numsStereo) return;
    SkFont f = x.text.mono();
    f.setSize(8);
    const float cx = b.centerX(), cy = 14 + (b.height() - 14) / 2, r = std::min(b.width(), b.height() - 14) / 2 - 6;
    if (gridStereo) {
      c->drawSimpleText("L", 1, SkTextEncoding::kUTF8, cx - r * 0.7f - 8, cy - r * 0.7f + 2, f, fillP(pageC(SkColorSetARGB(90, 255, 255, 255))));
      c->drawSimpleText("R", 1, SkTextEncoding::kUTF8, cx + r * 0.7f + 3, cy - r * 0.7f + 2, f, fillP(pageC(SkColorSetARGB(90, 255, 255, 255))));
    }
    if (numsStereo && fS->playing()) {
      char t[16];
      std::snprintf(t, sizeof t, "%+.2f", fCorr);
      utf8::draw(c, t, b.right() - 30, b.bottom() - 4, f, fillP(fCorr < 0 ? pageC(0xffff6b6b) : pageC(SkColorSetARGB(130, 255, 255, 255))));
    }
  };
  fCorner = st->add<MapCorner>(&kSpectrum, [this] { fS->toggleSpectrum(); });
  fCorner->onFn = [this] { return fS->analysers.isOpen(); };
  fCorner->onRightClick = [this] { const SkRect r = fCorner->winRect(); fS->mapMenu({r.left(), r.top() - 4}); };
  // spectrum: the line (task MWV: as in the web app), or the scrolling picture
  auto* sp = add<MapPane>();
  fSpec = sp;
  sp->grow(385);
  sp->minWidth(90);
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
      c->drawLine(0, y + 0.5f, b.width() - 1, y + 0.5f, lineP(pageC(SkColorSetARGB(20, 255, 255, 255))));
      c->drawSimpleText(hz[i - 1], std::strlen(hz[i - 1]), SkTextEncoding::kUTF8, b.width() - 24, y - 2, f, fillP(pageC(SkColorSetARGB(70, 255, 255, 255))));
    }
  };
  // the song's wave: scrolls with the playhead (task MWV)
  auto* wv = add<MapPane>();
  fWave = wv;
  wv->grow(632);
  wv->minWidth(210);  // its switches side by side (task CTX)
  fWaveV = wv->add<MapWave>(fS);
  fWaveV->grow();
  fWaveV->widthPct(100);
  fWaveV->onMenu = [this](SkPoint at) { waveMenu(at); };
  fWaveV->onKeep = [this] { if (onState) onState(state()); };
  YGNodeStyleSetMargin(fWaveV->node(), YGEdgeRight, 1);
  View* cw = over(wv);
  fWaveV->switches = cw;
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
    const SkColor lab = pageC(SkColorSetARGB(150, 255, 255, 255));
    c->drawSimpleText("dBFS", 4, SkTextEncoding::kUTF8, 3, 11, h, fillP(lab));
    c->drawSimpleText("LUFS", 4, SkTextEncoding::kUTF8, 59, 11, h, fillP(lab));
    const float top = 22, bot = 92;
    SkFont sf = x.text.mono();
    sf.setSize(7.5f);
    for (int db : {0, -12, -24, -48}) {
      std::string t = std::to_string(db);
      utf8::draw(c, t, 1, levelY((float)db, top, bot) + 3, sf, fillP(pageC(SkColorSetARGB(120, 255, 255, 255))));
    }
    // the peak number over L R
    char pk[16];
    if (fPeakDb < -100) std::snprintf(pk, sizeof pk, "-∞"); else std::snprintf(pk, sizeof pk, "%.1f", fPeakDb);
    float pw = utf8::width(sf, pk);
    utf8::draw(c, pk, 52 - pw, 20, sf, fillP(fPeakDb > 0 ? pageC(0xffff6b6b) : pageC(SkColorSetARGB(210, 255, 255, 255))));
    // the wells behind L R
    for (float wx : {21.f, 38.f}) c->drawRect(SkRect::MakeXYWH(wx, top, 14, bot - top), fillP(x.th.light ? x.th.display : pageC(0xff1a1d21)));
    // LUFS M S I: dark wells with a green line at the loudness
    const float lv3[3] = {fLufsM, fLufsS, fLufsI};
    for (int i = 0; i < 3; ++i) {
      SkRect w = SkRect::MakeXYWH(59 + i * 18.f, top, 14, bot - top);
      c->drawRect(w, fillP(x.th.light ? x.th.display : pageC(0xff1a1d21)));
      if (lv3[i] > -69) {
        float y = levelY(lv3[i] + 14, top, bot);  // the page shows LUFS on the dBFS scale moved by 14 (-14 LUFS at 0 dB's place)
        c->drawRect(SkRect::MakeLTRB(w.left(), y - 1, w.right(), y + 1), fillP(pageC(0xff3ecf8e)));
      }
    }
    SkFont lf = x.text.mono();
    lf.setSize(8.5f);
    const char* ls[5] = {"L", "R", "M", "S", "I"};
    const float lx[5] = {25, 42, 63, 81, 99};
    for (int i = 0; i < 5; ++i) c->drawSimpleText(ls[i], 1, SkTextEncoding::kUTF8, lx[i], b.height() - 4, lf, fillP(pageC(SkColorSetARGB(150, 255, 255, 255))));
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
  std::vector<MenuItem> m{mapSwitch("Frequency lines", &fSpecV->grid, done), mapSwitch("Average and hold line", &fSpecV->hold, done),
                          mapSwitch("Selected tracks in their colours", &trackSpec, done), {"-"},
                          mapSwitch("Scrolling picture instead of the line", &scrollSpec, done), {"-"}};
  if (fS->viz.panelItems) fS->viz.panelItems(m);  // the big see-through spectrum, which had a button on the bar
  openMenu(*window(), std::move(m), at);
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
  const float li = m.lufsI;  // gated, measured by the engine since the song was opened (or the loudness window's Reset)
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
  fPeakDb = -200;
  invalidate();
}

void ArrMapPanel::paint(SkCanvas* c, const Ctx& x) {
  c->drawRect(area(), fillP(mapGround(x.th)));  // while it slides in, area() is the part that is out of its edge
  const float w = bounds().width();
  const float top = fAtTop ? bounds().height() - 3 : area().top();
  c->drawRect(SkRect::MakeXYWH(0, top, w, 3), fillP(x.th.flat ? x.th.panel : pageC(0xff15171a)));
  // the edge that sizes it: a line along all of it while the pointer is there or drags it; red when letting go hides the Map
  if (edgeLit()) c->drawRect(SkRect::MakeXYWH(0, fAtTop ? bounds().height() - 2 : area().top(), w, 2), fillP(fWillHide ? x.th.rec : x.th.accent));
}

void ArrMapPanel::paintOver(SkCanvas* c, const Ctx& x) {}

void ArrMapPanel::setAtTop(bool on) {
  if (on == fAtTop) return;
  fAtTop = on;
  YGNodeStyleSetPadding(node(), YGEdgeTop, on ? 0 : kEdge);
  YGNodeStyleSetPadding(node(), YGEdgeBottom, on ? kEdge : 0);
  relayout();
}

void ArrMapPanel::setPanelHeight(float h) {
  h = std::clamp(h, kMinH, kMaxH);
  if (h == panelHeight) return;
  panelHeight = h;
  height(h);
}

bool ArrMapPanel::pointer(const PointerEvent& e, SkPoint p) {
  const bool grip = onEdge(p);  // the edge towards the tracks
  if (e.kind == PointerEvent::Down && e.button != 0) return false;
  if (e.kind == PointerEvent::Down && e.clicks == 2 && grip) { setPanelHeight(kNormalH); if (onHeight) onHeight(panelHeight); return true; }
  if (e.kind == PointerEvent::Down && grip) {
    fResize = true;
    fWillHide = false;
    fY0 = winRect().top() + p.y() * winScale();
    fH0 = panelHeight;
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move && fResize) {
    const float wy = winRect().top() + p.y() * winScale();
    const float want = fH0 - (fAtTop ? fY0 - wy : wy - fY0);
    const bool hide = want < kMinH - kLetGo;
    if (hide != fWillHide) { fWillHide = hide; invalidate(); }
    setPanelHeight(want);
    return true;
  }
  if (e.kind == PointerEvent::Up && fResize) {
    const bool hide = fWillHide;
    fResize = fWillHide = false;
    invalidate();
    if (hide) {  // it goes, and comes back as tall as it was
      setPanelHeight(fH0);
      if (onHeight) onHeight(panelHeight);
      if (onHideDrag) onHideDrag();
    } else if (onHeight) onHeight(panelHeight);
    return true;
  }
  return false;
}

void ArrangeScreen::setClockFormat(const std::string& f) {
  fClock->setFormat(f);
  fClock->set(fBeat, fSong.get());
}

}  // namespace fn::ui
