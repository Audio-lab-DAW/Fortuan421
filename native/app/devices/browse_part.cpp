// Fortuan Native: what the parts of the Browser are made of (see browse_part.h).
#include "devices/browse_part.h"

#include <algorithm>
#include <cmath>

#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "yoga/Yoga.h"

namespace fn::dev {
using namespace fn::ui;

namespace {
SkPaint fillP(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
SkPaint lineP(SkColor c, float w) { SkPaint p = fillP(c); p.setStyle(SkPaint::kStroke_Style); p.setStrokeWidth(w); return p; }
void band(SkCanvas* c, const Theme& t, const SkRect& r) { c->drawRect(r, fillP(t.flat ? t.strip : withAlpha(t.ink, 0.06f))); }
}  // namespace

void drawFoldArrow(SkCanvas* c, SkPoint o, bool open, SkColor col) {
  SkPathBuilder b;
  if (open) b.moveTo(o.x() - 3.5f, o.y() - 1.7f).lineTo(o.x(), o.y() + 1.8f).lineTo(o.x() + 3.5f, o.y() - 1.7f);
  else b.moveTo(o.x() - 1.7f, o.y() - 3.5f).lineTo(o.x() + 1.8f, o.y()).lineTo(o.x() - 1.7f, o.y() + 3.5f);
  SkPaint p = lineP(col, 1.5f);
  p.setStrokeCap(SkPaint::kRound_Cap);
  p.setStrokeJoin(SkPaint::kRound_Join);
  c->drawPath(b.detach(), p);
}

float drawCount(SkCanvas* c, const Ctx& x, float px, float cy, int n, bool right, bool chosen) {
  const float size = x.th.fs1 - 0.5f;
  TextStyle st;
  st.size = size;
  st.color = browseQuiet(x.th, chosen, x.th.lab);
  st.weight = 500;
  st.maxLines = 1;
  auto t = x.text.layout(std::to_string(n), st, 80);
  const float w = std::ceil(t->getLongestLine()) + 12, h = 15;
  const SkRect b = SkRect::MakeXYWH(right ? px - w : px, std::round(cy - h / 2), w, h);
  c->drawRRect(SkRRect::MakeRectXY(b, h / 2, h / 2), fillP(withAlpha(chosen && x.th.flat ? x.th.onAccent : x.th.ink, chosen ? 0.18f : 0.1f)));
  t->paint(c, b.left() + 6, b.centerY() - t->getHeight() / 2);
  return w;
}

void drawGroupHead(SkCanvas* c, const Ctx& x, const SkRect& r, const std::string& name, int n, bool open, bool hot, SkColor dot) {
  const float cy = r.centerY();
  if (hot) c->drawRect(r, fillP(withAlpha(x.th.ink, 0.04f)));
  drawFoldArrow(c, {r.left() + 11, cy}, open, withAlpha(x.th.ink, hot ? 1.f : 0.8f));
  float tx = r.left() + 20;
  if (dot) {
    c->drawCircle(tx + 4, cy, 3.5f, fillP(dot));
    tx += 13;
  }
  const float w = browseWords(c, x, name, tx, cy, r.right() - tx - (n >= 0 ? 46 : 6), x.th.fs2, x.th.ink, 600);
  if (n >= 0) drawCount(c, x, tx + w + 7, cy, n);
}

// ------------------------------------------------------------------------------------------------- PartHead
PartHead::PartHead(std::function<void()> click) : fClick(std::move(click)) {
  height(kH);
  shrink(0);
  cursor = Cursor::Point;
  tip = "Fold it shut";
}
void PartHead::set(const std::string& name, int n, bool open) {
  if (name == fName && n == fN && open == fOpen) return;
  fName = name;
  fN = n;
  fOpen = open;
  tip = open ? "Fold it shut" : "Fold it open";
  invalidate();
}
void PartHead::setAlone(bool on) {
  if (on == fAlone) return;
  fAlone = on;
  YGNodeStyleSetPositionType(node(), on ? YGPositionTypeAbsolute : YGPositionTypeRelative);
  if (on) width(kArrow); else YGNodeStyleSetWidthAuto(node());
  relayout();
  invalidate();
}
void PartHead::paint(SkCanvas* c, const Ctx& x) {
  if (fAlone) { drawFoldArrow(c, {11, kH / 2}, fOpen, withAlpha(x.th.ink, hovered() ? 1.f : 0.8f)); return; }
  band(c, x.th, bounds());
  drawGroupHead(c, x, bounds(), fName, fN, fOpen, hovered());
}
bool PartHead::pointer(const PointerEvent& e, SkPoint) {
  if (e.kind != PointerEvent::Down || e.button != 0) return false;
  if (fClick) fClick();
  return true;
}

// ------------------------------------------------------------------------------------------------- ListHead
ListHead::ListHead(const TableColumns* t, std::function<void()> fold) {
  height(PartHead::kH);
  shrink(0).alignItems(3);
  fTable = add<TableHead>(t);
  fTable->lead = PartHead::kArrow - 5;
  fTable->setHidden(true);
  fFold = add<PartHead>(std::move(fold));
}
void ListHead::set(const std::string& name, int n, bool open, bool list) {
  const bool table = list && open;
  fTable->setHidden(!table);
  fTable->setCount(n);
  fFold->setAlone(table);
  fFold->set(name, n, open);
}
void ListHead::paint(SkCanvas* c, const Ctx& x) { band(c, x.th, bounds()); }

// ------------------------------------------------------------------------------------------------- BrowsePart
void BrowsePart::hoverWithin(bool in) {
  if (in == fLit) return;
  fLit = in;
  edge();
}
void BrowsePart::edge() {  // only the outline: what is in the part stays as it is
  const SkRect b = bounds();
  invalidate(SkRect::MakeLTRB(0, 0, b.right(), 6));
  invalidate(SkRect::MakeLTRB(0, b.bottom() - 6, b.right(), b.bottom()));
  invalidate(SkRect::MakeLTRB(0, 8, 2, b.bottom() - 8));
  invalidate(SkRect::MakeLTRB(b.right() - 2, 8, b.right(), b.bottom() - 8));
}
void BrowsePart::paintOver(SkCanvas* c, const Ctx& x) {
  if (!fLit) return;
  const float r = ctlCorner(5);
  c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(0.5f, 0.5f), r, r), lineP(withAlpha(x.th.ink, 0.18f), 1));
}

// ------------------------------------------------------------------------------------------------- PathLine
void drawPath(SkCanvas* c, const Ctx& x, const SkRect& r, const std::vector<std::string>& names, int hot, std::vector<SkRect>& boxes) {
  const float W = r.width(), cy = r.centerY();
  const size_t n = names.size();
  boxes.assign(n, SkRect::MakeEmpty());
  std::vector<float> w(n);
  for (size_t i = 0; i < n; ++i) {
    TextStyle st;
    st.size = x.th.fs1;
    st.weight = i + 1 == n ? 600 : 400;
    st.maxLines = 1;
    w[i] = std::clamp(x.text.layout(names[i], st, 400)->getLongestLine() + 2, 10.f, 180.f);  // a one-letter folder still shows its name
  }
  size_t from = n;
  float need = 8;
  while (from > 0 && need + w[from - 1] + 16 <= W - (from > 1 ? 18 : 0)) { need += w[from - 1] + 16; --from; }
  if (from == n && from > 0) --from;
  float px = r.left() + 10;
  if (from > 0) { browseWords(c, x, "\xE2\x80\xA6", px, cy, 14, x.th.fs1, x.th.mut); px += 16; }
  for (size_t i = from; i < n; ++i) {
    const bool last = i + 1 == n, on = (int)i == hot && !last;
    const float room = std::min(w[i], r.right() - px - 4);
    boxes[i] = SkRect::MakeLTRB(px - 4, r.top() + 3, px + room + 4, r.bottom() - 3);
    if (on) c->drawRRect(SkRRect::MakeRectXY(boxes[i], ctlCorner(4), ctlCorner(4)), fillP(x.th.flat ? x.th.strip : withAlpha(x.th.ink, 0.08f)));
    browseWords(c, x, names[i], px, cy, room, x.th.fs1, last || on ? x.th.ink : x.th.mut, last ? 600 : 400);
    px += room + 7;
    if (last) break;
    drawFoldArrow(c, {px, cy}, false, x.th.mut);
    px += 9;
  }
}

void PathLine::set(std::vector<Step> s) {
  fS = std::move(s);
  fHot = -1;
  invalidate();
}
void PathLine::paint(SkCanvas* c, const Ctx& x) {
  std::vector<std::string> n;
  for (auto& s : fS) n.push_back(s.name);
  drawPath(c, x, bounds(), n, fHot >= 0 && !fS[(size_t)fHot].id.empty() ? fHot : -1, fBoxes);
}
bool PathLine::pointer(const PointerEvent& e, SkPoint p) {
  int at = -1;
  for (size_t i = 0; i < fBoxes.size() && i < fS.size(); ++i) if (fBoxes[i].contains(p.x(), p.y())) at = (int)i;
  const bool goes = at >= 0 && at + 1 < (int)fS.size() && !fS[(size_t)at].id.empty();
  if (e.kind == PointerEvent::Move) {
    if (at != fHot) { fHot = at; cursor = goes ? Cursor::Point : Cursor::None; invalidate(); }
    return false;
  }
  if (e.kind != PointerEvent::Down || e.button != 0 || !goes) return false;
  if (onPick) onPick(std::string(fS[(size_t)at].id));
  return true;
}
std::string PathLine::helpAt(SkPoint p, SkRect*) const {
  for (size_t i = 0; i + 1 < fBoxes.size() && i + 1 < fS.size(); ++i) if (!fS[i].id.empty() && fBoxes[i].contains(p.x(), p.y())) return "Click goes back to " + fS[i].name;
  return "Where you are";
}
std::string PathLine::describe() const {
  std::string s = "path";
  for (auto& p : fS) s += " / " + p.name;
  return s;
}

}  // namespace fn::dev
