// Fortuan Native (task RST-A): the layout of the track headers, as in the web app's Track controls (hcz*, ufGd*, lfHg*,
// lfPt*): every part of a header (icon, name, level meter, faders, buttons) sits on a grid of 10 x 5 squares, the colour
// strip on one side. One shared layout for all tracks, one more for small tracks (Compact), and a track's own moves in the
// song (t.hczd). The layout Fortuan starts with is drawn by the headers' own code (classic()), so nothing moves until
// somebody moves it. Plain data: no drawing state, nothing per frame.
#pragma once
#include <array>
#include <functional>
#include <string>
#include <vector>

#include "arrange/split_pan.h"
#include "core/ui/live_sign.h"
#include "core/ui/view.h"
#include "value.h"
#include "frame/json.h"

namespace fn::song { struct Track; }

namespace fn::ui {

enum HdrPart {
  HpStrip, HpIcon, HpTitle, HpLevel, HpMute, HpSolo, HpVol, HpPan, HpArm, HpEdit, HpRead, HpWrite, HpLanes,
  HpFreeze, HpByp, HpOut, HpSends, HpColor, HpPhase, HpMono, HpMon, HpCount
};
const char* hdrKey(int part);    // the web app's names ("strip", "icon", ...)
const char* hdrLabel(int part);
const char* hdrHint(int part);
int hdrPartOf(const std::string& key);  // -1 = none

// what a track does now: it records (a microphone that fills), or it is frozen or bounced (value: how far)
struct TrackSign {
  Sign sign = Sign::Mic;
  float value = -1;
  double turned = 0;
  bool on = false;
};

struct HdrLayout {
  static constexpr int kCols = 10, kRows = 5;
  struct Cell { int x = -1, y = -1; bool operator==(const Cell&) const = default; };
  std::array<bool, HpCount> on{};
  std::array<Cell, HpCount> pos{};              // the last square, kept for parts that are off
  std::array<Cell, HpCount> size{};             // width and height in squares
  char side = 'L';                              // the colour strip: L R T B
  int pan = 0;                                  // 0 slider, 1 half dial, 2 round dial
  std::vector<int> tray;                        // the order of the parts that are off, as dropped

  static HdrLayout preset(const std::string& name);  // min std mix all
  bool same(const HdrLayout& o) const;          // looks the same (the tray aside)
  bool classic() const;                         // the starting layout, perhaps without the picture, volume, pan or button row
  int w(int part) const { return size[part].x; }
  int h(int part) const { return size[part].y; }
  // part on this square: what it covers moves out of the way (its old place, beside it, or up to two squares); false = no room
  bool place(int part, Cell to);
  bool resize(int part, int w, int h);          // from its top left square; false = no room or not a part that resizes
  static void limits(int part, int& w0, int& w1, int& h0, int& h1);  // w1 = 0: cannot be resized
  void setPan(int style);
  void show(int part, bool yes);                // on = its old square if free, else the first free one
  void settle();                                // every part that is on has a square of its own
  std::vector<int> trayParts() const;

  frame::Json json() const;
  static HdrLayout from(const frame::Json& j);
  // what a track moved away from the shared layout, and back
  fm::Value diff(const HdrLayout& base) const;  // null = nothing
  HdrLayout with(const fm::Value& diff) const;

 private:
  bool fits(int part, Cell c, const std::vector<char>& used) const;
  void mark(int part, Cell c, std::vector<char>& used) const;
  bool firstFree(int part, std::vector<char>& used);
};

// the shared layouts (a setting) and the tracks' own ones, resolved once per change
class HdrLayouts {
 public:
  HdrLayout norm = HdrLayout::preset("std"), compact, custom, customCompact;
  bool hasCompact = false, hasCustom = false, hasCustomCompact = false;
  const HdrLayout& shared(bool small) const { return small && hasCompact ? compact : norm; }
  // the layout of a track of this height; null = the headers' own classic look
  const HdrLayout* of(const song::Track& t, float height) const;
  HdrLayout full(const fm::Value& hczd, bool small) const;  // a track's layout with its own moves
  void changed() const { fCache.clear(); }
  static constexpr float kSmall = 69;           // lower tracks use the small set
  frame::Json json() const;
  void load(const frame::Json& j);

 private:
  struct Own { fm::Value d; HdrLayout norm, small; };
  mutable std::vector<Own> fCache;
};

// where the squares of a header are: `r` = the row, `indent` = its group indent
struct HdrGrid {
  float x0, y0, cw, rh, gx, gy;
  int rows;       // whole rows that fit
  bool small;
  SkRect strip;
  char side;
  static HdrGrid of(const HdrLayout& L, SkRect r, float indent);
  SkRect cell(int x, int y, int w, int h) const { return SkRect::MakeXYWH(x0 + x * (cw + gx), y0 + y * (rh + gy), w * cw + (w - 1) * gx, h * rh + (h - 1) * gy); }
  SkRect rect(const HdrLayout& L, int part) const;  // empty = not shown (off, or on a row that does not fit)
};

// one part, as the grid headers and the Track controls window draw it
struct HdrState {
  std::string name, number;
  SkColor color = 0xff7a8bff;
  bool gone = false;              // this track has no such part (the input monitor of an instrument track)
  bool half = false;              // the input monitor on Auto
  bool on = false, na = false, mute = false, group = false, frozen = false;
  bool right = false;             // the colour strip stands at the right edge
  double vol = 0.8, pan = 0;
  bool split = false;             // split stereo pan: its two sides, and the one in the hand
  SplitPan::Sides sides;
  SplitPan::Part held = SplitPan::None;
  TrackSign sign;                 // before the name, where the layout has no picture
  int lanes = 0;
  float arrow = 0;                // the lanes button's arrow: 0 right (closed), 1 down (open)
  float indent = 0;               // room left of the name (a group's fold arrow)
  std::function<void(SkCanvas*, SkRect)> icon;
  TrackSign picSign;              // the sign that stands in the picture box now
};
void drawSignPicture(SkCanvas* c, const SkRect& box, const TrackSign& g, SkColor ink = 0);  // a track's sign in its picture box; ink 0 = the sign's own colour
float signBefore(SkCanvas* c, float left, const SkRect& r, const TrackSign& g, SkColor ink = 0);  // the same before its name; the room it takes
void dressIcon(HdrState& s, const song::Track& t, const Theme& th);  // on a track's own colour the picture is drawn in the row's light ink
void drawArrow(SkCanvas* c, SkPoint at, float size, float down, const SkPaint& line);  // a small open arrow; down: 0 = right, 1 = down
void drawHdrPart(SkCanvas* c, const Ctx& x, int part, SkRect r, const HdrState& s, int panStyle, bool small, class Lit* lit = nullptr);
// the extra buttons of a grid layout that shine while on (freeze, FX off, output, sends, phase, mono), and their colour; 0 = not one
SkColor hdrOnColor(int part);
// The flat look (docs/native-ui/design-language.md): e, R, the lanes and the other small signs have no box. Switched on, a sign
// takes a colour; what has to be seen at once (automation being written, a heard input, a bypass, phase, freeze) is a solid
// button. true = no box now, so no lamp either.
bool hdrBare(const Theme& th, int part, bool on);
void hdrWell(SkCanvas* c, const Theme& th, const SkRect& r);  // the sunk field of a volume, a pan or the Master's level

}  // namespace fn::ui
