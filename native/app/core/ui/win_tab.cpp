// Fortuan Native (task WCN): a window's title (see win_tab.h).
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
constexpr float kBox = 14, kGlyph = 18, kPad = 4, kFont = 10, kName = 11, kNameL = 3, kNameR = 6, kArrow = 9;

SkPaint solid(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
SkPaint line(SkColor c, float w) { SkPaint p = solid(c); p.setStroke(true); p.setStrokeWidth(w); p.setStrokeCap(SkPaint::kRound_Cap); return p; }

// a small patch with the theme's corners
void patch(SkCanvas* c, const SkRect& r, SkColor col) { const float k = ctlCorner(3); c->drawRRect(SkRRect::MakeRectXY(r, k, k), solid(col)); }

class Piece : public Button {  // the gear, the X or a window's own button: only its sign, the ground is drawn by the tab
 public:
  enum Kind { Gear, Shut, Tool };
  Piece(Kind k, TabTool t) : Button("", std::move(t.run)), fKind(k), fT(std::move(t)) {
    fLabel->setHidden(true);
    glows = false;
    outset = 1;  // the line under a word that is on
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
    const bool word = fKind == Tool && !fT.icon && !fT.square && !fT.lamp;  // while on, a word has a line under it, a sign a filled square
    if (fOn) ink = word ? bright : th.onAccent;
    const SkRect h = b.makeInset(1, 0);
    const SkColor face = fT.lamp && !th.flat ? fT.lamp : th.accentFill;
    Lit lit(this, c, x);
    if (fOn && !word) lit.lamp(h, face);
    lit.ready();
    if (fOn && !word) { patch(c, h, face); lit.edge(h, ctlCorner(3), true); }  // off it is a sign without a box: nothing to catch light
    if (hovered()) patch(c, h, withAlpha(fKind == Shut ? kRed : bright, fKind == Shut ? .28f : .1f));
    const float mx = b.centerX(), my = b.centerY(), s = .75f;
    if (fKind == Tool && fT.square) {  // only an arrow: down = it opens something under the title, up = it is open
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
      if (fOn && word) c->drawRect(SkRect::MakeLTRB(std::floor(x0), b.bottom() - 1, std::ceil(x0 + w), b.bottom() + 1), solid(th.accent));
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
  bool fBrief = false;  // the title is short of room (WinTab::fit)
};

float pt(YGValue v) { return v.unit == YGUnitPoint ? v.value : 0; }
float padOf(YGNodeRef n, std::initializer_list<YGEdge> edges) {  // the first of these that is set
  for (YGEdge e : edges) {
    const YGValue v = YGNodeStyleGetPadding(n, e);
    if (v.unit == YGUnitPoint) return v.value;
  }
  return 0;
}

// the name as the first thing in a window's row. A press on it is the window's (it moves), a right-click opens the menu
class Lead : public View {
 public:
  explicit Lead(WinTab* t) : fTab(t) { setMeasured(); shrink(1); minWidth(24); YGNodeStyleSetMargin(node(), YGEdgeRight, 4); cursor = Cursor::Move; tip = t->tip; }
  SkSize measure(float w, bool, float, bool) override {
    const float n = fTab->leadWidth();
    return {w > 0 ? std::min(n, w) : n, WinTab::kH};
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkFont f = x.text.inter(500, kName);
    std::string s = labelCase(fTab->name());
    const float room = std::min(bounds().width(), WinTab::kMaxName) + .5f;
    if (utf8::width(f, s) > room) {
      while (!s.empty() && utf8::width(f, s + "…") > room) utf8::pop(s);
      s += "…";
    }
    utf8::draw(c, s, 0, bounds().centerY() + kName * .363f, f, solid(x.th.lab));
  }
  bool pointer(const PointerEvent& e, SkPoint p) override { return View::alive(fTab) && fTab->pointer(e, p); }

 private:
  WinTab* fTab;
};

class Quiet : public View {  // takes no press: the tab under it does
 public:
  bool hitSelf(SkPoint) const override { return false; }
};

// the name's place in its piece: as wide as the name
class NameRoom : public View {
 public:
  explicit NameRoom(WinTab* t) : fTab(t) { setMeasured(); shrink(0); }
  bool hitSelf(SkPoint) const override { return false; }
  SkSize measure(float, bool, float, bool) override { return {fTab->nameWidth(), kBox}; }

 private:
  WinTab* fTab;
};

// stands at the right end of the window's first row, as wide as what an inside title has at the right end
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
    return {std::max(0.f, fTab->fullWidth() + WinTab::kInset - right), std::max(0.f, WinTab::kH - top)};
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
    gap(kInset);
    fGear = alwaysOut ? 1.f : 0.f;
  } else {  // set into the window's upper line
    YGNodeStyleSetPosition(node(), YGEdgeTop, -lift());
    YGNodeStyleSetPosition(node(), YGEdgeLeft, kEnds);
    YGNodeStyleSetPosition(node(), YGEdgeRight, kEnds);
  }
  height(kH);
  outset = 4;  // it sinks a little while it fades
  coversMeters = true;
  cursor = Cursor::Move;
  tip = "Drag to move the window · right-click for its menu";
  auto seg = [this] {
    View* s = add<Quiet>();
    s->row().alignItems(1).gap(0).height(kH);
    if (!fInside) YGNodeStyleSetPadding(s->node(), YGEdgeLeft, kPad);
    if (!fInside) YGNodeStyleSetPadding(s->node(), YGEdgeRight, kPad);
    return s;
  };
  TabTool g, s;
  g.run = [this] { const SkRect r = gear->winRect(); settings({r.left(), r.bottom() + 6}); };
  g.tip = "Settings of this window";
  s.run = [this] { this->close(); };
  s.tip = "Close";
  // inside: [its own buttons] [NAME gear X], the NAME mostly in the window's row (leadIn). In the line, two pieces at the two ends: [NAME] ......... [its own buttons] [gear X]
  if (inside) { fTools = seg(); fNameSeg = seg(); fBtnSeg = fNameSeg; }
  else {
    fNameSeg = seg();
    fSide = seg();
    fSide->setHidden(true);
    View* gap = add<Quiet>();
    gap->grow();
    YGNodeStyleSetMargin(gap->node(), YGEdgeLeft, -kSplit);  // the two ends stand kSplit apart, like the pieces beside each other
    fTools = seg();
    fBtnSeg = seg();
  }
  fTools->setHidden(true);
  fNameRoom = fNameSeg->add<NameRoom>(this);
  gear = fBtnSeg->add<Piece>(Piece::Gear, std::move(g));
  shut = fBtnSeg->add<Piece>(Piece::Shut, std::move(s));
  gear->alpha = fGear;
}

void WinTab::leadIn(View* row) {
  lead = row->add<Lead>(this);
  fNameRoom->setHidden(true);
}

float WinTab::leadWidth() const {
  const std::string s = labelCase(fName);
  return std::ceil(std::min(kMaxName, window() ? utf8::width(window()->text().inter(500, kName), s) : .62f * kName * (float)s.size()));
}

void WinTab::aboveLine() {
  fHang = 0;
  YGNodeStyleSetPosition(node(), YGEdgeTop, -up());
}

SkColor WinTab::groundOf(const Theme& th) const { return ground ? ground() : th.flat ? th.panel : th.panel2; }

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
  if (View::alive(lead)) lead->setHidden(true);
  tip = "Right-click for the window's menu";
  YGNodeStyleSetPadding(fBtnSeg->node(), YGEdgeLeft, kNameR);  // the place for that
  if (View::alive(rowRoom)) rowRoom->relayout();
}

void WinTab::stand() {
  stands = true;
  YGNodeStyleSetPosition(node(), YGEdgeTop, 0);
}

Button* WinTab::addSideTool(TabTool t) {
  if (!fSide) return addTool(std::move(t));  // inside a window there is one row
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
  const bool named = !fOnlyX && !lead && !(nameGoes && step >= nameGoes);
  const float ends = fInside ? (fOnlyX ? kNameR : 0) : 2 * kPad, split = fInside ? kInset : kSplit;
  float tools = 0, side = 0, w = ends + (fPlain || fOnlyX ? 1 : 2) * kGlyph + (named ? name : 0);
  bool gone = false;
  for (const Held& h : fHeld) {
    if (!out(h, step)) { gone = gone || (h.t.goes && !h.t.folds && (!h.t.there || h.t.there())); continue; }
    const float v = h.t.briefAt ? (step >= h.t.briefAt ? h.t.brief : h.t.wide) : pt(YGNodeStyleGetWidth(h.b->node()));
    (h.seg == fTools ? tools : h.seg == fSide ? side : w) += v;
  }
  if (gone) tools += kGlyph;
  if (!fInside && named) w += ends + split;  // the name's own piece
  if (tools > 0) w += tools + ends + split;
  if (side > 0) w += side + ends + split;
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

void WinTab::laidOut() {  // what changes here is laid out on the same or the next frame
  if (!fInside) { fit(bounds().width()); return; }
  if (!lead || !View::alive(lead) || !parent()) return;  // in line with the name, wherever the window's row has it
  const float k = parent()->winScale(), top = std::round(((lead->hidden() && View::alive(rowRoom) ? rowRoom : lead)->winRect().centerY() - parent()->winRect().top()) / std::max(.01f, k) - kH / 2);
  if (std::fabs(top - pt(YGNodeStyleGetPosition(node(), YGEdgeTop))) < .5f) return;
  YGNodeStyleSetPosition(node(), YGEdgeTop, top);
  relayout();
}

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
  if (lead && View::alive(lead)) { lead->relayout(); lead->invalidate(); }
  invalidate();
}

void WinTab::setShow(float s) {
  s = std::clamp(s, 0.f, 1.f);
  if (s == fShow) return;
  fShow = s;
  const float e = s * s * (3 - 2 * s);  // eased
  alpha = e;
  scrollOff = {0, s > 0 ? std::round((1 - e) * 8) / 2 : 4 * kH};  // it sinks a little; once gone, its buttons are out of the pointer's way
  invalidate();
}

// ---- a title in the line comes when the pointer is near the window's upper edge, the gear inside a window when it is over it
bool WinTab::nearPill(SkPoint p) const {
  if (!parent()) return false;
  const SkRect w = parent()->winRect();
  const float edge = w.top() + (stands ? up() : 0);  // the window's upper edge
  return p.x() > w.left() - 16 && p.x() < w.right() + 16 && p.y() > edge - up() - 18 && p.y() < edge + 30;
}

bool WinTab::wanted(SkPoint p) const {
  if (alwaysOut || (!fInside && stays)) return true;
  if (!fInside) return nearPill(p);
  const View* w = layer() ? layer() : parent();  // the whole window, also where the title is on its top bar
  return w && w->winRect().contains(p.x(), p.y());
}

void WinTab::want(float s) {
  if (s == fWant) return;
  fWant = s;
  fLast = now();
  animate();  // only while it fades (docs/perf/cpu-rules.md)
}

void WinTab::pointerAt(SkPoint p) {
  if (fInside && gear->hidden()) return;
  for (const View* v = this; v; v = v->parent()) if (v->hidden()) return;  // its window is away: nothing to bring out
  if (wanted(p)) { fHideAt = -1; want(1); return; }
  if (fWant > 0 && fHideAt < 0) { fHideAt = now() + (fInside ? .1 : .4); wakeAt(fHideAt); }
}

void WinTab::wake(double t) {
  if (fHideAt < 0 || t < fHideAt - .01 || !window()) return;
  if (wanted(window()->pointerPos())) { fHideAt = -1; want(1); return; }
  if (window()->menuOpen(this)) { fHideAt = t + .4; wakeAt(fHideAt); return; }  // its menu is open: it waits
  fHideAt = -1;
  want(0);
}

bool WinTab::tick(double t) {
  const float step = (float)std::clamp(t - fLast, 0., .05) / (fInside ? .12f : .14f), is = fInside ? fGear : fShow;
  fLast = t;
  const float to = fWant > is ? std::min(fWant, is + step) : std::max(fWant, is - step);
  if (!fInside) setShow(to);
  else if (to != fGear) { fGear = gear->alpha = to; gear->invalidate(); }
  return to != fWant;
}

bool WinTab::hitSelf(SkPoint p) const {  // the pieces take the pointer, not what is between them
  if (fShow < .5f) return false;
  for (const View* s : {fTools, fNameSeg, fSide, fBtnSeg})
    if (s && !s->hidden() && s->frame().contains(p.x(), p.y())) return true;
  return false;
}

void WinTab::cutLine(SkCanvas* c) const {
  if (fInside || fShow <= 0 || hidden()) return;
  for (const View* s : {fTools, fNameSeg, fSide, fBtnSeg})
    if (s && !s->hidden()) c->clipRect(s->frame().makeOffset(frame().left(), frame().top() + scrollOff.y()), SkClipOp::kDifference);
}

void WinTab::covers(std::vector<SkRRect>& out) const {
  if (fShow <= 0 || hidden()) return;
  const SkRect w = winRect();
  const float k = winScale();
  const View* last = nullptr;
  for (const View* s : {fTools, fNameSeg, fSide, fBtnSeg}) {
    if (!s || s == last || s->hidden()) continue;
    last = s;
    const SkRect r = s->frame().makeOffset(0, scrollOff.y());
    out.push_back(SkRRect::MakeRect(SkRect::MakeLTRB(w.left() + r.left() * k, w.top() + r.top() * k, w.left() + r.right() * k, w.top() + r.bottom() * k)));
  }
}

void WinTab::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  if (window() && !fSeen) {
    fSeen = true;
    window()->watchPointer(this);
    if (fInside) {  // the gear comes with the pointer
      fWant = fGear;
      if (!alwaysOut) { fHideAt = now(); wakeAt(fHideAt); }
    } else if (!alwaysOut && !stays) { fHideAt = now() + firstHold; wakeAt(fHideAt); }  // a new window shows its title for a moment
  }
  if (!fInside || fPlain) {  // its pieces on the window's ground: they interrupt the line under them
    const float k = ctlCorner(3);
    const SkColor g = groundOf(th);
    const View* last = nullptr;
    for (const View* s : {fTools, fNameSeg, fSide, fBtnSeg}) {
      if (!s || s == last || s->hidden()) continue;
      last = s;
      const SkRect r = s->frame().makeOffset(0, scrollOff.y()).makeOutset(fInside ? kPad : 0, 0);
      c->drawRect(r.makeInset(k, 0), solid(g));  // a box first: the layout check takes it as covering what lies under it
      c->drawRRect(SkRRect::MakeRectXY(r, k, k), solid(g));
    }
  }
  if (fOnlyX || lead || fNameSeg->hidden()) return;
  const SkRect N = fNameRoom->frame().makeOffset(fNameSeg->frame().left(), fNameSeg->frame().top() + scrollOff.y());
  utf8::draw(c, shown(nullptr), N.left() + kNameL, N.centerY() + kName * .363f, x.text.inter(600, kName), solid(fInside ? th.lab : th.ink));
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
  win->setCornerRadius(kWindowCorner);  // every window has the theme's window corner on all four corners
  if (inside) {
    t->leadIn(row ? row : win);
    if (row) {
      std::vector<View*> order{t->lead};
      for (const auto& k : row->children()) if (k.get() != t->lead) order.push_back(k.get());
      row->orderChildren(order);
      t->rowRoom = row->add<TabRoom>(t, win);
    } else {
      const float left = padOf(win->node(), {YGEdgeLeft, YGEdgeHorizontal, YGEdgeAll});
      YGNodeStyleSetPositionType(t->lead->node(), YGPositionTypeAbsolute);
      YGNodeStyleSetPosition(t->lead->node(), YGEdgeLeft, left > 0 ? left : 12);
      YGNodeStyleSetPosition(t->lead->node(), YGEdgeTop, 2 * WinTab::kInset);
    }
  } else {
    win->ear = t;
    win->headRoom = WinTab::kH + 2;
    if (const float top = padOf(win->node(), {YGEdgeTop, YGEdgeVertical, YGEdgeAll}); top > 0 && top < WinTab::kHang + 7)
      YGNodeStyleSetPadding(win->node(), YGEdgeTop, WinTab::kHang + 7);  // the title hangs into the window: its content keeps clear of it
    win->outset = std::max(win->outset, WinTab::kH + 4);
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
  const SkColor bright = th.light ? th.ink : SK_ColorWHITE;
  if (hovered()) patch(c, b, withAlpha(bright, fPressed ? .16f : .08f));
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
