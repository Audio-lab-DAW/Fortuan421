// Fortuan Native: the audio clip editor inside the clip (see audio_bar.h).
#include "arrange/audio_bar.h"

#include <algorithm>
#include <cmath>

#include "pianoroll/pic_look.h"
#include "pianoroll/piano_roll.h"
#include "yoga/Yoga.h"

namespace fn::ui {

namespace {
constexpr float kBarH = 30, kGap = 6, kRoom = 40, kFill = 0.8f;
}

AudioBar::AudioBar(ArrangeScreen* s) : fS(s) {
  row().alignItems(1).gap(4).padding(4, 6);
  height(kBarH);
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  outset = 6;
  setHidden(true);
  auto sep = [this] { add<PicSep>(); ++fSeps; };
  auto pill = [this](const char* text, bool drop, const char* tip) {
    PicPill* b = add<PicPill>(Ic::None, text, drop, nullptr);
    b->tip = tip;
    fPills.push_back(b);
    return b;
  };
  auto cmd = [&](const char* text, const char* entry, const char* tip) {
    PicPill* b = pill(text, false, tip);
    b->onClick = [this, b, entry] { act(entry, b); };
    return b;
  };
  fName = add<Label>("", 2, Label::Custom, 700);
  fName->colorFn = [](const Theme&) { return (SkColor)0xffececf1; };
  fName->lines(1).shrink(0);
  YGNodeStyleSetMargin(fName->node(), YGEdgeHorizontal, 5);
  sep();
  cmd("Split into stems", "Split into stems…", "Drums, bass, vocals, other");
  cmd("Convert to MIDI", "Convert to MIDI…", "Melody, chords or drums");
  cmd("Slice", "Slice…", "To drum pads or the Sampler");
  cmd("Find similar samples", "Find similar samples", "Sounds in your library that sound like this");
  sep();
  PicPill* e = pill("Edit audio", true, "Strip silence, split at hits, crop");
  e->onClick = [this, e] { act("Edit audio", e, true); };
  PicPill* b = pill("Bounce in place", false, "Through the track's devices, to a new track");
  b->onClick = [this, b] { fBounceFrom = fS->song() ? fS->song()->tracks.size() : 0; act("Bounce in place", b); };
  PicPill* n = pill("Normalize", false, "Peak to −1 dBFS (clip gain); right-click for other levels");
  n->onClick = [this, n] { act("Normalize", n, false, 0); };
  n->onRightClick = [this, n] { act("Normalize", n, true); };
  cmd("Reverse", "Reverse", "Play the clip backwards");
  sep();
  pill("Warp", false, "Open the warp view on this clip")->onClick = [this] {
    const std::string id = fId;
    close();
    fS->openWarpView(id);
  };
  sep();
  PicPill* x = add<PicPill>(Ic::Close, "", false, [this] { close(); });
  x->tip = "Close (Esc)";
  x->danger = true;
  fPills.push_back(x);
}

void AudioBar::paint(SkCanvas* c, const Ctx&) {
  const SkRect b = bounds().makeInset(0.5f, 0.5f);
  c->drawRoundRect(b.makeOffset(0, 3).makeOutset(1, 1), 17, 17, fillP(0x59000000));
  c->drawRoundRect(b, 16, 16, fillP(kBarBg));
  c->drawRoundRect(b, 16, 16, picStroke(kBarEdge, 1));
}

std::vector<MenuItem> AudioBar::entries() const {
  if (!fS->sel.count(fId) || fS->sel.size() != 1) fS->select({fId}, false);
  return fS->clipItems(fId);
}

void AudioBar::act(const std::string& entry, Button* at, bool list, int kid) {
  if (fId.empty() || !window()) return;
  for (MenuItem& m : entries()) {
    if (m.label != entry) continue;
    if (list) {
      if (entry == "Normalize") { MenuItem h; h.label = "Normalize: loudest peak to"; h.head = true; m.kids.insert(m.kids.begin(), h); }
      const SkRect r = at->winRect();
      openMenu(*window(), m.kids, {r.left(), r.bottom() + 4});
    } else if (kid >= 0) {
      if (kid < (int)m.kids.size() && m.kids[kid].run) m.kids[kid].run();
    } else if (m.run && !m.disabled) m.run();
    return;
  }
}

bool AudioBar::open(const std::string& id) {
  song::Song* S = fS->song();
  int t, c;
  if (!S || id == fId || !S->findClip(id, t, c)) return id == fId && !id.empty();
  if (S->tracks[t].clips[c].midi || S->tracks[t].clips[c].buf.empty()) return false;
  if (PianoRoll* R = fS->pianoRoll(); R && R->isOpen() && R->inClip) R->close();  // one editor in a clip at a time
  if (fS->inClip) fS->inClip->close();
  if (fS->tool != ArrangeScreen::Tool::Pointer) fS->setTool(ArrangeScreen::Tool::Pointer);
  if (fId.empty()) fSaved = fS->fV;
  else { fS->fV.rowH = fSaved.rowH; fS->fV.scale = fSaved.scale; fS->fV.laneH = fSaved.laneH; }  // every fit starts from the heights from before
  fId = id;
  fTrack = t;
  fBounceFrom = 0;
  fS->select({id}, false);
  fit();
  sync();
  return true;
}

// the clip fills most of the width, its track most of the height; one track above stays in view
void AudioBar::fit() {
  song::Song* S = fS->song();
  int t, ci;
  if (!S->findClip(fId, t, ci)) return;
  const song::Clip& c = S->tracks[t].clips[ci];
  ArrView& v = fS->fV;
  const float W = fS->timelineWidth() > 50 ? fS->timelineWidth() : 1000;
  const float L = fS->timeline()->frame().height() > 50 ? fS->timeline()->frame().height() : 600;
  const float w = std::max(80.f, (W - 28) * kFill);
  v.ppb = std::clamp(w / std::max(0.25, c.len), 0.5, 600.0);
  v.x0 = c.start - std::max(10.f, (W - w) / 2) / v.ppb;
  fRatio = std::max(140.f, std::round((L - 2 * v.rowH - kRoom) * kFill)) / std::max(1.f, v.rowH);
  fS->updateRows();
  const float up = t > 0 ? std::min(fS->rowTop(t) - fS->rowTop(t - 1), v.rowH * 1.5f) : 0;
  v.y0 = std::max(0.f, fS->rowTop(t) - up);
  fS->picLoopOn = true;  // the loop follows the clip (the song's own comes back on close)
  fS->picLoopA = c.start;
  fS->picLoopB = c.start + c.len;
  fS->hEngineLoop(true, c.start, c.start + c.len);
  fS->fLoopBtn->setOn(true);
  fS->fRuler->invalidate();
  fS->viewChanged();
}

void AudioBar::close() {
  if (fId.empty()) return;
  fId.clear();
  fTrack = -1;
  fS->fV = fSaved;
  fS->picLoopOn = false;
  fS->hRestoreLoop();
  fS->fLoopBtn->setOn(fS->song() && fS->song()->loopOn);
  setHidden(true);
  if (fS->fClipBar) fS->fClipBar->sync();
  fS->updateRows();
  fS->fRuler->invalidate();
  fS->viewChanged();
}

double AudioBar::zoom(double f) const {
  song::Song* S = fS->song();
  int t, ci;
  if (f >= 1 || !S || !S->findClip(fId, t, ci)) return f;
  const double fit = fS->timelineWidth() * 0.92 / std::max(0.25, S->tracks[t].clips[ci].len);
  const double lo = std::log(fit * 0.22), soft = std::log(fit * 0.55), p = std::log(fS->fV.ppb), d = std::log(f) / 4;
  if (p <= lo + 1e-6) return 1;
  double q = p;
  for (int i = 0; i < 4; ++i) q = std::max(lo, q + d * (q >= soft ? 1 : std::clamp((q - lo) / (soft - lo), 0.0, 1.0)));
  return std::exp(q - p);
}

void AudioBar::sync() {
  if (fId.empty() || fBusy) return;
  song::Song* S = fS->song();
  int t, ci;
  if (!S || !S->findClip(fId, t, ci)) { close(); return; }
  if (fBounceFrom && S->tracks.size() > fBounceFrom) {  // the bounce is there: go on with it (the original is muted now)
    fBounceFrom = 0;
    if (t + 1 < (int)S->tracks.size() && !S->tracks[t + 1].clips.empty() && S->tracks[t].clips[ci].mute) { open(S->tracks[t + 1].clips[0].id); return; }
  }
  fBusy = true;
  const song::Clip& c = S->tracks[t].clips[ci];
  if (fTrack != t) { fTrack = t; fS->updateRows(); fS->viewChanged(); }
  if (fS->picLoopOn && (fS->picLoopA != c.start || fS->picLoopB != c.start + c.len)) {
    fS->picLoopA = c.start;
    fS->picLoopB = c.start + c.len;
    fS->hEngineLoop(true, fS->picLoopA, fS->picLoopB);
    fS->fRuler->invalidate();
  }
  std::string n = c.name.empty() ? S->tracks[t].name : c.name;
  if (n.size() > 24) { size_t k = 22; while (k && (n[k] & 0xC0) == 0x80) --k; n = n.substr(0, k) + "…"; }
  fName->setText(n);
  if (hidden()) setHidden(false);
  if (fS->fClipBar) fS->fClipBar->sync();
  place();
  fBusy = false;
}

void AudioBar::place() {
  song::Song* S = fS->song();
  int t, ci;
  if (fId.empty() || !S || !S->findClip(fId, t, ci)) return;
  const song::Clip& c = S->tracks[t].clips[ci];
  const SkRect ar = fS->winRect(), tl = fS->timeline()->winRect();
  const ArrView& v = fS->view();
  const float x0 = tl.left() + float((c.start - v.x0) * v.ppb), x1 = tl.left() + float((c.start + c.len - v.x0) * v.ppb);
  const float y0 = tl.top() + fS->rowTop(t) - v.y0, y1 = y0 + rowH(), W = picBarWidth(fPills, fSeps) + fName->measure(1e4f, false, 1e4f, false).width() + 14;
  const bool seen = x1 > tl.left() + 8 && x0 < tl.right() - 8 && y1 > tl.top() && y0 < tl.bottom();
  if (hidden() == seen) setHidden(!seen);
  if (!seen) return;
  const float cx = (std::max(x0, tl.left()) + std::min(x1, tl.right())) / 2;
  float T = y1 + kGap;
  if (T + kBarH > tl.bottom() - 4) T = std::max(tl.top() + 4, y0 - kGap - kBarH);
  YGNodeStyleSetPosition(node(), YGEdgeLeft, std::clamp(cx - W / 2, tl.left() + 4, std::max(tl.left() + 4, tl.right() - W - 4)) - ar.left());
  YGNodeStyleSetPosition(node(), YGEdgeTop, T - ar.top());
  width(W);
  relayout();
}

}  // namespace fn::ui
