// The Mixer's Level meters view (Ilja, 22 Dec 2026): every channel in view at once, its name, a big meter with a dB scale,
// the highest peak over it, the average level and the volume under it; the Master adds the loudness of the mix.
// The bars are the strip's own MeterView, drawn in the window's one meter pass. The numbers change at most four times a
// second and redraw only their own boxes, so the view costs less than the faders with their pictures.
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"
#include "include/core/SkRRect.h"
#include "mixer/strip_draw.h"

namespace fn::ui {
using namespace strip;

namespace {
constexpr float kPeakH = 19, kRowH = 14, kTallRow = 21;  // the peak box; a number with its name beside it, or under it
constexpr float kScaleW = 20;                            // room for the dB numbers left of the bars
constexpr float kReadsW = 92;                            // the Master's read-outs beside its meter
constexpr int kMarks[] = {6, 0, -6, -12, -18, -24, -36, -48, -60};

std::string levelText(float v) { return v <= 1.1e-3f ? "–" : peakText(v); }  // under the bottom of the scale = nothing
float markY(const SkRect& r, float db) { return std::round(r.bottom() - (db + 60) / 66 * r.height()) + 0.5f; }
}  // namespace

void MixerStrip::placeLevels() {
  const float W = fW, h = fH, pad = W < 50 ? 3 : 5;
  const MixerOpts& o = fP->opts;
  const bool wideMaster = master() && W >= 150;
  // the same top and bottom on every channel and the Master, so the bars can be compared
  const float top = fName.bottom() + 3;
  float bottom = h - (o.buttons ? 25 : 5);
  if (master() && o.buttons && fP->toggleCheck) {  // Mono, Dim, L/R where the channels have M and S
    const float w3 = (W - 2 * pad - 6) / 3;
    fMonoR = SkRect::MakeXYWH(pad, h - 21, w3, 16);
    fDimR = SkRect::MakeXYWH(pad + w3 + 3, h - 21, w3, 16);
    fSwapR = SkRect::MakeXYWH(pad + 2 * (w3 + 3), h - 21, w3, 16);
  }
  if (o.impact && bottom - top > 150) {  // the performance impact, over the buttons
    fImpact = SkRect::MakeLTRB(pad, bottom - kImpactH, W - pad, bottom);
    bottom = fImpact.top() - 4;
  }
  float left = pad;
  if (wideMaster) {
    fReads = SkRect::MakeLTRB(pad, top, pad + kReadsW, bottom);
    left = fReads.right() + 5;
  }
  const float room = bottom - top;
  const bool beside = W >= 84;  // the names of the numbers fit beside them (the Master's bars follow the channels)
  const bool tall = master() ? !fP->strips().empty() && fP->levelsNameRows() > 0 && fP->strips()[0]->stripW() < 84 : !beside;
  const float row = tall ? kTallRow : kRowH;
  if (room > kPeakH + 2 * row + 70) {
    fNum = SkRect::MakeLTRB(left, bottom - row, W - pad, bottom);
    fAvg = SkRect::MakeLTRB(left, fNum.top() - row, W - pad, fNum.top());
    bottom = fAvg.top() - 3;
  }
  fPeak = SkRect::MakeLTRB(left, top, W - pad, top + std::min(kPeakH, std::max(0.f, room)));
  const bool scale = o.scale && W - pad - left >= 52;
  const float red = 7;  // the gain reduction bar has its place on every channel, so all bars are as wide
  fFader = SkRect::MakeLTRB(left + (scale ? kScaleW : 0), fPeak.bottom() + 3, W - pad - red, std::max(fPeak.bottom() + 4, bottom));
  placeAt(fMeter, fFader.makeInset(2, 2));
}

// the name beside the number, or on a thin channel on the rows under it: whole words, a little smaller before it is cut
void MixerStrip::paintName(SkCanvas* c, const Ctx& x, const std::string& name, float nx, float room, SkColor ink) {
  float y = fName.top() + 11.5f;
  int rows = (int)std::lround((fName.height() - 16) / 12);
  if (rows == 0 || txtW(x, name, 11, true) <= room) { drawTxt(c, x, name, nx, y, 11, ink, room, false, false, true); return; }
  const float W = fName.width();
  std::string rest = name;
  for (; rows > 0 && !rest.empty(); --rows) {
    y += 12;
    std::string line = rest;
    if (rows > 1) {  // as many whole words as fit, at least one
      size_t cut = rest.find(' ');
      for (size_t i = cut; i != std::string::npos && txtW(x, rest.substr(0, i), 10.5f, true) <= W; i = rest.find(' ', i + 1)) cut = i;
      if (cut != std::string::npos && txtW(x, rest, 10.5f, true) > W) line = rest.substr(0, cut);
    }
    rest = line.size() < rest.size() ? rest.substr(line.size() + 1) : "";
    float size = 10.5f;
    while (size > 8.5f && txtW(x, line, size, true) > W) size -= 0.5f;
    drawTxt(c, x, line, fName.left(), y, size, ink, W, false, false, true);
  }
}

SkRect MixerStrip::readRow(int i) const {
  if (fReads.isEmpty()) return SkRect::MakeEmpty();
  constexpr float kBig = 54, kH = 29;
  const float y = fReads.top() + kBig + i * kH;
  return y + kH - 3 > fReads.bottom() ? SkRect::MakeEmpty() : SkRect::MakeXYWH(fReads.left(), y, fReads.width(), kH - 3);
}

void MixerStrip::levelNumbers(const song::Meter& m) {
  const double t = now();
  if (m.rms >= 0) {  // while the song plays; what was measured stays after a stop, to be read
    const double k = fAvgT < 0 || t - fAvgT > 1 ? 1 : 1 - std::exp(-(t - fAvgT) / 0.8);
    fAvgPow += (double(m.rms) * m.rms - fAvgPow) * k;
    fAvgT = t;
    if (master()) { fLufsI = m.lufsI; fLra = m.lra; }
  }
  if (t >= fNumT && t - fNumT < 0.25) return;
  fNumT = t;
  const float avg = (float)std::sqrt(std::max(0., fAvgPow));
  if (levelText(avg) != levelText(fAvgShown)) { ++readsDrawn; invalidate(fAvg); }
  fAvgShown = avg;
  if (!fReads.isEmpty()) { ++readsDrawn; invalidate(fReads); }
}

void MixerStrip::paintLevels(SkCanvas* c, const Ctx& x, Lit& lit) {
  const Theme& th = x.th;
  const song::Track* t = trk();
  const bool heard = !t || fP->audible(fTrack);
  auto box = [&](const SkRect& r, SkColor well = pageC(kWellBlack)) {
    c->drawRRect(SkRRect::MakeRectXY(r, corner(3, kCtlR), corner(3, kCtlR)), fillP(well));
    lit.screen(r, corner(3, kCtlR));
  };
  // the highest peak: amber close to 0 dB, a red box over it
  if (fPeak.height() > 12) {
    const float pk = fP->peakOf(t ? t->id : "@master");
    const bool over = pk > 1;
    box(fPeak);
    if (over) c->drawRRect(SkRRect::MakeRectXY(fPeak, corner(3, kCtlR), corner(3, kCtlR)), fillP(0xffd93636));
    drawTxt(c, x, levelText(pk), fPeak.centerX(), fPeak.centerY() + 4.5f, fW < 60 ? 11 : 13,
            over ? SK_ColorWHITE : pk > 0.891f ? th.warn : heard ? th.ink : th.lab, fPeak.width() - 2, true, true, true);
  }
  // the bars' well and its scale
  box(fFader, th.light ? th.display : pageC(kWellBlack));  // the bars stand on a dark screen in every theme
  const SkRect bars = fFader.makeInset(2, 2);
  if (bars.height() > 40 && fFader.left() - fPeak.left() >= kScaleW - 1) {
    float last = -99;
    for (int db : kMarks) {
      const float y = markY(bars, (float)db);
      if (y - last < 11) continue;  // a short meter names fewer of them
      last = y;
      const std::string s = db > 0 ? "+" + std::to_string(db) : std::to_string(db);
      drawTxt(c, x, s, fFader.left() - 3 - txtW(x, s, 9, false, true), std::min(y + 3.2f, bars.bottom()), 9, db == 0 ? th.ink : th.lab, 99, false, true);
    }
  }
  // the numbers under it
  auto number = [&](const SkRect& r, const char* name, const std::string& v, SkColor col) {
    if (r.isEmpty()) return;
    if (r.height() > kRowH + 1) {
      drawTxt(c, x, v, r.centerX(), r.top() + 10, 10, col, r.width(), true, true);
      drawFit(c, x, name, r.centerX(), r.top() + 18.5f, 9, 8, th.lab, r.width(), true);
    } else {
      const float w = txtW(x, v, 10, false, true);
      drawTxt(c, x, name, r.left() + 1, r.centerY() + 3.5f, 9.5f, th.lab, r.width() - w - 5);
      drawTxt(c, x, v, r.right() - 1 - w, r.centerY() + 3.5f, 10, col, w + 1, false, true);
    }
  };
  const bool full = txtW(x, "Average", fAvg.height() > kRowH + 1 ? 9 : 9.5f) + (fAvg.height() > kRowH + 1 ? 0 : 36) <= fAvg.width();
  number(fAvg, full ? "Average" : "Avg", levelText(fAvgShown), heard ? th.ink : th.lab);
  number(fNum, "Volume", dbText(gain()), fDrag == Fader ? th.accent : th.lab);
  if (t && !fMute.isEmpty()) {
    flatBtn(lit, c, x, fMute, "M", t->mute, th.warn, SK_ColorBLACK);
    flatBtn(lit, c, x, fSolo, "S", t->solo, ui::kSoloBlue, SK_ColorWHITE);
    if (!fArm.isEmpty()) {
      const bool on = fP->screen()->armed(t->id);
      flatBtn(lit, c, x, fArm, "", on, 0xffef4b4b, SK_ColorWHITE);
      c->drawCircle(fArm.centerX(), fArm.centerY(), 3.2f, fillP(on ? SK_ColorWHITE : 0xffc2484c));
    }
  }
  if (!fMonoR.isEmpty() && fP->checkOn) {
    flatBtn(lit, c, x, fMonoR, "Mono", fP->checkOn(Mono), th.warn, SK_ColorBLACK);
    flatBtn(lit, c, x, fDimR, "Dim", fP->checkOn(Dim), th.warn, SK_ColorBLACK);
    flatBtn(lit, c, x, fSwapR, "L/R", fP->checkOn(Swap), th.warn, SK_ColorBLACK);
  }
  if (fReads.isEmpty()) return;
  // the Master: how loud the mix is
  box(fReads);
  const LoudTarget& T = targetOf(fP->opts);
  const float px = fReads.left() + 6, rx = fReads.right() - 6, bw = rx - px;
  drawTxt(c, x, loudNumber(fLufsS), px, fReads.top() + 26, 22, th.ink, bw, false, false, true);
  drawTxt(c, x, "LUFS now", px, fReads.top() + 40, 9.5f, th.lab, bw);
  auto line = [&](Read i, const std::string& name, const std::string& v, SkColor col) {
    const SkRect r = readRow(i);
    if (r.isEmpty()) return;
    c->drawLine(px, r.top() - 1.5f, rx, r.top() - 1.5f, strokeP(withAlpha(th.mut, 0.22f)));
    drawTxt(c, x, name, px, r.top() + 10, 9, th.lab, bw);
    drawTxt(c, x, v, px, r.top() + 22, 11, col, bw, false, true);
  };
  const float tp = fTpMax > 1e-5f ? 20 * std::log10(fTpMax) : -99;
  const bool song = fLufsI > -69, some = fLufsS > -69 || song;
  char b[24];
  std::snprintf(b, sizeof b, "%.1f LU", fLra);
  line(ReadSong, "Whole song", song ? loudNumber(fLufsI) + " LUFS" : "–", th.ink);
  line(ReadRange, "Range", song ? b : "–", th.ink);
  line(ReadTrue, "True peak", signedText(tp, tp > -90) + (tp > -90 ? " dB" : ""), tp > T.dbtp ? 0xffff6b6b : tp > T.dbtp - 1 ? th.warn : th.ink);
  const float d = (song ? fLufsI : fLufsS) - T.lufs;
  std::snprintf(b, sizeof b, "Target %g", T.lufs);
  line(ReadTarget, b, signedText(d, some) + (some ? " LU" : ""), !some ? th.mut : std::fabs(d) <= 1 ? th.ok : d > 3 ? 0xffff6b6b : d > 1 ? th.warn : th.ink);
  const bool on = std::max(fL, fR) > 1e-3f;  // +1 = left and right are the same, below 0 cancels in mono
  line(ReadStereo, "Left/right match", on ? signedText(fCorr, true, 2) : "–", on && fCorr < 0 ? 0xffff6b6b : on ? th.ink : th.mut);
}

// thin lines at the scale's marks, over the bars; a channel that is not heard is dimmed
void MixerStrip::paintLevelsOver(SkCanvas* c, const Ctx& x) {
  const SkRect r = fFader.makeInset(2, 2);
  if (r.height() > 40) {
    SkPoint pts[2 * std::size(kMarks)];
    size_t n = 0;
    for (int db : kMarks) {
      if (db == 0 || db == 6 || db == -60) continue;
      const float y = markY(r, (float)db);
      pts[n++] = {r.left(), y};
      pts[n++] = {r.right(), y};
    }
    SkPaint p = strokeP(x.th.light ? 0x40000000 : 0x59000000);
    p.setAntiAlias(false);
    c->drawPoints(SkCanvas::kLines_PointMode, SkSpan<const SkPoint>(pts, n), p);
    const float y = markY(r, 0);
    c->drawLine(r.left(), y, r.right(), y, strokeP(0x8cffffff));
  }
  if (trk() && !fP->audible(fTrack)) c->drawRect(r, fillP(withAlpha(x.th.light ? x.th.display : pageC(kWellBlack), 0.6f)));
}

}  // namespace fn::ui
