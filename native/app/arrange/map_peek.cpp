// Fortuan Native: the hidden Map comes up when the pointer rests at the edge where it was, as in the web app. It lies over
// everything there, moves nothing, and goes away when the pointer leaves it. A click on its tab puts it back in its place.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/bar_parts.h"
#include "arrange/frame_bars.h"
#include "yoga/Yoga.h"

namespace fn::ui {

namespace {
constexpr float kZone = 6;                        // points from the edge
constexpr double kRest = 0.28, kLeave = 0.12;     // seconds: resting there brings it up, outside it goes
constexpr float kTabClear = 30;                   // points beside the Map's tab where resting brings nothing up
constexpr double kSlide = 0.16;                   // seconds: the Map slides in after a click on its tab
}

// in its place, or on its way there
bool ArrangeScreen::mapShown() const { return fMap && !fMap->hidden() && (!fPeek.home || fPeek.slide); }

// On the tab and beside it the edge brings nothing up: a click there is a click on the tab, and nothing moves under it
// (Ilja, 24 Dec 2026).
bool ArrangeScreen::nearMapTab(SkPoint p) const {
  if (!fMapHandle || fMapHandle->hidden()) return false;
  const SkRect r = fMapHandle->winRect();
  return std::fabs(p.x() - r.centerX()) <= r.width() / 2 + kTabClear;
}

// the edge the Map comes out of: its place between the rows, which has no height while it is hidden
bool ArrangeScreen::atMapEdge(SkPoint p) const {
  const View* home = fPeek.home ? fPeek.home : fMap->parent();
  if (!home) return false;
  const bool top = home == fTopSlot;
  const auto& kids = home->children();
  const int n = (int)kids.size();
  int at = fPeek.home ? fPeek.at : n;
  if (!fPeek.home) for (int i = 0; i < n; ++i) if (kids[(size_t)i].get() == fMap) at = i;
  auto seen = [&](int i) { const View* k = kids[(size_t)i].get(); return k != fMap && !k->hidden() && k->frame().height() > 0; };
  const SkRect h = home->winRect();
  float y = top ? h.top() : h.bottom();
  if (top) { for (int i = at - 1; i >= 0; --i) if (seen(i)) { y = kids[(size_t)i]->winRect().bottom(); break; } }
  else for (int i = at; i < n; ++i) if (seen(i)) { y = kids[(size_t)i]->winRect().top(); break; }
  fPeek.top = top;
  fPeek.y = y;
  return p.y() >= y - kZone && p.y() <= y + kZone && p.x() >= h.left() && p.x() <= h.right();
}

void ArrangeScreen::mapPointer(const PointerEvent& e) {
  if (e.kind == PointerEvent::Down) fPeek.down = true;
  if (e.kind == PointerEvent::Up) fPeek.down = false;
  if (!fMap || !window()) return;
  const float z = window()->zoom();
  const SkPoint p{e.x / z, e.y / z};  // window points, as winRect()
  partsPointer(p, e.kind != PointerEvent::Leave && !hidden(), fPeek.down);
  if (fMapHandle && (e.kind != PointerEvent::Move || !fPeek.down)) {
    bool by = e.kind != PointerEvent::Leave && !fMapHandle->hidden() && fMapHandle->winRect().makeOutset(MapHandle::kNear, MapHandle::kNear).contains(p.x(), p.y());
    for (const View* l : window()->layers()) if (by && l->winRect().contains(p.x(), p.y())) by = false;  // a window or a menu lies there
    fMapHandle->setNear(by);
  }
  if (e.kind != PointerEvent::Move || !fPeek.down)  // while something is dragged the Map's switches stay as they are
    fMap->pointerAt(p, e.kind != PointerEvent::Leave && !hidden() && !fMap->hidden());
  if (hidden() || (!fMap->hidden() && !fPeek.home) || fPeek.slide) return;
  const bool edge = e.kind != PointerEvent::Leave && atMapEdge(p);
  bool want;
  if (fPeek.home) {
    // on its tab too, which stands at its far edge: a click there keeps it
    const bool onTab = fMapHandle && !fMapHandle->hidden() && fMapHandle->winRect().makeOutset(fMapHandle->hitPad, fMapHandle->hitPad).contains(p.x(), p.y());
    want = edge || (e.kind != PointerEvent::Leave && (onTab || fMap->winRect().makeOutset(4, 4).contains(p.x(), p.y())));
  } else {
    if (!edge) fPeek.armed = true;  // after Hide the pointer is still there: it has to leave the edge once
    want = edge && fPeek.armed && !fPeek.down && mapPeeks && !nearMapTab(p);
    for (const View* l : window()->layers()) if (l->winRect().contains(p.x(), p.y())) want = false;  // a window or a menu lies there
  }
  const bool now = fPeek.home != nullptr;
  if (want == now) { fPeek.wait = false; return; }
  if (!fPeek.wait) { fPeek.wait = true; fPeek.since = -1; wake(); }
}

void ArrangeScreen::wake(double) {
  if (fPeek.wait || fShelfAt.wait || fPeek.slide) animate();
}

// How much of the Map is still behind the edge it comes out of. It stands in its row at its full height and is laid out
// as it will be: a margin of less than nothing lets it reach back over that edge, where it is cut off (not drawn, no
// pointer). So what comes into view is the Map itself, not a squeezed one, and the rows before it give way as it comes.
void ArrangeScreen::mapCut(float cut) {
  if (!fMap || cut == fPeek.cut) return;
  fPeek.cut = cut;
  YGNodeStyleSetMargin(fMap->node(), fPeek.top ? YGEdgeTop : YGEdgeBottom, -cut);
  if (fPeek.top) fMap->setUnder(0, 0, 0, -cut); else fMap->setUnder(-cut);
  fMap->relayout();
}

// Shown by hand while it was hidden: it slides out of its edge in a sixth of a second (Ilja, 24 Dec 2026).
void ArrangeScreen::slideMap() {
  if (!fMap || !window() || fPeek.home || !fMap->hidden() || !fMap->parent() || Tween::instant) { showMap(true); return; }
  fPeek.top = fMap->parent() == fTopSlot;
  fPeek.wait = false;
  fPeek.slide = true;
  fPeek.slideT0 = -1;
  mapCut(fMap->panelHeight);
  fMap->setHidden(false);
  fMap->parent()->relayout();
  frameStateChanged();
  animate();
}

void ArrangeScreen::stepMapSlide(double t) {
  if (!fPeek.slide) return;
  if (fPeek.slideT0 < 0) fPeek.slideT0 = t;
  const double u = std::clamp((t - fPeek.slideT0) / kSlide, 0.0, 1.0);
  if (u >= 1) { dockMap(true); frameStateChanged(); return; }
  const double back = 1 - u;
  mapCut((float)std::round(fMap->panelHeight * back * back * back));  // fast out of the edge, soft into its place
}

void ArrangeScreen::stepMapPeek(double t) {
  if (fPeek.slide) { fPeek.wait = false; return; }
  if (!fPeek.wait) return;
  if (fPeek.since < 0) fPeek.since = t;
  const bool open = fPeek.home != nullptr;
  // a press that started on it, or a menu of it, keeps it
  if (open && (fPeek.down || (int)window()->layers().size() - window()->tooltipOpen() > fPeek.layers)) fPeek.since = t;
  if (!open && fPeek.down) { fPeek.wait = false; return; }
  const double due = fPeek.since + (open ? kLeave : kRest);
  if (t < due - 1e-6) { wakeAt(due); return; }
  fPeek.wait = false;
  if (open) dockMap(false); else liftMap();
}

void ArrangeScreen::liftMap() {
  View* home = fMap->parent();
  Window* w = window();
  if (!home || !w || !w->root() || fPeek.home || !fMap->hidden()) return;
  const auto& kids = home->children();
  fPeek.at = 0;
  while (fPeek.at < (int)kids.size() && kids[(size_t)fPeek.at].get() != fMap) ++fPeek.at;
  const SkRect root = w->root()->winRect();
  const float s = std::max(0.01f, w->root()->winScale());
  std::unique_ptr<View> own = home->takeChild(fMap);
  if (!own) return;
  fPeek.home = home;
  fPeek.layers = (int)w->layers().size() - w->tooltipOpen();
  YGNodeRef n = fMap->node();
  YGNodeStyleSetPositionType(n, YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(n, YGEdgeLeft, 0);
  YGNodeStyleSetPosition(n, YGEdgeRight, 0);
  YGNodeStyleSetPosition(n, fPeek.top ? YGEdgeTop : YGEdgeBottom, std::max(0.f, (fPeek.top ? fPeek.y - root.top() : root.bottom() - fPeek.y) / s));
  fMap->coversMeters = true;
  w->root()->addChild(std::move(own));
  // its tab stands on its far edge while it is up: over it
  if (fMapHandle && fMapHandle->parent() == w->root())
    if (std::unique_ptr<View> tab = w->root()->takeChild(fMapHandle)) w->root()->addChild(std::move(tab));
  fMap->setHidden(false);
  if (fOverview) fOverview->invalidate();
  placeBarParts();
}

void ArrangeScreen::dockMap(bool show) {
  fPeek.slide = false;
  if (fPeek.cut != 0) {  // it was sliding in: it is all there, or goes
    fPeek.cut = 0;
    YGNodeStyleSetMargin(fMap->node(), YGEdgeTop, 0);
    YGNodeStyleSetMargin(fMap->node(), YGEdgeBottom, 0);
    fMap->setUnder(0);
    fMap->relayout();
  }
  if (View* home = fPeek.home) {
    fMap->invalidate();
    fMap->setHidden(true);
    std::unique_ptr<View> own = fMap->parent()->takeChild(fMap);
    YGNodeRef n = fMap->node();
    YGNodeStyleSetPositionType(n, YGPositionTypeRelative);
    for (YGEdge e : {YGEdgeLeft, YGEdgeRight, YGEdgeTop, YGEdgeBottom}) YGNodeStyleSetPosition(n, e, YGUndefined);
    fMap->coversMeters = false;
    std::vector<View*> order;
    for (auto& k : home->children()) order.push_back(k.get());
    order.insert(order.begin() + std::min((size_t)fPeek.at, order.size()), fMap);
    home->addChild(std::move(own));
    home->orderChildren(order);
    fPeek.home = nullptr;
  }
  fPeek.wait = false;
  if (show != !fMap->hidden()) {
    fMap->setHidden(!show);
    if (View* p = fMap->parent()) p->relayout();
  }
  placeBarParts();
}

}  // namespace fn::ui
