// Fortuan Native: the hidden Map comes up when the pointer rests at the edge where it was, as in the web app. It lies over
// everything there, moves nothing, and goes away when the pointer leaves it. A click on its tab puts it back in its place.
// The same on every side of the tracks (map_side.h); with several Maps each one comes and goes by itself.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/bar_parts.h"
#include "arrange/frame_bars.h"
#include "arrange/map_panel.h"
#include "yoga/Yoga.h"

namespace fn::ui {

namespace {
constexpr float kZone = 6;                        // points from the edge
constexpr double kRest = 0.28, kLeave = 0.12;     // seconds: resting there brings it up, outside it goes
constexpr float kTabClear = 30;                   // points beside the Map's tab where resting brings nothing up
constexpr double kSlide = 0.16;                   // seconds: the Map slides in after a click on its tab
}

// in its place, or on its way there
bool ArrangeScreen::dockShown(const MapDock& d) const { return d.map && inUse(d) && !d.map->hidden() && (!d.home || d.slide); }
bool ArrangeScreen::mapShown() const { return !fDocks.empty() && dockShown(*fDocks[0]); }

// On the tab and beside it the edge brings nothing up: a click there is a click on the tab, and nothing moves under it
// (Ilja, 24 Dec 2026).
bool ArrangeScreen::nearMapTab(const MapDock& d, SkPoint p) const {
  if (!d.tab || d.tab->hidden()) return false;
  const SkRect r = d.tab->winRect();
  return upright(d.side) ? std::fabs(p.y() - r.centerY()) <= r.height() / 2 + kTabClear : std::fabs(p.x() - r.centerX()) <= r.width() / 2 + kTabClear;
}

// the edge the Map comes out of: its place between the rows, or beside the tracks, which has no size while it is hidden
bool ArrangeScreen::atMapEdge(MapDock& d, SkPoint p) const {
  const View* home = d.home ? d.home : d.map->parent();
  if (!home) return false;
  const SkRect h = home->winRect();
  if (upright(d.side)) {
    d.edge = d.side == MapSide::Left ? h.left() : h.right();
    return p.x() >= d.edge - kZone && p.x() <= d.edge + kZone && p.y() >= h.top() && p.y() <= h.bottom();
  }
  const bool top = d.side == MapSide::Top;
  const auto& kids = home->children();
  const int n = (int)kids.size();
  int at = d.home ? d.at : n;
  if (!d.home) for (int i = 0; i < n; ++i) if (kids[(size_t)i].get() == d.map) at = i;
  auto seen = [&](int i) { const View* k = kids[(size_t)i].get(); return k != d.map && !k->hidden() && k->frame().height() > 0; };
  float y = top ? h.top() : h.bottom();
  if (top) { for (int i = at - 1; i >= 0; --i) if (seen(i)) { y = kids[(size_t)i]->winRect().bottom(); break; } }
  else for (int i = at; i < n; ++i) if (seen(i)) { y = kids[(size_t)i]->winRect().top(); break; }
  d.edge = y;
  return p.y() >= y - kZone && p.y() <= y + kZone && p.x() >= h.left() && p.x() <= h.right();
}

void ArrangeScreen::mapPointer(const PointerEvent& e) {
  if (e.kind == PointerEvent::Down) fPressed = true;
  if (e.kind == PointerEvent::Up) fPressed = false;
  if (!fMap || !window()) return;
  const float z = window()->zoom();
  const SkPoint p{e.x / z, e.y / z};  // window points, as winRect()
  partsPointer(p, e.kind != PointerEvent::Leave && !hidden(), fPressed);
  for (auto& d : fDocks) if (d->map && inUse(*d)) mapPointer(*d, e, p);
}

void ArrangeScreen::mapPointer(MapDock& d, const PointerEvent& e, SkPoint p) {
  if (d.tab && (e.kind != PointerEvent::Move || !fPressed)) {
    bool by = e.kind != PointerEvent::Leave && !d.tab->hidden() && d.tab->winRect().makeOutset(MapHandle::kNear, MapHandle::kNear).contains(p.x(), p.y());
    for (const View* l : window()->layers()) if (by && l->winRect().contains(p.x(), p.y())) by = false;  // a window or a menu lies there
    d.tab->setNear(by);
  }
  if (e.kind != PointerEvent::Move || !fPressed)  // while something is dragged the Map's switches stay as they are
    d.map->pointerAt(p, e.kind != PointerEvent::Leave && !hidden() && !d.map->hidden());
  if (hidden() || (!d.map->hidden() && !d.home) || d.slide) return;
  const bool edge = e.kind != PointerEvent::Leave && atMapEdge(d, p);
  bool want;
  if (d.home) {
    // on its tab too, which stands at its far edge: a click there keeps it
    const bool onTab = d.tab && !d.tab->hidden() && d.tab->winRect().makeOutset(d.tab->hitPad, d.tab->hitPad).contains(p.x(), p.y());
    want = edge || (e.kind != PointerEvent::Leave && (onTab || d.map->winRect().makeOutset(4, 4).contains(p.x(), p.y())));
  } else {
    if (!edge) d.armed = true;  // after Hide the pointer is still there: it has to leave the edge once
    want = edge && d.armed && !fPressed && mapPeeks && !nearMapTab(d, p);
    for (const View* l : window()->layers()) if (l->winRect().contains(p.x(), p.y())) want = false;  // a window or a menu lies there
  }
  const bool now = d.home != nullptr;
  if (want == now) { d.wait = false; return; }
  if (!d.wait) { d.wait = true; d.since = -1; wake(); }
}

void ArrangeScreen::wake(double) {
  bool go = fShelfAt.wait;
  for (auto& d : fDocks) go = go || d->wait || d->slide;
  if (go) animate();
}

// How much of the Map is still behind the edge it comes out of. It stands in its place at its full size and is laid out
// as it will be: a margin of less than nothing lets it reach back over that edge, where it is cut off (not drawn, no
// pointer). So what comes into view is the Map itself, not a squeezed one, and what stands beside it gives way as it comes.
void ArrangeScreen::mapCut(MapDock& d, float cut) {
  if (!d.map || cut == d.cut) return;
  d.cut = cut;
  static constexpr YGEdge out[] = {YGEdgeBottom, YGEdgeTop, YGEdgeLeft, YGEdgeRight};  // as MapSide
  YGNodeStyleSetMargin(d.map->node(), out[(int)d.side], -cut);
  mapUnder(d);
  d.map->relayout();
}

// what of it is behind its edge, and, beside the tracks, how far its ground goes on under the bars that float over their foot
void ArrangeScreen::mapUnder(MapDock& d) {
  if (!d.map) return;
  const float foot = upright(d.side) && !d.home ? fFootH : 0;
  if (d.side == MapSide::Bottom) d.map->setUnder(-d.cut);
  else if (d.side == MapSide::Top) d.map->setUnder(0, 0, 0, -d.cut);
  else d.map->setUnder(foot, d.side == MapSide::Left ? -d.cut : 0, d.side == MapSide::Right ? -d.cut : 0);
}

// Shown by hand while it was hidden: it slides out of its edge in a sixth of a second (Ilja, 24 Dec 2026).
void ArrangeScreen::slideMap(MapDock& d) {
  if (!d.map || !window() || d.home || !d.map->hidden() || !d.map->parent() || Tween::instant) { showDock(d, true); return; }
  d.wait = false;
  d.slide = true;
  d.slideT0 = -1;
  mapCut(d, d.map->panelSize());
  d.map->setHidden(false);
  d.map->parent()->relayout();
  frameStateChanged();
  animate();
}

void ArrangeScreen::stepMapSlide(MapDock& d, double t) {
  if (!d.slide) return;
  if (d.slideT0 < 0) d.slideT0 = t;
  const double u = std::clamp((t - d.slideT0) / kSlide, 0.0, 1.0);
  if (u >= 1) { dockMap(d, true); frameStateChanged(); return; }
  const double back = 1 - u;
  mapCut(d, (float)std::round(d.map->panelSize() * back * back * back));  // fast out of the edge, soft into its place
}

void ArrangeScreen::stepMapPeek(MapDock& d, double t) {
  if (d.slide) { d.wait = false; return; }
  if (!d.wait) return;
  if (d.since < 0) d.since = t;
  const bool open = d.home != nullptr;
  // a press that started on it, or a menu of it, keeps it
  if (open && (fPressed || (int)window()->layers().size() - window()->tooltipOpen() > d.layers)) d.since = t;
  if (!open && fPressed) { d.wait = false; return; }
  const double due = d.since + (open ? kLeave : kRest);
  if (t < due - 1e-6) { wakeAt(due); return; }
  d.wait = false;
  if (open) dockMap(d, false); else liftMap(d);
}

void ArrangeScreen::liftMap(MapDock& d) {
  View* home = d.map->parent();
  Window* w = window();
  if (!home || !w || !w->root() || d.home || !d.map->hidden()) return;
  const auto& kids = home->children();
  d.at = 0;
  while (d.at < (int)kids.size() && kids[(size_t)d.at].get() != d.map) ++d.at;
  const SkRect root = w->root()->winRect(), room = home->winRect();
  const float s = std::max(0.01f, w->root()->winScale());
  std::unique_ptr<View> own = home->takeChild(d.map);
  if (!own) return;
  d.home = home;
  d.layers = (int)w->layers().size() - w->tooltipOpen();
  YGNodeRef n = d.map->node();
  YGNodeStyleSetPositionType(n, YGPositionTypeAbsolute);
  auto from = [&](YGEdge e, float v) { YGNodeStyleSetPosition(n, e, std::max(0.f, v / s)); };
  if (upright(d.side)) {
    from(YGEdgeTop, room.top() - root.top());
    from(YGEdgeBottom, root.bottom() - room.bottom());
    if (d.side == MapSide::Left) from(YGEdgeLeft, d.edge - root.left()); else from(YGEdgeRight, root.right() - d.edge);
  } else {
    from(YGEdgeLeft, 0);
    from(YGEdgeRight, 0);
    if (d.side == MapSide::Top) from(YGEdgeTop, d.edge - root.top()); else from(YGEdgeBottom, root.bottom() - d.edge);
  }
  d.map->coversMeters = true;
  mapUnder(d);
  w->root()->addChild(std::move(own));
  // its tab stands on its far edge while it is up: over it
  if (d.tab && d.tab->parent() == w->root())
    if (std::unique_ptr<View> tab = w->root()->takeChild(d.tab)) w->root()->addChild(std::move(tab));
  d.map->setHidden(false);
  d.map->song()->invalidate();
  placeBarParts();
}

void ArrangeScreen::dockMap(MapDock& d, bool show) {
  d.slide = false;
  if (d.cut != 0) mapCut(d, 0);  // it was sliding in: it is all there, or goes
  if (View* home = d.home) {
    d.map->invalidate();
    d.map->setHidden(true);
    std::unique_ptr<View> own = d.map->parent()->takeChild(d.map);
    YGNodeRef n = d.map->node();
    YGNodeStyleSetPositionType(n, YGPositionTypeRelative);
    for (YGEdge e : {YGEdgeLeft, YGEdgeRight, YGEdgeTop, YGEdgeBottom}) YGNodeStyleSetPosition(n, e, YGUndefined);
    d.map->coversMeters = false;
    std::vector<View*> order;
    for (auto& k : home->children()) order.push_back(k.get());
    order.insert(order.begin() + std::min((size_t)d.at, order.size()), d.map);
    home->addChild(std::move(own));
    home->orderChildren(order);
    d.home = nullptr;
    mapUnder(d);
  }
  d.wait = false;
  if (show != !d.map->hidden()) {
    d.map->setHidden(!show);
    if (View* p = d.map->parent()) p->relayout();
  }
  placeBarParts();
}

}  // namespace fn::ui
