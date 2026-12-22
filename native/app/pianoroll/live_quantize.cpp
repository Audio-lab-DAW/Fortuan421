// Fortuan Native (task WLP5e): the Live quantize slider, see live_quantize.h.
#include "pianoroll/live_quantize.h"

#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "edits.h"
#include "pianoroll/note_ops.h"
#include "pianoroll/piano_roll.h"

namespace fn::ui {

namespace {
constexpr float kTrackW = 54;
}

LiveQPill::LiveQPill(PianoRoll* r) : PicPill(Ic::None, "Live", false, nullptr), fR(r) {
  padR = 9 + kTrackW + 8 + 30;  // the track and the "Off" / "40%" read-out after the word
  YGNodeStyleSetPadding(node(), YGEdgeRight, padR);
  tip = "Live quantize: how far this clip is pulled to the grid, from 0 (as played) to 100%. Slide it while the song plays and "
        "hear it move. It uses the Quantize settings and always starts from the played timing. Double-click for off.";
}

void LiveQPill::sync() {
  const int v = fR->liveQuantize();
  if (v != fV) { fV = v; invalidate(); }
  setOn(fV > 0);
}

SkRect LiveQPill::track() const {
  const SkRect b = bounds();
  const float x0 = b.right() - padR + 9;
  return SkRect::MakeLTRB(x0, b.centerY() - 1.5f, x0 + kTrackW, b.centerY() + 1.5f);
}

void LiveQPill::paint(SkCanvas* c, const Ctx& x) {
  PicPill::paint(c, x);
  const SkRect t = track();
  c->drawRoundRect(t, 1.5f, 1.5f, fillP(0x33ffffff));
  const float k = t.left() + kTrackW * fV / 100.f;
  c->drawRoundRect(SkRect::MakeLTRB(t.left(), t.top(), k, t.bottom()), 1.5f, 1.5f, fillP(0xff7da6ff));
  SkPaint kp = fillP(fV ? 0xff7da6ff : 0xffcfd6e6);
  kp.setAntiAlias(true);
  c->drawCircle(k, t.centerY(), 5, kp);
  const std::string s = fV ? std::to_string(fV) + "%" : "Off";
  textAt(c, x, s, t.right() + 8, bounds().centerY() + 4, 11, withAlpha(fV ? kOnInk : kPillInk, fV ? 1.f : 0.75f));
}

void LiveQPill::setFrom(float px, bool live) {
  const SkRect t = track();
  const int v = (int)std::lround(std::clamp((px - t.left()) / kTrackW, 0.f, 1.f) * 100);
  fR->setLiveQuantize(v, live);
  sync();
}

bool LiveQPill::pointer(const PointerEvent& e, SkPoint p) {
  if (e.button != 0 && e.kind != PointerEvent::Move) return false;
  if (e.kind == PointerEvent::Down) {
    if (e.clicks >= 2) { fR->setLiveQuantize(0, false); sync(); return true; }
    fDrag = true;
    setFrom(p.x(), true);
    return true;
  }
  if (e.kind == PointerEvent::Move && fDrag) { setFrom(p.x(), true); return true; }
  if (e.kind == PointerEvent::Up && fDrag) { fDrag = false; setFrom(p.x(), false); return true; }
  return false;
}

// ---- PianoRoll's side

int PianoRoll::liveQuantize() const {
  song::Song* S = fS->song();
  if (!S || clipId.empty()) return 0;
  const fm::Value v = S->clipValue(clipId).get("lq");
  return v.isNum() ? std::clamp((int)std::lround(v.num()), 0, 100) : 0;
}

void PianoRoll::setLiveQuantize(int v, bool live) {
  song::Song* S = fS->song();
  if (!S || clipId.empty() || stepClip) return;
  v = std::clamp(v, 0, 100);
  if (v == liveQuantize() && !(!live && fLqGest)) return;
  if (!fLqGest) { fLqSteps0 = S->history().undoSteps().size(); fLqGest = true; }
  prepareQuantize();
  const std::vector<pr::Note> base = pr::played(notes, {});
  pr::QOpts o = q;
  o.str = v;
  o.st = true;
  std::vector<pr::Note> r = v ? pr::quantize(base, {}, o, snapStep()) : base;
  if (v != liveQuantize() || r.size() != notes.size()) {
    fCommitting = true;
    const bool ok = S->editClip(clipId, "Live quantize", [&](fm::Value& cv) {
      cv = fm::objWith(cv, fm::key("notes"), song::Song::notesValue(r));
      cv = v ? fm::objWith(cv, fm::key("lq"), fm::Value::num(v)) : fm::objWithout(cv, fm::key("lq"));  // off = no key, as the page
      return true;
    });
    fCommitting = false;
    if (ok) {
      if (S->history().undoSteps().size() > fLqSteps0 + 1) S->squashSince(fLqSteps0, "Live quantize");
      notes = S->clipNotes(clipId);
      sel.assign(notes.size(), 0);
      fS->timeline()->dropPictures();
      fS->edited(true);
      fCanvas->invalidate();
    }
  }
  if (!live) fLqGest = false;
  if (fLiveQ) fLiveQ->sync();
  if (fPicLiveQ) fPicLiveQ->sync();
}

}  // namespace fn::ui
