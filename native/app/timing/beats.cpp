// Fortuan Native: see beats.h.
#include "timing/beats.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "../../engine/jobs/aj_listen.h"
#include "midiwin/pulse.h"
#include "timing/frames.h"

namespace fn::timing {
namespace {

constexpr double kHop = 0.005;     // seconds a step of the time line
constexpr double kHill = 0.02;     // how wide a press is on it
constexpr double kEmpty = 0.15;    // what a beat without a press costs
constexpr double kBend = 45;       // what a change of tempo from one beat to the next costs, times its log squared
constexpr double kCatch = 0.045;   // a beat takes the time of a press this close
constexpr double kPin = 40;        // a beat set by hand outweighs everything near it

// the beat length that explains the presses best, where findPulse found none
double steadyBeat(const std::vector<Press>& P) {
  double best = 0, top = 0;
  for (double T = 60 / 180.0; T <= 60 / 60.0; T *= 1.01) {
    double s = 0;
    for (size_t i = 0; i < P.size(); ++i)
      for (size_t j = i + 1; j < P.size() && P[j].t - P[i].t < 4.2 * T; ++j) {
        const double k = (P[j].t - P[i].t) / T, near1 = std::round(k);
        if (near1 < 1) continue;
        const double e = (k - near1) * T / 0.03;
        s += std::sqrt(P[i].w * P[j].w) * std::exp(-0.5 * e * e) / near1;
      }
    const double o = std::log2(60 / T / 110);
    s *= std::exp(-0.5 * o * o / 0.36);
    if (s > top) { top = s; best = T; }
  }
  return best;
}

}  // namespace

std::vector<Press> pressesIn(const float* l, const float* r, size_t len, double sr) {
  // a little silence first: a recording trimmed to its first hit starts with a press too
  const size_t quiet = (size_t)(0.1 * sr), n = len + quiet;
  std::vector<float> A(n, 0.f), C;
  std::copy(l, l + len, A.begin() + (long)quiet);
  if (r && r != l) { C.assign(n, 0.f); std::copy(r, r + len, C.begin() + (long)quiet); }
  const float *L = A.data(), *R = C.empty() ? L : C.data();
  const std::vector<double> on = al::aj::onsets(L, R, n, sr);
  const Frames F = framesOf(L, R, n, sr, 0.01);
  std::vector<Press> P;
  for (double t : on) {
    const int f = (int)std::lround(t / F.hop), a = std::max(0, f - 2), z = std::min(F.n() - 1, f + 3);
    if (z <= a) continue;
    double up = 0, low = 0;
    for (int b = 0; b < Frames::kBands; ++b) {
      const double d = std::clamp((double)F.at(z)[b] - std::max(-70.f, F.at(a)[b]), 0.0, 40.0);
      up += d;
      if (b < 2 && d > 3) low = std::max(low, std::clamp((double)F.at(z)[b] + 60, 0.0, 60.0));  // how loud the bass is that comes with it
    }
    P.push_back({std::max(0.0, t - (double)quiet / sr), std::max(1.0, up / Frames::kBands), low});
  }
  return P;
}

Beats findBeats(const std::vector<Press>& in, const BeatAsk& ask) {
  Beats B;
  if (in.size() < 4 || in.back().t - in.front().t < 1) return B;
  // the strengths against the usual one: a loud hit counts more, never everything
  std::vector<Press> P = in;
  std::vector<double> ws;
  for (const Press& p : P) ws.push_back(p.w);
  std::nth_element(ws.begin(), ws.begin() + (long)ws.size() / 2, ws.end());
  const double mid = std::max(1e-9, ws[ws.size() / 2]);
  for (Press& p : P) p.w = std::clamp(std::sqrt(p.w / mid), 0.35, 1.5);

  double beat = ask.bpm > 0 ? 60 / ask.bpm : 0;
  if (beat <= 0) {
    std::vector<double> ts;
    for (const Press& p : P) ts.push_back(p.t);
    const midiwin::Pulse u = midiwin::findPulse(ts);
    beat = u.found ? 60 / u.bpm : steadyBeat(P);
  }
  if (beat <= 0) return B;

  const double t0 = P.front().t - 0.1;
  const int n = (int)((P.back().t - t0 + 0.1) / kHop) + 1;
  std::vector<float> hill((size_t)n, 0.f);
  for (const Press& p : P) {
    const double c = (p.t - t0) / kHop;
    for (int i = std::max(0, (int)c - 16); i <= std::min(n - 1, (int)c + 16); ++i) {
      const double e = (i - c) * kHop / kHill;
      hill[(size_t)i] = std::max(hill[(size_t)i], (float)(p.w * std::exp(-0.5 * e * e)));
    }
  }
  for (double pin : ask.pins) {
    const double c = (pin - t0) / kHop, room = 0.4 * beat / kHop;
    for (int i = std::max(0, (int)(c - room)); i <= std::min(n - 1, (int)(c + room)); ++i) hill[(size_t)i] = std::fabs(i - c) <= 0.5 ? (float)kPin : -(float)kPin;
  }

  const int lo = std::max(8, (int)std::lround(0.7 * beat / kHop)), hi = std::max(lo + 1, (int)std::lround(1.42 * beat / kHop)), m = hi - lo + 1;
  std::vector<float> logs((size_t)(hi + 1));
  for (int p = lo; p <= hi; ++p) logs[(size_t)p] = std::log((float)p);
  const float none = -1e9f;
  std::vector<float> S((size_t)n * (size_t)m, none);
  std::vector<int8_t> from((size_t)n * (size_t)m, 127);  // the step of the beat length to the beat before; 127 = the first beat
  const int first = (int)(0.1 / kHop), late = first + (int)(1.1 * beat / kHop);
  for (int t = 0; t < n; ++t) {
    const float o = hill[(size_t)t] - (float)kEmpty;
    for (int p = lo; p <= hi; ++p) {
      // a slow beat has fewer chances to collect than a fast one: each counts for the time it covers
      const float gain = o * (float)(p * kHop / beat);
      float best = none;
      int8_t back = 127;
      if (t <= late && t >= first - 4) best = 0;
      if (t >= p) {
        const float* q = &S[(size_t)(t - p) * (size_t)m];
        const int w = std::clamp(p / 8, 2, 100);
        for (int k = std::max(lo, p - w); k <= std::min(hi, p + w); ++k) {
          if (q[k - lo] <= none) continue;
          const float d = logs[(size_t)p] - logs[(size_t)k], v = q[k - lo] - (float)kBend * d * d;
          if (v > best) { best = v; back = (int8_t)(k - p); }
        }
      }
      if (best <= none) continue;
      S[(size_t)t * (size_t)m + (size_t)(p - lo)] = best + gain;
      from[(size_t)t * (size_t)m + (size_t)(p - lo)] = back;
    }
  }
  int bt = -1, bp = lo;
  float top = none;
  for (int t = std::max(0, n - 1 - (int)(1.1 * beat / kHop)); t < n; ++t)
    for (int p = lo; p <= hi; ++p) if (const float v = S[(size_t)t * (size_t)m + (size_t)(p - lo)]; v > top) { top = v; bt = t; bp = p; }
  if (bt < 0) return B;
  std::vector<double> at;
  for (int t = bt, p = bp;;) {
    at.push_back(t0 + t * kHop);
    const int8_t k = from[(size_t)t * (size_t)m + (size_t)(p - lo)];
    if (k == 127) break;
    t -= p;
    p += k;
  }
  std::reverse(at.begin(), at.end());
  if (at.size() < 3) return B;

  // the exact moments: a beat with a press takes its time, the ones between two of those stand evenly
  std::vector<bool> own(at.size(), false);
  std::vector<double> strong(at.size(), 0), low(at.size(), 0);
  size_t hits = 0;
  for (size_t i = 0; i < at.size(); ++i) {
    double best = 0, t = at[i];
    for (double pin : ask.pins) if (std::fabs(pin - at[i]) < 2 * kHop) { best = 1e9; t = pin; }
    for (auto p = std::lower_bound(P.begin(), P.end(), at[i] - kCatch, [](const Press& a, double v) { return a.t < v; }); p != P.end() && p->t <= at[i] + kCatch; ++p) {
      const double e = (p->t - at[i]) / kHill, v = p->w * std::exp(-0.5 * e * e);
      strong[i] += p->w;
      low[i] = std::max(low[i], p->low);
      if (v > best) { best = v; t = p->t; }
    }
    if (best > 0) { own[i] = true; at[i] = t; ++hits; }
  }
  for (size_t i = 0; i < at.size();) {
    if (own[i]) { ++i; continue; }
    size_t z = i;
    while (z < at.size() && !own[z]) ++z;
    if (i && z < at.size()) for (size_t k = i; k < z; ++k) at[k] = at[i - 1] + (at[z] - at[i - 1]) * (double)(k - i + 1) / (double)(z - i + 1);
    i = z;
  }
  B.at = at;
  B.bpm = 60 * (double)(at.size() - 1) / (at.back() - at.front());
  // most beats empty and most presses beside the beat: that is no beat
  double on = 0, all = 0;
  for (const Press& p : P) all += p.w;
  for (double s : strong) on += s;
  B.found = (double)hits / (double)at.size() >= 0.35 && on / all >= 0.2;

  // beat 1: the place in the bar with the most weight and bass; the playing mostly starts on it
  const int bar = std::max(1, ask.bar);
  double lowMid = 1e-9;
  for (double v : low) lowMid += v / (double)low.size();
  double win = -1;
  for (int k = 0; k < bar && k < (int)at.size(); ++k) {
    double s = 0;
    int c = 0;
    for (size_t i = (size_t)k; i < at.size(); i += (size_t)bar, ++c) s += strong[i] + 0.8 * low[i] / lowMid;
    s /= c;
    if (k == 0) s *= 1.12;
    if (s > win) { win = s; B.one = k; }
  }
  return B;
}

}  // namespace fn::timing
