// Fortuan Native (Ilja, 23 Dec 2026): the parts of the transport bar that lie over it or beside it, and when they come.
//   - the second row (BarShelf): a child of the window's root, as the Map while it peeks, so it lies over everything and moves
//     nothing. It comes while the pointer rests on its grip and goes when the pointer has left it; a click on the grip keeps it.
//   - a Map's tab (MapHandle): also a child of the root, on the bar's edge that faces the Map, or on the Map's own edge.
// Cost: nothing here runs by itself. Places are worked out after a layout and after a scroll; the waiting for the second row
// is one wakeAt(), as the Map's.
#include <algorithm>
#include <cmath>

#include "core/live_parts.h"
#include "arrange/arrange.h"
#include "arrange/bar_parts.h"
#include "arrange/float_glass.h"
#include "arrange/frame_bars.h"
#include "arrange/map_panel.h"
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
  if (!w || !w->root() || !fTransport || !fShelf || fDocks.empty()) return;
  View* root = w->root();
  if (fShelfOwn) root->addChild(std::move(fShelfOwn));
  for (auto& d : fDocks) {
    if (!d->tabOwn) continue;
    std::vector<View*> order;  // an added Map's tab lies as deep as the first one: under what floats over the bars
    for (auto& k : root->children()) { order.push_back(k.get()); if (k.get() == fMapHandle) order.push_back(d->tab); }
    const bool other = d->tab != fMapHandle;
    root->addChild(std::move(d->tabOwn));
    if (other && std::find(order.begin(), order.end(), (View*)d->tab) != order.end()) root->orderChildren(order);
  }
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

  for (auto& d : fDocks) placeMapTab(*d, seen);
}

// A Map's tab (Ilja's pick MT1, 24 Dec 2026) belongs to the bar: it grows out of the bar's edge that faces the Map and
// stays there in every state, so it is always in the same place to click. Shown, it lies on the Map; hidden with the
// window's edge behind the bar, it stands in the bar's free edge; while the Map is only up under the pointer it does
// not move either, and a click there keeps the Map. With no bar beside the Map it stands on the Map's own edge: so it does
// left and right of the tracks, half way down.
void ArrangeScreen::placeMapTab(MapDock& d, bool seen) {
  if (!d.tab) return;
  View* root = window()->root();
  const SkRect rw = root->winRect();
  const float rs = std::max(0.01f, root->winScale());
  const View* home = d.home ? d.home : d.map ? d.map->parent() : nullptr;
  const bool can = seen && d.map && inUse(d) && home && inTree(home);
  if (d.tab->hidden() == can) d.tab->setHidden(!can);
  if (!can) return;
  const bool up = d.home != nullptr;  // not in its place (yet)
  const bool open = dockShown(d) || up;
  const bool lead = leading(d.side), beside = upright(d.side);
  // the bar's row next to the Map in the same holder: -1 = the bar is above the Map, 1 = below it, 0 = not beside it
  int side = 0;
  if (fTransportRow->parent() == home) {
    const auto& kids = home->children();
    const int n = (int)kids.size();
    int bi = -1, mi = -1;
    for (int i = 0; i < n; ++i) { if (kids[(size_t)i].get() == fTransportRow) bi = i; if (kids[(size_t)i].get() == d.map) mi = i; }
    // lifted out of its holder while it is up: d.at is the place it has there, between kids[at - 1] and kids[at]
    const bool before = up ? bi < d.at : bi < mi;
    if (bi >= 0 && (up || mi >= 0)) {
      side = before ? -1 : 1;
      const int lo = before ? bi + 1 : (up ? d.at : mi + 1), hi = before ? (up ? d.at : mi) : bi;
      for (int i = lo; i < hi; ++i) {
        const View* k = kids[(size_t)i].get();
        if (k != d.map && !k->hidden() && k->frame().height() > 0) side = 0;  // something stands between them
      }
    }
  }
  float at, tall = MapHandle::kTall;  // where it begins along the Map's axis, and how far it stands out
  bool lowRound, inBar = false;
  if (side) {
    const SkRect br = fTransportRow->winRect();
    const float edge = side < 0 ? br.bottom() : br.top();
    // hidden, or only up, with nothing but the window's edge beyond the bar: there is no room to grow into
    const bool noRoom = (!open || up) && (side < 0 ? !lead : lead);
    lowRound = side < 0;
    if (noRoom) { tall = MapHandle::kHid; inBar = true; lowRound = !lowRound; at = side < 0 ? edge - tall : edge; }
    else at = side < 0 ? edge : edge - tall;
  } else {
    float edge;
    const SkRect mr = d.map->winRect();
    if (!open || mr.isEmpty()) { atMapEdge(d, {-1e6f, -1e6f}); edge = d.edge; }  // hidden, or not laid out yet: still behind its edge
    else edge = beside ? (lead ? mr.right() : mr.left()) : lead ? mr.bottom() : mr.top();
    if (!open) tall = MapHandle::kHid;
    at = lead ? (open ? edge - (tall - MapHandle::kOnEdge) : edge) : (open ? edge - MapHandle::kOnEdge : edge - tall);
    lowRound = open != lead;
  }
  const SkRect hw = home->winRect();
  const SkRect hr = beside ? SkRect::MakeXYWH(std::round((at - rw.left()) / rs), std::round((hw.centerY() - MapHandle::kW / 2 - rw.top()) / rs), tall, MapHandle::kW)
                           : SkRect::MakeXYWH(std::round((hw.centerX() - MapHandle::kW / 2 - rw.left()) / rs), std::round((at - rw.top()) / rs), MapHandle::kW, tall);
  const bool keep = up && !d.slide;
  // Shown, it hangs over the Map: the Map's switches stand clear of it (Ilja, 25 Dec 2026: "make sure ... it doesn't
  // overlap"). The same while the Map is hidden or only up, so nothing in it moves when it slides in or is kept.
  d.map->clearOfTab(lead || side > 0 ? 0 : side < 0 ? MapHandle::kTall : MapHandle::kTall - MapHandle::kOnEdge);
  if (d.tab->open != open || d.tab->side != d.side || d.tab->keeps != keep || d.tab->lowRound != lowRound || d.tab->inBar != inBar) {
    d.tab->open = open;
    d.tab->side = d.side;
    d.tab->keeps = keep;
    d.tab->lowRound = lowRound;
    d.tab->inBar = inBar;
    d.tab->invalidate();
  }
  if (hr != d.tabAt) { d.tabAt = hr; d.tab->placeNow(hr); }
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

// The loop button's picture: the pass through the loop, and the arrow's turns, one a bar (a loop shorter than a bar: one)
void ArrangeScreen::loopSignTo(double beat, bool looping) {
  bool on = false;
  double a = 0, b = 0;
  const bool in = looping && loopNow(on, a, b) && on && b > a && beat >= a && beat <= b;
  fLoopSign->passAt(in ? (beat - a) / (b - a) : -1, in ? (int)std::lround((b - a) / fSong->barBeats(a)) : 1);
}

// one block for each beat of the bar; in a long bar (9/8, 12/8) one for each quarter, so that they can still be counted
void ArrangeScreen::playBeatTo(double beat, bool playing) {
  if (!playing) return fPlayStop->beatAt(0, 0);
  const song::SigMap::Pos p = fSong->sigs.pos(std::max(0.0, beat));
  const int n = p.sig ? p.sig->n : 4, of = n <= 8 ? n : std::max(1, (int)std::lround(p.len));
  fPlayStop->beatAt(std::clamp((int)std::floor(p.in / p.len * of + 1e-6) + 1, 1, of), of);
}

// every move of the pointer, in window points
void ArrangeScreen::partsPointer(SkPoint p, bool inside, bool down) {
  Window* w = window();
  if (!w || !fShelf || !fShelfGrip) return;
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
  if (open && (fPressed || (int)window()->layers().size() - window()->tooltipOpen() > fShelfAt.layers)) fShelfAt.since = t;
  const double due = fShelfAt.since + (open ? kGo : kCome);
  if (t < due - 1e-6) { wakeAt(due); return; }
  fShelfAt.wait = false;
  if (fShelfAt.want != open) openShelf(fShelfAt.want);
}

void ArrangeScreen::mapMenu(SkPoint at, ArrMapPanel* m) {
  if (!window()) return;
  std::vector<MenuItem> v;
  mapPlaceItems(v, m);
  v.push_back({"-"});
  for (MenuItem& k : viz.menu()) v.push_back(std::move(k));  // the Visualizer, Spectrum over everything
  if (m == fMap) addControlItems(v, "transport.map");
  openMenu(*window(), std::move(v), at);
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
