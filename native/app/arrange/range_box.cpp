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
#include "include/utils/SkParsePath.h"
#include "yoga/Yoga.h"

namespace fn::ui {
using song::RangeShape;

namespace {
constexpr float kKnob = 4.5f;        // half a handle: 9 points
constexpr float kDash = 6, kGap = 5;  // the walking line
constexpr float kUnderBand = 20;     // the box stands this far under the marquee's top: its corners stay clear of the band
constexpr double kFine = 0.1;       // Shift: this much of the way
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

SkRect RangeBox::filled() const {
  const SkRect all = fS->rangeRect();
  const song::Song* S = fS->song();
  if (fPick.on()) return all;
  const double a = fS->range.a, b = fS->range.b;
  auto full = [&](const ArrangeScreen::RowRef& w) {
    const song::Track& t = S->tracks[(size_t)w.track];
    if (w.lane >= 0) {
      const auto& L = t.lanes[(size_t)w.lane];
      if (!L.param) return true;
      const auto it = S->pauto.find(L.key.substr(2));
      return it != S->pauto.end() && !it->second.empty();
    }
    auto sounds = [&](const song::Track& q) { return std::any_of(q.clips.begin(), q.clips.end(), [&](const song::Clip& c) { return c.start < b - 1e-6 && c.start + c.len > a + 1e-6; }); };
    if (sounds(t)) return true;
    if (t.group && t.fold)
      for (size_t k = (size_t)w.track + 1; k < S->tracks.size() && S->tracks[k].depth > t.depth; ++k) if (sounds(S->tracks[k])) return true;
    return false;
  };
  const auto rows = fS->rangeRows();
  const auto first = std::find_if(rows.begin(), rows.end(), full);
  if (first == rows.end()) return all;
  const auto last = std::find_if(rows.rbegin(), rows.rend(), full);
  const float y0 = fS->view().y0;
  auto top = [&](const ArrangeScreen::RowRef& w) { return (w.lane < 0 ? fS->rowTop(w.track) : fS->laneTop(w.track, w.lane)) - y0; };
  return SkRect::MakeLTRB(all.left(), top(*first), all.right(), top(*last) + (last->lane < 0 ? fS->rowHeight(last->track) : fS->laneHeight(last->track, last->lane)));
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
  R.r = filled();
  const SkRect a = T->area();
  if (const SkRect n = band(fS->rangeRect()); !n.isEmpty() && R.r.bottom() - n.top() >= 44) R.r.fTop = std::max(R.r.top(), n.top() + kUnderBand);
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

int RangeBox::plain(int part) {
  switch (part) {
    case SlantL: return Left;
    case SlantR: return Right;
    case SqueezeL: return Bottom | Left;
    case SqueezeR: return Bottom | Right;
    case LeanT: return Top;
    case LeanB: return Bottom;
    default: return part;
  }
}

namespace {
// the diamonds: on both sides and on the top and the bottom, as far as there is room between the square handles
struct Spot { int part; float x, y; };  // its place, 0..1 of the box
constexpr Spot kDiamonds[] = {{RangeBox::SlantL, 0, 0.25f}, {RangeBox::SlantR, 1, 0.25f}, {RangeBox::SqueezeL, 0, 0.75f}, {RangeBox::SqueezeR, 1, 0.75f}, {RangeBox::LeanT, 0.75f, 0}, {RangeBox::LeanB, 0.25f, 1}};
bool fits(const Spot& s, const SkRect& r) { return s.y == 0 || s.y == 1 ? r.width() >= 60 : r.height() >= 38; }
}  // namespace

int RangeBox::part(SkPoint p) const {
  Rest R;
  if (fPart || !rest(R) || !(fOn || R.lane) || R.r.width() < 24) return 0;
  const SkRect& r = R.r;
  const SkRect whole = fS->rangeRect(), n = band(whole);
  const float ex = std::min(8.f, whole.width() / 4);
  int end = 0;  // an end of the band
  if (!n.isEmpty() && p.y() >= n.top() && p.y() < n.bottom()) {
    if (p.x() >= n.left() - 5 && p.x() <= n.left() + ex) end = FrameL;
    else if (p.x() <= n.right() + 5 && p.x() >= n.right() - ex) end = FrameR;
  }
  if (!r.makeOutset(7, 6).contains(p.x(), p.y())) return end;
  auto isNear = [&](float x, float y) { return std::fabs(p.x() - x) <= 6 && std::fabs(p.y() - y) <= 6; };
  // narrow or low: the corners keep to their own half
  const int v = std::fabs(p.y() - r.top()) <= std::fabs(p.y() - r.bottom()) ? Top : Bottom;
  for (float x : {r.left(), r.right()})
    if (isNear(x, v == Top ? r.top() : r.bottom())) return v | (x == r.left() ? Left : Right);
  if (end) return end;
  {
    int best = 0;
    float d = 7;
    auto spot = [&](int g, float x, float y) { if (const float q = std::hypot(p.x() - x, p.y() - y); q < d) { d = q; best = g; } };
    for (const Spot& s : kDiamonds) if (fits(s, r)) spot(s.part, r.left() + r.width() * s.x, r.top() + r.height() * s.y);
    spot(Left, r.left(), r.centerY());
    spot(Right, r.right(), r.centerY());
    if (best) return best;
  }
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
  const SkRect box = filled();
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
  const bool cmd = fDiamond || (fMods & kPrimary);
  switch (fPart) {
    case Left: case Right: return fShape.slant != fShape0.slant ? "Slant" : curvesOnly() ? "Stretch automation" : "Stretch range";
    case Top: case Bottom: return fShape.leanT != fShape0.leanT || fShape.leanB != fShape0.leanB ? "Slant sideways" : curvesOnly() ? "Scale automation" : "Change the strength";
    case Mid: return fShape.mid != fShape0.mid ? "Rubber time" : "Bend";
    case Inside: return "Move the curve";
    case Number: return fShape.t0 != fShape0.t0 || fShape.b0 != fShape0.b0 ? (curvesOnly() ? "Scale automation" : "Change the strength") : curvesOnly() ? "Stretch automation" : "Stretch range";
    default: return cmd ? "Squeeze one end" : curvesOnly() ? "Tilt automation" : "Tilt";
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
  const int at = part(p), g = plain(at);
  if (!g || g == FrameL || g == FrameR) return false;
  Rest R;
  rest(R);
  if (!open()) return true;  // it said why
  fRest = R;
  fShape.heldTop = !(g & Bottom);
  fPart = g;
  fDiamond = diamond(at) ? at : 0;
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
  fDiamond = 0;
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
  fDiamond = 0;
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
    fPart = fDiamond = 0;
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
  const bool both = e.mods & kAlt, fine = e.mods & kShift, slant = fDiamond || (e.mods & kPrimary);
  const double ppb = fS->view().ppb, up = (fP0.y() - p.y()) / fRest.unit * (fine ? kFine : 1);
  RangeShape s = fShape0;
  s.heldTop = fShape.heldTop;
  s.room = makeRoom && !fEnv && !fPick.on();
  char t[48] = "";
  const double span = song::flatPiece(fRest.lo, fRest.hi) ? 1 : fRest.hi - fRest.lo;
  if (fPart == Left || fPart == Right) {
    const bool left = fPart == Left;
    if (slant) {  // up and down: this side goes there, the other one the other way
      s.slant += (left ? -1 : 1) * up;
      std::snprintf(t, sizeof t, "Slant %+d %%", (int)std::lround(s.slant * 100));
    } else {
      s.fill = repeats && !fEnv && !fPick.on();
      const double edge = left ? fShape0.a1 : fShape0.b1, stay = left ? fShape0.b1 : fShape0.a1;
      const double at = std::max(0.0, fS->snapBeat(edge + (p.x() - fP0.x()) / ppb * (fine ? kFine : 1), fine));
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
      const double d = fine ? (p.x() - fP0.x()) / ppb * kFine : fS->snapBeat(fS->range.a + (p.x() - fP0.x()) / ppb, false) - fS->snapBeat(fS->range.a, false);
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
      s.mid = std::clamp(s.mid + dx / std::max(24.f, fRest.r.width()) * (fine ? kFine : 1), 0.08, 0.92);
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
    double &v = top ? (left ? s.t0 : s.t1) : (left ? s.b0 : s.b1y), &across = top ? (left ? s.t1 : s.t0) : (left ? s.b1y : s.b0);
    if (slant) {  // this end gets flatter or wider, the other one stays (Alt: it does the same)
      const double in = top ? -up : up;
      auto squeeze = [in](double& t, double& b, double t0, double b0) {
        t = t0 - in;
        b = b0 + in;
        if ((t - b) * (t0 - b0) < 0 || std::fabs(t - b) < 0.02) t = b = (t + b) / 2;  // not through itself
      };
      if (left || both) squeeze(s.t0, s.b0, fShape0.t0, fShape0.b0);
      if (!left || both) squeeze(s.t1, s.b1y, fShape0.t1, fShape0.b1y);
      std::snprintf(t, sizeof t, "This end %d %%", (int)std::lround((left ? s.t0 - s.b0 : s.t1 - s.b1y) * 100));
    } else {
      v += up;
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
  fPart = fDiamond = 0;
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
namespace {
void strengthOf(RangeShape& s, double k) {
  const double was = s.strength();
  if (std::fabs(was) < 1e-3) { s.t0 = s.t1 = 0.5 + k / 2; s.b0 = s.b1y = 0.5 - k / 2; return; }
  for (auto [t, b] : {std::pair{&s.t0, &s.b0}, {&s.t1, &s.b1y}}) {
    const double m = (*t + *b) / 2, h = (*t - *b) / 2 * k / was;
    *t = m + h;
    *b = m - h;
  }
}
}  // namespace
bool RangeBox::setStrength(double k) { return change("Change the strength", [k](RangeShape& s) { strengthOf(s, k); }); }

bool RangeBox::numberDown() {
  Rest R;
  if (fPart || !rest(R) || !open()) return false;
  fRest = R;
  fPart = Number;
  fDiamond = 0;
  fMods = 0;
  fMoved = false;
  fSay.clear();
  return true;
}
void RangeBox::numberDrag(bool strength, double by) {
  if (fPart != Number) return;
  fMoved = true;
  RangeShape s = fShape0;
  s.room = makeRoom && !fEnv && !fPick.on();
  if (strength) strengthOf(s, std::clamp(std::round((s.strength() + by) * 100) / 100, -3.0, 4.0));
  else {
    s.b1 = s.a1 + (s.b - s.a) * std::max(0.05, std::round((s.length() + by) * 100) / 100);
    limit(s, false);
  }
  fShape = s;
  put(label());
  walk();
}
void RangeBox::numberUp() {
  if (fPart != Number) return;
  const char* l = label();
  const bool changed = fMoved && (fShape.b1 != fShape0.b1 || fShape.t0 != fShape0.t0 || fShape.b0 != fShape0.b0);
  fPart = 0;
  done(l, changed);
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
void RangeBox::drawn() { if (fS->range.on() && fS->more.empty() && !fS->rangeNarrow()) setOn(true); }

bool RangeBox::transform() {
  if (toggle()) return true;
  const song::Song* S = fS->song();
  if (!S || S->liveOn || fS->range.on()) return false;
  ArrangeScreen::Range r;
  int lo = -1, hi = -1;
  for (const std::string& id : fS->selected()) {
    int t, c;
    if (!S->findClip(id, t, c)) continue;
    const song::Clip& q = S->tracks[(size_t)t].clips[(size_t)c];
    r.a = lo < 0 ? q.start : std::min(r.a, q.start);
    r.b = lo < 0 ? q.start + q.len : std::max(r.b, q.start + q.len);
    lo = lo < 0 ? t : std::min(lo, t);
    hi = std::max(hi, t);
  }
  if (lo < 0) return false;
  r.top = S->tracks[(size_t)lo].id + "|";
  r.bottom = S->tracks[(size_t)hi].id + "|";
  if (fS->rangeRows(r).empty()) return false;  // in a folded group
  fS->setRange(r);
  if (fS->rangeNarrow()) { fS->setRange({}); return false; }
  fS->select({}, false);  // the marquee has it now
  setOn(true);
  return true;
}

std::vector<MenuItem> RangeBox::sideItems() {
  std::vector<MenuItem> v;
  auto add = [&](const char* l, bool on, std::function<void()> f) { MenuItem m; m.label = l; m.check = true; m.checked = on; m.run = std::move(f); v.push_back(std::move(m)); };
  add("Stretches what is in it", !repeats, [this] { repeats = false; });
  add("Repeats what is in it", repeats, [this] { repeats = true; });
  v.push_back({"-"});
  add("Make room: what comes after moves along", makeRoom, [this] { setRoom(!makeRoom); });
  return v;
}

// ================================================================================================ how it looks

SkRect RangeBox::band(const SkRect& r) {
  const float top = std::max(r.top(), 0.f);
  return r.bottom() - top > 30 && r.width() >= 24 ? SkRect::MakeLTRB(r.left(), top, r.right(), top + 15) : SkRect::MakeEmpty();
}

void RangeBox::block(SkCanvas* c, const Ctx& x, const SkRect& r, const std::string& len, bool active, bool ends) {
  const SkColor a = x.th.accent;
  c->drawRect(r, fillP(withAlpha(a, active ? 0.22f : 0.14f)));
  c->drawRect(r.makeInset(0.5f, 0.5f), lineP(withAlpha(a, 0.55f)));  // the walking line goes over this one
  for (float ex : {r.left(), r.right() - 2}) c->drawRect(SkRect::MakeXYWH(ex, r.top(), 2, r.height()), fillP(a));  // the posts
  // a band along its top says how long it is
  const SkRect n = band(r);
  if (n.isEmpty()) return;
  const float in = ends ? 11 : 6;
  std::string say = len;
  if (textW(x, say, 10) + 2 * in + 2 > r.width()) say = say.substr(0, say.find("  "));  // "2 bars" alone
  const bool room = r.width() > textW(x, say, 10) + 2 * in + 2;
  if (room || ends) c->drawRect(n, fillP(a));
  if (room) textAt(c, x, say, n.left() + in, n.top() + 11.5f, 10, inkOnBlue());
}

void RangeBox::pickBox(SkCanvas* c, const Ctx&, const SkRect& r) {
  c->drawRect(r, fillP(withAlpha(SK_ColorWHITE, 0.05f)));
}
void RangeBox::lasso(SkCanvas* c, const Ctx&, const std::vector<SkPoint>& p) {
  if (p.size() > 2) c->drawPath(SkPath::Polygon({p.data(), p.size()}, true), fillP(withAlpha(SK_ColorWHITE, 0.05f)));
}

void RangeBox::ghost(SkCanvas* c) const {
  if (!fPart || !fMoved) return;
  const auto x = [&](double b) { return float((b - fS->view().x0) * fS->view().ppb); };
  const SkRect r = SkRect::MakeLTRB(x(fShape0.a1), fRest.r.top(), x(fShape0.b1), fRest.r.bottom());
  for (auto [col, w] : {std::pair{withAlpha(SK_ColorBLACK, 0.45f), 2.6f}, {withAlpha(SK_ColorWHITE, 0.7f), 1.2f}}) {  // colour: on any clip
    SkPaint p = lineP(col, w);
    p.setAntiAlias(true);
    const SkScalar on[] = {3, 4};
    p.setPathEffect(SkDashPathEffect::Make({on, 2}, 0));
    c->drawPath(rectPath(r), p);
  }
}

void RangeBox::draw(SkCanvas* c, const Ctx& x) {
  Rest R;
  if (fPart) R = fRest;
  else if (!rest(R) || !(fOn || R.lane) || R.r.width() < 24) return;
  if (const SkRect n = band(fS->rangeRect()); !n.isEmpty())  // the ends of the band: grips for the marquee alone
    for (float gx : {n.left(), n.right() - 7}) {
      c->drawRect(SkRect::MakeXYWH(gx, n.top(), 7, 15), fillP(mix(x.th.accent, SK_ColorWHITE, 0.25f)));
      c->drawRect(SkRect::MakeXYWH(gx + 3, n.top() + 4, 1, 7), fillP(mix(x.th.accent, SK_ColorBLACK, 0.45f)));
    }
  ghost(c);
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
    c->drawRect(r, fillP(fPart == g && !fDiamond ? x.th.accent : dark));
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
  for (const Spot& s : kDiamonds) {
    if (!fits(s, R.r)) continue;
    const SkPoint u = s.y == 0 || s.y == 1 ? q[s.y == 0 ? 0 : 3] : q[s.x == 0 ? 0 : 1], v = s.y == 0 || s.y == 1 ? q[s.y == 0 ? 1 : 2] : q[s.x == 0 ? 3 : 2];
    const float k = s.y == 0 || s.y == 1 ? s.x : s.y;
    c->save();
    c->translate(u.x() + (v.x() - u.x()) * k, u.y() + (v.y() - u.y()) * k);
    c->rotate(45);
    SkPaint rim = fillP(withAlpha(SK_ColorBLACK, 0.8f)), face = fillP(fDiamond == s.part ? x.th.accent : s.part == SqueezeL || s.part == SqueezeR ? 0xffffc46b : 0xff9fe3c5);  // colour: Ilja's pick ME3, orange squeezes, green slants
    rim.setAntiAlias(true);
    face.setAntiAlias(true);
    c->drawRect(SkRect::MakeLTRB(-4.2f, -4.2f, 4.2f, 4.2f), rim);
    c->drawRect(SkRect::MakeLTRB(-3, -3, 3, 3), face);
    c->restore();
  }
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
  const bool up = there && fS->more.empty() && (!fPart || fPart == Number) && !fS->timeline()->drawing() && rest(R);
  if (fTip->hidden() == up) fTip->setHidden(!up);
  if (up) {
    SkRect box = R.r;
    box.join(fS->rangeRect());  // under the whole marquee, not over its empty tracks or the lane its curve is in
    fTip->sync(box, fS->timeline()->area());
  }
  walk();
}

SkRect ArrTimeline::pickRect() const { return fG == G::Marquee ? fBox : fHand->pickBox(); }
SkRect ArrTimeline::pickArea() const {
  SkRect r = pickRect();
  if (fLasso.size() > 1) { SkRect b; b.setBounds({fLasso.data(), fLasso.size()}); r.join(b); }
  return r;
}

// ================================================================================================ the strip under it

namespace {
std::string pct(double v) { return std::to_string((int)std::lround(v * 100)) + " %"; }

// a number: pulled sideways it changes, a click types into it
class PctField : public TextField {
 public:
  PctField(RangeTip* t, RangeBox* b, bool strength) : TextField("", "", 54), fT(t), fB(b), fStrength(strength) { quiet = true; }
  Cursor cursorAt(SkPoint, uint32_t) const override { return focused() ? Cursor::Text : Cursor::SizeH; }
  std::string describe() const override { return fStrength ? "Strength" : "Length"; }
  bool canFocus() const override { return focused(); }  // a press does not take the keyboard yet: it may be a pull
  std::string hintAt(SkPoint) const override { return focused() ? "Enter: take it · Escape: as it was" : "Drag sideways: change it · Shift: finer · Click: type a number"; }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (focused() && !fDown) return TextField::pointer(e, p);
    if (e.kind == PointerEvent::Down) {
      if (e.button != 0) return false;
      fDown = true;
      fPulled = false;
      fX = winRect().left() + p.x();
      return true;
    }
    if (!fDown) return false;
    const float dx = winRect().left() + p.x() - fX;
    if (e.kind == PointerEvent::Move) {
      if (!fPulled && std::fabs(dx) < 3) return true;
      if (!fPulled && !(fPulled = fB->numberDown())) { fDown = false; return true; }
      fB->numberDrag(fStrength, dx / 100 * (e.mods & kShift ? kFine : 1));
      return true;
    }
    if (e.kind == PointerEvent::Up) {
      fDown = false;
      if (fPulled) fB->numberUp();
      else { focus(); selectAll(); }
    }
    return true;
  }
  void focusChanged() override {
    TextField::focusChanged();
    if (!focused()) fT->apply();
  }

 private:
  RangeTip* fT;
  RangeBox* fB;
  bool fStrength, fDown = false, fPulled = false;
  float fX = 0;
};

// a button that is a small picture (on a 14 grid) or a sign
class SignButton : public Button {
 public:
  SignButton(const char* name, const char* sign, const char* path, std::function<void()> f) : Button(sign, std::move(f)), fName(name) {
    padding(3, path ? 0 : 5);
    minWidth(26);
    quiet = true;
    glows = false;
    if (path) fPath = SkParsePath::FromSVGString(path).value_or(SkPath());
  }
  std::string describe() const override { return fName; }
  void paint(SkCanvas* c, const Ctx& x) override {
    Button::paint(c, x);
    if (fPath.isEmpty()) return;
    SkPaint p = lineP(on() ? (x.th.flat ? x.th.onAccent : 0xffffffff) : x.th.btnInk, 1.4f);
    p.setAntiAlias(true);
    p.setStrokeCap(SkPaint::kRound_Cap);
    p.setStrokeJoin(SkPaint::kRound_Join);
    c->save();
    c->translate(bounds().centerX() - 7, bounds().centerY() - 7);
    c->drawPath(fPath, p);
    c->restore();
  }

 private:
  const char* fName;
  SkPath fPath;
};
}  // namespace

RangeTip::RangeTip(ArrangeScreen* s, RangeBox* b) : Box(Box::Panel2, 4, false), fS(s), fB(b) {
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  row().alignItems(1).gap(5).padding(2, 7);
  auto field = [&](const char* name, bool strength, const char* tip) {
    add<Label>(name, 1, Label::Mut)->oneLine();
    TextField* f = add<PctField>(this, b, strength);
    f->tip = tip;
    f->onEnter = [this](const std::string&) { leave(); };
    return f;
  };
  length = field("Length", false, "How long it is, in percent: pull it sideways, or click and type");
  strength = field("Strength", true, "How strong it is, in percent: louder, harder, a bigger curve. Below 0 = upside down");
  auto button = [&](const char* name, const char* sign, const char* path, const char* tip, std::function<void()> f) {
    Button* q = add<SignButton>(name, sign, path, std::move(f));
    q->tip = tip;
    return q;
  };
  half = button("Half as long", "\xC2\xBD", nullptr, "Half as long", [this] { fB->doOp("shorter"); });
  twice = button("Twice as long", "\xC3\x97" "2", nullptr, "Twice as long", [this] { fB->doOp("longer"); });
  back = button("Backwards", "", "M12 4H4l3-3M2 10h8l-3 3", "Backwards", [this] { fB->turnTime(); });
  over = button("Upside down", "", "M4 12V4L1 7M10 2v8l3-3", "Upside down: curves and melodies turn over", [this] { fB->turnOver(); });
  soft = button("Soft edges", "", "M1 11C4 11 4 3 7 3s3 8 6 8", "Soft edges: the change fades in and out at both ends", [this] { fB->setSoft(fB->shape().soft > 0 ? 0 : 0.25); });
}

void RangeTip::sync(const SkRect& box, const SkRect& space) {
  const RangeShape& s = fB->shape();
  const std::string l = pct(s.length()), t = pct(s.strength());
  // what is being typed stays, and so does its selection
  if (length->value() != l && (!length->focused() || length->value() == fL)) length->setValue(l);
  if (strength->value() != t && (!strength->focused() || strength->value() == fT)) strength->setValue(t);
  fL = l;
  fT = t;
  back->setOn(s.back);
  over->setOn(s.strength() < 0);
  soft->setOn(s.soft > 0);
  fBox = box;
  fSpace = space;
  if (fB->held() != RangeBox::Number) stand();  // while a number is pulled it stays under the pointer
}

void RangeTip::laidOut() { if (fB->held() != RangeBox::Number) stand(); }

// under the box, else over it, else inside at its foot
void RangeTip::stand() {
  const SkRect &box = fBox, &space = fSpace;
  const float w = std::max(frame().width(), 60.f), h = std::max(frame().height(), 28.f);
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

void RangeTip::leave() { fS->focus(); }  // the field takes what was typed as it loses the keyboard

void RangeTip::apply() {
  if (hidden() || !fS->range.on() || fB->held()) return;
  const std::string l = length->value(), t = strength->value();
  if (l != fL) { fL = l; if (const double v = std::atof(l.c_str()); v > 0) fB->setLength(v / 100); }
  else if (t != fT) { fT = t; if (!t.empty()) fB->setStrength(std::atof(t.c_str()) / 100); }
  length->setValue(pct(fB->shape().length()));
  strength->setValue(pct(fB->shape().strength()));
  fL = length->value();
  fT = strength->value();
}

bool RangeTip::key(const KeyEvent& e) {
  if (e.down && e.key == Key::Escape && (length->focused() || strength->focused())) { length->setValue(fL); strength->setValue(fT); leave(); return true; }
  return Box::key(e);
}

bool RangeTip::pointer(const PointerEvent& e, SkPoint p) {
  if (e.button == 1 && e.kind == PointerEvent::Down) { fS->rangeMenu({winRect().left() + p.x(), winRect().top() + p.y()}); return true; }
  return Box::pointer(e, p) || e.kind == PointerEvent::Down;  // a press between the buttons does not reach the song
}

}  // namespace fn::ui
