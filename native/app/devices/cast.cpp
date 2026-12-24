// Fortuan Native: casts for Ballistic (see cast.h).
#include "devices/cast.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numeric>
#include <random>

#include "../../dsp/al_base64.h"
#include "../../dsp/al_fft.h"
#include "edits.h"

namespace fn::dev::cast {
using fm::Value;
namespace {
using Cpx = std::complex<double>;
using Harm = std::vector<Cpx>;  // harmonic h of one cycle: the wave is the sum of re cos(h x) - im sin(h x); [0] is always 0
constexpr double kPi = 3.14159265358979323846;
constexpr int kH = wave::kHarmonics, kPoints = 2048;

// ---------------------------------------------------------------- one cycle
Harm harmOf(const wave::Frame& f) {
  Harm c(kH);
  for (int h = 1; h < kH; ++h) c[h] = {f.b[h], -f.a[h]};
  return c;
}
wave::Frame frameOf(const Harm& c) {
  wave::Frame f{std::vector<double>(kH, 0), std::vector<double>(kH, 0)};
  for (int h = 1; h < kH; ++h) { f.a[h] = -c[h].imag(); f.b[h] = c[h].real(); }
  return f;
}
class Cycles {  // the transforms of one job
 public:
  Cycles() : fFft(kPoints), fX(kPoints / 2 + 1), fW(kPoints) {}
  std::vector<double>& wave() { return fW; }
  Harm heard(int most) {  // harmonics of wave(), none above `most`
    fFft.forward(fW.data(), fX.data());
    Harm c(kH);
    for (int h = 1; h < kH && h <= most; ++h) c[h] = fX[h] / (kPoints / 2.);
    return c;
  }
  double peak(const Harm& c) {
    std::fill(fX.begin(), fX.end(), Cpx());
    for (int h = 1; h < kH; ++h) fX[h] = c[h] * (kPoints / 2.);
    fFft.inverse(fX.data(), fW.data());
    double p = 0;
    for (double v : fW) p = std::max(p, std::fabs(v));
    return p;
  }
  double toPeak(Harm& c) {  // the peak it had
    const double p = peak(c) + 1e-12;
    for (Cpx& v : c) v /= p;
    return p;
  }

 private:
  al::dsp::RealFft<double> fFft;
  std::vector<Cpx> fX;
  std::vector<double> fW;
};
// turned so that the fundamental becomes a sine; when it is weak, the strongest of the first four does, on the branch nearest
// the cycle before (`last`: how far that one was turned)
void turn(Harm& c, double& last) {
  double most = 0;
  int h = 1;
  for (int k = 1; k <= 4; ++k) if (std::abs(c[k]) > most) { most = std::abs(c[k]); h = k; }
  if (std::abs(c[1]) >= .1 * most) h = 1;
  const double first = (std::arg(c[h]) + kPi / 2) / h;
  double by = first, nearest = 1e9;
  for (int k = 0; h > 1 && k < h; ++k) {
    const double r = first + 2 * kPi * k / h, d = std::fabs(std::remainder(r - last, 2 * kPi));
    if (d < nearest) { nearest = d; by = r; }
  }
  last = by;
  for (int k = 1; k < kH; ++k) c[k] *= std::polar(1., -k * by);
}

// ---------------------------------------------------------------- curves and reading between samples
double hermite(const std::vector<double>& x, double p) {
  const long n = (long)x.size(), i = (long)std::floor(p);
  const double f = p - (double)i;
  auto s = [&](long k) { return x[(size_t)std::clamp(k, 0L, n - 1)]; };
  const double a = s(i - 1), b = s(i), c = s(i + 1), d = s(i + 2);
  return b + .5 * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a)));
}
double lerpAt(const std::vector<double>& at, const std::vector<double>& v, double x) {  // straight lines, flat outside
  if (at.empty()) return 0;
  const size_t i = (size_t)(std::upper_bound(at.begin(), at.end(), x) - at.begin());
  if (i == 0) return v.front();
  if (i == at.size()) return v.back();
  const double d = at[i] - at[i - 1];
  return d > 0 ? v[i - 1] + (v[i] - v[i - 1]) * (x - at[i - 1]) / d : v[i];
}
Curve fewest(const std::vector<double>& t, const std::vector<double>& v, double within) {  // points that keep it `within`
  Curve o;
  const size_t n = t.size();
  if (n <= 2) { for (size_t i = 0; i < n; ++i) o.push_back({t[i], v[i]}); return o; }
  struct Part { size_t a, b, at; double err; };
  auto worst = [&](size_t a, size_t b) {
    Part p{a, b, a, 0};
    for (size_t k = a + 1; k < b; ++k) {
      const double d = t[b] - t[a], y = d > 0 ? v[a] + (v[b] - v[a]) * (t[k] - t[a]) / d : v[a], e = std::fabs(y - v[k]);
      if (e > p.err) { p.err = e; p.at = k; }
    }
    return p;
  };
  std::vector<Part> parts{worst(0, n - 1)};
  while (parts.size() + 1 < (size_t)kMostPoints) {
    auto w = std::max_element(parts.begin(), parts.end(), [](const Part& x, const Part& y) { return x.err < y.err; });
    if (w->err <= within) break;
    const Part p = *w;
    *w = worst(p.a, p.at);
    parts.insert(w + 1, worst(p.at, p.b));
  }
  for (const Part& p : parts) o.push_back({t[p.a], v[p.a]});
  o.push_back({t[n - 1], v[n - 1]});
  return o;
}

// ---------------------------------------------------------------- the pitch, by YIN (de Cheveigné and Kawahara, 2002)
struct Track { std::vector<double> hz, sure; int hop = 256, window = 2048; };
Track follow(const std::vector<double>& x, double sr, double lowest, double highest) {
  Track o;
  o.hop = std::max(1, (int)std::lround(256 * sr / 44100));
  o.window = std::max(8, (int)std::lround(2048 * sr / 44100));
  const int W = o.window, first = std::max(1, (int)(sr / highest)), last = (int)(sr / lowest);
  const long frames = ((long)x.size() - W - last) / o.hop;
  size_t N = 1;
  while (N < (size_t)(W + last + 1)) N *= 2;
  al::dsp::RealFft<double> fft(N);
  std::vector<double> a(N), s(N), sum((size_t)(W + last) + 1), d((size_t)last + 1);
  std::vector<Cpx> A(fft.bins()), S(fft.bins());
  for (long i = 0; i < frames; ++i) {
    const double* p = &x[(size_t)(i * o.hop)];
    for (int k = 0; k < W + last; ++k) { s[k] = p[k]; a[k] = k < W ? p[k] : 0; sum[k + 1] = sum[k] + p[k] * p[k]; }
    fft.forward(a.data(), A.data());
    fft.forward(s.data(), S.data());
    for (size_t k = 0; k < A.size(); ++k) A[k] = S[k] * std::conj(A[k]);
    fft.inverse(A.data(), a.data());  // how much the first window looks like the one t later
    double run = 0;
    d[0] = 1;
    for (int t = 1; t <= last; ++t) {
      const double df = sum[W] + sum[t + W] - sum[t] - 2 * a[t];
      run += df;
      d[t] = df * t / std::max(run, 1e-12);
    }
    int at = 0;
    for (int t = first; t < last && !at; ++t)
      if (d[t] < .15) { while (t + 1 < last && d[t + 1] < d[t]) ++t; at = t; }
    if (!at) at = (int)(std::min_element(d.begin() + first, d.begin() + last) - d.begin());
    const double y0 = d[at - 1], y1 = d[at], y2 = d[at + 1], den = y0 - 2 * y1 + y2;
    o.hz.push_back(sr / (at + (std::fabs(den) > 1e-12 ? .5 * (y0 - y2) / den : 0)));
    o.sure.push_back(1 - std::min(1., y1));
    std::fill(a.begin(), a.end(), 0.);
  }
  return o;
}

// ---------------------------------------------------------------- which cycles stay
std::vector<int> choose(Pick how, int most, const std::vector<double>& t, const std::vector<double>& level, const std::vector<Harm>& cycles) {
  const int n = (int)t.size();
  std::vector<int> all((size_t)n);
  std::iota(all.begin(), all.end(), 0);
  if (n <= most) return all;
  std::vector<int> o;
  if (how == Pick::Even) {
    for (int i = 0; i < most; ++i) o.push_back((int)std::nearbyint(i * (n - 1.) / (most - 1)));
    o.erase(std::unique(o.begin(), o.end()), o.end());
    return o;
  }
  if (how == Pick::Loudest) {
    std::stable_sort(all.begin() + 1, all.end() - 1, [&](int a, int b) { return level[a] > level[b]; });
    o.assign(all.begin(), all.begin() + most - 1);
    o.push_back(n - 1);
    std::sort(o.begin(), o.end());
    return o;
  }
  // the first and the last; then again and again the cycle that a straight line between its kept neighbours tells worst
  std::vector<std::vector<double>> M((size_t)n, std::vector<double>(kH));
  std::vector<double> size((size_t)n);
  for (int k = 0; k < n; ++k) {
    double e = 0;
    for (int h = 1; h < kH; ++h) { M[k][h] = std::abs(cycles[k][h]); e += M[k][h] * M[k][h]; }
    size[k] = std::sqrt(e) + 1e-9;
  }
  struct Part { int a, b, at; double err; };
  auto worst = [&](int a, int b) {
    Part p{a, b, -1, 0};
    for (int k = a + 1; k < b; ++k) {
      const double f = (t[k] - t[a]) / (t[b] - t[a]);
      double e = 0;
      for (int h = 1; h < kH; ++h) { const double d = M[a][h] * (1 - f) + M[b][h] * f - M[k][h]; e += d * d; }
      e = std::sqrt(e) / size[k] * (.2 + .8 * level[k]);
      if (e > p.err) { p.err = e; p.at = k; }
    }
    return p;
  };
  std::vector<Part> parts{worst(0, n - 1)};
  while ((int)parts.size() + 1 < most) {
    auto w = std::max_element(parts.begin(), parts.end(), [](const Part& x, const Part& y) { return x.err < y.err; });
    if (w->at < 0 || w->err < .02) break;
    const Part p = *w;
    *w = worst(p.a, p.at);
    parts.insert(w + 1, worst(p.at, p.b));
  }
  for (const Part& p : parts) o.push_back(p.a);
  o.push_back(n - 1);
  return o;
}

// ---------------------------------------------------------------- text and numbers of the song
double rounded(double x, double to) { return std::round(x * to) / to; }
double number(const Value& v, double none = 0) { return v.isNum() && std::isfinite(v.num()) ? v.num() : none; }
std::string cutName(const std::string& s, size_t n = 40) {
  size_t k = std::min(s.size(), n);
  while (k > 0 && k < s.size() && (s[k] & 0xC0) == 0x80) --k;  // not inside a UTF-8 character
  return s.substr(0, k);
}
Value flat(const Curve& c) {
  std::vector<Value> o;
  for (const Point& p : c) { o.push_back(Value::num(rounded(p.at, 1e6))); o.push_back(Value::num(rounded(p.v, 1e4))); }
  return fm::makeArr(std::move(o));
}
Curve curveOf(const Value& v) {
  Curve c;
  for (size_t i = 0; i + 1 < v.size() && c.size() < (size_t)kMostPoints; i += 2) c.push_back({std::clamp(number(v.at(i)), 0., 1.), number(v.at(i + 1))});
  std::stable_sort(c.begin(), c.end(), [](const Point& a, const Point& b) { return a.at < b.at; });
  return c;
}
const char* pickName(Pick p) { return p == Pick::Even ? "even" : p == Pick::Loudest ? "loudest" : "adaptive"; }
const char* fromName(From f) { return f == From::A ? "a" : f == From::B ? "b" : f == From::None ? "none" : "mix"; }
From fromOf(const Value& v) { const std::string s(v.str()); return s == "a" ? From::A : s == "b" ? From::B : s == "none" ? From::None : From::Mix; }

// the chosen cycles in order, each once
std::vector<int> chosen(const Cast& c, std::vector<int> w) {
  std::sort(w.begin(), w.end());
  w.erase(std::unique(w.begin(), w.end()), w.end());
  w.erase(std::remove_if(w.begin(), w.end(), [&](int i) { return i < 0 || i >= (int)c.cycles.size(); }), w.end());
  return w;
}
void keepHarmonics(Cast& c, const std::vector<int>& which, const std::function<bool(int)>& stays) {
  Cycles job;
  for (int i : chosen(c, which)) {
    Harm h = harmOf(c.cycles[i]);
    double all = 0, left = 0;
    for (int k = 1; k < kH; ++k) { all += std::norm(h[k]); if (!stays(k)) h[k] = 0; left += std::norm(h[k]); }
    if (left <= 1e-8 * all) continue;  // nothing worth hearing would stay
    job.toPeak(h);
    c.cycles[i] = frameOf(h);
  }
}
}  // namespace

// ---------------------------------------------------------------- a sound becomes a cast
Listened analyse(const std::vector<float>& mono, double sr, const Settings& set) {
  Listened o;
  const char* unsteady = "No steady pitch found. Try a single note.";
  auto fail = [&](const char* why) { o.error = why; return o; };
  double loudest = 0;
  for (float v : mono) if (std::isfinite(v)) loudest = std::max(loudest, (double)std::fabs(v));
  if (loudest < 1e-5 || !(sr >= 8000)) return fail("This sound is silent.");
  // it starts at the first sample above -50 dB
  size_t from = 0;
  while (from < mono.size() && !(std::fabs(mono[from]) > loudest * std::pow(10., -50 / 20.))) ++from;
  const long hop = std::lround(256 * sr / 44100), before = std::max(0L, ((long)from - std::lround(2048 * sr / 44100)) / hop) * hop;
  const long most = (long)(kLongest * sr);
  o.cut = (long)mono.size() - (long)from > most;
  std::vector<double> x;
  x.reserve(std::min(mono.size() - (size_t)before, (size_t)(most + (long)from - before)));
  for (size_t i = (size_t)before; i < mono.size() && (long)i - (long)from < most; ++i) x.push_back(std::isfinite(mono[i]) ? mono[i] / loudest : 0);
  const long t0 = (long)from - before;

  double lowest = 40, highest = 1500;
  if (set.root >= 0) {  // the note is known: look only near it
    const double hz = 440 * std::exp2((set.root - 69) / 12.);
    lowest = std::max(20., hz / 1.55);
    highest = std::min(sr / 8, hz * 1.55);
  }
  const Track tr = follow(x, sr, lowest, highest);
  const size_t frames = tr.hz.size();
  std::vector<double> env(frames);
  double top = 0;
  for (size_t i = 0; i < frames; ++i) {
    double e = 0;
    for (int k = 0; k < tr.window; ++k) { const double v = x[i * tr.hop + k]; e += v * v; }
    top = std::max(top, env[i] = std::sqrt(e / tr.window));
  }
  auto sure = [&](size_t i) { return tr.sure[i] > .8 && env[i] > .05 * top; };
  std::vector<std::pair<double, double>> heard;  // octaves, how loud
  double weight = 0;
  for (size_t i = 0; i < frames; ++i) if (sure(i)) { heard.push_back({std::log2(tr.hz[i]), env[i]}); weight += env[i]; }
  if (heard.size() < 3) return fail(unsteady);
  std::stable_sort(heard.begin(), heard.end(), [](auto& a, auto& b) { return a.first < b.first; });
  double root = std::exp2(heard.back().first), sum = 0;  // the median, weighted by level
  for (auto& h : heard) if ((sum += h.second) >= weight / 2) { root = std::exp2(h.first); break; }
  // the track without octave errors: a frame far from the root takes its neighbours' value
  std::vector<double> when, hz;
  for (size_t i = 0; i < frames; ++i)
    if (sure(i) && std::fabs(std::log2(tr.hz[i] / root)) < .75) { when.push_back((double)i * tr.hop + tr.window / 2.); hz.push_back(tr.hz[i]); }

  // the grid: each cycle begins where the sound repeats the one before best
  struct Mark { double at, period, like; };
  std::vector<Mark> marks;
  for (double t = (double)t0;;) {
    const double T0 = sr / lerpAt(when, hz, t);
    if (t + 2.2 * T0 >= (double)x.size() - 4) break;
    const long i0 = (long)t;
    const int L = (int)std::nearbyint(T0), lo = (int)std::floor(T0 * .88), hi = (int)std::ceil(T0 * 1.12);
    std::vector<double> like;
    double e0 = 0;
    for (int k = 0; k < L; ++k) e0 += x[i0 + k] * x[i0 + k];
    for (int d = lo; d <= hi; ++d) {
      double c = 0, e = 0;
      for (int k = 0; k < L; ++k) { const double b = i0 + d + k < (long)x.size() ? x[i0 + d + k] : 0; c += x[i0 + k] * b; e += b * b; }
      like.push_back(c / ((std::sqrt(e0) + 1e-12) * (std::sqrt(e) + 1e-12)));
    }
    const int j = (int)(std::max_element(like.begin(), like.end()) - like.begin());
    double T = lo + j;
    if (j > 0 && j + 1 < (int)like.size()) {
      const double den = like[j - 1] - 2 * like[j] + like[j + 1];
      if (std::fabs(den) > 1e-12) T += .5 * (like[j - 1] - like[j + 1]) / den;
    }
    if (like[j] < .5) T = T0;  // nothing repeats here
    marks.push_back({t, T, like[j]});
    t += T;
  }
  const int K = (int)marks.size();
  if (K < 4) return fail(unsteady);

  std::vector<Harm> cycles((size_t)K);
  std::vector<double> level((size_t)K);
  Cycles job;
  double turned = 0;
  for (int k = 0; k < K; ++k) {
    for (int i = 0; i < kPoints; ++i) job.wave()[i] = hermite(x, marks[k].at + marks[k].period * i / kPoints);
    cycles[k] = job.heard((int)std::floor(.45 * marks[k].period));
    turn(cycles[k], turned);
    level[k] = job.toPeak(cycles[k]);
  }

  int first = 0;  // where the attack ends and the body begins
  if (set.attack) {
    int limit = 0;
    while (limit < K && marks[limit].at < t0 + .25 * sr) ++limit;
    first = std::min(limit, K - 4);
    for (int k = 0; k < std::min(K - 3, limit); ++k)
      if (marks[k].like >= set.attackMatch && marks[k + 1].like >= set.attackMatch && marks[k + 2].like >= set.attackMatch) { first = k; break; }
  }
  int last = K - 1;
  const double loudCycle = *std::max_element(level.begin(), level.end());
  while (last > first + 2 && level[last] < std::pow(10., -60 / 20.) * loudCycle) --last;
  const double samples = marks[last].at + marks[last].period - t0;
  const double full = *std::max_element(level.begin() + first, level.begin() + last + 1);

  Cast& c = o.cast;
  c.len = samples / sr;
  if (first > 0) {
    const double fade = std::max(2 * marks[first].period, .008 * sr);
    const long n = std::min((long)x.size() - t0, (long)(marks[first].at - t0 + fade)), nf = std::min((long)fade, n);
    for (long i = 0; i < n; ++i) {
      const long k = i - (n - nf);
      c.attack.push_back((float)(x[t0 + i] / full * (k > 0 ? .5 + .5 * std::cos(kPi * k / nf) : 1)));
    }
    c.attackRate = sr;
    c.attackEnd = (marks[first].at - t0) / sr;
    c.attackFade = fade / sr;
  }
  const int B = last - first + 1;
  std::vector<double> place((size_t)B), semis((size_t)B), smooth((size_t)B), loud((size_t)B), db((size_t)B);
  std::vector<Harm> body(cycles.begin() + first, cycles.begin() + last + 1);
  for (int k = 0; k < B; ++k) {
    const Mark& m = marks[first + k];
    place[k] = (m.at + m.period / 2 - t0) / samples;
    semis[k] = 12 * std::log2(sr / m.period / root);
    loud[k] = level[first + k] / full;
    db[k] = 20 * std::log10(std::max(loud[k], 1e-4));
  }
  smooth = semis;  // the median of three: one wrong cycle does not bend the curve
  for (int k = 1; k + 1 < B; ++k) smooth[k] = std::max(std::min(semis[k - 1], semis[k]), std::min(std::max(semis[k - 1], semis[k]), semis[k + 1]));
  c.pitch = fewest(place, smooth, .03);
  c.level = fewest(place, db, .5);
  for (int k : choose(set.pick, std::clamp(set.maxCycles, 2, kMostCycles), place, loud, body)) {
    c.pos.push_back(place[k]);
    c.cycles.push_back(frameOf(body[k]));
  }
  const double note = 69 + 12 * std::log2(root / 440);
  c.root = std::clamp(set.root >= 0 ? set.root : (int)std::lround(note), 0, 127);
  c.cents = 100 * (note - c.root);
  c.set = set.write();
  o.heard = B;
  o.loops = db.back() > -30;
  return o;
}

Value Settings::write() const {
  fm::ObjBuilder o;
  o.set(fm::key("root"), Value::num(root));
  o.set(fm::key("max"), Value::num(maxCycles));
  o.set(fm::key("pick"), Value::str(pickName(pick)));
  o.set(fm::key("attack"), Value::boolean(attack));
  o.set(fm::key("match"), Value::num(attackMatch));
  return o.build();
}
Settings Settings::read(const Value& v) {
  Settings s;
  if (!v.isObj()) return s;
  s.root = (int)std::clamp(number(v.get("root"), -1), -1., 127.);
  s.maxCycles = (int)std::clamp(number(v.get("max"), 32), 2., (double)kMostCycles);
  const std::string p(v.get("pick").str());
  s.pick = p == "even" ? Pick::Even : p == "loudest" ? Pick::Loudest : Pick::Adaptive;
  s.attack = !v.get("attack").isBool() || v.get("attack").boolean();
  s.attackMatch = std::clamp(number(v.get("match"), .9), 0., 1.);
  return s;
}

// ---------------------------------------------------------------- two casts become one
namespace {
struct Polar { std::vector<double> m, ph; };  // each harmonic's strength and phase
std::vector<Polar> polarOf(const Cast& c) {
  std::vector<Polar> o;
  for (const wave::Frame& f : c.cycles) {
    Polar p{std::vector<double>(kH, 0), std::vector<double>(kH, 0)};
    for (int h = 1; h < kH; ++h) { p.m[h] = std::sqrt(f.a[h] * f.a[h] + f.b[h] * f.b[h]); p.ph[h] = std::atan2(-f.a[h], f.b[h]); }
    o.push_back(std::move(p));
  }
  return o;
}
double shortWay(double turn) { return turn - 2 * kPi * std::floor(turn / (2 * kPi) + .5); }
Polar polarAt(const std::vector<Polar>& C, const std::vector<double>& pos, double u) {  // both interpolated on their own
  if (pos.size() < 2) return C[0];
  u = std::clamp(u, pos.front(), pos.back());
  const size_t i = std::min((size_t)std::max<long>(0, (long)(std::upper_bound(pos.begin(), pos.end(), u) - pos.begin()) - 1), pos.size() - 2);
  const double f = (u - pos[i]) / std::max(pos[i + 1] - pos[i], 1e-9);
  Polar o = C[i];
  for (int h = 1; h < kH; ++h) {
    o.m[h] += (C[i + 1].m[h] - o.m[h]) * f;
    o.ph[h] += shortWay(C[i + 1].ph[h] - o.ph[h]) * f;
  }
  return o;
}
Curve curveMix(const Curve& a, const Curve& b, const std::function<double(double)>& m, double within) {
  std::vector<double> t, v;
  for (const Point& p : a) t.push_back(p.at);
  for (const Point& p : b) t.push_back(p.at);
  for (int i = 0; i < 64; ++i) t.push_back(i / 63.);
  std::sort(t.begin(), t.end());
  t.erase(std::unique(t.begin(), t.end()), t.end());
  for (double x : t) v.push_back((1 - m(x)) * at(a, x) + m(x) * at(b, x));
  return fewest(t, v, within);
}
std::vector<float> moved(const Cast& c, double semis, double rate) {  // the attack at another pitch and rate, read as the engine reads it
  const double step = c.attackRate / rate * std::exp2(semis / 12);
  if (std::fabs(step - 1) < 1e-9) return c.attack;
  const std::vector<double> x(c.attack.begin(), c.attack.end());
  std::vector<float> o((size_t)std::ceil((double)x.size() / step));
  for (size_t i = 0; i < o.size(); ++i) o[i] = (float)hermite(x, (double)i * step);
  return o;
}
}  // namespace

Cast blend(const Cast& a, const Cast& b, const Mix& how) {
  if (a.cycles.empty()) return b;
  if (b.cycles.empty()) return a;
  // how much of B a part has at a place
  auto share = [&](From f) -> std::function<double(double)> {
    if (f == From::A) return [](double) { return 0.; };
    if (f == From::B) return [](double) { return 1.; };
    if (how.time.empty()) return [m = std::clamp(how.m, 0., 1.)](double) { return m; };
    return [&how](double u) { return std::clamp(at(how.time, u), 0., 1.); };
  };
  auto mean = [](const std::function<double(double)>& f) { double s = 0; for (int i = 0; i < 33; ++i) s += f(i / 32.); return s / 33; };
  // 0 or 1: this part is all A or all B, and is taken as it is
  auto whole = [](const std::function<double(double)>& f) {
    double lo = 1, hi = 0;
    for (int i = 0; i <= 256; ++i) { const double v = f(i / 256.); lo = std::min(lo, v); hi = std::max(hi, v); }
    return hi <= 1e-9 ? 0 : lo >= 1 - 1e-9 ? 1 : -1;
  };
  Cast o;
  const auto tone = share(how.tone), timing = share(how.timing);
  const double wt = mean(timing);
  const int allTone = whole(tone), allTiming = whole(timing);

  o.len = std::exp((1 - wt) * std::log(a.len) + wt * std::log(b.len));
  const double pa = a.root + a.cents / 100, pb = b.root + b.cents / 100, pitch = (1 - wt) * pa + wt * pb;
  o.root = std::clamp((int)std::lround(pitch), 0, 127);
  o.cents = 100 * (pitch - o.root);

  if (allTone >= 0 && allTone == allTiming) {
    o.pos = (allTone ? b : a).pos;
    o.cycles = (allTone ? b : a).cycles;
  } else {
    // the places: both sounds' brought to the same count, then mixed
    const int na = (int)a.pos.size(), nb = (int)b.pos.size(), n = std::max(na, nb);
    const std::vector<Polar> A = polarOf(a), B = polarOf(b);
    auto spread = [n](const std::vector<double>& p, int j) {
      const double q = n > 1 ? j / (n - 1.) * ((double)p.size() - 1) : 0;
      const size_t i = std::min((size_t)q, p.size() - 1), k = std::min(i + 1, p.size() - 1);
      return p[i] + (p[k] - p[i]) * (q - (double)i);
    };
    Cycles job;
    for (int j = 0; j < n; ++j) {
      const double u = (1 - wt) * spread(a.pos, j) + wt * spread(b.pos, j), m = tone(u);
      const Polar x = polarAt(A, a.pos, u), y = polarAt(B, b.pos, u);
      Harm c(kH);
      for (int h = 1; h < kH; ++h) {
        const double even = (1 - m) * x.m[h] + m * y.m[h];
        const double strong = how.deep ? std::max(0., std::exp((1 - m) * std::log(x.m[h] + 1e-5) + m * std::log(y.m[h] + 1e-5)) - 1e-5) : even;
        // the phase goes the short way from A's to B's, further the louder B is there
        c[h] = std::polar(strong, x.ph[h] + m * y.m[h] / std::max(even, 1e-12) * shortWay(y.ph[h] - x.ph[h]));
      }
      job.toPeak(c);
      o.pos.push_back(u);
      o.cycles.push_back(frameOf(c));
    }
  }

  auto curve = [&](From f, const Curve& x, const Curve& y, double within) {
    if (f == From::None) return Curve{{0, 0}, {1, 0}};
    const auto m = share(f);
    const int all = whole(m);
    return all == 0 ? x : all == 1 ? y : curveMix(x, y, m, within);
  };
  o.pitch = curve(how.pitch, a.pitch, b.pitch, .03);
  o.level = curve(how.level, a.level, b.level, .5);

  // the attacks, both brought to the blend's pitch, then mixed as samples
  const double w = share(how.attack)(0);
  const bool useA = how.attack != From::None && w < 1 && !a.attack.empty(), useB = how.attack != From::None && w > 0 && !b.attack.empty();
  if (useA || useB) {
    o.attackRate = useA && useB ? std::max(a.attackRate, b.attackRate) : useA ? a.attackRate : b.attackRate;
    const double sa = pitch - pa, sb = pitch - pb;
    const std::vector<float> x = useA ? moved(a, sa, o.attackRate) : std::vector<float>(), y = useB ? moved(b, sb, o.attackRate) : std::vector<float>();
    o.attack.assign(std::max(x.size(), y.size()), 0);
    for (size_t i = 0; i < x.size(); ++i) o.attack[i] += (float)((1 - w) * x[i]);
    for (size_t i = 0; i < y.size(); ++i) o.attack[i] += (float)(w * y[i]);
    const double share = useA && useB ? w : useA ? 0 : 1;  // only one has an attack: its times
    o.attackEnd = (1 - share) * a.attackEnd * std::exp2(-sa / 12) + share * b.attackEnd * std::exp2(-sb / 12);
    o.attackFade = (1 - share) * a.attackFade * std::exp2(-sa / 12) + share * b.attackFade * std::exp2(-sb / 12);
  }
  o.name = cutName(a.name, 17) + " \xC3\x97 " + cutName(b.name, 17) + (how.time.empty() ? " " + std::to_string((int)std::lround(100 * std::clamp(how.m, 0., 1.))) : "");
  o.mix = how.write(a.number, b.number);
  return o;
}

Value Mix::write(long long a, long long b) const {
  fm::ObjBuilder o, p;
  o.set(fm::key("a"), Value::num((double)a));
  o.set(fm::key("b"), Value::num((double)b));
  o.set(fm::key("m"), Value::num(rounded(m, 1e4)));
  p.set(fm::key("attack"), Value::str(fromName(attack)));
  p.set(fm::key("tone"), Value::str(fromName(tone)));
  p.set(fm::key("timing"), Value::str(fromName(timing)));
  p.set(fm::key("pitch"), Value::str(fromName(pitch)));
  p.set(fm::key("level"), Value::str(fromName(level)));
  o.set(fm::key("parts"), p.build());
  if (!time.empty()) o.set(fm::key("time"), flat(time));
  o.set(fm::key("deep"), Value::boolean(deep));
  return o.build();
}
Mix Mix::read(const Value& v, long long* a, long long* b) {
  Mix o;
  if (a) *a = (long long)number(v.get("a"));
  if (b) *b = (long long)number(v.get("b"));
  o.m = std::clamp(number(v.get("m"), .5), 0., 1.);
  const Value p = v.get("parts");
  o.attack = fromOf(p.get("attack"));
  o.tone = fromOf(p.get("tone"));
  o.timing = fromOf(p.get("timing"));
  o.pitch = fromOf(p.get("pitch"));
  o.level = fromOf(p.get("level"));
  if (o.tone == From::None) o.tone = From::Mix;
  if (o.timing == From::None) o.timing = From::Mix;
  o.time = curveOf(v.get("time"));
  o.deep = v.get("deep").isBool() && v.get("deep").boolean();
  return o;
}

// ---------------------------------------------------------------- the tools
void normalise(Cast& c, const std::vector<int>& which) { keepHarmonics(c, which, [](int) { return true; }); }
void oddOnly(Cast& c, const std::vector<int>& which) { keepHarmonics(c, which, [](int h) { return h % 2 == 1; }); }
void evenOnly(Cast& c, const std::vector<int>& which) { keepHarmonics(c, which, [](int h) { return h % 2 == 0; }); }
void noFundamental(Cast& c, const std::vector<int>& which) { keepHarmonics(c, which, [](int h) { return h > 1; }); }
void lineUp(Cast& c, const std::vector<int>& which) {
  Cycles job;
  double turned = 0;
  for (int i : chosen(c, which)) {
    Harm h = harmOf(c.cycles[i]);
    turn(h, turned);
    job.toPeak(h);
    c.cycles[i] = frameOf(h);
  }
}
void halve(Cast& c, const std::vector<int>& which) {
  const std::vector<int> w = chosen(c, which);
  for (int k = (int)w.size() - 1; k >= 0; --k)
    if (k % 2 == 1) { c.pos.erase(c.pos.begin() + w[k]); c.cycles.erase(c.cycles.begin() + w[k]); }
}
void spreadEvenly(Cast& c, const std::vector<int>& which) {
  const std::vector<int> w = chosen(c, which);
  if (w.size() < 3) return;
  // cycles between them that were not chosen move with the rest, or the order would break
  const int a = w.front(), b = w.back();
  const double lo = c.pos[a], hi = c.pos[b];
  for (int i = a; i <= b; ++i) c.pos[i] = lo + (hi - lo) * (i - a) / (b - a);
}
void reverse(Cast& c, const std::vector<int>& which) {  // the chosen ones change places, the last first
  const std::vector<int> w = chosen(c, which);
  for (size_t i = 0, j = w.size(); i + 1 < j--; ++i) std::swap(c.cycles[w[i]], c.cycles[w[j]]);
  bool row = w.size() > 1;  // side by side: their distances turn round too
  for (size_t i = 1; i < w.size(); ++i) row = row && w[i] == w[i - 1] + 1;
  if (!row) return;
  const double lo = c.pos[w.front()], hi = c.pos[w.back()];
  for (int i : w) c.pos[i] = lo + hi - c.pos[i];
  std::reverse(c.pos.begin() + w.front(), c.pos.begin() + w.back() + 1);
}
void shuffle(Cast& c, const std::vector<int>& which, unsigned seed) {
  const std::vector<int> w = chosen(c, which);
  std::mt19937 r(seed);  // its numbers are the same on every system; std::shuffle's use of them is not
  for (size_t i = w.size(); i > 1; --i) std::swap(c.cycles[w[i - 1]], c.cycles[w[r() % i]]);
}

// ---------------------------------------------------------------- reading at a place
double at(const Curve& c, double x, double none) {
  if (c.empty()) return none;
  if (x <= c.front().at) return c.front().v;
  for (size_t i = 1; i < c.size(); ++i)
    if (x < c[i].at) { const double d = c[i].at - c[i - 1].at; return c[i - 1].v + (c[i].v - c[i - 1].v) * (d > 0 ? (x - c[i - 1].at) / d : 1); }
  return c.back().v;
}
wave::Frame cycleAt(const Cast& c, double u) {
  if (c.cycles.empty()) return {std::vector<double>(kH, 0), std::vector<double>(kH, 0)};
  size_t i = 0;
  while (i + 1 < c.pos.size() && c.pos[i + 1] <= u) ++i;
  if (i + 1 >= c.pos.size() || u <= c.pos[i]) return c.cycles[i];
  const double f = (u - c.pos[i]) / std::max(c.pos[i + 1] - c.pos[i], 1e-9);
  wave::Frame o = c.cycles[i];
  const wave::Frame& n = c.cycles[i + 1];
  for (int h = 1; h < kH; ++h) { o.a[h] += (n.a[h] - o.a[h]) * f; o.b[h] += (n.b[h] - o.b[h]) * f; }
  return o;
}
wave::Cycle waveOf(const Cast& c, double u, int points) { return wave::synth(cycleAt(c, u), points); }

// ---------------------------------------------------------------- the song's record
Value write(const Cast& c) {
  std::vector<Value> pos;
  for (double p : c.pos) pos.push_back(Value::num(rounded(p, 1e6)));
  std::vector<int16_t> h;
  h.reserve(c.cycles.size() * 2 * (kH - 1));
  for (const wave::Frame& f : c.cycles) {
    double most = 1;  // a harmonic can be stronger than the wave's peak (a square); read() brings the peak back to 1
    for (int k = 1; k < kH; ++k) most = std::max({most, std::fabs(f.a[k]), std::fabs(f.b[k])});
    for (const std::vector<double>* part : {&f.a, &f.b})
      for (int k = 1; k < kH; ++k) h.push_back((int16_t)std::lround((*part)[k] / most * 32767));
  }
  fm::ObjBuilder o;
  o.set(fm::key("k"), Value::num((double)c.number));
  o.set(fm::key("name"), Value::str(c.name));
  o.set(fm::key("root"), Value::num(c.root));
  o.set(fm::key("cents"), Value::num(rounded(c.cents, 1e3)));
  o.set(fm::key("len"), Value::num(rounded(c.len, 1e6)));
  o.set(fm::key("pos"), fm::makeArr(std::move(pos)));
  o.set(fm::key("h16"), Value::str(al::dsp::packInt16(h)));
  o.set(fm::key("pc"), flat(c.pitch));
  o.set(fm::key("lc"), flat(c.level));
  if (!c.attack.empty()) {
    double most = 0;
    for (float v : c.attack) most = std::max(most, (double)std::fabs(v));
    most = most > 1 ? std::ceil(most * 1e3) / 1e3 : 1;
    std::vector<int16_t> s;
    s.reserve(c.attack.size());
    for (float v : c.attack) s.push_back((int16_t)std::lround(v / most * 32767));
    o.set(fm::key("at16"), Value::str(al::dsp::packInt16(s)));
    o.set(fm::key("atr"), Value::num(c.attackRate));
    if (most > 1) o.set(fm::key("atg"), Value::num(most));
    o.set(fm::key("ate"), Value::num(rounded(c.attackEnd, 1e6)));
    o.set(fm::key("atx"), Value::num(rounded(c.attackFade, 1e6)));
  }
  if (!c.audio.empty()) o.set(fm::key("aid"), Value::str(c.audio));
  if (c.set.isObj()) o.set(fm::key("set"), c.set);
  if (c.mix.isObj()) o.set(fm::key("mix"), c.mix);
  return o.build();
}

Cast read(const Value& v) {
  Cast c;
  c.number = (long long)number(v.get("k"));
  c.name = std::string(v.get("name").str());
  c.root = (int)std::clamp(number(v.get("root"), 60), 0., 127.);
  c.cents = number(v.get("cents"));
  c.len = std::clamp(number(v.get("len"), 1), 1e-3, 600.);
  const std::vector<int16_t> h = al::dsp::unpackInt16(std::string(v.get("h16").str()));
  const Value pos = v.get("pos");
  const size_t one = 2 * (kH - 1), n = std::min({pos.size(), h.size() / one, (size_t)kMostCycles});
  Cycles job;
  for (size_t i = 0; i < n; ++i) {
    Harm H(kH);
    for (int k = 1; k < kH; ++k) H[k] = {h[i * one + kH - 1 + k - 1] / 32767., -h[i * one + k - 1] / 32767.};
    const double top = job.peak(H);
    if (top < 1e-6) H[1] = {0, -1};  // a silent cycle: a sine
    if (std::fabs(top - 1) > 1e-3) job.toPeak(H);  // closer is only the 16 bits: left alone, a record read and written stays the same
    c.pos.push_back(std::max(c.pos.empty() ? 0. : c.pos.back(), std::clamp(number(pos.at(i)), 0., 1.)));
    c.cycles.push_back(frameOf(H));
  }
  c.pitch = curveOf(v.get("pc"));
  c.level = curveOf(v.get("lc"));
  if (v.get("at16").isStr()) {
    const double g = number(v.get("atg"), 1) / 32767;
    for (int16_t s : al::dsp::unpackInt16(std::string(v.get("at16").str()))) c.attack.push_back((float)(s * g));
    c.attackRate = std::clamp(number(v.get("atr"), 44100), 8000., 768000.);
    c.attackEnd = std::max(0., number(v.get("ate")));
    c.attackFade = std::max(0., number(v.get("atx")));
  }
  c.audio = std::string(v.get("aid").str());
  c.set = v.get("set");
  c.mix = v.get("mix");
  return c;
}
std::vector<Cast> readAll(const Value& casts) {
  std::vector<Cast> o;
  for (size_t i = 0; i < casts.size(); ++i) o.push_back(read(casts.at(i)));
  return o;
}
Value find(const Value& casts, long long n) {
  if (n < 0) return builtIn(n);
  for (size_t i = 0; n && i < casts.size(); ++i)
    if ((long long)number(casts.at(i).get("k")) == n) return casts.at(i);
  return Value();
}
bool shape(const Value& casts, long long n, sound::CastShape& out) {
  const Value r = find(casts, n);
  const Cast c = r.isObj() ? read(r) : Cast();
  if (c.cycles.empty()) return false;
  out.name = c.name;
  for (const wave::Frame& f : c.cycles) out.w.push_back(wave::synth(f, 128));
  out.pos.assign(c.pos.begin(), c.pos.end());
  for (const Point& p : c.pitch) out.pitch.push_back({(float)p.at, (float)p.v});
  for (const Point& p : c.level) out.level.push_back({(float)p.at, (float)p.v});
  out.root = c.root;
  out.attack = c.attack.empty() ? 0.f : (float)c.attackEnd;
  out.len = (float)c.len;
  return true;
}
long long newNumber(const Value& casts) { return wave::newNumber(casts); }

long long playing(const Value& inst, int osc) {
  return inst.get("preset").str() == "venom" ? (long long)number(inst.get(osc ? "bcn" : "acn")) : 0;
}
Value play(const Value& inst, long long n, int osc) { return fm::objWith(inst, fm::key(osc ? "bcn" : "acn"), Value::num((double)n)); }
Value repoint(const Value& inst, long long from, long long to) {
  Value o = inst;
  bool any = false;
  for (int osc = 0; osc < 2; ++osc)
    if (from && playing(o, osc) == from) { o = play(o, to, osc); any = true; }
  return any ? o : Value();
}

}  // namespace fn::dev::cast
