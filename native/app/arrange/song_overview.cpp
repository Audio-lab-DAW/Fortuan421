// Fortuan Native (task SOV): the song overview (see song_overview.h).
#include "arrange/song_overview.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <utility>

#include "arrange/arrange.h"
#include "arrange/audio_bar.h"
#include "arrange/draw_util.h"
#include "arrange/lane_hand.h"
#include "arrange/master_map.h"
#include "arrange/warp_bar.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkMatrix.h"
#include "include/core/SkRRect.h"
#include "song/shape.h"
#include "yoga/Yoga.h"

namespace fn::ui {

SkColor laneColour(const fm::Value& acol, const std::string& key, size_t n);  // lane_hand.cpp

namespace {
constexpr double kFade = 0.3;
constexpr float kEdge = 6;                                           // room before the song's start
constexpr double kPushOut = 0.4, kPushTime = 0.12, kPushGap = 0.6;   // how hard and how long to push past the far end
constexpr double kRest = 0.45;                                       // after leaving, before it can open by zoom again
constexpr double kHold = 0.35, kPushIn = 0.18;                       // after opening, before zooming in leaves it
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
  return r < 0 ? SkRect::MakeEmpty() : SkRect::MakeLTRB(plotL(), kTop + r * fRh - fSy, plotR(), kTop + (r + 1) * fRh - fSy);
}
SkRect SongOverview::clipRect(int t, int ci) const {
  SkRect r = rowRect(t);
  if (r.isEmpty()) return r;
  const song::Clip& c = fS->song()->tracks[(size_t)t].clips[(size_t)ci];
  r.fLeft = xOf(c.start);
  r.fRight = std::max(r.fLeft + 1.5f, xOf(c.start + c.len) - 0.5f);
  r.fBottom -= std::min(1.5f, fRh * 0.15f);
  return r;
}
int SongOverview::trackAt(float y) const {
  if (y < kTop || y >= tracksB()) return -1;
  const int r = (int)std::floor((y - kTop + fSy) / fRh);
  return r >= 0 && r < (int)fRows.size() ? fRows[(size_t)r].track : -1;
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

double SongOverview::fitPpb() const { return std::max(20.f, plotR() - plotL()) * 0.94 / std::max(16.0, fS->song()->endBeat); }
float SongOverview::fitRow() const {
  return std::clamp((tracksB() - kTop) / std::max<size_t>(1, fRows.size()), 3.f, 64.f);
}
double SongOverview::farEnd() const {
  if (!byZoom || !fS->song()) return ArrangeScreen::kPpbMin;
  return std::max(ArrangeScreen::kPpbMin, fS->timelineWidth() * 0.55 / std::max(16.0, fS->song()->endBeat));
}

void SongOverview::clampView() {
  const float w = std::max(1.f, plotR() - plotL()), h = std::max(1.f, tracksB() - kTop);
  // freely past the ends, but a piece of the song always stays in sight
  fX0 = std::clamp(fX0, -w * 0.8 / fPpb, std::max(0.0, fS->song()->endBeat - w * 0.1 / fPpb));
  fSy = std::clamp(fSy, std::min(0.f, -(h - fRh)), std::max(0.f, ((float)fRows.size() - 1) * fRh));
}

// ---------------------------------------------------------------------------------------------- opening and leaving

void SongOverview::pushed(double past) {
  const double t = now();
  if (!byZoom || past >= 0 || t - fClosedAt < kRest) return;
  if (t - fPushT > kPushGap) { fPush = 0; fPush0 = t; }
  fPushT = t;
  fPush -= past;
  if (fPush >= kPushOut && t - fPush0 >= kPushTime) { fPush = 0; open(true); }
}

bool SongOverview::toggle() {
  if (fOn) { leave(); return true; }
  if (!fS->song() || !fS->canOverview()) return false;
  open(false);
  return true;
}

void SongOverview::open(bool zoomed) {
  if (hidden()) alpha = 0;
  setHidden(false);
  // its place is known before the first layout: what the headers and the timeline cover now
  if (bounds().isEmpty()) place();
  fOn = true;
  build();
  const ArrView& v = fS->view();
  const SkRect me = fS->overviewRoom();  // window points
  const float w = me.width(), h = me.height();
  const float loud = std::clamp(h * 0.13f, 34.f, 76.f), room = std::max(20.f, h - loud - kTop);
  const float n = (float)std::max<size_t>(1, fRows.size());
  const double fit = std::max(20.f, w - kCol) * 0.94 / std::max(16.0, fS->song()->endBeat);
  if (zoomed) {  // the picture stays as it was: same scale, same height, same place
    fPpb = v.ppb;
    fRh = std::clamp(v.rowH * v.scale, 12.f, 120.f);
    fX0 = v.x0 - (fS->headersRight() ? 0 : fS->timeline()->winRect().left() - me.left() - kCol) / fPpb;
    int first = 0;
    for (const Row& r : fRows) { if (fS->rowTop(r.track) + fS->rowHeight(r.track) > v.y0 + 1) break; ++first; }
    first = std::min(first, (int)n - 1);
    const float top = fRows.empty() ? 0 : fS->timeline()->winRect().top() - me.top() + fS->rowTop(fRows[(size_t)first].track) - v.y0;
    fSy = first * fRh - (top - kTop);
    // the song's start and the first track stay at the edge where they were
    if (v.x0 >= 0) fX0 = std::max(fX0, -kEdge / fPpb);
    if (v.x0 >= fS->song()->endBeat) fX0 = -kEdge / fPpb;  // the view was past the song's end: show the song
    if (v.y0 >= 0) fSy = std::max(fSy, 0.f);
    fMinPpb = std::min({fPpb * 0.75, fit * 0.9, fPpb * 0.95 * room / (n * fRh)});  // out until the whole song fits, no further
    fLeaveAt = fPpb;
  } else {
    fPpb = fit;
    fRh = std::clamp(room / n, 3.f, 64.f);
    fX0 = -kEdge / fPpb;
    fSy = 0;
    fMinPpb = fPpb * 0.6;
    fLeaveAt = fPpb * 2.2;
  }
  fRowPer = fRh / fPpb;
  fOpenedAt = 1e18;  // from the first frame on: the clock stands still while nothing moves
  fadeTo(1);
  if (window()) fS->overviewOpened();
  if (Tween::instant) { alpha = 1; fStart = false; fOpenedAt = now(); show(false); }
  relayout();
  invalidate();
  fS->frameStateChanged();
}

void SongOverview::show(bool under) {
  for (View* v : {fS->fLeftV, fS->fLineV, fS->fRightV}) {
    v->alpha = under ? 1 : 0;
    v->stand = under ? nullptr : this;
    if (under) v->invalidate();
  }
}

void SongOverview::close() {
  if (!fOn) return;
  fOn = false;
  fG = G::None;
  fPush = 0;
  fClosedAt = now();
  show(true);
  fS->viewChanged();  // everything under it is drawn again from here on
  fS->playheadShown();
  if (Tween::instant) { alpha = 0; fStart = false; setHidden(true); }
  else {
    fadeTo(0);
  }
  invalidate();
  fS->frameStateChanged();
}

void SongOverview::leave() { close(); }

void SongOverview::drop() {
  if (hidden() && !fOn) return;
  fOn = false;
  fG = G::None;
  fPush = 0;
  fClosedAt = now();
  show(true);
  alpha = 0;
  fFade.jump(0);
  fStart = false;
  setHidden(true);
  fArt.clear();
  fRows.clear();
  fRowOf.clear();
  fBuilt = ~0ull;
  fS->frameStateChanged();
}

void SongOverview::leaveAt(SkPoint p) {
  const double beat = std::max(0.0, beatAt(p.x()));
  int t = trackAt(p.y());
  if (t < 0 && !fRows.empty()) t = p.y() < kTop || fSy < 0 ? fRows.front().track : fRows.back().track;
  const float in = t < 0 ? 0 : std::clamp((p.y() - rowRect(t).top()) / fRh, 0.f, 1.f);
  // way in: six times closer, and never more than about 16 bars across
  const double ppb = std::max(fPpb * 6, fS->timelineWidth() / 64.0);
  const SkRect tl = fS->timeline()->winRect();
  SkPoint to = inWin(p);  // the spot stays under the pointer, but never at the very edge
  to.fX = std::clamp(to.x(), tl.left() + tl.width() * 0.08f, tl.right() - tl.width() * 0.08f);
  fS->overviewTo(ppb, std::max(fRh * 3, 74.f), beat, t, in, to);
  close();
}

void SongOverview::fadeTo(float a) {
  fFade.jump(a);
  fStart = true;
  animate();
}

bool SongOverview::tick(double t) {
  if (fStart) {
    fStart = false;
    fFade.start(alpha, fOn ? 1 : 0, t, kFade);
    if (fOn) fOpenedAt = t; else fClosedAt = t;
  }
  const bool run = fFade.running(t);
  alpha = fFade.at(t);
  if (!run) {
    alpha = fOn ? 1 : 0;
    if (fOn) show(false);
    else { invalidate(); setHidden(true); return false; }
  }
  invalidate();
  return run;
}
void SongOverview::stilled() { fG = G::None; }

// ---------------------------------------------------------------------------------------------- moving about

void SongOverview::zoomAround(double f, double beat) {
  const float x = std::clamp(xOf(beat), plotL(), plotR()), dx = fS->timeline()->winRect().left() - winRect().left();
  zoomBy(f, x - dx, (kTop + tracksB()) / 2 - (fS->timeline()->winRect().top() - winRect().top()));
}

void SongOverview::zoomBy(double f, float x, float y) {
  if (!(f > 0) || f == 1) return;
  const SkRect tl = fS->timeline()->winRect(), me = winRect();
  x = std::clamp(x + tl.left() - me.left(), plotL(), plotR());
  y = std::clamp(y + tl.top() - me.top(), kTop, tracksB());
  const double beat = beatAt(x), row = (y - kTop + fSy) / fRh;
  const bool held = now() - fOpenedAt < kHold;
  double p = std::max(fMinPpb, fPpb * f);
  if (p > fLeaveAt * std::exp(kPushIn)) {
    if (!held) {  // further in than it opened: the arrangement takes over at this scale, so it is one zoom
      const int r = fRows.empty() ? -1 : std::clamp((int)std::floor(row), 0, (int)fRows.size() - 1);
      fS->overviewTo(p, float(p * fRowPer), beat, r < 0 ? -1 : fRows[(size_t)r].track, float(std::clamp(row - r, 0.0, 1.0)), inWin({x, y}));
      close();
      return;
    }
    p = std::max(fPpb, fLeaveAt * std::exp(kPushIn));
  }
  if (p == fPpb) return;
  const bool start = fX0 >= -(kEdge + 0.5) / fPpb, first = fSy >= -0.5f;
  fPpb = p;
  fRh = std::clamp(float(p * fRowPer), 3.f, 200.f);
  fX0 = beat - (x - plotL()) / fPpb;
  fSy = float(row * fRh) - (y - kTop);
  if (start) fX0 = std::max(fX0, -kEdge / fPpb);  // zooming never opens a gap before the song or above the tracks
  if (first) fSy = std::max(fSy, 0.f);
  clampView();
  invalidate();
  fPlay = {};
}

void SongOverview::panBy(float dx, float dy) {
  fX0 += dx / fPpb;
  fSy += dy;
  clampView();
  invalidate();
}

bool SongOverview::scroll(const ScrollEvent& e, SkPoint p) {
  if (!fOn) return true;
  // the timeline's own wheel: the same keys, the same glide; it comes back through zoomBy and panBy
  const SkRect tl = fS->timeline()->winRect(), me = winRect();
  const SkPoint q{p.x() + me.left() - tl.left(), p.y() + me.top() - tl.top()};
  uint32_t m = e.mods;
  if (m & kCmd) m = (m & ~(uint32_t)kCmd) | kCtrl;
  if (e.pinch && !fS->wheel.pinch) return true;
  const bool height = m && m == fS->wheel.height, side = m && m == fS->wheel.side;
  if (e.pinch || (m && m == fS->wheel.zoom) || height || (p.y() < kTop && !side && e.dy != 0)) {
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
  if (!fOn) return true;  // fading out: the press is not for what lies under it yet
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
  fArt.clear();
  fRows.clear();
  fRowOf.assign(S->tracks.size(), -1);
  const double end = std::max(16.0, S->endBeat), step = end / 6000;
  const fm::Value off = S->value().get("pautoOff"), acol = S->value().get("acol");
  std::unordered_map<std::string, std::vector<const std::string*>> of;  // the parameter lanes of each track
  for (const auto& [id, pts] : S->pauto) {                              // "<kind>:<track>:<key>"
    const size_t a = id.find(':'), b = a == std::string::npos ? a : id.find(':', a + 1);
    if (pts.empty() || b == std::string::npos || off.get(id).isBool()) continue;
    of[id.substr(a + 1, b - a - 1)].push_back(&id);
  }
  for (size_t i = 0; i < S->tracks.size(); ++i) {
    const song::Track& t = S->tracks[i];
    if (t.hidden) continue;
    fRowOf[i] = (int)fRows.size();
    Row r{(int)i, {}, 0, 0};
    if (auto it = of.find(t.id); it != of.end()) {
      std::sort(it->second.begin(), it->second.end(), [](const std::string* a, const std::string* b) { return *a < *b; });
      for (const std::string* id : it->second) r.lines.push_back({linePath(S->pauto.at(*id), 0, end, 0, step), laneColour(acol, "p:" + *id, r.lines.size())});
    }
    for (const song::Clip& c : t.clips) {
      std::vector<const std::string*> keys;
      for (const auto& [key, pts] : c.env) if (!pts.empty() && !c.envOff.count(key)) keys.push_back(&key);
      std::sort(keys.begin(), keys.end(), [](const std::string* a, const std::string* b) { return *a < *b; });
      for (size_t k = 0; k < keys.size(); ++k) r.lines.push_back({linePath(c.env.at(*keys[k]), 0, c.len, c.start, step), laneColour(acol, *keys[k], k)});
    }
    if (t.group || t.bus) {  // a group shows where its tracks have something
      r.a = 1e18;
      r.b = -1;
      for (size_t j = i + 1; j < S->tracks.size() && S->tracks[j].depth > t.depth; ++j)
        for (const song::Clip& c : S->tracks[j].clips) { r.a = std::min(r.a, c.start); r.b = std::max(r.b, c.start + c.len); }
    }
    fRows.push_back(std::move(r));
  }
}

const SongOverview::Art& SongOverview::art(const song::Clip& c) {
  auto [it, fresh] = fArt.try_emplace(c.id);
  Art& a = it->second;
  if (!fresh) return a;
  if (c.midi) {  // each note a fine line
    const int span = std::max(1, c.hi - c.lo);
    for (const song::Note& n : c.notes) {
      const float y = c.hi <= c.lo ? 0.55f : 0.2f + 0.7f * float(c.hi - n.p) / span, x = std::max(0.f, n.s);
      a.path.moveTo(x, y);
      a.path.lineTo(std::max(x + 0.02f, std::min(n.s + n.l, (float)c.len)), y);
    }
    return a;
  }
  a.wave = true;
  const song::Song& S = *fS->song();
  auto pk = S.peaks.find(c.buf);
  if (pk == S.peaks.end() || pk->second.n() <= 0) return a;
  const song::Peaks& P = pk->second;
  const double per = double(P.frames) / P.sr / P.n();  // seconds in one bin
  const double s0 = S.tempo.on() ? S.tempo.secOf(c.start) - c.off * 60 / S.tempo.first() : 0;
  auto binAt = [&](double beat) { return S.tempo.on() ? (S.tempo.secOf(c.start + beat) - s0) / per : (c.off + beat) * 60 / S.bpm / per; };
  const int N = std::clamp((int)(c.len * 4), 8, 400);
  std::vector<SkPoint> low;
  for (int i = 0; i < N; ++i) {
    const int b0 = std::max(0, (int)binAt(c.len * i / N)), b1 = std::min(P.n(), std::max(b0 + 1, (int)binAt(c.len * (i + 1) / N)));
    int lo = 0, hi = 0;
    for (int k = b0; k < b1; ++k) { lo = std::min<int>(lo, P.mm[(size_t)(2 * k)]); hi = std::max<int>(hi, P.mm[(size_t)(2 * k + 1)]); }
    const float x = float(c.len * (i + 0.5) / N);
    if (i == 0) a.path.moveTo(x, 0.5f - 0.46f * hi / 32767.f); else a.path.lineTo(x, 0.5f - 0.46f * hi / 32767.f);
    low.push_back({x, 0.5f - 0.46f * lo / 32767.f});
  }
  for (auto q = low.rbegin(); q != low.rend(); ++q) a.path.lineTo(*q);
  a.path.close();
  return a;
}

void SongOverview::paint(SkCanvas* c, const Ctx& x) {
  useOverlay();
  c->clipRect(area());
  c->drawRect(area(), fillP(pageC(0xff0b0d0f)));
  song::Song* S = fS->song();
  if (!S) return;
  ++paints;
  build();
  fSign = sign();
  const SkRect dirty = c->getLocalClipBounds();
  const SkColor white = pageC(0xffffffff);

  // While it fades, everything is on its way from where the arrangement has it to its place here (or back).
  const ArrView& v = fS->view();
  const float k = std::clamp(alpha, 0.f, 1.f);
  const SkRect me = winRect(), tl = fS->timeline()->winRect();
  const float ax = tl.left() - me.left(), ay = tl.top() - me.top();
  const bool right = fS->headersRight();
  const float col = lerp(right ? bounds().width() - ax - tl.width() : ax, kCol, k), W = bounds().width();
  const float pl = right ? 0 : col, pr = right ? W - col : W, top = kTop, bot = tracksB();
  const double ppb = v.ppb + (fPpb - v.ppb) * k;
  const float x0 = lerp(ax - float(v.x0 * v.ppb), plotL() - float(fX0 * fPpb), k);  // where beat 0 is
  auto X = [&](double b) { return x0 + float(b * ppb); };
  auto rowY = [&](const Row& r, int i, float& y, float& h) {
    y = kTop + i * fRh - fSy;
    h = fRh;
    if (k < 1) { y = lerp(ay + fS->rowTop(r.track) - v.y0, y, k); h = lerp(fS->rowHeight(r.track), h, k); }
  };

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
  for (const Bar& b : bars) c->drawRect(SkRect::MakeXYWH(b.x, top, 1, bot - top), fillP(withAlpha(white, 0.05f)));
  SkPaint thin;
  thin.setAntiAlias(true);
  thin.setStyle(SkPaint::kStroke_Style);
  thin.setStrokeWidth(0);
  SkPaint line = lineP(0, 1);
  line.setAntiAlias(true);
  line.setStrokeJoin(SkPaint::kRound_Join);
  SkFont name = x.text.inter(600, 8);
  for (size_t i = 0; i < fRows.size(); ++i) {
    const Row& r = fRows[i];
    float y, h;
    rowY(r, (int)i, y, h);
    if (y > dirty.bottom() || y + h < dirty.top() || y > bot || y + h < top) continue;
    const song::Track& t = S->tracks[(size_t)r.track];
    const bool quiet = t.mute, picked = r.track == fS->selTrack && !fS->masterSelected();
    const float body = h - std::min(1.5f, h * 0.15f);
    if (dirty.right() > pl && dirty.left() < pr) {
      c->save();
      c->clipRect(SkRect::MakeLTRB(pl, y, pr, y + h));
      if (picked) c->drawRect(SkRect::MakeLTRB(pl, y, pr, y + body), fillP(withAlpha(white, 0.035f)));
      if (r.b > r.a) c->drawRect(SkRect::MakeLTRB(X(r.a), y + body / 2 - 1.5f, X(r.b), y + body / 2 + 1.5f), fillP(withAlpha(t.color, quiet ? 0.2f : 0.55f)));
      for (const song::Clip& q : t.clips) {
        const SkRect b = SkRect::MakeLTRB(X(q.start), y, std::max(X(q.start) + 1.5f, X(q.start + q.len) - 0.5f), y + body);
        if (b.right() < std::max(pl, dirty.left()) || b.left() > std::min(pr, dirty.right())) continue;
        const bool dim = quiet || q.mute, on = fS->sel.count(q.id);
        c->drawRect(b, fillP(withAlpha(dim ? x.th.dis : t.color, dim ? 0.14f : on ? 0.5f : 0.26f)));
        if (b.width() >= 4 && b.height() >= 9) {  // what is in it, faint
          const Art& a = art(q);
          if (!a.path.isEmpty()) {
            c->save();
            c->clipRect(b);
            c->translate(b.left(), b.top());
            c->scale((float)ppb, b.height());
            const SkColor ink = withAlpha(dim ? x.th.dis : mix(t.color, white, 0.55f), dim ? 0.2f : 0.4f);
            if (a.wave) c->drawPath(a.path, fillP(ink)); else { thin.setColor(ink); c->drawPath(a.path, thin); }
            c->restore();
          }
        }
        if (on) c->drawRect(b.makeInset(0.75f, 0.75f), lineP(white, 1.5f));
        if (b.height() >= 11 && b.width() >= 18) {
          c->save();
          c->clipRect(b.makeInset(2, 0));
          utf8::draw(c, q.name, b.left() + 3, b.top() + 8.5f, name, fillP(withAlpha(white, dim ? 0.35f : 0.8f)));
          c->restore();
        }
      }
      // every automation, clear, over each other
      if (body >= 5) {
        const SkMatrix m = SkMatrix::Translate(x0, y + 1.5f) * SkMatrix::Scale((float)ppb, body - 3);
        for (const Line& l : r.lines) {
          SkRect lb = m.mapRect(l.path.getBounds());
          if (lb.right() < std::max(pl, dirty.left()) || lb.left() > std::min(pr, dirty.right())) continue;
          line.setColor(quiet ? withAlpha(l.color, 0.4f) : l.color);
          c->drawPath(l.path.makeTransform(m), line);
        }
      }
      c->restore();
    }
    // its name
    const float nx = right ? pr : 0;
    if (dirty.left() < nx + col && dirty.right() > nx) {
      if (picked) c->drawRect(SkRect::MakeXYWH(nx, y, col, body), fillP(withAlpha(white, 0.08f)));
      c->drawRect(SkRect::MakeXYWH(nx, y, 3, body), fillP(quiet ? withAlpha(t.color, 0.35f) : t.color));
      if (h >= 7) {
        const float size = std::clamp(h * 0.8f, 6.f, 9.f);
        c->save();
        c->clipRect(SkRect::MakeXYWH(nx, y, col - 5, h));
        SkFont f = x.text.inter(t.group || t.bus ? 700 : 500, size);
        utf8::draw(c, t.name, nx + 9 + std::min(4, t.depth) * 6.f, y + std::min(body / 2 + size * 0.36f, 12.f), f, fillP(withAlpha(white, quiet ? 0.35f : picked ? 1.f : 0.75f)));
        c->restore();
      }
    }
  }
  c->restore();

  // ---- the ruler: sections, the loop, bar numbers
  if (dirty.top() < top) {
    c->drawRect(SkRect::MakeLTRB(0, 0, W, top), fillP(pageC(0xff17191c)));
    c->save();
    c->clipRect(SkRect::MakeLTRB(pl, 0, pr, top));
    SkFont f = x.text.inter(600, 9);
    for (const song::Section& s : S->sections) {
      const SkRect b = SkRect::MakeLTRB(X(s.start) + 0.5f, 1, X(s.start + s.len) - 0.5f, 14);
      if (b.right() < pl || b.left() > pr || b.isEmpty()) continue;
      c->drawRect(b, fillP(withAlpha(s.color, 0.32f)));
      c->drawRect(SkRect::MakeLTRB(b.left(), 1, b.right(), 3), fillP(s.color));
      if (b.width() < 14) continue;
      c->save();
      c->clipRect(b.makeInset(2, 0));
      utf8::draw(c, s.name, b.left() + 4, 11.5f, f, fillP(withAlpha(white, 0.85f)));
      c->restore();
    }
    if (S->loopOn && S->loopB > S->loopA) c->drawRect(SkRect::MakeLTRB(X(S->loopA), 16, X(S->loopB), top - 1), fillP(pageC(0x664a8dff)));
    SkFont nf = x.text.mono();
    nf.setSize(9);
    for (const Bar& b : bars) {
      c->drawRect(SkRect::MakeXYWH(b.x, 17, 1, top - 17), fillP(withAlpha(white, 0.22f)));
      utf8::draw(c, std::to_string(b.n + 1), b.x + 4, 28, nf, fillP(withAlpha(white, 0.6f)));
    }
    c->restore();
    const SkRect chip = chipRect();
    c->drawRoundRect(chip, 10, 10, fillP(withAlpha(white, 0.12f)));
    SkFont cf = x.text.inter(600, 10.5f);
    utf8::draw(c, "Overview  ×", chip.left() + 11, chip.centerY() + 3.7f, cf, fillP(withAlpha(white, 0.9f)));
  }
  c->drawRect(SkRect::MakeLTRB(0, top - 1, W, top), fillP(withAlpha(white, 0.1f)));

  // ---- the master's loudness at the very bottom
  if (dirty.bottom() >= bot) {
    fS->master.update(*S);
    c->drawRect(SkRect::MakeLTRB(0, bot, W, area().bottom()), fillP(pageC(0xff101214)));
    c->drawRect(SkRect::MakeLTRB(0, bot, W, bot + 1), fillP(withAlpha(white, 0.16f)));
    fS->master.paintSimple(c, SkRect::MakeLTRB(pl, bot + 1, pr, bounds().height()), dirty, x0, ppb, masterGainOf(*S));
    const float nx = right ? pr : 0;
    SkFont f = x.text.inter(700, 9);
    utf8::draw(c, "MASTER", nx + 9, bot + 14, f, fillP(withAlpha(white, 0.75f)));
    SkFont g = x.text.inter(500, 8.5f);
    utf8::draw(c, "Loudness", nx + 9, bot + 26, g, fillP(withAlpha(white, 0.45f)));
  }
}

void SongOverview::paintOverlay(SkCanvas* c, const Ctx& x) {
  if (!fOn || alpha < 1 || !fS->song()) return;
  const float px = LinePos::snap(this, xOf(fS->beatNow()));
  if (px < plotL() - 1 || px > plotR() + 1) return;
  drawPlayheadLine(c, this, fS, x.th, px, 16, bounds().height());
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
  return fSong && !hidden() && fMode == Mode::Arrangement && !fSong->liveOn && !picOn() && pianoRow < 0 && !editingAudio() && !fWzSaved &&
         !(fWarpBar && fWarpBar->track() >= 0) && !(inClip && inClip->track() >= 0);
}

void ArrangeScreen::toggleSongOverview() {
  if (fSong && !hidden() && fMode == Mode::Clips && !fSongOv->isOpen()) setMode(Mode::Arrangement);
  if (!fSongOv->toggle() && fSong) hNotify(fSong->liveOn ? "The song overview shows the arrangement. Leave the Live page first" : "Close the editor in the clip first", 0);
}

SkRect ArrangeScreen::overviewRoom() const {
  SkRect r = fLeftV->winRect();
  r.join(fRightV->winRect());
  return r;
}

void ArrangeScreen::overviewOpened() { endNameEdit(); wake(); }

void ArrangeScreen::playheadShown() {
  fTimeline->playheadTo(fBeat);
  fRuler->playheadTo(fBeat);
  fTimeline->overlayMoved();
  fRuler->overlayMoved();
}

void ArrangeScreen::overviewTo(double ppb, float rowPts, double beat, int track, float in, SkPoint win) {
  const SkRect t = fTimeline->winRect();
  fV.ppb = std::clamp(ppb, kPpbMin, kPpbMax);
  fV.x0 = std::max(0.0, beat - std::clamp(win.x() - t.left(), 0.f, t.width()) / fV.ppb);
  if (wheel.picture && !collapsed) {
    fV.scale = std::clamp(rowPts / fV.rowH, minTrackScale(), maxTrackScale());
    updateRows();
  }
  if (track >= 0) fV.y0 = std::max(0.f, rowTop(track) + in * rowHeight(track) - std::clamp(win.y() - t.top(), 0.f, t.height()));
  if (playing() && follow) { fUserScrollT = now(); if (!followResume) fFollowHeld = true; }  // following does not pull the view away at once
}

}  // namespace fn::ui
