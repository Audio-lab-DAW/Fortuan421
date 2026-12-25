// Fortuan Native: the playhead's look (Ilja's pick of 23 Dec 2026, 22:11Z). One set of drawing parts for the arrangement's
// ruler and tracks and for the live picture in Settings > Arrange > Playhead, so that the picture shows what the app does.
// Everything here is a few thin shapes drawn in an overlay (View::paintOverlay): nothing under the playhead is painted again
// for it, and nothing here keeps a clock of its own (docs/perf/cpu-rules.md).
#pragma once
#include <string>

#include "core/ui/view.h"

namespace fn::ui::ph {

// what Settings > Arrange > Playhead chooses
struct Look {
  std::string head = "shield";  // the marker in the ruler: shield (clear, the standard), outline, tint, slim, flag, none
  std::string info = "bar";     // what the flag says: bar, time, both, part, tempo, left
  std::string style = "logic";  // the line: logic = a hairline, hair = bold, glow
  SkColor color = 0xffe8eaef;
  float width = 1;
  bool clipColor = true;   // the line takes a light tint of the clip it crosses
  bool contrast = true;    // it turns softly darker on light parts and lighter on dark ones, wherever it would sink in
  bool levels = true;      // a small tick on the line for every track, as long as the track is loud
  bool wash = true;        // a faint veil over what has played since Play
  bool playLook = true;    // quieter while stopped, full while playing
  bool recLook = true;     // red while recording, a red strip in the ruler over what is recorded
  bool loopLook = true;    // the marker in the loop's colour inside the loop, a ghost at the loop's start before the jump back
  bool startMark = true;   // a small mark where Play starts from
  bool countIn = true;     // the count-in's beats over the marker
  bool offscreen = true;   // a pointer at the ruler's edge when the playhead is out of sight
  bool readout = true;     // bar and time over the marker while it is dragged
  bool skim = true;        // a faint line under the pointer in the ruler: where a click would put the playhead
  bool actions = true;     // quick actions beside the marker when the pointer rests on it
  bool streak = true;      // a short streak from the old place to the new one after a jump
};

// the rows of the ruler the marker lives in (ArrRuler::kRowA, kRowB, kH; the picture in Settings has smaller ones)
struct Rows { float a = 16, b = 30, h = 35; };

// the moment
struct Now {
  float play = 0;        // 0 stopped .. 1 playing (eased)
  bool rec = false;      // a take is running
  bool loop = false;     // inside the loop, and the loop is on
  float grab = 0;        // the pointer is on the marker, 0..1
  bool held = false;     // it is being dragged
  float alpha = 1;       // the whole marker (the loop's ghost fades in)
  bool hollow = false;   // rim only (the ghost)
  std::string flag;      // the flag's text
};

constexpr SkColor kRec = 0xffff5a5a, kOnBar = 0xffecc95c;  // it stands on a bar line
constexpr float kActW = 86, kActH = 17;  // the quick actions' pill: four icons
constexpr int kActs = 4;                 // split, song part, loop start, loop end

SkColor baseColor(const Theme& th, const Look& l);                 // a look of another DAW brings its own
SkColor lineColor(const Theme& th, const Look& l, const Now& n);   // red while recording
SkColor headColor(const Theme& th, const Look& l, const Now& n);   // and the loop's colour inside the loop
float lineAlpha(const Look& l, const Now& n);                      // quieter while stopped
float lineTop(const Look& l, const Rows& r);                       // where the line begins in the ruler
bool hasHead(const Look& l);

// the line, sharp on whole device pixels; dashed while the count-in runs
void line(SkCanvas* c, const View* v, const Look& l, SkColor col, float px, float top, float bottom, bool dashed = false);
// one piece of it over a clip, in a light tint of the clip's colour
void clipPiece(SkCanvas* c, const View* v, const Look& l, SkColor clip, float alpha, float px, float top, float bottom);
// where the line in `col` would sink into what is under it, it turns softly into a dark shade of a light ground or a light
// one of a dark ground. Only in an overlay; `strength` 0..1. Elsewhere (the picture in Settings) seenOn() says the colour
void keepSeen(SkCanvas* c, View* v, const Look& l, SkColor col, float strength, float px, float top, float bottom);
SkColor seenOn(SkColor col, SkColor ground, float strength);
float seenShare(const Look& l, const Now& n);  // the strength to give both: less while recording (red stays red)
SkColor clipTint(SkColor clip);  // the tint clipPiece draws
// a track's level on the line
void levelTick(SkCanvas* c, SkColor clip, float px, float cy, float level);
// the marker; viewW = the ruler's width (the flag turns to the left side at the right end)
void head(SkCanvas* c, const Ctx& x, const Look& l, const Now& n, const Rows& r, float px, float viewW);
float flagWidth(const Ctx& x, const std::string& text);

void wash(SkCanvas* c, const Theme& th, float x0, float x1, float top, float bottom, float amount);
void startMark(SkCanvas* c, const View* v, SkColor col, SkColor ground, const Rows& r, float px);  // ground = the ruler's colour
void recStrip(SkCanvas* c, const Rows& r, float x0, float x1);
// the loop's ghost in the tracks: a dotted line where the playhead comes back to
void ghostLine(SkCanvas* c, const View* v, float px, float top, float bottom, float amount);
// bar and time while dragging; onBar = it stands on a bar line
void readout(SkCanvas* c, const Ctx& x, SkColor col, const Rows& r, float px, float viewW, const std::string& text, bool onBar);
// the count-in: `beats` dots, the first `at + 1` lit
void countIn(SkCanvas* c, const Ctx& x, SkColor col, const Rows& r, float px, float viewW, int beats, int at);
// the pointer at the ruler's edge: its place (for the click) and its drawing
SkRect offRect(const Ctx& x, const Rows& r, bool left, float viewW, const std::string& text);
void offPointer(SkCanvas* c, const Ctx& x, SkColor col, const SkRect& at, bool left, const std::string& text, bool hot);
// the quick actions: the pill's place beside the marker, and its drawing (amount 0..1 slides it out, hot = the icon under the pointer)
SkRect actionsRect(const Rows& r, float px, float viewW);
int actionAt(const SkRect& pill, SkPoint p);  // -1 = none
void actions(SkCanvas* c, const Theme& th, const SkRect& pill, float px, float amount, int hot);
const char* actionName(int i);
void actionIcon(SkCanvas* c, int i, SkPoint mid, SkColor ink);
// after a jump: a streak along the ruler's lower edge and a ring round the marker; in the tracks the old line fades
void streak(SkCanvas* c, SkColor col, const Rows& r, float fromX, float toX, float amount);
void streakLine(SkCanvas* c, const View* v, SkColor col, float px, float top, float bottom, float amount);
// where a click would put the playhead: a faint line, and its bar in the ruler
void skimLine(SkCanvas* c, const View* v, const Theme& th, float px, float top, float bottom, bool ruler, bool onBar);
void skimText(SkCanvas* c, const Ctx& x, const Rows& r, float px, float viewW, const std::string& text, bool onBar);

// "5.3", "0:12.4"
std::string barText(int bar, int beat);
std::string timeText(double sec, bool tenths = true);

}  // namespace fn::ui::ph
