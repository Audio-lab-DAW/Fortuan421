// Fortuan Native (task EASE): pointer shapes and the hint line's words for the drawn screens (arrangement, note editor,
// Mixer). Ordinary controls answer for themselves in core/ui/widgets. Words are short: what a press does, then the keys.
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/frame_bars.h"
#include "core/ui/widgets.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "ease/ease.h"
#include "mixer/mixer.h"
#include "pianoroll/piano_roll.h"

namespace fn::ui {

// ---- the hint line

namespace {
struct HintPart { std::string text; bool lit; };

std::vector<HintPart> hintParts(const std::string& hint, uint32_t mods) {
#if defined(__APPLE__)
  static constexpr const char *kMod = "Cmd", *kOpt = "Option";
#else
  static constexpr const char *kMod = "Ctrl", *kOpt = "Alt";
#endif
  static const std::string sep = " · ";
  std::vector<HintPart> out;
  for (size_t i = 0; i <= hint.size();) {
    const size_t e = std::min(hint.find(sep, i), hint.size());
    std::string part = hint.substr(i, e - i), rest = part, names;
    uint32_t need = 0;
    for (bool more = true; more;) {
      more = false;
      for (auto [word, bit, shown] : {std::tuple{"Shift", (uint32_t)kShift, "Shift"}, std::tuple{"Mod", (uint32_t)kPrimary, kMod}, std::tuple{"Alt", (uint32_t)kAlt, kOpt}}) {
        const std::string w = word;
        if (rest.rfind(w, 0) != 0 || rest.size() <= w.size() || (rest[w.size()] != '+' && rest[w.size()] != ':')) continue;
        need |= bit;
        more = rest[w.size()] == '+';
        names += shown + std::string(1, rest[w.size()]);
        rest = rest.substr(w.size() + 1);
        break;
      }
    }
    out.push_back({names + rest, need != 0 && (mods & (kShift | kPrimary | kAlt)) == need});
    i = e + sep.size();
    if (e == hint.size()) break;
  }
  return out;
}
}  // namespace

void HintLine::setHint(const std::string& hint, uint32_t mods) {
  if (hint == fHint && mods == fMods) return;
  const bool same = hint == fHint && (hint.empty() || hint.find(':') == std::string::npos);
  fHint = hint;
  fMods = mods;
  if (!same) invalidate();
}

void HintLine::paint(SkCanvas* c, const Ctx& x) {
  const std::vector<HintPart> parts = fHint.empty() ? std::vector<HintPart>{{fStatus, false}} : hintParts(fHint, fMods);
  const SkFont f = x.text.inter(400, 11);
  const float w = bounds().width(), base = 19;
  float at = 0;
  for (size_t i = 0; i < parts.size() && at < w; ++i) {
    std::string t = parts[i].text;
    float tw = f.measureText(t.data(), t.size(), SkTextEncoding::kUTF8);
    if (at + tw > w) {  // no room: a whole part goes, only the first one is cut
      if (i) break;
      while (!t.empty() && at + tw > w) {
        do t.pop_back(); while (!t.empty() && ((unsigned char)t.back() & 0xC0) == 0x80);
        if (!t.empty() && (unsigned char)t.back() >= 0xC0) t.pop_back();
        const std::string cut = t + "…";
        tw = f.measureText(cut.data(), cut.size(), SkTextEncoding::kUTF8);
      }
      t += "…";
    }
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(parts[i].lit ? x.th.ink : 0xff7d8292);
    c->drawSimpleText(t.data(), t.size(), SkTextEncoding::kUTF8, at, base, f, p);
    at += tw + 14;
  }
}

// ---- the arrangement's clips and lanes

Cursor ArrTimeline::cursorAt(SkPoint p, uint32_t mods) const {
  switch (fG) {
    case G::Pan: return Cursor::Grabbing;
    case G::Move: return fCopy ? Cursor::Copy : Cursor::Grabbing;
    case G::ResizeL: case G::ResizeR: case G::Repeat: case G::FadeIn: case G::FadeOut: case G::Warp: return Cursor::SizeH;
    case G::Trim: case G::Bend: return Cursor::SizeV;
    case G::Dot: return Cursor::Grabbing;
    case G::Pencil: case G::Marquee: return Cursor::Cross;
    default: break;
  }
  const ArrHit h = hitAt(p);
  if (h.zone == ArrHit::Lane) return (mods & kAlt) ? Cursor::SizeV : Cursor::Cross;
  if (h.zone == ArrHit::None) return Cursor::Arrow;
  if (fS->tool == ArrangeScreen::Tool::Scissors) return Cursor::Cross;
  if (fS->tool == ArrangeScreen::Tool::Warp) return Cursor::SizeH;
  if (h.zone == ArrHit::Body) return (mods & kAlt) ? Cursor::Copy : Cursor::Grab;
  return Cursor::SizeH;
}

std::string ArrTimeline::hintAt(SkPoint p) const {
  const song::Song* S = fS->song();
  if (!S) return {};
  const ArrHit h = hitAt(p);
  switch (h.zone) {
    case ArrHit::Lane: {
      const song::Lane& L = S->tracks[h.track].lanes[h.lane];
      if (!L.param && h.clip < 0) return "This automation lives in clips: draw it inside one";
      return "Drag: draw · Double-click a dot: delete it · Mod: bend a line · Alt: move all up or down · Shift: off the grid · Right-click: shapes";
    }
    case ArrHit::Repeat: return "Drag: repeat the clip · Shift: off the grid · Lower half: change its length";
    case ArrHit::ResizeR: return "Drag: change the clip's length · Shift: off the grid · Upper half: repeat it";
    case ArrHit::ResizeL: return "Drag: move the clip's start · Shift: off the grid";
    case ArrHit::FadeIn: return "Drag: fade in";
    case ArrHit::FadeOut: return "Drag: fade out";
    case ArrHit::WarpMarker: return "Drag: move the warp marker · Shift: off the grid";
    case ArrHit::Body: {
      const song::Clip& c = S->tracks[h.track].clips[h.clip];
      using T = ArrangeScreen::Tool;
      if (fS->tool == T::Scissors) return "Click: cut the clip here · Shift: off the grid";
      if (fS->tool == T::Warp && !c.midi) return "Drag: move the nearest warp marker · Shift: off the grid";
      if (fS->tool == T::Pitch && !c.midi) return "Drag: change the clip's pitch";
      return std::string("Drag: move · Alt: copy · Alt+Shift: linked copy · Mod: add to the selection") +
             (c.midi ? " · Double-click: note editor" : c.warpOn ? " · Double-click: new warp marker" : "") + " · Right-click: menu";
    }
    default: return "Click: playhead · Drag: select clips · Shift: keep the selection · Right-click: track menu";
  }
}

// ---- track headers

int ArrHeaders::buttonAt(int t, SkPoint p) const {
  int best = -1;
  float bd = 1e9f;
  const int n = fS->rowHeight(t) >= 40 ? 7 : 2;  // a folded row shows M and S only
  for (int i = 0; i < n; ++i) {
    const SkRect r = buttonRect(t, i);
    if (!r.makeOutset(4, 4).contains(p.x(), p.y())) continue;
    const float dx = std::max({r.left() - p.x(), 0.f, p.x() - r.right()}), dy = std::max({r.top() - p.y(), 0.f, p.y() - r.bottom()});
    if (dx + dy < bd) { bd = dx + dy; best = i; }
  }
  return best;
}

Cursor ArrHeaders::cursorAt(SkPoint p, uint32_t) const {
  if (!fS->song()) return Cursor::None;
  if (fVolTrack >= 0 || fPanTrack >= 0 || fMasterDrag) return Cursor::SizeH;
  if (fDragTrack >= 0 && fMoved) return Cursor::Grabbing;
  if (masterRect(1).contains(p.x(), p.y())) return Cursor::SizeH;
  int lane = -1;
  const int t = fS->trackAtY(p.y() + fS->fV.y0, &lane);
  if (t < 0 || t >= (int)fS->song()->tracks.size() || lane >= 0 || fS->rowHeight(t) < 40 || buttonAt(t, p) >= 0) return Cursor::None;
  return volRect(t).contains(p.x(), p.y()) || panRect(t).contains(p.x(), p.y()) ? Cursor::SizeH : Cursor::None;
}

std::string ArrHeaders::hintAt(SkPoint p) const {
  const song::Song* S = fS->song();
  if (!S) return {};
  auto in = [&](const SkRect& r) { return r.contains(p.x(), p.y()); };
  if (in(masterRect(1))) return "Master level · Drag sideways · Shift: fine · Double-click: 0 dB";
  if (in(masterRect(2))) return "Add an effect to the Master";
  if (in(masterRect(3))) return "Show the Mixer";
  if (in(masterRect(4))) return "Draw or clear the song's map";
  if (in(masterRect(6))) return "New audio track";
  if (in(masterRect(7))) return "New instrument track";
  if (in(masterRect(0)) || in(masterRect(5))) return {};
  int lane = -1;
  const int t = fS->trackAtY(p.y() + fS->fV.y0, &lane);
  if (t < 0 || t >= (int)S->tracks.size()) return {};
  if (lane >= 0) {
    if (in(laneButton(t, lane, 0).makeOutset(2, 2))) return "This automation on / off";
    if (in(laneButton(t, lane, 1).makeOutset(2, 2))) return "Remove this automation lane";
    return "Automation lane · Right-click: menu";
  }
  static const char* const kWhat[] = {"Mute", "Solo", "Arm this track for recording", "Show this track's devices", "Read automation on / off",
                                      "Show the volume automation", "Automation lanes and track menu"};
  if (const int b = buttonAt(t, p); b >= 0) return kWhat[b];
  if (S->tracks[t].group && in(foldRect(t).makeOutset(3, 3))) return "Fold or unfold the group";
  if (fS->rowHeight(t) >= 40) {
    if (in(volRect(t))) return "Volume · Drag sideways · Shift: fine · Double-click: 0 dB";
    if (in(panRect(t))) return "Pan · Drag sideways · Double-click: centre";
  }
  return "Click: select the track · Drag: move it, or into a group · Right-click: menu";
}

std::string ArrCorner::hintAt(SkPoint p) const {
  auto in = [&](const SkRect& r) { return r.contains(p.x(), p.y()); };
  return in(button(0).makeOutset(2, 2)) ? "The selected track is taller than the others" : in(button(1).makeOutset(2, 2)) ? "All tracks small / normal"
       : in(controls()) ? "What every track header shows" : "";
}

Cursor ArrRuler::cursorAt(SkPoint p, uint32_t) const {
  return fLoopDraw ? Cursor::SizeH : p.y() >= kRowA && p.y() < kRowB ? Cursor::Cross : Cursor::None;
}
std::string ArrRuler::hintAt(SkPoint p) const {
  return p.y() >= kRowA && p.y() < kRowB ? "Drag: set the loop · Shift: off the grid · Right-click: loop on / off" : "Click or drag: move the playhead";
}

std::string ArrOverview::hintAt(SkPoint) const { return "Drag: move the view along the song"; }

// ---- the note editor

Cursor PrCanvas::cursorAt(SkPoint p, uint32_t mods) const {
  switch (fG) {
    case G::Pan: return Cursor::Grabbing;
    case G::Move: return fCopy ? Cursor::Copy : Cursor::Grabbing;
    case G::ResizeL: case G::ResizeR: case G::Draw: return Cursor::SizeH;
    case G::Vel: case G::VelLane: case G::Slide: return Cursor::SizeV;
    case G::None: break;
    default: return Cursor::Cross;
  }
  if (p.x() < KEYW || p.y() < RUL) return Cursor::Arrow;
  if (fR->velLane && p.y() >= gridBottom()) return Cursor::SizeV;
  using T = PianoRoll::Tool;
  const int hit = noteAt(p);
  switch (fR->tool) {
    case T::Hand: return Cursor::Grab;
    case T::Velocity: return hit >= 0 ? Cursor::SizeV : Cursor::Arrow;
    case T::Erase: case T::Slice: case T::Mute: return Cursor::Cross;
    default: break;
  }
  if (hit < 0) return fR->tool == T::Select ? Cursor::Arrow : Cursor::Cross;
  const SkRect r = noteRect(fR->notes[hit]);
  const float edge = std::min(6.f, r.width() / 3);
  if (p.x() > r.right() - edge || (p.x() < r.left() + edge && r.width() > 12)) return Cursor::SizeH;
  return (mods & kAlt) ? Cursor::Copy : Cursor::Grab;
}

std::string PrCanvas::hintAt(SkPoint p) const {
  if (fR->inClip && p.x() < KEYW && p.y() < RUL) return "Fold: only the rows that hold notes";
  if (p.y() < RUL0) return "Click: move the playhead";
  if (p.y() < RUL) return "Chords · Click: hear one · Right-click: menu";
  if (p.x() < KEYW) return p.y() < gridBottom() ? "Click: hear the note · Shift: select every note of this pitch" : "";
  if (fR->velLane && p.y() >= gridBottom()) return "Drag: draw how hard the notes play";
  using T = PianoRoll::Tool;
  const int hit = noteAt(p);
  switch (fR->tool) {
    case T::Hand: return "Drag: move the view";
    case T::Erase: return "Click or drag: remove notes";
    case T::Mute: return "Click: mute or unmute the note";
    case T::Slice: return "Click: cut the note at the grid · Alt: exactly here · Shift: every note under the line";
    case T::Velocity: return "Drag up or down: how hard the note plays · Shift: slide · Alt: draw its pressure";
    default: break;
  }
  if (hit >= 0) {
    const SkRect r = noteRect(fR->notes[hit]);
    const float edge = std::min(6.f, r.width() / 3);
    if (p.x() > r.right() - edge || (p.x() < r.left() + edge && r.width() > 12)) return "Drag: change the note's length · Shift: off the grid";
    return "Drag: move · Alt: copy · Shift: add to the selection · Right-click: menu";
  }
  if (fR->tool == T::Paint) return "Drag: paint notes";
  if (fR->tool == T::Draw) return "Click: new note, drag for its length · Shift: off the grid · Right-drag: select";
  return "Drag: select notes · Double-click: new note · Right-click: menu";
}

// ---- the Mixer

Cursor MixerStrip::cursorAt(SkPoint p, uint32_t) const {
  switch (fDrag != None ? fDrag : hit(p).part) {
    case Fader: return Cursor::SizeV;
    case Pan: case Send: case Grip: return Cursor::SizeH;
    default: return Cursor::None;
  }
}

std::string MixerStrip::hintAt(SkPoint p) const {
  switch (hit(p).part) {
    case Fader: return "Level · Drag up or down · Shift: fine · Double-click: 0 dB";
    case Pan: return "Pan · Drag sideways · Shift: fine · Double-click: centre";
    case Send: return "Send · Drag sideways · Shift: fine · Right-click: before or after the fader";
    case SendPre: return "Send before / after the fader";
    case Grip: return "Drag: strip width";
    case FxSlot: return "Click: effect menu · Click the dot: on / off";
    case FxAdd: return "Add an effect";
    case Out: return "Click: where the sound goes · Drag: a cable to a group or return · Alt: a send";
    case Mute: return "Mute";
    case Solo: return "Solo";
    default: return {};
  }
}

}  // namespace fn::ui
