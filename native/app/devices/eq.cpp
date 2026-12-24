// Fortuan Native: the Pro EQ's graph (see eq.h).
#include "devices/eq.h"
#include "core/ui/flat.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "core/text.h"
#include "core/ui/theme.h"
#include "arrange/polyline.h"
#include "devices/pictures.h"
#include "core/safe_text.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"
#include "include/effects/SkGradientShader.h"

namespace fn::dev {
using ui::flatPage;
using ui::cornered;
using ui::withAlpha;

namespace {
constexpr double kF0 = 10, kF1 = 22000;
const double kPerE = (EqGraph::P - 1) / std::log(kF1 / kF0);  // points per e-fold of frequency
constexpr double kSineCal = 13.56;  // dB a sine reads under its peak in the reports' Blackman window (20 log10(2 / .42))

SkPaint stroke(SkColor c, float w) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(w);
  p.setStrokeJoin(SkPaint::kRound_Join);
  p.setColor(c);
  return p;
}
SkPaint fill(SkColor c) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(c);
  return p;
}
double pointHz(int i) { return kF0 * std::exp(i / kPerE); }
int pointOf(double hz) { return std::clamp((int)std::lround(std::log(std::max(kF0, hz) / kF0) * kPerE), 0, EqGraph::P - 1); }

// half the smoothing window at a point, in points: narrow in the bass, wider in the treble (Resolution)
int halfWindow(const std::string& res, int i) {
  double a = 1 / 24., b = 1 / 6.;
  if (res == "l") a = 1 / 6., b = 2 / 3.;
  else if (res == "h") a = 0, b = 1 / 12.;
  else if (res == "x") a = b = 0;
  const double perOctave = kPerE * std::log(2.0);
  return (int)std::lround((a + (b - a) * i / (EqGraph::P - 1)) * perOctave / 2);
}

std::string num(double v, int digits) {
  char b[32];
  std::snprintf(b, sizeof b, "%.*f", digits, v);
  return b;
}
}  // namespace

EqDisplay EqDisplay::of(const DeviceState& s) {
  EqDisplay d;
  auto get = [&](const char* k, std::string& to, const char* allowed) {
    auto it = s.eqs.find(k);
    if (it != s.eqs.end() && it->second.size() == 1 && std::string(allowed).find(it->second) != std::string::npos) to = it->second;
  };
  get("sp", d.speed, "smfv");
  get("res", d.res, "lmhx");
  if (auto it = s.eqs.find("pk"); it != s.eqs.end() && (it->second == "hold" || it->second == "freeze")) d.peak = it->second;
  if (auto it = s.eqs.find("tilt"); it != s.eqs.end()) d.tilt = std::clamp(std::atof(it->second.c_str()), 0.0, 6.0);
  if (auto it = s.eqs.find("rng"); it != s.eqs.end() && (it->second == "60" || it->second == "120")) d.range = std::atoi(it->second.c_str());
  if (auto it = s.eqs.find("gr"); it != s.eqs.end() && (it->second == "6" || it->second == "12" || it->second == "30")) d.gain = std::atoi(it->second.c_str());
  return d;
}

double eqScale(const DeviceState& s) {
  auto it = s.v.find("gs");
  return it == s.v.end() ? 1 : it->second / 100;
}

namespace {
// one band as it sounds: its gain scaled; a soloed band alone, as a band pass (dev_eq.h apply())
double bandDb(const DeviceState& s, int i, int solo, double hz) {
  Band b = s.bands[i];
  if (!b.on || (solo >= 0 && solo != i)) return 0;
  if (solo == i) { b.t = "bandpass"; b.q = std::max(.4, b.q); }
  b.g *= eqScale(s);
  return b.db(hz);
}
int soloOf(const DeviceState& s) {
  for (size_t i = 0; i < s.bands.size(); ++i) if (s.bands[i].on && s.bands[i].solo) return (int)i;
  return -1;
}
bool isOn(const DeviceState& s, const char* k) {
  auto it = s.s.find(k);
  return it != s.s.end() && it->second == "1";
}
}  // namespace

double eqAutoGain(const DeviceState& s) {
  if (!isOn(s, "auto")) return 0;
  const int solo = soloOf(s);
  double sum = 0;
  for (int k = 0; k < 48; ++k) {
    double d = 0;
    for (size_t i = 0; i < s.bands.size(); ++i) d += bandDb(s, (int)i, solo, 40 * std::pow(400.0, k / 47.0));
    sum += std::max(-80.0, d);
  }
  return -sum / 48;
}

std::string eqHzText(double hz) { return hz >= 1000 ? num(hz / 1000, 2) + " kHz" : num(hz, hz < 100 ? 1 : 0) + " Hz"; }
std::string eqNoteName(double hz) {
  static const char* n[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  const int m = (int)std::lround(69 + 12 * std::log2(std::max(8.0, hz) / 440));
  return std::string(n[((m % 12) + 12) % 12]) + std::to_string((int)std::floor(m / 12.0) - 1);  // A4 = 440 Hz
}
std::string eqBandText(const Band& b) {
  std::string t = std::string(bandTypeName(b.t)) + " · " + eqHzText(b.f) + " " + eqNoteName(b.f);
  if (eqHasGain(b)) t += " · " + std::string(b.g > 0 ? "+" : "") + num(b.g, 1) + " dB";
  if (eqIsPass(b)) t += " · " + std::to_string(b.sl) + " dB/oct";
  else if (b.t != "tilt") t += " · Q " + num(b.q, 2);
  if (b.dyn) t += " · dyn " + num(b.dr, 0) + " dB";
  return t;
}

// ---------------------------------------------------------------------------------------------- the spectrum's motion
void EqGraph::target(Trace& t, const std::vector<float>& db, const std::string& res, double now) {
  if (t.has) {
    const double d = now - t.at;
    const float k = (float)std::clamp(d / t.gap, 0.0, 1.0);
    if (d > .008 && d < .2) t.gap = t.gap * .8 + d * .2;
    for (int i = 0; i < P; ++i) t.from[i] += (t.to[i] - t.from[i]) * k;
  } else {
    t.from.fill(kFloor);
    t.now.fill(kFloor);
  }
  // smoothed in power
  std::array<double, P + 1> sum;
  sum[0] = 0;
  for (int i = 0; i < P; ++i) sum[i + 1] = sum[i] + std::pow(10.0, db[i] / 10);
  for (int i = 0; i < P; ++i) {
    const int w = halfWindow(res, i);
    if (!w) { t.to[i] = db[i]; continue; }
    const int a = std::max(0, i - w), b = std::min(P, i + w + 1);
    const double m = (sum[b] - sum[a]) / (b - a);
    t.to[i] = m > 1e-20 ? (float)(10 * std::log10(m)) : kFloor;
  }
  t.at = now;
  t.has = true;
}

void EqGraph::put(const std::vector<float>& post, const std::vector<float>& pre, const std::vector<float>& moves, double now) {
  if (!moves.empty()) fMoves = moves;
  if (!fInit) { fPeak.fill(kFloor); fInit = true; }
  if ((int)post.size() == P) target(fPost, post, fRes, now);
  if ((int)pre.size() == P) target(fPre, pre, fRes, now); else fPre.has = false;
  fAt = now;
}

bool EqGraph::move(Trace& t, double dt, const EqDisplay& d, bool stale, double now, bool peak) {
  double fall = 28, attack = .020;  // dB a second, seconds
  if (d.speed == "s") fall = 12, attack = .040;
  else if (d.speed == "f") fall = 60, attack = .010;
  else if (d.speed == "v") fall = 140, attack = .004;
  const float ka = (float)(1 - std::exp(-dt / attack)), down = (float)(fall * dt), k = (float)std::clamp((now - t.at) / t.gap, 0.0, 1.0);
  bool moved = false;
  for (int i = 0; i < P; ++i) {
    const float to = stale || !t.has ? kFloor : t.from[i] + (t.to[i] - t.from[i]) * k, was = t.now[i];
    float v = to > was ? was + (to - was) * (was <= kFloor + 1 ? 1 : ka) : std::max(to, was - down);
    v = std::max(v, kFloor);
    if (std::fabs(v - was) > .01f) moved = true;
    t.now[i] = v;
    if (peak) {
      if (v > fPeak[i]) fPeak[i] = v;
      else if (d.peak == "hold" && fPeak[i] > kFloor) { fPeak[i] = std::max(v, fPeak[i] - (float)(3 * dt)); moved = true; }
    }
  }
  return moved;
}

bool EqGraph::step(const DeviceState& s, double now) {
  const EqDisplay d = EqDisplay::of(s);
  fRes = d.res;
  if (!fInit) return false;
  if (fLast < 0) { fPost.now.fill(kFloor); fPre.now.fill(kFloor); }
  const double dt = fLast < 0 ? 1 : std::clamp(now - fLast, 0.0, 1.0);
  fLast = now;
  const bool peak = d.peak != "off";
  if (peak != fPeakOn) { resetPeak(); fPeakOn = peak; }
  const bool stale = !fed(now);
  if (stale) fMoves.clear();
  bool m = move(fPost, dt, d, stale, now, peak);
  m |= move(fPre, dt, d, stale || !fPre.has, now, false);
  // once it has sunk under the graph it is gone: no more frames for what nobody sees
  if (stale) {
    float top = kFloor;
    for (int i = 0; i < P; ++i) {
      const float t = (float)(d.tilt * std::log2(pointHz(i) / 1000));
      top = std::max({top, fPost.now[i] + t, fPre.now[i] + t, d.peak == "hold" ? fPeak[i] + t : kFloor});
    }
    if (top < -d.range) {
      fPost.now.fill(kFloor);
      fPre.now.fill(kFloor);
      if (d.peak == "hold") resetPeak();
      fPost.has = fPre.has = false;
      return false;
    }
  }
  return m || !stale;
}

float EqGraph::levelAt(double hz) const { return fLast < 0 ? kFloor : fPost.now[pointOf(hz)]; }
float EqGraph::peakAt(double hz) const { return fInit ? fPeak[pointOf(hz)] : kFloor; }

// ---------------------------------------------------------------------------------------------- the picture
SkPoint EqGraph::dot(const SkRect& in, const DeviceState& s, int i) const {
  const Band& b = s.bands[i];
  return {eqmap::x(in, b.f), eqmap::y(in, eqHasGain(b) ? b.g * eqScale(s) + (b.dyn ? moveOf(i) : 0) : 0, half(s))};
}

int EqGraph::hit(const SkRect& in, const DeviceState& s, SkPoint p) const {
  int best = -1;
  float bd = 13;
  for (int i = 0; i < (int)s.bands.size(); ++i) {
    const float d = SkPoint::Distance(dot(in, s, i), p);
    if (d < bd) { bd = d; best = i; }
  }
  return best;
}

void EqGraph::curves(const SkRect& in, const DeviceState& s) {
  std::string key = std::to_string((int)in.width()) + "|" + num(eqScale(s), 3);
  for (auto& b : s.bands)
    key += "|" + b.t + num(b.f, 2) + "," + num(b.g, 3) + "," + num(b.q, 3) + "," + std::to_string(b.sl) + b.pl + (b.on ? "1" : "0") + (b.solo ? "S" : "") +
           (b.dyn ? "D" + num(b.dr, 2) : "");
  if (key == fKey) return;
  fKey = key;
  const int n = std::max(2, (int)std::ceil(in.width() / 2)), solo = soloOf(s);
  fSum.assign((size_t)n, 0);
  fBand.assign(s.bands.size(), {});
  fDyn.assign(s.bands.size(), {});
  for (int i = 0; i < (int)s.bands.size(); ++i) {
    if (!s.bands[i].on || (solo >= 0 && solo != i)) continue;
    auto& v = fBand[i];
    v.resize((size_t)n);
    for (int k = 0; k < n; ++k) {
      v[k] = (float)bandDb(s, i, solo, eqmap::hz(in, in.left() + in.width() * k / (n - 1)));
      if (s.bands[i].pl != "s") fSum[k] += v[k];  // the sum is what the middle gets, as in the web app
    }
    if (s.bands[i].dyn && eqHasGain(s.bands[i]) && solo < 0) {  // where it stands when it has moved all the way
      Band away = s.bands[i];
      away.g = away.g * eqScale(s) + away.dr;
      auto& w = fDyn[i];
      w.resize((size_t)n);
      for (int k = 0; k < n; ++k) w[k] = (float)away.db(eqmap::hz(in, in.left() + in.width() * k / (n - 1)));
    }
  }
}

float EqGraph::sumY(const SkRect& in, const DeviceState& s, float x) {
  curves(in, s);
  const int n = (int)fSum.size();
  const int k = std::clamp((int)std::lround((x - in.left()) / in.width() * (n - 1)), 0, n - 1);
  const auto it = s.v.find("out");
  return eqmap::yFree(in, fSum[k] + (it == s.v.end() ? 0 : it->second), half(s));
}

const EqGraph::Peak* EqGraph::peakAt(SkPoint p) const {
  const Peak* best = nullptr;
  float bd = 11;
  for (auto& k : fPeaks) {
    const float d = SkPoint::Distance({k.x, k.y}, p);
    if (d < bd) { bd = d; best = &k; }
  }
  return best;
}

// the strongest humps of the spectrum as it is drawn (tilt included), at most four, two thirds of an octave apart
void EqGraph::findPeaks(const SkRect& in, const EqDisplay& d) {
  fPeaks.clear();
  std::array<float, P> v;
  float top = kFloor;
  for (int i = 0; i < P; ++i) { v[i] = fPost.now[i] + (float)(d.tilt * std::log2(pointHz(i) / 1000)); top = std::max(top, v[i]); }
  std::vector<int> at;
  for (int i = 4; i < P - 4; ++i) {
    const double hz = pointHz(i);
    if (hz < 25 || hz > 18000 || v[i] < top - 30 || v[i] < -d.range + 8) continue;
    bool peak = true;
    for (int k = -4; k <= 4 && peak; ++k) peak = v[i + k] <= v[i];
    if (peak && (v[i] - std::min(v[i - 4], v[i + 4])) > 1.5f) at.push_back(i);
  }
  std::sort(at.begin(), at.end(), [&](int a, int b) { return v[a] > v[b]; });
  std::vector<int> kept;
  for (int i : at) {
    bool away = true;
    for (int k : kept) away &= std::abs(k - i) >= 12;
    if (away) kept.push_back(i);
    if (kept.size() >= 4) break;
  }
  const double perOctave = kPerE * std::log(2.0);
  for (int i : kept) {
    int a = i, b = i;
    while (a > 0 && v[a] > v[i] - 3) --a;
    while (b < P - 1 && v[b] > v[i] - 3) ++b;
    const double oct = std::max(.1, (b - a) / perOctave), w = std::pow(2.0, oct);
    Peak k;
    k.hz = pointHz(i);
    k.q = std::clamp(std::sqrt(w) / (w - 1), 1.0, 10.0);
    k.x = eqmap::x(in, k.hz);
    k.y = std::clamp(in.bottom() - (v[i] + d.range) * in.height() / (d.range - 6), in.top(), in.bottom());
    fPeaks.push_back(k);
  }
}

void eqShapeIcon(SkCanvas* c, const SkRect& r, const std::string& type, SkColor col, float w) {
  Band b{type, 1000, 0.9, 12, true};
  b.sl = 24;
  if (type == "lowshelf" || type == "highpass") b.f = 260, b.q = .7;
  else if (type == "highshelf" || type == "lowpass") b.f = 3800, b.q = .7;
  else if (type == "notch") b.q = 1.2;
  else if (type == "bandpass") b.q = .8;
  else if (type == "tilt") b.g = 9;
  const bool up = type == "peaking" || type == "lowshelf" || type == "highshelf";  // these stand on the lower line
  SkPathBuilder pb;
  const int n = 18;
  for (int k = 0; k <= n; ++k) {
    const double hz = 20 * std::pow(1000.0, k / (double)n), db = std::clamp(b.db(hz), -30.0, 14.0);
    const float x = r.left() + r.width() * k / n;
    const float y = up ? r.bottom() - 1 - (float)(db / 12) * (r.height() - 2)
                       : type == "tilt" ? r.centerY() - (float)(db / 9) * (r.height() / 2 - 1)
                                        : r.top() + 1 - (float)(std::max(db, -24.0) / 24) * (r.height() - 2);
    k ? pb.lineTo(x, y) : pb.moveTo(x, y);
  }
  SkPaint p = stroke(col, w);
  p.setStrokeCap(SkPaint::kRound_Cap);
  c->drawPath(pb.detach(), p);
}

void EqGraph::draw(SkCanvas* c, const SkRect& in, const PicArgs& a) {
  const DeviceState& s = a.s;
  const EqDisplay d = EqDisplay::of(s);
  const double H = d.gain;
  curves(in, s);
  c->save();
  c->clipRect(in);
  SkFont f = a.text ? a.text->inter(400, 8.5f) : SkFont();
  auto word = [&](const std::string& t, float x, float y, SkColor col, bool bold = false) {
    if (!a.text) return 0.f;
    const SkFont g = bold ? a.text->inter(600, 9) : f;
    utf8::draw(c, t, x, y, g, fill(col));
    return utf8::width(g, t);
  };
  auto wide = [&](const std::string& t, bool bold = true) { return a.text ? utf8::width(bold ? a.text->inter(600, 9) : f, t) : 0.f; };
  const float zero = eqmap::y(in, 0, H);

  // the grid: every line of the logarithmic frequency scale, the decades stronger; decibels by the display range
  for (double dec : {10.0, 100.0, 1000.0, 10000.0})
    for (int m = 1; m <= 9; ++m) {
      const double hz = dec * m;
      if (hz <= 20 || hz >= 20000 || (lean && m != 1)) continue;
      const float x = std::round(eqmap::x(in, hz)) + .5f;
      c->drawLine(x, in.top(), x, in.bottom(), stroke(withAlpha(a.th.ink, m == 1 ? .13f : .04f), 1));
    }
  for (int hz : {50, 100, 200, 500, 1000, 2000, 5000, 10000})
    word(hz >= 1000 ? std::to_string(hz / 1000) + "k" : std::to_string(hz), eqmap::x(in, hz) + 3, in.bottom() - 3, withAlpha(a.th.ink, .38f));
  const double stepDb = H <= 6 ? 2 : H <= 12 ? 3 : H <= 24 ? 6 : 10, labelDb = stepDb * 2;
  for (double db = -std::floor((H - .01) / stepDb) * stepDb; db < H; db += stepDb) {
    const float y = std::round(eqmap::y(in, db, H)) + .5f;
    const bool named = std::fabs(std::fmod(db, labelDb)) < .01;
    c->drawLine(in.left(), y, in.right(), y, stroke(withAlpha(a.th.ink, std::fabs(db) < .01 ? .2f : named ? .08f : .04f), 1));
    if (named && std::fabs(db) > .01) word((db > 0 ? "+" : "") + std::to_string((int)db), in.left() + 2, y - 2, withAlpha(0xffffd27a, .55f));
  }

  // the spectrum: before the EQ as a grey shape, after it as a line over a light fill, then the peak line
  auto an = s.s.find("an");
  const std::string mode = an == s.s.end() ? "post" : an->second;
  fShows = false;
  auto specY = [&](float v, double hz) {
    return std::clamp(in.bottom() - (float)(v + d.tilt * std::log2(hz / 1000) + d.range) * in.height() / (d.range - 6), in.top(), in.bottom());
  };
  if (mode != "off" && fLast >= 0) {
    // Every curve here is a band of triangles and every shape under one a fan to the bottom line (arrange/polyline.h),
    // not a path: with sound running this picture is drawn 30 times a second, and its stroked and filled paths were most
    // of what the picture cost the UI thread (benchmark B1, 24 Dec 2026).
    auto points = [&](const Curve& v) {
      std::vector<SkPoint> o;
      bool over = false;
      for (int i = 0; i < P; ++i) {
        const double hz = pointHz(i);
        if (hz < 19 || hz > 20600) continue;
        const float x = in.left() + in.width() * (float)(std::log(hz / 20) / std::log(1000.0));
        const float y = specY(v[i], hz);
        if (y < in.bottom() - .5f) over = true;
        o.push_back({x, y});
      }
      return std::make_pair(std::move(o), over);
    };
    // the outline of the shape: the curve, down to the bottom line at both ends and along it
    auto outline = [&](std::vector<SkPoint> o) {
      if (o.empty()) return o;
      const float x0 = o.front().x(), x1 = o.back().x();
      o.insert(o.begin(), {x0, in.bottom()});
      o.push_back({x1, in.bottom()});
      o.push_back({x0, in.bottom()});
      return o;
    };
    const bool both = mode == "prepost";
    if (both) {
      auto [p, over] = points(fPre.now);
      if (over) {
        fShows = true;
        ui::areaUnder(c, p.data(), p.size(), in.bottom(), [](float) { return (SkColor)flatPage(0x33969baa); });
        ui::polyline(c, outline(p), .5f, flatPage(0x52bec3d2));
      }
    }
    auto [p, over] = points(fPost.now);
    if (over) {
      fShows = true;
      const SkColor top = SkColorSetARGB(both ? 71 : 120, 76, 201, 240), low = SkColorSetARGB(14, 76, 141, 255);
      auto mix = [&](float y) {  // the up-down gradient of before, from the picture's top to its bottom
        const float t = std::clamp((y - in.top()) / std::max(1.f, in.height()), 0.f, 1.f);
        auto m = [t](U8CPU a, U8CPU b) { return (U8CPU)std::lround(a + (b - (float)a) * t); };
        return SkColorSetARGB(m(SkColorGetA(top), SkColorGetA(low)), m(SkColorGetR(top), SkColorGetR(low)), m(SkColorGetG(top), SkColorGetG(low)), m(SkColorGetB(top), SkColorGetB(low)));
      };
      ui::areaUnder(c, p.data(), p.size(), in.bottom(), mix);
      ui::polyline(c, outline(p), 1.1f, 0xd296d7ff);
    }
    if (fPeakOn) {
      auto [k, up] = points(fPeak);
      if (up) { fShows = true; ui::polyline(c, k, .8f, 0xbfffd68c); }
    }
  }

  // every band as a shape in its own colour between its curve and the middle line; the ones in hand stronger
  const int n = (int)fSum.size();
  auto xOf = [&](int k) { return in.left() + in.width() * k / (n - 1); };
  auto line = [&](const std::vector<float>& v, float add) {
    std::vector<SkPoint> o((size_t)std::max(n, 0));
    for (int k = 0; k < n; ++k) o[(size_t)k] = {xOf(k), eqmap::yFree(in, v[k] + add, H)};
    return o;
  };
  for (int pass = 0; pass < 2; ++pass)  // the ones in hand over the others
    for (int i = 0; i < (int)fBand.size(); ++i) {
      const bool hot = sel.count(i) || hover == i;
      if (fBand[i].empty() || hot != (pass == 1)) continue;
      const SkColor col = eqmap::bandColor(i);
      const std::vector<SkPoint> curve = line(fBand[i], 0);
      if (hot || !lean) ui::areaUnder(c, curve.data(), curve.size(), zero, [&](float) { return withAlpha(col, hot ? .26f : .1f); });
      ui::polyline(c, curve, hot ? 1.5f : 1, withAlpha(col, hot ? .95f : .45f));
      if (!fDyn[i].empty()) {  // a reacting band: where it goes, dashed
        SkPaint away = stroke(withAlpha(col, hot ? .8f : .45f), 1);
        const float dash[2] = {3, 3};
        away.setPathEffect(SkDashPathEffect::Make(dash, 0));
        SkPathBuilder pb;
        const std::vector<SkPoint> dyn = line(fDyn[i], 0);
        for (size_t k = 0; k < dyn.size(); ++k) k ? pb.lineTo(dyn[k]) : pb.moveTo(dyn[k]);
        c->drawPath(pb.detach(), away);
      }
    }
  // the sum with the output gain: what the sound gets
  const float out = (float)(s.get(a.d, "out"));
  {
    const std::vector<SkPoint> sum = line(fSum, out);
    if (!lean) {
      // light at the picture's top and bottom, nearly none at the middle line
      auto glow = [&](float y) {
        const float span = y < zero ? zero - in.top() : in.bottom() - zero;
        const float t = std::clamp(std::fabs(y - zero) / std::max(1.f, span), 0.f, 1.f);
        return withAlpha(0xffffd27a, .01f + .13f * t);
      };
      ui::areaUnder(c, sum.data(), sum.size(), zero, glow);
      if (!ui::flatLook()) ui::polyline(c, sum, 5, withAlpha(0xffffd27a, .2f));
    }
    ui::polyline(c, sum, 2, 0xffffd27a);
  }

  // the dots: the range of a reacting band, off = hollow, M / S and the solo mark beside them
  const int solo = soloOf(s);
  for (int i = 0; i < (int)s.bands.size(); ++i) {
    const Band& b = s.bands[i];
    const SkColor col = eqmap::bandColor(i);
    const SkPoint p = dot(in, s, i);
    const bool picked = sel.count(i) > 0, hot = picked || hover == i;
    const float rad = hot ? 7.5f : 6.5f;
    if (b.dyn && eqHasGain(b)) {
      const float y0 = eqmap::y(in, b.g * eqScale(s), H), y1 = eqmap::y(in, b.g * eqScale(s) + b.dr, H);
      c->drawRect(SkRect::MakeLTRB(p.x() - 2, std::min(y0, y1), p.x() + 2, std::max(y0, y1)), fill(withAlpha(col, .4f)));
      c->drawCircle(p.x(), y0, 6.5f, stroke(col, 1));
      c->drawLine(p.x() - 5, y1, p.x() + 5, y1, stroke(col, 1.5f));
    }
    if (hot && b.on) c->drawCircle(p, rad + 5, fill(withAlpha(col, .22f)));
    c->drawCircle(p, rad, fill(b.on ? (solo >= 0 && solo != i ? withAlpha(col, .33f) : col) : flatPage(SkColorSetARGB(216, 10, 10, 14))));
    SkPaint edge = stroke(b.on ? withAlpha(SK_ColorBLACK, .6f) : col, 1.3f);
    if (!b.on) { const float dash[2] = {2, 2}; edge.setPathEffect(SkDashPathEffect::Make(dash, 0)); }
    c->drawCircle(p, rad, edge);
    if (picked) c->drawCircle(p, rad + 1.7f, stroke(SK_ColorWHITE, 1.2f));
    const std::string t = std::to_string(i + 1);
    word(t, p.x() - wide(t) / 2, p.y() + 3.2f, b.on ? flatPage(0xff0b0b0f) : col, true);
    if (b.pl != "st") word(b.pl == "m" ? "M" : "S", p.x() + 10, p.y() - 6, SK_ColorWHITE, true);
    if (b.solo) word("solo", p.x() - 28, p.y() - 6, 0xfff5c84c, true);
  }
  if (box) {
    c->drawRect(*box, fill(SkColorSetARGB(31, 120, 170, 255)));
    c->drawRect(*box, stroke(SkColorSetARGB(230, 150, 190, 255), 1));
  }

  auto label = [&](const std::string& t, float x, float y, SkColor edge) {
    const float w = wide(t) + 12;
    const SkRRect r = cornered(SkRect::MakeXYWH(std::clamp(x, in.left() + 2, std::max(in.left() + 2, in.right() - w - 2)), y, w, 15), 4);
    c->drawRRect(r, fill(flatPage(SkColorSetARGB(224, 8, 9, 12))));
    if (edge) c->drawRRect(r, stroke(edge, 1));
    word(t, r.rect().left() + 6, y + 10.8f, flatPage(0xffeef0f4), true);
  };
  const bool free = hoverX >= 0 && hover < 0 && !box && !held;

  // the spectrum's humps under the pointer: a mark and its frequency; a drag from a mark makes a band there
  if (free && fShows && grab) {
    if (fLast - fPeaksAt > .5 || fLast < fPeaksAt) { findPeaks(in, d); fPeaksAt = fLast; }
    // every hump gets a mark; the one nearest to the pointer says its frequency
    const Peak* closest = nullptr;
    for (auto& k : fPeaks) if (std::fabs(k.x - hoverX) < 70 && (!closest || std::fabs(k.x - hoverX) < std::fabs(closest->x - hoverX))) closest = &k;
    for (auto& k : fPeaks) {
      const bool at = ghost && std::fabs(ghost->x() - k.x) < .5f && std::fabs(ghost->y() - k.y) < .5f;
      c->drawCircle(k.x, k.y, at ? 5 : 3.5f, fill(flatPage(SkColorSetARGB(230, 8, 9, 12))));
      c->drawCircle(k.x, k.y, at ? 5 : 3.5f, stroke(SK_ColorWHITE, 1.2f));
      if (&k != closest) continue;
      const std::string t = eqHzText(k.hz) + " " + eqNoteName(k.hz) + (at ? " \xC2\xB7 drag to make a band" : "");
      label(t, k.x - wide(t) / 2 - 6, k.y < in.top() + 24 ? k.y + 8 : k.y - 22, at ? SK_ColorWHITE : 0);
    }
  } else if (!free) {
    fPeaks.clear();
    fPeaksAt = -1e9;
  }
  // on the curve: a new band waits under the pointer
  if (free && ghost && !peakAt(*ghost)) {
    c->drawCircle(*ghost, 6.5f, fill(flatPage(SkColorSetARGB(200, 8, 9, 12))));
    c->drawCircle(*ghost, 6.5f, stroke(0xffffd27a, 1.3f));
    c->drawLine(ghost->x() - 3, ghost->y(), ghost->x() + 3, ghost->y(), stroke(0xffffd27a, 1.3f));
    c->drawLine(ghost->x(), ghost->y() - 3, ghost->x(), ghost->y() + 3, stroke(0xffffd27a, 1.3f));
  }

  // the read-out: the band under the pointer or in the hand, beside its dot
  const int show = hover >= 0 ? hover : held && sel.size() == 1 ? *sel.begin() : -1;
  if (readout && show >= 0 && show < (int)s.bands.size()) {
    const SkPoint p = dot(in, s, show);
    const std::string t = eqBandText(s.bands[show]);
    label(t, p.x() - wide(t) / 2 - 6, p.y() < in.top() + 30 ? p.y() + 13 : p.y() - 28, eqmap::bandColor(show));
  }
  if (free) {
    const double hz = eqmap::hz(in, hoverX);
    const std::string t = eqHzText(hz) + " \xC2\xB7 " + eqNoteName(hz);
    c->drawLine(hoverX, in.top(), hoverX, in.bottom(), stroke(withAlpha(a.th.ink, .1f), 1));
    word(t, hoverX + 8 + wide(t, false) > in.right() ? hoverX - 8 - wide(t, false) : hoverX + 8, in.top() + 10, withAlpha(a.th.ink, .65f));
  }
  if (isOn(s, "auto")) {
    const double g = eqAutoGain(s);
    word("auto gain " + std::string(g > 0 ? "+" : "") + num(g, 1) + " dB", in.left() + 4, in.bottom() - 14, 0xff3ecf8e, true);
  }
  c->restore();
}

}  // namespace fn::dev
