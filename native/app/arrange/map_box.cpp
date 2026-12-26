// Fortuan Native: the Map's view box, the way the old app worked. The box is what the arrangement shows, in time and in
// tracks. Drag it to move, drag a side to zoom that way, press beside it to jump there, turn the wheel to zoom around the
// pointer (tracks and time together, or time alone: Settings > Arrange > Zoom style), double-click to see the whole song and again to go back.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/map_panel.h"
#include "arrange/song_overview.h"
#include "core/ui/anim.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"

namespace fn::ui {
namespace {
// How the box looks (Ilja, 26 Dec 2026: finer, with everything behind it still to be read). One number a choice, points.
constexpr float kLine = 1;              // its four sides
constexpr float kLineRest = 0.7f;       // how strong they are while the pointer is elsewhere
constexpr float kLineHot = 1;           // and while it is on the picture or a drag runs
constexpr float kLit = 2;               // the side a press would take, inward, in the accent colour
constexpr float kOutsideDark = 0.2f;    // the rest of the song is this much darker
constexpr float kInsideLift = 0.05f;    // and what is in the box this much lighter
constexpr float kOffFoot = 1;           // clear of the picture's lowest line, or of the automation strip's
constexpr float kGripW = 2, kGripH = 14;        // something to hold on its left and right side
constexpr float kGripMinW = 14, kGripMinH = 24; // in a box larger than this
// The playhead against the box
constexpr float kPlayW = 1.2f, kPlayLitW = 2;   // its width, and while a press would take it
constexpr float kPlayGap = 2;           // it leaves this much free over and under a line of the box that it crosses
constexpr float kPlayNear = 1.5f;       // this near to a side it takes the accent colour, so that one sees both
// The mouse
constexpr float kEdgeBox = 15;          // a view past the song's end: its box waits here, clear of the line that sizes the picture
constexpr float kSideReach = 8;         // a side is taken from this far
constexpr float kPlayReach = 6;         // the playhead too
constexpr float kSideOver = 1;          // the box's right side has the pointer up to here past its line, then the pictures' line has it
constexpr float kHoldOn = 2;            // what is lit stays lit until the pointer is this far past the border
}  // namespace

// ---- the view: a place in the track list that stays put while the rows change height
ArrangeScreen::RowPos ArrangeScreen::rowAt(float y) const {
  RowPos r;
  if (!fSong || fSong->tracks.empty()) return r;
  const int n = (int)fSong->tracks.size();
  if (y < fRowY[0]) return {-1, y};  // above the tracks: points
  if (y >= fRowY[n]) return {n, y - fRowY[n]};
  for (int i = 0; i < n; ++i)
    if (y < fRowY[i + 1]) return {i, std::max(0.f, (y - fRowY[i]) / (fRowY[i + 1] - fRowY[i]))};
  return r;
}
float ArrangeScreen::yAt(const RowPos& r) const {
  const int n = (int)fRowY.size() - 1;
  if (n < 1) return 0;
  if (r.track < 0) return r.in;
  if (r.track >= n) return fRowY[n] + r.in;  // under the tracks: points, the Master row keeps its height
  return fRowY[r.track] + r.in * (fRowY[r.track + 1] - fRowY[r.track]);
}

void ArrangeScreen::fitSongToggle(const ViewState* before) {
  if (!fSong) return;
  if (fFitBack.on) {
    fV.x0 = fFitBack.x0;
    fV.ppb = fFitBack.ppb;
    fV.scale = fFitBack.scale;
    fV.laneH = fFitBack.lane;
    fFitBack.on = false;
    updateRows();
    fV.y0 = fFitBack.y0;
    roam();  // back to where a hand had put it
    viewChanged();
    return;
  }
  fFitBack = before ? *before : viewState();
  fFitBack.on = true;
  double a = 1e18, b = 0;
  for (const song::Track& t : fSong->tracks)
    for (const song::Clip& c : t.clips) { a = std::min(a, c.start); b = std::max(b, c.start + c.len); }
  if (a > b) { a = 0; b = std::max(8.0, fSong->endBeat); }
  fV.ppb = std::clamp(timelineWidth() / (std::max(8.0, b - a) + 2), kPpbMin, kPpbMax);
  fV.x0 = a - 1;
  if (!collapsed) {
    const float h = std::max(1.f, fTimeline->frame().height());
    for (int i = 0; i < 3; ++i) {  // the lanes and the Master row keep their height, so the rows take what is left
      float rows = 0;
      for (size_t t = 0; t < fSong->tracks.size(); ++t) rows += rowHeight((int)t);
      if (rows <= 0) break;
      fV.scale = std::clamp(fV.scale * std::max(1.f, h - (contentHeight() - rows)) / rows, minTrackScale(), maxTrackScale());
      updateRows();
    }
  }
  fV.y0 = 0;
  viewChanged();
}

// ---- the Map's own geometry: one thin row per track (groups and returns have none), as its picture draws them
float ArrOverview::mapY(float y) const {
  const song::Song* S = fS->fSong.get();
  const int n = S ? (int)S->tracks.size() : 0;
  const Geo g = geo();
  if (!n || y <= fS->fRowY[0]) return g.clipsA - 1;
  const float rh = rowStep();
  float m = g.clipsA;
  for (int i = 0; i < n; ++i) {
    const float a = fS->fRowY[i], b = fS->fRowY[i + 1], mh = S->tracks[i].bus ? 0 : rh;
    if (y < b) return m + (b > a ? (y - a) / (b - a) * mh : 0);
    m += mh;
  }
  return g.end - 1;
}
float ArrOverview::contentY(float my) const {
  const song::Song* S = fS->fSong.get();
  const int n = S ? (int)S->tracks.size() : 0;
  const float rh = rowStep();
  float m = geo().clipsA;
  for (int i = 0; i < n; ++i) {
    if (S->tracks[i].bus) continue;
    if (my < m + rh) return fS->fRowY[i] + std::max(0.f, (my - m) / rh) * (fS->fRowY[i + 1] - fS->fRowY[i]);
    m += rh;
  }
  return n ? fS->fRowY[n] : 0;
}

SkRect ArrOverview::viewBox() const {
  const ArrView& v = fS->fV;
  const Geo g = geo();
  const float w = bounds().width() - kFootPad, h = g.end - kOffFoot;  // never on the picture's own outer lines
  const float x0 = std::clamp(xOf(v.x0), 0.f, std::max(0.f, bounds().width() - kEdgeBox)), x1 = std::clamp(xOf(v.x0 + fS->timelineWidth() / v.ppb), x0 + 8, std::max(x0 + 8, w));
  if (!clipsOn) return SkRect::MakeLTRB(x0, g.clipsA - 1, x1, h);  // no tracks to choose from: time alone
  const float y0 = std::clamp(mapY(v.y0), g.clipsA - 1, std::max(g.clipsA - 1, h - 8)), y1 = std::clamp(mapY(v.y0 + fS->fTimeline->frame().height()), y0 + 8, std::max(y0 + 8, h));
  return SkRect::MakeLTRB(x0, y0, x1, y1);
}

ArrOverview::Grab ArrOverview::grabAt(SkPoint p) const {
  const SkRect b = viewBox();
  const float t = kSideReach;
  if (!b.makeOutset(t, t).contains(p.x(), p.y())) return Grab::Out;
  if (xOf(fS->fV.x0) > bounds().width() - kEdgeBox) return Grab::Move;  // the view is past the Map's end: the box waits at the edge
  if (!clipsOn) return p.x() < b.left() + std::min(t, b.width() / 4 + 1) ? Grab::Left : p.x() > b.right() - std::min(t, b.width() / 4 + 1) ? Grab::Right : Grab::Move;
  const float l = std::fabs(p.x() - b.left()), r = std::fabs(p.x() - b.right()), u = std::fabs(p.y() - b.top()), d = std::fabs(p.y() - b.bottom());
  // a small box keeps a middle to move it by
  const float tx = std::min(t, b.width() / 4 + 1), ty = std::min(t, b.height() / 4 + 1);
  const bool inX = p.x() > b.left() + tx && p.x() < b.right() - tx, inY = p.y() > b.top() + ty && p.y() < b.bottom() - ty;
  if (inX && inY) return Grab::Move;
  const float m = std::min({l, r, u, d});
  return m == l ? Grab::Left : m == r ? Grab::Right : m == u ? Grab::Top : Grab::Bottom;
}

// ---- where two grab zones meet: one rule, for the box's right side and the line between the pictures, and for the box's side
// and the playhead. Inside the box's height the two share the room at a border; above and below it the other one has all of
// its zone. What has the pointer keeps it until kHoldOn past the border. Alt takes the other one where both are in reach.
ArrOverview::Held ArrOverview::beside(SkPoint p) const {
  const MapPane* o = map ? map->pane('O') : nullptr;
  if (!o || map->column() || !o->split || o->split->hidden()) return Held::None;  // no line at its right end: the Map stands upright, or the song is last
  const SkRect b = viewBox();
  const float more = fHeld == Held::Side ? kHoldOn : 0;
  if (b.right() <= bounds().width() + 1 - kLineZone || std::fabs(p.x() - b.right()) > kSideReach) return Held::None;  // (the picture ends 1 point before its pane)
  if (p.y() < b.top() - more || p.y() > b.bottom() + more) return Held::None;
  const float border = b.right() + kSideOver + (fHeld == Held::Side ? kHoldOn : fHeld == Held::Split ? -kHoldOn : 0);
  return p.x() <= border ? Held::Side : Held::Split;
}
bool ArrOverview::splitTakes(SkPoint p, uint32_t mods, bool* shared) const {
  const Held h = fS->fSong && fGrab == Grab::None ? beside(p) : Held::None;
  const bool in = p.x() >= bounds().width() + 1 - kLineZone, both = h != Held::None && p.x() >= bounds().width() + 1 - kLineZone - kAltReach;
  if (shared) *shared = both;
  const bool split = in && h != Held::Side;
  return both && (mods & kAlt) ? !split : split;
}

ArrOverview::Grab ArrOverview::pick(SkPoint p, uint32_t mods, bool* shared) const {
  if (!fS->fSong || p.y() < geo().row || partAt(p) >= 0 || recentAt(p) >= 0) return Grab::None;  // these have their own use for a press
  const Grab g = grabAt(p);
  const float ph = xOf(fS->fBeat);
  if (std::fabs(p.x() - ph) >= kPlayReach) return g;
  const SkRect b = viewBox();
  const float more = fHeld == Held::Side ? kHoldOn : 0;
  if ((g != Grab::Left && g != Grab::Right) || p.y() < b.top() - more || p.y() > b.bottom() + more) return Grab::Play;
  // the nearer of the two lines; as near = the box's side
  const float side = g == Grab::Left ? b.left() + kLine / 2 : b.right() - kLine / 2;
  const float past = (p.x() - (side + ph) / 2) * (ph > side ? 1.f : -1.f);
  bool play = ph != side && past > (fHeld == Held::Side ? kHoldOn : fHeld == Held::Play ? -kHoldOn : 0);
  if (shared) *shared = true;
  if (mods & kAlt) play = !play;
  return play ? Grab::Play : g;
}

void ArrOverview::holdAt(SkPoint p) {  // as it is without Alt
  const Grab g = pick(p, 0);
  fHeld = beside(p) == Held::Split && p.x() >= bounds().width() + 1 - kLineZone ? Held::Split : g == Grab::Play ? Held::Play : g == Grab::Left || g == Grab::Right ? Held::Side : Held::None;
}

void ArrOverview::hoverAt(SkPoint p, uint32_t mods) {
  const Grab g = pick(p, mods);
  holdAt(p);
  if (g != fHoverG) { fHoverG = g; invalidate(); }
}

void ArrOverview::keysChanged(SkPoint p, uint32_t mods) {
  if (fGrab != Grab::None || fPhDrag || fPart) return;
  window()->hoverAgain();
  if (hovered()) hoverAt(p, mods);
}

Cursor ArrOverview::cursorAt(SkPoint, uint32_t) const {
  switch (fGrab != Grab::None ? fGrab : fPhDrag ? Grab::Play : fHoverG) {
    case Grab::Left: case Grab::Right: case Grab::Play: return Cursor::SizeH;
    case Grab::Top: case Grab::Bottom: return Cursor::SizeV;
    default: return cursor;
  }
}

char ArrOverview::lit() const { return "\0omlrtbp"[(int)(fGrab != Grab::None ? fGrab : fPhDrag ? Grab::Play : fHoverG)]; }

// ---- the box: a hairline around what the arrangement shows, the same on all four sides, the rest of the song a little
// darker; the side a drag would take lights up
SkRect ArrOverview::boxLines() const {
  const SkRect v = viewBox();
  return SkRect::MakeLTRB(LinePos::snap(this, v.left()), LinePos::snap(this, v.top()), LinePos::snap(this, v.right()), LinePos::snap(this, v.bottom()));
}

void ArrOverview::drawBox(SkCanvas* c, const Ctx& x) const {
  const Geo o = geo();
  const SkRect b = boxLines();
  const float w = bounds().width(), top = o.clipsA - 1, h = o.end;
  const SkPaint dark = fillP(withAlpha(mapGround(x.th), kOutsideDark));
  auto rect = [&](float l, float t, float r, float z, const SkPaint& p) { if (r > l && z > t) c->drawRect(SkRect::MakeLTRB(l, t, r, z), p); };
  rect(0, top, b.left(), h, dark);
  rect(b.right(), top, w, h, dark);
  rect(b.left(), top, b.right(), b.top(), dark);
  rect(b.left(), b.bottom(), b.right(), h, dark);
  c->drawRect(b, fillP(withAlpha(x.th.ink, kInsideLift)));
  const bool hot = hovered() || fGrab != Grab::None;
  const float k = pixelScale(), n = std::max(1.f, std::round(kLine * k)) / k, z = std::max(1.f, std::round(kLit * k)) / k;  // whole pixels
  const SkPaint line = fillP(withAlpha(x.th.ink, hot ? kLineHot : kLineRest)), lit = fillP(x.th.accent);
  rect(b.left(), b.top(), b.right(), b.top() + n, line);
  rect(b.left(), b.bottom() - n, b.right(), b.bottom(), line);
  rect(b.left(), b.top() + n, b.left() + n, b.bottom() - n, line);
  rect(b.right() - n, b.top() + n, b.right(), b.bottom() - n, line);
  const Grab g = fGrab != Grab::None ? fGrab : fHoverG;
  if (g == Grab::Left) rect(b.left(), b.top(), b.left() + z, b.bottom(), lit);
  else if (g == Grab::Right) rect(b.right() - z, b.top(), b.right(), b.bottom(), lit);
  else if (g == Grab::Top) rect(b.left(), b.top(), b.right(), b.top() + z, lit);
  else if (g == Grab::Bottom) rect(b.left(), b.bottom() - z, b.right(), b.bottom(), lit);
  if (hot && b.width() > kGripMinW && b.height() > kGripMinH)  // something to hold
    for (float gx : {b.left(), b.right()}) c->drawRect(SkRect::MakeXYWH(gx - kGripW / 2, LinePos::snap(this, b.centerY()) - kGripH / 2, kGripW, kGripH), fillP(x.th.ink));
}

// The playhead: white, over the finished picture. It leaves the box's lines whole where it crosses them, and on one of the
// box's sides it takes the accent colour, so neither hides the other. All overlays are drawn anew on every presented frame,
// so a box that moved needs nothing more
void ArrOverview::paintOverlay(SkCanvas* c, const Ctx& x) {
  if (!fS->fSong) return;
  const float at = xOf(fS->fBeat), top = geo().row, foot = bounds().height();
  const bool lit = fPhDrag || (fGrab == Grab::None && fHoverG == Grab::Play);
  auto part = [&](float a, float z, SkColor col) { if (z > a) c->drawRect(LinePos::line(this, at, lit ? kPlayLitW : kPlayW, a, z), fillP(col)); };
  const SkRect b = boxLines();
  const float mid = kLine / 2;
  const bool side = std::fabs(at - b.left() - mid) <= kPlayNear || std::fabs(at - b.right() + mid) <= kPlayNear;
  if (!side && (at < b.left() || at > b.right())) { part(top, foot, SK_ColorWHITE); return; }
  part(top, b.top() - kPlayGap, SK_ColorWHITE);
  if (side) part(b.top(), b.bottom(), x.th.accent);
  else part(b.top() + kLine + kPlayGap, b.bottom() - kLine - kPlayGap, SK_ColorWHITE);
  part(b.bottom() + kPlayGap, foot, SK_ColorWHITE);
}

// ---- the mouse
bool ArrOverview::pointer(const PointerEvent& e, SkPoint p) {
  if (!fS->fSong) return false;
  if (fPart) { if (e.kind == PointerEvent::Up) fPart = false; return true; }
  if (e.kind == PointerEvent::Down && e.button == 0 && fGrab == Grab::None) {
    if (const int i = partAt(p); i >= 0) {  // a part's name: the view shows that part; a double-click plays from it
      const song::Section& s = fS->fSong->sections[(size_t)i];
      fPart = true;
      if (e.clicks >= 2) { fS->play(s.start); return true; }
      if (fS->songOverview()->isOpen()) fS->songOverview()->leave();
      fS->fTimeline->stopGlide();
      fS->fV.ppb = std::clamp(fS->timelineWidth() / (std::max(1.0, s.len) * 1.04), ArrangeScreen::kPpbMin, ArrangeScreen::kPpbMax);
      fS->fV.x0 = std::max(0.0, s.start - s.len * 0.02);
      fS->viewChanged();
      return true;
    }
    if (const int i = recentAt(p); i >= 0) {  // where last worked: back there, as near as the view is now
      fPart = true;
      fS->fV.x0 = std::max(0.0, fRecent[(size_t)i] - fS->timelineWidth() / fS->fV.ppb / 2);
      fS->viewChanged();
      return true;
    }
    if (p.y() < geo().row) return false;  // beside the switches: the picture itself is taken (map_panel.cpp)
  }
  // the playhead (task MPH in the web app): grab it within kPlayReach and drag it (beside a side of the box: pick()); a double-click on it plays from there
  const bool free = e.mods & (kAlt | kShift);
  if (e.kind == PointerEvent::Down && e.button == 0 && fGrab == Grab::None && pick(p, e.mods) == Grab::Play) {
    if (e.clicks >= 2) { fS->play(fS->snapBeat(beatAt(p.x()), free)); return true; }
    fPhDrag = true;
    fS->grabPlayhead(beatAt(p.x()), free);
    return true;
  }
  if (fPhDrag) {
    if (e.kind == PointerEvent::Move) fS->dragPlayhead(beatAt(p.x()), free);
    if (e.kind == PointerEvent::Up) { fPhDrag = false; fS->dropPlayhead(); hoverAt(p, e.mods); }
    return true;
  }
  ArrView& v = fS->fV;
  const float h = std::max(1.f, fS->fTimeline->frame().height());
  if (e.kind == PointerEvent::Move && fGrab == Grab::None) {
    hoverAt(p, e.mods);
    return false;
  }
  if (e.kind == PointerEvent::Down) {
    fZoomLeft = 0;  // a press stops what still glides
    fS->fTimeline->stopGlide();
    if (e.button == 1) return false;  // the picture's own menu (map_panel.cpp)
    if (e.button != 0) return true;
    if (fS->songOverview()->isOpen()) fS->songOverview()->leave();  // the box is about the arrangement: show it
    if (e.clicks >= 2) { fS->fitSongToggle(&fBefore); fGrab = Grab::None; return true; }
    fBefore = fS->viewState();
    fGrab = pick(p, e.mods);  // what is lit
    if (fGrab == Grab::Out) {  // beside the box: the view jumps there and can be dragged on
      v.x0 = beatAt(p.x()) - fS->timelineWidth() / v.ppb / 2;
      if (clipsOn && p.y() <= geo().end) v.y0 = contentY(p.y()) - h / 2;
      fS->viewChanged();
      fGrab = Grab::Move;
    }
    fP0 = p;
    fStart = fS->viewState();
    fMapY0 = mapY(v.y0);
    fTopRow = fS->rowAt(v.y0);
    fBotRow = fS->rowAt(v.y0 + h);
    fBotY = v.y0 + h;
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move && fGrab != Grab::None) {
    const float px = std::clamp(p.x(), 0.f, bounds().width() - kFootPad), py = std::clamp(p.y(), 0.f, geo().end - kOffFoot);
    const double w = fS->timelineWidth(), right = fStart.x0 + w / fStart.ppb;
    switch (fGrab) {
      case Grab::Move:
        v.x0 = fStart.x0;
        if (std::fabs(p.x() - fP0.x()) >= 1) v.x0 = std::clamp(fStart.x0, 0.0, std::max(0.0, beatAt(bounds().width() - kEdgeBox))) + beatAt(p.x()) - beatAt(fP0.x());  // from the edge at once
        if (clipsOn && std::fabs(p.y() - fP0.y()) >= 1) v.y0 = contentY(std::max(geo().clipsA, fMapY0) + p.y() - fP0.y());
        else v.y0 = fStart.y0;
        break;
      case Grab::Right:
        v.ppb = std::clamp(w / std::max(0.25, beatAt(px) - fStart.x0), ArrangeScreen::kPpbMin, ArrangeScreen::kPpbMax);
        v.x0 = fStart.x0;
        break;
      case Grab::Left:
        v.ppb = std::clamp(w / std::max(0.25, right - beatAt(px)), ArrangeScreen::kPpbMin, ArrangeScreen::kPpbMax);
        v.x0 = right - w / v.ppb;
        break;
      case Grab::Top:
      case Grab::Bottom: {  // fewer tracks in the box = taller tracks
        if (fS->collapsed) return true;
        const bool top = fGrab == Grab::Top;
        // measured with the heights the drag started with
        fS->fV.scale = fStart.scale;
        fS->updateRows();
        const float c = contentY(py), span = std::max(20.f, top ? fBotY - c : c - fStart.y0);
        fS->fV.scale = std::clamp(fStart.scale * h / span, fS->minTrackScale(), fS->maxTrackScale());
        fS->updateRows();
        v.y0 = top ? fS->yAt(fBotRow) - h : fS->yAt(fTopRow);
        break;
      }
      default: break;
    }
    fS->viewChanged();
    return true;
  }
  if (e.kind == PointerEvent::Up) { fGrab = Grab::None; hoverAt(p, e.mods); invalidate(); return true; }
  return false;
}

void ArrOverview::hoverChanged() {
  if (!hovered()) {
    fHoverG = Grab::None;
    const View* to = window() ? window()->hovered() : nullptr;
    if (!to || to->parent() != parent()) holdNone();  // not over to the line between the pictures: that one asks what was held
  } else if (window()) {
    hoverAt(toLocal(window()->pointerPos()), window()->mods());
  }
  invalidate();
}

bool ArrOverview::scroll(const ScrollEvent& e, SkPoint p) {
  if (!fS->fSong) return true;
  const ArrangeScreen::WheelKeys& w = fS->wheel;
  if (e.pinch && !w.pinch) return true;
  uint32_t m = e.mods;
  if (m & kCmd) m = (m & ~(uint32_t)kCmd) | kCtrl;
  if (!e.pinch && m && m == w.side) { fS->scrollBy(-(e.dx != 0 ? e.dx : e.dy) / fS->fV.ppb, 0); return true; }
  const auto z = fS->zoomBy(e);
  const float d = e.dy == 0 && z != ArrangeScreen::ZoomBy::None ? e.dx : e.dy;  // the Mac turns the wheel sideways with Shift
  if (z == ArrangeScreen::ZoomBy::Height) {
    fS->tallerAt(e.pinch ? std::exp(-d * 0.01 * w.speed) : fS->wheelZoom(d), contentY(p.y()));
    return true;
  }
  if (e.dx != 0 && z == ArrangeScreen::ZoomBy::None && std::fabs(e.dx) > std::fabs(e.dy)) { fS->scrollBy(-e.dx / fS->fV.ppb, 0); return true; }
  if (d == 0) return true;
  fZoomTall = fS->zoomTall(z);
  // the wheel alone zooms around the pointer; the amount runs out over a few frames, so it glides
  fZoomBeat = beatAt(p.x());
  fZoomRow = fS->rowAt(contentY(p.y()));
  fZoomLeft += e.pinch ? -d * 0.01 * w.speed : std::log(fS->wheelZoom(d));
  fZoomT = now();
  if (Tween::instant) { fS->zoomTo(std::exp(fZoomLeft), fZoomBeat, fS->yAt(fZoomRow), fZoomTall); fZoomLeft = 0; }
  else animate();
  return true;
}

bool ArrOverview::tick(double t) {
  if (fZoomLeft == 0) return false;
  const double dt = std::clamp(t - fZoomT, 1 / 240.0, 0.064);
  fZoomT = t;
  const double step = std::fabs(fZoomLeft) < 0.003 ? fZoomLeft : fZoomLeft * (1 - std::exp(-dt / 0.04));
  fZoomLeft -= step;
  fS->zoomTo(std::exp(step), fZoomBeat, fS->yAt(fZoomRow), fZoomTall);
  return fZoomLeft != 0;
}

}  // namespace fn::ui
