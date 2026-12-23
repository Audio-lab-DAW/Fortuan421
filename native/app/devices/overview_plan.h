// The Browser's overview: groups of devices in columns, everything in view. Which column each group goes to, how high a row
// is, and whether the Map has to step aside for it. Numbers only, so a longer list than today's can be checked too.
#pragma once
#include <utility>
#include <vector>

namespace fn::dev {

struct OverviewPlan {
  static constexpr float kColWide = 178, kColSlim = 166;  // a column is at least this wide; the slim one only when the list needs it
  static constexpr float kRowMin = 26, kRowMax = 36, kHeadH = 22, kGap = 10;
  static constexpr float kChrome = 104;                   // tabs + search + info line
  int cols = 1;
  float row = kRowMax;    // a row's height
  float height = 0;       // of the drawer
  bool more = false;      // it needs `extra`
  std::vector<std::vector<std::pair<int, int>>> parts;  // per group: column, how many
};

// sizes: devices per group. width: the window's. room: the most the drawer can get; extra: what it can get on top when the
// Map steps aside. cols > 0 keeps that many columns (a search narrows the list: nothing jumps).
// scrolls = a list under the first one: as short as it can be, its height does not count.
OverviewPlan planOverview(const std::vector<int>& sizes, float width, float room, float extra, int cols = 0, bool scrolls = false);

}  // namespace fn::dev
