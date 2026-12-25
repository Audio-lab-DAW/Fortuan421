// Fortuan Native: what the moves of the notes draw on them and take from the pointer: the number beside a note whose
// velocity is dragged on the note itself, and the speed curve over the selected notes (moves_edit.h) with its dot.
#include <algorithm>
#include <cmath>

#include "arrange/draw_util.h"
#include "include/core/SkPathBuilder.h"
#include "pianoroll/piano_roll.h"

namespace fn::ui {
using pr::Warp;

// ---- velocity on the note: Cmd + Option (Ctrl + Alt) and drag up or down
bool PrCanvas::velocityAt(int hit, uint32_t mods) const {
  using T = PianoRoll::Tool;
  const T t = fR->toolNow();
  return hit >= 0 && (mods & (kPrimary | kCtrl)) && (mods & kAlt) && !(mods & kShift) && (t == T::Select || t == T::Draw || t == T::Paint || t == T::Hand || t == T::Slide);
}

void PrCanvas::velocityTo(float dy) {
  auto& N = fR->notes;
  auto& S = fR->sel;
  if (!S[(size_t)fIdx]) { std::fill(S.begin(), S.end(), 0); S[(size_t)fIdx] = 1; }
  N = fBase;
  for (size_t i = 0; i < N.size(); ++i) if (S[i]) N[i].v = std::clamp(fBase[i].v - dy / 127.0, 1 / 127.0, 1.0);  // one point is one step
  fR->lastVel = N[(size_t)fIdx].v;
  fR->drawAll();
  invalidate();
}

void PrCanvas::velocityUp() {
  fOnNote = false;
  if (fMoved) { fR->commit("Velocity"); return; }
  std::vector<int> ix;  // a click with these keys: in the selection or out of it, as with Cmd alone
  for (int i : fR->selected()) if (i != fIdx) ix.push_back(i);
  if (!fR->sel[(size_t)fIdx]) ix.push_back(fIdx);
  fR->selectIdx(ix, false);
  invalidate();
}

void PrCanvas::drawVelocity(SkCanvas* c, const Ctx& x) {
  if (fG != G::Vel || !fOnNote || !fMoved || fIdx < 0 || fIdx >= (int)fR->notes.size()) return;
  const pr::Note& n = fR->notes[(size_t)fIdx];
  const std::string s = std::to_string((int)std::lround(n.v * 127));
  const float w = textW(x, s, 11, true) + 12, h = 18;
  const SkRect r = noteRect(n);
  float l = r.right() + 6;
  if (l + w > bounds().width() - 4) l = std::max(KEYW + 2, r.left() - 6 - w);
  const SkRect t = SkRect::MakeXYWH(l, std::clamp(r.centerY() - h / 2, RUL + 2, std::max(RUL + 2, gridBottom() - h - 2)), w, h);
  c->drawRoundRect(t, ctlCorner(5), ctlCorner(5), fillP(x.th.display));
  textAt(c, x, s, t.left() + 6, t.top() + 13, 11, x.th.ink, true);
}

// ---- the speed curve: across = where the notes go, up = where they were
SkRect PrCanvas::curveRect() const {
  if (fR->moves().kind != MoveEdit::Speed || !fR->toolWindow(PianoRoll::WMoves)) return SkRect::MakeEmpty();
  const auto [a, z] = fR->moves().span();
  if (z <= a) return SkRect::MakeEmpty();
  const float top = RUL + 6, foot0 = std::max(top + 20, gridBottom() - foot - 6);
  float t = 1e9f, b = -1e9f;
  const bool some = fR->selCount() > 0;
  for (size_t i = 0; i < fR->notes.size(); ++i) {
    if ((some && !fR->sel[i]) || !mine(fR->notes[i])) continue;
    const SkRect r = noteRect(fR->notes[i]);
    t = std::min(t, r.top());
    b = std::max(b, r.bottom());
  }
  if (b <= t) return SkRect::MakeEmpty();
  constexpr float kLeast = 90;  // a line of notes on one row still gets a curve one can hold
  if (b - t < kLeast) { const float m = (t + b) / 2; t = m - kLeast / 2; b = m + kLeast / 2; }
  t = std::clamp(t, top, foot0 - 20);
  b = std::clamp(b, t + 20, foot0);
  return SkRect::MakeLTRB(xOf(a), t, xOf(z), b);
}

SkPoint PrCanvas::curveDot() const {
  const SkRect r = curveRect();
  const Warp& w = fR->moves().curve;
  return {r.left() + r.width() * float(.25 + .5 * w.x), r.bottom() - r.height() * float(.25 + .5 * w.y)};
}

bool PrCanvas::onCurveDot(SkPoint p) const {
  if (curveRect().isEmpty() || p.x() < KEYW || p.y() < RUL || p.y() >= gridBottom()) return false;
  const SkPoint d = curveDot();
  return std::hypot(p.x() - d.x(), p.y() - d.y()) <= 10;
}

void PrCanvas::curveTo(SkPoint p, bool done) {
  const SkRect r = curveRect();
  if (r.width() < 1 || r.height() < 1) return;
  Warp& w = fR->moves().curve;
  auto handle = [](double v) { return std::clamp((v - .25) / .5, Warp::kLeast, 1 - Warp::kLeast); };
  w.x = handle((p.x() - r.left()) / r.width());
  w.y = handle((r.bottom() - p.y()) / r.height());
  if (std::fabs(w.x - w.y) < 0.04) w.x = w.y = 0.5;  // it catches at the straight line
  fR->moves().apply(done);
  fR->notesChanged();
  fR->drawAll();
  invalidate();
}

void PrCanvas::drawCurve(SkCanvas* c, const Ctx& x, bool dark) {
  const SkRect r = curveRect();
  if (r.isEmpty()) return;
  const Warp& w = fR->moves().curve;
  const SkColor ink = dark ? SK_ColorWHITE : SK_ColorBLACK;
  c->drawLine(r.left(), r.bottom(), r.right(), r.top(), lineP(withAlpha(ink, 0.25f), 1));
  SkPathBuilder b;
  b.moveTo(r.left(), r.bottom());
  b.quadTo({r.left() + r.width() * float(w.x), r.bottom() - r.height() * float(w.y)}, {r.right(), r.top()});
  c->drawPath(b.detach(), lineP(withAlpha(ink, 0.9f), 2));
  const SkPoint d = curveDot();
  c->drawCircle(d, 7, fillP(ink));
  c->drawCircle(d, 5, fillP(x.th.accent));
}

}  // namespace fn::ui
