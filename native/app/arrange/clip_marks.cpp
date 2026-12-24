// Fortuan Native: a clip's small signs (tied to others, locked), and the drags that go with them (24 Dec 2026, numbers 1, 9, 16 and
// 24 of the advanced gestures): rotate what is in a clip, a locked clip that stays where it is, automation that comes along.
#include <algorithm>
#include <cmath>
#include <utility>

#include "arrange/arrange.h"
#include "files/audio.h"
#include "include/core/SkCanvas.h"

namespace fn::ui {

// ---- the signs: dark chips at the clip's lower right, a repeated clip has its count there and gets them beside it
void ArrTimeline::drawMarks(SkCanvas* c, const song::Clip& k, const SkRect& r) const {
  if ((!k.tied && !k.held) || (k.chain >= 0 && k.repI + 1 < k.repN)) return;  // repeats are one clip: on the last one
  const bool tall = r.height() > 34;
  if (r.width() < 22) return;
  float x = r.right() - 4 - (k.chain >= 0 && r.width() > 30 ? 22 : 0);
  const float y = tall ? r.bottom() - 18 : r.top() + 1;
  auto chip = [&] {
    const SkRect b = SkRect::MakeXYWH(x - 16, y, 16, 14);
    x -= 18;
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(SkColorSetARGB(176, 10, 11, 14));  // colour: dark on every clip colour, like the chain of a linked copy
    c->drawRoundRect(b, 4, 4, p);
    return b;
  };
  SkPaint ink;
  ink.setAntiAlias(true);
  ink.setColor(SK_ColorWHITE);
  ink.setStrokeCap(SkPaint::kRound_Cap);
  if (k.held && r.width() >= 22) {  // a padlock
    const SkRect b = chip();
    c->drawRoundRect(SkRect::MakeXYWH(b.centerX() - 3.5f, b.top() + 6, 7, 5.5f), 1.2f, 1.2f, ink);
    ink.setStyle(SkPaint::kStroke_Style);
    ink.setStrokeWidth(1.3f);
    c->drawArc(SkRect::MakeXYWH(b.centerX() - 2.2f, b.top() + 2.6f, 4.4f, 5.6f), 180, 180, false, ink);
    ink.setStyle(SkPaint::kFill_Style);
  }
  if (k.tied && x - 16 > r.left() + 2) {  // two rings on one string
    const SkRect b = chip();
    ink.setStyle(SkPaint::kStroke_Style);
    ink.setStrokeWidth(1.3f);
    c->drawCircle(b.left() + 4.8f, b.centerY(), 2.1f, ink);
    c->drawCircle(b.right() - 4.8f, b.centerY(), 2.1f, ink);
    c->drawLine(b.left() + 6.9f, b.centerY(), b.right() - 6.9f, b.centerY(), ink);
  }
}

// ---- locked
void ArrangeScreen::heldNote() {
  if (window()) window()->notify("Locked clips stay as they are. Right-click the clip and choose Unlock to change it.", 0);
}
void ArrangeScreen::tieSelection() {
  if (!fSong) return;
  const std::vector<std::string> ids = selected();
  if (fSong->tieClips(ids)) {
    edited(false);
    select(ids, false);
    if (window()) window()->notify("Tied together: a click on one selects them all. Tie again to undo it.", 1);
  } else if (fSong->untieClips(ids)) {
    edited(false);
    if (window()) window()->notify("These clips are no longer tied together.", 0);
  } else if (window()) window()->notify("Select two or more clips to tie them together.", 0);
}
void ArrangeScreen::lockSelection() {
  if (!fSong) return;
  const std::vector<std::string> ids = selected();
  if (ids.empty()) { if (window()) window()->notify("Select a clip to lock it.", 0); return; }
  const bool on = std::any_of(ids.begin(), ids.end(), [&](const std::string& id) { return !fSong->held(id); });
  if (fSong->lockClips(ids, on)) edited(false);
}
void ArrangeScreen::deselect(const std::string& id) {
  if (!fSong) return;
  for (const std::string& q : fSong->tiedTo(id)) sel.erase(q);
  sel.erase(id);
  fTimeline->invalidate();
}
void ArrangeScreen::lanesNote() {
  if (fSong && fSong->lanesLeft() && window()) window()->notify("The automation of the track's devices stayed there: it belongs to devices this track doesn't have.", 0);
}
void ArrangeScreen::rotateSelection(int dir) {
  if (!fSong) return;
  const double s = snapStep() > 0 ? snapStep() : 0.25;
  song::Song::Turn t;
  const std::vector<std::string> ids = selected();
  if (ids.empty()) { if (window()) window()->notify("Select a clip to rotate what is in it.", 0); return; }
  const size_t steps = fSong->history().undoSteps().size();
  fSong->openTurn(ids, t);
  turnClips(t, dir * s, steps);
}
// what is in the clips goes round by d beats, as one undo step from `steps` on
bool ArrangeScreen::turnClips(const song::Song::Turn& t, double d, size_t steps) {
  if (!t.why.empty() && window()) window()->notify(t.why, 0);
  if (t.parts.empty()) return false;
  bool any = fSong->turnNotes(t, d, true);
  fSong->endGesture();
  std::string err;
  any = fSong->turnSound(t, d, [this](const std::string& buf, std::vector<float>& L, std::vector<float>& R, double& sr) {
    files::Pcm p;
    std::string e;
    if (!files::readAudio(fSong->wavPath(buf), p, e)) return false;
    L = std::move(p.L);
    R = std::move(p.R);
    sr = p.sr;
    return true;
  }, err) || any;
  if (!err.empty() && window()) window()->notify("Could not rotate the audio: " + err, 3);
  if (any) fSong->squashSince(steps, "Rotate clips");
  edited(true);
  return any;
}

// ---- Shift+Option+Command-drag: the clips are taken when the drag begins; a range is cut out of them first
void ArrTimeline::turnTo(double d) {
  song::Song* S = fS->fSong.get();
  if (!fSlipOpen) {
    fSlipOpen = true;
    if (fSlipRange) {
      const song::RangeSel r = fS->rangeSel();
      S->splitRange(r);
      S->openTurn(inRange(r), fTurn);
    } else S->openTurn(fStretchSel ? fS->selected() : std::vector<std::string>{fClipId}, fTurn);
  }
  const double s = fS->snapStep();
  fTurnBy = s > 0 ? std::round(d / s) * s : d;
  S->turnNotes(fTurn, fTurnBy, true);
  fS->liveEdited();
  invalidate();
}
void ArrTimeline::turnDrop() {
  song::Song* S = fS->fSong.get();
  const song::Song::Turn t = std::exchange(fTurn, {});
  const double d = std::exchange(fTurnBy, 0);
  const bool moved = std::any_of(t.parts.begin(), t.parts.end(), [d](const auto& p) { const double q = std::fabs(std::fmod(d, p.len)); return q > 1e-6 && p.len - q > 1e-6; });
  if (moved) fS->turnClips(t, d, fSteps0);
  else {
    S->endGesture();
    while (S->history().undoSteps().size() > fSteps0 && S->canUndo()) S->undo();  // it came back to where it was: no cuts either
    fS->edited(true);
    if (!t.why.empty() && window()) window()->notify(t.why, 0);
  }
  if (!fSlipRange && !fStretchSel) fS->select(S->tiedTo(fClipId), false);
}
// a recording while its clip is being rotated: how far, and the part that goes round (beats from the clip's start)
bool ArrTimeline::turning(const song::Clip& k, double* d, double* a, double* len) const {
  if (fTurnBy == 0) return false;
  for (const auto& p : fTurn.parts) {
    if (p.midi || p.id != k.id) continue;
    if (d) {
      *d = std::fmod(fTurnBy, p.len);
      if (*d < 0) *d += p.len;
      *a = p.a - k.off;
      *len = p.len;
    }
    return true;
  }
  return false;
}

// the clips in the hand have landed: the automation that came along is shown, what could not come is told
void ArrTimeline::landed() {
  fS->song()->showCarried();
  fS->lanesNote();
}

// Shift-drag on locked clips: their copies are in the hand, they stay
void ArrTimeline::copiesOfHeld(std::vector<song::Song::ClipMove>& m) {
  song::Song* S = fS->fSong.get();
  for (size_t i = 0; i < fCopySrc.size() && i < fCopyIds.size(); ++i) {
    if (!S->held(fCopySrc[i])) continue;
    const std::string was = fCopySrc[i], id = fCopyIds[i];
    for (Orig& o : fOrig) if (o.id == was) o.id = id;
    for (auto& q : m) if (q.id == was) q.id = id;
    if (fS->sel.erase(was)) fS->sel.insert(id);
    if (fClipId == was) fClipId = id;
    std::swap(fCopySrc[i], fCopyIds[i]);
  }
}

}  // namespace fn::ui
