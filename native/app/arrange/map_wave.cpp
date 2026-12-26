// Fortuan Native (task MWV): the Map's wave and spectrum, see map_wave.h. Numbers and colours are the web app's
// (8264f85b: lfSgDraw, lfSgRec, INS.spec, NI_hrDraw).
#include "arrange/map_wave.h"
#include "core/note_name.h"
#include "core/ui/flat.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "../../dsp/al_fft.h"
#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/polyline.h"
#include "core/ui/materials.h"
#include "core/safe_text.h"
#include "include/core/SkImage.h"
#include "include/core/SkPath.h"

namespace fn::ui {

// ============================================================================================ the wave

const char* MapWave::styleName(int s) {
  static const char* n[kStyles] = {"Double heat", "Half heat", "Double", "Three bands", "Left and right", "Heat line", "Outline"};
  return n[std::clamp(s, 0, kStyles - 1)];
}
const char* MapWave::styleSub(int s) {
  static const char* n[kStyles] = {"the peaks faint, the loudness solid and coloured by how loud it is", "the same from the foot up: twice as tall",
                                   "the same in one colour", "bass red, middle yellow, treble turquoise: kicks and hats stand apart",
                                   "the left side above, the right side below", "one line up and down, as before", "a thin line around the wave"};
  return n[std::clamp(s, 0, kStyles - 1)];
}
const char* MapWave::placeName(int p) { return p == Middle ? "Middle" : p == Beginning ? "Beginning" : p == Off ? "Off" : "End"; }

MapWave::MapWave(ArrangeScreen* s) : fS(s) { outset = 0; clips = true; }

const MapWave::Cell* MapWave::Tape::at(int64_t c) const {
  if (c < 0) return nullptr;
  auto it = chunks.find(c / kChunk);
  if (it == chunks.end()) return nullptr;
  const Cell& v = (*it->second)[size_t(c % kChunk)];
  return v.f ? &v : nullptr;
}

void MapWave::Tape::put(int64_t c, const Cell& v) {
  if (c < 0) return;
  auto& p = chunks[c / kChunk];
  if (!p) p = std::make_unique<std::array<Cell, kChunk>>();
  (*p)[size_t(c % kChunk)] = v;
}

double MapWave::beatsPerPt(double z) const {
  const double perSec = fLive || !fS->song() ? 1 : std::max(1.0, fS->song()->tempo.bpmAt(head())) / 60;
  return perSec / (90 * z);
}
double MapWave::head() const { return fLive ? std::max(0.0, fLiveT.pos) / kSec : fS->beatNow(); }
float MapWave::anchorX() const {
  const float k = place == Middle ? 0.5f : place == Beginning ? 0.12f : 0.93f;
  return std::round(bounds().width() * k);
}

void MapWave::clear() {
  fSongT = {};
  fLiveT = {};
  fLive = false;
  fOff = fStill = 0;
  fA = 0;
  fHead = -1;
  changed();
}

void MapWave::changed() {
  fAll = true;
  invalidate();
}

void MapWave::wakeUp() {
  if (fTicking || !window()) return;
  fTicking = true;
  fLastTick = -1;
  animate();
}

void MapWave::setLive(bool on) {
  if (on == fLive) return;
  fLive = on;
  fOff = 0;
  fA = fStill = head();
  fLiveFrom = fS->beatNow();
  fHead = -1;
  changed();
}

void MapWave::setFollow(bool on) {
  follow = on;
  if (!on) fStill = fA;
  fOff = 0;
  wakeUp();
}

void MapWave::playheadMoved() {
  if (fLive && fS->beatNow() != fLiveFrom) setLive(false);
  wakeUp();
}

bool MapWave::hasSound(double beat) const { return fSongT.at((int64_t)std::floor(beat * kBeat)) != nullptr; }

void MapWave::record(const std::vector<int16_t>& lr, double rate, bool playing, double now) {
  const size_t n = lr.size() / 2;
  if (playing) { fLastPlay = now; fTail = true; setLive(false); }
  if (!n || rate <= 0 || !fS->song()) return;
  if (!playing) {  // keys, a device or a preview while the song stands: the live view, until you play or move the playhead
    int peak = 0;
    for (int16_t v : lr) peak = std::max(peak, std::abs((int)v));
    if (peak < 33) fTail = false;  // under -60 dB: the song's own end has faded
    if (fTail || peak < 8 || now - fLastPlay < 1.5) return;
    if (!fLive) { fLiveT = {}; fLiveT.pos = 0; setLive(true); }
  }
  Tape& t = tape();
  const double per = (playing ? fS->song()->tempo.bpmAt(fS->beatNow()) / 60 * kBeat : (double)kSec) / rate;
  if (playing) {  // go on where the last samples ended; a jump (loop, a click in the ruler) starts at the new place
    const double from = fS->beatNow() * kBeat - n * per;
    if (t.pos < 0 || std::fabs(from - t.pos) > 0.25 * kBeat) { t.pos = std::max(0.0, from); t.cur = INT64_MIN; }
  }
  const int64_t c0 = (int64_t)std::floor(t.pos);
  const float kSq = 1 - (float)std::exp(-1 / (0.02 * rate)), kLo = 1 - (float)std::exp(-6.2832 * 200 / rate), kHi = 1 - (float)std::exp(-6.2832 * 2500 / rate),
              kEnv = (float)std::exp(-1 / (0.025 * rate));
  for (size_t i = 0; i < n; ++i) {
    const int64_t c = (int64_t)std::floor(t.pos + i * per);
    if (c != t.cur) {
      if (t.cur != INT64_MIN) {
        auto q = [](float v) { return (int8_t)std::lround(std::clamp(v, -1.f, 1.f) * 127); };
        auto u = [](float v) { return (uint8_t)std::lround(std::clamp(v, 0.f, 1.f) * 255); };
        Cell v{q(t.mn), q(t.mx), q(t.mid), uint8_t(std::max(t.mx, -t.mn) >= 0.999f ? 3 : 1), u(std::sqrt(t.sq)), u(t.env[0]), u(t.env[1]), u(t.env[2]), u(t.l), u(t.r)};
        for (int64_t k = std::max(t.cur, c - 4); k < c; ++k) t.put(k, v);
      }
      t.cur = c;
      t.mn = t.mx = t.mid = t.amax = t.l = t.r = 0;
    }
    const float a = lr[2 * i] / 32767.f, b = lr[2 * i + 1] / 32767.f, m = (a + b) / 2;
    t.mn = std::min({t.mn, a, b});
    t.mx = std::max({t.mx, a, b});
    if (std::fabs(m) > t.amax) { t.amax = std::fabs(m); t.mid = m; }
    t.l = std::max(t.l, std::fabs(a));
    t.r = std::max(t.r, std::fabs(b));
    t.sq += ((a * a + b * b) / 2 - t.sq) * kSq;
    // two gentle filters in a row on each side: under 200 Hz, over 2.5 kHz, and what is between
    t.lp[0] += (m - t.lp[0]) * kLo;
    t.lp[1] += (t.lp[0] - t.lp[1]) * kLo;
    t.hp[0] += (m - t.hp[0]) * kHi;
    t.hp[1] += (t.hp[0] - t.hp[1]) * kHi;
    const float part[3] = {t.lp[1], t.hp[1] - t.lp[1], m - t.hp[1]};
    for (int k = 0; k < 3; ++k) t.env[k] = std::max(std::fabs(part[k]), t.env[k] * kEnv);
  }
  t.pos += n * per;
  if (fLive) {  // the live view keeps its last ten minutes
    const int64_t old = (int64_t)t.pos / kChunk - 140;
    if (old >= 0) t.chunks.erase(old);
  }
  fDirtyA = std::min(fDirtyA, c0 - 1);
  fDirtyB = std::max(fDirtyB, (int64_t)std::floor(t.pos) + 1);
  wakeUp();
}

void MapWave::zoomBy(double f, float atX) {
  const double b0 = beatsPerPt(zoom);
  zoom = std::clamp(zoom * f, 0.08, 60.0);
  if (!(fS->playing() && follow)) {  // the moment under the pointer stays under it
    const double d = (atX - anchorX()) * (b0 - beatsPerPt(zoom));
    if (follow) fOff += d; else fStill += d;
    fA += d;
  }
  changed();
  wakeUp();
  if (onKeep) onKeep();
}

void MapWave::pan(float dx) {
  if (fS->playing() && follow && !fLive) return;
  const double d = -dx * beatsPerPt(zoom);
  if (follow) fOff += d; else fStill += d;
  fA += d;
  invalidate();
}

bool MapWave::tick(double t) {
  if (hidden()) { fTicking = false; return false; }
  const bool pl = fS->playing();
  if (fLastDraw >= 0 && t > fLastDraw && (t - fLastDraw < 1.0 / HistoryView::fps - 0.002 || !window()->beat(t))) return true;
  const double dt = fLastTick < 0 ? 0 : std::clamp(t - fLastTick, 0.0, 0.034);
  fLastTick = t;
  fLastDraw = t;
  const double hd = head(), step = fHead < 0 ? 0 : hd - fHead;
  if (step != 0 && !fLive && (pl || fDrag == Drag::None)) fOff = 0;  // the playhead moved: back to it
  fHead = hd;
  bool moving = false;
  if (fDrag == Drag::Head) {  // the wave holds still while its playhead is dragged
  } else if (follow || fLive) {
    const double want = hd + fOff, px = beatsPerPt(zoom);
    if (pl && step > 0 && step / px < 40) fA += step;
    if (std::fabs(want - fA) / px < 0.75) fA = want;
    else { fA += (want - fA) * (1 - std::exp(-(dt > 0 ? dt : 1 / 60.0) / 0.06)); moving = true; }  // a jump glides there
  } else {
    fA = fStill;
  }
  invalidate();
  if (pl || moving || step != 0) return true;
  fTicking = false;
  return false;
}

MapWave::Col MapWave::column(int64_t k, double cpp) const {
  Col o;
  const Tape& t = tape();
  if (cpp < 1.2) {  // zoomed in: between the tape's columns
    const double cf = (k + 0.5) * cpp - 0.5;
    const int64_t c = (int64_t)std::floor(cf);
    const float fr = float(cf - c);
    const Cell* a = t.at(c);
    if (!a) return o;
    const Cell* b = t.at(c + 1);
    if (!b) b = a;
    auto mixv = [fr](int8_t p, int8_t q) { return (p + (q - p) * fr) / 127.f; };
    o.mn = mixv(a->mn, b->mn); o.mx = mixv(a->mx, b->mx); o.mid = mixv(a->mid, b->mid);
    auto mixu = [fr](uint8_t p, uint8_t q) { return (p + (q - p) * fr) / 255.f; };
    o.rms = mixu(a->rms, b->rms); o.lo = mixu(a->lo, b->lo); o.md = mixu(a->md, b->md); o.hi = mixu(a->hi, b->hi); o.l = mixu(a->l, b->l); o.r = mixu(a->r, b->r);
    o.clip = a->f & 2;
    o.has = true;
  } else {  // a fixed number of tape columns each, so no column is taller only because it is one wider
    const int64_t c0 = (int64_t)std::floor(k * cpp), n = (int64_t)std::ceil(cpp);
    for (int64_t c = c0; c < c0 + n; ++c) {
      const Cell* v = t.at(c);
      if (!v) continue;
      const float mn = v->mn / 127.f, mx = v->mx / 127.f;
      o.mn = o.has ? std::min(o.mn, mn) : mn;
      o.mx = o.has ? std::max(o.mx, mx) : mx;
      auto up = [](float& to, uint8_t q) { to = std::max(to, q / 255.f); };
      up(o.rms, v->rms); up(o.lo, v->lo); up(o.md, v->md); up(o.hi, v->hi); up(o.l, v->l); up(o.r, v->r);
      if (v->f & 2) o.clip = true;
      o.has = true;
    }
  }
  o.a = std::max(o.mx, -o.mn);
  return o;
}

void MapWave::drawColumn(SkCanvas* c, int64_t k, double cpp, float x0, float h) const {
  const float w = fSurf->height() > 0 ? float(fSurf->width() / (double)fSlot.size()) : 1;
  const Col q = column(k, cpp);
  if (!q.has) return;
  const Col p = column(k - 1, cpp), nx = column(k + 1, cpp);
  SkPaint paint;
  paint.setAntiAlias(false);
  auto rect = [&](float y0, float y1, SkColor col) { paint.setColor(col); c->drawRect(SkRect::MakeLTRB(x0, y0, x0 + w, y1), paint); };
  const float mid = std::floor(h / 2), A = mid * 0.94f;
  constexpr SkColor kGrey = 0xffb9bcc4;  // colour: the Map is a dark screen in every theme
  auto heat = [&](float v) {
    const int step = std::min(15, (int)(std::pow(std::max(0.f, v), 0.7f) * 16));
    return mono ? kGrey : HistoryView::heatColor((step + 0.5f) / 16);
  };
  auto mark = [&] { if (q.clip && clipMarks) rect(h - std::max(2.f, 2 * w), h, 0xffff4b5c); };
  // the colour is the middle one of three neighbours, so no single column stands out as a line
  auto calm = [&](float Col::*v) { return p.has && nx.has ? std::max(std::min(p.*v, q.*v), std::min(std::max(p.*v, q.*v), nx.*v)) : q.*v; };
  const SkColor faint = withAlpha(kGrey, 0.22f);
  if (style <= Sides) {
    const float up = std::min(1.f, q.mx), dn = std::min(1.f, -q.mn), body = std::min(1.f, q.rms * 1.24f);
    if (style == Half) {
      const float foot = h - std::max(2.f, 2 * w), A2 = foot * 0.94f;
      rect(foot - q.a * A2, foot, faint);
      rect(foot - body * A2, foot, heat(calm(&Col::rms) * 1.5f));
      mark();
      return;
    }
    auto both = [&](float u, float d, SkColor col) { rect(mid - u * A, mid + std::max(1.f, d * A), col); };
    if (style == Bands) {  // the tallest behind, so every part shows
      struct { float v; SkColor c; } b[3] = {{q.lo, mono ? 0xff6b6e76 : 0xffff6a4d}, {q.md, mono ? 0xff9a9da5 : 0xffe9c04a}, {q.hi, mono ? 0xffe4e4e6 : 0xff52d6c8}};  // colour: the Map is a dark screen in every theme
      std::sort(std::begin(b), std::end(b), [](auto& m, auto& n) { return m.v > n.v; });
      for (auto& k : b) both(std::min(1.f, k.v), std::min(1.f, k.v), k.c);
    } else if (style == Sides) {
      rect(mid - std::min(1.f, q.l) * A, mid, heat(calm(&Col::l)));
      rect(mid + 1, mid + 1 + std::min(1.f, q.r) * A, heat(calm(&Col::r)));
    } else {
      both(up, dn, faint);
      both(body, body, style == Plain ? (mono ? kGrey : 0xff6ea2ff) : heat(calm(&Col::rms) * 1.5f));  // colour: the Map is a dark screen in every theme
    }
    mark();
    return;
  }
  rect(mid, mid + 1, SkColorSetARGB(18, 255, 255, 255));  // the centre line, only where there is sound history
  const SkColor col = mono ? 0xffe8ecf4 : heat(calm(&Col::a));  // colour: the Map is a dark screen in every theme
  auto yT = [&](const Col& v) { return mid - std::min(1.f, v.mx) * A; };
  auto yB = [&](const Col& v) { return mid - std::max(-1.f, v.mn) * A; };
  const float t = yT(q), b = yB(q);
  if (style == Outline) {
    // the edge of the average level: the peaks of a loud song would only draw a frame
    auto up = [&](const Col& v) { return std::round(std::min(1.f, v.rms * 1.24f) * A); };
    const float u = up(q), v = p.has ? up(p) : u, lo = std::min(u, v), hi = std::max(u, v);
    const SkColor k = mono ? 0xffe8ecf4 : heat(calm(&Col::rms) * 1.5f);  // colour: the Map is a dark screen in every theme
    rect(mid - hi - w, mid - lo + w * 0.5f, k);
    rect(mid + lo - w * 0.5f, mid + hi + w, k);
  } else if (cpp < 1.2) {  // one curve
    auto y = [&](const Col& v) { return mid - std::clamp(v.mid, -1.f, 1.f) * A; };
    const float y1 = y(q), y0 = p.has ? y(p) : y1;
    paint.setAntiAlias(true);
    rect(std::min(y0, y1) - w / 2, std::max(y0, y1) + w / 2, col);
  } else {  // up and down in each column, joined to the one before
    float y0 = t, y1 = std::max(b, t + w);
    if (p.has) { y0 = std::min(y0, yB(p)); y1 = std::max(y1, yT(p)); }
    rect(y0, y1, col);
  }
  mark();
}

void MapWave::paint(SkCanvas* c, const Ctx& x) {
  ++frames;
  const SkRect b = bounds();
  if (b.width() < 6 || b.height() < 6) return;
  const SkM44 m = c->getLocalToDevice();
  const double s = std::max(0.25f, c->getLocalToDeviceAs3x3().getScaleX());
  const int cw = std::max(1, (int)std::lround(s)), H = std::max(1, (int)std::lround(b.height() * s)), W = (int)std::ceil(b.width() * s);
  const size_t N = size_t(W / cw + 8);
  const double bpp = beatsPerPt(zoom) / s, cpp = bpp * cw * perUnit();  // beats a pixel, tape columns a wave column
  if (!fSurf || fSurf->width() != int(N) * cw || fSurf->height() != H) {
    const SkImageInfo ii = SkImageInfo::MakeN32Premul(int(N) * cw, H);
    fSurf = c->makeSurface(ii);
    if (!fSurf) fSurf = SkSurfaces::Raster(ii);
    if (!fSurf) return;
    fSlot.assign(N, INT64_MIN);
    fAll = true;
  }
  if (fAll || cpp != fCpp) {
    std::fill(fSlot.begin(), fSlot.end(), INT64_MIN);
    fSurf->getCanvas()->clear(SK_ColorTRANSPARENT);
    fCpp = cpp;
  } else if (fDirtyB >= fDirtyA) {  // recorded since the last paint: those columns and their neighbours again
    const int64_t a = (int64_t)std::floor(fDirtyA / cpp) - 1, z = (int64_t)std::ceil(fDirtyB / cpp) + 1;
    for (int64_t& k : fSlot) if (k >= a && k <= z) k = INT64_MIN;
  }
  fAll = false;
  fDirtyA = INT64_MAX;
  fDirtyB = INT64_MIN;
  // whole pixels: column k always covers the same pixels of the song, so the wave never changes shape while it scrolls
  const float ax = anchorX();
  const int64_t left = (int64_t)std::llround(fA / bpp) - (int64_t)std::llround(ax * s);
  auto fdiv = [](int64_t a, int64_t d) { return a >= 0 ? a / d : -((-a + d - 1) / d); };
  const int64_t k0 = fdiv(left, cw), k1 = fdiv(left + W, cw) + 1;
  SkCanvas* rc = fSurf->getCanvas();
  for (int64_t k = k0; k < k1; ++k) {
    const size_t i = size_t(((k % (int64_t)N) + (int64_t)N) % (int64_t)N);
    if (fSlot[i] == k) continue;
    fSlot[i] = k;
    SkPaint clr;
    clr.setBlendMode(SkBlendMode::kClear);
    const float x0 = float(i * cw);
    rc->drawRect(SkRect::MakeXYWH(x0, 0, (float)cw, (float)H), clr);
    if (k < 0) continue;
    drawColumn(rc, k, cpp, x0, (float)H);
    ++columnsDrawn;
  }
  const float px = float(1 / s);
  c->clipRect(b);
  // beat and bar lines, bar numbers
  const bool tiny = b.height() < 60;
  SkFont f = x.text.mono();
  f.setSize(8.5f);
  if (!fLive && !tiny && (beatLines || barLines)) {
    const double w = b.width(), b0 = std::max(0.0, (left)*bpp), b1 = (left + W) * bpp, nb = b1 - b0;
    const int per = nb < w / 5 ? 1 : nb < w / 1.2 ? 4 : nb < w / 0.3 ? 16 : 0;
    float last = -1e9f;
    if (const song::Song* S = fS->song(); per && S && !S->sigs.flat()) {  // the song's own bars and beats
      const song::SigMap& G = S->sigs;
      for (int k = G.pos(b0).bar / std::max(1, per / 4) * std::max(1, per / 4);; k += std::max(1, per / 4)) {
        const double a = G.barStart(k);
        if (a > b1) break;
        const float lx = float((std::llround(a / bpp) - left) * px);
        if (barLines) {
          c->drawRect(SkRect::MakeXYWH(lx, 0, 1, b.height()), fillP(SkColorSetARGB(38, 255, 255, 255)));
          if (lx - last > 26) {
            const std::string t = std::to_string(k + 1);
            if (lx + 4 + utf8::width(f, t) < b.width()) utf8::draw(c, t, lx + 3, numbersY, f, fillP(x.th.lab));  // never half a number at the edge
            last = lx;
          }
        }
        if (per > 1 || !beatLines) continue;
        const song::SigPt& g = G.at(a);
        for (int i = barLines ? 1 : 0; i < g.n; ++i)
          c->drawRect(SkRect::MakeXYWH(float((std::llround((a + i * 4.0 / g.d) / bpp) - left) * px), 0, 1, b.height()), fillP(SkColorSetARGB(18, 255, 255, 255)));
      }
    } else if (per)
      for (int64_t q = (int64_t)std::ceil(b0 / per) * per; q <= b1; q += per) {
        const float lx = float((std::llround(q / bpp) - left) * px);
        const bool bar = q % 4 == 0;
        if (bar && barLines) {
          c->drawRect(SkRect::MakeXYWH(lx, 0, 1, b.height()), fillP(SkColorSetARGB(38, 255, 255, 255)));
          if (lx - last > 26) {
            const std::string t = std::to_string(q / 4 + 1);
            if (lx + 4 + utf8::width(f, t) < b.width()) utf8::draw(c, t, lx + 3, numbersY, f, fillP(x.th.lab));  // never half a number at the edge
            last = lx;
          }
        } else if (beatLines) {
          c->drawRect(SkRect::MakeXYWH(lx, 0, 1, b.height()), fillP(SkColorSetARGB(18, 255, 255, 255)));
        }
      }
  }
  // the wave: the ring image, in one or two pieces, on whole pixels
  sk_sp<SkImage> img = fSurf->makeImageSnapshot();
  const float ox = (std::round(m.rc(0, 3)) - m.rc(0, 3)) * px, oy = (std::round(m.rc(1, 3)) - m.rc(1, 3)) * px;
  for (int64_t k = k0; k < k1;) {
    const int64_t i = ((k % (int64_t)N) + (int64_t)N) % (int64_t)N, n = std::min<int64_t>(k1 - k, (int64_t)N - i);
    const SkRect src = SkRect::MakeXYWH(float(i * cw), 0, float(n * cw), (float)H);
    const SkRect dst = SkRect::MakeXYWH(float((k * cw - left) * (1 / s)) + ox, oy, float(n * cw / s), float(H / s));
    c->drawImageRect(img, src, dst, SkSamplingOptions(SkFilterMode::kNearest), nullptr, SkCanvas::kStrict_SrcRectConstraint);
    k += n;
  }
  // the playhead
  if (place != Off && !fLive) {
    const float hx = float((std::llround(fS->beatNow() / bpp) - left) * px);
    if (hx >= -2 && hx <= b.width() + 2) c->drawRect(SkRect::MakeXYWH(hx, 0, std::max(1.f, px), b.height()), fillP(withAlpha(0xffffffff, 0.9f)));
  }
  if (b.height() >= 34) {
    if (!fLive && fSongT.chunks.empty()) {
      const char* e = b.width() > 170 ? "Play the song to draw its wave" : "Play to draw it";
      SkFont g = f;
      g.setSize(11);
      const float ew = utf8::width(g, e);
      // under the row of switches; no room there: no hint
      const float y = std::max(b.centerY() - 4, switches ? switches->frame().bottom() - frame().top() + 11 : 0);
      if (y <= b.height() - 5 && ew < b.width() - 8) utf8::draw(c, e, b.centerX() - ew / 2, y, g, fillP(SkColorSetARGB(90, 255, 255, 255)));
    }
  }
}

bool MapWave::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down) {
    if (e.button == 1) { if (onMenu) onMenu({winRect().left() + p.x(), winRect().top() + p.y()}); return true; }
    if (e.button != 0) return false;
    if (e.clicks == 2 && !fLive) {  // play from there
      fS->locate(std::max(0.0, beatAt(p.x())));
      if (!fS->playing()) fS->togglePlay();
      return true;
    }
    fX = p.x();
    if (place != Off && !fLive && std::fabs(p.x() - xOf(fS->beatNow())) <= 6) {
      fDrag = Drag::Head;
      fResume = fS->playing();
      if (fResume) fS->stop();
    } else {
      fDrag = Drag::Pan;
    }
    return true;
  }
  if (e.kind == PointerEvent::Move && fDrag == Drag::Pan) { pan(p.x() - fX); fX = p.x(); return true; }
  if (e.kind == PointerEvent::Move && fDrag == Drag::Head) { fS->locate(std::max(0.0, beatAt(p.x()))); invalidate(); return true; }
  if (e.kind == PointerEvent::Up && fDrag != Drag::None) {
    const bool head = fDrag == Drag::Head;
    fDrag = Drag::None;
    if (head && fResume) fS->togglePlay();
    wakeUp();
    return true;
  }
  return false;
}

bool MapWave::scroll(const ScrollEvent& e, SkPoint p) {
  const bool side = std::fabs(e.dx) > std::fabs(e.dy);
  if (!e.pinch && (side || (e.mods & kShift)) && !(fS->playing() && follow)) { pan(side ? e.dx : e.dy); return true; }
  const double d = std::clamp((double)(e.dy != 0 ? e.dy : e.dx), -80.0, 80.0);
  if (d != 0) zoomBy(e.pinch ? e.pinchZoom() : std::exp(d * 0.0035), p.x());
  return true;
}

// ============================================================================================ the spectrum

namespace {
constexpr double kLo = 20, kHi = 20000;
constexpr float kFloor = -240, kRange = 72, kTilt = 4.5f;
std::string peakName(double hz) {
  const double m = noteOfHz(hz);
  const int r = (int)std::lround(m), c = (int)std::lround((m - r) * 100);
  return noteName(r) + (c > 0 ? " +" : " ") + std::to_string(c) + " c";
}
}  // namespace

const char* MapSpectrum::styleName(int s) {
  static const char* n[kStyles] = {"Range", "Line", "Filled", "Bars", "Mid and side", "Scrolling"};
  return n[std::clamp(s, 0, kStyles - 1)];
}
const char* MapSpectrum::styleSub(int s) {
  static const char* n[kStyles] = {"the line, in the range it moved in during the last 8 seconds", "only the line", "the line over a coloured ground",
                                   "one bar for each third of an octave", "what both sides share, and what only one side has", "the last seconds as a moving picture"};
  return n[std::clamp(s, 0, kStyles - 1)];
}
SkColor MapSpectrum::pitchColor(float u) {
  static constexpr struct { float at; SkColor c; } k[] = {{0, 0xffff5f46}, {0.2f, 0xffff8a1f}, {0.38f, 0xffffd23f}, {0.56f, 0xff3ecf8e}, {0.74f, 0xff25b8e8}, {0.88f, 0xff5b8cff}, {1, 0xffb583ff}};  // colour: low to high, the same in every theme
  u = std::clamp(u, 0.f, 1.f);
  int i = 1;
  while (i < 6 && u > k[i].at) ++i;
  return mix(k[i].c, k[i - 1].c, (u - k[i - 1].at) / (k[i].at - k[i - 1].at));
}

void MapSpectrum::setRef(const Ref& r) {
  if (r.db == fRef.db && r.name == fRef.name) return;
  fRef = r;
  invalidate();
}

// the lowest and the highest place of each pitch, by half seconds
void MapSpectrum::past(double now) {
  const std::vector<float>& a = fT[0].avg;
  if (a.empty()) return;
  if (fSlow.size() != a.size()) { fSlow = a; fPastN = 0; }
  for (size_t i = 0; i < a.size(); ++i) fSlow[i] += (a[i] - fSlow[i]) * 0.03f;
  const bool next = fPastN == 0 || now - fPastT >= 0.5 || now < fPastT;
  if (next) {
    fPastT = now;
    fPastAt = (fPastAt + 1) % kPast;
    fPastN = std::min(kPast, fPastN + 1);
    fMin[fPastAt] = fMax[fPastAt] = a;
    return;
  }
  for (size_t i = 0; i < a.size(); ++i) {
    fMin[fPastAt][i] = std::min(fMin[fPastAt][i], a[i]);
    fMax[fPastAt][i] = std::max(fMax[fPastAt][i], a[i]);
  }
}

MapSpectrum::MapSpectrum() { outset = 0; clips = true; fT.resize(1); fT[0].src = {"@master", 0xfff2f4f8}; }

void MapSpectrum::sources(const std::vector<Source>& s) {
  bool same = s.size() + 1 == fT.size();
  for (size_t i = 0; same && i < s.size(); ++i) same = fT[i + 1].src.id == s[i].id && fT[i + 1].src.color == s[i].color;
  if (same) return;
  std::vector<Trace> t;
  t.push_back(std::move(fT[0]));
  for (const Source& q : s) {
    auto it = std::find_if(fT.begin() + 1, fT.end(), [&](const Trace& o) { return o.src.id == q.id; });
    if (it != fT.end()) t.push_back(std::move(*it)); else t.emplace_back();
    t.back().src = q;
  }
  fT = std::move(t);
  invalidate();
}

void MapSpectrum::clear() {
  const Source m = fT[0].src;
  fT.clear();
  fT.emplace_back();
  fT[0].src = m;
  fPeaks.clear();
  fTopSet = false;
  fPastN = 0;
  fSlow.clear();
  fSide = {};
  invalidate();
}

void MapSpectrum::feed(const std::string& id, const std::vector<int16_t>& s, int ch, double rate, double now) {
  auto it = std::find_if(fT.begin(), fT.end(), [&](const Trace& t) { return t.src.id == id; });
  if (it == fT.end() || s.empty()) return;
  fRate = rate;
  bool sound = false;
  for (size_t i = 0; i + ch <= s.size(); i += ch) {
    const float v = ch == 2 ? (s[i] + s[i + 1]) / 65534.f : s[i] / 32767.f;
    if (ch == 2 && style == Sides) fSide.ring[fSide.w++ % kN] = (s[i] - s[i + 1]) / 65534.f;
    if (std::fabs(v) > 1e-4f) sound = true;
    it->ring[it->w++ % kN] = v;
  }
  if (!sound) return;
  it->last = now;
  it->fresh = true;
  if (ch == 2 && style == Sides) { fSide.last = now; fSide.fresh = true; }
  if (!fTicking && window()) { fTicking = true; fLastTick = -1; animate(); }
}

void MapSpectrum::analyse(Trace& t, bool master, double dt) {
  const int gw = std::max(8, (int)bounds().width());
  if ((int)t.avg.size() != gw) { t.avg.assign(gw, kFloor); t.held.assign(gw, kFloor); }
  static thread_local std::vector<float> re(kN), db(kN / 2), win;
  static thread_local al::dsp::RealFft<float> fft(kN);
  static thread_local std::vector<std::complex<float>> X(fft.bins());
  const bool on = t.fresh;
  if (on) {
    t.fresh = false;
    ++spectra;
    if (win.empty()) {
      win.resize(kN);
      for (int i = 0; i < kN; ++i) { const double a = 6.283185307179586 * i / kN; win[i] = float(0.42 - 0.5 * std::cos(a) + 0.08 * std::cos(2 * a)); }
    }
    for (int i = 0; i < kN; ++i) re[i] = t.ring[(t.w + i) % kN] * win[i];
    fft.forward(re.data(), X.data());
    const float g = 2.f / (0.42f * kN);  // a full-scale sine reads 0 dBFS
    for (int i = 0; i < kN / 2; ++i) db[i] = 10 * std::log10(al::dsp::power(X[i]) * g * g + 1e-24f);
  }
  const double bh = fRate / kN, K = std::log(kHi / kLo);
  const float a = dt > 0 ? (float)std::exp(-dt / 0.08) : 0;
  for (int c = 0; c < gw; ++c) {
    float v = kFloor;
    if (on) {
      const double fa = kLo * std::exp(K * c / gw), fb = kLo * std::exp(K * (c + 1) / gw), ba = fa / bh, bb = fb / bh;
      if (bb - ba >= 1) {
        for (int i = std::max(1, (int)std::lround(ba)), e = std::min(kN / 2 - 1, std::max(i, (int)std::lround(bb) - 1)); i <= e; ++i) v = std::max(v, db[i]);
      } else {
        const double bc = std::clamp(std::sqrt(fa * fb) / bh, 1.0, kN / 2 - 1.001);
        const int i = (int)bc;
        v = db[i] + (db[i + 1] - db[i]) * float(bc - i);
      }
      v = v > -104 ? v + kTilt * (float)std::log2(std::sqrt(fa * fb) / 1000) : kFloor;
    }
    t.avg[c] = t.avg[c] < -200 || a == 0 ? v : on ? t.avg[c] * a + v * (1 - a) : t.avg[c] - 60 * (float)dt;
    if (t.avg[c] < -130) t.avg[c] = kFloor;
    t.held[c] = std::max(t.avg[c], t.held[c] < -130 ? kFloor : t.held[c] - 21 * (float)dt);
  }
  if (!master || !on) return;
  // the five strongest notes, named (eight times a second)
  if (fPeakT >= 0 && fLastTick - fPeakT < 0.125 && fLastTick >= fPeakT) return;
  fPeakT = fLastTick;
  std::vector<Peak> pk;
  auto tilted = [&](int i) { return db[i] + kTilt * (float)std::log2(i * bh / 1000); };
  for (int i = std::max(3, (int)(27.5 / bh)); i < std::min(kN / 2 - 2, (int)(5000 / bh)); ++i) {
    if (db[i] < -80 || db[i] < db[i - 1] || db[i] <= db[i + 1] || db[i] < db[i - 2] || db[i] < db[i + 2]) continue;
    const float d = db[i - 1] - 2 * db[i] + db[i + 1], q = d < 0 ? std::clamp(0.5f * (db[i - 1] - db[i + 1]) / d, -0.5f, 0.5f) : 0;
    pk.push_back({(i + q) * bh, tilted(i), ""});
  }
  std::sort(pk.begin(), pk.end(), [](const Peak& p, const Peak& q) { return p.db > q.db; });
  fPeaks.clear();
  for (const Peak& p : pk) {
    if (fPeaks.size() >= 5 || p.db < pk[0].db - 30) break;
    bool isNear = false;
    for (const Peak& q : fPeaks) if (std::fabs(12 * std::log2(p.hz / q.hz)) < 2) isNear = true;
    if (!isNear) { fPeaks.push_back(p); fPeaks.back().name = peakName(p.hz); }
  }
}

bool MapSpectrum::tick(double t) {
  if (hidden()) { fTicking = false; return false; }
  if (fLastTick >= 0 && (t - fLastTick < MeterView::gapNow() || !window()->beat(t))) return true;  // 30 a second is enough while it plays
  const double dt = fLastTick < 0 ? 0 : std::clamp(t - fLastTick, 0.0, 0.25);
  fLastTick = t;
  float top = kFloor;
  bool alive = false;
  for (size_t i = 0; i < fT.size(); ++i) {
    if (fT[i].fresh || t - fT[i].last > 0.2) analyse(fT[i], i == 0, dt);
    if (t - fT[i].last < 0.3) alive = true;
    for (float v : fT[i].held) { if (v > fTop - kRange) alive = true; if (!i) top = std::max(top, v); }  // below the picture's edge it may rest
  }
  if (style == Sides && (fSide.fresh || t - fSide.last > 0.2)) analyse(fSide, false, dt);
  if (style == Range && t - fT[0].last < 0.3) past(t);
  if (t - fT[0].last > 0.3) fPeaks.clear();
  if (top > -120 && t - fT[0].last < 0.3) {  // the range follows slowly: up at once-ish, down after six quiet seconds
    const float want = std::ceil((top + 6) / 6) * 6;
    if (!fTopSet) { fTop = want; fTopSet = true; }
    else if (want > fTop) { fTop += (want - fTop) * std::min(1.f, float(dt * 1.5) * 4); fLow = 0; }
    else if (want < fTop - 6) { fLow += dt; if (fLow > 6) fTop -= float(dt * 1.5); }
    else fLow = 0;
  }
  invalidate();
  fTicking = alive;
  return alive;
}

void MapSpectrum::paintRef(SkCanvas* c, const Ctx& x, float W, const std::function<float(float)>& Y) {
  // at the loudness of the mix, so the two shapes can be compared: thirds of an octave hold more the higher they are, and
  // the picture is tilted, so both are brought to one scale first
  const std::vector<float>& m = fSlow.size() == fT[0].avg.size() && !fSlow.empty() && fT[0].avg.size() ? fSlow : fT[0].avg;
  if (fRef.db.size() < 4 || m.empty()) return;
  const float K = (float)std::log(kHi / kLo);
  std::vector<SkPoint> p;
  std::vector<float> v;
  double d = 0;
  int n = 0;
  for (size_t i = 0; i < fRef.db.size(); ++i) {
    const double hz = 31.5 * std::pow(2, i / 3.0);
    if (hz > 18000) break;
    const float u = (float)std::log(hz / kLo) / K, db = fRef.db[i] + (kTilt - 3) * (float)std::log2(hz / 1000);
    v.push_back(db);
    p.push_back({u * W, 0});
    const float mine = m[std::min(m.size() - 1, (size_t)(u * (float)m.size()))];
    if (mine > -130 && fRef.db[i] > -100) { d += mine - db; ++n; }
  }
  if (n < 4) return;
  for (size_t i = 0; i < p.size(); ++i) p[i].fY = Y(v[i] + (float)(d / n));
  const SkColor col = mono ? 0xffffffff : 0xffff7ac6;  // colour: the Map is a dark screen in every theme
  polyline(c, p, 1.2f, col);
  SkFont f = x.text.mono();
  f.setSize(9);
  const float w = std::min(W / 2, utf8::width(f, fRef.name));
  c->save();
  c->clipRect(SkRect::MakeXYWH(W - w - 5, top, w + 2, 14));
  utf8::draw(c, fRef.name, W - w - 4, top + 10, f, fillP(col));
  c->restore();
}

void MapSpectrum::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const float W = b.width(), strip = keys && b.height() >= 70 && W >= 200 ? 10 : 0, foot = strip > 0 ? strip : grid && b.height() >= 60 ? 12 : 2;
  const float y0 = b.height() >= 60 ? top : 2, H = b.height() - foot, h = H - y0;
  if (W < 20 || h < 10) return;
  const float K = (float)std::log(kHi / kLo);
  auto X = [&](double f) { return W * (float)std::log(f / kLo) / K; };
  const std::function<float(float)> Y = [&](float db) { return y0 + h * (fTop - db) / kRange; };
  SkFont f = x.text.mono();
  if (grid) {
    f.setSize(9);
    const struct { double hz; const char* n; } g[3] = {{100, "100"}, {1000, "1k"}, {10000, "10k"}};
    for (auto& q : g) {
      const float gx = std::floor(X(q.hz));
      c->drawRect(SkRect::MakeXYWH(gx, y0, 1, h), fillP(withAlpha(x.th.ink, 0.08f)));
      const float tw = utf8::width(f, q.n);
      if (foot == 12) utf8::draw(c, q.n, std::clamp(gx - tw / 2, 2.f, W - tw - 2), b.height() - 3, f, fillP(x.th.lab));
    }
  }
  const std::vector<float>& m = fT[0].avg;
  auto pitch = [&](size_t i, size_t n) { return mono ? 0xffd5d7dc : pitchColor(n > 1 ? (float)i / (float)(n - 1) : 0); };  // colour: the Map is a dark screen in every theme
  c->save();
  c->clipRect(SkRect::MakeLTRB(0, y0, W, H));
  auto runs = [&](const std::vector<float>& v, const std::function<void(const std::vector<SkPoint>&, size_t)>& draw) {
    const float k = W / (float)std::max<size_t>(1, v.size());
    std::vector<SkPoint> run;
    size_t from = 0;
    for (size_t q = 0; q <= v.size(); ++q) {
      if (q == v.size() || v[q] < -130) { if (run.size() > 1) draw(run, from); run.clear(); from = q + 1; continue; }
      run.push_back({(q + 0.5f) * k, Y(v[q])});
    }
  };
  if (style == Range && fPastN > 0 && !m.empty() && fMin[fPastAt].size() == m.size()) {
    const float k = W / (float)m.size();
    std::vector<SkPoint> lo(m.size()), hi(m.size());
    for (size_t i = 0; i < m.size(); ++i) {
      float a = 1e9f, z = -1e9f;
      for (int q = 0; q < fPastN; ++q) {
        const int at = (fPastAt - q + kPast) % kPast;
        if (fMin[at].size() != m.size()) continue;
        a = std::min(a, fMin[at][i]);
        z = std::max(z, fMax[at][i]);
      }
      lo[i] = {(i + 0.5f) * k, std::min(H + 2, Y(a))};
      hi[i] = {(i + 0.5f) * k, std::min(H + 2, Y(z))};
    }
    bandBetween(c, lo.data(), hi.data(), m.size(), [&](size_t i) { return withAlpha(pitch(i, m.size()), 0.24f); });
  }
  if (style == Filled)
    runs(m, [&](const std::vector<SkPoint>& r, size_t from) {
      std::vector<SkPoint> z(r);
      for (SkPoint& q : z) q.fY = H;
      bandBetween(c, r.data(), z.data(), r.size(), [&](size_t i) { return withAlpha(pitch(from + i, m.size()), 0.3f); });
    });
  if (style == Bars && !m.empty()) {
    const float bw = K / (float)std::log(std::pow(2, 1 / 3.0)), step = W / std::floor(bw);
    for (float px = 0; px < W - 1; px += step) {
      float v = kFloor, hd = kFloor;
      const size_t a = (size_t)(px / W * (float)m.size()), z = std::min(m.size(), (size_t)((px + step) / W * (float)m.size()) + 1);
      for (size_t i = a; i < z; ++i) { v = std::max(v, m[i]); hd = std::max(hd, fT[0].held[i]); }
      const SkColor col = mono ? 0xffb9bcc4 : pitchColor(px / (W - step));  // colour: the Map is a dark screen in every theme
      if (v > -130) c->drawRect(SkRect::MakeLTRB(px + 1, std::min(H, Y(v)), px + step - 1, H), fillP(col));
      if (hold && hd > -130) c->drawRect(SkRect::MakeXYWH(px + 1, Y(hd) - 1, step - 2, 1), fillP(withAlpha(col, 0.7f)));
    }
  }
  if (style == Sides) runs(fSide.avg, [&](const std::vector<SkPoint>& r, size_t) { polyline(c, r, 1.2f, mono ? 0xff8a8d95 : 0xffff8a1f); });  // colour: the Map is a dark screen in every theme
  for (size_t i = fT.size(); i-- > 0;) {
    const Trace& t = fT[i];
    if (t.avg.empty() || (style == Bars && !i)) continue;
    const float k = W / (float)t.avg.size();
    if (hold && !i && style != Range) {  // the dotted hold line
      std::vector<SkPoint> d;
      for (size_t q = 0; q + 2 < t.held.size(); q += 5)
        if (t.held[q] > -130 && t.held[q + 2] > -130) { d.push_back({(q + 0.5f) * k, Y(t.held[q])}); d.push_back({(q + 2.5f) * k, Y(t.held[q + 2])}); }
      SkPaint p = lineP(withAlpha(x.th.ink, 0.45f), 0.75f);
      p.setAntiAlias(true);
      if (!d.empty()) c->drawPoints(SkCanvas::kLines_PointMode, {d.data(), d.size()}, p);
    }
    // the curve: a band of triangles, not a stroked path (arrange/polyline.h: the path took most of this view's time)
    runs(t.avg, [&](const std::vector<SkPoint>& r, size_t from) {
      if (i) polyline(c, r, 1, withAlpha(mono ? 0xff9a9da5 : t.src.color, 0.85f));  // colour: the Map is a dark screen in every theme
      else if (style == Sides) polyline(c, r, 1.3f, mono ? 0xffe4e4e6 : 0xff25b8e8);  // colour: the Map is a dark screen in every theme
      else polylineOf(c, r.data(), r.size(), 1.3f, [&](size_t q) { return pitch(from + q, t.avg.size()); });
    });
  }
  if (style == Sides && W > 110) {
    f.setSize(9);
    utf8::draw(c, "Mid", 4, y0 + 10, f, fillP(mono ? 0xffe4e4e6 : 0xff25b8e8));  // colour: the Map is a dark screen in every theme
    utf8::draw(c, "Side", 28, y0 + 10, f, fillP(mono ? 0xff8a8d95 : 0xffff8a1f));  // colour: the Map is a dark screen in every theme
  }
  paintRef(c, x, W, Y);
  c->restore();
  if (!strip) return;
  // the piano strip and the names of the strongest notes
  c->drawRect(SkRect::MakeXYWH(0, H, W, strip), fillP(ui::wellGround(0xff080a0e)));
  auto hz = [](double m) { return 440 * std::pow(2, (m - 69) / 12); };
  f.setSize(7);
  const float sw = X(hz(61)) - X(hz(60));
  for (int m = 16; m <= 135; ++m) {
    const float xa = X(hz(m - 0.5)), xb = X(hz(m + 0.5));
    const int pc = m % 12;
    if (sw >= 1.6f) {
      const bool blk = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
      if (!blk) c->drawRect(SkRect::MakeLTRB(xa, H, xb, H + strip), fillP(SkColorSetARGB(18, 255, 255, 255)));
      else c->drawRect(SkRect::MakeLTRB(xa, H, xb, H + strip * 0.58f), fillP(SkColorSetARGB(190, 0, 0, 0)));
    }
    if (pc) continue;
    c->drawRect(SkRect::MakeXYWH(std::round(xa), H, 1, strip), fillP(SkColorSetARGB(70, 255, 255, 255)));
    const std::string t = noteName(m);
    if (xa + 4 + utf8::width(f, t) < W) utf8::draw(c, t, xa + 3, H + 7.5f, f, fillP(SkColorSetARGB(110, 255, 255, 255)));
  }
  std::vector<Peak> pk = fPeaks;
  std::sort(pk.begin(), pk.end(), [](const Peak& p, const Peak& q) { return p.hz < q.hz; });
  float ends[2] = {-1e9f, -1e9f};
  for (const Peak& p : pk) {
    const float px = X(p.hz), tw = utf8::width(f, p.name) + 6;
    int r = px - tw / 2 > ends[0] + 2 ? 0 : 1;
    if (r == 1 && px - tw / 2 <= ends[1] + 2) r = 0;
    ends[r] = px + tw / 2;
    const float ly = H - 2 - r * 9, lx = std::clamp(px, tw / 2, W - tw / 2);
    c->drawRect(SkRect::MakeXYWH(lx - tw / 2, ly - 7.5f, tw, 9), fillP(SkColorSetARGB(199, 5, 7, 12)));
    utf8::draw(c, p.name, lx - tw / 2 + 3, ly, f, fillP(0xffe8ecf4));
    c->drawRect(SkRect::MakeXYWH(px - 0.75f, H, 1.5f, strip), fillP(0xffffffff));
  }
}

}  // namespace fn::ui
