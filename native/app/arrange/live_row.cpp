// See live_row.h. Everything stands still but the line of the playing part: that is an overlay, and it moves only when it
// lands on another pixel. The row is painted again when a part, a round or a name changes, never on a clock of its own.
#include "arrange/live_row.h"
#include "core/ui/materials.h"

#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/sections.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"

namespace fn::ui {

std::string cutTo(const Ctx& x, std::string s, float size, float room) {
  if (room <= 0) return {};
  if (textW(x, s, size) <= room) return s;
  while (!s.empty()) {
    utf8::pop(s);
    while (!s.empty() && s.back() == ' ') s.pop_back();
    if (!s.empty() && textW(x, s + "…", size) <= room) return s + "…";
  }
  return s;
}
SkPaint partDashes(SkColor col, float w) {
  SkPaint p = lineP(col, w);
  p.setAntiAlias(true);
  static const SkScalar on[2] = {4, 3};
  p.setPathEffect(SkDashPathEffect::Make(SkSpan<const SkScalar>(on, 2), 0));
  return p;
}

namespace {

SkColor ground(const Theme& th) { return th.lk ? th.lkRuler : shaded(pageC(ArrRuler::kBarTop)); }
// the row slides out from under the bar above it: what stands in it keeps to its lower edge
float topOf(const View* v) { return v->bounds().height() - LiveRow::kH + (LiveRow::kH - LiveRow::kButtonH) / 2; }
SkColor quiet(const Theme& th) { return th.mut; }

}  // namespace

// ============================================================================================ the parts

void LiveRow::sync() {
  fIds.clear();
  if (song::Song* S = fS->song()) {
    S->nameParts();
    for (int i : S->partOrder()) fIds.push_back(S->sections[(size_t)i].id);
  }
  fX = std::clamp(fX, 0.f, bounds().width() > kLeast ? most() : 0.f);
  const std::string& now = fS->livePlay().part();
  if (now != fPlaying && bounds().width() > kLeast) {  // (before it is laid out there is nothing to bring into sight)
    fPlaying = now;
    for (int n = 0; n < count(); ++n) if (fIds[(size_t)n] == now) reveal(n);
  }
  invalidate();
}

float LiveRow::buttonW() const {
  const float room = (recRect().isEmpty() ? endX() : bounds().width() - kPad - kRec - kGap - (nextRect().isEmpty() ? 0 : kNext + kGap)) - kPlus - kGap - kPad;
  return fIds.empty() ? 0 : std::floor(std::clamp(room / (float)fIds.size() - kGap, kLeast, kMost));
}
float LiveRow::most() const {
  const float end = endX() - kPlus - kGap;
  return std::max(0.f, kPad + (float)count() * (buttonW() + kGap) - end);
}
SkRect LiveRow::partRect(int n) const {
  const float w = buttonW();
  return SkRect::MakeXYWH(kPad + (float)n * (w + kGap) - fX, topOf(this), w, kButtonH);
}
SkRect LiveRow::recRect() const {
  if (!fS->hasCmd || !fS->hasCmd("live.record")) return SkRect::MakeEmpty();
  const float w = kRec + (fS->liveRec.take ? kTime : 0.f);
  return SkRect::MakeXYWH(bounds().width() - kPad - w, topOf(this), w, kButtonH);
}
SkRect LiveRow::nextRect() const {
  if (fS->liveNext.name.empty()) return SkRect::MakeEmpty();
  const SkRect rec = recRect();
  return SkRect::MakeXYWH((rec.isEmpty() ? bounds().width() - kPad : rec.left() - kGap) - kNext, topOf(this), kNext, kButtonH);
}
float LiveRow::endX() const {
  const SkRect next = nextRect(), rec = recRect();
  return !next.isEmpty() ? next.left() - kGap : !rec.isEmpty() ? rec.left() - kGap : bounds().width() - kPad;
}
// after the last part, and in sight when the row is longer than its room
SkRect LiveRow::plusRect() const {
  const float end = endX() - kPlus;
  return SkRect::MakeXYWH(std::min(end, kPad + (float)count() * (buttonW() + kGap) - fX), topOf(this), kPlus, kButtonH);
}
void LiveRow::reveal(int n) {
  const float w = buttonW(), a = (float)n * (w + kGap), end = plusRect().left() - kPad;
  if (a < fX) fX = a;
  else if (a + w + kGap > fX + end) fX = std::min(most(), a + w + kGap - end);
}

std::string LiveRow::under(int n) const {
  const song::Song* S = fS->song();
  const int i = S && n >= 0 && n < count() ? S->partById(fIds[(size_t)n]) : -1;
  return i < 0 ? std::string() : partSays(fS, S->sections[(size_t)i]);
}

std::string partSays(ArrangeScreen* fS, const song::Section& s) {
  const song::Song* S = fS->song();
  const song::LivePlay& L = fS->livePlay();
  if (L.waiting() == s.id) {
    const std::string w = L.when();
    return w == "beat" ? "next beat" : w == "end" ? "when this part ends" : w == "now" ? "now" : "next bar";
  }
  const double bars = s.len / std::max(0.25, S->sigs.pos(s.start + 1e-6).len);
  char t[48];
  if (std::fabs(bars - std::round(bars)) < 0.01) std::snprintf(t, sizeof t, "%d %s", (int)std::lround(bars), std::lround(bars) == 1 ? "bar" : "bars");
  else std::snprintf(t, sizeof t, "%.1f bars", bars);
  std::string r = t;
  if (s.times > 0) {
    if (L.on() && fS->playing() && L.part() == s.id && s.times > 1) std::snprintf(t, sizeof t, ", %d of %d", std::clamp(L.now().pass, 1, s.times), s.times);
    else std::snprintf(t, sizeof t, ", %d×", s.times);
    r += t;
    if (s.thenStop) r += ", then stop";
  }
  return r;
}

void LiveRow::drawLayers(SkCanvas* c, const Ctx& x, const SkRect& r, int layers) {
  const std::string n = std::to_string(layers);
  const float w = textW(x, n, 10);
  c->drawCircle(r.right() - 9 - w - 6, r.top() + 11, 3, fillP(calmC(x.th.rec)));
  textAt(c, x, n, r.right() - 7 - w, r.top() + 14.5f, 10, x.th.ink);
}

void LiveRow::paint(SkCanvas* c, const Ctx& x) {
  useOverlay();
  const Theme& th = x.th;
  const SkRect b = area();
  c->clipRect(b);
  c->drawRect(b, fillP(ground(th)));
  c->drawRect(SkRect::MakeLTRB(b.left(), b.bottom() - 1, b.right(), b.bottom()), fillP(th.lk ? th.lkSep : th.line));
  song::Song* S = fS->song();
  if (!S) return;
  const song::LivePlay& L = fS->livePlay();
  const float r = ctlCorner(5);
  const SkRect plus = plusRect(), rec = recRect();
  c->save();
  const float seen = plus.left() - kGap;  // the row scrolls behind the plus; a part half behind an edge keeps its words where they can be read
  c->clipRect(SkRect::MakeLTRB(0, 0, seen + 1, b.bottom()));
  for (int n = 0; n < count(); ++n) {
    const SkRect q = partRect(n);
    if (q.right() < 0 || q.left() > plus.left()) continue;
    const int i = S->partById(fIds[(size_t)n]);
    if (i < 0) continue;
    const song::Section& s = S->sections[(size_t)i];
    const bool now = L.part() == s.id, wait = L.waiting() == s.id;
    const SkColor face = th.strip;
    SkColor f = mix(s.color, face, now ? 0.30f : 0.12f);
    if (fHot == n) f = shade(f, th.light ? -0.05f : 0.08f);
    c->drawRRect(SkRRect::MakeRectXY(q, r, r), fillP(f));
    c->save();
    c->clipRRect(SkRRect::MakeRectXY(q, r, r), true);
    c->drawRect(SkRect::MakeXYWH(q.left(), q.top(), 3, q.height()), fillP(s.color));
    const float left = std::max(q.left() + 10, 6.f), end = std::min(q.right() - 6, seen - 4);
    float right = end - 1;
    if (n < 9) {  // its key
      const std::string k = std::to_string(n + 1);
      const float kw = textW(x, k, 10);
      const bool dots = now && fS->liveRec.layers;
      if (!dots) { if (right - kw >= left) textAt(c, x, k, right - kw, q.top() + 14, 10, th.lab); right -= kw + 5; }
      else right -= 24;
    }
    if (right - left > 24) textAt(c, x, cutTo(x, s.name, 12, right - left), left, q.top() + 14.5f, 12, th.ink, false, now);
    if (end - left > 24) textAt(c, x, cutTo(x, under(n), 10, end - left), left, q.top() + 27, 10, wait ? th.accent : now ? th.ink : th.lab);
    c->restore();
    if (now) {
      SkPaint e = lineP(loopCol(), 1.5f);
      e.setAntiAlias(true);
      c->drawRRect(SkRRect::MakeRectXY(q.makeInset(0.75f, 0.75f), r, r), e);
    } else if (wait) c->drawRRect(SkRRect::MakeRectXY(q.makeInset(0.75f, 0.75f), r, r), partDashes(th.accent, 1.5f));
    else if (s.side) c->drawRRect(SkRRect::MakeRectXY(q.makeInset(0.5f, 0.5f), r, r), partDashes(withAlpha(th.ink, 0.45f), 1));
    if (now && fS->liveRec.layers) drawLayers(c, x, q, fS->liveRec.layerCount);
  }
  c->restore();
  if (count() == 0) {
    const std::string say = "No parts yet. Plus makes an empty one; or mark the parts of your song under the ruler";
    textAt(c, x, cutTo(x, say, 12, endX() - plus.right() - 12), plus.right() + 10, plus.centerY() + 4, 12, quiet(th));
  }
  {  // a new part
    c->drawRRect(SkRRect::MakeRectXY(plus, r, r), fillP(fHot == -2 ? shade(th.strip, 0.08f) : th.strip));
    const float cx = std::round(plus.centerX()), cy = std::round(plus.centerY());
    c->drawRect(SkRect::MakeXYWH(cx - 5, cy - 0.75f, 10, 1.5f), fillP(th.ink));
    c->drawRect(SkRect::MakeXYWH(cx - 0.75f, cy - 5, 1.5f, 10), fillP(th.ink));
  }
  if (const SkRect q = nextRect(); !q.isEmpty()) {  // the next song of the set
    const ArrangeScreen::LiveNext& N = fS->liveNext;
    c->drawRRect(SkRRect::MakeRectXY(q, r, r), fillP(fHot == -4 ? shade(th.strip, 0.08f) : th.strip));
    if (N.waits) c->drawRRect(SkRRect::MakeRectXY(q.makeInset(0.75f, 0.75f), r, r), partDashes(th.accent, 1.5f));
    playArrow(c, {q.right() - 11, q.centerY()}, 4, N.waits ? th.accent : N.ready ? th.ink : withAlpha(th.ink, 0.4f));
    textAt(c, x, cutTo(x, N.name, 12, q.width() - 32), q.left() + 9, q.top() + 14.5f, 12, th.ink);
    textAt(c, x, cutTo(x, N.words, 10, q.width() - 32), q.left() + 9, q.top() + 27, 10, N.waits ? th.accent : th.lab);
  }
  if (!rec.isEmpty()) {
    const bool on = fS->liveRec.take;
    c->drawRRect(SkRRect::MakeRectXY(rec, r, r), fillP(on ? withAlpha(th.rec, 0.22f) : fHot == -3 ? shade(th.strip, 0.08f) : th.strip));
    c->drawCircle(rec.left() + kRec / 2, rec.centerY(), 5.5f, fillP(calmC(x.th.rec)));
    if (on) {
      const int s = std::max(0, (int)fS->liveRec.seconds);
      char t[24];
      std::snprintf(t, sizeof t, "%d:%02d", s / 60, s % 60);
      textAt(c, x, t, rec.left() + kRec, rec.centerY() + 4.5f, 12, th.ink, true);
    }
  }
}

SkRect LiveRow::overlayArea() const {
  const std::string& now = fS->livePlay().part();
  for (int n = 0; n < count(); ++n)
    if (fIds[(size_t)n] == now) {
      SkRect q = partRect(n);
      return q.intersect(SkRect::MakeLTRB(0, 0, std::max(0.f, plusRect().left() - kGap + 1), bounds().height())) ? q : SkRect::MakeEmpty();
    }
  return SkRect::MakeEmpty();
}

void LiveRow::paintOverlay(SkCanvas* c, const Ctx&) {
  const song::LivePlay& L = fS->livePlay();
  const double a = L.partStart(), z = L.partEnd();
  if (!L.on() || L.part().empty() || z <= a) return;
  for (int n = 0; n < count(); ++n) {
    if (fIds[(size_t)n] != L.part()) continue;
    const SkRect q = partRect(n).makeInset(3, 0), in = overlayArea();
    if (in.isEmpty()) return;
    const float to = LinePos::snap(this, q.left() + float(std::clamp((fS->beatNow() - a) / (z - a), 0.0, 1.0)) * q.width());
    c->save();
    c->clipRect(in);
    c->drawRect(SkRect::MakeLTRB(q.left(), q.bottom() - 4, to, q.bottom() - 2), fillP(loopCol()));
    c->restore();
  }
}

void LiveRow::beatTo(double beat) {
  const song::LivePlay& L = fS->livePlay();
  const double a = L.partStart(), z = L.partEnd();
  if (z > a && !L.part().empty() && fLine.moved(this, std::clamp((beat - a) / (z - a), 0.0, 1.0) * buttonW(), 0, buttonW())) overlayMoved();
  if (L.now().pass != fRound) {  // "2 of 4"
    fRound = L.now().pass;
    for (int n = 0; n < count(); ++n) if (fIds[(size_t)n] == L.part()) invalidate(partRect(n));
  }
  if (const int s = fS->liveRec.take ? (int)fS->liveRec.seconds : -1; s != fSecond) { fSecond = s; if (!recRect().isEmpty()) invalidate(recRect()); }
}

int LiveRow::partAt(SkPoint p) const {
  if (p.x() >= plusRect().left() - kGap) return -1;
  for (int n = 0; n < count(); ++n) if (partRect(n).contains(p.x(), p.y())) return n;
  return -1;
}

void LiveRow::setHot(int h) {
  if (h == fHot) return;
  fHot = h;
  tip = h == -2 ? "A new empty part beside the song, or a copy of the one that plays. Only Live plays the parts beside the song"
        : h == -4 ? "The next song of the set: it takes over like a part. Click again: it does not. Shift+N. Right-click: the set list"
        : h == -3 ? "Record what you play in Live as a new song" : "";
  invalidate();
}

void LiveRow::hoverChanged() {
  View::hoverChanged();
  if (!hovered()) setHot(-1);
}

std::string LiveRow::hintAt(SkPoint p) const {
  const song::Song* S = fS->song();
  const int n = partAt(p), i = S && n >= 0 ? S->partById(fIds[(size_t)n]) : -1;
  if (i < 0) return {};
  const song::Section& s = S->sections[(size_t)i];
  std::string r = "Click: play " + s.name;
  if (n < 9) r += " (key " + std::to_string(n + 1) + ")";
  if (fS->livePlay().waiting() == s.id) r = "Click: don't take over";
  else if (fS->livePlay().part() == s.id) r = "This part goes round";
  if (s.side) r += " · Drag down: into the song";
  return r + " · Right-click: how often it plays, name, colour, length";
}

// a part beside the song, carried down: the line over the tracks shows where it goes in
void LiveRow::dragTo(SkPoint p, bool drop) {
  song::Song* S = fS->song();
  const SkRect w = winRect(), t = fS->timeline()->winRect();
  const float sc = winScale(), wx = w.left() + p.x() * sc, wy = w.top() + p.y() * sc;
  const bool in = S && wy > w.bottom() && wy < t.bottom() && wx >= t.left() && wx < t.right();
  const ArrView& v = fS->view();
  const float to = in ? (float)fS->barNear(std::max(0.0, v.x0 + (wx - t.left()) / sc / v.ppb)) : -1;
  if (to != fTo) {
    fTo = to;
    fS->dropBeat = to;
    fS->timeline()->invalidate();
    if (fS->sectionRow) fS->sectionRow->invalidate();
  }
  if (!drop) return;
  fTo = -1;
  fS->dropBeat = -1;
  fS->timeline()->invalidate();
  const int i = S && in && fPress >= 0 && fPress < count() ? S->partById(fIds[(size_t)fPress]) : -1;
  if (i < 0) return;
  const std::string name = S->sections[(size_t)i].name;
  if (!S->sideIntoSong(i, to)) return;
  fS->edited(true);
  fS->hNotify("\"" + name + "\" is in the song now, at bar " + std::to_string(S->sigs.pos(to + 1e-6).bar + 1), 1);
}

bool LiveRow::pointer(const PointerEvent& e, SkPoint p) {
  song::Song* S = fS->song();
  if (!S) return true;
  const bool mine = window() && window()->captured() == this;
  if (e.kind == PointerEvent::Move) {
    if (mine && fPress >= 0) {
      if (!fDrags && std::hypot(p.x() - fP0.x(), p.y() - fP0.y()) > 4) fDrags = true;
      if (fDrags) dragTo(p, false);
      return true;
    }
    const int n = partAt(p);
    setHot(n >= 0 ? n : plusRect().contains(p.x(), p.y()) ? -2 : recRect().contains(p.x(), p.y()) ? -3 : nextRect().contains(p.x(), p.y()) ? -4 : -1);
    return false;
  }
  if (e.kind == PointerEvent::Leave) { setHot(-1); return false; }
  const SkPoint at{winRect().left() + p.x() * winScale(), winRect().top() + p.y() * winScale()};
  if (e.kind == PointerEvent::Down) {
    fPress = -1;
    fDrags = false;
    const int n = partAt(p);
    if (n < 0) {
      const SkRect q = plusRect();
      if (q.contains(p.x(), p.y())) fS->newPartMenu({winRect().left() + q.left() * winScale(), winRect().top() + q.bottom() * winScale() + 2});
      else if (nextRect().contains(p.x(), p.y())) { if (fS->runCmd && e.clicks < 2) fS->runCmd(e.button == 1 ? "set.list" : "set.next"); }
      else if (e.button == 0 && recRect().contains(p.x(), p.y())) { if (fS->runCmd) fS->runCmd("live.record"); }
      else if (e.button == 1) fS->liveMenu(at);
      return true;
    }
    const int i = S->partById(fIds[(size_t)n]);
    if (i < 0) return true;
    if (e.button == 1) { fS->partMenu(i, at); return true; }
    if (e.button != 0 || e.clicks > 1) return true;  // the second press of a double-click would take the first one back
    // a part of the song answers the press itself: on a stage every moment counts. One beside the song may be dragged away
    if (S->sections[(size_t)i].side) { fPress = n; fP0 = p; }
    else fS->livePlay().launch(fIds[(size_t)n], fS->beatNow());
    return true;
  }
  if (e.kind == PointerEvent::Up && fPress >= 0) {
    const int n = fPress;
    if (fDrags) dragTo(p, true);
    else if (n < count()) fS->livePlay().launch(fIds[(size_t)n], fS->beatNow());
    fPress = -1;
    fDrags = false;
    return true;
  }
  return true;
}

bool LiveRow::scroll(const ScrollEvent& e, SkPoint) {
  const float d = std::fabs(e.dx) > std::fabs(e.dy) ? e.dx : e.dy, to = std::clamp(fX - d, 0.f, most());
  if (to != fX) { fX = to; invalidate(); }
  return true;
}

// ============================================================================================ the word at its left

void LiveCell::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const float cy = topOf(this) + LiveRow::kButtonH / 2, w = bounds().width();
  textAt(c, x, "Live", 10, cy + 4.5f, 12, quiet(th));
  const std::string when = fS->livePlay().when(), say = when == "beat" ? "Next beat" : when == "end" ? "End of the part" : when == "now" ? "At once" : "Next bar";
  const SkColor ink = hovered() ? th.ink : quiet(th);
  const float tw = textW(x, say, 12), cx = w - 14;
  textAt(c, x, say, cx - 9 - tw, cy + 4.5f, 12, ink);
  SkPath v;
  v.moveTo(cx - 3.5f, cy - 1.5f);
  v.lineTo(cx, cy + 2);
  v.lineTo(cx + 3.5f, cy - 1.5f);
  SkPaint p = lineP(ink, 1.3f);
  p.setAntiAlias(true);
  c->drawPath(v, p);
}

bool LiveCell::pointer(const PointerEvent& e, SkPoint) {
  if (e.kind == PointerEvent::Down) fS->liveMenu({winRect().left() + 6, winRect().bottom()});
  return e.kind == PointerEvent::Down;
}

// ============================================================================================ hold

SkRect HoldCol::holdRect(int t) const {
  const song::Song* S = fS->song();
  if (!S || !fS->liveShown() || t < 0 || t >= (int)S->tracks.size() || !fS->rowShown(t)) return SkRect::MakeEmpty();
  const song::Track& k = S->tracks[(size_t)t];
  if (k.bus && !k.group) return SkRect::MakeEmpty();  // a return plays what reaches it
  const float top = fS->rowTop(t) - fS->view().y0 + fS->rowsTop(), h = fS->rowHeight(t);  // as high as the track's card: easy to hit on a stage
  if (h < 14) return SkRect::MakeEmpty();
  const float room = bounds().width() - ArrangeScreen::kHeadGap;
  if (room < 12) return SkRect::MakeEmpty();
  return SkRect::MakeXYWH(ArrangeScreen::kHeadGap, top + 1, room - 4, h - 2);
}

int HoldCol::trackAt(SkPoint p) const {
  const song::Song* S = fS->song();
  if (!S || p.y() < fS->liveRowH()) return -1;
  for (int t = 0; t < (int)S->tracks.size(); ++t) if (holdRect(t).contains(p.x(), p.y())) return t;
  return -1;
}

void HoldCol::covers(std::vector<SkRRect>& out) const {
  const song::Song* S = fS->song();
  if (!S || !fS->liveShown()) return;
  const SkRect w = winRect();
  const float s = winScale();
  for (int t = 0; t < (int)S->tracks.size(); ++t) {
    SkRect q = holdRect(t);
    if (q.isEmpty() || !q.intersect(SkRect::MakeLTRB(0, fS->liveRowH(), bounds().width(), bounds().height()))) continue;
    out.push_back(SkRRect::MakeRectXY(SkRect::MakeXYWH(w.left() + q.left() * s, w.top() + q.top() * s, q.width() * s, q.height() * s), ctlCorner(5) * s, ctlCorner(5) * s));
  }
}

void HoldCol::paint(SkCanvas* c, const Ctx& x) {
  const song::Song* S = fS->song();
  Lit lit(this, c, x);
  if (!S || !fS->liveShown()) { lit.ready(); return; }
  const Theme& th = x.th;
  const song::LivePlay& L = fS->livePlay();
  const SkRect seen = SkRect::MakeLTRB(0, fS->liveRowH(), bounds().width(), bounds().height());
  c->clipRect(seen);
  const float r = ctlCorner(5);
  for (int t = 0; t < (int)S->tracks.size(); ++t)  // the tracks that are held are lit
    if (L.held(S->tracks[(size_t)t].id)) if (SkRect q = holdRect(t); !q.isEmpty() && q.intersect(seen)) lit.lamp(q, th.accentFill);
  lit.ready();
  for (int t = 0; t < (int)S->tracks.size(); ++t) {
    const SkRect q = holdRect(t);
    if (q.isEmpty() || q.bottom() < fS->liveRowH() || q.top() > bounds().height()) continue;
    const bool on = fS->livePlay().held(S->tracks[(size_t)t].id);
    SkColor f = on ? litColor(th, th.accentFill) : th.strip;
    if (fHot == t) f = shade(f, th.light ? -0.05f : 0.08f);
    c->drawRRect(SkRRect::MakeRectXY(q, r, r), fillP(f));
    lit.edge(q, r, on);
    const SkColor ink = on ? inkOn(f) : th.lab;
    const int i = on ? S->partById(L.heldPart(S->tracks[(size_t)t].id)) : -1;
    const bool two = i >= 0 && q.height() >= 32;  // which part it stays in, where there is room
    c->save();
    c->clipRect(q);
    const std::string word = cutTo(x, on ? "Held" : "Hold", 11, q.width() - 4);
    textAt(c, x, word, std::round(q.centerX() - textW(x, word, 11) / 2), q.centerY() + (two ? -2.f : 4.f), 11, ink);
    if (two) {
      const std::string part = cutTo(x, S->sections[(size_t)i].name, 9.5f, q.width() - 6);
      textAt(c, x, part, std::round(q.centerX() - textW(x, part, 9.5f) / 2), q.centerY() + 10, 9.5f, ink);
    }
    c->restore();
  }
}

bool HoldCol::pointer(const PointerEvent& e, SkPoint p) {
  const int t = trackAt(p);
  if (e.kind == PointerEvent::Move) {
    if (t != fHot) { fHot = t; invalidate(); }
    return false;
  }
  if (e.kind != PointerEvent::Down || t < 0) return e.kind == PointerEvent::Down;
  const std::string id = fS->song()->tracks[(size_t)t].id;
  if (e.button == 0) fS->livePlay().hold(id, !fS->livePlay().held(id));
  else if (e.button == 1) fS->liveMenu({winRect().left() + p.x() * winScale(), winRect().top() + p.y() * winScale()});
  return true;
}

bool HoldCol::scroll(const ScrollEvent& e, SkPoint p) { return fS->headers()->scroll(e, p); }

void HoldCol::hoverChanged() {
  View::hoverChanged();
  if (!hovered() && fHot >= 0) { fHot = -1; invalidate(); }
}

std::string HoldCol::hintAt(SkPoint p) const {
  const int t = trackAt(p);
  if (t < 0) return {};
  const song::Track& k = fS->song()->tracks[(size_t)t];
  return fS->livePlay().held(k.id) ? k.name + " stays in its part · Click: go with the others again" : "Click: " + k.name + " stays in this part while the others go on";
}

}  // namespace fn::ui
