#include "spectral/view.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

#include "include/core/SkBitmap.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkImage.h"
#include "include/core/SkPaint.h"
#include "include/core/SkRRect.h"
#include "include/core/SkPathBuilder.h"
#include "include/effects/SkDashPathEffect.h"

#include "ai/net.h"
#include "yoga/Yoga.h"

namespace fn::spectral {
using namespace ui;
using frame::Json;

namespace {
SpectralEditor* gEditor = nullptr;
constexpr double kF0 = 30;  // lowest frequency drawn

Json& child(Json& j, const std::string& k) {
  if (j.type != Json::Obj) j = Json::object();
  for (auto& kv : j.o) if (kv.first == k) return kv.second;
  j.o.emplace_back(k, Json::object());
  return j.o.back().second;
}
void erase(Json& j, const std::string& k) {
  j.o.erase(std::remove_if(j.o.begin(), j.o.end(), [&](auto& kv) { return kv.first == k; }), j.o.end());
}
std::string fmt(const char* f, double v) { char b[64]; std::snprintf(b, sizeof b, f, v); return b; }
std::string hz(double f) { return f >= 1000 ? fmt("%.1f kHz", f / 1000) : fmt("%.0f Hz", f); }

// 256 colours from silence to loud: night blue, violet, orange, the track's colour, pale yellow (the page's cdrLut)
std::vector<SkColor> heatTable(SkColor track) {
  const float at[6] = {0, .28f, .5f, .72f, .88f, 1};
  const SkColor st[6] = {0xff06070c, 0xff1e1848, 0xff7a3458, 0xfff09646, track, 0xfffffbe8};
  std::vector<SkColor> r(256);
  for (int i = 0; i < 256; ++i) {
    const float u = i / 255.f;
    int j = 0;
    while (j < 4 && at[j + 1] < u) ++j;
    const float f = std::clamp((u - at[j]) / (at[j + 1] - at[j]), 0.f, 1.f);
    auto ch = [&](U8CPU a, U8CPU b) { return (U8CPU)std::lround(a + ((float)b - (float)a) * f); };
    r[(size_t)i] = SkColorSetRGB(ch(SkColorGetR(st[j]), SkColorGetR(st[j + 1])), ch(SkColorGetG(st[j]), SkColorGetG(st[j + 1])), ch(SkColorGetB(st[j]), SkColorGetB(st[j + 1])));
  }
  return r;
}

const char* opName(const std::string& op) { return op == "heal" ? "Heal" : op == "erase" ? "Erase" : "Attenuate"; }
SkColor opColor(const std::string& op) { return op == "heal" ? 0xff6fe0a0 : op == "erase" ? 0xffff8f6b : 0xffffd35a; }
std::string opText(const Edit& e) { return e.op == "att" ? fmt("Attenuate \u2212%.0f dB", e.db) : opName(e.op); }
std::string noteOf(double f) {
  static const char* nm[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  const int m = (int)std::lround(69 + 12 * std::log2(std::max(1.0, f) / 440));
  return m < 0 || m > 140 ? "" : nm[m % 12] + std::to_string(m / 12 - 1);
}

// how the picture is drawn: kept while the app runs, for every clip
struct Look { bool linear = false; double floorDb = -100; };
Look& look() { static Look l; return l; }

// one worker for the pictures, so a long recording never holds up the window
ai::Jobs& jobs() { static ai::Jobs j(1); return j; }

// what the worker makes of a clip: levels per column and row (0..255), the wave, what Repair found
struct Picture {
  int w = 0, h = 0;
  std::vector<uint8_t> level;
  std::vector<std::pair<float, float>> wave;
  RepairInfo info;
  double ms = 0;
};

struct PictureAsk {
  std::shared_ptr<const Chans> audio;
  Json sp;
  double sr = 48000, spb = 24000, b0 = 0, b1 = 4, floorDb = -100;
  bool linear = false;
};

std::shared_ptr<Picture> drawPicture(const PictureAsk& q, ai::Jobs::Cancel cancel) {
  const auto t0 = std::chrono::steady_clock::now();
  auto out = std::make_shared<Picture>();
  Chans a = *q.audio;
  out->info = repairStage(a, q.sr, q.sp);  // the clip as it sounds: repair (stage 50), then the spectral edits (stage 55)
  if (cancel) return nullptr;
  spectralStage(a, q.sr, q.sp, q.spb);
  if (cancel) return nullptr;
  const int64_t L = (int64_t)a[0].size(), lo = std::clamp<int64_t>(std::llround(q.b0 * q.spb), 0, L), hi = std::clamp<int64_t>(std::llround(q.b1 * q.spb), lo, L);
  const int n = fftSizeOf(q.sp), rows = 320;
  const Spectrogram S = spectrogram(a, q.sr, n, (int)std::max<int64_t>(n / 8, (hi - lo) / 2400 + 1), lo, hi);
  if (S.frames > 0) {
    out->w = S.frames; out->h = rows;
    out->level.resize((size_t)S.frames * rows);
    const double ny = q.sr / 2;
    for (int r = 0; r < rows; ++r) {
      auto f = [&](int y) { const double u = 1.0 - (double)y / rows; return q.linear ? ny * u : kF0 * std::pow(ny / kF0, u); };
      const int k0 = std::clamp((int)std::floor(f(r + 1) * n / q.sr), 0, S.bins - 1), k1 = std::clamp((int)std::ceil(f(r) * n / q.sr), k0, S.bins - 1);
      for (int x = 0; x < S.frames; ++x) {
        float m = 0;
        for (int k = k0; k <= k1; ++k) m = std::max(m, S.at(x, k));
        const double db = 10 * std::log10(std::max(1e-12f, m));
        out->level[(size_t)r * S.frames + x] = (uint8_t)std::lround(255 * std::clamp(1 - db / q.floorDb, 0.0, 1.0));
      }
    }
  }
  const int cols = (int)std::min<int64_t>(2400, hi - lo);
  for (int i = 0; i < cols; ++i) {
    std::pair<float, float> p{0, 0};
    for (auto& c : a)
      for (int64_t k = lo + (hi - lo) * i / cols; k < lo + (hi - lo) * (i + 1) / cols; ++k) { p.first = std::min(p.first, c[(size_t)k]); p.second = std::max(p.second, c[(size_t)k]); }
    out->wave.push_back(p);
  }
  out->ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
  return out;
}

class EditorBox;

// ---- the picture: bar ruler, frequencies on the left, the spectrogram with the shapes, the wave under it
class SpecCanvas : public View {
 public:
  explicit SpecCanvas(EditorBox* ed) : fEd(ed) { clips = true; scrolls = 7; cursor = Cursor::Cross; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  bool canFocus() const override { return true; }
  void hoverChanged() override { if (!hovered() && !fHoverText.empty()) { fHoverText.clear(); invalidate(top()); } }
  bool dragsLayer(SkPoint) const override { return false; }
  std::string describe() const override { return "spectrum picture"; }
  SkRect plot() const { return bare ? bounds() : SkRect::MakeLTRB(kLeft, kTop, std::max(kLeft + 10, bounds().width() - 6), std::max(kTop + 10, bounds().height() - 72)); }
  SkRect top() const { return SkRect::MakeWH(bounds().width(), kTop); }
  bool bare = false;                     // laid over the clip: only the picture, the arrangement scrolls and zooms
  std::function<void(SkCanvas*)> over;   // drawn last (the song's playhead)
  double xb(float x) const { const SkRect P = plot(); return fB0 + (fB1 - fB0) * (x - P.left()) / P.width(); }
  float bx(double b) const { const SkRect P = plot(); return P.left() + (float)((b - fB0) / std::max(1e-9, fB1 - fB0) * P.width()); }
  double yh(float y) const {
    const SkRect P = plot();
    const double u = 1.0 - std::clamp((y - P.top()) / P.height(), 0.f, 1.f);
    return look().linear ? fNy * u : kF0 * std::pow(fNy / kF0, u);
  }
  float hy(double f) const {
    const SkRect P = plot();
    const double u = look().linear ? f / fNy : std::log(std::max(kF0, f) / kF0) / std::log(fNy / kF0);
    return P.top() + (float)((1.0 - u) * P.height());
  }
  void setView(double b0, double b1) {
    const double all = fHi - fLo, span = std::clamp(b1 - b0, std::min(0.05, all), all);
    b0 = std::clamp(b0, fLo, std::max(fLo, fHi - span));
    if (bare && b0 == fB0 && b0 + span == fB1) return;
    fB0 = b0; fB1 = b0 + span;
    invalidate();
    moved();
  }
  void headMoved(double from, double to) {
    for (double b : {from, to}) if (b >= fB0 && b <= fB1) invalidate(SkRect::MakeXYWH(bx(b) - 2, 0, 5, bounds().height()));
  }
  void clearHover() { fHoverText.clear(); }
  double strongest(double b, double f) const;  // the loudest frequency within a semitone of f at beat b
  std::shared_ptr<Picture> pic;
  sk_sp<SkImage> img;
  double fLo = 0, fHi = 4;       // the clip's part of its recording, beats
  double fB0 = 0, fB1 = 4, fNy = 24000;
  bool fDrag = false;

 private:
  static constexpr float kLeft = 46, kTop = 24;
  void moved();
  SkPath shapePath(const Edit& e) const;
  EditorBox* fEd;
  SkPoint fDown{0, 0};
  bool fShift = false, fMovedEdit = false;  // the drag moves an edit
  Edit fFrom;              // the edit as it was at mouse down
  std::string fHoverText;
};

class EditorBox : public Box {
 public:
  EditorBox(SpectralModel& m, std::string id) : Box(Box::Panel2, 8, true), fM(m), fId(std::move(id)) {
    width(980).padding(12).gap(8);
    outset = 14;
    floats = true;  // fitTo() is asked before every layout
  }
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape) {
      if (has()) select(-1); else closeMe();
      return true;
    }
    bool mine = false;
    for (View* v = window()->focused(); v; v = v->parent()) mine = mine || v == this;
    if (!mine) return false;
    if ((e.key == Key::Delete || e.key == Key::Backspace) && fSelE >= 0) { removeEdit(fSelE); return true; }
    if (fOnClose && (e.key == Key::Delete || e.key == Key::Backspace)) { if (fHasSel) apply(fDepth >= 60 ? "erase" : "att"); return true; }  // never the clip under it
    if (e.key == Key::Z && e.mods == kPrimary && fHasSel && !fCanvas->fDrag) { strokeBack(); return true; }
    if (!fOnClose && e.key == Key::Space && !e.mods) { if (playing()) stop(); else play(); return true; }
    if (!e.mods)
      for (auto [k, t] : {std::pair{Key::R, "box"}, {Key::T, "time"}, {Key::F, "freq"}, {Key::H, "harm"}, {Key::B, "brush"}, {Key::L, "lasso"}})
        if (e.key == k) { setTool(t); return true; }
    if (e.key == Key::A && (e.mods & kPrimary)) { selectAll(); return true; }
    return false;
  }
  bool ownsSpace() const override { return !fOnClose; }  // the window plays its clip; the picture in the clip leaves Space to the song
  // a low window: the picture gets lower first
  void fitTo(SkSize s) override {
    if (fOnClose) return;
    const float h = std::clamp(s.height() - 390, 200.f, 400.f);
    if (h == fPicH || !fCanvas) return;
    fPicH = h;
    fCanvas->height(h);
    fWantPill = true;
    wakeAt(now());
  }

  void build();
  void load();       // audio + sp from the model, then rebuild
  void rebuild() { render(); lists(); }
  void render();     // asks the worker for the picture of the clip as it sounds
  void take(std::shared_ptr<Picture> p);
  void colour();     // the picture's levels in the track's colours
  void lists();      // the edits list and the repair panel
  void pill();       // the small bar under the selection
  void songChanged();
  bool tick(double t) override {
    jobs().pump();
    if (fPlayAt >= 0) {
      const double was = head();
      fNow = t;
      if (head() >= fCanvas->fHi) stop();
      fCanvas->headMoved(was, head());
    }
    return fBusy || fWantPlay || fPlayAt >= 0;
  }
  // Play: the clip as it sounds, from the window's own play head
  double head() const { return fPlayAt < 0 ? fPos : std::min(fCanvas->fHi, fPos + std::max(0.0, fNow - fPlayAt) * fSr / fSpb); }
  bool playing() const { return fPlayAt >= 0 || fWantPlay; }
  void play() {
    stop();
    if (fPos < fCanvas->fLo || fPos >= fCanvas->fHi - .02) setHead(fCanvas->fLo);
    fWantPlay = true;
    const int job = ++fPlayJob;
    jobs().run([this, job, audio = fAudio, sp = fSp, sr = fSr, spb = fSpb, a = fPos, b = fCanvas->fHi](ai::Jobs::Cancel cancel) -> std::function<void()> {
      Chans x = *audio;
      repairStage(x, sr, sp);
      if (!cancel) spectralStage(x, sr, sp, spb);
      const int64_t L = (int64_t)x[0].size(), s0 = std::clamp<int64_t>(std::llround(a * spb), 0, L), s1 = std::clamp<int64_t>(std::llround(b * spb), s0, L);
      for (auto& c : x) c = std::vector<float>(c.begin() + s0, c.begin() + s1);
      return [this, job, sr, x = std::move(x)] {
        if (!gEditor || !View::alive(this) || !fWantPlay || job != fPlayJob) return;
        fWantPlay = false;
        fM.preview(x, sr);
        fPlayAt = fNow = now();
        animate();
      };
    });
    fPlay->setText("Stop");
    animate();
  }
  void stop() {
    if (!playing()) return;
    fPos = head();
    fPlayAt = -1;
    fWantPlay = false;
    fM.previewStop();
    fPlay->setText("Play");
  }
  void setHead(double b) { const double was = head(); fPos = std::clamp(b, fCanvas->fLo, fCanvas->fHi); fCanvas->headMoved(was, fPos); }
  std::function<void()> fOnClose;  // set = laid over the clip (embedSpectral): its owner takes it away
  std::function<void()> fOnState;  // the tool or the selection changed
  void closeMe() { stop(); if (fOnClose) fOnClose(); else window()->closeLayer(this); }
  // the model gets the change now; the picture (and the lists, when `lists`) follow at the next frame, so a widget is
  // never rebuilt from inside its own callback
  void writeSp(const std::string& label, bool withLists = true) {
    fWriting = true;
    fM.setSp(fId, fSp, label);
    fM.heard(!withLists);
    fWriting = false;
    fWantRender = true;
    fWantLists = fWantLists || withLists;
    soon();
  }
  void soon() { fWantPill = true; wakeAt(now()); }
  void wake(double) override { flush(); }
  void flush() {
    bool r = fWantRender, l = fWantLists, p = fWantPill;
    fWantRender = fWantLists = fWantPill = false;
    if (r) render();
    if (l) lists();
    if (p) pill();
  }
  void setTool(const std::string& t) {
    fTool = t;
    if (fWave) setWave(false);
    for (auto& [k, b] : fToolBtns) b->setOn(k == t);
    fBrush->setHidden(t != "brush");
    fTones->setHidden(t != "harm");
    if (fOnState) fOnState();
    relayout();
  }
  void setWave(bool on) {
    fWave = on;
    if (on && fHasSel) select(-1);
    fWaveBtn->setOn(on);
    fSpecBtn->setOn(!on);
    fCanvas->clearHover();
    fCanvas->invalidate();
    soon();
  }
  // the selection is a new shape or one of the edits
  bool has() const { return fHasSel || fSelE >= 0; }
  Edit cur() const {
    if (fHasSel || fSelE < 0) return fSel;
    const auto E = parseEdits(fSp, false);
    return fSelE < (int)E.size() ? E[(size_t)fSelE] : Edit();
  }
  // the shape being drawn joins (or cuts) the ones before it
  void stroke(bool ok) {
    std::vector<Edit> p = fBase;
    if (ok) p.push_back(fStroke);
    fHasSel = !p.empty();
    fSel = fHasSel ? joined(std::move(p)) : Edit();
  }
  void strokeBack() {  // Ctrl+Z in the window: the last shape
    fBase = partsOf(fSel);
    fBase.pop_back();
    stroke(false);
    refreshButtons();
    fCanvas->invalidate();
    soon();
  }
  void select(int i) {
    fHasSel = false;
    fSelE = i;
    fWantLists = true;
    refreshButtons();
    fCanvas->invalidate();
    soon();
  }
  void selectAll() {
    fSelE = -1;
    fSel = Edit();
    fSel.t0 = fCanvas->fLo; fSel.t1 = fCanvas->fHi; fSel.f0 = 0; fSel.f1 = fCanvas->fNy;
    fHasSel = true;
    refreshButtons();
    fCanvas->invalidate();
    soon();
  }
  void setEdit(int i, const Edit& e) { Json& ed = child(fSp, "edits"); if (i >= 0 && i < (int)ed.a.size()) ed.a[(size_t)i] = editJson(e); }
  void removeEdit(int i) {
    Json& ed = child(fSp, "edits");
    if (i < 0 || i >= (int)ed.a.size()) return;
    ed.a.erase(ed.a.begin() + i);
    fSelE = -1;
    writeSp("Delete spectral edit");
    refreshButtons();
    fCanvas->invalidate();
  }
  void switchEdit(int i, bool on) {
    Json& ed = child(fSp, "edits");
    if (i < 0 || i >= (int)ed.a.size()) return;
    ed.a[(size_t)i].set("on", on);
    writeSp(on ? "Spectral edit on" : "Spectral edit off");
    fCanvas->invalidate();
  }
  bool before() const { const Json* e = fSp.find("eab"); return e && ((e->type == Json::Bool && e->b) || (e->type == Json::Num && e->n != 0)); }
  void setBefore(bool on) {
    if (on == before()) return;
    if (on) fSp.set("eab", true); else erase(fSp, "eab");
    writeSp("Before / after");
    refreshButtons();
  }
  bool apply(const std::string& op);
  bool doExtract();
  bool hear(bool without = false);
  void learnNoise();
  std::vector<float> selectionPrint() const;  // empty = nothing selected, or too short
  void viewMenu();
  void detailMenu();
  void refreshButtons() {
    for (Button* b : fSelBtns) b->setEnabled(has());
    fSelLabel->setText(has() ? where(cur()) : "Select a sound in the picture (drag), then Heal, Attenuate or Erase. Shift adds a shape (or starts on top of an edit), Alt takes one away.");
    fBefore->setOn(before());
    fAfter->setOn(!before());
    fDetail->setText("Detail " + std::to_string(fftSizeOf(fSp)) + " \u25be");
  }
  static std::string kindOf(const Edit& e) { return e.k == "harm" ? "Harmonics" : e.k == "brush" ? "Brush" : e.k == "lasso" ? "Lasso" : e.k == "sel" ? std::to_string(e.parts.size()) + " shapes" : "Box"; }
  std::string barOf(double b) const { return fM.barText(fId, b); }
  std::string where(const Edit& e) const {
    double b0, b1, h0, h1;
    e.bounds(b0, b1, h0, h1, fSr);
    const std::string bar = barOf(b0);
    return (e.k == "harm" ? "Harmonics of " + hz(e.f) : kindOf(e)) + " · " + (bar.empty() ? "" : "bar " + bar + " · ") + fmt("%.2f", (b0 - fCanvas->fLo) * fSpb / fSr) + "–" +
           fmt("%.2f s", (b1 - fCanvas->fLo) * fSpb / fSr) + " · " + hz(std::max(0.0, h0)) + "–" + hz(h1);
  }

  SpectralModel& fM;
  std::string fId;
  std::shared_ptr<const Chans> fAudio;
  double fSr = 48000, fSpb = 24000;
  Json fSp = Json::object();
  Edit fSel, fStroke;        // the selection; the shape being drawn
  std::vector<Edit> fBase;   // what was selected before that shape
  bool fHasSel = false, fWave = false;
  int fSelE = -1;  // the selected edit
  std::string fTool = "box";
  double fDepth = 40, fLastMs = 0;
  SpecCanvas* fCanvas = nullptr;
  Label *fTitle = nullptr, *fSelLabel = nullptr, *fStatus = nullptr;
  std::vector<std::pair<std::string, Button*>> fToolBtns;
  std::vector<Button*> fSelBtns;
  Button *fWaveBtn = nullptr, *fSpecBtn = nullptr, *fBefore = nullptr, *fAfter = nullptr, *fDetail = nullptr;
  Button* fPlay = nullptr;
  View *fBrush = nullptr, *fTones = nullptr;  // the brush's size, how many harmonics: shown with their tool
  double fBrushPt = 10, fPos = 0, fPlayAt = -1, fNow = 0;  // fPlayAt: when the sound started, -1 = still
  int fHarm = 8, fPlayJob = 0;
  bool fWantPlay = false;
  View *fEditList = nullptr, *fRepair = nullptr;
  Box* fPill = nullptr;
  float fPicH = 0;
  int fSeq = 0;
  RepairInfo fInfo;
  bool fWantRender = false, fWantLists = false, fWantPill = false, fBusy = false, fAgain = false, fWriting = false;
};

// one line of the edits list: a click selects the edit
class EditRow : public View {
 public:
  EditRow(EditorBox* e, int i) : fEd(e), fI(i) { row().alignItems(1).gap(6).padding(2, 6); cursor = Cursor::Point; }
  void paint(SkCanvas* c, const Ctx& x) override {
    if (fI != fEd->fSelE && !hovered()) return;
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(withAlpha(x.th.ink, fI == fEd->fSelE ? .14f : .06f));
    c->drawRoundRect(bounds(), 6, 6, p);
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind != PointerEvent::Down || e.button != 0) return false;
    fEd->fCanvas->focus();
    fEd->select(fI);
    return true;
  }
  bool dragsLayer(SkPoint) const override { return false; }
  std::string describe() const override { return "spectral edit " + std::to_string(fI + 1); }

 private:
  EditorBox* fEd;
  int fI;
};

void SpecCanvas::moved() { fEd->soon(); }

SkPath SpecCanvas::shapePath(const Edit& e) const {
  SkPathBuilder b;
  if (e.k == "harm") {
    for (int i = 1; i <= e.n && e.f * i < fNy; ++i) {
      const float y0 = hy(e.f * i * std::pow(2.0, e.w / 12)), y1 = hy(e.f * i * std::pow(2.0, -e.w / 12));
      b.addRect(SkRect::MakeLTRB(bx(e.t0), y0, bx(e.t1), std::max(y1, y0 + 2)));
    }
  } else if (e.k == "brush") {
    for (auto& q : e.pts) {
      const float cx = bx(q.first), cy = hy(q.second), rx = std::max(1.f, bx(q.first + e.rt) - cx), ry = std::max(1.f, cy - hy(q.second * std::pow(2.0, e.rf)));
      b.addOval(SkRect::MakeLTRB(cx - rx, cy - ry, cx + rx, cy + ry));
    }
  } else if (e.k == "lasso") {
    for (size_t i = 0; i < e.pts.size(); ++i) {
      const SkPoint p{bx(e.pts[i].first), hy(e.pts[i].second)};
      if (i) b.lineTo(p); else b.moveTo(p);
    }
    if (!e.pts.empty()) b.close();
  } else {
    b.addRect(SkRect::MakeLTRB(bx(e.t0), hy(e.f1), bx(e.t1), hy(e.f0)));
  }
  return b.detach();
}

void SpecCanvas::paint(SkCanvas* c, const Ctx& x) {
  const EditorBox& E = *fEd;
  const SkRect P = plot(), all = bounds();
  const bool wave = E.fWave;
  const SkColor col = E.fM.color(E.fId);
  SkPaint p;
  p.setColor(x.th.display);
  c->drawRect(all, p);
  SkFont f = x.text.ui();
  f.setSize(10);
  SkPaint t;
  t.setAntiAlias(true);
  auto line = [&](float x0, float y0, float x1, float y1, float a) {
    SkPaint l;
    l.setColor(withAlpha(x.th.ink, a));
    c->drawRect(SkRect::MakeLTRB(x0, y0, x1, y1), l);
  };
  auto drawWave = [&](float mid, float half) {
    if (!pic || pic->wave.empty()) return;
    SkPaint w;
    w.setColor(withAlpha(col, .85f));
    const double n = (double)pic->wave.size(), gain = dbToGain(E.fM.gainDb(E.fId));
    for (float px = P.left(); px < P.right(); px += 1) {
      const double a = (xb(px) - fLo) / (fHi - fLo) * n, b = (xb(px + 1) - fLo) / (fHi - fLo) * n;
      float mn = 0, mx = 0;
      for (int k = std::max(0, (int)a); k < std::min((int)n, std::max((int)a + 1, (int)b)); ++k) { mn = std::min(mn, pic->wave[(size_t)k].first); mx = std::max(mx, pic->wave[(size_t)k].second); }
      const float up = std::min(half, (float)(mx * gain) * half), dn = std::min(half, (float)(-mn * gain) * half);
      c->drawRect(SkRect::MakeXYWH(px, mid - up, 1, std::max(1.f, up + dn)), w);
    }
  };
  // the bars over the picture, and what is under the pointer
  t.setColor(withAlpha(x.th.ink, .6f));
  const double px4 = (bx(fB0 + 4) - bx(fB0));
  const int every = px4 < 24 ? 4 : 1;
  float lastText = -100;
  if (!bare) for (double b = std::ceil(fB0 - 1e-6); b <= fB1 + 1e-6; b += every) {
    const float X = std::round(bx(b));
    const std::string bar = E.barOf(b);
    const bool first = bar.size() > 2 && bar.compare(bar.size() - 2, 2, ".1") == 0;
    line(X, P.top() - (first ? 9 : 5), X + 1, P.top(), first ? .35f : .14f);
    if (first && X - lastText > 34 && X < P.right() - 170) { c->drawString(bar.substr(0, bar.size() - 2).c_str(), X + 3, P.top() - 11, f, t); lastText = X; }
  }
  if (!bare && !fHoverText.empty()) c->drawString(fHoverText.c_str(), P.right() - f.measureText(fHoverText.data(), fHoverText.size(), SkTextEncoding::kUTF8), P.top() - 11, f, t);
  auto shade = [&](const Edit& e) {  // Wave view: an edit is a band of time
    double b0, b1, h0, h1;
    e.bounds(b0, b1, h0, h1, fNy * 2);
    SkPaint s;
    s.setColor(withAlpha(opColor(e.op), e.on ? .19f : .08f));
    c->drawRect(SkRect::MakeLTRB(std::max(P.left(), bx(b0)), P.top(), std::min(P.right(), bx(b1)), all.bottom() - 6), s);
  };
  auto drawHead = [&] {
    const double b = E.head();
    if (b >= fB0 && b <= fB1) line(std::round(bx(b)), P.top() - 6, std::round(bx(b)) + 1, all.bottom() - 6, .9f);
  };
  const auto edits = parseEdits(E.fSp, false);
  if (wave) {
    const float mid = (P.top() + all.bottom() - 6) / 2, half = (all.bottom() - 6 - P.top()) / 2 - 4;
    line(P.left(), std::round(mid), P.right(), std::round(mid) + 1, .08f);
    drawWave(mid, half);
    for (auto& e : edits) shade(e);
    drawHead();
    return;
  }
  if (img) {
    const float iw = (float)img->width();
    const SkRect src = SkRect::MakeLTRB((float)((fB0 - fLo) / (fHi - fLo) * iw), 0, (float)((fB1 - fLo) / (fHi - fLo) * iw), (float)img->height());
    c->drawImageRect(img, src, P, SkSamplingOptions(SkFilterMode::kLinear), nullptr, SkCanvas::kFast_SrcRectConstraint);
  } else {
    c->drawString("Drawing the frequencies\u2026", P.left() + 12, P.top() + 22, f, t);
  }
  t.setColor(withAlpha(x.th.ink, .65f));
  std::vector<double> marks = {50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000};
  if (look().linear) { marks.clear(); for (double fr = 2000; fr < fNy; fr += 2000) marks.push_back(fr); }
  for (double fr : marks) {
    if (fr >= fNy) break;
    const float y = std::round(hy(fr));
    line(P.left(), y, P.right(), y + 1, .09f);
    const std::string s = fr >= 1000 ? fmt("%.0fk", fr / 1000) : fmt("%.0f", fr);
    c->drawString(s.c_str(), bare ? P.left() + 4 : P.left() - 6 - f.measureText(s.data(), s.size(), SkTextEncoding::kUTF8), bare ? y - 2 : y + 3, f, t);
  }
  if (noteRuler()) {  // task NGP7: the harmonic ruler
    static const char* nm[] = {"C", "A"};
    for (int oct = 0; oct <= 9; ++oct)
      for (int k = 0; k < 2; ++k) {
        const int midi = 12 * (oct + 1) + (k ? 9 : 0);
        const double fr = 440 * std::pow(2.0, (midi - 69) / 12.0);
        if (fr < kF0 || fr >= fNy) continue;
        const float y = hy(fr);
        SkPaint l;
        l.setColor(withAlpha(x.th.accent, k ? 0.18f : 0.35f));
        c->drawLine(P.right() - 34, y, P.right(), y, l);
        const std::string s = std::string(nm[k]) + std::to_string(oct);
        c->drawString(s.c_str(), P.right() - 30, y - 2, f, t);
      }
  }
  if (!bare) { drawWave(all.bottom() - 36, 29); drawHead(); }
  // the edits (op colours; off = faint) and the selection (white dashed, harmonics blue)
  SkAutoCanvasRestore keep(c, true);
  c->clipRect(P);
  std::function<void(const Edit&, SkColor, bool, bool, float)> shape = [&](const Edit& e, SkColor k, bool dashed, bool fill, float width) {
    if (e.k == "sel") {  // the fill of what is left, then each outline (taken away: faint)
      SkPaint veil;
      veil.setAlphaf(.2f);
      c->saveLayer(P, &veil);
      for (const Edit& q : e.parts) {
        SkPaint s;
        s.setAntiAlias(true);
        s.setColor(k | 0xff000000);
        if (q.sub) s.setBlendMode(SkBlendMode::kClear);
        c->drawPath(shapePath(q), s);
      }
      c->restore();
      for (const Edit& q : e.parts) if (q.k != "brush") shape(q, withAlpha(k, (q.sub ? .45f : 1.f) * (float)SkColorGetA(k) / 255), dashed || q.sub, false, q.sub ? 1.f : width);
      return;
    }
    const SkPath path = shapePath(e);
    SkPaint s;
    s.setAntiAlias(true);
    if (fill) { s.setColor(withAlpha(k, .2f)); c->drawPath(path, s); }
    if (e.k == "brush") return;
    s.setStyle(SkPaint::kStroke_Style);
    s.setStrokeWidth(width);
    s.setColor(k);
    if (dashed) { const SkScalar iv[] = {5, 4}; s.setPathEffect(SkDashPathEffect::Make(iv, 0)); }
    c->drawPath(path, s);
  };
  for (size_t i = 0; i < edits.size(); ++i) {
    const Edit& e = edits[i];
    const bool sel = (int)i == E.fSelE;
    const SkColor k = sel ? 0xffffffff : withAlpha(opColor(e.op), e.on ? 1.f : .35f);
    shape(e, k, e.op == "att" && !sel, e.k == "brush", sel ? 1.5f : 1.f);
    double b0, b1, h0, h1;
    e.bounds(b0, b1, h0, h1, fNy * 2);
    const std::string s = e.op == "heal" ? "healed" : e.op == "erase" ? "erased" : fmt("\u2212%.0f dB", e.db);
    const float X = std::max(P.left(), bx(b0)), Y = std::max(P.top() + 12, hy(h1) - 4), w = f.measureText(s.data(), s.size(), SkTextEncoding::kUTF8);
    SkPaint q;
    q.setColor(0xc00a0c13);
    c->drawRect(SkRect::MakeXYWH(X, Y - 11, w + 8, 14), q);
    q.setAntiAlias(true);
    q.setColor(k);
    c->drawString(s.c_str(), X + 4, Y, f, q);
  }
  if (E.fHasSel) shape(E.fSel, E.fSel.k == "harm" ? 0xff63ccff : 0xffffffff, true, E.fSel.k != "harm", 1.5f);
  if (!fHoverText.empty() && bare) {
    t.setColor(withAlpha(x.th.ink, .8f));
    c->drawString(fHoverText.c_str(), P.right() - 8 - f.measureText(fHoverText.data(), fHoverText.size(), SkTextEncoding::kUTF8), P.top() + 14, f, t);
  }
  if (over) over(c);
}

double SpecCanvas::strongest(double b, double f) const {
  if (!pic || pic->w < 1) return f;
  const SkRect P = plot();
  const int x = std::clamp((int)((b - fLo) / (fHi - fLo) * pic->w), 0, pic->w - 1);
  auto row = [&](double fr) { return (int)std::lround((hy(fr) - P.top()) / P.height() * pic->h); };
  const int r0 = std::clamp(row(f * std::pow(2.0, 1 / 12.0)), 0, pic->h - 1), r1 = std::clamp(row(f * std::pow(2.0, -1 / 12.0)), r0, pic->h - 1);
  int best = -1, from = r0, to = r0;
  for (int r = r0; r <= r1; ++r) {
    int s = 0;
    for (int k = std::max(0, x - 3); k <= std::min(pic->w - 1, x + 3); ++k) s += pic->level[(size_t)r * pic->w + k];
    if (s > best) { best = s; from = r; }
    if (s == best) to = r;  // rows that share a bin are equally loud: their middle
  }
  return yh(P.top() + ((from + to) / 2.f + .5f) / pic->h * P.height());
}

static int hitEdit(const std::vector<Edit>& E, const SpecCanvas& v, double b, double f) {
  const double tol = v.xb(4) - v.xb(0);
  for (int i = (int)E.size() - 1; i >= 0; --i) if (insideShape(E[(size_t)i], b, f, tol)) return i;
  return -1;
}

bool SpecCanvas::pointer(const PointerEvent& e, SkPoint p) {
  EditorBox& E = *fEd;
  const SkRect P = plot();
  if (e.kind == PointerEvent::Move && !fDrag) {
    std::string s;
    if (P.contains(p.x(), p.y())) {
      s = fmt("%.2f s", (xb(p.x()) - fLo) * E.fSpb / E.fSr);
      if (!E.fWave) s += " · " + hz(yh(p.y())) + " · " + noteOf(yh(p.y()));
    }
    if (s != fHoverText) { fHoverText = s; invalidate(top()); }
    return false;
  }
  if (e.kind == PointerEvent::Down && e.button == 0) {
    focus();
    if (E.fWave || p.y() < P.top()) {  // the ruler (or the wave): the play head
      const bool on = E.playing();
      E.stop();
      E.setHead(xb(std::clamp(p.x(), P.left(), P.right())));
      if (on) E.play();
      return true;
    }
    if (!P.contains(p.x(), p.y())) return true;
    fDown = p;
    fDrag = true;
    const double b = xb(p.x()), f = yh(p.y());
    const auto edits = parseEdits(E.fSp, false);
    // Shift adds a shape to the selection, Alt takes one away from it; Shift without a selection starts one on top of an edit
    const bool more = e.mods & (kShift | kAlt);
    const int hit = E.fTool != "brush" && !more ? hitEdit(edits, *this, b, f) : -1;
    E.fBase = more && E.fHasSel ? partsOf(E.fSel) : std::vector<Edit>();
    Edit& s = E.fStroke = Edit();
    s.sub = (e.mods & kAlt) && !E.fBase.empty();
    E.fSelE = hit;
    fShift = hit >= 0;
    if (fShift) fFrom = edits[(size_t)hit];
    s.k = E.fTool == "harm" ? "harm" : E.fTool == "brush" ? "brush" : E.fTool == "lasso" ? "lasso" : "box";
    if (E.fTool == "brush") {
      s.rt = xb((float)E.fBrushPt) - xb(0);
      s.rf = std::log2(yh(P.centerY() - (float)E.fBrushPt) / yh(P.centerY()));
    }
    if (E.fTool == "brush" || E.fTool == "lasso") s.pts.emplace_back(b, f);
    if (E.fTool == "harm") {
      s.f = strongest(b, f);
      s.n = std::clamp((int)std::floor(fNy / std::max(1.0, s.f)), 1, E.fHarm);
      s.w = .4;
    }
    E.stroke(false);
    invalidate();
    E.soon();
    return true;
  }
  if (e.kind == PointerEvent::Move && fDrag) {
    p = {std::clamp(p.x(), P.left(), P.right()), std::clamp(p.y(), P.top(), P.bottom())};
    if (fShift) {
      if (std::fabs(p.x() - fDown.x()) + std::fabs(p.y() - fDown.y()) <= 3 && !fMovedEdit) return true;
      fMovedEdit = true;
      Edit m = fFrom;
      const double db = xb(p.x()) - xb(fDown.x()), q = yh(p.y()) / std::max(1.0, yh(fDown.y()));
      moveShape(m, db, q);
      E.setEdit(E.fSelE, m);
      invalidate();
      return true;
    }
    const double ba = xb(std::min(fDown.x(), p.x())), bb = xb(std::max(fDown.x(), p.x()));
    const double fa = yh(std::max(fDown.y(), p.y())), fb = yh(std::min(fDown.y(), p.y()));
    Edit& s = E.fStroke;
    bool ok = false;
    const float wide = std::fabs(p.x() - fDown.x()), high = std::fabs(p.y() - fDown.y());
    if (E.fTool == "time") { s.t0 = ba; s.t1 = bb; s.f0 = 0; s.f1 = fNy; ok = wide >= 3; }
    else if (E.fTool == "freq") { s.t0 = fLo; s.t1 = fHi; s.f0 = fa; s.f1 = fb; ok = high >= 3; }
    else if (E.fTool == "harm") { s.t0 = ba; s.t1 = bb; ok = wide >= 3; }
    else if (E.fTool == "brush" || E.fTool == "lasso") {
      if (std::hypot(p.x() - bx(s.pts.back().first), p.y() - hy(s.pts.back().second)) >= 3) s.pts.emplace_back(xb(p.x()), yh(p.y()));
      ok = E.fTool == "brush" || s.pts.size() >= 3;
    } else { s.t0 = ba; s.t1 = bb; s.f0 = fa; s.f1 = fb; ok = wide >= 3 && high >= 3; }
    E.stroke(ok);
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Up && fDrag) {
    fDrag = false;
    if (E.fTool == "brush" && !fShift) E.stroke(true);  // a dab counts
    if (fMovedEdit) E.writeSp("Move spectral edit");
    fMovedEdit = false;
    E.fWantLists = true;
    E.refreshButtons();
    E.soon();
    invalidate();
    return true;
  }
  return e.kind == PointerEvent::Down;
}

bool SpecCanvas::scroll(const ScrollEvent& e, SkPoint p) {
  if (bare) return false;
  double at = xb(p.x()), span = fB1 - fB0;
  if (std::fabs(e.dx) > std::fabs(e.dy)) {
    double d = -e.dx / std::max(1.f, bounds().width()) * span;
    setView(fB0 + d, fB1 + d);
  } else {
    double z = std::exp(-e.dy * 0.01), ns = span * z, u = (at - fB0) / span;
    setView(at - u * ns, at - u * ns + ns);
  }
  return true;
}

// ---- the window

void EditorBox::build() {
  View* top = add<View>();
  top->row().alignItems(1).gap(8);
  fTitle = top->add<Label>("Spectrum", 3, Label::Ink, 600);
  top->add<View>()->grow();
  fStatus = top->add<Label>("", 1, Label::Mut);
  fPlay = top->add<Button>("Play", [this] { if (playing()) stop(); else play(); });
  fPlay->tip = "Play the clip from the window's play head (Space). A click above the picture moves the play head";
  top->add<Button>("−", [this] { double s = fCanvas->fB1 - fCanvas->fB0, m = (fCanvas->fB0 + fCanvas->fB1) / 2; fCanvas->setView(m - s, m + s); });
  top->add<Button>("+", [this] { double s = fCanvas->fB1 - fCanvas->fB0, m = (fCanvas->fB0 + fCanvas->fB1) / 2; fCanvas->setView(m - s / 4, m + s / 4); });
  top->add<Button>("Fit", [this] { fCanvas->setView(fCanvas->fLo, fCanvas->fHi); });
  top->add<Button>("Close", [this] { closeMe(); });

  View* tools = add<View>();
  tools->row().alignItems(1).gap(6);
  tools->add<Label>("SELECT", 1, Label::Mut, 600);
  for (auto [k, n, tp] : {std::tuple{"time", "Time", "Every frequency in a time range"}, {"freq", "Frequency", "A band over the whole clip"}, {"box", "Box", "Drag a box around a sound"},
                          {"lasso", "Lasso", "Draw around a sound"}, {"harm", "Harmonics", "Drag along a tone: picks the tone and its overtones"}, {"brush", "Brush", "Paint over a sound"}}) {
    std::string key = k;
    Button* b = tools->add<Button>(n, [this, key] { setTool(key); });
    b->tip = tp;
    fToolBtns.emplace_back(key, b);
  }
  auto size = [&](const char* n, const char* tp, double v, double lo, double hi, const char* unit, std::function<void(double)> set) {
    View* v2 = tools->add<View>();
    v2->row().alignItems(1).gap(4);
    v2->add<Label>(n, 1, Label::Lab);
    NumberField* f = v2->add<NumberField>(v, lo, hi, unit, 0);
    f->step = 1;
    f->tip = tp;
    f->onChange = std::move(set);
    return v2;
  };
  fBrush = size("Size", "Radius of the brush", fBrushPt, 2, 80, "px", [this](double v) { fBrushPt = v; });
  fTones = size("Tones", "How many overtones Harmonics picks, the tone itself included", fHarm, 1, 64, "", [this](double v) { fHarm = (int)v; });
  tools->add<View>()->grow();
  auto sel = [&](View* to, const char* n, const char* tp, std::function<void()> run) { Button* b = to->add<Button>(n, std::move(run)); b->tip = tp; fSelBtns.push_back(b); };
  sel(tools, "Hear", "Hear only the selection", [this] { hear(); });
  sel(tools, "Delete", "Turn the selection down by Depth; at 60 dB take it out", [this] { apply(fDepth >= 60 ? "erase" : "att"); });
  sel(tools, "Extract", "Copy the selected sound to a new audio track", [this] { doExtract(); });
  sel(tools, "Heal", "Fill the selection from the sound around it", [this] { apply("heal"); });
  tools->add<Label>("Depth", 1, Label::Lab);
  NumberField* depth = tools->add<NumberField>(fDepth, 6, 60, "dB", 0);
  depth->step = 1;
  depth->tip = "How far Attenuate and Delete turn the sound down";
  depth->onChange = [this](double v) {
    fDepth = v;
    Edit e = cur();
    if (fSelE >= 0 && e.op == "att") { e.db = v; setEdit(fSelE, e); writeSp("Attenuate"); }
  };

  View* more = add<View>();
  more->row().alignItems(1).gap(6);
  auto btn = [&](const char* n, const char* tp, std::function<void()> run) { Button* b = more->add<Button>(n, std::move(run)); b->tip = tp; return b; };
  more->add<Label>("VIEW", 1, Label::Mut, 600);
  fWaveBtn = btn("Wave", "The clip’s waveform", [this] { setWave(true); });
  Button* notes = btn("Notes", notesHook() ? "The clip’s notes in the Pitch Editor" : "Notes of audio clips are in the Pitch Editor", [this] {
    auto go = notesHook();
    const std::string id = fId;
    closeMe();
    if (go) go(id);
  });
  notes->setEnabled((bool)notesHook());
  fSpecBtn = btn("Spectrum", "The clip’s frequencies: select and paint sounds out", [this] { setWave(false); });
  btn("Axis ▾", "Frequency axis and the quietest level drawn", [this] { viewMenu(); });
  more->add<View>()->width(8);
  more->add<Label>("DO", 1, Label::Mut, 600);
  sel(more, "Attenuate", "Turn the selection down by Depth", [this] { apply("att"); });
  sel(more, "Erase", "Take the selection out", [this] { apply("erase"); });
  sel(more, "Hear without", "Hear the clip without the selection", [this] { hear(true); });
  btn("All", "Select all", [this] { selectAll(); });
  btn("Clear", "Clear the selection (Esc)", [this] { select(-1); });
  more->add<View>()->grow();
  fDetail = btn("Detail 2048 ▾", "Higher detail: sharper tones, softer hits", [this] { detailMenu(); });
  fBefore = btn("Before", "See and hear the clip without the edits", [this] { setBefore(true); });
  fAfter = btn("After", "See and hear the clip with the edits", [this] { setBefore(false); });

  fCanvas = add<SpecCanvas>(this);
  fCanvas->width(956).height(fPicH = 360);
  fPill = fCanvas->add<Box>(Box::Panel, 16, true);
  fPill->row().alignItems(1).justify(1).gap(2).height(32);
  fPill->setHidden(true);
  YGNodeStyleSetPositionType(fPill->node(), YGPositionTypeAbsolute);
  fSelLabel = add<Label>("", 1, Label::Lab);

  View* low = add<View>();
  low->row().gap(12);
  View* left = low->add<View>();
  left->width(330).gap(4);
  left->add<Label>("EDITS · KEPT AS SHAPES", 1, Label::Mut, 600);
  ScrollView* sv = left->add<ScrollView>();
  sv->height(190);
  fEditList = sv->content();
  fEditList->gap(2);
  View* right = low->add<View>();
  right->width(610).gap(4);
  right->add<Label>("REPAIR", 1, Label::Mut, 600);
  fRepair = right->add<View>();
  fRepair->gap(3);
  setTool("box");
  setWave(false);
}

void EditorBox::load() {
  Chans a;
  if (!fM.clipAudio(fId, a, fSr, fSpb) || a.empty() || a[0].empty()) a = Chans(1, std::vector<float>(4096, 0.f));
  fAudio = std::make_shared<const Chans>(std::move(a));
  fSp = fM.sp(fId);
  if (fSp.type != Json::Obj) fSp = Json::object();
  fTitle->setText("Spectrum · " + fM.clipName(fId));
  fCanvas->fNy = fSr / 2;
  // the clip's part of its recording
  const double all = std::max(1e-3, (*fAudio)[0].size() / fSpb);
  double b0 = 0, b1 = all;
  fM.clipRange(fId, b0, b1);
  fCanvas->fLo = std::clamp(b0, 0.0, all - 1e-3);
  fCanvas->fHi = std::clamp(b1, fCanvas->fLo + 1e-3, all);
  fPos = fCanvas->fLo;
  fCanvas->setView(fCanvas->fLo, fCanvas->fHi);
  rebuild();
}

void EditorBox::render() {
  if (fBusy) { fAgain = true; return; }
  fBusy = true;
  fStatus->setText("drawing…");
  PictureAsk q{fAudio, fSp, fSr, fSpb, fCanvas->fLo, fCanvas->fHi, look().floorDb, look().linear};
  jobs().run([this, q](ai::Jobs::Cancel cancel) -> std::function<void()> {
    auto p = drawPicture(q, cancel);
    return [this, p] { if (gEditor && View::alive(this)) take(p); };
  });
  animate();
}

void EditorBox::take(std::shared_ptr<Picture> p) {
  fBusy = false;
  if (fAgain) { fAgain = false; render(); }
  if (!p) return;
  const bool found = p->info.clicks != fInfo.clicks || p->info.humHz != fInfo.humHz;
  fInfo = p->info;
  fLastMs = p->ms;
  fCanvas->pic = std::move(p);
  colour();
  if (!fBusy) fStatus->setText(fmt("%.0f Hz", fSr) + " · " + std::to_string(fAudio->size()) + " ch");
  if (found) { fWantLists = true; soon(); }
}

void EditorBox::colour() {
  const auto& p = fCanvas->pic;
  if (!p || p->w < 1) return;
  const auto lut = heatTable(fM.color(fId));
  SkBitmap bm;
  bm.allocN32Pixels(p->w, p->h, true);
  for (int y = 0; y < p->h; ++y)
    for (int x = 0; x < p->w; ++x) *bm.getAddr32(x, y) = SkPreMultiplyColor(lut[p->level[(size_t)y * p->w + x]]);
  bm.setImmutable();
  fCanvas->img = bm.asImage();
  fCanvas->invalidate();
}

// after an undo, or a change made in the clip's devices
void EditorBox::songChanged() {
  if (fWriting || fCanvas->fDrag) return;
  if (fM.clipName(fId).empty()) { closeMe(); return; }
  Json now = fM.sp(fId);
  if (now.type != Json::Obj) now = Json::object();
  if (now.dump() == fSp.dump()) return;
  fSp = now;
  if (const Json* E = fSp.find("edits"); fSelE >= (E ? (int)E->a.size() : 0)) fSelE = -1;
  fWantRender = fWantLists = true;
  refreshButtons();
  fCanvas->invalidate();
  soon();
}

void EditorBox::viewMenu() {
  std::vector<ui::MenuItem> m;
  auto item = [&](const std::string& n, bool on, std::function<void()> run) { ui::MenuItem i; i.label = n; i.check = true; i.checked = on; i.run = std::move(run); m.push_back(std::move(i)); };
  item("Log frequency", !look().linear, [this] { look().linear = false; fWantRender = true; soon(); });
  item("Linear frequency", look().linear, [this] { look().linear = true; fWantRender = true; soon(); });
  m.push_back({"-"});
  for (double d : {-60., -80., -100., -120.}) item(fmt("Quietest level \u2212%.0f dB", -d), look().floorDb == d, [this, d] { look().floorDb = d; fWantRender = true; soon(); });
  const SkRect r = fSpecBtn->winRect();
  openMenu(*window(), std::move(m), {r.right() + 6, r.bottom() + 2});
}

void EditorBox::detailMenu() {
  std::vector<ui::MenuItem> m;
  for (int n : {1024, 2048, 4096, 8192}) {
    ui::MenuItem i;
    i.label = std::to_string(n);
    i.check = true;
    i.checked = fftSizeOf(fSp) == n;
    i.run = [this, n] { fSp.set("n", (double)n); writeSp("Spectral detail"); refreshButtons(); };
    m.push_back(std::move(i));
  }
  const SkRect r = fDetail->winRect();
  openMenu(*window(), std::move(m), {r.left(), r.bottom() + 2});
}

void EditorBox::pill() {
  fPill->clearChildren();
  const bool show = has() && !fCanvas->fDrag && !fWave;
  fPill->setHidden(!show);
  if (!show) return;
  const bool old = !fHasSel;
  const Edit e = cur();
  auto b = [&](const std::string& n, const char* tp, bool on, std::function<void()> run) { Button* k = fPill->add<Button>(n, std::move(run)); k->tip = tp; k->glows = false; k->setOn(on); };
  b("Heal", "Fill the selection from the sound around it", old && e.op == "heal", [this] { apply("heal"); });
  b(fmt("Attenuate \u2212%.0f dB", old && e.op == "att" ? e.db : fDepth), "Turn the selection down", old && e.op == "att", [this] { apply("att"); });
  b("Erase", "Take the selection out", old && e.op == "erase", [this] { apply("erase"); });
  b("Listen ▶", "Hear only this part", false, [this] { hear(); });
  if (old) {
    b(e.on ? "Switch off" : "Switch on", "", false, [this, on = e.on] { switchEdit(fSelE, !on); });
    b("Delete", "Remove this edit", false, [this] { removeEdit(fSelE); });
  }
  double b0, b1, h0, h1;
  e.bounds(b0, b1, h0, h1, fSr);
  const SkRect P = fCanvas->plot();
  const float w = old ? 448.f : 296.f;
  float y = std::min(fCanvas->hy(h0), P.bottom()) + 8;
  if (y + 34 > P.bottom()) y = std::max(P.top() + 2, fCanvas->hy(h1) - 40);
  const float x = std::clamp((fCanvas->bx(b0) + fCanvas->bx(b1)) / 2 - w / 2, P.left(), P.right() - w);
  fPill->width(w);
  YGNodeStyleSetPosition(fPill->node(), YGEdgeLeft, x);
  YGNodeStyleSetPosition(fPill->node(), YGEdgeTop, y);
  relayout();
}

void EditorBox::lists() {
  const RepairInfo& info = fInfo;
  // the edits list
  fEditList->clearChildren();
  auto E = parseEdits(fSp, false);
  if (E.empty()) fEditList->add<Label>("No edits yet. Select a sound in the picture, then Heal, Attenuate or Erase.", 1, Label::Mut)->lines(2);
  for (size_t i = 0; i < E.size(); ++i) {
    double b0, b1, h0, h1;
    E[i].bounds(b0, b1, h0, h1, fSr);
    const int k = (int)i;
    View* r = fEditList->add<EditRow>(this, k);
    r->add<Toggle>(E[i].on, [this, k](bool on) { switchEdit(k, on); });
    View* text = r->add<View>();
    text->grow().gap(1);
    Label* nm = text->add<Label>(opText(E[i]), 1, Label::Ink, 600);
    nm->setColor(opColor(E[i].op));
    const std::string bar = barOf(b0);
    text->add<Label>((bar.empty() ? fmt("%.2f s", (b0 - fCanvas->fLo) * fSpb / fSr) : "bar " + bar) + " · " + hz(std::max(0.0, h0)) + "–" + hz(h1) + " · " + kindOf(E[i]), 1, Label::Lab)->oneLine();
    r->add<Button>("✕", [this, k] { removeEdit(k); });
  }
  // the repair panel
  fRepair->clearChildren();
  const Json* rp = fSp.find("rp");
  for (auto& md : repairModules()) {
    std::string key = md.key;
    const Json* mj = rp ? rp->find(key) : nullptr;
    bool on = mj && !(mj->find("on") && mj->find("on")->type == Json::Bool && !mj->find("on")->b);
    View* r = fRepair->add<View>();
    r->row().wrap().alignItems(1).gap(6);
    r->add<Toggle>(on, [this, key](bool v) {
      Json& rpj = child(fSp, "rp");
      Json& m = child(rpj, key);
      if (m.o.empty()) m = defaultModuleJson(key);
      m.set("on", v);
      writeSp(v ? "Repair on" : "Repair off");
    });
    Label* t = r->add<Label>(md.title, 1, on ? Label::Ink : Label::Mut, 600);
    t->width(62);
    Slider* amt = r->add<Slider>(60.f);
    amt->tip = "Amount";
    amt->setValue(mj ? (float)mj->getNum("amt", 1) : 1.f);
    amt->defaultValue = 1;
    amt->onChange = [this, key](float v) { Json& m = child(child(fSp, "rp"), key); if (m.o.empty()) m = defaultModuleJson(key); m.set("amt", (double)v); writeSp("Repair amount", false); };
    const Json* pj = mj ? mj->find("p") : nullptr;
    for (auto& pd : md.params) {
      View* pair = r->add<View>();
      pair->row().alignItems(1).gap(4);
      pair->add<Label>(pd.name, 1, Label::Mut);
      double v = pj ? pj->getNum(pd.key, pd.def) : pd.def;
      NumberField* nf = pair->add<NumberField>(v, pd.lo, pd.hi, pd.unit, pd.hi - pd.lo <= 10 ? 1 : 0);
      nf->step = pd.hi - pd.lo <= 10 ? 0.1 : 1;
      std::string pk = pd.key;
      nf->onChange = [this, key, pk](double x) {
        Json& m = child(child(fSp, "rp"), key);
        if (m.o.empty()) m = defaultModuleJson(key);
        child(m, "p").set(pk, x);
        writeSp("Repair setting", false);
      };
    }
    if (key == "noise") r->add<Button>("Learn noise", [this] { learnNoise(); });
    if (key == "click" && on) r->add<Label>(std::to_string(info.clicks) + " found", 1, Label::Unit);
    if (key == "hum" && on) r->add<Label>(fmt("%.0f Hz", info.humHz), 1, Label::Unit);
  }
  refreshButtons();
  relayout();
}

bool EditorBox::apply(const std::string& op) {
  if (!has()) return false;
  Json& ed = child(fSp, "edits");
  if (ed.type != Json::Arr) ed = Json::array();
  Edit e = cur();
  if (fHasSel) {
    e.id = "e" + std::to_string(++fSeq) + "n" + std::to_string(ed.a.size());
    fSelE = (int)ed.a.size();
    ed.push(Json::object());
  }
  e.op = op;
  e.db = fDepth;
  setEdit(fSelE, e);
  erase(fSp, "eab");
  fHasSel = false;
  writeSp(std::string("Spectral ") + opName(op));
  refreshButtons();
  fCanvas->invalidate();
  return true;
}

bool EditorBox::doExtract() {
  if (!has()) return false;
  int64_t st = 0;
  Chans x = extract(*fAudio, fSr, fSpb, cur(), fftSizeOf(fSp), true, &st);
  fM.extracted(fId, x, fSr, st);
  window()->notify("Extracted to a new audio track", 1);
  return true;
}

bool EditorBox::hear(bool without) {
  if (!has()) return false;
  if (!without) { fM.preview(renderSelection(*fAudio, fSr, fSpb, cur(), fftSizeOf(fSp)), fSr); return true; }
  Chans a = *fAudio;
  Edit e = cur();
  e.op = "erase";
  e.on = true;
  applyEdits(a, fSr, fSpb, {e}, fftSizeOf(fSp));
  const int64_t L = (int64_t)a[0].size(), s0 = std::clamp<int64_t>(std::llround(fCanvas->fLo * fSpb), 0, L), s1 = std::clamp<int64_t>(std::llround(fCanvas->fHi * fSpb), s0, L);
  for (auto& c : a) c = std::vector<float>(c.begin() + s0, c.begin() + s1);
  fM.preview(a, fSr);
  return true;
}

std::vector<float> EditorBox::selectionPrint() const {
  if (!has() || !fAudio || fAudio->empty()) return {};
  const int64_t L = (int64_t)(*fAudio)[0].size();
  auto [s0, s1] = sampleSpan(cur(), fSpb, fSr);
  const int64_t a = std::clamp<int64_t>((int64_t)s0, 0, L), b = std::clamp<int64_t>((int64_t)s1, a, L);
  if (b - a <= 2048) return {};
  Chans part;
  for (auto& c : *fAudio) part.emplace_back(c.begin() + a, c.begin() + b);
  return spectral::learnNoise(part, fSr);
}

void EditorBox::learnNoise() {
  std::vector<float> pr = selectionPrint();
  const std::string src = pr.empty() ? "the quietest part of the clip" : "your selection";
  if (pr.empty()) pr = autoNoise(*fAudio, fSr);
  Json& m = child(child(fSp, "rp"), "noise");
  if (m.o.empty()) m = defaultModuleJson("noise");
  Json arr = Json::array();
  for (float v : pr) arr.push((double)std::round(v * 10) / 10);
  child(m, "p").set("np", arr).set("nps", src);
  window()->notify("Noise print learned from " + src, 1);
  writeSp("Learn noise");
}

}  // namespace

class SpectralEditor : public EditorBox {
 public:
  using EditorBox::EditorBox;
  ~SpectralEditor() override { if (gEditor == this) gEditor = nullptr; }
};

SpectralEditor* openSpectral(Window& w, SpectralModel& m, const std::string& clipId) {
  if (gEditor) gEditor->closeMe();
  auto box = std::make_unique<SpectralEditor>(m, clipId);
  SpectralEditor* e = box.get();
  e->build();
  w.openLayer(std::move(box), {20, 40}, false, false);
  gEditor = e;
  e->load();
  return e;
}
SpectralEditor* embedSpectral(View* parent, SpectralModel& m, const std::string& clipId, std::function<void(SkCanvas*)> over, std::function<void()> onState, std::function<void()> onClose) {
  if (gEditor) gEditor->closeMe();
  SpectralEditor* e = parent->add<SpectralEditor>(m, clipId);
  e->build();
  for (auto& k : e->children()) if (k.get() != e->fCanvas) k->setHidden(true);
  e->fCanvas->bare = true;
  e->fCanvas->over = std::move(over);
  e->padding(0).gap(0);
  e->outset = 0;
  e->floats = false;
  YGNodeStyleSetPositionType(e->node(), YGPositionTypeAbsolute);
  e->fOnState = std::move(onState);
  e->fOnClose = std::move(onClose);
  gEditor = e;
  e->load();
  return e;
}
void editorPlace(SpectralEditor* e, const SkRect& r, double b0, double b1) {
  if (!e) return;
  YGNodeStyleSetPosition(e->node(), YGEdgeLeft, r.left());
  YGNodeStyleSetPosition(e->node(), YGEdgeTop, r.top());
  e->width(r.width()).height(r.height());
  e->fCanvas->width(r.width()).height(r.height());
  e->fCanvas->setView(b0, b1);
  e->relayout();
}
ui::View* editorView(SpectralEditor* e) { return e; }
void editorGone(SpectralEditor* e) { if (e && gEditor == e) { e->stop(); gEditor = nullptr; } }
std::string editorTool(SpectralEditor* e) { return e ? e->fTool : ""; }
SpectralEditor* currentEditor() { return gEditor; }
bool editorHasSelection(SpectralEditor* e) { return e && e->has(); }
bool editorNoisePrint(const std::string& clipId, std::vector<float>& out) {
  out.clear();
  if (!gEditor || gEditor->fId != clipId || !gEditor->has()) return false;
  out = gEditor->selectionPrint();
  return true;
}
void editorSelect(SpectralEditor* e, const Edit& sel) { if (e) { e->fSel = sel; e->fSelE = -1; e->fHasSel = true; e->refreshButtons(); e->fCanvas->invalidate(); e->soon(); } }
bool editorApply(SpectralEditor* e, const std::string& op) { return e && e->apply(op); }
bool editorExtract(SpectralEditor* e) { return e && e->doExtract(); }
bool editorHear(SpectralEditor* e) { return e && e->hear(); }
void editorSetTool(SpectralEditor* e, const std::string& t) { if (e) e->setTool(t); }
void editorZoom(SpectralEditor* e, double b0, double b1) { if (e) e->fCanvas->setView(b0, b1); }
double editorHead(SpectralEditor* e) { return e ? e->head() : 0; }
bool editorPlaying(SpectralEditor* e) { return e && e->playing(); }
double editorLastMs(SpectralEditor* e) { return e ? e->fLastMs : 0; }
ui::View* editorCanvas(SpectralEditor* e) { return e ? e->fCanvas : nullptr; }
void editorFlush(SpectralEditor* e) { if (e) { e->flush(); jobs().wait(); e->flush(); } }
SkPoint editorAt(SpectralEditor* e, double beat, double hz) {
  if (!e) return {0, 0};
  const SkRect r = e->fCanvas->winRect();
  return {r.left() + e->fCanvas->bx(beat), r.top() + e->fCanvas->hy(hz)};
}
void editorSongChanged(SpectralModel* m) { if (gEditor && &gEditor->fM == m) gEditor->songChanged(); }
std::function<void(const std::string&)>& notesHook() { static std::function<void(const std::string&)> f; return f; }
frame::Json editorSp(SpectralEditor* e) { return e ? e->fSp : Json::object(); }

void registerCommands(frame::Registry& r, Window& w, std::function<SpectralModel*()> model) {
  Window* win = &w;
  auto sel = [] { return gEditor && gEditor->window() && (gEditor->fOnClose || gEditor->window()->hasLayer(gEditor)) && gEditor->has(); };
  frame::CommandDef c;
  c.id = "audio.spectral"; c.title = "Spectrum view of the clip"; c.group = "Audio"; c.keywords = "spectral editor spectrogram repair de-noise de-hum";
  c.run = [win, model] {
    SpectralModel* m = model ? model() : nullptr;
    std::string id = m ? m->selectedAudioClip() : "";
    if (id.empty()) { win->notify("Select an audio clip first", 2); return; }
    openSpectral(*win, *m, id);
  };
  c.enabled = [model] { SpectralModel* m = model ? model() : nullptr; return m && !m->selectedAudioClip().empty(); };
  r.add(c);
  frame::CommandDef d;
  d.id = "audio.spectralDelete"; d.title = "Spectral: delete the selection"; d.group = "Audio"; d.keywords = "attenuate remove erase";
  d.run = [] { if (gEditor) gEditor->apply(gEditor->fDepth >= 60 ? "erase" : "att"); };
  d.enabled = sel;
  r.add(d);
  frame::CommandDef x;
  x.id = "audio.spectralExtract"; x.title = "Spectral: extract the selection to a new track"; x.group = "Audio"; x.keywords = "copy isolate";
  x.run = [] { if (gEditor) gEditor->doExtract(); };
  x.enabled = sel;
  r.add(x);
  frame::CommandDef h;
  h.id = "audio.spectralHeal"; h.title = "Spectral: heal the selection"; h.group = "Audio"; h.keywords = "fill repair cough";
  h.run = [] { if (gEditor) gEditor->apply("heal"); };
  h.enabled = sel;
  r.add(h);
}

bool& noteRuler() { static bool on = false; return on; }

}  // namespace fn::spectral
