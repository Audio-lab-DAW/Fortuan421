// Fortuan Native: the handles of the Marquee (arrange/range_box.h).
#include "arrange/range_box.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/lane_hand.h"
#include "clips/clips.h"
#include "core/ui/anim.h"
#include "include/core/SkPath.h"
#include "include/core/SkPathBuilder.h"
#include "include/effects/SkDashPathEffect.h"
#include "yoga/Yoga.h"

namespace fn::ui {
using song::RangeShape;

namespace {
constexpr float kKnob = 4.5f;        // half a handle: 9 points
constexpr float kDash = 6, kGap = 5;  // the walking line
constexpr int kSteps = 11;           // its pattern in steps of one point
constexpr double kStep = 0.1, kWalks = 30;  // seconds: one step, and how long it walks after the last thing one did
SkPaint dashed(SkColor c, float w, float phase) {
  SkPaint p = lineP(c, w);
  p.setAntiAlias(true);
  const SkScalar on[] = {kDash, kGap};
  p.setPathEffect(SkDashPathEffect::Make({on, 2}, phase));
  return p;
}
SkPath rectPath(const SkRect& r) {
  const SkPoint q[4] = {{r.left(), r.top()}, {r.right(), r.top()}, {r.right(), r.bottom()}, {r.left(), r.bottom()}};
  return SkPath::Polygon({q, 4}, true);
}
SkColor inkOnBlue() { return SK_ColorWHITE; }
}  // namespace

RangeBox::RangeBox(ArrangeScreen* s) : fS(s) {
  outset = 0;
  fTip = add<RangeTip>(s, this);
  fTip->setHidden(true);
}
RangeBox::~RangeBox() = default;

// ================================================================================================ the box as it lies there

bool RangeBox::curvesOnly() const {
  if (!fS->range.on()) return false;
  const auto rows = fS->rangeRows();
  return !rows.empty() && std::all_of(rows.begin(), rows.end(), [&](const ArrangeScreen::RowRef& w) { return w.lane >= 0; });
}

bool RangeBox::rest(Rest& R) const {
  if (!fS->song() || !fS->range.on() || !fS->more.empty() || fS->rangeNarrow()) return false;
  const ArrTimeline* T = fS->timeline();
  float unit = 0;
  if (T->hand().boxSpan(R.r, unit, R.lo, R.hi)) {  // one curve: the box lies around it
    R.lane = true;
    if (const size_t bar = fS->range.top.find('|'); fPick.on() && !fPick.dots.empty()) {  // around what the Lasso took of it
      const int t = fS->song()->trackIndex(fS->range.top.substr(0, bar));
      const std::string key = fS->range.top.substr(bar + 1);
      const auto& [pid, idx] = *fPick.dots.begin();
      const auto it = fS->song()->pauto.find(pid);
      if (t >= 0 && it != fS->song()->pauto.end()) {
        double lo = 1, hi = 0;
        for (int i : idx) if (i < (int)it->second.size()) { lo = std::min(lo, it->second[(size_t)i].v); hi = std::max(hi, it->second[(size_t)i].v); }
        const auto& L = fS->song()->tracks[(size_t)t].lanes;
        for (int l = 0; l < (int)L.size() && lo <= hi; ++l) {
          if (L[(size_t)l].key != key) continue;
          const float top = fS->laneTop(t, l) - fS->view().y0, h = fS->view().laneH;
          R.lo = lo;
          R.hi = hi;
          R.r.fTop = std::max(top + 1.5f, LaneHand::yOf(hi, top, h, true) - 7);
          R.r.fBottom = std::min(top + h - 1.5f, LaneHand::yOf(lo, top, h, true) + 7);
        }
      }
    }
    R.unit = unit * float(song::flatPiece(R.lo, R.hi) ? 1 : R.hi - R.lo);
    return true;
  }
  R = Rest();
  R.r = fS->rangeRect();
  const SkRect a = T->area();
  R.r.fTop = std::max(R.r.top(), a.top() + 5);  // taller than the window: the handles stand at its edges
  R.r.fBottom = std::min(R.r.bottom(), a.bottom() - 5);
  if (R.r.height() < 16) return false;
  R.unit = std::max(24.f, R.r.height());
  return true;
}

bool RangeBox::shown() const {
  Rest R;
  return rest(R) && (fOn || R.lane) && R.r.width() >= 24;
}

void RangeBox::corners(SkPoint q[4]) const {
  Rest R = fRest;
  if (!fPart) rest(R);
  const auto x = [&](double b) { return float((b - fS->view().x0) * fS->view().ppb); };
  const float x0 = x(fS->range.a), x1 = x(fS->range.b);
  if (!fPart || fPart == Inside) {
    const float d = fPart ? float(fShape.up - fShape0.up) * R.unit : 0;
    q[0] = {x0, R.r.top() - d}; q[1] = {x1, R.r.top() - d}; q[2] = {x1, R.r.bottom() - d}; q[3] = {x0, R.r.bottom() - d};
    return;
  }
  const float ppb = (float)fS->view().ppb, t = float(fShape.leanT - fShape0.leanT) * ppb, b = float(fShape.leanB - fShape0.leanB) * ppb;
  auto dy = [&](double u, bool top) { return float(top ? fShape.top(u) - fShape0.top(u) : fShape.bottom(u) - fShape0.bottom(u)) * R.unit; };
  q[0] = {x0 + t, R.r.top() - dy(0, true)};
  q[1] = {x1 + t, R.r.top() - dy(1, true)};
  q[2] = {x1 + b, R.r.bottom() - dy(1, false)};
  q[3] = {x0 + b, R.r.bottom() - dy(0, false)};
}

SkPoint RangeBox::middle() const {
  SkPoint q[4];
  corners(q);
  SkPoint m{(q[0].x() + q[1].x() + q[2].x() + q[3].x()) / 4, (q[0].y() + q[1].y() + q[2].y() + q[3].y()) / 4};
  if (fPart == Mid) {
    m.fX = q[0].x() + (q[1].x() - q[0].x()) * float(std::clamp(0.5 + fShape.mid - fShape0.mid, 0.0, 1.0));
    m.fY -= float(fShape.bend - fShape0.bend) * fRest.unit;
  }
  return m;
}

int RangeBox::part(SkPoint p) const {
  Rest R;
  if (fPart || !rest(R) || !(fOn || R.lane) || R.r.width() < 24) return 0;
  const SkRect& r = R.r;
  if (!r.makeOutset(7, 6).contains(p.x(), p.y())) return 0;
  auto isNear = [&](float x, float y) { return std::fabs(p.x() - x) <= 6 && std::fabs(p.y() - y) <= 6; };
  // narrow or low: the corners keep to their own half
  const int v = std::fabs(p.y() - r.top()) <= std::fabs(p.y() - r.bottom()) ? Top : Bottom;
  for (float x : {r.left(), r.right()})
    if (isNear(x, v == Top ? r.top() : r.bottom())) return v | (x == r.left() ? Left : Right);
  if (isNear(r.left(), r.centerY())) return Left;
  if (isNear(r.right(), r.centerY())) return Right;
  if (r.width() >= 60 && r.height() >= (R.lane ? 24 : 34) && isNear(r.centerX(), r.centerY())) return Mid;
  if (p.x() > r.left() + 6 && p.x() < r.right() - 6 && std::fabs(p.y() - (v == Top ? r.top() : r.bottom())) <= 4) return v;
  if (!R.lane && p.y() > r.top() + 6 && p.y() < r.bottom() - 6) {  // the whole side, not its middle alone
    if (std::fabs(p.x() - r.left()) <= 5) return Left;
    if (std::fabs(p.x() - r.right()) <= 5) return Right;
  }
  return 0;
}

// ================================================================================================ changing it

bool RangeBox::say(const char* t) const {
  if (fS->window()) fS->window()->notify(t, 0);
  return false;
}

bool RangeBox::valid() const {
  return fHold && fS->song() && fS->song()->value().sameNode(fAfter) && fS->range.top == fTop && fS->range.bottom == fBottom &&
         std::fabs(fS->range.a - fShape.a1) < 1e-6 && std::fabs(fS->range.b - fShape.b1) < 1e-6;
}

const RangeShape& RangeBox::shape() {
  if (valid()) return fShape;
  fUntouched = RangeShape();
  fUntouched.a = fUntouched.a1 = fS->range.a;
  fUntouched.b = fUntouched.b1 = fS->range.b;
  return fUntouched;
}

bool RangeBox::open() {
  song::Song* S = fS->song();
  if (!S || !fS->range.on() || fS->rangeRows().empty()) return say("Draw a marquee first: the Marquee tool, or a right-drag with Shift held.");
  if (!fS->more.empty()) return say("Transform one marquee at a time.");
  fFresh = !valid();
  fSteps0 = S->history().undoSteps().size();
  if (!fFresh) { fShape0 = fShape; return true; }
  fTop = fS->range.top;
  fBottom = fS->range.bottom;
  fShape = RangeShape();
  fShape.a = fShape.a1 = fS->range.a;
  fShape.b = fShape.b1 = fS->range.b;
  fShape0 = fShape;
  fHold = std::make_unique<song::RangeHold>();
  fEnv = false;
  if (fPick.on()) {
    if (!S->value().sameNode(fPickAt)) { fPick = {}; fHold.reset(); fS->setRange({}); return say("The song changed since the lasso was drawn: draw it again."); }
    fHold->root = S->value();
    fHold->all = S->pauto;
    fHold->pick = fHold->now = fPick;
    fHold->curves = !fPick.dots.empty();
    fHold->notes = !fPick.notes.empty();
    fHold->s.r.a = fS->range.a;
    fHold->s.r.b = fS->range.b;
    for (const auto& n : fPick.notes) if (int t, c; S->findClip(n.first, t, c) && std::find(fHold->s.r.tracks.begin(), fHold->s.r.tracks.end(), t) == fHold->s.r.tracks.end()) fHold->s.r.tracks.push_back(t);
    Rest R;
    rest(R);
    fPickLo = R.lo;
    fPickHi = R.hi;
    rowsOf();
    return true;
  }
  if ((fEnv = fS->timeline()->hand().envOpen())) return true;
  const song::RangeSel r = fS->rangeSel();
  S->splitRange(r);
  if (!S->openRangeShape(r, *fHold)) {
    while (S->history().undoSteps().size() > fSteps0 && S->canUndo()) S->undo();
    fHold.reset();
    return say("There is nothing in this marquee to change.");
  }
  rowsOf();
  return true;
}

// which part of the box each row takes
void RangeBox::rowsOf() {
  const song::Song* S = fS->song();
  const SkRect box = fS->rangeRect();
  auto place = [&](float top, float h) { return std::pair<double, double>{(box.bottom() - top - h) / box.height(), (box.bottom() - top) / box.height()}; };
  for (const ArrangeScreen::RowRef& w : fS->rangeRows()) {
    const song::Track& t = S->tracks[(size_t)w.track];
    const float y0 = fS->view().y0;
    if (w.lane >= 0) {
      if (t.lanes[(size_t)w.lane].param) fHold->laneOf[t.lanes[(size_t)w.lane].key.substr(2)] = place(fS->laneTop(w.track, w.lane) - y0, fS->view().laneH);
      continue;
    }
    const auto at = place(fS->rowTop(w.track) - y0, fS->rowHeight(w.track));
    fHold->rowOf[w.track] = at;
    if (t.group && t.fold)
      for (size_t k = (size_t)w.track + 1; k < S->tracks.size() && S->tracks[k].depth > t.depth; ++k) fHold->rowOf[(int)k] = at;
  }
}

// as far as what is in it lets itself be stretched; the edge that was not pulled stays
void RangeBox::limit(RangeShape& s, bool left) const {
  if (fEnv) {
    double lo, hi;
    fS->timeline()->hand().envRoom(lo, hi);
    s.a1 = std::clamp(s.a1, lo, hi - 1 / 16.0);
    s.b1 = std::clamp(s.b1, s.a1 + 1 / 16.0, hi);
    return;
  }
  const double len = s.b - s.a, lo = s.fill ? 1 / 16.0 : len * fS->song()->shapeLeast(*fHold), hi = s.fill ? 1e9 : len * fS->song()->shapeMost(*fHold);
  s.a1 = std::max(0.0, s.a1);
  const double want = std::clamp(s.b1 - s.a1, lo, std::max(lo, hi));
  if (left) s.a1 = std::max(0.0, s.b1 - want);
  else s.b1 = s.a1 + want;
}

const char* RangeBox::label() const {
  if (fShape.fill) return "Fill the marquee";
  switch (fPart) {
    case Left: case Right: return fShape.slant != fShape0.slant ? "Slant" : curvesOnly() ? "Stretch automation" : "Stretch range";
    case Top: case Bottom: return fShape.leanT != fShape0.leanT || fShape.leanB != fShape0.leanB ? "Slant sideways" : curvesOnly() ? "Scale automation" : "Change the strength";
    case Mid: return fShape.mid != fShape0.mid ? "Rubber time" : "Bend";
    case Inside: return "Move the curve";
    default: return (fMods & kPrimary) ? "Squeeze one end" : curvesOnly() ? "Tilt automation" : "Tilt";
  }
}

void RangeBox::put(const char* label) {
  ArrangeScreen::Range r = fS->range;
  if (fEnv) fS->timeline()->hand().envPut(fShape);
  else {
    fS->song()->shapeRange(*fHold, fShape, label, true);
    if (fHold->s.r.tracks.empty()) { fS->timeline()->invalidate(); fS->laneHeld(); }
    else {
      if (fHold->notes) fS->timeline()->fNotePics.clear();  // as many notes as before, but not where they were
      fS->liveEdited();
    }
  }
  r.a = fShape.a1;
  r.b = fShape.b1;
  fBusy = true;
  fS->setRange(r, true);
  fBusy = false;
  fS->timeline()->invalidate();
}

void RangeBox::done(const char* label, bool changed) {
  song::Song* S = fS->song();
  fBusy = true;  // the range is the hand's until all of it is written
  if (fEnv) {
    fS->timeline()->hand().envDone(label, changed);
    fHold.reset();
  } else {
    S->endGesture();
    if (!changed) {
      fS->timeline()->fNotePics.clear();
      while (S->history().undoSteps().size() > fSteps0 && S->canUndo()) S->undo();
      fShape = fShape0;
      if (fFresh) fHold.reset();
    } else {
      // audio that had no warp until now: the way it is warped is chosen for it, in the same undo step
      std::vector<std::string> fresh;
      for (const std::string& id : fHold->s.clips.fresh)
        if (int t, c; S->findClip(id, t, c) && S->tracks[(size_t)t].clips[(size_t)c].warpOn) fresh.push_back(id);
      if (!fresh.empty() && fS->onStretched) fS->onStretched(fresh);
      if (S->history().undoSteps().size() > fSteps0 + 1) S->squashSince(fSteps0, label);
      if (!fHold->s.r.tracks.empty()) fS->sel.clear();
    }
    if (fHold && fHold->s.r.tracks.empty()) { fS->edited(false); fS->autoChanged(); }
    else fS->edited(true);
  }
  if (changed) {
    // the change alone, as it would be on something untouched
    const double h0 = std::max(0.05, std::fabs((fShape0.t0 - fShape0.b0 + fShape0.t1 - fShape0.b1y) / 2));
    fLast = fShape;
    fLast.a = fShape0.a1; fLast.b = fShape0.b1;
    fLast.a1 = fShape.a1; fLast.b1 = fShape.b1;
    fLast.t0 = 1 + (fShape.t0 - fShape0.t0) / h0; fLast.t1 = 1 + (fShape.t1 - fShape0.t1) / h0;
    fLast.b0 = (fShape.b0 - fShape0.b0) / h0; fLast.b1y = (fShape.b1y - fShape0.b1y) / h0;
    if (fShape.strength() * fShape0.strength() < 0 && std::fabs(fShape.strength() + fShape0.strength()) < 1e-6) { fLast.t0 = fLast.t1 = 0; fLast.b0 = fLast.b1y = 1; }
    fLast.slant = (fShape.slant - fShape0.slant) / h0;
    fLast.up = (fShape.up - fShape0.up) / h0;
    fLast.bend = (fShape.bend - fShape0.bend) / h0;
    fLast.leanT -= fShape0.leanT; fLast.leanB -= fShape0.leanB;
    fLast.mid = fShape.mid == fShape0.mid ? 0.5 : std::clamp(0.5 + fShape.mid - fShape0.mid, 0.08, 0.92);
    fLast.back = fShape.back != fShape0.back;
    fHasLast = !fLast.still() || fLast.fill;
  }
  if (fHold && fShape.fill) fHold.reset();  // the copies are what is there now
  fAfter = S->value();
  if (fPick.on()) {
    if (changed && fHold) fPick = fHold->now;
    fPickAt = fAfter;
  }
  const ArrangeScreen::Range r = fS->range;
  ArrangeScreen::Range q = r;
  if (!changed) { q.a = fShape.a1; q.b = fShape.b1; }
  fPickR = q;
  fBusy = false;
  fS->setRange(q, true);
  fS->timeline()->invalidate();
  walk();
}

// ================================================================================================ by hand

bool RangeBox::press(const PointerEvent& e, SkPoint p) {
  if (e.button != 0) return false;
  const int g = part(p);
  if (!g) return false;
  Rest R;
  rest(R);
  if (!open()) return true;  // it said why
  fRest = R;
  fShape.heldTop = !(g & Bottom);
  fPart = g;
  fMods = e.mods;
  fP0 = fPN = p;
  fB0 = fS->view().x0 + p.x() / fS->view().ppb;
  fMoved = false;
  fSay.clear();
  return true;
}

bool RangeBox::grab(const PointerEvent& e, SkPoint p) {
  Rest R;
  if (e.button != 0 || e.clicks > 1 || !rest(R)) return false;
  if (!open()) return true;
  fRest = R;
  fPart = Inside;
  fMods = e.mods;
  fP0 = fPN = p;
  fMoved = false;
  fSay.clear();
  return true;
}

void RangeBox::lift(const PointerEvent& e, SkPoint p0, SkPoint p) {
  Rest R;
  if (!rest(R) || !open()) return;
  fRest = R;
  fPart = Inside;
  fP0 = p0;
  fMoved = true;
  fSay.clear();
  drag(e, p);
}

bool RangeBox::drag(const PointerEvent& e, SkPoint p) {
  if (!fPart) return false;
  if (e.kind == PointerEvent::Up) {
    const int g = fPart;
    const char* l = label();
    const RangeShape &s = fShape, &o = fShape0;
    const bool changed = fMoved && (s.fill ? s.a1 != o.a1 || s.b1 != o.b1
                                           : s.a1 != o.a1 || s.b1 != o.b1 || s.back != o.back || s.t0 != o.t0 || s.t1 != o.t1 || s.b0 != o.b0 || s.b1y != o.b1y || s.slant != o.slant ||
                                                 s.up != o.up || s.leanT != o.leanT || s.leanB != o.leanB || s.bend != o.bend || s.mid != o.mid);
    fPart = 0;
    fSay.clear();
    if ((g & (Top | Bottom)) && changed && !fEnv && fHold && fHold->sound && !fHold->notes && !fHold->curves && fHold->rowOf.size() < 2 && (s.leanT != o.leanT || s.leanB != o.leanB))
      say("A recording has no high and low to slant: with several tracks in the marquee each one starts a little later.");
    done(l, changed);
    return true;
  }
  if (e.kind != PointerEvent::Move) return true;
  if (!fMoved && std::hypot(p.x() - fP0.x(), p.y() - fP0.y()) < 3) return true;
  fMoved = true;
  fPN = p;
  fMods = e.mods;
  const bool both = e.mods & kAlt, fine = e.mods & kShift, slant = e.mods & kPrimary;
  const double ppb = fS->view().ppb, up = (fP0.y() - p.y()) / fRest.unit * (fine ? 0.1 : 1);
  RangeShape s = fShape0;
  s.heldTop = fShape.heldTop;
  s.room = makeRoom && !fEnv && !fPick.on();
  char t[48] = "";
  const double span = song::flatPiece(fRest.lo, fRest.hi) ? 1 : fRest.hi - fRest.lo;
  if (fPart == Left || fPart == Right) {
    const bool left = fPart == Left;
    if (slant && !fine) {  // up and down: this side goes there, the other one the other way
      s.slant += (left ? -1 : 1) * up;
      std::snprintf(t, sizeof t, "Slant %+d %%", (int)std::lround(s.slant * 100));
    } else {
      s.fill = fine && both && !fEnv && !fPick.on();
      const double edge = left ? fShape0.a1 : fShape0.b1, stay = left ? fShape0.b1 : fShape0.a1;
      const double at = std::max(0.0, fS->snapBeat(edge + (p.x() - fP0.x()) / ppb, fine && !both));
      if (both && !s.fill) {
        const double d = left ? edge - at : at - edge, m = (s.a1 + s.b1) / 2, h = std::max(1 / 32.0, (s.b1 - s.a1) / 2 + d);
        s.a1 = m - h;
        s.b1 = m + h;
        const double k = std::clamp(s.b1 - s.a1, fEnv ? 1 / 16.0 : (s.b - s.a) * fS->song()->shapeLeast(*fHold), fEnv ? 1e9 : std::max(1 / 16.0, (s.b - s.a) * fS->song()->shapeMost(*fHold)));
        s.a1 = m - k / 2;
        s.b1 = m + k / 2;
        if (s.a1 < 0) { s.a1 = 0; }
        if (fEnv) limit(s, false);
      } else {
        const bool past = left ? at > stay : at < stay;  // pulled across the other side: backwards
        if (past && !s.fill) s.back = !s.back;
        s.a1 = std::min(at, stay);
        s.b1 = std::max(at, stay);
        limit(s, left != past);
      }
      if (s.fill) std::snprintf(t, sizeof t, "Repeat \xC3\x97%.3g", s.length());
      else std::snprintf(t, sizeof t, "%d %%%s", (int)std::lround(s.length() * 100), s.back ? " backwards" : "");
      if (s.room && s.a1 != s.a) { s.b1 = s.a + s.len1(); s.a1 = s.a; }  // its start stays, what comes after makes way
    }
  } else if (fPart == Top || fPart == Bottom) {
    if (slant) {  // sideways: the top goes there, the bottom stays (Alt: the other way)
      const double d = fine ? (p.x() - fP0.x()) / ppb * 0.1 : fS->snapBeat(fS->range.a + (p.x() - fP0.x()) / ppb, false) - fS->snapBeat(fS->range.a, false);
      double &l = fPart == Top ? s.leanT : s.leanB, &o = fPart == Top ? s.leanB : s.leanT;
      const double most = s.len1();
      l = std::clamp(l + d, -most, most);
      if (both) o = std::clamp(o - d, -most, most);
      std::snprintf(t, sizeof t, "Slant %+.3g beats", s.leanT - s.leanB);
    } else {
      auto add = [&](double& a, double& b, double d) { a += d; b += d; };
      if (fPart == Top) { add(s.t0, s.t1, up); if (both) add(s.b0, s.b1y, -up); }
      else { add(s.b0, s.b1y, up); if (both) add(s.t0, s.t1, -up); }
      std::snprintf(t, sizeof t, "Strength %d %%", (int)std::lround(s.strength() * 100));
    }
  } else if (fPart == Mid) {  // the first way it goes decides
    const float dx = p.x() - fP0.x(), dy = p.y() - fP0.y();
    if (std::fabs(dx) > std::fabs(dy)) {
      s.mid = std::clamp(s.mid + dx / std::max(24.f, fRest.r.width()) * (fine ? 0.1 : 1), 0.08, 0.92);
      if (std::fabs(s.mid - 0.5) < 0.012) s.mid = 0.5;
      std::snprintf(t, sizeof t, "Middle at %d %%", (int)std::lround(s.mid * 100));
    } else {
      s.bend = std::clamp(s.bend + up, -3.0, 3.0);
      std::snprintf(t, sizeof t, "Bend %+d %%", (int)std::lround(s.bend * 100));
    }
  } else if (fPart == Inside) {
    if (fPick.on()) {  // what the Lasso took goes anywhere; notes keep their pitch
      const double d = std::max(-fShape0.a1, fS->snapBeat(fShape0.a1 + (p.x() - fP0.x()) / ppb, fine || both) - fS->snapBeat(fShape0.a1, fine || both));
      s.a1 += d;
      s.b1 += d;
    }
    s.up += up;
    if (fRest.lane && !song::flatPiece(fRest.lo, fRest.hi)) std::snprintf(t, sizeof t, "%+d %%", (int)std::lround(s.up * span * 100));
    else std::snprintf(t, sizeof t, "%+d %%", (int)std::lround(s.up * 100));
  } else {  // a corner
    const bool left = fPart & Left, top = fPart & Top;
    double &v = top ? (left ? s.t0 : s.t1) : (left ? s.b0 : s.b1y), &across = top ? (left ? s.t1 : s.t0) : (left ? s.b1y : s.b0), &mate = top ? (left ? s.b0 : s.b1y) : (left ? s.t0 : s.t1);
    v += up;
    if (slant) {  // this end gets flatter or wider, the other one stays
      mate -= up;
      const double h = left ? s.t0 - s.b0 : s.t1 - s.b1y, was = left ? fShape0.t0 - fShape0.b0 : fShape0.t1 - fShape0.b1y;
      if (h * was < 0 || std::fabs(h) < 0.02) { const double m = (v + mate) / 2; v = mate = m; }  // not through itself
      std::snprintf(t, sizeof t, "This end %d %%", (int)std::lround((left ? s.t0 - s.b0 : s.t1 - s.b1y) * 100));
    } else {
      if (both) across -= up;
      std::snprintf(t, sizeof t, "Tilt %+d %%", (int)std::lround((v - (top ? 1 : 0)) * 100));
    }
  }
  // one curve: no further than the lane's own top and bottom
  if (fRest.lane) {
    double lo = 0, hi = 1;
    if (fPick.on()) { lo = fPickLo; hi = fPickHi; }
    else if (!fEnv && fHold && !fHold->s.inner.empty()) { lo = 1; hi = 0; for (const song::Pt& q : fHold->s.inner.begin()->second) { lo = std::min(lo, q.v); hi = std::max(hi, q.v); } }
    else fS->timeline()->hand().envSpan(lo, hi);
    const bool flat = song::flatPiece(lo, hi);
    const double sp = flat ? 1 : hi - lo, base = flat ? (s.heldTop ? hi - 1 : lo) : lo;
    for (double* v : {&s.t0, &s.t1, &s.b0, &s.b1y}) *v = std::clamp(*v, -base / sp, (1 - base) / sp);
  } else {
    for (double* v : {&s.t0, &s.t1, &s.b0, &s.b1y}) *v = std::clamp(*v, -3.0, 4.0);
  }
  fSay = t;
  fShape = s;
  put(label());
  walk();
  return true;
}

bool RangeBox::cancel() {
  if (!fPart) return false;
  fPart = 0;
  fSay.clear();
  fShape = fShape0;
  done("", false);
  return true;
}

// ================================================================================================ by command and by typing

bool RangeBox::change(const char* label, const std::function<void(RangeShape&)>& f) {
  if (fPart || !open()) return false;
  RangeShape s = fShape;
  s.room = makeRoom && !fEnv && !fPick.on();
  f(s);
  const double want = s.b1 - s.a1;
  limit(s, false);
  fShape = s;
  put(label);
  done(label, true);
  if (std::fabs(want - s.len1()) > 1e-6 && fS->window())
    fS->window()->notify("Sound can be stretched from an eighth to eight times its length: " + std::to_string((int)std::lround(s.length() * 100)) + " % is as far as it goes", 0);
  return true;
}

bool RangeBox::setLength(double k) {
  if (!(k > 0)) return false;
  return change("Stretch range", [k](RangeShape& s) { s.b1 = s.a1 + (s.b - s.a) * k; });
}
bool RangeBox::setStrength(double k) {
  return change("Change the strength", [k](RangeShape& s) {
    const double was = s.strength();
    if (std::fabs(was) < 1e-3) { s.t0 = s.t1 = 0.5 + k / 2; s.b0 = s.b1y = 0.5 - k / 2; return; }
    for (auto [t, b] : {std::pair{&s.t0, &s.b0}, {&s.t1, &s.b1y}}) {
      const double m = (*t + *b) / 2, h = (*t - *b) / 2 * k / was;
      *t = m + h;
      *b = m - h;
    }
  });
}
bool RangeBox::turnTime() { return change("Backwards", [](RangeShape& s) { s.back = !s.back; s.mid = 1 - s.mid; }); }
bool RangeBox::turnOver() { return change("Upside down", [](RangeShape& s) { std::swap(s.t0, s.b0); std::swap(s.t1, s.b1y); }); }
bool RangeBox::setSoft(double part) { return change("Soft edges", [part](RangeShape& s) { s.soft = part; }); }
void RangeBox::setRoom(bool on) {
  makeRoom = on;
  if (valid() && fShape.len1() != fShape.len()) change("Make room", [](RangeShape& s) { s.b1 = s.a + s.len1(); s.a1 = s.a; });
  changed();
}

bool RangeBox::doOp(const std::string& op) {
  Rest R;
  if (!rest(R)) return say("Draw a marquee first: the Marquee tool, or a right-drag with Shift held.");
  const bool curve = curvesOnly();
  if (op == "stronger" || op == "weaker") {
    if (R.lane && song::flatPiece(R.lo, R.hi)) return say("This piece is flat: there is nothing to make stronger or weaker.");
    const double d = op == "stronger" ? 0.1 : -0.1;
    return change(curve ? "Scale automation" : "Change the strength", [d](RangeShape& s) { s.t0 += d; s.t1 += d; s.b0 -= d; s.b1y -= d; });
  }
  if (op == "tiltUp" || op == "tiltDown") {
    const double d = (op == "tiltUp" ? 0.05 : -0.05) / (R.lane && !song::flatPiece(R.lo, R.hi) ? R.hi - R.lo : 0.5);
    return change(curve ? "Tilt automation" : "Tilt", [d](RangeShape& s) { s.slant += d; });
  }
  if (op == "longer" || op == "shorter") {
    const double k = op == "longer" ? 2 : 0.5;
    return change(curve ? "Stretch automation" : "Stretch range", [k](RangeShape& s) { s.b1 = s.a1 + s.len1() * k; });
  }
  return false;
}

// Option+D: the marquee is copied behind itself and the copy gets the last change once more
bool RangeBox::again() {
  song::Song* S = fS->song();
  if (!S || !fS->range.on() || !fS->more.empty() || fS->rangeNarrow()) return say("Draw a marquee and change it first.");
  if (fPart) return false;
  if (noPick("copied")) return false;
  if (!fHasLast) return say("Change the marquee first: every copy then gets that change once more.");
  if (fS->timeline()->hand().envLane()) return say("A clip envelope stays in its clip: use a track's own automation lane.");
  const size_t steps = S->history().undoSteps().size();
  const double b = fS->range.b;
  const RangeShape d = fLast;
  if (!fS->rangeMove(b, 0, true)) return false;
  fHold.reset();
  if (!open()) return false;
  RangeShape s = d;
  s.a = fShape.a; s.b = fShape.b;
  s.a1 = s.a;
  s.b1 = s.a + (s.b - s.a) * d.length();
  s.leanT = d.leanT; s.leanB = d.leanB;
  s.room = false;
  if (!s.fill) limit(s, false);
  fShape = s;
  put("Copy and change again");
  done("Copy and change again", true);
  S->squashSince(steps, "Copy and change again");
  fAfter = S->value();
  fLast = d;
  return true;
}

void RangeBox::take(song::RangeHold::Pick p) {
  fPick = std::move(p);
  fPickAt = fS->song()->value();
  fPickR = fS->range;
  fHold.reset();
  fOn = true;
  fS->timeline()->invalidate();
  changed();
}

bool RangeBox::noPick(const char* what) const {
  if (!fPick.on()) return false;
  say((std::string("What a lasso took can be moved, changed and deleted, not ") + what + ". Draw a marquee for that.").c_str());
  return true;
}

bool RangeBox::dropPicked() {
  if (!fPick.on()) return false;
  song::Song* S = fS->song();
  if (S->value().sameNode(fPickAt)) {
    song::RangeHold h;
    h.pick = fPick;
    const bool notes = !fPick.notes.empty();
    S->dropPick(h, "Delete what the lasso took");
    fPick = {};
    fHold.reset();
    fS->setRange({});
    fS->edited(notes);
    if (!notes) fS->autoChanged();
    fS->timeline()->invalidate();
  }
  return true;
}

void RangeBox::line(float x) {
  if (x == fLineX) return;
  useOverlay();
  fLineX = x;
  overlayMoved();
}

void RangeBox::setOn(bool on) {
  if (on == fOn) return;
  fOn = on;
  fS->timeline()->invalidate();
  changed();
}
bool RangeBox::toggle() {
  if (!fS->range.on() || fS->rangeRows().empty() || fS->rangeNarrow()) return false;
  if (!fS->more.empty()) return say("Transform one marquee at a time."), true;
  setOn(!fOn);
  return true;
}

// ================================================================================================ how it looks

void RangeBox::block(SkCanvas* c, const Ctx& x, const SkRect& r, const std::string& len, bool active) {
  const SkColor a = x.th.accent;
  c->drawRect(r, fillP(withAlpha(a, active ? 0.22f : 0.14f)));
  c->drawRect(r.makeInset(0.5f, 0.5f), lineP(withAlpha(a, 0.55f)));  // the walking line goes over this one
  for (float ex : {r.left(), r.right() - 2}) c->drawRect(SkRect::MakeXYWH(ex, r.top(), 2, r.height()), fillP(a));  // the posts
  // a band along its top says how long it is
  const float top = std::max(r.top(), 0.f);
  std::string say = len;
  if (textW(x, say, 10) + 14 > r.width()) say = say.substr(0, say.find("  "));  // "2 bars" alone
  const float w = textW(x, say, 10) + 10;
  if (r.width() > w + 4 && r.bottom() - top > 30) {
    c->drawRect(SkRect::MakeLTRB(r.left(), top, r.right(), top + 15), fillP(a));
    textAt(c, x, say, r.left() + 6, top + 11.5f, 10, inkOnBlue());
  }
}

void RangeBox::pickBox(SkCanvas* c, const Ctx&, const SkRect& r) {
  c->drawRect(r, fillP(withAlpha(SK_ColorWHITE, 0.05f)));
}
void RangeBox::lasso(SkCanvas* c, const Ctx&, const std::vector<SkPoint>& p) {
  if (p.size() > 2) c->drawPath(SkPath::Polygon({p.data(), p.size()}, true), fillP(withAlpha(SK_ColorWHITE, 0.05f)));
}

void RangeBox::draw(SkCanvas* c, const Ctx& x) {
  Rest R;
  if (fPart) R = fRest;
  else if (!rest(R) || !(fOn || R.lane) || R.r.width() < 24) return;
  SkPoint q[4];
  corners(q);
  const SkColor dark = 0xff14171c;  // colour: Photoshop's dark handle with a white edge reads on any clip and in any theme
  SkPaint under = lineP(withAlpha(SK_ColorBLACK, 0.5f), 3), line = lineP(SK_ColorWHITE, 1.2f);
  under.setAntiAlias(true);
  line.setAntiAlias(true);
  const SkPath box = SkPath::Polygon({q, 4}, true);
  c->drawPath(box, under);
  c->drawPath(box, line);
  auto knob = [&](SkPoint at, int g) {
    const SkRect r = SkRect::MakeLTRB(at.x() - kKnob, at.y() - kKnob, at.x() + kKnob, at.y() + kKnob);
    c->drawRect(r, fillP(fPart == g ? x.th.accent : dark));
    SkPaint edge = lineP(SK_ColorWHITE, 1.2f);
    edge.setAntiAlias(true);
    c->drawRect(r.makeInset(0.6f, 0.6f), edge);
  };
  if (fPick.on() && !fPart && fS->song()->value().sameNode(fPickAt)) {  // what the Lasso took is lit
    const song::Song* S = fS->song();
    SkPaint lit = lineP(SK_ColorWHITE, 1.5f);
    lit.setAntiAlias(true);
    for (const auto& [id, idx] : fPick.notes)
      if (int ti, ci; S->findClip(id, ti, ci)) {
        const std::vector<SkRect> q = fS->timeline()->noteRects(ti, ci);
        for (int i : idx) if (i < (int)q.size()) c->drawRect(q[(size_t)i].makeOutset(0.5f, 0.5f), lit);
      }
    for (const ArrangeScreen::RowRef& w : fS->rangeRows()) {
      const auto& L = S->tracks[(size_t)w.track].lanes;
      if (w.lane < 0 || !L[(size_t)w.lane].param) continue;
      const auto it = fPick.dots.find(L[(size_t)w.lane].key.substr(2));
      const auto pa = it == fPick.dots.end() ? S->pauto.end() : S->pauto.find(it->first);
      if (pa == S->pauto.end()) continue;
      const float top = fS->laneTop(w.track, w.lane) - fS->view().y0;
      for (int i : it->second)
        if (i < (int)pa->second.size()) c->drawCircle(float((pa->second[(size_t)i].b - fS->view().x0) * fS->view().ppb), LaneHand::yOf(pa->second[(size_t)i].v, top, fS->view().laneH, true), 4.5f, lit);
    }
  }
  auto half = [](SkPoint a, SkPoint b) { return SkPoint{(a.x() + b.x()) / 2, (a.y() + b.y()) / 2}; };
  knob(q[0], Top | Left); knob(q[1], Top | Right); knob(q[2], Bottom | Right); knob(q[3], Bottom | Left);
  if (R.r.width() >= 44) { knob(half(q[0], q[1]), Top); knob(half(q[2], q[3]), Bottom); }
  if (R.r.height() >= 34 || R.lane) { knob(half(q[0], q[3]), Left); knob(half(q[1], q[2]), Right); }
  if (R.r.width() >= 60 && R.r.height() >= (R.lane ? 24 : 34)) {
    const SkPoint m = middle();
    c->drawCircle(m, 5, fillP(fPart == Mid ? x.th.accent : dark));
    SkPaint ring = lineP(SK_ColorWHITE, 1.4f);
    ring.setAntiAlias(true);
    c->drawCircle(m, 4.6f, ring);
  }
  if (fPart && !fSay.empty()) {
    const SkRect a = fS->timeline()->area();
    const float w = textW(x, fSay, 11) + 12, px = fPN.x() + 14 + w < a.right() ? fPN.x() + 14 : fPN.x() - 14 - w, py = std::clamp(fPN.y() - 24, a.top() + 2, a.bottom() - 20);
    c->drawRect(SkRect::MakeXYWH(px, py, w, 18), fillP(x.th.flat ? x.th.tip : 0xeb0e0f14));  // colour: the trim handle's tip
    textAt(c, x, fSay, px + 6, py + 12.8f, 11, x.th.flat ? x.th.tipInk : 0xffffffff);
  }
}

std::vector<SkPath> RangeBox::walls() const {
  std::vector<SkPath> r;
  if (!fS->song() || fS->rangeNarrow()) return r;
  for (const ArrangeScreen::Range& q : fS->ranges()) if (const SkRect b = fS->rangeRect(q); !b.isEmpty()) r.push_back(rectPath(b.makeInset(1, 1)));
  return r;
}

bool RangeBox::lines() const {
  return fS->song() && (!fS->timeline()->pickArea().isEmpty() || ((fS->range.on() || !fS->more.empty()) && !walls().empty()));
}

SkRect RangeBox::overlayArea() const {
  SkRect r = SkRect::MakeEmpty();
  if (!fS->song()) return r;
  if (!fS->rangeNarrow()) for (const ArrangeScreen::Range& q : fS->ranges()) r.join(fS->rangeRect(q));
  r.join(fS->timeline()->pickArea());
  if (fLineX >= 0) r.join(SkRect::MakeXYWH(fLineX - 1, 0, 2, area().height()));
  if (r.isEmpty()) return r;
  r.outset(3, 3);
  return r.intersect(area()) ? r : SkRect::MakeEmpty();
}

void RangeBox::paintOverlay(SkCanvas* c, const Ctx& x) {
  if (!fS->song()) return;
  c->save();
  c->clipRect(area());
  const float ph = -(float)fPhase;
  const SkColor bright = mix(x.th.accent, SK_ColorWHITE, 0.45f);
  if (fLineX >= 0) c->drawRect(SkRect::MakeXYWH(std::floor(fLineX), 0, 1, area().height()), fillP(withAlpha(bright, 0.6f)));  // the Marquee tool: a line over all tracks
  for (const SkPath& p : walls()) c->drawPath(p, dashed(bright, 2, ph));  // blue on blue: the marquee
  // the selection: white, with a dark hairline on both sides, so it is seen on any clip
  const SkRect b = fS->timeline()->pickRect();
  const std::vector<SkPoint>& L = fS->timeline()->lassoPath();
  if (!b.isEmpty() || L.size() > 1) {
    const SkPath p = L.size() > 1 ? SkPath::Polygon({L.data(), L.size()}, true) : rectPath(b.makeInset(1, 1));
    SkPaint rim = lineP(withAlpha(SK_ColorBLACK, 0.85f), 3.6f), base = lineP(withAlpha(SK_ColorWHITE, 0.28f), 2);
    rim.setAntiAlias(true);
    base.setAntiAlias(true);
    c->drawPath(p, rim);
    c->drawPath(p, base);
    c->drawPath(p, dashed(SK_ColorWHITE, 2, ph));
  }
  c->restore();
}

void RangeBox::walk() {
  if (!window()) return;
  useOverlay();
  overlayMoved();
  const bool any = lines();
  if (!any || Tween::instant) return;  // Fewer animations: the lines stand still
  fAgain = true;
  if (!fGoing) { fGoing = true; wakeAt(now() + kStep); }
}

void RangeBox::wake(double now) {
  if (std::exchange(fAgain, false)) fWalkTo = now + kWalks;
  if (now >= fWalkTo || !lines()) { fGoing = false; return; }
  fPhase = (fPhase + 1) % kSteps;
  overlayMoved();
  wakeAt(now + kStep);
}

void RangeBox::changed() {
  Rest R;
  if (fPick.on() && !fPart && !fBusy) {
    const ArrangeScreen::Range &r = fS->range, &q = fPickR;
    if (r.a != q.a || r.b != q.b || r.top != q.top || r.bottom != q.bottom) { fPick = {}; fHold.reset(); fOn = false; }
  }
  const bool there = fS->song() && fS->range.on() && !fS->rangeRows().empty() && !fS->rangeNarrow();
  if (!there) fOn = false;
  const bool up = there && fS->more.empty() && !fPart && !fS->timeline()->drawing() && rest(R);
  if (fTip->hidden() == up) fTip->setHidden(!up);
  if (up) {
    SkRect box = R.r;
    fTip->sync(box, fS->timeline()->area());
  } else if (fTip->open()) fTip->setOpen(false);
  walk();
}

SkRect ArrTimeline::pickRect() const { return fG == G::Marquee ? fBox : fHand->pickBox(); }
SkRect ArrTimeline::pickArea() const {
  SkRect r = pickRect();
  if (fLasso.size() > 1) { SkRect b; b.setBounds({fLasso.data(), fLasso.size()}); r.join(b); }
  return r;
}

// ================================================================================================ the tooltip

namespace {
class PctField : public TextField {
 public:
  PctField() : TextField("", "", 54) { quiet = true; }
  void hoverChanged() override {
    TextField::hoverChanged();
    if (hovered() && !focused()) { focus(); selectAll(); }  // under the pointer one can type at once
  }
};
std::string pct(double v) { return std::to_string((int)std::lround(v * 100)) + " %"; }
}  // namespace

RangeTip::RangeTip(ArrangeScreen* s, RangeBox* b) : Box(Box::Panel2, 4, false), fS(s), fB(b) {
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  row().alignItems(1).gap(6).padding(2, 7);
  fText = add<Label>("", 1, Label::Mut);
  fText->oneLine();
  fRow = add<View>();
  fRow->row().alignItems(1).gap(5);
  fRow->setHidden(true);
  auto field = [&](const char* name, const char* tip) {
    fRow->add<Label>(name, 1, Label::Mut)->oneLine();
    TextField* f = fRow->add<PctField>();
    f->tip = tip;
    f->onEnter = [this](const std::string&) { apply(); };
    return f;
  };
  length = field("Length", "How long it is, in percent: type a number");
  strength = field("Strength", "How strong it is, in percent: louder, harder, a bigger curve. Below 0 = upside down");
  auto button = [&](const char* t, const char* tip, std::function<void()> f) {
    Button* q = fRow->add<Button>(t, std::move(f));
    q->tip = tip;
    q->quiet = true;
    q->glows = false;
    return q;
  };
  half = button("\xC2\xBD", "Half as long", [this] { fB->doOp("shorter"); });
  twice = button("\xC3\x97" "2", "Twice as long", [this] { fB->doOp("longer"); });
  back = button("Backwards", "Plays what is in it backwards", [this] { fB->turnTime(); });
  over = button("Upside down", "Curves and melodies turn over", [this] { fB->turnOver(); });
  soft = button("Soft edges", "The change fades in and out at both ends", [this] { fB->setSoft(fB->shape().soft > 0 ? 0 : 0.25); });
  room = button("Make room", "What comes after moves along when the length changes: nothing is covered and no gap is left", [this] { fB->setRoom(!fB->makeRoom); });
  handles = button("Handles", "Show the handles on this marquee", [this] { fB->toggle(); });
  handles->cmd = "range.transform";
}

void RangeTip::sync(const SkRect& box, const SkRect& space) {
  const RangeShape& s = fB->shape();
  const std::string l = pct(s.length()), t = pct(s.strength());
  // what is being typed stays, and so does its selection
  if (length->value() != l && (!length->focused() || length->value() == fL)) length->setValue(l);
  if (strength->value() != t && (!strength->focused() || strength->value() == fT)) strength->setValue(t);
  fL = l;
  fT = t;
  fText->setText(l + "  \xC2\xB7  " + t);
  back->setOn(s.back);
  over->setOn(s.strength() < 0);
  soft->setOn(s.soft > 0);
  room->setOn(fB->makeRoom);
  handles->setOn(fB->on());
  // under the box, else over it, else inside at its foot
  fBox = box;
  fSpace = space;
  stand();
}

void RangeTip::laidOut() { stand(); }  // open it is wider

void RangeTip::stand() {
  const SkRect &box = fBox, &space = fSpace;
  const float w = std::max(frame().width(), 60.f), h = 24;
  float y = box.bottom() + 10;
  if (y + h > space.bottom() - 2) y = box.top() - 10 - h;
  if (y < space.top() + 2) y = std::max(space.top() + 2, std::min(box.bottom(), space.bottom()) - h - 12);
  const float lo = std::max(space.left(), 0.f) + 4;  // the timeline goes on under the headers
  const float x = std::clamp(box.centerX() - w / 2, lo, std::max(lo, space.right() - w - 4));
  const SkPoint at{std::round(x), std::round(y)};  // no layout: it goes along with every scrolled frame
  if (at == fB->scrollOff) return;
  invalidate();
  fB->scrollOff = at;
  invalidate();
}

void RangeTip::setOpen(bool on) {
  if (on == fOpen) return;
  fOpen = on;
  fText->setHidden(on);
  fRow->setHidden(!on);
  alpha = on ? 1 : 0.75f;
  relayout();
  if (on) { length->focus(); length->selectAll(); }
  else if (length->focused() || strength->focused()) fS->focus();
  fB->changed();
}

void RangeTip::hoverWithin(bool in) {
  if (in) { setOpen(true); return; }
  apply();
  setOpen(false);
}

void RangeTip::apply() {
  const std::string l = length->value(), t = strength->value();
  if (l != fL) { fL = l; if (const double v = std::atof(l.c_str()); v > 0) fB->setLength(v / 100); }
  else if (t != fT && !t.empty()) { fT = t; fB->setStrength(std::atof(t.c_str()) / 100); }
  length->setValue(pct(fB->shape().length()));
  strength->setValue(pct(fB->shape().strength()));
  fL = length->value();
  fT = strength->value();
}

bool RangeTip::key(const KeyEvent& e) {
  if (e.down && e.key == Key::Escape && fOpen) { length->setValue(fL); strength->setValue(fT); setOpen(false); return true; }
  return Box::key(e);
}

}  // namespace fn::ui
