#include "rest/clip_modes.h"

#include <algorithm>
#include <cmath>

#include "arrange/audio_bar.h"
#include "arrange/draw_util.h"
#include "arrange/warp_bar.h"
#include "clipfx/panel.h"
#include "core/app_core.h"
#include "pianoroll/pic_look.h"
#include "pianoroll/piano_roll.h"
#include "rest/analysis.h"
#include "rest/pitch_bar.h"
#include "rest/rest_util.h"
#include "spectral/view.h"
#include "yoga/Yoga.h"

namespace fn::rest {
using namespace fn::ui;
using MenuItem = fn::ui::MenuItem;

namespace {
constexpr float kBarH = 30, kHead = 16, kGap = 5;

void paintRound(SkCanvas* c, const SkRect& all) {
  const SkRect b = all.makeInset(0.5f, 0.5f);
  c->drawRoundRect(b.makeOffset(0, 3).makeOutset(1, 1), 17, 17, fillP(0x59000000));
  c->drawRoundRect(b, 16, 16, fillP(kBarBg));
  c->drawRoundRect(b, 16, 16, picStroke(kBarEdge, 1));
}
void floating(View* v) {
  v->row().alignItems(1).gap(4).padding(4, 6);
  v->height(kBarH);
  YGNodeStyleSetPositionType(v->node(), YGPositionTypeAbsolute);
  v->outset = 6;
  v->setHidden(true);
}
}  // namespace

// ---------------------------------------------------------------------------------------------- what the two bars share

InClipBar::InClipBar(AppCore& app, ArrangeScreen* s) : fApp(app), fS(s) { floating(this); }

PicPill* InClipBar::pill(const char* text, bool drop, const char* tip, std::function<void()> run) {
  PicPill* b = add<PicPill>(Ic::None, text, drop, std::move(run));
  b->tip = tip;
  fPills.push_back(b);
  return b;
}
void InClipBar::sep() { add<PicSep>(); ++fSeps; }
void InClipBar::paint(SkCanvas* c, const Ctx&) { paintRound(c, bounds()); }

const song::Clip* InClipBar::clip(int* track) const {
  song::Song* S = fS->song();
  int t, c;
  if (fId.empty() || !S || !S->findClip(fId, t, c)) return nullptr;
  if (track) *track = t;
  return &S->tracks[t].clips[c];
}

float InClipBar::rowH() const {
  const float L = fS->timeline()->frame().height() > 50 ? fS->timeline()->frame().height() : 700;
  return std::round(std::min(340.f, std::max(fS->view().rowH, L * .8f - 2 * (kBarH + kGap))) * fS->view().scale / fScale0);
}

bool InClipBar::body(SkRect& r) const {
  int t;
  const song::Clip* c = clip(&t);
  if (!c) return false;
  const ArrView& v = fS->view();
  const float y = fS->rowTop(t) - v.y0;
  r = SkRect::MakeLTRB(float((c->start - v.x0) * v.ppb) + .5f, y + 1.5f + kHead, float((c->start + c->len - v.x0) * v.ppb) - .5f, y + fS->rowHeight(t) - 1.5f);
  return true;
}

bool InClipBar::open(const std::string& id) {
  song::Song* S = fS->song();
  int t, ci;
  if (!S || !S->findClip(id, t, ci) || S->tracks[t].clips[ci].midi || S->tracks[t].clips[ci].buf.empty()) return false;
  if (id == fId) return true;
  if (PianoRoll* R = fS->pianoRoll(); R && R->isOpen() && R->inClip) R->close();  // one editor in a clip at a time
  if (fS->audioBar()) fS->audioBar()->close();
  if (fS->tool != ArrangeScreen::Tool::Pointer) fS->setTool(ArrangeScreen::Tool::Pointer);
  if (fS->inClip) fS->inClip->close();
  fId = id;
  fTrack = t;
  if (!opened()) { fId.clear(); fTrack = -1; return false; }
  fS->inClip = this;
  fScale0 = fS->view().scale;
  fS->select({id}, false);
  fS->rowsChanged();
  const float lane = fS->timeline()->frame().height(), top = fS->rowTop(t) - fS->view().y0, foot = top + fS->rowHeight(t) + 2 * (kBarH + kGap) + 6;
  if (lane > 50) fS->scrollBy(0, foot - lane > 0 ? std::min(foot - lane, top) : std::min(0.f, top));  // the tall track and its bars in view
  sync();
  return true;
}

void InClipBar::close() {
  if (fId.empty()) return;
  fId.clear();
  fTrack = -1;
  setHidden(true);
  closed();
  fS->rowsChanged();
}

void InClipBar::sync() {
  if (fId.empty()) return;
  int t;
  const song::Clip* c = clip(&t);
  if (!c || c->midi || c->buf.empty()) { close(); return; }
  if (t != fTrack) { fTrack = t; fS->rowsChanged(); }
  changed();
  place();
}

void InClipBar::place() {
  SkRect b;
  if (fId.empty() || !body(b)) return;
  const SkRect ar = fS->winRect(), tl = fS->timeline()->winRect();
  const bool seen = b.right() > 8 && b.left() < tl.width() - 8 && b.bottom() > 0 && b.top() < tl.height();
  if (hidden() == seen) setHidden(!seen);
  placed(b);
  if (!seen) return;
  const float W = picBarWidth(fPills, fSeps) + extra, cx = (std::max(b.left(), 0.f) + std::min(b.right(), tl.width())) / 2;
  float T = b.bottom() + kGap;
  if (T + kBarH > tl.height() - 4) T = std::max(4.f, b.top() + 4);
  YGNodeStyleSetPosition(node(), YGEdgeLeft, tl.left() - ar.left() + std::clamp(cx - W / 2, 4.f, std::max(4.f, tl.width() - W - 4)));
  YGNodeStyleSetPosition(node(), YGEdgeTop, tl.top() - ar.top() + T);
  width(W);
  relayout();
}

// ---------------------------------------------------------------------------------------------- Slices

SliceBar::SliceBar(AppCore& app, ArrangeScreen* s) : InClipBar(app, s) {
  auto list = [this](PicPill* b, std::vector<MenuItem> items) {
    const SkRect r = b->winRect();
    if (window()) openMenu(*window(), std::move(items), {r.left(), r.bottom() + 4});
  };
  auto item = [](std::string l, bool on, std::function<void()> f) { MenuItem m; m.label = std::move(l); m.check = true; m.checked = on; m.run = std::move(f); return m; };
  fBy = pill("Cut at: Hits", true, "Where the clip is cut. Click a slice to hear it; double-click adds a cut, drag moves one, a double-click or Alt-click on one removes it", nullptr);
  fBy->onClick = [this, list, item] {
    std::vector<MenuItem> m;
    for (auto [k, l] : {std::pair{"hits", "Hits"}, {"grid", "The beat grid"}, {"equal", "Equal parts"}}) m.push_back(item(l, fK.mode == k, [this, k = std::string(k)] { fK.mode = k; find(); }));
    list(fBy, m);
  };
  fEvery = pill("Every 1/8", true, "How long a slice is", nullptr);
  fEvery->onClick = [this, list, item] {
    std::vector<MenuItem> m;
    if (fK.mode == "grid") {
      for (auto [g, l] : {std::pair{.25, "1/16"}, {.5, "1/8"}, {1.0, "1/4"}, {2.0, "1/2"}, {4.0, "1 bar"}}) m.push_back(item(l, fK.grid == g, [this, g = g] { fK.grid = g; find(); }));
    } else for (int n : {2, 3, 4, 6, 8, 12, 16, 24, 32, 64}) m.push_back(item(std::to_string(n) + " parts", fK.parts == n, [this, n] { fK.parts = n; find(); }));
    list(fEvery, m);
  };
  pill("Find again", false, "Find the cuts again (your edits are replaced)", [this] { find(); });
  fCount = add<Label>("", 1, Label::Mut);
  fCount->width(58);
  extra = 58 + 4;
  sep();
  fPlay = pill("Add a clip", false, "Also makes a clip that plays the slices in order", [this] { fClipToo = !fClipToo; fPlay->setOn(fClipToo); });
  fPlay->setOn(true);
  auto make = [this](bool pads) { if (fBusy) return; const std::string t = fK.make(fApp, pads, fClipToo); if (!t.empty()) fApp.ui().notify(t, 1); };
  pill("To pads", false, "A new Drum kit, one pad per slice (first 16)", [make] { make(true); });
  pill("To Sampler", false, "A new Sampler: the keys from C1 up play slice 1, 2, 3...", [make] { make(false); });
  sep();
  pill("Done ✓", false, "Close (Esc)", [this] { close(); });
}

bool SliceBar::opened() {
  auto fx = clipfx::lastInstalled().lock();
  const bool again = fK.id == fId;
  const auto was = fK.buf;
  if (!fx || !fK.take(fApp, fId, fx->model().source(clip()->buf)) || !fK.buf->frames()) { fApp.ui().notify("The audio for this clip is not loaded", 2); return false; }
  fSel = fDrag = -1;
  if (again && was == fK.buf && !fK.cuts.empty()) show();  // back in the same clip: its cuts are still there
  else find();
  return true;
}

void SliceBar::closed() {
  ++fJob;
  fBusy = false;
  fApp.arrangement()->engine().previewStop();
}

void SliceBar::changed() {
  if (fDrag > 0) return;
  auto fx = clipfx::lastInstalled().lock();
  const song::Clip* c = clip();
  const double f0 = fK.f0, f1 = fK.f1, spb = fK.spb;
  const auto was = fK.buf;
  if (!fx || !fK.take(fApp, fId, fx->model().source(c->buf))) return;
  if (was != fK.buf || f0 != fK.f0 || f1 != fK.f1 || spb != fK.spb) find();  // another part of the recording, or its beats moved
}

void SliceBar::find() {
  const int job = ++fJob;
  fBusy = false;
  if (fK.needsHits()) {
    fBusy = true;
    fK.cuts = {fK.f0};
    background(fApp, [this, job, b = fK.buf]() -> std::function<void()> {
      auto h = SliceCuts::listen(*b);
      return [this, job, h = std::move(h)] {
        if (job != fJob) return;
        fK.hits = h;
        fK.heard = true;
        find();
      };
    });
  } else fK.find();
  fSel = -1;
  show();
}

void SliceBar::show() {
  fBy->setText(fK.mode == "hits" ? "Cut at: Hits" : fK.mode == "grid" ? "Cut at: Grid" : "Cut at: Parts");
  fEvery->setHidden(fK.mode == "hits");
  if (fK.mode == "equal") fEvery->setText(std::to_string(fK.parts) + " parts");
  else for (auto [g, l] : {std::pair{.25, "1/16"}, {.5, "1/8"}, {1.0, "1/4"}, {2.0, "1/2"}, {4.0, "1 bar"}}) if (fK.grid == g) fEvery->setText(std::string("Every ") + l);
  fCount->setText(fBusy ? "Listening…" : std::to_string(fK.slices().size()) + " slices");
  fS->timeline()->invalidate();
  place();
}

float SliceBar::xOf(double s) const {
  const song::Clip* c = clip();
  return c ? (float)((c->start + fK.beat(s) - fS->view().x0) * fS->view().ppb) : 0;
}
double SliceBar::secAt(float x) const {
  const song::Clip* c = clip();
  return c ? fK.sec(fS->view().x0 + x / fS->view().ppb - c->start + fK.clip.off) : 0;
}
int SliceBar::cutAt(float x) const {
  int hit = -1;
  float d = 6;
  for (size_t i = 1; i < fK.cuts.size(); ++i) if (const float q = std::fabs(xOf(fK.cuts[i]) - x); q < d) { d = q; hit = (int)i; }
  return hit;
}

void SliceBar::paintClip(SkCanvas* c, const Ctx& x) {
  SkRect b;
  if (!body(b)) return;
  const auto L = fK.slices();
  c->save();
  c->clipRect(b);
  for (size_t i = 0; i < L.size(); ++i) {
    const float a = xOf(L[i].first), z = xOf(L[i].second);
    if (z < 0 || a > fS->timeline()->frame().width()) continue;
    c->drawRect(SkRect::MakeLTRB(a, b.top(), z, b.bottom()), fillP((int)i == fSel ? 0x38f5c84c : i % 2 ? 0x24000000 : 0x0cffffff));
    if (z - a > 16) textAt(c, x, std::to_string(i + 1), a + 5, b.top() + 18, 10, 0xb0ffffff, false, true);
  }
  for (size_t i = 1; i < fK.cuts.size(); ++i) {
    const float X = xOf(fK.cuts[i]);
    c->drawRect(SkRect::MakeXYWH(X - .75f, b.top(), 1.5f, b.height()), fillP((int)i == fDrag ? 0xffffffff : 0xfff5c84c));
    c->drawRect(SkRect::MakeXYWH(X - 3.5f, b.top(), 7, 6), fillP((int)i == fDrag ? 0xffffffff : 0xfff5c84c));
  }
  c->restore();
}

bool SliceBar::press(int phase, SkPoint p, uint32_t mods, int clicks) {
  if (fBusy) return true;
  if (phase == 1 && fDrag > 0) { fK.cuts[(size_t)fDrag] = std::clamp(secAt(p.x()), fK.f0 + .005, fK.f1 - .005); show(); return true; }
  if (phase == 2) {
    if (fDrag > 0) { fDrag = -1; std::sort(fK.cuts.begin(), fK.cuts.end()); show(); }
    return true;
  }
  if (phase != 0) return true;
  const int hit = cutAt(p.x());
  if (hit > 0) {
    if ((mods & kAlt) || clicks >= 2) { fK.cuts.erase(fK.cuts.begin() + hit); fSel = -1; }
    else fDrag = hit;
    show();
    return true;
  }
  const double s = secAt(p.x());
  if (clicks >= 2) { fApp.arrangement()->engine().previewStop(); fK.add(s); fSel = -1; show(); return true; }
  const auto L = fK.slices();
  fSel = -1;
  for (size_t i = 0; i < L.size(); ++i) if (s >= L[i].first && s < L[i].second) fSel = (int)i;
  if (!fS->playing()) fK.hear(fApp, fSel);
  fS->timeline()->invalidate();
  return true;
}

// ---------------------------------------------------------------------------------------------- Spectral

SpectralBar::SpectralBar(AppCore& app, ArrangeScreen* s) : InClipBar(app, s) {
  for (auto [k, n, tp] : {std::tuple{"time", "Time", "Every frequency in a time range (T)"}, {"freq", "Frequency", "A band over the whole clip (F)"}, {"box", "Box", "Drag a box around a sound (R)"},
                          {"lasso", "Lasso", "Draw around a sound (L)"}, {"harm", "Harmonics", "Drag along a tone: picks the tone and its overtones (H)"}, {"brush", "Brush", "Paint over a sound (B)"}})
    fTools.push_back({k, pill(n, false, tp, [this, k = std::string(k)] { spectral::editorSetTool(fE, k); })});
  sep();
  pill("Hear", false, "Hear only the selection", [this] { spectral::editorHear(fE); });
  pill("Delete", false, "Take the selected sound out", [this] { spectral::editorApply(fE, "erase"); });
  pill("Heal", false, "Fill the selection from the sound around it", [this] { spectral::editorApply(fE, "heal"); });
  pill("Extract", false, "Copy the selected sound to a new audio track", [this] { spectral::editorExtract(fE); });
  sep();
  pill("Repair…", false, "The Spectrum window: all edits, Depth, De-noise, De-hum and the other repairs", [this] {
    const std::string id = fId;
    auto* m = spectral::installedModel();
    close();
    if (m && window()) spectral::openSpectral(*window(), *m, id);
  });
  pill("Done ✓", false, "Close (Esc)", [this] { close(); });
}

bool SpectralBar::opened() {
  auto* m = spectral::installedModel();
  if (!m) return false;
  fE = spectral::embedSpectral(fS, *m, fId, [this](SkCanvas* c) {
    View* v = spectral::editorView(fE);
    if (!v) return;
    const float x = (float)((fS->playBeat() - fS->view().x0) * fS->view().ppb) + fS->timeline()->winRect().left() - v->winRect().left();
    if (x > -4 && x < v->bounds().width() + 4 && window()) drawPlayheadLine(c, v, fS, window()->theme(), x, 0, v->bounds().height());
  }, [this] { sel(); }, [this] { close(); });
  sel();
  return true;
}

void SpectralBar::closed() {
  if (!fE) return;
  spectral::editorGone(fE);
  View* v = spectral::editorView(fE);
  v->setHidden(true);
  fOld.push_back(v);
  fE = nullptr;
  wakeAt(now());
}
void SpectralBar::wake(double) {
  for (View* v : fOld) fS->removeChild(v);
  fOld.clear();
}

void SpectralBar::sel() { for (auto& [k, b] : fTools) b->setOn(spectral::editorTool(fE) == k); }

void SpectralBar::placed(const SkRect& b) {
  if (!fE) return;
  const song::Clip* c = clip();
  const SkRect ar = fS->winRect(), tl = fS->timeline()->winRect();
  SkRect r = b;
  View* v = spectral::editorView(fE);
  const bool on = r.intersect(SkRect::MakeWH(tl.width(), tl.height())) && r.width() > 12 && r.height() > 12;
  if (v->hidden() == on) v->setHidden(!on);
  if (!on) return;
  const ArrView& w = fS->view();
  const double at = c->off - c->start + w.x0;
  spectral::editorPlace(fE, r.makeOffset(tl.left() - ar.left(), tl.top() - ar.top()), at + r.left() / w.ppb, at + r.right() / w.ppb);
}

// ---------------------------------------------------------------------------------------------- the modes

ModeBar::ModeBar(ArrangeScreen* s, PitchBar* pitch, SliceBar* slices, SpectralBar* spectral) : fS(s), fPitch(pitch), fSlices(slices), fSpectral(spectral) {
  floating(this);
  int i = 0;
  for (auto [n, tp] : {std::pair{"Clip", "The clip: stems, MIDI, bounce, normalize, reverse"}, {"Warp", "Move the clip's beats"}, {"Pitch", "Retune the notes that were sung or played"},
                       {"Slices", "Cut the clip into slices for drum pads or the Sampler"}, {"Spectral", "The clip's frequencies: take sounds out, repair, extract"}}) {
    PicPill* b = add<PicPill>(Ic::None, n, false, nullptr);
    b->tip = tp;
    b->onClick = [this, m = (Mode)i] { open(m, clipId()); };
    fPills.push_back(b);
    ++i;
  }
}

void ModeBar::paint(SkCanvas* c, const Ctx&) { paintRound(c, bounds()); }

ModeBar::Mode ModeBar::mode() const {
  if (fS->audioBar() && !fS->audioBar()->clipId().empty()) return Clip;
  if (fS->warpBar() && !fS->warpBar()->clipId().empty()) return Warp;
  if (!fS->inClip || fS->inClip->clipId().empty()) return None;
  return fS->inClip == static_cast<InClipEdit*>(fSlices) ? Slices : fS->inClip == static_cast<InClipEdit*>(fSpectral) ? Spectral : Pitch;
}

std::string ModeBar::clipId() const {
  switch (mode()) {
    case None: return "";
    case Clip: return fS->audioBar()->clipId();
    case Warp: return fS->warpBar()->clipId();
    default: return fS->inClip->clipId();
  }
}

View* ModeBar::bar() const {
  switch (mode()) {
    case None: return nullptr;
    case Clip: return fS->audioBar();
    case Warp: return fS->warpBar();
    default: return fS->inClip->bar();
  }
}

bool ModeBar::open(Mode m, const std::string& id) {
  if (m == None || id.empty() || (m == mode() && id == clipId())) return false;
  fBusy = true;
  const Mode was = mode();
  const ArrView seen = fS->view();
  // the editor that is open puts its view back; Pitch, Slices and Spectral have none of their own: fHome is theirs
  if (was == Clip) fS->audioBar()->close();
  else if (was == Warp) fS->setTool(ArrangeScreen::Tool::Pointer);
  else if (was != None) fS->inClip->close();
  song::Song* S = fS->song();
  if (was == Warp && fWarpSteps >= 0 && (int)S->history().undoSteps().size() == fWarpSteps + 1 && S->setWarp(id, false, nullptr, false)) {
    S->squashSince((size_t)fWarpSteps, "Warp");  // only looked at: the clip is not warped by that
    fS->edited();
  }
  fWarpSteps = -1;
  const ArrView home = fHome ? *fHome : fS->view();
  fHome.reset();
  bool ok = false;
  if (m == Clip || m == Warp) {  // these two fit the clip and go back by themselves
    fS->showView(home);
    if (m == Clip) ok = fS->audioBar()->open(id);
    else {
      int t, c;
      if (S->findClip(id, t, c) && !S->tracks[t].clips[c].warpOn) fWarpSteps = (int)S->history().undoSteps().size();
      fS->openWarpView(id);
      ok = true;
    }
  } else {
    ArrView v = home;
    if (was != None) { v.ppb = seen.ppb; v.x0 = seen.x0; }  // stay where the clip is now
    fS->showView(v);
    fHome = home;
    ok = m == Pitch ? fPitch->open(id) : m == Slices ? fSlices->open(id) : fSpectral->open(id);
    if (!ok) { fHome.reset(); fS->showView(home); }
  }
  fBusy = false;
  sync();
  return ok;
}

void ModeBar::sync() {
  if (fBusy) return;
  const Mode m = mode();
  if (m == None) {
    if (!hidden()) setHidden(true);
    fShown.clear();
    if (fHome) { const ArrView v = *fHome; fHome.reset(); fS->showView(v); }
    return;
  }
  if (m == Clip || m == Warp) fHome.reset();
  if (m != Warp) fWarpSteps = -1;
  const std::string now = clipId() + std::to_string(m);
  if (now != fShown) { fShown = now; for (size_t i = 0; i < fPills.size(); ++i) fPills[i]->setOn((int)i == m); }
  View* b = bar();
  if (hidden() != b->hidden()) setHidden(b->hidden());
  if (hidden()) return;
  const SkRect ar = fS->winRect(), tl = fS->timeline()->winRect();
  // where the bar was just put (it is laid out only at the next frame)
  const float L = YGNodeStyleGetPosition(b->node(), YGEdgeLeft).value, T = YGNodeStyleGetPosition(b->node(), YGEdgeTop).value, w = YGNodeStyleGetWidth(b->node()).value;
  const float W = picBarWidth(fPills, 0);
  float y = T + kBarH + kGap;
  if (y + kBarH > tl.bottom() - ar.top() - 2) y = T - kBarH - kGap;
  YGNodeStyleSetPosition(node(), YGEdgeLeft, std::clamp(L + w / 2 - W / 2, tl.left() - ar.left() + 4, std::max(tl.left() - ar.left() + 4, tl.right() - ar.left() - W - 4)));
  YGNodeStyleSetPosition(node(), YGEdgeTop, y);
  width(W);
  relayout();
}

namespace {
ModeBar* gModes = nullptr;
SliceBar* gSlices = nullptr;
}  // namespace
ModeBar* clipModes() { return gModes; }
SliceBar* sliceBar() { return gSlices; }

void installClipModes(AppCore& app, PitchBar* pitch) {
  ArrangeScreen* A = app.arrangement();
  gSlices = A->add<SliceBar>(app, A);
  auto* sp = A->add<SpectralBar>(app, A);
  ModeBar* M = gModes = A->add<ModeBar>(A, pitch, gSlices, sp);
  A->onInClip = [M] { M->sync(); };
}

}  // namespace fn::rest
