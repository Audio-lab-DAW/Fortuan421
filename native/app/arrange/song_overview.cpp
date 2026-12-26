
#include "core/ui/label_text.h"// Fortuan Native (task SOV): the song overview (see song_overview.h).
#include "arrange/song_overview.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <utility>

#include "arrange/arrange.h"
#include "arrange/sections.h"
#include "arrange/audio_bar.h"
#include "arrange/draw_util.h"
#include "mixer/blind.h"
#include "arrange/lane_hand.h"
#include "arrange/master_map.h"
#include "arrange/warp_bar.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkMatrix.h"
#include "include/core/SkRRect.h"
#include "include/core/SkSurface.h"
#include "song/shape.h"
#include "yoga/Yoga.h"

namespace fn::ui {


namespace {
constexpr float kEdge = 6;           // room before the song's start
constexpr double kTime = 0.26;       // the movement by time, as the zoom into a clip has it: quartic, a soft landing
constexpr double kBand = 0.6;        // the way in by zoom, as the log of a factor
constexpr double kBack = 0.45, kQuick = 0.25;  // the way out, and the least of it right after the way in
constexpr double kLinger = 0.7, kMore = 0.3;   // in it for longer than this (seconds): it takes this much more zoom before the way out begins
constexpr double kStill = 0.2, kSettle = 0.45;  // left halfway: after this long the rest goes by time
constexpr double kWide = 0.45, kThin = 0.25;  // the far end: the song's share of the width; the least while the tracks still get thinner
constexpr double kShort = 64;        // a shorter song counts as this many beats, or a loop of four bars would end the zoom at once
constexpr double kRest = 0.25, kPush = 0.35, kForget = 1;  // at the far end: a pause, then this much (log) opens it; a push is forgotten after this long
float soft(float t) { t = std::clamp(t, 0.f, 1.f); return t * t * (3 - 2 * t); }
float lerp(float a, float b, float k) { return a + (b - a) * k; }
void mixIn(uint64_t& h, uint64_t v) { h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2); }

// an automation in beats across and 0..1 down; bends and shapes as short lines, dots that say nothing new left away
SkPath linePath(const std::vector<song::Pt>& p, double from, double to, double o, double step) {
  SkPath q;
  auto Y = [](double v) { return float(1 - std::clamp(v, 0.0, 1.0)); };
  q.moveTo(float(from + o), Y(song::ptsAt(p, from, p[0].v)));
  double lastB = -1e18, lastV = -1;
  for (size_t i = 0; i < p.size(); ++i) {
    if (p[i].b > to) break;
    if (p[i].b >= from && (p[i].b - lastB >= step || std::fabs(p[i].v - lastV) > 0.02)) {
      q.lineTo(float(p[i].b + o), Y(p[i].v));
      lastB = p[i].b;
      lastV = p[i].v;
    }
    if (i + 1 == p.size() || (p[i].c == 0 && p[i].s.empty())) continue;
    const double a = std::max(from, p[i].b), b = std::min(to, p[i + 1].b);
    const int n = std::clamp(int((b - a) / step), 0, 48);
    for (int k = 1; k < n; ++k) { const double at = a + (b - a) * k / n; q.lineTo(float(at + o), Y(song::ptsAt(p, at, 0))); }
  }
  q.lineTo(float(to + o), Y(song::ptsAt(p, to, p.back().v)));
  return q;
}
}  // namespace

SongOverview::SongOverview(ArrangeScreen* s) : fS(s) {
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  for (YGEdge e : {YGEdgeLeft, YGEdgeTop, YGEdgeRight, YGEdgeBottom}) YGNodeStyleSetPosition(node(), e, 0);
  setHidden(true);
  outset = 0;
  scrolls = 7;
  coversMeters = true;
}

void SongOverview::place() {  // docked analysers beside the arrangement stay free
  if (hidden() || !parent()) return;
  SkRect r = fS->fLeftV->frame();
  r.join(fS->fRightV->frame());
  const float l = r.left(), e = std::max(0.f, parent()->bounds().width() - r.right());
  if (YGNodeStyleGetPosition(node(), YGEdgeLeft).value == l && YGNodeStyleGetPosition(node(), YGEdgeRight).value == e) return;
  YGNodeStyleSetPosition(node(), YGEdgeLeft, l);
  YGNodeStyleSetPosition(node(), YGEdgeRight, e);
  relayout();
}

// ---------------------------------------------------------------------------------------------- where things are

float SongOverview::plotL() const { return fS->headersRight() ? 0 : kCol; }
float SongOverview::plotR() const { return bounds().width() - (fS->headersRight() ? kCol : 0); }
SkRect SongOverview::loudRect() const {
  const SkRect b = bounds();
  return SkRect::MakeLTRB(plotL(), b.height() - std::clamp(b.height() * 0.13f, 34.f, 76.f), plotR(), b.height());
}
float SongOverview::tracksB() const { return loudRect().top(); }
SkRect SongOverview::chipRect() const { return SkRect::MakeXYWH((fS->headersRight() ? plotR() : 0) + 8, 7, 84, 20); }
float SongOverview::xOf(double b) const { return plotL() + float((b - fX0) * fPpb); }
double SongOverview::beatAt(float x) const { return fX0 + (x - plotL()) / fPpb; }
int SongOverview::rowOf(int t) const { return t >= 0 && t < (int)fRowOf.size() ? fRowOf[(size_t)t] : -1; }
SkRect SongOverview::rowRect(int t) const {
  const int r = rowOf(t);
  return r < 0 ? SkRect::MakeEmpty() : SkRect::MakeLTRB(plotL(), kTop + fTops[(size_t)r] * fRh - fSy, plotR(), kTop + fTops[(size_t)r + 1] * fRh - fSy);
}
SkRect SongOverview::clipRect(int t, int ci) const {
  SkRect r = rowRect(t);
  if (r.isEmpty()) return r;
  const song::Clip& c = fS->song()->tracks[(size_t)t].clips[(size_t)ci];
  r.fLeft = xOf(c.start);
  r.fRight = std::max(r.fLeft + 1.5f, xOf(c.start + c.len) - 0.5f);
  r.fBottom = r.fTop + r.height() * fRows[(size_t)rowOf(t)].body;
  r.fBottom -= std::min(1.5f, r.height() * 0.15f);
  return r;
}
int SongOverview::trackAt(float y) const {
  if (y < kTop || y >= tracksB()) return -1;
  float in;
  const int r = rowUnder(y, in);
  return r >= 0 && in >= 0 && in < 1 ? fRows[(size_t)r].track : -1;
}
int SongOverview::rowUnder(float y, float& in) const {
  in = 0;
  if (fRows.empty()) return -1;
  const float at = (y - kTop + fSy) / fRh;
  const int r = std::clamp(int(std::upper_bound(fTops.begin(), fTops.end(), at) - fTops.begin()) - 1, 0, (int)fRows.size() - 1);
  in = (at - fTops[(size_t)r]) / std::max(1e-3f, fTops[(size_t)r + 1] - fTops[(size_t)r]);
  return r;
}
void SongOverview::layRows() {
  fTops.assign(1, 0);
  const float unit = std::max(1.f, fS->view().rowH * fS->view().scale);
  for (Row& r : fRows) {
    const float h = tall(r.track);
    fTops.push_back(fTops.back() + (fLike ? h / unit : 1));
    // opened by zoom, a track keeps the room of its open lanes and their lines stay in them (Ilja, 25 Dec 2026: it did not
    // lie over what was there before)
    r.lanes = fLike ? (int)fS->lanesShown(r.track) : 0;
    r.body = r.lanes && h > 0 ? fS->rowHeight(r.track) / h : 1;
    const auto& lanes = fS->song()->tracks[(size_t)r.track].lanes;
    for (Line& l : r.lines) {
      l.lane = -1;
      for (int i = 0; i < r.lanes; ++i) if (lanes[(size_t)i].key == l.key) { l.lane = i; break; }
    }
  }
}
float SongOverview::tall(int t) const { return fLike ? fS->rowTop(t + 1) - fS->rowTop(t) : fS->rowHeight(t); }
double SongOverview::songEnd() const {
  double end = fS->song()->endBeat;
  for (const auto& [id, pts] : fS->song()->pauto) if (!pts.empty()) end = std::max(end, pts.back().b);
  return end;
}
bool SongOverview::hit(SkPoint p, int& t, int& ci) const {
  t = trackAt(p.y());
  ci = -1;
  if (t < 0 || p.x() < plotL() || p.x() > plotR()) return false;
  const auto& clips = fS->song()->tracks[(size_t)t].clips;
  for (int i = (int)clips.size() - 1; i >= 0; --i) {  // the last one lies on top; a tiny clip can be hit a little beside it
    const SkRect r = clipRect(t, i);
    const float more = std::max(0.f, (6 - r.width()) / 2);
    if (p.x() >= r.left() - more && p.x() < r.right() + more) { ci = i; return true; }
  }
  return false;
}

double SongOverview::fitPpb() const { return std::max(20.f, plotR() - plotL()) * 0.94 / std::max(16.0, songEnd()); }
float SongOverview::fitRow() const {
  return std::clamp((tracksB() - kTop) / std::max<size_t>(1, fRows.size()), 3.f, 64.f);
}
double SongOverview::farEnd(bool tall) const {
  if (!byZoom || !fS->song()) return ArrangeScreen::kPpbMin;
  const double all = fS->timelineWidth() / std::max(kShort, songEnd());
  double p = all * kWide;
  if (tall && !fS->collapsed) {  // where the tracks are at their lowest
    const ArrView& v = fS->view();
    const bool same = fS->fTallPpb == v.ppb && fS->fTallRow.shown == v.scale;
    p = std::clamp(v.ppb * fS->minTrackScale() / std::max(1e-6, same ? fS->fTallRow.raw : (double)v.scale), all * kThin, p);
  }
  return std::max(ArrangeScreen::kPpbMin, p);
}

double SongOverview::pastEnd(double f, bool arrived) {
  const double t = now(), gap = t - fEndT, p = fS->view().ppb;
  fEndT = t;
  if (arrived || std::fabs(p / std::max(1e-9, fEndPpb) - 1) > 1e-5) {
    fEndPpb = p;
    fEndLog = 0;
    fEndNew = false;
    return 1;
  }
  if (gap >= kRest || Tween::instant) fEndNew = true;  // without movements by time every step is one of its own
  if (!fEndNew) return 1;
  if (gap >= kForget) fEndLog = 0;
  const double was = fEndLog;
  fEndLog -= std::log(f);
  return fEndLog <= kPush ? 1 : std::exp(std::max(was, kPush) - fEndLog);
}

void SongOverview::clampView() {
  const float w = std::max(1.f, plotR() - plotL()), h = std::max(1.f, tracksB() - kTop);
  // freely past the ends, but a piece of the song always stays in sight
  fX0 = std::clamp(fX0, -w * 0.8 / fPpb, std::max(0.0, songEnd() - w * 0.1 / fPpb));
  fSy = std::clamp(fSy, std::min(0.f, -(h - fRh)), std::max(0.f, (fTops.back() - 1) * fRh));
}

// ---------------------------------------------------------------------------------------------- opening and leaving

double SongOverview::bandEnd() const { return fLeaveAt * std::exp(-kBand); }

SongOverview::Geo SongOverview::geo() const {
  const ArrView& v = fS->view();
  const SkRect me = winRect(), tl = fS->timeline()->winRect();
  const float ax = tl.left() - me.left(), ay = tl.top() - me.top(), W = bounds().width();
  const bool right = fS->headersRight();
  Geo g;
  g.k = fTimed ? fK : fBand ? soft(fS1) : 1;
  g.q = fBand ? float(fPpb / v.ppb) : 1;  // the arrangement's picture shrinks with the zoom
  g.qy = fBand ? rowsAt(fPpb) / rowsAt(v.ppb) : 1;
  const double a = v.ppb * g.q;
  g.ppb = g.k <= 0 ? a : g.k >= 1 ? fPpb : std::exp(std::log(a) + (std::log(fPpb) - std::log(a)) * g.k);
  // one zoom from the one to the other: how far things have moved goes with the scale
  g.w = std::fabs(std::log(a / fPpb)) < 1e-3 ? g.k : float((a - g.ppb) / (a - fPpb));
  g.x0 = lerp(fAt.x() + g.q * (ax - float(v.x0 * v.ppb) - fAt.x()), plotL() - float(fX0 * fPpb), g.w);
  g.col = lerp(right ? W - ax - tl.width() : ax, kCol, g.w);
  g.pl = right ? 0 : g.col;
  g.pr = right ? W - g.col : W;
  g.top = lerp(ay, kTop, g.w);
  const float H = bounds().height(), under = std::max(H, area().bottom()), m = fAt.y() + g.qy * (ay + fS->masterTop() - v.y0 - fAt.y());
  g.bot = lerp(std::clamp(m, ay, under), tracksB(), g.w);  // the arrangement goes on under the floating panels
  g.low = lerp(std::clamp(m + g.qy * (v.masterH - ArrangeScreen::kAddH), ay, under), H, g.w);
  return g;
}

void SongOverview::rowAt(const Geo& g, int i, float& y, float& h) const {
  y = kTop + fTops[(size_t)i] * fRh - fSy;
  h = (fTops[(size_t)i + 1] - fTops[(size_t)i]) * fRh;
  if (g.w >= 1) return;
  const int t = fRows[(size_t)i].track;
  const float ay = fS->timeline()->winRect().top() - winRect().top();
  y = lerp(fAt.y() + g.qy * (ay + fS->rowTop(t) - fS->view().y0 - fAt.y()), y, g.w);
  h = lerp(tall(t) * g.qy, h, g.w);
}

// zoomed out past the far end: from here the zoom itself carries the picture over
void SongOverview::pushed(double f, float x, float y, bool tall, bool arrived) {
  if (!byZoom || !(f < 1) || fOn || !fS->song()) return;
  f = pastEnd(f, arrived);
  if (!(f < 1)) return;
  land();
  begin();
  const ArrView& v = fS->view();
  const SkRect me = winRect(), tl = fS->timeline()->winRect();
  fPpb = fLeaveAt = v.ppb;
  fInRow = v.rowH * v.scale;
  fRawRow = tall && fS->fTallPpb == v.ppb && fS->fTallRow.shown == v.scale ? fS->fTallRow.raw * v.rowH : fInRow;
  // nothing moves but the zoom itself: every track and bar is where the arrangement has it (Ilja, 23 Dec 2026)
  fLike = true;
  layRows();
  fRh = fInRow;
  fX0 = beatAt(tl.left() - me.left()) - fX0;  // beats from the plot's edge to the timeline's
  fX0 = v.x0 - fX0;
  fSy = fRows.empty() ? 0 : kTop - (tl.top() - me.top() + fS->rowTop(fRows[0].track) - v.y0);
  // out until all tracks fit, and then some
  fMinPpb = bandEnd() * std::min(0.6, 0.95 * (tracksB() - kTop) / std::max(1.0, fTops.back() * fRh * std::exp(-kBand)));
  fAt = {x + tl.left() - me.left(), y + tl.top() - me.top()};
  fTall = tall;
  if (Tween::instant) {
    scaleTo(bandEnd(), fAt.x(), fAt.y());
    show(false);
  } else {
    fBand = true;
    fOut = false;
    fBandA = bandEnd();
    fBandB = fLeaveAt;
    fS1 = 0;
    fGo = -1;
    grab();
    zoomBy(f, x, y);
  }
  fS->frameStateChanged();
}

bool SongOverview::toggle() {
  if (fOn) { leave(); return true; }
  if (!fS->song() || !fS->canOverview()) return false;
  if (fTimed) {  // on its way out: back again
    fOn = true;
    run(1);
    fS->frameStateChanged();
    return true;
  }
  begin();
  fLike = false;
  layRows();
  fPpb = fitPpb();
  fRh = fitRow();
  fX0 = -kEdge / fPpb;
  fSy = 0;
  fMinPpb = fPpb * 0.6;
  fLeaveAt = std::max(fPpb * 2.2, farEnd(false));
  fInRow = float(fLeaveAt * fRh / fPpb);
  fRawRow = fInRow;
  fTall = true;
  fInT = now();
  if (Tween::instant) show(false);
  else {
    fK = 0;
    grab();
    run(1);
  }
  fS->frameStateChanged();
  return true;
}

void SongOverview::begin() {
  setHidden(false);
  alpha = 1;
  place();
  if (window()) window()->layoutNow();  // its place is needed before the next frame
  fOn = true;
  fHome = fS->view();
  fPanned = false;
  build();
  if (window()) fS->overviewOpened();
  invalidate();
}

void SongOverview::grab() {
  fGrab = true;
  fGrabbed = false;
  fPic.reset();
  show(true);
  invalidate();
  animate();
}

void SongOverview::run(float to) {
  fTimed = true;
  fBand = false;
  fK0 = fK;
  fK1 = to;
  fT0 = -1;  // from the next frame on: the clock stands still while nothing moves
  animate();
}

void SongOverview::land() {
  if (!fTimed) return;
  fTimed = false;
  fK = fK1;
  if (fK1 <= 0) { end(); return; }
  arrived();
}

void SongOverview::arrived() {
  fBand = false;
  fPic.reset();
  fGrab = false;
  fInT = now();
  show(false);
  invalidate();
}

void SongOverview::end() {
  fOn = fBand = fTimed = fGrab = fGrabbed = false;
  fEndLog = 0;  // to open it again takes a new push
  fEndNew = false;
  fG = G::None;
  fPic.reset();
  show(true);
  invalidate();
  setHidden(true);
  fS->viewChanged();
  fS->playheadShown();
  fS->frameStateChanged();
}

void SongOverview::show(bool under) {
  if (under) fS->wake();  // the track levels it covered catch up
  for (View* v : {fS->fLeftV, fS->fLineV, fS->fRightV, fS->fModeTools}) {
    v->alpha = under ? 1 : 0;
    v->stand = under ? nullptr : this;
    if (under) v->invalidate();
  }
}

void SongOverview::close() {
  if (!fOn) return;
  fG = G::None;
  if (Tween::instant) { end(); return; }
  fOn = false;
  fAt = {0, 0};
  fK = 1;
  fS->viewChanged();  // the arrangement's picture is taken where it will be
  grab();
  run(0);
  fS->playheadShown();
  fS->frameStateChanged();
}

void SongOverview::leave() {
  if (!fOn) return;
  if (fBand) { fGo = 0; fGoT = -1; animate(); return; }
  if (fTimed) { fOn = false; run(0); fS->frameStateChanged(); return; }
  fS->overviewBack(fHome);
  close();
}

void SongOverview::drop() {
  if (hidden() && !fOn) return;
  end();
  fRows.clear();
  fRowOf.clear();
  fBuilt = ~0ull;
}

void SongOverview::leaveAt(SkPoint p) {
  if (fBand) return;
  land();
  if (!fOn) return;
  const double beat = std::max(0.0, beatAt(p.x()));
  int t = trackAt(p.y());
  if (t < 0 && !fRows.empty()) t = p.y() < kTop || fSy < 0 ? fRows.front().track : fRows.back().track;
  const SkRect row = rowRect(t);
  const float in = t < 0 ? 0 : std::clamp((p.y() - row.top()) / std::max(1.f, row.height()), 0.f, 1.f);
  // way in: six times closer, and never more than about 16 bars across
  const double ppb = std::max(fPpb * 6, fS->timelineWidth() / 64.0);
  const SkRect tl = fS->timeline()->winRect();
  SkPoint to = inWin(p);  // the spot stays under the pointer, but never at the very edge
  to.fX = std::clamp(to.x(), tl.left() + tl.width() * 0.08f, tl.right() - tl.width() * 0.08f);
  fS->overviewTo(ppb, std::max(fRh * 3, 74.f), beat, t, in, to);
  fS->fV.x0 = std::max(0.0, fS->fV.x0);
  fS->fV.y0 = std::max(0.f, fS->fV.y0);
  close();
}

bool SongOverview::tick(double t) {
  if (fGrabbed) {  // its picture is kept: the arrangement itself is not drawn again before the end
    fGrabbed = false;
    show(false);
  }
  if (fTimed) {
    if (fT0 < 0) fT0 = t;
    const double u = std::clamp((t - fT0) / kTime, 0.0, 1.0);
    fK = fK0 + (fK1 - fK0) * float(1 - std::pow(1 - u, 4));
    if (u >= 1) { land(); return false; }
    invalidate();
    return true;
  }
  if (!fBand) return false;
  if (fIdle < 0) fIdle = t;
  if (fGo < 0) {  // left halfway. Nothing moves for the rest of the way: the one picture goes over into the other where it is
    if (t - fIdle < kStill) return true;
    fGo = fOut ? (fS1 >= 0.5f ? 1 : fPpb >= fLeaveAt ? 2 : 0) : fS1 >= 0.25f ? 1 : 0;  // only from a touch of it, back to the arrangement's scale
    fGoT = -1;
  }
  if (fGoT < 0) { fGoT = t; fGo0 = fGo ? fS1 : fPpb; }
  const double u = std::clamp((t - fGoT) / kSettle, 0.0, 1.0);
  const float s = soft((float)u);
  if (fGo == 0) {
    if (u >= 1) { end(); return false; }
    const double p = fGo0 * std::exp(std::log(fBandB / fGo0) * s), was = std::log(fBandB / fPpb);
    if (was > 1e-9) fS1 *= float(std::log(fBandB / p) / was);
    scaleTo(p, fAt.x(), fAt.y());
    return true;
  }
  fS1 = lerp((float)fGo0, fGo == 1 ? 1.f : 0.f, s);
  invalidate();
  if (u < 1) return true;
  if (fGo == 1) { arrived(); return false; }
  aim(fPpb, fAt);
  end();
  return false;
}
void SongOverview::stilled() { fG = G::None; }

// ---------------------------------------------------------------------------------------------- moving about

void SongOverview::zoomAround(double f, double beat) {
  const float x = std::clamp(xOf(beat), plotL(), plotR()), dx = fS->timeline()->winRect().left() - winRect().left();
  zoomBy(f, x - dx, (kTop + tracksB()) / 2 - (fS->timeline()->winRect().top() - winRect().top()));
}

void SongOverview::scaleTo(double p, float x, float y) {
  if (p == fPpb) return;
  const double beat = beatAt(x), row = (y - kTop + fSy) / fRh;
  fPpb = p;
  fRh = rowsAt(p);
  fX0 = beat - (x - plotL()) / fPpb;
  fSy = float(row * fRh) - (y - kTop);
  invalidate();
  fPlay = {};
}

float SongOverview::rowsAt(double p) const {
  if (fTall) return p > fLeaveAt ? std::max(fInRow, float(fRawRow * p / fLeaveAt)) : float(fInRow * p / fLeaveAt);
  return float(fInRow * std::min(1.0, p / bandEnd()));  // zooming time alone: the rows go along only once it is all overview
}

void SongOverview::aim(double ppb, SkPoint at) {
  float in;
  const int r = rowUnder(at.y(), in);
  fS->fV.laneH = std::max(14.f, fLike && fTall ? fHome.laneH * rowsAt(ppb) / fInRow : fHome.laneH);
  fS->overviewTo(ppb, rowsAt(ppb), beatAt(at.x()), r < 0 ? -1 : fRows[(size_t)r].track, in, inWin(at), fLike);
  if (!fTall || fS->collapsed) return;
  fS->fTallRow = {fS->fV.scale, std::max((double)fS->fV.scale * 1e-3, fRawRow * ppb / fLeaveAt / fS->fV.rowH)};  // the proportions go on from here
  fS->fTallLane = {fS->fV.laneH, fS->fV.laneH};
  fS->fTallPpb = fS->fV.ppb;
}

// zooming in goes back to where the arrangement was, unless it has been moved by hand or the pointer is at something
// that is not in sight there
bool SongOverview::goesHome(double beat, int row) const {
  if (!fLike || fPanned) return false;
  const SkRect tl = fS->timeline()->winRect();
  const double x = (beat - fHome.x0) * fHome.ppb;
  if (x < 0 || x > tl.width()) return false;
  if (row < 0) return true;
  const int t = fRows[(size_t)row].track;
  const float y = fS->rowTop(t) - fHome.y0;
  return y + tall(t) > 0 && y < tl.height();
}

void SongOverview::zoomBy(double f, float x, float y) {
  if (!(f > 0) || f == 1 || !fOn) return;
  land();
  const SkRect tl = fS->timeline()->winRect(), me = winRect();
  const float lx = std::clamp(x + tl.left() - me.left(), plotL(), plotR()), ly = std::clamp(y + tl.top() - me.top(), kTop, tracksB());
  const double p = std::max(fMinPpb, fPpb * f);
  if (!fBand) {
    // in it by accident and out again: the way back begins at once. After a while it takes a little more (Ilja, 25 Dec 2026)
    const bool quick = now() - fInT < kLinger;
    const double from = Tween::instant ? fLeaveAt : quick ? bandEnd() : fLeaveAt * std::exp(kMore);
    if (f < 1 || p <= from * (1 + 1e-9)) { scaleTo(p, lx, ly); return; }
    if (fPpb < from) scaleTo(from, lx, ly);
    fBandA = fPpb;
    fBandB = Tween::instant ? fPpb : quick ? std::max(fLeaveAt, fPpb * std::exp(kQuick)) : fPpb * std::exp(kBack);
    float in;
    const int r = rowUnder(ly, in);
    if (fBandB <= fLeaveAt * (1 + 1e-9) && goesHome(beatAt(lx), r)) {  // back to exactly where it was: one zoom around the point that both pictures share
      fBandB = fLeaveAt;
      fS->overviewBack(fHome);
      const float q = float(fPpb / fLeaveAt), ax = tl.left() - me.left(), ay = tl.top() - me.top();
      const float y0 = fRows.empty() ? 0 : ay + fS->rowTop(fRows[0].track) - fHome.y0;
      if (q < 0.999f) fAt = {(xOf(0) - q * (ax - float(fHome.x0 * fHome.ppb))) / (1 - q), fTall ? (kTop - fSy - q * y0) / (1 - q) : ly};
      else fAt = {lx, ly};
    } else {
      aim(fBandB, {lx, ly});
      fAt = {lx, ly};
    }
    if (Tween::instant) { end(); return; }
    fBand = fOut = true;
    fS1 = 1;
    fS->viewChanged();
    grab();
  }
  fGo = -1;
  fIdle = -1;
  if (p >= fBandB) {  // the arrangement goes on with the same zoom
    const double rest = p / fBandB;
    end();
    if (rest > 1 + 1e-6) fS->zoomView(rest, x, y, fTall);
    return;
  }
  // how far it is goes with the zoom, from where it is now to the end on that side: no jump, also after a stop halfway
  if (p <= fBandA) fS1 = 1;
  else if (f < 1) { if (fPpb > fBandA) fS1 = 1 - (1 - fS1) * float(std::log(p / fBandA) / std::log(fPpb / fBandA)); }
  else fS1 *= float(std::log(fBandB / p) / std::log(fBandB / fPpb));
  scaleTo(p, fAt.x(), fAt.y());
  if (p <= fBandA) arrived();
  animate();
}

void SongOverview::panBy(float dx, float dy) {
  if (moving()) return;
  fPanned = true;
  fX0 += dx / fPpb;
  fSy += dy;
  clampView();
  invalidate();
}

bool SongOverview::scroll(const ScrollEvent& e, SkPoint p) {
  if (!fOn) { land(); return true; }
  // the timeline's own wheel: the same keys, the same glide; it comes back through zoomBy and panBy
  const SkRect tl = fS->timeline()->winRect(), me = winRect();
  const SkPoint q{p.x() + me.left() - tl.left(), p.y() + me.top() - tl.top()};
  uint32_t m = e.mods;
  if (m & kCmd) m = (m & ~(uint32_t)kCmd) | kCtrl;
  if (e.pinch && !fS->wheel.pinch) return true;
  const bool side = m && m == fS->wheel.side;
  if (fS->zoomBy(e) != ArrangeScreen::ZoomBy::None || (p.y() < kTop && !side && e.dy != 0)) {
    float x = q.x();
    if (fS->wheel.atPlayhead)
      if (const float ph = xOf(fS->beatNow()); ph >= plotL() && ph <= plotR()) x = ph + me.left() - tl.left();
    fS->timeline()->wheelZoomBy(e.pinch ? std::exp(-e.dy * 0.01 * fS->wheel.speed) : fS->wheelZoom(e.dy != 0 ? e.dy : e.dx), x, q.y());
    return true;
  }
  const bool turn = side && e.dx == 0;
  fS->timeline()->wheelPan(turn ? e.dy : e.dx, turn ? 0 : e.dy, e.precise);
  return true;
}

bool SongOverview::pointer(const PointerEvent& e, SkPoint p) {
  if (!fOn || fBand) {  // on the way: the press is not for what lies here yet
    if (e.kind == PointerEvent::Down) land();
    return true;
  }
  if (e.kind == PointerEvent::Down) land();
  const bool more = e.mods & (kShift | kCmd | kCtrl);
  if (e.kind == PointerEvent::Down) {
    fS->timeline()->stopGlide();
    if (e.button == 1 && window()) {
      openMenu(*window(), {{"Leave the overview", [this] { leave(); }, "Esc"}, {"Zoom in here", [this, p] { leaveAt(p); }}}, inWin(p));
      return true;
    }
    if (e.button != 0) return true;
    fP0 = fLast = p;
    if (chipRect().contains(p.x(), p.y())) { fG = G::Chip; return true; }
    if (e.clicks == 2 && !more && p.y() >= kTop) { fG = G::None; leaveAt(p); return true; }
    if (p.y() < kTop && p.x() >= plotL() && p.x() <= plotR()) {
      fG = G::Head;
      fS->grabPlayhead(std::max(0.0, beatAt(p.x())), e.mods & (kAlt | kShift));
      return true;
    }
    fG = G::Press;
    return true;
  }
  if (e.kind == PointerEvent::Move) {
    if (fG == G::Head) { fS->dragPlayhead(std::max(0.0, beatAt(p.x())), e.mods & (kAlt | kShift)); return true; }
    if (fG == G::Press && SkPoint::Distance(p, fP0) > 4) fG = G::Pan;
    if (fG == G::Pan) panBy(fLast.x() - p.x(), fLast.y() - p.y());
    fLast = p;
    return fG != G::None;
  }
  if (e.kind == PointerEvent::Up) {
    const G g = std::exchange(fG, G::None);
    if (g == G::Head) fS->dropPlayhead();
    if (g == G::Chip && chipRect().contains(p.x(), p.y())) leave();
    if (g != G::Press) return true;
    int t, ci;
    if (hit(p, t, ci)) {
      const std::string id = fS->song()->tracks[(size_t)t].clips[(size_t)ci].id;
      if (more && fS->sel.count(id)) {  // once more: out of the selection again
        std::vector<std::string> rest = fS->selected();
        rest.erase(std::remove(rest.begin(), rest.end(), id), rest.end());
        fS->select(rest, false);
      } else {
        fS->select({id}, more);
      }
      fS->selectTrack(t);
    } else if (t >= 0) {
      if (!more) fS->select({}, false);
      fS->selectTrack(t);
    }
    if (ci < 0 && !more && p.x() >= plotL() && p.x() <= plotR() && p.y() < tracksB()) fS->locate(fS->song()->sigs.nearestBar(std::max(0.0, beatAt(p.x()))));
    behind();
    return true;
  }
  return false;
}

Cursor SongOverview::cursorAt(SkPoint p, uint32_t) const {
  if (fG == G::Pan) return Cursor::Grabbing;
  int t, ci;
  if (chipRect().contains(p.x(), p.y()) || (fOn && hit(p, t, ci))) return Cursor::Point;
  return Cursor::None;
}

std::string SongOverview::hintAt(SkPoint p) const {
  if (chipRect().contains(p.x(), p.y())) return "Click: leave the overview · Esc: back to where you were";
  int t, ci;
  if (fOn && hit(p, t, ci)) return "Click: select the clip · Shift: Add it to the selection · Double-click: zoom in here";
  return "Click: move the playhead · Drag: move the view · Double-click: zoom in here · Esc: back";
}

// ---------------------------------------------------------------------------------------------- the picture

uint64_t SongOverview::sign() const {
  const song::Song& S = *fS->song();
  uint64_t h = S.version;
  auto put = [&](double v) { uint64_t u; std::memcpy(&u, &v, 8); mixIn(h, u); };
  mixIn(h, S.peaks.size());
  mixIn(h, S.tracks.size());
  mixIn(h, (uint64_t)fS->selTrack);
  for (const std::string& s : fS->sel) mixIn(h, std::hash<std::string>{}(s));
  put(S.loopA); put(S.loopB); put(S.loopOn ? 1 : 0); put(S.endBeat);
  return h;
}

void SongOverview::behind() {
  if (!fOn || !fS->song()) return;
  if (sign() != fSign) invalidate();
}

void SongOverview::build() {
  song::Song* S = fS->song();
  if (!S) return;
  if (fBuilt == S->version && fPeaks == S->peaks.size() && fRowOf.size() == S->tracks.size()) return;
  fBuilt = S->version;
  fPeaks = S->peaks.size();
  fRows.clear();
  fRowOf.assign(S->tracks.size(), -1);
  const double end = std::max(16.0, songEnd()), step = end / 6000;
  LaneHand& hand = fS->timeline()->hand();  // the lanes' own colours
  for (size_t i = 0; i < S->tracks.size(); ++i) {
    const song::Track& t = S->tracks[i];
    if (t.hidden) continue;
    fRowOf[i] = (int)fRows.size();
    Row r{(int)i};
    for (const std::string& id : hand.idsOf(t.id))
      if (!S->laneOff(id)) r.lines.push_back({linePath(S->pauto.at(id), 0, end, 0, step), hand.colour(t.id, "p:" + id), "p:" + id});
    for (const song::Clip& c : t.clips) {
      std::vector<const std::string*> keys;
      for (const auto& [key, pts] : c.env) if (!pts.empty() && !c.envOff.count(key)) keys.push_back(&key);
      std::sort(keys.begin(), keys.end(), [](const std::string* a, const std::string* b) { return *a < *b; });
      for (size_t k = 0; k < keys.size(); ++k) r.lines.push_back({linePath(c.env.at(*keys[k]), 0, c.len, c.start, step), hand.colour(t.id, *keys[k]), *keys[k]});
    }
    fRows.push_back(std::move(r));
  }
  layRows();
}

// The rows, drawn by the arrangement itself: its view is set to this scale for as long as that takes. So a note, a wave or an
// automation is here exactly what and where it is there, and there is nothing to fade over (Ilja, 25 Dec 2026: "perfectly morph")
void SongOverview::drawRows(SkCanvas* c, const Ctx& x, const Geo& g, const SkRect& dirty) {
  song::Song* S = fS->song();
  ArrTimeline* tl = fS->timeline();
  const Theme& th = x.th;
  struct Lend { ArrView& v; ArrView was; ~Lend() { v = was; } } lend{fS->fV, fS->fV};
  const float ax = tl->winRect().left() - winRect().left(), full = lend.was.laneH;
  fS->fV.ppb = g.ppb;
  fS->fV.x0 = (ax - g.x0) / g.ppb;
  c->save();
  c->clipRect(SkRect::MakeLTRB(g.pl, g.top, g.pr, g.bot));
  c->translate(ax, 0);
  SkRect clip = SkRect::MakeLTRB(g.pl, g.top, g.pr, g.bot);
  if (!clip.intersect(dirty)) { c->restore(); return; }
  clip.offset(-ax, 0);
  const double b0 = tl->beatAt(clip.left()), b1 = tl->beatAt(clip.right());
  struct At { float y, h; };
  std::vector<At> at(fRows.size());
  float low = g.top;
  for (size_t i = 0; i < fRows.size(); ++i) {
    rowAt(g, (int)i, at[i].y, at[i].h);
    low = std::max(low, at[i].y + at[i].h);
    if (at[i].y <= clip.bottom() && at[i].y + at[i].h >= clip.top()) tl->rowGround(c, th, fRows[i].track, at[i].y, at[i].h * fRows[i].body, clip);
  }
  const SkRect rows = SkRect::MakeLTRB(clip.left(), g.top, clip.right(), g.bot);
  tl->edge.paintGrid(c, x, &rows);
  const SkPaint line = lineP(th.lk ? th.lkSep : withAlpha(th.line, 0.7f));
  for (size_t i = 0; i < fRows.size(); ++i) {
    const Row& r = fRows[i];
    const float y = at[i].y, h = at[i].h * r.body;
    if (y > clip.bottom() || y + at[i].h < clip.top()) continue;
    const song::Track& t = S->tracks[(size_t)r.track];
    const bool quiet = t.mute && !mixHidden();
    if (t.group) tl->groupBars(c, th, r.track, y, h, b0, b1);
    tl->hand().foldTrack(r.track);
    for (size_t j = 0; j < t.clips.size(); ++j) {
      const song::Clip& k = t.clips[j];
      if (k.start + k.len < b0 || k.start > b1) continue;
      if (h >= 7) tl->drawClip(c, x, r.track, (int)j, y, h);
      else ArrTimeline::clipFace(c, th, SkRect::MakeLTRB(tl->xOf(k.start), y + 0.5f, std::max(tl->xOf(k.start) + 1, tl->xOf(k.start + k.len) - 0.5f), y + h - 0.5f), t, k, fS->sel.count(k.id) > 0, 0);
    }
    const float lane = r.lanes ? (at[i].h - h) / r.lanes : 0;
    for (int l = 0; l < r.lanes; ++l) {
      const float ly = y + h + l * lane, lh = std::max(lane, std::min(14.f, full));  // under its lowest height a lane is that one, pressed flat
      if (ly > clip.bottom() || ly + lane < clip.top()) continue;
      c->save();
      c->translate(0, ly);
      c->scale(1, lane / lh);
      if (t.lanes[(size_t)l].take >= 0) tl->drawTakeLane(c, x, r.track, l, 0, lh);
      else tl->hand().draw(c, x, r.track, l, 0, lh, b0, b1);
      c->restore();
    }
    // the automation the arrangement does not show like this, beside its clips or with other lanes open: it comes in on the way
    if (const SkRect in = ArrTimeline::clipBody(SkRect::MakeLTRB(0, y + 1.5f, 1, y + h - 1.5f)); g.k > 0 && in.height() >= 4) {
      const float up = LaneHand::foldY(in, 1), down = LaneHand::foldY(in, 0);
      const SkMatrix m = SkMatrix::Translate(tl->xOf(0), up) * SkMatrix::Scale((float)g.ppb, down - up);
      for (const Line& l : r.lines) {
        if (l.lane >= 0) continue;
        const SkRect lb = m.mapRect(l.path.getBounds());
        if (lb.right() >= clip.left() && lb.left() <= clip.right()) hairPath(c, l.path.makeTransform(m), withAlpha(l.color, (quiet ? 0.4f : 1.f) * g.k));
      }
    }
    const float e = std::floor(y + at[i].h) + 0.5f;
    c->drawLine(clip.left(), e, clip.right(), e, line);
  }
  c->restore();
}

void SongOverview::paint(SkCanvas* c, const Ctx& x) {
  useOverlay();
  c->clipRect(area());
  if (fGrab) keep(c);
  const Geo g = geo();
  c->drawRect(area(), fillP(x.th.lk ? x.th.lkPage : x.th.bg));
  song::Song* S = fS->song();
  if (!S) return;
  ++paints;
  build();
  fSign = sign();
  const SkRect dirty = c->getLocalClipBounds();
  const SkColor white = pageC(0xffffffff);

  const bool right = fS->headersRight();
  const float col = g.col, W = bounds().width(), pl = g.pl, pr = g.pr, top = g.top, bot = g.bot, x0 = g.x0, up = top - kTop;
  const double ppb = g.ppb;
  auto X = [&](double b) { return x0 + float(b * ppb); };
  const float text = std::clamp((g.k - 0.45f) / 0.5f, 0.f, 1.f);  // its own words come once the arrangement's are nearly gone

  // ---- the bars behind the tracks
  int every = 1;
  while (every < 1024 && (S->sigs.barStart(every) - S->sigs.barStart(0)) * ppb < 46) every *= 2;
  const int bar0 = std::max(0, S->sigs.pos(std::max(0.0, (pl - x0) / ppb)).bar / every * every);
  struct Bar { float x; int n; };
  std::vector<Bar> bars;
  for (int b = bar0; bars.size() < 200; b += every) {
    const float px = X(S->sigs.barStart(b));
    if (px > pr) break;
    if (px >= pl) bars.push_back({std::round(px), b});
  }
  c->drawRect(SkRect::MakeLTRB(right ? pr : 0, 0, right ? W : pl, area().bottom()), fillP(pageC(0xff121417)));

  // ---- the tracks
  c->save();
  c->clipRect(SkRect::MakeLTRB(0, top, W, bot));
  drawRows(c, x, g, dirty);
  for (size_t i = 0; i < fRows.size(); ++i) {
    const Row& r = fRows[i];
    float y, h;
    rowAt(g, (int)i, y, h);
    if (y > dirty.bottom() || y + h < dirty.top() || y > bot || y + h < top) continue;
    const song::Track& t = S->tracks[(size_t)r.track];
    const bool quiet = t.mute && !mixHidden(), picked = fS->trackShown(r.track);
    const float clips = h * r.body, body = clips - std::min(1.5f, clips * 0.15f), whole = h - std::min(1.5f, h * 0.15f);
    // its name
    const float nx = right ? pr : 0;
    if (dirty.left() < nx + col && dirty.right() > nx) {
      if (picked) c->drawRect(SkRect::MakeXYWH(nx, y, col, whole), fillP(withAlpha(white, 0.08f)));
      c->drawRect(SkRect::MakeXYWH(nx, y, 3, whole), fillP(quiet ? withAlpha(t.color, 0.35f) : t.color));
      if (h >= 7 && text > 0) {
        const float size = std::clamp(h * 0.8f, 6.f, 9.f);
        c->save();
        c->clipRect(SkRect::MakeXYWH(nx, y, col - 5, h));
        SkFont f = x.text.inter(t.group || t.bus ? 700 : 500, size);
        utf8::draw(c, t.name, nx + 9 + std::min(4, t.depth) * 6.f, y + std::min(body / 2 + size * 0.36f, 12.f), f, fillP(withAlpha(white, (quiet ? 0.35f : picked ? 1.f : 0.75f) * text)));
        c->restore();
      }
    }
  }
  c->restore();

  // ---- the ruler: sections, the loop, bar numbers
  if (dirty.top() < top) {
    c->drawRect(SkRect::MakeLTRB(0, 0, W, top), fillP(pageC(0xff17191c)));
    c->save();
    c->translate(0, up);  // it lies on the tracks also while there are more rulers
    c->clipRect(SkRect::MakeLTRB(pl, -up, pr, kTop));
    SkFont f = x.text.inter(600, 9);
    for (const song::Section& s : S->sections) {
      const SkRect b = SkRect::MakeLTRB(X(s.start) + 0.5f, 1, X(s.start + s.len) - 0.5f, 14);
      if (b.right() < pl || b.left() > pr || b.isEmpty()) continue;
      c->drawRect(b, fillP(withAlpha(s.color, 0.32f * text)));
      c->drawRect(SkRect::MakeLTRB(b.left(), 1, b.right(), 3), fillP(withAlpha(s.color, text)));
      if (b.width() < 14) continue;
      c->save();
      c->clipRect(b.makeInset(2, 0));
      utf8::draw(c, s.name, b.left() + 4, 11.5f, f, fillP(withAlpha(white, 0.85f * text)));
      c->restore();
    }
    if (S->loopOn && S->loopB > S->loopA) c->drawRect(SkRect::MakeLTRB(X(S->loopA), 14, X(S->loopB), 17), fillP(withAlpha(loopCol(), text)));
    SkFont nf = x.text.mono();
    nf.setSize(9);
    for (const Bar& b : bars) {
      c->drawRect(SkRect::MakeXYWH(b.x, 17, 1, kTop - 17), fillP(withAlpha(white, 0.22f * text)));
      utf8::draw(c, std::to_string(b.n + 1), b.x + 4, 28, nf, fillP(withAlpha(white, 0.6f * text)));
    }
    c->restore();
    const SkRect chip = chipRect();
    c->drawRoundRect(chip, ctlCorner(10), ctlCorner(10), fillP(withAlpha(white, 0.12f)));
    SkFont cf = x.text.inter(600, 10.5f);
    utf8::draw(c, "Overview  ×", chip.left() + 11, chip.centerY() + 3.7f, cf, fillP(withAlpha(white, 0.9f)));
  }
  c->drawRect(SkRect::MakeLTRB(0, top - 1, W, top), fillP(withAlpha(white, 0.1f)));

  // ---- the master's loudness at the very bottom
  if (dirty.bottom() >= bot) {
    fS->master.update(*S);
    c->drawRect(SkRect::MakeLTRB(0, bot, W, area().bottom()), fillP(pageC(0xff101214)));
    c->drawRect(SkRect::MakeLTRB(0, bot, W, bot + 1), fillP(withAlpha(white, 0.16f)));
    fS->master.paintSimple(c, SkRect::MakeLTRB(pl, bot + 1, pr, std::max(bot + 2, g.low)), dirty, x0, ppb, masterGainOf(*S));
    const float nx = right ? pr : 0;
    labelAt(c, x, "Master", nx + 9, bot + 14, 10, withAlpha(white, 0.75f * text));
    SkFont sm = x.text.inter(500, 8.5f);
    utf8::draw(c, "Loudness", nx + 9, bot + 26, sm, fillP(withAlpha(white, 0.45f * text)));
  }
  if (fPic && g.k < 1) drawKept(c, g);
}

// what this frame has drawn under the overview so far: the arrangement
void SongOverview::keep(SkCanvas* c) {
  fGrab = false;
  fGrabbed = true;
  SkSurface* from = c->getSurface();
  const SkMatrix m = c->getLocalToDeviceAs3x3();
  SkIRect px;
  SkMatrix back;
  if (!from || !m.invert(&back) || !px.intersect(m.mapRect(bounds()).roundOut(), SkIRect::MakeWH(from->width(), from->height()))) return;
  fPic = from->makeImageSnapshot(px);
  fPicAt = back.mapRect(SkRect::Make(px));
}

// the kept picture in its pieces: every row to its row, the headers to the names, the rulers to the ruler, the Master to the loudness
void SongOverview::drawKept(SkCanvas* c, const Geo& g) {
  const ArrView& v = fS->view();
  const SkRect me = winRect(), tl = fS->timeline()->winRect();
  const float ax = tl.left() - me.left(), ay = tl.top() - me.top(), aw = tl.width(), W = bounds().width(), H = area().bottom();
  const bool right = fS->headersRight();
  const float kx = float(fPic->width() / fPicAt.width()), ky = float(fPic->height() / fPicAt.height());
  SkPaint p;
  const float words = std::clamp(1 - g.k / 0.6f, 0.f, 1.f);  // the headers go first: names do not stand over names
  const bool still = g.k <= 0 && g.q == 1;
  auto piece = [&](SkRect from, SkRect to, float a) {
    p.setAlphaf(a);
    const SkRect all = from;
    if (from.isEmpty() || to.isEmpty() || !from.intersect(fPicAt)) return;
    const float sx = to.width() / all.width(), sy = to.height() / all.height();
    to = SkRect::MakeLTRB(to.left() + (from.left() - all.left()) * sx, to.top() + (from.top() - all.top()) * sy, to.right() - (all.right() - from.right()) * sx,
                          to.bottom() - (all.bottom() - from.bottom()) * sy);
    const SkRect src = SkRect::MakeLTRB((from.left() - fPicAt.left()) * kx, (from.top() - fPicAt.top()) * ky, (from.right() - fPicAt.left()) * kx, (from.bottom() - fPicAt.top()) * ky);
    c->drawImageRect(fPic, src, to, SkSamplingOptions(still ? SkFilterMode::kNearest : SkFilterMode::kLinear), &p, SkCanvas::kStrict_SrcRectConstraint);
  };
  // the timeline shrinks across, the headers stay as wide as they are and the names' column closes over them
  const float bx = g.x0 + float(v.x0 * g.ppb), sx = float(g.ppb / v.ppb), hw = right ? W - ax - aw : ax;
  auto band = [&](float y0, float y1, float t0, float t1, bool time = true) {
    if (y1 <= y0 || t1 <= t0) return;
    if (time) {
      c->save();
      c->clipRect(SkRect::MakeLTRB(g.pl, t0, g.pr, t1));
      piece(SkRect::MakeLTRB(ax, y0, ax + aw, y1), SkRect::MakeLTRB(bx, t0, bx + aw * sx, t1), words);
      c->restore();
    }
    if (words <= 0) return;
    c->save();
    c->clipRect(SkRect::MakeLTRB(right ? g.pr : 0, t0, right ? W : g.pl, t1));
    piece(SkRect::MakeXYWH(right ? ax + aw : 0, y0, hw, y1 - y0), SkRect::MakeXYWH(right ? g.pr : 0, t0, hw, t1 - t0), words);
    c->restore();
  };
  if (still) { p.setAlphaf(1); c->drawImageRect(fPic, fPicAt, SkSamplingOptions(SkFilterMode::kNearest), &p); return; }
  band(0, ay, 0, g.top);
  c->save();
  c->clipRect(SkRect::MakeLTRB(0, g.top, W, H));
  auto A = [&](float y) { return fAt.y() + g.qy * (y - fAt.y()); };
  float under = g.top;
  if (!fRows.empty() && v.y0 < fS->rowTop(fRows[0].track)) {  // the tools stand over the first track as big as they are
    float y, h;
    rowAt(g, 0, y, h);
    const float room = fS->rowTop(fRows[0].track) - v.y0;
    c->save();
    c->clipRect(SkRect::MakeLTRB(0, g.top, W, y));
    piece(SkRect::MakeLTRB(0, ay, W, ay + room), SkRect::MakeXYWH(0, y - room, W, room), words);
    c->restore();
  }
  for (size_t i = 0; i < fRows.size(); ++i) {
    float y, h;
    rowAt(g, (int)i, y, h);
    under = std::max(under, y + h);
    const float a = ay + fS->rowTop(fRows[i].track) - v.y0, ah = tall(fRows[i].track);
    if (y > H || y + h < g.top || a > H || a + ah < ay) continue;
    band(a, a + ah, y, y + h, false);  // its clips and lanes are drawn already
  }
  // under the tracks: the add rows and the Master, then the empty page
  const float m0 = ay + fS->masterTop() - v.y0, m1 = m0 + v.masterH - ArrangeScreen::kAddH;
  c->save();
  c->clipRect(SkRect::MakeLTRB(0, under, W, std::max(under, g.bot)));
  band(m0 - ArrangeScreen::kAddH, m0, g.bot - ArrangeScreen::kAddH * g.qy, g.bot);
  c->restore();
  if (m0 < H) {
    band(m0, m1, g.bot, std::max(g.bot, g.low));
    if (m1 < H) band(m1, H, std::max(g.bot, g.low), std::max({g.bot, g.low, A(H)}));
  }
  c->restore();
}

void SongOverview::paintOverlay(SkCanvas* c, const Ctx& x) {
  if (!fS->song()) return;
  const Geo g = geo();
  const float px = LinePos::snap(this, g.x0 + float(fS->beatNow() * g.ppb));
  if (px < g.pl - 1 || px > g.pr + 1) return;
  drawPlayheadLine(c, this, fS, x.th, px, g.top - kTop + 16, bounds().height());
}

void SongOverview::playheadTo(double beat) {
  if (fOn && fPlay.moved(this, xOf(beat), plotL(), plotR())) overlayMoved();
}

void SongOverview::heard(int a, int b) {
  if (!fOn || b < a) return;
  const float per = float(fPpb / MasterMap::kPerBeat), o = plotL() - float(fX0 * fPpb);
  SkRect r = SkRect::MakeLTRB(o + a * per - 3, loudRect().top(), o + (b + 1) * per + 3, loudRect().bottom());
  if (r.intersect(loudRect())) invalidate(r);
}

// ---------------------------------------------------------------------------------------------- the arrangement's side

bool ArrangeScreen::canOverview() const {
  return fSong && !hidden() && fMode == Mode::Arrangement && !fSong->liveOn && !picOn() && pianoRow < 0 && !editingAudio() && !fWzSaved && !fAutoSaved &&
         !(fWarpBar && fWarpBar->track() >= 0) && !(inClip && inClip->track() >= 0);
}

void ArrangeScreen::toggleSongOverview() {
  if (fSong && !hidden() && fMode == Mode::Clips && !fSongOv->isOpen()) setMode(Mode::Arrangement);
  if (!fSongOv->toggle() && fSong) hNotify(fSong->liveOn ? "The song overview shows the arrangement. Leave the Live page first" : "Close the editor in the clip first", 0);
}

void ArrangeScreen::overviewOpened() { endNameEdit(); wake(); }

void ArrangeScreen::playheadShown() {
  fTimeline->playheadTo(fBeat);
  fRuler->playheadTo(fBeat);
  sectionRow->playheadTo(fBeat);
  fTimeline->overlayMoved();
  fRuler->overlayMoved();
  sectionRow->overlayMoved();
}

void ArrangeScreen::overviewBack(const ArrView& v) {
  fV = v;
  updateRows();
  roamAll();
}

void ArrangeScreen::overviewTo(double ppb, float rowPts, double beat, int track, float in, SkPoint win, bool lanes) {
  const SkRect t = fTimeline->winRect();
  fV.ppb = std::clamp(ppb, kPpbMin, kPpbMax);
  fV.x0 = beat - std::clamp(win.x() - t.left(), 0.f, t.width()) / fV.ppb;
  if (wheel.picture && !collapsed) {
    fV.scale = std::clamp(rowPts / fV.rowH, minTrackScale(), maxTrackScale());
    updateRows();
  }
  if (track >= 0) fV.y0 = rowTop(track) + in * (lanes ? rowTop(track + 1) - rowTop(track) : rowHeight(track)) - std::clamp(win.y() - t.top(), 0.f, t.height());
  roamAll();
  if (playing() && follow) { fUserScrollT = now(); if (!followResume) fFollowHeld = true; }  // following does not pull the view away at once
}

}  // namespace fn::ui
