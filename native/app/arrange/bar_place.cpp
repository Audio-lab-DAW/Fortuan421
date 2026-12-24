// Fortuan Native (Ilja, 23 Dec 2026): the parts of the transport bar that lie over it or beside it, and when they come.
//   - the second row (BarShelf): a child of the window's root, as the Map while it peeks, so it lies over everything and moves
//     nothing. It comes while the pointer rests on its grip and goes when the pointer has left it; a click on the grip keeps it.
//   - the Map's tab (MapHandle): also a child of the root, on the bar's edge that faces the Map.
//   - the loop dock's grip (DockGrip): at the song start, on the arrangement.
// Cost: nothing here runs by itself. Places are worked out after a layout and after a scroll; the waiting for the second row
// is one wakeAt(), as the Map's.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/bar_parts.h"
#include "arrange/float_glass.h"
#include "arrange/frame_bars.h"
#include "yoga/Yoga.h"

namespace fn::ui {

namespace {
constexpr double kCome = 0.16, kGo = 0.3;  // seconds: resting on the grip brings the row, leaving it lets it go
bool inTree(const View* v) {
  for (; v; v = v->parent()) if (v->hidden()) return false;
  return true;
}
// a window or a menu lies at this place
bool covered(Window* w, SkPoint p) {
  for (const View* l : w->layers()) if (l->winRect().contains(p.x(), p.y())) return true;
  return false;
}
}  // namespace

void ArrangeScreen::placeBarParts() {
  Window* w = window();
  if (!w || !w->root() || !fTransport || !fShelf || !fMapHandle) return;
  View* root = w->root();
  if (fShelfOwn) root->addChild(std::move(fShelfOwn));
  if (fHandleOwn) root->addChild(std::move(fHandleOwn));
  auto* bar = static_cast<BottomBar*>(fTransport);
  const SkRect rw = root->winRect();
  const float rs = std::max(0.01f, root->winScale());
  const bool seen = inTree(this) && inTree(fTransportRow);
  const bool top = fTransportRow->parent() == fTopSlot;
  // notices stand clear of the bar: its right end is where they stack up
  {
    const SkRect r = seen ? fTransportRow->winRect() : SkRect::MakeEmpty();
    if (w->noteAvoidTop != r.top() || w->noteAvoidBottom != r.bottom()) { w->noteAvoidTop = r.top(); w->noteAvoidBottom = r.bottom(); }
  }

  // the grip: in the row's free edge over the middle island
  const std::vector<SkRect> is = bar->isles();
  const SkRect mid = is.empty() ? bar->bounds() : is[is.size() >= 2 ? 1 : 0];
  const SkRect f = bar->frame();
  const SkRect row = fTransportRow->bounds();
  const SkRect gr = SkRect::MakeXYWH(std::round(f.left() + mid.centerX() * bar->fitScale() - ShelfGrip::kW / 2), top ? row.height() - ShelfGrip::kTall : 0, ShelfGrip::kW, ShelfGrip::kTall);
  // The tab is there while the row holds something: the three switches (Settings > Look), or parts that a narrow window sent
  // there. An empty row has no tab.
  const bool tab = !fShelf->tray()->children().empty();
  if (fShelfGrip->hidden() == tab) {
    fShelfGrip->setHidden(!tab);
    if (!tab && fShelf->isOpen()) { fShelf->pinned = false; openShelf(false); }
  }
  if (gr != fPlaced.grip) { fPlaced.grip = gr; fShelfGrip->placeNow(gr); }  // the place asked for: frames are rounded to pixels
  fShelfGrip->below = top;

  // the second row: over the bar at the window's foot, under it when the bar is above the tracks
  if (!seen && fShelf->isOpen()) { fShelf->pinned = false; openShelf(false); }
  if (fShelf->isOpen()) {
    const SkRect r = fTransportRow->winRect();
    YGNodeRef n = fShelf->node();
    const float at = std::round(top ? (r.bottom() - rw.top()) / rs : (rw.bottom() - r.top()) / rs);
    if (YGNodeStyleGetPosition(n, top ? YGEdgeTop : YGEdgeBottom).value != at || YGNodeStyleGetPosition(n, top ? YGEdgeBottom : YGEdgeTop).unit != YGUnitUndefined) {
      YGNodeStyleSetPosition(n, top ? YGEdgeTop : YGEdgeBottom, at);
      YGNodeStyleSetPosition(n, top ? YGEdgeBottom : YGEdgeTop, YGUndefined);
      fShelf->relayout();
    }
  }

  // The Map's tab (Ilja's pick MT1, 24 Dec 2026) belongs to the bar: it grows out of the bar's edge that faces the Map and
  // stays there in every state, so it is always in the same place to click. Shown, it lies on the Map; hidden with the
  // window's edge behind the bar, it stands in the bar's free edge; while the Map is only up under the pointer it does
  // not move either, and a click there keeps the Map. With no bar beside the Map it stands on the Map's own edge.
  const View* home = fPeek.home ? fPeek.home : fMap ? fMap->parent() : nullptr;
  const bool can = seen && fMap && home && inTree(home);
  if (fMapHandle->hidden() == can) fMapHandle->setHidden(!can);
  if (!can) return;
  const bool up = fPeek.home != nullptr;  // not in its place (yet)
  const bool open = mapShown() || up;
  const bool mapTop = home == fTopSlot;
  // the bar's row next to the Map in the same holder: -1 = the bar is above the Map, 1 = below it, 0 = not beside it
  int side = 0;
  if (fTransportRow->parent() == home) {
    const auto& kids = home->children();
    const int n = (int)kids.size();
    int bi = -1, mi = -1;
    for (int i = 0; i < n; ++i) { if (kids[(size_t)i].get() == fTransportRow) bi = i; if (kids[(size_t)i].get() == fMap) mi = i; }
    // lifted out of its holder while it is up: fPeek.at is the place it has there, between kids[at - 1] and kids[at]
    const bool before = up ? bi < fPeek.at : bi < mi;
    if (bi >= 0 && (up || mi >= 0)) {
      side = before ? -1 : 1;
      const int lo = before ? bi + 1 : (up ? fPeek.at : mi + 1), hi = before ? (up ? fPeek.at : mi) : bi;
      for (int i = lo; i < hi; ++i) {
        const View* k = kids[(size_t)i].get();
        if (k != fMap && !k->hidden() && k->frame().height() > 0) side = 0;  // something stands between them
      }
    }
  }
  float y, tall = MapHandle::kTall;
  bool lowRound, inBar = false;
  if (side) {
    const SkRect br = fTransportRow->winRect();
    const float edge = side < 0 ? br.bottom() : br.top();
    // hidden, or only up, with nothing but the window's edge beyond the bar: there is no room to grow into
    const bool noRoom = (!open || up) && (side < 0 ? !mapTop : mapTop);
    lowRound = side < 0;
    if (noRoom) { tall = MapHandle::kHid; inBar = true; lowRound = !lowRound; y = side < 0 ? edge - tall : edge; }
    else y = side < 0 ? edge : edge - tall;
  } else {
    float edge;
    if (open) {
      const SkRect mr = fMap->winRect();
      edge = mr.isEmpty() ? fPeek.y : mapTop ? mr.bottom() : mr.top();  // not laid out yet: it is still behind its edge
    } else { atMapEdge({-1e6f, -1e6f}); edge = fPeek.y; }
    if (!open) tall = MapHandle::kHid;
    y = mapTop ? (open ? edge - (tall - MapHandle::kOnEdge) : edge) : (open ? edge - MapHandle::kOnEdge : edge - tall);
    lowRound = open != mapTop;
  }
  const SkRect hw = home->winRect();
  const SkRect hr = SkRect::MakeXYWH(std::round((hw.centerX() - MapHandle::kW / 2 - rw.left()) / rs), std::round((y - rw.top()) / rs), MapHandle::kW, tall);
  const bool keep = up && !fPeek.slide;
  if (fMapHandle->open != open || fMapHandle->atTop != mapTop || fMapHandle->keeps != keep || fMapHandle->lowRound != lowRound || fMapHandle->inBar != inBar) {
    fMapHandle->open = open;
    fMapHandle->atTop = mapTop;
    fMapHandle->keeps = keep;
    fMapHandle->lowRound = lowRound;
    fMapHandle->inBar = inBar;
    fMapHandle->invalidate();
  }
  if (hr != fPlaced.handle) { fPlaced.handle = hr; fMapHandle->placeNow(hr); }
}

// after a layout, a scroll or a zoom: it goes with the song start, and lays out nothing
void ArrangeScreen::placeDockGrip() {
  if (!fDockGrip) return;
  const SkRect t = fTimeline->frame();
  const float x = fTimeline->xOf(0);
  const bool can = fSong && !fSong->liveOn && fMode == Mode::Arrangement && !fRightV->hidden() && x < t.width() - 24 && t.height() > 3 * DockGrip::kTall;
  fDockGrip->show(can);
  if (!can) return;
  // Closed: left of the song start's line, and at the tracks' left edge while the song is scrolled past it; where nothing of the
  // arrangement shows left of the timeline (the headers on the right), inside it. Open: on the dock's right edge.
  const float least = fHdrRight ? 0 : -DockGrip::kLine;
  const float at = fDockOn ? x - DockGrip::kW : std::max(least, x - DockGrip::kLine);
  const SkRect r = SkRect::MakeXYWH(std::round(t.left() + at), std::round(t.top() + (t.height() - DockGrip::kTall) / 2), DockGrip::kW, DockGrip::kTall);
  if (r != fPlaced.dock) { fPlaced.dock = r; fDockGrip->placeNow(r); }
}

void ArrangeScreen::openShelf(bool on) {
  if (!fShelf) return;
  fShelfAt.wait = false;
  if (on == fShelf->isOpen()) return;
  fShelf->open(on);
  fShelfGrip->lit = on;
  fShelfGrip->invalidate();
  if (on) {
    if (Window* w = window()) fShelfAt.layers = (int)w->layers().size() - w->tooltipOpen();
    placeBarParts();
  }
}

// The grip's click and drag: the dock comes out of the tracks' left edge and goes back into it, in one movement. The dock is a
// place left of bar 1, so the view glides there and the grip goes with the dock's edge.
void ArrangeScreen::slideDock(bool on) {
  if (!fSong) return;
  const double from = on ? std::min(fV.x0, 0.0) : fV.x0;
  if (Tween::instant || (!on && fV.x0 >= 0)) { fDockSlide.on = false; setDock(on); return; }
  if (on) setDock(true);
  fDockSlide = {true, on, from, on ? dock()->openBeat() : 0.0, -1};
  if (on) { fV.x0 = from; viewChanged(); }
  animate();
}

void ArrangeScreen::stepDockSlide(double t) {
  if (!fDockSlide.on) return;
  if (!fSong) { fDockSlide.on = false; return; }
  if (fDockSlide.t0 < 0) fDockSlide.t0 = t;
  const double u = std::clamp((t - fDockSlide.t0) / 0.2, 0.0, 1.0);
  if (u >= 1) {
    fDockSlide.on = false;
    if (!fDockSlide.open) { setDock(false); return; }
  }
  fV.x0 = fDockSlide.from + (fDockSlide.to - fDockSlide.from) * easeOut((float)u);
  viewChanged();
}

void ArrangeScreen::dragDock(int phase, float dx) {
  if (!fSong) return;
  if (phase == 0) {
    fDockSlide.on = false;
    fDockDrag = std::min(fV.x0, 0.0);
    if (!fDockOpen) { fDockOpen = true; fDockBtn->setOn(true); }
    return;
  }
  const double out = dock()->openBeat();
  if (phase == 1) {
    fV.x0 = std::clamp(fDockDrag - dx / std::max(0.01f, fTimeline->winScale()) / fV.ppb, std::min(out, fDockDrag), 0.0);
    viewChanged();
  } else {
    slideDock(fV.x0 < out / 2);  // more than half of it is out: it comes, else it goes
  }
}

// every move of the pointer, in window points
void ArrangeScreen::partsPointer(SkPoint p, bool inside, bool down) {
  Window* w = window();
  if (!w || !fShelf || !fShelfGrip) return;
  // the loop dock's grip: near it the Dock button shows
  if (fDockGrip) {
    // on the grip it comes; then it stays while the pointer is on the button too
    SkRect at = fDockGrip->isNear() ? fDockGrip->winRect().makeOutset(6, 8) : fDockGrip->gripRect().makeOutset(0, 8);
    if (!fDockGrip->isNear()) at.fLeft -= 6;  // from the headers' side a little earlier; on the song's side the clips keep the pointer
    const bool by = inside && fDockGrip->shown() && inTree(fDockGrip) && at.contains(p.x(), p.y()) && !covered(w, p);
    fDockGrip->setNear(fDockGrip->isNear() ? by || down : by && !down);  // a press that began on it keeps it
  }
  // the second row: on its grip, on the row itself, or on the way between them
  const bool open = fShelf->isOpen();
  bool want = fShelf->pinned;
  if (inside && inTree(fShelfGrip)) {
    const SkRect g = fShelfGrip->winRect().makeOutset(4, 3);
    const bool onGrip = g.contains(p.x(), p.y());
    SkRect tray = open ? fShelf->tray()->winRect().makeOutset(8, 8) : SkRect::MakeEmpty();
    if (open) tray.join(g);
    want = want || (open ? tray.contains(p.x(), p.y()) : onGrip && !down && !covered(w, p));
  }
  fShelfAt.want = want;
  if (want == open) { fShelfAt.wait = false; return; }
  if (!fShelfAt.wait) { fShelfAt.wait = true; fShelfAt.since = -1; wake(); }
}

void ArrangeScreen::stepShelf(double t) {
  if (!fShelfAt.wait || !window()) return;
  if (fShelfAt.since < 0) fShelfAt.since = t;
  const bool open = fShelf->isOpen();
  // a press that began on it, or a menu of one of its buttons, keeps it
  if (open && (fPeek.down || (int)window()->layers().size() - window()->tooltipOpen() > fShelfAt.layers)) fShelfAt.since = t;
  const double due = fShelfAt.since + (open ? kGo : kCome);
  if (t < due - 1e-6) { wakeAt(due); return; }
  fShelfAt.wait = false;
  if (fShelfAt.want != open) openShelf(fShelfAt.want);
}

void ArrangeScreen::mapMenu(SkPoint at) {
  if (!window()) return;
  std::vector<MenuItem> m = viz.menu();  // the Map, the Visualizer, Spectrum over everything
  addControlItems(m, "transport.map");
  openMenu(*window(), std::move(m), at);
}

void ArrangeScreen::shelfTab(bool on) {
  if (on == fShelfTab) return;
  fShelfTab = on;
  if (fChips) fChips();
  if (fShelfGrip) fShelfGrip->invalidate();
}

void ArrangeScreen::barIslands(bool on) {
  auto* bar = static_cast<BottomBar*>(fTransport);
  if (!bar || bar->islands == on) return;
  bar->islands = on;
  FloatHolder::moved(bar);  // one pane, or three
  bar->invalidate();
}

}  // namespace fn::ui
