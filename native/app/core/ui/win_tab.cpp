// Fortuan Native (task WCN): the window pill (see win_tab.h).
#include "core/ui/win_tab.h"
#include "core/ui/glass_windows.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "core/safe_text.h"
#include "core/ui/label_text.h"
#include "core/ui/materials.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "yoga/Yoga.h"

namespace fn::ui {

bool WinTab::alwaysOut = false;
float WinTab::firstHold = 1.6f;

namespace {
constexpr SkColor kRed = 0xffff6a6a;
constexpr float kBox = 14, kGlyph = 18, kPad = 7, kFont = 10, kName = 11, kNameL = 3, kNameR = 6, kArrow = 9;

SkPaint solid(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
SkPaint line(SkColor c, float w) { SkPaint p = solid(c); p.setStroke(true); p.setStrokeWidth(w); p.setStrokeCap(SkPaint::kRound_Cap); return p; }

// A pill's shape (a box with half-round ends) from straight pieces. Skia draws a round rect's curve a little differently
// when a redraw cuts through it, and such cuts happen here: a lit button on the pill (the Mixer's A and B) redraws a
// little around itself, through its neighbours and the pill's end. A polygon is drawn the same however it is cut.
SkPath pillOutline(const SkRect& q) {
  const float rad = std::min(q.width(), q.height()) / 2;
  constexpr int n = 12;
  const SkPoint mid[4] = {{q.right() - rad, q.top() + rad}, {q.right() - rad, q.bottom() - rad}, {q.left() + rad, q.bottom() - rad}, {q.left() + rad, q.top() + rad}};
  SkPathBuilder o;
  for (int k = 0; k < 4; ++k)
    for (int i = 0; i <= n; ++i) {
      const float a = (float)((k - 1) * 1.5707963267948966 + i * 1.5707963267948966 / n);
      const SkPoint at{mid[k].x() + rad * std::cos(a), mid[k].y() + rad * std::sin(a)};
      if (k == 0 && i == 0) o.moveTo(at);
      else o.lineTo(at);
    }
  o.close();
  return o.detach();
}

class Piece : public Button {  // the gear, the X or a window's own button: only its sign, the pill is drawn by the tab
 public:
  enum Kind { Gear, Shut, Tool };
  Piece(Kind k, TabTool t) : Button("", std::move(t.run)), fKind(k), fT(std::move(t)) {
    fLabel->setHidden(true);
    glows = false;
    outset = 0;
    padding(0);
    tip = fT.tip;
    YGNodeStyleSetMinHeight(node(), 0);
    float w = kGlyph;
    if (fKind == Tool && !fT.icon && !fT.square) w = fT.wide > 0 ? fT.wide : 10 + .62f * kFont * (float)fT.name.size() + (fT.arrow ? kArrow : 0);
    width(w).height(kBox);
  }
  void setBrief(bool on) { if (on != fBrief) { fBrief = on; width(on ? fT.brief : fT.wide); invalidate(); } }
  std::string describe() const override { return fKind == Gear ? "Window menu" : fKind == Shut ? "Close" : fT.name; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect b = bounds();
    const Theme& th = x.th;
    const SkColor bright = th.light ? th.ink : SK_ColorWHITE;
    if (fT.lit) fOn = fT.lit();
    SkColor ink = hovered() ? bright : th.lab;
    if (fOn) ink = th.flat ? th.onAccent : mix(th.accent, bright, .45f);
    const SkRect h = b.makeInset(1, .5f);  // a quiet patch under the pointer, a tinted one while on
    if (fT.lamp) {  // a button of the light engine: the same face lit or not, so it never changes its size
      // A lamp that goes on or off has what is around it drawn again (the light engine, Lit::kHalo). That area's side
      // would run through the pill's round end, where what lies under the pill shows, and a round shape drawn in two
      // parts is not the same to the last bit as one drawn whole. So the whole piece of the pill is drawn with it.
      if (fLampWas != (int)fOn && window() && parent()) {
        const SkRect seg = parent()->winRect(), me = winRect();
        if (fLampWas >= 0 || fOn) window()->invalidateWin(SkRect::MakeLTRB(seg.left() - 1, me.top() - Lit::kHalo, seg.right() + 1, me.bottom() + Lit::kHalo));
        fLampWas = (int)fOn;
      }
      Lit lit(this, c, x);
      if (fOn) lit.lamp(h, fT.lamp);
      lit.ready();
      lit.button(h, {.on = fOn, .onColor = fT.lamp, .radius = h.height() / 2});
      const float l = (.299f * SkColorGetR(fT.lamp) + .587f * SkColorGetG(fT.lamp) + .114f * SkColorGetB(fT.lamp)) / 255;
      if (fOn) ink = l > .6f ? 0xff0b0c0f : SK_ColorWHITE;
    } else if (fOn) c->drawPath(pillOutline(h), solid(th.flat ? th.accentFill : withAlpha(th.accent, .26f)));
    if (hovered()) c->drawPath(pillOutline(h), solid(withAlpha(fKind == Shut ? kRed : bright, fKind == Shut ? .28f : .1f)));
    const float mx = b.centerX(), my = b.centerY(), s = .75f;
    if (fKind == Tool && fT.square) {  // only an arrow: down = it opens something under the pill, up = it is open
      const bool open = fT.square();
      const float d = open ? -1.f : 1.f;
      const SkRect q = SkRect::MakeXYWH(mx - 6.5f, my - 6.5f, 13, 13);  // its square
      const float k = ctlCorner(3);
      c->drawRRect(SkRRect::MakeRectXY(q, k, k), solid(withAlpha(bright, open ? .2f : .1f)));
      SkPathBuilder a;
      a.moveTo(mx - 3.2f, my - 1.6f * d).lineTo(mx, my + 1.6f * d).lineTo(mx + 3.2f, my - 1.6f * d);
      c->drawPath(a.detach(), line(open ? bright : ink, 1.4f));
      return;
    }
    if (fKind == Tool) {
      if (fT.icon) { const float q = std::min(16.f, b.height()); fT.icon(c, SkRect::MakeXYWH(mx - q / 2, my - q / 2, q, q), ink); return; }
      const SkFont f = x.text.inter(600, kFont);
      std::string s = fBrief && fT.briefLive ? fT.briefLive() : fT.live ? fT.live() : fT.name;
      const float room = b.width() - 6 - (fT.arrow ? kArrow : 0);
      if (utf8::width(f, s) > room) {
        while (!s.empty() && utf8::width(f, s + "…") > room) utf8::pop(s);
        s += "…";
      }
      const float w = utf8::width(f, s), x0 = mx - (w + (fT.arrow ? kArrow : 0)) / 2;
      utf8::draw(c, s, x0, my + kFont * .36f, f, solid(ink));
      if (fT.arrow) {  // drawn: the fonts of the three systems draw ▾ in different widths
        const float ax = x0 + w + kArrow / 2 + 1;
        SkPathBuilder a;
        a.moveTo(ax - 2.6f, my - 1.2f).lineTo(ax, my + 1.5f).lineTo(ax + 2.6f, my - 1.2f);
        c->drawPath(a.detach(), line(ink, 1.3f));
      }
      return;
    }
    if (fKind == Shut) {
      const float r = 4.2f * s;
      const SkPaint p = line(ink, 1.4f);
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
  bool fBrief = false;  // the pill is short of room (WinTab::fit)
  int fLampWas = -1;  // a lamp piece: lit at the last paint (-1 = not painted yet)
};

float pt(YGValue v) { return v.unit == YGUnitPoint ? v.value : 0; }
float padOf(YGNodeRef n, std::initializer_list<YGEdge> edges) {  // the first of these that is set
  for (YGEdge e : edges) {
    const YGValue v = YGNodeStyleGetPadding(n, e);
    if (v.unit == YGUnitPoint) return v.value;
  }
  return 0;
}

class Quiet : public View {  // takes no press: the tab under it does
 public:
  bool hitSelf(SkPoint) const override { return false; }
};

// the name's place in its pill: as wide as the name
class NameRoom : public View {
 public:
  explicit NameRoom(WinTab* t) : fTab(t) { setMeasured(); shrink(0); }
  bool hitSelf(SkPoint) const override { return false; }
  SkSize measure(float, bool, float, bool) override { return {fTab->nameWidth(), kBox}; }

 private:
  WinTab* fTab;
};

// stands at the right end of the window's first row, as wide as the part of an inside pill that hangs into the row
class TabRoom : public View {
 public:
  TabRoom(WinTab* t, View* win) : fTab(t), fTop(win) { setMeasured(); shrink(0); YGNodeStyleSetMarginAuto(node(), YGEdgeLeft); }
  bool hitSelf(SkPoint) const override { return false; }
  SkSize measure(float, bool, float, bool) override {
    float right = 0, top = 0;
    for (View* v = parent(); v; v = v->parent()) {
      right += padOf(v->node(), {YGEdgeRight, YGEdgeHorizontal, YGEdgeAll});
      top += padOf(v->node(), {YGEdgeTop, YGEdgeVertical, YGEdgeAll});
      if (v == fTop) break;
    }
    return {std::max(0.f, fTab->fullWidth() + WinTab::kInset - right), std::max(0.f, WinTab::kH + WinTab::kInset - top)};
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

void tabIconPower(SkCanvas* c, SkRect r, SkColor ink) {
  const float k = r.width() / 16;
  const SkPaint w = line(ink, 1.3f * k);
  c->drawLine(r.centerX(), r.top() + 3.4f * k, r.centerX(), r.top() + 8 * k, w);
  c->drawArc(SkRect::MakeXYWH(r.centerX() - 4.3f * k, r.top() + 4.1f * k, 8.6f * k, 8.6f * k), -52, 284, false, w);
}

static void tabIconMore(SkCanvas* c, SkRect r, SkColor ink) {
  for (int i = -1; i <= 1; ++i) c->drawCircle(r.centerX() + i * 4.f * r.width() / 16, r.centerY(), 1.25f * r.width() / 16, solid(ink));
}

static void chevron(SkCanvas* c, SkRect r, SkColor ink, float d) {
  const float k = r.width() / 16;
  SkPathBuilder p;
  p.moveTo(r.centerX() - 1.6f * k * d, r.centerY() - 3.4f * k).lineTo(r.centerX() + 1.8f * k * d, r.centerY()).lineTo(r.centerX() - 1.6f * k * d, r.centerY() + 3.4f * k);
  SkPaint w = line(ink, 1.4f * k);
  w.setStrokeJoin(SkPaint::kRound_Join);
  c->drawPath(p.detach(), w);
}
void tabIconPrev(SkCanvas* c, SkRect r, SkColor ink) { chevron(c, r, ink, -1); }
void tabIconNext(SkCanvas* c, SkRect r, SkColor ink) { chevron(c, r, ink, 1); }

WinTab::WinTab(std::string name, std::function<void()> close, std::function<std::vector<MenuItem>()> own, bool inside)
    : fName(std::move(name)), fClose(std::move(close)), fOwn(std::move(own)), fInside(inside) {
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(node(), YGEdgeRight, kInset);
  row().alignItems(1).gap(kSplit);
  if (inside) {
    YGNodeStyleSetPosition(node(), YGEdgeTop, kInset);
    height(kH);
  } else {  // above the window's edge: it slides down behind the window, what is below the edge is cut off
    YGNodeStyleSetPosition(node(), YGEdgeTop, -lift());
    YGNodeStyleSetPosition(node(), YGEdgeLeft, kInset);
    height(lift());
    YGNodeStyleSetPadding(node(), YGEdgeBottom, kGap);
    clips = true;
  }
  outset = 0;
  coversMeters = true;
  cursor = Cursor::Move;
  tip = "Drag to move the window · right-click for its menu";
  auto seg = [this] {
    View* s = add<Quiet>();
    s->row().alignItems(1).gap(0).height(kH);
    YGNodeStyleSetPadding(s->node(), YGEdgeLeft, kPad);
    YGNodeStyleSetPadding(s->node(), YGEdgeRight, kPad);
    return s;
  };
  TabTool g, s;
  g.run = [this] { const SkRect r = gear->winRect(); settings({r.left(), r.bottom() + 6}); };
  g.tip = "Settings of this window";
  s.run = [this] { this->close(); };
  s.tip = "Close";
  // inside: [its own buttons] [NAME gear X]. Outside, two pills at the two ends: [NAME] ......... [its own buttons] [gear X]
  if (inside) { fTools = seg(); fNameSeg = seg(); fBtnSeg = fNameSeg; }
  else {
    fNameSeg = seg();
    fSide = seg();
    fSide->setHidden(true);
    View* gap = add<Quiet>();
    gap->grow();
    YGNodeStyleSetMargin(gap->node(), YGEdgeLeft, -kSplit);  // full pills: the two ends stand kSplit apart, like the pills beside each other
    fTools = seg();
    fBtnSeg = seg();
  }
  fTools->setHidden(true);
  fNameRoom = fNameSeg->add<NameRoom>(this);
  gear = fBtnSeg->add<Piece>(Piece::Gear, std::move(g));
  shut = fBtnSeg->add<Piece>(Piece::Shut, std::move(s));
}

void WinTab::plain() {
  fPlain = true;
  gear->setHidden(true);
  cursor = Cursor::Arrow;
  tip.clear();
}

void WinTab::onlyX() {
  fOnlyX = true;
  gear->setHidden(true);
  fNameRoom->setHidden(true);
  tip = "Right-click for the window's menu";
  if (View::alive(rowRoom)) rowRoom->relayout();
}

void WinTab::stand() {
  stands = true;
  YGNodeStyleSetPosition(node(), YGEdgeTop, 0);
}

Button* WinTab::addSideTool(TabTool t) {
  if (!fSide) return addTool(std::move(t));  // inside a window there is one row of pills
  Button* b = fSide->add<Piece>(Piece::Tool, t);
  hold(b, fSide, std::move(t));
  fSide->setHidden(false);
  relayout();
  return b;
}

Button* WinTab::addEndTool(TabTool t) {
  Button* b = fBtnSeg->add<Piece>(Piece::Tool, t);
  hold(b, fBtnSeg, std::move(t));
  std::vector<View*> order;  // the X stays the last one
  for (const auto& k : fBtnSeg->children()) if (k.get() != shut) order.push_back(k.get());
  order.push_back(shut);
  fBtnSeg->orderChildren(order);
  relayout();
  if (View::alive(rowRoom)) rowRoom->relayout();
  return b;
}

Button* WinTab::addTool(TabTool t) {
  Button* b = fTools->add<Piece>(Piece::Tool, t);
  hold(b, fTools, std::move(t));
  fTools->setHidden(false);
  relayout();
  if (View::alive(rowRoom)) rowRoom->relayout();
  return b;
}

std::string WinTab::shown(float* w) const {
  std::string s = labelCase(fName);
  if (!window()) { if (w) *w = .62f * kName * (float)s.size(); return s; }
  const SkFont f = window()->text().inter(600, kName);
  float n = utf8::width(f, s);
  if (n > fNameMost) {
    while (!s.empty() && n > fNameMost) { utf8::pop(s); n = utf8::width(f, s + "…"); }
    s += "…";
  }
  if (w) *w = n;
  return s;
}

float WinTab::nameWidth() const {
  float w = 0;
  shown(&w);
  return std::ceil(kNameL + w + kNameR);
}

// ---- a window too narrow for all of its buttons
void WinTab::hold(Button* b, View* seg, TabTool t) {
  if (t.comes || t.there) b->setHidden(true);  // fit() shows it
  if (t.goes && !t.folds && !more) {
    TabTool m{"More", tabIconMore, [this] {
                if (!window() || !more) return;
                const SkRect r = more->winRect();
                openMenu(*window(), moreItems(), {r.left(), r.bottom() + 6}, layer());
              }, "What this window has no room for"};
    m.lit = [this] {  // something in there is switched on
      for (const Held& h : fHeld) if (h.t.goes && !h.t.folds && h.t.lit && !out(h, fStep) && (!h.t.there || h.t.there()) && h.t.lit()) return true;
      return false;
    };
    more = fTools->add<Piece>(Piece::Tool, std::move(m));
    more->setHidden(true);
  }
  fHeld.push_back({b, seg, std::move(t)});
  if (more) {  // it stands at the end of the window's own buttons
    std::vector<View*> order;
    for (const auto& k : fTools->children()) if (k.get() != more) order.push_back(k.get());
    order.push_back(more);
    fTools->orderChildren(order);
  }
}

bool WinTab::out(const Held& h, int step) const {
  return (!h.t.there || h.t.there()) && step >= h.t.comes && !(h.t.goes && step >= h.t.goes);
}

int WinTab::lastStep() const {
  int n = nameGoes;
  for (const Held& h : fHeld) n = std::max({n, h.t.goes, h.t.briefAt, h.t.comes});
  return n;
}

float WinTab::needAt(int step, float name) const {
  const bool named = !fOnlyX && !(nameGoes && step >= nameGoes);
  float tools = 0, side = 0, w = 2 * kPad + (fPlain || fOnlyX ? 1 : 2) * kGlyph + (named ? name : 0);
  bool gone = false;
  for (const Held& h : fHeld) {
    if (!out(h, step)) { gone = gone || (h.t.goes && !h.t.folds && (!h.t.there || h.t.there())); continue; }
    const float v = h.t.briefAt ? (step >= h.t.briefAt ? h.t.brief : h.t.wide) : pt(YGNodeStyleGetWidth(h.b->node()));
    (h.seg == fTools ? tools : h.seg == fSide ? side : w) += v;
  }
  if (gone) tools += kGlyph;
  if (!fInside && named) w += 2 * kPad + kSplit;       // the name's own pill
  if (tools > 0) w += tools + 2 * kPad + kSplit;
  if (side > 0) w += side + 2 * kPad + kSplit;
  return std::ceil(w);
}

float WinTab::fullWidth() const {
  const float most = std::exchange(const_cast<WinTab*>(this)->fNameMost, kMaxName);  // not the name as it is shortened now
  const float w = needAt(0, nameWidth());
  const_cast<WinTab*>(this)->fNameMost = most;
  return w;
}

float WinTab::leastWidth() const { return needAt(lastStep(), std::min(nameWidth(), kNameL + 24 + kNameR)); }

void WinTab::fit(float room) {
  if (fInside || room <= 0) return;
  fRoom = room;
  fNameMost = kMaxName;
  const float name = nameWidth();
  const int last = lastStep();
  int n = 0;
  while (n < last && needAt(n, name) > room) ++n;
  if (const float over = needAt(n, name) - room; over > 0) fNameMost = std::max(24.f, name - kNameL - kNameR - over);
  fStep = n;
  auto show = [](View* v, bool on) { if (v->hidden() == on) v->setHidden(!on); };
  bool gone = false;
  for (Held& h : fHeld) {
    const TabTool& t = h.t;
    if (t.briefAt) static_cast<Piece*>(h.b)->setBrief(n >= t.briefAt);
    if (t.goes || t.comes || t.there) show(h.b, out(h, n));
    gone = gone || (t.goes && !t.folds && !out(h, n) && (!t.there || t.there()));
  }
  if (more) show(more, gone);
  if (last > 0)
    for (View* s : {fTools, fSide}) {
      bool any = false;
      for (const auto& k : s->children()) any = any || !k->hidden();
      show(s, any);
    }
  if (nameGoes) show(fNameSeg, n < nameGoes);
  if (const float w = nameWidth(); w != fNameWas) { fNameWas = w; fNameRoom->relayout(); invalidate(); }
}

void WinTab::laidOut() { if (!fInside) fit(bounds().width()); }  // what changes here is laid out on the same or the next frame

std::vector<MenuItem> WinTab::moreItems() const {
  std::vector<MenuItem> m;
  for (const Held& h : fHeld) {
    const TabTool& t = h.t;
    if (!t.goes || t.folds || out(h, fStep) || (t.there && !t.there())) continue;
    MenuItem i{t.say.empty() ? t.name : t.say, t.run};
    i.tip = t.tip;
    i.check = t.lit || t.square;
    i.checked = t.lit ? t.lit() : t.square ? t.square() : false;
    if (t.icon) i.icon = [f = t.icon](SkCanvas* c, SkPoint at, SkColor ink) { f(c, SkRect::MakeXYWH(at.x() - 8, at.y() - 8, 16, 16), ink); };
    m.push_back(std::move(i));
    if (t.also) for (MenuItem& k : t.also()) m.push_back(std::move(k));
  }
  return m;
}

void WinTab::setName(const std::string& n) {
  if (n == fName) return;
  fName = n;
  refit();
  fNameRoom->relayout();
  if (View::alive(rowRoom)) rowRoom->relayout();  // the room in the first row follows
  invalidate();
}

void WinTab::setShow(float s) {
  s = std::clamp(s, 0.f, 1.f);
  if (s == fShow) return;
  fShow = s;
  const float e = s * s * (3 - 2 * s);  // eased
  scrollOff = {0, std::round((1 - e) * lift() * 2) / 2};
  invalidate();
}

// ---- an outside pill comes out when the pointer is near the window's upper edge, and goes back behind the window after
bool WinTab::nearPill(SkPoint p) const {
  if (!parent()) return false;
  const SkRect w = parent()->winRect();
  const float edge = w.top() + (stands ? lift() : 0);  // the window's upper edge
  return p.x() > w.left() - 16 && p.x() < w.right() + 16 && p.y() > edge - lift() - 18 && p.y() < edge + 30;
}

void WinTab::want(float s) {
  if (s == fWant) return;
  fWant = s;
  fLast = now();
  animate();  // only while it slides (docs/perf/cpu-rules.md)
}

void WinTab::pointerAt(SkPoint p) {
  if (fInside || hidden()) return;
  if (alwaysOut || stays || nearPill(p)) { fHideAt = -1; want(1); return; }
  if (fWant > 0 && fHideAt < 0) { fHideAt = now() + .4; wakeAt(fHideAt); }
}

void WinTab::wake(double t) {
  if (fHideAt < 0 || t < fHideAt - .01 || !window()) return;
  if (alwaysOut || stays || nearPill(window()->pointerPos())) { fHideAt = -1; return; }
  if (window()->menuOpen(this)) { fHideAt = t + .4; wakeAt(fHideAt); return; }  // its menu is open: it waits
  fHideAt = -1;
  want(0);
}

bool WinTab::tick(double t) {
  const float step = (float)std::clamp(t - fLast, 0., .05) / .14f;
  fLast = t;
  setShow(fWant > fShow ? std::min(fWant, fShow + step) : std::max(fWant, fShow - step));
  return fShow != fWant;
}

bool WinTab::hitSelf(SkPoint p) const {  // the pills take the pointer, not what is between them
  if (fShow < .5f) return false;
  for (const View* s : {fTools, fNameSeg, fSide, fBtnSeg})
    if (s && !s->hidden() && s->frame().contains(p.x(), p.y())) return true;
  return false;
}

void WinTab::covers(std::vector<SkRRect>& out) const {
  if (fShow <= 0 || hidden()) return;
  const SkRect w = winRect();
  const float k = winScale(), q = kH / 2 * 0.85f * k;
  const View* last = nullptr;
  for (const View* s : {fTools, fNameSeg, fSide, fBtnSeg}) {
    if (!s || s == last || s->hidden()) continue;
    last = s;
    SkRect r = s->frame().makeOffset(0, fInside ? 0 : scrollOff.y());
    r = SkRect::MakeLTRB(w.left() + r.left() * k, w.top() + r.top() * k, w.left() + r.right() * k, w.top() + r.bottom() * k);
    if (!fInside && !r.intersect(w)) continue;  // the part that is behind the window is not there
    if (r.height() > 2) out.push_back(SkRRect::MakeRectXY(r, q, q));
  }
}

void WinTab::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  if (!fInside && window()) {
    window()->watchPointer(this);
    if (!fSeen) {  // a new window shows its pill for a moment, then it goes behind the window
      fSeen = true;
      if (!alwaysOut && !stays) { fHideAt = now() + firstHold; wakeAt(fHideAt); }
    }
  }
  if (fShow <= 0) return;
  c->save();
  if (!fInside) {
    c->clipRect(bounds());
    c->translate(0, scrollOff.y());
  }
  const SkColor face = th.flat ? th.strip : th.light ? mix(th.panel2, SK_ColorBLACK, .94f) : mix(th.panel2, SK_ColorWHITE, .9f);
  const SkColor rim = th.flat ? th.tipEdge : withAlpha(th.light ? SK_ColorBLACK : SK_ColorWHITE, .14f);
  const View* last = nullptr;
  for (const View* s : {fTools, fNameSeg, fSide, fBtnSeg}) {
    if (!s || s == last || s->hidden()) continue;
    last = s;
    const SkRect r = s->frame();
    // The middle is a box first, which is what the layout check takes as covering what lies under the pill; the round
    // ends come with the outline (pillOutline above).
    if (r.width() > kH) c->drawRect(SkRect::MakeLTRB(r.left() + kH / 2, r.top(), r.right() - kH / 2, r.bottom()), solid(face));
    c->drawPath(pillOutline(r), solid(face));
    c->drawPath(pillOutline(r.makeInset(.5f, .5f)), line(rim, 1));
  }
  if (fOnlyX || fNameSeg->hidden()) { c->restore(); return; }
  const SkRect N = fNameRoom->frame().makeOffset(fNameSeg->frame().left(), fNameSeg->frame().top());
  utf8::draw(c, shown(nullptr), N.left() + kNameL, N.centerY() + kName * .363f, x.text.inter(600, kName), solid(hovered() ? th.ink : th.lab));
  c->restore();
}

void WinTab::settings(SkPoint at) {
  if (onGear) onGear(at);
  else openMenuAt(at);
}

bool WinTab::pointer(const PointerEvent& e, SkPoint) {
  if (fPlain) return false;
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

void WinTab::openMenuAt(SkPoint at) { if (window()) openMenu(*window(), menu(), at, layer()); }  // from its window: a pop-up stays open under its own menu

namespace {
WinTab* put(View* win, View* row, bool inside, const std::string& name, std::function<void()> close, std::function<std::vector<MenuItem>()> own) {
  if (!close) close = [win] { if (win->window()) win->window()->closeLayer(win); };
  WinTab* t = win->add<WinTab>(name, std::move(close), std::move(own), inside);
  if (const std::string g = glassIdOf(name); !g.empty()) win->setGlass(g);
  if (win->winId.empty() && win->describe().empty()) win->winId = name;  // its remembered place keeps the name it had
  win->setCornerRadius(kWindowCorner);  // every window has the theme's window corner on all four corners (the pill's curve unless the theme names another)
  if (inside) {
    if (row) t->rowRoom = row->add<TabRoom>(t, win);
  } else {
    win->ear = t;
    win->headRoom = WinTab::lift() + 2;
    win->outset = std::max(win->outset, WinTab::lift() + 4);
  }
  return t;
}
}  // namespace

WinTab* addWinTab(View* win, View* row, const std::string& name, std::function<void()> close, std::function<std::vector<MenuItem>()> own) {
  return put(win, row, true, name, std::move(close), std::move(own));
}

WinTab* addFloatPill(View* win, const std::string& name, std::function<void()> close, std::function<std::vector<MenuItem>()> own) {
  return put(win, nullptr, false, name, std::move(close), std::move(own));
}

void drawPillFace(SkCanvas* c, const Theme& th, const SkRect& r) {
  const float q = r.height() / 2;
  if (th.flat) {
    c->drawRRect(SkRRect::MakeRectXY(r, q, q), solid(th.strip));
    c->drawRRect(SkRRect::MakeRectXY(r.makeInset(.5f, .5f), q, q), line(th.tipEdge, 1));
    return;
  }
  c->drawRRect(SkRRect::MakeRectXY(r, q, q), solid(th.light ? mix(th.panel2, SK_ColorBLACK, .94f) : mix(th.panel2, SK_ColorWHITE, .9f)));
  c->drawRRect(SkRRect::MakeRectXY(r.makeInset(.5f, .5f), q, q), line(withAlpha(th.light ? SK_ColorBLACK : SK_ColorWHITE, .14f), 1));
}

PillButton::PillButton(std::string name, std::function<void()> click, bool arrow) : Button("", std::move(click)), fName(std::move(name)), fArrow(arrow) {
  fLabel->setHidden(true);
  glows = false;
  outset = 0;
  padding(0);
  YGNodeStyleSetMinHeight(node(), 0);
  width(wide(nullptr)).height(WinTab::kH);
}

float PillButton::wide(const TextKit* text) const {
  const std::string s = labelCase(fName);
  const float w = text ? utf8::width(text->inter(600, kName), s) : .62f * kName * (float)s.size();
  return std::ceil(kPad + kNameL + w + (fArrow ? 15 : kNameL) + kPad);
}

void PillButton::setOpen(bool o) {
  if (o == fOpen) return;
  fOpen = o;
  if (!hovered()) fTurn = 0;  // under the pointer it goes on showing what the next click does
  invalidate();
}

void PillButton::hoverChanged() {
  invalidate();
  if (!fArrow || !window()) return;
  fLast = now();
  animate();  // only while the arrow turns
}

bool PillButton::tick(double t) {
  const float want = hovered() ? 1.f : 0.f, step = (float)std::clamp(t - fLast, 0., .05) / .12f;
  fLast = t;
  const float was = fTurn;
  fTurn = want > fTurn ? std::min(want, fTurn + step) : std::max(want, fTurn - step);
  if (fTurn != was) invalidate();
  return fTurn != want;
}

void PillButton::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  if (!fSized) {  // its width from the real font, once
    fSized = true;
    if (const float w = wide(&x.text); std::fabs(w - bounds().width()) > .5f) { width(w); relayout(); }
  }
  const SkRect b = bounds();
  drawPillFace(c, th, b);
  const SkColor bright = th.light ? th.ink : SK_ColorWHITE;
  if (hovered()) c->drawRRect(SkRRect::MakeRectXY(b.makeInset(1, 1), b.height() / 2, b.height() / 2), solid(withAlpha(bright, fPressed ? .16f : .08f)));
  const SkColor ink = hovered() ? bright : th.lab;
  utf8::draw(c, labelCase(fName), b.left() + kPad + kNameL, b.centerY() + kName * .363f, x.text.inter(600, kName), solid(ink));
  if (!fArrow) return;
  // down = open, right = closed. Over it the arrow shows where a click takes it: closed, it turns up (the click opens
  // it upwards); open, it stays down (the click folds it away downwards)   (Ilja, 23 Dec 2026)
  const float rest = fOpen ? 90.f : 0.f, other = fOpen ? 90.f : -90.f, e = fTurn * fTurn * (3 - 2 * fTurn);
  c->save();
  c->translate(b.right() - kPad - 4.5f, b.centerY());
  c->rotate(rest + (other - rest) * e);
  SkPathBuilder p;
  p.moveTo(-1.6f, -3.2f).lineTo(1.8f, 0).lineTo(-1.6f, 3.2f);
  SkPaint st = line(ink, 1.5f);
  st.setStrokeJoin(SkPaint::kRound_Join);
  c->drawPath(p.detach(), st);
  c->restore();
}

WinTab* winTabOf(View* win) {
  if (!win || win->hidden()) return nullptr;
  if (WinTab* t = win->asWinTab()) return t;
  for (auto& k : win->children()) if (WinTab* t = winTabOf(k.get())) return t;
  return nullptr;
}

}  // namespace fn::ui
