// Fortuan Native (task EASE): the pointer's shape over the drawn screens (arrangement, note editor, Mixer, devices), as in
// the old app. Ordinary controls answer for themselves: a hand on buttons, up/down on dials, a caret in text.
#include <algorithm>
#include <cmath>
#include <vector>

#include "arrange/arrange.h"
#include "arrange/range_box.h"
#include "arrange/lane_hand.h"
#include "arrange/frame_bars.h"
#include "clips/clips.h"
#include "devices/panel.h"
#include "devices/track_strip.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPath.h"
#include "include/core/SkSurface.h"
#include "include/utils/SkParsePath.h"
#include "mixer/mixer.h"
#include "pianoroll/piano_roll.h"
#include "platform/platform.h"

namespace fn {

// ---- our own shapes: the old app's pencil (automation), curve (fades) and scissors

bool cursorPicture(Cursor c, float scale, std::vector<uint32_t>& rgba, int& side, float& hotX, float& hotY) {
  if (c != Cursor::Pen && c != Cursor::Curve && c != Cursor::Scissors && c != Cursor::Stretch) return false;
  side = std::max(24, (int)std::lround(24 * scale));
  rgba.assign((size_t)side * side, 0);
  auto surf = SkSurfaces::WrapPixels(SkImageInfo::Make(side, side, kRGBA_8888_SkColorType, kPremul_SkAlphaType), rgba.data(), (size_t)side * 4);
  if (!surf) return false;
  SkCanvas* k = surf->getCanvas();
  k->scale(side / 24.f, side / 24.f);
  auto draw = [&](const char* svg, SkColor col, float width) {  // width 0 = filled
    auto path = SkParsePath::FromSVGString(svg);
    if (!path) return;
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(col);
    if (width > 0) {
      p.setStyle(SkPaint::kStroke_Style);
      p.setStrokeWidth(width);
      p.setStrokeJoin(SkPaint::kRound_Join);
      p.setStrokeCap(SkPaint::kRound_Cap);
    }
    k->drawPath(*path, p);
  };
  if (c == Cursor::Pen) {
    draw("M3 21l1-5L16 4l4 4L8 20z", SK_ColorWHITE, 0);
    draw("M3 21l1-5L16 4l4 4L8 20z", SK_ColorBLACK, 1.4f);
    draw("M14 6l4 4", SK_ColorBLACK, 1.4f);
    draw("M3 21l1-5 4 4z", 0xff4cc9f0, 0);
    draw("M3 21l1-5 4 4z", SK_ColorBLACK, 1.2f);
    hotX = 3, hotY = 21;
  } else if (c == Cursor::Curve) {
    draw("M3 20C3 9 9 5 20 5", SK_ColorBLACK, 4);
    draw("M3 20C3 9 9 5 20 5", SK_ColorWHITE, 2);
    draw("M4.9 9.5a3.6 3.6 0 1 0 7.2 0a3.6 3.6 0 1 0-7.2 0z", 0xff4ea2ff, 0);
    draw("M4.9 9.5a3.6 3.6 0 1 0 7.2 0a3.6 3.6 0 1 0-7.2 0z", SK_ColorWHITE, 1.6f);
    draw("M19 13v7M15.5 16.5h7", SK_ColorBLACK, 3.4f);
    draw("M19 13v7M15.5 16.5h7", SK_ColorWHITE, 1.5f);
    hotX = 9, hotY = 10;
  } else if (c == Cursor::Stretch) {  // a wave between two arrows
    static const char* const kPath = "M5.5 8.5L2 12l3.5 3.5M18.5 8.5L22 12l-3.5 3.5M2.5 12h4M17.5 12h4M9 9v6M12 5.5v13M15 9v6";
    draw(kPath, SK_ColorBLACK, 3.6f);
    draw(kPath, SK_ColorWHITE, 1.6f);
    hotX = 12, hotY = 12;
  } else {
    static const char* const kPath = "M5 13.2a1.9 1.9 0 1 0 0-.1M11 13.2a1.9 1.9 0 1 0 0-.1M6.2 11.6L12.5 2M9.8 11.6L3.5 2";
    k->scale(1.25f, 1.25f);  // drawn on a 16 grid, shown 20 points wide
    draw(kPath, SK_ColorBLACK, 3);
    draw(kPath, SK_ColorWHITE, 1.4f);
    hotX = 10, hotY = 10;
  }
  return true;
}

namespace ui {

// ---- the arrangement

Cursor ArrTimeline::cursorAt(SkPoint p, uint32_t mods) const {
  if (Cursor q; fS->clipWork && fG == G::None && fS->clipWork->cursor(p, q)) return q;
  const bool own = fS->ownHand() && fS->toolShown() != ArrangeScreen::Tool::Pointer;  // a tool by its own key or button: it comes before all else
  if (int g = fS->box()->held() || (fS->range.on() && fG == G::None && !fHand->active() && !own) ? fS->box()->under(p) : 0) {
    if (g == RangeBox::FrameL || g == RangeBox::FrameR) return Cursor::SizeH;
    const bool dia = RangeBox::diamond(g), cmd = dia || (mods & kPrimary);
    g = RangeBox::plain(g);
    const bool side = g == RangeBox::Left || g == RangeBox::Right, edge = g == RangeBox::Top || g == RangeBox::Bottom;
    if (g == RangeBox::Mid) return Cursor::Move;
    return side ? (cmd ? Cursor::SizeV : Cursor::Stretch) : edge && cmd ? Cursor::SizeH : Cursor::SizeV;
  }
  if (fHand->active()) return fHand->upDown() ? Cursor::SizeV : Cursor::Pen;
  switch (fG) {
    case G::Pan: case G::Hand: return Cursor::Grabbing;
    case G::Move: return fCopy ? Cursor::Copy : Cursor::Move;
    case G::StretchL: case G::StretchR: return Cursor::Stretch;
    case G::Slip: case G::Turn: case G::ResizeL: case G::ResizeR: case G::Repeat: case G::Warp: case G::WarpPiece: case G::Playhead: return Cursor::SizeH;
    case G::FadeIn: case G::FadeOut: case G::FadeCurve: return Cursor::Curve;
    case G::Blend: return fBlendZone == ArrHit::Blend || fBlendZone == ArrHit::BlendCurve ? Cursor::Curve : Cursor::SizeH;
    case G::Cut: return Cursor::Scissors;
    case G::Gain: return Cursor::SizeV;
    case G::Marquee: case G::Lasso: case G::ZoomBox: return Cursor::Cross;
    case G::Hear: return Cursor::Point;
    case G::Scrub: return Cursor::SizeH;
    case G::Chop: return Cursor::SizeV;
    case G::PaintCopies: case G::DrawClip: return Cursor::Pen;
    default: break;
  }
  const ArrangeScreen::Tool tool = fS->toolShown();
  if (const int i = fS->moreLit(); i >= 0) mods &= ~fS->moreTools()[(size_t)i].on.mods;  // these keys only call the tool
  if (!own && fS->chopDrag) return Cursor::SizeV;
  if (!own && (fS->zoomKey || fS->zoomOnce)) return Cursor::Cross;
  const ArrHit h = hitAt(p);
  if (h.zone == ArrHit::Lane && (tool == ArrangeScreen::Tool::Marquee || tool == ArrangeScreen::Tool::Lasso)) return Cursor::Cross;  // they draw over lanes too
  if (h.zone == ArrHit::Lane && fHand->trimHit(h.track, h.lane, p).what) return Cursor::SizeV;
  if (h.zone == ArrHit::Lane && h.track >= 0 && h.lane >= 0 && fS->song()->tracks[h.track].lanes[h.lane].take >= 0) return Cursor::Point;
  if (h.zone == ArrHit::Lane) return (mods & (kAlt | kPrimary)) ? Cursor::SizeV : Cursor::Pen;  // Alt moves the line, Cmd/Ctrl bends it
  const bool added = fS->moreLit() >= 0 && tool != ArrangeScreen::Tool::Pointer;
  if (!added && std::fabs(p.x() - float((fS->fBeat - fS->fV.x0) * fS->fV.ppb)) < 7) return Cursor::SizeH;  // the playhead can be grabbed
  if (tool == ArrangeScreen::Tool::Listen) return h.zone == ArrHit::None ? Cursor::SizeH : Cursor::Point;
  if (tool == ArrangeScreen::Tool::Pencil) return Cursor::Pen;
  if (tool == ArrangeScreen::Tool::Marquee || tool == ArrangeScreen::Tool::Lasso) return Cursor::Cross;
  if (h.zone == ArrHit::None) return added && tool == ArrangeScreen::Tool::Scissors ? Cursor::Scissors : Cursor::Grab;  // empty room: drag to move around
  if (tool == ArrangeScreen::Tool::Scissors) return Cursor::Scissors;
  if (tool == ArrangeScreen::Tool::Warp) return Cursor::SizeH;
  if (tool == ArrangeScreen::Tool::Eraser) return Cursor::No;
  if (tool == ArrangeScreen::Tool::Mute || tool == ArrangeScreen::Tool::Glue) return Cursor::Point;
  if (tool == ArrangeScreen::Tool::Fade) return Cursor::Curve;
  if (h.clip >= 0 && h.clip < (int)fS->song()->tracks[(size_t)h.track].clips.size() && fS->song()->tracks[(size_t)h.track].clips[(size_t)h.clip].held && !((mods & kShift) && h.zone == ArrHit::Body && !(mods & kAlt))) return Cursor::None;  // locked: the plain arrow
  if (slipKey(mods)) return Cursor::SizeH;  // what is in the clip moves
  if (h.zone == ArrHit::BlendMid && (mods & (kShift | kPrimary))) return (mods & kShift) ? Cursor::Copy : Cursor::Move;
  if (h.zone == ArrHit::Blend || h.zone == ArrHit::BlendCurve) return Cursor::Curve;
  if (h.zone == ArrHit::FadeIn || h.zone == ArrHit::FadeOut) return Cursor::Curve;
  if (h.zone == ArrHit::Body) return (mods & kAlt) ? Cursor::Text : (mods & kShift) ? Cursor::Copy : Cursor::Move;  // Alt cuts, Shift copies
  if (edgeZone(h.zone) && stretchKey(mods)) return Cursor::Stretch;
  return Cursor::SizeH;
}

Cursor ArrHeaders::cursorAt(SkPoint p, uint32_t) const {
  const song::Song* S = fS->song();
  if (!S) return Cursor::None;
  if (fVolTrack >= 0 || fPanTrack >= 0 || fMasterDrag) return Cursor::SizeH;
  if (fDragTrack >= 0 && fMoved) return Cursor::Grabbing;
  auto in = [&](const SkRect& r) { return r.contains(p.x(), p.y()); };
  if (in(masterRect(1))) return Cursor::SizeH;
  for (int i : {2, 3, 4, 6, 7, 8, 9}) if (in(masterRect(i))) return Cursor::Point;
  int lane = -1;
  const int t = fS->trackAtY(p.y() + fS->fV.y0, &lane);
  if (t < 0 || t >= (int)S->tracks.size()) return Cursor::None;
  if (fTrimT >= 0) return Cursor::SizeH;
  if (lane >= 0 && in(trimRect(t, lane))) return in(trimNumber(t, lane)) ? Cursor::Text : Cursor::SizeH;
  if (lane >= 0) return in(laneButton(t, lane, 0).makeOutset(2, 2)) || in(laneButton(t, lane, 1).makeOutset(2, 2)) ? Cursor::Point : Cursor::None;
  if (buttonAt(t, p) >= 0 || versionAt(t, p) >= 0) return Cursor::Point;
  if (fS->hdrGrid(t)) for (int k : {HpFreeze, HpByp, HpOut, HpSends, HpColor, HpPhase, HpMono}) if (in(gridRect(t, k))) return Cursor::Point;
  if (S->tracks[t].group && in(foldRect(t).makeOutset(3, 3))) return Cursor::Point;
  if (in(outRect(t)) || in(stripRect(t))) return Cursor::Point;
  return in(volRect(t)) || in(panRect(t)) ? Cursor::SizeH : Cursor::None;
}

Cursor ArrRuler::cursorAt(SkPoint, uint32_t) const {
  return fHand.d == LoopHand::D::Band && fHand.moved ? Cursor::Grabbing : fGlow.at == 1 || fGlow.at == 2 ? Cursor::SizeH : Cursor::Point;
}

Cursor ArrCorner::cursorAt(SkPoint p, uint32_t) const {
  for (const SkRect& r : {button(0), button(1), button(2), button(3)}) if (r.contains(p.x(), p.y())) return Cursor::Point;
  return Cursor::None;
}

// ---- the note editor

Cursor PrCanvas::cursorAt(SkPoint p, uint32_t mods) const {
  switch (fG) {
    case G::Pan: return Cursor::Grabbing;
    case G::Move: return fCopy ? Cursor::Copy : Cursor::Move;
    case G::ResizeL: case G::ResizeR: return Cursor::SizeH;
    case G::Vel: case G::VelLane: case G::Slide: case G::Ribbon: return Cursor::SizeV;
    case G::Over: return Cursor::Grabbing;
    case G::OverL: case G::OverR: case G::BraceL: case G::BraceR: return Cursor::SizeH;
    case G::Loop: return fLoop.d == LoopHand::D::Band ? Cursor::Grabbing : fLoop.d == LoopHand::D::Pending ? Cursor::Point : Cursor::SizeH;
    case G::Speed: return Cursor::Move;
    case G::Stretch: return fHand & (HLeft | HRight) ? (fHand & (HTop | HBottom) ? Cursor::Move : Cursor::SizeH) : Cursor::SizeV;
    case G::Key: return Cursor::Point;
    case G::KeyZoom: return Cursor::Grabbing;
    case G::Erase: return Cursor::No;
    case G::Dot: return fDotGone ? Cursor::No : Cursor::Move;
    case G::Bend: case G::Box: case G::Paint: case G::Slice: case G::Zoom: return Cursor::Cross;
    default: break;
  }
  if (fR->shownAdded() >= 0) mods &= ~fMoreMods;  // these keys only call the tool
  if (const char o = overAt(p)) return o == 'l' || o == 'r' ? Cursor::SizeH : o == 'c' ? Cursor::Grab : Cursor::Point;
  if (braceAt(p) || loopHotAt(p)) return Cursor::SizeH;
  if (fR->velLane && p.x() >= KEYW && lineAt(p) >= 0) return Cursor::Move;
  if (p.x() < KEYW || p.y() < RUL || velBtn().contains(p.x(), p.y()) || (fR->velLane && p.y() >= gridBottom())) return Cursor::Point;
  if (boxShown()) return Cursor::Cross;
  const bool other = fR->addedHeld >= 0 && fR->toolShown() != PianoRoll::Tool::Select;  // a tool that is only held: the hands of the notes wait
  if (!other && onCurveDot(p)) return Cursor::Move;
  if (const int h = other ? 0 : handleAt(p)) return h & (HLeft | HRight) ? (h & (HTop | HBottom) ? Cursor::Move : Cursor::SizeH) : Cursor::SizeV;
  using T = PianoRoll::Tool;
  const int hit = noteAt(p);
  if (velocityAt(hit, mods)) return Cursor::SizeV;
  if (int n; glideDotAt(p, &n) >= 0) return Cursor::Move;
  switch (fR->toolShown()) {
    case T::Hand: return Cursor::Grab;
    case T::Slide: return Cursor::Cross;
    case T::Velocity: return hit >= 0 ? Cursor::SizeV : Cursor::Arrow;
    case T::Erase: return Cursor::No;
    case T::Slice: case T::Zoom: return Cursor::Cross;
    case T::Mute: case T::Listen: return Cursor::Point;
    default: break;
  }
  if (hit < 0) return Cursor::Cross;
  const SkRect r = noteRect(fR->notes[hit]);
  const float edge = std::min(6.f, r.width() / 3);
  if (p.x() > r.right() - edge || (p.x() < r.left() + edge && r.width() > 12)) return Cursor::SizeH;
  return (mods & kShift) ? Cursor::Copy : Cursor::Move;
}

// ---- the Mixer

Cursor MixerStrip::cursorAt(SkPoint p, uint32_t) const {
  switch (fDrag != None ? fDrag : hit(p).part) {
    case None: return Cursor::None;
    case Fader: return Cursor::SizeV;
    case Pan: case Send: case Grip: return Cursor::SizeH;
    default: return Cursor::Point;
  }
}

// ---- the clip launcher

Cursor ClipsCanvas::cursorAt(SkPoint p, uint32_t) const {
  if (fDragCol >= 0 && fDragging) return Cursor::Grabbing;
  return hit(p).k == K::None ? Cursor::None : Cursor::Point;
}

}  // namespace ui

namespace dev {

// ---- the channel panel beside the devices

Cursor TrackStrip::cursorAt(SkPoint p, uint32_t) const {
  if (fDrag == None && dotAt(p) != None) return Cursor::Point;
  switch (fDrag != None ? (Part)fDrag : partAt(p)) {
    case None: return Cursor::None;
    case Loud: return Cursor::Arrow;
    case Fader: case Readout: return Cursor::SizeV;
    case Pan: case Gain: case Width: case BassMono: case Send0: case Send1: return Cursor::SizeH;
    default: return Cursor::Point;
  }
}

}  // namespace dev
}  // namespace fn
