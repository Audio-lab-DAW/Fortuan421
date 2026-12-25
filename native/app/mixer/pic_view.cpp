// Fortuan Native: the Mixer's pictures drawn from a look at the sound (pic_view.h): Tone, Clash, Punch, Ride, Spectrum
// and the eight stereo pictures. Sizes and colours are those of the design Ilja picked (23 Dec 2026).
#include "mixer/pic_view.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <utility>

#include "core/safe_text.h"
#include "core/text.h"
#include "core/ui/materials.h"
#include "core/ui/theme.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkImage.h"
#include "include/core/SkPath.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkSurface.h"
#include "include/effects/SkDashPathEffect.h"
#include "include/effects/SkGradientShader.h"

namespace fn::ui {
namespace {
constexpr float kPi = 3.14159265f;
constexpr SkColor kLow = 0xffff8a6a, kMid = 0xffe2bf63, kHigh = 0xff7fd6c2;  // the three parts of the sound
constexpr SkColor kBad = 0xffff4b6a, kOut = 0xffff5a6e, kBandLine = 0xff292d36, kGrid = 0xff808aa0, kOk = 0xff3ecf8e;
constexpr float kRideBand = 3, kRideSpan = 12;  // Ride: the band is 3 dB to each side of the average; the picture shows 12 dB to each side
constexpr int kMid0 = (PicView::kPlaces - 1) / 2, kSide = kMid0 / 2;  // the middle place, and how far one side alone is from it

struct ScopeInfo { const char *id, *name, *tip; };
constexpr ScopeInfo kScopeInfo[PicView::kScopes] = {
    {"dots", "Dots", "Every moment is a dot. Up is the middle, the sides are left and right. Red dots are out of phase"},
    {"outline", "Outline", "The same picture as one calm shape"},
    {"rays", "Rays", "A ray for each direction: its length is how loud it is there"},
    {"cross", "Cross", "The classic scope. A thin upright line is mono, a round cloud is wide, a flat one is trouble in mono"},
    {"bar", "Bar", "The simplest: the mark is where it sits, the bar is how wide it is. Under it: in phase or not"},
    {"curve", "Curve", "How much sound there is at each place from left to right. Outside the two marks it is out of phase"},
    {"time", "Over time", "The curve as a moving strip, so you see a sound travel"},
    {"pitch", "By pitch", "Low notes left, high notes right. The taller the shape, the wider that pitch is. Lows should stay thin"}};

float scaled(float v) { return v > 1e-5f ? std::clamp((20 * std::log10(v) + 54) / 54, 0.f, 1.f) : 0; }
float dbOf(float v) { return v > 1e-5f ? 20 * std::log10(v) : -100; }
SkPaint fill(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
SkPaint pen(SkColor c, float w = 1) {
  SkPaint p = fill(c);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(w);
  p.setStrokeJoin(SkPaint::kRound_Join);
  return p;
}
// a value takes its target; true = it crossed a step of the size eps, so there is something new to see (the value
// itself always moves on, or a slow fall would never arrive)
bool follow(float& v, float to, float eps = 0.006f) {
  const bool moved = std::lround(v / eps) != std::lround(to / eps) || (to <= 0) != (v <= 0);
  v = to;
  return moved;
}
// a place -2..2 (-1 = left only, 1 = right only, beyond = out of phase) across a width: the outer parts take a sixth each
float across(float p) {
  const float q = std::fabs(p) <= 1 ? std::fabs(p) : 1 + (std::fabs(p) - 1) * 0.5f;
  return 0.5f + std::copysign(q / 3, p);
}
float placeOf(int i) { return (float)(i - kMid0) / kSide; }
}  // namespace

const char* PicView::scopeId(int s) { return kScopeInfo[std::clamp(s, 0, kScopes - 1)].id; }
const char* PicView::scopeName(int s) { return kScopeInfo[std::clamp(s, 0, kScopes - 1)].name; }
const char* PicView::scopeTip(int s) { return kScopeInfo[std::clamp(s, 0, kScopes - 1)].tip; }
int PicView::scopeOf(const std::string& id) {
  for (int i = 0; i < kScopes; ++i) if (id == kScopeInfo[i].id) return i;
  return Cross;
}

PicView::PicView() { outset = 0; }
PicView::~PicView() = default;

void PicView::set(Kind k, const Look& l) {
  if (k == fKind && l == fLook) return;
  const bool other = k != fKind || l.scope != fLook.scope;
  fKind = k;
  fLook = l;
  if (other) {  // what was gathered belongs to the picture before
    fDots.clear();
    fRows.clear();
    std::fill(std::begin(fPlace), std::end(fPlace), 0.f);
    std::fill(std::begin(fPitchLv), std::end(fPitchLv), 0.f);
    if (k != fKindWas) {  // another picture: nothing of an earlier one shows through
      std::fill(std::begin(fBand), std::end(fBand), 0.f);
      std::fill(std::begin(fBandTo), std::end(fBandTo), 0.f);
      for (int i = 0; i < 3; ++i) fTone[i] = fToneTo[i] = 0;
      fBody = fHit = 0;
      fRide.clear();
      fRidePow = fRideT = 0;
      fKindWas = k;
    }
  }
  invalidate();
}

void PicView::setRival(const Rival& r) {
  if (r == fRival) return;
  fRival = r;
  if (fKind == Clash) invalidate();
}

void PicView::push(float l, float r, float rms, const std::vector<int8_t>& sc) {
  const float pk = std::max(l, r);
  if (pk <= 0) {  // silence: what is there falls and comes to rest (a meter that keeps saying "nothing" keeps nothing awake)
    if (fMoving) { fL = fR = 0; fRms = -1; }
    return;
  }
  fL = l;
  fR = r;
  fRms = rms;
  // (a line without frames, as the levels have while they fall after a stop, is no new look: the last one stays)
  if (fKind != Punch && fKind != Ride && !sc.empty() && sc != fScope) { fScope = sc; fNew = true; }
  fFed = true;
  if (!fMoving && window()) { fMoving = true; fLast = now(); animate(); }
}

bool PicView::tick(double t) {
  if (!MixerRate::due(window(), t, fLast)) return true;  // as often as the Mixer's levels
  const float dt = (float)std::clamp(t - fLast, 0.0, 0.05);
  fLast = t;
  // when the sound last came, on this clock (a push may come seconds after the window's last frame: its time is the next tick's)
  if (std::exchange(fFed, false)) fPushed = t;
  const bool quiet = t - fPushed > 0.4;
  if (quiet) { fL = fR = 0; fRms = -1; }
  fDirty = false;
  step(dt);
  if (fDirty) invalidate();
  if (fL > 0 || fR > 0 || !quiet) return true;
  bool rest = true;
  if (fKind == Stereo) rest = fLook.scope == Dots || fLook.scope == Cross ? fDots.empty() : fLv < .004f;
  else if (fKind == Spectrum) { for (float v : fBand) rest = rest && v < .004f; }
  else if (fKind == Tone || fKind == Clash) rest = fTone[0] < .004f && fTone[1] < .004f && fTone[2] < .004f;
  else if (fKind == Punch) rest = fBody < 1e-4f && fHit < 1e-4f;
  // (Ride keeps its line: it shows where the level went)
  if (rest) { fMoving = false; return false; }
  return true;
}

float PicView::punchDb() const { return fBody > 1e-4f && fHit > fBody ? 20 * std::log10(fHit / fBody) : 0; }

int PicView::rideOut() const {
  double sum = 0;
  int n = 0, out = 0;
  for (float v : fRide) if (v > -90) { sum += v; ++n; }
  if (!n) return 0;
  const float mean = (float)(sum / n);
  for (float v : fRide) out += v > -90 && std::fabs(v - mean) > kRideBand;
  return out;
}

void PicView::step(float dt) {
  const float pk = std::max(fL, fR);
  fT += dt;
  const float lvT = scaled(pk);
  const bool lvMoved = follow(fLv, lvT > fLv ? lvT : std::max(lvT, fLv - dt * 1.4f), 0.004f);
  auto fall = [dt](float v, float to) { return to > v ? to : std::max(to, v * std::pow(.03f, dt) - .001f); };
  if (fKind == Spectrum) {
    // (the same look again: what it measured holds)
    if (pk <= 0) std::fill(std::begin(fBandTo), std::end(fBandTo), 0.f);
    else if (fNew) picSpectrum(fScope, pk, fBandTo);
    for (int i = 0; i < kPicBands; ++i) fDirty |= follow(fBand[i], std::max(0.f, fall(fBand[i], fBandTo[i])));
  } else if (fKind == Tone || fKind == Clash) {
    if (pk <= 0) fToneTo[0] = fToneTo[1] = fToneTo[2] = 0;
    else if (fNew) picTone(fScope, pk, fToneTo);
    for (int i = 0; i < 3; ++i) fDirty |= follow(fTone[i], std::max(0.f, fall(fTone[i], fToneTo[i])));
    fDirty |= lvMoved;
  } else if (fKind == Punch) {
    // the body: the average, calmed to about half a second; the hit: the highest peak, held for half a second, then sinking
    const float to = pk <= 0 ? 0 : fRms >= 0 ? fRms : pk * 0.7f;  // (no average measured: the calmed peak stands for it)
    float body = fBody + (to - fBody) * (1 - std::exp(-dt / (to > fBody ? 0.25f : 0.5f)));
    if (body < 1e-4f && to <= 0) body = 0;
    float hit = fHit;
    if (pk >= hit) { hit = pk; fHitAt = fT; }
    else if (fT - fHitAt > 0.5) hit = std::max(pk, hit * std::pow(.3f, dt));
    hit = std::max(hit, body);
    if (hit < 1e-4f && pk <= 0) hit = 0;
    const bool a = follow(fBody, body, std::max(1e-5f, fBody * 0.01f)), b = follow(fHit, hit, std::max(1e-5f, fHit * 0.01f));
    fDirty |= a || b;
  } else if (fKind == Ride) {
    if (fRms >= 0 && (pk > 0 || fMoving)) {  // a point every 0.2 s: the average level of that time
      fRidePow += (double)fRms * fRms * dt;
      fRideT += dt;
      if (fRideT >= 0.2) {
        fRide.push_back(dbOf((float)std::sqrt(fRidePow / fRideT)) < -54 ? -100 : dbOf((float)std::sqrt(fRidePow / fRideT)));
        if ((int)fRide.size() > kRide) fRide.erase(fRide.begin());
        fRidePow = fRideT = 0;
        fDirty = true;
      }
    }
  } else stereoStep(pk);
  fNew = false;
}

void PicView::stereoStep(float pk) {
  const int sk = fLook.scope;
  const bool dotted = sk == Dots || sk == Cross;
  if (pk <= 0 || fScope.size() < 2) {  // the sound stopped: what is there goes away
    if (dotted) { if (!fDots.empty()) { fDots.pop_back(); fDirty = true; } }
    else if (fLv > 0 || fDirty) fDirty = true;
    return;
  }
  const float e = 0.35f;
  auto ease = [&] {  // phase, balance and width follow what the last look measured
    fCorr += (fCorrTo - fCorr) * e;
    fBal += (fBalTo - fBal) * e;
    fWide += (fWideTo - fWide) * e;
    fSpread += (fSpreadTo - fSpread) * e;
  };
  if (!fNew && !(dotted && fDots.empty())) {  // the same look again
    ease();
    fDirty |= (!dotted && sk != Time) || (fLook.phase && !fLook.inPan);
    return;
  }
  const size_t frames = fScope.size() / 2;
  double sl = 0, sr = 0, sc = 0, sm = 0, ss = 0;
  float hist[kPlaces] = {};
  std::vector<Dot> ds;
  const float k = std::sqrt(std::min(pk, 1.f));         // a quiet sound draws smaller, not too small
  const size_t every = fLook.inPan ? 8 : 4;             // 64 dots of the 256 frames, 32 in the pan screen
  for (size_t f = 0; f < frames; ++f) {
    const float L = fScope[2 * f] / 127.f, R = fScope[2 * f + 1] / 127.f;
    sl += L * L; sr += R * R; sc += L * R;
    float m = (L + R) / 2, s = (R - L) / 2;
    sm += m * m; ss += s * s;
    if (dotted) {
      if (f % every) continue;
      Dot d{0, 0, 0, std::fabs(s) > std::fabs(m)};
      if (sk == Dots) {  // up = the middle, 45 degrees = one side only, flatter = out of phase; the distance is the level, in dB
        if (m < 0) { m = -m; s = -s; }
        const float lev = std::hypot(m, s) * pk;
        if (lev < 1e-5f) continue;
        const float r = std::clamp((20 * std::log10(lev) + 48) / 48, 0.f, 1.f), a = std::atan2(s, m);
        d.x = std::sin(a) * r; d.y = std::cos(a) * r; d.v = std::min(1.f, lev * 1.98f);
      } else {  // the classic scope: across = the difference, up = what both sides share
        d.x = s * k; d.y = m * k;  // (left + right) / 2 and (right - left) / 2 never leave the diamond
        d.v = std::min(1.f, std::hypot(d.x, d.y));
      }
      ds.push_back(d);
    } else if (sk != Bar && sk != Pitch) {  // how much sound comes from each direction
      if (m < 0) { m = -m; s = -s; }
      const float e = m * m + s * s;
      if (e < 1e-6f) continue;
      const float a = std::atan2(s, m) / (kPi / 2);  // -1 .. 1
      hist[std::clamp((int)std::lround((a + 1) / 2 * (kPlaces - 1)), 0, kPlaces - 1)] += e;
    }
  }
  const float cc = sl * sr > 1e-9 ? (float)(sc / std::sqrt(sl * sr)) : 0;
  fCorrTo = cc;
  fBalTo = sl + sr > 1e-9 ? (float)((sr - sl) / (sr + sl)) : 0;
  fWideTo = std::clamp(1 - cc, 0.f, 2.f) / 2;
  fSpreadTo = sm + ss > 1e-9 ? (float)std::sqrt(ss / (sm + ss)) : 0;
  ease();
  fDirty = true;
  if (dotted) {
    const size_t keep = fLook.inPan ? 3 : fLook.trail ? 9 : 5;  // without trails a short afterglow: single pictures flicker
    if (fNew || fDots.empty()) fDots.insert(fDots.begin(), std::move(ds));
    else fDots.front() = std::move(ds);
    if (fDots.size() > keep) fDots.resize(keep);
    if (fLook.colors == PicScheme::Tri || fLook.colors == PicScheme::Bass) picSpectrum(fScope, pk, fBand);
    return;
  }
  if (sk == Pitch) {
    float lv[kPitches], wd[kPitches], ln[kPitches];
    picStereoBands(fScope, pk, kPitches, lv, wd, ln);
    for (int i = 0; i < kPitches; ++i) {
      fPitchLv[i] += (lv[i] - fPitchLv[i]) * (lv[i] > fPitchLv[i] ? 0.6f : 0.25f);
      fPitchWide[i] += (wd[i] - fPitchWide[i]) * 0.3f;
      fPitchLean[i] += (ln[i] - fPitchLean[i]) * 0.3f;
    }
    return;
  }
  if (sk == Bar) return;
  // a soft shape: each place takes some of its neighbours, the strongest place is 1
  for (int pass = 0; pass < 2; ++pass) {
    float prev = hist[0];
    for (int i = 0; i < kPlaces; ++i) {
      const float cur = hist[i], next = i + 1 < kPlaces ? hist[i + 1] : cur;
      hist[i] = (prev + 2 * cur + next) / 4;
      prev = cur;
    }
  }
  const float top = *std::max_element(std::begin(hist), std::end(hist));
  for (int i = 0; i < kPlaces; ++i) {
    const float to = top > 0 ? std::sqrt(hist[i] / top) : 0;
    fPlace[i] += (to - fPlace[i]) * (to > fPlace[i] ? 0.55f : 0.22f);
  }
  if (sk == Time) {
    fDirty = false;
    if (++fRowIn < 6) return;  // a row for every sixth look: about ten a second
    fRowIn = 0;
    std::vector<uint8_t> row(kPlaces);
    for (int i = 0; i < kPlaces; ++i) row[(size_t)i] = (uint8_t)std::lround(std::clamp(fPlace[i] * fLv, 0.f, 1.f) * 255);
    fRows.insert(fRows.begin(), std::move(row));
    if (fRows.size() > 48) fRows.resize(48);
    fDirty = true;
  }
}

SkColor PicView::ink(const Ctx& x, float v) const {
  const PicScheme s = fLook.colors;
  if (s == PicScheme::Default) return x.th.accent;
  return picColor(s, v, fLook.track, picThree(fBand));
}

void PicView::paint(SkCanvas* c, const Ctx& x) {
  ++frames;
  const SkRect b = bounds();
  c->save();
  c->clipRect(b);
  if (fKind == Stereo) paintStereo(c, x);
  else {
    if (!fLook.inPan) c->drawRect(b, fill(fLook.ground));
    if (fKind == Spectrum) paintSpectrum(c, x);
    else if (fKind == Punch) paintPunch(c, x);
    else if (fKind == Ride) paintRide(c, x);
    else paintTone(c, x);
  }
  c->restore();
}

// small words in a picture that is large enough for them
static void word(SkCanvas* c, const Ctx& x, const std::string& s, float px, float base, SkColor col, int align = -1, float size = 9, bool bold = false) {
  SkFont f = x.text.mono();
  f.setSize(size);
  if (bold) f.setEmbolden(true);
  const float w = align < 0 ? 0 : utf8::width(f, s);
  utf8::draw(c, s, px - (align == 0 ? w / 2 : align > 0 ? w : 0), base, f, fill(col));
}

// Every pitch from low to high, as one curve in the channel's colour.
void PicView::paintSpectrum(SkCanvas* c, const Ctx& x) {
  const float W = bounds().width(), H = bounds().height();
  const PicScheme s = fLook.colors;
  const bool own = s == PicScheme::Default || s == PicScheme::Track;
  SkPathBuilder line;
  SkPoint last{0, 0};
  for (int i = 0; i < kPicBands; ++i) {
    const SkPoint p{(float)i / (kPicBands - 1) * W, H - 1 - fBand[i] * (H - 3)};
    if (!i) line.moveTo(p);
    else line.quadTo(last, {(last.x() + p.x()) / 2, (last.y() + p.y()) / 2});
    last = p;
  }
  line.lineTo(last);
  const SkPath top = line.detach();
  SkPathBuilder area(top);
  area.lineTo(W, H).lineTo(0, H).close();
  SkPaint f = fill(withAlpha(fLook.track, 0.2f)), l = pen(fLook.track, 1);
  if (!own) {  // a colour scheme: its colours from low to high
    SkColor cs[7];
    for (int i = 0; i < 7; ++i) cs[i] = picPosColor(s, i / 6.f, 0.85f, fLook.track);
    const SkPoint pts[] = {{0, 0}, {W, 0}};
    l.setColor(SK_ColorWHITE);
    l.setShader(SkGradientShader::MakeLinear(pts, cs, nullptr, 7, SkTileMode::kClamp));
    f = l;
    f.setStyle(SkPaint::kFill_Style);
    f.setAlphaf(0.2f);
  }
  c->drawPath(area.detach(), f);
  c->drawPath(top, l);
  if (H >= 45) {
    const SkColor lab = pageC(0xffb9bcc8);
    word(c, x, "low", 2, 9, lab);
    word(c, x, "high", W - 2, 9, lab, 1);
  }
}

// Three bands, drawn as outlines: as tall as the low, the middle and the high part of the sound are loud. Clash adds the
// channel that sits in the same place: its bands as dashed lines, and red where both are strong.
void PicView::paintTone(SkCanvas* c, const Ctx& x) {
  const float W = bounds().width(), H0 = bounds().height();
  const bool big = H0 >= 45, clash = fKind == Clash && !fRival.name.empty() && fLv > 0.01f;  // (a silent channel fights nobody)
  const float H = H0 - (big ? 15 : 0), bw = (W - 4) / 3, room = H - 2;
  static constexpr SkColor cols[3] = {kLow, kMid, kHigh};
  const float a = 0.35f + 0.65f * fLv;
  for (int i = 0; i < 3; ++i) {
    const float bx = 1 + i * (bw + 1), h = std::max(1.f, room * fTone[i]);
    c->drawRect(SkRect::MakeXYWH(bx, H - 1 - h, bw, h), fill(withAlpha(cols[i], a * 0.14f)));
    if (h > 1.5f) c->drawRect(SkRect::MakeXYWH(bx + .5f, H - 1 - h + .5f, bw - 1, h - 1), pen(withAlpha(cols[i], a), 1));
    else c->drawRect(SkRect::MakeXYWH(bx, H - 2, bw, 1), fill(withAlpha(cols[i], a)));
    if (!clash) continue;
    const float oh = room * fRival.band[i], both = std::min(h, oh);
    if (oh > 1) {  // where the other channel stands in this band
      SkPaint d = pen(withAlpha(pageC(0xfff2f3f7), 0.55f), 1);
      const SkScalar iv[] = {2, 2};
      d.setPathEffect(SkDashPathEffect::Make(SkSpan<const SkScalar>(iv, 2), 0));
      c->drawLine(bx, H - 1 - oh, bx + bw, H - 1 - oh, d);
    }
    if (i == fRival.at && both > 2) {  // both are strong here: they fight
      const SkPaint r = fill(withAlpha(kBad, 0.85f));
      for (float y = H - 1 - both + 3; y < H - 1; y += 3) c->drawRect(SkRect::MakeXYWH(bx, y, bw, 1.4f), r);
      c->drawRect(SkRect::MakeXYWH(bx, H - 1 - both - 1.5f, bw, 1.5f), fill(withAlpha(kBad, 0.9f)));
    }
  }
  if (clash && fRival.at >= 0) word(c, x, (big ? "fights " : "") + fRival.name, W - 2, big ? 11 : 9, kBad, 1, big ? 10 : 9, true);
  if (big) {
    const char* names[3] = {"low", "middle", "high"};
    for (int i = 0; i < 3; ++i) word(c, x, names[i], 1 + i * (bw + 1) + bw / 2, H0 - 3, pageC(0xffb9bcc8), 0, 9);
  }
}

// How hard it hits against how loud it stays: the body from the left, the hit on top of it, the gap between them in dB.
void PicView::paintPunch(SkCanvas* c, const Ctx& x) {
  const float W = bounds().width(), H = bounds().height();
  const bool big = H >= 45;
  const float y = std::round(H * 0.28f), h = std::round(H * 0.44f), x0 = 2, w = W - 4;
  const float body = scaled(fBody), hit = std::max(body, scaled(fHit));
  const SkColor col = fLook.track;
  c->drawRect(SkRect::MakeXYWH(x0 + .5f, y + .5f, w - 1, h - 1), pen(pageC(kBandLine), 1));
  if (body > 0) {
    c->drawRect(SkRect::MakeXYWH(x0, y, w * body, h), fill(withAlpha(col, 0.3f)));
    c->drawRect(SkRect::MakeXYWH(x0 + .5f, y + .5f, std::max(1.f, w * body - 1), h - 1), pen(col, 1));
  }
  if (hit > body) c->drawRect(SkRect::MakeXYWH(x0 + w * body, y, w * (hit - body), h), fill(col));
  if (hit > 0) c->drawRect(SkRect::MakeXYWH(x0 + w * hit - 1, y - 2, 1.5f, h + 4), fill(pageC(0xfff2f3f7)));
  const int db = (int)std::lround(punchDb());
  if (hit > 0) word(c, x, std::to_string(db) + (big ? " dB punch" : ""), W - 2, big ? y - 4 : H - 1, db >= 6 ? pageC(0xfff2f3f7) : pageC(0xffb9bcc8), 1, big ? 11 : 9, true);
  if (big) {
    word(c, x, "body", x0, H - 3, pageC(0xffb9bcc8), -1, 9);
    word(c, x, "hit", x0 + w, H - 3, pageC(0xffb9bcc8), 1, 9);
  }
}

// The level over the last seconds and the band it should stay in (3 dB to each side of its average): red where it leaves it.
void PicView::paintRide(SkCanvas* c, const Ctx& x) {
  const float W = bounds().width(), H = bounds().height();
  const float half = H / 2 - 1, band = half * kRideBand / kRideSpan;
  c->drawRect(SkRect::MakeXYWH(0, H / 2 - band, W, 2 * band), fill(withAlpha(pageC(kBandLine), 0.7f)));
  double sum = 0;
  int n = 0;
  for (float v : fRide) if (v > -90) { sum += v; ++n; }
  if (n) {
    const float mean = (float)(sum / n);
    auto at = [&](int i) { return SkPoint{(float)i / (kRide - 1) * W, std::clamp(H / 2 - (fRide[(size_t)i] - mean) / kRideSpan * half, 1.f, H - 1)}; };
    SkPaint in = pen(fLook.track, 1.5f), out = pen(kBad, 1.5f);
    in.setStrokeCap(SkPaint::kRound_Cap);
    out.setStrokeCap(SkPaint::kRound_Cap);
    for (int i = 1; i < (int)fRide.size(); ++i) {
      if (fRide[(size_t)i] <= -90 || fRide[(size_t)i - 1] <= -90) continue;  // silence: the line breaks
      const SkPoint a = at(i - 1), b = at(i);
      c->drawLine(a, b, std::fabs(fRide[(size_t)i] - mean) > kRideBand ? out : in);
    }
  }
  if (H >= 45) word(c, x, "red: outside the band, ride the fader here", 2, H - 3, pageC(0xffb9bcc8), -1, 9);
}

// ---------------------------------------------------------------------------------------------------- the stereo pictures

// The still part of a stereo picture (ground, rings, lines, letters), drawn into the rectangle w x h at the canvas's origin.
// The shape follows the box: the half round ones are half an ellipse as wide and as high as the box (Ilja, 23 Dec 2026: the
// stereoscopes use all of their box), so left, right and one side only stay on the same lines as in a half circle.
void PicView::paintGround(SkCanvas* c, const Ctx& x, const Look& fLook, float w, float h) {
  const int sk = fLook.scope;
  const SkColor grid = withAlpha(pageC(kGrid), 0.34f), soft = withAlpha(x.th.ink, .14f), lab = pageC(0xffb9bcc8);
  const StereoBox g = boxOf(sk, w, h);
  if (!fLook.inPan) c->drawRect(SkRect::MakeWH(w, h), fill(fLook.ground));
  if (sk == Dots || sk == Outline || sk == Rays) {
    const SkRect o = SkRect::MakeLTRB(g.cx - g.rx, g.cy - g.ry, g.cx + g.rx, g.cy + g.ry);
    if (fLook.grid) {  // out of phase, and a ring every 12 dB
      c->drawArc(o, 180, 45, true, fill(fLook.plain ? 0x18b0b4be : 0x18ff4d6d));  // colour: grey in black and white
      c->drawArc(o, 315, 45, true, fill(fLook.plain ? 0x18b0b4be : 0x18ff4d6d));  // colour: grey in black and white
      for (int i : {1, 3}) c->drawArc(o.makeInset(g.rx * (1 - i / 4.f), g.ry * (1 - i / 4.f)), 180, 180, false, pen(soft));
    }
    const SkPaint p = pen(grid);
    c->drawArc(o, 180, 180, false, p);
    c->drawArc(o.makeInset(g.rx / 2, g.ry / 2), 180, 180, false, p);
    c->drawLine(g.cx - g.rx, g.cy, g.cx + g.rx, g.cy, p);
    const float d = .7071f;
    c->drawLine(g.cx, g.cy, g.cx - g.rx * d, g.cy - g.ry * d, p);
    c->drawLine(g.cx, g.cy, g.cx + g.rx * d, g.cy - g.ry * d, p);
    return;
  }
  if (sk == Cross) {
    const SkPaint p = pen(grid);
    SkPathBuilder q;
    q.moveTo(g.cx, g.cy - g.ry).lineTo(g.cx + g.rx, g.cy).lineTo(g.cx, g.cy + g.ry).lineTo(g.cx - g.rx, g.cy).close();
    c->drawPath(q.detach(), p);
    c->drawLine(g.cx, g.cy - g.ry, g.cx, g.cy + g.ry, p);
    c->drawLine(g.cx - g.rx, g.cy, g.cx + g.rx, g.cy, p);
    if (!fLook.grid || fLook.inPan || std::min(w, h) < 30) return;
    SkFont f = x.text.mono();
    f.setSize(9);
    utf8::draw(c, "L", 2, 9, f, fill(lab));
    utf8::draw(c, "R", w - 2 - utf8::width(f, "R"), 9, f, fill(lab));
    utf8::draw(c, "M", g.cx + 2, h - 3, f, fill(lab));
    return;
  }
  if (sk == Curve || sk == Time) {  // outside the two marks a sound is out of phase
    const float x0 = 2, ww = w - 4, l = x0 + ww * across(-1), r = x0 + ww * across(1);
    c->drawRect(SkRect::MakeLTRB(x0, 0, l, h), fill(fLook.plain ? 0x17b0b4be : 0x17ff5a6e));  // colour: grey in black and white
    c->drawRect(SkRect::MakeLTRB(r, 0, x0 + ww, h), fill(fLook.plain ? 0x17b0b4be : 0x17ff5a6e));  // colour: grey in black and white
    for (float q : {l, x0 + ww / 2, r}) c->drawLine(q, 0, q, h, pen(grid));
  }
}

PicView::StereoBox PicView::boxOf(int sk, float w, float h) {
  if (sk == Dots || sk == Outline || sk == Rays) return {w / 2, h - 1.5f, std::max(1.f, w / 2 - 2), std::max(1.f, h - 3.5f)};
  return {w / 2, h / 2, std::max(1.f, w / 2 - 2), std::max(1.f, h / 2 - 1)};
}

// Every channel shows the same ground, many times a second: it is drawn once per size and place within a pixel and then
// copied as one picture. The first look at a size is drawn directly (while a width is dragged, nothing is kept).
void PicView::drawGround(SkCanvas* c, const Ctx& x, const Look& fLook, float w, float h) {
  if (fLook.scope == Bar || fLook.scope == Pitch) { if (!fLook.inPan) c->drawRect(SkRect::MakeWH(w, h), fill(fLook.ground)); return; }
  const SkMatrix m = c->getLocalToDeviceAs3x3();
  const float k = m.getScaleX();
  if (!m.isScaleTranslate() || k <= 0 || m.getScaleY() != k) { paintGround(c, x, fLook, w, h); return; }
  struct Kept { sk_sp<SkImage> img; int seen = 0; };
  static std::map<std::array<float, 10>, Kept> kept;
  const float ox = std::floor(m.getTranslateX()), oy = std::floor(m.getTranslateY());
  const float qx = std::round((m.getTranslateX() - ox) * 8) / 8, qy = std::round((m.getTranslateY() - oy) * 8) / 8;
  auto col = [](SkColor a) { return (float)(a & 0xffffff); };  // 24 bits: exact in a float
  if (kept.size() > 64) kept.clear();
  const int group = fLook.scope == Cross ? 1 : fLook.scope == Curve || fLook.scope == Time ? 2 : 0;
  Kept& t = kept[{w, h, k, qx, qy, col(fLook.ground), col(x.th.ink), col(pageC(kGrid)), (float)(group * 4 + fLook.inPan * 2 + fLook.grid), (float)fLook.plain}];
  if (!t.img && ++t.seen > 1) {
    if (auto s = SkSurfaces::Raster(SkImageInfo::MakeN32Premul((int)std::ceil(w * k + qx) + 1, (int)std::ceil(h * k + qy) + 1, c->imageInfo().refColorSpace()))) {
      SkCanvas* q = s->getCanvas();
      q->clear(SK_ColorTRANSPARENT);
      q->translate(qx, qy);
      q->scale(k, k);
      paintGround(q, x, fLook, w, h);
      t.img = s->makeImageSnapshot();
    }
  }
  if (!t.img) { paintGround(c, x, fLook, w, h); return; }
  c->save();
  c->resetMatrix();
  c->drawImage(t.img, ox, oy);
  c->restore();
}

void PicView::paintStereo(SkCanvas* c, const Ctx& x) {
  const float W = bounds().width(), H = bounds().height();
  const int sk = fLook.scope;
  const bool inPan = fLook.inPan, big = !inPan && H >= 45, readout = fLook.phase && !inPan && sk != Bar;
  constexpr float kSideW = 38, kBelow = 36;  // the read-out's room beside or under the picture
  float w = W, h = H, rx = 0, ry = 0, rw = 0;
  if (readout) {
    if (H - W >= kBelow) { h = H - kBelow; rx = 2; ry = h + 2; rw = W - 4; }
    else {  // a flat picture: the picture on the left, the read-out on the right
      w = std::min(W, std::max(16.f, W - kSideW - 2));
      rx = w + 4; ry = std::max(0.f, (H - kBelow) / 2); rw = W - rx - 1;
    }
    c->drawRect(bounds(), fill(fLook.ground));
  }
  const SkColor blue = ink(x), lab = pageC(0xffb9bcc8), kOut = fLook.plain ? 0xff7c7f88 : fn::ui::kOut;
  const StereoBox g = stereoBox(w, h);
  c->save();
  c->clipRect(SkRect::MakeWH(w, h));
  drawGround(c, x, fLook, w, h);
  const float lv = fLv;
  auto polar = [&](float a, float r) { return SkPoint{g.cx + g.rx * r * std::sin(a), g.cy - g.ry * r * std::cos(a)}; };
  auto angle = [](int i) { return placeOf(i) * kPi / 4; };  // a place as a direction: straight up is the middle
  if (sk == Dots || sk == Cross) {
    const PicScheme s = fLook.colors;
    const PicBands b3 = picThree(fBand);
    constexpr int kSteps = 6;
    std::vector<SkPoint> pts[kSteps + 1];  // by loudness; the last holds the dots that are out of phase
    for (size_t i = fDots.size(); i-- > 0;) {
      for (auto& q : pts) q.clear();
      for (const Dot& d : fDots[i])
        pts[d.out ? kSteps : std::min(kSteps - 1, (int)(d.v * kSteps))].push_back({g.cx + std::clamp(d.x, -1.f, 1.f) * g.rx, g.cy - std::clamp(d.y, -1.f, 1.f) * g.ry});
      const float fade = .8f * std::pow(fLook.trail ? .72f : .55f, (float)i);
      for (int k = 0; k <= kSteps; ++k) {
        if (pts[k].empty()) continue;
        SkPaint p = fill(withAlpha(k == kSteps ? kOut : s == PicScheme::Default ? blue : picColor(s, (k + .5f) / kSteps, fLook.track, b3), fade));
        p.setStrokeWidth(inPan ? 1.2f : 1.5f);
        c->drawPoints(SkCanvas::kPoints_PointMode, {pts[k].data(), pts[k].size()}, p);
      }
    }
  } else if (sk == Outline) {
    if (lv > 0.01f) {
      SkPathBuilder q;
      q.moveTo(g.cx, g.cy);
      for (int i = 0; i < kPlaces; ++i) q.lineTo(polar(angle(i), std::min(1.f, lv * fPlace[i] * 1.05f)));
      q.close();
      const SkPath path = q.detach();
      c->drawPath(path, fill(withAlpha(blue, 0.26f)));
      c->drawPath(path, pen(blue, inPan ? 1.2f : 1.5f));
    }
  } else if (sk == Rays) {
    const int n = inPan ? 11 : big ? 31 : 21;
    SkPaint in = pen(blue, inPan ? 1.5f : 2), out = pen(kOut, inPan ? 1.5f : 2);
    for (int k = 0; k < n && lv > 0.01f; ++k) {
      const float at = (float)k / (n - 1) * (kPlaces - 1);
      const int i = (int)at;
      const float t = at - i, v = fPlace[i] * (1 - t) + fPlace[std::min(i + 1, kPlaces - 1)] * t, r = lv * v;
      if (r < 0.03f) continue;
      const float a = (at - kMid0) / kSide * kPi / 4;
      c->drawLine({g.cx, g.cy}, polar(a, std::min(1.f, r)), std::fabs(a) > kPi / 4 + 0.01f ? out : in);
    }
  } else if (sk == Bar) {
    const float x0 = 3, bw = W - 6, y = std::round(big ? H * .3f : H * .18f), bh = std::round(big ? H * .22f : H * .3f);
    const float px = x0 + bw * (.5f + std::clamp(fBal, -1.f, 1.f) * .5f), half = std::max(1.f, bw * .5f * std::clamp(fSpread * 1.1f, 0.f, 1.f) * (.5f + .5f * lv));
    c->drawRect(SkRect::MakeXYWH(x0, y, bw, bh), fill(pageC(0xff1a1d24)));
    if (lv > 0.01f) c->drawRect(SkRect::MakeLTRB(std::max(x0, px - half), y, std::min(x0 + bw, px + half), y + bh), fill(withAlpha(blue, .2f + .5f * lv)));
    c->drawRect(SkRect::MakeXYWH(x0 + bw / 2 - .5f, y - 1, 1, bh + 2), fill(withAlpha(pageC(kGrid), 0.34f)));
    if (lv > 0.01f) c->drawRect(SkRect::MakeXYWH(px - 1, y - 1, 2, bh + 2), fill(pageC(0xffffffff)));
    const float cy2 = y + bh + (big ? 6 : 3), corr = lv > 0.01f ? std::clamp(fCorr, -1.f, 1.f) : 0;
    c->drawRect(SkRect::MakeXYWH(x0, cy2, bw, 1.5f), fill(pageC(0xff1a1d24)));
    if (corr < 0) c->drawRect(SkRect::MakeXYWH(x0 + bw / 2 + corr * bw / 2, cy2, -corr * bw / 2, 1.5f), fill(kOut));
    else if (corr > 0) c->drawRect(SkRect::MakeXYWH(x0 + bw / 2, cy2, corr * bw / 2, 1.5f), fill(kOk));
    if (big) {
      word(c, x, "left", x0, y - 4, lab, -1, 9);
      word(c, x, "right", x0 + bw, y - 4, lab, 1, 9);
      word(c, x, corr < 0 ? "out of phase" : "in phase", W / 2, cy2 + 13, lab, 0, 9);
    }
  } else if (sk == Curve) {
    if (lv > 0.01f) {
      const float x0 = 2, ww = W - 4;
      SkPathBuilder top;
      for (int i = 0; i < kPlaces; ++i) {
        const SkPoint p{x0 + ww * across(placeOf(i)), H - 1 - std::min(1.f, lv * fPlace[i]) * (H - 3)};
        i ? top.lineTo(p) : top.moveTo(p);
      }
      const SkPath line = top.detach();
      SkPathBuilder area(line);
      area.lineTo(x0 + ww, H - 1).lineTo(x0, H - 1).close();
      c->drawPath(area.detach(), fill(withAlpha(blue, 0.2f)));
      c->drawPath(line, pen(blue, inPan ? 1.2f : 1.5f));
    }
  } else if (sk == Time) {  // the newest row on top
    const float x0 = 2, ww = W - 4, rh = inPan ? 3 : std::max(3.f, H / 26);
    float edge[kPlaces + 1];
    for (int i = 0; i <= kPlaces; ++i) edge[i] = x0 + ww * across(std::clamp(placeOf(i) - 0.5f / kSide, -2.f, 2.f));
    for (size_t r = 0; r < fRows.size() && r * rh < H; ++r)
      for (int i = 0; i < kPlaces; ++i) {
        const uint8_t v = fRows[r][(size_t)i];
        if (v < 16) continue;
        SkPaint p;  // cells side by side: no soft edges, or the seams show as a grid
        p.setColor(SkColorSetA(std::abs(i - kMid0) > kSide ? kOut : blue, v));
        c->drawRect(SkRect::MakeLTRB(std::round(edge[i] * 2) / 2, r * rh, std::round(edge[i + 1] * 2) / 2, (r + 1) * rh), p);
      }
  } else {  // By pitch: low notes left, high notes right; the taller the shape, the wider that pitch is
    const float cy = H / 2, x0 = 2, ww = W - 4;
    c->drawLine(x0, cy, x0 + ww, cy, pen(withAlpha(pageC(kGrid), 0.34f)));
    if (lv > 0.01f) {
      SkPoint top[kPitches], bot[kPitches];
      for (int i = 0; i < kPitches; ++i) {
        const float px = x0 + (float)i / (kPitches - 1) * ww, e = fPitchLv[i];
        const float wide = std::clamp(fPitchWide[i] * e * 2.2f, 0.f, 1.f) * (cy - 1), lean = std::clamp(fPitchLean[i], -1.f, 1.f) * e * (cy - 1) * .6f;
        top[i] = {px, std::max(0.5f, cy + lean - wide - e)};
        bot[i] = {px, std::min(H - 0.5f, cy + lean + wide + e)};
      }
      SkPathBuilder q;
      q.moveTo(top[0]);
      for (int i = 1; i < kPitches; ++i) q.lineTo(top[i]);
      for (int i = kPitches; i-- > 0;) q.lineTo(bot[i]);
      q.close();
      const SkPath path = q.detach();
      c->drawPath(path, fill(withAlpha(blue, 0.22f)));
      c->drawPath(path, pen(blue, inPan ? 1.2f : 1.5f));
    }
    if (big) {
      word(c, x, "low", x0, H - 3, lab, -1, 9);
      word(c, x, "high", x0 + ww, H - 3, lab, 1, 9);
    }
  }
  c->restore();
  if (!readout || rw < 14) return;
  const SkColor ik = x.th.ink, mu = lab;
  // the names in full where the longest one still stands beside its number, else their first letters
  SkFont rf = x.text.mono();
  rf.setSize(8.5f);
  const bool wide = utf8::width(rf, "Balance L100") <= rw;
  const float size = wide || utf8::width(rf, "P +0.95") <= rw ? 8.5f : 7.f;
  char t[16];
  auto text = [&](const std::string& s, float px, float py, SkColor col, int al = -1) { word(c, x, s, px, py, col, al, size); };
  auto bar = [&](float y, float v, SkColor col) {
    c->drawRect(SkRect::MakeXYWH(rx, y, rw, 3), fill(withAlpha(x.th.ink, .1f)));
    const float mid = rx + rw / 2, at = rx + (v + 1) / 2 * rw;
    c->drawRect(SkRect::MakeLTRB(std::min(mid, at), y, std::max(mid, at), y + 3), fill(col));
    c->drawRect(SkRect::MakeXYWH(at - .75f, y - 1, 1.5f, 5), fill(x.th.ink));
  };
  const SkColor bad = 0xffff5c7c;
  std::snprintf(t, sizeof t, "%s%.2f", fCorr < -.004f ? "\u2212" : "+", std::fabs(fCorr));
  text(wide ? "Phase" : "P", rx, ry + 7, mu);
  text(t, rx + rw, ry + 7, fCorr < 0 ? bad : ik, 1);
  bar(ry + 9, std::clamp(fCorr, -1.f, 1.f), fCorr < 0 ? bad : blue);
  text(wide ? "Balance" : "B", rx, ry + 21, mu);
  const int bl = (int)std::lround(fBal * 100);
  if (bl) std::snprintf(t, sizeof t, "%s%d", bl < 0 ? "L" : "R", std::abs(bl)); else std::snprintf(t, sizeof t, "C");
  text(t, rx + rw, ry + 21, ik, 1);
  bar(ry + 23, std::clamp(fBal, -1.f, 1.f), withAlpha(x.th.ink, .4f));
  if (ry + 35 > H) return;  // a low picture has room for two of them
  text(wide ? "Width" : "W", rx, ry + 35, mu);
  std::snprintf(t, sizeof t, "%d%%", (int)std::lround(fWide * 200));
  text(t, rx + rw, ry + 35, ik, 1);
}

}  // namespace fn::ui
