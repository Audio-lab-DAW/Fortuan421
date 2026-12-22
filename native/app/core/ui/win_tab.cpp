// Fortuan Native (task WCN): the window tab (see win_tab.h).
#include "core/ui/win_tab.h"

#include <algorithm>
#include <cmath>

#include "core/safe_text.h"
#include "core/ui/materials.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "yoga/Yoga.h"

namespace fn::ui {

WinTab::Look WinTab::look = WinTab::Wells;

const WinTab::Metrics& WinTab::m() {
  //                             h   box glyph pad gap  font  track inset
  static const Metrics k[] = {{30, 22, 18, 6, 6, 12.f, 1.2f, 0},     // Wells
                              {20, 16, 18, 5, 1, 10.5f, 0.9f, 0},    // Slim
                              {22, 16, 15, 3, 3, 10.5f, 1.0f, 0},    // SmallWells
                              {20, 16, 18, 6, 1, 10.5f, 0.9f, 0},    // Strip
                              {18, 14, 17, 6, 0, 10.f, 0.8f, 4},     // Capsule
                              {18, 14, 17, 7, 0, 10.f, 0.8f, 0},     // PillFloat
                              {18, 14, 17, 7, 0, 10.f, 0.8f, 0},     // PillTab
                              {18, 14, 17, 7, 0, 10.f, 0.8f, 0},     // PillCentre
                              {18, 14, 17, 7, 0, 10.f, 0.8f, 0}};    // PillTwin
  return k[look];
}
float WinTab::corner() { return look == Capsule ? m().h / 2 + m().inset : outside() ? m().h / 2 : 8; }
float WinTab::lift() { return m().h + (look == PillTab ? 0 : 3); }

namespace {
constexpr SkColor kBlue = 0xff6ea8ff, kRed = 0xffff6a6a;

bool wells() { return WinTab::look == WinTab::Wells || WinTab::look == WinTab::SmallWells; }
float ws() { return WinTab::m().box / 22; }                                // the wells' scale
float gs() { return std::clamp(WinTab::m().box / 22 + .07f, .75f, 1.f); }  // the signs' scale
float radius() { return std::max(3.5f, 5.5f * ws()); }

SkPaint solid(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
SkPaint line(SkColor c, float w) { SkPaint p = solid(c); p.setStroke(true); p.setStrokeWidth(w); p.setStrokeCap(SkPaint::kRound_Cap); return p; }

// capitals with room between them, one character at a time (a font has no letter spacing of its own)
float spaced(SkCanvas* c, const SkFont& f, const std::string& s, float x, float y, const SkPaint& p) {
  const float x0 = x, track = WinTab::m().track;
  for (size_t i = 0; i < s.size();) {
    const size_t n = std::max<size_t>(1, utf8::charLen(s, i));
    const std::string_view ch(s.data() + i, n);
    if (c) utf8::draw(c, ch, x, y, f, p);
    x += utf8::width(f, ch) + track;
    i += n;
  }
  return std::max(0.f, x - x0 - track);
}

// the wall of a well next to a lit piece: only the edge lights up, nothing glows
void litWall(SkCanvas* c, const SkRect& well, const SkRect& at, SkColor col, float a) {
  c->save();
  c->clipRect(at);
  c->drawRRect(SkRRect::MakeRectXY(well.makeInset(.5f, .5f), radius(), radius()), line(withAlpha(col, a), 1));
  c->restore();
}

class Piece : public Button {  // the gear, the X or a window's own button: only its sign, the tab draws what is around it
 public:
  enum Kind { Gear, Shut, Tool };
  Piece(Kind k, TabTool t) : Button("", std::move(t.run)), fKind(k), fT(std::move(t)) {
    const WinTab::Metrics& M = WinTab::m();
    fLabel->setHidden(true);
    glows = false;
    outset = 0;
    padding(0);
    tip = fT.tip;
    YGNodeStyleSetMinHeight(node(), 0);
    float w = wells() ? (fKind == Gear ? M.glyph : M.box) : M.glyph;
    if (fKind == Tool && !fT.icon) w = 10 + .62f * M.font * (float)fT.name.size();
    width(w).height(M.box);
  }
  void hoverChanged() override { if (parent()) (parent()->asWinTab() ? parent() : parent()->parent())->invalidate(); invalidate(); }
  std::string describe() const override { return fKind == Gear ? "Window menu" : fKind == Shut ? "Close" : fT.name; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect b = bounds();
    const Theme& th = x.th;
    const bool key = focused() && window() && window()->keyFocus;
    if (key) c->drawRRect(SkRRect::MakeRectXY(b.makeInset(1, 1), 4, 4), line(th.focusIn, 1.5f));
    const SkColor bright = th.light ? th.ink : SK_ColorWHITE;
    SkColor ink = hovered() ? bright : th.lab;
    if (fOn) ink = mix(th.accent, bright, .45f);
    if (!wells()) {  // a quiet patch under the pointer, a tinted one while on
      const SkRect h = b.makeInset(1, .5f);
      const float r = WinTab::look >= WinTab::Capsule ? h.height() / 2 : 4;
      if (fOn) c->drawRRect(SkRRect::MakeRectXY(h, r, r), solid(withAlpha(th.accent, .26f)));
      if (hovered()) c->drawRRect(SkRRect::MakeRectXY(h, r, r), solid(withAlpha(fKind == Shut ? kRed : bright, fKind == Shut ? .28f : .1f)));
    }
    const float mx = b.centerX(), my = b.centerY(), s = gs();
    if (fKind == Tool) {
      if (fT.icon) { const float q = std::min(16.f, b.height()); fT.icon(c, SkRect::MakeXYWH(mx - q / 2, my - q / 2, q, q), ink); return; }
      const SkFont f = x.text.inter(600, WinTab::m().font);
      utf8::draw(c, fT.name, mx - utf8::width(f, fT.name) / 2, my + WinTab::m().font * .36f, f, solid(ink));
      return;
    }
    if (fKind == Shut) {
      const float r = 4.2f * s;
      const SkPaint p = line(ink, std::max(1.4f, 1.7f * s));
      c->drawLine(mx - r, my - r, mx + r, my + r, p);
      c->drawLine(mx + r, my - r, mx - r, my + r, p);
      return;
    }
    SkPathBuilder g;  // eight teeth
    const float turn = hovered() ? 22.5f : 0;
    for (int i = 0; i < 8; ++i)
      for (int k = 0; k < 4; ++k) {
        static const float da[4] = {-14, -9, 9, 14}, rr[4] = {4.9f, 6.6f, 6.6f, 4.9f};
        const float a = (i * 45 + da[k] + turn) * SK_FloatPI / 180;
        const SkPoint q{mx + s * rr[k] * std::cos(a), my + s * rr[k] * std::sin(a)};
        if (i == 0 && k == 0) g.moveTo(q); else g.lineTo(q);
      }
    g.close();
    g.addCircle(mx, my, 2.1f * s);
    g.setFillType(SkPathFillType::kEvenOdd);
    c->drawPath(g.detach(), solid(ink));
  }

 private:
  Kind fKind;
  TabTool fT;
};

float pt(YGValue v) { return v.unit == YGUnitPoint ? v.value : 0; }
float padOf(YGNodeRef n, std::initializer_list<YGEdge> edges) {  // the first of these that is set
  for (YGEdge e : edges) {
    const YGValue v = YGNodeStyleGetPadding(n, e);
    if (v.unit == YGUnitPoint) return v.value;
  }
  return 0;
}
void marginLR(View* v, float l, float r) {
  YGNodeStyleSetMargin(v->node(), YGEdgeLeft, l);
  YGNodeStyleSetMargin(v->node(), YGEdgeRight, r);
}
float outerW(const View* v) {  // a fixed piece with its margins
  return pt(YGNodeStyleGetWidth(v->node())) + pt(YGNodeStyleGetMargin(v->node(), YGEdgeLeft)) + pt(YGNodeStyleGetMargin(v->node(), YGEdgeRight));
}

class Quiet : public View {  // takes no press: the tab under it does
 public:
  bool hitSelf(SkPoint) const override { return false; }
};

// the name's place in the tab: the tab is as wide as its parts
class NameRoom : public View {
 public:
  explicit NameRoom(WinTab* t) : fTab(t) { setMeasured(); shrink(0); }
  bool hitSelf(SkPoint) const override { return false; }
  SkSize measure(float, bool, float, bool) override { return {fTab->nameWidth(), WinTab::m().box}; }

 private:
  WinTab* fTab;
};

// stands at the right end of the first row, as wide as the part of the tab that hangs into it
class TabRoom : public View {
 public:
  TabRoom(WinTab* t, View* win) : fTab(t), fTop(win) { setMeasured(); shrink(0); YGNodeStyleSetMarginAuto(node(), YGEdgeLeft); }
  bool hitSelf(SkPoint) const override { return false; }
  SkSize measure(float, bool, float, bool) override {
    if (WinTab::look == WinTab::Strip || WinTab::outside()) return {0, 0};  // the strip lies above the row, the pill above the window
    float right = 0, top = 0;
    for (View* v = parent(); v; v = v->parent()) {
      right += padOf(v->node(), {YGEdgeRight, YGEdgeHorizontal, YGEdgeAll});
      top += padOf(v->node(), {YGEdgeTop, YGEdgeVertical, YGEdgeAll});
      if (v == fTop) break;
    }
    return {std::max(0.f, fTab->fullWidth() + WinTab::m().inset - right), std::max(0.f, WinTab::height() - top)};
  }

 private:
  WinTab* fTab;
  View* fTop;
};
}  // namespace

// ---- a window's own buttons: small signs on a 16 point square
void tabIconMeters(SkCanvas* c, SkRect r, SkColor ink) {
  const float k = r.width() / 16;
  const float h[3] = {6, 10.5f, 8};
  for (int i = 0; i < 3; ++i) {
    const SkRect b = SkRect::MakeLTRB(r.left() + (3.2f + i * 3.6f) * k, r.top() + (13.2f - h[i]) * k, r.left() + (5.6f + i * 3.6f) * k, r.top() + 13.2f * k);
    c->drawRRect(SkRRect::MakeRectXY(b, .7f * k, .7f * k), solid(ink));
  }
}
void tabIconCables(SkCanvas* c, SkRect r, SkColor ink) {
  const float k = r.width() / 16;
  auto P = [&](float x, float y) { return SkPoint{r.left() + x * k, r.top() + y * k}; };
  SkPathBuilder p;
  p.moveTo(P(3.4f, 11.6f)).cubicTo(P(8.4f, 11.6f), P(7.6f, 4.4f), P(12.6f, 4.4f));
  c->drawPath(p.detach(), line(ink, 1.4f * k));
  c->drawCircle(P(3.4f, 11.6f), 1.7f * k, solid(ink));
  c->drawCircle(P(12.6f, 4.4f), 1.7f * k, solid(ink));
}
void tabIconSpeaker(SkCanvas* c, SkRect r, SkColor ink) {
  const float k = r.width() / 16;
  auto P = [&](float x, float y) { return SkPoint{r.left() + x * k, r.top() + y * k}; };
  SkPathBuilder p;
  p.moveTo(P(2.6f, 6.2f)).lineTo(P(5, 6.2f)).lineTo(P(8.2f, 3.4f)).lineTo(P(8.2f, 12.6f)).lineTo(P(5, 9.8f)).lineTo(P(2.6f, 9.8f)).close();
  c->drawPath(p.detach(), solid(ink));
  SkPaint w = line(ink, 1.25f * k);
  const SkPoint m = P(8.4f, 8);
  for (float q : {2.5f, 4.9f}) c->drawArc(SkRect::MakeLTRB(m.x() - q * k, m.y() - q * k, m.x() + q * k, m.y() + q * k), -48, 96, false, w);
}

WinTab::WinTab(std::string name, std::function<void()> close, std::function<std::vector<MenuItem>()> own)
    : fName(std::move(name)), fClose(std::move(close)), fOwn(std::move(own)) {
  const Metrics& M = m();
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  const bool out = outside();
  YGNodeStyleSetPosition(node(), YGEdgeTop, look == Capsule ? M.inset : out ? -lift() : 0);
  if (look == PillCentre) YGNodeStyleSetPositionPercent(node(), YGEdgeLeft, 50);
  else YGNodeStyleSetPosition(node(), YGEdgeRight, look == Capsule ? M.inset : look == PillTab ? corner() + 6 : 0);
  if (look == Strip) YGNodeStyleSetPosition(node(), YGEdgeLeft, 0);
  if (look == PillTwin) YGNodeStyleSetPosition(node(), YGEdgeLeft, 0);
  row().alignItems(1).gap(0).height(out ? lift() : M.h);
  if (out) {  // it slides down behind the window: what is below the window's edge is cut off
    YGNodeStyleSetPadding(node(), YGEdgeBottom, lift() - M.h);
    clips = true;
  }
  YGNodeStyleSetPadding(node(), YGEdgeLeft, M.pad);
  YGNodeStyleSetPadding(node(), YGEdgeRight, M.pad);
  outset = 0;
  coversMeters = true;
  tip = "Drag to move the window · right-click for its menu";
  fNameRoom = add<NameRoom>(this);
  TabTool g, s;
  g.run = [this] { const SkRect r = gear->winRect(); settings({r.left(), r.bottom() + 6}); };
  g.tip = "Settings of this window";
  s.run = [this] { this->close(); };
  s.tip = "Close";
  auto tools = [&] {
    fTools = add<Quiet>();
    fTools->row().alignItems(1).gap(M.gap);
    fTools->setHidden(true);
  };
  if (wells()) {  // the name and the gear share a well, the window's own buttons have one, the X has one
    gear = add<Piece>(Piece::Gear, std::move(g));
    marginLR(gear, 0, 4 * ws() + M.gap);
    tools();
    fTools->padding(0, 3 * ws());
    marginLR(fTools, 0, M.gap);
  } else {
    if (look == Strip || look == PillTwin) { fGap = add<Quiet>(); fGap->grow(); }
    tools();
    marginLR(fTools, 0, M.gap);
    gear = add<Piece>(Piece::Gear, std::move(g));
    marginLR(gear, 0, M.gap);
  }
  shut = add<Piece>(Piece::Shut, std::move(s));
  place();
}

void WinTab::place() {  // the centred pill: half its width to the left of the middle
  if (look == PillCentre) YGNodeStyleSetMargin(node(), YGEdgeLeft, -std::round(fullWidth() / 2));
}

void WinTab::stand() {
  stands = true;
  if (outside()) YGNodeStyleSetPosition(node(), YGEdgeTop, 0);
}

void WinTab::setShow(float s) {
  s = std::clamp(s, 0.f, 1.f);
  if (s == fShow) return;
  fShow = s;
  scrollOff = {0, std::round((1 - s) * lift() * 2) / 2};
  invalidate();
}

bool WinTab::hitSelf(SkPoint p) const {
  if (!outside()) return true;
  if (fShow < .5f || p.y() > m().h) return false;
  return !(fGap && p.x() > fGap->frame().left() && p.x() < fGap->frame().right());  // between the two pills
}

Button* WinTab::addTool(TabTool t) {
  Button* b = fTools->add<Piece>(Piece::Tool, std::move(t));
  fTools->setHidden(false);
  place();
  relayout();
  if (View::alive(rowRoom)) rowRoom->relayout();
  return b;
}

std::string WinTab::shown(float* w) const {
  std::string s;
  for (char ch : fName) s += ch >= 'a' && ch <= 'z' ? char(ch - 32) : ch;  // other letters stay as they are
  if (!window()) { if (w) *w = .75f * m().font * (float)s.size(); return s; }
  const SkFont f = window()->text().inter(600, m().font);
  float n = spaced(nullptr, f, s, 0, 0, {});
  if (n > kMaxName) {
    while (!s.empty() && n > kMaxName) { utf8::pop(s); n = spaced(nullptr, f, s + "…", 0, 0, {}); }
    s += "…";
  }
  if (w) *w = n;
  return s;
}

namespace {
// where the name begins in its room, and the room after it
float nameLeft() { return wells() ? 8 * ws() : WinTab::outside() ? 3 : WinTab::look == WinTab::Capsule ? 4 : 11; }
float nameRight() { return wells() ? 6 * ws() : WinTab::look == WinTab::Slim ? 9 : WinTab::look == WinTab::PillTwin ? 9 : 7; }
}  // namespace

float WinTab::nameWidth() const {
  float w = 0;
  shown(&w);
  return std::ceil(nameLeft() + w + nameRight() + (look == PillCentre || look == PillTwin ? 12 : 0));
}

float WinTab::fullWidth() const {
  float w = 2 * m().pad + nameWidth() + outerW(gear) + outerW(shut);
  if (!fTools->hidden()) {
    w += pt(YGNodeStyleGetMargin(fTools->node(), YGEdgeLeft)) + pt(YGNodeStyleGetMargin(fTools->node(), YGEdgeRight)) + 2 * padOf(fTools->node(), {YGEdgeHorizontal});
    for (auto& k : fTools->children()) w += outerW(k.get());
    w += m().gap * (float)std::max<size_t>(1, fTools->children().size()) - m().gap;
  }
  return std::ceil(w);
}

void WinTab::setName(const std::string& n) {
  if (n == fName) return;
  fName = n;
  fNameRoom->relayout();
  place();
  if (View::alive(rowRoom)) rowRoom->relayout();  // the room in the first row follows
}

void WinTab::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const Metrics& M = m();
  SkRect b = bounds();
  if (outside()) {
    if (fShow <= 0) return;
    c->save();
    c->clipRect(b);
    c->translate(0, scrollOff.y());
    b.fBottom = b.fTop + M.h;
    const SkColor face = th.light ? mix(th.panel2, SK_ColorBLACK, .94f) : mix(th.panel2, SK_ColorWHITE, .9f);
    const SkColor rim = withAlpha(th.light ? SK_ColorBLACK : SK_ColorWHITE, .14f);
    auto pill = [&](SkRect r) {
      const float q = r.height() / 2;
      if (look == PillTab) {  // grows out of the window's edge: round above, square where it meets the window
        SkRRect rr;
        const SkVector rad[4] = {{q, q}, {q, q}, {0, 0}, {0, 0}};
        rr.setRectRadii(r, rad);
        c->drawRRect(rr, solid(face));
        c->save();
        c->clipRect(SkRect::MakeLTRB(r.left(), r.top(), r.right(), r.bottom() - .5f));
        rr.setRectRadii(SkRect::MakeLTRB(r.left() + .5f, r.top() + .5f, r.right() - .5f, r.bottom() + 6), rad);
        c->drawRRect(rr, line(rim, 1));
        c->restore();
        return;
      }
      c->drawRRect(SkRRect::MakeRectXY(r, q, q), solid(face));
      c->drawRRect(SkRRect::MakeRectXY(r.makeInset(.5f, .5f), q, q), line(rim, 1));
    };
    if (fGap) {
      pill(SkRect::MakeLTRB(b.left(), b.top(), fGap->frame().left(), b.bottom()));
      pill(SkRect::MakeLTRB(fGap->frame().right(), b.top(), b.right(), b.bottom()));
    } else pill(b);
    if (look == PillCentre || look == PillTwin)  // the grip: where to take it
      for (int i = 0; i < 2; ++i)
        for (int j = 0; j < 3; ++j) c->drawCircle(b.left() + 8.5f + j * 3.2f, b.centerY() - 1.6f + i * 3.2f, .8f, solid(th.mut));
    const SkRect N = fNameRoom->frame();
    const SkFont f = x.text.inter(600, M.font);
    spaced(c, f, shown(nullptr), N.left() + nameLeft() + (look == PillCentre || look == PillTwin ? 12 : 0), b.centerY() + M.font * .363f, solid(hovered() ? th.ink : th.lab));
    c->restore();
    return;
  }
  const float corner = parent() ? std::max(0.f, parent()->cornerRadius() - 1) : 8;
  const SkColor plateCol = th.light ? th.panel2 : mix(th.panel2, SK_ColorBLACK, look == Wells ? .72f : .6f);
  // ---- the plate
  if (look == Capsule) {  // a pill that floats in the corner
    const SkRRect pill = SkRRect::MakeRectXY(b, b.height() / 2, b.height() / 2);
    c->drawRRect(pill, solid(th.light ? mix(th.panel2, SK_ColorBLACK, .94f) : mix(th.panel2, SK_ColorWHITE, .9f)));
    c->drawRRect(SkRRect::MakeRectXY(b.makeInset(.5f, .5f), b.height() / 2, b.height() / 2), line(withAlpha(th.light ? SK_ColorBLACK : SK_ColorWHITE, .13f), 1));
  } else if (stands) {  // on top of the window: its upper corners are the window's
    SkRRect rr;
    const SkVector rad[4] = {{corner + 1, corner + 1}, {corner + 1, corner + 1}, {0, 0}, {0, 0}};
    rr.setRectRadii(b, rad);
    c->drawRRect(rr, solid(plateCol));
  } else if (look == Strip) {  // a band over the whole width, inside the window's edge line
    SkRRect rr;
    const SkVector rad[4] = {{corner, corner}, {corner, corner}, {0, 0}, {0, 0}};
    rr.setRectRadii(SkRect::MakeLTRB(b.left() + 1, b.top() + 1, b.right() - 1, b.bottom()), rad);
    c->drawRRect(rr, solid(plateCol));
    c->drawRect(SkRect::MakeLTRB(b.left() + 1, b.bottom() - 1, b.right() - 1, b.bottom()), solid(th.line));
  } else {  // a notch in the corner: inside the window's edge line, which runs on along its left and lower side
    const SkRect r = SkRect::MakeLTRB(b.left(), b.top() + 1, b.right() - 1, b.bottom());
    const float bl = look == Wells ? 9 : 7;
    SkRRect plate;
    const SkVector rad[4] = {{0, 0}, {corner, corner}, {2, 2}, {bl, bl}};  // TL TR BR BL
    plate.setRectRadii(r, rad);
    c->drawRRect(plate, solid(plateCol));
    if (look == Wells) {
      c->save();
      c->clipRRect(plate, true);
      c->drawRect(SkRect::MakeLTRB(r.left(), r.centerY(), r.right(), r.bottom()), solid(withAlpha(SK_ColorBLACK, th.light ? .03f : .12f)));
      c->restore();
    }
    c->save();
    c->clipRect(r);
    c->drawRRect([&] { SkRRect e; e.setRectRadii(SkRect::MakeLTRB(r.left() + .5f, r.top() - 8, r.right() + 8, r.bottom() - .5f), rad); return e; }(), line(th.line, 1));
    c->restore();
  }

  // ---- what is on it
  const SkRect N = fNameRoom->frame(), G = gear->frame(), X = shut->frame(), T = fTools->hidden() ? SkRect::MakeEmpty() : fTools->frame();
  if (wells()) {
    const float y = b.centerY() - M.box / 2, r = radius();
    const SkRect nw = SkRect::MakeLTRB(N.left(), y, G.right() + 4 * ws(), y + M.box), xw = SkRect::MakeLTRB(X.left(), y, X.right(), y + M.box);
    const SkRect tw = T.isEmpty() ? T : SkRect::MakeLTRB(T.left(), y, T.right(), y + M.box);
    const SkColor in = mix(plateCol, deep(th), th.light ? .8f : .42f);
    drawWell(c, th, SkRRect::MakeRectXY(nw, r, r), in);
    drawWell(c, th, SkRRect::MakeRectXY(xw, r, r), in);
    if (!tw.isEmpty()) drawWell(c, th, SkRRect::MakeRectXY(tw, r, r), in);
    if (gear->hovered()) litWall(c, nw, SkRect::MakeLTRB(G.left() - 6, nw.top(), nw.right(), nw.bottom()), kBlue, .75f);
    else if (hovered()) litWall(c, nw, nw, th.ink, .28f);
    if (shut->hovered()) litWall(c, xw, xw, kRed, .8f);
    for (auto& k : fTools->children()) {  // a tool lights its own part of the well
      const Button* t = static_cast<const Button*>(k.get());
      if (!t->hovered() && !t->on()) continue;
      const SkRect f = k->frame().makeOffset(T.left(), T.top());
      litWall(c, tw, SkRect::MakeLTRB(f.left() - 3, tw.top(), f.right() + 3, tw.bottom()), t->on() ? th.accent : th.ink, t->on() ? .85f : .4f);
    }
  } else if (look == Slim || look == Strip) {
    for (int i = 0; i < 3; ++i)  // the grip: the part to drag
      for (int j = 0; j < 2; ++j) c->drawCircle(N.left() + 2.5f + j * 3.2f, b.centerY() - 3.2f + i * 3.2f, .85f, solid(th.mut));
    if (look == Slim) c->drawRect(SkRect::MakeXYWH(std::round(N.right() - 4), b.centerY() - 5, 1, 10), solid(withAlpha(th.light ? SK_ColorBLACK : SK_ColorWHITE, .13f)));
  }
  const SkFont f = x.text.inter(600, M.font);
  spaced(c, f, shown(nullptr), N.left() + nameLeft(), b.centerY() + M.font * .363f, solid(hovered() ? th.ink : th.lab));
}

void WinTab::settings(SkPoint at) {
  if (onGear) onGear(at);
  else openMenuAt(at);
}

bool WinTab::pointer(const PointerEvent& e, SkPoint) {
  if (e.button != 1 || (e.kind != PointerEvent::Down && e.kind != PointerEvent::Up)) return false;
  if (e.kind == PointerEvent::Up) settings({e.x, e.y});
  return true;
}

View* WinTab::layer() const {
  View* v = parent();
  while (v && v->parent()) v = v->parent();
  return v && window() && window()->hasLayer(v) ? v : nullptr;
}

std::vector<MenuItem> WinTab::menu() {
  std::vector<MenuItem> m;
  if (fOwn) m = fOwn();
  if (!m.empty()) m.push_back({"-"});
  Window* w = window();
  View* top = layer();
  if (w && top) {
    MenuItem back{"Back to its first place", [w, top] { w->homeLayer(top); }};
    back.disabled = !w->layerMoved(top);
    m.push_back(std::move(back));
    std::vector<View*> rest;
    for (View* l : w->layers()) if (l != top && winTabOf(l)) rest.push_back(l);
    MenuItem others{"Close the other windows", [w, rest] {
      for (View* l : rest) if (w->hasLayer(l)) if (WinTab* t = winTabOf(l)) t->close();  // each by its own way out
    }};
    others.disabled = rest.empty();
    m.push_back(std::move(others));
  }
  m.push_back({"Close", [this] { if (View::alive(this)) this->close(); }});
  return m;
}

void WinTab::openMenuAt(SkPoint at) { if (window()) openMenu(*window(), menu(), at); }

WinTab* addWinTab(View* win, View* row, const std::string& name, std::function<void()> close, std::function<std::vector<MenuItem>()> own) {
  if (!close) close = [win] { if (win->window()) win->window()->closeLayer(win); };
  WinTab* t = win->add<WinTab>(name, std::move(close), std::move(own));
  if (win->winId.empty() && win->describe().empty()) win->winId = name;  // its remembered place keeps the name it had
  if (row) t->rowRoom = row->add<TabRoom>(t, win);
  if (WinTab::look >= WinTab::Capsule) win->setCornerRadius(WinTab::corner());
  if (WinTab::outside()) win->outset = std::max(win->outset, WinTab::lift() + 4);
  if (WinTab::look == WinTab::Strip && row)  // the strip takes its own height above what the window holds
    YGNodeStyleSetPadding(win->node(), YGEdgeTop, padOf(win->node(), {YGEdgeTop, YGEdgeVertical, YGEdgeAll}) + WinTab::height() - 4);
  return t;
}

View* addTitleRow(View* win, const std::string& name, std::function<void()> close, std::function<std::vector<MenuItem>()> own) {
  View* r = win->add<View>();
  r->row().alignItems(1).gap(8);
  addWinTab(win, r, name, std::move(close), std::move(own));
  if (WinTab::look == WinTab::Strip || WinTab::outside()) r->setHidden(true);
  return r;
}

WinTab* winTabOf(View* win) {
  if (!win || win->hidden()) return nullptr;
  if (WinTab* t = win->asWinTab()) return t;
  for (auto& k : win->children()) if (WinTab* t = winTabOf(k.get())) return t;
  return nullptr;
}

}  // namespace fn::ui
