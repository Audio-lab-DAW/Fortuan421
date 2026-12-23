#include "devices/overview_plan.h"

#include <algorithm>
#include <cmath>

namespace fn::dev {

namespace {
using P = OverviewPlan;

struct Pack {
  std::vector<int> rows, heads;
  std::vector<std::vector<std::pair<int, int>>> parts;
  float tall(float row) const {
    float t = 0;
    for (size_t k = 0; k < rows.size(); ++k) t = std::max(t, rows[k] * row + heads[k] * (P::kHeadH + P::kGap));
    return t + P::kChrome;
  }
};

// a group longer than `most` rows goes side by side over the next columns, the others (longest first) fill the shortest
Pack pack(const std::vector<int>& sizes, int n, int most) {
  Pack p;
  p.rows.assign((size_t)n, 0);
  p.heads.assign((size_t)n, 0);
  p.parts.resize(sizes.size());
  auto put = [&](size_t g, int k, int cnt) { p.parts[g].push_back({k, cnt}); p.rows[(size_t)k] += cnt; ++p.heads[(size_t)k]; };
  std::vector<size_t> one;
  int next = 0;
  for (size_t g = 0; g < sizes.size(); ++g) {
    const int len = sizes[g], split = (len + most - 1) / most;
    if (split < 2 || next + split > n) { one.push_back(g); continue; }
    for (int i = 0, left = len; i < split; ++i) {
      const int cnt = (left + split - i - 1) / (split - i);
      put(g, next++, cnt);
      left -= cnt;
    }
  }
  std::stable_sort(one.begin(), one.end(), [&](size_t a, size_t b) { return sizes[a] > sizes[b]; });
  auto high = [&](int k) { return p.rows[(size_t)k] * P::kRowMin + p.heads[(size_t)k] * (P::kHeadH + P::kGap); };
  for (size_t g : one) {
    int at = 0;
    for (int k = 1; k < n; ++k) if (high(k) < high(at)) at = k;
    put(g, at, sizes[g]);
  }
  return p;
}

// the longest group length that gives the shortest list at that row height; the first one that is short enough will do
Pack best(const std::vector<int>& sizes, int n, float row, float enough) {
  int longest = 1;
  for (int s : sizes) longest = std::max(longest, s);
  Pack b = pack(sizes, n, longest);
  for (int m = longest - 1; m >= 4 && b.tall(row) > enough; --m) {
    Pack p = pack(sizes, n, m);
    if (p.tall(row) < b.tall(row) - 0.5f) b = std::move(p);
  }
  return b;
}

int columns(float width, float col) { return std::max(1, (int)((width - 24 + P::kGap) / (col + P::kGap))); }
}  // namespace

OverviewPlan planOverview(const std::vector<int>& sizes, float width, float room, float extra, int cols, bool scrolls) {
  P o;
  o.cols = cols > 0 ? cols : columns(width, P::kColWide);
  float want = room - 74;  // with a track of the arrangement still in view, when that is possible
  Pack p = best(sizes, o.cols, P::kRowMax, scrolls ? 0 : want);
  if (!scrolls && p.tall(P::kRowMin) > room) {  // a long list: packed for its small rows, then one column more, then the Map's place
    p = best(sizes, o.cols, P::kRowMin, room);
    if (cols <= 0 && p.tall(P::kRowMin) > room)
      if (const int n = columns(width, P::kColSlim); n > o.cols) { o.cols = n; p = best(sizes, n, P::kRowMin, room); }
    if (extra > 0 && p.tall(P::kRowMin) > room) { o.more = true; room += extra; }
    want = room - 74;  // (rows no larger than leaves the devices at their full size)
  }
  while (o.row > P::kRowMin && p.tall(o.row) > want) --o.row;
  o.height = std::min(room, p.tall(o.row));
  o.parts = std::move(p.parts);
  return o;
}

}  // namespace fn::dev
