// Fortuan Native: quick moves with the mouse in the arrangement (Ilja, 24 Dec 2026):
//   the Listen tool (or Y held): press on a clip = only that clip, from that spot, until it is let go; on the ruler, the
//     playhead or empty ground = scrubbing, the song's sound under the pointer in both directions
//   the Pencil: drag from a clip = copies one after another, on empty ground = a clip as long as the drag
//   Z held: a box to zoom to, in time and height
//   Cmd/Ctrl+E held: the number of pieces a clip is chopped into, by dragging up or down (the arrows: ease/holds.cpp)
// Nothing here has a timer of its own: the arrangement's tick looks after what waits for the engine.
#include <algorithm>
#include <cmath>
#include <filesystem>

#include "arrange/arrange.h"
#include "arrange/sections.h"
#include "arrange/draw_util.h"
#include "arrange/quick.h"
#include "arrange/song_overview.h"
#include "arrange/tempo_row.h"
#include "include/core/SkRRect.h"
#include "pianoroll/piano_roll.h"
#include "files/audio.h"

namespace fn::ui {

using Tool = ArrangeScreen::Tool;

// ============================================================================================ one clip alone

bool ArrangeScreen::hearClip(const std::string& id, double beat) {
  int t, i;
  if (!fSong || !fSong->findClip(id, t, i)) return false;
  auto no = [&](const char* why) { if (window()) window()->notify(why, 0); return false; };
  if (recordingAudio || fRec.active) return no("Listen waits until the recording is done");
  if (fLaunch.only() || !fSong->playClips.empty() || fSong->liveOn) return no("Listen plays a clip alone while no launched clips play");
  const song::Clip& c = fSong->tracks[(size_t)t].clips[(size_t)i];
  HearOne& h = *fHear;
  const bool again = h.settle || h.resume;  // pressed again before the song was back
  const double back = again ? h.back : fBeat;
  const bool was = again ? h.resume : playing();
  if (playing()) stop();
  h = HearOne();
  h.id = id;
  h.at = std::clamp(beat, c.start, c.start + c.len - 1e-3);
  h.end = c.start + c.len;
  h.back = back;
  h.was = was;
  fSong->hearClip = id;
  reloadEngine();
  return true;
}

void ArrangeScreen::hearEnd() {
  HearOne& h = *fHear;
  if (h.id.empty()) return;
  h.id.clear();
  if (fSong) fSong->hearClip.clear();
  fEngine->stop();
  fStarting = false;
  h.settle = true;
  h.resume = h.was;
  placeHead(h.back);
  reloadEngine();
}

// a scene is in: the clip that is held starts, or the song goes on where it was
void ArrangeScreen::hearLoaded() {
  HearOne& h = *fHear;
  if (fReloadAgain || !fSong) return;
  if (!h.id.empty()) {
    if (h.sent || fSong->hearClip != h.id) return;
    h.sent = true;
    fEngine->play(h.at);
    fStarting = fFresh = true;
    fFreshAt = fStartingAt = -1;
    fFreshBeat = h.at;
    wake();
  } else if (h.resume) {
    h.resume = h.settle = false;
    play(h.back);
  }
}

// the beat to show: the clip's while it is held, the song's own place as soon as it is let go
double ArrangeScreen::hearBeat(double b, bool playing) {
  HearOne& h = *fHear;
  if (!h.id.empty() && h.sent && playing && b >= h.end) { fEngine->stop(); return h.end; }  // the clip is over: silence until it is let go
  if (!h.settle) return b;
  if (!playing && !h.resume) h.settle = false;
  return h.back;
}

// the playhead stands at b, nothing plays from there
void ArrangeScreen::placeHead(double b) {
  fBeat = b;
  fTimeline->playheadTo(b);
  fRuler->playheadTo(b);
  sectionRow->playheadTo(b);
  overviewsTo(b);
  fSongOv->playheadTo(b);
  fPiano->playheadTo(b);
  fClock->set(b, fSong.get());
  fTempoHead->beatTo(b);
}

// ============================================================================================ scrubbing

namespace {
constexpr double kStretch = 10;  // seconds rendered at a time
constexpr double kAhead = 3;     // seconds of sound kept ready on both sides of the hand
constexpr double kSeam = 0.02;   // two stretches meet in a short crossfade
constexpr double kMost = 180;    // seconds kept at most

using Pcm = std::vector<float>;
Pcm joined(const Pcm& a, const Pcm& b, size_t seam) {  // b's first `seam` samples lie over a's last
  seam = std::min({seam, a.size(), b.size()});
  Pcm r(a);
  for (size_t i = 0; i < seam; ++i) {
    const float k = float(i + 1) / float(seam + 1);
    float& v = r[a.size() - seam + i];
    v = v * (1 - k) + b[i] * k;
  }
  r.insert(r.end(), b.begin() + (long)seam, b.end());
  return r;
}
}  // namespace

void ArrangeScreen::scrubStart(double beat) {
  if (!fSong) return;
  ScrubSound& s = *fScrub;
  grabPlayhead(beat, true);
  if (recordingAudio || fSong->liveOn) return;  // the playhead moves, silently
  s.on = true;
  s.told = false;
  s.refused = 0;
  s.again = 0;
  if (!s.L || !s.of.sameNode(fSong->store().root())) {
    s.L = s.R = nullptr;
    s.a = s.b = 0;
  } else {
    fEngine->scrubSound(s.L, s.R, s.rate, fSong->tempo.secOf(s.a));
  }
  scrubTo(beat);
}

void ArrangeScreen::scrubTo(double beat) {
  dragPlayhead(beat, true);
  ScrubSound& s = *fScrub;
  if (!s.on || !fSong) return;
  s.beat = std::max(0.0, beat);
  fEngine->scrubTo(fSong->tempo.secOf(s.beat));
  scrubFill();
}

void ArrangeScreen::scrubEnd() {
  ScrubSound& s = *fScrub;
  if (s.on) {
    s.on = false;
    fEngine->scrubStop();
    if (s.busy) { s.job.reset(); s.busy = false; fEngine->cancelBounce(); }
  }
  dropPlayhead();
}

// renders what is missing around the hand, one stretch at a time
void ArrangeScreen::scrubFill() {
  ScrubSound& s = *fScrub;
  if (!s.on || s.busy || !fSong || mapRendering || fEngine->loading() || s.again > 0) return;
  const song::TempoMap& T = fSong->tempo;
  const double end = T.secOf(fSong->endBeat), at = std::min(T.secOf(s.beat), end);
  double a = s.L ? T.secOf(s.a) : 0, b = s.L ? T.secOf(s.b) : 0;
  if (s.L && (at < a - kStretch || at > b + kStretch || b - a > kMost)) { s.L = s.R = nullptr; }
  double from, to;
  bool front = false;
  if (!s.L) { from = std::max(0.0, at - kStretch / 2); to = std::min(end, from + kStretch); }
  else if (b < end - 0.05 && at > b - kAhead) { from = b - kSeam; to = std::min(end, b + kStretch); }
  else if (a > 0.05 && at < a + kAhead) { from = std::max(0.0, a - kStretch); to = a + kSeam; front = true; }
  else return;
  if (to - from < 0.05) return;
  std::error_code ec;
  std::filesystem::create_directories(fWorkDir, ec);
  static int n = 0;
  song::Engine::BounceJob j;
  j.scene = fSong->sceneJson(48000, fSong->audioDir());
  j.out = fWorkDir + "/scrub-" + std::to_string(++n) + ".wav";
  j.from = T.beatOf(from);
  j.to = T.beatOf(to);
  j.rate = 48000;
  j.background = true;  // Play, an edit or an export come first
  s.busy = true;
  s.of = fSong->store().root();
  s.job = std::make_shared<int>(n);
  const bool fresh = !s.L;
  fEngine->bounce(j, fWorkDir, [this, w = std::weak_ptr<int>(s.job), out = j.out, from, to, front, fresh](bool ok, std::string res) {
    files::Pcm p;
    std::string err;
    const bool mine = !w.expired();
    const bool read = mine && ok && files::readAudio(out, p, err) && p.frames() > 0;
    std::error_code e;
    std::filesystem::remove(out, e);
    if (!mine) return;
    ScrubSound& s = *fScrub;
    s.busy = false;
    if (!s.on || !fSong) return;
    if (!read) {  // the song's last sound, or a key that was played: a moment later it works
      s.again = now() + 0.15;
      if (++s.refused > 25 && !s.told) {
        s.told = true;
        if (window()) window()->notify("Scrubbing is silent while 421Thalamus is busy with something else", 0);
      }
      wake();
      return;
    }
    s.refused = 0;
    if (p.R.empty()) p.R = p.L;
    const song::TempoMap& T = fSong->tempo;
    const size_t seam = (size_t)(kSeam * p.sr);
    if (fresh || !s.L) {
      s.L = std::make_shared<const Pcm>(std::move(p.L));
      s.R = std::make_shared<const Pcm>(std::move(p.R));
      s.a = T.beatOf(from);
      s.b = T.beatOf(to);
    } else if (front) {
      s.L = std::make_shared<const Pcm>(joined(p.L, *s.L, seam));
      s.R = std::make_shared<const Pcm>(joined(p.R, *s.R, seam));
      s.a = T.beatOf(from);
    } else {
      s.L = std::make_shared<const Pcm>(joined(*s.L, p.L, seam));
      s.R = std::make_shared<const Pcm>(joined(*s.R, p.R, seam));
      s.b = T.beatOf(to);
    }
    s.rate = p.sr;
    fEngine->scrubSound(s.L, s.R, s.rate, T.secOf(s.a));
    scrubFill();
  });
  wake();
}

// the arrangement's tick: true = something still waits for the engine
bool ArrangeScreen::quickTick(double t) {
  ScrubSound& s = *fScrub;
  if (s.on && s.again > 0 && t >= s.again) { s.again = 0; scrubFill(); }
  return (s.on && (s.busy || s.again > 0)) || !fHear->id.empty() || fHear->settle || fHear->resume;
}

// ============================================================================================ the zoom box

void ArrangeScreen::zoomToBox(const SkRect& r) {
  if (!fSong) return;
  const ViewState was = viewState();
  const float h = std::max(1.f, fTimeline->frame().height());
  const double lo = std::max(0.0, fV.x0 + r.left() / fV.ppb), hi = std::max(lo + 1 / 64.0, fV.x0 + r.right() / fV.ppb);
  const RowPos top = rowAt(fV.y0 + r.top()), low = rowAt(fV.y0 + r.bottom());
  fV.ppb = std::clamp(timelineWidth() / (hi - lo), kPpbMin, kPpbMax);
  fV.x0 = std::max(0.0, (lo + hi) / 2 - timelineWidth() / fV.ppb / 2);
  if (r.height() >= 12)  // a flat box: the time alone
    for (int i = 0; i < 4; ++i) {  // lanes and the Master row keep their height, so it takes a few steps
      const float now = yAt(low) - yAt(top);
      if (now <= 1) break;
      fV.scale = std::clamp(fV.scale * h / now, minTrackScale(), maxTrackScale());
      updateRows();
    }
  if (r.height() >= 12) fV.y0 = yAt(top) - std::max(0.f, h - (yAt(low) - yAt(top))) / 2;
  roam();
  viewChanged();
  if (!boxBack.on) boxBack = was;
  boxBack.on = true;
  boxView = viewState();
  zoomOnce = false;
}

bool ArrangeScreen::boxShown() const {
  const ViewState v = viewState();
  return boxBack.on && std::fabs(v.x0 - boxView.x0) * v.ppb < 1 && std::fabs(v.ppb / boxView.ppb - 1) < 1e-6 && std::fabs(v.y0 - boxView.y0) < 1 && v.scale == boxView.scale;
}

bool ArrangeScreen::zoomBoxBack() {
  if (!boxBack.on || !fSong) return false;
  fV.x0 = boxBack.x0;
  fV.ppb = boxBack.ppb;
  fV.scale = boxBack.scale;
  fV.laneH = boxBack.lane;
  boxBack.on = false;
  updateRows();
  fV.y0 = boxBack.y0;
  roam();
  viewChanged();
  return true;
}

// ============================================================================================ the timeline's side

void drawCount(SkCanvas* c, const Ctx& x, int n, float cx, float cy) {
  const std::string s = std::to_string(n);
  const float w = std::max(22.f, textW(x, s, 13) + 14);
  const SkRect r = SkRect::MakeXYWH(cx - w / 2, cy - 11, w, 22);
  SkPaint p = fillP(x.th.accent);
  p.setAntiAlias(true);
  c->drawRRect(SkRRect::MakeRectXY(r, 11, 11), p);
  textAt(c, x, s, cx - textW(x, s, 13) / 2, cy + 4.5f, 13, x.th.onAccent, false, true);
}

bool ArrTimeline::quickDown(const PointerEvent& e, SkPoint p) {
  if (e.button != 0) return false;
  if (!fOwnHand && fS->chopDrag) {  // Cmd/Ctrl+E is held: up = more pieces
    fG = G::Chop;
    fQuickN = 0;
    return true;
  }
  if (!fOwnHand && (fS->zoomKey || fS->zoomOnce)) {
    fG = G::ZoomBox;
    fBox = SkRect::MakeEmpty();
    return true;
  }
  if (fS->toolNow() == Tool::Listen) { listenDown(p); return true; }
  return false;
}

void ArrTimeline::listenDown(SkPoint p) {
  const ArrHit h = hitAt(p);
  if (h.clip >= 0 && h.zone != ArrHit::Lane && std::fabs(p.x() - xOf(fS->fBeat)) >= 4) {
    fG = fS->hearClip(h.clipId, beatAt(p.x())) ? G::Hear : G::None;
    return;
  }
  fG = G::Scrub;
  fS->scrubStart(std::max(0.0, beatAt(p.x())));
}

// the Pencil on a clip: copies of it; on empty ground of an instrument track: a clip
void ArrTimeline::pencilDown(const ArrHit& h, SkPoint p, bool free) {
  song::Song* S = fS->song();
  fG = G::None;
  std::string from = h.clipId;
  if (h.clip < 0 && fS->sel.size() >= 1) {  // just behind the selected clip: its copies go on from there
    const std::string id = *fS->sel.begin();
    if (S->openCopies(id, fCopies) && fCopies.track == h.track && p.x() >= xOf(fCopies.b) - 1 && p.x() - xOf(fCopies.b) < 6 && S->chainOf(id).size() >= fS->sel.size()) from = id;
  }
  if (!from.empty() && h.track >= 0) {
    if (!fS->sel.count(from)) fS->select({from}, false);
    if (S->openCopies(from, fCopies)) fG = G::PaintCopies;
    return;
  }
  if (h.track < 0) return;
  const song::Track& t = S->tracks[(size_t)h.track];
  if (t.kind == "audio" || t.group || t.bus) {
    if (window()) window()->notify("The Pencil draws MIDI clips on instrument tracks. On a clip it paints copies.", 0);
    return;
  }
  const song::SigMap::Pos bar = S->sigs.pos(std::max(0.0, fS->snapBeat(beatAt(p.x()), free)));
  const std::string id = S->addMidiClip(h.track, bar.start, bar.len);
  if (id.empty()) return;
  fS->select({id}, false);
  fS->edited(true);
  fClipId = id;
  fG = G::DrawClip;
}

bool ArrTimeline::quickDrag(const PointerEvent& e, SkPoint p, bool free) {
  song::Song* S = fS->song();
  const bool up = e.kind == PointerEvent::Up;
  if (e.kind != PointerEvent::Move && !up) return false;
  switch (fG) {
    case G::Hear:
      if (up) { fG = G::None; fS->hearEnd(); }
      return true;
    case G::Scrub:
      if (up) { fG = G::None; fS->scrubEnd(); }
      else fS->scrubTo(std::max(0.0, beatAt(p.x())));
      return true;
    case G::Chop:
      if (up) { fG = G::None; return true; }
      if (const int n = (int)std::lround((fP0.y() - p.y()) / 14); n != fQuickN) {
        const int d = n - fQuickN;
        fQuickN = n;
        if (fS->chopDrag) fS->chopDrag(d);
      }
      return true;
    case G::ZoomBox: {
      const SkRect old = fBox;
      if (up) {
        fG = G::None;
        invalidate(old.makeOutset(2, 2));
        fBox = SkRect::MakeEmpty();
        fS->zoomOnce = false;
        if (old.width() >= 4) fS->zoomToBox(old);
        return true;
      }
      const float w = bounds().width(), h = bounds().height();
      auto in = [&](SkPoint q) { return SkPoint{std::clamp(q.x(), std::max(0.f, xOf(0)), w), std::clamp(q.y(), 0.f, h)}; };
      const SkPoint a = in(fP0), b = in(p);
      fBox = SkRect::MakeLTRB(std::min(a.x(), b.x()), std::min(a.y(), b.y()), std::max(a.x(), b.x()), std::max(a.y(), b.y()));
      invalidate(old.makeOutset(2, 2));
      invalidate(fBox.makeOutset(2, 2));
      return true;
    }
    case G::PaintCopies: {
      if (!up) {
        if (!fMoved && std::fabs(p.x() - fP0.x()) < 3) return true;
        if (!fMoved) S->endGesture();
        fMoved = true;
        const double b = beatAt(p.x()), len = fCopies.b - fCopies.a;
        const int n = b > fCopies.b ? (int)std::floor((b - fCopies.b) / len) + 1 : b < fCopies.a ? -(int)std::floor((fCopies.a - b) / len) - 1 : 0;
        if (n != fCopies.n && S->layCopies(fCopies, n, true)) fS->liveEdited();
        return true;
      }
      fG = G::None;
      if (fMoved && !fCopies.ids.empty()) {
        if (fS->dragMode) S->dropClips(fCopies.ids, fS->dragMode);
        S->endGesture();
        fS->edited(true);
      } else if (fMoved) S->endGesture();
      return true;
    }
    case G::DrawClip: {
      if (!up) {
        if (!fMoved && std::fabs(p.x() - fP0.x()) < 3) return true;
        const double step = fS->snapStep(), at = std::max(0.0, beatAt(fP0.x()));
        const double a = free || step <= 0 ? at : std::floor(at / step + 1e-6) * step;
        const double b = std::max(0.0, fS->snapBeat(beatAt(p.x()), free)), least = free ? 1 / 16.0 : std::max(step, 1 / 16.0);
        if (!fMoved) S->amendNext();  // one step with the clip it began as
        fMoved = true;
        if (S->spanClip(fClipId, b < a ? b : a, std::max(least, b < a ? a + least - b : b - a), true)) fS->liveEdited();
        return true;
      }
      fG = G::None;
      if (fMoved) {
        if (fS->dragMode) S->dropClips({fClipId}, fS->dragMode);
        S->endGesture();
        fS->edited(true);
      }
      return true;
    }
    default: return false;
  }
}

// Esc: a box that is being drawn goes, a clip or the song that sounds under the hand stops
bool ArrTimeline::quickCancel() {
  if (fG == G::ZoomBox) {
    invalidate(fBox.makeOutset(2, 2));
    fBox = SkRect::MakeEmpty();
    fS->zoomOnce = false;
    fG = G::None;
    return true;
  }
  if (fG == G::Hear) { fG = G::None; fS->hearEnd(); return true; }
  if (fG == G::Scrub) { fG = G::None; fS->scrubEnd(); return true; }
  if (fS->zoomOnce) { fS->zoomOnce = false; return true; }
  return false;
}

void ArrTimeline::paintQuick(SkCanvas* c, const Ctx& x) {
  if (fG == G::ZoomBox && !fBox.isEmpty()) {
    c->drawRect(fBox, fillP(withAlpha(x.th.accent, 0.12f)));
    c->drawRect(fBox.makeInset(0.5f, 0.5f), lineP(withAlpha(x.th.accent, 0.8f)));
  }
  if (fS->chopN > 0 && fS->song())
    for (const song::Song::Chop::One& o : fS->chop.was) {
      int t, i, t1, i1;
      if (o.now.empty() || !fS->song()->findClip(o.now.front(), t, i) || !fS->song()->findClip(o.now.back(), t1, i1)) continue;
      const SkRect a = clipRect(t, i), b = clipRect(t1, i1);
      const float lo = std::max(0.f, a.left()), hi = std::min(bounds().width(), b.right());
      if (hi > lo) drawCount(c, x, fS->chopN, (lo + hi) / 2, a.centerY());
    }
}

}  // namespace fn::ui
