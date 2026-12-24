// Fortuan Native: the hidden Map comes up when the pointer rests at the edge where it was, as in the web app. It lies over
// everything there, moves nothing, and goes away when the pointer leaves it. Its Keep button puts it back in its place.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/frame_bars.h"
#include "yoga/Yoga.h"

namespace fn::ui {

namespace {
constexpr float kZone = 6;                        // points from the edge
constexpr double kRest = 0.28, kLeave = 0.12;     // seconds: resting there brings it up, outside it goes
}

bool ArrangeScreen::mapShown() const { return fMap && !fMap->hidden() && !fPeek.home; }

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
  if (e.kind != PointerEvent::Move || !fPeek.down)  // while something is dragged the Map's switches stay as they are
    fMap->pointerAt(p, e.kind != PointerEvent::Leave && !hidden() && !fMap->hidden());
  if (hidden() || (!fMap->hidden() && !fPeek.home)) return;
  const bool edge = e.kind != PointerEvent::Leave && atMapEdge(p);
  bool want;
  if (fPeek.home) {
    want = edge || (e.kind != PointerEvent::Leave && fMap->winRect().makeOutset(4, 4).contains(p.x(), p.y()));
  } else {
    if (!edge) fPeek.armed = true;  // after Hide the pointer is still there: it has to leave the edge once
    want = edge && fPeek.armed && !fPeek.down && mapPeeks;
    for (const View* l : window()->layers()) if (l->winRect().contains(p.x(), p.y())) want = false;  // a window or a menu lies there
  }
  const bool now = fPeek.home != nullptr;
  if (want == now) { fPeek.wait = false; return; }
  if (!fPeek.wait) { fPeek.wait = true; fPeek.since = -1; wake(); }
}

void ArrangeScreen::wake(double) {
  if (fPeek.wait || fShelfAt.wait) animate();
}

void ArrangeScreen::stepMapPeek(double t) {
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
  fMap->setHidden(false);
  if (fOverview) fOverview->invalidate();
}

void ArrangeScreen::dockMap(bool show) {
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
}

}  // namespace fn::ui
