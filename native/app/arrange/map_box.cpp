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
  if (!n || y <= fS->fRowY[0]) return 1;
  const float rh = rowStep();
  float m = kTop;
  for (int i = 0; i < n; ++i) {
    const float a = fS->fRowY[i], b = fS->fRowY[i + 1], mh = S->tracks[i].bus ? 0 : rh;
    if (y < b) return m + (b > a ? (y - a) / (b - a) * mh : 0);
    m += mh;
  }
  return clipsBottom() - 1;
}
float ArrOverview::contentY(float my) const {
  const song::Song* S = fS->fSong.get();
  const int n = S ? (int)S->tracks.size() : 0;
  const float rh = rowStep();
  float m = kTop;
  for (int i = 0; i < n; ++i) {
    if (S->tracks[i].bus) continue;
    if (my < m + rh) return fS->fRowY[i] + std::max(0.f, (my - m) / rh) * (fS->fRowY[i + 1] - fS->fRowY[i]);
    m += rh;
  }
  return n ? fS->fRowY[n] : 0;
}

SkRect ArrOverview::viewBox() const {
  const ArrView& v = fS->fV;
  const float w = bounds().width(), h = clipsBottom();
  const float x0 = std::clamp(xOf(v.x0), 0.f, std::max(0.f, w - 8)), x1 = std::clamp(xOf(v.x0 + fS->timelineWidth() / v.ppb), x0 + 8, std::max(x0 + 8, w));
  const float y0 = std::clamp(mapY(v.y0), 0.f, std::max(0.f, h - 8)), y1 = std::clamp(mapY(v.y0 + fS->fTimeline->frame().height()), y0 + 8, std::max(y0 + 8, h));
  return SkRect::MakeLTRB(x0, y0, x1, y1);
}

ArrOverview::Grab ArrOverview::grabAt(SkPoint p) const {
  const SkRect b = viewBox();
  const float t = 8;
  if (!b.makeOutset(t, t).contains(p.x(), p.y())) return Grab::Out;
  if (xOf(fS->fV.x0) > bounds().width() - 8) return Grab::Move;  // the view is past the Map's end: the box waits at the edge
  const float l = std::fabs(p.x() - b.left()), r = std::fabs(p.x() - b.right()), u = std::fabs(p.y() - b.top()), d = std::fabs(p.y() - b.bottom());
  // a small box keeps a middle to move it by
  const float tx = std::min(t, b.width() / 4 + 1), ty = std::min(t, b.height() / 4 + 1);
  const bool inX = p.x() > b.left() + tx && p.x() < b.right() - tx, inY = p.y() > b.top() + ty && p.y() < b.bottom() - ty;
  if (inX && inY) return Grab::Move;
  const float m = std::min({l, r, u, d});
  return m == l ? Grab::Left : m == r ? Grab::Right : m == u ? Grab::Top : Grab::Bottom;
}

void ArrOverview::drawBox(SkCanvas* c, const Ctx& x) const {
  const SkRect b = viewBox();
  const float w = bounds().width(), h = clipsBottom();
  const SkPaint dark = fillP(SkColorSetARGB(51, 0, 0, 0));  // the rest of the song a little darker
  c->drawRect(SkRect::MakeLTRB(0, 0, b.left(), h), dark);
  c->drawRect(SkRect::MakeLTRB(b.right(), 0, w, h), dark);
  c->drawRect(SkRect::MakeLTRB(b.left(), 0, b.right(), b.top()), dark);
  c->drawRect(SkRect::MakeLTRB(b.left(), b.bottom(), b.right(), h), dark);
  const float r = std::min({8.f, b.width() / 3, b.height() / 2.5f}), side = std::clamp(b.width() / 5, 2.f, 5.f);
  c->drawRRect(SkRRect::MakeRectXY(b, r, r), fillP(pageC(SkColorSetARGB(23, 255, 255, 255))));
  SkPaint rim = lineP(SkColorSetARGB(140, 0, 0, 0));
  rim.setAntiAlias(true);
  c->drawRRect(SkRRect::MakeRectXY(b.makeOutset(0.5f, 0.5f), r + 0.5f, r + 0.5f), rim);
  // the frame: solid sides to hold, thin edges between them; the side a drag would take is in the accent colour
  const SkRRect outer = SkRRect::MakeRectXY(b, r, r);
  const float ir = std::max(0.f, r - side / 2);
  const SkRRect inner = SkRRect::MakeRectXY(SkRect::MakeLTRB(b.left() + side, b.top() + 1, b.right() - side, b.bottom() - 1), ir, ir);
  const SkColor white = calmC(pageC(SkColorSetARGB(128, 236, 238, 244)));
  c->drawDRRect(outer, inner, fillP(white));
  const Grab g = fGrab != Grab::None ? fGrab : fHoverG;
  if (g == Grab::Left || g == Grab::Right) {
    const float k = std::max(side, r) + 1;
    c->save();
    c->clipRect(g == Grab::Left ? SkRect::MakeLTRB(b.left() - 1, b.top() - 1, b.left() + k, b.bottom() + 1) : SkRect::MakeLTRB(b.right() - k, b.top() - 1, b.right() + 1, b.bottom() + 1));
    c->drawDRRect(outer, inner, fillP(x.th.accent));
    c->restore();
  } else if (g == Grab::Top || g == Grab::Bottom) {
    c->drawRect(SkRect::MakeXYWH(b.left() + r, g == Grab::Top ? b.top() : b.bottom() - 2, std::max(4.f, b.width() - 2 * r), 2), fillP(x.th.accent));
  }
  if (side >= 4) {
    const float gl = std::clamp(b.height() * 0.36f, 4.f, 14.f);
    for (float gx : {b.left() + side / 2, b.right() - side / 2}) c->drawRect(SkRect::MakeXYWH(gx - 0.6f, b.centerY() - gl / 2, 1.2f, gl), fillP(SkColorSetARGB(102, 0, 0, 0)));
  }
  if (b.width() > 60 && b.height() > 26)
    for (Grab q : {Grab::Top, Grab::Bottom})
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(b.centerX() - 10, q == Grab::Top ? b.top() : b.bottom() - 2.5f, 20, 2.5f), 1.25f, 1.25f), fillP(g == q ? x.th.accent : white));
}

// ---- the mouse
bool ArrOverview::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down && hideRect().contains(p.x(), p.y())) { fHide = true; return true; }
  if (fHide) { if (e.kind == PointerEvent::Up) { fHide = false; if (hideRect().contains(p.x(), p.y())) fS->toggleMap(); } return true; }
  if (!fS->fSong) return false;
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
    const Grab g = hideRect().contains(p.x(), p.y()) ? Grab::None : grabAt(p);
    if (g != fHoverG) { fHoverG = g; invalidate(); }
    return false;
  }
  if (e.kind == PointerEvent::Down) {
    fZoomLeft = 0;  // a press stops what still glides
    fS->fTimeline->stopGlide();
    if (e.button == 1 && window()) {  // the panels: the Map, the Visualizer and where it sits
      const SkRect wr = winRect();
      openMenu(*window(), fS->viz.menu(), {wr.left() + p.x(), wr.top() + p.y()});
      return true;
    }
    if (e.button != 0) return true;
    if (fS->songOverview()->isOpen()) fS->songOverview()->leave();  // the box is about the arrangement: show it
    if (e.clicks >= 2) { fS->fitSongToggle(&fBefore); fGrab = Grab::None; return true; }
    fBefore = fS->viewState();
    fGrab = grabAt(p);
    if (fGrab == Grab::Out) {  // beside the box: the view jumps there and can be dragged on
      v.x0 = beatAt(p.x()) - fS->timelineWidth() / v.ppb / 2;
      v.y0 = contentY(p.y()) - h / 2;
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
    const float px = std::clamp(p.x(), 0.f, bounds().width()), py = std::clamp(p.y(), 0.f, clipsBottom());
    const double w = fS->timelineWidth(), right = fStart.x0 + w / fStart.ppb;
    switch (fGrab) {
      case Grab::Move:
        v.x0 = fStart.x0;
        if (std::fabs(p.x() - fP0.x()) >= 1) v.x0 = std::clamp(fStart.x0, fS->dockOpen() ? fStart.x0 : 0.0, std::max(0.0, beatAt(bounds().width() - 8))) + beatAt(p.x()) - beatAt(fP0.x());  // from the edge at once
        if (std::fabs(p.y() - fP0.y()) >= 1) v.y0 = contentY(std::max(kTop, fMapY0) + p.y() - fP0.y());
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
