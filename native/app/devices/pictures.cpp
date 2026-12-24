// Fortuan Native (task NUI stage 9): device pictures per family (see pictures.h).
#include "devices/pictures.h"

#include "devices/duck.h"
#include "devices/emblems.h"
#include "devices/plug_pics.h"
#include "devices/plug_face.h"
#include "devices/eq.h"

#include "core/text.h"
#include "modules/skparagraph/include/Paragraph.h"

#include <algorithm>
#include <cmath>
#include <functional>

#include "core/ui/theme.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPath.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkGradientShader.h"

namespace fn::dev {
using ui::mix;
using ui::withAlpha;

namespace {
constexpr float kPi = 3.14159265f;

struct P {  // value reader: first key that exists, as 0..1 or as the real value
  const DeviceDef& d;
  const DeviceState& s;
  const ParamDef* find(std::initializer_list<const char*> ks) const {
    for (auto* k : ks)
      if (auto* p = d.param(k)) return p;
    return nullptr;
  }
  float n(std::initializer_list<const char*> ks, float dflt = 0.5f) const {
    auto* p = find(ks);
    return p ? (float)p->toNorm(s.get(d, p->k)) : dflt;
  }
  float v(std::initializer_list<const char*> ks, float dflt) const {
    auto* p = find(ks);
    return p ? (float)s.get(d, p->k) : dflt;
  }
  // a stable 0..1 from the device's values (so pictures of devices without a known key still move)
  float any(int i) const {
    int n = 0;
    for (auto& p : d.params)
      if (n++ == i) return (float)p.toNorm(s.get(d, p.k));
    return 0.5f;
  }
};

SkPaint stroke(SkColor c, float w) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(w);
  p.setStrokeCap(SkPaint::kRound_Cap);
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
// a curve y(t), t 0..1 across the box, y 0..1 bottom to top; stroke + soft fill under it
void curve(SkCanvas* c, const SkRect& b, SkColor col, int n, const std::function<float(float)>& f, bool under = true,
           float w = 1.6f) {
  SkPathBuilder pb;
  for (int i = 0; i <= n; ++i) {
    float t = i / (float)n, y = std::clamp(f(t), -0.05f, 1.05f);
    float X = b.left() + t * b.width(), Y = b.bottom() - y * b.height();
    if (i == 0) pb.moveTo(X, Y); else pb.lineTo(X, Y);
  }
  SkPath line = pb.snapshot();
  if (under) {
    pb.lineTo(b.right(), b.bottom());
    pb.lineTo(b.left(), b.bottom());
    pb.close();
    SkPoint pts[2] = {{0, b.top()}, {0, b.bottom()}};
    SkColor cs[2] = {withAlpha(col, 0.32f), withAlpha(col, 0.02f)};
    SkPaint p;
    p.setAntiAlias(true);
    if (ui::flatLook()) p.setColor(ui::flatRun(cs[0], cs[1]));
    else p.setShader(SkGradientShader::MakeLinear(pts, cs, nullptr, 2, SkTileMode::kClamp));
    c->drawPath(pb.detach(), p);
  }
  c->drawPath(line, stroke(col, w));
}
void grid(SkCanvas* c, const SkRect& b, const ui::Theme& th, int nx, int ny) {
  SkPaint g = stroke(withAlpha(th.ink, 0.07f), 1);
  for (int i = 1; i < nx; ++i) {
    float x = b.left() + b.width() * i / nx;
    c->drawLine(x, b.top(), x, b.bottom(), g);
  }
  for (int i = 1; i < ny; ++i) {
    float y = b.top() + b.height() * i / ny;
    c->drawLine(b.left(), y, b.right(), y, g);
  }
}
float hash(int i) {
  uint32_t x = (uint32_t)i * 2654435761u;
  x ^= x >> 15;
  x *= 2246822519u;
  x ^= x >> 13;
  return (x & 0xffff) / 65535.f;
}
int seedOf(const std::string& s) {
  int h = 7;
  for (char ch : s) h = h * 31 + (unsigned char)ch;
  return h & 0x7fffffff;
}

// ------------------------------------------------------------------------------------------------- families
void dynamics(SkCanvas* c, const SkRect& b, const PicArgs& a, const P& p) {
  const auto& t = a.d.type;
  if (a.duck) { a.duck->draw(c, a.r, a, 28); return; }  // (room for the twin button at the right)
  if (t == "side" || t == "duck") {  // the pump: level over one beat
    float depth = p.n({"depth", "amt"}, 0.7f), shape = p.n({"shape", "rl", "cv"}, 0.5f);
    curve(c, b, a.col, 96, [&](float x) {
      float ph = std::fmod(x * 2, 1.f);
      float r = std::pow(std::min(1.f, ph / (0.15f + shape * 0.7f)), 0.6f);
      return 0.9f - depth * 0.8f * (1 - r);
    });
    return;
  }
  // transfer curve: in dB (x) -> out dB (y), -60..0
  float thr = p.v({"threshold", "thr", "th", "t1", "ceil"}, -18);
  if (const ParamDef* q = p.find({"threshold", "thr", "th", "t1"}); q && q->lo >= 0) thr = -60 + 60 * (float)q->toNorm(thr);
  float ratio = std::max(1.f, p.v({"ratio", "r1"}, t == "limit" || t == "clip" ? 40.f : 4.f));
  float knee = p.v({"knee"}, 3);
  if (t == "gate") ratio = 1 / std::max(0.05f, 1 - p.n({"floor"}, 0.8f));
  bool expand = t == "gate";
  // diagonal guide
  c->drawLine(b.left(), b.bottom(), b.right(), b.top(), stroke(withAlpha(a.th.ink, 0.12f), 1));
  curve(c, b, a.col, 120, [&](float x) {
    float in = -60 + 60 * x, out;
    if (expand) out = in >= thr ? in : thr + (in - thr) * ratio;
    else {
      float o = in - thr;
      if (2 * o < -knee) out = in;
      else if (2 * std::fabs(o) <= knee && knee > 0) out = in + (1 / ratio - 1) * (o + knee / 2) * (o + knee / 2) / (2 * knee);
      else out = thr + o / ratio;
    }
    return (out + 60) / 60;
  });
  float tx = b.left() + b.width() * (thr + 60) / 60;
  c->drawLine(tx, b.top(), tx, b.bottom(), stroke(withAlpha(a.col, 0.35f), 1));
}

float biquadMag(float f, float f0, float q, int kind) {  // rough analog magnitudes, kind 0 LP 1 HP 2 BP 3 peak
  float w = f / f0, w2 = w * w;
  float den = std::sqrt((1 - w2) * (1 - w2) + (w / q) * (w / q));
  if (kind == 0) return 1 / den;
  if (kind == 1) return w2 / den;
  if (kind == 2) return (w / q) / den;
  return 1;
}
void eq(SkCanvas* c, const SkRect& b, const PicArgs& a, const P& p) {
  if (a.eq) return a.eq->draw(c, b, a);
  grid(c, b, a.th, 6, 4);
  const auto& t = a.d.type;
  float f0 = p.v({"freq", "cutoff"}, 1000), q = std::max(0.2f, p.v({"q", "res"}, 1));
  if (const ParamDef* r = p.find({"res"}); r && r->hi > 2 && r->unit == "%") q = 0.5f + 12 * (float)r->toNorm(p.v({"res"}, 0));
  int kind = 0;
  if (t == "comb") {
    float fb = p.n({"fb"}, 0.6f), damp = p.n({"damp"}, 0.3f);
    curve(c, b, a.col, 220, [&](float x) {
      float f = 20 * std::pow(1000.f, x);
      float ph = 2 * kPi * f / std::max(20.f, f0);
      float m = 1 / std::sqrt(1 + fb * fb - 2 * fb * std::cos(ph));
      return 0.15f + 0.7f * std::min(1.f, m / (1 / (1 - fb * 0.98f))) * (1 - damp * x * 0.7f);
    });
    return;
  }
  if (t == "eq") {  // Pro EQ: the sum of its bands, a dot per band in its colour
    const auto& B = a.s.bands;
    curve(c, b, a.col, 200, [&](float x) {
      double hz = eqmap::hz(b, b.left() + x * b.width()), d = 0;
      for (auto& q : B) d += q.db(hz);
      return 0.5f + (float)d / 48;
    }, true, 1.8f);
    c->drawLine(b.left(), b.centerY(), b.right(), b.centerY(), stroke(withAlpha(a.th.ink, 0.15f), 1));
    if (!a.thumb)
      for (int i = 0; i < (int)B.size(); ++i) {
        auto& q = B[i];
        bool cut = q.t == "highpass" || q.t == "lowpass" || q.t == "notch" || q.t == "bandpass";
        float X = eqmap::x(b, q.f), Y = cut ? b.centerY() : eqmap::y(b, q.g);
        SkColor bc = eqmap::bandColor(i);
        c->drawCircle(X, Y, 5.5f, fill(q.on ? bc : withAlpha(bc, 0.25f)));
        c->drawCircle(X, Y, 5.5f, stroke(withAlpha(SK_ColorBLACK, 0.6f), 1));
      }
    return;
  }
  curve(c, b, a.col, 160, [&](float x) {
    float f = 20 * std::pow(1000.f, x);
    float m = biquadMag(f, std::max(20.f, f0), q, kind);
    float db = 20 * std::log10(std::max(1e-4f, m));
    return 0.62f + db / 48;
  });
  float fx = b.left() + b.width() * std::log(std::max(20.f, f0) / 20) / std::log(1000.f);
  c->drawCircle(fx, b.top() + b.height() * 0.38f, 4, fill(a.col));
}

void delay(SkCanvas* c, const SkRect& b, const PicArgs& a, const P& p) {
  grid(c, b, a.th, 8, 1);
  float time = p.n({"time", "timeR", "ms", "stop"}, 0.3f), fb = p.n({"feedback", "fb", "rep", "decay", "bounce"}, 0.45f);
  float mix = p.n({"mix", "blend"}, 0.4f);
  float gap = 0.06f + time * 0.22f;
  bool bounce = a.d.type == "bdelay";
  float x = 0.04f, h = 0.92f;
  int i = 0;
  c->drawRect(SkRect::MakeXYWH(b.left() + b.width() * x - 1.5f, b.bottom() - b.height() * 0.95f, 3, b.height() * 0.95f),
              fill(withAlpha(a.th.ink, 0.7f)));
  h *= 0.35f + mix * 0.6f;
  while ((x += gap) < 0.98f && h > 0.02f && i < 40) {
    float hh = h * b.height();
    c->drawRect(SkRect::MakeXYWH(b.left() + b.width() * x - 2, b.bottom() - hh, 4, hh), fill(withAlpha(a.col, 0.35f + 0.6f * h)));
    h *= 0.25f + fb * 0.72f;
    if (bounce) gap *= 0.8f;
    ++i;
  }
}

void space(SkCanvas* c, const SkRect& b, const PicArgs& a, const P& p) {
  const auto& t = a.d.type;
  if (t == "bhole") {  // the black hole: a disc with a lit ring, size by mass
    float mass = p.n({"mass"}, 0.5f), hor = p.n({"hor", "edge"}, 0.5f), spin = p.n({"spin"}, 0.3f);
    SkPoint m{b.centerX(), b.centerY()};
    float R = std::min(b.width(), b.height()) * (0.18f + 0.22f * mass);
    for (int i = 0; i < 5; ++i) {
      SkRect o = SkRect::MakeXYWH(m.x() - R * (2.1f + i * 0.25f), m.y() - R * (0.5f + i * 0.08f) * (0.6f + spin), R * (4.2f + i * 0.5f),
                                  R * (1.f + i * 0.16f) * (0.6f + spin));
      c->drawOval(o, stroke(withAlpha(a.col, 0.5f - i * 0.08f), 1.4f));
    }
    SkColor cs[3] = {SK_ColorBLACK, SK_ColorBLACK, withAlpha(a.col, 0.0f)};
    float pos[3] = {0, 0.72f + 0.2f * hor, 1};
    SkPaint d;
    d.setAntiAlias(true);
    if (ui::flatLook()) d.setColor(SK_ColorBLACK);
    else d.setShader(SkGradientShader::MakeRadial(m, R * 1.25f, cs, pos, 3, SkTileMode::kClamp));
    c->drawCircle(m, R * (ui::flatLook() ? 1.f : 1.25f), d);
    c->drawCircle(m, R, stroke(withAlpha(mix(a.col, SK_ColorWHITE, 0.5f), 0.9f), 1.6f));
    return;
  }
  if (t == "clouds" || t == "blur") {  // grains: dots spread by size/density
    float dens = p.n({"dens", "blur"}, 0.6f), size = p.n({"size"}, 0.4f), spread = p.n({"spread", "scat", "hold"}, 0.5f);
    int n = 20 + (int)(dens * 110);
    int sd = seedOf(a.d.type);
    for (int i = 0; i < n; ++i) {
      float x = hash(sd + i * 3), y = 0.5f + (hash(sd + i * 3 + 1) - 0.5f) * (0.25f + 0.7f * spread);
      float r = 1 + 3.5f * size * hash(sd + i * 3 + 2);
      c->drawCircle(b.left() + x * b.width(), b.top() + y * b.height(), r, fill(withAlpha(a.col, 0.25f + 0.5f * hash(i + 99))));
    }
    return;
  }
  // a tail: early reflections, then the decay
  float decay = p.n({"decay", "size", "damp"}, 0.5f), pre = p.n({"predelay", "pdl", "pdel", "pdly"}, 0.1f);
  float damp = p.n({"damp"}, 0.5f), mix = p.n({"mix"}, 0.3f);
  float x0 = 0.04f + pre * 0.2f;
  int sd = seedOf(a.d.type);
  for (int i = 0; i < 9; ++i) {
    float x = x0 + 0.015f * i + 0.02f * hash(sd + i);
    float h = (0.5f + 0.45f * hash(sd + i + 50)) * (0.4f + 0.6f * mix);
    c->drawRect(SkRect::MakeXYWH(b.left() + b.width() * x, b.bottom() - b.height() * h, 2, b.height() * h), fill(withAlpha(a.th.ink, 0.5f)));
  }
  curve(c, b, a.col, 120, [&](float x) {
    if (x < x0 + 0.1f) return 0.f;
    float t = (x - x0 - 0.1f) / (0.15f + decay * 0.85f);
    return (0.4f + 0.5f * mix) * std::exp(-t * (2.2f + damp * 1.5f));
  });
}

void modulation(SkCanvas* c, const SkRect& b, const PicArgs& a, const P& p) {
  grid(c, b, a.th, 4, 2);
  const auto& t = a.d.type;
  float rate = p.n({"rate", "spd", "lrate", "lfoRate", "vrate"}, 0.4f), depth = p.n({"depth", "dep", "amt", "lfoDepth"}, 0.6f);
  float phase = p.n({"phase", "pha"}, 0);
  if (t == "crk") {  // Fractal: steps of a pattern made from its levels l1..l8
    int ns = std::clamp((int)p.v({"ns"}, 8), 2, 8);
    float w = b.width() / ns;
    for (int i = 0; i < ns; ++i) {
      std::string k = "l" + std::to_string(i + 1);
      float h = p.d.param(k) ? (float)p.d.param(k)->toNorm(p.s.get(p.d, k)) : 0.5f;
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(b.left() + i * w + 2, b.bottom() - h * b.height(), w - 4, h * b.height()), 2, 2),
                   fill(withAlpha(a.col, 0.35f + 0.6f * h)));
    }
    return;
  }
  float cycles = 1 + rate * 5;
  int shape = t == "ftvs" || t == "shaper" ? 1 : t == "ftsf" ? 2 : 0;
  curve(c, b, a.col, 200, [&](float x) {
    float ph = x * cycles + phase;
    float s = shape == 2 ? (std::fmod(ph, 1.f) < 0.5f ? 1.f : -1.f)
              : shape == 1 ? 1 - 2 * std::fabs(std::fmod(ph + 10, 1.f) - 0.5f) * 2
                           : std::sin(ph * 2 * kPi);
    return 0.5f + 0.42f * depth * s;
  }, false, 2);
}

void drive(SkCanvas* c, const SkRect& b, const PicArgs& a, const P& p) {
  grid(c, b, a.th, 4, 4);
  const auto& t = a.d.type;
  float dr = p.n({"drive", "d1", "gain", "crunch"}, 0.4f), bias = p.n({"bias"}, 0.5f) - 0.5f;
  if (t == "crush") {
    int bits = std::clamp((int)p.v({"bits"}, 8), 1, 16), steps = 1 << std::min(bits, 6);
    curve(c, b, a.col, 200, [&](float x) {
      float s = std::sin(x * 2 * kPi);
      return 0.5f + 0.42f * std::round(s * steps / 2) / (steps / 2.f);
    }, false, 2);
    return;
  }
  float k = 1 + dr * 9;
  c->drawLine(b.left(), b.bottom(), b.right(), b.top(), stroke(withAlpha(a.th.ink, 0.12f), 1));
  curve(c, b, a.col, 160, [&](float x) {
    float in = x * 2 - 1 + bias * 0.4f;
    float out = t == "clip" ? std::clamp(in * k * 0.5f, -1.f, 1.f) : std::tanh(in * k) / std::tanh(k);
    return 0.5f + 0.48f * out;
  }, false, 2);
}

// level 0..1 linear -> 0..1 on a -60..0 dB scale
float dbPos(float v) { return v <= 0.001f ? 0.f : std::clamp(1.f + 20.f * std::log10(v) / 60.f, 0.f, 1.f); }

void analysis(SkCanvas* c, const SkRect& b, const PicArgs& a, const P& p) {
  const auto& t = a.d.type;
  const LiveLevels* L = a.live && !a.thumb ? a.live : nullptr;
  if (t == "tuner") {
    SkPoint m{b.centerX(), b.bottom() - 6};
    float R = std::min(b.width() / 2, b.height()) - 10;
    for (int i = -5; i <= 5; ++i) {
      float an = -kPi / 2 + i * 0.12f;
      float r0 = R * (i == 0 ? 0.72f : 0.84f);
      c->drawLine(m.x() + std::cos(an) * r0, m.y() + std::sin(an) * r0, m.x() + std::cos(an) * R, m.y() + std::sin(an) * R,
                  stroke(withAlpha(i == 0 ? a.col : a.th.ink, i == 0 ? 0.9f : 0.35f), i == 0 ? 2.f : 1.f));
    }
    // live: the needle leans with the left/right balance of the signal (no pitch data from the engine yet), the
    // ring lights with the level
    float lean = 0;
    if (L && (L->l > 0 || L->r > 0)) {
      lean = std::clamp((L->r - L->l) / std::max(0.05f, L->l + L->r), -1.f, 1.f) * 0.6f;
      c->drawCircle(m, R * 0.18f, fill(withAlpha(a.col, 0.25f + 0.6f * dbPos(std::max(L->l, L->r)))));
    }
    float an = -kPi / 2 + lean;
    c->drawLine(m.x(), m.y(), m.x() + std::cos(an) * R * 0.8f, m.y() + std::sin(an) * R * 0.8f, stroke(a.col, 2));
    return;
  }
  if (t == "loud" || t == "measure") {  // loudness: a target line over a level history
    float tgt = p.n({"target", "tlufs"}, 0.6f);
    float y = b.bottom() - b.height() * (0.3f + 0.5f * tgt);
    if (L && !L->hist.empty()) {
      // the live history, newest on the right, -60..0 dB
      size_t n = L->hist.size();
      SkPathBuilder pb;
      pb.moveTo(b.left(), b.bottom());
      for (size_t i = 0; i < n; ++i) {
        float x = b.left() + b.width() * (float)i / (float)std::max<size_t>(1, n - 1);
        pb.lineTo(x, b.bottom() - b.height() * 0.9f * dbPos(L->hist[i]));
      }
      pb.lineTo(b.right(), b.bottom());
      pb.close();
      SkPath path = pb.detach();
      c->drawPath(path, fill(withAlpha(a.col, 0.35f)));
      SkPaint sp = stroke(withAlpha(a.col, 0.9f), 1.4f);
      c->drawPath(path, sp);
    } else {
      int sd = seedOf(t);
      curve(c, b, withAlpha(a.col, 0.8f), 80, [&](float x) { return 0.35f + 0.3f * hash(sd + (int)(x * 80)) * (0.6f + 0.4f * std::sin(x * 9)); });
    }
    c->drawLine(b.left(), y, b.right(), y, stroke(withAlpha(a.th.warn, 0.8f), 1.2f));
    if (L && t == "measure") {  // the correlation under the history: -1 left .. +1 right
      float cx = b.centerX() + b.width() * 0.4f * std::clamp(L->corr, -1.f, 1.f);
      c->drawLine(b.left() + b.width() * 0.1f, b.top() + 6, b.right() - b.width() * 0.1f, b.top() + 6, stroke(withAlpha(a.th.ink, 0.2f), 1));
      c->drawCircle(cx, b.top() + 6, 3.5f, fill(L->corr < 0 ? a.th.warn : a.col));
    }
    return;
  }
  // spectrum: bars falling with the slope; live: the scope's frames through a small DFT when the engine sends them,
  // else the slope scaled by the level
  float slope = p.n({"slope"}, 0.5f);
  int n = 32;
  int sd = seedOf(t);
  float w = b.width() / n;
  float band[32];
  bool live = false;
  if (L && L->scope.size() >= 64) {
    size_t N = L->scope.size() / 2;
    for (int i = 0; i < n; ++i) {
      double f = std::pow(2.0, i * 7.0 / n) * 0.5;  // bins 0.5 .. 64 of the window, log spaced
      double re = 0, im = 0;
      for (size_t k = 0; k < N; ++k) {
        double s = (L->scope[2 * k] + L->scope[2 * k + 1]) / 254.0;
        double ph = 2 * kPi * f * (double)k / (double)N;
        re += s * std::cos(ph);
        im += s * std::sin(ph);
      }
      float mag = (float)(std::sqrt(re * re + im * im) / (double)N * 4.0) * std::max(L->l, L->r);
      band[i] = std::clamp(dbPos(mag) + (slope - 0.5f) * 0.3f * i / n, 0.02f, 1.f);
    }
    live = true;
  } else if (L && (L->l > 0 || L->r > 0)) {
    float lv = dbPos(std::max(L->l, L->r));
    for (int i = 0; i < n; ++i) {
      float x = i / (float)n;
      band[i] = std::clamp(lv * (1.f - x * (0.2f + 0.5f * (1 - slope))) * (0.75f + 0.25f * hash(sd + i)), 0.02f, 1.f);
    }
    live = true;
  }
  for (int i = 0; i < n; ++i) {
    float x = i / (float)n;
    float h = live ? band[i] : std::clamp(0.85f - x * (0.2f + 0.5f * (1 - slope)) - 0.25f * hash(sd + i), 0.04f, 1.f);
    c->drawRect(SkRect::MakeXYWH(b.left() + i * w + 1, b.bottom() - h * b.height(), w - 2, h * b.height()), fill(withAlpha(a.col, 0.3f + 0.6f * h)));
  }
}

// Sample Delay: a time line with "in time" in the middle, a bar to the dot (square-root scale, so 1 ms shows), the value in
// ms and samples; blue = earlier, orange = later
void sampleDelay(SkCanvas* c, const SkRect& b, const PicArgs& a) {
  const double ms = a.s.get(a.d, "ms");
  const auto u = a.s.s.find("u");
  const bool smp = u != a.s.s.end() && u->second == "smp";
  const float cx = b.centerX(), y = b.top() + b.height() * 0.54f;
  const SkColor col = ms < 0 ? 0xff7fd0ff : 0xfff5a54c;
  c->drawLine(b.left(), y, b.right(), y, stroke(withAlpha(a.th.ink, 0.22f), 1));
  c->drawLine(cx, y - 12, cx, y + 12, stroke(withAlpha(a.th.ink, 0.22f), 1));
  if (ms != 0) {
    const float x = cx + (ms < 0 ? -1 : 1) * std::min(1.f, (float)std::sqrt(std::fabs(ms) / 200)) * (b.width() / 2 - 5);
    c->drawLine(cx, y, x, y, stroke(col, 4));
    c->drawCircle(x, y, 4.5f, fill(col));
  }
  if (!a.text || a.thumb) return;
  auto say = [&](const std::string& s, float size, SkColor k, float at, int side) {
    auto para = a.text->paragraph(s, size, k, b.width());
    const float w = para->getMaxIntrinsicWidth();
    para->paint(c, side < 0 ? b.left() : side > 0 ? b.right() - w : cx - w / 2, at);
  };
  const SkColor mut = withAlpha(a.th.ink, 0.55f);
  say("earlier", 9, mut, y + 14, -1);
  say("later", 9, mut, y + 14, 1);
  say("in time", 9, mut, y - 28, 0);
  say(ms != 0 ? delayText(ms, smp) + "  \xC2\xB7  " + delayText(ms, !smp) : "0 \xC2\xB7 in time", 11, ms != 0 ? a.th.ink : mut, y + 38, 0);
  if (ms < 0) say("the other tracks wait " + delayText(-ms, false).substr(1), 9, col, b.top() + 8, 0);
}

void stereo(SkCanvas* c, const SkRect& b, const PicArgs& a, const P& p) {
  const auto& t = a.d.type;
  if (t == "sdly") return sampleDelay(c, b, a);
  SkPoint m{b.centerX(), b.centerY()};
  float R = std::min(b.width(), b.height()) * 0.42f;
  c->drawLine(m.x() - R, m.y() + R, m.x() + R, m.y() - R, stroke(withAlpha(a.th.ink, 0.1f), 1));
  c->drawLine(m.x() - R, m.y() - R, m.x() + R, m.y() + R, stroke(withAlpha(a.th.ink, 0.1f), 1));
  c->drawCircle(m, R, stroke(withAlpha(a.th.ink, 0.12f), 1));
  if (t == "util") {  // the stereo field: its width, turned by the pan; brighter with more gain
    const auto it = a.s.s.find("mono");
    const bool mono = it != a.s.s.end() && it->second == "1";
    const float w = mono ? 0 : (float)std::min(1.0, a.s.get(a.d, "width") / 200), pan = (float)a.s.get(a.d, "pan"), g = (float)a.s.get(a.d, "gain");
    c->save();
    c->translate(m.x(), m.y());
    c->rotate(pan * 45);
    const float k = std::clamp(1 + g / 60, 0.15f, 1.f), rw = std::max(1.5f, R * 0.95f * w * k), rh = R * 0.95f * k;
    const SkRect e = SkRect::MakeLTRB(-rw, -rh, rw, rh);
    c->drawOval(e, fill(withAlpha(a.col, 0.2f)));
    c->drawOval(e, stroke(a.col, 1.6f));
    c->restore();
    return;
  }
  float w = t == "ftrot" ? 0.4f + 0.6f * p.n({"deg"}, 0.5f) : p.n({"w2", "width", "m1", "w1"}, 0.5f);
  float rot = t == "ftrot" ? (p.n({"deg"}, 0.5f) - 0.5f) * kPi : 0;
  c->save();
  c->translate(m.x(), m.y());
  c->rotate(-45 + rot * 57.3f);
  SkRect e = SkRect::MakeXYWH(-R * 0.18f - R * 0.8f * w, -R * 0.95f, 2 * (R * 0.18f + R * 0.8f * w), R * 1.9f);
  c->drawOval(e, fill(withAlpha(a.col, 0.22f)));
  c->drawOval(e, stroke(a.col, 1.6f));
  c->restore();
}

// ---- the note effects of 23 Dec 2026 (engine/core/dev_notefx2.h): each picture shows what happens to the notes.
// Grey = the notes as they are played, the device's colour = the notes the instrument gets.
struct NotePic {
  SkCanvas* c;
  SkRect b;
  SkColor col;
  const ui::Theme& th;
  float span = 4;  // beats across the picture
  float X(float beat) const { return b.left() + 6 + std::clamp(beat / span, 0.f, 1.f) * (b.width() - 12); }
  float Y(float p) const { return b.bottom() - 9 - std::clamp(p, 0.f, 1.f) * (b.height() - 18); }
  SkRRect box(float t0, float t1, float p, float h) const {
    return SkRRect::MakeRectXY(SkRect::MakeLTRB(X(t0), Y(p) - h / 2, std::max(X(t0) + 2.5f, X(t1)), Y(p) + h / 2), 2, 2);
  }
  void note(float t0, float t1, float p, float alpha = 0.95f, float h = 6) const { c->drawRRect(box(t0, t1, p, h), fill(withAlpha(col, alpha))); }
  void ghost(float t0, float t1, float p, float h = 6) const { c->drawRRect(box(t0, t1, p, h), fill(withAlpha(th.ink, 0.17f))); }
  void line(float beat, float alpha = 0.12f) const { c->drawLine(X(beat), b.top() + 3, X(beat), b.bottom() - 3, stroke(withAlpha(th.ink, alpha), 1)); }
};
float noteValueBeats(const std::string& s) {
  static const struct { const char* k; float v; } T[] = {{"1/32", .125f}, {"1/16", .25f}, {"1/16 dotted", .375f}, {"1/8 triplet", 1 / 3.f}, {"1/8", .5f}, {"1/8 dotted", .75f},
      {"1/4 triplet", 2 / 3.f}, {"1/4", 1}, {"1/4 dotted", 1.5f}, {"1/2", 2}, {"1 bar", 4}, {"2 bars", 8}};
  for (auto& t : T) if (s == t.k) return t.v;
  return 0;
}
bool notePicture(SkCanvas* c, const SkRect& b, const PicArgs& a) {
  const std::string& t = a.d.type;
  if (t.size() < 4 || t[0] != 'n') return false;
  auto pick = [&](const char* k, const char* d) { auto i = a.s.s.find(k); return i == a.s.s.end() || i->second.empty() ? std::string(d) : i->second; };
  auto num = [&](const char* k) { return (float)a.s.get(a.d, k); };
  auto time = [&](const char* ms) { float v = noteValueBeats(pick("sync", "off")); return v > 0 ? v : num(ms) / 500.f; };  // beats at 120 bpm
  NotePic n{c, b, a.col, a.th};
  static const float tune[8] = {.3f, .62f, .45f, .8f, .2f, .55f, .7f, .38f};
  if (t == "ndelay") {
    const float d = std::min(time("ms"), 2.4f);
    n.span = std::clamp(d * 2 + 2.6f, 3.f, 5.f);  // a short delay still shows
    for (int i = 0; i < 5; ++i) n.line((float)i);
    for (int i = 0; i < 3; ++i) {
      const float s0 = i * 0.9f;
      n.ghost(s0, s0 + 0.6f, tune[i]);
      c->drawLine(n.X(s0), n.Y(tune[i]) + 6, n.X(s0 + d), n.Y(tune[i]) + 6, stroke(withAlpha(a.col, 0.4f), 1));
      n.note(s0 + d, s0 + d + 0.6f, tune[i] - 0.001f);
    }
    return true;
  }
  if (t == "nlen") {
    const float len = std::clamp(time("ms"), 0.04f, 3.f);
    const bool rel = pick("trig", "press") == "release";
    static const float held[4] = {0.7f, 0.25f, 0.95f, 0.4f};
    for (int i = 0; i < 4; ++i) {
      const float s0 = i * 1.f, at = rel ? s0 + held[i] : s0;
      n.ghost(s0, s0 + held[i], tune[i], 3);
      n.note(at, std::min(at + len, rel ? 4.f : at + len), tune[i] + 0.12f);
    }
    return true;
  }
  if (t == "nlatch") {
    const bool tog = pick("mode", "hold") == "toggle";
    for (int i = 0; i < 3; ++i) {
      const float p = 0.25f + i * 0.2f;
      if (tog) {  // each key: a press starts it, the next press of it ends it
        const float on = 0.2f + i * 0.5f, off = 2.2f + i * 0.5f;
        n.note(on, off, p);
        for (float k : {on, off}) c->drawCircle(n.X(k), n.Y(p) + 8, 1.8f, fill(withAlpha(a.th.ink, 0.5f)));
      } else {  // two short chords: the first rings until the second comes
        n.note(0.2f, 2.4f, p);
        n.note(2.4f, 4.f, p + 0.1f, 0.7f);
        n.ghost(0.2f, 0.55f, p - 0.07f, 2.5f);
        n.ghost(2.4f, 2.75f, p + 0.03f, 2.5f);
      }
    }
    return true;
  }
  if (t == "nstrum") {
    const float step = std::clamp(time("ms"), 0.f, 0.3f), tilt = num("tilt") / 100;
    n.span = std::max(0.5f, step * 9);  // two chords, each with room for its four notes
    const std::string dir = pick("dir", "up");
    for (int g = 0; g < 2; ++g) {
      const float t0 = (0.04f + g * 0.5f) * n.span;
      const bool down = dir == "down" || (dir == "alt" && g == 1) || (dir == "rand" && g == 0);
      c->drawLine(n.X(t0), n.Y(0.1f), n.X(t0), n.Y(0.9f), stroke(withAlpha(a.th.ink, 0.22f), 2.5f));
      for (int i = 0; i < 4; ++i) {
        const int k = down ? 3 - i : i;
        n.note(t0 + i * step, t0 + 0.42f * n.span, 0.16f + k * 0.22f, std::clamp(0.75f + tilt * (i / 3.f - 0.5f) * 0.5f, 0.3f, 1.f), 5 + tilt * (i / 3.f - 0.5f) * 3);
      }
    }
    return true;
  }
  if (t == "nquant") {
    const float g = std::max(0.125f, noteValueBeats(pick("grid", "1/16"))), amt = num("amt") / 100, sw = num("swing") / 100, forg = num("forg") / 100;
    n.span = g * 8;
    auto at = [&](int i) { return i * g + ((i & 1) ? sw * g * 0.5f : 0); };
    for (int i = 0; i <= 8; ++i) n.line(at(i), i % 2 ? 0.1f : 0.2f);
    for (int i = 0; i < 6; ++i) {
      const float played = (i * 1.25f + 0.1f + hash(i + 11) * 0.7f) * g;
      int k = (int)std::floor(played / g);
      while (at(k) > played) --k;
      const float d = played - at(k) > forg * g ? (at(k + 1) - played) * amt : 0;
      n.ghost(played, played + g * 0.6f, tune[i], 3);
      n.note(played + d, played + d + g * 0.6f, tune[i] + 0.12f);
    }
    return true;
  }
  if (t == "nvel") {
    grid(c, b, a.th, 4, 4);
    float lo = num("lo") / 127, hi = num("hi") / 127;
    const float olo = num("olo") / 127, ohi = num("ohi") / 127, drive = num("drive") / 100;
    if (hi < lo) std::swap(lo, hi);
    const bool gate = pick("mode", "clip") == "gate";
    c->drawLine(b.left(), b.bottom(), b.right(), b.top(), stroke(withAlpha(a.th.ink, 0.18f), 1));
    if (gate) {
      c->drawRect(SkRect::MakeLTRB(b.left(), b.top(), b.left() + lo * b.width(), b.bottom()), fill(withAlpha(a.th.ink, 0.1f)));
      c->drawRect(SkRect::MakeLTRB(b.left() + hi * b.width(), b.top(), b.right(), b.bottom()), fill(withAlpha(a.th.ink, 0.1f)));
    }
    c->save();
    if (gate) c->clipRect(SkRect::MakeLTRB(b.left() + lo * b.width(), b.top() - 2, b.left() + hi * b.width(), b.bottom() + 2));
    curve(c, b, a.col, 64, [&](float x) {
      const float u = hi - lo < 1e-4f ? (x >= hi ? 1.f : 0.f) : std::clamp((x - lo) / (hi - lo), 0.f, 1.f);
      return olo + std::pow(u, std::pow(4.f, -drive)) * (ohi - olo);
    });
    c->restore();
    return true;
  }
  if (t == "nfilt") {
    float lo = num("lo") / 127, hi = num("hi") / 127, vlo = num("vlo") / 127, vhi = num("vhi") / 127;
    if (hi < lo) std::swap(lo, hi);
    if (vhi < vlo) std::swap(vlo, vhi);
    const bool remove = pick("mode", "keep") == "remove";
    const SkRect band = SkRect::MakeLTRB(b.left() + 2, n.Y(hi) - 4, b.right() - 2, n.Y(lo) + 4);
    c->drawRRect(SkRRect::MakeRectXY(band, 3, 3), fill(withAlpha(a.col, 0.1f)));
    c->drawRRect(SkRRect::MakeRectXY(band, 3, 3), stroke(withAlpha(a.col, 0.45f), 1));
    for (int i = 0; i < 12; ++i) {
      const float p = 0.04f + hash(i * 3 + 5) * 0.92f, v = 0.15f + hash(i * 7 + 2) * 0.85f, s0 = i * 0.32f;
      const bool in = p >= lo && p <= hi && v >= vlo && v <= vhi;
      if (in != remove) n.note(s0, s0 + 0.25f, p, 0.5f + 0.5f * v, 3 + 4 * v); else n.ghost(s0, s0 + 0.25f, p, 3 + 4 * v);
    }
    return true;
  }
  if (t == "nmono") {
    const std::string pr = pick("prio", "last");
    const bool back = pick("back", "1") != "0" && pick("back", "1") != "false";
    struct K { float on, off, p; } k[3] = {{0.2f, 3.4f, 0.25f}, {1.0f, 2.1f, 0.55f}, {1.6f, 2.8f, 0.8f}};
    for (auto& x : k) n.ghost(x.on, x.off, x.p, 3);
    const float cut[] = {0.2f, 1.0f, 1.6f, 2.1f, 2.8f, 3.4f};
    int cur = -1;
    for (int i = 0; i < 5; ++i) {
      const float t0 = cut[i], t1 = cut[i + 1];
      int w = -1;
      for (int j = 0; j < 3; ++j)
        if (k[j].on <= t0 && k[j].off > t0 && (w < 0 || (pr == "low" ? k[j].p < k[w].p : pr == "high" ? k[j].p > k[w].p : k[j].on > k[w].on))) w = j;
      const bool pressed = w >= 0 && k[w].on == t0;  // a key went down here
      if (!back && !pressed && w != cur) w = cur >= 0 && k[cur].off > t0 ? cur : -1;
      cur = w;
      if (w >= 0) n.note(t0, t1, k[w].p + 0.1f);
    }
    return true;
  }
  if (t == "nrand") {
    const float ch = num("chance") / 100, range = num("range") / 36;
    const std::string dir = pick("dir", "both");
    const int seed = (int)num("seed");
    c->drawLine(b.left() + 4, n.Y(0.5f), b.right() - 4, n.Y(0.5f), stroke(withAlpha(a.th.ink, 0.12f), 1));
    for (int i = 0; i < 8; ++i) {
      const float s0 = i * 0.5f;
      float p = 0.5f;
      if (hash(i * 5 + seed * 131 + 7) < ch) {
        const float by = (0.15f + 0.85f * hash(i * 9 + seed * 17 + 3)) * range * 0.45f;
        p += (dir == "up" || (dir == "both" && hash(i + seed * 7 + 40) < 0.5f)) ? by : -by;
      }
      n.ghost(s0, s0 + 0.4f, 0.5f, 3);
      if (p != 0.5f) c->drawLine(n.X(s0 + 0.2f), n.Y(0.5f), n.X(s0 + 0.2f), n.Y(p), stroke(withAlpha(a.col, 0.35f), 1));
      n.note(s0, s0 + 0.4f, p);
    }
    return true;
  }
  if (t == "nrep") {
    const bool eu = pick("pat", "all") == "euclid";
    const int steps = std::clamp((int)num("steps"), 1, 16), fills = (int)num("fills"), rot = (int)num("rot"), count = (int)num("count");
    const float gate = num("gate") / 100, decay = num("decay") / 100;
    const int shown = eu ? steps : count > 0 ? std::min(count, 16) : 8, cells = eu ? steps : std::max(shown, 8);
    const float w = (b.width() - 12) / cells, base = b.bottom() - 10, top = b.top() + 16;
    n.ghost(0, 4, 0.98f, 3);  // the key held
    for (int i = 0; i < cells; ++i) {
      const float x = b.left() + 6 + i * w;
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(x + 1, top, w - 2, base - top), 2, 2), fill(withAlpha(a.th.ink, i % 4 ? 0.04f : 0.08f)));
      bool hit = i < shown;
      if (eu) { const int j = (((i - rot) % steps) + steps) % steps; hit = fills >= steps || (fills > 0 && (j * fills) % steps < fills); }
      const float v = std::pow(1 - decay, (float)i);
      if (!hit || v < 0.03f) continue;
      const float h = std::max(2.f, (base - top) * v);
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(x + 1, base - h, std::max(2.f, (w - 2) * gate), h), 2, 2), fill(withAlpha(a.col, 0.95f)));
    }
    return true;
  }
  if (t == "nacc") {
    const std::string sh = pick("shape", "down");
    const float depth = num("depth") / 100, width = num("width") / 100, boost = num("boost") / 100;
    const int cells = 16;
    const float w = (b.width() - 12) / cells, base = b.bottom() - 8, top = b.top() + 8;
    for (int i = 0; i < cells; ++i) {
      const float ph = (i % 8) / 8.f;  // two cycles across the picture
      float wt;
      if (sh == "up") wt = ph; else if (sh == "fall") wt = 1 - ph; else if (sh == "wave") wt = 0.5f + 0.5f * std::cos(ph * 2 * kPi);
      else { float d = std::fabs(ph - (sh == "off" ? 0.5f : 0)); d = std::min(d, 1 - d); wt = d <= width * 0.5f ? 1.f : 0.f; }
      const float v = std::clamp(0.7f * (1 - depth * (1 - wt)) + boost * wt * 0.3f, 0.04f, 1.f), x = b.left() + 6 + i * w, h = (base - top) * v;
      if (i == 8) c->drawLine(x, top, x, base, stroke(withAlpha(a.th.ink, 0.2f), 1));
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(x + 1, base - h, w - 2, h), 2, 2), fill(withAlpha(a.col, 0.35f + 0.6f * wt)));
    }
    return true;
  }
  // ---- part 2 (engine/core/dev_notefx3.h)
  if (t == "nharm") {   // two chords side by side: their notes as faint rows, the played notes moving onto them
    const std::string snap = pick("snap", "near");
    const int add = std::clamp((int)std::lround(std::atof(pick("add", "0").c_str())), 0, 3);
    static const int chordA[3] = {0, 4, 7}, chordB[3] = {2, 5, 9};   // C major, D minor, over two octaves of 12 rows each
    static const int played[6] = {1, 6, 10, 3, 8, 11};
    const float rows = 26;
    n.line(2, 0.25f);
    for (int half = 0; half < 2; ++half) {
      const int* ch = half ? chordB : chordA;
      for (int o = 0; o < 2; ++o)
        for (int k = 0; k < 3; ++k) {
          const float y = n.Y((ch[k] + 12 * o + 1) / rows);
          c->drawLine(n.X(half * 2.f) + 2, y, n.X(half * 2.f + 2) - 2, y, stroke(withAlpha(a.col, 0.16f), 1));
        }
      auto in = [&](int q) { const int pc = ((q % 12) + 12) % 12; return pc == ch[0] || pc == ch[1] || pc == ch[2]; };
      for (int i = 0; i < 3; ++i) {
        const int q = played[half * 3 + i];
        int to = q;
        for (int d = 0; d < 12; ++d) {
          if (snap != "up" && in(q - d)) { to = q - d; break; }
          if (snap != "down" && in(q + d)) { to = q + d; break; }
        }
        const float s0 = half * 2.f + 0.12f + i * 0.62f, s1 = s0 + 0.5f;
        if (to != q) { n.ghost(s0, s1, (q + 1) / rows, 4); c->drawLine(n.X(s0) + 2, n.Y((q + 1) / rows), n.X(s0) + 2, n.Y((to + 1) / rows), stroke(withAlpha(a.col, 0.45f), 1)); }
        n.note(s0, s1, (to + 1) / rows, 0.95f, 5);
        int got = 0;
        for (int x = to + 1; x < 24 && got < add; ++x) if (in(x)) { n.note(s0, s1, (x + 1) / rows, 0.5f, 5); ++got; }
      }
    }
    return true;
  }
  if (t == "nseq") {
    const int steps = std::clamp((int)std::lround(num("steps")), 1, 16);
    const float gate = std::clamp(num("gate") / 100, 0.1f, 1.f);
    const float w = (b.width() - 12) / 16, top = b.top() + 8, base = b.bottom() - 8, mid = (top + base) / 2;
    c->drawLine(b.left() + 6, mid, b.right() - 6, mid, stroke(withAlpha(a.th.ink, 0.12f), 1));
    for (int i = 0; i < 16; ++i) {
      const float x = b.left() + 6 + i * w;
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(x + 1, top, w - 2, base - top), 2, 2), fill(withAlpha(a.th.ink, i >= steps ? 0.02f : i % 4 ? 0.05f : 0.09f)));
      if (i >= steps) continue;
      const std::string kn = "n" + std::to_string(i + 1), kv = "v" + std::to_string(i + 1);
      const float st = std::clamp(num(kn.c_str()), -24.f, 24.f), lv = std::clamp(num(kv.c_str()) / 100, 0.f, 1.f);
      if (lv <= 0.01f) continue;
      const float y = mid - st / 24.f * (base - top - 6) / 2;
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(x + 1, y - 3, std::max(2.5f, (w - 2) * gate), 6), 2, 2), fill(withAlpha(a.col, 0.3f + 0.65f * lv)));
    }
    return true;
  }
  if (t == "nbend") {   // the pitch of two notes over time: bent at the start, then straight
    const bool glide = pick("mode", "fixed") == "glide", ease = pick("curve", "ease") != "line";
    const float dur = std::clamp(time("ms") * 2, 0.3f, 1.8f);   // drawn twice as long and never too small to see
    const float st = num("from"), from = glide || st == 0 ? 0 : (st < 0 ? -1.f : 1.f) * (0.3f + 0.7f * std::min(1.f, std::fabs(st) / 24.f));
    const float lvl[2] = {0.38f, 0.62f};
    for (int i = 0; i < 5; ++i) n.line((float)i);
    for (int k = 0; k < 2; ++k) {
      const float s0 = k * 2.f + 0.1f, s1 = s0 + 1.8f;
      const float off = glide ? (k ? lvl[0] - lvl[1] : 0) : from * 0.34f;
      n.ghost(s0, s1, lvl[k], 3);
      SkPathBuilder path;
      for (int i = 0; i <= 40; ++i) {
        const float tt = s0 + (s1 - s0) * i / 40.f, x = std::clamp((tt - s0) / dur, 0.f, 1.f);
        const float left = ease ? std::pow(1 - x, 2.6f) : 1 - x, y = n.Y(lvl[k] + off * left);
        if (i == 0) path.moveTo(n.X(tt), y); else path.lineTo(n.X(tt), y);
      }
      c->drawPath(path.snapshot(), stroke(withAlpha(a.col, 0.95f), 2));
    }
    return true;
  }
  if (t == "nlfo") {   // a note, and the wave that comes in over it
    const std::string sh = pick("shape", "sine");
    const bool uni = pick("to", "pitch") != "pitch";
    const float syncB = noteValueBeats(pick("sync", "off")), depth = num("depth") / 100;
    const float perBeat = syncB > 0 ? 1 / syncB : num("hz") / 2;   // cycles per beat at 120 bpm
    const float delay = num("delay") / 500, fade = num("fade") / 500;
    n.ghost(0.1f, 3.9f, 0.08f, 4);
    const float mid = uni ? 0.2f : 0.56f, amp = uni ? 0.7f : 0.36f;
    c->drawLine(n.X(0), n.Y(mid), n.X(4), n.Y(mid), stroke(withAlpha(a.th.ink, 0.12f), 1));
    SkPathBuilder path;
    const int N = 160;
    for (int i = 0; i <= N; ++i) {
      const float tt = 0.1f + 3.8f * i / N, sec = tt - 0.1f;
      const float cyc = sec * std::min(perBeat, 12.f), ph = cyc - std::floor(cyc);
      float wv;
      if (sh == "tri") wv = ph < .25f ? 4 * ph : ph < .75f ? 2 - 4 * ph : 4 * ph - 4;
      else if (sh == "up") wv = 2 * ph - 1; else if (sh == "down") wv = 1 - 2 * ph; else if (sh == "square") wv = ph < .5f ? 1 : -1;
      else if (sh == "rand") { uint32_t h = (uint32_t)std::floor(cyc) * 2654435761u + 12345u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; wv = (h & 0xFFFF) / 32767.5f - 1; }
      else wv = std::sin(2 * kPi * ph);
      const float e = (sec < delay ? 0 : fade <= 0 ? 1 : std::min(1.f, (sec - delay) / fade)) * depth;
      const float y = n.Y(mid + amp * e * (uni ? 0.5f + 0.5f * wv : wv));
      if (i == 0) path.moveTo(n.X(tt), y); else path.lineTo(n.X(tt), y);
    }
    c->drawPath(path.snapshot(), stroke(withAlpha(a.col, 0.95f), 1.6f));
    return true;
  }
  return false;
}

void midi(SkCanvas* c, const SkRect& b, const PicArgs& a, const P& p) {
  if (notePicture(c, b, a)) return;
  grid(c, b, a.th, 8, 6);
  const auto& t = a.d.type;
  int sd = seedOf(t);
  if (t == "chord") {
    // the chord's own notes (the list p.notes, semitones from the played note in strum order); none: the note alone
    float strum = p.n({"strum"}, 0);
    std::vector<int> notes;
    if (auto it = a.s.nest.find("notes"); it != a.s.nest.end())
      for (size_t i = 0; i < it->second.size() && notes.size() < 16; ++i)
        if (it->second.at(i).isNum()) notes.push_back((int)std::lround(std::clamp(it->second.at(i).num(), -96.0, 96.0)));
    if (notes.empty()) notes.push_back(0);
    const auto [lo, hi] = std::minmax_element(notes.begin(), notes.end());
    const float span = std::max(12, *hi - *lo), step = strum * 0.5f / std::max<size_t>(1, notes.size() - 1);
    for (size_t i = 0; i < notes.size(); ++i) {
      float y = b.bottom() - b.height() * (0.15f + 0.7f * (notes[i] - *lo) / span);
      float x0 = b.left() + b.width() * (0.12f + step * i);
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(x0, y - 3, b.left() + b.width() * 0.8f, y + 3), 2, 2), fill(withAlpha(a.col, notes[i] == 0 ? 1 : .8f)));
    }
    return;
  }
  if (t == "arp" && a.s.steps.size() == 16) {
    const SkRect in = stepmap::inner(a.r), br = stepmap::bars(in);
    const int len = std::clamp((int)std::lround(a.s.get(a.d, "len")), 1, 16);
    const float sw = in.width() / 16, gw = std::min(1.f, (float)(a.s.get(a.d, "gate") / 100));
    for (int i = 0; i < 16; ++i) {
      const Step& st = a.s.steps[i];
      const bool in16 = i < len;  // the steps past the pattern's length are not played
      const float x = in.left() + i * sw, w = std::max(2.f, (sw - 2) * gw), h = std::max(1.5f, br.height() * (float)st.v);
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(x + 1, br.top(), sw - 2, br.height()), 2, 2), fill(withAlpha(a.th.ink, i % 4 ? 0.04f : 0.08f)));
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(x + 1, br.bottom() - h, w, h), 2, 2), fill(withAlpha(a.col, in16 ? 0.95f : 0.25f)));
      if (a.thumb) continue;
      const float my = (br.bottom() + in.bottom()) / 2 + 1, dy = std::clamp(-st.tr * 0.25f, -5.f, 5.f);
      c->drawLine(x + 2, my, x + sw - 2, my, stroke(withAlpha(a.th.ink, 0.12f), 1));
      if (a.text && st.tr) {
        auto para = a.text->paragraph((st.tr > 0 ? "+" : "\xE2\x88\x92") + std::to_string(std::abs(st.tr)), 7, withAlpha(a.th.ink, in16 ? 0.9f : 0.35f), sw + 8);
        para->paint(c, x + (sw - para->getMaxIntrinsicWidth()) / 2, my + dy - para->getHeight() / 2);
      } else c->drawCircle(x + sw / 2, my + dy, 1.6f, fill(withAlpha(a.col, in16 ? 0.7f : 0.25f)));
    }
    return;
  }
  float gate = p.n({"gate", "len"}, 0.5f), oct = p.n({"oct", "range"}, 0.3f);
  int n = 8;
  for (int i = 0; i < n; ++i) {
    float x = b.left() + b.width() * i / n;
    float pitch = t == "arp" ? std::fmod(i * (0.15f + oct * 0.2f), 0.9f) : hash(sd + i) * 0.8f;
    float y = b.bottom() - b.height() * (0.1f + pitch);
    float wdt = b.width() / n * (0.2f + 0.75f * gate);
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(x + 2, y - 4, wdt, 8), 2, 2), fill(withAlpha(a.col, 0.55f + 0.4f * hash(sd + i + 7))));
  }
}

void pitch(SkCanvas* c, const SkRect& b, const PicArgs& a, const P& p) {
  grid(c, b, a.th, 6, 4);
  float pt = p.n({"pitch", "shift", "tune", "oct"}, 0.5f), fm = p.n({"formant", "fm", "fsp", "body"}, 0.5f);
  float amt = p.n({"amount", "corr", "morph", "mix"}, 0.6f);
  int sd = seedOf(a.d.type);
  // a sung line (thin) and its corrected / shifted copy (thick)
  curve(c, b, withAlpha(a.th.ink, 0.4f), 100, [&](float x) { return 0.45f + 0.08f * std::sin(x * 17 + sd % 7) + 0.05f * std::sin(x * 41); }, false, 1);
  curve(c, b, a.col, 100, [&](float x) {
    float raw = 0.45f + 0.08f * std::sin(x * 17 + sd % 7) + 0.05f * std::sin(x * 41);
    float snapped = std::round(raw * 12) / 12;
    return raw + (snapped - raw) * amt + (pt - 0.5f) * 0.5f;
  }, false, 2.2f);
  // formant: a soft hump at the bottom
  curve(c, b, withAlpha(a.col, 0.5f), 80, [&](float x) { float d = (x - 0.2f - 0.6f * fm) * 5; return 0.22f * std::exp(-d * d); }, true, 1);
}

void physical(SkCanvas* c, const SkRect& b, const PicArgs& a, const P& p) {
  const auto& t = a.d.type;
  if (t == "latt" || t == "topo") {  // a surface: grid of masses displaced
    float ten = p.n({"tens", "morph", "rip"}, 0.5f), px = p.n({"px", "cx"}, 0.5f), py = p.n({"py", "cy"}, 0.5f);
    int nx = 14, ny = 8;
    for (int j = 0; j < ny; ++j) {
      SkPathBuilder pb;
      for (int i = 0; i < nx; ++i) {
        float u = i / (float)(nx - 1), v = j / (float)(ny - 1);
        float d = std::hypot(u - px, v - py);
        float z = std::cos(d * (8 + 18 * ten)) * std::exp(-d * 3) * 0.12f;
        float X = b.left() + 8 + u * (b.width() - 16) + (v - 0.5f) * 14, Y = b.top() + 10 + v * (b.height() - 20) - z * b.height();
        if (i == 0) pb.moveTo(X, Y); else pb.lineTo(X, Y);
      }
      c->drawPath(pb.detach(), stroke(withAlpha(a.col, 0.3f + 0.6f * j / ny), 1.2f));
    }
    return;
  }
  if (t == "pno") {  // task PNO: a grand seen from above, strings fanning out over the keys
    float st = p.n({"strike"}, 0.4f), hd = p.n({"hard"}, 0.5f), sz = p.n({"size"}, 1.f);
    float kt = b.bottom() - b.height() * 0.22f, top = b.top() + 6 + (1 - sz) * b.height() * 0.25f;
    for (int i = 0; i < 22; ++i) {
      float u = (i + 0.5f) / 22, x0 = b.left() + 8 + u * (b.width() - 16);
      float x1 = b.left() + 8 + (0.15f + 0.8f * u) * (b.width() - 16);
      float yTop = top + u * (kt - top) * 0.55f;  // treble strings are shorter
      c->drawLine(x0, kt - 4, x1, yTop, stroke(withAlpha(a.col, 0.35f + 0.4f * (1 - u)), i < 6 ? 1.8f : 1.f));
    }
    float hy = kt - 4 - (kt - top) * 0.08f * (0.5f + st);  // hammer line at the strike point
    c->drawLine(b.left() + 8, hy, b.right() - 8, hy, stroke(withAlpha(a.th.ink, 0.35f + 0.5f * hd), 2));
    int nw = 26;
    float kw = (b.width() - 16) / nw;
    for (int k = 0; k < nw; ++k)
      c->drawRect(SkRect::MakeXYWH(b.left() + 8 + k * kw, kt, kw - 1, b.bottom() - 4 - kt), fill(withAlpha(a.th.ink, 0.75f)));
    for (int k = 0; k < nw - 1; ++k) {
      int m = k % 7;
      if (m == 2 || m == 6) continue;
      c->drawRect(SkRect::MakeXYWH(b.left() + 8 + (k + 0.68f) * kw, kt, kw * 0.62f, (b.bottom() - 4 - kt) * 0.6f), fill(withAlpha(a.col, 0.9f)));
    }
    return;
  }
  if (t == "fila") {  // a string between two bridges, plucked at `strike`
    float st = p.n({"strike"}, 0.3f), br = p.n({"bright", "hard"}, 0.5f);
    float y = b.centerY();
    for (int k = 0; k < 3; ++k)
      curve(c, b, withAlpha(a.col, 0.9f - k * 0.3f), 120, [&](float x) {
        float d = x < st ? x / st : (1 - x) / (1 - st);
        return 0.5f + (0.32f - 0.09f * k) * d * (k % 2 ? -1 : 1) + 0.02f * br * std::sin(x * 60);
      }, false, 1.6f);
    c->drawLine(b.left() + 6, y - 20, b.left() + 6, y + 20, stroke(a.th.ink, 2));
    c->drawLine(b.right() - 6, y - 20, b.right() - 6, y + 20, stroke(a.th.ink, 2));
    return;
  }
  // modes: lines at the object's ratios, heights falling with damping
  int modes = std::clamp((int)p.v({"modes"}, 16), 4, 48);
  float inh = p.n({"inh", "mtilt", "spread"}, 0.1f), damp = p.n({"damp", "mdec", "fb"}, 0.5f), mat = p.n({"mat", "tone", "imp"}, 0.5f);
  for (int i = 1; i <= modes; ++i) {
    float r = i * std::sqrt(1 + inh * 0.6f * i * i * 0.05f);
    float x = std::log(r) / std::log((float)modes * 2.2f);
    if (x > 1) break;
    float h = std::exp(-(i - 1) * (0.05f + 0.25f * (1 - mat))) * (0.4f + 0.6f * damp);
    float X = b.left() + 6 + x * (b.width() - 12);
    c->drawLine(X, b.bottom(), X, b.bottom() - h * b.height() * 0.92f, stroke(withAlpha(a.col, 0.35f + 0.6f * h), 2));
  }
}

void synth(SkCanvas* c, const SkRect& b, const PicArgs& a, const P& p);

// Orbit: balls on ellipses round a centre mass (count from `num`, size from `sc`)
void orbit(SkCanvas* c, const SkRect& b, const PicArgs& a, const P& p) {
  SkPoint m{b.centerX(), b.centerY()};
  int n = std::clamp((int)p.v({"num"}, 3), 1, 8);
  float sc = 0.4f + 0.6f * p.n({"sc"}, 0.5f), spd = p.n({"spd"}, 0.5f);
  c->drawCircle(m, 6, fill(mix(a.col, SK_ColorWHITE, 0.4f)));
  for (int i = 0; i < n; ++i) {
    float rx = b.width() * 0.46f * sc * (0.45f + 0.55f * (i + 1) / n), ry = rx * (0.35f + 0.25f * hash(i + 3));
    c->save();
    c->translate(m.x(), m.y());
    c->rotate(-20 + 35 * hash(i + 11));
    c->drawOval(SkRect::MakeLTRB(-rx, -ry, rx, ry), stroke(withAlpha(a.col, 0.35f), 1));
    float an = 2 * kPi * (hash(i + 7) + spd * 0.3f * i);
    c->drawCircle(rx * std::cos(an), ry * std::sin(an), 3.5f, fill(a.col));
    c->restore();
  }
}

// particle instruments (Emit, Vector Grain, Vector FM): particles with short trails
void particles(SkCanvas* c, const SkRect& b, const PicArgs& a, const P& p) {
  int n = 10 + (int)(p.n({"num", "rate1", "dens"}, 0.4f) * 40);
  float spd = p.n({"spd", "frc1", "rate1"}, 0.5f);
  int sd = seedOf(a.d.type);
  for (int i = 0; i < n; ++i) {
    float x = b.left() + hash(sd + i) * b.width(), y = b.top() + hash(sd + i + 100) * b.height();
    float an = hash(sd + i + 200) * 2 * kPi, L = 4 + 18 * spd * hash(sd + i + 300);
    c->drawLine(x, y, x - std::cos(an) * L, y - std::sin(an) * L, stroke(withAlpha(a.col, 0.35f), 1.2f));
    c->drawCircle(x, y, 2.2f, fill(withAlpha(a.col, 0.9f)));
  }
}

// FM6: six operators as lit columns (levels l1..l6) joined by the algorithm's lines
void fm6(SkCanvas* c, const SkRect& b, const PicArgs& a, const P& p) {
  float w = b.width() / 6;
  for (int i = 0; i < 6; ++i) {
    std::string k = "l" + std::to_string(i + 1);
    float h = p.d.param(k) ? (float)p.d.param(k)->toNorm(p.s.get(p.d, k)) : 0.5f;
    SkRect r = SkRect::MakeXYWH(b.left() + i * w + 4, b.bottom() - 18, w - 8, 14);
    c->drawRRect(SkRRect::MakeRectXY(r, 3, 3), fill(withAlpha(a.col, 0.25f + 0.7f * h)));
    float top = b.bottom() - 22 - h * (b.height() - 30);
    c->drawLine(r.centerX(), r.top(), r.centerX(), top, stroke(withAlpha(a.col, 0.8f), 2));
    if (i) c->drawLine(r.centerX() - w, r.top() - 2, r.centerX(), r.top() - 2, stroke(withAlpha(a.th.ink, 0.2f), 1));
  }
}

// Bounce: a ball's arcs getting lower
void bounce(SkCanvas* c, const SkRect& b, const PicArgs& a, const P& p) {
  float grav = p.n({"grav"}, 0.5f), dec = p.n({"dec", "bfol"}, 0.5f);
  float x = b.left() + 6, h = b.height() * 0.9f, w = b.width() * (0.18f + 0.12f * (1 - grav));
  c->drawLine(b.left(), b.bottom(), b.right(), b.bottom(), stroke(withAlpha(a.th.ink, 0.3f), 1));
  while (x < b.right() && h > 2) {
    SkPathBuilder pb;
    pb.moveTo(x, b.bottom());
    pb.quadTo(x + w / 2, b.bottom() - 2 * h, x + w, b.bottom());
    c->drawPath(pb.detach(), stroke(a.col, 1.6f));
    c->drawCircle(x + w, b.bottom() - 3, 3, fill(a.col));
    x += w;
    w *= 0.82f;
    h *= 0.45f + 0.4f * dec;
  }
}

// Proxima Centauri: a ship over a red dwarf, its beam lengthening with the charge
void proxima(SkCanvas* c, const SkRect& b, const PicArgs& a, const P& p) {
  int sd = 77;
  for (int i = 0; i < 40; ++i)
    c->drawCircle(b.left() + hash(sd + i) * b.width(), b.top() + hash(sd + i + 50) * b.height(), 0.6f + hash(i) * 0.9f,
                  fill(withAlpha(SK_ColorWHITE, 0.25f + 0.5f * hash(i + 9))));
  SkPoint star{b.right() - b.width() * 0.18f, b.top() + b.height() * 0.28f};
  SkColor sc[2] = {SkColorSetRGB(255, 120, 80), withAlpha(SkColorSetRGB(255, 80, 40), 0)};
  SkPaint g;
  g.setAntiAlias(true);
  if (ui::flatLook()) g.setColor(sc[0]);
  else g.setShader(SkGradientShader::MakeRadial(star, 26, sc, nullptr, 2, SkTileMode::kClamp));
  c->drawCircle(star, ui::flatLook() ? 11 : 26, g);
  float charge = p.n({"charge", "drift", "len"}, 0.5f);
  SkPoint s{b.left() + b.width() * 0.38f, b.top() + b.height() * 0.58f};
  SkPathBuilder ship;
  ship.moveTo(s.x() - 34, s.y()).lineTo(s.x() + 30, s.y() - 6).lineTo(s.x() + 40, s.y()).lineTo(s.x() + 30, s.y() + 6).close();
  SkPath sp = ship.detach();
  c->drawPath(sp, fill(mix(a.col, SK_ColorBLACK, 0.4f)));
  c->drawPath(sp, stroke(a.col, 1.3f));
  c->drawLine(s.x() - 12, s.y() - 3, s.x() - 22, s.y() - 14, stroke(a.col, 1.3f));
  c->drawLine(s.x() - 12, s.y() + 3, s.x() - 22, s.y() + 14, stroke(a.col, 1.3f));
  c->drawLine(s.x() + 40, s.y(), s.x() + 40 + 70 * charge, s.y() - 18 * charge, stroke(withAlpha(mix(a.col, SK_ColorWHITE, 0.5f), 0.9f), 2));
}

// Grid (modular): nodes and patch cables
void modular(SkCanvas* c, const SkRect& b, const PicArgs& a, const P&) {
  SkPoint pts[6];
  for (int i = 0; i < 6; ++i) pts[i] = {b.left() + b.width() * (0.15f + 0.35f * (i % 3)), b.top() + b.height() * (0.3f + 0.4f * (i / 3))};
  int links[][2] = {{0, 1}, {1, 2}, {0, 4}, {3, 4}, {4, 5}, {2, 5}};
  for (auto& l : links) {
    SkPathBuilder pb;
    pb.moveTo(pts[l[0]]).quadTo((pts[l[0]].x() + pts[l[1]].x()) / 2, std::max(pts[l[0]].y(), pts[l[1]].y()) + 18, pts[l[1]].x(), pts[l[1]].y());
    c->drawPath(pb.detach(), stroke(withAlpha(a.col, 0.6f), 1.6f));
  }
  for (auto& q : pts) {
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(q.x() - 10, q.y() - 7, 20, 14), 3, 3), fill(mix(a.col, SK_ColorBLACK, 0.5f)));
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(q.x() - 10, q.y() - 7, 20, 14), 3, 3), stroke(a.col, 1));
  }
}

void synth(SkCanvas* c, const SkRect& b, const PicArgs& a, const P& p) {
  const auto& t = a.d.type;
  if (t == "orb") return orbit(c, b, a, p);
  if (t == "emit" || t == "vgrain" || t == "vfm") return particles(c, b, a, p);
  if (t == "fm6") return fm6(c, b, a, p);
  if (t == "bball") return bounce(c, b, a, p);
  if (t == "acen") return proxima(c, b, a, p);
  if (t == "grid") return modular(c, b, a, p);
  grid(c, b, a.th, 6, 4);
  // the wave (top 60 %): shape by instrument kind, filtered by cutoff
  SkRect w = SkRect::MakeLTRB(b.left(), b.top() + 4, b.right(), b.top() + b.height() * 0.58f);
  float cut = p.n({"cutoff"}, 0.6f), res = p.n({"res"}, 0.2f);
  int kind = (t == "square" || t == "bass" || t == "psyb") ? 1 : (t == "sub" || t == "keys" || t == "pad" || t == "strings" || t == "orb") ? 2 : 0;
  int harm = 2 + (int)(cut * 18);
  curve(c, w, a.col, 180, [&](float x) {
    float ph = x * 2 * 2 * kPi, s = 0;
    if (kind == 2) s = std::sin(ph) + 0.15f * cut * std::sin(2 * ph);
    else
      for (int h = 1; h <= harm; ++h) {
        if (kind == 1 && h % 2 == 0) continue;
        float g = 1.f / h * (h == harm ? 1 + res * 2 : 1);
        s += (kind == 0 ? (h % 2 ? 1 : -1) : 1) * g * std::sin(h * ph);
      }
    return 0.5f + 0.38f * std::clamp(s * (kind == 2 ? 0.9f : 0.6f), -1.2f, 1.2f);
  }, false, 1.8f);
  // the envelope (bottom): A D S R
  SkRect e = SkRect::MakeLTRB(b.left() + 4, b.top() + b.height() * 0.64f, b.right() - 4, b.bottom() - 4);
  float A = p.n({"a"}, 0.1f), D = p.n({"d"}, 0.3f), S = p.v({"s"}, 0.6f), R = p.n({"r"}, 0.3f);
  float tot = A + D + 0.5f + R;
  float xa = A / tot, xd = (A + D) / tot, xs = (A + D + 0.5f) / tot;
  curve(c, e, withAlpha(a.col, 0.85f), 120, [&](float x) {
    if (x < xa) return xa > 0 ? x / xa : 1.f;
    if (x < xd) return 1 - (1 - S) * (x - xa) / std::max(1e-3f, xd - xa);
    if (x < xs) return S;
    return S * (1 - (x - xs) / std::max(1e-3f, 1 - xs));
  }, true, 1.4f);
}

void drums(SkCanvas* c, const SkRect& b, const PicArgs& a, const P& p) {
  const auto& t = a.d.type;
  if (t == "quasar") {  // the black hole drum machine: the Black Hole's disc
    P q{a.d, a.s};
    space(c, b, PicArgs{*Catalog::get().fx("bhole"), DeviceState::fresh(*Catalog::get().fx("bhole"), "q"), a.col, a.th, a.thumb}, q);
    return;
  }
  if (t != "drums") {  // one drum: its hit, a falling pitch that dies away
    float tune = p.n({"tune", "pitch", "freq"}, 0.4f), sweep = p.n({"sweep", "start", "bend"}, 0.5f);
    float len = p.n({"len", "dec", "decay", "tail", "nd"}, 0.4f), noise = p.n({"noise", "snap", "bursts", "rattle"}, 0.2f);
    bool noisy = t == "zhat" || t == "zclap" || t == "zsnare";
    int sd = seedOf(t);
    SkPathBuilder pb;
    float ph = 0;
    int n = (int)b.width();
    for (int i = 0; i <= n; ++i) {
      float x = i / (float)n;
      float env = std::exp(-x * (2.5f + 9 * (1 - len))) * std::min(1.f, x * 80);
      float f = (2 + 10 * tune) * (1 + 6 * sweep * std::exp(-x * 14));
      ph += f / n * 2 * kPi * 3;
      float v = std::sin(ph) * (noisy ? 0.35f : 1.f) + (noisy || noise > 0.3f ? (hash(sd + i) - 0.5f) * 2 * (noisy ? 0.9f : noise * 0.5f) : 0);
      float X = b.left() + x * b.width(), Y = b.centerY() - v * env * b.height() * 0.45f;
      if (i == 0) pb.moveTo(X, Y); else pb.lineTo(X, Y);
    }
    c->drawPath(pb.detach(), stroke(a.col, 1.3f));
    return;
  }
  // a 16-step pattern of the kit's voices; the decay knob lengthens the hits
  int sd = seedOf(a.d.type);
  float dec = p.n({"d", "r"}, 0.4f);
  int rows = a.d.type == "drums" || a.d.type == "quasar" ? 4 : 1;
  float rh = b.height() / rows;
  for (int r = 0; r < rows; ++r)
    for (int i = 0; i < 16; ++i) {
      bool on = rows == 1 ? (i % 4 == 0 || hash(sd + i) > 0.8f) : hash(sd + r * 31 + i) > (r == 0 ? 0.7f : 0.55f) || (r == 0 && i % 4 == 0);
      SkRect cell = SkRect::MakeXYWH(b.left() + i * b.width() / 16 + 1.5f, b.top() + r * rh + 2, b.width() / 16 - 3, rh - 4);
      c->drawRRect(SkRRect::MakeRectXY(cell, 2, 2), fill(on ? withAlpha(a.col, 0.5f + 0.4f * dec) : withAlpha(a.th.ink, 0.06f)));
    }
}

void sampler(SkCanvas* c, const SkRect& b, const PicArgs& a, const P& p) {
  int sd = seedOf(a.d.type);
  float A = p.n({"a"}, 0.05f), R = p.n({"r"}, 0.3f);
  int n = (int)b.width() / 2;
  for (int i = 0; i < n; ++i) {
    float x = i / (float)n;
    float env = std::min(1.f, x / std::max(0.02f, A * 0.5f)) * std::exp(-x * (1 + 3 * (1 - R)));
    float h = env * (0.3f + 0.7f * hash(sd + i)) * b.height() * 0.45f;
    float X = b.left() + i * 2;
    c->drawLine(X, b.centerY() - h, X, b.centerY() + h, stroke(withAlpha(a.col, 0.75f), 1.4f));
  }
}

void plugin(SkCanvas* c, const SkRect& b, const PicArgs& a, const P&) {
  // Ilja, 23 Dec 2026: the device shows the plug-in as the Browser does (its window, its logo or its initials); it is the door to its window
  if (!a.thumb) if (const DeviceDef* d = Catalog::get().find(plugKind(a.s), a.s.inst)) { drawPlugPic(c, a.r, *d, 6); return; }
  SkRect r = b.makeInset(b.width() * 0.3f, b.height() * 0.25f);
  if (!a.thumb) r.offset(0, -b.height() * 0.08f);  // above the button that opens it
  c->drawRRect(SkRRect::MakeRectXY(r, 6, 6), stroke(withAlpha(a.col, 0.8f), 2));
  c->drawLine(r.left(), r.top() + 10, r.right(), r.top() + 10, stroke(withAlpha(a.col, 0.6f), 1.5f));
}
}  // namespace

void drawNotePicture(SkCanvas* c, const SkRect& b, const PicArgs& a) { notePicture(c, b, a); }

void drawPicture(SkCanvas* c, const SkRect& r, const PicArgs& args) {
  PicArgs a = args;
  a.r = r;
  // in the browser an instrument shows its emblem, not a small copy of its picture
  if (a.thumb && a.d.inst && drawEmblem(c, r, a.d.type)) return;
  if (a.thumb && a.d.plug()) { drawPlugPic(c, r, a.d, 6, PlugTile::Logo); return; }  // a plug-in: its logo, or the mark of what it does
  // the screen: dark sunk-in glass, the device colour as a faint glow from below; in the flat look one dark surface
  SkRRect rr = SkRRect::MakeRectXY(r, 6, 6);
  c->save();
  c->clipRRect(rr, true);
  SkColor base = a.th.light ? ui::pageC(0xff0b0c10) : mix(a.th.display, SK_ColorBLACK, 0.45f);
  c->drawColor(base);
  if (!ui::flatLook()) {
    SkColor cs[2] = {withAlpha(a.col, 0.14f), withAlpha(a.col, 0)};
    SkPaint g;
    g.setShader(SkGradientShader::MakeRadial({r.centerX(), r.bottom()}, r.width() * 0.75f, cs, nullptr, 2, SkTileMode::kClamp));
    c->drawRect(r, g);
  }
  SkRect in = r.makeInset(a.thumb ? 6 : 10, a.thumb ? 6 : 10);
  P p{a.d, a.s};
  switch (a.d.family) {
    case Family::Dynamics: dynamics(c, in, a, p); break;
    case Family::Eq: eq(c, in, a, p); break;
    case Family::Delay: delay(c, in, a, p); break;
    case Family::Space: space(c, in, a, p); break;
    case Family::Modulation: modulation(c, in, a, p); break;
    case Family::Drive: drive(c, in, a, p); break;
    case Family::Analysis: analysis(c, in, a, p); break;
    case Family::Stereo: stereo(c, in, a, p); break;
    case Family::Midi: midi(c, in, a, p); break;
    case Family::Pitch: pitch(c, in, a, p); break;
    case Family::Physical: physical(c, in, a, p); break;
    case Family::Synth: case Family::Bass: synth(c, in, a, p); break;
    case Family::Drums: drums(c, in, a, p); break;
    case Family::Sampler:
      if (a.d.type == "emit" || a.d.type == "vgrain") particles(c, in, a, p); else sampler(c, in, a, p);
      break;
    case Family::Plugin: plugin(c, in, a, p); break;
  }
  if (ui::flatLook()) { c->restore(); return; }  // no glass over it
  // glass: top sheen and an inner edge
  SkPoint pts[2] = {{0, r.top()}, {0, r.top() + r.height() * 0.35f}};
  SkColor sh[2] = {SkColorSetARGB(a.th.light ? 40 : 22, 255, 255, 255), SK_ColorTRANSPARENT};
  SkPaint s;
  s.setShader(SkGradientShader::MakeLinear(pts, sh, nullptr, 2, SkTileMode::kClamp));
  c->drawRect(r, s);
  c->restore();
  c->drawRRect(rr, stroke(SkColorSetARGB(a.th.light ? 60 : 140, 0, 0, 0), 1));
}

namespace stepmap {
SkRect inner(const SkRect& r) { return r.makeInset(8, 12); }
SkRect bars(const SkRect& in) { return SkRect::MakeLTRB(in.left(), in.top(), in.right(), in.bottom() - 24); }
int step(const SkRect& in, float x) { return std::clamp((int)std::floor((x - in.left()) / in.width() * 16), 0, 15); }
}

namespace eqmap {
SkRect inner(const SkRect& r) { return r.makeInset(10, 10); }
float x(const SkRect& in, double hz) { return in.left() + in.width() * (float)(std::log(std::clamp(hz, 20.0, 20000.0) / 20) / std::log(1000.0)); }
double hz(const SkRect& in, float x) { return 20 * std::pow(1000.0, std::clamp((x - in.left()) / in.width(), 0.f, 1.f)); }
float yFree(const SkRect& in, double db, double half) { return in.centerY() - in.height() * (float)(std::clamp(db, -2.5 * half, 2.5 * half) / (2 * half)); }
float y(const SkRect& in, double db, double half) { return yFree(in, std::clamp(db, -half, half), half); }
double db(const SkRect& in, float y, double half) { return std::clamp((in.centerY() - y) / in.height() * 2 * half, -half, half); }
SkColor bandColor(int i) {
  static const SkColor c[12] = {0xffff6b6b, 0xffff9a3c, 0xfff5c84c, 0xffc6e05a, 0xff3ecf8e, 0xff2ad4c0,
                                0xff4cc9f0, 0xff4c8dff, 0xff7b7bff, 0xffb583ff, 0xffe57bff, 0xffff7bb8};
  return c[((i % 12) + 12) % 12];
}
}  // namespace eqmap

void drawEqCurve(SkCanvas* c, const SkRect& r, const std::vector<Band>& bands, SkColor col, const ui::Theme& th) {
  c->save();
  c->clipRect(r);
  for (double hz : {100.0, 1000.0, 10000.0}) c->drawRect(SkRect::MakeXYWH(eqmap::x(r, hz), r.top(), 1, r.height()), fill(withAlpha(th.ink, 0.08f)));
  c->drawRect(SkRect::MakeXYWH(r.left(), std::floor(r.centerY()), r.width(), 1), fill(withAlpha(th.ink, bands.empty() ? 0.3f : 0.14f)));
  if (!bands.empty())
    curve(c, r, col, std::max(24, (int)r.width()), [&](float x) {
      double d = 0;
      const double hz = eqmap::hz(r, r.left() + x * r.width());
      for (auto& q : bands) d += q.db(hz);
      return 0.5f + (float)d / 36;
    }, true, 1.4f);
  c->restore();
}

TouchPair touchPair(const DeviceDef& d) {
  if (d.type == "eq") return {};  // the EQ's picture moves bands instead
  auto pick = [&](std::initializer_list<const char*> ks) -> const ParamDef* {
    for (auto* k : ks)
      if (auto* p = d.param(k)) return p;
    return nullptr;
  };
  TouchPair t;
  switch (d.family) {
    case Family::Dynamics: t = {pick({"threshold", "thr", "th", "t1", "depth", "amt", "ceil", "gain"}), pick({"ratio", "r1", "shape", "makeup", "knee", "up", "sustain", "out"})}; break;
    case Family::Eq: t = {pick({"freq", "cutoff"}), pick({"q", "res", "fb", "out"})}; break;
    case Family::Delay: t = {pick({"time", "timeR", "ms", "stop", "size"}), pick({"feedback", "fb", "rep", "decay", "bounce"})}; break;
    case Family::Space: t = {pick({"decay", "size", "mass", "pos"}), pick({"mix", "damp", "dens", "hor"})}; break;
    case Family::Modulation: t = {pick({"rate", "spd", "lrate", "lfoRate", "shift"}), pick({"depth", "dep", "amt", "fb", "mix"})}; break;
    case Family::Drive: t = {pick({"drive", "d1", "gain", "crunch", "bits"}), pick({"mix", "tone", "bias", "out"})}; break;
    case Family::Stereo: if (d.type == "util") { t = {pick({"pan"}), pick({"width"})}; break; }
      t = {pick({"w2", "width", "deg", "ms", "m1"}), pick({"out", "hz", "m2"})}; break;
    case Family::Midi: t = {pick({"gate", "strum", "len", "grav"}), pick({"oct", "vel", "range", "mass"})}; break;
    case Family::Pitch: t = {pick({"pitch", "shift", "tune", "morph", "corr", "in"}), pick({"formant", "fm", "amount", "body", "mix"})}; break;
    case Family::Physical: t = {pick({"px", "cx", "strike", "size", "imp", "amt"}), pick({"py", "cy", "damp", "tens", "bright", "morph", "pitch"})}; break;
    case Family::Synth: case Family::Bass: case Family::Drums: case Family::Sampler: t = {pick({"cutoff"}), pick({"res"})}; break;
    default: break;
  }
  int n = 0;
  for (auto& p : d.params) {  // fall back to the first two dials
    if (!p.dial) continue;
    if (!t.x && n == 0) t.x = &p;
    else if (!t.y && &p != t.x) { t.y = &p; break; }
    ++n;
  }
  return t;
}

}  // namespace fn::dev
