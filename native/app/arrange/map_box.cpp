// Fortuan Native: the Map's view box, the way the old app worked. The box is what the arrangement shows, in time and in
// tracks. Drag it to move, drag a side to zoom that way, press beside it to jump there, turn the wheel to zoom around the
// pointer (tracks and time together, or time alone: Settings > Arrange > Zoom style), double-click to see the whole song and again to go back.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/song_overview.h"
#include "core/ui/anim.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"

namespace fn::ui {

// ---- the view: a place in the track list that stays put while the rows change height
ArrangeScreen::RowPos ArrangeScreen::rowAt(float y) const {
  RowPos r;
  if (!fSong || fSong->tracks.empty()) return r;
  const int n = (int)fSong->tracks.size();
  if (y < fRowY[0]) return {-1, y};  // above the tracks: points
  if (y >= fRowY[n]) return {n, y - fRowY[n]};
  for (int i = 0; i < n; ++i)
    if (y < fRowY[i + 1]) return {i, std::max(0.f, (y - fRowY[i]) / (fRowY[i + 1] - fRowY[i]))};
  return r;
}
float ArrangeScreen::yAt(const RowPos& r) const {
  const int n = (int)fRowY.size() - 1;
  if (n < 1) return 0;
  if (r.track < 0) return r.in;
  if (r.track >= n) return fRowY[n] + r.in;  // under the tracks: points, the Master row keeps its height
  return fRowY[r.track] + r.in * (fRowY[r.track + 1] - fRowY[r.track]);
}

void ArrangeScreen::fitSongToggle(const ViewState* before) {
  if (!fSong) return;
  if (fFitBack.on) {
    fV.x0 = fFitBack.x0;
    fV.ppb = fFitBack.ppb;
    fV.scale = fFitBack.scale;
    fV.laneH = fFitBack.lane;
    fFitBack.on = false;
    updateRows();
    fV.y0 = fFitBack.y0;
    roam();  // back to where a hand had put it
    viewChanged();
    return;
  }
  fFitBack = before ? *before : viewState();
  fFitBack.on = true;
  double a = 1e18, b = 0;
  for (const song::Track& t : fSong->tracks)
    for (const song::Clip& c : t.clips) { a = std::min(a, c.start); b = std::max(b, c.start + c.len); }
  if (a > b) { a = 0; b = std::max(8.0, fSong->endBeat); }
  fV.ppb = std::clamp(timelineWidth() / (std::max(8.0, b - a) + 2), kPpbMin, kPpbMax);
  fV.x0 = a - 1;
  if (!collapsed) {
    const float h = std::max(1.f, fTimeline->frame().height());
    for (int i = 0; i < 3; ++i) {  // the lanes and the Master row keep their height, so the rows take what is left
      float rows = 0;
      for (size_t t = 0; t < fSong->tracks.size(); ++t) rows += rowHeight((int)t);
      if (rows <= 0) break;
      fV.scale = std::clamp(fV.scale * std::max(1.f, h - (contentHeight() - rows)) / rows, minTrackScale(), maxTrackScale());
      updateRows();
    }
  }
  fV.y0 = 0;
  viewChanged();
}

// ---- the Map's own geometry: one thin row per track (groups and returns have none), as its picture draws them
float ArrOverview::mapY(float y) const {
  const song::Song* S = fS->fSong.get();
  const int n = S ? (int)S->tracks.size() : 0;
  const Geo g = geo();
  if (!n || y <= fS->fRowY[0]) return g.clipsA - 1;
  const float rh = rowStep();
  float m = g.clipsA;
  for (int i = 0; i < n; ++i) {
    const float a = fS->fRowY[i], b = fS->fRowY[i + 1], mh = S->tracks[i].bus ? 0 : rh;
    if (y < b) return m + (b > a ? (y - a) / (b - a) * mh : 0);
    m += mh;
  }
  return g.end - 1;
}
float ArrOverview::contentY(float my) const {
  const song::Song* S = fS->fSong.get();
  const int n = S ? (int)S->tracks.size() : 0;
  const float rh = rowStep();
  float m = geo().clipsA;
  for (int i = 0; i < n; ++i) {
    if (S->tracks[i].bus) continue;
    if (my < m + rh) return fS->fRowY[i] + std::max(0.f, (my - m) / rh) * (fS->fRowY[i + 1] - fS->fRowY[i]);
    m += rh;
  }
  return n ? fS->fRowY[n] : 0;
}

namespace { constexpr float kEdgeBox = 15; }  // a view past the song's end: its box waits here, clear of the line that sizes the picture
SkRect ArrOverview::viewBox() const {
  const ArrView& v = fS->fV;
  const Geo g = geo();
  const float w = bounds().width(), h = g.end;
  const float x0 = std::clamp(xOf(v.x0), 0.f, std::max(0.f, w - kEdgeBox)), x1 = std::clamp(xOf(v.x0 + fS->timelineWidth() / v.ppb), x0 + 8, std::max(x0 + 8, w));
  if (!clipsOn) return SkRect::MakeLTRB(x0, g.clipsA - 1, x1, h);  // no tracks to choose from: time alone
  const float y0 = std::clamp(mapY(v.y0), g.clipsA - 1, std::max(g.clipsA - 1, h - 8)), y1 = std::clamp(mapY(v.y0 + fS->fTimeline->frame().height()), y0 + 8, std::max(y0 + 8, h));
  return SkRect::MakeLTRB(x0, y0, x1, y1);
}

ArrOverview::Grab ArrOverview::grabAt(SkPoint p) const {
  const SkRect b = viewBox();
  const float t = 8;
  if (!b.makeOutset(t, t).contains(p.x(), p.y())) return Grab::Out;
  if (xOf(fS->fV.x0) > bounds().width() - kEdgeBox) return Grab::Move;  // the view is past the Map's end: the box waits at the edge
  if (!clipsOn) return p.x() < b.left() + std::min(t, b.width() / 4 + 1) ? Grab::Left : p.x() > b.right() - std::min(t, b.width() / 4 + 1) ? Grab::Right : Grab::Move;
  const float l = std::fabs(p.x() - b.left()), r = std::fabs(p.x() - b.right()), u = std::fabs(p.y() - b.top()), d = std::fabs(p.y() - b.bottom());
  // a small box keeps a middle to move it by
  const float tx = std::min(t, b.width() / 4 + 1), ty = std::min(t, b.height() / 4 + 1);
  const bool inX = p.x() > b.left() + tx && p.x() < b.right() - tx, inY = p.y() > b.top() + ty && p.y() < b.bottom() - ty;
  if (inX && inY) return Grab::Move;
  const float m = std::min({l, r, u, d});
  return m == l ? Grab::Left : m == r ? Grab::Right : m == u ? Grab::Top : Grab::Bottom;
}

// a mix of Ilja's picks VW1 and VW2 (25 Dec 2026): a thin frame around what the arrangement shows, a line at its foot, the
// rest of the song a little darker; the side a drag would take lights up
void ArrOverview::drawBox(SkCanvas* c, const Ctx& x) const {
  const SkRect v = viewBox();
  const Geo o = geo();
  auto at = [](float q) { return std::round(q); };
  const SkRect b = SkRect::MakeLTRB(at(v.left()), at(v.top()), at(v.right()), at(v.bottom()));
  const float w = bounds().width(), top = o.clipsA - 1, h = o.end;
  const SkPaint dark = fillP(withAlpha(mapGround(x.th), 0.2f));
  auto rect = [&](float l, float t, float r, float z, const SkPaint& p) { if (r > l && z > t) c->drawRect(SkRect::MakeLTRB(l, t, r, z), p); };
  rect(0, top, b.left(), h, dark);
  rect(b.right(), top, w, h, dark);
  rect(b.left(), top, b.right(), b.top(), dark);
  rect(b.left(), b.bottom(), b.right(), h, dark);
  c->drawRect(b, fillP(withAlpha(x.th.ink, 0.05f)));
  const bool hot = hovered() || fGrab != Grab::None;
  const SkPaint line = fillP(withAlpha(x.th.ink, hot ? 1.f : 0.62f)), foot = fillP(x.th.ink), blue = fillP(x.th.accent);
  const Grab g = fGrab != Grab::None ? fGrab : fHoverG;
  rect(b.left(), b.top(), b.right(), b.top() + 1, line);
  rect(b.left(), b.top(), b.left() + 1, b.bottom(), line);
  rect(b.right() - 1, b.top(), b.right(), b.bottom(), line);
  rect(b.left(), b.bottom() - (b.height() < 16 ? 2.f : 3.f), b.right(), b.bottom(), foot);
  if (g == Grab::Left) rect(b.left(), b.top(), b.left() + 2, b.bottom(), blue);
  else if (g == Grab::Right) rect(b.right() - 2, b.top(), b.right(), b.bottom(), blue);
  else if (g == Grab::Top) rect(b.left(), b.top(), b.right(), b.top() + 2, blue);
  else if (g == Grab::Bottom) rect(b.left(), b.bottom() - 3, b.right(), b.bottom(), blue);
  if (hot && b.width() > 14 && b.height() > 24)  // something to hold
    for (float gx : {b.left(), b.right()}) c->drawRect(SkRect::MakeXYWH(gx - 1.5f, at(b.centerY()) - 7, 3, 14), fillP(x.th.ink));
}

// ---- the mouse
bool ArrOverview::pointer(const PointerEvent& e, SkPoint p) {
  if (!fS->fSong) return false;
  if (fPart) { if (e.kind == PointerEvent::Up) fPart = false; return true; }
  if (e.kind == PointerEvent::Down && e.button == 0 && fGrab == Grab::None) {
    if (const int i = partAt(p); i >= 0) {  // a part's name: the view shows that part; a double-click plays from it
      const song::Section& s = fS->fSong->sections[(size_t)i];
      fPart = true;
      if (e.clicks >= 2) { fS->play(s.start); return true; }
      if (fS->songOverview()->isOpen()) fS->songOverview()->leave();
      fS->fTimeline->stopGlide();
      fS->fV.ppb = std::clamp(fS->timelineWidth() / (std::max(1.0, s.len) * 1.04), ArrangeScreen::kPpbMin, ArrangeScreen::kPpbMax);
      fS->fV.x0 = std::max(0.0, s.start - s.len * 0.02);
      fS->viewChanged();
      return true;
    }
    if (const int i = recentAt(p); i >= 0) {  // where last worked: back there, as near as the view is now
      fPart = true;
      fS->fV.x0 = std::max(0.0, fRecent[(size_t)i] - fS->timelineWidth() / fS->fV.ppb / 2);
      fS->viewChanged();
      return true;
    }
    if (p.y() < geo().row) return false;  // beside the switches: the picture itself is taken (map_panel.cpp)
  }
  // the playhead (task MPH in the web app): grab it within 6 points and drag it; a double-click on it plays from there
  const bool free = e.mods & (kAlt | kShift);
  if (e.kind == PointerEvent::Down && e.button == 0 && fGrab == Grab::None && std::fabs(p.x() - xOf(fS->fBeat)) < 6) {
    if (e.clicks >= 2) { fS->play(fS->snapBeat(beatAt(p.x()), free)); return true; }
    fPhDrag = true;
    fS->grabPlayhead(beatAt(p.x()), free);
    return true;
  }
  if (fPhDrag) {
    if (e.kind == PointerEvent::Move) fS->dragPlayhead(beatAt(p.x()), free);
    if (e.kind == PointerEvent::Up) { fPhDrag = false; fS->dropPlayhead(); }
    return true;
  }
  ArrView& v = fS->fV;
  const float h = std::max(1.f, fS->fTimeline->frame().height());
  if (e.kind == PointerEvent::Move && fGrab == Grab::None) {
    const Grab g = p.y() < geo().clipsA - 1 ? Grab::None : grabAt(p);
    if (g != fHoverG) { fHoverG = g; invalidate(); }
    return false;
  }
  if (e.kind == PointerEvent::Down) {
    fZoomLeft = 0;  // a press stops what still glides
    fS->fTimeline->stopGlide();
    if (e.button == 1) return false;  // the picture's own menu (map_panel.cpp)
    if (e.button != 0) return true;
    if (fS->songOverview()->isOpen()) fS->songOverview()->leave();  // the box is about the arrangement: show it
    if (e.clicks >= 2) { fS->fitSongToggle(&fBefore); fGrab = Grab::None; return true; }
    fBefore = fS->viewState();
    fGrab = grabAt(p);
    if (fGrab == Grab::Out) {  // beside the box: the view jumps there and can be dragged on
      v.x0 = beatAt(p.x()) - fS->timelineWidth() / v.ppb / 2;
      if (clipsOn && p.y() <= geo().end) v.y0 = contentY(p.y()) - h / 2;
      fS->viewChanged();
      fGrab = Grab::Move;
    }
    fP0 = p;
    fStart = fS->viewState();
    fMapY0 = mapY(v.y0);
    fTopRow = fS->rowAt(v.y0);
    fBotRow = fS->rowAt(v.y0 + h);
    fBotY = v.y0 + h;
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move && fGrab != Grab::None) {
    const float px = std::clamp(p.x(), 0.f, bounds().width()), py = std::clamp(p.y(), 0.f, geo().end);
    const double w = fS->timelineWidth(), right = fStart.x0 + w / fStart.ppb;
    switch (fGrab) {
      case Grab::Move:
        v.x0 = fStart.x0;
        if (std::fabs(p.x() - fP0.x()) >= 1) v.x0 = std::clamp(fStart.x0, 0.0, std::max(0.0, beatAt(bounds().width() - kEdgeBox))) + beatAt(p.x()) - beatAt(fP0.x());  // from the edge at once
        if (clipsOn && std::fabs(p.y() - fP0.y()) >= 1) v.y0 = contentY(std::max(geo().clipsA, fMapY0) + p.y() - fP0.y());
        else v.y0 = fStart.y0;
        break;
      case Grab::Right:
        v.ppb = std::clamp(w / std::max(0.25, beatAt(px) - fStart.x0), ArrangeScreen::kPpbMin, ArrangeScreen::kPpbMax);
        v.x0 = fStart.x0;
        break;
      case Grab::Left:
        v.ppb = std::clamp(w / std::max(0.25, right - beatAt(px)), ArrangeScreen::kPpbMin, ArrangeScreen::kPpbMax);
        v.x0 = right - w / v.ppb;
        break;
      case Grab::Top:
      case Grab::Bottom: {  // fewer tracks in the box = taller tracks
        if (fS->collapsed) return true;
        const bool top = fGrab == Grab::Top;
        // measured with the heights the drag started with
        fS->fV.scale = fStart.scale;
        fS->updateRows();
        const float c = contentY(py), span = std::max(20.f, top ? fBotY - c : c - fStart.y0);
        fS->fV.scale = std::clamp(fStart.scale * h / span, fS->minTrackScale(), fS->maxTrackScale());
        fS->updateRows();
        v.y0 = top ? fS->yAt(fBotRow) - h : fS->yAt(fTopRow);
        break;
      }
      default: break;
    }
    fS->viewChanged();
    return true;
  }
  if (e.kind == PointerEvent::Up) { fGrab = Grab::None; fHoverG = grabAt(p); invalidate(); return true; }
  return false;
}

void ArrOverview::hoverChanged() {
  if (!hovered()) fHoverG = Grab::None;
  invalidate();
}

bool ArrOverview::scroll(const ScrollEvent& e, SkPoint p) {
  if (!fS->fSong) return true;
  const ArrangeScreen::WheelKeys& w = fS->wheel;
  if (e.pinch && !w.pinch) return true;
  uint32_t m = e.mods;
  if (m & kCmd) m = (m & ~(uint32_t)kCmd) | kCtrl;
  if (!e.pinch && m && m == w.side) { fS->scrollBy(-(e.dx != 0 ? e.dx : e.dy) / fS->fV.ppb, 0); return true; }
  const auto z = fS->zoomBy(e);
  const float d = e.dy == 0 && z != ArrangeScreen::ZoomBy::None ? e.dx : e.dy;  // the Mac turns the wheel sideways with Shift
  if (z == ArrangeScreen::ZoomBy::Height) {
    fS->tallerAt(e.pinch ? std::exp(-d * 0.01 * w.speed) : fS->wheelZoom(d), contentY(p.y()));
    return true;
  }
  if (e.dx != 0 && z == ArrangeScreen::ZoomBy::None && std::fabs(e.dx) > std::fabs(e.dy)) { fS->scrollBy(-e.dx / fS->fV.ppb, 0); return true; }
  if (d == 0) return true;
  fZoomTall = fS->zoomTall(z);
  // the wheel alone zooms around the pointer; the amount runs out over a few frames, so it glides
  fZoomBeat = beatAt(p.x());
  fZoomRow = fS->rowAt(contentY(p.y()));
  fZoomLeft += e.pinch ? -d * 0.01 * w.speed : std::log(fS->wheelZoom(d));
  fZoomT = now();
  if (Tween::instant) { fS->zoomTo(std::exp(fZoomLeft), fZoomBeat, fS->yAt(fZoomRow), fZoomTall); fZoomLeft = 0; }
  else animate();
  return true;
}

bool ArrOverview::tick(double t) {
  if (fZoomLeft == 0) return false;
  const double dt = std::clamp(t - fZoomT, 1 / 240.0, 0.064);
  fZoomT = t;
  const double step = std::fabs(fZoomLeft) < 0.003 ? fZoomLeft : fZoomLeft * (1 - std::exp(-dt / 0.04));
  fZoomLeft -= step;
  fS->zoomTo(std::exp(step), fZoomBeat, fS->yAt(fZoomRow), fZoomTall);
  return fZoomLeft != 0;
}

}  // namespace fn::ui
