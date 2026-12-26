// Fortuan Native: where a Map sits (Ilja, 26 Dec 2026: "dock it anywhere you want"). One Map shows at a time, at the foot of
// the window, over the tracks, or as a column left or right of them; more than one only where the user asked for it.
#pragma once
#include <memory>
#include <string>

#include "core/ui/view.h"

namespace fn::ui {

enum class MapSide { Bottom, Top, Left, Right };
constexpr MapSide kMapSides[] = {MapSide::Bottom, MapSide::Top, MapSide::Left, MapSide::Right};
constexpr bool upright(MapSide s) { return s == MapSide::Left || s == MapSide::Right; }  // a column beside the tracks
constexpr bool leading(MapSide s) { return s == MapSide::Left || s == MapSide::Top; }    // before the tracks: what goes, goes left or up
constexpr MapSide acrossFrom(MapSide s) { return s == MapSide::Bottom ? MapSide::Top : s == MapSide::Top ? MapSide::Bottom : s == MapSide::Left ? MapSide::Right : MapSide::Left; }
inline const char* mapSideId(MapSide s) { return s == MapSide::Bottom ? "bottom" : s == MapSide::Top ? "top" : s == MapSide::Left ? "left" : "right"; }
inline const char* mapSideName(MapSide s) { return s == MapSide::Bottom ? "Bottom" : s == MapSide::Top ? "Top" : s == MapSide::Left ? "Left" : "Right"; }
inline MapSide mapSideOf(const std::string& id) {
  for (MapSide s : kMapSides) if (id == mapSideId(s)) return s;
  return MapSide::Bottom;
}

class ArrMapPanel;
class MapHandle;

// A Map in its place: its tab, and how it comes and goes (map_peek.cpp).
struct MapDock {
  ArrMapPanel* map = nullptr;
  MapHandle* tab = nullptr;
  std::unique_ptr<View> tabOwn;           // until the window has a root to put it in
  MapSide side = MapSide::Bottom;
  bool used = true;                       // one of several that was taken away waits here for the next one
  bool on = true;                         // of the added ones: shown, or hidden behind its tab
  SkRect tabAt = SkRect::MakeEmpty();     // the place last asked for
  // hidden, it comes up while the pointer rests at its edge
  View* home = nullptr;                   // the holder it was lifted out of while it is up
  int at = 0, layers = 0;
  bool armed = true, wait = false;
  double since = -1;
  float edge = 0;                         // where the edge it comes out of lies, window points along its axis
  bool slide = false;                     // in its place and sliding in (a click on its tab while it was hidden)
  double slideT0 = -1;
  float cut = 0;                          // how much of it is still behind that edge, points
};

}  // namespace fn::ui
