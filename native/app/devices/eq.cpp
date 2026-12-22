// Fortuan Native: the Pro EQ's graph (see eq.h).
#include "devices/eq.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "core/text.h"
#include "core/ui/theme.h"
#include "devices/pictures.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"
#include "include/effects/SkGradientShader.h"

namespace fn::dev {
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
  return {eqmap::x(in, b.f), eqmap::y(in, eqHasGain(b) ? b.g * eqScale(s) + (b.dyn ? moveOf(i) : 0) : 0)};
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
  for (auto& b : s.bands) key += "|" + b.t + num(b.f, 2) + "," + num(b.g, 3) + "," + num(b.q, 3) + "," + std::to_string(b.sl) + b.pl + (b.on ? "1" : "0") + (b.solo ? "S" : "");
  if (key == fKey) return;
  fKey = key;
  const int n = std::max(2, (int)std::ceil(in.width() / 2)), solo = soloOf(s);
  fSum.assign((size_t)n, 0);
  fBand.assign(s.bands.size(), {});
  for (int i = 0; i < (int)s.bands.size(); ++i) {
    if (!s.bands[i].on || (solo >= 0 && solo != i)) continue;
    auto& v = fBand[i];
    v.resize((size_t)n);
    for (int k = 0; k < n; ++k) {
      v[k] = (float)bandDb(s, i, solo, eqmap::hz(in, in.left() + in.width() * k / (n - 1)));
      if (s.bands[i].pl != "s") fSum[k] += v[k];  // the sum is what the middle gets, as in the web app
    }
  }
}

void EqGraph::draw(SkCanvas* c, const SkRect& in, const PicArgs& a) {
  const DeviceState& s = a.s;
  const EqDisplay d = EqDisplay::of(s);
  curves(in, s);
  c->save();
  c->clipRect(in);
  // the grid: frequencies and decibels, the numbers on the left in the gain's colour
  SkFont f = a.text ? a.text->inter(400, 8.5f) : SkFont();
  auto word = [&](const std::string& t, float x, float y, SkColor col, bool bold = false) {
    if (!a.text) return 0.f;
    const SkFont g = bold ? a.text->inter(600, 9) : f;
    c->drawSimpleText(t.data(), t.size(), SkTextEncoding::kUTF8, x, y, g, fill(col));
    return g.measureText(t.data(), t.size(), SkTextEncoding::kUTF8);
  };
  auto wide = [&](const std::string& t) { return a.text ? a.text->inter(600, 9).measureText(t.data(), t.size(), SkTextEncoding::kUTF8) : 0.f; };
  for (int hz : {50, 100, 200, 500, 1000, 2000, 5000, 10000}) {
    const float x = eqmap::x(in, hz);
    const bool major = hz == 100 || hz == 1000 || hz == 10000;
    c->drawLine(x, in.top(), x, in.bottom(), stroke(withAlpha(a.th.ink, major ? .13f : .06f), 1));
    word(hz >= 1000 ? std::to_string(hz / 1000) + "k" : std::to_string(hz), x + 3, in.bottom() - 3, withAlpha(a.th.ink, .35f));
  }
  for (int db : {-18, -12, -6, 0, 6, 12, 18}) {
    const float y = eqmap::y(in, db);
    c->drawLine(in.left(), y, in.right(), y, stroke(withAlpha(a.th.ink, db ? .06f : .16f), 1));
    if (db % 12 == 0) word((db > 0 ? "+" : "") + std::to_string(db), in.left() + 2, y - 2, withAlpha(a.th.ink, .35f));
  }

  // the spectrum: before the EQ as a grey shape, after it as a line over a light fill, then the peak line
  auto an = s.s.find("an");
  const std::string mode = an == s.s.end() ? "post" : an->second;
  fShows = false;
  if (mode != "off" && fLast >= 0) {
    auto path = [&](const Curve& v, bool close) {
      SkPathBuilder pb;
      bool first = true, over = false;
      float last = in.left();
      for (int i = 0; i < P; ++i) {
        const double hz = pointHz(i);
        if (hz < 19 || hz > 20600) continue;
        const float x = in.left() + in.width() * (float)(std::log(hz / 20) / std::log(1000.0));
        const float y = std::clamp(in.bottom() - (float)(v[i] + d.tilt * std::log2(hz / 1000) + d.range) * in.height() / (d.range - 6), in.top(), in.bottom());
        if (y < in.bottom() - .5f) over = true;
        if (first) { if (close) { pb.moveTo(x, in.bottom()); pb.lineTo(x, y); } else pb.moveTo(x, y); first = false; }
        else pb.lineTo(x, y);
        last = x;
      }
      if (close) { pb.lineTo(last, in.bottom()); pb.close(); }
      return std::make_pair(pb.detach(), over);
    };
    const bool both = mode == "prepost";
    if (both) {
      auto [p, over] = path(fPre.now, true);
      if (over) { fShows = true; c->drawPath(p, fill(0x33969baa)); c->drawPath(p, stroke(0x52bec3d2, .5f)); }
    }
    auto [p, over] = path(fPost.now, true);
    if (over) {
      fShows = true;
      const SkPoint at[2] = {{0, in.top()}, {0, in.bottom()}};
      const SkColor cs[2] = {SkColorSetARGB(both ? 71 : 140, 76, 201, 240), SkColorSetARGB(20, 76, 141, 255)};
      SkPaint g;
      g.setAntiAlias(true);
      g.setShader(SkGradientShader::MakeLinear(at, cs, nullptr, 2, SkTileMode::kClamp));
      c->drawPath(p, g);
      c->drawPath(p, stroke(0xe696d7ff, 1.2f));
    }
    if (fPeakOn) {
      auto [k, up] = path(fPeak, false);
      if (up) { fShows = true; c->drawPath(k, stroke(0xbfffd68c, .8f)); }
    }
  }

  // every band's own curve, the ones in hand stronger and filled
  const int n = (int)fSum.size();
  auto xOf = [&](int k) { return in.left() + in.width() * k / (n - 1); };
  for (int i = 0; i < (int)fBand.size(); ++i) {
    if (fBand[i].empty()) continue;
    const bool hot = sel.count(i) || hover == i;
    const SkColor col = eqmap::bandColor(i);
    SkPathBuilder pb;
    for (int k = 0; k < n; ++k) k ? pb.lineTo(xOf(k), eqmap::yFree(in, fBand[i][k])) : pb.moveTo(xOf(k), eqmap::yFree(in, fBand[i][k]));
    c->drawPath(pb.snapshot(), stroke(withAlpha(col, hot ? .93f : .4f), hot ? 1.4f : 1));
    if (hot) {
      pb.lineTo(in.right(), eqmap::y(in, 0));
      pb.lineTo(in.left(), eqmap::y(in, 0));
      pb.close();
      c->drawPath(pb.detach(), fill(withAlpha(col, .17f)));
    }
  }
  // the sum with the output gain
  const float out = (float)(s.get(a.d, "out"));
  SkPathBuilder pb;
  for (int k = 0; k < n; ++k) k ? pb.lineTo(xOf(k), eqmap::yFree(in, fSum[k] + out)) : pb.moveTo(xOf(k), eqmap::yFree(in, fSum[k] + out));
  const SkPath sum = pb.detach();
  c->drawPath(sum, stroke(withAlpha(0xffffd27a, .22f), 5));
  c->drawPath(sum, stroke(0xffffd27a, 2));

  // the dots: the range of a reacting band, off = hollow, M / S and the solo mark beside them
  const int solo = soloOf(s);
  for (int i = 0; i < (int)s.bands.size(); ++i) {
    const Band& b = s.bands[i];
    const SkColor col = eqmap::bandColor(i);
    const SkPoint p = dot(in, s, i);
    if (b.dyn && eqHasGain(b)) {
      const float y0 = eqmap::y(in, b.g * eqScale(s)), y1 = eqmap::y(in, b.g * eqScale(s) + b.dr);
      c->drawRect(SkRect::MakeLTRB(p.x() - 2, std::min(y0, y1), p.x() + 2, std::max(y0, y1)), fill(withAlpha(col, .4f)));
      c->drawCircle(p.x(), y0, 6.5f, stroke(col, 1));
      c->drawLine(p.x() - 5, y1, p.x() + 5, y1, stroke(col, 1.5f));
    }
    c->drawCircle(p, 6.5f, fill(b.on ? (solo >= 0 && solo != i ? withAlpha(col, .33f) : col) : SkColorSetARGB(216, 10, 10, 14)));
    SkPaint edge = stroke(b.on ? withAlpha(SK_ColorBLACK, .6f) : col, 1.3f);
    if (!b.on) { const float dash[2] = {2, 2}; edge.setPathEffect(SkDashPathEffect::Make(dash, 0)); }
    c->drawCircle(p, 6.5f, edge);
    if (sel.count(i)) c->drawCircle(p, 8.2f, stroke(SK_ColorWHITE, 1.2f));
    const std::string t = std::to_string(i + 1);
    word(t, p.x() - wide(t) / 2, p.y() + 3.2f, b.on ? 0xff0b0b0f : col, true);
    if (b.pl != "st") word(b.pl == "m" ? "M" : "S", p.x() + 9, p.y() - 6, SK_ColorWHITE, true);
    if (b.solo) word("solo", p.x() - 26, p.y() - 6, 0xfff5c84c, true);
  }
  if (box) {
    c->drawRect(*box, fill(SkColorSetARGB(31, 120, 170, 255)));
    c->drawRect(*box, stroke(SkColorSetARGB(230, 150, 190, 255), 1));
  }

  // the read-out: the band in hand, or what the spectrum holds under the pointer
  auto label = [&](const std::string& t, float x, float y, SkColor edge) {
    const float w = wide(t) + 12;
    const SkRRect r = SkRRect::MakeRectXY(SkRect::MakeXYWH(std::clamp(x, in.left() + 2, std::max(in.left() + 2, in.right() - w - 2)), y, w, 15), 4, 4);
    c->drawRRect(r, fill(SkColorSetARGB(216, 8, 9, 12)));
    if (edge) c->drawRRect(r, stroke(edge, 1));
    word(t, r.rect().left() + 6, y + 10.8f, 0xffeef0f4, true);
  };
  const int show = hover >= 0 ? hover : sel.size() == 1 ? *sel.begin() : -1;
  if (show >= 0 && show < (int)s.bands.size()) label(eqBandText(s.bands[show]), in.right(), in.top() + 2, eqmap::bandColor(show));
  if (hoverX >= 0 && hover < 0 && !box) {
    const double hz = eqmap::hz(in, hoverX);
    int k = -1;
    float best = -1e9f;
    if (fShows)
      for (int i = std::max(1, pointOf(hz) - 5); i <= std::min(P - 2, pointOf(hz) + 5); ++i) {
        const float v = fPost.now[i] + (float)(d.tilt * std::log2(pointHz(i) / 1000));
        if (v > best) { best = v; k = i; }
      }
    if (k >= 0 && fPost.now[k] > -d.range - 12) {
      const float x = eqmap::x(in, pointHz(k)), y = std::clamp(in.bottom() - (best + d.range) * in.height() / (d.range - 6), in.top(), in.bottom());
      c->drawCircle(x, y, 2.5f, fill(0xffffd27a));
      const std::string t = eqHzText(pointHz(k)) + " · " + eqNoteName(pointHz(k)) + " · " + num(fPost.now[k] + kSineCal, 1) + " dBFS";
      label(t, x - wide(t) / 2 - 6, std::max(in.top() + 19, y - 22), 0);
    } else {
      word(eqHzText(hz) + " · " + eqNoteName(hz), std::min(hoverX + 8, in.right() - 90), in.bottom() - 14, withAlpha(a.th.ink, .6f));
    }
  }
  if (isOn(s, "auto")) {
    const double g = eqAutoGain(s);
    word("auto gain " + std::string(g > 0 ? "+" : "") + num(g, 1) + " dB", in.left() + 4, in.bottom() - 14, 0xff3ecf8e, true);
  }
  c->restore();
}

}  // namespace fn::dev
