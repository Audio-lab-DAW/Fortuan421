// Fortuan Native: see lineup.h.
#include "timing/lineup.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace fn::timing {
namespace {

constexpr float kFloor = 45;     // dB under the loudest: quieter is silence
constexpr double kPart = 0.45;   // a sound without gaps gets a point on a clear rise at most this often (seconds)

float loudest(const Frames& f) {
  std::vector<float> l = f.level;
  if (l.empty()) return -100;
  const size_t k = l.size() * 98 / 100;
  std::nth_element(l.begin(), l.begin() + (long)k, l.end());
  return l[k];
}

// what is compared: the level, how it rises, and the tone (each band against the frame and against its own usual share)
struct Look {
  static constexpr int kDims = Frames::kBands + 2;
  int n = 0;
  std::vector<float> v;
  const float* at(int i) const { return v.data() + (size_t)i * kDims; }
};
Look lookOf(const Frames& f) {
  Look o;
  o.n = f.n();
  o.v.assign((size_t)o.n * Look::kDims, 0.f);
  const float top = loudest(f), bottom = top - kFloor;
  std::vector<float> lev((size_t)o.n);
  for (int i = 0; i < o.n; ++i) lev[(size_t)i] = std::clamp((f.level[(size_t)i] - bottom) / kFloor, 0.f, 1.2f);
  std::vector<double> mean(Frames::kBands, 0), dev(Frames::kBands, 0);
  double w = 1e-9;
  auto share = [&](int i, int b) { return std::max(f.at(i)[b], bottom - 15) - std::max(f.level[(size_t)i], bottom); };
  for (int i = 0; i < o.n; ++i) if (lev[(size_t)i] > 0.2f) { w += 1; for (int b = 0; b < Frames::kBands; ++b) mean[(size_t)b] += share(i, b); }
  for (double& m : mean) m /= w;
  for (int i = 0; i < o.n; ++i) if (lev[(size_t)i] > 0.2f) for (int b = 0; b < Frames::kBands; ++b) { const double d = share(i, b) - mean[(size_t)b]; dev[(size_t)b] += d * d; }
  for (double& d : dev) d = std::sqrt(d / w) + 3;
  const int back = std::max(1, (int)std::lround(0.02 / f.hop));
  for (int i = 0; i < o.n; ++i) {
    float* q = &o.v[(size_t)i * Look::kDims];
    q[0] = 2.2f * lev[(size_t)i];
    q[1] = 3.0f * std::clamp(lev[(size_t)std::min(o.n - 1, i + back)] - lev[(size_t)std::max(0, i - back)], -0.2f, 0.6f);
    const float s = 0.24f * std::min(1.f, lev[(size_t)i] * 2.5f);  // the tone of silence says nothing
    for (int b = 0; b < Frames::kBands; ++b) q[2 + b] = s * (float)std::clamp((share(i, b) - mean[(size_t)b]) / dev[(size_t)b], -2.5, 2.5);
  }
  return o;
}

}  // namespace

std::vector<std::pair<int, int>> wordsIn(const Frames& f) {
  std::vector<std::pair<int, int>> w;
  const float top = loudest(f), on = top - 30, off = top - 36;
  if (top < -75) return w;
  bool in = false;
  int a = 0;
  for (int i = 0; i <= f.n(); ++i) {
    const float l = i < f.n() ? f.level[(size_t)i] : -200;
    if (!in && l > on) { in = true; a = i; while (a > 0 && f.level[(size_t)a - 1] > off && f.level[(size_t)a - 1] < f.level[(size_t)a]) --a; }
    else if (in && l < off) { in = false; w.push_back({a, i}); }
  }
  // a breath inside a word parts nothing; a click is no word
  const int gap = (int)std::lround(0.07 / f.hop), least = (int)std::lround(0.05 / f.hop);
  std::vector<std::pair<int, int>> r;
  for (auto& k : w) if (!r.empty() && k.first - r.back().second < gap) r.back().second = k.second; else r.push_back(k);
  r.erase(std::remove_if(r.begin(), r.end(), [&](auto& k) { return k.second - k.first < least; }), r.end());
  return r;
}

std::vector<Pull> lineUp(const Frames& lead, const Frames& second, double reach) {
  std::vector<Pull> out;
  const int n = second.n(), m = lead.n();
  if (n < 4 || m < 4) return out;
  const auto words = wordsIn(second), leads = wordsIn(lead);
  if (words.empty() || leads.empty()) return out;
  const Look A = lookOf(lead), B = lookOf(second);
  const int R = std::max(1, (int)std::lround(reach / second.hop)), W = 2 * R + 1;
  // the cheapest way through both: for every frame j of the second one, frame j + k - R of the lead
  const float kBig = 1e18f, kStep = 0.12f;
  std::vector<float> prev((size_t)W, kBig), cur((size_t)W, kBig);
  std::vector<uint8_t> way((size_t)n * (size_t)W, 0);  // 0 both go on, 1 the second alone, 2 the lead alone
  std::vector<float> dist((size_t)n * 1, 0.f);
  auto cost = [&](int j, int i) {
    if (i < 0 || i >= m) return 3.f;
    const float *a = A.at(i), *b = B.at(j);
    float s = 0;
    for (int d = 0; d < Look::kDims; ++d) { const float q = a[d] - b[d]; s += q * q; }
    return std::sqrt(s);
  };
  for (int j = 0; j < n; ++j) {
    for (int k = 0; k < W; ++k) {
      const float c = cost(j, j + k - R);
      float best = j ? prev[(size_t)k] : 0.004f * (float)std::abs(k - R);
      uint8_t w = 0;
      if (j && k + 1 < W && prev[(size_t)k + 1] + kStep < best) { best = prev[(size_t)k + 1] + kStep; w = 1; }  // the lead stood still
      if (k && cur[(size_t)k - 1] + kStep + 0.5f * c < best + c) { cur[(size_t)k] = cur[(size_t)k - 1] + kStep + 0.5f * c; way[(size_t)j * (size_t)W + (size_t)k] = 2; continue; }
      cur[(size_t)k] = best + c;
      way[(size_t)j * (size_t)W + (size_t)k] = w;
    }
    std::swap(prev, cur);
  }
  std::vector<double> shift((size_t)n, 0);  // frames the lead is later
  int k = (int)(std::min_element(prev.begin(), prev.end()) - prev.begin());
  for (int j = n - 1; j >= 0; --j) {
    double sum = 0;
    int c = 0;
    for (;;) {
      sum += k - R;
      ++c;
      if (way[(size_t)j * (size_t)W + (size_t)k] != 2) break;
      --k;
    }
    shift[(size_t)j] = sum / c;
    dist[(size_t)j] = cost(j, j + (int)std::lround(shift[(size_t)j]));
    if (way[(size_t)j * (size_t)W + (size_t)k] == 1) ++k;
  }
  auto middle = [&](int a, int z) {  // the usual shift of these frames
    a = std::clamp(a, 0, n - 1);
    z = std::clamp(z, a + 1, n);
    std::vector<double> s(shift.begin() + a, shift.begin() + z);
    std::nth_element(s.begin(), s.begin() + (long)s.size() / 2, s.end());
    return s[s.size() / 2];
  };
  const int few = std::max(2, (int)std::lround(0.05 / second.hop)), close = (int)std::lround(0.09 / second.hop);
  // an edge of the lead's own words near the place it should be at says it to the frame
  auto edge = [&](double at, bool start) {
    double best = at, d = close;
    for (auto& w : leads) { const double e = start ? w.first : w.second, q = std::fabs(e - at); if (q < d) { d = q; best = e; } }
    return best;
  };
  auto sounds = [&](double i) {
    for (auto& w : leads) if (i >= w.first - close && i <= w.second + close) return true;
    return false;
  };
  const Frames& f = second;
  auto rise = [&](const Frames& x, int i) { const int b = std::max(1, (int)std::lround(0.015 / x.hop)); return i - b < 0 || i + b >= x.n() ? 0.f : x.level[(size_t)(i + b)] - x.level[(size_t)(i - b)]; };
  for (auto& [a, z] : words) {
    const double sa = a + middle(a, a + few), sz = z + middle(z - few, z);
    if (sounds(sa)) out.push_back({a * f.hop, edge(sa, true) * f.hop, true});
    // a long sound without a gap: points on its clear rises
    const int part = (int)std::lround(kPart / f.hop);
    for (int i = a + part, last = a; i < z - part / 2; ++i) {
      if (i - last < part || rise(f, i) < 7 || rise(f, i) < rise(f, i - 1) || rise(f, i) < rise(f, i + 1)) continue;
      const double t = i + middle(i - few / 2, i + few);
      int hit = (int)std::lround(t);
      float up = 0;
      for (int q = hit - close / 3; q <= hit + close / 3; ++q) if (const float r = rise(lead, q); r > up) { up = r; hit = q; }
      if (up < 5) continue;
      out.push_back({i * f.hop, hit * f.hop, true});
      last = i;
    }
    if (sounds(sz)) out.push_back({z * f.hop, edge(sz, false) * f.hop, false});
  }
  // in order, and nothing squeezed or pulled beyond what still sounds right
  std::vector<Pull> r;
  for (const Pull& p : out) {
    if (std::fabs(p.to - p.from) > reach + 0.1) continue;
    if (!r.empty()) {
      const double was = p.from - r.back().from, now = p.to - r.back().to;
      if (was < 0.02) continue;
      const bool gap = !r.back().start && p.start;  // between two words there is nothing to hear
      if (now < (gap ? 0.01 : was * 0.5) || (!gap && now > was * 2)) {
        if (p.start && r.back().start == false) r.back() = p;  // where a word starts counts more than where the one before ended
        continue;
      }
    }
    r.push_back(p);
  }
  return r;
}

}  // namespace fn::timing
