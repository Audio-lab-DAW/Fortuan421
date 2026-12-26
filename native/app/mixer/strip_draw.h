// What the Mixer's channels are drawn with (mixer.cpp, levels.cpp): text without paragraphs, wells, flat buttons, numbers.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "arrange/loudness.h"
#include "core/safe_text.h"
#include "core/ui/materials.h"
#include "core/ui/widgets.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkPath.h"
#include "mixer/mixer.h"
#include "yoga/Yoga.h"

namespace fn::ui::strip {

inline constexpr SkColor kWellBlack = 0xff0a0b0e;
// the Console (Ilja's pick of 23 Dec 2026): slate ground, rows a step lighter, wells nearly black with a thin line
inline constexpr SkColor kSlate = 0xff15171b, kSlateLine = 0xff292d36, kRow = 0xff22252d, kWell = 0xff0b0c10, kWellLine = 0xff262a32;
// the calm Console (Ilja, 25 Dec 2026): faint blocks behind the effects and the level, a faint line between the channels,
// and the Master on a lighter panel of its own
inline SkColor fxBlock() { return pageC(0xff1f222a); }
inline SkColor levelBlock() { return pageC(0xff23262f); }
inline SkColor channelLine() { return pageC(0xff2b2e37); }
inline SkColor tileFace(bool sel) { return pageC(sel ? 0xff383d49 : 0xff2d313a); }
inline SkColor selectedGround() { return mix(pageC(kRow), pageC(kSlate), 0.65f); }
inline SkColor masterGround() { return pageC(0xff24272f); }
inline SkColor masterLine() { return pageC(0xff515765); }
inline constexpr SkColor kKeyInk = 0xff0b0c0f, kSelLamp = 0xfff5c84c, kMasterKey = 0xffa9adb8;
inline constexpr float kKeyH = 20, kTileH = 16, kTileStep = 18, kImpactH = 21;  // a name key; an effect tile and the step from one to the next

// The flat look (docs/native-ui/design-language.md). Its corners are sharp: 1 on a mark, 2 on a control, 3 on a box that
// holds others; the other themes keep the corner a part always had.
inline constexpr float kMarkR = 1, kCtlR = 2, kBoxR = 3;
inline float corner(float own, float flat) { return flatLook() ? std::min(own, flat) : own; }
// What the Mixer writes with, in every theme: names and quiet numbers in the label grey, values in the full ink. Nothing
// you read stands under the label grey.
inline SkColor labC() { return pageC(0xffb9bcc8); }
inline SkColor inkC() { return pageC(0xffececf1); }

// a track's colour as the theme shows it: the flat look keeps every colour inside one band, as the arrangement does
inline SkColor shownCol(SkColor c) { const Theme& th = pageTheme(); return th.flat ? th.trackCol(c) : c; }

// A box with round corners made of straight pieces. A name key is bright on a dark ground and a redraw of a part of the
// channel (a lamp near it, a level) can cut through its corner: Skia then draws the cut curve of a round rect a little
// differently (up to 16 of 255 on the corner's pixels), so the part would not equal a full redraw. Straight pieces are cut
// exactly. Twelve pieces a corner: within 0.02 points of the circle at this size.
inline SkPath roundBox(const SkRect& r, float rad) {
  SkPath p;
  rad = std::min({rad, r.width() / 2, r.height() / 2});
  constexpr int n = 12;
  const SkPoint mid[4] = {{r.right() - rad, r.top() + rad}, {r.right() - rad, r.bottom() - rad}, {r.left() + rad, r.bottom() - rad}, {r.left() + rad, r.top() + rad}};
  for (int k = 0; k < 4; ++k)
    for (int i = 0; i <= n; ++i) {
      const float a = (float)((k - 1) * 1.5707963267948966 + i * 1.5707963267948966 / n);
      const SkPoint q{mid[k].x() + rad * std::cos(a), mid[k].y() + rad * std::sin(a)};
      if (k == 0 && i == 0) p.moveTo(q);
      else p.lineTo(q);
    }
  p.close();
  return p;
}
inline SkPaint fillP(SkColor c) { SkPaint p; p.setColor(c); p.setAntiAlias(true); return p; }
inline SkPaint strokeP(SkColor c, float w = 1) { SkPaint p; p.setColor(c); p.setStroke(true); p.setStrokeWidth(w); p.setAntiAlias(true); return p; }

// text without paragraphs (strips repaint often): left / centre, clipped to maxW with an ellipsis
inline void drawTxt(SkCanvas* c, const Ctx& x, const std::string& s, float px, float py, float size, SkColor col, float maxW = 1e9f,
          bool centre = false, bool mono = false, bool bold = false) {
  SkFont f = mono ? x.text.mono() : x.text.ui();
  f.setSize(size);
  if (bold) f.setEmbolden(true);
  std::string t = s;
  float w = utf8::width(f, t);
  if (w > maxW) {
    while (!t.empty() && w > maxW) {
      utf8::pop(t);
      std::string e = t + "…";
      w = utf8::width(f, e);
    }
    t += "…";
  }
  if (centre) px -= w / 2;
  utf8::draw(c, t, px, py, f, fillP(col));
}

inline void placeAt(View* v, const SkRect& r) {
  YGNodeStyleSetPositionType(v->node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(v->node(), YGEdgeLeft, r.left());
  YGNodeStyleSetPosition(v->node(), YGEdgeTop, r.top());
  v->width(std::max(0.f, r.width())).height(std::max(0.f, r.height()));
}
inline float txtW(const Ctx& x, const std::string& s, float size, bool bold = false, bool mono = false) {
  SkFont f = mono ? x.text.mono() : x.text.ui();
  f.setSize(size);
  if (bold) f.setEmbolden(true);
  return utf8::width(f, s);
}

// text that gets a little smaller (down to `least`) before it is cut
inline void drawFit(SkCanvas* c, const Ctx& x, const std::string& s, float px, float py, float size, float least, SkColor col, float maxW,
                    bool centre = false, bool bold = false) {
  const float w = txtW(x, s, size, bold);
  if (w > maxW && w > 0) size = std::max(least, size * maxW / w * 0.995f);
  drawTxt(c, x, s, px, py, size, col, maxW, centre, false, bold);
}

// the web Mixer's dark rounded buttons (M / S, the Master's tools); on = lit
inline void flatBtn(Lit& lit, SkCanvas* c, const Ctx& x, const SkRect& r, const std::string& label, bool on, SkColor onCol, SkColor onInk) {
  const Theme& th = x.th;
  lit.button(r, {.on = on, .onColor = onCol, .radius = corner(3, kCtlR)});
  drawTxt(c, x, label, r.centerX(), r.centerY() + 3.6f, 10, on ? onInk : th.btnInk, r.width() - 2, true, false, true);
}

// M, S, record and the Master's buttons in the flat look: a plain grey without an outline, a lighter one on a selected
// channel, so that their shape always shows (Ilja, 25 Dec 2026: "they are all very important buttons")
inline void calmBtn(Lit& lit, SkCanvas* c, const Ctx& x, const SkRect& r, const std::string& label, bool on, SkColor onCol, SkColor onInk, bool sel) {
  if (!x.th.flat || on) { flatBtn(lit, c, x, r, label, on, onCol, onInk); return; }
  c->drawRRect(SkRRect::MakeRectXY(r, kCtlR, kCtlR), fillP(pageC(sel ? 0xff454b59 : 0xff353943)));
  drawTxt(c, x, label, r.centerX(), r.centerY() + 3.6f, 10, x.th.ink, r.width() - 2, true, false, true);
}

inline const LoudTarget& targetOf(const MixerOpts& o) {
  for (const LoudTarget& t : loudTargets()) if (o.loudTarget == t.id) return t;
  return loudTargets()[0];
}
inline std::string signedText(float v, bool on, int decimals = 1) {
  if (!on) return "–";
  char b[16];
  std::snprintf(b, sizeof b, "%+.*f", decimals, v);
  return b;
}
inline std::string peakText(float v) {  // "+1.2", "-6.0", or a dash before anything was heard
  if (v <= 3.2e-5f) return "–";
  char b[16];
  std::snprintf(b, sizeof b, "%+.1f", 20 * std::log10(v));
  return b[0] == '+' && v <= 1 ? b + 1 : b;
}
// the return tracks a strip sends to, in song order
inline std::vector<int> returnsFor(song::Song* S, int track) {
  std::vector<int> o;
  if (!S) return o;
  for (size_t i = 0; i < S->tracks.size(); ++i)
    if (S->tracks[i].kind == "return" && (int)i != track) o.push_back((int)i);
  return o;
}
inline double sendLevel(const song::Track& t, const std::string& ret) {
  for (auto& [k, v] : t.sends) if (k == ret) return v;
  return 0;
}
inline bool sendPre(const song::Track& t, const std::string& ret) {
  return std::find(t.sendPre.begin(), t.sendPre.end(), ret) != t.sendPre.end();
}
// the before / after switch of a send: P at the end of its row, and the larger one of an opened channel
inline SkRect sendPRect(const SkRect& row) { return SkRect::MakeLTRB(row.right() - 13, row.top() + 2, row.right() - 1, row.bottom() - 2); }
inline SkRect sendPreRect(const SkRect& row) { return SkRect::MakeLTRB(row.right() - 42, row.bottom() - 16, row.right(), row.bottom() - 2); }
// a small filled triangle (drop-down / fold marks; the UI font has no ▾)
inline void tri(SkCanvas* c, float cx, float cy, float s, bool down, SkColor col) {
  SkPath p;
  if (down) { p.moveTo(cx - s, cy - s * 0.55f); p.lineTo(cx + s, cy - s * 0.55f); p.lineTo(cx, cy + s * 0.65f); }
  else { p.moveTo(cx - s * 0.55f, cy - s); p.lineTo(cx + s * 0.65f, cy); p.lineTo(cx - s * 0.55f, cy + s); }
  p.close();
  c->drawPath(p, fillP(col));
}
// A send's bar with its name inside (the pick VS4: a slider in a narrow place), clear of the pre switch at the right end
inline SkRect sendBar(const SkRect& r) { return SkRect::MakeLTRB(r.left(), r.top() + 1, r.right() - 16, r.bottom() - 1); }
// The dial of the dial system, cap and pointer, drawn by a channel itself (ui::Dial is a view of its own). `from` and `to`
// = degrees, 0 at the right, clockwise; v = 0..1 between them; the coloured arc begins at `zero` (0..1). half = the cap is
// cut along the dial's middle, for a dial that stands on its foot.
void capDial(SkCanvas* c, const Theme& th, SkPoint mid, float size, double v, float from, float to, float zero, SkColor col, SkColor pointer, bool half = false);
// row i of the effect tiles (row 0 is the instrument when the track has one)
inline SkRect wellRow(const SkRect& a, int i) { return SkRect::MakeXYWH(a.left(), a.top() + i * kTileStep, a.width(), kTileH); }

// One effect tile of the Console (console.cpp): a row a step lighter than the slate, the power dot, the short name and,
// from 62 points wide, the small picture of its kind. The channels and the Add effect window draw it with this, so an
// effect looks the same where it is picked and where it sits (Ilja, 24 Dec 2026). lit = the pointer is on it.
// picture false = the caller draws the small picture itself, into tilePicture(r) (a Pro EQ whose bands react).
// col = the channel's colour, which some of the looks use (0 = a neutral one).
void fxTile(SkCanvas* c, const Ctx& x, const SkRect& r, const std::string& type, bool on, bool lit = false, bool picture = true, SkColor col = 0, bool sel = false);
// the instrument's tile, the first of a channel
void instTile(SkCanvas* c, const Ctx& x, const SkRect& r, const std::string& type, SkColor col, bool sel = false);
// what the rows stand on in two of the looks: one well around all of them, or the line they hang on (n = rows with something in them)
void tileGround(SkCanvas* c, const SkRect& area, int rows, int n, SkColor col);
// How the tiles look, one choice for every channel (Settings > Mixer > Effect tiles, MixerOpts::tileLook): a tile each,
// one well with thin lines, a coloured edge, the small picture in front, or a line with a dot for every effect.
enum TileLook { kTiles = 0, kTileWell, kTileEdge, kTilePicture, kTileLine, kTileLooks };
inline int tileLook = kTiles;  // MixerPanel::optsChanged and core/app_settings.cpp keep it in step
inline bool tileHasPicture(const SkRect& r) { return r.width() >= (tileLook == kTilePicture ? 40 : 62); }
inline SkRect tilePicture(const SkRect& r) { return SkRect::MakeXYWH(tileLook == kTilePicture ? r.left() + 5 : r.right() - 20, r.centerY() - 4, 15, 8); }
// where a live sign stands: along the lower edge of its tile, between the round corners
inline SkRect tileSign(const SkRect& r) { return SkRect::MakeLTRB(r.left() + (tileLook == kTileLine ? 12 : 4), r.bottom() - 2, r.right() - 4, r.bottom()); }
// The curve of a Pro EQ as small as a tile's picture, its bands where they stand now (`moves` dB from where they are set)
void drawBands(SkCanvas* c, const SkRect& r, const std::vector<dev::Band>& bands, const std::vector<float>& moves, bool on);
// The colours of the live effect signs (Ilja's pick of 23 Dec 2026): orange = the effect turns the sound down, blue = it
// shapes the sound or adds its own, yellow = drive, red = a clipper.
inline constexpr SkColor kSignDown = 0xffff9a3d, kSignShape = 0xff4c8dff, kSignDrive = 0xfff5c84c, kSignClip = 0xffff4b4b, kSignEq = 0xff7fb0ff;
inline SkColor signColor(song::Sign s) { return s == song::Sign::Down ? kSignDown : s == song::Sign::Drive ? kSignDrive : s == song::Sign::Clip ? kSignClip : kSignShape; }
inline constexpr float kTileW = 80;  // a tile's width in a channel of the standard width (84)

// a level (linear) as a height of the meters: -60 dB at the bottom, +6 dB at the top
inline float levelPos(float v) { return v <= 1e-6f ? 0 : std::clamp((20 * std::log10(v) + 60) / 66, 0.f, 1.f); }

}  // namespace fn::ui::strip
