// Fortuan Native (task CPT): the beat in free playing (pulse.h).
#include "midiwin/pulse.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace fn::midiwin {
namespace {

// how likely a step of the grid holds a note: the beat, the half beat, the steps between, a triplet step
const double kBeat = 0.8, kHalf = 0.31, kStep = 0.15, kTrip = 0.12;
const double kSpread = 0.03;   // seconds a player is off the grid, as a matter of course
const double kMiss = -5;       // a note that fits no step, or a second one on the same step
const double kChord = 0.035;   // presses this close are one event (a chord)
const double kEnough = -0.8;   // found: how much better than no beat at all the grid must explain an event (more for few events)
const double kFirst = 0.7;     // a phrase mostly starts on a beat: this settles it where every step would do
const double kHead = 10;       // seconds at a phrase's start in which the grid is looked for
const double kPi = 3.14159265358979323846;

double stepLog(int per, int lev, bool on) {
  const double p = lev == 0 ? kBeat : per == 3 ? kTrip : lev == 2 ? kHalf : kStep;
  return std::log(on ? p : 1 - p);
}
int mod(long k, int n) { return (int)(((k % n) + n) % n); }

struct Count {      // events on the steps of a grid, by their place in the beat
  double occ[4] = {0, 0, 0, 0}, tot[4] = {0, 0, 0, 0};
  double timing = 0;
  int miss = 0;
  int first = -1;   // the place in the beat of the first event that fits
  // the best start of the beat among the steps, and what the playing scores with it
  double best(int per, int* shift) const {
    double top = -1e300;
    for (int j = 0; j < per; ++j) {
      double L = timing + miss * kMiss + (j == first ? kFirst : 0);
      for (int r = 0; r < per; ++r) {
        const int lev = mod(r - j, per);
        L += occ[r] * stepLog(per, lev, true) + (tot[r] - occ[r]) * stepLog(per, lev, false);
      }
      if (L > top) { top = L; if (shift) *shift = j; }
    }
    return top;
  }
  // the same playing without a beat: notes at any moment, as many a second as were played. Both sides in full, so the
  // closeness to the grid counts for the beat (a note is kSpread off) and against it where the steps are close anyway.
  double over(int per, double seconds, int* shift) const {
    double on = 0;
    for (int r = 0; r < per; ++r) on += occ[r];
    const double n = on + miss;
    if (n < 2 || seconds <= 0) return -1e300;
    const double beat = best(per, shift) - on * std::log(kSpread * std::sqrt(2 * kPi));
    const double none = n * (std::log(n / seconds) - 1);
    return (beat - none) / n;
  }
  void span(long k0, long k1, int per) {
    const long n = k1 - k0 + 1;
    for (int i = 0; i < per; ++i) tot[mod(k0 + i, per)] = (double)(n / per + (i < n % per ? 1 : 0));
  }
};

struct Grid { double score = -1e300; int per = 4; double o = 0, q = 0; };

// one tempo: the better of its two grids
Grid tryTempo(const std::vector<double>& E, double beat) {
  Grid g;
  for (int per : {4, 3}) {
    const double q = beat / per;
    double sx = 0, sy = 0;
    for (double t : E) { const double a = 2 * kPi * t / q; sx += std::cos(a); sy += std::sin(a); }
    const double o = std::atan2(sy, sx) / (2 * kPi) * q, tol = std::min(0.35 * q, 0.06);
    Count c;
    long k0 = 0, k1 = 0, last = 0;
    bool any = false;
    for (size_t i = 0; i < E.size(); ++i) {
      const long k = std::lround((E[i] - o) / q);
      const double e = E[i] - (o + k * q);
      if (!i) k0 = k1 = k;
      k0 = std::min(k0, k);
      k1 = std::max(k1, k);
      if (std::fabs(e) > tol || (any && k == last)) { ++c.miss; continue; }
      if (c.first < 0) c.first = mod(k, per);
      c.occ[mod(k, per)] += 1;
      c.timing -= (e / kSpread) * (e / kSpread) / 2;
      last = k;
      any = true;
    }
    c.span(k0, k1, per);
    const double s = c.best(per, nullptr);
    if (s > g.score) g = {s, per, o, q};
  }
  return g;
}

}  // namespace

Pulse findPulse(const std::vector<double>& presses, const PulseRange& r) {
  Pulse P;
  P.at.assign(presses.size(), 0);
  // chords are one event
  std::vector<double> E;
  std::vector<size_t> of(presses.size(), 0);
  for (size_t i = 0; i < presses.size(); ++i) {
    if (E.empty() || presses[i] - E.back() >= kChord) E.push_back(presses[i]);
    of[i] = E.size() - 1;
  }
  if (E.size() < 5 || E.back() - E.front() < 1.2 || !(r.hi > r.lo) || r.lo <= 0) return P;
  // the grid is looked for in the first seconds; the rest is followed from there
  std::vector<double> head;
  for (double t : E) if (t - E.front() <= kHead || head.size() < 8) head.push_back(t);
  auto pull = [&](double beat) {
    if (r.width <= 0) return 0.0;
    const double d = std::log2(60 / beat / r.centre) / r.width;
    return -0.5 * d * d;
  };
  Grid g;
  double top = -1e300, at = 0;
  for (double beat = 60 / r.hi; beat <= 60 / r.lo; beat *= 1.004) {
    const Grid c = tryTempo(head, beat);
    if (c.score + pull(beat) > top) { top = c.score + pull(beat); g = c; at = beat; }
  }
  const double mid = at;
  for (int i = -12; i <= 12; ++i) {
    const double beat = mid * (1 + i * 0.0004);
    const Grid c = tryTempo(head, beat);
    if (c.score + pull(beat) > top) { top = c.score + pull(beat); g = c; }
  }
  // follow the playing: every event corrects where the next step is expected and, a little, how far the steps are apart
  const int per = g.per;
  const double q0 = g.q;
  double q = q0, ref = 0;
  long kref = std::lround((E[0] - g.o) / q0);
  ref = g.o + kref * q0;
  std::vector<long> K(E.size());
  std::vector<double> off(E.size());
  Count c;
  long last = 0;
  for (size_t i = 0; i < E.size(); ++i) {
    long k = kref + std::lround((E[i] - ref) / q);
    if (i && k < K[i - 1]) k = K[i - 1];
    const double e = E[i] - (ref + (k - kref) * q), tol = std::min(0.35 * q, 0.06);
    K[i] = k;
    off[i] = e / q;
    if (std::fabs(e) > tol || (i && k == last)) {
      ++c.miss;
    } else {
      if (c.first < 0) c.first = mod(k, per);
      c.occ[mod(k, per)] += 1;
      c.timing -= (e / kSpread) * (e / kSpread) / 2;
    }
    last = k;
    if (std::fabs(e) <= 0.45 * q) {
      const long dk = k - kref;
      ref = ref + (k - kref) * q + 0.5 * e;
      kref = k;
      if (dk > 0 && dk <= 4 * per) q = std::clamp(q + 0.15 * e / (double)dk, 0.75 * q0, 1.3 * q0);
    }
  }
  c.span(K.front(), K.back(), per);
  int shift = 0;
  const double score = c.over(per, (E.back() - E.front()) * (double)E.size() / (double)(E.size() - 1), &shift);
  const long steps = K.back() - K.front();
  if (steps < 2 * per) return P;
  double on = 0;
  for (int i = 0; i < per; ++i) on += c.occ[i];
  P.per = per == 3 && c.occ[shift] >= on ? 4 : per;  // every note on a beat: nothing says triplets
  P.onBeat = on > 0 ? (c.occ[shift] + (per == 4 ? c.occ[(shift + 2) % 4] : 0)) / on : 0;
  P.cover = c.tot[shift] > 0 ? c.occ[shift] / c.tot[shift] : 0;
  P.bpm = 60 / ((E.back() - E.front()) / (double)steps * per);
  P.sure = std::clamp((score - kEnough) / 2.4, 0.0, 1.0);
  P.score = score;
  // a beat that most notes miss and that half of its own beats miss is no beat (notes at 150 read as triplets at 100)
  const bool metric = P.onBeat >= 0.4 || P.cover >= 0.6;
  P.found = metric && score >= kEnough + 6 / (double)E.size() && P.bpm >= r.lo * 0.9 && P.bpm <= r.hi * 1.1;
  const long first = K.front() - mod(K.front() - shift, per);  // the beat at or before the first event
  for (size_t i = 0; i < presses.size(); ++i) {
    const size_t e = of[i];
    const double step = (double)(K[e] - first) + off[e] + (presses[i] - E[e]) / q0;
    P.at[i] = std::max(0.0, step / per);
  }
  return P;
}

}  // namespace fn::midiwin
