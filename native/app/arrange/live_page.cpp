// Fortuan Native: the Live page in the arrangement's own timeline (the old app's task LVB). While Live is shown the song's
// tracks hold the page's clips (Song::showLive), so clips are placed, moved and edited exactly as in the song; this file
// adds what makes it Live: the page fills the width, 8 pads per track lie under the clips, the pad under the playhead
// lights up, and what runs past the page end is faded.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"
#include "pianoroll/piano_roll.h"

namespace fn::ui {
namespace {
constexpr double kRoom = 1.04;  // the page and a little of what lies past its end
constexpr float kBase = 0.4f;   // how bright a playing pad starts
}  // namespace

// ---- the screen: in, out, and staying in step after undo, a restore or another song

void ArrangeScreen::syncLive() {
  const bool want = fMode == Mode::Live;
  if (!fSong) return;
  if (fSong->liveOn != want) {
    if (playing()) stop();
    if (want) fLaunch.reset();
    if (fPiano && !fPiano->clipId.empty()) fPiano->close();
    sel.clear();
    fSong->showLive(want);
    fTimeline->dropPictures();
  }
  if (want == fInLive) return;
  fInLive = want;
  if (want) {
    fSongView = {fV.x0, fV.ppb, fCursor};
    fLiveFit = true;
    liveFit();
    locate(0);
  } else {
    fV.x0 = fSongView.x0;
    roam();
    fV.ppb = fSongView.ppb;
    locate(fSongView.cursor);
  }
}

void ArrangeScreen::liveFit() {
  const float w = timelineWidth();
  if (!fSong || !fSong->liveOn || !fLiveFit || w < 50) return;
  const double k = w / (fSong->liveBeats() * kRoom);
  if (fV.x0 == 0 && std::fabs(k - fV.ppb) < 1e-6) return;
  fV.x0 = 0;
  fV.ppb = k;
  viewChanged();
}

// the page never slides away: bar 1 at the left edge, or a longer page scrolled up to its end
void ArrangeScreen::clampLive() {
  const double w = timelineWidth(), span = fSong->liveBeats() * kRoom;
  fV.ppb = std::max(fV.ppb, w / (fSong->liveBeats() * 1.1));
  fV.x0 = std::clamp(fV.x0, 0.0, std::max(0.0, span - w / fV.ppb));
}

void ArrangeScreen::hLiveChanged() {
  fLiveFit = true;
  fTimeline->dropPictures();
  edited(true);
  hRestoreLoop();
  liveFit();
  if (!playing() && fCursor >= fSong->liveBeats()) locate(0);
}

void ArrangeScreen::toLive(const std::string& clipId) {
  if (!fSong) return;
  const std::vector<std::string> ids = sel.count(clipId) ? selected() : std::vector<std::string>{clipId};
  bool past = false;
  const int n = fSong->copyToLive(ids, &past);
  if (!n) return;
  dock()->showPage(true);  // beside the song, when that space is in view
  edited(false);
  if (window())
    window()->notify("Copied " + (n == 1 ? std::string("1 clip") : std::to_string(n) + " clips") + " to Live, page " + fSong->livePages[fSong->liveCur].title() +
                         (past ? ". What runs past the page end is kept, but silent until the page is longer." : ""), 0);
}

// ---- the timeline

ArrTimeline::Pads ArrTimeline::livePads() const {
  const int n = fS->fSong->livePages[fS->fSong->liveCur].bars;
  double bars = n / 8.0;
  if (n & (n - 1)) { bars = 0.5; while (n / bars > 8) bars *= 2; }  // 3 bars = 6 pads of half a bar
  return {bars * fS->fSong->barBeats(), std::min(8, (int)std::ceil(n / bars - 1e-9))};
}
bool ArrTimeline::padsShown() const {
  const PianoRoll* p = fS->fPiano;
  return fS->fSong->liveOn && fS->fLive->pads && !(p && p->inClip && !p->clipId.empty()) && !(fS->tool == ArrangeScreen::Tool::Warp && !fS->warpClip.empty());
}

void ArrTimeline::paintPads(SkCanvas* c, const Ctx& x, const std::function<float(double)>& at) {
  const song::Song& S = *fS->fSong;
  const SkRect clip = c->getLocalClipBounds();
  const Pads P = livePads();
  for (size_t i = 0; i < S.tracks.size(); ++i) {
    const float y = fS->fRowY[i] - fS->fV.y0, h = fS->rowHeight((int)i);
    if (S.tracks[i].hidden || S.tracks[i].bus || y > clip.bottom() || y + h < clip.top()) continue;
    for (int k = 0; k < P.count; ++k) {
      const SkRect r = SkRect::MakeLTRB(at(k * P.beats) + 2, y + 3, at((k + 1) * P.beats) - 2, y + h - 4);
      if (r.width() < 2 || !SkRect::Intersects(r, clip)) continue;
      c->drawRRect(SkRRect::MakeRectXY(r, 3, 3), fillP(withAlpha(x.th.ink, 0.03f)));
      c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), 3, 3), lineP(withAlpha(x.th.ink, 0.07f)));
    }
  }
}

void ArrTimeline::paintLiveUnder(SkCanvas* c, const Ctx& x) {
  if (padsShown()) paintPads(c, x, [this](double b) { return xOf(b); });
  textAt(c, x, "Live", 16, 62, 56, withAlpha(x.th.ink, 0.08f), false, true);
}

void ArrTimeline::paintLiveEnd(SkCanvas* c, const Ctx& x) {
  const SkRect clip = c->getLocalClipBounds();
  const float xe = xOf(fS->fSong->liveBeats());
  if (xe < clip.right()) {
    c->drawRect(SkRect::MakeLTRB(std::max(xe, clip.left()), clip.top(), clip.right(), clip.bottom()), fillP(withAlpha(x.th.bg, 0.66f)));
    c->drawRect(SkRect::MakeXYWH(std::floor(xe), clip.top(), 1.5f, clip.height()), fillP(withAlpha(x.th.ink, 0.34f)));
  }
  if (const int next = fS->fLive->nextBars) {  // where the page will end after this pass
    const float xn = std::floor(xOf(next * fS->fSong->barBeats())) + 0.5f;
    SkPaint p = lineP(withAlpha(x.th.ink, 0.4f));
    const SkScalar on[2] = {4, 4};
    p.setPathEffect(SkDashPathEffect::Make(SkSpan(on, 2), 0));
    c->drawLine(xn, clip.top(), xn, clip.bottom(), p);
  }
}

// the pads under the playhead: an outline per clip in the pad that rises to full while the playhead passes it
void ArrTimeline::paintLivePlaying(SkCanvas* c, const Ctx& x) {
  if (!fS->playing() || !padsShown()) return;
  const song::Song& S = *fS->fSong;
  const Pads P = livePads();
  const double beat = fS->fBeat;
  const int k = (int)std::floor(beat / P.beats);
  if (beat < 0 || k >= P.count) return;
  const double a = k * P.beats, b = std::min(a + P.beats, S.liveBeats());
  const float x0 = xOf(a) + 2, x1 = xOf(a + P.beats) - 2;
  for (size_t i = 0; i < S.tracks.size(); ++i) {
    const float y = fS->fRowY[i] - fS->fV.y0 + 3, h = fS->rowHeight((int)i) - 7;
    if (S.tracks[i].hidden || S.tracks[i].bus || h < 4 || y > area().height() || y + h < 0) continue;
    bool any = false;
    for (const song::Clip& q : S.tracks[i].clips) {
      const double s = std::max(a, q.start), e = std::min(b, q.start + q.len);
      if (q.mute || e - s < 1e-6) continue;
      any = true;
      const float l = std::max(x0, xOf(s) + 1), r = std::min(x1, xOf(e) - 1);
      if (r - l < 3) continue;
      const float t = beat < s ? 0 : (float)std::clamp((beat - s) / (e - s), 0.0, 1.0), dim = kBase * 0.45f;
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(l + 1, y + 1, r - 1, y + h - 1), 3, 3), lineP(withAlpha(pageC(0xffffffff), dim + (1 - dim) * t * (2 - t)), 2));
    }
    if (!any) c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(x0, y, x1, y + h), 3, 3), fillP(withAlpha(x.th.ink, 0.07f)));
  }
}

}  // namespace fn::ui
