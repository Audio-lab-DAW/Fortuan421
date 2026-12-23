// Fortuan Native: the note editor as a floating window (Ilja, 23 Dec 2026: "like we had it in the web version", and a
// real floating window, not a strip docked under the tracks). The same PianoRoll, the same round bars of icon buttons
// the editor inside a clip has, now at the top of a window that stands over the arrangement:
//   - a solid rounded body with the corner every window has, and the window pill inside its upper right corner
//     (name of the clip, "In clip", the window's menu, X);
//   - the pill, the bars' empty places and the window's rim move it; the right edge, the bottom edge and the corner
//     between them resize it; a double-click on its top fills the arrangement, again goes back;
//   - it stays inside the part of the arrangement that is in the clear (never under the devices or the transport bar),
//     and where it stands is kept in the settings ("winX" .. "winH").
// It is a child of ArrangeScreen like the Mixer (which stands over it), not a layer of its own: every key, the playhead
// and the arrangement's view keep reaching it as before. Nothing here draws on a timer (docs/perf/cpu-rules.md): a move
// or a resize lays out and paints on pointer moves only.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "core/ui/win_tab.h"
#include "include/core/SkRRect.h"
#include "pianoroll/piano_roll.h"
#include "pianoroll/pic_look.h"
#include "yoga/Yoga.h"

namespace fn::ui {

namespace {
constexpr float kPad = 8, kTop = 6, kBarH = 30, kRowGap = 4, kSide = 6, kFoot = 8, kMinH = 240, kKeep = 6;
void setAbs(View* v, float l, float t, float w, float h) {
  YGNodeStyleSetPositionType(v->node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(v->node(), YGEdgeLeft, l);
  YGNodeStyleSetPosition(v->node(), YGEdgeTop, t);
  if (w >= 0) v->width(w); else YGNodeStyleSetWidthAuto(v->node());
  if (h >= 0) v->height(h);
}
SkPaint edgeP(SkColor c, float w) {
  SkPaint p;
  p.setColor(c);
  p.setStroke(true);
  p.setStrokeWidth(w);
  p.setAntiAlias(true);
  return p;
}
}  // namespace

void PianoRoll::buildWindow() {
  fWinTab = add<WinTab>("Notes", [this] { close(); }, [this] { return winMenu(); }, true);
  fWinTab->shut->tip = "Close the note editor (Esc)";
  fInClipBtn = fWinTab->addTool({"In clip", nullptr, [this] { setHost(true); }, "Edit these notes inside the clip in the arrangement, lined up with the other clips"});
  fWinTab->setHidden(true);
}

std::vector<MenuItem> PianoRoll::winMenu() {
  std::vector<MenuItem> m;
  if (!slotClip) m.push_back({"Edit inside the clip", [this] { setHost(true); }});
  MenuItem fill{"Fill the arrangement", [this] { fillWindow(!fFilled); }};
  fill.check = true;
  fill.checked = fFilled;
  m.push_back(std::move(fill));
  MenuItem home{"Back to its first place", [this] { fFilled = false; setWin(SkRect::MakeEmpty(), true); }};
  home.disabled = win.isEmpty() && !fFilled;
  m.push_back(std::move(home));
  return m;
}

void PianoRoll::nameWindow(const std::string& track) {
  if (!fWinTab) return;
  std::string n = fClipName.empty() ? track : fClipName;
  if (n.empty()) n = "Notes";
  fWinTab->setName(n);
}

void PianoRoll::hostLook() {
  for (View* v : {(View*)fWinPill, (View*)fShutPill, fEndSep}) v->setHidden(!inClip);  // the window's own pill has both
  fWinTab->setHidden(inClip);
  fPicGhost->setHidden(inClip);
  fPicBar->setHidden(false);
  fFx[1].bar->setHidden(false);
  static_cast<PicBar*>(fPicBar)->flat = !inClip;
  static_cast<PicBar*>(fFx[1].bar)->flat = !inClip;
  outset = inClip ? 3 : 16;           // the window's drawn shadow
  coversMeters = lightRoom = !inClip;  // a solid panel over the track headers: their meters stay under it
}

float PianoRoll::winMinW() const { return picBarWidth() + (fWinTab ? fWinTab->fullWidth() + WinTab::kInset + 8 : 0) + 2 * kPad; }

SkRect PianoRoll::winFit(SkRect r) const {
  const SkRect a = fS->bounds();
  const float roomW = std::max(200.f, a.width() - 2 * kKeep), roomH = std::max(160.f, a.height() - 2 * kKeep);
  const float minW = std::min(winMinW(), roomW), minH = std::min(kMinH, roomH);
  if (r.isEmpty()) {  // a new one: over the timeline (the track list stays in sight), as tall as the room there is allows
    const float tl = std::clamp(fS->timeline()->winRect().left() - fS->winRect().left(), 0.f, a.width() * 0.4f) / std::max(0.01f, fS->winScale());
    const float w = std::clamp(std::min(1240.f, a.width() - tl - 2 * kKeep), minW, roomW), h = std::clamp(roomH * 0.86f, std::min(320.f, roomH), std::min(640.f, roomH));
    r = SkRect::MakeXYWH(std::min(tl + kKeep, a.width() - kKeep - w), a.height() - kKeep - 4 - h, w, h);
  }
  const float w = std::clamp(r.width(), minW, roomW), h = std::clamp(r.height(), minH, roomH);
  const float x = std::clamp(r.left(), kKeep, std::max(kKeep, a.width() - kKeep - w)), y = std::clamp(r.top(), kKeep, std::max(kKeep, a.height() - kKeep - h));
  return SkRect::MakeXYWH(std::round(x), std::round(y), std::round(w), std::round(h));
}

void PianoRoll::setWin(SkRect r, bool save) {
  win = r.isEmpty() ? r : winFit(r);
  placeWindow();
  if (save) settingsChanged();
}

void PianoRoll::fillWindow(bool on) {
  if (on == fFilled) return;
  if (on) fBefore = win;
  fFilled = on;
  if (!on) win = fBefore;
  placeWindow();
  if (isOpen()) { fCanvas->needFit = true; fCanvas->invalidate(); }
  settingsChanged();
}

void PianoRoll::windowRoom() {
  const SkRect a = fS->bounds();
  if (a.width() == fRoom.width() && a.height() == fRoom.height()) return;
  placeWindow();
}

void PianoRoll::placeWindow() {
  if (inClip || clipId.empty() || hidden()) return;
  const SkRect a = fS->bounds();
  if (a.width() < 60 || a.height() < 60) return;  // before the first layout
  fRoom = {a.width(), a.height()};
  const SkRect was = frame();
  const SkRect r = fFilled ? a.makeInset(kKeep, kKeep) : winFit(win);
  YGNodeStyleSetPosition(node(), YGEdgeLeft, r.left());
  YGNodeStyleSetPosition(node(), YGEdgeTop, r.top());
  width(r.width());
  height(r.height());
  // the top: the tools, then the quantize row beside them when both fit left of the pill, else under them
  const float W = r.width(), H = r.height(), pillW = fWinTab->fullWidth() + WinTab::kInset + 8, picW = picBarWidth();
  const float row1 = W - 2 * kPad - pillW;
  FxRow& f = fFx[1];
  const bool one = picW + kRowGap + fxWidth(f, 0) <= row1;
  foldFx(f, one ? row1 - picW - kRowGap : W - 2 * kPad);
  setAbs(fPicBar, kPad, kTop, -1, kBarH);
  if (one) setAbs(f.bar, kPad + picW + kRowGap, kTop, -1, kBarH);
  else setAbs(f.bar, kPad, kTop + kBarH + kRowGap, -1, kBarH);
  fHeadH = kTop + (one ? kBarH : 2 * kBarH + kRowGap) + kTop;
  const float ch = std::max(40.f, H - fHeadH - kFoot);
  setAbs(fCanvas, kSide, fHeadH, W - 2 * kSide, ch);
  setAbs(fSteps, kSide, fHeadH, W - 2 * kSide, ch);
  relayout();
  fCanvas->invalidate();
  invalidate();
  if (window() && was != r) {  // where it was: the arrangement shows there again
    const SkRect p = fS->winRect();
    const float k = fS->winScale();
    window()->invalidateWin(SkRect::MakeXYWH(p.left() + was.left() * k, p.top() + was.top() * k, was.width() * k, was.height() * k).makeOutset(18 * k, 18 * k));
  }
}

// ---- drawing
void PianoRoll::paint(SkCanvas* c, const Ctx& x) {
  if (inClip) return;
  const Theme& th = x.th;
  const SkRRect rr = SkRRect::MakeRectXY(bounds(), kWindowCorner, kWindowCorner);
  // a soft shadow as three flat outlines (no blur: cheap on every partial frame), then the solid body
  for (int i = 3; i >= 1; --i) c->drawRRect(rr, edgeP(withAlpha(SK_ColorBLACK, i == 3 ? 0.07f : 0.1f), i * 5.f));
  c->drawRRect(rr, fillP(mix(th.panel, deep(th), 0.85f)));
}

void PianoRoll::paintOver(SkCanvas* c, const Ctx& x) {
  if (inClip) return;
  const Theme& th = x.th;
  const SkRect b = bounds();
  const bool sizing = fGrab == Grab::Right || fGrab == Grab::Bottom || fGrab == Grab::Corner;
  c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), kWindowCorner, kWindowCorner), edgeP(fGrab == Grab::Move && fDragged ? th.accent : th.line, 1));
  if (fFilled) return;
  for (int i = 0; i < 3; ++i)  // the corner that resizes: three short diagonals
    c->drawLine(b.right() - 5 - i * 3.5f, b.bottom() - 3.5f, b.right() - 3.5f, b.bottom() - 5 - i * 3.5f, edgeP(sizing ? th.accent : th.mut, 1));
}

void PianoRoll::covers(std::vector<SkRRect>& out) const {
  if (inClip) { coverClip(out); return; }
  const float r = kWindowCorner * 0.85f * winScale();
  out.push_back(SkRRect::MakeRectXY(winRect(), r, r));
}

// ---- moving and resizing
PianoRoll::Grab PianoRoll::grabAt(SkPoint p) const {
  const SkRect b = bounds();
  if (fFilled) return Grab::Move;
  const bool right = p.x() > b.right() - kSide, bottom = p.y() > b.bottom() - kFoot;
  if ((right && p.y() > b.bottom() - 18) || (bottom && p.x() > b.right() - 18)) return Grab::Corner;
  return right ? Grab::Right : bottom ? Grab::Bottom : Grab::Move;
}

Cursor PianoRoll::cursorAt(SkPoint p, uint32_t) const {
  if (inClip) return cursor;
  switch (fGrab != Grab::None ? fGrab : grabAt(p)) {
    case Grab::Right: case Grab::Corner: return Cursor::SizeH;
    case Grab::Bottom: return Cursor::SizeV;
    default: return Cursor::Arrow;
  }
}

bool PianoRoll::pointer(const PointerEvent& e, SkPoint p) {
  if (inClip) return false;
  const SkRect wr = winRect();
  const SkPoint at{wr.left() + p.x() * winScale(), wr.top() + p.y() * winScale()};
  if (e.kind == PointerEvent::Down) {
    if (e.button != 0) return true;  // the window takes the clicks on its body: the arrangement under it gets none
    const Grab g = grabAt(p);
    if (g == Grab::Move && e.clicks >= 2 && p.y() < fHeadH) { fGrab = Grab::None; fillWindow(!fFilled); return true; }
    fGrab = g;
    fDragged = false;
    fGrabAt = at;
    fGrab0 = frame();
    return true;
  }
  if (e.kind == PointerEvent::Move && fGrab != Grab::None) {
    const float k = std::max(0.01f, fS->winScale()), dx = (at.x() - fGrabAt.x()) / k, dy = (at.y() - fGrabAt.y()) / k;
    if (!fDragged && std::fabs(dx) + std::fabs(dy) < 3) return true;
    fDragged = true;
    SkRect r = fGrab0;
    if (fGrab == Grab::Move) {
      if (fFilled) return true;  // it fills the arrangement: nowhere to go
      r.offset(dx, dy);
    } else {
      if (fGrab != Grab::Bottom) r.fRight = std::max(r.left() + 100, r.right() + dx);
      if (fGrab != Grab::Right) r.fBottom = std::max(r.top() + 100, r.bottom() + dy);
    }
    setWin(r, false);
    return true;
  }
  if (e.kind == PointerEvent::Up && fGrab != Grab::None) {
    const bool moved = fDragged;
    fGrab = Grab::None;
    fDragged = false;
    invalidate();
    if (moved) settingsChanged();
    return true;
  }
  return true;
}

}  // namespace fn::ui
