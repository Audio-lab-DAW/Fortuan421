// Fortuan Native (task EASE): the hint line's words for the drawn screens (arrangement, note editor, Mixer): what a press
// or a drag does here, then the keys that change it. Where a screen says nothing, the words of Tutorial mode are used.
#include <algorithm>
#include <functional>
#include <cmath>
#include <tuple>

#include "arrange/arrange.h"
#include "arrange/range_box.h"
#include "arrange/notes_mark.h"
#include "arrange/draw_util.h"
#include "arrange/frame_bars.h"
#include "arrange/lane_hand.h"
#include "arrange/sections.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "mixer/mixer.h"
#include "pianoroll/piano_roll.h"
#include "yoga/Yoga.h"
#include "core/safe_text.h"

namespace fn::ui {

// ---- the line itself

namespace {
struct HintPart { std::string text; bool lit = false; };

// lit = the keys the part begins with are the ones held now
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
    std::string rest = hint.substr(i, e - i), names;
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
    if (e == hint.size()) break;
    i = e + sep.size();
  }
  return out;
}

// the keys of an added mouse tool do that tool here, and no longer what the line says about them
std::string withAdded(const std::string& hint, const std::function<std::string(uint32_t)>& toolOf) {
  static const std::string sep = " · ";
  std::string out;
  for (size_t i = 0; i <= hint.size();) {
    const size_t e = std::min(hint.find(sep, i), hint.size());
    std::string part = hint.substr(i, e - i);
    uint32_t keys = 0;
    size_t at = 0;
    for (bool more = true; more;) {
      more = false;
      for (auto [word, bit] : {std::pair{std::string("Shift"), (uint32_t)kShift}, std::pair{std::string("Mod"), (uint32_t)kPrimary}, std::pair{std::string("Alt"), (uint32_t)kAlt}}) {
        const size_t z = at + word.size();
        if (part.compare(at, word.size(), word) != 0 || z >= part.size() || (part[z] != '+' && part[z] != ':')) continue;
        keys |= bit;
        more = part[z] == '+';
        at = z + 1;
        break;
      }
    }
    if (const std::string t = at && part[at - 1] == ':' ? toolOf(keys) : ""; !t.empty()) part = part.substr(0, at) + " " + t + " tool";
    out += (out.empty() ? "" : sep) + part;
    if (e == hint.size()) break;
    i = e + sep.size();
  }
  return out;
}

float widthOf(const SkFont& f, const std::string& t) { return utf8::width(f, t); }
}  // namespace

HintLine::HintLine() {
  height(24).shrink(1).minWidth(112).grow();  // "421Thalamus: ready" stays readable; only a longer text is shortened
  outset = 0;
  clips = true;
}

void HintLine::setText(const std::string& s) {
  if (s == fStatus) return;
  fStatus = s;
  if (fHint.empty()) invalidate();
}

void HintLine::setHint(const std::string& h, uint32_t mods) {
  const std::string hint = on ? h : std::string();
  const auto lit = [&](uint32_t m) { int bits = 0, k = 0; for (auto& p : hintParts(hint, m)) bits |= (p.lit ? 1 : 0) << k++; return bits; };
  const bool same = hint == fHint && (mods == fMods || lit(mods) == lit(fMods));
  fHint = hint;
  fMods = mods;
  if (!same) invalidate();
}


void HintLine::paint(SkCanvas* c, const Ctx& x) {
  const std::vector<HintPart> parts = fHint.empty() ? std::vector<HintPart>{{fStatus}} : hintParts(fHint, fMods);
  const SkFont f = x.text.inter(400, 11);
  const float w = bounds().width();
  float at = 0;
  for (size_t i = 0; i < parts.size() && at < w; ++i) {
    std::string t = parts[i].text;
    float tw = widthOf(f, t);
    if (at + tw > w) {  // no room: a whole part goes, only the first one is cut
      if (i) break;
      while (!t.empty() && at + tw > w) {
        while (!t.empty() && ((unsigned char)t.back() & 0xC0) == 0x80) t.pop_back();
        if (!t.empty()) t.pop_back();
        tw = widthOf(f, t + "…");
      }
      t += "…";
    }
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(parts[i].lit ? x.th.ink : x.th.flat ? x.th.mut : pageC(0xff7d8292));
    utf8::draw(c, t, at, x.th.flat ? 17.5f : 19, f, p);  // on the line of the Browser button's name
    at += tw + 14;
  }
}

// ---- the arrangement's clips and lanes

std::string ArrTimeline::hintAt(SkPoint p) const {
  const std::string hint = plainHint(p);
  if (fS->moreTools().empty() || fS->moreLit() >= 0) return hint;
  return withAdded(hint, [&](uint32_t keys) {
    const int i = moreAt(p, keys, 0);
    return i < 0 ? std::string() : std::string(toolInfo(fS->moreTools()[(size_t)i].tool).name);
  });
}

std::string ArrTimeline::plainHint(SkPoint p) const {
  const song::Song* S = fS->song();
  if (!S || p.x() < xOf(0)) return {};  // left of the song
  using T = ArrangeScreen::Tool;
  if (fS->range.on())
    if (const int part = fS->box()->under(p)) {
      switch (part) {
        case RangeBox::FrameL: case RangeBox::FrameR: return "Drag: change the marquee only, what is in it stays · Shift: off the grid · Alt: both sides";
        case RangeBox::SlantL: case RangeBox::SlantR: return "Drag up or down: slant, one side up, the other down · Shift: finer";
        case RangeBox::SqueezeL: case RangeBox::SqueezeR: return "Drag up or down: squeeze this end · Shift: finer · Alt: both ends";
        case RangeBox::LeanT: case RangeBox::LeanB: return "Drag sideways: slant, high notes come earlier or later than low ones · Shift: finer · Alt: the other edge the other way";
        case RangeBox::Number: return "Drag sideways: change it · Shift: finer";
        case RangeBox::Inside: return "Drag up or down: higher or lower as it is · Shift: finer";
        default: break;
      }
      if (part == RangeBox::Mid) return "Drag up or down: bend it · Drag sideways: its middle comes earlier or later, the ends stay · Shift: finer";
      if (part == RangeBox::Left || part == RangeBox::Right) return std::string(fS->box()->repeats ? "Drag: repeat what is in it" : "Drag: stretch") + " · Shift: finer, off the grid · Alt: both sides · Mod: slant · Across the other side: backwards";
      if (part & (RangeBox::Left | RangeBox::Right)) return "Drag: tilt · Shift: finer · Alt: the other end goes the other way · Mod: squeeze this end";
      return "Drag: stronger or weaker · Shift: finer · Alt: both edges · Mod: slant it sideways";
    }
  const ArrHit h = hitAt(p);
  if (h.zone == ArrHit::Lane && fS->toolShown() == T::Lasso) return "Drag: a loose shape around notes or automation dots · Space held: move it while you draw";
  if (h.zone == ArrHit::Lane && fS->toolShown() == T::Marquee) return "Drag: a marquee over the tracks and their automation · Space held: move it · Alt: off the grid";
  if (h.zone == ArrHit::Lane && h.track >= 0 && h.lane >= 0) {
    if (S->tracks[h.track].lanes[h.lane].take >= 0) return "Click: use this take · Drag: use a part of it · Shift: off the grid · Right-click: menu";
    if (const std::string t = fHand->trimHint(h.track, h.lane, p); !t.empty()) return t;
    if (fHand->onDot(p, h)) return "Drag: move the dot · Mod+Alt-drag up or down: a random range, a new value every pass · Shift: copy it · Double-click or right-click: delete it";
    return "Drag: draw · Click: one dot · Double-click a dot: delete it · Mod: bend the line, or off the grid · Alt: move the line · Shift: copy dots · Right-click: shapes and menu";
  }
  if (fS->chopDrag) return "Drag up or down, or press Up and Down: how many pieces";
  if (fS->zoomKey || fS->zoomOnce) return "Drag a box: zoom to it, in time and height · X: zoom back";
  const T tool = fS->toolShown();
  const bool added = fS->moreLit() >= 0 && tool != T::Pointer;
  if (tool == T::Listen) return h.zone == ArrHit::None ? "Drag: hear the song under the pointer, both ways" : "Hold: hear only this clip, from here · On the ruler: hear the song under the pointer";
  if (!added && h.zone != ArrHit::Lane && std::fabs(p.x() - xOf(fS->fBeat)) < 7) return "Playhead · Drag: move it · Alt: off the grid · Right-click: how the view follows";
  if (!added && h.clip >= 0 && NoteMarks::has(S->tracks[h.track].clips[h.clip]) && NoteMarks::clipMark(wholeRect(h.track, h.clip)).contains(p.x(), p.y())) return "Your note · Click: change it";
  if (fS->range.on() && !fS->rangeNarrow()) {
    const int z = rangeZone(p);
    if (z == 1) return "Drag: move what is in the range · Mod: copy it · Shift: move and close the gap · Alt: off the grid · Shift+Alt: slip · Double-click: handles · Right-click: menu";
    if (z & 6) return "Drag: change the marquee only, what is in it stays · Shift: off the grid · Alt: both sides";
    if (z) return "Drag: more or fewer tracks in the range";
  }
  if (tool == T::Lasso) return "Drag: a loose shape around notes or automation dots · Space held: move it while you draw";
  if (tool == T::Marquee) return std::string("Drag: a marquee over the tracks, its edges find the hits · Space held: move it · Double-click: the whole phrase · Alt: off the grid") + (fS->range.on() ? " · Shift: one more, the others stay" : "");
  if (tool == T::Scissors) return "Drag down over the tracks: cut every clip on the line · Alt: off the grid";
  if (h.zone == ArrHit::None) {
    if (tool == T::Pencil) return "Click: a new MIDI clip of one bar · Drag: a clip as long as you draw · Alt: off the grid";
    if (tool != T::Pointer) return {};
    return "Drag: move the view · Right-drag: select clips · Double-click: new clip · Right-click: menu";
  }
  if (tool == T::Pencil) return "Drag right or left: copies of this clip, one after another";
  switch (tool) {
    case T::Pointer: case T::Warp: case T::Pitch: break;
    default: return std::string(toolInfo(tool).name) + " · " + toolInfo(tool).what;
  }
  if (const PianoRoll* R = fS->pianoRoll(); R && tool == T::Pointer && R->canPick(h.clipId))
    return std::string(R->canJoin(h.clipId) ? "Shift-click: edit it too · Alt+Shift-click: " : "Shift-click: ") + (R->isBehind(h.clipId) ? "no longer behind the notes" : "show it behind the notes") +
           (S->tracks[h.track].clips[h.clip].midi ? " · Click: edit its notes" : "") + " · Drag: move · Right-click: menu";
  if (S->tracks[h.track].clips[h.clip].held && tool == T::Pointer) return "Locked: it can't be moved, cut or changed by accident · Shift: drag out a copy · Right-click: unlock it";
  if (h.zone >= ArrHit::Blend) switch (h.zone) {
    case ArrHit::Blend: return "Drag to a side: crossfade these two clips";
    case ArrHit::BlendL: case ArrHit::BlendR: return "Drag: a longer or shorter crossfade · Double-click: no crossfade";
    case ArrHit::BlendCurve: return "Drag up or down: bend the crossfade · Double-click: its usual curve";
    default: return "Drag: move the crossfade · Alt: off the grid · Shift: copy the clip · Double-click: edit the audio";
  }
  // on one of several selected clips the same drag changes all of them
  const bool many = fS->sel.size() > 1 && fS->sel.count(h.clipId) && [&] { song::Song::Group g; return S->openGroup({fS->sel.begin(), fS->sel.end()}, h.clipId, g); }();
  if (many) switch (h.zone) {
    case ArrHit::ResizeR: return "Drag: change the length of all selected clips · Shift: stretch them · Alt: off the grid · Top corner: repeat this one";
    case ArrHit::ResizeL: return "Drag: move the start of all selected clips · Shift: stretch them · Alt: off the grid · Top corner: repeat this one";
    case ArrHit::FadeIn: return "Drag: fade in all selected clips · Double-click: no fade on this one";
    case ArrHit::FadeOut: return "Drag: fade out all selected clips · Double-click: no fade on this one";
    case ArrHit::FadeInCurve: case ArrHit::FadeOutCurve: return "Drag up or down: bend the fades of all selected clips · Double-click: straight";
    case ArrHit::Gain: return "Drag up or down: the gain of all selected clips · Double-click: 0 dB for this one";
    default: break;
  }
  switch (h.zone) {
    case ArrHit::Repeat: case ArrHit::RepeatL: return "Drag: repeat the clip · Shift: stretch it · Shift+Mod: stretch it off the grid · Alt: off the grid · Edge below: change its length";
    case ArrHit::ResizeR: return "Drag: change the clip's length · Shift: stretch it · Shift+Mod: stretch it off the grid · Alt: off the grid · Top corner: repeat it";
    case ArrHit::ResizeL: return "Drag: move the clip's start, a recording also into the sound from before Record · Shift: stretch it · Shift+Mod: stretch it off the grid · Alt: off the grid · Top corner: repeat it";
    case ArrHit::FadeIn: return "Drag: fade in · Double-click: no fade";
    case ArrHit::FadeOut: return "Drag: fade out · Double-click: no fade";
    case ArrHit::FadeInCurve: case ArrHit::FadeOutCurve: return "Drag up or down: bend the fade · Double-click: straight";
    case ArrHit::Gain: return "Drag up or down: the clip's gain · Double-click: 0 dB";
    case ArrHit::WarpMarker: return "Drag: move the warp marker · Alt: off the grid";
    default: break;
  }
  const song::Clip& c = S->tracks[h.track].clips[h.clip];
  if (tool == T::Warp && !c.midi) return "Drag: move the warp marker under the pointer, or set a new one there · Right-drag: pick several, they slide together · Shift: slide the piece between two markers · Double-click: new marker · Alt: off the grid";
  if (tool == T::Pitch && !c.midi) return "Drag: change the clip's pitch";
  return std::string("Drag: move · Shift: copy · Shift+Alt: slip what is in it · Shift+Alt+Mod: rotate it · Shift+Mod: linked copy · Alt: click to cut, drag off the grid · Mod: add to the selection · Double-click: ") +
         (c.midi ? "edit the notes · Right-click: menu, also Split into tracks" : "edit the audio · Right-click: menu");
}

// ---- track headers

int ArrHeaders::buttonAt(int t, SkPoint p) const {
  int best = -1;
  float bd = 1e9f;
  auto in = [&](const SkRect& r) { return r.contains(p.x(), p.y()); };
  const bool other = in(foldRect(t)) || in(volRect(t)) || in(panRect(t));  // these keep all of their own room
  for (int i = 0; i < 8; ++i) {
    const SkRect r = buttonRect(t, i);
    if (!in(r.makeOutset(other ? 1 : 4, other ? 1 : 4))) continue;
    const float dx = std::max({r.left() - p.x(), 0.f, p.x() - r.right()}), dy = std::max({r.top() - p.y(), 0.f, p.y() - r.bottom()});
    if (dx + dy < bd) { bd = dx + dy; best = i; }
  }
  if (best >= 0 && bd > 1 && fS->hdrGrid(t))  // the parts only a grid layout has
    for (int k : {HpFreeze, HpByp, HpOut, HpSends, HpColor, HpPhase, HpMono}) if (in(gridRect(t, k).makeOutset(1, 1))) return -1;
  return best;
}

std::string ArrHeaders::hintAt(SkPoint p) const {
  const song::Song* S = fS->song();
  if (!S) return {};
  auto in = [&](const SkRect& r) { return r.contains(p.x(), p.y()); };
  if (in(masterRect(1))) return "Master volume · Drag sideways · Shift: fine · Double-click: 0 dB";
  if (in(masterRect(0)) || in(masterRect(5))) return {};
  if (noteAt(p) >= 0) return "Your note · Click: change it";
  if (edgeAt(p)) return "Drag: make the row taller or shorter";
  int lane = -1;
  const int t = fS->trackAtY(p.y() + fS->fV.y0, &lane);
  if (t < 0 || t >= (int)S->tracks.size()) return "Right-click: add a track";
  if (lane >= 0) {
    if (S->tracks[t].lanes[lane].take >= 0) return "Click: use this take · Right-click: menu";
    if (lane == 0 && in(laneButton(t, 0, -1).makeOutset(1, 2))) return "Add an automation lane · Right-click: menu";
    if (in(laneButton(t, lane, 0).makeOutset(2, 2))) return "This automation on or off";
    if (in(laneButton(t, lane, 1).makeOutset(2, 2))) return "Remove or archive this automation";
    if (in(trimNumber(t, lane))) return "Trim · Click: type how much, as +3 or -2.5 · Double-click: back to 0";
    if (in(trimRect(t, lane))) return "Trim · Drag: the whole automation up or down · Shift: fine · Double-click: back to 0";
    return "Automation lane · Right-click: menu";
  }
  static const char* const kWhat[] = {"Mute · Drag over other tracks: switch them too", "", "", "Devices · Show this track's instrument and effects",
                                      "Read · Its automation plays, or is ignored", "Write · Record the moves of this track's controls",
                                      "Lanes · Open or close its automation lanes · Right-click: menu", "Monitor · Hear the input"};
  if (const int v = versionAt(t, p); v >= 0) {
    const song::Track& T = S->tracks[(size_t)t];
    if (versionRects(t).one) return ArrangeScreen::versionName(T, T.version) + " of " + std::to_string(T.versions.size()) + " · Click: the list of this track's versions";
    return ArrangeScreen::versionName(T, v) + (v == T.version ? " · It plays" : " · Click: play this version of the track") + " · Right-click: new, rename, delete";
  }
  if (const int b = buttonAt(t, p); b == 1)
    return "Solo · Mod: " + std::string(fS->soloOne ? "keep the other solos" : "only this track") + " · Drag over other tracks: switch them too · Alt: only this track, and back";
  else if (b == 2)
    return "Record arm · Armed tracks record what comes in or what you play · Mod: " + std::string(fS->armOne ? "keep the others armed" : "only this track") + " · Drag over other tracks: switch them too";
  else if (b >= 0) return kWhat[b];
  if (S->tracks[t].group && in(foldRect(t).makeOutset(3, 3))) return "Fold or unfold the group";
  const std::string of = fS->severalTracks(t).empty() ? "" : " of the " + std::to_string(fS->severalTracks(t).size()) + " selected tracks · Mod: only this one";
  if (in(volRect(t))) return "Volume" + of + " · Drag sideways · Shift: fine · Double-click: 0 dB";
  if (in(panRect(t)))
    return "Pan" + of + (S->tracks[t].split ? " · Drag [ or ]: the left or the right channel · Between them, or Alt: both · Shift: fine · Double-click: back · Right-click: menu"
                                            : " · Drag · Double-click: centre · Right-click: split stereo pan");
  if (fS->hdrGrid(t)) {
    static const std::pair<int, const char*> kGrid[] = {{HpFreeze, "Freeze"}, {HpByp, "Effects on or off"}, {HpOut, "Output"}, {HpSends, "Sends"},
                                                        {HpColor, "Track colour"}, {HpPhase, "Turn the phase around"}, {HpMono, "Mono"}};
    for (auto [k, w] : kGrid) if (in(gridRect(t, k))) return w;
  }
  if (in(outRect(t))) return "Output · Where this track goes · Click: change it";
  if (in(stripRect(t))) return "Click: track colour · Drag: move the track · Mod: select one more · Shift: up to here";
  return "Click: select · Mod: one more · Shift: up to here · Drag: move the track, or into a group · Double-click: its devices · Right-click: menu";
}

std::string ArrCorner::hintAt(SkPoint p) const {
  auto in = [&](const SkRect& r) { return r.contains(p.x(), p.y()); };
  if (in(button(0).makeOutset(2, 2))) return "The selected track is taller than the others";
  if (in(button(1).makeOutset(2, 2))) return "All tracks small, or back";
  if (in(button(2).makeOutset(2, 2))) return "Sections and markers in a row of their own, or in a slim strip";
  if (in(button(3).makeOutset(2, 2))) return "List of sections, markers and kept loops · Click a row: go there";
  return {};
}

std::string ArrSectionRow::hintAt(SkPoint p) const {
  if (!fS->song()) return {};
  if (p.y() < markH()) return markerHit(p) >= 0 ? "Click: go there · Drag: move the marker · Double-click: rename · Right-click: menu" : "Double-click: add a marker · Right-click: menu";
  G zone = G::None;
  const int i = sectionHit(p, &zone);
  if (i < 0) return "Drag: mark a section · Double-click: 8 bars · Right-click: menu";
  if (playMark(i).contains(p.x(), p.y())) return "Click: Live from this part";
  if (mixMark(i).contains(p.x(), p.y())) return "This section has a mix of its own · Click: change it";
  if (zone != G::Block) return "Drag: move this edge";
  return "Click: go to its start · Double-click: " + std::string(fS->sectionLooped(i) ? "end the loop" : "loop it") + " · Drag: move it with its music · Alt: a copy · Mod: the label alone · Enter: rename · Right-click: menu";
}

std::string ArrRuler::hintAt(SkPoint p) const {
  const song::Song* S = fS->song();
  if (!S) return {};
  auto x = [&](double beat) { return float((beat - fS->fV.x0) * fS->fV.ppb); };
  if (fS->phLook.actions && fS->phFx.actOpen) {
    const SkRect pill = actionsRect();
    if (pill.contains(p.x(), p.y())) return ph::actionName(ph::actionAt(pill, p));
  }
  if (fS->tool == ArrangeScreen::Tool::Listen) return "Drag: hear the song under the pointer, both ways";
  if (!offRect().isEmpty() && offRect().contains(p.x(), p.y())) return "The playhead is out of sight · Click: show it";
  if (std::fabs(p.x() - x(fS->fBeat)) < 6) return "Playhead · Drag: move it · Alt: off the grid · Rest on it: quick actions · Right-click: its menu";
  if (double a, b; fS->liveSpan(a, b)) return p.y() >= kRowB ? "Click: move the playhead · Right-click: section menu" : "Live: this part goes round · Click: move the playhead · Drag up or down: zoom";
  const LoopSpan L = loopSpan(fS, fS->fV.x0, fS->fV.ppb);
  if (const int k = keptAt(fS, p); k >= 0 && !keptIsLoop(fS, k)) return S->loops[(size_t)k].name + " · Click: loop it · Right-click: rename, make section, remove";
  if (LoopHand::edgeAt(L, p.x())) return "Drag: move this end of the loop · Alt: off the grid";
  if (p.y() < kRowA + 2 && LoopHand::inBand(L, p.x())) return "Loop · Click: on or off · Drag: move it · Mod + click: keep it by name · Right-click: off, then remove";
  if (p.y() >= kRowB) return "Click: move the playhead · Right-click: section menu";
  return "Click: move the playhead · Drag sideways: new loop · Drag up or down: zoom · Double-click: play from here · Right-click: snap";
}

// ---- the note editor

std::string PrCanvas::hintAt(SkPoint p) const {
  const std::string hint = plainHint(p);
  if (fR->screen()->moreTools().empty() || fR->shownAdded() >= 0) return hint;
  return withAdded(hint, [&](uint32_t keys) {
    PianoRoll::Tool t;
    return moreAt(p, keys, 0, t) < 0 ? std::string() : std::string(PianoRoll::toolName(t));
  });
}

std::string PrCanvas::plainHint(SkPoint p) const {
  const bool keys = p.x() < KEYW;
  if (foldCorner().contains(p.x(), p.y())) return "Fold: only the rows that hold notes";
  if (waveBtn().contains(p.x(), p.y())) return "See how the clip sounds, behind or inside its notes";
  if (velBtn().contains(p.x(), p.y())) return "Click: show the lane · Right-click: how it is shown";
  for (const LaneName& n : laneNames())
    if (n.r.contains(p.x(), p.y()))
      return n.key.empty() ? "Every lane and controller" : n.key == fR->laneKey ? "Click: close the lane · Arrow or right-click: how it is shown" : "Click: show this lane · Right-click: how it is shown";
  if (const char o = overAt(p)) return o == 'l' || o == 'r' ? "Drag: zoom" : o == 'c' ? "The whole clip · Drag: move the view · Double-click: see all of it" : "The whole clip · Click: go there · Double-click: see all of it";
  if (const char k = braceAt(p)) return k == 'l' ? "Drag: where the clip starts · Alt: off the grid" : "Drag: where the clip ends and goes round · Alt: off the grid";
  if (p.y() < RUL && !keys) {
    for (const SkRect& r : fPills) if (r.contains(p.x(), p.y())) return "Click: hear the chord · Right-click: change it";
    if (p.y() < RUL0 && part >= 0) return "Click: move the playhead · Shift-click: not this clip any more";
    if (p.y() < RUL0) return "Click: move the playhead";
    if (!fR->slotClip && p.y() < LOOPB) {
      if (loopHotAt(p)) return "Drag: move this end of the loop · Alt: off the grid";
      if (LoopHand::inBand(loopSpanHere(), p.x())) return "Loop · Click: on or off · Drag: move it · Right-click: off, then remove";
    }
    return "Click: move the playhead · Drag sideways: new loop · Double-click: play from here · Right-click: chords";
  }
  if (keys && fR->drums() && p.y() < gridBottom()) return padHint(p);
  if (keys) return p.y() < gridBottom() ? "Click: hear the note · Drag sideways: zoom the rows · Drag up or down: scroll · Shift: select every note of this pitch" : "";
  if (fR->velLane && p.y() >= gridBottom()) {
    if (const int k = lineAt(p); k >= 0) return k == 2 ? "Drag: bend the line" : "Drag: this end of the line";
    if (!fR->noteLane()) return "Drag: draw · Shift: a straight line · Alt: erase";
    return std::string(fR->laneKey == "ch" ? "Drag: how often the notes play" : fR->laneKey == "ps" ? "Drag: how far the notes slide" : fR->laneKey == "pp" ? "Drag: the notes' pressure" : fR->laneKey == "pt" ? "Drag: how high on their pad the notes are played" : "Drag: how hard the notes play") +
           " · Shift: a line across them · Double-click: back to normal";
  }
  if (onCurveDot(p)) return "Drag: the notes get faster or slower · Double-click: as they were";
  if (const int h = handleAt(p)) {
    if (!(h & (HTop | HBottom))) return "Drag: stretch the notes in time · Shift: off the grid";
    if (!(h & (HLeft | HRight))) return "Drag: spread the pitches or bring them together · Shift: off the key";
    return "Drag: stretch in time and pitch · Shift: off the grid and the key";
  }
  using T = PianoRoll::Tool;
  const int hit = noteAt(p);
  if (int n; glideDotAt(p, &n) >= 0) return "Drag: another row, or how long it slides · Shift: between the rows · Off the note, or right-click: remove";
  switch (fR->toolShown()) {
    case T::Slide: return hit < 0 ? "Draw into a note: it slides up or down to its pitch" : "Draw out of the note: it slides there · On to the next note: they join · Shift: between the rows · Double-click: a point";
    case T::Hand: if (hit < 0) return "Drag: move the view · Shift: select notes"; break;
    case T::Erase: return "Click or drag: remove notes";
    case T::Mute: return "Click or drag: mute or unmute notes";
    case T::Slice: return "Drag a line over notes: cut them there · Alt: at the grid";
    case T::Velocity: return "Drag up or down: how hard the note plays · Shift: slide · Alt: draw its pressure";
    case T::Zoom: return "Click: zoom in · Drag: zoom to a box · Alt: zoom out";
    case T::Listen: return "Drag over the notes: hear them";
    default: break;
  }
  if (hit >= 0) {
    const SkRect r = noteRect(fR->notes[hit]);
    if (r.width() > 14 && (p.x() > r.right() - 7 || p.x() < r.left() + 6)) return p.x() > r.right() - 7 ? "Drag: change the note's length, or on to the next note: they join · Alt: off the grid" : "Drag: change the note's length · Alt: off the grid";
    if (hit < (int)fR->sel.size() && fR->sel[(size_t)hit]) return "Drag: move · Wheel: nudge it off the grid · Double-click: a point to slide to · Shift: copy, or the wheel by grid steps · Mod: off the grid · Mod+Alt: velocity · Right-click: delete or menu";
    return "Drag: move · Double-click: a point to slide to · Shift: copy, or add to the selection · Mod: off the grid · Mod+Alt: velocity · Right-click: delete or menu";
  }
  if (fR->toolShown() == T::Paint) return "Drag: paint notes · Alt: off the grid · Mod: select notes";
  if (fR->toolShown() == T::Draw) return "Click: new note, drag to place it · Alt: off the grid · Mod: select notes · Right-drag: select";
  return "Drag: select notes · Double-click: new note · Right-click: menu";
}

// ---- the Mixer

std::string MixerStrip::hintAt(SkPoint p) const {
  const size_t n = fTrack < 0 ? 0 : fP->linkedTo(fTrack).size();
  const std::string of = n ? " of the " + std::to_string(n + 1) + " selected channels · Mod: only this one" : "";
  switch (hit(p).part) {
    case Fader: if (fP->opts.meters) return "Volume" + of + " · Drag up or down · Shift: fine · Double-click: 0 dB";
      if (slim()) return "Volume · Click: show this channel · Drag up or down · Shift: fine · Right-click: menu";
      return "Volume" + of + " · Drag up or down · Shift: fine · Double-click: 0 dB · Right-click: menu";
    case Mute: return "Mute · Drag over other channels: switch them too";
    case Solo: return "Solo · Mod: " + std::string(fP->screen()->soloOne ? "keep the other solos" : "only this one") + " · Drag over other channels: switch them too · Alt: only this one, and back";
    case Pan:
      return "Pan" + of + (trk() && trk()->split ? " · Drag [ or ]: the left or the right channel · Between them, or Alt: both · Shift: fine · Double-click: back · Right-click: menu"
                                                 : " · Drag · Shift: fine · Double-click: centre · Right-click: split stereo pan");
    case Send: return "Send" + of + " · Drag sideways · Right-click: before or after the fader, remove";
    case Grip: return "Strip width · Drag · Double-click: normal";
    case FxSlot: {
      song::Engine& e = fP->engine();
      e.askLatencies();
      const std::string d = e.delayOf(master() ? "@master" : fP->song()->tracks[(size_t)fTrack].id, hit(p).index);
      return "Effect · " + (d.empty() ? d : d + " · ") + "Double-click: open it · Drag: move it · Alt: copy it · Click the dot: on or off · Right-click: menu";
    }
    case Out: return "Output · Click: where the sound goes · Drag: a cable to a group or return · Alt: a send";
    case Impact_: return impactHint();
    case Peak: return "Highest level so far · Click: start again · Shift-click: every channel";
    default: return {};
  }
}

}  // namespace fn::ui
