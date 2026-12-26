// Fortuan Native (task W1-C): sections and markers on screen (see sections.h) and their menus. The song's side is
// song/arrange_time.cpp. A block drag only moves a line; the song changes once, on release.
#include "arrange/sections.h"
#include "arrange/tempo_row.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/live_row.h"
#include "arrange/loop_hand.h"
#include "arrange/swatches.h"
#include "core/parts_live.h"
#include "core/ui/theme_maker.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"
#include "yoga/Yoga.h"

namespace fn::ui {

namespace {
float labelW(const std::string& s) {  // a flag's width without a font at hand: close enough to hit and to clip
  size_t n = 0;
  for (unsigned char ch : s) n += (ch & 0xC0) != 0x80;
  return 12.f + std::min<size_t>(n, 24) * 6.2f;
}
}  // namespace

// ---------------------------------------------------------------------------------------------------- the row

namespace {
constexpr float kLineH = 2, kTickH = 7, kTabL = 5, kTabR = 6, kTabFont = 9.5f, kPlayW = 10;  // the closed strip
constexpr SkColor kTabInk = 0xff141415;  // colour: a name on the section's own colour, which no theme changes
SkColor tabInk(SkColor face) { return contrastOf(kTabInk, face) >= 3 ? kTabInk : SK_ColorWHITE; }
SkColor brighter(SkColor c, float k) {
  auto up = [k](U8CPU v) { return (U8CPU)std::min(255.f, v * k + 0.5f); };
  return SkColorSetARGB(SkColorGetA(c), up(SkColorGetR(c)), up(SkColorGetG(c)), up(SkColorGetB(c)));
}
}  // namespace

float ArrSectionRow::markH() const { return !fS->song() || fS->song()->markers.empty() ? 0 : slim() ? kMarkSlim : kMarkH; }
bool ArrSectionRow::slim() const { return !fS->sectionRowOn; }
bool ArrSectionRow::strip() const { return slim() && fS->song() && !fS->song()->sections.empty(); }
float ArrSectionRow::room() const { return slim() ? strip() ? kSlimH : 0 : kSecH + markH(); }

void ArrSectionRow::sync() {
  // closed, the markers hang over the foot of the ruler: the row begins there and takes no room for them
  const float h = room() + (slim() ? markH() : 0);
  if (h != YGNodeStyleGetHeight(node()).value || hidden() != (h <= 0)) {
    height(h);
    YGNodeStyleSetMargin(node(), YGEdgeTop, slim() ? -markH() : 0);
    setHidden(h <= 0);
    relayout();
    fS->ruler()->invalidate();  // its lower edge line is there only without the strip
  }
  if (window() && window()->captured() != this) {  // what is under the pointer now
    const SkPoint p = toLocal(window()->pointerPos());
    const bool in = hovered() && fS->song();
    setHot(in ? sectionHit(p, nullptr) : -1);
    setHotMark(in && slim() ? markerHit(p) : -1);
  }
  invalidate();
  if (lit() >= 0) linesMoved();
}

bool ArrSectionRow::hitSelf(SkPoint p) const { return !slim() || p.y() >= markH() || (fS->song() && markerHit(p) >= 0); }
void ArrSectionRow::covers(std::vector<SkRRect>& out) const {  // the markers' part shows the ruler
  SkRect w = winRect();
  if (slim()) w.fTop += markH() * winScale();
  out.push_back(SkRRect::MakeRect(w));
}

float ArrSectionRow::xOf(double b) const { return float((b - fS->view().x0) * fS->view().ppb); }

SkRect ArrSectionRow::sectionRect(int i) const {
  const song::Section& s = fS->song()->sections[i];
  const float a = xOf(s.start), z = xOf(s.start + s.len);
  return slim() ? SkRect::MakeLTRB(a, markH(), z, markH() + kSlimH) : SkRect::MakeLTRB(a, markH() + 1, z, markH() + kSecH - 2);
}
// where the mark of a section with its own mix stands, at the end of the part in sight (empty: none, or no room)
SkRect ArrSectionRow::mixMark(int i) const {
  if (slim() || fS->song()->sectionMix(i).empty()) return SkRect::MakeEmpty();
  const SkRect r = sectionRect(i);
  const float z = std::min(r.right() - 1, bounds().width());
  if (z - std::max(r.left(), 0.f) < 34) return SkRect::MakeEmpty();
  return SkRect::MakeLTRB(z - 23, r.top(), z - 7, r.bottom());  // the edge itself stays for the hand
}
SkRect ArrSectionRow::playMark(int i) const {
  if (!partsLive || i != fHot || i < 0 || i >= (int)fS->song()->sections.size()) return SkRect::MakeEmpty();
  const SkRect r = sectionRect(i);
  if (slim()) {
    const float a = std::max(r.left(), 0.f) + 1;
    return a + 36 > r.right() ? SkRect::MakeEmpty() : SkRect::MakeLTRB(a, r.top(), a + kPlayW + 5, r.bottom());
  }
  const float a = std::max(r.left(), 0.f) + 5;
  return a + 40 > std::min(r.right(), bounds().width()) ? SkRect::MakeEmpty() : SkRect::MakeLTRB(a, r.top(), a + 17, r.bottom());
}
void ArrSectionRow::setHot(int i) {
  if (i == fHot) return;
  fHot = i;
  if (!slim() || partsLive) invalidate();
  linesMoved();
}
void ArrSectionRow::setHotMark(int i) {
  if (i == fHotMark) return;
  fHotMark = i;
  invalidate();
}
void ArrSectionRow::hoverChanged() {
  View::hoverChanged();
  if (!hovered()) { setHot(-1); setHotMark(-1); }
}
SkRect ArrSectionRow::markerRect(int i) const {
  const song::Marker& m = fS->song()->markers[i];
  const float x = xOf(m.b);
  return slim() ? SkRect::MakeLTRB(x - 5, markH() - 8, x + 5, markH()) : SkRect::MakeXYWH(x, 1, labelW(m.name), kMarkH - 2);
}

int ArrSectionRow::lit() const {
  const bool hand = fMoved && (fG == G::Block || fG == G::Label || fG == G::EdgeL || fG == G::EdgeR);
  const int i = hand ? fIdx : fG == G::Marker || fG == G::Draw ? -1 : fHot;
  return fS->song() && i < (int)fS->song()->sections.size() ? i : -1;
}
void ArrSectionRow::linesMoved() {
  overlayMoved();
  fS->timeline()->overlayMoved();
}

SkRect ArrTimeline::sectionLine(int end) const {
  const int i = fS->fSong && !fS->fSong->liveOn ? fS->sectionRow->lit() : -1;
  if (i < 0) return SkRect::MakeEmpty();
  const song::Section& s = fS->fSong->sections[(size_t)i];
  const float x = xOf(end == 1 ? s.start : s.start + s.len);
  return x < area().left() - 1 || x > area().right() ? SkRect::MakeEmpty() : LinePos::line(this, x, 1, 0, area().height());
}
SkRect dropLine(const View* v, ArrangeScreen* A, float top, float bottom) {
  if (A->dropBeat < 0) return SkRect::MakeEmpty();
  const float x = LinePos::snap(v, float((A->dropBeat - A->view().x0) * A->view().ppb));
  return SkRect::MakeLTRB(x - 1, top, x + 1, bottom);
}
SkColor dropInk(const Theme& th) { return th.light ? th.ink : SK_ColorWHITE; }

void ArrSectionRow::playheadTo(double beat) {
  if (fPlay.moved(this, (beat - fS->view().x0) * fS->view().ppb, area().left() - 4, area().right() + 4)) overlayMoved();
}

SkRect ArrSectionRow::playedRect() const {
  const song::Song* S = fS->song();
  const int i = S && fS->playing() ? S->sectionAt(fS->beatNow()) : -1;
  if (i < 0) return SkRect::MakeEmpty();
  SkRect r = sectionRect(i);
  if (slim()) r.fBottom = r.top() + kLineH;
  r.fRight = std::min({r.right() - 1, area().right(), LinePos::snap(this, xOf(fS->beatNow()))});
  r.fLeft = std::max(r.left(), area().left());
  return r.right() > r.left() ? r : SkRect::MakeEmpty();
}

// what moves while the song plays, and where a dragged block lands: over the finished picture, nothing is painted again
void ArrSectionRow::paintOverlay(SkCanvas* c, const Ctx& x) {
  const song::Song* S = fS->song();
  if (!S || S->liveOn) return;
  if (const SkRect r = playedRect(); !r.isEmpty()) {
    if (slim()) c->drawRect(r, fillP(withAlpha(SK_ColorWHITE, 0.5f)));
    else drawPlayed(c, x.th, this, r, S->sections[(size_t)S->sectionAt(fS->beatNow())].color, 0.30f);
  }
  const float top = slim() ? markH() : 0, foot = bounds().height();
  if (const SkRect r = dropLine(this, fS, top, foot); !r.isEmpty()) c->drawRect(r, fillP(dropInk(x.th)));
  const float px = LinePos::snap(this, xOf(fS->beatNow()));
  if (px >= area().left() - 4 && px <= area().right() + 4 && foot > top) drawPlayheadLine(c, this, fS, x.th, px, top, foot);
}

// a name shortened with … to the room it has (nothing when not even a letter fits)
static std::string fitName(const Ctx& x, std::string s, float size, float room) {
  if (textW(x, s, size) <= room) return s;
  while (!s.empty()) {
    while (!s.empty() && ((unsigned char)s.back() & 0xC0) == 0x80) s.pop_back();
    if (!s.empty()) s.pop_back();
    while (!s.empty() && s.back() == ' ') s.pop_back();
    if (!s.empty() && textW(x, s + "…", size) <= room) return s + "…";
  }
  return s;
}

// closed: a tab with the name, a line along the top to the section's end, a tick there
void ArrSectionRow::paintTab(SkCanvas* c, const Ctx& x, int i, SkRect r, bool held) const {
  const song::Section& s = fS->song()->sections[(size_t)i];
  const SkColor col = held ? brighter(s.color, 1.45f) : s.color;
  if (s.side) {  // beside the song: dashed, as its button in Live
    SkPaint e = lineP(col, kLineH);
    static const SkScalar on[2] = {4, 3};
    e.setPathEffect(SkDashPathEffect::Make(SkSpan<const SkScalar>(on, 2), 0));
    c->drawLine(r.left(), r.top() + kLineH / 2, r.right(), r.top() + kLineH / 2, e);
  } else c->drawRect(SkRect::MakeLTRB(r.left(), r.top(), r.right(), r.top() + kLineH), fillP(col));
  c->drawRect(SkRect::MakeLTRB(std::max(r.left(), r.right() - 2), r.top(), r.right(), r.top() + kTickH), fillP(col));
  const float a = std::max(r.left(), 0.f);  // the name stays in sight
  const SkRect go = playMark(i);
  const float pad = kTabL + (go.isEmpty() ? 0 : kPlayW), most = r.right() - 8 - a;  // 8: a piece of the line and the tick
  const std::string name = most > pad + kTabR ? fitName(x, s.name, kTabFont, most - pad - kTabR) : "";
  const float w = name.empty() ? std::min(4.f, r.right() - a) : pad + textW(x, name, kTabFont) + kTabR;
  if (w <= 0) return;
  SkRRect tab;
  const SkVector corner[4] = {{0, 0}, {0, 0}, {2, 2}, {0, 0}};
  tab.setRectRadii(SkRect::MakeXYWH(a, r.top(), w, r.height()), corner);
  c->drawRRect(tab, fillP(col));
  if (!go.isEmpty()) playArrow(c, {a + kTabL + 3, r.centerY()}, 3.5f, tabInk(col));
  if (!name.empty()) textAt(c, x, name, a + pad, r.top() + 9.9f, kTabFont, tabInk(col));
}

// closed: a small triangle over the strip, its name while the pointer is on it
void ArrSectionRow::paintPins(SkCanvas* c, const Ctx& x) const {
  const auto& L = fS->song()->markers;
  const float foot = markH();
  int named = -1;
  for (size_t i = 0; i < L.size(); ++i) {
    const SkRect r = markerRect((int)i);
    if (r.right() < area().left() || r.left() > area().right()) continue;
    const bool hand = fG == G::Marker && L[i].id == fId;
    if (hand || (fG == G::None && (int)i == fHotMark)) named = (int)i;
    SkPath p;
    p.moveTo(r.centerX() - 4, foot - 7);
    p.lineTo(r.centerX() + 4, foot - 7);
    p.lineTo(r.centerX(), foot);
    p.close();
    c->drawPath(p, fillP(named == (int)i ? brighter(L[i].color, 1.3f) : L[i].color));
  }
  if (named < 0) return;
  const float at = markerRect(named).centerX(), w = textW(x, L[(size_t)named].name, 10.5f) + 12;
  const SkRect chip = SkRect::MakeXYWH(at + 6 + w > bounds().width() ? at - 6 - w : at + 6, foot - 17, w, 16);
  c->drawRRect(SkRRect::MakeRectXY(chip, markCorner(1), markCorner(1)), fillP(x.th.tip));
  textAt(c, x, L[(size_t)named].name, chip.left() + 6, chip.bottom() - 4.5f, 10.5f, x.th.tipInk);
}

void ArrSectionRow::paint(SkCanvas* c, const Ctx& x) {
  useOverlay();
  const Theme& th = x.th;
  const SkRect b = area();
  song::Song* S = fS->song();
  const float mh = markH();
  c->clipRect(b);
  const bool blockHeld = fMoved && fG == G::Block;
  if (slim()) {
    if (!S) return;
    if (strip()) {
      const SkRect ground = SkRect::MakeLTRB(b.left(), mh, b.right(), b.bottom());
      c->drawRect(ground, fillP(ArrRuler::lowGround(th)));
      for (size_t i = 0; i < S->sections.size(); ++i) {
        SkRect r = sectionRect((int)i);
        r.fRight -= 1;
        if (r.right() >= b.left() && r.left() <= b.right()) paintTab(c, x, (int)i, r, blockHeld && (int)i == fIdx);
      }
      if (fG == G::Draw && fLen != 0) {
        const float xa = xOf(std::min(fA, fA + fLen));
        const SkColor col = song::sectionColors()[S->sections.size() % song::sectionColors().size()];
        c->drawRect(SkRect::MakeXYWH(xa, mh, float(std::fabs(fLen) * fS->view().ppb) - 1, kSlimH), fillP(withAlpha(col, 0.4f)));
      }
      if (xOf(0) > b.left() + 4) c->drawRect(SkRect::MakeLTRB(b.left(), mh, xOf(0), b.bottom()), fillP(veilC(87)));  // before bar 1, as the ruler
      c->drawLine(b.left(), b.bottom() - 0.5f, b.right(), b.bottom() - 0.5f, lineP(th.lk ? th.lkSep : pageC(0xff0f1113)));
    }
    paintPins(c, x);
    return;
  }
  c->drawRect(b, fillP(shaded(pageC(ArrRuler::kBarLow))));
  if (S) {
    if (S->sections.empty()) textAt(c, x, "Drag here to mark a section", 8, mh + 14, 10.5f, th.mut);
    const float corner = markCorner(3);
    const int sel = fS->selectedSection();
    for (size_t i = 0; i < S->sections.size(); ++i) {
      SkRect r = sectionRect((int)i);
      if (r.right() < b.left() || r.left() > b.right()) continue;
      r.fRight -= 1;
      const bool held = blockHeld && (int)i == fIdx;
      const SkColor panel = th.flat ? th.panel : pageC(ArrRuler::kBarLow);
      auto face = [&](float share, float k) { return th.light ? mix(S->sections[i].color, panel, share) : brighter(mix(S->sections[i].color, panel, 0.44f), k); };  // on paper more colour stands out, not more light
      c->drawRRect(SkRRect::MakeRectXY(r, corner, corner), fillP(held ? face(0.75f, 1.45f) : (int)i == fHot ? face(0.6f, 1.22f) : face(0.44f, 1)));
      if ((int)i == sel) c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), corner, corner), lineP(withAlpha(th.light ? th.ink : SK_ColorWHITE, 0.6f)));
      if (r.width() < 14) continue;
      c->save();
      c->clipRect(r.makeInset(2, 0));
      const SkRect go = playMark((int)i);
      if (!go.isEmpty()) playArrow(c, {go.centerX(), go.centerY()}, 4.5f, th.ink);
      const float nx = go.isEmpty() ? std::max(r.left(), 0.f) + 8 : go.right() + 3;  // the name stays in sight
      const SkRect mk = mixMark((int)i);
      textAt(c, x, fitName(x, S->sections[i].name, 11, (mk.isEmpty() ? std::min(r.right() - 2, bounds().width()) : mk.left()) - nx), nx, r.bottom() - 5, 11, th.ink);
      if (S->sections[i].side) {  // beside the song: a dashed edge, as on its button in Live
        SkPaint e = lineP(withAlpha(th.ink, 0.5f));
        static const SkScalar on[2] = {4, 3};
        e.setPathEffect(SkDashPathEffect::Make(SkSpan<const SkScalar>(on, 2), 0));
        c->drawRect(r.makeInset(0.5f, 0.5f), e);
      }
      if (!mk.isEmpty())  // three faders: a mix of its own
        for (int k = 0; k < 3; ++k) {
          const float fx = mk.left() + 4 + k * 4, cy = mk.centerY() + (k == 1 ? 2.f : k == 0 ? -2.f : 0.f);
          c->drawRect(SkRect::MakeXYWH(fx, mk.top() + 3, 1, mk.height() - 6), fillP(withAlpha(th.ink, 0.6f)));
          c->drawRect(SkRect::MakeXYWH(fx - 1, cy - 1, 3, 2), fillP(th.ink));
        }
      c->restore();
    }
    if (fG == G::Draw && fLen != 0) {
      const SkRect r = SkRect::MakeXYWH(xOf(std::min(fA, fA + fLen)), mh + 1, float(std::fabs(fLen) * fS->view().ppb) - 1, kSecH - 3);
      const SkColor col = song::sectionColors()[S->sections.size() % song::sectionColors().size()];
      c->drawRRect(SkRRect::MakeRectXY(r, corner, corner), fillP(withAlpha(col, 0.4f)));
    }
    for (size_t i = 0; i < S->markers.size(); ++i) {
      const SkRect r = markerRect((int)i);
      if (r.right() < b.left() || r.left() > b.right()) continue;
      c->drawRect(SkRect::MakeXYWH(r.left(), r.top(), 1.5f, b.height()), fillP(S->markers[i].color));
      SkPath flag;
      flag.moveTo(r.left(), r.top());
      flag.lineTo(r.left() + 7, r.top() + 3.5f);
      flag.lineTo(r.left(), r.top() + 7);
      flag.close();
      c->drawPath(flag, fillP(S->markers[i].color));
      c->save();
      const float me = i + 1 < S->markers.size() ? std::max(r.left() + 8, markerRect((int)i + 1).left() - 2) : b.right();
      c->clipRect(SkRect::MakeLTRB(r.left(), 0, me, mh));
      textAt(c, x, fitName(x, S->markers[i].name, 10, std::min(me, b.right()) - r.left() - 10), r.left() + 10, r.bottom() - 2, 10, th.lab);
      c->restore();
    }
  }
  c->drawLine(b.left(), b.height() - 0.5f, b.right(), b.height() - 0.5f, lineP(pageC(0xff0f1113)));
}

bool ArrSectionRow::scroll(const ScrollEvent& e, SkPoint p) { return fS->ruler()->scroll(e, p); }

Cursor ArrSectionRow::cursorAt(SkPoint p, uint32_t) const {
  G zone = G::None;
  if (fG == G::EdgeL || fG == G::EdgeR) return Cursor::SizeH;
  if (fG != G::None || !fS->song()) return Cursor::None;
  return sectionHit(p, &zone) >= 0 && zone != G::Block ? Cursor::SizeH : Cursor::None;
}

int ArrSectionRow::sectionHit(SkPoint p, G* zone) const {
  const auto& L = fS->song()->sections;
  if (p.y() < markH() || p.y() > bounds().height()) return -1;
  for (int i = (int)L.size() - 1; i >= 0; --i) {
    const SkRect r = sectionRect(i);
    if (p.x() < r.left() || p.x() >= r.right()) continue;
    const float e = std::min(6.f, r.width() / 4);
    if (zone) *zone = p.x() < r.left() + e ? G::EdgeL : p.x() >= r.right() - e ? G::EdgeR : G::Block;
    return i;
  }
  return -1;
}
int ArrSectionRow::markerHit(SkPoint p) const {
  if (p.y() >= markH()) return -1;
  const auto& L = fS->song()->markers;
  for (int i = (int)L.size() - 1; i >= 0; --i) {
    const SkRect r = markerRect(i);
    if (slim() ? r.makeOutset(1, 1).contains(p.x(), p.y()) : p.x() >= r.left() - 3 && p.x() < r.right()) return i;
  }
  return -1;
}

double ArrSectionRow::dropAt(float px, bool copy) const {
  const song::Song* S = fS->song();
  const ArrView& v = fS->view();
  const double a = fA, z = fA + fLen, pb = v.x0 + px / v.ppb;
  if (pb >= a && pb < z) return copy ? z : -1;  // over itself: a copy goes right behind, a move does nothing
  double to = -1;
  const int over = S->sectionAt(pb);
  if (over >= 0 && over != fIdx) {  // before or after the section under the pointer, whichever edge is nearer
    const song::Section& s = S->sections[over];
    to = pb < s.start + s.len / 2 ? s.start : s.start + s.len;
  } else {  // an empty place: whole bars
    const double g = std::max(0.0, fS->barNear(pb - fGrab));
    to = copy || g < a ? g : g + fLen;
  }
  if (to > a && to < z) to = pb < a ? a : z;
  if (!copy && (std::fabs(to - a) < 1e-9 || std::fabs(to - z) < 1e-9)) return -1;
  return to;
}

// section edges: beats when they are wide enough to hit, else bars
double ArrSectionRow::edgeSnap(double b, bool free) const { return free ? b : fS->view().ppb > 40 ? std::round(b) : fS->barNear(b); }

void ArrSectionRow::preview(double drop, bool copy) {
  if (drop == fS->dropBeat && copy == fS->dropCopy) return;
  fS->dropBeat = drop;
  fS->dropCopy = copy;
  linesMoved();
}

bool ArrSectionRow::pointer(const PointerEvent& e, SkPoint p) {
  song::Song* S = fS->song();
  if (!S) return false;
  const ArrView& v = fS->view();
  const double b = v.x0 + p.x() / v.ppb;
  const SkPoint at{winRect().left() + p.x(), winRect().top() + p.y()};
  if (e.kind == PointerEvent::Move && window() && window()->captured() != this) {
    const int i = sectionHit(p, nullptr);
    setHot(i);
    setHotMark(slim() ? markerHit(p) : -1);
    if (playMark(i).contains(p.x(), p.y())) tip = "Live from this part: it goes round until you choose another";
    else tip = i >= 0 && mixMark(i).contains(p.x(), p.y()) ? "Plays with the mix \"" + S->mixName(S->sectionMix(i)) + "\". Click for more" : "";
  }
  if (e.kind == PointerEvent::Down) {
    fMoved = false;
    fX0 = p.x();
    fG = G::None;
    const int m = markerHit(p);
    if (m >= 0) {
      fId = S->markers[m].id;
      if (e.button == 1) { fS->markerMenu(fId, at); return true; }
      if (e.clicks == 2) { fS->renameMarker(fId); return true; }
      fA = S->markers[m].b;
      fG = G::Marker;
      return true;
    }
    G zone = G::None;
    const int i = sectionHit(p, &zone);
    if (e.button == 1 && i >= 0) fS->selectSection(i);
    if (e.button == 1 || (i >= 0 && mixMark(i).contains(p.x(), p.y()))) { fS->sectionMenu(i, b, at); return true; }
    if (e.button != 0) return true;
    if (playMark(i).contains(p.x(), p.y())) { fS->playPart(i); return true; }
    if (i < 0) {
      fS->selectSection(-1);
      if (e.clicks == 2) { if (p.y() < markH()) fS->addMarkerAt(fS->snapBeat(b, e.mods & (kShift | kAlt))); else fS->addSectionAt(b, false); return true; }
      if (p.y() >= markH()) { fG = G::Draw; fA = std::max(0.0, edgeSnap(b, false)); fLen = 0; }  // a drag draws a new one
      return true;
    }
    if (e.clicks == 2) { fS->loopSection(i); return true; }  // again: the loop ends
    fIdx = i;
    fA = S->sections[i].start;
    fLen = S->sections[i].len;
    fGrab = b - fA;
    fG = zone == G::Block && (e.mods & kCtrl) ? G::Label : zone;
    fNext = -1;
    if (fG == G::EdgeL || fG == G::EdgeR) {  // the neighbour on that edge follows
      const double edge = fG == G::EdgeL ? fA : fA + fLen;
      for (size_t k = 0; k < S->sections.size(); ++k) {
        const song::Section& s = S->sections[k];
        if ((int)k == i || std::fabs((fG == G::EdgeL ? s.start + s.len : s.start) - edge) > 1e-6) continue;
        fNext = (int)k;
        fNextA = s.start;
        fNextLen = s.len;
      }
    }
    return true;
  }
  if (e.kind == PointerEvent::Move) {
    if (fG == G::None || !window() || window()->captured() != this) return false;
    if (!fMoved && std::fabs(p.x() - fX0) < 3) return true;
    const bool first = !fMoved, free = e.mods & (kShift | kAlt);
    fMoved = true;
    if (fG == G::Block) {
      if (first) { invalidate(); linesMoved(); }
      const bool copy = e.mods & (kAlt | kShift);
      preview(dropAt(p.x(), copy), copy);
      return true;
    }
    if (fG == G::Draw) {
      const double q = std::max(0.0, edgeSnap(b, free));
      fLen = q - fA;
      invalidate();
      return true;
    }
    if (fG == G::Marker) {
      S->setMarker(fId, std::max(0.0, fS->snapBeat(b, free)), "", 0, true);
    } else if (fG == G::Label) {
      const double g = std::max(0.0, free ? b - fGrab : fS->barNear(b - fGrab));
      S->setSections({{fIdx, g}}, "Move section label", true);
    } else {
      const double q = std::max(0.0, edgeSnap(b, free));
      std::vector<song::Song::SectionEdit> ed;
      if (fG == G::EdgeR) {
        double z = std::max(q, fA + 1);
        if (fNext >= 0) z = std::min(z, fNextA + fNextLen - 1);
        else for (const auto& s : S->sections) if (s.start >= fA + fLen - 1e-6) z = std::min(z, s.start);
        ed.push_back({fIdx, -1, z - fA});
        const double n = std::max(z, fNextA);  // a longer one pushes its neighbour's edge, a shorter one leaves a gap
        if (fNext >= 0) ed.push_back({fNext, n, fNextA + fNextLen - n});
      } else {
        double a = std::min(q, fA + fLen - 1);
        if (fNext >= 0) a = std::max(a, fNextA + 1);
        else for (int k = 0; k < (int)S->sections.size(); ++k) if (k != fIdx && S->sections[k].start + S->sections[k].len <= fA + 1e-6) a = std::max(a, S->sections[k].start + S->sections[k].len);
        ed.push_back({fIdx, a, fA + fLen - a});
        if (fNext >= 0) ed.push_back({fNext, -1, std::min(a, fNextA + fNextLen) - fNextA});
      }
      S->setSections(ed, "Section length", true);
    }
    invalidate();
    linesMoved();
    return true;
  }
  if (e.kind == PointerEvent::Up) {
    const G g = fG;
    fG = G::None;
    if (g == G::None) return true;
    linesMoved();
    if (!fMoved) {
      if (g == G::Marker) fS->locate(fA);
      if (g != G::Marker && g != G::Draw) {  // a click goes there at once, as on a locator
        fS->selectSection(fIdx);
        fS->locate(fA);
      }
      return true;
    }
    fMoved = false;
    if (g == G::Draw) {
      const double a = std::min(fA, fA + fLen), z = std::max(fA, fA + fLen);
      fLen = 0;
      invalidate();
      const int i = z - a >= 1 ? S->addSection("Section " + std::to_string(S->sections.size() + 1), a, z - a) : -1;
      if (i < 0) return true;
      fS->edited(false);
      fS->renameSection(i, true);
      return true;
    }
    if (g == G::Block) {
      const double to = fS->dropBeat;
      const bool copy = fS->dropCopy;
      fS->dropBeat = -1;
      linesMoved();
      invalidate();
      if (to >= 0 && S->moveBlock(fA, fA + fLen, to, copy)) fS->edited(true);
      return true;
    }
    S->endGesture();
    fS->edited(false);
    return true;
  }
  return false;
}

// ---------------------------------------------------------------------------------------------------- the screen's part

float ArrangeScreen::rowsAbove() const {
  float h = 0;  // as they are set, also before they are laid out and while the Clips view hides them
  for (View* r : {(View*)fTempoRow, (View*)sectionRow, (View*)chordRow, arcRow}) if (r && !r->hidden()) h += r == sectionRow ? sectionRow->room() : YGNodeStyleGetHeight(r->node()).value;
  return h;
}

void ArrangeScreen::setSectionRow(bool on) {
  const bool was = std::exchange(sectionRowOn, on);
  syncSectionRow();
  if (was != on && fCorner) fCorner->invalidate();
}

void ArrangeScreen::syncSectionRow() {
  if (!sectionRow) return;
  sectionRow->sync();
  const float h = sectionRow->room();
  if (h == YGNodeStyleGetHeight(fSectionSpacer->node()).value && fSectionSpacer->hidden() == (h <= 0)) return;
  fSectionSpacer->height(h).setHidden(h <= 0);
  relayout();
}

int ArrangeScreen::selectedSection() const { return fSong && !fSelSection.empty() ? fSong->partById(fSelSection) : -1; }

void ArrangeScreen::selectSection(int i) {
  std::string id;
  if (fSong && i >= 0 && i < (int)fSong->sections.size()) {
    if (fSong->sections[(size_t)i].id.empty()) fSong->nameParts();
    id = fSong->sections[(size_t)i].id;
  }
  if (id == fSelSection) return;
  fSelSection = id;
  if (sectionRow) sectionRow->invalidate();
}

void ArrangeScreen::goToSection(int dir) {
  if (!fSong) return;
  int best = -1;
  const auto& L = fSong->sections;
  for (int i = 0; i < (int)L.size(); ++i) {
    const double a = L[(size_t)i].start;
    // while it plays, a step back from just behind a start goes to the one before
    if (L[(size_t)i].side || !(dir > 0 ? a > fBeat + 1e-6 : a < fBeat - (playing() ? 1 : 1e-6))) continue;
    if (best < 0 || (dir > 0 ? a < L[(size_t)best].start : a > L[(size_t)best].start)) best = i;
  }
  if (best < 0 && dir > 0) { if (window()) window()->notify("No section after this", 0); return; }
  selectSection(best);
  locate(best < 0 ? 0 : fSong->sections[(size_t)best].start);
}

// something was added to a row that is off: it comes on (and stays, as if the button was pressed)
void ArrangeScreen::needSectionRow() {
  if (sectionRowOn) return;
  if (onCommand) onCommand("view.sections");
  if (!sectionRowOn) setSectionRow(true);
}

void ArrangeScreen::addSectionAt(double beat, bool open) {
  if (!fSong || !window()) return;
  const song::SigMap::Pos bar = fSong->sigs.pos(std::max(0.0, beat) + 1e-6);
  const double a = bar.start;
  const int in = fSong->sectionAt(a);
  if (in >= 0 && std::fabs(fSong->sections[in].start - a) < 1e-6) { window()->notify("A section starts here already", 0); return; }
  double z = fSong->sigs.barStart(bar.bar + 8);  // 8 bars, or up to the next section; inside a section: its rest
  if (in >= 0) z = fSong->sections[in].start + fSong->sections[in].len;
  else for (const song::Section& s : fSong->sections) if (s.start > a + 1e-6) z = std::min(z, s.start);
  askText(*window(), "New section", "Section " + std::to_string(fSong->sections.size() + 1), [this, a, z, in, open](const std::string& n) {
    if (!fSong || n.empty()) return;
    if (in >= 0 && in < (int)fSong->sections.size()) {  // the one it was cut from ends here; one undo step
      if (fSong->setSections({{in, -1, a - fSong->sections[in].start}}, "Add section")) fSong->amendNext();
    }
    if (fSong->addSection(n, a, z - a) < 0) return;
    if (open) needSectionRow();
    edited(false);
  });
}

void ArrangeScreen::loopSection(int i) {
  if (!fSong || i < 0 || i >= (int)fSong->sections.size()) return;
  const song::Section s = fSong->sections[i];
  if (sectionLooped(i)) {
    fSong->setLoop(false, s.start, s.start + s.len);
    fEngine->setLoop(false, s.start, s.start + s.len);
    fLoopBtn->setOn(false);
    edited(false);
    if (window()) window()->notify("The loop is off again", 0);
    return;
  }
  loopRange(s.start, s.start + s.len);
  fLoopBtn->setOn(true);
  locate(s.start);
  if (window()) window()->notify("Looping \"" + s.name + "\". Double-click it again to stop", 0);
}

bool ArrangeScreen::sectionLooped(int i) const {
  const song::Section& s = fSong->sections[i];
  return fSong->loopOn && std::fabs(fSong->loopA - s.start) < 1e-6 && std::fabs(fSong->loopB - s.start - s.len) < 1e-6;
}

void ArrangeScreen::renameSection(int i, bool isNew) {
  if (!fSong || i < 0 || i >= (int)fSong->sections.size()) return;
  askText(*window(), isNew ? "Name this section" : "Rename section", fSong->sections[i].name, [this, i](const std::string& n) {
    if (!n.empty() && fSong && fSong->setSections({{i, -1, 0, n}}, "Rename section")) edited(false);
  });
}

void ArrangeScreen::addMarkerAt(double beat) {
  if (!fSong || fSong->addMarker("", beat).empty()) return;
  needSectionRow();
  edited(false);
}

void ArrangeScreen::renameMarker(const std::string& id) {
  std::string cur;
  if (fSong) for (const song::Marker& m : fSong->markers) if (m.id == id) cur = m.name;
  if (cur.empty()) return;
  askText(*window(), "Rename marker", cur, [this, id](const std::string& n) {
    if (!n.empty() && fSong && fSong->setMarker(id, -1, n, 0)) edited(false);
  });
}

void ArrangeScreen::askInsertBars(double beat) {
  if (!fSong) return;
  const double at = barNear(beat);
  askSilence(at, "Bar " + std::to_string(fSong->sigs.pos(at + 1e-6).bar + 1));
}

void ArrangeScreen::timeOfSection(double a, double b, const char* command) {
  if (!fSong || !runCmd) return;
  const Range old = range;
  const std::vector<Range> others = more;
  Range r;
  for (const song::Track& t : fSong->tracks) if (!t.hidden) { r.top = t.id + "|"; break; }
  r.bottom = r.top;
  r.a = a;
  r.b = b;
  setRange(r);
  runCmd(command);  // it takes every track, whatever rows the range has
  if (std::string(command) != "time.copy") { setRange({}); return; }
  setRange(old);
  more = others;
}

void ArrangeScreen::loopRange(double a, double b) {
  if (!fSong || b <= a) return;
  fSong->setLoop(true, a, b);
  fEngine->setLoop(true, a, b);
  edited(false);
}

// the web app's two menus of the strip, entry by entry; markers are the native app's own and come last
void ArrangeScreen::sectionMenu(int i, double beat, SkPoint at) {
  if (!fSong) return;
  std::vector<MenuItem> items;
  auto add = [&](const std::string& l, std::function<void()> f, const char* sub = "", bool danger = false) -> MenuItem& {
    MenuItem m;
    m.label = l;
    m.run = std::move(f);
    m.sub = sub;
    m.danger = danger;
    items.push_back(std::move(m));
    return items.back();
  };
  auto cmd = [this](const char* id) { return [this, id] { if (runCmd) runCmd(id); }; };
  if (i >= 0 && i < (int)fSong->sections.size()) {
    const song::Section s = fSong->sections[i];
    const double a = s.start, z = s.start + s.len;
    add(s.name, {}).head = true;
    add("Go to start", [this, a] { locate(a); });
    add(sectionLooped(i) ? "Stop looping this section" : "Loop this section", [this, i] { loopSection(i); }).shortcut = "=arr.secLoopSel";
    add("Play from here", [this, a] { play(a); });
    add("Rename…", [this, i] { renameSection(i); }).shortcut = "=arr.secRenameSel";
    MenuItem& col = add("Colour", {});
    col.swatches = song::sectionColors();
    col.swatch = s.color;
    col.pick = [this, i](SkColor n) { if (fSong->setSections({{i, -1, 0, "", n}}, "Section colour")) edited(false); };
    add("Select its clips", [this, a, z] {
      std::vector<std::string> ids;
      for (const song::Track& t : fSong->tracks) for (const song::Clip& c : t.clips) if (!t.hidden && c.start >= a - 1e-6 && c.start < z - 1e-6) ids.push_back(c.id);
      select(ids, false);
    });
    items.push_back({"-"});
    for (MenuItem& m : sectionMixItems(i)) items.push_back(std::move(m));
    items.push_back({"-"});
    // its time, on every track: clips, automation, chords, markers and the section itself
    add("Cut time", [this, a, z] { timeOfSection(a, z, "time.cut"); }, "The gap closes").shortcut = "=time.cut";
    add("Copy time", [this, a, z] { timeOfSection(a, z, "time.copy"); }).shortcut = "=time.copy";
    add("Paste time after it", [this, z] { locate(z); if (runCmd) runCmd("time.paste"); }, "The rest moves later").disabled = rangeClipLen() <= 0;
    items.back().shortcut = "=time.paste";
    add("Duplicate time", [this, a, z] { if (fSong->editTime(2, a, z)) edited(true); }, "A copy right after it, the rest moves later").shortcut = "=time.duplicate";
    add("Delete time", [this, a, z] { if (fSong->editTime(1, a, z)) edited(true); }, "The section with its clips and automation, the gap closes", true).shortcut = "=time.delete";
    items.push_back({"-"});
    add("Insert silence before…", [this, a] { askInsertBars(a); });
    add("Insert silence after…", [this, z] { askInsertBars(z); });
    add("Build up to this section…", [this, a] { locate(a); if (runCmd) runCmd("arr.build"); }, "Writes the riser and roll before it");
    items.push_back({"-"});
    add("Remove the marker only", [this, i] { if (fSong->removeSection(i)) edited(false); }, "The music stays where it is");
  } else {
    add("Add 8-bar section here", [this, beat] { addSectionAt(beat); });
    add("Loop the whole song", [this] {
      fSong->setLoop(false, 0, 0);
      fEngine->setLoop(false, 0, 0);
      edited(false);
    }).disabled = fSong->loopB <= fSong->loopA;
    add("Insert silence here…", [this, beat] { askInsertBars(beat); });
    if (rangeClipLen() > 0) add("Paste time here", [this, beat] { locate(barNear(beat)); if (runCmd) runCmd("time.paste"); }, "The rest moves later").shortcut = "=time.paste";
    add("Build up to this bar…", [this, beat] { locate(barNear(beat)); if (runCmd) runCmd("arr.build"); });
    items.push_back({"-"});
    const bool arc = cmdOn && cmdOn("ni.energyArc");
    add(arc ? "Hide the energy arc" : "Show the energy arc", cmd("ni.energyArc"), "Loudness, tracks playing and brightness over the song");
  }
  items.push_back({"-"});
  add("Add a marker here", [this, beat] { addMarkerAt(snapBeat(beat, false)); });
  MenuItem& sh = add("Sections and markers in a row of their own", [this] { if (onCommand) onCommand("view.sections"); });
  sh.check = true;
  sh.checked = sectionRowOn;
  openMenu(*window(), std::move(items), at);
}

void ArrangeScreen::markerMenu(const std::string& id, SkPoint at) {
  const song::Marker* m = nullptr;
  if (fSong) for (const song::Marker& k : fSong->markers) if (k.id == id) m = &k;
  if (!m) return;
  std::vector<MenuItem> items;
  auto add = [&](const char* l, std::function<void()> f, bool danger = false) { MenuItem q; q.label = l; q.run = std::move(f); q.danger = danger; items.push_back(std::move(q)); };
  add("Rename…", [this, id] { renameMarker(id); });
  add("Colour…", [this, id, at, c = m->color] {
    openSwatches(*window(), at, c, song::sectionColors(), [this, id](SkColor n) { if (fSong->setMarker(id, -1, "", n)) edited(false); });
  });
  add("Play from here", [this, b = m->b] { play(b); });
  add("Delete marker", [this, id] { if (fSong->removeMarker(id)) edited(false); }, true);
  openMenu(*window(), std::move(items), at);
}

void ArrangeScreen::layOutScenes(double bars) {
  if (!fSong) return;
  double from = 0;
  const int n = fSong->layOutScenes(bars, &from);
  if (!n) { if (window()) window()->notify("No scene has a loop in it yet", 0); return; }
  fLaunch.backAll(fBeat);  // every track plays the song again
  needSectionRow();
  setMode(Mode::Arrangement);
  edited(true);
  if (!playing()) locate(from);
  fV.x0 = std::max(0.0, from - 4);
  viewChanged();
  if (window()) window()->notify(std::to_string(n) + (n == 1 ? " scene" : " scenes") + " laid out from bar " + std::to_string(fSong->sigs.pos(from + 1e-6).bar + 1), 1);
}

}  // namespace fn::ui
