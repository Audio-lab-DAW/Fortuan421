// Fortuan Native: Tips, the list (see stage.h). One entry per function: its words, its keys, and what the hand does on the
// demo song. A new function gets its tip here, in the same change that adds it; tests/tips_test.cpp plays every one of them and
// asks its proof.
#include <algorithm>
#include <cmath>

#include "mixer/mixer.h"
#include "pianoroll/piano_roll.h"
#include "song/song.h"
#include "tips/demo_song.h"
#include "tips/stage.h"

namespace fn::tips {
namespace {

SkPoint inWin(const ui::View* v, float x, float y) { const SkRect w = v->winRect(); const float k = v->winScale(); return {w.left() + x * k, w.top() + y * k}; }

// a place in clip `ci` of a track: fx, fy = 0 .. 1 of it, dx, dy = points beside that
At clip(int t, int ci, float fx, float fy, float dx = 0, float dy = 0) {
  return [=](Screen& A) {
    if (ci >= (int)A.song()->tracks[(size_t)t].clips.size()) return A.window()->pointerPos();
    const SkRect r = A.timeline()->clipRect(t, ci); 
    return inWin(A.timeline(), r.left() + r.width() * fx + dx, r.top() + r.height() * fy + dy);
  };
}
// from where the hand is now: so far in beats and tracks
At by(double beats, float rows) {
  return [=](Screen& A) { const SkPoint p = A.window()->pointerPos(); return SkPoint{p.x() + float(beats * A.view().ppb), p.y() + rows * A.rowHeight(0)}; };
}
At moved(float dx, float dy) { return [=](Screen& A) { const SkPoint p = A.window()->pointerPos(); return SkPoint{p.x() + dx, p.y() + dy}; }; }
At button(int t, int b) { return [=](Screen& A) { const SkRect r = A.headers()->buttonRect(t, b); return inWin(A.headers(), r.centerX(), r.centerY()); }; }
At volume(int t, float f) { return [=](Screen& A) { const SkRect r = A.headers()->volRect(t); return inWin(A.headers(), r.left() + r.width() * f, r.centerY()); }; }
At header(int t) { return [=](Screen& A) { return inWin(A.headers(), 70, A.rowTop(t) - A.view().y0 + 14); }; }

At strip(int t, SkRect (ui::MixerStrip::*part)() const) {
  return [=](Screen& A) { const ui::MixerStrip* m = A.mixer()->strips()[(size_t)t]; const SkRect r = (m->*part)(); return inWin(m, r.centerX(), r.centerY()); };
}

const song::Clip& clipOf(Screen& A, int t, int ci) { return A.song()->tracks[(size_t)t].clips[(size_t)ci]; }
size_t clips(Screen& A, int t) { return A.song()->tracks[(size_t)t].clips.size(); }
bool is(double a, double b) { return std::fabs(a - b) < 1e-3; }
void pick(Screen& A, std::vector<std::pair<int, int>> v) {
  std::vector<std::string> ids;
  for (auto [t, c] : v) ids.push_back(clipOf(A, t, c).id);
  A.select(ids, false);
}

const SkSize kWide{820, 480}, kMid{680, 400}, kSmall{560, 330};
constexpr uint32_t P = kPrimary;
#if defined(__APPLE__)
constexpr Key kDelete = Key::Backspace;  // the key that says delete on a Mac
#else
constexpr Key kDelete = Key::Delete;
#endif

}  // namespace

const std::vector<Tip>& all() {
  static const std::vector<Tip> T = {
      // ---- clips
      {"clip.copy", "Clips", "Copy a clip by dragging it", "Hold Shift and drag a clip: the first one stays, a copy goes along.",
       {{kShift}, {0, Key::Unknown, "drag a clip"}}, kMid, [](Screen& A) { A.view().ppb = 12; },
       [](Act& a) { a.to(clip(kGuitar, 0, 0.4f, 0.6f)).hold(kShift).drag(by(16, 0)).hold(0); },
       [](Screen& A) { return clips(A, kGuitar) == 3; }},
      {"clip.linked", "Clips", "Make a linked copy", "A linked copy follows the first clip: change the notes in one and all of them change.",
       {{kShift}, {P}, {0, Key::Unknown, "drag a clip"}}, kMid, [](Screen& A) { A.view().ppb = 12; },
       [](Act& a) { a.to(clip(kBass, 0, 0.4f, 0.6f)).hold(kShift | P).drag(by(24, 0)).hold(0); },
       [](Screen& A) { return clips(A, kBass) == 3; }},
      {"clip.repeat", "Clips", "Repeat a clip", "Drag the upper half of a clip's edge: it plays again and again, as far as you pull.",
       {{0, Key::Unknown, "drag the upper half of an edge"}}, kMid, [](Screen& A) { A.view().ppb = 12; },
       [](Act& a) { a.to(clip(kBass, 1, 1, 0.25f, -3)).drag(by(12, 0), 1.8); },
       [](Screen& A) { return !A.song()->undoLabel().empty() && A.song()->history().undoSteps().size() > demoSteps(); }},
      {"clip.stretch", "Clips", "Stretch a clip", "Hold Shift and drag an edge: everything in the clip gets slower or faster with it, sound and notes.",
       {{kShift}, {0, Key::Unknown, "drag an edge"}}, kMid, {},
       [](Act& a) { a.to(clip(kGuitar, 1, 1, 0.75f, -3)).hold(kShift).drag(by(8, 0), 1.8).hold(0); },
       [](Screen& A) { return is(clipOf(A, kGuitar, 1).len, 16); }},
      {"clip.slip", "Clips", "Slip what is in a clip", "The clip stays where it is, and the sound or the notes in it move left or right.",
       {{kShift}, {kAlt}, {0, Key::Unknown, "drag on a clip"}}, kMid, {},
       [](Act& a) { a.to(clip(kBass, 0, 0.6f, 0.6f)).hold(kShift | kAlt).drag(by(-3, 0), 1.8).hold(0); },
       [](Screen& A) { return is(clipOf(A, kBass, 0).start, 0) && A.song()->history().undoSteps().size() > demoSteps(); }},
      {"clip.cut", "Clips", "Cut with one click", "Hold {Alt} and click on a clip: it is cut there, without the scissors.",
       {{kAlt}, {0, Key::Unknown, "click on a clip"}}, kMid, {},
       [](Act& a) { a.to(clip(kVocal, 0, 0.5f, 0.6f)).hold(kAlt).down().up().wait(0.3).hold(0); },
       [](Screen& A) { return clips(A, kVocal) == 3; }},
      {"clip.join", "Clips", "Join clips and fill the gaps", "Clips with room between them become one clip, with empty space or silence where there was nothing.",
       {{P}, {0, Key::J}}, kMid, {},
       [](Act& a) {
         a.click(clip(kBass, 0, 0.4f, 0.6f)).hold(P).click(clip(kBass, 1, 0.4f, 0.6f)).hold(0).wait(0.3)
             .key(Key::J, P, [](Screen& A) { A.glueSelection(); });
       },
       [](Screen& A) { return clips(A, kBass) == 1; }, "clip.glue"},
      {"clip.fade", "Clips", "Fade a clip in or out", "Drag its upper corner inwards. The dot on the curve bends the fade.",
       {{0, Key::Unknown, "drag an upper corner"}}, kSmall, [](Screen& A) { A.setTrackScale(1.4f); },
       [](Act& a) { a.to(clip(kVocal, 0, 0.5f, 0.4f)).to(clip(kVocal, 0, 0, 0, 10, 7)).drag(moved(70, 0), 1.4).wait(0.3).to(clip(kVocal, 0, 1, 0, -10, 7)).drag(moved(-50, 0), 1.2); },
       [](Screen& A) { return clipOf(A, kVocal, 0).fi > 0.5 && clipOf(A, kVocal, 0).fo > 0.5; }},
      // ---- tracks
      {"track.swipe", "Tracks", "Swipe over Mute, Solo or record", "Press one and drag over the other tracks: they all switch the same way, in one undo step.",
       {{0, Key::Unknown, "drag down over the buttons"}}, kMid, {},
       [](Act& a) { a.to(button(1, 0)).drag(button(3, 0), 1.4); },
       [](Screen& A) { auto& t = A.song()->tracks; return !t[0].mute && t[1].mute && t[2].mute && t[3].mute; }},
      {"track.soloOnly", "Tracks", "Solo only this track, and back", "Every other solo goes off. The same click again brings them back.",
       {{kAlt}, {0, Key::Unknown, "click Solo"}}, kMid, [](Screen& A) { for (int t : {kDrums, kBass}) A.toggleTrack(t, "solo"); },
       [](Act& a) { a.to(button(kVocal, 1)).hold(kAlt).down().up().wait(1.4).down().up().wait(0.6).down().up().hold(0); },
       [](Screen& A) { auto& t = A.song()->tracks; return t[kVocal].solo && !t[kDrums].solo && !t[kBass].solo; }, "track.soloOnly"},
      {"track.together", "Tracks", "Volume and pan of several tracks", "Select tracks, then move the volume or pan of one: the others go along and keep their distance.",
       {{kShift}, {0, Key::Unknown, "click tracks, then drag one volume"}}, kMid, {},
       [](Act& a) { a.click(header(1)).hold(kShift).click(header(3)).hold(0).to(volume(2, 0.75f)).drag(volume(2, 0.35f), 1.6); },
       [](Screen& A) { auto& t = A.song()->tracks; return t[1].vol < 0.7 && t[2].vol < 0.7 && t[3].vol < 0.7 && t[0].vol > 0.7; }},
      // ---- Mixer
      {"mixer.swipe", "Mixer", "Swipe over channels", "Press Mute, Solo or record on one channel and drag sideways over the others.",
       {{0, Key::Unknown, "drag sideways over the buttons"}}, kWide, [](Screen& A) { A.toggleMixer(); },
       [](Act& a) { a.to(strip(0, &ui::MixerStrip::muteRect)).drag(strip(2, &ui::MixerStrip::muteRect), 1.4); },
       [](Screen& A) { auto& t = A.song()->tracks; return t[0].mute && t[1].mute && t[2].mute && !t[3].mute; }},
      // ---- time
      {"time.range", "Time", "Select time over several tracks", "Hold {Mod} and drag with the right button. Copy, cut, mute and delete then work on just that part.",
       {{P}, {0, Key::Unknown, "drag with the right button"}}, kMid, {},
       [](Act& a) { a.to(clip(kDrums, 0, 0.5f, 0.6f)).hold(P).drag(clip(kGuitar, 0, 0.75f, 0.5f), 1.5, 1).hold(0).wait(0.5).key(kDelete, 0, [](Screen& A) { A.rangeDelete(); }); },
       [](Screen& A) { return clips(A, kDrums) >= 3 && clipOf(A, kDrums, 0).len < 7; }},
      {"time.cutAll", "Time", "Cut several tracks at once", "Take the scissors and drag straight down: every clip on the line is cut.",
       {{0, Key::Num5}, {0, Key::Unknown, "drag down over the tracks"}}, kMid, {},
       [](Act& a) { a.key(Key::Num5, 0, [](Screen& A) { A.setTool(Screen::Tool::Scissors); }).to(clip(kDrums, 1, 0.5f, 0.3f)).drag(clip(kGuitar, 0, 0.5f, 0.8f), 1.4); },
       [](Screen& A) { return clips(A, kDrums) == 4 && clips(A, kGuitar) == 3; }},
      {"time.loop", "Time", "Loop what is selected", "Pick a clip or a stretch of time: one key puts the loop around it.",
       {{P}, {0, Key::L}}, kMid, {},
       [](Act& a) { a.click(clip(kGuitar, 0, 0.5f, 0.6f)).wait(0.3).key(Key::L, P, [](Screen& A) { const song::Clip& c = clipOf(A, kGuitar, 0); A.loopRange(c.start, c.start + c.len); }); },
       [](Screen& A) { const song::Song* s = A.song(); return s->loopOn && is(s->loopA, 8) && is(s->loopB, 16); }, "loop.selection"},
  };
  return T;
}

}  // namespace fn::tips
