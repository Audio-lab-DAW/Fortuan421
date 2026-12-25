// Fortuan Native: a channel as one row (Ilja's pick of 25 Dec 2026: the Focus view shows every channel as a row, the Master
// last, and the panel for the picked one stands under them, mixer/focus.cpp). Left to right: a group's arrow, the name,
// M S and record, stereo and pan, the level with its fader lying down, the volume, the highest peak, the effects, where
// it goes. A narrow Mixer leaves out parts from the right end; the panel still has them.
//
// The same rules as in the Console: one view paints the row, and the level, the turn-down bar and the live signs are child
// views drawn by the window's one meter pass. Nothing here owns a timer (docs/perf/cpu-rules.md).
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"
#include "core/ui/materials.h"
#include "core/ui/widgets.h"
#include "devices/catalog.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"
#include "mixer/fader_looks.h"
#include "mixer/mixer.h"
#include "mixer/strip_draw.h"

namespace fn::ui {
using namespace strip;

namespace {
constexpr float kH = MixerPanel::kRowH, kPart = 18, kTop = (kH - 1 - kPart) / 2;  // a part's height, over the row's line
constexpr float kBand = 8;  // the level
constexpr SkColor kArmed = 0xffef4b4b, kArmDot = 0xffc2484c;  // colour: record is red in every theme
constexpr SkColor kClipped = 0xffff3b3b;                       // colour: and so is a sound that clipped

// a device's whole name: there is room for it here
std::string fullName(const std::string& type, bool inst) {
  const dev::DeviceDef* d = dev::Catalog::get().find(type, inst);
  return d && !d->name.empty() ? d->name : fxShortName(type);
}

// the columns of a Mixer that is W wide (0 wide = that one is left out)
struct Cols {
  SkRect name, buttons, pan, level, volume, peak, cpu, fx, out;
  Cols(float W, bool impact) {
    auto part = [](float x, float w) { return w > 0 ? SkRect::MakeXYWH(x, kTop, w, kPart) : SkRect::MakeEmpty(); };
    const float nameW = std::clamp(W * 0.115f, 78.f, 132.f), panW = W >= 560 ? 78 : 0, peakW = W >= 480 ? 34 : 0, outW = W >= 940 ? 108 : 0, cpuW = impact && W >= 480 ? 64 : 0;
    float x = 18;
    name = part(x, nameW);
    x += nameW + 8;
    buttons = part(x, 76);
    x += 76 + 8;
    pan = part(x, panW);
    x += panW ? panW + 12 : 0;
    float rest = W - 8 - x - 8 - 38 - (peakW ? peakW + 4 : 0) - (outW ? outW + 8 : 0) - (cpuW ? cpuW + 8 : 0);
    const float lvW = rest >= 280 ? std::clamp(rest * 0.42f, 150.f, 260.f) : std::max(40.f, rest);
    level = part(x, lvW);
    x += lvW + 8;
    volume = part(x, 38);
    x += 38;
    peak = part(x, peakW);
    x += peakW ? peakW + 4 : 0;
    if (cpuW) { cpu = SkRect::MakeXYWH(x + 6, 1, cpuW, kImpactH); x += cpuW + 8; }
    rest -= lvW;
    fx = part(x + 6, rest >= 100 ? rest - 6 : 0);
    out = part(W - 8 - outW, outW);
  }
};
}  // namespace

void MixerStrip::placeRow() {
  song::Song* S = fP->song();
  const song::Track* t = trk();
  const Cols k(fW, opt().impact);
  fImpact = k.cpu;
  fName = k.name;
  if (t && t->kind == "group") fFold = SkRect::MakeLTRB(3, 0, 18, kH);
  float x = k.buttons.left();
  auto button = [&](float w) { const SkRect r = SkRect::MakeXYWH(x, kTop, w, kPart); x += w + 2; return r; };
  if (master()) {
    fMonoR = button(32);
    fDimR = button(23);
    fSwapR = button(19);
    fLoud = k.pan;
  } else {
    fMute = button(24);
    fSolo = button(24);
    if (t && t->kind != "group" && t->kind != "return") fArm = button(24);
    fPan = k.pan;
  }
  fNum = k.volume;
  fPeak = k.peak;
  fOut = master() ? SkRect::MakeEmpty() : k.out;
  // the level lies down, silence at the left, on the fader's own scale
  fFader = k.level;
  const float mid = fFader.centerY();
  fCol = SkRect::MakeLTRB(fFader.left(), mid - kBand / 2, fFader.right(), mid + kBand / 2);
  fMid = mid;
  fMeter->across = true;
  fMeter->setLook(kBand / 2, 0, 0, MeterView::Column);
  fMeter->setColumn(master() ? pageC(kMasterKey) : t ? shownCol(t->color) : 0xffffffff, 0, faderPos(1.0));
  placeAt(fMeter, fCol);
  // what the channel's effects take away: an orange bar over the level, from its right end
  const std::vector<song::Fx>* fx = !S ? nullptr : master() ? &S->masterFx : t ? &t->fx : nullptr;
  bool red = false;
  if (fx && opt().reduction) for (const song::Fx& f : *fx) red |= fP->screen()->signKind(f.id) == song::Sign::Down;
  fRed->bare = fRed->across = true;
  fRed->setHidden(!red);
  if (red) placeAt(fRed, SkRect::MakeLTRB(fFader.right() - fFader.width() * 0.42f, fCol.top() - 5, fFader.right(), fCol.top() - 2));
  // the effects one after the other, as many as fit
  if (!fx || k.fx.isEmpty()) return;
  x = k.fx.left();
  auto chip = [&](const std::string& name, bool pic) {
    const float w = std::min(126.f, std::ceil(Slider::nameRoom(name) * 0.95f) + (pic ? 38 : 20));
    if (x + w > k.fx.right()) return SkRect::MakeEmpty();
    const SkRect r = SkRect::MakeXYWH(x, kTop, w, kPart);
    x += w + 4;
    return r;
  };
  if (!fInst.empty()) fOpenInst = chip(fullName(fInst, true), false);
  for (const song::Fx& f : *fx) {
    const SkRect r = chip(fullName(f.type, false), true);
    if (r.isEmpty()) break;
    fChips.push_back(r);
  }
  if (fChips.size() == fx->size()) { if (x + 56 <= k.fx.right()) fOpenAdd = SkRect::MakeXYWH(x, kTop, 56, kPart); }
  else fOpenAdd = SkRect::MakeLTRB(std::min(x, k.fx.right() - 20), kTop, k.fx.right(), kTop + kPart);  // how many more there are: a click lists them
}

void MixerStrip::paintRow(SkCanvas* c, const Ctx& x, Lit& lit) {
  const Theme& th = x.th;
  song::Song* S = fP->song();
  const song::Track* t = trk();
  const SkRect b = bounds();
  const SkColor col = master() ? pageC(kMasterKey) : t ? shownCol(t->color) : th.accent, lab = labC(), ink = inkC();
  const bool sel = selected();
  if (sel) c->drawRect(b, fillP(th.flat ? pageC(0xff2a2e37) : withAlpha(col, 0.1f)));
  c->drawRect(SkRect::MakeLTRB(fName.left(), b.bottom() - 1, b.right() - 8, b.bottom()), fillP(channelLine()));
  if (t && S) {  // the colour of its group, down the left side of its rows
    const int g = t->kind == "group" ? fTrack : t->grp.empty() ? -1 : S->trackIndex(t->grp);
    if (g >= 0) c->drawRect(SkRect::MakeLTRB(0, 0, 2, b.bottom()), fillP(shownCol(S->tracks[(size_t)g].color)));
    if (!fFold.isEmpty()) tri(c, 10, b.centerY() - .5f, 3.2f, !t->fold, lab);
  }
  const bool armed = t && !fArm.isEmpty() && fP->screen()->armed(t->id);
  if (t) {
    if (t->mute) lit.lamp(fMute, th.warn);
    if (t->solo) lit.lamp(fSolo, ui::kSoloBlue);
    if (armed) lit.lamp(fArm, kArmed);
  }
  const bool checks = !fMonoR.isEmpty() && fP->checkOn;
  const bool mono = checks && fP->checkOn(Mono), dim = checks && fP->checkOn(Dim), swap = checks && fP->checkOn(Swap);
  if (mono) lit.lamp(fMonoR, th.warn);
  if (dim) lit.lamp(fDimR, th.warn);
  if (swap) lit.lamp(fSwapR, th.warn);
  lit.ready();
  lit.halo(b, 0.5f);
  paintKey(c, x, sel);
  if (t) {
    calmBtn(lit, c, x, fMute, "M", t->mute, th.warn, SK_ColorBLACK, sel);
    calmBtn(lit, c, x, fSolo, "S", t->solo, ui::kSoloBlue, SK_ColorWHITE, sel);
    if (!fArm.isEmpty()) {
      calmBtn(lit, c, x, fArm, "", armed, kArmed, SK_ColorWHITE, sel);
      c->drawCircle(fArm.centerX(), fArm.centerY(), 3.2f, fillP(armed ? SK_ColorWHITE : kArmDot));
    }
  }
  if (checks) {
    calmBtn(lit, c, x, fMonoR, "Mono", mono, th.warn, SK_ColorBLACK, sel);
    calmBtn(lit, c, x, fDimR, "Dim", dim, th.warn, SK_ColorBLACK, sel);
    calmBtn(lit, c, x, fSwapR, "L/R", swap, th.warn, SK_ColorBLACK, sel);
  }
  if (!fLoud.isEmpty()) {  // the Master's loudness, to the tenth it is drawn again for (MixerStrip::meter)
    char a[16] = "-";
    if (fLufsS > -69) std::snprintf(a, sizeof a, "%.1f", fLufsS);
    drawTxt(c, x, a, fLoud.left(), fLoud.centerY() + 4.4f, 13, ink, fLoud.width(), false, true, true);
    drawTxt(c, x, "LUFS", fLoud.left() + txtW(x, a, 13, true, true) + 5, fLoud.centerY() + 4.4f, 9, lab, 40);
  }
  // the scale, then the well the level stands in
  for (double db : {6., 0., -12., -24., -40.}) {
    const float px = std::round(fFader.left() + faderPos(std::pow(10, db / 20)) * fFader.width());
    c->drawRect(SkRect::MakeLTRB(px - 0.5f, 0, px + 0.5f, b.bottom()), fillP(pageC(db == 0 ? 0xff43474f : 0xff2b2e37)));
  }
  c->drawRect(fCol, fillP(pageC(kWell)));
  const std::string v = dbText(gain());
  drawTxt(c, x, v, fNum.right() - 3 - txtW(x, v, 10, false, true), fNum.centerY() + 3.6f, 10, ink, fNum.width(), false, true);
  if (!fPeak.isEmpty()) {
    const float pk = fP->peakOf(master() ? "@master" : t ? t->id : "");
    const std::string p = peakText(pk);
    drawTxt(c, x, p, fPeak.right() - 2 - txtW(x, p, 9, false, true), fPeak.centerY() + 3.4f, 9, pk > 1 ? th.rec : lab, fPeak.width(), false, true);
  }
  // the instrument and the effects
  if (!fOpenInst.isEmpty()) {
    c->drawRect(fOpenInst, fillP(pageC(kRow)));
    c->drawRect(SkRect::MakeXYWH(fOpenInst.left() + 5, fOpenInst.centerY() - 3, 6, 6), fillP(col));
    drawTxt(c, x, fullName(fInst, true), fOpenInst.left() + 15, fOpenInst.centerY() + 3.6f, 10, ink, fOpenInst.width() - 17);
  }
  const std::vector<song::Fx>* fx = master() ? (S ? &S->masterFx : nullptr) : t ? &t->fx : nullptr;
  for (size_t i = 0; fx && i < fChips.size() && i < fx->size(); ++i) {
    const SkRect r = fChips[i];
    if (c->quickReject(r)) continue;
    const song::Fx& f = (*fx)[i];
    c->drawRect(r, fillP(pageC(kRow)));
    c->drawCircle(r.left() + 6, r.centerY(), 2, fillP(f.on ? th.ok : th.dis));
    drawTxt(c, x, fullName(f.type, false), r.left() + 12, r.centerY() + 3.6f, 10, f.on ? ink : lab, r.width() - 33);
    const SkRect g = SkRect::MakeXYWH(r.right() - 20, r.centerY() - 4, 15, 8);
    if (const LiveEq* q = liveEq((int)i)) drawLiveEq(c, g, *q, f.on);
    else glyph(c, f.type, g, withAlpha(pageC(0xff8a8e9b), f.on ? 1.f : 0.5f));
  }
  const int more = fx ? (int)fx->size() - (int)fChips.size() : 0;
  if (!fOpenAdd.isEmpty() && more > 0) drawTxt(c, x, "+" + std::to_string(more), fOpenAdd.left() + 2, fOpenAdd.centerY() + 3.6f, 10, lab, fOpenAdd.width());
  else if (!fOpenAdd.isEmpty() && (sel || hovered())) drawTxt(c, x, "+ effect", fOpenAdd.left() + 4, fOpenAdd.centerY() + 3.6f, 10, lab, fOpenAdd.width() - 4);
  if (!fOut.isEmpty()) paintOut(c, x);
  if (!fImpact.isEmpty()) paintImpact(c, x);
}

void MixerStrip::paintRowOver(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  if (fP->focused(fTrack)) c->drawRect(bounds().makeInset(1, 1), strokeP(th.accent, 2));
  const SkRect cap = capRect();
  const SkColor ink = fDrag == Fader || th.light || (selected() && !master()) ? th.accent : pageC(0xfff2f3f7);
  c->drawRect(SkRect::MakeLTRB(cap.centerX() - 1.5f, cap.top(), cap.centerX() + 1.5f, cap.bottom()), fillP(ink));
  if (!fPan.isEmpty()) paintPan(c, x);
  if (fFlashT > 0) c->drawRect(bounds().makeInset(1, 1), strokeP(calmFlash ? withAlpha(kClipped, 0.5f) : kClipped, 2));  // it clipped
}

// the names over the columns
void MixerPanel::paintRowHead(SkCanvas* c, const Ctx& x) const {
  const Cols k(focusWidth(), opts.impact);
  const SkRect a = fArea->frame().makeOffset(fBody->frame().left(), fBody->frame().top());
  const float y = a.top() - 6;
  if (c->quickReject(SkRect::MakeLTRB(a.left(), a.top() - kRowHead, a.right(), a.top()))) return;
  // a plain box, as the rows have it: the layout check takes only a box as hiding what lies under the window
  if (!glassBody) c->drawRect(SkRect::MakeLTRB(a.left(), a.top() - kRowHead, a.right(), a.top()), fillP(pageC(kSlate)));
  const SkColor lab = labC();
  auto head = [&](const SkRect& r, const char* s, bool right = false) {
    if (r.isEmpty()) return;
    drawTxt(c, x, s, a.left() + (right ? r.right() - 3 - txtW(x, s, 9.5f) : r.left()), y, 9.5f, lab, 200);
  };
  head(k.name, "Channel");
  head(k.pan, "Stereo and pan");
  head(k.volume, "Volume", true);
  head(k.peak, "Peak", true);
  head(k.cpu, "CPU");
  head(k.fx, "Effects");
  head(k.out, "Goes to");
  struct Tick { double db; const char* t; };
  for (Tick q : {Tick{6, "+6"}, Tick{0, "0"}, Tick{-12, "-12"}, Tick{-24, "-24"}, Tick{-40, "-40"}}) {
    if (k.level.width() < 175 && (q.db == -24 || q.db == 6)) continue;
    drawTxt(c, x, q.t, a.left() + k.level.left() + faderPos(std::pow(10, q.db / 20)) * k.level.width(), y, 8.5f, lab, 40, true);
  }
}

// The panel under the rows takes what they leave, at least its own height; a low Mixer keeps three rows in sight.
float MixerPanel::focusHeight(float bodyH) const {
  int n = 1;  // the Master
  for (const MixerStrip* s : fStrips) n += !s->hidden();
  const float all = bodyH + kRowRest, least = std::clamp(all * 0.46f, 130.f, 236.f);
  const float h = std::min(std::clamp(all - n * kRowH, least, std::max(least, 330.f)), all - 3 * kRowH);
  return std::max(24.f, all - std::floor((all - h) / kRowH + 0.01f) * kRowH);  // whole rows over it, none cut in half
}

void MixerPanel::rowInSight(int track) {
  int at = 0;
  for (const MixerStrip* s : fStrips) {
    if (s->track() == track) break;
    at += !s->hidden();
  }
  const float y = at * kRowH, room = fBodyH + kRowRest - focusHeight(fBodyH);
  float& off = fArea->scrollOff.fY;
  if (y + off < 0) off = -y;
  else if (y + kRowH + off > room) off = room - y - kRowH;
  clampScroll();
  fArea->invalidate();
}

}  // namespace fn::ui
