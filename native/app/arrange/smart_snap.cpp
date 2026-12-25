// Fortuan Native: Smart snap, the sums (see smart_snap.h).
#include "arrange/smart_snap.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace fn::ui::smart {

double step(double ppb, bool thin, double fine, bool triplet, double most, double line) {
  const double k = triplet ? 2 / 3.0 : 1;
  if (thin) for (double q : {1 / 16.0, 1 / 8.0}) if (q * k * ppb >= fine) return q * k;
  for (double q : {0.25, 0.5, 1.0}) if ((thin || q > 0.25) && q * k * ppb >= line) return q * k;
  return most;
}

double reach(double stepPx) { return std::clamp(stepPx * 0.35, 5.0, 8.0); }
bool same(double px, double stepPx) { return std::fabs(px) < std::min(3.0, stepPx * 0.2); }

Pick pick(double raw, double base, const std::vector<double>& pulls, double ppb, double stepPx) {
  const double most = reach(stepPx), grid = std::fabs(base - raw) * ppb;
  Pick p{base, -1};
  double best = 1e300;
  for (size_t i = 0; i < pulls.size(); ++i) {
    const double d = std::fabs(pulls[i] - raw) * ppb;
    if (d > most || d >= best || same((pulls[i] - base) * ppb, stepPx)) continue;
    if (stepPx >= kLine - 1e-6 && d >= grid) continue;
    best = d;
    p = {pulls[i], (int)i};
  }
  return p;
}

double keepOrLine(double raw, double line, double kept, double off, double ppb, double msPerBeat) {
  if (std::fabs(off) < 1e-6) return line;
  if (std::fabs(off) * ppb >= 6) return std::fabs(kept - raw) <= std::fabs(line - raw) ? kept : line;
  return std::fabs(off) * msPerBeat <= 40 ? kept : line;
}

int firstHit(const std::vector<short>& mm, int a, int b, double secs) {
  a = std::max(0, a);
  b = std::min(b, (int)mm.size() / 2);
  auto at = [&](int i) { return std::max(std::abs((int)mm[(size_t)i * 2]), std::abs((int)mm[(size_t)i * 2 + 1])); };
  int top = 0;
  for (int i = a; i < b; ++i) top = std::max(top, at(i));
  if (top < 330 || secs <= 0) return -1;  // under -40 dB: silence
  int i = a;
  while (i < b && at(i) < top * 0.25) ++i;
  int j = i;
  while (j > a && at(j - 1) > top * 0.05) --j;
  return j > a && (i - j) * secs <= 0.04 ? j : -1;
}

}  // namespace fn::ui::smart
