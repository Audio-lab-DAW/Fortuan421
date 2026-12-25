// Fortuan Native (task WLP stream 3): the devices dock's track strip (track_strip.h).
#include "devices/track_strip.h"
#include "core/ui/flat.h"

#include <algorithm>
#include <cmath>
#include <tuple>

#include "core/text.h"
#include "core/ui/materials.h"
#include "mixer/blind.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkRRect.h"
#include "modules/skparagraph/include/Paragraph.h"
#include "song/song.h"
#include "yoga/Yoga.h"

namespace fn::dev {
using namespace fn::ui;

float stripFaderPos(double g) { return (float)std::clamp(std::sqrt(std::max(0.0, g) / 2), 0.0, 1.0); }
double stripFaderGain(float p) { p = std::clamp(p, 0.f, 1.f); return 2.0 * p * p; }

namespace {
constexpr float kW = 198, kH = 214;
constexpr float kFaderTop = 40, kFaderBot = kH - 12;  // the fader's travel (y of 0..1)
constexpr SkColor kWell = 0xff0e0f13, kAmber = 0xffe8a640;

SkPaint fill(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
SkPaint stroke(SkColor c, float w) { SkPaint p = fill(c); p.setStyle(SkPaint::kStroke_Style); p.setStrokeWidth(w); return p; }

void txt(SkCanvas* c, const Ctx& x, const std::string& s, float l, float cy, float size, SkColor col, bool bold = false,
          int align = 0, float w = 200) {
  auto p = x.text.paragraph(s, size, col, 1000, bold);
  float tw = p->getMaxIntrinsicWidth();
  if (tw > w) {  // too long: cut with an ellipsis (names)
    std::string t = s;
    while (t.size() > 1) {
      size_t cut = t.size() - 1;
      while (cut > 0 && (t[cut] & 0xC0) == 0x80) --cut;
      t = t.substr(0, cut);
      p = x.text.paragraph(t + "\xE2\x80\xA6", size, col, 1000, bold);
      tw = p->getMaxIntrinsicWidth();
      if (tw <= w) break;
    }
  }
  float px = align == 0 ? l : align == 1 ? l + (w - tw) / 2 : l + w - tw;
  p->paint(c, px, cy - p->getHeight() / 2);
}
// a number with its unit after it in amber, right-aligned at r (or centred in [l, r])
void numUnit(SkCanvas* c, const Ctx& x, const std::string& n, const std::string& u, float l, float r, float cy, float size,
             SkColor col, bool centre, bool bold = true) {
  auto pn = x.text.paragraph(n, size, col, 1000, bold);
  auto pu = x.text.paragraph(u, x.th.flat ? std::max(9.f, size * 0.8f) : size * 0.72f, flatOr(&Theme::unit, kAmber), 1000, !x.th.flat);
  float wn = pn->getMaxIntrinsicWidth(), wu = u.empty() ? 0 : pu->getMaxIntrinsicWidth() + 3;
  float x0 = centre ? (l + r - wn - wu) / 2 : r - wn - wu;
  pn->paint(c, x0, cy - pn->getHeight() / 2);
  if (!u.empty()) pu->paint(c, x0 + wn + 3, cy - pu->getHeight() / 2 + 1);
}
void well(SkCanvas* c, const SkRect& r, float rad = 5) {
  c->drawRRect(cornered(r, rad), fill(pageC(kWell)));
  if (!flatLook()) c->drawRRect(cornered(r.makeInset(0.5f, 0.5f), rad), stroke(pageC(0x14ffffff), 1));
}
// the flat look's value slider: the well filled with the accent from `from` to `to` (shares of its width)
void valueFill(SkCanvas* c, const Ctx& x, const SkRect& r, float from, float to) {
  if (from > to) std::swap(from, to);
  if (to - from < 0.004f) return;
  c->save();
  c->clipRRect(cornered(r, 3), true);
  c->drawRect(SkRect::MakeLTRB(r.left() + r.width() * from, r.top(), r.left() + r.width() * to, r.bottom()), fill(withAlpha(x.th.accentFill, 0.72f)));
  c->restore();
}
constexpr SkColor kRecLit = 0xffd8404a;  // record: the red of the track headers' record button
void pill(Lit& lit, SkCanvas* c, const Ctx& x, const SkRect& r, const std::string& label, bool on, bool hot, bool dim, SkColor onCol = 0) {
  lit.button(r, {.on = on, .hot = hot, .onColor = onCol, .radius = 3});
  SkColor ink = dim ? withAlpha(x.th.ink, 0.35f) : on ? pageC(SK_ColorWHITE) : pageC(0xffdcdee6);
  txt(c, x, label, r.left(), r.centerY(), 12, ink, true, 1, r.width());
}
bool tru(const fm::Value& v) {
  if (v.isBool()) return v.boolean();
  if (v.isNum()) return v.num() != 0;
  return v.isStr() ? !v.str().empty() : (v.isArr() || v.isObj());
}
std::string panText(double p) {
  int v = (int)std::lround(p * 100);
  if (v == 0) return "C";
  return (v < 0 ? "L" : "R") + std::to_string(std::abs(v));
}
}  // namespace

TrackStrip::TrackStrip() {
  width(kW).height(kH);
  card = 12;
  coversMeters = false;
  fMeter = add<MeterView>(MeterView::StereoBar, 7, kFaderBot - kFaderTop);
  YGNodeStyleSetPositionType(fMeter->node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(fMeter->node(), YGEdgeLeft, 30);
  YGNodeStyleSetPosition(fMeter->node(), YGEdgeTop, kFaderTop);
}

void TrackStrip::follow() {
  if (fIndex < 0 || !autoNow) return;
  const auto [v, p] = autoNow(fVol, fPan);
  if (std::fabs(stripFaderPos(v) - stripFaderPos(fNowVol)) > 0.002) { fNowVol = v; invalidate(rect(Fader)); invalidate(rect(Readout)); }
  if (fSplit && screen) {
    const ui::SplitPan::Sides s = ui::SplitPan::of(*screen, fIndex);
    if (std::fabs(s.l - fSides.l) > .01 || std::fabs(s.r - fSides.r) > .01) { fNowPan = p; invalidate(rect(Pan)); }
  } else if (std::fabs(p - fNowPan) > 0.01) { fNowPan = p; invalidate(rect(Pan)); }
}

void TrackStrip::setTrack(const fm::Value& t, int index) {
  fIndex = index;
  fMaster = index >= 0 && t.get("kind").str() == "master";
  if (index < 0 || !t.isObj()) {
    fName = "No track";
    fHasFx = false;
    invalidate();
    return;
  }
  auto num = [&](const char* k, double d) { fm::Value v = t.get(k); return v.isNum() ? v.num() : d; };
  fName = std::string(t.get("name").str());
  if (fName.empty()) fName = "Track " + std::to_string(index + 1);
  fColor = song::parseColor(t.get("color").str(), 0xff7a8bff);
  fVol = num("vol", 0.8);
  fPan = num("pan", 0);
  std::tie(fNowVol, fNowPan) = autoNow ? autoNow(fVol, fPan) : std::pair{fVol, fPan};
  fSplit = !fMaster && tru(t.get("split").get("on"));
  fTrim = num("trim", 0);
  fWidth = num("width", 100);
  fMute = tru(t.get("mute"));
  fSolo = tru(t.get("solo"));
  fPhase = tru(t.get("phase"));
  const fm::Value bm = t.get("bmono");
  fBassMono = bm.isObj() && tru(bm.get("on"));
  fBassHz = bm.isObj() && bm.get("f").isNum() ? bm.get("f").num() : 120;
  fB = t.get("fxAB").isObj() && std::string(t.get("fxAB").get("cur").str()) == "b";
  fm::Value F = t.get("fx");
  fHasFx = F.size() > 0;
  fFxOn = !tru(t.get("fxByp"));
  if (fDrag == None) { fLiveVol = -1; fLivePan = -9; fLiveTrim = -100; fLiveWidth = -1; }
  invalidate();
}

SkRect TrackStrip::rect(Part p) const {
  const float L = 48, R = kW - 8, W = R - L;
  switch (p) {
    case Name: return SkRect::MakeLTRB(8, 8, 114, 30);
    case Gain: return SkRect::MakeLTRB(118, 9, R, 29);
    case Fader: return SkRect::MakeLTRB(8, kFaderTop - 6, 44, kFaderBot + 6);
    case Pan: return SkRect::MakeLTRB(L, 36, R, 54);
    case Width: return SkRect::MakeLTRB(L, 58, R, 86);
    case Readout: return SkRect::MakeLTRB(L, 90, R, 110);
    case Mute: case Solo: case Rec: case Phase: {
      float w = (W - 3 * 5) / 4;
      int i = p - Mute;
      return SkRect::MakeXYWH(L + i * (w + 5), 115, w, 17);
    }
    case Mono: return SkRect::MakeXYWH(L, 136, 70, 17);
    case BassMono: return SkRect::MakeLTRB(L, 156, R, 170);
    case FxOn: return SkRect::MakeLTRB(L, 174, R, 191);
    case A: return SkRect::MakeXYWH(L, 195, 44, 15);
    case B: return SkRect::MakeXYWH(L + 46, 195, 44, 15);
    case AtoB: return SkRect::MakeLTRB(L + 92, 195, R, 210);
    default: return SkRect::MakeEmpty();
  }
}

TrackStrip::Part TrackStrip::partAt(SkPoint p) const {
  for (int i = 0; i < kParts; ++i)
    if (shows((Part)i) && rect((Part)i).contains(p.x(), p.y())) return (Part)i;
  return None;
}

void TrackStrip::paint(SkCanvas* c, const Ctx& x) {
  SkRect b = bounds();
  const float rad = cardCorner(12);
  SkRRect rr = SkRRect::MakeRectXY(b, rad, rad);
  c->drawRRect(rr, fill(cardBody(pageC(0xff1a1c22))));
  // the track colour along the top edge (follows the rounding); the flat look has no coloured strips on panels, the dot
  // beside the name carries the colour
  if (!x.th.flat) {
    c->save();
    c->clipRRect(rr, true);
    c->drawRect(SkRect::MakeXYWH(0, 0, b.width(), 2.5f), fill(fIndex >= 0 ? fColor : x.th.dis));
    c->restore();
  }
  c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), rad, rad), stroke(cardEdge(pageC(0x16ffffff)), 1));
  if (ui::mixHidden()) {  // the Mixer's Blind test: volume, pan, mute and solo would say which mix is on (mixer/blind.h)
    Lit(this, c, x).ready();
    txt(c, x, fName, 24, 19.5f, 13, pageC(0xffe6e8ee), true, 0, rect(Name).right() - 26);
    txt(c, x, "Blind test", 6, b.centerY() - 8, 12, pageC(0xffe6e8ee), true, 1, b.width() - 12);
    txt(c, x, "covered", 6, b.centerY() + 8, 11, x.th.lab, false, 1, b.width() - 12);
    return;
  }
  const bool live = fIndex >= 0;
  auto hot = [&](Part p) { return fHot == p || fDrag == p; };
  Lit lit(this, c, x);
  if (fMute) lit.lamp(rect(Mute), 0xffd9a52b);
  if (fSolo) lit.lamp(rect(Solo), 0xff3b9be0);
  const bool arm = !fMaster && armed && armed();  // the lamp and the face read the same state
  if (arm) lit.lamp(rect(Rec), kRecLit);
  if (fPhase) lit.lamp(rect(Phase), x.th.onTop);
  if (!fMaster && widthPct() < 0.5) lit.lamp(rect(Mono), x.th.onTop);
  if (fBassMono) lit.lamp(rect(BassMono), x.th.onTop);
  if (live && !fMaster) lit.lamp(rect(fB ? B : A), x.th.onTop);  // the chain that plays
  lit.ready();
  lit.halo(b);
  // name + dot
  c->drawCircle(14, 19.5f, 4.5f, fill(live ? x.th.trackCol(fColor) : x.th.dis));
  txt(c, x, fName, 24, 19.5f, 13, hot(Name) ? pageC(SK_ColorWHITE) : pageC(0xffe6e8ee), true, 0, rect(Name).right() - 26);
  char buf[32];
  // Gain (trim)
  if (!fMaster) {
  SkRect g = rect(Gain);
  well(c, g);
  lit.screen(g, 5);
  txt(c, x, "Gain", g.left() + 5, g.centerY(), 11, x.th.lab);
  c->drawRect(SkRect::MakeXYWH(g.left() + 32, g.top() + 3, 2, g.height() - 6), fill(pageC(0xffdcdee6)));
  std::snprintf(buf, sizeof buf, "%.1f", std::fabs(trim()) < 0.05 ? 0.0 : trim());
  numUnit(c, x, buf, "dB", g.left() + 36, g.right() - 4, g.centerY(), 11, pageC(0xffeef0f4), false);
  }
  // fader: travel line in the track colour, ticks, the cap
  float fx = 20;
  const float cy = kFaderBot - stripFaderPos(vol()) * (kFaderBot - kFaderTop);
  if (x.th.flat) {  // a groove, the track's colour up to where the fader stands
    c->drawRect(SkRect::MakeLTRB(fx - 2.5f, kFaderTop, fx + 2.5f, kFaderBot), fill(x.th.display));
    c->drawRect(SkRect::MakeLTRB(fx - 1.5f, cy, fx + 1.5f, kFaderBot), fill(live ? x.th.trackCol(fColor) : x.th.dis));
  } else {
    c->drawRRect(cornered(SkRect::MakeLTRB(fx - 1.5f, kFaderTop, fx + 1.5f, kFaderBot), 1.5f), fill(withAlpha(live ? fColor : x.th.dis, 0.85f)));
  }
  for (double db : {6.0, 0.0, -6.0, -12.0, -24.0, -48.0}) {
    float y = kFaderBot - stripFaderPos(std::pow(10, db / 20)) * (kFaderBot - kFaderTop);
    c->drawRect(SkRect::MakeXYWH(db == 0 ? fx - 8 : fx + 4, y, db == 0 ? 16 : 3, 1), fill(withAlpha(x.th.ink, db == 0 ? 0.55f : 0.3f)));
  }
  c->drawRect(SkRect::MakeLTRB(29, kFaderTop, 38, kFaderBot), fill(x.th.light ? x.th.display : pageC(kWell)));  // the meter's well
  SkRect cap = SkRect::MakeXYWH(fx - 9, cy - 5, 18, 10);
  if (x.th.flat) {
    c->drawRRect(cornered(SkRect::MakeXYWH(fx - 9, cy - 2, 18, 4), 2), fill(live ? hot(Fader) ? SK_ColorWHITE : x.th.ink : x.th.dis));
  } else {
    c->drawRRect(cornered(cap, 3), fill(live ? mix(fColor, pageC(SK_ColorWHITE), 0.85f) : x.th.dis));
    c->drawRRect(cornered(cap, 3), stroke(withAlpha(SK_ColorBLACK, 0.5f), 1));
    c->drawRect(SkRect::MakeXYWH(cap.left() + 3, cy - 1, cap.width() - 6, 2), fill(pageC(SK_ColorWHITE)));
  }
  if (!fMaster) {
  // Pan
  SkRect pn = rect(Pan);
  well(c, pn, 3);
  if (fSplit && screen) {
    txt(c, x, "Pan", pn.left() + 6, pn.centerY(), 12, x.th.flat ? x.th.ink : x.th.lab);
    ui::SplitPan::draw(c, x, splitBox(), fSides = ui::SplitPan::of(*screen, fIndex), fSplitHand.held(fIndex));
  } else {
  float mid = pn.centerX() + (x.th.flat ? 0 : 10);
  if (x.th.flat) valueFill(c, x, pn, 0.5f, 0.5f + (float)pan() * 0.5f);
  txt(c, x, "Pan", pn.left() + 6, pn.centerY(), 12, x.th.flat ? x.th.ink : x.th.lab);
  if (x.th.flat) c->drawRect(SkRect::MakeXYWH(mid - 0.5f, pn.top(), 1, pn.height()), fill(x.th.mut));
  else c->drawRect(SkRect::MakeXYWH(mid - 1, pn.top() + 3, 2, pn.height() - 6), fill(withAlpha(x.th.ink, 0.6f)));
  if (!x.th.flat && std::fabs(pan()) > 0.005) {
    float half = (pn.right() - 6 - mid);
    float px = mid + (float)pan() * half;
    c->drawRect(SkRect::MakeLTRB(std::min(mid, px), pn.bottom() - 4, std::max(mid, px), pn.bottom() - 2), fill(x.th.accent));
  }
  txt(c, x, panText(pan()), pn.left(), pn.centerY(), 12, pageC(0xffeef0f4), true, 2, pn.width() - 8);
  }
  // Width: label + value, then the four-part bar with its fill
  SkRect wd = rect(Width);
  txt(c, x, "Width", wd.left(), wd.top() + 6, 12, x.th.lab);
  std::snprintf(buf, sizeof buf, "%d%%", (int)std::lround(widthPct()));
  txt(c, x, buf, wd.left(), wd.top() + 6, 12, pageC(0xffeef0f4), true, 2, wd.width());
  SkRect wb = SkRect::MakeLTRB(wd.left(), wd.top() + 14, wd.right(), wd.bottom());
  well(c, wb, 2);
  lit.screen(wb, 2);
  float fw = (float)std::clamp(widthPct() / 200.0, 0.0, 1.0) * (wb.width() - 2);
  if (x.th.flat) valueFill(c, x, wb, 0, (float)std::clamp(widthPct() / 200.0, 0.0, 1.0));
  else c->drawRect(SkRect::MakeXYWH(wb.left() + 1, wb.top() + 1, fw, wb.height() - 2), fill(withAlpha(x.th.accent, 0.22f)));
  if (x.th.flat) c->drawRect(SkRect::MakeXYWH(wb.centerX() - 0.5f, wb.top(), 1, wb.height()), fill(withAlpha(x.th.ink, 0.45f)));  // 100 %
  else for (int i = 1; i < 4; ++i) c->drawRect(SkRect::MakeXYWH(wb.left() + wb.width() * i / 4, wb.top() + 2, 1.5f, wb.height() - 4), fill(withAlpha(x.th.ink, 0.45f)));
  }
  // volume read-out
  SkRect ro = rect(Readout);
  well(c, ro, 5);
  lit.screen(ro, 5);
  double v = vol();
  if (x.th.flat) valueFill(c, x, ro, 0, stripFaderPos(v));
  std::string dbs = v < 0.001 ? "-inf" : (std::snprintf(buf, sizeof buf, "%.1f", std::fabs(20 * std::log10(v)) < 0.05 ? 0.0 : 20 * std::log10(v)), buf);
  numUnit(c, x, dbs, "dB", ro.left(), ro.right(), ro.centerY(), 14, pageC(0xffeef0f4), true);
  if (!fMaster) {
  // M S record phase
  pill(lit, c, x, rect(Mute), "M", fMute, hot(Mute), !live, 0xffd9a52b);
  pill(lit, c, x, rect(Solo), "S", fSolo, hot(Solo), !live, 0xff3b9be0);
  {
    SkRect r = rect(Rec);
    pill(lit, c, x, r, "", arm, hot(Rec), !live, kRecLit);
    c->drawCircle(r.centerX(), r.centerY(), 4, fill(live ? pageC(0xffe6e8ee) : x.th.dis));
  }
  pill(lit, c, x, rect(Phase), "\xC3\x98", fPhase, hot(Phase), !live);
  pill(lit, c, x, rect(Mono), "Mono", widthPct() < 0.5, hot(Mono), !live);
  }
  SkRect bm = rect(BassMono);
  if (fBassMono || hot(BassMono)) pill(lit, c, x, bm, "", fBassMono, hot(BassMono), !live);
  txt(c, x, "Bass mono", bm.left() + 4, bm.centerY(), 12, fBassMono ? SK_ColorWHITE : x.th.lab);
  numUnit(c, x, std::to_string((int)std::lround(fBassHz)), "Hz", bm.left() + 66, bm.left() + 120, bm.centerY(), 12, fBassMono ? SK_ColorWHITE : x.th.ink, false, false);
  if (fMaster) return;
  pill(lit, c, x, rect(FxOn), fHasFx ? (fFxOn ? "FX on" : "FX off") : "FX on", false, hot(FxOn), !live || !fHasFx);
  // A / B: two versions of this track's devices
  SkRect ab = SkRect::MakeLTRB(rect(A).left() - 1, rect(A).top() - 1, rect(AtoB).right() + 1, rect(A).bottom() + 1);
  c->drawRRect(cornered(ab, 8), fill(wellGround(0xff15161b)));
  lit.halo(ab);
  pill(lit, c, x, rect(A), "A", live && !fB, hot(A), !live);
  pill(lit, c, x, rect(B), "B", live && fB, hot(B), !live);
  txt(c, x, fB ? "B\xE2\x86\x92" "A" : "A\xE2\x86\x92" "B", rect(AtoB).left(), rect(AtoB).centerY(), 11, withAlpha(x.th.ink, !live ? 0.35f : hot(AtoB) ? 1.f : 0.8f), true, 1, rect(AtoB).width());
}

bool TrackStrip::scroll(const ScrollEvent& e, SkPoint p) {
  Part pt = partAt(p);
  if (std::fabs(e.dx) > std::fabs(e.dy) || ui::mixHidden()) return false;  // sideways moves the row of devices, the strip with it
  if (fIndex < 0 || (pt != Fader && pt != Readout && pt != Pan)) return false;
  float d = e.dy * (e.precise ? 0.004f : 0.04f);
  if (pt == Pan) {
    double v = std::clamp(fNowPan + d, -1.0, 1.0);
    fPan = fNowPan = v;
    if (onNum) onNum("pan", v, true);
  } else {
    double v = stripFaderGain(stripFaderPos(fNowVol) + d);
    fVol = fNowVol = v;
    if (onNum) onNum("vol", v, true);
  }
  invalidate();
  return true;
}

void TrackStrip::setBass(bool on, double hz) {
  fm::ObjBuilder b;
  b.set(fm::key("on"), fm::Value::boolean(on));
  b.set(fm::key("f"), fm::Value::num(hz));
  if (onKey) onKey("bmono", b.build());
}

void TrackStrip::bassMenu() {
  if (!window()) return;
  std::vector<ui::MenuItem> items;
  ui::MenuItem head;
  head.label = "Bass mono below";
  head.head = true;
  items.push_back(std::move(head));
  for (int f : {50, 80, 100, 120, 150, 200, 300, 500}) {
    ui::MenuItem m;
    m.label = std::to_string(f) + " Hz";
    m.check = true;
    m.checked = fBassMono && std::lround(fBassHz) == f;
    m.sub = f <= 100 ? "Only the deepest bass" : f <= 150 ? "Kick and bass (usual)" : "Bass and low mids";
    m.run = [this, f] { setBass(true, f); };
    items.push_back(std::move(m));
  }
  items.push_back({"-"});
  ui::MenuItem off;
  off.label = "Off";
  off.check = true;
  off.checked = !fBassMono;
  off.run = [this] { setBass(false, fBassHz); };
  items.push_back(std::move(off));
  const SkRect r = rect(BassMono), w = winRect();
  openMenu(*window(), std::move(items), {w.left() + r.left(), w.top() + r.bottom() + 2});
}

void TrackStrip::drag(SkPoint p, bool commit) {
  const bool fine = false;
  switch (fDrag) {
    case Fader: case Readout: {
      float pos = fDrag == Fader ? (kFaderBot - p.y()) / (kFaderBot - kFaderTop)
                                 : stripFaderPos(fStart) + (fDown.y() - p.y()) / 200.f;
      fLiveVol = stripFaderGain(pos);
      if (onNum) onNum("vol", fLiveVol, commit);
      break;
    }
    case Pan: {
      double v = std::clamp(fStart + (p.x() - fDown.x()) / 100.0, -1.0, 1.0);
      if (std::fabs(v) < 0.02) v = 0;
      fLivePan = v;
      if (onNum) onNum("pan", v, commit);
      break;
    }
    case Gain: {
      fLiveTrim = std::clamp(std::round((fStart + (fDown.y() - p.y()) * 0.2) * 10) / 10, -24.0, 24.0);
      if (commit && onKey) onKey("trim", fm::Value::num(fLiveTrim));
      break;
    }
    case Width: {
      fLiveWidth = std::clamp(std::round(fStart + (p.x() - fDown.x()) * 1.5), 0.0, 200.0);
      if (commit && onKey) onKey("width", fm::Value::num(fLiveWidth));
      break;
    }
    default: break;
  }
  (void)fine;
  invalidate();
}

bool TrackStrip::pointer(const PointerEvent& e, SkPoint p) {
  if (ui::mixHidden()) return e.kind == PointerEvent::Down;  // covered during the Mixer's Blind test
  if (e.kind == PointerEvent::Move && fDrag == None) {
    Part h = partAt(p);
    if (h != fHot) {
      fHot = h;
      static const char* tips[kParts] = {
          "The track whose devices show here. Right-click: show another track's", "Gain: the track's level before its fader (drag, double-click = 0 dB)",
          "Volume (drag, double-click = 0 dB)", "Pan (drag, double-click = centre). Right-click: split it into a left and a right place", "Width (drag, double-click = 100 %)",
          "Volume (drag up / down)", "Mute", "Solo", "Record (F9)", "Phase: flip the track's polarity",
          "Mono: width 0 %",
          "Bass mono: below this frequency left and right play the same bass, so the low end stays solid on a club system. Click: on / off. Right-click or click the number: the frequency",
          "All of this track's effects off for a moment, to hear the difference (the instrument and note effects stay on)", "Devices A: the first version of this track's devices",
          "Devices B: a second version of this track's devices. Switch to compare", "Copy the devices you hear to the other version"};
      tip = h == None ? "" : fMaster && h == BassMono ? "Bass mono on the whole mix, before the Master's effects: below this frequency left and right play the same bass. Click: on / off. Right-click or click the number: the frequency" : tips[h];
      tipFirst = nullptr;
      if (h == Name && delay) tipFirst = [this] { const std::string d = delay(); return d.empty() ? d : (fMaster ? "The Master's effects: " : "This track's devices: ") + d; };
      invalidate();
    }
    return false;
  }
  if (fIndex < 0) return false;
  if (e.kind == PointerEvent::Down && e.button == 1 && partAt(p) == BassMono) { bassMenu(); return true; }
  if (e.kind == PointerEvent::Down && e.button == 1 && partAt(p) == Name) { if (onPick) onPick(); return true; }
  if (e.kind == PointerEvent::Down && e.button == 1 && partAt(p) == Pan && !fMaster && screen) {
    const SkRect w = winRect();
    ui::SplitPan::menu(*screen, fIndex, {w.left() + p.x() * winScale(), w.top() + p.y() * winScale()});
    return true;
  }
  if (e.kind == PointerEvent::Down && e.button == 0 && fSplit && screen && partAt(p) == Pan) {
    fSplitHand.down(screen, fIndex, splitBox(), p, e);
    invalidate();
    return true;
  }
  if (fSplitHand.held() && e.kind != PointerEvent::Down) { fSplitHand.drag(e, p); invalidate(); return true; }
  if (e.kind == PointerEvent::Down && e.button == 0) {
    Part h = partAt(p);
    if (h == None) return false;
    if (e.clicks >= 2) {  // double-click: back to the default
      if (h == Fader || h == Readout) { fVol = fNowVol = 1; if (onNum) onNum("vol", 1, true); }
      else if (h == Pan) { fPan = fNowPan = 0; if (onNum) onNum("pan", 0, true); }
      else if (h == Gain) { fTrim = 0; if (onKey) onKey("trim", fm::Value::num(0)); }
      else if (h == Width) { fWidth = 100; if (onKey) onKey("width", fm::Value::num(100)); }
      if (h == Fader || h == Readout || h == Pan || h == Gain || h == Width) { invalidate(); return true; }
    }
    switch (h) {
      case Name: return true;  // (its list is on the right-click)
      case Mute: if (onToggle) onToggle("mute"); return true;
      case Solo: if (onToggle) onToggle(e.mods & kPrimary ? "soloOther" : "solo"); return true;
      case Rec: if (onRecord) onRecord(e.mods & kPrimary); return true;
      case Phase: if (onKey) onKey("phase", fm::Value::boolean(!fPhase)); return true;
      case Mono: if (onKey) onKey("width", fm::Value::num(widthPct() < 0.5 ? 100 : 0)); return true;
      case FxOn: if (fHasFx && onFxOn) onFxOn(); return true;
      case BassMono:
        if (p.x() >= rect(BassMono).left() + 66) bassMenu();
        else setBass(!fBassMono, fBassHz);
        return true;
      case A: if (onAB) onAB('a'); return true;
      case B: if (onAB) onAB('b'); return true;
      case AtoB: if (onAB) onAB('c'); return true;
      case Fader: case Readout: case Pan: case Gain: case Width:
        fDrag = h;
        fDown = p;
        fStart = h == Pan ? fNowPan : h == Gain ? fTrim : h == Width ? fWidth : fNowVol;
        if (h == Fader) drag(p, false);
        return true;
      default: return true;  // dim parts take the click and do nothing
    }
  }
  if (e.kind == PointerEvent::Move && fDrag != None) { drag(p, false); return true; }
  if (e.kind == PointerEvent::Up && fDrag != None) {
    drag(p, true);
    if (fLiveVol >= 0) fVol = fNowVol = fLiveVol;
    if (fLivePan > -2) fPan = fNowPan = fLivePan;
    if (fLiveTrim > -99) fTrim = fLiveTrim;
    if (fLiveWidth >= 0) fWidth = fLiveWidth;
    fLiveVol = -1; fLivePan = -9; fLiveTrim = -100; fLiveWidth = -1;
    fDrag = None;
    invalidate();
    return true;
  }
  return false;
}

}  // namespace fn::dev
