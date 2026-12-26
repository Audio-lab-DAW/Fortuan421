// Fortuan Native: where the Maps stand (Ilja, 26 Dec 2026). The Map sits at the foot, over the tracks, or left or right of
// them, with the same pictures, switches and menus everywhere, and there is one of it: moved, it leaves its old side. Several
// at once, each with its own pictures and settings, is a switch at the end of "Move the Map" and in Settings > Layout.
// How a Map hides and comes back is map_peek.cpp, the same for each side.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/bar_parts.h"
#include "arrange/draw_util.h"
#include "arrange/float_glass.h"
#include "arrange/map_panel.h"
#include "frame/json.h"
#include "yoga/Yoga.h"

namespace fn::ui {

namespace {
// a small window with the Map's side filled
void sidePic(SkCanvas* c, SkPoint at, SkColor col, MapSide s) {
  const SkRect r = SkRect::MakeXYWH(std::round(at.x() - 7), std::round(at.y() - 5.5f), 14, 11);
  c->drawRect(r.makeInset(0.5f, 0.5f), lineP(withAlpha(col, 0.75f)));
  const SkRect in = r.makeInset(2, 2);
  c->drawRect(s == MapSide::Bottom ? SkRect::MakeLTRB(in.left(), in.bottom() - 3, in.right(), in.bottom())
              : s == MapSide::Top  ? SkRect::MakeLTRB(in.left(), in.top(), in.right(), in.top() + 3)
              : s == MapSide::Left ? SkRect::MakeLTRB(in.left(), in.top(), in.left() + 4, in.bottom())
                                   : SkRect::MakeLTRB(in.right() - 4, in.top(), in.right(), in.bottom()),
              fillP(col));
}
MenuItem sideItem(MapSide s, std::function<void()> run) {
  MenuItem m;
  m.label = mapSideName(s);
  m.icon = [s](SkCanvas* c, SkPoint p, SkColor col) { sidePic(c, p, col, s); };
  m.run = std::move(run);
  return m;
}
}  // namespace

MapDock& ArrangeScreen::newDock(ArrMapPanel* m) {
  fDocks.push_back(std::make_unique<MapDock>());
  MapDock& d = *fDocks.back();
  d.map = m;
  auto tab = std::make_unique<MapHandle>();
  d.tab = tab.get();
  d.tabOwn = std::move(tab);
  d.tab->onClick = [this, &d] { toggleMap(d.map, true); };
  d.tab->onMenu = [this, &d](SkPoint at) { mapMenu(at, d.map); };
  d.tab->tip = "Show or hide the Map: the song, its wave, the spectrum, the stereo picture and the levels. While the Map is only up under the pointer, a click keeps it. Its size: drag the Map's edge. Right-click: move it to another side of the window";
  return d;
}

MapDock* ArrangeScreen::dockOf(const ArrMapPanel* m) const {
  for (auto& d : fDocks) if (m && d->map == m) return d.get();
  return nullptr;
}

std::vector<View*> ArrangeScreen::mapTabs() const {
  std::vector<View*> v;
  for (auto& d : fDocks) v.push_back(d->tab);
  return v;
}

ArrMapPanel* ArrangeScreen::mapAt(MapSide s) const {
  for (auto& d : fDocks) if (d->map && inUse(*d) && d->side == s) return d->map;
  return nullptr;
}

bool ArrangeScreen::mapShown(const ArrMapPanel* m) const { const MapDock* d = dockOf(m); return d && dockShown(*d); }

void ArrangeScreen::listMaps() {
  fMaps.clear();
  fOverviews.clear();
  for (auto& d : fDocks) if (d->map && inUse(*d)) { fMaps.push_back(d->map); fOverviews.push_back(d->map->song()); }
}

void ArrangeScreen::redrawOverviews() { for (ArrOverview* o : fOverviews) { o->drop(); o->invalidate(); } }
void ArrangeScreen::overviewsTo(double beat) { for (ArrOverview* o : fOverviews) o->playheadTo(beat); }

View* ArrangeScreen::holderOf(MapSide s) const {
  return s == MapSide::Bottom ? (View*)fFoot : s == MapSide::Top ? fTopSlot : fMapSlot[s == MapSide::Left ? 0 : 1];
}

// into another holder, last in it: AppCore puts mapPanel() among the bars' rows after this (applyLayout)
void ArrangeScreen::putMap(MapDock& d, MapSide s) {
  if (d.home || d.slide) dockMap(d, d.slide);
  View* to = holderOf(s);
  if (!to || !d.map) return;
  if (d.map->parent() != to)
    if (std::unique_ptr<View> own = d.map->parent()->takeChild(d.map)) to->addChild(std::move(own));
  d.side = s;
  d.map->setSide(s);
  mapUnder(d);
  relayout();
}

void ArrangeScreen::placeMap(MapSide s) {
  MapDock& d = *fDocks[0];
  const MapSide was = d.side;
  if (ArrMapPanel* o = mapAt(s); o && o != fMap) {  // an added one stands there: they change places
    putMap(*dockOf(o), was);
    if (onOtherMaps) onOtherMaps();
  }
  putMap(d, s);
}

void ArrangeScreen::placeOthers() {
  for (auto& d : fDocks) {
    if (d->map == fMap || !d->map || !inUse(*d)) continue;
    const bool hid = d->map->hidden();
    if (d->home || d->slide) dockMap(*d, !hid && d->slide);
    View* to = d->map->parent();
    if (std::unique_ptr<View> own = to->takeChild(d->map)) to->addChild(std::move(own));
    showDock(*d, d->on && !(fOthersAside && d->side == MapSide::Bottom));
  }
}

void ArrangeScreen::otherAside(bool on) {
  if (on == fOthersAside) return;
  fOthersAside = on;
  placeOthers();
}

void ArrangeScreen::moveMap(ArrMapPanel* m, MapSide s) {
  MapDock* d = dockOf(m);
  if (!d) return;
  if (d->side != s) {
    const MapSide was = d->side, first = fDocks[0]->side;
    MapDock* o = dockOf(mapAt(s));
    putMap(*d, s);
    if (o) putMap(*o, was);
    if (fDocks[0]->side != first && onMapSide) onMapSide(fDocks[0]->side);
  }
  if (!dockShown(*d)) toggleMap(m, false);  // moved = wanted
  if (onOtherMaps && fSeveral) onOtherMaps();
  frameStateChanged();
}

// ---- several at once

bool ArrangeScreen::addMap(MapSide s) {
  if (!fSeveral || mapAt(s)) return false;
  MapDock* d = nullptr;
  for (auto& k : fDocks) if (!k->used) d = k.get();
  if (!d) {
    d = &newDock(holderOf(s)->add<ArrMapPanel>(this));
    ArrMapPanel* m = d->map;
    m->setHidden(true);
    m->applyState(fMap->state());  // it begins as the first one is
    m->setPanelHeight(fMap->panelHeight);
    m->setPanelWidth(fMap->panelWidth);
    m->onHideDrag = [this, m] { if (mapShown(m)) toggleMap(m, false); };
    m->onState = [this](const std::string&) { if (onOtherMaps) onOtherMaps(); };
    m->onSize = [this] { if (onOtherMaps) onOtherMaps(); };
    m->refAsk = [this](MapSpectrum::Ref& r) { return fMap->refAsk && fMap->refAsk(r); };
  }
  d->used = d->on = true;
  putMap(*d, s);
  listMaps();
  d->map->songChanged();
  d->map->refChanged();
  showDock(*d, !(fOthersAside && s == MapSide::Bottom));
  if (onOtherMaps) onOtherMaps();
  return true;
}

void ArrangeScreen::removeMap(ArrMapPanel* m) {
  MapDock* d = dockOf(m);
  if (!d || m == fMap) return;
  dockMap(*d, false);
  d->used = false;
  listMaps();
  placeBarParts();
  if (onOtherMaps) onOtherMaps();
}

void ArrangeScreen::setSeveralMaps(bool on) {
  if (on == fSeveral) return;
  if (!on) for (auto& d : fDocks) if (d->map != fMap && d->used) dockMap(*d, false);
  fSeveral = on;
  if (on) {
    bool any = false;
    for (auto& d : fDocks) {
      if (d->map == fMap || !d->used) continue;
      any = true;
      if (d->side == fDocks[0]->side)  // the first one took this side meanwhile
        for (MapSide s : kMapSides) if (!mapAt(s)) { putMap(*d, s); break; }
      d->map->songChanged();
    }
    if (!any) addMap(acrossFrom(fDocks[0]->side));  // so that the switch shows what it does
  }
  listMaps();
  placeOthers();
  placeBarParts();
  frameStateChanged();
}

std::string ArrangeScreen::otherMaps() const {
  using frame::Json;
  Json a = Json::array();
  for (auto& d : fDocks) {
    if (d->map == fMap || !d->used) continue;
    Json o = Json::object();
    o.set("side", Json(std::string(mapSideId(d->side)))).set("on", Json(d->on)).set("h", Json((double)d->map->panelHeight)).set("w", Json((double)d->map->panelWidth)).set("state", Json(d->map->state()));
    a.push(std::move(o));
  }
  return a.dump();
}

void ArrangeScreen::setOtherMaps(const std::string& text) {
  using frame::Json;
  bool ok = false;
  const Json a = Json::parse(text, &ok);
  if (!ok || a.type != Json::Arr) return;
  const auto told = std::exchange(onOtherMaps, nullptr);
  const bool was = std::exchange(fSeveral, true);
  for (const Json& o : a.a) {
    MapSide s = mapSideOf(o.get("side"));
    if (mapAt(s)) for (MapSide q : kMapSides) if (!mapAt(q)) { s = q; break; }
    if (o.type != Json::Obj || !addMap(s)) continue;
    MapDock& d = *dockOf(mapAt(s));
    d.map->applyState(o.get("state"));
    d.map->setPanelHeight((float)o.getNum("h", ArrMapPanel::kNormalH));
    d.map->setPanelWidth((float)o.getNum("w", ArrMapPanel::kNormalW));
    if (auto* on = o.find("on")) d.on = on->boolean(true);
    dockMap(d, was && d.on);
  }
  fSeveral = was;
  listMaps();
  onOtherMaps = told;
}

// ---- its menu

void ArrangeScreen::mapPlaceItems(std::vector<MenuItem>& v, ArrMapPanel* m) {
  const MapDock* d = dockOf(m);
  if (!d) return;
  const bool shown = dockShown(*d);
  MenuItem to;
  to.label = "Move the Map";
  for (MapSide s : kMapSides) {
    MenuItem k = sideItem(s, [this, m, s] { moveMap(m, s); });
    k.check = true;
    k.checked = d->side == s;
    to.kids.push_back(std::move(k));
  }
  to.kids.push_back({"-"});
  MenuItem more;
  more.label = "Several Maps at once";
  more.sub = "each with its own pictures and settings";
  more.check = true;
  more.checked = fSeveral;
  more.run = [this] { const bool on = !fSeveral; setSeveralMaps(on); if (onSeveralMaps) onSeveralMaps(on); };
  to.kids.push_back(std::move(more));
  if (fSeveral) {
    MenuItem add;
    add.label = "Add a Map";
    for (MapSide s : kMapSides) if (!mapAt(s)) add.kids.push_back(sideItem(s, [this, s] { addMap(s); }));
    if (!add.kids.empty()) to.kids.push_back(std::move(add));
    if (m != fMap) to.kids.push_back({"Remove this Map", [this, m] { removeMap(m); }});
  }
  v.push_back(std::move(to));
  MenuItem hide;
  hide.label = shown ? "Hide the Map" : "Show the Map";
  if (m == fMap) hide.shortcut = "=view.map";
  hide.run = [this, m] { toggleMap(m, true); };
  v.push_back(std::move(hide));
}

// ---- shown or hidden

void ArrangeScreen::toggleMap(bool slide) { toggleMap(fMap, slide); }

void ArrangeScreen::toggleMap(ArrMapPanel* m, bool slide) {
  MapDock* d = dockOf(m);
  if (!d) return;
  // up under the pointer already: it only stays, nothing moves. Out of hiding: it slides in
  if (slide && !dockShown(*d) && !d->home) slideMap(*d); else showDock(*d, !dockShown(*d));
  d->on = dockShown(*d);
  if (m == fMap) { if (onMapShown) onMapShown(d->on); }
  else if (onOtherMaps) onOtherMaps();
}

void ArrangeScreen::showMap(bool on) { if (!fDocks.empty()) showDock(*fDocks[0], on); }

void ArrangeScreen::showDock(MapDock& d, bool on) {
  if (!d.map || (on == dockShown(d) && (!d.home || d.slide))) return;  // on its way in already: it goes on
  if (!on) d.armed = false;
  dockMap(d, on);
  frameStateChanged();
}

}  // namespace fn::ui
