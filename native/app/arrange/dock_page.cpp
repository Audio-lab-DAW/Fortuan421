// Fortuan Native: the Live page left of the song start (the old app's task LVB, "Live beside the song"). It looks like Live
// alone: the same rows, the page's clips at their places, the pads and the big grey "Live". Clips are moved on the page,
// copied to the song and back by dragging; a double-click opens Live. LoopDock holds the geometry and the gestures.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"

namespace fn::ui {

double LoopDock::pageBeats() const { return fS->song() ? fS->song()->liveBeats() : 32; }
double LoopDock::pageZoom() const {
  return std::max(fS->view().ppb, std::min(fS->timelineWidth() * 0.5, 1100.0) / (pageBeats() + 7));
}

void LoopDock::showPage(bool on) {
  if (on == page) return;
  page = on;
  if (fS->dockShown()) fS->view().x0 = openBeat();
  fS->viewChanged();
}

double LoopDock::pageBeatAt(float x) const {
  if (!open() || !page || !fS->song() || fS->song()->liveOn || x < pageX(0) || x >= pageX(pageBeats())) return -1;
  return std::clamp(fS->snapBeat((x - pageX(0)) / pageZoom(), false), 0.0, std::max(0.0, pageBeats() - 0.25));
}

std::vector<LoopDock::PageClip> LoopDock::pageClips() const {
  std::vector<PageClip> r;
  const song::Song* S = fS->song();
  if (!S || !open() || !page || S->liveOn) return r;
  for (size_t i = 0; i < S->tracks.size(); ++i) {
    auto it = S->tracks[i].hidden ? S->livePageClips.end() : S->livePageClips.find(S->tracks[i].id);
    if (it == S->livePageClips.end()) continue;
    const float y = fS->rowTop((int)i) - fS->view().y0, h = fS->rowHeight((int)i);
    for (const song::Clip& k : it->second)
      if (k.start < pageBeats() - 1e-9) r.push_back({(int)i, &k, SkRect::MakeXYWH(pageX(k.start) + 0.5f, y + 1.5f, float(k.len * pageZoom()) - 1, h - 3)});
  }
  return r;
}

void LoopDock::paintPageUnder(SkCanvas* c, const Ctx& x, float ya, float yb) {
  const song::Song& S = *fS->song();
  const SkRect clip = c->getLocalClipBounds();
  const float xl = std::max(clip.left(), pageX(0)), xr = std::min(clip.right(), pageX(pageBeats()));
  if (xr <= xl) return;
  c->save();
  c->clipRect(SkRect::MakeLTRB(xl, ya, xr, yb));
  for (size_t i = 0; i < S.tracks.size(); ++i) {
    const float y = fS->rowTop((int)i) - fS->view().y0, h = fS->rowHeight((int)i);
    if (S.tracks[i].hidden || y > yb || y + h < ya) continue;
    c->drawRect(SkRect::MakeLTRB(xl, y, xr, y + h - 1), fillP(x.th.flat ? ArrTimeline::rowColor(x.th, false) : pageC(0xff1e2023)));
  }
  const int bars = int(std::lround(pageBeats() / bar()));
  int step = 1;
  while (step * bar() * pageZoom() < 12) step *= 2;
  for (int n = 0; n <= bars; n += step) c->drawRect(SkRect::MakeXYWH(std::floor(pageX(n * bar())), ya, 1, yb - ya), fillP(withAlpha(x.th.ink, 0.07f)));
  if (fS->live()->pads)
    fT->paintPads(c, x, [this](double b) { return pageX(b); });
  textAt(c, x, "Live", pageX(0) + 16, std::max(ya, 0.f) + 62, 56, withAlpha(x.th.ink, 0.08f), false, true);
  c->restore();
}

void LoopDock::paintPageClips(SkCanvas* c, const Ctx& x) {
  const song::Song& S = *fS->song();
  const SkRect clip = c->getLocalClipBounds();
  c->save();
  c->clipRect(SkRect::MakeLTRB(std::max(0.f, pageX(0)), firstTop(), pageX(pageBeats()), clip.bottom()));
  for (const PageClip& q : pageClips()) {
    if (!SkRect::Intersects(q.r, clip) || (fG == G::Page && fMoved && q.clip->id == fCard)) continue;
    look(c, x, *q.clip, S.tracks[q.track].color, q.r, false, q.clip->mute || S.tracks[q.track].mute, pageZoom());
  }
  c->restore();
  c->drawRect(SkRect::MakeLTRB(std::floor(pageX(pageBeats())), std::max(clip.top(), firstTop()), std::floor(pageX(pageBeats())) + 1.5f, clip.bottom()), fillP(withAlpha(x.th.ink, 0.34f)));
}

}  // namespace fn::ui
