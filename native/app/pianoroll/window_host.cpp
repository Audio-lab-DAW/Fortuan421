// Fortuan Native: the note editor as a floating window (Ilja, 23 Dec 2026: "like we had it in the web version", and a
// real floating window, not a strip docked under the tracks). The same PianoRoll, the same round bars of icon buttons
// the editor inside a clip has, now at the top of a window that stands over the arrangement:
//   - one pane (Ilja, 24 Dec 2026: "make the tools at the top together with the window pill, one window"): on top the keys
//     in named groups (note_bars.h) and the window pill in the corner (name of the clip, "In clip", the window's menu, X);
//     under them the notes, the boxes at the right, the hint line;
//   - the pane is glass: the arrangement shows through it, softly (Window::Sheet keeps the picture of what is behind). Only its
//     frame shows it: the top with the keys, the hint line and its rim. Notes, keys, ruler, lanes and the boxes stand on
//     solid ground (Ilja, 25 Dec 2026: "glass in less places, not change the way the glass works"). Settings > Look > Theme >
//     Glass windows ("glass.notes") makes all of it glass;
//   - the pill, every empty place on top and the window's rim move it; the right edge, the bottom edge and the corner
//     between them resize it; a double-click on its top fills the arrangement, again goes back;
//   - it stands anywhere: over the devices, the transport bar and the Map too, and part of it past the app window's edges
//     (never so far that it cannot be taken). Only the row of the song tabs, with the app window's own buttons, stays free.
//     Where it stands is kept in the settings ("winX" .. "winH", "winOut").
// While it is a window it is a child of the app window's root, over the devices and the Map and under menus and the keyboard
// piano; in a clip it is a child of ArrangeScreen (rehome()). Keys it does not use go on to the arrangement either way
// (View::keysTo). Nothing here draws on a timer (docs/perf/cpu-rules.md): a move or a resize lays out and paints on
// pointer moves only.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/float_glass.h"
#include "arrange/bar_parts.h"
#include "core/ui/win_tab.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkGradientShader.h"
#include "pianoroll/piano_roll.h"
#include "core/ui/materials.h"
#include "core/ui/glass_windows.h"
#include "pianoroll/clip_tabs.h"
#include "pianoroll/note_bars.h"
#include "pianoroll/note_calm.h"
#include "pianoroll/select_box.h"
#include "yoga/Yoga.h"

namespace fn::ui {

namespace {
constexpr float kSide = 6, kFoot = 8, kMinH = 300, kKeep = 6, kTake = 140;  // kFoot: how far up the bottom edge can be taken; kTake: what always stays in sight
// GL2, smoked glass all over (Ilja, 24 Dec 2026): how soft, how much of the smoke, how strong the colours behind it.
// It was drawn with a blur of 22, which leaves only colours of the arrangement; Ilja wants to see the arrangement: 8
constexpr float kGlassDown = 3, kGlassBlur = 8, kGlassTint = 0.52f, kGlassVivid = 1.3f;
constexpr SkColor kGlassSmoke = 0xff12151f;
constexpr float kIn = 7, kHint = 22, kColumn = 190, kMinW = 620;           // the body: around the notes, its hint line, the boxes
void setAbs(View* v, float l, float t, float w, float h) {
  YGNodeStyleSetPositionType(v->node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(v->node(), YGEdgeLeft, l);
  YGNodeStyleSetPosition(v->node(), YGEdgeTop, t);
  if (w >= 0) v->width(w); else YGNodeStyleSetWidthAuto(v->node());
  if (h >= 0) v->height(h);
}
float pt(YGValue v) { return v.unit == YGUnitPoint ? v.value : 0; }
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
  fWinTab->leadIn(this);
  fWinTab->setHidden(true);
  fWinTab->lead->setHidden(true);
}

std::vector<MenuItem> PianoRoll::winMenu() {
  std::vector<MenuItem> m;
  if (!slotClip) m.push_back({"Edit inside the clip", [this] { setHost(true); }});
  MenuItem fill{"Fill the arrangement", [this] { fillWindow(!fFilled); }};
  fill.check = true;
  fill.checked = fFilled;
  m.push_back(std::move(fill));
  MenuItem home{"Back to its first place", [this] { fFilled = fWinOut = false; setWin(SkRect::MakeEmpty(), true); }};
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
  fWinTab->setHidden(inClip);
  fWinTab->lead->setHidden(inClip);
  fSide->setHidden(inClip);
  if (inClip) fTabs->setHidden(true);
  if (!inClip) fTrackBoxes->setHidden(true);
  outset = inClip ? 3 : 32;           // the window's shadow
  coversMeters = lightRoom = !inClip;  // a solid panel over the track headers: their meters stay under it
}

float PianoRoll::winMinW() const { return kMinW; }

// The window's own home: the root, over the devices and the Map. In a clip, and while another screen is shown: the arrangement.
void PianoRoll::rehome() {
  Window* w = window();
  if (!w || !parent()) return;
  bool seen = true;
  for (const View* v = fS; v; v = v->parent()) seen &= !v->hidden();
  View* to = !inClip && seen && w->root() ? w->root() : fS;
  if (parent() != to) {
    std::unique_ptr<View> me = parent()->takeChild(this);
    to->addChild(std::move(me));
  }
  std::vector<View*> order;
  for (auto& k : to->children()) order.push_back(k.get());
  auto pull = [&](View* v) {
    const auto at = std::find(order.begin(), order.end(), v);
    if (!v || at == order.end()) return false;
    order.erase(at);
    return true;
  };
  if (to == fS) {  // under the Mixer
    pull(this);
    order.insert(std::find(order.begin(), order.end(), (View*)fS->mixer()), this);
  } else {
    std::vector<View*> top;  // over everything but the keyboard piano; what belongs to the bars stays under it
    std::vector<View*> over = fS->mapTabs();
    over.insert(over.begin(), (View*)fS->shelf());
    over.push_back(this);
    for (View* v : over) if (pull(v)) top.push_back(v);
    order.insert(std::find(order.begin(), order.end(), fS->overNotes), top.begin(), top.end());
  }
  to->orderChildren(order);
}

SkRect PianoRoll::clearRoom() const {  // the part of the arrangement in the clear, in the parent's points
  const SkRect p = parent()->winRect(), a = fS->winRect();
  const float k = std::max(0.01f, parent()->winScale()), s = fS->winScale();
  if (parent() == fS) return fS->bounds();
  return SkRect::MakeXYWH((a.left() - p.left()) / k, (a.top() - p.top()) / k, fS->bounds().width() * s / k, fS->bounds().height() * s / k);
}

float PianoRoll::topFree() const {  // under the row of the song tabs, which holds the app window's own buttons
  const View* t = fS->topRow();
  if (!t || t->hidden()) return kKeep;
  return std::max(kKeep, (t->winRect().bottom() - parent()->winRect().top()) / std::max(0.01f, parent()->winScale()) + 2);
}

SkRect PianoRoll::winFit(SkRect r) const {
  const SkRect a = parent()->bounds();
  const float top = topFree(), roomW = std::max(200.f, a.width() - 2 * kKeep), roomH = std::max(160.f, a.height() - top - kKeep);
  const float minW = std::min(winMinW(), roomW), minH = std::min(kMinH, roomH);
  const bool first = r.isEmpty();
  if (first) {  // a new one: over the timeline (the track list stays in sight), as tall as the room there is allows
    const SkRect f = clearRoom();
    const float room = std::max(160.f, f.height() - 2 * kKeep);
    const float tl = std::clamp(fS->timeline()->winRect().left() - fS->winRect().left(), 0.f, a.width() * 0.4f) / std::max(0.01f, fS->winScale());
    const float w = std::clamp(std::min(1400.f, f.width() - tl - 2 * kKeep), minW, roomW), h = std::clamp(room * 0.9f, std::min(360.f, room), std::min(700.f, room));
    r = SkRect::MakeXYWH(f.left() + std::min(tl + kKeep, f.width() - kKeep - w), f.bottom() - kKeep - 4 - h, w, h);
  }
  const float w = std::clamp(r.width(), minW, roomW), h = std::clamp(r.height(), minH, roomH);
  const bool out = fWinOut && !first;  // the user left a part of it past the edge
  const float x0 = out ? kTake - w : kKeep, x1 = out ? a.width() - kTake : std::max(kKeep, a.width() - kKeep - w);
  const float y1 = out ? a.height() - 50 : a.height() - kKeep - h;
  return SkRect::MakeXYWH(std::round(std::clamp(r.left(), x0, std::max(x0, x1))), std::round(std::clamp(r.top(), top, std::max(top, y1))), std::round(w), std::round(h));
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
  if (!isOpen()) return;
  rehome();
  const SkRect a = parent()->bounds();
  if (a.width() == fRoom.width() && a.height() == fRoom.height() && clearRoom() == fClear) return;
  placeWindow();
}

void PianoRoll::placeWindow() {
  if (inClip || clipId.empty() || hidden()) return;
  rehome();
  const SkRect a = parent()->bounds();
  if (a.width() < 60 || a.height() < 60 || fS->bounds().width() < 60) return;  // before the first layout
  fRoom = {a.width(), a.height()};
  fClear = clearRoom();
  setUnder(0);
  clips = false;
  const SkRect was = frame();
  SkRect r = fFilled ? fClear.makeInset(kKeep, kKeep) : winFit(win);
  if (fFilled) r.fTop = std::max(r.top(), std::min(topFree(), r.bottom() - 160));
  YGNodeStyleSetPosition(node(), YGEdgeLeft, r.left());
  YGNodeStyleSetPosition(node(), YGEdgeTop, r.top());
  width(r.width());
  height(r.height());
  // on top the name, the keys, the gear and the X; under them the notes, the boxes at the right, the hint line at the foot
  const float W = r.width(), H = r.height();
  const float named = std::min(150.f, fWinTab->leadWidth());
  fHeadH = fBar->layWindow(W, fWinTab->fullWidth() + 2 * WinTab::kInset, named + 14);
  setAbs(fWinTab->lead, NoteBar::kPadX, NoteBar::kTop + NoteBar::kTitleH + (NoteBar::kKeyH - WinTab::kH) / 2, named, WinTab::kH);  // in line with the buttons
  setAbs(fBar, 0, 0, W, fHeadH);
  const float ch = std::max(40.f, H - fHeadH - kIn - kHint), cw = W - 2 * kIn - kColumn - 7;
  const float row = fTabs->sync() ? ClipTabs::kH + 4 : 0;  // one clip and no ghosts: no tabs
  fTabs->setHidden(row <= 0);
  if (row > 0) setAbs(fTabs, kIn, fHeadH + kIn, cw, ClipTabs::kH);
  setAbs(fCanvas, kIn, fHeadH + kIn + row, cw, ch - row);
  setAbs(fSelBar, kIn, fHeadH + kIn + row, cw, ch - row);
  setAbs(fSteps, kIn, fHeadH + kIn, cw, ch);
  setAbs(fSide, W - kIn - kColumn, fHeadH + kIn, kColumn, ch);
  fSide->content()->width(kColumn);
  const float bh = fBoxes->lay(kColumn, ch);
  setAbs(fBoxes, 0, 0, kColumn, bh);
  fSide->content()->height(bh);
  fSide->scrollTo(fSide->offset());
  relayout();
  fCanvas->invalidate();
  invalidate();
  glassFor();
  if (window() && was != r) {  // where it was: what is behind shows there again
    const SkRect p = parent()->winRect();
    const float k = parent()->winScale();
    window()->invalidateWin(SkRect::MakeXYWH(p.left() + was.left() * k, p.top() + was.top() * k, was.width() * k, was.height() * k).makeOutset(outset * k, outset * k));
  }
}

// The glass: a soft picture of what is behind the window, taken by the app window when something there has changed. While
// the window is moved it shows all of the app window, so a move takes no new one.
void PianoRoll::glassFor() {
  Window* w = window();
  if (!w) return;
  const bool on = isOpen() && !inClip && parent() == w->root() && parent() != fS;
  if (!on) {
    if (w->sheet.v == this) w->sheet = {};
    fGlass = {};
    fGlassPic.reset();
    fGlassAt = SkRect::MakeEmpty();
    return;
  }
  if (w->sheet.v != this) {
    w->sheet.v = this;
    w->sheet.pane = [this] {
      const float in = windowCorner() * 0.3f + 1;  // beside its round corners what is behind shows as it is
      const SkRect r = winRect().makeInset(in * winScale(), in * winScale());
      return r.isEmpty() ? SkRect::MakeEmpty() : r;
    };
    w->sheet.reads = [this] {
      if (fGrab != Grab::None) return SkRect::MakeWH(window()->size().width(), window()->size().height());
      return winRect().makeOutset(24, 24);
    };
    w->sheet.take = [this](SkCanvas* c, sk_sp<SkImage> behind, const SkRect& at, float k) {
      const SkISize px = behind->dimensions();
      fGlassPic.reset();  // or the surface keeps the old picture and copies itself
      fGlassPic = fGlass.take(c, std::move(behind), px, k, kGlassDown, kGlassBlur);
      fGlassAt = at;
      ++glassPictures;
    };
  }
  w->sheet.glass = texturesOn;
  if (!texturesOn) { fGlassPic.reset(); fGlassAt = SkRect::MakeEmpty(); return; }
  // the place it will stand in: this layout's frame is not set yet
  const SkRect p = parent()->winRect();
  const float k = parent()->winScale(), l = pt(YGNodeStyleGetPosition(node(), YGEdgeLeft)), t = pt(YGNodeStyleGetPosition(node(), YGEdgeTop));
  SkRect to = SkRect::MakeXYWH(p.left() + l * k, p.top() + t * k, pt(YGNodeStyleGetWidth(node())) * k, pt(YGNodeStyleGetHeight(node())) * k).makeOutset(12, 12);
  if (!to.intersect(SkRect::MakeWH(w->size().width(), w->size().height())) || !fGlassPic || !fGlassAt.makeOutset(1, 1).contains(to)) w->renewSheet();
}

// ---- drawing
void PianoRoll::paint(SkCanvas* c, const Ctx& x) {
  if (inClip) return;
  const Theme& th = x.th;
  const SkRect b = bounds();
  if (window() && window()->sheet.v == this && window()->sheet.glass != texturesOn) glassFor();  // Settings > Performance
  if (!c->quickReject(b.makeOutset(32, 32))) drawPaneShade(c, b, th.light);
  const SkColor body = solidBody(th);
  if (fGlassPic && texturesOn) {
    const SkRect w = winRect();
    const float k = std::max(0.01f, winScale());
    const SkRect at = SkRect::MakeXYWH((fGlassAt.left() - w.left()) / k, (fGlassAt.top() - w.top()) / k, fGlassAt.width() / k, fGlassAt.height() / k);
    drawFrost(c, fGlassPic, at, b, windowCorner(), th.light ? body : kGlassSmoke, th.light ? 0.62f : kGlassTint, 1, kGlassVivid);
    if (!fullGlass("notes")) {
      SkRect in = fCanvas->hidden() ? fSteps->frame() : fCanvas->frame();  // all the room under the top: tabs, notes and lanes, the column of boxes
      if (!fTabs->hidden()) in.join(fTabs->frame());
      in.join(fSide->frame());
      c->drawRect(in, fillP(body));
    }
  } else c->drawRRect(SkRRect::MakeRectXY(b, windowCorner(), windowCorner()), fillP(body));
  // the hint line: the tool, what the hand and the keys do with it, and which notes are selected (left away without room)
  const float base = b.bottom() - 8, end = b.right() - 22;
  float from = b.left() + 14, to = end;
  const SkColor strong = th.light ? th.ink : pageC(0xffe3e7f0), quiet = th.light ? th.lab : pageC(0xffb4bbc9);
  if (const std::string s = selText(); !s.empty()) {
    const float w = textW(x, s, 10.5f, true);
    if (w < b.width() * 0.4f) { textAt(c, x, s, end - w, base, 10.5f, strong, true); to = end - w - 16; }
  }
  const std::string t = toolName(tool);
  textAt(c, x, t, from, base, 10.5f, strong, false, true);
  from += textW(x, t, 10.5f) + 14;
  for (const std::string& part : hintWords(toolHint())) {
    const float w = textW(x, part, 10.5f);
    if (from + w > to) break;
    textAt(c, x, part, from, base, 10.5f, quiet);
    from += w + 16;
  }
}

// One line round the whole open clip: name, ruler, notes and the tools, which are its foot (Ilja, 24 Dec 2026)
void PianoRoll::clipLine(SkCanvas* c) const {
  const SkRect f = fBar->frame(), foot = f.makeInset(0.75f, 0.75f);
  if (fBar->hidden()) return;
  const std::vector<PrCanvas*> all = canvases();
  constexpr float r = NoteBar::kFootCorner;
  c->save();
  if (clips) c->clipRect(area());
  std::vector<SkRect> line;  // the foot and the clips that stand on it: one line goes round them together
  SkColor col = color;
  bool reaches = false;  // the tools reach past a short clip
  auto draw = [&](const SkRect& p, SkColor of) { c->drawRRect(SkRRect::MakeRectXY(p, r, r), edgeP(mix(of, pageC(0xffffffff), 0.45f), 1.5f)); };  // the name strip's own colour
  for (const PrCanvas* k : all) {
    const SkRect n = k->frame();
    if (n.width() <= k->KEYW || (several() && k->hidden())) continue;
    const SkColor own = several() ? k->own().color : color;
    if (several() && (std::fabs(n.bottom() - f.top()) > 1.5f || n.right() <= f.left() || n.left() + k->KEYW >= f.right())) {  // a clip further up, one of several: a line of its own
      draw(SkRect::MakeLTRB(n.left() + k->KEYW, n.top(), n.right(), n.bottom()).makeInset(0.75f, 0.75f), own);
      continue;
    }
    const SkRect box = SkRect::MakeLTRB(n.left() + k->KEYW, n.top(), n.right(), f.bottom()).makeInset(0.75f, 0.75f);
    if (line.empty()) col = own;
    line.push_back(box);
    reaches |= foot.left() < box.left() - 0.5f || foot.right() > box.right() + 0.5f;
  }
  if (line.empty()) {
    if (several()) draw(foot, col);  // its clips are out of view: the tools alone
  } else if (line.size() == 1 && !reaches) draw(line[0], col);
  else {  // everything the line's outer side holds, less what its inner side holds (the web build's Skia has no SkPathOps)
    if (reaches) line.push_back(foot);
    auto side = [&](const SkRect& q, float by) { return SkRRect::MakeRectXY(q.makeOutset(by, by), r + by, r + by); };
    for (const SkRect& q : line) c->clipRRect(side(q, -0.75f), SkClipOp::kDifference, true);
    for (const SkRect& q : line) c->drawRRect(side(q, 0.75f), fillP(mix(col, pageC(0xffffffff), 0.45f)));
  }
  c->restore();
}

void PianoRoll::paintOver(SkCanvas* c, const Ctx& x) {
  if (inClip) { clipLine(c); return; }
  const Theme& th = x.th;
  const SkRect b = bounds();
  const bool sizing = fGrab == Grab::Right || fGrab == Grab::Bottom || fGrab == Grab::Corner;
  if (fGrab == Grab::Move && fDragged) c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), windowCorner(), windowCorner()), edgeP(th.accent, 1));
  else {  // the light on the glass's edge, from above
    const SkPoint at[2] = {{0, b.top()}, {0, b.bottom()}};
    const SkColor light = th.light ? SK_ColorBLACK : SK_ColorWHITE, col[2] = {withAlpha(light, 0.26f), withAlpha(light, 0.1f)};
    SkPaint rim = edgeP(SK_ColorWHITE, 1);
    rim.setShader(SkGradientShader::MakeLinear(at, col, nullptr, 2, SkTileMode::kClamp));
    c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), windowCorner(), windowCorner()), rim);
  }
  if (fFilled) return;
  for (int i = 0; i < 3; ++i)  // the corner that resizes: three short diagonals
    c->drawLine(b.right() - 5 - i * 3.5f, b.bottom() - 3.5f, b.right() - 3.5f, b.bottom() - 5 - i * 3.5f, edgeP(sizing ? th.accent : th.mut, 1));
}

void PianoRoll::covers(std::vector<SkRRect>& out) const {
  if (inClip) { coverClip(out); return; }
  const float r = windowCorner() * 0.85f * winScale();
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
    const float k = std::max(0.01f, parent()->winScale()), dx = (at.x() - fGrabAt.x()) / k, dy = (at.y() - fGrabAt.y()) / k;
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
    fWinOut = true;  // while it moves it may go past the edges; letting it go decides
    setWin(r, false);
    return true;
  }
  if (e.kind == PointerEvent::Up && fGrab != Grab::None) {
    const bool moved = fDragged;
    if (moved && !fFilled) fWinOut = !parent()->bounds().makeInset(kKeep, 0).contains(frame());
    fGrab = Grab::None;
    fDragged = false;
    invalidate();
    if (moved) settingsChanged();
    return true;
  }
  return true;
}

}  // namespace fn::ui
