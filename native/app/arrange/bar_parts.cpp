#include "arrange/bar_parts.h"

#include <algorithm>
#include <cmath>

#include "arrange/draw_util.h"
#include "arrange/float_glass.h"
#include "core/ui/materials.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "yoga/Yoga.h"

namespace fn::ui {

namespace {
constexpr float kRowGap = 4;  // between two parts of the bar
constexpr float kFloat = 14;  // the least room between the floating part and the centre
constexpr SkColor kGill = 0xfff2a7bd;  // the axolotl's gills
float smooth(float t) { t = std::clamp(t, 0.f, 1.f); return t * t * (3 - 2 * t); }
SkColor blend(SkColor a, SkColor b, float t) {
  auto m = [t](int x, int y) { return (int)std::lround(x + (y - x) * t); };
  return SkColorSetARGB(m(SkColorGetA(a), SkColorGetA(b)), m(SkColorGetR(a), SkColorGetR(b)), m(SkColorGetG(a), SkColorGetG(b)), m(SkColorGetB(a), SkColorGetB(b)));
}
// a chevron that points up (dir -1) or down (dir 1), its middle at (cx, cy)
void chevron(SkCanvas* c, float cx, float cy, float half, float tall, int dir, SkColor col, float width = 1.5f) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(col);
  p.setStroke(true);
  p.setStrokeWidth(width);
  p.setStrokeCap(SkPaint::kRound_Cap);
  p.setStrokeJoin(SkPaint::kRound_Join);
  const SkPoint pts[3] = {{cx - half, cy - dir * tall / 2}, {cx, cy + dir * tall / 2}, {cx + half, cy - dir * tall / 2}};
  c->drawPath(SkPath::Polygon({pts, 3}, false), p);
}
}  // namespace

// ============================================================================================ the bar: three islands

BottomBar::BottomBar() {
  row();
  fit(1);
  alignItems(1);
  gap(kRowGap);
  height(kH);
  YGNodeStyleSetPadding(node(), YGEdgeLeft, kPad);
  YGNodeStyleSetPadding(node(), YGEdgeRight, kPad);
}

std::vector<SkRect> BottomBar::isles() const {
  if (!islands) return {SkRect::MakeWH(bounds().width(), bounds().height())};
  SkRect r[3] = {SkRect::MakeEmpty(), SkRect::MakeEmpty(), SkRect::MakeEmpty()};
  int at = 0;
  const bool alone = floats();
  for (auto& k : children()) {
    if (k.get() == gapL || k.get() == gapR) { at = std::min(at + 1, 2); continue; }
    if (k->hidden() || k->frame().width() < 0.5f || (alone && k.get() == floater)) continue;
    SkRect f = k->frame();
    if (k.get() == stretchy && stretchW) f.fRight = f.fLeft + stretchW();
    if (r[at].isEmpty()) r[at] = f; else r[at].join(f);
  }
  std::vector<SkRect> out;
  for (const SkRect& q : r) if (!q.isEmpty()) out.push_back(SkRect::MakeLTRB(q.left() - kPad, 0, q.right() + kPad, bounds().height()));
  if (alone) out.push_back(SkRect::MakeLTRB(floater->frame().left() - kPad, 0, floater->frame().right() + kPad, bounds().height()));  // its own, after the three
  return out;
}

int BottomBar::isleOf(const View* part) const {
  int at = 0;
  for (auto& k : children()) {
    if (k.get() == part) return at;
    if (k.get() == gapL || k.get() == gapR) at = std::min(at + 1, 2);
  }
  return -1;
}

bool BottomBar::floats() const {
  if (!floater || floater->parent() != this || floater->hidden()) return false;
  for (size_t i = 1; i < children().size(); ++i) if (children()[i].get() == floater) return children()[i - 1].get() == gapL;
  return false;
}

bool BottomBar::stretchIsLast() const {
  bool after = false;
  for (auto& k : children()) {
    if (k.get() == stretchy) { after = true; continue; }
    if (!after) continue;
    if (k.get() == gapL || k.get() == gapR) return true;
    if (!k->hidden()) return false;
  }
  return true;
}

int BottomBar::wanted() const {
  if (!mayFold) return 0;
  float need = 2 * kPad;
  int n = 0;
  for (auto& k : children()) {
    if (k->hidden()) continue;
    ++n;
    need += k.get() == gapL || k.get() == gapR ? kJoin : k->frame().width();
  }
  need += kRowGap * std::max(0, n - 1);
  if (floats()) need += kFloat;
  for (auto& f : folds) if (f.on) need += f.saves;
  int c = 0;
  for (; c < (int)folds.size() && need > frame().width() + 0.5f; ++c) {
    const Fold& f = folds[(size_t)c];
    need -= f.on || !f.measure ? f.saves : f.measure();
  }
  return c;
}

// The middle island stands in the middle of the window while there is room for that: the left gap is given its width, the
// right one takes the rest. A part that floats stands in the middle of the left room, between what is seen on both sides of
// it: the assistant's bubble counts as wide as it is at rest, but the room it opens into stays free.
BottomBar::Room BottomBar::wantRoom() const {
  const bool alone = floats();
  float w[3] = {0, 0, 0};
  int n[3] = {0, 0, 0}, at = 0;
  for (auto& k : children()) {
    if (k.get() == gapL || k.get() == gapR) { at = std::min(at + 1, 2); continue; }
    if (k->hidden() || (alone && k.get() == floater)) continue;
    w[at] += k->frame().width();
    ++n[at];
  }
  for (int i = 0; i < 3; ++i) if (n[i] > 1) w[i] += kRowGap * (n[i] - 1);
  const float own = alone ? floater->frame().width() + kRowGap : 0, after = alone ? kFloat : 0;
  const float W = bounds().width(), free = W - 2 * kPad - w[0] - w[1] - w[2] - own - 4 * kRowGap;
  if (free <= 2 * kJoin + after) return {kJoin, after};
  const float room = std::clamp((W - w[1]) / 2 - kPad - w[0] - own - 2 * kRowGap, kJoin + after, free - kJoin);
  if (!alone) return {room, 0};
  const float slack = stretchy && stretchRest > 0 && stretchIsLast() ? std::max(0.f, stretchy->frame().width() - stretchRest) : 0;
  // in one bar the open bubble may come close to it; two panes of glass keep apart
  const float left = std::clamp((room - slack) / 2, islands ? kJoin : 0.f, room - after);
  return {left, room - left};
}

// The gap moves only when it is off by more than a pixel's rounding can make it. At an interface size that is no whole
// number of pixels (185 %) the islands' widths change by a pixel with the gap, the wish with them, and a gap that followed
// every half point went back and forth for ever: a window layout and a redraw of the bar in every frame (24 Dec 2026).
bool BottomBar::leftOff() const {
  const Room r = wantRoom();
  return std::fabs(r.left - fRoom.left) > 1.5f || std::fabs(r.after - fRoom.after) > 1.5f;
}

bool BottomBar::tick(double) {
  const int n = wanted();
  bool changed = false;
  for (int i = (int)folds.size() - 1; i >= n; --i) if (folds[(size_t)i].on) { folds[(size_t)i].on = false; folds[(size_t)i].set(false); changed = true; }
  for (int i = 0; i < n; ++i) {
    Fold& f = folds[(size_t)i];
    if (f.on) continue;
    if (f.measure) f.saves = f.measure();
    f.on = true;
    f.set(true);
    changed = true;
  }
  if (stretchy && stretchLast && stretchIsLast() != fStretchLast) {
    fStretchLast = !fStretchLast;
    stretchLast(fStretchLast);
    changed = true;
  }
  if (gapL && leftOff()) {
    const Room r = wantRoom();
    fRoom = {std::round(r.left), std::round(r.after)};
    gapL->width(fRoom.left);
    if (floater) YGNodeStyleSetMargin(floater->node(), YGEdgeRight, fRoom.after);
    changed = true;
  }
  if (changed) relayout();
  return false;
}

void BottomBar::paint(SkCanvas* c, const Ctx&) {
  // sizes change on the next frame, never while drawing
  if (wanted() != folded() || (gapL && leftOff()) || (stretchy && stretchLast && stretchIsLast() != fStretchLast)) animate();
  if (FloatHolder::behind(this)) return;  // the holder paints the glass
  // not floating (under the Map, or the lightest look's plain bar): solid islands, still no outline; in the flat look the
  // same pane the holder paints, the theme's panel grey with one thin line
  const float rad = cardCorner(kRadius);
  for (const SkRect& r : isles()) {
    c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), fillP(cardBody(pageC(0xff1b1c20))));
    if (!flatLook()) continue;
    SkPaint edge = lineP(cardEdge(0), 1);
    edge.setAntiAlias(true);
    c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), rad, rad), edge);
  }
}

bool BottomBar::hitSelf(SkPoint p) const {
  if (!islands) return true;
  for (const SkRect& r : isles()) if (r.contains(p.x(), p.y())) return true;
  return false;  // between the islands the arrangement takes the pointer
}

// ============================================================================================ Play and Stop in one

PlayStop::PlayStop(std::function<void()> click) : WebButton("", nullptr, std::move(click)) { showText = false; }

bool PlayStop::tick(double now) {
  fNow = now;
  const bool run = fAt.step(now);
  invalidate();
  return run;
}

void PlayStop::settle() {
  fWas = onFn ? onFn() : fOn;
  fAt.aim(fWas ? 1.f : 0.f, 0);
  fAt.end();
  invalidate();
}

void PlayStop::paint(SkCanvas* c, const Ctx& x) {
  const bool on = onFn ? onFn() : fOn;
  if (on != fWas) {
    fWas = on;
    if (fAt.aim(on ? 1.f : 0.f, 0.2)) animate();
  }
  WebButton::paint(c, x);
  const float t = smooth(fAt.at(x.now));  // until its first tick the old shape still stands
  // the triangle's three corners (its tip counted twice) go to the square's four
  static constexpr float tri[4][2] = {{5.2f, 3}, {13.2f, 8}, {13.2f, 8}, {5.2f, 13}}, sq[4][2] = {{4.3f, 4.3f}, {11.7f, 4.3f}, {11.7f, 11.7f}, {4.3f, 11.7f}};
  const SkRect b = bounds();
  const float k = 17 / 16.f, ox = std::round(b.centerX() - 8.5f), oy = b.centerY() - 8.5f;
  SkPoint pts[4];
  for (int i = 0; i < 4; ++i) pts[i] = {ox + (tri[i][0] + (sq[i][0] - tri[i][0]) * t) * k, oy + (tri[i][1] + (sq[i][1] - tri[i][1]) * t) * k};
  const SkColor onCol = x.th.flat ? inkOn(litTop) : onInk ? onInk : pageC(ink);
  SkColor col = blend(calmC(pageC(ink)), onCol, t);
  if (!enabled()) col = withAlpha(col, 0.4f);
  SkPaint p = fillP(col);
  p.setStyle(SkPaint::kStrokeAndFill_Style);
  p.setStrokeWidth(1.3f);
  p.setStrokeJoin(SkPaint::kRound_Join);
  c->drawPath(SkPath::Polygon({pts, 4}, true), p);
}

// ============================================================================================ the metronome in the tempo box

MetroButton::MetroButton(std::function<void()> click) : WebButton("", nullptr, std::move(click)) {
  showText = false;
  width(26);
}

void MetroButton::beatAt(double beat, bool swing) {
  const float a = swing ? 26 * (float)std::cos(beat * 3.14159265358979) : kRest;  // at each beat it is at one end, as a real one
  if (std::fabs(a - fArm) < 1) return;
  fArm = a;
  invalidate();
}

void MetroButton::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const bool on = onFn ? onFn() : fOn, hot = hovered() && enabled();
  const bool flat = x.th.flat;
  if (flat && (on || hot)) {  // no face of its own at rest; on, a solid block in the box
    const SkRect r = b.makeInset(2, 2);
    c->drawRRect(SkRRect::MakeRectXY(r, markCorner(9), markCorner(9)), fillP(on ? x.th.accentFill : shaded(x.th.strip)));
  }
  // its face is the left end of the box
  SkRRect rr;
  const SkVector rad[4] = {{9, 9}, {0, 0}, {0, 0}, {9, 9}};
  rr.setRectRadii(b, rad);
  if (!flat) c->drawRRect(rr, fillP(pageC(on ? SkColorSetARGB(hot ? 48 : 36, 245, 200, 76) : SkColorSetARGB(hot ? 26 : 12, 255, 255, 255))));
  if (!flat) c->drawRect(SkRect::MakeXYWH(b.right() - 1, 3, 1, b.height() - 6), fillP(SkColorSetARGB(110, 0, 0, 0)));
  SkPaint p = lineP(flat ? (on ? x.th.onAccent : hot ? x.th.ink : x.th.lab) : calmC(pageC(on ? 0xfff5c84c : hot ? 0xffb4b9c6 : 0xff7d818d)), 1.5f);
  p.setAntiAlias(true);
  p.setStrokeCap(SkPaint::kRound_Cap);
  p.setStrokeJoin(SkPaint::kRound_Join);
  const float ox = std::round(b.centerX() - 8), oy = std::round(b.centerY() - 8);
  const SkPoint body[4] = {{ox + 6, oy + 2.5f}, {ox + 10, oy + 2.5f}, {ox + 12.6f, oy + 13.5f}, {ox + 3.4f, oy + 13.5f}};
  c->drawPath(SkPath::Polygon({body, 4}, true), p);
  const float a = fArm * 3.14159265f / 180, len = 8.4f;
  c->drawLine(ox + 8, oy + 11, ox + 8 + len * std::sin(a), oy + 11 - len * std::cos(a), p);
}

TempoBox::TempoBox() {
  screen = true;
  row();
  height(32);
  card = 9;
  outset = 0;
}

void TempoBox::paint(SkCanvas* c, const Ctx&) { drawLcd(c, bounds()); }

// ============================================================================================ the assistant's speech bubble

AskButton::AskButton(const Icon* axolotl, std::function<void()> click) : WebButton("Ask", nullptr, std::move(click)), fIcon(axolotl) {
  showText = false;
  width(kOpen);
}

float AskButton::shown() const { return fGrows ? kRest + (kOpen - kRest) * smooth(fOpen.at(fNow)) : kRest; }

void AskButton::setGrows(bool on) {
  if (on == fGrows) return;
  fGrows = on;
  width(on ? kOpen : kRest);
  invalidate();
}

void AskButton::hoverChanged() {
  if (fOpen.aim(hovered() ? 1.f : 0.f, hovered() ? 0.18 : 0.24)) animate();
  invalidate();
}

bool AskButton::tick(double now) {
  fNow = now;
  const bool run = fOpen.step(now);
  invalidate();
  if (moved && fGrows) moved();  // only a bubble that grows changes its island
  return run;
}

void AskButton::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const float t = smooth(fOpen.at(fNow)), w = shown();
  const bool down = fPressed && hovered();
  // the bubble: three round corners, a square one and a tail under it, where the one who speaks stands
  const float top = 3 - 1.5f * t, bottom = b.height() - 6 - 1.5f * t;
  SkRRect rr;
  const SkVector rad[4] = {{10, 10}, {10, 10}, {10, 10}, {3, 3}};
  rr.setRectRadii(SkRect::MakeLTRB(0, top, w, bottom), rad);
  const SkColor face = x.th.flat ? shaded(down ? x.th.panel2 : blend(x.th.strip, mix(x.th.strip, SK_ColorWHITE, 0.92f), t)) : pageC(down ? 0xff24262c : blend(0xff2a2c33, 0xff363944, t));
  c->drawRRect(rr, fillP(face));
  const SkPoint tail[3] = {{2.5f, bottom - 1}, {2.5f, bottom + 5}, {10, bottom - 1}};
  c->drawPath(SkPath::Polygon({tail, 3}, true), fillP(face));
  SkColor ink = calmC(pageC(blend(0xffaab0c0, 0xfff4f6ff, t)));
  if (!enabled()) ink = withAlpha(ink, 0.4f);
  const SkColor animal = x.th.flat && enabled() ? kGill : ink;  // the flat look: the axolotl in its own pink
  const float cy = (top + bottom) / 2;
  const SkFont f = x.text.inter(600, 11.5f);
  if (!fGrows) {  // the word takes the axolotl's place
    if (fIcon && t < 0.98f) drawIcon(c, *fIcon, SkRect::MakeXYWH((kRest - 23) / 2, cy - 12, 23, 23), withAlpha(animal, 1 - t));
    if (t > 0.02f) utf8::draw(c, "Ask", std::round((kRest - utf8::width(f, "Ask")) / 2), cy + 4, f, fillP(withAlpha(pageC(0xfff4f6ff), t)));
    return;
  }
  if (fIcon) drawIcon(c, *fIcon, SkRect::MakeXYWH((kRest - 23) / 2, cy - 12, 23, 23), animal);  // its drawing sits a little low in its box
  if (t > 0.02f) {
    c->save();
    c->clipRect(SkRect::MakeLTRB(0, top, w - 4, bottom));
    utf8::draw(c, "Ask", kRest - 5, cy + 4, f, fillP(withAlpha(pageC(0xfff4f6ff), t)));
    c->restore();
  }
}

// ============================================================================================ the automation pill

AutoPill::AutoPill() : WebGroup(false) { height(28); }

void AutoPill::sync(bool force) {
  const int off = lanesOff ? lanesOff() : 0;
  const bool on = armed && armed();
  auto hid = [&](const char* id) { return userHides && userHides(id); };
  const bool b = off > 0 && !hid("top.backToAutomation"), a = !hid("track.recordAutomation"), m = on && a;
  if (back) back->setText(off > 1 ? "Back " + std::to_string(off) : "Back");
  float w = 0;
  bool first = true;
  auto part = [&](WebButton* p, bool show, float pw) {
    if (!p) return;
    p->setHidden(!show);
    if (!show) return;
    p->width(pw);
    p->first = first;
    first = false;
    w += pw;
  };
  part(back, b, 42);
  part(arm, a, 46);
  part(mode, m, 42);
  if (w != fW || force) {
    fW = w;
    setHidden(w <= 0);
    if (w > 0) width(w + 2);
    if (resized) resized();
  }
  invalidate();
}

// ============================================================================================ the second row

namespace {
class ShelfTray : public View {
 public:
  ShelfTray() {
    row().wrap().alignItems(1);
    YGNodeStyleSetAlignContent(node(), YGAlignCenter);
    YGNodeStyleSetJustifyContent(node(), YGJustifyCenter);
    gap(5);
    YGNodeStyleSetMinHeight(node(), BarShelf::kH);
    padding(5, 6);
    shrink(1);
    coversMeters = true;
    card = 10;
  }
  void paint(SkCanvas* c, const Ctx&) override {
    const float r = cardCorner(10);
    c->drawRRect(SkRRect::MakeRectXY(bounds(), r, r), fillP(cardBody(pageC(0xff17181c))));
    SkPaint e = lineP(cardEdge(SkColorSetARGB(150, 0, 0, 0)), 1);
    e.setAntiAlias(true);
    c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(0.5f, 0.5f), r - 0.5f, r - 0.5f), e);
  }
  bool hitSelf(SkPoint) const override { return true; }
};
}  // namespace

BarShelf::BarShelf() {
  row();
  justify(1);
  YGNodeStyleSetPadding(node(), YGEdgeLeft, 10);
  YGNodeStyleSetPadding(node(), YGEdgeRight, 10);
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(node(), YGEdgeLeft, 0);
  YGNodeStyleSetPosition(node(), YGEdgeRight, 0);
  fTray = add<ShelfTray>();
  alpha = 0;
  setHidden(true);
}

void BarShelf::covers(std::vector<SkRRect>& out) const {
  if (!hidden() && alpha > 0.5f) out.push_back(SkRRect::MakeRectXY(fTray->winRect(), cardCorner(10), cardCorner(10)));
}

void BarShelf::open(bool on) {
  if (on == fOpen) return;
  fOpen = on;
  if (on) setHidden(false);
  fFade.aim(on ? 1.f : 0.f, on ? 0.14 : 0.18);
  if (Tween::instant) { stilled(); invalidate(); return; }
  animate();
}

bool BarShelf::tick(double now) {
  const bool run = fFade.step(now);
  alpha = smooth(fFade.at(now));
  invalidate();
  if (!run && !fOpen) setHidden(true);
  return run;
}

ShelfGrip::ShelfGrip() {
  cursor = Cursor::Point;
  hitPad = 2;
  outset = 0;
  // no tip: the row itself comes up where a tip would stand
}

void ShelfGrip::paint(SkCanvas* c, const Ctx&) {
  // a long, faint line in the row's free edge; under the pointer it shows clearly, and blue while the row is up
  const SkRect b = bounds();
  const float w = kLine, h = 3;
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(std::round(b.centerX() - w / 2), below ? b.bottom() - h - 0.5f : 0.5f, w, h), h / 2, h / 2),
               fillP(pageC(lit ? SkColorSetARGB(hovered() ? 255 : 190, 76, 141, 255) : SkColorSetARGB(hovered() ? 150 : 34, 255, 255, 255))));
}

bool ShelfGrip::pointer(const PointerEvent& e, SkPoint p) {
  if (e.button != 0) return false;
  if (e.kind == PointerEvent::Up && bounds().makeOutset(hitPad, hitPad).contains(p.x(), p.y()) && onClick) onClick();
  return e.kind == PointerEvent::Down || e.kind == PointerEvent::Up;
}

// ============================================================================================ the Map's handle

MapHandle::MapHandle() {
  cursor = Cursor::Point;
  hitPad = 6;  // small to look at, easy to hit
  outset = 1;
  coversMeters = true;
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  width(kW);
  height(kTall);
}

void MapHandle::hoverChanged() {
  invalidate();
  if (hovered() && !Tween::instant) { fT0 = -1; animate(); }
}

// under the pointer the arrow nods twice the way the Map will go, then rests: nothing moves for longer than that
bool MapHandle::tick(double now) {
  if (fT0 < 0) fT0 = now;
  fNow = now;
  invalidate();
  if (hovered() && now - fT0 < kNods) return true;
  fT0 = -1;
  return false;
}

void MapHandle::paint(SkCanvas* c, const Ctx&) {
  const SkRect b = bounds();
  const bool hot = hovered() || keeps;  // on a Map that is only up it is a button: one click keeps the Map
  // it grows out of the edge it belongs to: square there, its free corners a little round
  SkRRect rr;
  const float outer = cardCorner(5), inner = flatLook() ? 0 : 1.5f;
  const SkVector soft{outer, outer}, hard{inner, inner};
  const SkVector rad[4] = {lowRound ? hard : soft, lowRound ? hard : soft, lowRound ? soft : hard, lowRound ? soft : hard};
  rr.setRectRadii(b, rad);
  // at rest: the colour of the bar it belongs to. Under the pointer: a button
  const SkColor face = flatLook() ? shaded(hot ? pageTheme().strip : pageTheme().panel) : pageC(hot ? 0xff2e3038 : 0xff17181c);
  c->drawRRect(rr, fillP(face));
  if (flatLook() && !inBar) {
    // a hairline round its free sides, as the bar's own; none where it joins the bar
    SkPaint e = lineP(pageTheme().line, 1);
    e.setAntiAlias(true);
    c->save();
    c->clipRect(lowRound ? SkRect::MakeLTRB(b.left(), b.top() + 1, b.right(), b.bottom()) : SkRect::MakeLTRB(b.left(), b.top(), b.right(), b.bottom() - 1));
    SkRRect in = rr;
    in.inset(0.5f, 0.5f);
    c->drawRRect(in, e);
    c->restore();
  } else if (hot && !flatLook()) {
    SkPaint e = lineP(SkColorSetARGB(130, 0, 0, 0), 1);
    e.setAntiAlias(true);
    c->drawRRect(rr, e);
  }
  // the arrow says where the Map goes on a click; under the pointer it nods that way
  const int dir = (open && !keeps ? 1 : -1) * (atTop ? -1 : 1);
  const float nod = hot && fT0 >= 0 ? (float)(0.5 - 0.5 * std::cos((fNow - fT0) * 2 * 3.14159265 * 1.4)) * 1.6f : 0;
  chevron(c, b.centerX(), b.centerY() + dir * (nod * 0.7f - 0.2f), 3.6f, 2.4f, dir, pageC(hot ? 0xffffffff : 0xff6f7380), hot ? 1.4f : 1.2f);
}

// It only clicks (pick MR1): a press that slips a little is still a click, and never changes the Map's height.
bool MapHandle::pointer(const PointerEvent& e, SkPoint p) {
  const bool in = bounds().makeOutset(hitPad, hitPad).contains(p.x(), p.y());
  if (e.button == 1) {
    if (e.kind == PointerEvent::Up && in && onMenu) onMenu({winRect().left() + p.x(), winRect().top() + p.y()});
    return true;
  }
  if (e.kind == PointerEvent::Down) { fDown = true; return true; }
  if (e.kind == PointerEvent::Move && fDown) return true;
  if (e.kind == PointerEvent::Up) {
    const bool was = fDown;
    fDown = false;
    if (was && in && onClick) onClick();
    return true;
  }
  return false;
}

// ============================================================================================ the loop dock's grip

DockGrip::DockGrip(const Icon* dock) : fIcon(dock) {
  cursor = Cursor::Point;
  outset = 1;
  coversMeters = true;
  alpha = 0;
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  width(kW);
  height(kTall);
  tip = "The loop dock, left of the song start: loops that play on their own. Click to open or close it, or drag it out and back";
}

void DockGrip::show(bool on) {
  if (on == fShown) return;
  fShown = on;
  alpha = on ? 1 : 0;
  if (!on) { fNear = false; fShow.aim(0, 0); fShow.end(); }
  invalidate();
}

void DockGrip::setNear(bool on) {
  on = on && fShown;
  if (on == fNear) return;
  fNear = on;
  if (fShow.aim(on ? 1.f : 0.f, on ? 0.14 : 0.22)) {
    if (Tween::instant) fShow.end(); else animate();
  }
  invalidate();
}

bool DockGrip::tick(double now) {
  fNow = now;
  const bool run = fShow.step(now);
  invalidate();
  return run;
}

SkRect DockGrip::gripRect() const {
  const SkRect w = winRect();
  const float s = winScale();
  return open() ? SkRect::MakeLTRB(w.right() - kTab * s, w.top(), w.right(), w.bottom()) : SkRect::MakeXYWH(w.left(), w.top(), kLine * s, w.height());
}

void DockGrip::covers(std::vector<SkRRect>& out) const {
  if (!fShown) return;
  const SkRect w = winRect(), g = gripRect();
  const float s = winScale();
  out.push_back(SkRRect::MakeRect(open() ? g : SkRect::MakeXYWH(w.left() + s, w.top() + 2 * s, 3 * s, w.height() - 4 * s)));
  if (fShow.at(fNow) > 0.5f) out.push_back(SkRRect::MakeRectXY(open() ? w : SkRect::MakeLTRB(w.left() + (kLine + 4) * s, w.top() + 9 * s, w.right(), w.bottom() - 9 * s), 6 * s, 6 * s));
}

void DockGrip::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const bool flat = x.th.flat;
  const float t = smooth(fShow.at(fNow)), q = ctlCorner(6);
  const SkColor face = flat ? (hovered() ? mix(x.th.strip, SK_ColorWHITE, 0.94f) : x.th.strip) : pageC(hovered() ? 0xff3a3c46 : 0xff30313a);
  const SkColor ink = flat ? x.th.ink : pageC(0xffdcdee6), quiet = flat ? x.th.lab : pageC(0xffa3a7b3);
  SkPaint e = lineP(flat ? x.th.line : SkColorSetARGB(130, 0, 0, 0), 1);  // it lies over loops and clips: one line around it
  e.setAntiAlias(true);
  const SkFont f = x.text.inter(flat ? 400 : 600, 10.5f);
  auto arrow = [&](float cx, int dir, SkColor col) {  // dir -1: back into the edge, 1: out of it
    SkPaint p = lineP(col, 1.5f);
    p.setAntiAlias(true);
    p.setStrokeCap(SkPaint::kRound_Cap);
    p.setStrokeJoin(SkPaint::kRound_Join);
    const SkPoint pts[3] = {{cx - dir * 1.6f, b.centerY() - 3.4f}, {cx + dir * 1.6f, b.centerY()}, {cx - dir * 1.6f, b.centerY() + 3.4f}};
    c->drawPath(SkPath::Polygon({pts, 3}, false), p);
  };
  if (open()) {  // a tab on the dock's right edge; the pointer on it brings its word
    const float w = kTab + (kW - 1 - kTab) * t;
    const SkRect r = SkRect::MakeLTRB(b.right() - w, b.top(), b.right() + (flat ? 0 : q), b.bottom());
    c->save();
    c->clipRect(b);
    c->drawRRect(SkRRect::MakeRectXY(r, q, q), fillP(face));
    c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), std::max(0.f, q - 0.5f), std::max(0.f, q - 0.5f)), e);
    arrow(r.left() + kTab / 2 + 2 * t, -1, mix(ink, quiet, t));
    if (t > 0.05f) {
      c->clipRect(SkRect::MakeLTRB(r.left(), r.top(), b.right() - 3, r.bottom()));
      utf8::draw(c, "Close dock", r.left() + kTab + 5, b.centerY() + 3.8f, f, fillP(withAlpha(ink, t)));
    }
    c->restore();
    return;
  }
  // the thin grip on the line of the song start
  if (!flat) c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(0.5f, 2, 4, b.height() - 4), 2, 2), fillP(SkColorSetARGB(150, 0, 0, 0)));
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(1, 2.5f, 3, b.height() - 5), markCorner(1.5f), markCorner(1.5f)),
               fillP(fNear ? x.th.accent : flat ? x.th.mut : pageC(0xff7d818d)));
  if (t <= 0.02f) return;
  // by it: a small Dock button (a solid face; it lies over the clips)
  c->saveLayerAlphaf(nullptr, t);
  const SkRect r = SkRect::MakeLTRB(kLine + 4 - 4 * (1 - t), 9, b.right() - 4 * (1 - t), b.bottom() - 9);
  c->drawRRect(SkRRect::MakeRectXY(r, q, q), fillP(face));
  c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), std::max(0.f, q - 0.5f), std::max(0.f, q - 0.5f)), e);
  if (fIcon) drawIcon(c, *fIcon, SkRect::MakeXYWH(r.left() + 7, r.centerY() - 7, 14, 14), ink);
  utf8::draw(c, "Dock", r.left() + 26, r.centerY() + 3.8f, f, fillP(ink));
  arrow(r.right() - 9, 1, quiet);
  c->restore();
}

bool DockGrip::pointer(const PointerEvent& e, SkPoint p) {
  const float wx = winRect().left() + p.x() * winScale();  // the grip goes with the dock while it is dragged
  if (e.kind == PointerEvent::Down && e.button == 0) { fDown = true; fDrag = false; fDownX = wx; return true; }
  if (e.kind == PointerEvent::Move && fDown) {
    if (!fDrag && onDrag && std::fabs(wx - fDownX) > 4) { fDrag = true; onDrag(0, 0); }
    if (fDrag) onDrag(1, wx - fDownX);
    return true;
  }
  if (e.kind == PointerEvent::Up && fDown) {
    const bool drag = fDrag;
    fDown = fDrag = false;
    if (drag) onDrag(2, wx - fDownX);
    else if (bounds().makeOutset(3, 3).contains(p.x(), p.y()) && onClick) onClick();
    return true;
  }
  return false;
}

}  // namespace fn::ui
