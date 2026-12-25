// Fortuan Native: automation by hand, as in the web app (tasks TLA, PNP, UV H16, EVM, EVS of the old page).
// Everything the pointer does on an automation lane, and how a lane is drawn:
//   - freehand pencil on empty lane space (a few bent lines already while drawing), a click adds one dot
//   - dots: drag, Shift-click adds to the selection, right-click removes, Shift/Cmd-right-click selects, a right-drag box selects, Delete removes, Shift-drag
//     copies, arrow keys nudge, Ctrl/Cmd while dragging = no snap
//   - lines: the diamond in the middle bends, Alt-drag moves the line, right-click = shapes with a preview on hover
//   - Ctrl/Cmd+Alt-drag on a dot gives it a random range; a time range on one lane has a box to scale, tilt and stretch the curve
//     (lane_box.cpp)
//   - a whole parameter lane goes up and down with its trim: the fader in its header, the faint trim line, the grip at the playhead
//     (lane_trim.cpp)
//   - a clip envelope has a trim handle (Shift stretches it), only the selected dots when there are some
//   - clip envelopes are blocks (song/env_layers.h): the name bar moves them (Alt copies, Ctrl/Cmd slides the line inside), the tabs
//     at the ends of a selected one resize it (Alt stretches), several can be selected, moved, merged, bypassed, deleted
// While something is held only the typed copy of the song changes and only its lanes redraw; the song gets one undo step on
// release. No timer; the engine hears a held line at most 20 times a second while the song plays.
#pragma once
#include <algorithm>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "arrange/arrange.h"
#include "arrange/lane_box.h"
#include "song/auto_colours.h"

namespace fn::song { struct RangeShape; }
namespace fn::ui {

class LaneHand {
 public:
  LaneHand(ArrangeScreen* s, ArrTimeline* t) : fS(s), fT(t) {}

  // no lanes open: the track's automation as hairlines over its clips. foldTrack once per track, then each clip
  void foldTrack(int track);
  static float foldY(const SkRect& body, double v);  // where a folded line stands in a clip's body
  SkColor colour(const std::string& track, const std::string& key);  // the automation's own colour (lane key: "p:<id>", "vol", ...)
  const std::vector<std::string>& idsOf(const std::string& track);   // the track's parameter lanes with dots, in colour order
  // which: 0 = all lines, 1 = all but the one under the pointer, 2 = only that one (bright, the others are faint while there is one)
  void drawFolded(SkCanvas* c, int track, int clip, const SkRect& body, int which = 0);
  bool nearFolded(SkPoint p, const ArrHit& h);  // the folded line under the pointer; true = it changed (the track's row was invalidated)
  const std::string& nearKey() const { return fNearKey; }
  void draw(SkCanvas* c, const Ctx& x, int track, int lane, float y, float h, double b0, double b1);
  void drawOver(SkCanvas* c, const Ctx& x);   // the envelope in the hand, the selection box
  // true = the event was for a lane. pan: set when a press on a lane's empty background should move the view
  bool pointer(const PointerEvent& e, SkPoint p, const ArrHit& h, bool* pan);
  bool active() const { return fG != G::None; }
  bool upDown() const { return fG == G::Bend || fG == G::BendKey || fG == G::Seg || fG == G::Trim || fG == G::Random || fG == G::Lift || fG == G::TrimDot; }
  void hover(SkPoint p, const ArrHit& h);
  bool key(const KeyEvent& e);

  bool any() const { return !dots().empty() || !fEnv.empty(); }
  bool deleteSelected();
  bool copyDots();
  bool pasteDots(double beat);
  bool hasClipboard() const { return !fClip.empty(); }
  void dropClipboard() { fClip.clear(); }
  void clearSelection();

  // the value area of a lane: clip envelopes keep theirs under the 10 pt name bar
  static constexpr float kBar = 10;
  static float inset(bool param) { return param ? 0 : kBar + 1; }
  static float yOf(double v, float top, float h, bool param) { const float d = inset(param); return top + d + 4 + float(1 - v) * (h - d - 8); }
  static double vOf(float y, float top, float h, bool param) {
    const float d = inset(param);
    return std::clamp(1.0 - (y - top - d - 4) / std::max(1.f, h - d - 8), 0.0, 1.0);
  }

  // one line of automation: a parameter lane, or one layer of a clip envelope
  struct Line {
    std::string track, key, clip, layer;  // clip and layer "" = a parameter lane; layer "" with a clip = a new envelope there
    double s = 0, e = 0;                  // where a new envelope goes (clip beats; e <= s = the whole clip)
    bool param() const { return clip.empty(); }
    bool ok() const { return !track.empty(); }
    std::string id() const { return track + "|" + key + "|" + clip + "|" + layer; }
    bool operator==(const Line& o) const { return id() == o.id(); }
  };
  struct EnvSel {
    std::string track, key, clip, layer;
    bool operator<(const EnvSel& o) const { return std::tie(track, key, clip, layer) < std::tie(o.track, o.key, o.clip, o.layer); }
  };
  const std::set<EnvSel>& envs() const { return fEnv; }
  const Line& dotLine() const { return fSelLine; }
  bool onDot(SkPoint p, const ArrHit& h) const;  // a dot of a lane is under the pointer
  std::vector<int> dots() const;              // the selected dots of dotLine(), as places in its list
  const std::vector<song::Pt>* points(const Line& l) const;     // all its dots (clip beats for an envelope)
  bool merge();
  void bypass(const std::set<EnvSel>& which);
  bool handleAt(int track, int lane, SkPoint* at) const;  // where the trim handle of the hovered line is (false = none shown)

  // the piece of a curve in a time range on one lane (lane_box.cpp); its handles are arrange/range_box.h
  bool boxSpan(SkRect& r, float& unit, double& lo, double& hi) const;  // the box around it, the points from 0 to 100 %, its values
  SkRect pickBox() const { return fBox; }       // the box around dots or envelopes while it is drawn
  SkRect boxRect() const;                       // in the timeline; empty = there is none
  bool boxSelected();                           // the range from the first to the last selected dot
  bool envLane() const;                         // it is on a clip envelope: that one is written here
  bool envOpen();
  void envRoom(double& lo, double& hi) const;   // song beats: how far the piece can reach
  void envSpan(double& lo, double& hi) const;   // its values when it was opened
  void envPut(const song::RangeShape& s);
  void envDone(const char* label, bool keep);
  void drawTip(SkCanvas* c, const Ctx& x);
  // the selected dots' random range, 0 = off
  bool randomDots(double r);
  std::vector<MenuItem> randomItems();

  // the trim of a whole lane (lane_trim.cpp): the fader in its header, the trim line, the grip at the playhead
  std::string trimPid(int track, int lane) const;               // the knob of a lane that can be trimmed (one with a line on it), else ""
  const song::AutoTrim& trimAt(const std::string& pid) const;   // as it is now, also while it is held
  bool trimHold(int track, int lane);
  void trimTo(double level);                                    // the fader, dB for a volume, else parts of the travel
  void trimDrop(const char* label);                             // let go: one undo step
  bool trimSet(int track, int lane, double level);              // all of it at once
  bool trimStraight(int track, int lane);                       // the trim line's dots away
  const std::string& trimHeld() const { return fTrimPid; }
  struct TrimHit { enum W { None, Trail, Dot, Playhead } what = None; int dot = -1; };
  TrimHit trimHit(int track, int lane, SkPoint p) const;
  std::string trimHint(int track, int lane, SkPoint p) const;
  float trimY(double by, const std::string& pid, float y, float h) const;
  bool gripShown() const { return fG == G::Lift || fTrimHot.what == TrimHit::Playhead; }
  void drawGrip(SkCanvas* c, const Ctx& x, int track, int lane, float px, float cy, float y, float h);

 private:
  enum class G { None, Paint, Dots, Bend, BendKey, Seg, Trim, Right, Box, Env, Edge, Random, Lift, TrimDot, TrimWait };
  // where a lane is now
  struct Place { int track = -1, lane = -1; float top = 0, h = 0; bool param = true; const song::Lane* L = nullptr; };
  Place place(const std::string& track, const std::string& key) const;
  Place place(int track, int lane) const;
  Line lineAt(const Place& P, double beat, bool make) const;    // the line under a beat (make: a new envelope where a clip shows none)
  double origin(const Line& l) const;                           // the song beat of its beat 0
  void range(const Line& l, double& lo, double& hi) const;      // where its dots show (its own beats)
  void put(Line& l, std::vector<song::Pt> pts);                 // into the typed copy only
  void commit(const Line& l, const char* label);                // the typed copy into the song: one undo step
  void commitEnv(const std::string& key, const std::set<std::string>& clips, const char* label);
  void touch(const std::string& track, const std::string& key); // its lane redraws (and the engine hears it, now and then)
  float xOf(double b) const;
  double beatAt(float x) const;
  int dotAt(const Line& l, const Place& P, SkPoint p, float r) const;
  int segAt(const Line& l, const Place& P, SkPoint p, float isNear) const;       // the line between two dots under the pointer
  int bendAt(const Line& l, const Place& P, SkPoint p) const;                  // its diamond
  const song::EnvPiece* pieceAt(const Place& P, double beat, int* idx = nullptr) const;
  song::EnvLayer* layer(const std::string& track, const std::string& key, const std::string& clip, const std::string& id) const;
  song::Clip* clip(const std::string& id, int* track = nullptr) const;
  SkRect handleRect(const Line& l, const Place& P) const;
  float dotR() const;
  float dotA() const;
  void select(const Line& l, std::vector<int> idx);
  void press(const PointerEvent& e, SkPoint p, const Place& P, const Line& l, bool* pan);
  void rightClick(const PointerEvent& e, SkPoint p);
  void drag(const PointerEvent& e, SkPoint p);
  void release(const PointerEvent& e, SkPoint p);
  void paintTo(double b, double v);
  struct Fold { const std::vector<song::Pt>* p; SkColor col; std::string key; };
  std::vector<Fold> fFold;  // foldTrack: the track's lines over its clips
  std::string fNearTrack, fNearKey;  // the folded line under the pointer (track id, lane key)
  bool fFoldOn = false;
  song::AutoColours fCols;
  std::map<std::string, std::vector<std::string>> fIds;  // track -> idsOf, for one state of the song
  const song::Song* fColSong = nullptr;
  uint64_t fColAt = ~0ull;

  void envDrag(const PointerEvent& e, SkPoint p);
  void envDrop(const PointerEvent& e);
  void shapeMenu(const Line& l, const Place& P, int seg, SkPoint at);
  void envMenu(const EnvSel& s, const Place& P, SkPoint at);
  void envsMenu(SkPoint at);
  void editEnv(const EnvSel& s, const char* label, const std::function<void(song::Clip&, song::EnvLayer&)>& f);
  void boxSelect();
  bool boxAt(Line& l, Place& P, double& a, double& z) const;
  bool trimPress(const PointerEvent& e, SkPoint p, const Place& P, const Line& l);
  bool trimStart(SkPoint p);
  PointerEvent fWaitE;  // a press on the trim line that is not a pull yet
  Line fWaitL;
  bool fNoTrim = false;
  void trimDrag(const PointerEvent& e, SkPoint p);
  void trimHover(SkPoint p, const ArrHit& h);
  void trimPut();
  int trimAdd(double beat);
  void trimDelete(int dot);
  void drawTrim(SkCanvas* c, const Ctx& x, int track, int lane, float y, float h);
  void trimSay(SkCanvas* c, const Ctx& x, const std::string& t, float px, float cy, float y, float h) const;
  void randomPress(int dot);
  void randomDrag(SkPoint p);
  // a parameter lane's dots as this pass plays them, and the bars from their lowest to their highest value
  std::vector<song::Pt> shown(const std::vector<song::Pt>& p, const std::string& key) const;
  void randomBars(SkCanvas* c, const std::vector<song::Pt>& p, double o, double a, double b, SkColor col, float y, float h, bool param) const;
  void snapshot(const std::string& key);   // the lane's layers in every clip, to start each drag step from
  void restore();

  ArrangeScreen* fS;
  ArrTimeline* fT;
  G fG = G::None;
  Line fLine, fHover;
  std::string fPT, fPK;        // the pressed lane: track id and key
  SkPoint fP0{0, 0}, fPN{0, 0};
  bool fMoved = false, fCopy = false, fToggle = false;
  int fIdx = -1;
  double fOrg = 0;
  std::vector<song::Pt> fPts0;
  double fLastB = 0, fLastV = 0, fLo = 0, fHi = 0;   // the pencil's last place and the stretch it drew
  std::vector<song::Pt> fRaw;  // the hand's trail in this stroke
  double fAnchor = 0;          // where the line being drawn starts
  int fDir = 0;                // 1 = to the right, -1 = to the left
  std::string fTip;
  // dots
  Line fSelLine;
  std::vector<int> fSel;
  std::vector<std::pair<double, double>> fSelAt;     // where they were: a list changed by something else drops the selection
  std::vector<song::Pt> fClip;
  // trims pushed flat against 0 or 100 % come back: the heights before the first drag (the page's record)
  struct Trim { std::vector<double> o, b; double m = 0, k = 1, d = 0; };
  std::map<std::string, Trim> fTrims;
  Trim fTr, fTr0;
  std::vector<int> fTrIdx;
  SkRect fHandle0 = SkRect::MakeEmpty();
  // envelopes
  std::set<EnvSel> fEnv;
  EnvSel fHeld;
  std::map<std::string, std::vector<song::EnvLayer>> fSnap;  // clip id + "|" + key -> its layers at the press
  song::EnvLayer fHeldL;
  double fHs = 0, fHe = 0;     // the held window (song beats)
  bool fWas = false, fRightEdge = false;
  struct Land { bool on = false; std::string clip; double s = 0, e = 0, shift = 0; int track = -1; SkRect r = SkRect::MakeEmpty(); } fLand;
  SkRect fBox = SkRect::MakeEmpty();
  bool fBoxEnv = false;
  double fEnvA = 0, fEnvZ = 0;  // the piece envOpen() took
  std::set<EnvSel> fEnv0;
  double fSent = 0;
  // the trim in the hand, and what of a trim lies under the pointer
  song::AutoTrim fTrim, fTrim0;
  std::string fTrimPid, fTrimTrack, fTrimHotPid;
  TrimHit fTrimHot;
  SkPoint fTrimP{0, 0};
  int fTrimIdx = -1;
  bool fTrimMoved = false;
  double fTrimV0 = 0;
  float fTrimSpan = 1;
};

}  // namespace fn::ui
