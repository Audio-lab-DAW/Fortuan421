// Fortuan Native: a whole automation line up or down (Ilja, 25 Dec 2026; the sums are in song/auto_trim.h).
//   - the fader in the lane's header (ArrHeaders calls trimHold / trimTo / trimDrop)
//   - the trim line: a faint yellow hairline behind the automation. Nearly invisible while nothing is trimmed. A dot on it bends the
//     amount there; the rest of the line stays (the dot brings two of its own along, a quarter of what is seen to each side)
//   - the line where the playhead is: drag it to set what is heard now, the whole line goes with it, and the fader too
// As with every hand on a lane only the typed copy changes while something is held, and the song gets one undo step on release.
#include <algorithm>
#include <cmath>

#include "arrange/draw_util.h"
#include "arrange/lane_hand.h"
#include "song/auto_trim.h"
#include "song/knobs.h"
#include "song/part_macros.h"
#include "song/shape.h"

namespace fn::ui {
using song::Pt;

namespace {
constexpr float kLeast = 30;            // a lane lower than this shows no trim line
constexpr float kDot = 7, kLine = 3.5f; // how near the pointer has to be
constexpr float kGrabA = 6, kGrabB = 22;  // the grip beside the playhead
}  // namespace

std::string LaneHand::trimPid(int ti, int li) const {
  const song::Song* S = fS->song();
  if (!S || ti < 0 || ti >= (int)S->tracks.size() || li < 0 || li >= (int)S->tracks[ti].lanes.size()) return {};
  const song::Lane& L = S->tracks[ti].lanes[li];
  if (!L.param || L.take >= 0 || L.liveOnly) return {};
  const std::string pid = L.key.substr(2);
  const auto it = S->pauto.find(pid);
  return it == S->pauto.end() || it->second.empty() ? std::string() : pid;
}
const song::AutoTrim& LaneHand::trimAt(const std::string& pid) const {
  static const song::AutoTrim none;
  const auto it = fS->song()->trims.find(pid);
  return it == fS->song()->trims.end() ? none : it->second;
}

// ---------------------------------------------------------------------------------------------------- held

bool LaneHand::trimHold(int ti, int li) {
  const std::string pid = trimPid(ti, li);
  if (pid.empty()) return false;
  fTrimPid = pid;
  fTrim0 = fTrim = fS->song()->trimOf(pid);
  fTrimTrack = fS->song()->tracks[ti].id;
  fTrimMoved = false;
  return true;
}
void LaneHand::trimPut() {
  song::Song* S = fS->song();
  S->trims[fTrimPid] = fTrim;
  Line l;
  l.track = fTrimTrack;
  l.key = "p:" + fTrimPid;
  fTrimMoved = true;
  put(l, song::trimBake(fTrim.base, fTrim, song::trimInDb(fTrimPid)));
  fS->trimShown(fTrimTrack, l.key);
}
void LaneHand::trimTo(double level) {
  if (fTrimPid.empty()) return;
  const double most = song::trimMost(fTrimPid);
  level = std::clamp(level, -most, most);
  if (level == fTrim.level) return;
  fTrim.level = level;
  trimPut();
}
void LaneHand::trimDrop(const char* label) {
  if (fTrimPid.empty()) return;
  const std::string pid = fTrimPid;
  fTrimPid.clear();
  fTrimIdx = -1;
  if (fTrimMoved) {
    song::Song* S = fS->song();
    S->setTrim(S->trackIndex(fTrimTrack), pid, fTrim, label);
    fS->autoChanged();
  } else touch(fTrimTrack, "p:" + pid);
}
bool LaneHand::trimSet(int ti, int li, double level) {
  if (!trimHold(ti, li)) return false;
  trimTo(level);
  trimDrop(level == 0 ? "Trim back to 0" : "Trim automation");
  return true;
}
bool LaneHand::trimStraight(int ti, int li) {
  if (!trimHold(ti, li)) return false;
  if (!fTrim.dots.empty()) { fTrim.dots.clear(); trimPut(); }
  trimDrop("Straight trim line");
  return true;
}

// ---------------------------------------------------------------------------------------------------- under the pointer

// the amount on the trim line's own scale: the fader's travel from the bottom of the lane to its top
float LaneHand::trimY(double by, const std::string& pid, float y, float h) const { return yOf(std::clamp(0.5 + by / (2 * song::trimFader(pid)), 0.0, 1.0), y, h, true); }

LaneHand::TrimHit LaneHand::trimHit(int ti, int li, SkPoint p) const {
  TrimHit r;
  const Place P = place(ti, li);
  const std::string pid = trimPid(ti, li);
  if (pid.empty() || !P.L || P.h < 18) return r;
  const Line l = lineAt(P, beatAt(p.x()), false);
  const song::AutoTrim& t = trimAt(pid);
  int near = -1;
  float reach = kDot;
  for (size_t i = 0; i < t.dots.size() && P.h >= kLeast; ++i)
    if (const float d = std::hypot(xOf(t.dots[i].b) - p.x(), trimY(t.level + t.dots[i].v, pid, P.top, P.h) - p.y()); d <= reach) { reach = d; near = (int)i; }
  if (const int k = dotAt(l, P, p, 6); k >= 0) {  // the nearer dot; the automation's own when both are as near
    const Pt& q = (*points(l))[(size_t)k];
    if (near < 0 || std::hypot(xOf(q.b + origin(l)) - p.x(), yOf(q.v, P.top, P.h, true) - p.y()) <= reach + 0.5f) return r;
  }
  if (const auto v = fS->liveValues.find(fS->song()->tracks[ti].id + "|" + P.L->key); v != fS->liveValues.end()) {
    const float dx = p.x() - xOf(fS->playBeat()), dy = std::fabs(p.y() - yOf(v->second, P.top, P.h, true));
    if (dy <= 9 && dx >= -kGrabA && dx <= kGrabB) { r.what = TrimHit::Playhead; return r; }
  }
  if (P.h < kLeast) return r;
  if (near >= 0) { r.what = TrimHit::Dot; r.dot = near; return r; }
  const double b = beatAt(p.x());
  const std::vector<Pt>* q = points(l);
  if (b < 0 || !q || q->empty() || b < q->front().b ||  // (left of the first dot the lane is background)
      segAt(l, P, p, kLine) >= 0 || bendAt(l, P, p) >= 0) return r;
  if (std::fabs(trimY(t.at(b), pid, P.top, P.h) - p.y()) <= kLine) r.what = TrimHit::Trail;
  return r;
}

void LaneHand::trimHover(SkPoint p, const ArrHit& h) {
  TrimHit t;
  std::string at;
  if (h.zone == ArrHit::Lane && !active()) { t = trimHit(h.track, h.lane, p); if (t.what) at = trimPid(h.track, h.lane); }
  if (t.what == fTrimHot.what && t.dot == fTrimHot.dot && at == fTrimHotPid) return;
  if (!fTrimHotPid.empty()) touch(song::pidTrack(fTrimHotPid), "p:" + fTrimHotPid);
  fTrimHot = t;
  fTrimHotPid = at;
  if (!at.empty()) touch(song::pidTrack(at), "p:" + at);
}

// ---------------------------------------------------------------------------------------------------- the hand

bool LaneHand::trimPress(const PointerEvent& e, SkPoint p, const Place& P, const Line& l) {
  const TrimHit h = trimHit(P.track, P.lane, p);
  if (!h.what || (e.mods & kPrimary)) return false;
  if (h.what == TrimHit::Trail && !(e.mods & kAlt)) {  // up or down pulls the trim line, sideways draws as anywhere else in the lane
    fWaitE = e;
    fWaitL = l;
    fG = G::TrimWait;
    return true;
  }
  if (!trimHold(P.track, P.lane)) return false;
  if (any()) clearSelection();
  const float span = std::max(1.f, P.h - 8);
  fTrimSpan = span;
  if (h.what == TrimHit::Playhead || (h.what == TrimHit::Trail && (e.mods & kAlt))) {
    const double b = h.what == TrimHit::Playhead ? fS->playBeat() : beatAt(p.x());
    fTrimV0 = song::ptsAt(fS->song()->pauto[fTrimPid], b, 0);
    fG = G::Lift;
  } else {
    if (e.clicks >= 2) { trimDelete(h.dot); fG = G::None; return true; }
    fG = G::TrimDot;
    fTrimIdx = h.dot;
  }
  touch(fPT, fPK);
  return true;
}
// the press on the trim line turns out to be a pull (or a click): a dot comes where it was. false = the hand goes sideways, it draws
bool LaneHand::trimStart(SkPoint p) {
  const Place P = place(fPT, fPK);
  if (std::fabs(p.x() - fP0.x()) > std::fabs(p.y() - fP0.y())) {
    fG = G::None;
    fNoTrim = true;
    press(fWaitE, fP0, P, fWaitL, nullptr);
    fNoTrim = false;
    return false;
  }
  fG = G::None;
  if (!trimHold(P.track, P.lane)) return true;
  if (any()) clearSelection();
  fTrimSpan = std::max(1.f, P.h - 8);
  fTrimIdx = trimAdd(beatAt(fP0.x()));
  trimPut();
  fG = G::TrimDot;
  return true;
}

// a new dot on the trim line, with one of its own on each side where the line has none near: only that part bends
int LaneHand::trimAdd(double b) {
  std::vector<Pt>& D = fTrim.dots;
  const double wide = std::max(1.0, fT->area().width() / fS->view().ppb / 4);
  b = std::max(0.0, fS->snapBeat(b, !fS->snapOpt.dots));
  const song::AutoTrim was = fTrim;
  auto put = [&](double at) {
    Pt q;
    q.b = std::round(at * 1e4) / 1e4;
    q.v = was.at(at) - was.level;
    D.insert(std::upper_bound(D.begin(), D.end(), q.b, [](double x, const Pt& y) { return x < y.b; }), q);
  };
  const bool left = std::any_of(D.begin(), D.end(), [&](const Pt& q) { return q.b < b && q.b >= b - wide; });
  const bool right = std::any_of(D.begin(), D.end(), [&](const Pt& q) { return q.b > b && q.b <= b + wide; });
  if (!left && b > 0.01) put(std::max(0.0, b - wide));
  if (!right) put(b + wide);
  put(b);
  for (size_t i = 0; i < D.size(); ++i) if (std::fabs(D[i].b - b) < 1e-3) return (int)i;
  return -1;
}
void LaneHand::trimDelete(int i) {
  if (i < 0 || i >= (int)fTrim.dots.size()) { trimDrop("Trim automation"); return; }
  fTrim.dots.erase(fTrim.dots.begin() + i);
  // what is left says nothing: a straight line again
  if (std::all_of(fTrim.dots.begin(), fTrim.dots.end(), [](const Pt& q) { return std::fabs(q.v) < 1e-6; })) fTrim.dots.clear();
  trimPut();
  trimDrop("Delete trim dot");
}

void LaneHand::trimDrag(const PointerEvent& e, SkPoint p) {
  const bool db = song::trimInDb(fTrimPid);
  const double up = double(fP0.y() - p.y()) / fTrimSpan * (e.mods & kShift ? 0.2 : 1);
  if (fG == G::Lift) {  // the line stays under the hand where it was taken
    const double by = db && fTrimV0 <= 0.001 ? up * 2 * song::trimFader(fTrimPid) : song::trimFor(fTrimV0, std::clamp(fTrimV0 + up, 0.0, 1.0), db);
    trimTo(std::round((fTrim0.level + by) * (db ? 10 : 100)) / (db ? 10 : 100));
    return;
  }
  std::vector<Pt>& D = fTrim.dots;
  if (fTrimIdx < 0 || fTrimIdx >= (int)D.size()) return;
  Pt& q = D[(size_t)fTrimIdx];
  const double F = song::trimFader(fTrimPid), y = vOf(p.y(), place(fPT, fPK).top, fTrimSpan + 8, true);
  double by = std::clamp((y - 0.5) * 2 * F, -F, F) - fTrim.level;
  if (std::fabs(by) < F * 0.02) by = 0;  // it holds a little where nothing is bent
  q.v = std::round(by * (db ? 10 : 100)) / (db ? 10 : 100);
  if (std::fabs(p.x() - fP0.x()) >= 3) {
    const double lo = fTrimIdx ? D[(size_t)fTrimIdx - 1].b + 0.05 : 0, hi = fTrimIdx + 1 < (int)D.size() ? D[(size_t)fTrimIdx + 1].b - 0.05 : 1e9;
    q.b = std::clamp(fS->snapBeat(beatAt(p.x()), (e.mods & kAlt) || !fS->snapOpt.dots), lo, std::max(lo, hi));
  }
  trimPut();
}

// ---------------------------------------------------------------------------------------------------- the picture

void LaneHand::drawTrim(SkCanvas* c, const Ctx& x, int ti, int li, float y, float h) {
  const std::string pid = trimPid(ti, li);
  if (pid.empty()) return;
  const Theme& th = x.th;
  const song::AutoTrim& t = trimAt(pid);
  const bool held = fTrimPid == pid, hot = fTrimHotPid == pid && fTrimHot.what != TrimHit::Playhead;
  const bool off = fS->song()->tracks[ti].lanes[li].off;
  const SkColor col = off ? th.dis : th.warn;
  if (h >= kLeast) {
    // nothing trimmed: hardly there. Trimmed: seen, but behind the automation. In the hand or under it: clear
    const float a = held ? 0.8f : hot ? 0.55f : t.none() ? 0.09f : 0.4f;
    const SkRect r = c->getLocalClipBounds();
    const float x0 = std::max(r.left() - 2, xOf(0)), x1 = r.right() + 2;
    if (x1 > x0) {
      SkPath path;
      path.moveTo(x0, trimY(t.at(beatAt(x0)), pid, y, h));
      if (!t.dots.empty()) for (float q = x0 + 3; q < x1; q += 3) path.lineTo(q, trimY(t.at(beatAt(q)), pid, y, h));
      path.lineTo(x1, trimY(t.at(beatAt(x1)), pid, y, h));
      hairPath(c, path, withAlpha(col, a));
    }
    for (size_t i = 0; i < t.dots.size(); ++i) {
      const float q = xOf(t.dots[i].b);
      if (q < r.left() - 6 || q > r.right() + 6) continue;
      const bool on = (held && (int)i == fTrimIdx) || (hot && fTrimHot.what == TrimHit::Dot && (int)i == fTrimHot.dot);
      c->drawCircle(q, trimY(t.level + t.dots[i].v, pid, y, h), on ? 3.6f : 2.4f, fillP(withAlpha(col, on ? 1 : std::max(a, 0.5f))));
      if (held && on) trimSay(c, x, song::trimText(t.level + t.dots[i].v, song::trimInDb(pid)), q, trimY(t.level + t.dots[i].v, pid, y, h), y, h);
    }
    if (hot && fTrimHot.what == TrimHit::Trail && !held) {  // where a dot would come
      const double b = std::max(0.0, fS->snapBeat(beatAt(fTrimP.x()), !fS->snapOpt.dots));
      c->drawCircle(xOf(b), trimY(t.at(b), pid, y, h), 3.2f, fillP(withAlpha(col, 0.8f)));
    }
  }
}

// the grip beside the playhead, while the pointer is on it (the dot itself is the playhead's own, playhead_live.cpp)
void LaneHand::drawGrip(SkCanvas* c, const Ctx& x, int ti, int li, float px, float cy, float y, float h) {
  const std::string pid = trimPid(ti, li);
  const bool held = fG == G::Lift && !pid.empty() && pid == fTrimPid;
  if (pid.empty() || (!held && !(fTrimHotPid == pid && fTrimHot.what == TrimHit::Playhead))) return;
  const SkColor col = x.th.warn;
  const float gx = px + 14;
  cy = std::clamp(cy, y + 9, y + h - 9);
  SkPaint g = lineP(col, 1.5f);
  g.setAntiAlias(true);
  for (int s : {-1, 1}) {
    c->drawLine(gx - 3, cy + s * 3.f, gx, cy + s * 6.f, g);
    c->drawLine(gx, cy + s * 6.f, gx + 3, cy + s * 3.f, g);
  }
  if (held) trimSay(c, x, song::trimText(fTrim.level, song::trimInDb(pid)), gx, cy, y, h);
}
void LaneHand::trimSay(SkCanvas* c, const Ctx& x, const std::string& t, float px, float cy, float y, float h) const {
  const float tw = textW(x, t, 10) + 8, lx = px + 10, ty = std::clamp(cy - 7, y + 1, std::max(y + 1, y + h - 15));
  c->drawRect(SkRect::MakeXYWH(lx, ty, tw, 14), fillP(x.th.tip));
  textAt(c, x, t, lx + 4, ty + 10.5f, 10, x.th.tipInk);
}

std::string LaneHand::trimHint(int ti, int li, SkPoint p) const {
  switch (trimHit(ti, li, p).what) {
    case TrimHit::Playhead: return "Drag up or down: set the value at the playhead, the whole line goes with it · Shift: fine";
    case TrimHit::Dot: return "Trim dot · Drag: raise or lower the automation here · Double-click or right-click: delete it";
    case TrimHit::Trail: return "Trim line · Click: a dot · Drag up or down: raise or lower the automation here · Alt: the whole line";
    default: return {};
  }
}

}  // namespace fn::ui
