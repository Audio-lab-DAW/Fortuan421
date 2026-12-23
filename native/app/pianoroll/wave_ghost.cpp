// Fortuan Native (task NTE): what the note editor shows at its bottom left, as in the old web app (its task PRV): how
// velocity looks (in its lane: tabs, lines, stems, heat; on the notes: plain, brightness, level line, heat colour) and the
// wave ghost, a picture of how the clip sounds drawn behind or inside the notes.
// The wave is one background render of this clip alone by 421Thalamus, half a second after the last change and only while
// the song stands (Engine::BounceJob::background: play or a reload cancels it). It is measured on a worker thread and kept
// as peaks per 1/192 beat; the canvas draws it as one path, only when the notes are painted anyway.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <functional>

#include "ai/audio.h"
#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "include/core/SkPath.h"
#include "pianoroll/pic_look.h"
#include "pianoroll/piano_roll.h"

namespace fn::ui {

namespace {
constexpr double kCells = 192;  // peaks per beat
MenuItem headline(const char* l) { MenuItem m; m.label = l; m.head = true; return m; }
}  // namespace

// =====================================================================================================================
// menus
std::vector<MenuItem> PianoRoll::viewItems() {
  auto row = [this](const std::vector<const char*>& names, int* field) {
    MenuItem r;
    r.label = names[0];
    r.chips = true;
    for (int i = 0; i < (int)names.size(); ++i) {
      MenuItem k;
      k.label = names[i];
      k.check = k.keep = true;
      k.checked = *field == i;
      k.run = [this, field, i] { *field = i; settingsChanged(); fCanvas->invalidate(); };
      r.kids.push_back(k);
    }
    return r;
  };
  return {headline("Velocity lane"), row({"Tabs", "Lines", "Stems", "Heat"}, &velView),
          headline("Notes show velocity"), row({"Plain", "Brightness", "Level line", "Heat colour"}, &noteView)};
}

void PianoRoll::viewMenu(SkPoint at) { openMenu(*window(), viewItems(), at); }

std::vector<MenuItem> PianoRoll::waveItems() {
  std::vector<MenuItem> it = {headline("Wave ghost: see how the clip sounds")};
  const char* n[] = {"Off", "Behind the notes", "Behind each note", "Inside the notes"};
  for (int i = 0; i < 4; ++i) {
    MenuItem m;
    m.label = n[i];
    m.check = true;
    m.checked = waveMode == i;
    m.run = [this, i] { setWave(i); };
    it.push_back(m);
  }
  if (waveMode == 1 || waveMode == 2) {
    it.push_back(headline("See-through"));
    MenuItem r;
    r.label = "See-through";
    r.chips = true;
    for (int p : {4, 8, 13, 20, 30, 45}) {
      MenuItem k;
      k.label = std::to_string(p) + "%";
      k.check = k.keep = true;
      k.checked = std::lround(waveAlpha * 100) == p;
      k.run = [this, p] { waveAlpha = p / 100.0; settingsChanged(); fCanvas->invalidate(); };
      r.kids.push_back(k);
    }
    it.push_back(r);
  }
  if (waveMode && fWave.plugin) it.push_back(headline("A plug-in's sound can't be drawn"));
  return it;
}

void PianoRoll::waveMenu(SkPoint at) { openMenu(*window(), waveItems(), at); }

void PianoRoll::setWave(int mode) {
  waveMode = std::clamp(mode, 0, 3);
  settingsChanged();
  waveTouch();
  fCanvas->invalidate();
}

// =====================================================================================================================
// the render
void PianoRoll::waveTouch() {  // the clip or its sound may have changed
  if (!waveNow() || clipId.empty() || hidden() || stepClip || !window()) return;
  fWave.want = true;
  fWave.due = now() + 0.45;
  if (!fWave.busy) wakeAt(fWave.due);
}

void PianoRoll::wake(double t) {
  if (!fWave.want || fWave.busy) return;
  if (!waveNow() || clipId.empty() || hidden()) { fWave.want = false; return; }
  if (t < fWave.due - 1e-3) { wakeAt(fWave.due); return; }
  if (fS->playing() || fS->mapRendering) { fWave.due = t + 1.5; wakeAt(fWave.due); return; }
  waveRun();
}

void PianoRoll::waveRun() {
  namespace fs = std::filesystem;
  fWave.want = false;
  song::Song* S = fS->song();
  int ti, ci;
  if (!S || !S->findClip(clipId, ti, ci)) return;
  song::Engine::BounceJob j;
  j.rate = 48000;
  j.scene = S->clipScene(ti, ci, j.rate, S->audioDir(), &fWave.plugin);
  if (j.scene.empty()) { fWave.pk.clear(); fWave.key.clear(); fCanvas->invalidate(); return; }
  song::Song::AutoArgs aa;
  aa.only = {trackId};
  j.autoList = S->autoListJson(aa);
  const std::string key = clipId + "|" + std::to_string(clipOff) + "|" + std::to_string(clipLen) + "|" +
                          std::to_string(std::hash<std::string>{}(j.scene)) + "|" + std::to_string(std::hash<std::string>{}(j.autoList));
  if (key == fWave.key) return;  // sounds the same: the picture stands
  std::error_code ec;
  const fs::path dir = fs::temp_directory_path(ec) / "fortuan-wave";
  fs::create_directories(dir, ec);
  j.out = (dir / "clip.wav").string();
  j.from = clipStart;
  j.to = clipStart + clipLen;
  j.tail = 0;
  j.background = true;
  fWave.busy = true;
  ++fWave.runs;
  const double start = clipStart, len = clipLen, off = clipOff, bpm = std::max(1.0, S->bpm);
  fS->engine().bounce(j, dir.string(), [this, key, id = clipId, start, len, off, bpm, map = S->tempo, out = j.out](bool ok, std::string) {
    if (!ok) {  // play or an edit came first: again when it is quiet
      fWave.busy = false;
      if (++fWave.fails < 20) { fWave.want = true; fWave.due = now() + 1.5; wakeAt(fWave.due); }
      return;
    }
    fWave.fails = 0;
    fWave.done = std::async(std::launch::async, [key, id, start, len, off, bpm, map, out] {
      WavePeaks w;
      w.key = key;
      w.clip = id;
      w.off = off;
      ai::Audio a;
      std::string err;
      if (ai::readWav(out, a, err) && a.frames()) {
        const float *L = a.L(), *R = a.R();
        const size_t n = (size_t)std::ceil(len * kCells);
        w.lin.assign(n, 0);
        auto frame = [&](double b) { return (size_t)std::max(0.0, (map.on() ? map.span(start, start + b) : b * 60 / bpm) * a.sr); };
        float mx = 1e-6f;
        for (size_t i = 0, s = 0; i < n; ++i) {
          const size_t e = std::min(a.frames(), frame((i + 1) / kCells));
          for (; s < e; ++s) w.lin[i] = std::max(w.lin[i], std::fabs(L[s]) + std::fabs(R[s]));
          mx = std::max(mx, w.lin[i]);
        }
        w.pk = w.lin;
        for (size_t i = 0; i < n; ++i) { w.lin[i] /= mx; w.pk[i] = std::sqrt(w.lin[i]); }  // a gentle curve: quiet tails still show
      }
      std::error_code e2;
      std::filesystem::remove(out, e2);
      return w;
    });
  });
  animate();  // tick() polls for the answer
}

bool PianoRoll::tick(double) {
  if (std::exchange(fRoomNew, false)) place();
  if (!fWave.busy) return false;
  if (!fWave.done.valid()) { fS->engine().poll(); return fWave.busy; }
  if (fWave.done.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return true;
  static_cast<WavePeaks&>(fWave) = fWave.done.get();
  fWave.busy = false;
  if (fWave.want) wakeAt(fWave.due);
  fCanvas->invalidate();
  return false;
}

float PianoRoll::wavePeak(double b0, double b1, bool linear) const {
  const std::vector<float>& P = linear ? fWave.lin : fWave.pk;
  if (P.empty()) return 0;
  const long n = (long)P.size(), i0 = std::max(0L, (long)std::floor((b0 - fWave.off) * kCells));
  const long i1 = std::min(n, std::max(i0 + 1, (long)std::ceil((b1 - fWave.off) * kCells)));
  float m = 0;
  for (long i = i0; i < i1; ++i) m = std::max(m, P[i]);
  return m;
}

// =====================================================================================================================
// the canvas
SkColor velHeat(double v) {  // blue (soft) to red (loud)
  const int i = std::clamp((int)std::lround(v * 127), 0, 127);
  const float l = (48 + 12.f * i / 127) / 100, s = 0.8f;  // hue, saturation, lightness -> hue, saturation, value
  const float val = l + s * std::min(l, 1 - l);
  const SkScalar hsv[3] = {225 - 220.f * i / 127, 2 * (1 - l / val), val};
  return SkHSVToColor(hsv);
}

SkRect PrCanvas::viewBtn() const {
  if (!fR->velLane || fR->laneKey != "vel" || laneH() < 50) return SkRect::MakeEmpty();
  if (const SkRect v = velBtn(); !v.isEmpty()) return SkRect::MakeXYWH(v.right() + 4, v.top(), KEYW - 6, 16);
  return SkRect::MakeXYWH(3, bounds().height() - 20, KEYW - 6, 16);
}
SkRect PrCanvas::velBtn() const {
  if (!fR->inClip) return SkRect::MakeEmpty();
  // in the lane only its arrow: the lane's name is written over the keys column
  return fR->velLane ? SkRect::MakeXYWH(KEYW + 5, gridBottom() + 7, 20, 16) : SkRect::MakeXYWH(KEYW + 5, gridBottom() - 21, 64, 16);
}
SkRect PrCanvas::waveBtn() const {
  if (fR->inClip) return SkRect::MakeEmpty();
  // with the lane hidden it stays at the bottom left, over the notes
  return fR->velLane ? SkRect::MakeXYWH(3, gridBottom() + 17, 22, 14) : SkRect::MakeXYWH(KEYW + 4, gridBottom() - 19, 22, 15);
}

void PrCanvas::drawViewBtns(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const SkColor over = mix(th.panel, th.ink, 0.88f);  // over notes or bars: solid
  if (const SkRect b = velBtn(); !b.isEmpty()) {
    c->drawRoundRect(b, 5, 5, fillP(over));
    const float cx = b.left() + 10, cy = b.centerY(), d = fR->velLane ? 1.5f : -1.5f;
    SkPath v;
    v.moveTo(cx - 3, cy - d); v.lineTo(cx, cy + d); v.lineTo(cx + 3, cy - d);
    SkPaint p = lineP(th.lab, 1.2f);
    p.setAntiAlias(true);
    c->drawPath(v, p);
    if (!fR->velLane) textAt(c, x, "Velocity", b.left() + 18, b.bottom() - 4.5f, 9.5f, th.lab, false, true);
  }
  if (const SkRect b = waveBtn(); !b.isEmpty()) {
    const bool on = fR->waveMode != 0;
    c->drawRoundRect(b, 4, 4, fillP(on ? withAlpha(th.accent, 0.35f) : fR->velLane ? withAlpha(th.ink, 0.08f) : mix(th.panel, th.ink, 0.88f)));
    static constexpr float H[] = {1, 3, 5, 2.4f, 4, 1.6f};
    SkPaint p = lineP(on ? th.ink : th.lab, 1.2f);
    p.setAntiAlias(true);
    for (int i = 0; i < 6; ++i) {
      const float px = b.centerX() - 6.25f + i * 2.5f;
      c->drawLine(px, b.centerY() - H[i], px, b.centerY() + H[i], p);
    }
  }
  if (const SkRect b = viewBtn(); !b.isEmpty()) {
    static const char* N[] = {"Tabs", "Lines", "Stems", "Heat"};
    c->drawRoundRect(b, fR->inClip ? 5 : 4, fR->inClip ? 5 : 4, fillP(fR->inClip ? over : withAlpha(th.ink, 0.08f)));
    textAt(c, x, N[fR->velView], b.left() + 5, b.bottom() - 4.5f, 9.5f, th.lab);
    SkPath v;
    v.moveTo(b.right() - 11, b.centerY() - 1.5f); v.lineTo(b.right() - 8, b.centerY() + 1.5f); v.lineTo(b.right() - 5, b.centerY() - 1.5f);
    SkPaint p = lineP(th.lab, 1.2f);
    p.setAntiAlias(true);
    c->drawPath(v, p);
  }
}

bool PrCanvas::viewBtnDown(SkPoint p) {
  const SkRect o = winRect();
  if (const SkRect b = viewBtn(); b.contains(p.x(), p.y())) { fR->viewMenu({o.left() + b.left(), o.top() + b.bottom() + 2}); return true; }
  if (const SkRect b = waveBtn(); b.contains(p.x(), p.y())) { fR->waveMenu({o.left() + b.left(), o.top() + b.bottom() + 2}); return true; }
  return false;
}

void PrCanvas::drawWaveBehind(SkCanvas* c, float gb) {
  waveDrawn = 0;
  if ((fR->waveNow() != 1 && fR->waveNow() != 2) || !fR->waveReady()) return;
  const float W = bounds().width();
  SkPath path;
  // one closed shape from x0 to x1 around `mid`, `step` points a column
  auto shape = [&](float x0, float x1, float mid, float A, float step) {
    if (x1 - x0 < 1) return;
    std::vector<float> h;
    for (float px = x0; px < x1; px += step) h.push_back(fR->wavePeak(beatAt(px), beatAt(px + step), false) * A);
    if (*std::max_element(h.begin(), h.end()) <= 0.3f) return;
    path.moveTo(x0, mid - h[0]);
    for (size_t i = 0; i < h.size(); ++i) path.lineTo(x0 + (i + 0.5f) * step, mid - h[i]);
    for (size_t i = h.size(); i-- > 0;) path.lineTo(x0 + (i + 0.5f) * step, mid + h[i]);
    path.close();
    ++waveDrawn;
  };
  if (fR->waveMode == 1) {
    shape(std::max(KEYW, std::floor(xOf(fR->clipOff))), std::min(W, std::ceil(xOf(fR->clipOff + fR->clipLen))), RUL + (gb - RUL) / 2, (gb - RUL) * 0.42f, 2);
  } else {  // behind every note, from its start through its tail (up to half a beat, or the next note of its row)
    const auto& N = fR->notes;
    std::vector<int> ord;
    for (int i = 0; i < (int)N.size(); ++i) if (!N[i].m) ord.push_back(i);
    std::stable_sort(ord.begin(), ord.end(), [&](int a, int b) { return N[a].s > N[b].s; });
    std::array<double, 128> next;
    next.fill(1e9);
    for (int i : ord) {  // from the last note back: the row's next start is known
      const pr::Note& n = N[i];
      double& nx = next[std::clamp(n.p, 0, 127)];
      const double e = std::min(nx, n.s + n.l + 0.5);
      nx = n.s;
      const float y = yOf(n.p), x0 = std::max(KEYW, std::ceil(xOf(n.s))), x1 = std::min(W, xOf(e));
      if (x1 <= KEYW || x0 >= W || y > gb || y + rowH < RUL) continue;
      shape(x0, x1, y + rowH / 2, std::max(4.f, rowH * 1.25f) * float(0.35 + 0.65 * n.v), 1);
    }
  }
  SkPaint p = fillP(withAlpha(fR->color, (float)fR->waveAlpha));
  p.setAntiAlias(true);
  c->drawPath(path, p);
}

void PrCanvas::drawWaveIn(SkCanvas* c, const SkRect& r) {  // the loudness while the note sounds, rising from its bottom
  if (fR->waveNow() != 3 || !fR->waveReady() || rowH < 8 || r.width() < 4) return;
  const float x0 = std::max(KEYW, std::ceil(r.left())), x1 = std::min(bounds().width(), r.right());
  if (x1 - x0 < 1) return;
  SkPath p;
  p.moveTo(x0, r.bottom());
  for (float px = x0; px < x1; px += 1) {
    const float y = r.bottom() - fR->wavePeak(beatAt(px), beatAt(px + 1), true) * (r.height() - 1);
    p.lineTo(px, y);
    p.lineTo(std::min(px + 1, x1), y);
  }
  p.lineTo(x1, r.bottom());
  p.close();
  c->drawPath(p, fillP(0x6b000000));
  ++waveDrawn;
}

void PrCanvas::drawLevelLine(SkCanvas* c, const SkRect& r, double v) {
  if (rowH < 8 || r.width() < 6) return;
  const float y = std::round(r.bottom() - 3);
  c->drawRect(SkRect::MakeXYWH(r.left() + 2, y, r.width() - 4, 2), fillP(0x8c000000));
  c->drawRect(SkRect::MakeXYWH(r.left() + 2, y, std::max(1.f, (r.width() - 4) * (float)v), 2), fillP(0xe6ffffff));
}

// the notes of the velocity lane at x: the ones starting there, or (the looks as wide as the note) the last one started
std::vector<int> PrCanvas::velHits(float px) const {
  const auto& N = fR->notes;
  std::vector<int> h;
  for (int i = 0; i < (int)N.size(); ++i) if (std::fabs(xOf(N[i].s) - px) < 5) h.push_back(i);
  if (!h.empty() || fR->velView == 2) return h;
  const double b = beatAt(px);
  double last = -1e9;
  for (const auto& n : N) if (b >= n.s && b < n.s + n.l) last = std::max(last, n.s);
  for (int i = 0; i < (int)N.size(); ++i) if (N[i].s == last && b < N[i].s + N[i].l) h.push_back(i);
  return h;
}

void PrCanvas::drawVelBars(SkCanvas* c, const Ctx& x) {
  const float top = gridBottom(), bot = bounds().height() - 4, W = bounds().width(), H = laneH() - 12;
  const int m = fR->velView;
  const SkColor acc = x.th.accent;
  struct Bar { int i; float x, w, top; bool sel; };
  std::vector<Bar> B;
  const auto& N = fR->notes;
  for (int i = 0; i < (int)N.size(); ++i) {
    const float bx = xOf(N[i].s) + 1, bw = std::max(3.f, float(N[i].l * ppb) - 3);
    if (bx > W || bx + bw < KEYW) continue;
    B.push_back({i, bx, bw, std::round(top + 6 + float(1 - N[i].v) * H), i < (int)fR->sel.size() && fR->sel[i] != 0});
  }
  // loud ones first, so soft ones stay in sight; the selected ones on top
  std::stable_sort(B.begin(), B.end(), [&](const Bar& a, const Bar& b) { return a.sel != b.sel ? b.sel : N[a.i].v > N[b.i].v; });
  std::vector<float> lamps;  // selected velocities light the ones within 160 points
  for (const Bar& b : B) if (b.sel) lamps.push_back(b.x + b.w / 2);
  std::sort(lamps.begin(), lamps.end());
  auto lit = [&](const Bar& b) {
    if (lamps.empty() || lamps.size() > 64 || b.sel) return 0.f;
    const float cx = b.x + b.w / 2;
    auto it = std::lower_bound(lamps.begin(), lamps.end(), cx);
    float d = 1e9f;
    if (it != lamps.end()) d = *it - cx;
    if (it != lamps.begin()) d = std::min(d, cx - *std::prev(it));
    return d < 160 ? 1 - d / 160 : 0.f;
  };
  std::vector<SkPoint> txt;
  const auto R = [&](float l, float t, float w, float h, SkColor col, float a) { if (h > 0) c->drawRect(SkRect::MakeXYWH(l, t, w, h), fillP(withAlpha(col, a))); };
  auto dot = [&](float cx, float cy, float r, SkColor col, float a) { SkPaint p = fillP(withAlpha(col, a)); p.setAntiAlias(true); c->drawCircle(cx, cy, r, p); };
  for (const Bar& b : B) {
    const pr::Note& n = N[b.i];
    const float bh = bot - b.top, a = n.m ? 0.35f : 1.f, li = lit(b);
    const SkColor col = m == 3 ? velHeat(n.v) : b.sel ? acc : fR->color;
    if (b.sel && lamps.size() <= 64) {  // a soft light around the selected ones
      if (m == 2) { dot(b.x + 0.75f, b.top, 8, acc, 0.08f); dot(b.x + 0.75f, b.top, 5.5f, acc, 0.16f); }
      else if (m == 1) { R(b.x - 3, b.top - 5, b.w + 6, 10, acc, 0.07f); R(b.x - 1, b.top - 3, b.w + 2, 6, acc, 0.14f); }
      else { R(b.x - 4, b.top - 4, b.w + 8, bh + 4, acc, 0.06f); R(b.x - 2, b.top - 2, b.w + 4, bh + 2, acc, 0.11f); }
    }
    switch (m) {
      case 1: R(b.x, b.top - 1, b.w, 2, col, a); R(b.x, b.top + 1, 1, bh - 1, col, a * (0.35f + 0.3f * li)); break;
      case 2: { const float q = a * (b.sel ? 1 : 0.8f + 0.2f * li); R(b.x, b.top, 1.5f, bh, col, q); dot(b.x + 0.75f, b.top, 3, col, q); break; }
      case 3:
        R(b.x, b.top, b.w, bh, col, a * 0.85f);
        if (b.sel && bh > 1) c->drawRect(SkRect::MakeXYWH(b.x + 0.5f, b.top + 0.5f, b.w - 1, bh - 1), lineP(withAlpha(acc, a)));
        break;
      default:
        R(b.x, b.top, b.w, bh, col, a * (b.sel ? 0.3f : 0.22f + 0.12f * li));
        if (bh > 1) c->drawRect(SkRect::MakeXYWH(b.x + 0.5f, b.top + 0.5f, b.w - 1, bh - 1), lineP(withAlpha(col, a * 0.8f)));
        R(b.x, b.top, b.w, 1.5f, col, a);
        if (b.w >= 30 && bh >= 14) {  // its value, where there is room
          const float ty = b.top + 11;
          if (b.sel || std::none_of(txt.begin(), txt.end(), [&](SkPoint q) { return std::fabs(q.x() - b.x) < 30 && std::fabs(q.y() - ty) < 11; })) {
            txt.push_back({b.x, ty});
            textAt(c, x, std::to_string((int)std::lround(n.v * 127)), b.x + 3, ty, 9.5f, x.th.ink);
          }
        }
    }
    if (li > 0.02f) {
      if (m == 2) dot(b.x + 0.75f, b.top, 3, acc, a * 0.7f * li);
      else { if (m != 1) R(b.x, b.top, b.w, bh, acc, a * 0.14f * li); R(b.x, b.top - 1, b.w, 1.5f, acc, a * 0.85f * li); }
    }
  }
}

}  // namespace fn::ui
