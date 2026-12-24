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
//   Bitcrusher       one wave on its steps: up and down the bit depth, left and right how long a sample is held
//   De-Esser         what is taken away at the band: where, how much at most, how wide
//   Transient Shaper one hit: its spike and what rings after it
//   Utility          the sound as a beam: reach is gain, direction pan, fan width
//   Comb             the pitches it rings at: the first one, their height, where they fade
//   Multiband, Stereo Imager, OTT   the spectrum in parts, the lines between them, a bar and a mark per part
//   Sidechain        the level over two beats: how far it drops, how soon it is back
//   Frequency Shifter  a sound's partials, all moved by the same number of Hz
//   Pitch & Formant  a voice's partials under the shape of the mouth: each moves by itself
//   Resonance Suppressor  peaks pressed towards the smooth line between two limits
//   Tape Stop        the tape's speed falling to a stop
#include <algorithm>
#include <cmath>

#include "devices/inst_pics_kit.h"

namespace fn::dev {
using namespace pic;
using namespace pic::fxc;

namespace {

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

// ================================================================================================= Bitcrusher
// One wave as it comes out: held for a while (Downsample) and put on steps (Bit depth).
struct CrushBox {
  float L, R, T, B, mid, amp;
  double bits, rate;
  ParamDef bp, rp;
  CrushBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 26; B = z.height() - 14;
    mid = (T + B) / 2; amp = (B - T) / 2 - 3;
    bits = v("bits", 8); rate = v("rate", 1);
    if (const ParamDef* q = d.param("bits")) bp = *q;
    if (const ParamDef* q = d.param("rate")) rp = *q;
  }
  float hold() const { return std::max(1.f, (R - L) * (float)rate / 128); }  // 128 samples across the picture
  double step(double x) const {  // -1..1 on the steps of this bit depth
    const double n = std::pow(2., std::max(1., bits) - 1);
    return clampd(std::round(x * n) / n, -1, 1);
  }
  float yAt(float px) const {
    const float h = hold(), held = L + std::floor((px - L) / h) * h;
    return mid - amp * (float)step(std::sin((held - L) / (R - L) * 6.283185307179586));
  }
};

void crushPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  CrushBox C(a.d, v, z);
  hline(c, C.mid, C.L, C.R, stroke(white(.1f), 1, true, 2, 3));
  SkPathBuilder clean, p;
  for (int i = 0; i <= 96; ++i) {
    const float X = C.L + (C.R - C.L) * i / 96.f, Y = C.mid - C.amp * (float)std::sin(i / 96. * 6.283185307179586);
    if (i) clean.lineTo(X, Y); else clean.moveTo(X, Y);
  }
  c->drawPath(clean.detach(), stroke(white(.16f), 1));
  float last = C.yAt(C.L);
  p.moveTo(C.L, last);
  for (float X = C.L + 1; X <= C.R; X += 1) {  // a new height only where a held sample ends: square steps
    const float Y = C.yAt(X);
    if (Y != last) { p.lineTo(X, last); p.lineTo(X, Y); last = Y; }
  }
  p.lineTo(C.R, last);
  c->drawPath(p.detach(), stroke(a.col, 2));
  const float w = text(c, a, "STEPS", C.L, 13, a.col, 8.5f, 0, true);
  text(c, a, C.bp.format(C.bits) + " \xC2\xB7 " + C.rp.format(C.rate), C.L + w + 6, 13, white(.5f), 9);
}

void crushHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  CrushBox C(d, v, z);
  const float x = C.L + (C.R - C.L) * .25f;
  // up: more bits (finer steps). Right: held longer (coarser in time)
  o.push_back(handle("steps", x, C.yAt(x), d.color, C.bp.label + " " + C.bp.format(C.bits) + " \xC2\xB7 " + C.rp.label + " " + C.rp.format(C.rate), {"bits", "rate"},
                     [C](DeviceState& s, SkPoint, SkPoint by) {
                       s.v["bits"] = clampd(std::round(C.bp.fromNorm(clampd(C.bp.toNorm(C.bits) - by.y() / (C.B - C.T) * 1.2, 0, 1))), C.bp.lo, C.bp.hi);
                       s.v["rate"] = clampd(std::round(C.rp.fromNorm(clampd(C.rp.toNorm(C.rate) + by.x() / (C.R - C.L) * 1.2, 0, 1))), C.rp.lo, C.rp.hi);
                     }));
}

// ================================================================================================= De-Esser
// What is taken away when an "s" comes: a dip at the band (Split) or the whole sound down (Wide), at most Max reduction.
struct DeessBox {
  float L, R, T, B;
  double f, q, range, fLo, fHi, rLo, rHi, qLo, qHi;
  bool split;
  DeessBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 26; B = z.height() - 20;
    f = v("freq", 6500); q = v("q", 1.5); range = v("range", 12);
    fLo = lo(d, "freq", 2000); fHi = hi(d, "freq", 14000); rLo = lo(d, "range", 1); rHi = hi(d, "range", 24);
    qLo = lo(d, "q", .4); qHi = hi(d, "q", 5);
    split = v.text("mode", "wide") == "split";
  }
  float x(double hz) const { return L + (R - L) * (float)(std::log(clampd(hz, 1000, 20000) / 1000) / std::log(20.)); }
  double hz(float px) const { return 1000 * std::pow(20., clampd((px - L) / (R - L), 0, 1)); }
  float y(double db) const { return T + 8 + (B - T - 8) * (float)(clampd(-db, 0, 26) / 26); }
  double dbAt(float py) const { return -clampd((py - T - 8) / (B - T - 8), 0, 1) * 26; }
  double half() const { return .7 / std::max(.1, q); }  // half the band's width in octaves
  double bell(double hz) const { const double o = std::log2(hz / f) / half(); return std::exp(-.69 * o * o); }  // 1 at the middle, 1/2 at the band's edge
};

void deessPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  DeessBox D(a.d, v, z);
  for (double hz : {2000., 5000., 10000.}) {
    vline(c, D.x(hz), D.T, D.B + 3, stroke(white(.05f), 1));
    text(c, a, hz < 5000 ? "2k" : hz < 10000 ? "5k" : "10k", D.x(hz) + 2, D.B + 11, white(.24f), 8);
  }
  hline(c, D.y(0), D.L, D.R, stroke(white(.14f), 1, true, 2, 3));
  // the band it listens to
  c->drawRect(SkRect::MakeLTRB(D.x(D.f * std::pow(2., -D.half())), D.T, D.x(D.f * std::pow(2., D.half())), D.B), fill(withAlpha(a.col, .08f)));
  SkPathBuilder p;
  for (int i = 0; i <= 120; ++i) {
    const double hz = 1000 * std::pow(20., i / 120.);
    const float X = D.x(hz), Y = D.y(-D.range * (D.split ? D.bell(hz) : 1));
    if (i) p.lineTo(X, Y); else p.moveTo(X, Y);
  }
  c->drawPath(p.detach(), stroke(a.col, 2));
  const float w = text(c, a, "TAKES AWAY", D.L, 13, a.col, 8.5f, 0, true);
  text(c, a, fmt("up to %.0f dB at ", D.range) + hzText(D.f), D.L + w + 6, 13, white(.5f), 9);
}

void deessHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  DeessBox D(d, v, z);
  o.push_back(handle("band", D.x(D.f), D.y(-D.range), d.color, "Cutoff " + hzText(D.f) + fmt(" \xC2\xB7 Max reduction %.0f dB", D.range), {"freq", "range"},
                     [D](DeviceState& s, SkPoint p, SkPoint) {
                       s.v["freq"] = clampd(D.hz(p.x()), D.fLo, D.fHi);
                       s.v["range"] = clampd(-D.dbAt(p.y()), D.rLo, D.rHi);
                     }));
  // the band's right edge: further from the middle is a wider band
  PicHandle h = handle("width", D.x(D.f * std::pow(2., D.half())), D.B - 3, kSoft, fmt("Band width %.1f", D.q), {"q"},
                       [D](DeviceState& s, SkPoint p, SkPoint) { s.v["q"] = clampd(.7 / std::max(.02, std::log2(D.hz(p.x()) / D.f)), D.qLo, D.qHi); });
  h.look = PicHandle::Ring;
  h.reach = 9;
  o.push_back(h);
}

// ================================================================================================= Transient Shaper
// One hit: its first spike (Attack) and what rings after it (Sustain), thin as it came in, bold as it goes out.
struct TransBox {
  float L, R, T, B;
  double att, sus;
  TransBox(const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 26; B = z.height() - 14;
    att = v("attack", 0); sus = v("sustain", 0);
  }
  double env(double t, double a, double s) const {  // t 0..1 across the picture
    if (t < .08) return (t / .08) * (.45 * (1 + a / 100) + .5 * (1 + .8 * s / 100));
    const double u = t - .08;
    return .45 * (1 + a / 100) * std::exp(-u / .035) + .5 * (1 + .8 * s / 100) * std::exp(-u / .38);
  }
  float x(double t) const { return L + (R - L) * (float)t; }
  float y(double e) const { return B - (B - T) * (float)clampd(e / 1.85, 0, 1); }
};

void transPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  TransBox X(v, z);
  hline(c, X.B, X.L, X.R, stroke(white(.12f), 1));
  SkPathBuilder was, now;
  for (int i = 0; i <= 140; ++i) {
    const double t = i / 140.;
    if (i) { was.lineTo(X.x(t), X.y(X.env(t, 0, 0))); now.lineTo(X.x(t), X.y(X.env(t, X.att, X.sus))); }
    else { was.moveTo(X.x(t), X.y(0)); now.moveTo(X.x(t), X.y(0)); }
  }
  c->drawPath(was.detach(), stroke(white(.22f), 1, true, 2, 3));
  area(c, now, X.L, X.R, X.B, down(X.T, X.B, withAlpha(a.col, .3f), withAlpha(a.col, .03f)), stroke(a.col, 2));
  const float w = text(c, a, "ONE HIT", X.L, 13, a.col, 8.5f, 0, true);
  text(c, a, fmt("attack %+.0f%% \xC2\xB7 sustain %+.0f%%", X.att, X.sus), X.L + w + 6, 13, white(.5f), 9);
}

void transHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  TransBox X(v, z);
  const double aLo = lo(d, "attack", -100), aHi = hi(d, "attack", 100), sLo = lo(d, "sustain", -100), sHi = hi(d, "sustain", 100);
  o.push_back(handle("attack", X.x(.08), X.y(X.env(.08, X.att, X.sus)), d.color, fmt("Attack %+.0f%%", X.att), {"attack"},
                     [X, aLo, aHi](DeviceState& s, SkPoint, SkPoint by) { s.v["attack"] = clampd(X.att - by.y() / (X.B - X.T) * 400, aLo, aHi); }));
  PicHandle h = handle("sustain", X.x(.42), X.y(X.env(.42, X.att, X.sus)), kAmber, fmt("Sustain %+.0f%%", X.sus), {"sustain"},
                       [X, sLo, sHi](DeviceState& s, SkPoint, SkPoint by) { s.v["sustain"] = clampd(X.sus - by.y() / (X.B - X.T) * 600, sLo, sHi); });
  h.look = PicHandle::Ring;
  h.reach = 9;
  o.push_back(h);
}

// ================================================================================================= Utility
// The sound as a beam from the listener: how far it reaches is the gain, where it points the pan, how wide it fans the
// width.
struct UtilBox {
  float cx, by, rad;
  double gain, pan, width;
  ParamDef gp;
  double wHi;
  UtilBox(const DeviceDef& d, const V& v, SkSize z) {
    cx = z.width() / 2; by = z.height() - 16; rad = std::min(z.width() / 2 - 12, z.height() - 16 - 28);
    gain = v("gain", 0); pan = v("pan", 0); width = v("width", 100);
    if (const ParamDef* q = d.param("gain")) gp = *q;
    wHi = hi(d, "width", 400);
  }
  double aim() const { return pan * .87; }                       // radians off straight ahead (50 degrees at the end)
  double fan() const { return width / wHi * 1.05; }              // half the fan's angle (60 degrees at the widest)
  float reach() const { return rad * (float)clampd(gp.toNorm(gain), 0, 1); }
  SkPoint at(double ang, float r) const { return {cx + r * (float)std::sin(ang), by - r * (float)std::cos(ang)}; }
};

void utilPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  UtilBox U(a.d, v, z);
  for (float k : {1.f, .625f}) {  // full reach, and 0 dB
    SkPathBuilder arc;
    for (int i = 0; i <= 40; ++i) { const SkPoint q = U.at(-1.5708 + 3.1416 * i / 40., U.rad * k); if (i) arc.lineTo(q); else arc.moveTo(q); }
    c->drawPath(arc.detach(), stroke(white(k == 1 ? .1f : .16f), 1, k != 1, 2, 3));
  }
  hline(c, U.by, U.cx - U.rad, U.cx + U.rad, stroke(white(.12f), 1));
  c->drawLine(U.cx, U.by, U.cx, U.by - U.rad, stroke(white(.06f), 1));
  text(c, a, "L", U.cx - U.rad, U.by + 11, white(.3f), 8);
  text(c, a, "R", U.cx + U.rad, U.by + 11, white(.3f), 8, 2);
  const bool mono = v.text("mono", "0") == "1" || v.text("mono", "") == "true";
  const double fan = mono ? 0 : U.fan();
  const float r = std::max(4.f, U.reach());
  SkPathBuilder p;
  p.moveTo(U.cx, U.by);
  for (int i = 0; i <= 24; ++i) p.lineTo(U.at(U.aim() - fan + 2 * fan * i / 24., r));
  p.close();
  const SkPath beam = p.detach();
  c->save();
  c->clipRect(SkRect::MakeLTRB(0, 0, z.width(), U.by));
  c->drawPath(beam, fill(withAlpha(a.col, .22f)));
  c->drawPath(beam, stroke(a.col, 1.5f));
  c->restore();
  const float w = text(c, a, "BEAM", 10, 13, a.col, 8.5f, 0, true);
  text(c, a, fmt("%+.1f dB \xC2\xB7 ", U.gain) + (std::fabs(U.pan) < .005 ? std::string("centre") : fmt("%.0f%% %s", std::fabs(U.pan) * 100, U.pan < 0 ? "left" : "right")) + " \xC2\xB7 " + pct(U.width), 10 + w + 6, 13, white(.5f), 9);
}

void utilHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  UtilBox U(d, v, z);
  const float r = std::max(4.f, U.reach());
  const SkPoint tip = U.at(U.aim(), r);
  const double pLo = lo(d, "pan", -1), pHi = hi(d, "pan", 1), wLo = lo(d, "width", 0);
  o.push_back(handle("aim", tip.x(), tip.y(), d.color, fmt("Gain %+.1f dB \xC2\xB7 Pan %+.0f%%", U.gain, U.pan * 100), {"gain", "pan"},
                     [U, pLo, pHi](DeviceState& s, SkPoint p, SkPoint) {
                       const double dx = p.x() - U.cx, dy = std::max(1., (double)(U.by - p.y()));
                       s.v["pan"] = clampd(std::atan2(dx, dy) / .87, pLo, pHi);
                       s.v["gain"] = clampd(U.gp.fromNorm(clampd(std::sqrt(dx * dx + dy * dy) / U.rad, 0, 1)), U.gp.lo, U.gp.hi);
                     }));
  // the fan's right edge, a little inside the tip: pulled away from the middle of the beam it gets wider
  const SkPoint edge = U.at(U.aim() + U.fan(), r * .7f);
  PicHandle h = handle("width", edge.x(), edge.y(), kSoft, "Width " + pct(U.width), {"width"},
                       [U, wLo](DeviceState& s, SkPoint p, SkPoint) {
                         const double ang = std::atan2(p.x() - U.cx, std::max(1., (double)(U.by - p.y())));
                         s.v["width"] = clampd((ang - U.aim()) / 1.05 * U.wHi, wLo, U.wHi);
                       });
  h.look = PicHandle::Ring;
  h.reach = 9;
  o.push_back(h);
}

// ================================================================================================= Comb and Resonator
// The pitches it rings at (or cuts, as a notch): the first one is the Pitch, their height the Feedback, and they get
// lower towards the Damping.
struct CombBox {
  float L, R, T, B;
  double f, fb, damp, fLo, fHi, dLo, dHi;
  bool notch;
  CombBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 28; B = z.height() - 20;
    f = v("freq", 220); fb = v("fb", 85); damp = v("damp", 8000);
    fLo = lo(d, "freq", 20); fHi = hi(d, "freq", 5000); dLo = lo(d, "damp", 200); dHi = hi(d, "damp", 20000);
    notch = v.text("mode", "res") == "notch";
  }
  float x(double hz) const { return L + (R - L) * (float)(std::log(clampd(hz, 20, 20000) / 20) / std::log(1000.)); }
  double hz(float px) const { return 20 * std::pow(1000., clampd((px - L) / (R - L), 0, 1)); }
  double tall(double hz) const { return std::fabs(fb) / 100 / std::sqrt(1 + (hz / damp) * (hz / damp)); }
  float y(double h) const { return notch ? T + (B - T) * (float)clampd(h, 0, 1) : B - (B - T) * (float)clampd(h, 0, 1); }
  double first() const { return fb < 0 ? f / 2 : f; }  // turned-round feedback rings an octave lower, on the odd ones only
  double gap() const { return f; }
};

void combPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  CombBox C(a.d, v, z);
  for (double hz : {100., 1000., 10000.}) {
    vline(c, C.x(hz), C.T, C.B + 3, stroke(white(.05f), 1));
    text(c, a, hz < 1000 ? "100" : hz < 10000 ? "1k" : "10k", C.x(hz) + 2, C.B + 11, white(.24f), 8);
  }
  hline(c, C.notch ? C.T : C.B, C.L, C.R, stroke(white(.14f), 1));
  int n = 0;
  for (double hz = C.first(); hz < 20000 && n < 400; hz += C.gap(), ++n) {
    const float X = C.x(hz);
    if (n > 24 && X - C.x(hz - C.gap()) < 1.2f) {  // too close to tell apart: one soft block to the end
      c->drawRect(SkRect::MakeLTRB(X, std::min(C.y(C.tall(hz)), C.y(0)), C.R, std::max(C.y(C.tall(hz)), C.y(0))), fill(withAlpha(a.col, .25f)));
      break;
    }
    c->drawLine(X, C.y(0), X, C.y(C.tall(hz)), stroke(withAlpha(a.col, n == 0 ? 1.f : .7f), n == 0 ? 2.5f : 1.5f));
  }
  vline(c, C.x(C.damp), C.T, C.B, stroke(withAlpha(kSoft, .4f), 1, true, 2, 3));
  const float w = text(c, a, C.notch ? "CUTS AT" : "RINGS AT", C.L, 13, a.col, 8.5f, 0, true);
  text(c, a, hzText(C.f) + fmt(" \xC2\xB7 feedback %+.0f%%", C.fb), C.L + w + 6, 13, white(.5f), 9);
}

void combHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  CombBox C(d, v, z);
  const double sign = C.fb < 0 ? -1 : 1, k = C.fb < 0 ? 2 : 1;
  o.push_back(handle("tooth", C.x(C.first()), C.y(C.tall(C.first())), d.color, "Pitch " + hzText(C.f) + fmt(" \xC2\xB7 Feedback %+.0f%%", C.fb), {"freq", "fb"},
                     [C, sign, k](DeviceState& s, SkPoint p, SkPoint) {
                       const double f = clampd(C.hz(p.x()) * k, C.fLo, C.fHi);
                       const double h = clampd(C.notch ? (p.y() - C.T) / (C.B - C.T) : (C.B - p.y()) / (C.B - C.T), 0, 1);
                       s.v["freq"] = f;
                       s.v["fb"] = clampd(sign * h * std::sqrt(1 + (f / k / C.damp) * (f / k / C.damp)) * 100, -100, 100);
                     }));
  PicHandle h = handle("damp", C.x(C.damp), C.notch ? C.T + 3 : C.B - 3, kSoft, "Damping " + hzText(C.damp), {"damp"},
                       [C](DeviceState& s, SkPoint p, SkPoint) { s.v["damp"] = clampd(C.hz(p.x()), C.dLo, C.dHi); });
  h.look = PicHandle::Ring;
  h.reach = 9;
  o.push_back(h);
}

// ================================================================================================= bands
// The spectrum in parts with lines between them that can be moved (Multiband Dynamics, Stereo Imager, OTT's fixed three).
struct Bands {
  float L, R, T, B;
  int n = 3;
  double xs[3] = {0, 0, 0};
  Bands(SkSize z, float top = 38, float foot = 20) { L = 12; R = z.width() - 12; T = top; B = z.height() - foot; }
  float x(double hz) const { return L + (R - L) * (float)(std::log(clampd(hz, 20, 20000) / 20) / std::log(1000.)); }
  double hz(float px) const { return 20 * std::pow(1000., clampd((px - L) / (R - L), 0, 1)); }
  float left(int i) const { return i == 0 ? L : x(xs[i - 1]); }
  float right(int i) const { return i == n - 1 ? R : x(xs[i]); }
  float mid(int i) const { return (left(i) + right(i)) / 2; }
  SkColor col(int i) const { return n == 4 ? (i < 2 ? kBand[i] : i == 2 ? kTone : kBand[2]) : kBand[i]; }  // four parts: a green one between
};
void splitLines(const DeviceDef& d, const Bands& G, const char* const* keys, const char* const* names, std::vector<PicHandle>& o) {
  for (int i = 0; i + 1 < G.n; ++i) {
    const std::string k = keys[i];
    const double a = lo(d, k.c_str(), 20), b = hi(d, k.c_str(), 20000);
    PicHandle h = handle(k, G.x(G.xs[i]), G.B, SK_ColorWHITE, std::string(names[i]) + " " + hzText(G.xs[i]), {k},
                         [G, k, a, b](DeviceState& s, SkPoint p, SkPoint) { s.v[k] = clampd(G.hz(p.x()), a, b); });
    h.look = PicHandle::Line; h.y1 = G.T;
    o.push_back(h);
  }
}

// ---- Multiband Dynamics: per band the threshold (the bar's top; above it the sound is squeezed, darker with a higher
// ratio) and the gain (the mark). Middle and sides: two parts and no lines.
struct MbandBox : Bands {
  double t[3], r[3], g[3];
  bool ms;
  MbandBox(const V& v, SkSize z) : Bands(z) {
    ms = v.text("mode", "multi") == "ms";
    n = ms ? 2 : 3;
    xs[0] = v("x1", 200); xs[1] = v("x2", 2500);
    if (ms) xs[0] = 632;  // the middle of the picture
    static const char* tk[3] = {"t1", "t2", "t3"}; static const char* rk[3] = {"r1", "r2", "r3"}; static const char* gk[3] = {"g1", "g2", "g3"};
    for (int i = 0; i < 3; ++i) { t[i] = v(tk[i], -24); r[i] = v(rk[i], 2); g[i] = v(gk[i], 0); }
  }
  float ty(double db) const { return B - (B - T) * (float)((clampd(db, -60, 0) + 60) / 60); }
  double tAt(float py) const { return clampd((B - py) / (B - T), 0, 1) * 60 - 60; }
  float gy(double db) const { return B - (B - T) * (float)((clampd(db, -12, 12) + 12) / 24); }
  double gAt(float py) const { return clampd((B - py) / (B - T), 0, 1) * 24 - 12; }
};

void mbandPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  MbandBox M(v, z);
  static const char* nm3[3] = {"LOW", "MID", "HIGH"};
  static const char* nm2[2] = {"MIDDLE", "SIDES"};
  text(c, a, "SQUEEZED ABOVE", M.L, 13, a.col, 8.5f, 0, true);
  hline(c, M.B, M.L, M.R, stroke(white(.12f), 1));
  for (int i = 0; i < M.n; ++i) {
    const float l = M.left(i) + 2, r = M.right(i) - 2, mid = (l + r) / 2, top = M.ty(M.t[i]);
    const SkColor col = M.col(i);
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(l, M.T, r, M.B), 3, 3), fill(withAlpha(col, .05f)));
    c->drawRect(SkRect::MakeLTRB(l, M.T, r, top), fill(withAlpha(col, .08f + .3f * (float)(1 - 1 / std::max(1., M.r[i])))));
    hline(c, top, l, r, stroke(col, 2));
    hline(c, M.gy(M.g[i]), mid + 3, mid + 21, stroke(white(.75f), 1.5f));
    if (r - l > 34) {
      text(c, a, M.ms ? nm2[i] : nm3[i], mid, M.T - 5, col, 8, 1, true);
      text(c, a, fmt("%.0f dB", M.t[i]), mid, M.B + 11, white(.4f), 8, 1);
    }
  }
}

void mbandHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  MbandBox M(v, z);
  static const char* tk[3] = {"t1", "t2", "t3"}; static const char* gk[3] = {"g1", "g2", "g3"};
  static const char* nm3[3] = {"Low", "Mid", "High"}; static const char* nm2[2] = {"Middle", "Sides"};
  for (int i = 0; i < M.n; ++i) {
    const float mid = M.mid(i);
    const std::string k = tk[i], g = gk[i], nm = M.ms ? nm2[i] : nm3[i];
    o.push_back(handle(k, mid - 12, M.ty(M.t[i]), M.col(i), nm + fmt(" threshold %.1f dB", M.t[i]), {k},
                       [M, k](DeviceState& s, SkPoint p, SkPoint) { s.v[k] = M.tAt(p.y()); }));
    PicHandle h = handle(g, mid + 12, M.gy(M.g[i]), SK_ColorWHITE, nm + fmt(" gain %+.1f dB", M.g[i]), {g},
                         [M, g](DeviceState& s, SkPoint p, SkPoint) { s.v[g] = M.gAt(p.y()); });
    h.look = PicHandle::Ring;
    h.reach = 9;
    o.push_back(h);
  }
  if (!M.ms) {
    static const char* xk[2] = {"x1", "x2"}; static const char* xn[2] = {"Low split", "High split"};
    splitLines(d, M, xk, xn, o);
  }
}

// ---- Stereo Imager: four parts, each as wide as its box is tall (the thin line is 100 %, as it came in).
struct ImagerBox : Bands {
  double w[4];
  bool bmono;
  ImagerBox(const V& v, SkSize z) : Bands(z) {
    n = 4;
    xs[0] = v("x1", 120); xs[1] = v("x2", 1000); xs[2] = v("x3", 6000);
    static const char* wk[4] = {"w1", "w2", "w3", "w4"};
    for (int i = 0; i < 4; ++i) w[i] = v(wk[i], 100);
    bmono = v.text("bmono", "0") == "1" || v.text("bmono", "") == "true";
  }
  float cy() const { return (T + B) / 2; }
  float half(double pc) const { return (B - T) / 2 * (float)clampd(pc / 200, 0, 1); }
  double shown(int i) const { return i == 0 && bmono ? 0 : w[i]; }
};

void imagerPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  ImagerBox M(v, z);
  static const char* nm[4] = {"LOW", "LOW MID", "HIGH MID", "HIGH"};
  text(c, a, "WIDTH PER BAND", M.L, 13, a.col, 8.5f, 0, true);
  hline(c, M.cy(), M.L, M.R, stroke(white(.12f), 1));
  hline(c, M.cy() - M.half(100), M.L, M.R, stroke(white(.14f), 1, true, 2, 3));
  hline(c, M.cy() + M.half(100), M.L, M.R, stroke(white(.14f), 1, true, 2, 3));
  for (int i = 0; i < 4; ++i) {
    const float l = M.left(i) + 2, r = M.right(i) - 2, mid = (l + r) / 2, h = std::max(1.f, M.half(M.shown(i)));
    const SkColor col = M.col(i);
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(l, M.T, r, M.B), 3, 3), fill(withAlpha(col, .04f)));
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(l, M.cy() - h, r, M.cy() + h), 3, 3), fill(withAlpha(col, .3f)));
    hline(c, M.cy() - h, l, r, stroke(col, 2));
    hline(c, M.cy() + h, l, r, stroke(withAlpha(col, .6f), 1.5f));
    if (r - l > 40) text(c, a, nm[i], mid, M.T - 5, col, 8, 1, true);
    if (r - l > 26) text(c, a, i == 0 && M.bmono ? std::string("mono") : pct(M.w[i]), mid, M.B + 11, white(.4f), 8, 1);
  }
}

void imagerHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  ImagerBox M(v, z);
  static const char* wk[4] = {"w1", "w2", "w3", "w4"};
  static const char* nm[4] = {"Low", "Low-mid", "High-mid", "High"};
  for (int i = 0; i < 4; ++i) {
    const std::string k = wk[i];
    const double top = hi(d, k.c_str(), 200);
    o.push_back(handle(k, M.mid(i), M.cy() - M.half(M.w[i]), M.col(i), std::string(nm[i]) + " width " + pct(M.w[i]), {k},
                       [M, k, top](DeviceState& s, SkPoint p, SkPoint) { s.v[k] = clampd((M.cy() - p.y()) / ((M.B - M.T) / 2) * 200, 0, top); }));
  }
  static const char* xk[3] = {"x1", "x2", "x3"}; static const char* xn[3] = {"Split 1", "Split 2", "Split 3"};
  splitLines(d, M, xk, xn, o);
}

// ---- OTT: the loud is pressed down from above and the quiet lifted from below, in three bands with a gain each.
struct OttBox : Bands {
  double depth, up, dn, g[3];
  OttBox(const V& v, SkSize z) : Bands(z, 38, 14) {
    n = 3;
    xs[0] = 120; xs[1] = 2500;
    depth = v("depth", 100); up = v("up", 70); dn = v("down", 75);
    g[0] = v("lo", 0); g[1] = v("mid", 0); g[2] = v("hi", 0);
  }
  float room() const { return (B - T) * .42f; }  // how far a line can come in from its edge
  float topY(double pc) const { return T + room() * (float)clampd(pc / 100, 0, 1); }
  float botY(double pc) const { return B - room() * (float)clampd(pc / 100, 0, 1); }
  float gy(double db) const { return (T + B) / 2 - (B - T) * .2f * (float)(clampd(db, -12, 12) / 12); }
  double gAt(float py) const { return clampd(((T + B) / 2 - py) / ((B - T) * .2f), -1, 1) * 12; }
};

void ottPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  OttBox M(v, z);
  static const char* nm[3] = {"LOW", "MID", "HIGH"};
  const float k = (float)(M.depth / 100), top = M.topY(M.dn * k), bot = M.botY(M.up * k);
  const float w = text(c, a, "SQUASHED", M.L, 13, a.col, 8.5f, 0, true);
  text(c, a, fmt("down %.0f%% \xC2\xB7 up %.0f%% \xC2\xB7 depth %.0f%%", M.dn, M.up, M.depth), M.L + w + 6, 13, white(.5f), 9);
  for (int i = 0; i < 3; ++i) {
    const float l = M.left(i) + 2, r = M.right(i) - 2, mid = (l + r) / 2;
    const SkColor col = M.col(i);
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(l, M.T, r, M.B), 3, 3), fill(withAlpha(col, .05f)));
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(l, top, r, bot), 3, 3), fill(withAlpha(col, .28f)));
    hline(c, M.gy(M.g[i]), mid - 10, mid + 10, stroke(white(.8f), 1.5f));
    if (r - l > 30) text(c, a, nm[i], mid, M.T - 5, col, 8, 1, true);
  }
  hline(c, top, M.L, M.R, stroke(a.col, 2));
  hline(c, bot, M.L, M.R, stroke(a.col, 2));
}

void ottHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  OttBox M(v, z);
  const float k = (float)std::max(.05, M.depth / 100);
  o.push_back(handle("down", M.L + 14, M.topY(M.dn * k), d.color, "Downward " + pct(M.dn), {"down"},
                     [M, k](DeviceState& s, SkPoint p, SkPoint) { s.v["down"] = clampd((p.y() - M.T) / M.room() / k * 100, 0, 100); }));
  o.push_back(handle("up", M.L + 14, M.botY(M.up * k), d.color, "Upward " + pct(M.up), {"up"},
                     [M, k](DeviceState& s, SkPoint p, SkPoint) { s.v["up"] = clampd((M.B - p.y()) / M.room() / k * 100, 0, 100); }));
  static const char* gk[3] = {"lo", "mid", "hi"}; static const char* nm[3] = {"Low", "Mid", "High"};
  for (int i = 0; i < 3; ++i) {
    const std::string g = gk[i];
    PicHandle h = handle(g, M.mid(i), M.gy(M.g[i]), SK_ColorWHITE, std::string(nm[i]) + fmt(" %+.1f dB", M.g[i]), {g},
                         [M, g](DeviceState& s, SkPoint p, SkPoint) { s.v[g] = M.gAt(p.y()); });
    h.look = PicHandle::Ring;
    h.reach = 9;
    o.push_back(h);
  }
}

// ================================================================================================= Sidechain
// The level over two beats: it drops on the beat by the Depth and comes back as fast as the Shape says.
struct SideBox {
  float L, R, T, B;
  double depth, shape, sLo, sHi;
  SideBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 28; B = z.height() - 14;
    depth = v("depth", 80); shape = v("shape", 45);
    sLo = lo(d, "shape", 5); sHi = hi(d, "shape", 100);
  }
  double back() const { return .15 + (shape - sLo) / std::max(1., sHi - sLo) * .7; }  // the part of a beat until it is back
  double level(double ph) const { return 1 - depth / 100 * (1 - std::pow(std::min(1., ph / back()), .6)); }
  float x(double beats) const { return L + (R - L) * (float)(beats / 2); }
  float y(double lv) const { return B - (B - T) * .94f * (float)clampd(lv, 0, 1); }
};

void sidePaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  SideBox S(a.d, v, z);
  hline(c, S.B, S.L, S.R, stroke(white(.12f), 1));
  hline(c, S.y(1), S.L, S.R, stroke(white(.14f), 1, true, 2, 3));
  for (int b = 0; b <= 2; ++b) vline(c, S.x(b), S.T, S.B, stroke(white(b == 1 ? .1f : .05f), 1));
  SkPathBuilder p;
  for (int i = 0; i <= 200; ++i) {
    const double t = i / 100., ph = t >= 2 ? 1 : t - std::floor(t);
    if (i && ph == 0) p.lineTo(S.x(t), S.y(S.level(1)));  // the end of the beat before the drop
    if (i) p.lineTo(S.x(t), S.y(S.level(ph))); else p.moveTo(S.x(t), S.y(S.level(ph)));
  }
  area(c, p, S.L, S.R, S.B, down(S.T, S.B, withAlpha(a.col, .3f), withAlpha(a.col, .03f)), stroke(a.col, 2));
  const float w = text(c, a, "PUMP", S.L, 13, a.col, 8.5f, 0, true);
  text(c, a, "two beats \xC2\xB7 down " + pct(S.depth), S.L + w + 6, 13, white(.5f), 9);
}

void sideHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  SideBox S(d, v, z);
  const double dLo = lo(d, "depth", 0), dHi = hi(d, "depth", 100);
  o.push_back(handle("depth", S.x(0) + 4, S.y(1 - S.depth / 100), d.color, "Depth " + pct(S.depth), {"depth"},
                     [S, dLo, dHi](DeviceState& s, SkPoint p, SkPoint) { s.v["depth"] = clampd((1 - (S.B - p.y()) / ((S.B - S.T) * .94f)) * 100, dLo, dHi); }));
  PicHandle h = handle("shape", S.x(S.back()), S.y(1), kSoft, "Shape " + pct(S.shape) + ": back after this part of the beat", {"shape"},
                       [S](DeviceState& s, SkPoint p, SkPoint) { s.v["shape"] = clampd(S.sLo + ((p.x() - S.L) / (S.R - S.L) * 2 - .15) / .7 * (S.sHi - S.sLo), S.sLo, S.sHi); });
  h.look = PicHandle::Ring;
  h.reach = 9;
  o.push_back(h);
}

// ================================================================================================= Frequency Shifter
// A sound's partials, thin where they were and bold where they go: every one moves by the same number of Hz.
struct FshBox {
  float L, R, T, B;
  double shift, lfo, moved, sLo, sHi, lHi;
  bool down;
  FshBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 28; B = z.height() - 20;
    shift = v("shift", 0); lfo = v("lfoDepth", 0);
    sLo = lo(d, "shift", -2000); sHi = hi(d, "shift", 2000); lHi = hi(d, "lfoDepth", 1000);
    down = v.text("dir", "up") == "down";
    moved = down ? -shift : shift;
  }
  float x(double hz) const { return L + (R - L) * (float)clampd(hz / 4400, 0, 1); }
  double hz(float px) const { return clampd((px - L) / (R - L), 0, 1) * 4400; }
  float y(double h) const { return B - (B - T) * (float)clampd(h, 0, 1); }
  static double tall(int k) { return .92 / std::sqrt((double)k); }
};

void fshPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  FshBox F(a.d, v, z);
  hline(c, F.B, F.L, F.R, stroke(white(.12f), 1));
  for (double hz : {1000., 2000., 3000., 4000.}) {
    vline(c, F.x(hz), F.B, F.B + 3, stroke(white(.2f), 1));
    text(c, a, fmt("%.0fk", hz / 1000), F.x(hz), F.B + 12, white(.24f), 8, 1);
  }
  if (F.lfo > 1) c->drawRect(SkRect::MakeLTRB(F.x(400 + F.moved - F.lfo), F.T, F.x(400 + F.moved + F.lfo), F.B), fill(withAlpha(kSoft, .12f)));
  for (int k = 1; k <= 9; ++k) {
    const double f = 400. * k, to = f + F.moved;
    c->drawLine(F.x(f), F.B, F.x(f), F.y(F.tall(k)), stroke(white(.2f), 1));
    if (to > 0 && to < 4400) c->drawLine(F.x(to), F.B, F.x(to), F.y(F.tall(k)), stroke(withAlpha(a.col, k == 1 ? 1.f : .75f), k == 1 ? 2.5f : 1.5f));
    else if (to <= 0 && -to < 4400) c->drawLine(F.x(-to), F.B, F.x(-to), F.y(F.tall(k) * .6), stroke(withAlpha(a.col, .35f), 1.5f, true, 2, 2));  // through zero: it comes back mirrored
  }
  const float w = text(c, a, "MOVES BY", F.L, 13, a.col, 8.5f, 0, true);
  text(c, a, fmt("%+.0f Hz", F.moved) + (F.lfo > 1 ? fmt(" \xC2\xB1 %.0f Hz", F.lfo) : std::string()), F.L + w + 6, 13, white(.5f), 9);
}

void fshHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  FshBox F(d, v, z);
  const double sign = F.down ? -1 : 1;
  const double at = clampd(400 + F.moved, 30, 4370);
  o.push_back(handle("shift", F.x(at), F.y(FshBox::tall(1)), d.color, fmt("Shift %+.0f Hz", F.shift), {"shift"},
                     [F, sign](DeviceState& s, SkPoint, SkPoint by) { s.v["shift"] = clampd(F.shift + sign * by.x() / (F.R - F.L) * 4400, F.sLo, F.sHi); }));
  PicHandle h = handle("lfo", F.x(clampd(at + std::max(40., F.lfo), 0, 4400)), F.B - 3, kSoft, fmt("LFO depth %.0f Hz", F.lfo), {"lfoDepth"},
                       [F](DeviceState& s, SkPoint, SkPoint by) { s.v["lfoDepth"] = clampd(F.lfo + by.x() / (F.R - F.L) * 4400, 0, F.lHi); });
  h.look = PicHandle::Ring;
  h.reach = 9;
  o.push_back(h);
}

// ================================================================================================= Pitch & Formant
// A voice: its partials (the pitch) under the shape of the mouth (the formants). Each can move without the other.
struct PshBox {
  float L, R, T, B;
  double pitch, fine, formant;
  bool keep;
  PshBox(const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 28; B = z.height() - 20;
    pitch = v("pitch", 0); fine = v("fine", 0); formant = v("formant", 0);
    const std::string k = v.text("keep", "0");
    keep = k == "1" || k == "true";
  }
  float x(double hz) const { return L + (R - L) * (float)(std::log(clampd(hz, 60, 12000) / 60) / std::log(200.)); }
  double hz(float px) const { return 60 * std::pow(200., clampd((px - L) / (R - L), 0, 1)); }
  float y(double h) const { return B - (B - T) * (float)clampd(h, 0, 1); }
  double f0() const { return 150 * std::pow(2., (pitch + fine / 100) / 12); }
  double mouth() const { return std::pow(2., (formant + (keep ? 0 : pitch + fine / 100)) / 12); }  // not kept: the mouth moves with the pitch
  static double shape(double hz, double k) {  // two formants
    auto bump = [&](double f, double w, double g) { const double o = std::log2(hz / (f * k)) / w; return g * std::exp(-o * o); };
    return clampd(.12 + bump(700, .55, .8) + bump(2400, .45, .55), 0, 1);
  }
};

void pshPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  PshBox P(v, z);
  hline(c, P.B, P.L, P.R, stroke(white(.12f), 1));
  for (double hz : {100., 1000., 10000.}) {
    vline(c, P.x(hz), P.B, P.B + 3, stroke(white(.2f), 1));
    text(c, a, hz < 1000 ? "100" : hz < 10000 ? "1k" : "10k", P.x(hz) + 2, P.B + 11, white(.24f), 8);
  }
  SkPathBuilder was, now;
  for (int i = 0; i <= 120; ++i) {
    const double hz = 60 * std::pow(200., i / 120.);
    if (i) { was.lineTo(P.x(hz), P.y(PshBox::shape(hz, 1))); now.lineTo(P.x(hz), P.y(PshBox::shape(hz, P.mouth()))); }
    else { was.moveTo(P.x(hz), P.y(PshBox::shape(hz, 1))); now.moveTo(P.x(hz), P.y(PshBox::shape(hz, P.mouth()))); }
  }
  c->drawPath(was.detach(), stroke(white(.2f), 1, true, 2, 3));
  int n = 0;
  for (double f = P.f0(); f < 12000 && n < 80; f += P.f0(), ++n) {
    if (f < 60) continue;
    c->drawLine(P.x(f), P.B, P.x(f), P.y(PshBox::shape(f, P.mouth())), stroke(withAlpha(a.col, n == 0 ? 1.f : .6f), n == 0 ? 2.5f : 1.2f));
  }
  c->drawPath(now.detach(), stroke(kSoft, 1.5f));
  const float w = text(c, a, "VOICE", P.L, 13, a.col, 8.5f, 0, true);
  text(c, a, fmt("pitch %+.0f \xC2\xB7 formant %+.0f", P.pitch, P.formant), P.L + w + 6, 13, white(.5f), 9);
}

void pshHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  PshBox P(v, z);
  const double pLo = lo(d, "pitch", -24), pHi = hi(d, "pitch", 24), fLo = lo(d, "formant", -12), fHi = hi(d, "formant", 12);
  o.push_back(handle("pitch", P.x(P.f0()), P.y(PshBox::shape(P.f0(), P.mouth())), d.color, fmt("Pitch %+.0f semitones", P.pitch), {"pitch"},
                     [P, pLo, pHi](DeviceState& s, SkPoint p, SkPoint) { s.v["pitch"] = clampd(std::round(12 * std::log2(P.hz(p.x()) / 150) - P.fine / 100), pLo, pHi); }));
  const double peak = 700 * P.mouth(), follow = P.keep ? 0 : P.pitch + P.fine / 100;
  PicHandle h = handle("formant", P.x(peak), P.y(PshBox::shape(peak, P.mouth())), kSoft, fmt("Formant %+.0f", P.formant), {"formant"},
                       [P, follow, fLo, fHi](DeviceState& s, SkPoint p, SkPoint) { s.v["formant"] = clampd(std::round(12 * std::log2(P.hz(p.x()) / 700) - follow), fLo, fHi); });
  h.look = PicHandle::Ring;
  h.reach = 9;
  o.push_back(h);
}

// ================================================================================================= Resonance Suppressor
// A sound with peaks that stick out, thin as it came in and bold as it goes out: between the two limits the peaks are
// pressed towards the smooth line, further with more Depth.
struct ResBox {
  float L, R, T, B;
  double depth, lo_, hi_, a1, b1, a2, b2;
  ResBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 28; B = z.height() - 20;
    depth = v("depth", 50); lo_ = v("lo", 80); hi_ = v("hi", 12000);
    a1 = lo(d, "lo", 20); b1 = hi(d, "lo", 2000); a2 = lo(d, "hi", 1000); b2 = hi(d, "hi", 20000);
  }
  float x(double hz) const { return L + (R - L) * (float)(std::log(clampd(hz, 20, 20000) / 20) / std::log(1000.)); }
  double hz(float px) const { return 20 * std::pow(1000., clampd((px - L) / (R - L), 0, 1)); }
  float y(double h) const { return B - (B - T) * (float)clampd(h, 0, 1); }
  static double smooth(double hz) { return .62 - .11 * std::log2(std::max(20., hz) / 100) / 3; }
  static double peaks(double hz) {  // what sticks out of the smooth line
    static const double f[6] = {180, 420, 950, 2100, 3600, 7000}, g[6] = {.16, .3, .2, .34, .22, .18};
    double s = 0;
    for (int i = 0; i < 6; ++i) { const double o = std::log2(hz / f[i]) / .1; s += g[i] * std::exp(-o * o); }
    return s;
  }
  double out(double hz) const { return smooth(hz) + peaks(hz) * (hz >= lo_ && hz <= hi_ ? 1 - depth / 100 * .9 : 1); }
  float depthY() const { return y(.98) + (y(ResBox::smooth(1000)) - y(.98)) * (float)(depth / 100); }  // from the top down to the smooth line
};

void resPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  ResBox M(a.d, v, z);
  for (double hz : {100., 1000., 10000.}) {
    vline(c, M.x(hz), M.T, M.B + 3, stroke(white(.05f), 1));
    text(c, a, hz < 1000 ? "100" : hz < 10000 ? "1k" : "10k", M.x(hz) + 2, M.B + 11, white(.24f), 8);
  }
  hline(c, M.B, M.L, M.R, stroke(white(.12f), 1));
  c->drawRect(SkRect::MakeLTRB(M.x(M.lo_), M.T, M.x(M.hi_), M.B), fill(withAlpha(a.col, .06f)));
  SkPathBuilder was, now;
  for (int i = 0; i <= 240; ++i) {
    const double hz = 20 * std::pow(1000., i / 240.);
    const float X = M.x(hz);
    if (i) { was.lineTo(X, M.y(ResBox::smooth(hz) + ResBox::peaks(hz))); now.lineTo(X, M.y(M.out(hz))); }
    else { was.moveTo(X, M.y(ResBox::smooth(hz) + ResBox::peaks(hz))); now.moveTo(X, M.y(M.out(hz))); }
  }
  c->drawPath(was.detach(), stroke(white(.25f), 1));
  area(c, now, M.L, M.R, M.B, down(M.T, M.B, withAlpha(a.col, .25f), withAlpha(a.col, .03f)), stroke(a.col, 2));
  hline(c, M.depthY(), M.x(M.lo_), M.x(M.hi_), stroke(withAlpha(kAmber, .7f), 1, true, 3, 3));
  const float w = text(c, a, "PEAKS PRESSED", M.L, 13, a.col, 8.5f, 0, true);
  text(c, a, pct(M.depth), M.L + w + 6, 13, white(.5f), 9);
}

void resHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  ResBox M(d, v, z);
  const float top = M.y(.98), span = M.y(ResBox::smooth(1000)) - top;
  o.push_back(handle("depth", (M.x(M.lo_) + M.x(M.hi_)) / 2, M.depthY(), kAmber, "Depth " + pct(M.depth), {"depth"},
                     [top, span](DeviceState& s, SkPoint p, SkPoint) { s.v["depth"] = clampd((p.y() - top) / span * 100, 0, 100); }));
  PicHandle l = handle("lo", M.x(M.lo_), M.B, SK_ColorWHITE, "Low limit " + hzText(M.lo_), {"lo"},
                       [M](DeviceState& s, SkPoint p, SkPoint) { s.v["lo"] = clampd(M.hz(p.x()), M.a1, M.b1); });
  l.look = PicHandle::Line; l.y1 = M.T;
  o.push_back(l);
  PicHandle h = handle("hi", M.x(M.hi_), M.B, SK_ColorWHITE, "High limit " + hzText(M.hi_), {"hi"},
                       [M](DeviceState& s, SkPoint p, SkPoint) { s.v["hi"] = clampd(M.hz(p.x()), M.a2, M.b2); });
  h.look = PicHandle::Line; h.y1 = M.T;
  o.push_back(h);
}

// ================================================================================================= Tape Stop
// The tape's speed over time once it is switched on: it falls to a stop within the Stop time (dev_modulation.h: the
// square of what is left). The other effects of this device have no time to set, so they show their speed only.
struct StopBox {
  float L, R, T, B;
  double stop, lo_, hi_;
  std::string fx;
  StopBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 28; B = z.height() - 20;
    stop = v("stop", 400); lo_ = lo(d, "stop", 40); hi_ = hi(d, "stop", 2000);
    fx = v.text("fx", "tape");
  }
  float x(double ms) const { return L + (R - L) * (float)clampd(ms / 2200, 0, 1); }
  double ms(float px) const { return clampd((px - L) / (R - L), 0, 1) * 2200; }
  float y(double speed) const { return B - (B - T) * .46f * (float)clampd(speed, 0, 2); }  // normal speed in the middle, double at the top
};

void stopPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  StopBox S(a.d, v, z);
  hline(c, S.B, S.L, S.R, stroke(white(.12f), 1));
  hline(c, S.y(1), S.L, S.R, stroke(white(.14f), 1, true, 2, 3));
  text(c, a, "1\xC3\x97", S.R, S.y(1) - 3, white(.28f), 8, 2);
  for (double t : {500., 1000., 1500., 2000.}) {
    vline(c, S.x(t), S.B, S.B + 3, stroke(white(.2f), 1));
    text(c, a, fmt("%.1f s", t / 1000), S.x(t), S.B + 12, white(.24f), 8, 1);
  }
  SkPathBuilder p;
  std::string says;
  if (S.fx == "tape") {
    for (int i = 0; i <= 80; ++i) {
      const double t = S.stop * i / 80., left = 1 - i / 80.;
      if (i) p.lineTo(S.x(t), S.y(left * left)); else p.moveTo(S.x(t), S.y(1));
    }
    p.lineTo(S.R, S.y(0));
    says = "stops in " + msText(S.stop / 1000);
  } else {
    const double sp = S.fx == "half" ? .5 : S.fx == "double" ? 2 : 1;
    if (S.fx == "stutter") {
      for (int i = 0; i < 8; ++i) { const float x0 = S.L + (S.R - S.L) * i / 8.f, x1 = x0 + (S.R - S.L) / 8.f - 4; p.moveTo(x0, S.y(1)); p.lineTo(x1, S.y(1)); }
    } else { p.moveTo(S.L, S.y(sp)); p.lineTo(S.R, S.y(sp)); }
    says = S.fx == "half" ? "half speed" : S.fx == "double" ? "double speed" : S.fx == "rev" ? "backwards" : "the same piece again and again";
  }
  c->drawPath(p.detach(), stroke(a.col, 2));
  const float w = text(c, a, "SPEED", S.L, 13, a.col, 8.5f, 0, true);
  text(c, a, says, S.L + w + 6, 13, white(.5f), 9);
}

void stopHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  StopBox S(d, v, z);
  if (S.fx != "tape") return;
  o.push_back(handle("stop", S.x(S.stop), S.y(0), d.color, "Stop time " + msText(S.stop / 1000), {"stop"},
                     [S](DeviceState& s, SkPoint p, SkPoint) { s.v["stop"] = clampd(std::round(S.ms(p.x())), S.lo_, S.hi_); }));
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
  add("crush", 196, crushPaint, crushHandles);
  add("deess", 216, deessPaint, deessHandles);
  add("trans", 196, transPaint, transHandles);
  add("util", 196, utilPaint, utilHandles);
  add("comb", 236, combPaint, combHandles);
  add("mband", 300, mbandPaint, mbandHandles);  // as wide as Saturate: eight controls stand on it without covering one another
  add("imager", 260, imagerPaint, imagerHandles);
  add("ott", 216, ottPaint, ottHandles);
  add("side", 196, sidePaint, sideHandles);
  add("fshift", 216, fshPaint, fshHandles);
  add("pshift", 216, pshPaint, pshHandles);
  add("reson", 236, resPaint, resHandles);
  add("tstop", 196, stopPaint, stopHandles);
}

}  // namespace fn::dev
