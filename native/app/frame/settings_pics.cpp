// Fortuan Native: the small pictures of the Settings pages (Ilja, 23 Dec 2026: every tab as visual as the Mixer one).
// One picture per switch ("general.splash"), per choice ("look.density=roomy") and per button ("project.saveCopy"), drawn
// from the theme inside the rectangle a tile gives it, and a short name for the tile. Nothing here moves or keeps state.
// A setting without a picture here stays a plain row (settings_visual.cpp), so a new row needs nothing.
#include <cmath>
#include <functional>
#include <initializer_list>
#include <map>
#include <string>

#include "arrange/loop_hand.h"
#include "core/safe_text.h"
#include "core/ui/flat.h"
#include "frame/settings_look.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"

namespace fn::frame {
using namespace ui;
namespace {

constexpr SkColor kOrange = 0xffff9d3c, kTrack = 0xff4f8dff, kGreen = 0xff35c48d, kViolet = 0xffb583ff;

// the pen box of one picture: the middle of its rectangle, and inks that dim as a whole when the tile is not lit
struct P {
  SkCanvas* c;
  const Ctx& x;
  const Theme& t;
  float cx, cy;
  bool lit;
  SkColor hi, lo, face, acc, ok, unit, rec, org, trk, dsp;
  P(SkCanvas* cv, const Ctx& cx_, const SkRect& r, bool l) : c(cv), x(cx_), t(cx_.th), cx(r.centerX()), cy(r.centerY()), lit(l) {
    const float a = lit ? 1.f : 0.5f;
    hi = withAlpha(t.ink, a);
    lo = withAlpha(t.mut, lit ? 0.8f : 0.45f);
    face = withAlpha(mix(t.ink, t.panel2, 0.22f), lit ? 1.f : 0.7f);
    acc = withAlpha(t.accent, a);
    ok = withAlpha(t.ok, a);
    unit = withAlpha(t.unit, a);
    rec = withAlpha(t.rec, a);
    org = withAlpha(kOrange, a);
    trk = withAlpha(kTrack, a);
    dsp = t.display;
  }
  SkColor dim(SkColor col, float k = 0.5f) const { return withAlpha(col, k * (lit ? 1.f : 0.5f)); }
  static SkPaint ink(SkColor col) { SkPaint p; p.setAntiAlias(true); p.setColor(col); return p; }
  static SkPaint pen(SkColor col, float w) {
    SkPaint p = ink(col);
    p.setStyle(SkPaint::kStroke_Style);
    p.setStrokeWidth(w);
    p.setStrokeCap(SkPaint::kRound_Cap);
    p.setStrokeJoin(SkPaint::kRound_Join);
    return p;
  }
  // everything below is in points from the middle of the picture
  void box(float X, float Y, float W, float H, SkColor col, float rad = 1.5f) const {
    if (W > 0 && H > 0) c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(cx + X, cy + Y, W, H), rad, rad), ink(col));
  }
  void frame(float X, float Y, float W, float H, SkColor col, float rad = 2, float w = 1.3f) const {
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(cx + X, cy + Y, W, H), rad, rad), pen(col, w));
  }
  void line(float x0, float y0, float x1, float y1, SkColor col, float w = 1.4f) const { c->drawLine(cx + x0, cy + y0, cx + x1, cy + y1, pen(col, w)); }
  void dot(float X, float Y, float rad, SkColor col) const { c->drawCircle(cx + X, cy + Y, rad, ink(col)); }
  void ring(float X, float Y, float rad, SkColor col, float w = 1.4f) const { c->drawCircle(cx + X, cy + Y, rad, pen(col, w)); }
  void arc(float X, float Y, float rad, float from, float sweep, SkColor col, float w = 1.4f) const {
    c->drawArc(SkRect::MakeLTRB(cx + X - rad, cy + Y - rad, cx + X + rad, cy + Y + rad), from, sweep, false, pen(col, w));
  }
  void poly(std::initializer_list<SkPoint> pts, SkColor col, float w = 1.4f, bool fill = false, bool close = false) const {
    SkPathBuilder b;
    bool first = true;
    for (auto& q : pts) { if (first) b.moveTo(cx + q.x(), cy + q.y()); else b.lineTo(cx + q.x(), cy + q.y()); first = false; }
    if (close || fill) b.close();
    c->drawPath(b.detach(), fill ? ink(col) : pen(col, w));
  }
  void arrow(float x0, float y0, float x1, float y1, SkColor col, float head = 3.2f, float w = 1.4f) const {
    line(x0, y0, x1, y1, col, w);
    const float a = std::atan2(y1 - y0, x1 - x0);
    for (float d : {2.5f, -2.5f}) line(x1, y1, x1 + std::cos(a + d) * head, y1 + std::sin(a + d) * head, col, w);
  }
  // text with its middle at X, its baseline at Y
  void text(const std::string& s, float X, float Y, float size, SkColor col, bool bold = false, float maxW = 70) const {
    SkFont f = x.text.ui();
    f.setSize(size);
    if (bold) f.setEmbolden(true);
    float w = utf8::width(f, s);
    if (w > maxW && w > 0) { f.setSize(std::max(6.f, size * maxW / w - 0.05f)); w = utf8::width(f, s); }
    utf8::draw(c, s, cx + X - w / 2, cy + Y, f, ink(col));
  }
  // a number as the picture: big, with its unit small under it
  void num(const std::string& big, const std::string& small = "") const {
    const bool unit = !small.empty() && small.size() <= 6;  // words under a number are too small to read here, and the control says them
    text(big, 0, unit ? 2 : 5.5f, 15, hi, true, 48);
    if (unit) text(small, 0, 12.5f, 8.5f, lo);
  }
  // a wave from x0 to x1 around Y
  void wave(float x0, float x1, float Y, float amp, float cycles, SkColor col, float w = 1.5f, float phase = 0) const {
    SkPathBuilder b;
    for (int i = 0; i <= 28; ++i) {
      const float k = i / 28.f, px = cx + x0 + (x1 - x0) * k, py = cy + Y - std::sin(phase + k * cycles * 6.2832f) * amp;
      if (i) b.lineTo(px, py); else b.moveTo(px, py);
    }
    c->drawPath(b.detach(), pen(col, w));
  }
  void bars(float x0, float Y, int n, float step, float bw, SkColor col, float amp = 10, float seed = 0) const {  // wave bars around Y
    for (int i = 0; i < n; ++i) { const float h = 2 + amp * std::fabs(std::sin(i * 1.7f + seed)); box(x0 + i * step, Y - h / 2, bw, h, col, bw / 2); }
  }
  // ---- small things many pictures share
  void win(float W = 40, float H = 26) const { box(-W / 2, -H / 2, W, H, face, 3); box(-W / 2, -H / 2, W, 4.5f, dim(lo, 0.6f), 2); }
  void sheet(float X, float Y, float W = 15, float H = 20, SkColor col = 0) const {  // a file: a page with a folded corner
    const SkColor k = col ? col : face;
    poly({{X, Y}, {X + W - 5, Y}, {X + W, Y + 5}, {X + W, Y + H}, {X, Y + H}}, k, 1, true);
    poly({{X + W - 5, Y}, {X + W - 5, Y + 5}, {X + W, Y + 5}}, dim(lo, 0.9f), 1, true);
  }
  void folder(float X, float Y, float W = 24, float H = 17, SkColor col = 0) const {
    const SkColor k = col ? col : face;
    box(X, Y, W * 0.45f, 5, k, 1.5f);
    box(X, Y + 3, W, H - 3, k, 2);
  }
  void clock(float X, float Y, float rad, SkColor col) const { ring(X, Y, rad, col); line(X, Y, X, Y - rad * 0.6f, col); line(X, Y, X + rad * 0.5f, Y + rad * 0.15f, col); }
  void turn(float X, float Y, float rad, SkColor col, float w = 1.5f) const {  // an arrow that goes round
    arc(X, Y, rad, -60, 290, col, w);
    const float a = -60 * 3.14159265f / 180, px = X + std::cos(a) * rad, py = Y + std::sin(a) * rad;
    poly({{px - 3.6f, py - 2.2f}, {px + 0.6f, py + 0.4f}, {px + 1.4f, py - 4.4f}}, col, w);
  }
  void pointer(float X, float Y, SkColor col) const { poly({{X, Y}, {X, Y + 10}, {X + 2.8f, Y + 7.4f}, {X + 5, Y + 11.6f}, {X + 6.6f, Y + 10.8f}, {X + 4.5f, Y + 6.8f}, {X + 7.6f, Y + 6.6f}}, col, 1, true); }
  void check(float X, float Y, float s, SkColor col, float w = 1.8f) const { poly({{X - s, Y}, {X - s * 0.3f, Y + s * 0.7f}, {X + s, Y - s * 0.7f}}, col, w); }
  void cross(float X, float Y, float s, SkColor col, float w = 1.6f) const { line(X - s, Y - s, X + s, Y + s, col, w); line(X - s, Y + s, X + s, Y - s, col, w); }
  void speaker(float X, float Y, float s, SkColor col) const {
    poly({{X, Y - s * 0.25f}, {X + s * 0.3f, Y - s * 0.25f}, {X + s * 0.65f, Y - s * 0.55f}, {X + s * 0.65f, Y + s * 0.55f}, {X + s * 0.3f, Y + s * 0.25f}, {X, Y + s * 0.25f}}, col, 1, true);
  }
  void phones(float X, float Y, float s, SkColor col) const {  // headphones
    arc(X, Y, s, 180, 180, col, 1.6f);
    box(X - s - 1.5f, Y - 1, 4, s * 0.8f, col, 1.5f);
    box(X + s - 2.5f, Y - 1, 4, s * 0.8f, col, 1.5f);
  }
  void mic(float X, float Y, float s, SkColor col) const {
    box(X - s * 0.28f, Y - s, s * 0.56f, s * 1.15f, col, s * 0.28f);
    arc(X, Y - s * 0.2f, s * 0.55f, 0, 180, col, 1.4f);
    line(X, Y + s * 0.35f, X, Y + s * 0.8f, col);
    line(X - s * 0.35f, Y + s * 0.8f, X + s * 0.35f, Y + s * 0.8f, col);
  }
  void metro(float X, float Y, SkColor col, SkColor arm) const {  // a metronome
    poly({{X - 3.5f, Y - 10}, {X + 3.5f, Y - 10}, {X + 7.5f, Y + 10}, {X - 7.5f, Y + 10}}, col, 1, true);
    line(X, Y + 5, X + 5.5f, Y - 8, arm, 1.5f);
    dot(X + 3.6f, Y - 3.5f, 1.8f, arm);
  }
  void rows(float X, float Y, float W, int n, float rowH, float gap = 2, bool heads = true) const {  // a few tracks with clips
    static const SkColor cols[5] = {kTrack, kOrange, kGreen, kViolet, 0xffff6b6b};
    static const float at[5][2] = {{0.0f, 0.62f}, {0.2f, 0.7f}, {0.08f, 0.45f}, {0.4f, 0.55f}, {0.0f, 0.8f}};
    for (int i = 0; i < n; ++i) {
      const float y = Y + i * (rowH + gap), x0 = X + (heads ? 6 : 0), w = W - (heads ? 6 : 0);
      if (heads) box(X, y, 4.5f, rowH, dim(lo, 0.8f), 1);
      box(x0 + w * at[i % 5][0], y, w * at[i % 5][1], rowH, dim(cols[i % 5], 0.85f), 1.5f);
    }
  }
  void playhead(float X, float y0, float y1, SkColor col, float w = 1.5f) const { line(X, y0, X, y1, col, w); }
  void moon(float X, float Y, float s, SkColor col) const {
    SkPathBuilder b;
    b.addCircle(cx + X, cy + Y, s);
    SkPathBuilder cut;
    cut.addCircle(cx + X + s * 0.5f, cy + Y - s * 0.3f, s * 0.85f);
    c->save();
    c->clipPath(cut.detach(), SkClipOp::kDifference, true);
    c->drawPath(b.detach(), ink(col));
    c->restore();
  }
  void sun(float X, float Y, float s, SkColor col) const {
    dot(X, Y, s * 0.5f, col);
    for (int i = 0; i < 8; ++i) { const float a = i * 0.7854f; line(X + std::cos(a) * s * 0.75f, Y + std::sin(a) * s * 0.75f, X + std::cos(a) * s, Y + std::sin(a) * s, col, 1.3f); }
  }
  void key(float X, float Y, float W, float H, SkColor col) const { box(X, Y, W, H, dim(col, 0.35f), 2.5f); box(X + 1, Y + 0.5f, W - 2, H - 3, col, 2); }
  void pads(float X, float Y, int nx, int ny, float s, float gap, const std::function<SkColor(int, int)>& col) const {
    for (int j = 0; j < ny; ++j) for (int i = 0; i < nx; ++i) box(X + i * (s + gap), Y + j * (s + gap), s, s, col(i, j), 1.5f);
  }
  void noise(float x0, float x1, float Y, float ampL, float ampR, SkColor col) const {  // a noisy line, louder on one side
    SkPathBuilder b;
    for (int i = 0; i <= 22; ++i) {
      const float k = i / 22.f, a = ampL + (ampR - ampL) * k, v = std::sin(i * 12.9898f) * 43758.5453f, f = (v - std::floor(v)) * 2 - 1;
      if (i) b.lineTo(cx + x0 + (x1 - x0) * k, cy + Y + f * a); else b.moveTo(cx + x0, cy + Y + f * a);
    }
    c->drawPath(b.detach(), pen(col, 1.2f));
  }
  void magnifier(float X, float Y, float s, SkColor col) const { ring(X, Y, s, col, 1.6f); line(X + s * 0.75f, Y + s * 0.75f, X + s * 1.7f, Y + s * 1.7f, col, 2); }
};

using Pic = void (*)(const P&);
struct Entry { const char* name; Pic draw; };

// the frame around a tiny window with a strip on one side (where the Map sits)
void dock(const P& p, int side) {
  p.win();
  p.rows(-17, -6, 34, 3, 4, 2);
  if (side == 0) p.box(-20, 6, 40, 7, p.acc, 2);
  if (side == 1) p.box(-20, -8.5f, 40, 7, p.acc, 2);
  if (side == 2) p.box(-20, -8.5f, 9, 21.5f, p.acc, 2);
  if (side == 3) p.box(11, -8.5f, 9, 21.5f, p.acc, 2);
}
// how the view follows the playhead: where it stands in the view, and what moves
void follow(const P& p, float at, int kind) {
  p.box(-20, -12, 40, 24, p.face, 3);
  p.rows(-18, -8, 36, 3, 4.5f, 2, false);
  p.playhead(-20 + 40 * at, -12, 12, p.hi, 1.6f);
  if (kind == 0) { p.arrow(-4, 9, -12, 9, p.acc); p.arrow(4, 9, 12, 9, p.acc); }                     // centred: the song moves under it
  if (kind == 1) { p.ring(-20 + 40 * at, -9, 3, p.acc, 1.5f); }                                        // the view stays
  if (kind == 2) p.arrow(-20 + 40 * at + 3, 9, 16, 9, p.acc);                                          // room ahead
  if (kind == 3) { p.line(0, -12, 0, 12, p.dim(p.lo, 0.9f), 1); p.arc(0, -4, 7, 200, 140, p.acc, 1.5f); p.poly({{4.5f, -8.5f}, {6.8f, -4.6f}, {2.6f, -4.4f}}, p.acc, 1.4f); }  // page by page
  if (kind == 4) p.arrow(8, 9, 17, 9, p.acc);                                                          // pushes at the edge
}
// an empty stretch of the arrangement drawn in one of the grid styles
void gridStyle(const P& p, const std::string& kind) {
  const float l = -2, w = 22;
  p.box(-20, -12, 40, 24, p.face, 3);
  p.rows(-18, -8, 16, 3, 4.5f, 2, false);
  const SkColor g = p.dim(p.hi, 0.6f);
  p.c->save();
  p.c->clipRect(SkRect::MakeXYWH(p.cx + l, p.cy - 11, w - 1, 22));
  if (kind == "fade") for (int i = 0; i < 6; ++i) p.line(l + 2 + i * 4, -10, l + 2 + i * 4, 10, p.dim(p.hi, 0.6f - i * 0.1f), 1);
  if (kind == "hatch") for (float q = -24; q < w + 4; q += 4) p.line(l + q, 11, l + q + 22, -11, g, 0.9f);
  if (kind == "dots") for (int j = 0; j < 4; ++j) for (float q = 3; q < w; q += 5) p.dot(l + q, -8 + j * 5.3f, 0.9f, g);
  if (kind == "bars") for (float q = 4; q < w; q += 7) for (int j = 0; j < 5; ++j) p.line(l + q, -10 + j * 4.4f, l + q, -8 + j * 4.4f, g, 1);
  if (kind == "cross") for (int j = 0; j < 3; ++j) for (float q = 5; q < w; q += 8) { p.line(l + q - 1.8f, -6 + j * 6, l + q + 1.8f, -6 + j * 6, g, 1); p.line(l + q, -7.8f + j * 6, l + q, -4.2f + j * 6, g, 1); }
  p.c->restore();
  p.line(-2, -12, -2, 12, p.acc, 1.4f);
}
// three notes on a grid, more or less clear
void notePic(const P& p, float note, float grid) {
  for (int i = 0; i < 4; ++i) p.line(-18 + i * 12, -11, -18 + i * 12, 11, p.dim(p.lo, grid), 1);
  p.box(-17, -8, 14, 4.5f, p.dim(p.trk, note), 1);
  p.box(-5, -1, 10, 4.5f, p.dim(p.trk, note), 1);
  p.box(5, 5, 12, 4.5f, p.dim(p.trk, note), 1);
}
void playheadLook(const P& p, SkColor col, float w, int style = 1) {
  p.box(-20, -12, 40, 24, p.face, 3);
  p.box(-20, -12, 40, 5, p.dim(p.lo, 0.5f), 2);
  p.rows(-18, -4.5f, 36, 3, 4, 1.5f, false);
  if (style == 2) p.line(2, -12, 2, 12, withAlpha(col, 0.3f), w + 5);
  p.line(2, style == 0 ? -7 : -12, 2, 12, col, w);
  if (style == 0) {  // the ruler's marker: see-through with a rim, as the app draws it
    p.poly({{-2.5f, -12}, {6.5f, -12}, {6.5f, -8.5f}, {2, -5}, {-2.5f, -8.5f}}, withAlpha(col, 0.26f), 1, true);
    p.poly({{-2.5f, -12}, {6.5f, -12}, {6.5f, -8.5f}, {2, -5}, {-2.5f, -8.5f}}, col, 1, false, true);
  }
}
// the playhead's parts (Settings > Arrange > Playhead), one small picture each
void phBase(const P& p, bool rows = true) {
  p.box(-20, -12, 40, 24, p.face, 3);
  p.box(-20, -12, 40, 5, p.dim(p.lo, 0.5f), 2);
  if (rows) p.rows(-18, -4.5f, 36, 3, 4, 1.5f, false);
}
void phShield(const P& p, float X, SkColor col) {
  p.poly({{X - 4.5f, -12}, {X + 4.5f, -12}, {X + 4.5f, -8.5f}, {X, -5}, {X - 4.5f, -8.5f}}, withAlpha(col, 0.26f), 1, true);
  p.poly({{X - 4.5f, -12}, {X + 4.5f, -12}, {X + 4.5f, -8.5f}, {X, -5}, {X - 4.5f, -8.5f}}, col, 1, false, true);
}
// the loop in the ruler: its band from a to b, filled up to `at`, a flag at each end (arrange/loop_hand.cpp)
void loopBand(const P& p, float a, float b, float at, SkColor col) {
  p.box(a, -12, b - a, 5, p.dim(col, 0.25f), 0);
  p.box(a, -12, at - a, 5, p.dim(col, 0.65f), 0);
  p.poly({{a, -12}, {a + 4, -12}, {a + 1, -9}, {a + 1, -7}, {a, -7}}, p.dim(col, 1), 1, true);
  p.poly({{b, -12}, {b - 4, -12}, {b - 1, -9}, {b - 1, -7}, {b, -7}}, p.dim(col, 1), 1, true);
}
void loopColour(const P& p, const char* id) {
  phBase(p);
  const SkColor col = loopColOf(id);
  loopBand(p, -14, 14, 3, col);
  for (float X : {-13.5f, 13.5f}) p.line(X, -7, X, 12, p.dim(col, 0.8f), 1);
}
void phPart(const P& p, int k) {
  const SkColor w = p.hi;
  phBase(p, k != 3 && k != 7);
  switch (k) {
    case 0:  // the line takes the clips' colours
      p.line(2, -12, 2, 12, w, 1);
      p.line(2, -4.5f, 2, -0.5f, mix(kTrack, SK_ColorWHITE, 0.5f), 2.4f);
      p.line(2, 6.5f, 2, 10.5f, mix(kGreen, SK_ColorWHITE, 0.5f), 2.4f);
      break;
    case 13:  // light on a dark ground, dark on a light one
      p.box(-14, -1, 32, 11, p.dim(w, 0.9f), 1);
      p.line(2, -12, 2, -1, w, 1.5f);
      p.line(2, -1, 2, 10, mix(w, SK_ColorBLACK, 0.16f), 1.5f);
      break;
    case 1:  // level ticks
      p.line(2, -12, 2, 12, w, 1);
      p.line(2, -2.5f, 9, -2.5f, w, 1.8f);
      p.line(2, 3, 5.5f, 3, w, 1.8f);
      p.line(2, 8.5f, 12, 8.5f, w, 1.8f);
      break;
    case 2:  // the veil over what has played
      p.box(-14, -7, 16, 19, withAlpha(SK_ColorWHITE, 0.2f), 0);
      p.line(2, -12, 2, 12, w, 1.3f);
      break;
    case 3:  // stopped, playing
      p.line(-9, -12, -9, 12, withAlpha(w, 0.45f), 1.2f);
      p.box(-12, 2, 6, 6, withAlpha(w, 0.45f), 1);
      p.line(9, -12, 9, 12, w, 1.6f);
      p.poly({{12, 1}, {18, 5}, {12, 9}}, p.ok, 1, true);
      break;
    case 4:  // recording
      p.box(-12, -7.5f, 14, 2.5f, p.rec, 1);
      p.line(2, -12, 2, 12, p.rec, 1.6f);
      p.dot(11, -1, 3.2f, p.rec);
      break;
    case 5:  // the loop: the marker shows up at its start
      loopBand(p, -12, 10, 7, loopCol());
      p.line(7, -12, 7, 12, loopHi(), 1.5f);
      for (float y = -7; y < 11; y += 4) p.line(-12, y, -12, y + 2, withAlpha(loopHi(), 0.8f), 1.3f);
      p.arrow(4, 9, -9, 9, p.acc);
      break;
    case 6:  // the start mark
      p.line(9, -12, 9, 12, w, 1.4f);
      p.poly({{-13, -7}, {-7, -7}, {-10, -3}}, w, 1, true);
      p.arrow(6, 9, -8, 9, p.acc);
      break;
    case 7:  // the count-in
      for (float y = -6; y < 11; y += 4.5f) p.line(0, y, 0, y + 2.4f, w, 1.4f);
      for (int i = 0; i < 4; ++i) p.dot(-7.5f + i * 5, -9.5f, 1.7f, i < 2 ? w : withAlpha(w, 0.35f));
      p.metro(12, 3, p.dim(p.lo, 0.9f), w);
      break;
    case 8:  // out of sight: a pointer at the edge
      p.box(6, -11.5f, 13, 6.5f, w, 3.2f);
      p.poly({{13.5f, -10}, {16.5f, -8.2f}, {13.5f, -6.4f}}, p.t.bg, 1.4f);
      p.line(8.5f, -8.2f, 11.5f, -8.2f, p.t.bg, 1.3f);
      break;
    case 9:  // the read-out while it is dragged
      p.line(-8, -7, -8, 12, w, 1.3f);
      phShield(p, -8, w);
      p.box(-2, -12, 20, 8, w, 2.5f);
      p.text("5.3", 8, -5.6f, 6.5f, p.t.bg, true);
      break;
    case 10:  // a faint line under the pointer
      p.line(-10, -12, -10, 12, w, 1.4f);
      p.line(6, -12, 6, 12, withAlpha(w, 0.35f), 1);
      p.pointer(7, -4, w);
      break;
    case 11:  // quick actions beside the marker
      p.line(-12, -7, -12, 12, w, 1.3f);
      phShield(p, -12, w);
      p.box(-5, -12.5f, 24, 8, w, 4);
      for (int i = 0; i < 4; ++i) p.dot(-1 + i * 5.3f, -8.5f, 1.5f, p.t.bg);
      break;
    case 12:  // the streak after a jump
      for (int i = 0; i < 6; ++i) p.box(-14 + i * 4, -7.6f, 4, 1.6f, withAlpha(w, 0.1f + i * 0.14f), 0);
      p.line(10, -12, 10, 12, w, 1.5f);
      p.line(-14, -7, -14, 12, withAlpha(w, 0.25f), 1);
      break;
  }
}
void phFlag(const P& p, const char* says) {
  phBase(p);
  p.line(-13, -12, -13, 12, p.hi, 1.2f);
  p.box(-13, -12, 27, 8.5f, p.hi, 2);
  p.text(says, 0.5f, -5.4f, 6.5f, p.t.bg, true);
}
void click(const P& p, int with) {  // the metronome, with what it plays along to
  p.metro(-7, 0, p.face, p.hi);
  if (with == 0) p.poly({{7, -5}, {16, 0}, {7, 5}}, p.ok, 1, true);
  if (with == 1) p.dot(11, 0, 4.5f, p.rec);
  if (with == 2) for (int i = 0; i < 4; ++i) p.dot(5 + i * 4.5f, 0, 1.5f, i == 3 ? p.acc : p.hi);
}
void plug(const P& p, float X, float Y, SkColor col) {
  p.box(X - 4, Y - 3, 8, 7, col, 2);
  p.line(X - 2, Y - 3, X - 2, Y - 7, col, 1.5f);
  p.line(X + 2, Y - 3, X + 2, Y - 7, col, 1.5f);
  p.line(X, Y + 4, X, Y + 9, col, 1.5f);
}
void limited(const P& p) {  // a wave that stops at a ceiling
  p.line(-20, -8, 20, -8, p.org, 1.3f);
  p.c->save();
  p.c->clipRect(SkRect::MakeLTRB(p.cx - 20, p.cy - 7.5f, p.cx + 20, p.cy + 13));
  p.wave(-19, 19, 3, 15, 2.2f, p.ok, 1.6f);
  p.c->restore();
}
void range(const P& p, float a, float b, bool loop) {
  p.box(-20, -3, 40, 9, p.dim(p.lo, 0.5f), 2);
  p.box(-20 + 40 * a, -3, 40 * (b - a), 9, p.acc, 2);
  if (loop) p.poly({{-20 + 40 * a, -6}, {-20 + 40 * a, -9}, {-20 + 40 * b, -9}, {-20 + 40 * b, -6}}, p.hi, 1.3f);
  else if (a > 0) p.line(-20 + 40 * a, -10, -20 + 40 * a, 10, p.hi, 1.5f);
}

const std::map<std::string, Entry>& table() {
  static const std::map<std::string, Entry> m = {
      // ------------------------------------------------------------------------------------------------ General
      {"general.splash", {"Splash screen", [](const P& p) { p.win(); p.box(-10, -2, 20, 8, p.acc, 4); p.line(-5, 2, 3, 2, p.t.bg, 1.5f); }}},
      {"general.fullScreen", {"Full screen", [](const P& p) { p.frame(-19, -12, 38, 24, p.lo, 3); p.arrow(-4, -2.5f, -14, -8.5f, p.hi); p.arrow(4, 2.5f, 14, 8.5f, p.hi); }}},
      {"general.startScreen", {"Start screen", [](const P& p) { p.win(); for (int i = 0; i < 3; ++i) p.box(-15.5f + i * 11, -4, 9, 12, i == 0 ? p.acc : p.dim(p.hi, 0.55f), 2); }}},
      {"general.tooltips", {"Tooltips", [](const P& p) { p.pointer(-15, -2, p.hi); p.box(-5, -11, 24, 13, p.unit, 3); p.line(-1, -7, 14, -7, p.t.bg, 1.4f); p.line(-1, -3, 9, -3, p.t.bg, 1.4f); }}},
      {"general.hints", {"Hints on top", [](const P& p) { p.box(-20, -12, 40, 24, p.face, 3); p.box(-20, -12, 40, 7, p.dim(p.lo, 0.6f), 2); p.line(-16, -8.5f, 6, -8.5f, p.unit, 1.6f); p.pointer(-2, 0, p.hi); }}},
      {"general.tourButton", {"Help button", [](const P& p) { p.ring(0, 0, 10, p.acc, 1.6f); p.text("?", 0, 5, 14, p.hi, true); }}},
      {"general.restoreSession", {"Reopen last song", [](const P& p) { p.sheet(-14, -10); p.turn(9, 1, 7, p.acc); }}},
      {"general.checkUpdates", {"Look for updates", [](const P& p) { p.arrow(0, -11, 0, 2, p.hi, 4, 1.7f); p.poly({{-10, 3}, {-10, 9}, {10, 9}, {10, 3}}, p.lo, 1.6f); p.dot(11, -8, 3, p.ok); }}},
      {"general.notifications=all", {"All", [](const P& p) { p.frame(-19, -12, 38, 24, p.lo, 3); for (int i = 0; i < 3; ++i) p.box(1, -9 + i * 6.7f, 15, 5, i == 0 ? p.acc : i == 1 ? p.org : p.hi, 1.5f); }}},
      {"general.notifications=important", {"Warnings only", [](const P& p) { p.frame(-19, -12, 38, 24, p.lo, 3); p.box(1, 4.4f, 15, 5, p.org, 1.5f); p.text("!", -8, 5, 14, p.org, true); }}},
      {"general.notifications=off", {"Off", [](const P& p) { p.frame(-19, -12, 38, 24, p.lo, 3); p.box(1, 4.4f, 15, 5, p.dim(p.lo, 0.5f), 1.5f); p.line(-2, 12, 19, 1, p.lo, 1.5f); }}},
      {"settings.backupNow", {"Back up now", [](const P& p) { p.box(-12, 1, 24, 10, p.face, 2); p.box(-14, -3, 28, 5, p.lo, 1.5f); p.arrow(0, -13, 0, -5, p.acc, 3, 1.6f); }}},
      {"settings.backups", {"Backups…", [](const P& p) { for (int i = 0; i < 3; ++i) p.box(-15 + i * 3, -9 + i * 5, 22, 8, i == 2 ? p.face : p.dim(p.lo, 0.5f + 0.2f * i), 2); p.clock(11, -4, 6.5f, p.acc); }}},
      {"customise.save", {"Save as a file…", [](const P& p) { p.sheet(-13, -10); p.arrow(4, 3, 15, -8, p.acc, 3.5f, 1.6f); }}},
      {"customise.open", {"Open a file…", [](const P& p) { p.folder(-14, -8, 26, 18); p.arrow(16, -11, 6, -1, p.acc, 3.5f, 1.6f); }}},
      // ------------------------------------------------------------------------------------------------ Look
      {"look.follow", {"Day and night", [](const P& p) { p.sun(-9, 0, 9, p.unit); p.moon(10, 0, 7, p.hi); p.line(0, -11, 0, 11, p.lo, 1); }}},
      {"look.stageLive", {"Stage in Live", [](const P& p) { p.box(-15, -10, 30, 20, SK_ColorBLACK, 2); p.line(-9, 4, 9, 4, p.lo, 1.2f); for (int i = 0; i < 3; ++i) p.box(-9 + i * 7, -4, 4, 6, i == 1 ? p.acc : p.lo, 1); }}},
      {"look.safe", {"Colour-blind safe", [](const P& p) { static const SkColor a[3] = {0xff4d9fe8, 0xffedc82f, 0xffd83f92}; for (int i = 0; i < 3; ++i) p.box(-14 + i * 10, -5, 8, 10, a[i], 1.5f); }}},  // colour: the colours this setting brings
      {"look.accentTrack", {"Accent from track", [](const P& p) { p.box(-16, -8, 14, 16, p.face, 2); p.box(-16, -8, 3, 16, kOrange, 1); p.line(2, 4, 16, 4, p.lo, 3); p.line(2, 4, 10, 4, kOrange, 3); }}},
      {"look.recolourTracks", {"Recolour tracks", [](const P& p) { static const SkColor a[3] = {kTrack, kOrange, kGreen}; for (int i = 0; i < 3; ++i) { p.box(-19, -10 + i * 7.5f, 14, 5.5f, p.dim(p.lo, 0.7f), 1.5f); p.box(5, -10 + i * 7.5f, 14, 5.5f, p.dim(a[i], 1), 1.5f); } p.arrow(-3, 0, 3, 0, p.hi, 2.6f); }}},
      {"look.reduceMotion", {"Fewer animations", [](const P& p) { p.box(4, -6, 12, 12, p.acc, 3); for (int i = 0; i < 3; ++i) p.line(-16 + i * 2, -4 + i * 4, -1, -4 + i * 4, p.lo, 1.4f); p.line(-17, 9, 0, -9, p.rec, 1.6f); }}},
      {"look.density=dense", {"Dense", [](const P& p) { p.rows(-18, -11, 36, 5, 3.2f, 1.5f); }}},
      {"look.density=today", {"Medium", [](const P& p) { p.rows(-18, -11, 36, 4, 4.4f, 1.6f); }}},
      {"look.density=roomy", {"Roomy", [](const P& p) { p.rows(-18, -11, 36, 3, 6.3f, 1.8f); }}},
      {"look.noteContrast=soft", {"Soft", [](const P& p) { notePic(p, 0.5f, 0.25f); }}},
      {"look.noteContrast=medium", {"Medium", [](const P& p) { notePic(p, 0.72f, 0.45f); }}},
      {"look.noteContrast=strong", {"Strong", [](const P& p) { notePic(p, 1, 0.8f); }}},
      {"look.gridTicks", {"Beat lines", [](const P& p) { for (int i = 0; i <= 8; ++i) p.line(-18 + i * 4.5f, -10, -18 + i * 4.5f, 10, i % 4 == 0 ? p.dim(p.hi, 0.7f) : p.acc, i % 4 == 0 ? 1.4f : 0.9f); }}},
      {"look.grid4", {"Every 4 bars", [](const P& p) { for (int i = 0; i <= 8; ++i) p.line(-18 + i * 4.5f, -10, -18 + i * 4.5f, 10, i % 4 == 0 ? p.acc : p.dim(p.lo, 0.6f), i % 4 == 0 ? 1.8f : 0.9f); }}},
      {"look.caliper", {"Measuring line", [](const P& p) { p.box(-16, -9, 28, 9, p.trk, 2); p.line(-16, 6, 12, 6, p.unit, 1.2f); p.line(-16, 3, -16, 9, p.unit, 1.2f); p.line(12, 3, 12, 9, p.unit, 1.2f); p.arrow(12, -4.5f, 19, -4.5f, p.hi, 2.6f); }}},
      {"look.lfoOrbit", {"LFO orbit", [](const P& p) { p.wave(-19, 3, 0, 7, 1.5f, p.acc); p.ring(12, 0, 7, p.lo, 1.2f); p.dot(12 + 4.9f, -4.9f, 2, p.unit); p.dot(12, 0, 1.2f, p.hi); }}},
      {"look.loudSettle", {"± on loudness", [](const P& p) { p.text("−14.2", -3, 0, 12, p.hi, true); p.text("± 0.1", -3, 10.5f, 9, p.ok); p.dot(17, -4, 2.4f, p.ok); }}},
      {"look.sunrise", {"Sunrise", [](const P& p) { p.line(-19, 7, 19, 7, p.lo, 1.3f); p.c->save(); p.c->clipRect(SkRect::MakeLTRB(p.cx - 20, p.cy - 14, p.cx + 20, p.cy + 6.5f)); p.dot(0, 7, 8, p.unit); p.c->restore(); p.arc(0, 7, 13, 180, 115, p.org, 1.6f); for (int i = 0; i <= 5; ++i) { const float a = (180 + i * 36) * 0.017453f; p.dot(std::cos(a) * 16.5f, 7 + std::sin(a) * 16.5f, 0.8f, p.lo); } }}},
      {"look.gridCross", {"Grid numbers", [](const P& p) { for (int i = 0; i < 3; ++i) { p.line(-12 + i * 12, -11, -12 + i * 12, 11, p.dim(p.lo, 0.7f), 1); p.line(-19, -7 + i * 7, 19, -7 + i * 7, p.dim(p.lo, 0.7f), 1); } p.box(1, -6, 15, 9, p.unit, 2); p.text("5·2", 8.5f, 1, 8, p.t.bg, true); }}},
      {"look.waveHover", {"Quiet waves grow", [](const P& p) { p.bars(-19, 0, 5, 3.3f, 2, p.dim(p.trk, 0.8f), 3); p.bars(0, 0, 6, 3.3f, 2, p.trk, 16, 1); p.pointer(8, 3, p.hi); }}},
      {"look.sketches", {"Sketch drawings", [](const P& p) { SkPathBuilder b; for (int i = 0; i <= 60; ++i) { const float a = i * 0.26f, r = 1 + i * 0.19f; if (i) b.lineTo(p.cx + std::cos(a) * r, p.cy + std::sin(a) * r); else b.moveTo(p.cx + r, p.cy); } p.c->drawPath(b.detach(), P::pen(p.dim(p.hi, 0.75f), 1)); p.text("+", 15, 4, 12, p.acc, true); }}},
      // the preset picker (devices/preset_wheel.cpp): the list that fades out, the groups beside it, its marks
      {"picker.size=full", {"Full", [](const P& p) { for (int i = -3; i <= 3; ++i) { const float k = 1 - std::abs(i) * 0.2f; p.line(-13 * k, i * 3.6f, 13 * k, i * 3.6f, i ? p.dim(p.hi, k * 0.8f) : p.acc, i ? 1.3f : 2); } }}},
      {"picker.size=compact", {"Compact", [](const P& p) { for (int i = -1; i <= 1; ++i) { const float k = 1 - std::abs(i) * 0.25f; p.line(-9 * k, i * 3.6f, 9 * k, i * 3.6f, i ? p.dim(p.hi, k * 0.8f) : p.acc, i ? 1.3f : 2); } }}},
      {"picker.bounce", {"Glide", [](const P& p) { p.line(-14, 0, 14, 0, p.acc, 2); p.line(-11, -6, 11, -6, p.dim(p.hi, 0.6f), 1.2f); p.line(-11, 6, 11, 6, p.dim(p.hi, 0.6f), 1.2f); p.arrow(18, -9, 18, -1, p.unit, 2.8f, 1.3f); p.line(15, 3, 21, 3, p.unit, 1.2f); }}},
      {"look.mixerButton=sliders", {"Three sliders", [](const P& p) { p.key(-18, -8, 36, 16, p.face); static const float kY[3] = {2, -3, 0}; for (int i = 0; i < 3; ++i) { p.line(-11 + i * 6, -5.5f, -11 + i * 6, 5.5f, p.lo, 1); p.box(-13 + i * 6, kY[i] - 1.5f, 4, 3, 1, p.hi); } for (int i = 0; i < 2; ++i) p.line(8 + i * 3, i ? -1 : -3, 8 + i * 3, 5.5f, p.ok, 1.4f); }}},
      {"look.mixerButton=line", {"Name and level", [](const P& p) { p.key(-18, -8, 36, 16, p.face); p.text("Mixer", 0, -0.5f, 8.5f, p.hi, true); p.line(-12, 2.5f, 8, 2.5f, p.ok, 1.4f); p.line(-12, 5, 3, 5, p.ok, 1.4f); }}},
      {"look.mixerButton=faders", {"Faders", [](const P& p) { p.key(-18, -8, 36, 16, p.face); for (int i = 0; i < 5; ++i) { p.line(-12 + i * 6, -5, -12 + i * 6, 4, p.lo, 1); p.box(-14 + i * 6, -3 + (i * 3) % 5, 4, 2.4f, p.hi, 1); } }}},
      {"look.mixerButton=bars", {"Level bars", [](const P& p) { p.key(-18, -8, 36, 16, p.face); for (int i = 0; i < 7; ++i) { const float h = 3 + (i * 5) % 8; p.box(-14 + i * 4.2f, 5 - h, 3, h, p.ok, 1); } }}},
      {"look.mixerButton=volume", {"Name and volume", [](const P& p) { p.key(-18, -8, 36, 16, p.face); p.text("Mixer", -6, 2, 8, p.hi, true); p.text("−6", 10, 2.5f, 8.5f, p.unit, true); }}},
      {"look.barShrink", {"Shrink the bar", [](const P& p) { p.box(-19, -9, 38, 6, p.dim(p.lo, 0.7f), 2); p.box(-11, 4, 22, 6, p.face, 2); for (int i = 0; i < 3; ++i) p.dot(-6 + i * 6, 7, 1.5f, p.hi); p.arrow(-19, 7, -14, 7, p.acc, 2.4f); p.arrow(19, 7, 14, 7, p.acc, 2.4f); }}},
      {"look.waveTone", {"Low, mid, high", [](const P& p) { for (int i = 0; i < 11; ++i) { const float h = 3 + 16 * std::fabs(std::sin(i * 0.9f + 0.4f)); p.box(-18 + i * 3.4f, -h / 2, 2.2f, h, i < 4 ? mix(kTrack, SK_ColorBLACK, p.lit ? 0.75f : 0.5f) : i < 8 ? p.trk : mix(kTrack, SK_ColorWHITE, p.lit ? 0.5f : 0.7f), 1.1f); } }}},
      {"look.waveScale", {"Scale bars", [](const P& p) { p.bars(-18, -2, 9, 3.4f, 2.2f, p.trk, 14, 2); p.line(13, -8, 13, 4, p.unit, 1.2f); p.line(11, -8, 15, -8, p.unit, 1.2f); p.line(11, 4, 15, 4, p.unit, 1.2f); p.line(-18, 10, -6, 10, p.unit, 1.2f); }}},
      {"look.dragChange", {"Change in dial", [](const P& p) { p.arc(0, 1, 11, 135, 270, p.lo, 2); p.arc(0, 1, 11, 135, 170, p.acc, 2); p.text("+3", 0, 5, 10, p.unit, true); }}},
      {"comfort.night", {"Night", [](const P& p) { p.moon(-2, 0, 10, p.unit); p.dot(12, -7, 1.3f, p.hi); p.dot(15, 3, 1, p.hi); }}},
      {"comfort.nightWhen=always", {"All the time", [](const P& p) { p.moon(-10, 0, 8, p.unit); p.line(2, 0, 18, 0, p.hi, 1.6f); p.dot(2, 0, 2, p.hi); p.dot(18, 0, 2, p.hi); }}},
      {"comfort.nightWhen=clock", {"By the clock", [](const P& p) { p.clock(0, 0, 11, p.lo); p.arc(0, 0, 11, 45, 150, p.unit, 2.6f); }}},
      {"comfort.staticDim", {"Dim still parts", [](const P& p) { for (int i = 0; i < 3; ++i) p.box(-18 + i * 13, -6, 10, 12, i == 1 ? p.hi : p.dim(p.hi, 0.4f), 2.5f); }}},
      {"comfort.idleDim", {"Dim when idle", [](const P& p) { p.box(-17, -11, 34, 20, p.dim(p.lo, 0.5f), 3); p.line(-5, 12, 5, 12, p.lo, 1.6f); p.text("z", -5, 3, 11, p.hi, true); p.text("z", 3, -1, 8.5f, p.hi, true); p.text("z", 9, -4.5f, 6.5f, p.hi, true); }}},
      {"comfort.focus", {"Focus", [](const P& p) { p.rows(-12, -6, 24, 3, 3.6f, 1.6f, false); for (float sx : {-1.f, 1.f}) for (float sy : {-1.f, 1.f}) p.poly({{sx * 19, sy * 6}, {sx * 19, sy * 12}, {sx * 12, sy * 12}}, p.acc, 1.6f); }}},
      // ------------------------------------------------------------------------------------------------ Layout
      {"layout.map", {"Map", [](const P& p) { p.win(); p.box(-18, 5, 36, 6.5f, p.dsp, 1.5f); for (int i = 0; i < 3; ++i) p.box(-16 + i * 3, 6 + i * 1.6f, 22 - i * 5, 1.2f, i == 0 ? p.trk : i == 1 ? p.org : p.ok, 0.6f); p.frame(-12, 5.5f, 11, 5.5f, p.hi, 1, 1); }}},
      {"layout.mapHover", {"Comes up at edge", [](const P& p) { p.win(); p.box(-18, 5, 36, 6.5f, p.dim(p.acc, 0.8f), 1.5f); p.arrow(0, 3, 0, -5, p.hi, 3, 1.5f); p.pointer(6, 3, p.hi); }}},
      {"layout.mapSeveral", {"Several Maps at once", [](const P& p) { dock(p, 3); p.box(-20, 8, 30, 5, p.acc, 2); }}},
      {"layout.viz", {"Visualizer", [](const P& p) { for (int i = 0; i < 10; ++i) { const float h = 4 + 16 * std::fabs(std::sin(i * 0.55f + 0.5f)) * (1 - i * 0.05f); p.box(-18 + i * 3.8f, 10 - h, 2.6f, h, i > 7 ? p.org : p.ok, 1); } }}},
      {"layout.mapSide=bottom", {"Bottom", [](const P& p) { dock(p, 0); }}},
      {"layout.mapSide=top", {"Top", [](const P& p) { dock(p, 1); }}},
      {"layout.mapSide=left", {"Left", [](const P& p) { dock(p, 2); }}},
      {"layout.mapSide=right", {"Right", [](const P& p) { dock(p, 3); }}},
      {"look.tempoOrbit", {"Tempo orbit", [](const P& p) { p.ring(0, 0, 11, p.lo, 1.1f); p.ring(0, 0, 5.5f, p.lo, 1.1f); p.dot(0, 0, 1.6f, p.hi); p.dot(3.9f, -3.9f, 2, p.acc); p.dot(-9.5f, 5.5f, 2.4f, p.unit); }}},
      // ------------------------------------------------------------------------------------------------ Audio
      {"audio.inputChannels=1+2", {"Stereo 1 + 2", [](const P& p) { for (int i = 0; i < 2; ++i) { p.dot(-8 + i * 16, 0, 7, p.acc); p.text(i ? "2" : "1", -8 + i * 16, 3.5f, 9.5f, p.t.onAccent, true); } }}},
      {"audio.inputChannels=1", {"Input 1", [](const P& p) { p.dot(-8, 0, 7, p.acc); p.text("1", -8, 3.5f, 9.5f, p.t.onAccent, true); p.ring(8, 0, 6.3f, p.lo); p.text("2", 8, 3.5f, 9.5f, p.lo); }}},
      {"audio.inputChannels=2", {"Input 2", [](const P& p) { p.ring(-8, 0, 6.3f, p.lo); p.text("1", -8, 3.5f, 9.5f, p.lo); p.dot(8, 0, 7, p.acc); p.text("2", 8, 3.5f, 9.5f, p.t.onAccent, true); }}},
      {"audio.hearInput", {"Hear yourself", [](const P& p) { p.mic(-12, 0, 9, p.hi); p.arrow(-5, 0, 3, 0, p.acc, 2.8f); p.phones(12, 1, 6.5f, p.hi); }}},
      {"audio.sampleRate=auto", {"", [](const P& p) { p.num("Auto", "as the device"); }}},
      {"audio.sampleRate=44100", {"", [](const P& p) { p.num("44.1", "kHz"); }}},
      {"audio.sampleRate=48000", {"", [](const P& p) { p.num("48", "kHz"); }}},
      {"audio.sampleRate=96000", {"", [](const P& p) { p.num("96", "kHz"); }}},
      {"audio.buffer=auto", {"", [](const P& p) { p.num("Auto"); }}},
      {"audio.buffer=32", {"", [](const P& p) { p.num("32", "samples"); }}},
      {"audio.buffer=64", {"", [](const P& p) { p.num("64", "samples"); }}},
      {"audio.buffer=128", {"", [](const P& p) { p.num("128", "samples"); }}},
      {"audio.buffer=256", {"", [](const P& p) { p.num("256", "samples"); }}},
      {"audio.buffer=512", {"", [](const P& p) { p.num("512", "samples"); }}},
      {"audio.buffer=1024", {"", [](const P& p) { p.num("1024", "samples"); }}},
      {"audio.buffer=2048", {"", [](const P& p) { p.num("2048", "samples"); }}},
      {"audio.buffer=4096", {"", [](const P& p) { p.num("4096", "samples"); }}},
      {"audio.buffer=8192", {"", [](const P& p) { p.num("8192", "samples"); }}},
      {"audio.lowMonitor", {"Reduced latency", [](const P& p) { p.mic(-14, 0, 9, p.hi); p.arrow(-7, -3, 3, -3, p.acc, 2.4f); p.arrow(-7, 3, 3, 3, p.acc, 2.4f); p.phones(13, 1, 6.5f, p.hi); }}},
      {"audio.checkDevice", {"Check the output", [](const P& p) { p.speaker(-14, 0, 16, p.hi); p.check(9, 0, 6, p.ok); }}},
      {"audio.setup=listen", {"Listening", [](const P& p) { p.phones(0, 2, 10, p.hi); }}},
      {"audio.setup=rec", {"Recording", [](const P& p) { p.mic(-4, -1, 11, p.hi); p.dot(11, -7, 3.5f, p.rec); }}},
      {"audio.armSetup=audio", {"An audio track", [](const P& p) { p.dot(-14, 0, 4.5f, p.rec); p.bars(-5, 0, 7, 3.4f, 2.2f, p.trk, 14, 1); }}},
      {"audio.armSetup=any", {"Any track", [](const P& p) { p.dot(-14, 0, 4.5f, p.rec); p.bars(-5, -5, 7, 3.4f, 2.2f, p.trk, 7, 1); for (int i = 0; i < 4; ++i) p.box(-5 + i * 6, 3 + (i * 3) % 5, 5, 2.4f, p.org, 1); }}},
      {"audio.armSetup=off", {"Never", [](const P& p) { p.dot(-10, 0, 4.5f, p.dim(p.rec, 0.6f)); p.arrow(-2, 0, 8, 0, p.lo, 2.8f); p.cross(13, 0, 3.5f, p.hi); }}},
      {"audio.deviceMode=auto", {"Automatic", [](const P& p) { p.text("A", 0, 6, 17, p.acc, true); }}},
      {"audio.deviceMode=dac", {"DAC", [](const P& p) { p.box(-17, -7, 16, 14, p.face, 2.5f); p.arrow(1, 0, 8, 0, p.acc, 2.8f); p.phones(15, 1, 5, p.hi); }}},
      {"audio.deviceMode=int", {"Interface", [](const P& p) { p.mic(-15, 0, 7, p.hi); p.arrow(-10, 0, -4, 0, p.acc, 2.6f); p.box(-2, -7, 14, 14, p.face, 2.5f); p.arrow(13, 0, 19, 0, p.acc, 2.6f); }}},
      {"audio.keepRate", {"Keep the rate", [](const P& p) { p.text("48", -7, 5, 14, p.hi, true); p.box(8, -1, 9, 8, p.unit, 1.5f); p.arc(12.5f, -1, 3, 180, 180, p.unit, 1.5f); }}},
      {"audio.volumeKeys", {"Volume keys", [](const P& p) { p.box(-19, -7, 17, 14, p.face, 2.5f); p.speaker(-11, 0, 9, p.hi); p.arrow(1, 0, 7, 0, p.acc, 2.6f); p.bars(10, -7, 3, 2.4f, 2, p.ok, 9, 1); }}},
      {"audio.fadeIn", {"Fade in", [](const P& p) { p.poly({{-18, 9}, {8, -9}, {18, -9}, {18, 9}}, p.dim(p.ok, 0.35f), 1, true); p.poly({{-18, 9}, {8, -9}, {18, -9}}, p.ok, 1.8f); }}},
      {"audio.unplug=ask", {"Stop and ask", [](const P& p) { plug(p, -10, 0, p.hi); p.text("?", 9, 6, 16, p.acc, true); }}},
      {"audio.unplug=keep", {"Keep playing", [](const P& p) { plug(p, -10, 0, p.hi); p.poly({{4, -7}, {16, 0}, {4, 7}}, p.ok, 1, true); }}},
      {"audio.unplug=wait", {"Wait for it", [](const P& p) { plug(p, -10, 0, p.hi); p.box(4, -6, 4, 12, p.unit, 1); p.box(11, -6, 4, 12, p.unit, 1); }}},
      {"audio.swapLR", {"Swap L and R", [](const P& p) { p.text("L", -14, 5, 13, p.hi, true); p.text("R", 14, 5, 13, p.hi, true); p.arrow(-6, -3, 6, -3, p.acc, 2.6f); p.arrow(6, 3, -6, 3, p.acc, 2.6f); }}},
      {"audio.monoCheck", {"Mono", [](const P& p) { p.ring(-5, 0, 8, p.acc, 1.6f); p.ring(5, 0, 8, p.acc, 1.6f); p.dot(0, 0, 2.2f, p.hi); }}},
      {"audio.limiter", {"Safety limiter", [](const P& p) { limited(p); }}},
      {"audio.ceiling=-0.3", {"", [](const P& p) { p.num("−0.3", "dBFS"); }}},
      {"audio.ceiling=-1", {"", [](const P& p) { p.num("−1", "dBFS"); }}},
      {"audio.ceiling=-3", {"", [](const P& p) { p.num("−3", "dBFS"); }}},
      {"audio.ceiling=-6", {"", [](const P& p) { p.num("−6", "dBFS"); }}},
      {"audio.ceiling=-10", {"", [](const P& p) { p.num("−10", "dBFS"); }}},
      {"audio.dcBlock", {"DC filter", [](const P& p) { p.line(-19, 4, 19, 4, p.lo, 1); p.wave(-18, 4, -3, 4, 1.5f, p.dim(p.lo, 0.9f), 1.3f); p.wave(4, 18, 4, 4, 1, p.ok, 1.6f); p.arrow(0, -6, 0, 2, p.acc, 2.4f); }}},
      {"audio.headroom=0", {"", [](const P& p) { p.num("0", "dB"); }}},
      {"audio.headroom=-3", {"", [](const P& p) { p.num("−3", "dB"); }}},
      {"audio.headroom=-6", {"", [](const P& p) { p.num("−6", "dB"); }}},
      {"audio.headroom=-12", {"", [](const P& p) { p.num("−12", "dB"); }}},
      {"audio.bitPerfect", {"Bit-perfect", [](const P& p) { for (int i = 0; i < 4; ++i) { p.box(-19 + i * 4, -3, 3, 6, (i * 3) % 2 ? p.hi : p.lo, 0.8f); p.box(5 + i * 4, -3, 3, 6, (i * 3) % 2 ? p.hi : p.lo, 0.8f); } p.line(-2, -2, 2, -2, p.ok, 1.6f); p.line(-2, 2, 2, 2, p.ok, 1.6f); }}},
      {"audio.toneKind=sine", {"Sine", [](const P& p) { p.wave(-18, 18, 0, 9, 2, p.acc, 1.7f); }}},
      {"audio.toneKind=sweep", {"Sweep", [](const P& p) { SkPathBuilder b; for (int i = 0; i <= 70; ++i) { const float k = i / 70.f; const float px = p.cx - 18 + 36 * k, py = p.cy - std::sin(k * k * 34) * 9; if (i) b.lineTo(px, py); else b.moveTo(px, py); } p.c->drawPath(b.detach(), P::pen(p.acc, 1.4f)); }}},
      {"audio.toneKind=pink", {"Pink noise", [](const P& p) { p.noise(-18, 18, 0, 10, 3, 0xffff8fb5 & (p.lit ? 0xffffffff : 0x80ffffff)); }}},
      {"audio.toneKind=white", {"White noise", [](const P& p) { p.noise(-18, 18, 0, 8, 8, p.hi); }}},
      {"audio.toneKind=lr", {"Left, right", [](const P& p) { p.speaker(-18, 0, 13, p.acc); p.speaker(6, 0, 13, p.lo); p.arrow(-6, -8, 3, -8, p.hi, 2.4f, 1.2f); }}},
      {"audio.araClips", {"ARA edits clips", [](const P& p) { p.box(-19, -10, 38, 20, p.dim(p.trk, 0.35f), 3); static const float n[5][3] = {{-15, 2, 7}, {-7, -3, 6}, {0, -6, 5}, {6, -1, 6}, {12, 3, 5}}; for (auto& q : n) p.box(q[0], q[1], q[2], 4.5f, p.org, 2.2f); }}},
      // ------------------------------------------------------------------------------------------------ Record and MIDI
      {"midi.push1", {"Push 1", [](const P& p) { p.box(-19, -12, 38, 24, p.face, 3); p.box(-15, -9.5f, 30, 4, p.dsp, 1); p.pads(-15, -3.5f, 6, 3, 3.6f, 1.5f, [&](int i, int j) { return (i + j * 2) % 5 == 0 ? p.acc : (i * 3 + j) % 7 == 0 ? p.org : p.dim(p.hi, 0.45f); }); }}},
      {"midi.pushWindow", {"Push window", [](const P& p) { p.box(-20, -13, 40, 26, p.face, 3); p.box(-20, -13, 40, 5, p.dim(p.hi, 0.35f), 2); p.pads(-9, -5, 4, 4, 3.2f, 1.2f, [&](int i, int j) { return (i + j) % 3 == 0 ? p.acc : p.dim(p.hi, 0.6f); }); }}},
      {"midi.padBrightness=low", {"Low", [](const P& p) { p.pads(-13, -9, 3, 2, 8, 1.5f, [&](int, int) { return p.dim(p.acc, 0.3f); }); }}},
      {"midi.padBrightness=medium", {"Medium", [](const P& p) { p.pads(-13, -9, 3, 2, 8, 1.5f, [&](int, int) { return p.dim(p.acc, 0.6f); }); }}},
      {"midi.padBrightness=high", {"High", [](const P& p) { p.pads(-13, -9, 3, 2, 8, 1.5f, [&](int, int) { return p.acc; }); }}},
      {"midi.pushHold=100", {"", [](const P& p) { p.num("100", "ms"); }}},
      {"midi.pushHold=140", {"", [](const P& p) { p.num("140", "ms"); }}},
      {"midi.pushHold=180", {"", [](const P& p) { p.num("180", "ms"); }}},
      {"midi.pushHold=250", {"", [](const P& p) { p.num("250", "ms"); }}},
      {"midi.pushHold=350", {"", [](const P& p) { p.num("350", "ms"); }}},
      {"midi.capQuantize=off", {"", [](const P& p) { p.num("Off", "my timing"); }}},
      {"midi.capQuantize=1/16", {"", [](const P& p) { p.num("1/16", "notes"); }}},
      {"midi.capQuantize=1/8", {"", [](const P& p) { p.num("1/8", "notes"); }}},
      {"midi.capQuantize=1/4", {"", [](const P& p) { p.num("1/4", "notes"); }}},
      {"midi.capPlace=played", {"Where I played it", [](const P& p) { p.box(-19, -4, 38, 8, p.dim(p.lo, 0.4f), 2); p.box(-12, -4, 14, 8, p.org, 2); p.playhead(12, -11, 11, p.hi); }}},
      {"midi.capPlace=playhead", {"At the playhead", [](const P& p) { p.box(-19, -4, 38, 8, p.dim(p.lo, 0.4f), 2); p.box(0, -4, 14, 8, p.org, 2); p.playhead(0, -11, 11, p.hi); }}},
      {"midi.metronome", {"Metronome", [](const P& p) { p.metro(0, 0, p.face, p.acc); }}},
      {"midi.countIn", {"Count-in", [](const P& p) { for (int i = 0; i < 4; ++i) p.text(std::to_string(i + 1), -16 + i * 7.5f, 4, 10, i == 3 ? p.acc : p.lo, true); p.poly({{11, -5}, {19, 0}, {11, 5}}, p.ok, 1, true); }}},
      {"midi.countBars=1", {"1 bar", [](const P& p) { p.box(-5, -5, 10, 10, p.acc, 2); }}},
      {"midi.countBars=2", {"2 bars", [](const P& p) { for (int i = 0; i < 2; ++i) p.box(-11 + i * 12, -5, 10, 10, p.acc, 2); }}},
      {"midi.countBars=3", {"3 bars", [](const P& p) { for (int i = 0; i < 3; ++i) p.box(-17 + i * 12, -5, 10, 10, p.acc, 2); }}},
      {"midi.countBars=4", {"4 bars", [](const P& p) { for (int i = 0; i < 4; ++i) p.box(-19.5f + i * 10, -4, 8.5f, 8.5f, p.acc, 2); }}},
      {"midi.clickPlay", {"Click: playing", [](const P& p) { click(p, 0); }}},
      {"midi.takesOverdub", {"Loop adds to one take", [](const P& p) { p.arc(0, -1, 9, 200, 250, p.lo, 1.4f); for (int i = 0; i < 3; ++i) p.box(-6, -5 + i * 3.4f, 12, 2.4f, p.dim(p.trk, 0.45f + i * 0.27f), 1); p.dot(15, -8, 3, p.rec); }}},
      {"rec.punch", {"Punch in and out", [](const P& p) { p.line(-16, 0, 16, 0, p.lo, 1.6f); p.box(-7, -4, 14, 8, p.rec, 1.5f); p.line(-8, -9, -8, 9, p.hi, 1.4f); p.line(8, -9, 8, 9, p.hi, 1.4f); }}},
      {"rec.fixed", {"Stop by itself", [](const P& p) { p.box(-16, -4, 20, 8, p.rec, 1.5f); p.line(5, -9, 5, 9, p.hi, 1.4f); p.box(10, -3.5f, 7, 7, p.hi, 1); }}},
      {"automation.simplify", {"Simplify moves", [](const P& p) { p.wave(-17, 17, -5, 2, 5, p.dim(p.lo, 0.7f), 1.1f); p.poly({{-15, 8}, {-3, 1}, {5, 6}, {15, 0}}, p.acc, 1.5f); p.dot(-15, 8, 2, p.acc); p.dot(-3, 1, 2, p.acc); p.dot(5, 6, 2, p.acc); p.dot(15, 0, 2, p.acc); }}},
      {"arrange.stop", {"After Stop", [](const P& p) { p.box(-13, 1, 22, 5, p.trk, 1.5f); p.line(10, -9, 10, 9, p.hi, 1.5f); p.arc(-1.5f, -2, 10, 215, 110, p.acc, 1.5f); p.arrow(-8, -9, -11, -6, p.acc, 3, 1.5f); }}},
      {"arrange.soloOne", {"Solo one at a time", [](const P& p) { for (int i = 0; i < 3; ++i) { p.box(-16, -10 + i * 7.5f, 32, 5.5f, p.dim(p.lo, 0.45f), 1.5f); p.box(7, -9.2f + i * 7.5f, 7, 4, i == 1 ? p.acc : p.dim(p.lo, 0.8f), 1); } }}},
      {"arrange.armOne", {"Arm one at a time", [](const P& p) { for (int i = 0; i < 3; ++i) { p.box(-16, -10 + i * 7.5f, 32, 5.5f, p.dim(p.lo, 0.45f), 1.5f); p.dot(10.5f, -7.2f + i * 7.5f, 2.3f, i == 1 ? p.rec : p.dim(p.lo, 0.8f)); } }}},
      {"arrange.edgeFades", {"Fades at clip edges", [](const P& p) { p.poly({{-16, 7}, {-12, -7}, {12, -7}, {16, 7}}, p.dim(p.trk, 0.45f), 1, true); p.poly({{-16, 7}, {-12, -7}}, p.acc, 1.6f); p.poly({{12, -7}, {16, 7}}, p.acc, 1.6f); p.wave(-11, 11, 0, 4, 3, p.hi, 1.2f); }}},
      {"arrange.autoWarp", {"Warp new clips", [](const P& p) { for (int i = 0; i < 4; ++i) p.line(-15 + i * 10, -10, -15 + i * 10, 10, p.dim(p.lo, 0.7f), 1); p.wave(-15, 15, 0, 5, 3, p.trk, 1.5f); for (int i = 0; i < 4; ++i) p.poly({{-18.f + i * 10, -10}, {-12.f + i * 10, -10}, {-15.f + i * 10, -6}}, p.org, 1, true); }}},
      {"rec.bits", {"Bit depth", [](const P& p) { static const float h[] = {2, 5, 8, 6, 3, -2, -5, -8, -6, -3}; for (int i = 0; i < 10; ++i) p.box(-16 + i * 3.2f, h[i] > 0 ? -h[i] : 0, 2.6f, std::fabs(h[i]), p.acc, 0.5f); p.line(-17, 0, 17, 0, p.lo, 1); }}},
      {"look.middleC", {"Middle C", [](const P& p) { p.box(-15, -9, 30, 18, p.face, 2); for (int i = 1; i < 5; ++i) p.line(-15 + i * 6, -9, -15 + i * 6, 9, p.dsp, 1); p.box(-2.6f, 0.5f, 5.2f, 8, p.acc, 1); for (int i : {1, 2, 4}) p.box(-17 + i * 6, -9, 4, 10, p.dsp, 0.8f); }}},
      {"arrange.snapEdges", {"Clip edges and loop too", [](const P& p) { p.box(-17, -8, 16, 6, p.trk, 1.5f); p.box(1, 2, 15, 6, p.org, 1.5f); p.line(0, -11, 0, 11, p.acc, 1.3f); }}},
      {"arrange.snapRelative", {"Keep the offset", [](const P& p) { for (int i = 0; i < 3; ++i) p.line(-14 + i * 14, -10, -14 + i * 14, 10, p.dim(p.lo, 0.7f), 1); p.box(-11, -7, 9, 5, p.dim(p.trk, 0.5f), 1.5f); p.box(3, 2, 9, 5, p.trk, 1.5f); p.arrow(-8, 0, 1, 0, p.hi, 2.2f, 1.1f); }}},
      {"arrange.snapDots", {"Automation points too", [](const P& p) { for (int i = 0; i < 3; ++i) p.line(-12 + i * 12, -10, -12 + i * 12, 10, p.dim(p.lo, 0.7f), 1); p.poly({{-12, 5}, {0, -5}, {12, 2}}, p.acc, 1.5f); p.dot(-12, 5, 2.4f, p.acc); p.dot(0, -5, 2.4f, p.acc); p.dot(12, 2, 2.4f, p.acc); }}},
      {"arrange.autozoom", {"Selected track tall", [](const P& p) { p.box(-16, -10, 32, 3.4f, p.dim(p.lo, 0.7f), 1); p.box(-16, -5, 32, 10, p.trk, 1.5f); p.box(-16, 6.6f, 32, 3.4f, p.dim(p.lo, 0.7f), 1); }}},
      {"arrange.tempoLane", {"Tempo lane", [](const P& p) { p.poly({{-16, 0}, {-4, 0}, {4, -7}, {16, -7}}, p.unit, 1.6f); p.dot(-4, 0, 2.2f, p.unit); p.dot(4, -7, 2.2f, p.unit); p.box(-16, 5, 32, 4, p.dim(p.trk, 0.6f), 1.5f); }}},
      {"arrange.sections", {"Sections and markers", [](const P& p) { p.box(-17, -8, 10, 6, p.acc, 1.5f); p.box(-6, -8, 13, 6, p.org, 1.5f); p.box(8, -8, 9, 6, p.ok, 1.5f); p.box(-17, 1, 34, 3.4f, p.dim(p.lo, 0.7f), 1); p.box(-17, 6, 34, 3.4f, p.dim(p.lo, 0.7f), 1); }}},
      {"browser.listen", {"Play clicked samples", [](const P& p) { p.wave(-17, 3, 0, 6, 3, p.trk, 1.6f); p.poly({{8, -6}, {17, 0}, {8, 6}}, p.ok, 1, true); }}},
      {"samples.soundSearch", {"Search samples by sound", [](const P& p) { p.wave(-17, 0, 0, 6, 3, p.trk, 1.6f); p.ring(9, -2, 5.5f, p.hi, 1.7f); p.line(13, 2, 17, 7, p.hi, 2); }}},
      {"midi.mpe", {"MPE input", [](const P& p) { for (int i = 0; i < 3; ++i) { const float x = -11 + i * 11.f, y = i == 1 ? -4.f : i ? 3.f : 5.f; p.line(x, 11, x, y, p.lo, 1.4f); p.dot(x, y, 3.2f, i == 1 ? p.acc : p.hi); } p.arc(0, -4, 8, -150, 120, p.acc, 1.4f); }}},
      {"midi.pressure", {"Pressure", [](const P& p) { p.box(-13, 4, 26, 6, p.face, 2); p.arrow(0, -11, 0, 1, p.acc, 3.2f); }}},
      {"view.midiio", {"MIDI lights", [](const P& p) { p.line(-12, -5, 2, -5, p.hi, 1.8f); p.line(-12, 5, 2, 5, p.lo, 1.8f); p.dot(10, -5, 3.4f, p.ok); p.dot(10, 5, 3.4f, p.dim(p.lo, 0.6f)); }}},
      {"midi.sync", {"MIDI clock…", [](const P& p) { p.ring(-7, 0, 8, p.hi, 1.5f); p.line(-7, 0, -7, -5, p.acc, 1.5f); p.line(-7, 0, -3.5f, 2, p.acc, 1.5f); p.arrow(5, -3, 16, -3, p.ok, 2.8f); p.arrow(16, 4, 5, 4, p.lo, 2.8f); }}},
      {"osc.panel", {"OSC remote…", [](const P& p) { p.frame(-16, -10, 12, 20, p.hi, 2.5f); p.line(-12, 6.5f, -8, 6.5f, p.lo, 1.4f); for (int i = 0; i < 3; ++i) p.arc(-2, 0, 5 + i * 5.f, -40, 80, p.dim(p.acc, 1 - i * 0.25f), 1.5f); }}},
      {"help.assistant", {"Assistant", [](const P& p) { p.box(-15, -9, 30, 15, p.face, 4); p.poly({{-8, 5}, {-8, 11}, {-2, 5}}, p.face, 1, true); for (int i = 0; i < 3; ++i) p.dot(-7 + i * 7, -1.5f, 1.8f, i == 1 ? p.acc : p.hi); }}},
      {"midi.clickRec", {"Click: recording", [](const P& p) { click(p, 1); }}},
      {"midi.clickCount", {"Click: count-in", [](const P& p) { click(p, 2); }}},
      {"midi.recQuantize", {"Quantize", [](const P& p) { for (int i = 0; i <= 4; ++i) p.line(-18 + i * 8, -10, -18 + i * 8, 10, p.dim(p.lo, 0.6f), 1); for (int i = 0; i < 3; ++i) p.box(-18 + i * 8 + (i == 1 ? 8 : 0), -6 + i * 4.5f, 7, 3.4f, p.org, 1.5f); p.dot(15, -8, 3, p.rec); }}},
      // ------------------------------------------------------------------------------------------------ Arrange
      {"arrange.follow", {"Follow", [](const P& p) { follow(p, 0.5f, 0); }}},
      {"arrange.followMode=center", {"Keep centred", [](const P& p) { follow(p, 0.5f, 0); }}},
      {"arrange.followMode=stay", {"Stay in place", [](const P& p) { follow(p, 0.7f, 1); }}},
      {"arrange.followMode=lead", {"Look ahead", [](const P& p) { follow(p, 0.28f, 2); }}},
      {"arrange.followMode=page", {"Page by page", [](const P& p) { follow(p, 0.92f, 3); }}},
      {"arrange.followMode=edge", {"Push at the edge", [](const P& p) { follow(p, 0.9f, 4); }}},
      {"arrange.followResume", {"Follow again", [](const P& p) { p.clock(-9, 0, 8, p.lo); p.text("3", -9, 12.5f, 7, p.lo); p.playhead(12, -11, 11, p.hi); p.arrow(1, 0, 9, 0, p.acc, 2.6f); }}},
      {"live.zoom", {"Zoom to the part", [](const P& p) { p.box(-20, -4, 7, 8, p.lo); p.box(-11, -9, 22, 18, p.org, 2); p.box(13, -4, 7, 8, p.lo); }}},
      {"live.lowLatency", {"Low latency", [](const P& p) { for (int i = 0; i < 3; ++i) p.box(-19 + i * 8, -5, 6, 10, i == 1 ? p.org : p.lo); p.poly({{13, -9}, {8, 1}, {12, 1}, {10, 9}, {17, -2}, {13, -2}, {15, -9}}, p.acc, 1, true, true); }}},
      {"arrange.phStyle=logic", {"Hairline", [](const P& p) { playheadLook(p, p.hi, 1, 0); }}},
      {"arrange.phStyle=hair", {"Bold", [](const P& p) { playheadLook(p, p.hi, 2.4f, 0); }}},
      {"arrange.phStyle=glow", {"Glow", [](const P& p) { playheadLook(p, p.hi, 1.3f, 2); }}},
      {"arrange.phColor=white", {"White", [](const P& p) { playheadLook(p, p.dim(0xffe8eaef, 1), 2.2f); }}},
      {"arrange.phColor=green", {"Green", [](const P& p) { playheadLook(p, p.dim(0xff3ecf8e, 1), 2.2f); }}},
      {"arrange.phColor=blue", {"Blue", [](const P& p) { playheadLook(p, p.dim(0xff4c8dff, 1), 2.2f); }}},
      {"arrange.phColor=yellow", {"Yellow", [](const P& p) { playheadLook(p, p.dim(0xfff5c84c, 1), 2.2f); }}},
      {"arrange.phColor=orange", {"Orange", [](const P& p) { playheadLook(p, p.dim(0xffff9f43, 1), 2.2f); }}},
      {"arrange.phColor=red", {"Red", [](const P& p) { playheadLook(p, p.dim(0xffff5a5a, 1), 2.2f); }}},
      {"arrange.phColor=pink", {"Pink", [](const P& p) { playheadLook(p, p.dim(0xffff7ab8, 1), 2.2f); }}},
      {"arrange.phColor=violet", {"Violet", [](const P& p) { playheadLook(p, p.dim(0xffa78bfa, 1), 2.2f); }}},
      {"arrange.phFlag=bar", {"Bar and beat", [](const P& p) { phFlag(p, "5.3"); }}},
      {"arrange.phFlag=time", {"Time", [](const P& p) { phFlag(p, "0:12"); }}},
      {"arrange.phFlag=both", {"Bar and time", [](const P& p) { phFlag(p, "5 0:12"); }}},
      {"arrange.phFlag=part", {"Song part", [](const P& p) { phFlag(p, "Verse"); }}},
      {"arrange.phFlag=tempo", {"Tempo", [](const P& p) { phFlag(p, "120"); }}},
      {"arrange.phFlag=left", {"Bars to go", [](const P& p) { phFlag(p, "-2.1"); }}},
      {"arrange.phClipColor", {"Clip colour", [](const P& p) { phPart(p, 0); }}},
      {"arrange.phContrast", {"On every colour", [](const P& p) { phPart(p, 13); }}},
      {"arrange.phLevels", {"Level ticks", [](const P& p) { phPart(p, 1); }}},
      {"arrange.phWash", {"Played veil", [](const P& p) { phPart(p, 2); }}},
      {"arrange.phPlayLook", {"Stop and play", [](const P& p) { phPart(p, 3); }}},
      {"arrange.phRecLook", {"Recording", [](const P& p) { phPart(p, 4); }}},
      {"arrange.loopColor=yellow", {"Yellow", [](const P& p) { loopColour(p, "yellow"); }}},
      {"arrange.loopColor=grey", {"Light grey", [](const P& p) { loopColour(p, "grey"); }}},
      {"arrange.loopColor=blue", {"Bright blue", [](const P& p) { loopColour(p, "blue"); }}},
      {"arrange.phLoopLook", {"Loop", [](const P& p) { phPart(p, 5); }}},
      {"arrange.phStartMark", {"Start mark", [](const P& p) { phPart(p, 6); }}},
      {"arrange.phCountIn", {"Count-in", [](const P& p) { phPart(p, 7); }}},
      {"arrange.phOffscreen", {"Out of sight", [](const P& p) { phPart(p, 8); }}},
      {"arrange.phReadout", {"Read-out", [](const P& p) { phPart(p, 9); }}},
      {"arrange.phSkim", {"Hover line", [](const P& p) { phPart(p, 10); }}},
      {"arrange.phActions", {"Quick actions", [](const P& p) { phPart(p, 11); }}},
      {"arrange.phStreak", {"Jump streak", [](const P& p) { phPart(p, 12); }}},
      {"arrange.phWidth=1", {"Hairline", [](const P& p) { playheadLook(p, p.hi, 1); }}},
      {"arrange.phWidth=2", {"2 points", [](const P& p) { playheadLook(p, p.hi, 2); }}},
      {"arrange.phWidth=3", {"3 points", [](const P& p) { playheadLook(p, p.hi, 3); }}},
      {"arrange.phWidth=4", {"4 points", [](const P& p) { playheadLook(p, p.hi, 4); }}},
      {"arrange.clock=hms", {"Hours", [](const P& p) { p.box(-24, -8, 48, 16, p.dsp, 3); p.text("0:01:23.456", 0, 3.5f, 8.5f, p.unit, true, 44); }}},
      {"arrange.clock=ms", {"Minutes", [](const P& p) { p.box(-24, -8, 48, 16, p.dsp, 3); p.text("1:23.456", 0, 3.5f, 9.5f, p.unit, true, 44); }}},
      {"arrange.clock=tc", {"Timecode", [](const P& p) { p.box(-24, -8, 48, 16, p.dsp, 3); p.text("00:01:23:12", 0, 3.5f, 8.5f, p.unit, true, 44); }}},
      {"arrange.gridAfter=fade", {"Fade out", [](const P& p) { gridStyle(p, "fade"); }}},
      {"arrange.gridAfter=hatch", {"Fine hatch", [](const P& p) { gridStyle(p, "hatch"); }}},
      {"arrange.gridAfter=dots", {"Dots", [](const P& p) { gridStyle(p, "dots"); }}},
      {"arrange.gridAfter=bars", {"Dashed lines", [](const P& p) { gridStyle(p, "bars"); }}},
      {"arrange.gridAfter=cross", {"Crosses", [](const P& p) { gridStyle(p, "cross"); }}},
      {"arrange.gridAfter=none", {"Nothing", [](const P& p) { gridStyle(p, "none"); }}},
      {"arrange.zoomStyle=picture", {"Like a picture", [](const P& p) { p.box(-19, -11, 16, 10, p.dim(p.trk, 0.6f), 2); p.box(-3, -5, 22, 16, p.trk, 2.5f); p.arrow(4, 2, 13, 8, p.t.bg, 3, 1.6f); }}},
      {"arrange.zoomStyle=wide", {"Wider only", [](const P& p) { p.box(-19, -10, 14, 8, p.dim(p.trk, 0.6f), 2); p.box(-19, 2, 38, 8, p.trk, 2); p.arrow(-2, 6, 14, 6, p.t.bg, 3, 1.6f); }}},
      {"arrange.overview", {"Song overview", [](const P& p) { p.rows(-19, -10, 26, 4, 3, 1.4f, false); p.magnifier(9, 2, 6, p.hi); p.line(6, 2, 12, 2, p.acc, 1.6f); }}},
      {"arrange.zoomAround=mouse", {"Mouse", [](const P& p) { p.pointer(-3, -6, p.hi); p.arrow(-8, 0, -17, 0, p.acc, 2.6f); p.arrow(10, 0, 18, 0, p.acc, 2.6f); }}},
      {"arrange.zoomAround=playhead", {"Playhead", [](const P& p) { p.playhead(0, -11, 11, p.hi, 1.8f); p.arrow(-5, 0, -16, 0, p.acc, 2.6f); p.arrow(5, 0, 16, 0, p.acc, 2.6f); }}},
      {"arrange.zoomInvert", {"Invert direction", [](const P& p) { p.frame(-7, -11, 14, 22, p.lo, 7, 1.5f); p.box(-1.2f, -7, 2.4f, 6, p.hi, 1.2f); p.arrow(13, 6, 13, -6, p.acc, 2.8f); p.line(-18, 0, -12, 0, p.acc, 1.8f); }}},
      {"arrange.pinch", {"Pinch zooms", [](const P& p) { p.dot(-5, 4, 3.5f, p.hi); p.dot(5, -4, 3.5f, p.hi); p.arrow(-9, 7, -15, 11, p.acc, 2.6f); p.arrow(9, -7, 15, -11, p.acc, 2.6f); }}},
      {"arrange.pinchFlip", {"Reverse the pinch", [](const P& p) { p.dot(-13, 9, 3.5f, p.hi); p.dot(13, -9, 3.5f, p.hi); p.arrow(-9, 6, -3, 2, p.acc, 2.6f); p.arrow(9, -6, 3, -2, p.acc, 2.6f); }}},
      // ------------------------------------------------------------------------------------------------ Project
      {"project.saveAs", {"Save as…", [](const P& p) { p.sheet(-13, -10); p.arrow(9, -9, 9, 5, p.acc, 3.2f, 1.6f); p.line(4, 9, 14, 9, p.acc, 1.6f); }}},
      {"project.open", {"Open…", [](const P& p) { p.folder(-13, -8, 26, 18); p.poly({{-13, 10}, {-8, 0}, {17, 0}, {13, 10}}, p.hi, 1, true); }}},
      {"project.saveTemplate", {"As template…", [](const P& p) { p.sheet(-13, -10); p.text("★", 9, 4, 12, p.unit); }}},
      {"project.saveCopy", {"Save a copy…", [](const P& p) { p.sheet(-14, -11, 14, 18, p.dim(p.lo, 0.7f)); p.sheet(-4, -7, 14, 18); }}},
      {"project.openBackup", {"Open a backup…", [](const P& p) { p.sheet(-14, -10); p.clock(8, 2, 7, p.acc); }}},
      {"project.songInfo", {"Song info…", [](const P& p) { p.sheet(-14, -10); p.dot(9, -6, 1.6f, p.acc); p.line(9, -2, 9, 8, p.acc, 2); }}},
      {"project.checkFile", {"Check file…", [](const P& p) { p.sheet(-14, -10); p.check(9, 2, 6, p.ok); }}},
      {"project.collectSamples", {"Collect samples", [](const P& p) { p.box(-9, -2, 18, 12, p.face, 2); p.bars(-6, 4, 4, 3.4f, 2, p.trk, 6, 1); p.arrow(-17, -10, -9, -4, p.acc, 2.6f); p.arrow(17, -10, 9, -4, p.acc, 2.6f); p.arrow(0, -12, 0, -5, p.acc, 2.6f); }}},
      {"project.missingSamples", {"Find missing…", [](const P& p) { p.magnifier(-3, -2, 7.5f, p.hi); p.text("?", -3, 1.8f, 10, p.org, true); }}},
      {"project.autosave", {"Autosave", [](const P& p) { p.sheet(-14, -10); p.turn(9, 1, 7, p.ok); }}},
      {"project.askSave", {"Ask to save", [](const P& p) { p.sheet(-14, -10); p.text("?", 9, 6, 15, p.acc, true); }}},
      {"project.openAutosave", {"Unsaved songs…", [](const P& p) { p.sheet(-14, -10, 14, 18, p.dim(p.lo, 0.7f)); p.turn(9, 1, 7, p.acc); }}},
      {"project.saveFile", {"The song file too", [](const P& p) { p.sheet(-14, -10, 15, 20, p.acc); p.clock(9, 1, 7, p.hi); p.text("10", 9, 14, 7, p.lo); }}},
      {"project.backupsInApp", {"Backups in the app", [](const P& p) { p.folder(-13, -8, 26, 18); p.box(-6, 0, 12, 6, p.acc, 3); }}},
      {"project.undoInFile", {"Undo in the file", [](const P& p) { p.sheet(-14, -10); p.arc(9, 2, 6, 180, 250, p.unit, 1.6f); p.poly({{0, -2}, {3, 2.6f}, {6.6f, -1}}, p.unit, 1.6f); }}},
      {"project.undoKeep=20", {"", [](const P& p) { p.num("20", "steps"); }}},
      {"project.undoKeep=40", {"", [](const P& p) { p.num("40", "steps"); }}},
      {"project.undoKeep=80", {"", [](const P& p) { p.num("80", "steps"); }}},
      {"project.pictures", {"Picture in the file", [](const P& p) { p.sheet(-10, -11, 20, 22); p.box(-7, -3, 14, 10, p.dsp, 1.5f); p.poly({{-6, 6}, {-2, 0}, {1, 3}, {3.5f, 1}, {6, 6}}, p.ok, 1, true); }}},
      {"project.pngNext", {"Picture as a .png", [](const P& p) { p.sheet(-17, -10, 13, 19); p.box(2, -6, 16, 13, p.dsp, 2); p.poly({{3.5f, 6}, {8, -1}, {11, 3}, {13.5f, 0.5f}, {16.5f, 6}}, p.ok, 1, true); p.dot(14, -3, 1.5f, p.unit); }}},
      {"project.timeMachine", {"Time Machine", [](const P& p) { p.clock(0, 0, 9, p.hi); p.arc(0, 0, 13, 150, 200, p.acc, 1.6f); p.poly({{-14.5f, 2.5f}, {-11.3f, 6.5f}, {-8, 2.6f}}, p.acc, 1.6f); }}},
      // ------------------------------------------------------------------------------------------------ Export
      {"export.format=wav", {"WAV", [](const P& p) { p.sheet(-10, -11, 20, 22); p.text("WAV", 0, 5, 8, p.t.bg, true); }}},
      {"export.format=flac", {"FLAC", [](const P& p) { p.sheet(-10, -11, 20, 22); p.text("FLAC", 0, 5, 7, p.t.bg, true); }}},
      {"export.format=mp3", {"MP3", [](const P& p) { p.sheet(-8, -9, 16, 18); p.text("MP3", 0, 5, 6.5f, p.t.bg, true); }}},
      {"export.bitDepth=16", {"", [](const P& p) { p.num("16", "bit · CD"); }}},
      {"export.bitDepth=24", {"", [](const P& p) { p.num("24", "bit · studio"); }}},
      {"export.bitDepth=32", {"", [](const P& p) { p.num("32", "bit float"); }}},
      {"export.flac=best", {"Smallest file", [](const P& p) { p.sheet(-6, -7, 12, 15); p.arrow(-17, 0, -9, 0, p.acc, 2.4f); p.arrow(17, 0, 9, 0, p.acc, 2.4f); }}},
      {"export.flac=fast", {"Fast", [](const P& p) { p.sheet(-2, -10, 16, 20); for (int i = 0; i < 3; ++i) p.line(-18 + i * 2, -5 + i * 5, -6, -5 + i * 5, p.acc, 1.5f); }}},
      {"export.mp3=320", {"", [](const P& p) { p.num("320", "kbit/s"); }}},
      {"export.mp3=256", {"", [](const P& p) { p.num("256", "kbit/s"); }}},
      {"export.mp3=192", {"", [](const P& p) { p.num("192", "kbit/s"); }}},
      {"export.mp3=128", {"", [](const P& p) { p.num("128", "kbit/s"); }}},
      {"export.rate=project", {"", [](const P& p) { p.num("Same", "as the engine"); }}},
      {"export.rate=44100", {"", [](const P& p) { p.num("44.1", "kHz"); }}},
      {"export.rate=48000", {"", [](const P& p) { p.num("48", "kHz"); }}},
      {"export.rate=88200", {"", [](const P& p) { p.num("88.2", "kHz"); }}},
      {"export.rate=96000", {"", [](const P& p) { p.num("96", "kHz"); }}},
      {"export.rate=176400", {"", [](const P& p) { p.num("176.4", "kHz"); }}},
      {"export.rate=192000", {"", [](const P& p) { p.num("192", "kHz"); }}},
      {"export.range=song", {"Whole song", [](const P& p) { range(p, 0, 1, false); }}},
      {"export.range=loop", {"The loop", [](const P& p) { range(p, 0.3f, 0.7f, true); }}},
      {"export.range=playhead", {"From the playhead", [](const P& p) { range(p, 0.4f, 1, false); }}},
      {"export.tail=0", {"", [](const P& p) { p.num("0", "s"); }}},
      {"export.tail=1", {"", [](const P& p) { p.num("1", "s"); }}},
      {"export.tail=2", {"", [](const P& p) { p.num("2", "s"); }}},
      {"export.tail=4", {"", [](const P& p) { p.num("4", "s"); }}},
      {"export.tail=8", {"", [](const P& p) { p.num("8", "s"); }}},
      {"export.loudness=off", {"As mixed", [](const P& p) { p.bars(-18, 0, 11, 3.4f, 2.2f, p.ok, 14, 2); }}},
      {"export.loudness=-16", {"Apple, podcasts", [](const P& p) { p.num("−16", "LUFS"); }}},
      {"export.loudness=-14", {"Spotify, YouTube", [](const P& p) { p.num("−14", "LUFS"); }}},
      {"export.loudness=-11", {"Loud streaming", [](const P& p) { p.num("−11", "LUFS"); }}},
      {"export.loudness=-9", {"Club, festival", [](const P& p) { p.num("−9", "LUFS"); }}},
      {"export.loudness=-7", {"Very loud", [](const P& p) { p.num("−7", "LUFS"); }}},
      {"export.normalize=off", {"", [](const P& p) { p.num("Off", "as mixed"); }}},
      {"export.normalize=-1", {"", [](const P& p) { p.num("−1.0", "dBFS"); }}},
      {"export.normalize=-0.1", {"", [](const P& p) { p.num("−0.1", "dBFS"); }}},
      {"export.truePeak", {"Safety limiter", [](const P& p) { limited(p); }}},
      {"export.ceiling=-1", {"", [](const P& p) { p.num("−1.0", "dBTP"); }}},
      {"export.ceiling=-1.5", {"", [](const P& p) { p.num("−1.5", "dBTP"); }}},
      {"export.ceiling=-2", {"", [](const P& p) { p.num("−2.0", "dBTP"); }}},
      {"export.ceiling=-0.5", {"", [](const P& p) { p.num("−0.5", "dBTP"); }}},
      {"export.dither=tpdf", {"TPDF", [](const P& p) { p.noise(-18, 18, 0, 5, 5, p.hi); }}},
      {"export.dither=shaped", {"Noise shaping", [](const P& p) { p.noise(-18, 18, 0, 1.5f, 10, p.hi); }}},
      {"export.dither=off", {"Off", [](const P& p) { p.poly({{-18, 8}, {-10, 8}, {-10, 2}, {-2, 2}, {-2, -4}, {6, -4}, {6, -9}, {16, -9}}, p.lo, 1.6f); }}},
      {"export.seedOn", {"Fixed seed", [](const P& p) { p.box(-9, -9, 18, 18, p.face, 4); p.dot(-4, -4, 1.8f, p.hi); p.dot(4, 4, 1.8f, p.hi); p.dot(0, 0, 1.8f, p.hi); p.dot(4, -4, 1.8f, p.hi); p.dot(-4, 4, 1.8f, p.hi); }}},
      {"export.report", {"Loudness report", [](const P& p) { p.sheet(-9, -11, 18, 22); for (int i = 0; i < 4; ++i) p.box(-6 + i * 3.4f, 6 - (3 + (i * 5) % 9), 2.2f, 3 + (i * 5) % 9, p.ok, 1); }}},
      {"export.midi", {"MIDI file too", [](const P& p) { p.sheet(-9, -11, 18, 22); for (int i = 0; i < 3; ++i) p.box(-6 + i * 4, -1 + ((i * 2) % 3) * 3, 5, 2.4f, p.org, 1.2f); }}},
      {"export.stems", {"Stems too", [](const P& p) { static const SkColor a[3] = {kTrack, kOrange, kGreen}; for (int i = 0; i < 3; ++i) { p.sheet(-17 + i * 12, -8, 10, 14); p.box(-17 + i * 12, 8, 10, 2.5f, p.dim(a[i], 1), 1); } }}},
      {"export.stemsByGroup", {"Stems by group", [](const P& p) { p.poly({{-18, -4}, {-18, -9}, {4, -9}, {4, -4}}, p.unit, 1.4f); for (int i = 0; i < 2; ++i) p.box(-16 + i * 10, -5, 8, 9, p.trk, 2); p.arrow(-7, 6, 6, 6, p.acc, 2.6f); p.sheet(9, -8, 10, 15); }}},
      // ------------------------------------------------------------------------------------------------ Performance
      {"performance.frameLimit=display", {"", [](const P& p) { p.num("Max", "as the screen"); }}},
      {"performance.frameLimit=120", {"", [](const P& p) { p.num("120", "a second"); }}},
      {"performance.frameLimit=60", {"", [](const P& p) { p.num("60", "a second"); }}},
      {"performance.frameLimit=30", {"", [](const P& p) { p.num("30", "a second"); }}},
      {"performance.mixerRate=display", {"", [](const P& p) { p.num("Max", "as the screen"); }}},
      {"performance.mixerRate=120", {"", [](const P& p) { p.num("120", "a second"); }}},
      {"performance.mixerRate=60", {"", [](const P& p) { p.num("60", "a second"); }}},
      {"performance.mixerRate=30", {"", [](const P& p) { p.num("30", "a second"); }}},
      {"performance.hud", {"Frame rate", [](const P& p) { p.win(); p.box(2, -6, 16, 9, p.dsp, 2); p.text("60", 10, 1, 7.5f, p.ok, true); }}},
      {"performance.hudStyle=simple", {"Frame rate only", [](const P& p) { p.box(-12, -7, 24, 14, p.dsp, 3); p.text("60", 0, 4, 11, p.ok, true); }}},
      {"performance.hudStyle=full", {"Everything", [](const P& p) { p.box(-19, -11, 38, 22, p.dsp, 3); p.text("60", -10, -1, 9, p.ok, true); p.noise(-16, 16, 6, 2, 2, p.ok); p.line(2, -7, 15, -7, p.lo, 1.4f); p.line(2, -3, 11, -3, p.lo, 1.4f); }}},
      {"performance.halfRes", {"Half resolution", [](const P& p) { p.pads(-18, -8, 4, 4, 3.4f, 0.8f, [&](int i, int j) { return (i + j) % 2 ? p.hi : p.lo; }); p.pads(3, -8, 2, 2, 7.6f, 0.8f, [&](int i, int j) { return (i + j) % 2 ? p.hi : p.lo; }); }}},
      {"performance.lightest", {"Lightest look", [](const P& p) { p.poly({{-14, 10}, {12, -10}}, p.hi, 1.5f); p.poly({{-8, 5.5f}, {-10, -4}, {0, -10}, {12, -10}, {11, 0}, {2, 7}}, p.dim(p.hi, 0.45f), 1, true); }}},
      {"performance.backgroundRest", {"Rest behind", [](const P& p) { p.box(-18, -11, 26, 17, p.dim(p.lo, 0.5f), 3); p.text("z", -9, 0, 9, p.lo, true); p.box(-4, -4, 23, 15, p.face, 3); p.box(-4, -4, 23, 4, p.acc, 2); }}},
      {"performance.freeze", {"Freeze tracks", [](const P& p) { for (int i = 0; i < 3; ++i) { const float a = i * 1.0472f; p.line(-std::cos(a) * 11, -std::sin(a) * 11, std::cos(a) * 11, std::sin(a) * 11, p.acc, 1.6f); } p.ring(0, 0, 4.5f, p.acc, 1.4f); }}},
      // ------------------------------------------------------------------------------------------------ Chord sets
      {"cmb.padPage=groups", {"Groups", [](const P& p) { p.pads(-17, -10, 6, 3, 4.6f, 1.4f, [&](int i, int j) { return j == 0 ? (i == 1 ? p.acc : kViolet & (p.lit ? 0xffffffff : 0x80ffffff)) : i < 4 ? p.dim(p.hi, 0.6f) : p.dim(p.lo, 0.4f); }); }}},
      {"cmb.padPage=grid", {"Everything", [](const P& p) { p.pads(-17, -10, 6, 3, 4.6f, 1.4f, [&](int i, int j) { return p.dim((i + j) % 3 == 0 ? kViolet : (i + j) % 3 == 1 ? kTrack : kOrange, 0.9f); }); }}},
      {"cmb.zones", {"Three zones", [](const P& p) { p.pads(-17, -12, 6, 5, 4.6f, 1.2f, [&](int i, int j) { return j < 2 ? p.acc : j == 2 ? p.hi : i % 3 == 0 ? p.ok : p.dim(p.lo, 0.5f); }); }}},
      {"cmb.hint", {"Next chords", [](const P& p) { p.pads(-17, -10, 6, 3, 4.6f, 1.4f, [&](int i, int j) { return (i * 2 + j * 3) % 5 == 0 ? p.ok : i == 2 && j == 1 ? p.hi : p.dim(p.lo, 0.5f); }); }}},
      // ------------------------------------------------------------------------------------------------ Developer
      {"look.systemMotion", {"Computer's Reduce motion", [](const P& p) { p.box(-16, -11, 22, 15, p.face, 2.5f); p.line(-9, 8, -1, 8, p.lo, 1.6f); for (int i = 0; i < 3; ++i) p.line(10, -6 + i * 5, 18 - i * 2, -6 + i * 5, p.acc, 1.5f); }}},
      {"view.commandsTab", {"Macros, my toolbar", [](const P& p) { p.box(-18, -10, 36, 20, p.dsp, 3); p.poly({{-13, -4}, {-8, 0}, {-13, 4}}, p.ok, 1.6f); p.line(-4, 4, 6, 4, p.hi, 1.6f); }}},
      {"view.workshop", {"All settings…", [](const P& p) { for (int i = 0; i < 4; ++i) { p.dot(-15, -8 + i * 5.4f, 1.4f, p.acc); p.line(-10, -8 + i * 5.4f, 4 + (i * 5) % 9, -8 + i * 5.4f, p.lo, 1.5f); } }}},
      {"view.whatIsChanged", {"What is changed", [](const P& p) { for (int i = 0; i < 3; ++i) { p.line(-16, -7 + i * 7, 6, -7 + i * 7, p.lo, 1.5f); p.dot(13, -7 + i * 7, 2.2f, i == 1 ? p.dim(p.lo, 0.6f) : p.unit); } }}},
      {"help.safeMode", {"Safe mode", [](const P& p) { p.poly({{0, -11}, {11, -7}, {10, 3}, {0, 11}, {-10, 3}, {-11, -7}}, p.face, 1, true); p.check(0, 0, 4.5f, p.ok); }}},
      {"help.showFolder", {"Settings folder", [](const P& p) { p.folder(-13, -8, 26, 18); p.ring(0, 2.5f, 3.4f, p.t.bg, 1.6f); }}},
      {"help.resetAll", {"Reset every setting…", [](const P& p) { p.turn(0, 0, 9, p.rec, 1.8f); }}},
      {"help.whatsNew", {"What is new", [](const P& p) { for (int i = 0; i < 4; ++i) { const float a = i * 0.7854f; p.line(-std::cos(a) * (i % 2 ? 5 : 10), -std::sin(a) * (i % 2 ? 5 : 10), std::cos(a) * (i % 2 ? 5 : 10), std::sin(a) * (i % 2 ? 5 : 10), p.unit, 1.6f); } p.dot(13, -8, 1.6f, p.unit); }}},
      {"view.cpu", {"CPU box", [](const P& p) { p.box(-8, -8, 16, 16, p.face, 2.5f); p.box(-4, -4, 8, 8, p.acc, 1.5f); for (int i = 0; i < 3; ++i) for (float s : {-1.f, 1.f}) { p.line(-5 + i * 5, s * 8, -5 + i * 5, s * 11.5f, p.lo, 1.3f); p.line(s * 8, -5 + i * 5, s * 11.5f, -5 + i * 5, p.lo, 1.3f); } }}},
      // ------------------------------------------------------------------------------------------------ rows whose sign once was
      // only the one of their kind (an arrow for every button, a gauge for every bar): a picture says which row it is (25 Dec 2026)
      {"help.checkUpdates", {"", [](const P& p) { p.arrow(0, -10, 0, 3, p.acc, 4, 1.8f); p.poly({{-10, 3}, {-10, 9}, {10, 9}, {10, 3}}, p.hi, 1.6f); }}},
      {"look.zoom", {"", [](const P& p) { p.text("A", -7, 7, 12, p.lo, true); p.text("A", 6, 7, 20, p.hi, true); }}},
      {"look.clipAlpha", {"", [](const P& p) { p.box(-16, -7, 11, 14, p.trk, 2); p.box(-5, -7, 11, 14, p.dim(p.trk, 0.55f), 2); p.box(6, -7, 10, 14, p.dim(p.trk, 0.22f), 2); }}},
      {"look.clipFill=head", {"Strong header", [](const P& p) { p.box(-15, -9, 30, 18, p.dim(p.trk, 0.35f), 2); p.box(-15, -9, 30, 6, p.trk, 2); }}},
      {"look.clipFill=full", {"Full colour", [](const P& p) { p.box(-15, -9, 30, 18, p.trk, 2); }}},
      {"look.gridBright", {"", [](const P& p) { for (int i = 0; i < 5; ++i) p.line(-14 + i * 7, -10, -14 + i * 7, 10, i % 2 ? p.lo : p.hi, 1.3f); }}},
      {"comfort.brightness", {"", [](const P& p) { p.sun(0, 0, 11, p.hi); }}},
      {"comfort.warmth", {"", [](const P& p) { p.sun(0, 0, 11, p.org); }}},
      {"view.controls", {"", [](const P& p) { for (int i = 0; i < 3; ++i) p.box(-17 + i * 12, -5, 10, 10, i == 1 ? p.acc : p.face, 2); p.pointer(3, 0, p.hi); }}},
      {"view.moveButtons", {"", [](const P& p) { p.box(-17, 2, 9, 10, p.face, 2); p.box(-4, -9, 9, 10, p.acc, 2); p.box(9, 2, 9, 10, p.face, 2); }}},
      {"view.controlsReset", {"", [](const P& p) { for (int i = 0; i < 2; ++i) p.box(-17 + i * 11, -5, 9, 10, p.face, 2); p.turn(11, 0, 6, p.acc); }}},
      {"look.barIslands", {"", [](const P& p) { p.box(-18, -4, 10, 8, p.hi, 3); p.box(-6, -4, 12, 8, p.hi, 3); p.box(8, -4, 10, 8, p.hi, 3); }}},
      {"look.barMoreTab", {"", [](const P& p) { p.box(-17, -8, 34, 8, p.face, 2); p.box(-8, 2, 16, 7, p.acc, 2); }}},
      {"hdr.window", {"", [](const P& p) { p.box(-17, -8, 34, 16, p.face, 2.5f); p.ring(-10, 0, 4, p.hi); p.box(-2, -3, 6, 6, p.org, 1); p.box(7, -3, 6, 6, p.unit, 1); }}},
      {"hdr.reset", {"", [](const P& p) { p.box(-17, -8, 20, 16, p.face, 2.5f); p.ring(-11, 0, 3.5f, p.hi); p.box(-4, -3, 5, 6, p.org, 1); p.turn(11, 0, 6, p.acc); }}},
      {"audio.outPair", {"", [](const P& p) { p.speaker(-15, 0, 14, p.hi); p.speaker(2, 0, 14, p.acc); }}},
      {"audio.refresh", {"", [](const P& p) { p.box(-16, -7, 17, 14, p.face, 2); p.ring(-8, 0, 3.5f, p.hi); p.turn(10, 0, 6, p.acc); }}},
      {"audio.testInput", {"", [](const P& p) { p.mic(-9, 0, 10, p.hi); p.bars(2, 0, 4, 4, 2.4f, p.ok, 14, 1); }}},
      {"audio.measure", {"", [](const P& p) { p.clock(0, 1, 9, p.hi); p.line(-3, -12, 3, -12, p.hi, 1.8f); }}},
      {"audio.useMeasured", {"", [](const P& p) { p.clock(-7, 1, 8, p.hi); p.check(10, 2, 5, p.ok); }}},
      {"audio.recOffset", {"", [](const P& p) { p.line(12, -10, 12, 10, p.rec, 1.6f); p.wave(-4, 11, 0, 5, 1.5f, p.lo); p.arrow(-5, 0, -16, 0, p.acc, 3.4f, 1.6f); }}},
      {"audio.setupAuto", {"", [](const P& p) { p.box(-16, -7, 20, 14, p.face, 2.5f); p.dot(-6, 0, 4, p.rec); p.turn(11, 0, 6, p.acc); }}},
      {"audio.setupUses", {"", [](const P& p) { p.phones(-9, 2, 7, p.lo); p.dot(10, 1, 5, p.rec); }}},
      {"audio.deviceIs", {"", [](const P& p) { p.box(-17, -7, 34, 14, p.face, 2.5f); p.ring(-9, 0, 3.6f, p.hi); p.ring(1, 0, 3.6f, p.hi); p.dot(11, 0, 2, p.ok); }}},
      {"audio.recommended", {"", [](const P& p) { p.box(-17, -7, 20, 14, p.face, 2.5f); p.ring(-7, 0, 3.6f, p.hi); p.check(11, 0, 6, p.ok); }}},
      {"audio.deviceVolume", {"", [](const P& p) { p.speaker(-13, 0, 16, p.hi); p.arc(-2, 0, 5, -50, 100, p.acc, 1.6f); p.arc(-2, 0, 10, -45, 90, p.acc, 1.6f); }}},
      {"audio.volumeFull", {"", [](const P& p) { p.speaker(-18, 0, 14, p.hi); p.text("100", 7, 4, 11, p.org, true); }}},
      {"audio.bitCheck", {"", [](const P& p) { p.text("01", -7, 5, 13, p.hi, true); p.check(11, 1, 5, p.ok); }}},
      {"audio.newDeviceLevel", {"", [](const P& p) { p.speaker(-15, 0, 14, p.hi); for (int i = 0; i < 4; ++i) p.box(1 + i * 4, 6 - (3 + i * 3.f), 2.6f, 3 + i * 3.f, i < 1 ? p.acc : p.lo, 1); }}},
      {"audio.normalLevel", {"", [](const P& p) { p.speaker(-15, 0, 14, p.hi); for (int i = 0; i < 4; ++i) p.box(1 + i * 4, 6 - (3 + i * 3.f), 2.6f, 3 + i * 3.f, p.acc, 1); }}},
      {"audio.nowDevice", {"", [](const P& p) { p.speaker(-11, 0, 16, p.hi); p.arc(1, 0, 6, -50, 100, p.ok, 1.6f); }}},
      {"audio.nowRate", {"", [](const P& p) { p.wave(-16, 16, 0, 6, 1, p.lo); for (int i = 0; i < 7; ++i) p.dot(-15 + i * 5, -std::sin(i / 6.4f * 6.2832f) * 6, 1.7f, p.hi); }}},
      {"audio.nowDelay", {"", [](const P& p) { p.clock(-7, 0, 7, p.hi); p.arrow(4, 0, 15, 0, p.lo, 3.4f, 1.6f); }}},
      {"audio.nowDrops", {"", [](const P& p) { p.wave(-17, -4, 0, 6, 1, p.hi); p.wave(5, 17, 0, 6, 1, p.hi); p.line(-2, 0, 3, 0, p.rec, 1.6f); }}},
      {"audio.restartEngine", {"", [](const P& p) { p.turn(0, 0, 9, p.hi, 1.7f); p.bars(-4, 0, 3, 3.4f, 2, p.acc, 7, 1); }}},
      {"audio.panic", {"", [](const P& p) { p.speaker(-13, 0, 16, p.hi); p.cross(8, 0, 5, p.rec, 1.9f); }}},
      {"audio.balance", {"", [](const P& p) { p.line(-15, 0, 15, 0, p.lo, 2); p.line(0, -4, 0, 4, p.lo, 1.4f); p.dot(0, 0, 4, p.acc); p.text("L", -13, 12, 8, p.hi, true); p.text("R", 13, 12, 8, p.hi, true); }}},
      {"audio.tone", {"", [](const P& p) { p.speaker(-17, 0, 14, p.hi); p.wave(-3, 17, 0, 6, 1.5f, p.acc); }}},
      {"audio.toneHz", {"", [](const P& p) { p.wave(-17, -2, 0, 7, 1, p.lo); p.wave(-2, 17, 0, 7, 3, p.acc); }}},
      {"audio.toneDb", {"", [](const P& p) { for (int i = 0; i < 5; ++i) p.box(-13 + i * 5.6f, 9 - (4 + i * 3.5f), 3.6f, 4 + i * 3.5f, i < 3 ? p.ok : p.lo, 1); }}},
      {"midi.capGap", {"", [](const P& p) { p.box(-17, -4, 9, 8, p.org, 1.5f); p.box(9, -4, 8, 8, p.org, 1.5f); p.line(-5, 0, 6, 0, p.lo, 1.4f); p.line(-5, -3, -5, 3, p.lo, 1.4f); p.line(6, -3, 6, 3, p.lo, 1.4f); }}},
      {"midi.capLookBack", {"", [](const P& p) { p.clock(5, 0, 9, p.hi); p.arrow(-6, 0, -17, 0, p.acc, 3.6f, 1.7f); }}},
      {"midi.capLength", {"", [](const P& p) { p.frame(-17, -8, 34, 16, p.lo); for (int i = 0; i < 4; ++i) p.box(-13 + i * 7, -4 + ((i * 2) % 3) * 3, 6, 2.6f, p.org, 1); }}},
      {"ctl.mappings", {"", [](const P& p) { p.ring(-10, 0, 6, p.hi, 1.6f); p.line(-10, 0, -7, -4, p.hi, 1.6f); p.line(-3, 0, 5, 0, p.lo, 1.4f); p.box(6, -6, 11, 12, p.acc, 2); }}},
      {"view.push", {"", [](const P& p) { p.pads(-9, -10, 4, 4, 3.8f, 1.2f, [&](int i, int j) { return (i + j) % 3 == 0 ? p.acc : p.dim(p.hi, 0.6f); }); }}},
      {"project.save", {"", [](const P& p) { p.sheet(-8, -10, 16, 20); p.arrow(0, -6, 0, 5, p.acc, 3.6f, 1.8f); }}},
      {"project.autosaveMin", {"", [](const P& p) { p.clock(0, 0, 9.5f, p.hi); }}},
      {"project.backups", {"", [](const P& p) { p.sheet(-14, -11, 14, 17, p.dim(p.lo, 0.5f)); p.sheet(-8, -8, 14, 17, p.dim(p.lo, 0.8f)); p.sheet(-2, -5, 14, 17); }}},
      {"project.folder", {"", [](const P& p) { p.folder(-13, -8, 26, 18); }}},
      {"project.timeMachineKeep", {"", [](const P& p) { p.clock(7, 0, 8, p.hi); for (int i = 0; i < 3; ++i) p.box(-17 + i * 4, -6 + i * 1.f, 2.6f, 12 - i * 2.f, p.lo, 1); }}},
      {"export.preset", {"", [](const P& p) { for (int i = 0; i < 3; ++i) { p.line(-12, -7 + i * 7, 12, -7 + i * 7, p.lo, 1.5f); p.dot(i == 1 ? 6 : -5 + i * 2, -7 + i * 7, 3, p.acc); } }}},
      {"export.savePreset", {"", [](const P& p) { for (int i = 0; i < 3; ++i) { p.line(-17, -7 + i * 7, 1, -7 + i * 7, p.lo, 1.5f); p.dot(i == 1 ? -4 : -11, -7 + i * 7, 2.6f, p.hi); } p.line(11, -5, 11, 5, p.acc, 1.9f); p.line(6, 0, 16, 0, p.acc, 1.9f); }}},
      {"export.deletePreset", {"", [](const P& p) { for (int i = 0; i < 3; ++i) { p.line(-17, -7 + i * 7, 1, -7 + i * 7, p.lo, 1.5f); p.dot(i == 1 ? -4 : -11, -7 + i * 7, 2.6f, p.hi); } p.cross(11, 0, 4.5f, p.rec, 1.9f); }}},
      {"export.seed", {"", [](const P& p) { p.text("#", 0, 7, 19, p.hi, true); }}},
      {"export.fileName", {"", [](const P& p) { p.text("A", -7, 6, 15, p.hi, true); p.line(4, -8, 4, 8, p.acc, 1.7f); p.line(1.5f, -8, 6.5f, -8, p.acc, 1.5f); p.line(1.5f, 8, 6.5f, 8, p.acc, 1.5f); }}},
      {"file.export", {"", [](const P& p) { p.sheet(-13, -10, 16, 20); p.arrow(-3, 0, 15, 0, p.acc, 4, 1.8f); }}},
      {"file.exportStemsOnly", {"", [](const P& p) { static const SkColor a[3] = {kTrack, kOrange, kGreen}; for (int i = 0; i < 3; ++i) p.box(-15, -9 + i * 7, 14, 4.6f, p.dim(a[i], 1), 1.5f); p.arrow(3, 0, 16, 0, p.acc, 4, 1.8f); }}},
      {"view.performance", {"", [](const P& p) { p.sheet(-9, -11, 18, 22); p.poly({{-6, 5}, {-2, 0}, {1, 3}, {6, -4}}, p.ok, 1.6f); }}},
      {"help.benchmark", {"", [](const P& p) { p.arc(0, 4, 11, 180, 180, p.lo, 2.4f); p.line(0, 4, 6, -3, p.acc, 2); p.dot(0, 4, 2, p.hi); }}},
      {"arrange.zoomSpeed", {"", [](const P& p) { p.magnifier(-7, -2, 6.5f, p.hi); for (int i = 0; i < 3; ++i) p.line(8, -6 + i * 5, 17 - i * 2, -6 + i * 5, p.acc, 1.5f); }}},
      {"arrange.snap", {"", [](const P& p) { for (int i = 0; i < 4; ++i) p.line(-15 + i * 10, -10, -15 + i * 10, 10, i == 1 ? p.acc : p.lo, 1.4f); p.box(-5, -4, 17, 8, p.trk, 1.5f); }}},
      {"rec.early", {"", [](const P& p) { p.wave(-17, 2, 0, 6, 2, p.lo); p.dot(10, 0, 5.5f, p.rec); }}},
      {"midi.capTempo", {"", [](const P& p) { p.metro(-7, 0, p.face, p.hi); p.magnifier(8, -1, 4.6f, p.acc); }}},
      {"midi.capPhrases", {"", [](const P& p) { p.poly({{-17, -4}, {-17, -8}, {-3, -8}, {-3, -4}}, p.acc, 1.4f); p.poly({{3, -4}, {3, -8}, {17, -8}, {17, -4}}, p.acc, 1.4f); for (int i = 0; i < 4; ++i) p.box(-16 + i * 7 + (i > 1 ? 6 : 0), -1 + (i % 2) * 4, 5, 3, p.org, 1.2f); }}},
      {"audio.threads", {"", [](const P& p) { p.box(-10, -10, 20, 20, p.face, 2.5f); for (int i = 0; i < 4; ++i) p.box(-7 + (i % 2) * 8, -7 + (i / 2) * 8, 6, 6, p.acc, 1.2f); }}},
      {"audio.profile", {"", [](const P& p) { p.box(-17, -7, 34, 14, p.face, 2.5f); p.ring(-9, 0, 3.6f, p.hi); p.line(0, -2.5f, 12, -2.5f, p.acc, 1.5f); p.line(0, 2.5f, 8, 2.5f, p.lo, 1.5f); }}},
      {"theme.fromPicture", {"", [](const P& p) { p.box(-17, -9, 20, 18, p.dsp, 2); p.poly({{-15, 7}, {-9, -1}, {-5, 3}, {-2, 0}, {1, 7}}, p.ok, 1, true); p.dot(-3, -5, 1.8f, p.unit); static const SkColor a[3] = {kTrack, kOrange, kGreen}; for (int i = 0; i < 3; ++i) p.box(8, -9 + i * 6.5f, 8, 5, p.dim(a[i], 1), 1.2f); }}},
      {"look.dayTheme", {"", [](const P& p) { p.sun(0, 0, 11, p.unit); }}},
      {"look.nightTheme", {"", [](const P& p) { p.moon(0, 0, 8.5f, p.hi); }}},
      {"comfort.nightFrom", {"", [](const P& p) { p.moon(-6, 0, 8, p.hi); p.arrow(6, 0, 16, 0, p.acc, 3.4f, 1.6f); }}},
      {"comfort.nightTo", {"", [](const P& p) { p.arrow(-17, 0, -7, 0, p.acc, 3.4f, 1.6f); p.moon(5, 0, 8, p.hi); }}},
      {"plugins.scanAtStart", {"Look at each start", [](const P& p) { p.magnifier(-6, -2, 7, p.hi); p.turn(11, -3, 5, p.acc); }}},
      {"plugins.windowsFollow", {"Window follows track", [](const P& p) { p.box(-17, -8, 13, 5, p.lo, 1.5f); p.box(-17, -1, 13, 5, p.trk, 1.5f); p.arrow(-2, 1.5f, 4, 1.5f, p.acc, 2.8f); p.box(6, -7, 12, 15, p.face, 2); p.box(6, -7, 12, 3.6f, p.acc, 1.5f); }}},
      {"plugins.everyFormat", {"Every format", [](const P& p) { for (int i = 0; i < 3; ++i) p.box(-16 + i * 5, -9 + i * 4, 20, 9, i == 2 ? p.acc : i ? p.face : p.dim(p.lo, 0.5f), 2); }}},
      {"plugins.onlineLogos", {"Makers' logos online", [](const P& p) { p.ring(0, 0, 9.5f, p.hi); p.line(-9.5f, 0, 9.5f, 0, p.hi, 1.2f); p.line(0, -9.5f, 0, 9.5f, p.hi, 1.2f); p.arc(-9, 0, 11.5f, -50, 100, p.hi, 1.2f); p.arc(9, 0, 11.5f, 130, 100, p.hi, 1.2f); }}},
      {"plugins.presets", {"Presets in the browser", [](const P& p) { for (int i = 0; i < 3; ++i) { p.box(-15, -10 + i * 7, 9, 5.5f, i ? p.face : p.acc, 1.2f); p.line(-2, -7.2f + i * 7, 14 - (i % 2) * 5, -7.2f + i * 7, i ? p.lo : p.hi, 1.6f); } }}},
      {"plugins.tidyPresets", {"Tidy preset names", [](const P& p) { p.text("A_", -12, 4, 10, p.lo, true); p.arrow(-4, 0.5f, 3, 0.5f, p.acc, 2.8f); p.text("Ab", 11, 4, 11, p.hi, true); }}},
      {"plugins.list", {"", [](const P& p) { for (int i = 0; i < 3; ++i) { p.box(-15, -9 + i * 7, 5, 5, p.acc, 1.2f); p.line(-5, -6.5f + i * 7, 13 - (i % 2) * 5, -6.5f + i * 7, p.lo, 1.6f); } }}},
      {"mixer.stripPx", {"", [](const P& p) { p.box(-5, -10, 10, 20, p.face, 2); p.arrow(6, 0, 16, 0, p.acc, 3.2f); p.arrow(-6, 0, -16, 0, p.acc, 3.2f); }}},
      {"mixer.masterPx", {"", [](const P& p) { p.box(-5, -10, 10, 20, p.face, 2); p.text("M", 0, 4, 9, p.hi, true); p.arrow(6, 0, 16, 0, p.acc, 3.2f); p.arrow(-6, 0, -16, 0, p.acc, 3.2f); }}},
      {"mixer.faderPx", {"", [](const P& p) { p.line(0, -11, 0, 11, p.lo, 2); p.box(-6, -3, 12, 6, p.hi, 1.5f); p.arrow(12, 0, 12, -10, p.acc, 3); p.arrow(12, 0, 12, 10, p.acc, 3); }}},
  };
  return m;
}

// Short names of rows that keep the picture of their kind (or of the chosen option). A name on a row stays on one line
// and keeps the column of names narrow, so every control stands close to its name (Ilja, 24 Dec 2026); the whole label
// stands in the foot of the window while the pointer is on the row, and the search finds both.
const std::map<std::string, std::string>& briefs() {
  static const std::map<std::string, std::string> m = {
      {"layout.mapSide", "Place of the Map"},
      {"look.dayTheme", "By day"},
      {"look.nightTheme", "By night"},
      {"theme.fromPicture", "From a picture"},
      {"look.gridBright", "Line brightness"},
      {"arrange.clock", "Shows"},
      {"capture.sound", "Capture keeps"},
      {"audio.armSetup", "Recording when I arm"},
      {"audio.setupAuto", "Fill Recording setup"},
      {"audio.unplug", "When unplugged"},
      {"audio.volumeKeys", "Volume keys"},
      {"audio.ceiling", "Limiter holds at"},
      {"automation.mode", "Moving a control"},
      {"automation.glide", "Touch glides back"},
      {"project.newTemplate", "Starts from"},
      {"midi.capGap", "Phrase ends after"},
      {"midi.pushHold", "Push hold time"},
      {"ctl.mappings", "MIDI mappings…"},
      {"export.tail", "Tail"},
      {"export.deletePreset", "Delete preset"},
      {"file.exportStemsOnly", "Export stems"},
      {"mixer.sendsOnOpen", "Sends open with Mixer"},
      {"mixer.clipFlash", "Flash red on clipping"},
      {"glass.devices", "Glass: Devices"},
      {"glass.cpu", "Glass: CPU per track"},
      {"glass.clock", "Glass: MIDI clock"},
      {"glass.bundle", "Glass: Bundle and notes"},
      {"glass.device", "Glass: Device window"},
      {"glass.notetools", "Glass: Shape and Feel"},
      {"glass.tempofollow", "Glass: Tempo follows"},
  };
  return m;
}

}  // namespace

bool hasSettingPic(const std::string& key) { return table().count(key) != 0; }

std::string settingPicName(const std::string& key) {
  if (auto it = table().find(key); it != table().end() && *it->second.name) return it->second.name;
  auto b = briefs().find(key);
  return b == briefs().end() ? std::string() : b->second;
}

void drawSettingPic(SkCanvas* c, const Ctx& x, const std::string& key, const SkRect& r, bool lit) {
  auto it = table().find(key);
  if (it == table().end()) return;
  c->save();
  c->clipRect(r.makeOutset(2, 3));
  it->second.draw(P(c, x, r, lit));
  c->restore();
}

// a theme as a picture: a few tracks in its own colours
void drawThemePic(SkCanvas* c, const Theme& th, const SkRect& r) {
  auto ink = [](SkColor col) { SkPaint p; p.setAntiAlias(true); p.setColor(col); return p; };
  const SkRect b = SkRect::MakeXYWH(r.centerX() - 24, r.centerY() - 14, 48, 28);
  c->save();
  c->clipRRect(ui::cornered(b, 3.5f), true);
  c->drawRect(b, ink(th.bg));
  c->drawRect(SkRect::MakeXYWH(b.left(), b.top(), b.width(), 5.5f), ink(th.chrome));
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(b.left() + 3, b.top() + 1.5f, 9, 2.6f), 1, 1), ink(th.accentFill));
  static const SkColor cols[3] = {kTrack, kOrange, kGreen};
  static const float at[3][2] = {{0.05f, 0.6f}, {0.3f, 0.55f}, {0.0f, 0.4f}};
  for (int i = 0; i < 3; ++i) {
    const float y = b.top() + 8 + i * 6.6f;
    c->drawRect(SkRect::MakeXYWH(b.left(), y, 13, 5.4f), ink(th.panel));
    c->drawRect(SkRect::MakeXYWH(b.left(), y, 1.6f, 5.4f), ink(cols[i]));
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(b.left() + 3.5f, y + 1.7f, 6, 1.8f), 0.9f, 0.9f), ink(th.ink));
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(b.left() + 15 + 32 * at[i][0], y, 32 * at[i][1], 5.4f), 1.2f, 1.2f), ink(th.clipCol(cols[i])));
  }
  c->drawRect(SkRect::MakeXYWH(b.left() + 30, b.top() + 5.5f, 1, 23), ink(th.ink));
  c->restore();
  SkPaint s = ink(SkColorSetARGB(70, 128, 128, 128));
  s.setStyle(SkPaint::kStroke_Style);
  c->drawRRect(ui::cornered(b.makeInset(0.5f, 0.5f), 3.5f), s);
}

}  // namespace fn::frame
