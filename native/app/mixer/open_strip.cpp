// Fortuan Native: an opened channel in the Mixer (Ilja's design of 23 Dec 2026; docs/native-ui/mixer.md, "An opened
// channel"). A click on a section of a channel opens that channel: it stands 134 points wide and the section shows its
// larger controls, at normal size.
//   the picture       stands 108 points tall
//   an effect         every effect with its whole name and up to three dials (its first knobs, song/knobs.h); the one
//                     that was clicked comes first when the room is short
//   a send's name     every send as a dial with its amount, and Before / After the fader as a word
//   the level's numbers   a mark every 6 dB
// Whatever is opened, the level keeps its size and stands at the left, with Peak, Average, Range and Comp as numbers
// beside it. One channel is open at a time; the same click again closes it. An opened channel only looks wider: it is
// selected and deselected like any other.
//
// The channel still paints itself as one view; the dials are drawn here and turned through ArrangeScreen::turnKnob, so a
// lane, a modulator or a recording has its say as with every other dial. The numbers change four times a second at most.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"
#include "core/ui/materials.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "mixer/fader_looks.h"
#include "mixer/focus.h"
#include "mixer/mixer.h"
#include "mixer/pic_view.h"
#include "mixer/strip_draw.h"
#include "song/knobs.h"

namespace fn::ui {
using namespace strip;

namespace {
constexpr float kIn = 2;                      // the rows stand this far in from the channel's edge (as in console.cpp)
constexpr float kPad = 4, kHeadH = 16, kDialRow = 44, kDial = 26, kAddH = 14, kSendRow = 38;
constexpr SkColor kOpenBg = 0xff20242c, kOpenLine = 0xff2f3440;
constexpr float kSweep = 270, kFrom = 135;    // a dial's travel, from lower left over the top to lower right
}  // namespace

// ============================================================================================ which channel is open

void MixerPanel::openSection(int track, int sec, int fx) {
  song::Song* S = song();
  const std::string id = S && track >= 0 && track < (int)S->tracks.size() ? S->tracks[track].id : std::string();
  const bool same = !id.empty() && id == fOpenId && sec == fOpenSec && (sec != kSecFx || fx < 0 || fx == fOpenFxAt);
  if (id != fOpenId || sec != fOpenSec) openScroll = 0;  // another effect of the opened channel: the box stays where it is
  if (id.empty() || sec == kSecNone || same || (view() != MixerOpts::kConsole && !stageView())) {
    fOpenId.clear();
    fOpenSec = 0;
    fOpenFxAt = fOpenAt = -1;
  } else {
    fOpenId = id;
    fOpenSec = sec;
    fOpenFxAt = fx;
    fOpenAt = track;
    openReveal = true;
    if (sec == kSecFx && window()) fOpenedT = now();
  }
  placeAll();
  fitWidth();  // the window follows the wider channel
  if (fOpenAt >= 0) showStrips(fOpenAt, fOpenAt);
}

void MixerPanel::openLater(int track, int sec, int fx) {
  fOpenWant.track = track;
  fOpenWant.sec = sec;
  fOpenWant.fx = fx;
  wakeAt(now());
}

bool MixerPanel::clashMarked() const {
  if (!opts.clashMarks || opts.meters) return false;
  if (focusView()) return !fPane->picRect().isEmpty();
  for (const MixerStrip* s : fStrips) if (s && !s->hidden() && !s->picRect().isEmpty()) return true;
  return false;
}

std::string MixerPanel::rivalName(int track) const {
  song::Song* S = song();
  if (!S || track < 0 || track >= (int)S->tracks.size()) return {};
  if (opts.number) return std::to_string(track + 1);
  std::string n = S->tracks[track].name;
  if (n.size() > 6) {  // the first letters of its name, cut between two letters
    size_t k = 6;
    while (k > 0 && (n[k] & 0xC0) == 0x80) --k;
    n.resize(k);
  }
  return n;
}

// ============================================================================================ where its parts are

// the knobs each effect shows: its first three, in the order the device has them
void MixerStrip::gatherOpen() {
  fOpenFx.clear();
  song::Song* S = fP->song();
  const song::Track* t = trk();
  if (!S || !t) return;
  fOpenFx.resize(t->fx.size());
  const std::string pre = "f:" + t->id + ":";
  for (const song::Knob& k : song::knobsOf(S->shown().get("tracks"), fTrack)) {
    if (k.kind != song::Knob::Fx || k.pid.compare(0, pre.size(), pre) != 0) continue;
    const size_t end = k.pid.find(':', pre.size());
    if (end == std::string::npos) continue;
    const std::string fid = k.pid.substr(pre.size(), end - pre.size());
    for (size_t j = 0; j < t->fx.size(); ++j) {
      if (t->fx[j].id != fid) continue;
      if (fOpenFx[j].pids.size() < 3) { fOpenFx[j].pids.push_back(k.pid); fOpenFx[j].names.push_back(k.label); }
      break;
    }
  }
}

// The effects' box from y down: the instrument, then every effect's name row; `dialed` of them show their dials (the
// clicked one first), and "+ effect" at its foot. Every effect is there: when they are higher than fOpenBoxMax lets the box
// be, the rows scroll inside it (MixerPanel::openScroll) and "+ effect" stays. Returns its bottom.
float MixerStrip::layOpenFx(float y, int dialed, bool apply) {
  const float x0 = kIn + kPad, w = fW - 2 * (kIn + kPad), top = y;
  SkRect inst = SkRect::MakeEmpty();
  y = 0;  // the rows, from the list's own top
  if (!fInst.empty()) { inst = SkRect::MakeXYWH(x0, y, w, kHeadH); y += kHeadH + 2; }
  const int n = (int)fOpenFx.size(), first = fP->openFx();
  std::vector<bool> shows(n, false);
  int left = dialed;
  if (first >= 0 && first < n && left > 0 && !fOpenFx[first].pids.empty()) { shows[first] = true; --left; }
  for (int i = 0; i < n && left > 0; ++i) if (!shows[i] && !fOpenFx[i].pids.empty()) { shows[i] = true; --left; }
  float from = 0, to = 0;  // the clicked effect's rows
  for (int i = 0; i < n; ++i) {
    const SkRect head = SkRect::MakeXYWH(x0, y, w, kHeadH);
    if (i == first) from = y;
    y += kHeadH + 1;
    std::vector<SkRect> dials;
    if (shows[i]) {
      const float cw = w / 3;
      for (size_t k = 0; k < fOpenFx[i].pids.size(); ++k) dials.push_back(SkRect::MakeXYWH(x0 + k * cw, y, cw, kDialRow - 2));
      y += kDialRow;
    }
    if (i == first) to = y;
    if (apply) { fOpenFx[i].head = head; fOpenFx[i].dials = std::move(dials); }
  }
  const float all = y, rest = 2 * kPad + kAddH;  // what the box needs besides the rows
  if (!apply) return top + all + rest;
  const float room = std::min(all, std::max(kHeadH, fOpenBoxMax - rest));
  fOpenY = top;
  fOpenDialed = dialed;
  fOpenAll = all;
  fOpenList = SkRect::MakeXYWH(kIn, top + kPad, fW - 2 * kIn, room);
  fOpenAdd = SkRect::MakeXYWH(x0, fOpenList.bottom(), w, kAddH);
  fMore = SkRect::MakeLTRB(kIn, top, fW - kIn, fOpenAdd.bottom() + kPad);
  float& at = fP->openScroll;
  if (std::exchange(fP->openReveal, false) && to > from) at = std::min(from, std::max(at, to - room));
  at = std::clamp(at, 0.f, openScrollMax());
  const float dy = fOpenList.top() - at;
  fOpenInst = inst.isEmpty() ? inst : inst.makeOffset(0, dy);
  for (OpenFx& f : fOpenFx) {
    f.head.offset(0, dy);
    for (SkRect& r : f.dials) r.offset(0, dy);
  }
  return fMore.bottom();
}

float MixerStrip::openScroll() const { return fOpenList.isEmpty() ? 0 : fP->openScroll; }

// The wheel over the opened effects (or their box is too low for them): the rows move, nothing else of the channel is laid out.
bool MixerStrip::scrollOpen(float dy) {
  if (fOpenList.isEmpty() || openScrollMax() <= 0) return false;
  if (fDrag == More) return true;  // a dial is in the hand
  const float was = fP->openScroll, to = std::clamp(was - dy, 0.f, openScrollMax());
  if (to == was) return true;  // at an end: the wheel does not start to move the channels instead
  fP->openScroll = to;
  layOpenFx(fOpenY, fOpenDialed, true);
  placeSigns();
  relayout();
  invalidate(fMore);
  return true;
}

float MixerStrip::openFxHeight(int dialed) { return layOpenFx(0, dialed, false); }
float MixerStrip::openSendsHeight(int rows) const { return 2 * kPad + rows * kSendRow + kAddH + 2; }

float MixerStrip::placeOpen(float y, int n) {
  if (fOpen == MixerPanel::kSecFx) return layOpenFx(y, n, true);
  const float x0 = kIn + kPad, w = fW - 2 * (kIn + kPad), top = y;  // the sends
  y += kPad;
  fOpenSends.clear();
  for (int i = 0; i < n; ++i) { fOpenSends.push_back(SkRect::MakeXYWH(x0, y, w, kSendRow - 2)); y += kSendRow; }
  fOpenAdd = SkRect::MakeXYWH(x0, y, w, kAddH);
  y += kAddH + 2 + kPad;
  fSendRows = n;
  fMore = SkRect::MakeLTRB(kIn, top, fW - kIn, y);
  return y;
}

SkRect MixerStrip::headRect(int fx) const { return fx >= 0 && fx < (int)fOpenFx.size() ? fOpenFx[fx].head : SkRect::MakeEmpty(); }
SkRect MixerStrip::dialRect(int fx, int k) const {
  return fx >= 0 && fx < (int)fOpenFx.size() && k >= 0 && k < (int)fOpenFx[fx].dials.size() ? fOpenFx[fx].dials[k] : SkRect::MakeEmpty();
}
int MixerStrip::dialsOf(int fx) const { return fx >= 0 && fx < (int)fOpenFx.size() ? (int)fOpenFx[fx].dials.size() : 0; }
std::string MixerStrip::dialId(int fx, int k) const {
  return fx >= 0 && fx < (int)fOpenFx.size() && k >= 0 && k < (int)fOpenFx[fx].pids.size() ? fOpenFx[fx].pids[k] : std::string();
}
SkRect MixerStrip::sendDialRect(int i) const {
  if (fOpen != MixerPanel::kSecSends || i < 0 || i >= (int)fOpenSends.size()) return SkRect::MakeEmpty();
  const SkRect r = fOpenSends[i];
  return SkRect::MakeXYWH(r.left(), r.top(), 34, r.height());
}
static SkRect sendPreRect(const SkRect& row) { return SkRect::MakeLTRB(row.right() - 42, row.bottom() - 16, row.right(), row.bottom() - 2); }

MixerStrip::MoreAt MixerStrip::moreAt(SkPoint p) const {
  auto in = [&](const SkRect& r) { return !r.isEmpty() && r.contains(p.x(), p.y()); };
  if (fMore.isEmpty() || !in(fMore)) return {};
  if (fOpen == MixerPanel::kSecFx) {
    if (in(fOpenAdd)) return {MoreAt::AddFx, -1, -1};
    if (!in(fOpenList)) return {};
    if (in(fOpenInst)) return {MoreAt::Inst, -1, -1};
    for (int i = 0; i < (int)fOpenFx.size(); ++i) {
      if (in(fOpenFx[i].head)) return {p.x() < fOpenFx[i].head.left() + 12 ? MoreAt::Dot : MoreAt::Head, i, -1};
      for (int k = 0; k < (int)fOpenFx[i].dials.size(); ++k) if (in(fOpenFx[i].dials[k])) return {MoreAt::Dial, i, k};
    }
    return {};
  }
  for (int i = 0; i < (int)fOpenSends.size(); ++i) {
    if (!in(fOpenSends[i])) continue;
    if (in(sendPreRect(fOpenSends[i]))) return {MoreAt::SendPre, i, -1};
    return {in(sendDialRect(i)) ? MoreAt::SendDial : MoreAt::Head, i, -1};
  }
  if (in(fOpenAdd)) return {MoreAt::AddSend, -1, -1};
  return {};
}

// ============================================================================================ drawing

// The standard dial of the dial system, cap and pointer (docs/native-ui/controls.md): the same drawing as ui::Dial, whose
// box is 30 units wide.
void strip::capDial(SkCanvas* c, const Theme& th, SkPoint mid, float size, double v, float from, float to, float zero, SkColor col, SkColor pointer, bool half) {
  const float k = size / 30, w = std::max(1.4f, 1.8f * k), r = 12.6f * k, cap = 9.6f * k;
  const SkRect ring = SkRect::MakeLTRB(mid.x() - r, mid.y() - r, mid.x() + r, mid.y() + r);
  const SkColor track = mix(th.mut, th.line, 0.25f), face = mix(th.btnTop, th.btnBot, 0.5f);
  auto line = [](SkColor q, float lw) { SkPaint p = strokeP(q, lw); p.setStrokeCap(SkPaint::kRound_Cap); return p; };
  c->drawArc(ring, from, to - from, false, line(track, w));
  const float at = from + (to - from) * (float)std::clamp(v, 0.0, 1.0), z = from + (to - from) * zero;
  if (std::fabs(at - z) > 0.5f) c->drawArc(ring, std::min(at, z), std::fabs(at - z), false, line(col, w));
  if (half) {
    SkPathBuilder p;
    p.addArc(SkRect::MakeLTRB(mid.x() - cap, mid.y() - cap, mid.x() + cap, mid.y() + cap), from, to - from).close();
    const SkPath q = p.detach();
    c->drawPath(q, fillP(face));
    c->drawPath(q, strokeP(track, 1));
  } else {
    c->drawCircle(mid, cap, fillP(face));
    c->drawCircle(mid, cap, strokeP(track, 1));
  }
  const float a = at * 3.14159265f / 180;
  c->drawLine(mid.x() + std::cos(a) * 4 * k, mid.y() + std::sin(a) * 4 * k, mid.x() + std::cos(a) * 8.5f * k, mid.y() + std::sin(a) * 8.5f * k, line(pointer, w));
}

void MixerStrip::drawDial(SkCanvas* c, const Ctx& x, const SkRect& cell, float size, double n, const std::string& label, SkColor col, bool held) const {
  capDial(c, x.th, {cell.centerX(), cell.top() + size / 2}, size, n, kFrom, kFrom + kSweep, 0, col, held ? pageC(SK_ColorWHITE) : inkC());
  if (!label.empty()) drawTxt(c, x, label, cell.centerX(), cell.top() + size + 10, 9, held ? inkC() : labC(), cell.width() - 2, true, held);
}

void MixerStrip::paintOpen(SkCanvas* c, const Ctx& x) {
  if (fMore.isEmpty()) return;
  const Theme& th = x.th;
  song::Song* S = fP->song();
  const song::Track* t = trk();
  if (!S || !t) return;
  const SkColor lab = labC(), mut = pageC(0xff8a8e9b), ink = inkC();
  c->drawRRect(SkRRect::MakeRectXY(fMore, corner(6, kBoxR), corner(6, kBoxR)), fillP(pageC(kOpenBg)));
  c->drawRRect(SkRRect::MakeRectXY(fMore.makeInset(.5f, .5f), corner(5.5f, kBoxR), corner(5.5f, kBoxR)), strokeP(pageC(kOpenLine)));
  ArrangeScreen* A = fP->screen();
  if (fOpen == MixerPanel::kSecFx) {
    const bool scrolls = openScrollMax() > 0;
    SkAutoCanvasRestore back(c, true);
    if (scrolls) c->clipRect(fOpenList);
    if (!fOpenInst.isEmpty()) {
      c->drawRRect(SkRRect::MakeRectXY(fOpenInst, corner(4, kCtlR), corner(4, kCtlR)), fillP(shownCol(t->color)));
      const float l = (0.299f * SkColorGetR(shownCol(t->color)) + 0.587f * SkColorGetG(shownCol(t->color)) + 0.114f * SkColorGetB(shownCol(t->color))) / 255;
      drawTxt(c, x, fxShortName(fInst), fOpenInst.left() + 6, fOpenInst.centerY() + 3.6f, 10, l < 0.28f ? 0xffeceef2 : kKeyInk, fOpenInst.width() - 9, false, false, true);
    }
    for (int i = 0; i < (int)fOpenFx.size() && i < (int)t->fx.size(); ++i) {
      const song::Fx& f = t->fx[i];
      const SkRect h = fOpenFx[i].head;
      if (scrolls && (h.top() > fOpenList.bottom() || h.bottom() + kDialRow < fOpenList.top())) continue;
      const FxInfo* info = fxInfo(f.type);
      c->drawCircle(h.left() + 6, h.centerY(), 2.2f, fillP(f.on ? th.ok : th.dis));
      drawTxt(c, x, info ? std::string(info->name) : f.type, h.left() + 13, h.centerY() + 3.8f, 10.5f, f.on ? ink : lab, h.width() - 13 - 22, false, false, true);
      if (const LiveEq* q = liveEq(i)) drawLiveEq(c, SkRect::MakeXYWH(h.right() - 18, h.centerY() - 4, 15, 8), *q, f.on);  // a Pro EQ whose bands react: its real curve, live
      else glyph(c, f.type, SkRect::MakeXYWH(h.right() - 18, h.centerY() - 4, 15, 8), withAlpha(mut, f.on ? 1.f : 0.5f));
      for (int k = 0; k < (int)fOpenFx[i].dials.size(); ++k) {
        const bool held = fDrag == More && fDialFx == i && fDialK == k;
        const std::string& pid = fOpenFx[i].pids[k];
        const double n = held ? fDialN : std::max(0.0, A->knobNow(pid));
        std::string label = fOpenFx[i].names[k];
        if (held) {  // in the hand it says where it stands
          const song::Knob kn = song::findKnob(song::knobTracks(S->shown(), pid), pid);
          if (kn) label = kn.text(n);
        }
        drawDial(c, x, fOpenFx[i].dials[k], kDial, n, label, f.on ? th.accent : mut, held);
      }
    }
    back.restore();
    if (scrolls) {  // where the view stands among all of them
      const float len = std::max(12.f, fOpenList.height() * fOpenList.height() / fOpenAll), at = fOpenList.top() + (fOpenList.height() - len) * openScroll() / openScrollMax();
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(fMore.right() - 3.5f, at, 2, len), 1, 1), fillP(withAlpha(mut, 0.7f)));
    }
    drawTxt(c, x, "+ effect \xC2\xB7 drag to reorder", fOpenAdd.left() + 4, fOpenAdd.centerY() + 3.4f, 9, lab, fOpenAdd.width() - 6);
    return;
  }
  // the sends
  const std::vector<int> rets = returnsFor(S, fTrack);
  for (int i = 0; i < (int)fOpenSends.size() && i < (int)rets.size(); ++i) {
    const song::Track& R = S->tracks[rets[i]];
    const SkRect r = fOpenSends[i];
    const bool held = fDrag == Send && fDragIndex == i;
    const double lv = sendShown(i, R.id);
    const bool pre = sendPre(*t, R.id);
    drawDial(c, x, SkRect::MakeXYWH(r.left() + 2, r.top() + 3, 30, 30), 30, lv, "", shownCol(R.color), held);
    drawTxt(c, x, R.name, r.left() + 38, r.top() + 12, 10.5f, lv > 0 ? ink : lab, r.width() - 40, false, false, true);
    drawTxt(c, x, lv > 0 ? std::to_string((int)std::lround(lv * 100)) + "%" : "off", r.left() + 38, r.top() + 26, 9.5f, lv > 0 ? ink : lab, 34, false, true);
    const SkRect pr = sendPreRect(r);
    c->drawRRect(SkRRect::MakeRectXY(pr, corner(4, kCtlR), corner(4, kCtlR)), fillP(pre ? th.accentFill : pageC(kRow)));
    drawTxt(c, x, pre ? "Before" : "After", pr.centerX(), pr.centerY() + 3.2f, 9, pre ? th.onAccent : lab, pr.width() - 4, true);
  }
  drawTxt(c, x, "+ send to a new return", fOpenAdd.left() + 4, fOpenAdd.centerY() + 3.4f, 9, lab, fOpenAdd.width() - 6);
}

// Peak, Average, Range and Comp beside the level, from the values as shown (they are drawn again only when one changes)
void MixerStrip::paintOpenReads(SkCanvas* c, const Ctx& x) {
  const SkColor lab = labC(), ink = inkC();
  const int rows = (int)std::lround(fOpenReads.height() / 15);
  auto row = [&](int i, const char* name, const std::string& v) {
    if (i >= rows) return;
    const float y = fOpenReads.top() + i * 15 + 11;
    const float vw = txtW(x, v, 9.5f, false, true);
    drawFit(c, x, name, fOpenReads.left(), y, 9, 8, lab, fOpenReads.width() - vw - 3);
    drawTxt(c, x, v, fOpenReads.right() - vw, y, 9.5f, ink, 99, false, true);
  };
  auto db = [](float v) { char b[24]; if (v < -90) return std::string("-"); std::snprintf(b, sizeof b, "%.1f", v); return std::string(b); };
  row(0, "Peak", db(fOpenPk));
  row(1, "Average", db(fOpenAvg));
  char b[24];
  std::snprintf(b, sizeof b, "%.0f dB", fOpenRange);
  row(2, "Range", fOpenAvg < -90 && fOpenRange <= 0 ? std::string("-") : std::string(b));
  if (fOpenComp > 0.05f) { std::snprintf(b, sizeof b, "-%.1f dB", fOpenComp); row(3, "Comp", b); }
}

// from the channel's meter: the average and how far it moved lately, and four times a second the numbers
void MixerStrip::openReads(const song::Meter& m) {
  song::Song* S = fP->song();
  const song::Track* t = trk();
  if (!S || !t) return;
  const double tn = now(), dt = fOpenMT < 0 ? 0.05 : std::clamp(tn - fOpenMT, 0.0, 0.3);
  fOpenMT = tn;
  if (m.rms < 0) fOpenPow *= 0.5;  // not measured: it only falls
  else fOpenPow += (double(m.rms) * m.rms - fOpenPow) * (1 - std::exp(-dt / 0.3));
  const float avg = fOpenPow > 1e-10 ? (float)(10 * std::log10(fOpenPow)) : -99.f;
  if (avg > -60) {  // the loudest and the quietest it was lately: each end comes back by 1.5 dB a second
    fOpenHi = std::max(avg, fOpenHi - 1.5f * (float)dt);
    fOpenLo = std::min(avg, fOpenLo + 1.5f * (float)dt);
  }
  if (tn - fOpenT < 0.25) return;
  fOpenT = tn;
  const float pkLin = fP->peakOf(t->id);
  const float pk = pkLin > 1e-6f ? std::round(200 * std::log10(pkLin)) / 10 : -99.f;
  const float av = avg < -90 ? -99.f : std::round(avg * 10) / 10, range = fOpenHi > fOpenLo ? std::round(fOpenHi - fOpenLo) : 0.f;
  float comp = 0;
  for (const song::Fx& f : t->fx) if (f.on) comp += fP->screen()->reduction(f.id);
  comp = std::round(comp * 10) / 10;
  if (pk == fOpenPk && av == fOpenAvg && range == fOpenRange && comp == fOpenComp) return;
  fOpenPk = pk;
  fOpenAvg = av;
  fOpenRange = range;
  fOpenComp = comp;
  invalidate(fOpenReads);
}

// ============================================================================================ its controls

// A press inside the opened section's box. Dials turn up and down (Shift = fine); an effect's name row works like its
// tile: the dot switches it, a drag moves it, a click on the opened effect's name closes the channel again.
bool MixerStrip::moreDown(const PointerEvent& e, SkPoint p) {
  song::Song* S = fP->song();
  const song::Track* t = trk();
  if (!S || !t) return true;
  const MoreAt m = moreAt(p);
  const SkRect wr = winRect();
  const SkPoint at{wr.left() + p.x(), wr.top() + p.y()};
  MixerPanel* P = fP;
  const int tr = fTrack;
  const bool fxAt = (m.kind == MoreAt::Head || m.kind == MoreAt::Dot || m.kind == MoreAt::Dial) && fOpen == MixerPanel::kSecFx && m.index < (int)t->fx.size();
  if (e.button == 1) {
    if (fxAt) fxMenu(m.index, at);
    else if (m.kind == MoreAt::AddFx) P->openAddEffect(tr, at);
    else if (!P->isSelected(tr)) { P->selectOnly(tr); P->screen()->trackMenu(tr, at); }
    else P->screen()->trackMenu(tr, at);
    return true;
  }
  switch (m.kind) {
    case MoreAt::Inst:
      if (!P->isSelected(tr)) P->selectOnly(tr);
      if (e.clicks >= 2 && P->goDevice) P->goDevice(tr, "");
      return true;
    case MoreAt::Dot:
      if ((e.mods & kAlt) && P->screen()->onFair) { P->screen()->onFair(tr, t->fx[m.index].id); return true; }
      S->setFxOn(tr, m.index, !t->fx[m.index].on);
      P->commit(true);
      return true;
    case MoreAt::Head:
      if (fOpen == MixerPanel::kSecSends) { P->openLater(tr, MixerPanel::kSecSends); return true; }  // a send's name: closed again
      if (!P->isSelected(tr)) P->selectOnly(tr);
      if (e.clicks >= 2 && P->goDevice) { P->goDevice(tr, t->fx[m.index].id); return true; }
      fDrag = FxSlot;  // like its tile: a drag moves it, a click opens it (or closes the channel when it is the opened one)
      fDragIndex = m.index;
      fDownAt = p;
      fCabling = false;
      return true;
    case MoreAt::Dial: {
      fDialPid = dialId(m.index, m.dial);
      if (fDialPid.empty()) return true;
      if (e.clicks >= 2 && P->goDevice) { fDialPid.clear(); P->goDevice(tr, t->fx[m.index].id); return true; }
      fDrag = More;
      fDialFx = m.index;
      fDialK = m.dial;
      fDialN = fStartV = (float)std::max(0.0, P->screen()->knobNow(fDialPid));
      fGrab = p.y();
      P->screen()->noteKnob(fDialPid);
      P->screen()->holdKnob(fDialPid, true);
      invalidate(fMore);
      return true;
    }
    case MoreAt::AddFx: P->openAddEffect(tr, at); return true;
    case MoreAt::SendDial: {
      const std::vector<int> rets = returnsFor(S, tr);
      if (m.index >= (int)rets.size()) return true;
      fDrag = Send;
      fSendDial = true;
      fDragIndex = m.index;
      fStartV = (float)sendLevel(*t, S->tracks[rets[m.index]].id);
      fLiveSend = fStartV;
      P->linkStart(e.mods & kPrimary ? -1 : tr, S->tracks[rets[m.index]].id);
      fGrab = p.y();
      return true;
    }
    case MoreAt::SendPre: {
      const std::vector<int> rets = returnsFor(S, tr);
      if (m.index < (int)rets.size()) {
        const std::string rid = S->tracks[rets[m.index]].id;
        S->setSendPre(tr, rid, !sendPre(*t, rid));
        P->commit(true);
      }
      return true;
    }
    case MoreAt::AddSend: P->lastLayer = openMenu(*window(), P->newReturnItems(tr), at); return true;
    default: return true;
  }
}

// the effect dial in the hand: every step is heard, the song follows once a frame, the whole turn is one undo step
void MixerStrip::dialMove(const PointerEvent& e, SkPoint p) {
  if (fDialPid.empty()) return;
  fDialN = std::clamp(fStartV + (fGrab - p.y()) / 140.0 * ((e.mods & kShift) ? 0.1 : 1.0), 0.0, 1.0);
  MixerPanel* P = fP;
  P->holdStrips = true;  // a lane may start or go off: keep this strip alive
  P->screen()->turnKnob(fDialPid, fDialN);
  P->holdStrips = false;
  invalidate(fMore);
}

void MixerStrip::dialUp() {
  const std::string pid = std::exchange(fDialPid, std::string());
  fDialFx = fDialK = -1;
  if (pid.empty()) return;
  MixerPanel* P = fP;
  P->holdStrips = true;  // the end of the turn reports a changed song
  P->screen()->holdKnob(pid, false);
  P->holdStrips = false;
  P->valuesChanged();
}

}  // namespace fn::ui
