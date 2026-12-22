// Fortuan Native (task MWV): the Map's wave and spectrum, see map_wave.h. Numbers and colours are the web app's
// (8264f85b: lfSgDraw, lfSgRec, INS.spec, NI_hrDraw).
#include "arrange/map_wave.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "../../dsp/al_fft.h"
#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "core/ui/materials.h"
#include "include/core/SkImage.h"
#include "include/core/SkPath.h"

namespace fn::ui {

// ============================================================================================ the wave

const char* MapWave::styleName(int s) { return s == Bars ? "Bars" : s == Outline ? "Outline" : "Line"; }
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
  for (size_t i = 0; i < n; ++i) {
    const int64_t c = (int64_t)std::floor(t.pos + i * per);
    if (c != t.cur) {
      if (t.cur != INT64_MIN) {
        auto q = [](float v) { return (int8_t)std::lround(std::clamp(v, -1.f, 1.f) * 127); };
        Cell v{q(t.mn), q(t.mx), q(t.mid), uint8_t(std::max(t.mx, -t.mn) >= 0.999f ? 3 : 1)};
        for (int64_t k = std::max(t.cur, c - 4); k < c; ++k) t.put(k, v);
      }
      t.cur = c;
      t.mn = t.mx = t.mid = t.amax = 0;
    }
    const float a = lr[2 * i] / 32767.f, b = lr[2 * i + 1] / 32767.f, m = (a + b) / 2;
    t.mn = std::min({t.mn, a, b});
    t.mx = std::max({t.mx, a, b});
    if (std::fabs(m) > t.amax) { t.amax = std::fabs(m); t.mid = m; }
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
  if (fLastDraw >= 0 && t > fLastDraw && t - fLastDraw < 1.0 / HistoryView::fps - 0.002) return true;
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
  rect(mid, mid + 1, SkColorSetARGB(18, 255, 255, 255));  // the centre line, only where there is sound history
  if (q.clip && clipMarks) rect(0, h, SkColorSetARGB(71, 255, 45, 85));
  // the colour is the middle one of three neighbours, so no single column stands out as a line
  const float a = p.has && nx.has ? std::max(std::min(p.a, q.a), std::min(std::max(p.a, q.a), nx.a)) : q.a;
  const int step = a >= 0.999f ? 15 : std::min(15, (int)(std::pow(std::max(0.f, a), 0.7f) * 16));
  const SkColor col = heat ? HistoryView::heatColor((step + 0.5f) / 16) : 0xffe8ecf4;
  auto yT = [&](const Col& v) { return mid - std::min(1.f, v.mx) * A; };
  auto yB = [&](const Col& v) { return mid - std::max(-1.f, v.mn) * A; };
  const float t = yT(q), b = yB(q);
  if (style == Bars) {
    rect(t, std::max(b, t + 1), col);
  } else if (style == Outline) {
    const float pt = p.has ? yT(p) : t, pb = p.has ? yB(p) : b;
    rect(std::min(t, pt) - w / 2, std::max(t, pt) + w / 2, col);
    rect(std::min(b, pb) - w / 2, std::max(b, pb) + w / 2, col);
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
          c->drawRect(SkRect::MakeXYWH(lx, 0, 1, b.height()), fillP(withAlpha(x.th.accent, 0.45f)));
          if (lx - last > 26) {
            const std::string t = std::to_string(k + 1);
            c->drawSimpleText(t.data(), t.size(), SkTextEncoding::kUTF8, lx + 3, 27, f, fillP(withAlpha(x.th.accent, 0.85f)));
            last = lx;
          }
        }
        if (per > 1 || !beatLines) continue;
        const song::SigPt& g = G.at(a);
        for (int i = barLines ? 1 : 0; i < g.n; ++i)
          c->drawRect(SkRect::MakeXYWH(float((std::llround((a + i * 4.0 / g.d) / bpp) - left) * px), 0, 1, b.height()), fillP(SkColorSetARGB(26, 255, 255, 255)));
      }
    } else if (per)
      for (int64_t q = (int64_t)std::ceil(b0 / per) * per; q <= b1; q += per) {
        const float lx = float((std::llround(q / bpp) - left) * px);
        const bool bar = q % 4 == 0;
        if (bar && barLines) {
          c->drawRect(SkRect::MakeXYWH(lx, 0, 1, b.height()), fillP(withAlpha(x.th.accent, 0.45f)));
          if (lx - last > 26) {
            const std::string t = std::to_string(q / 4 + 1);
            c->drawSimpleText(t.data(), t.size(), SkTextEncoding::kUTF8, lx + 3, 27, f, fillP(withAlpha(x.th.accent, 0.85f)));
            last = lx;
          }
        } else if (beatLines) {
          c->drawRect(SkRect::MakeXYWH(lx, 0, 1, b.height()), fillP(SkColorSetARGB(26, 255, 255, 255)));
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
    if (hx >= -2 && hx <= b.width() + 2) c->drawRect(SkRect::MakeXYWH(hx, 0, std::max(1.f, px), b.height()), fillP(0xff3ecf8e));
  }
  if (b.height() >= 34) {
    const double sec = b.width() / (90 * zoom);
    char t[32];
    std::snprintf(t, sizeof t, sec < 1 ? "%.2f s" : sec < 10 ? "%.1f s" : "%.0f s", sec);
    const float tw = f.measureText(t, std::strlen(t), SkTextEncoding::kUTF8);
    c->drawSimpleText(t, std::strlen(t), SkTextEncoding::kUTF8, b.width() - tw - 4, b.height() - 4, f, fillP(SkColorSetARGB(102, 255, 255, 255)));
    if (!fLive && fSongT.chunks.empty()) {
      const char* e = "Play the song to draw its wave";
      SkFont g = f;
      g.setSize(11);
      const float ew = g.measureText(e, std::strlen(e), SkTextEncoding::kUTF8);
      c->drawSimpleText(e, std::strlen(e), SkTextEncoding::kUTF8, b.centerX() - ew / 2, b.centerY() - 4, g, fillP(SkColorSetARGB(90, 255, 255, 255)));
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
  if (d != 0) zoomBy(std::exp(d * (e.pinch ? 0.012 : 0.0035)), p.x());
  return true;
}

// ============================================================================================ the spectrum

namespace {
constexpr double kLo = 20, kHi = 20000;
constexpr float kFloor = -240, kRange = 72, kTilt = 4.5f;
std::string noteName(double hz) {
  static const char* n[12] = {"C", "C♯", "D", "D♯", "E", "F", "F♯", "G", "G♯", "A", "A♯", "B"};
  const double m = 69 + 12 * std::log2(hz / 440);
  const int r = (int)std::lround(m), c = (int)std::lround((m - r) * 100);
  return std::string(n[((r % 12) + 12) % 12]) + std::to_string((int)std::floor(r / 12.0) - 1) + (c > 0 ? " +" : " ") + std::to_string(c) + " c";
}
}  // namespace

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
  invalidate();
}

void MapSpectrum::feed(const std::string& id, const std::vector<int16_t>& s, int ch, double rate, double now) {
  auto it = std::find_if(fT.begin(), fT.end(), [&](const Trace& t) { return t.src.id == id; });
  if (it == fT.end() || s.empty()) return;
  fRate = rate;
  bool sound = false;
  for (size_t i = 0; i + ch <= s.size(); i += ch) {
    const float v = ch == 2 ? (s[i] + s[i + 1]) / 65534.f : s[i] / 32767.f;
    if (std::fabs(v) > 1e-4f) sound = true;
    it->ring[it->w++ % kN] = v;
  }
  if (!sound) return;
  it->last = now;
  it->fresh = true;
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
    if (!isNear) { fPeaks.push_back(p); fPeaks.back().name = noteName(p.hz); }
  }
}

bool MapSpectrum::tick(double t) {
  if (hidden()) { fTicking = false; return false; }
  if (fLastTick >= 0 && t - fLastTick < 1 / 30.0 - 0.002) return true;  // 30 a second is enough for a meter
  const double dt = fLastTick < 0 ? 0 : std::clamp(t - fLastTick, 0.0, 0.25);
  fLastTick = t;
  float top = kFloor;
  bool alive = false;
  for (size_t i = 0; i < fT.size(); ++i) {
    if (fT[i].fresh || t - fT[i].last > 0.2) analyse(fT[i], i == 0, dt);
    if (t - fT[i].last < 0.3) alive = true;
    for (float v : fT[i].held) { if (v > fTop - kRange) alive = true; if (!i) top = std::max(top, v); }  // below the picture's edge it may rest
  }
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

void MapSpectrum::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const float W = b.width(), strip = b.height() >= 70 && W >= 200 ? 10 : 0, H = b.height() - strip;
  if (W < 20 || H < 10) return;
  const float K = (float)std::log(kHi / kLo);
  auto X = [&](double f) { return W * (float)std::log(f / kLo) / K; };
  auto Y = [&](float db) { return H * (fTop - db) / kRange; };
  SkFont f = x.text.mono();
  if (grid) {
    f.setSize(8);
    const struct { double hz; const char* n; } g[3] = {{100, "100"}, {1000, "1k"}, {10000, "10k"}};
    for (auto& q : g) {
      const float gx = std::floor(X(q.hz));
      c->drawRect(SkRect::MakeXYWH(gx, 0, 1, H), fillP(SkColorSetARGB(22, 255, 255, 255)));
      if (gx + 4 + f.measureText(q.n, std::strlen(q.n), SkTextEncoding::kUTF8) < W) c->drawSimpleText(q.n, std::strlen(q.n), SkTextEncoding::kUTF8, gx + 3, 24, f, fillP(SkColorSetARGB(80, 255, 255, 255)));
    }
    for (int i = 1; i < 4; ++i) c->drawRect(SkRect::MakeXYWH(0, std::floor(H * i / 4), W, 1), fillP(SkColorSetARGB(14, 255, 255, 255)));
  }
  c->save();
  c->clipRect(SkRect::MakeWH(W, H));
  for (size_t i = fT.size(); i-- > 0;) {
    const Trace& t = fT[i];
    if (t.avg.empty()) continue;
    const float k = W / (float)t.avg.size();
    if (hold) {  // the dotted hold line
      std::vector<SkPoint> d;
      for (size_t q = 0; q + 2 < t.held.size(); q += 5)
        if (t.held[q] > -130 && t.held[q + 2] > -130) { d.push_back({(q + 0.5f) * k, Y(t.held[q])}); d.push_back({(q + 2.5f) * k, Y(t.held[q + 2])}); }
      SkPaint p = lineP(withAlpha(t.src.color, i ? 0.45f : 0.7f), 0.75f);
      p.setAntiAlias(true);
      if (!d.empty()) c->drawPoints(SkCanvas::kLines_PointMode, {d.data(), d.size()}, p);
    }
    SkPath path;
    bool on = false;
    for (size_t q = 0; q < t.avg.size(); ++q) {
      if (t.avg[q] < -130) { on = false; continue; }
      const SkPoint pt{(q + 0.5f) * k, Y(t.avg[q])};
      if (on) path.lineTo(pt); else path.moveTo(pt);
      on = true;
    }
    SkPaint p = lineP(withAlpha(t.src.color, i ? 0.85f : 1.f), 1);
    p.setAntiAlias(true);
    c->drawPath(path, p);
  }
  c->restore();
  if (!strip) return;
  // the piano strip and the names of the strongest notes
  c->drawRect(SkRect::MakeXYWH(0, H, W, strip), fillP(0xff080a0e));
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
    const std::string t = "C" + std::to_string(m / 12 - 1);
    if (xa + 4 + f.measureText(t.data(), t.size(), SkTextEncoding::kUTF8) < W) c->drawSimpleText(t.data(), t.size(), SkTextEncoding::kUTF8, xa + 3, H + 7.5f, f, fillP(SkColorSetARGB(110, 255, 255, 255)));
  }
  std::vector<Peak> pk = fPeaks;
  std::sort(pk.begin(), pk.end(), [](const Peak& p, const Peak& q) { return p.hz < q.hz; });
  float ends[2] = {-1e9f, -1e9f};
  for (const Peak& p : pk) {
    const float px = X(p.hz), tw = f.measureText(p.name.data(), p.name.size(), SkTextEncoding::kUTF8) + 6;
    int r = px - tw / 2 > ends[0] + 2 ? 0 : 1;
    if (r == 1 && px - tw / 2 <= ends[1] + 2) r = 0;
    ends[r] = px + tw / 2;
    const float ly = H - 2 - r * 9, lx = std::clamp(px, tw / 2, W - tw / 2);
    c->drawRect(SkRect::MakeXYWH(lx - tw / 2, ly - 7.5f, tw, 9), fillP(SkColorSetARGB(199, 5, 7, 12)));
    c->drawSimpleText(p.name.data(), p.name.size(), SkTextEncoding::kUTF8, lx - tw / 2 + 3, ly, f, fillP(0xffe8ecf4));
    c->drawRect(SkRect::MakeXYWH(px - 0.75f, H, 1.5f, strip), fillP(0xffffffff));
  }
}

}  // namespace fn::ui
