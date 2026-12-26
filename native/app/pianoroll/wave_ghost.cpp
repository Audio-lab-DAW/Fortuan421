// Fortuan Native (task NTE): what the note editor shows at its bottom left, as in the old web app (its task PRV): how
// velocity looks (in its lane, canvas_lane.cpp; on the notes: plain, brightness, level line, heat colour) and the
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
#include "song/pad_slide.h"

namespace fn::ui {

namespace {
constexpr double kCells = 192;  // peaks per beat
MenuItem headline(const char* l) { MenuItem m; m.label = l; m.head = true; return m; }
}  // namespace

// =====================================================================================================================
// menus
std::vector<MenuItem> PianoRoll::viewItems() {
  auto row = [this](const std::vector<std::pair<int, const char*>>& names, int* field) {
    MenuItem r;
    r.label = names[0].second;
    r.chips = true;
    for (auto [i, name] : names) {
      MenuItem k;
      k.label = name;
      k.check = k.keep = true;
      k.checked = *field == i;
      k.run = [this, field, i = i] { *field = i; settingsChanged(); fCanvas->invalidate(); };
      r.kids.push_back(k);
    }
    return r;
  };
  std::vector<MenuItem> out;
  song::Song* S = fS->song();
  if (int t = -1, ci = -1; laneKey == "pt" && S && S->findClip(clipId, t, ci)) {  // which dial the slide moves
    if (MenuItem m = song::padSlideItem(S->value().get("tracks").at((size_t)t), [this, id = S->tracks[(size_t)t].id](const fm::Value& v) {
          song::Song* S = fS->song();
          if (const int t = S ? S->trackIndex(id) : -1; t >= 0 && S->setTrackDevices(t, "slide", v, false)) fS->edited(true);
        }); !m.label.empty()) out.push_back(std::move(m));
    else out.push_back(headline("This instrument has no slide on the pads"));
  }
  for (MenuItem& m : std::vector<MenuItem>{headline("The lane shows"), row({{4, "Flags"}, {5, "Ribbon"}, {6, "Dots"}, {0, "Bars"}, {1, "Lines"}, {2, "Stems"}, {3, "Heat"}}, &velView),
          headline("Notes show velocity"), row({{0, "Plain"}, {1, "Brightness"}, {2, "Level line"}, {3, "Heat colour"}}, &noteView)}) out.push_back(std::move(m));
  return out;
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
  if (window()) window()->wakeSheet();  // the glass is due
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

void PrCanvas::drawWaveIn(SkCanvas* c, const SkRect& r, SkColor ink) {  // the loudness while the note sounds, rising from its bottom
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
  c->drawPath(p, fillP(ink));
  ++waveDrawn;
}

void PrCanvas::drawLevelLine(SkCanvas* c, const SkRect& r, double v) {
  if (rowH < 8 || r.width() < 6) return;
  const float y = std::round(r.bottom() - 3);
  c->drawRect(SkRect::MakeXYWH(r.left() + 2, y, r.width() - 4, 2), fillP(0x8c000000));
  c->drawRect(SkRect::MakeXYWH(r.left() + 2, y, std::max(1.f, (r.width() - 4) * (float)v), 2), fillP(0xe6ffffff));
}

}  // namespace fn::ui
