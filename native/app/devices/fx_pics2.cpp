// Fortuan Native: more effects with a picture you can take hold of (Ilja, 22 Dec 2026: change things on the visual
// part). The same touch engine as fx_pics.cpp: a picture says how it is drawn and where its grab points are. Pure
// functions of the device's values: nothing is drawn while nothing changes, and nothing here has a timer.
//   Filters          what the filter lets through over the frequencies. The dot on the curve is the cutoff (left and
//   (Low-pass,       right) and the resonance (up and down); the Auto Filter also shows how far its LFO sweeps
//   Auto, Filter)
//   Limiter          level in to level out: the gain lifts the line, the ceiling stops it
//   Gate             level in to level out: under the threshold the sound falls to the floor (or along the ratio)
//   Drive            the bend the sound goes through: more drive bends it harder, the bias moves it off the middle
//   Glue Compressor  the level curve with the threshold and the make-up on it
//   Chorus, Phaser   the wave that moves the sound: how long one wave is and how deep it goes
#include <algorithm>
#include <cmath>

#include "devices/inst_pics_kit.h"

namespace fn::dev {
using namespace pic;

namespace {

constexpr SkColor kAmber = 0xffffb454, kSoft = 0xff8fb4ff;

// ================================================================================================= Filters
struct FiltBox {
  float L, R, T, B;
  double f, fLo, fHi, q, sweep = 0;
  std::string qk, kind = "lp";
  ParamDef qp;
  bool steep = false, hasQ = false;
  FiltBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 24; B = z.height() - 20;
    f = v("freq", 1000); fLo = lo(d, "freq", 20); fHi = hi(d, "freq", 20000);
    qk = d.param("q") ? "q" : "res";
    if (const ParamDef* p = d.param(qk)) { qp = *p; hasQ = true; }
    const double raw = v(qk.c_str(), 1);
    q = qp.unit == "%" ? .5 + raw / 100 * 11.5 : std::max(.1, raw);  // the peak's sharpness the curve is drawn with
    if (d.type == "afilt") {
      const std::string t = v.text("type", "lp12");
      kind = t.rfind("lp", 0) == 0 ? "lp" : t.rfind("hp", 0) == 0 ? "hp" : t == "formant" ? "bp" : t;
      steep = t == "lp24" || t == "hp24";
      sweep = v("lamt", 0);
    } else if (d.type == "filter2") {
      const std::string m = v.text("model", "ladder");
      kind = m == "comb" || m == "formant" ? "bp" : v.text("mode", "lp");
      steep = m == "ladder" || m == "diode" || m == "svf24";
    }
  }
  float x(double hz) const { return L + (R - L) * (float)(std::log(clampd(hz, 20, 20000) / 20) / std::log(1000.)); }
  double hz(float px) const { return 20 * std::pow(1000., clampd((px - L) / (R - L), 0, 1)); }
  float y(double db) const { return T + (B - T) * (float)((24 - clampd(db, -60, 24)) / 66); }  // under -42 dB it leaves the picture
  double db(double hz) const {
    const double w = hz / f, w2 = w * w, den = std::sqrt((1 - w2) * (1 - w2) + w2 / (q * q));
    double m = 1;
    if (kind == "hp") m = w2 / den * (steep ? w2 / std::sqrt(1 + w2 * w2) : 1);
    else if (kind == "bp") m = (w / q) / den;
    else if (kind == "notch") m = std::fabs(1 - w2) / den;
    else if (kind == "peak") m = 1 + std::min(4., q) * (w / q) / den;
    else m = 1 / den * (steep ? 1 / std::sqrt(1 + w2 * w2) : 1);
    return 20 * std::log10(std::max(1e-4, m));
  }
  float dotY() const { return std::clamp(y(db(f)), T + 5, B - 5); }
};

void filtPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  FiltBox F(a.d, v, z);
  const SkColor col = a.col;
  for (double hz : {100., 1000., 10000.}) {
    vline(c, F.x(hz), F.T, F.B + 3, stroke(white(.05f), 1));
    text(c, a, hz < 1000 ? "100" : hz < 10000 ? "1k" : "10k", F.x(hz) + 2, F.B + 11, white(.24f), 8);
  }
  hline(c, F.y(0), F.L, F.R, stroke(white(.12f), 1, true, 2, 3));
  hline(c, F.B, F.L, F.R, stroke(white(.12f), 1));
  if (F.sweep > .5) {  // how far the LFO carries the cutoff: up to four octaves each way (dev_filt.h: 4800 cents)
    const double oct = F.sweep / 100 * 4;
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(F.x(F.f / std::pow(2., oct)), F.B - 4, F.x(F.f * std::pow(2., oct)), F.B - 1), 1.5f, 1.5f), fill(withAlpha(kSoft, .55f)));
  }
  SkPathBuilder p;
  for (int i = 0; i <= 160; ++i) {
    const double hz = 20 * std::pow(1000., i / 160.);
    const float X = F.x(hz), Y = F.y(F.db(hz));
    if (i) p.lineTo(X, Y); else p.moveTo(X, Y);
  }
  c->save();
  c->clipRect(SkRect::MakeLTRB(F.L, F.T - 2, F.R, F.B - 1));
  area(c, p, F.L, F.R, F.B, down(F.T, F.B, withAlpha(col, .32f), withAlpha(col, .03f)), stroke(col, 2));
  c->restore();
  vline(c, F.x(F.f), F.dotY(), F.B, stroke(withAlpha(col, .4f), 1, true, 3, 3));
  text(c, a, "PASSES", F.L, 13, col, 8.5f, 0, true);
  text(c, a, hzText(F.f), F.L + 44, 13, white(.5f), 9);
}

void filtHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  FiltBox F(d, v, z);
  const std::string qk = F.qk;
  const double raw = v(qk.c_str(), 1);
  std::vector<std::string> keys{"freq"};
  if (F.hasQ) keys.push_back(qk);
  // left and right: the cutoff, where the pointer is. Up and down: the resonance, by how far it moved
  o.push_back(handle("cut", F.x(F.f), F.dotY(), d.color, "Cutoff " + hzText(F.f) + (F.hasQ ? " \xC2\xB7 " + F.qp.label + " " + F.qp.format(raw) : std::string()), keys,
                     [F, qk, raw](DeviceState& s, SkPoint p, SkPoint by) {
                       s.v["freq"] = clampd(F.hz(p.x()), F.fLo, F.fHi);
                       if (F.hasQ) s.v[qk] = clampd(F.qp.fromNorm(clampd(F.qp.toNorm(raw) - by.y() / (F.B - F.T) * 1.3, 0, 1)), F.qp.lo, F.qp.hi);
                     }));
  if (d.param("lamt")) {  // the far end of the LFO's sweep
    const double oct = std::max(.06, F.sweep / 100 * 4);
    PicHandle h = handle("sweep", F.x(F.f * std::pow(2., oct)), F.B - 2, kSoft, "LFO amount " + pct(F.sweep), {"lamt"},
                         [F](DeviceState& s, SkPoint p, SkPoint) { s.v["lamt"] = clampd(std::log2(std::max(1e-6, F.hz(p.x()) / F.f)) / 4 * 100, 0, 100); });
    h.look = PicHandle::Ring;
    h.reach = 9;
    o.push_back(h);
  }
}

// ================================================================================================= level in to level out
// One square for the three devices that are a line of level in against level out: the Limiter, the Gate and the Glue
// Compressor. lo..hi dB on both sides.
struct LevBox {
  float L, T, S;
  double lo, hi;
  LevBox(SkSize z, double lo_, double hi_) : lo(lo_), hi(hi_) {
    S = std::min(z.width() - 20, z.height() - 22 - 16);
    L = (z.width() - S) / 2; T = 22;
  }
  float x(double db) const { return L + S * (float)((clampd(db, lo, hi) - lo) / (hi - lo)); }
  float y(double db) const { return T + S * (float)((hi - clampd(db, lo, hi)) / (hi - lo)); }
  double atX(float px) const { return lo + clampd((px - L) / S, 0, 1) * (hi - lo); }
  double atY(float py) const { return hi - clampd((py - T) / S, 0, 1) * (hi - lo); }
};

template <class F>
void levelCurve(SkCanvas* c, const PicArgs& a, const LevBox& B, const char* title, const std::string& says, F out) {
  const SkColor col = a.col;
  for (int i = 1; i < 4; ++i) {
    const double g = B.lo + (B.hi - B.lo) * i / 4;
    vline(c, B.x(g), B.T, B.T + B.S, stroke(white(.05f), 1));
    hline(c, B.y(g), B.L, B.L + B.S, stroke(white(.05f), 1));
  }
  c->drawRect(SkRect::MakeXYWH(B.L, B.T, B.S, B.S), stroke(white(.1f), 1));
  c->drawLine(B.x(B.lo), B.y(B.lo), B.x(B.hi), B.y(B.hi), stroke(white(.16f), 1, true, 2, 3));  // no change
  SkPathBuilder p;
  for (int i = 0; i <= 160; ++i) {
    const double in = B.lo + (B.hi - B.lo) * i / 160.;
    const float X = B.x(in), Y = B.y(out(in));
    if (i) p.lineTo(X, Y); else p.moveTo(X, Y);
  }
  c->save();
  c->clipRect(SkRect::MakeXYWH(B.L, B.T, B.S, B.S));
  area(c, p, B.L, B.L + B.S, B.T + B.S, down(B.T, B.T + B.S, withAlpha(col, .30f), withAlpha(col, .02f)), stroke(col, 2));
  c->restore();
  const float w = text(c, a, title, B.L, 13, col, 8.5f, 0, true);
  text(c, a, says, B.L + w + 6, 13, white(.5f), 9);
  text(c, a, "in \xE2\x86\x92", B.L + B.S, B.T + B.S + 11, white(.32f), 8, 2);
}

// ---- Limiter
struct LimBox : LevBox {
  double gain, ceil;
  LimBox(const V& v, SkSize z) : LevBox(z, -36, 6) { gain = v("gain", 0); ceil = v("ceil", -.3); }
  double out(double in) const { return std::min(in + gain, ceil); }
};

void limPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  LimBox B(v, z);
  hline(c, B.y(B.ceil), B.L, B.L + B.S, stroke(withAlpha(kAmber, .6f), 1, true, 3, 3));
  levelCurve(c, a, B, "LEVEL", fmt("+%.1f dB into %.1f dB", B.gain, B.ceil), [&](double in) { return B.out(in); });
}

void limHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  LimBox B(v, z);
  const double cLo = lo(d, "ceil", -12), cHi = hi(d, "ceil", 0), gLo = lo(d, "gain", 0), gHi = hi(d, "gain", 24);
  o.push_back(handle("ceil", B.x(2), B.y(B.ceil), kAmber, fmt("Ceiling %.1f dB", B.ceil), {"ceil"},
                     [B, cLo, cHi](DeviceState& s, SkPoint p, SkPoint) { s.v["ceil"] = clampd(B.atY(p.y()), cLo, cHi); }));
  const double at = -30;  // a point low on the line: lifting it is more gain
  o.push_back(handle("gain", B.x(at), B.y(B.out(at)), d.color, fmt("Gain +%.1f dB", B.gain), {"gain"},
                     [B, at, gLo, gHi](DeviceState& s, SkPoint p, SkPoint) { s.v["gain"] = clampd(B.atY(p.y()) - at, gLo, gHi); }));
}

// ---- Gate
struct GateBox : LevBox {
  double thr, hyst, floor, ratio;
  bool expander;
  GateBox(const V& v, SkSize z) : LevBox(z, -80, 0) {
    thr = v("thr", -40); hyst = v("hyst", 4); floor = v("floor", -80); ratio = v("ratio", 2);
    expander = v.text("mode", "gate") == "expander";
  }
  double out(double in) const {
    if (in >= thr) return in;
    return expander ? std::max(in + floor, thr + (in - thr) * ratio) : in + floor;
  }
  double low() const { return std::max(-76., thr - 14); }  // where the second grab point sits on the line
};

void gatePaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  GateBox B(v, z);
  c->drawRect(SkRect::MakeLTRB(B.x(-80), B.T, B.x(B.thr), B.T + B.S), fill(white(.03f)));  // closed
  vline(c, B.x(B.thr), B.T, B.T + B.S, stroke(withAlpha(a.col, .45f), 1, true, 3, 3));
  if (B.hyst > .2) vline(c, B.x(B.thr - B.hyst), B.T, B.T + B.S, stroke(withAlpha(kSoft, .4f), 1, true, 1, 3));
  levelCurve(c, a, B, B.expander ? "EXPANDER" : "GATE", fmt("opens at %.0f dB", B.thr), [&](double in) { return B.out(in); });
}

void gateHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  GateBox B(v, z);
  const double tLo = lo(d, "thr", -80), tHi = hi(d, "thr", 0);
  o.push_back(handle("thr", B.x(B.thr), B.y(B.thr), d.color, fmt("Threshold %.1f dB", B.thr), {"thr"},
                     [B, tLo, tHi](DeviceState& s, SkPoint p, SkPoint) { s.v["thr"] = clampd(B.atX(p.x()), tLo, tHi); }));
  const double at = B.low();
  if (B.expander) {
    const double rLo = lo(d, "ratio", 1.1), rHi = hi(d, "ratio", 10);
    o.push_back(handle("ratio", B.x(at), B.y(B.out(at)), kAmber, fmt("Ratio %.1f:1", B.ratio), {"ratio"},
                       [B, at, rLo, rHi](DeviceState& s, SkPoint p, SkPoint) { s.v["ratio"] = clampd((B.thr - B.atY(p.y())) / std::max(1., B.thr - at), rLo, rHi); }));
  } else {
    const double fLo = lo(d, "floor", -80), fHi = hi(d, "floor", 0);
    o.push_back(handle("floor", B.x(at), B.y(B.out(at)), kAmber, fmt("Floor %.0f dB", B.floor), {"floor"},
                       [B, at, fLo, fHi](DeviceState& s, SkPoint p, SkPoint) { s.v["floor"] = clampd(B.atY(p.y()) - at, fLo, fHi); }));
  }
  const double hHi = hi(d, "hyst", 24);
  PicHandle h = handle("hyst", B.x(B.thr - B.hyst), B.T + B.S - 3, kSoft, fmt("Hysteresis %.1f dB: closes this much lower", B.hyst), {"hyst"},
                       [B, hHi](DeviceState& s, SkPoint p, SkPoint) { s.v["hyst"] = clampd(B.thr - B.atX(p.x()), 0, hHi); });
  h.look = PicHandle::Ring;
  h.reach = 9;
  o.push_back(h);
}

// ---- Glue Compressor
struct GlueBox : LevBox {
  double thr, ratio, makeup, range;
  GlueBox(const V& v, SkSize z) : LevBox(z, -48, 12) {
    thr = v("thr", -10); makeup = v("makeup", 0); range = v("range", 24);
    ratio = std::max(1., std::atof(v.text("ratio", "4").c_str()));
  }
  double out(double in) const {  // before make-up: over the threshold along the ratio, never more than Range down
    if (in <= thr) return in;
    return std::max(in - range, thr + (in - thr) / ratio);
  }
};

void gluePaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  GlueBox B(v, z);
  c->drawRect(SkRect::MakeLTRB(B.x(B.thr), B.T, B.L + B.S, B.T + B.S), fill(withAlpha(a.col, .07f)));
  vline(c, B.x(B.thr), B.T, B.T + B.S, stroke(withAlpha(a.col, .45f), 1, true, 3, 3));
  levelCurve(c, a, B, "LEVEL", fmt("%.0f : 1 over %.0f dB", B.ratio, B.thr), [&](double in) { return B.out(in) + B.makeup; });
}

void glueHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  GlueBox B(v, z);
  const double tLo = lo(d, "thr", -40), tHi = hi(d, "thr", 0), mLo = lo(d, "makeup", 0), mHi = hi(d, "makeup", 24);
  o.push_back(handle("thr", B.x(B.thr), B.y(B.thr + B.makeup), d.color, fmt("Threshold %.1f dB", B.thr), {"thr"},
                     [B, tLo, tHi](DeviceState& s, SkPoint p, SkPoint) { s.v["thr"] = clampd(B.atX(p.x()), tLo, tHi); }));
  const double at = -42;  // a point low on the line: lifting it is more make-up
  PicHandle h = handle("makeup", B.x(at), B.y(at + B.makeup), kAmber, fmt("Make-up +%.1f dB", B.makeup), {"makeup"},
                       [B, at, mLo, mHi](DeviceState& s, SkPoint p, SkPoint) { s.v["makeup"] = clampd(B.atY(p.y()) - at, mLo, mHi); });
  h.look = PicHandle::Ring;
  h.reach = 9;
  o.push_back(h);
}

// ================================================================================================= Drive
// The bend every sample goes through: straight in the middle when the drive is low, flat at the ends when it is high.
struct DriveBox {
  float L, T, S;
  double drive, bias, k, b;
  DriveBox(const V& v, SkSize z) {
    S = std::min(z.width() - 20, z.height() - 22 - 16);
    L = (z.width() - S) / 2; T = 22;
    drive = v("drive", 30); bias = v("bias", 0);
    k = 1 + drive / 100 * 9; b = bias / 100 * .5;
  }
  float x(double in) const { return L + S * (float)((clampd(in, -1, 1) + 1) / 2); }
  float y(double out) const { return T + S * (float)((1 - clampd(out, -1, 1)) / 2); }
  double inAt(float px) const { return clampd((px - L) / S, 0, 1) * 2 - 1; }
  double out(double in) const { return (std::tanh(k * (in + b)) - std::tanh(k * b)) / std::tanh(k); }
};

void drivePaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  DriveBox B(v, z);
  const SkColor col = a.col;
  c->drawRect(SkRect::MakeXYWH(B.L, B.T, B.S, B.S), stroke(white(.1f), 1));
  vline(c, B.x(0), B.T, B.T + B.S, stroke(white(.06f), 1));
  hline(c, B.y(0), B.L, B.L + B.S, stroke(white(.06f), 1));
  c->drawLine(B.x(-1), B.y(-1), B.x(1), B.y(1), stroke(white(.16f), 1, true, 2, 3));  // no change
  SkPathBuilder p;
  for (int i = 0; i <= 120; ++i) {
    const double in = -1 + i / 60.;
    if (i) p.lineTo(B.x(in), B.y(B.out(in))); else p.moveTo(B.x(in), B.y(B.out(in)));
  }
  c->save();
  c->clipRect(SkRect::MakeXYWH(B.L, B.T, B.S, B.S));
  c->drawPath(p.detach(), stroke(col, 2));
  c->restore();
  const float w = text(c, a, "BEND", B.L, 13, col, 8.5f, 0, true);
  text(c, a, pct(B.drive) + (std::fabs(B.bias) > .5 ? fmt(" \xC2\xB7 bias %+.0f%%", B.bias) : std::string()), B.L + w + 6, 13, white(.5f), 9);
  text(c, a, "in \xE2\x86\x92", B.L + B.S, B.T + B.S + 11, white(.32f), 8, 2);
}

void driveHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  DriveBox B(v, z);
  const double dLo = lo(d, "drive", 0), dHi = hi(d, "drive", 100), bLo = lo(d, "bias", -100), bHi = hi(d, "bias", 100);
  const double at = .35;  // a point on the rising part: lifting it is more drive
  o.push_back(handle("drive", B.x(at), B.y(B.out(at)), d.color, "Drive " + pct(B.drive), {"drive"},
                     [B, dLo, dHi](DeviceState& s, SkPoint, SkPoint by) { s.v["drive"] = clampd(B.drive - by.y() / B.S * 220, dLo, dHi); }));
  // the middle of the bend: where the wave is treated the same up and down. Left and right moves it off centre
  PicHandle h = handle("bias", B.x(-B.b), B.y(B.out(-B.b)), kSoft, fmt("Bias %+.0f%%", B.bias), {"bias"},
                       [B, bLo, bHi](DeviceState& s, SkPoint p, SkPoint) { s.v["bias"] = clampd(-B.inAt(p.x()) / .5 * 100, bLo, bHi); });
  h.look = PicHandle::Ring;
  h.reach = 9;
  o.push_back(h);
}

// ================================================================================================= Chorus, Phaser
// The wave that moves the sound. The faster it is, the more waves fit the picture; the deeper, the higher they are.
struct WaveBox {
  float L, R, T, B, mid, amp;
  double rate, depth, n, waves;
  ParamDef rp;
  WaveBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 26; B = z.height() - 20;
    mid = (T + B) / 2; amp = (B - T) / 2 - 4;
    rate = v("rate", .5); depth = v("depth", 50);
    if (const ParamDef* p = d.param("rate")) rp = *p;
    n = rp.toNorm(rate);
    waves = 1 + 7 * n;  // one wave across the picture at the slowest, eight at the fastest
  }
  float endOfFirst() const { return L + (R - L) * (float)(1 / waves); }
  double normAt(float px) const { return clampd(((R - L) / std::max(1.f, px - L) - 1) / 7, 0, 1); }
  float top() const { return mid - amp * (float)(depth / 100); }
};

void wavePaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  WaveBox W(a.d, v, z);
  const SkColor col = a.col;
  const bool tri = v.text("shape", "sine") == "triangle";
  hline(c, W.mid, W.L, W.R, stroke(white(.12f), 1, true, 2, 3));
  hline(c, W.mid - W.amp, W.L, W.R, stroke(white(.05f), 1));
  hline(c, W.mid + W.amp, W.L, W.R, stroke(white(.05f), 1));
  SkPathBuilder p;
  for (int i = 0; i <= 240; ++i) {
    const double u = i / 240. * W.waves, ph = u - std::floor(u);
    const double s = tri ? (ph < .25 ? ph * 4 : ph < .75 ? 2 - ph * 4 : ph * 4 - 4) : std::sin(ph * 6.283185307179586);
    const float X = W.L + (W.R - W.L) * (float)(i / 240.), Y = W.mid - W.amp * (float)(W.depth / 100 * s);
    if (i) p.lineTo(X, Y); else p.moveTo(X, Y);
  }
  c->drawPath(p.detach(), stroke(col, 2));
  // one wave, marked under the line
  hline(c, W.B + 4, W.L, W.endOfFirst(), stroke(withAlpha(kSoft, .7f), 1.5f));
  text(c, a, "one wave " + (W.rate >= 1 ? fmt("%.0f ms", 1000 / W.rate) : fmt("%.2f s", 1 / W.rate)), W.L, W.B + 15, white(.32f), 8);
  const float w = text(c, a, "MOVES", W.L, 13, col, 8.5f, 0, true);
  text(c, a, fmt(W.rate >= 1 ? "%.1f Hz" : "%.2f Hz", W.rate) + " \xC2\xB7 " + pct(W.depth), W.L + w + 6, 13, white(.5f), 9);
}

void waveHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  WaveBox W(d, v, z);
  const double dLo = lo(d, "depth", 0), dHi = hi(d, "depth", 100);
  // the first crest: up and down is the depth
  o.push_back(handle("depth", W.L + (W.endOfFirst() - W.L) / 4, W.top(), d.color, "Depth " + pct(W.depth), {"depth"},
                     [W, dLo, dHi](DeviceState& s, SkPoint p, SkPoint) { s.v["depth"] = clampd((W.mid - p.y()) / W.amp * 100, dLo, dHi); }));
  // the end of the first wave: pulled left the waves get shorter, which is a faster rate
  PicHandle h = handle("rate", W.endOfFirst(), W.B + 4, kSoft, fmt(W.rate >= 1 ? "Rate %.1f Hz" : "Rate %.2f Hz", W.rate), {"rate"},
                       [W](DeviceState& s, SkPoint p, SkPoint) { s.v["rate"] = clampd(W.rp.fromNorm(W.normAt(p.x())), W.rp.lo, W.rp.hi); });
  h.look = PicHandle::Ring;
  h.reach = 9;
  o.push_back(h);
}

}  // namespace

void moreFxPics(std::map<std::string, InstPic>& o) {
  // a press beside the grab points takes the nearest one, which then moves with the pointer: the whole picture is a
  // place to drag, as it was with the family's picture
  auto add = [&](const char* type, float width, decltype(InstPic::paint) paint, decltype(InstPic::handles) handles) {
    InstPic p{width, paint, handles};
    p.jump = InstPic::Near;
    o[type] = p;
  };
  add("filter", 236, filtPaint, filtHandles);
  add("afilt", 236, filtPaint, filtHandles);
  add("filter2", 236, filtPaint, filtHandles);
  add("limit", 196, limPaint, limHandles);
  add("gate", 196, gatePaint, gateHandles);
  add("glue", 196, gluePaint, glueHandles);
  add("drive", 196, drivePaint, driveHandles);
  add("chorus", 196, wavePaint, waveHandles);
  add("phaser", 196, wavePaint, waveHandles);
}

}  // namespace fn::dev
