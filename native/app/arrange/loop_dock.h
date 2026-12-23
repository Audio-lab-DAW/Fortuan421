// Fortuan Native: the space outside the song in the arrangement, as in the old app (its tasks ODK and DKF).
//
//   Loop dock   left of the song start: the launcher's clips (Song::ses, the slots the Clips view shows), drawn from the
//               dock's start line at their real length, stacked when a track has several. A click starts and stops one.
//   Clip dock   above the first track, left of the song start: parked copies of clips (Song::shelf). A click listens.
//   Grids       right of the song end and in the loop dock (Settings > Arrange).
//
// Not a view: the timeline and the ruler own the pixels and ask this class to draw and to take presses, so there is one
// scroll, one frame and one set of dirty rectangles. The lines over playing loops are the timeline's overlay (task SPB).
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/view.h"
#include "song/song.h"

namespace fn::ui {

class ArrangeScreen;
class ArrTimeline;

class LoopDock {
 public:
  LoopDock(ArrangeScreen* s, ArrTimeline* t) : fS(s), fT(t) {}

  // ---- geometry (the timeline's own points)
  static constexpr int kShelfBars = 8, kLoopBars = 16;     // longer clips fold: drawn this long, with a pleated end
  int bars() const { return fBars; }                       // the dock's length: 8, doubled until the longest loop fits
  double start() const;                                    // the start line (a negative beat)
  // what lies left of the song start: the loops, or the current Live page at its own zoom (the old app showed the page)
  bool page = true;
  void showPage(bool on);
  double pageBeatAt(float x) const;                        // the snapped beat of the page at timeline x, -1 = not over it
  double pageBeats() const;
  double pageZoom() const;                                 // points per beat: the whole page is readable, at least the song's zoom
  float pageX(double beat) const { return xOf(0) - float((pageBeats() + 4 - beat) * pageZoom()); }
  struct PageClip { int track; const song::Clip* clip; SkRect r; };
  std::vector<PageClip> pageClips() const;
  double openBeat() const;                                 // the view's left edge that shows the dock and its two buttons
  double minBeat() const;                                  // how far left the view scrolls
  float topRoom() const;                                   // how far above the first track it scrolls
  struct Loop { SkRect r; int track; std::string scene; float eh = 0; };  // eh: height of one envelope strip under it, 0 = none shown
  // tracks with more clips than fit into their row show the playing one, the docked ones and the first others; `more` gets
  // how many are left out (track -> count)
  std::vector<Loop> loops(std::vector<std::pair<int, int>>* more = nullptr) const;  // on screen or not
  SkRect moreRect(int track) const;                        // the "+5" left of the start line; a click opens the Clips view
  // the looping envelopes of a docked loop: a strip each under it, as long as the envelope's own length
  struct Strip { SkRect r; int track; std::string scene, key; double len; };
  std::vector<Strip> strips() const;
  SkPoint stripAt(const Strip& s, double beat, double v) const { return {s.r.left() + float(beat * s.r.width() / s.len), s.r.top() + 2 + float(1 - v) * (s.r.height() - 4)}; }
  SkRect loopRect(const std::string& track, const std::string& scene) const;  // empty = none
  SkRect notchRect(int track) const;                       // the hand-back notch on the line at the song start
  bool notchLit(int track) const;                          // the track plays launched clips instead of the song
  SkRect cardRect(int i) const;                            // a parked clip
  SkRect menuButton() const;                               // in the ruler: the loop button and the record dot
  SkRect recordDot() const;
  static double drawnLen(const song::Clip& c, int maxBars) { return c.len > maxBars * 4 + 1e-6 ? maxBars * 4 : c.len; }
  static bool folded(const song::Clip& c, int maxBars) { return c.len > maxBars * 4 + 1e-6; }

  // ---- the grids: one style each side
  struct Style { const char *id, *name; };
  static const std::vector<Style>& rightStyles();          // after the song end
  static const std::vector<Style>& dockStyles();
  std::string gridR = "fade", gridL = "ladder";

  // ---- the timeline's calls
  void dataChanged();
  void paintGrid(SkCanvas* c, const Ctx& x);               // under the clips, all three stretches
  void paint(SkCanvas* c, const Ctx& x);                   // loops, notches, parked clips
  void paintOver(SkCanvas* c, const Ctx& x);               // what is being dragged
  void paintOverlay(SkCanvas* c) const;                    // the lines over what plays
  void paintRuler(SkCanvas* c, const Ctx& x);
  bool pointer(const PointerEvent& e, SkPoint p);          // true = taken
  bool rulerPointer(const PointerEvent& e, SkPoint p);
  void present();                                          // a line moved on by a pixel: presents the overlay only
  bool linesMove() const;                                  // loops play in the dock: lines of their own move
  bool tick(double now);                                   // the parked clip being listened to; true while it sounds
  bool busy() const { return fG != G::None; }

  // ---- a song clip dragged out of the song
  enum class Zone { None, Shelf, Dock };
  Zone zone() const { return fZone; }
  bool drag(const std::string& clipId, SkPoint p, double grabBeat);  // true = it is over a dock now, the clip stays home
  bool drop(const std::string& clipId, SkPoint p, bool copy);        // true = taken
  void dragEnd();

  // ---- a launcher clip dragged in from a floating window (the small Push); p in timeline points, over = nothing covers it
  void carrySlot(int track, const std::string& scene, SkPoint p, bool over);
  void dropSlot(SkPoint p, bool over);

  void menu(SkPoint at);
  void listen(const std::string& parkedId);                // again = stop
  const std::string& listening() const { return fHear.id; }
  void stopListening();

 private:
  enum class G { None, Env, Page, Loop, Card, Hold, Pan, Eat };
  float xOf(double beat) const;
  double beatAt(float x) const;
  double bar() const;                                      // the length of a bar at the song start
  bool open() const;                                       // its button is on; else the space before the song is empty
  float cardHeight() const;
  float shelfEnd() const;                                  // the clip dock lies above this: the top of the song's space
  float firstTop() const;                                  // the first track's top edge
  void grid(SkCanvas* c, const std::string& style, float xa, float xb, float ya, float yb, double origin);
  std::vector<std::pair<float, float>> rows(float ya, float yb) const;  // visible track rows (top, height)
  void look(SkCanvas* c, const Ctx& x, const song::Clip& k, SkColor col, const SkRect& r, bool fold, bool grey = false, double ppb = 0);  // ppb 0 = the song's zoom
  void paintPageUnder(SkCanvas* c, const Ctx& x, float ya, float yb);
  void paintPageClips(SkCanvas* c, const Ctx& x);
  void pageMenu(const std::string& clipId, SkPoint at);
  void paintLoops(SkCanvas* c, const Ctx& x);
  void paintShelf(SkCanvas* c, const Ctx& x);
  int hitLoop(SkPoint p, const std::vector<Loop>& L) const;
  int hitCard(SkPoint p) const;
  Zone zoneAt(SkPoint p) const;
  struct Target { int track = -1; double beat = 0; bool dock = false, ok = false; };
  SkRect landing(const Target& t, const song::Clip& k) const;
  Target target(SkPoint p, const song::Clip& k) const;
  double freeSpot(double b, double& yo, double len, const std::string& skip = "") const;  // beside other parked clips
  double yoOf(float y) const;
  void placeOld();                                         // parked clips of older songs without a place
  void press(const Loop& l);
  void paintStrips(SkCanvas* c, const Ctx& x);
  bool stripPointer(const PointerEvent& e, SkPoint p);
  void stripMenu(const Strip& s, SkPoint at);
  void addEnv(const std::string& track, const std::string& scene, const std::string& key);
  void setEnv(const std::string& track, const std::string& scene, const std::string& key, const std::vector<song::Pt>& pts, double len, bool off, const char* label);
  Strip fStrip{};                                          // the one in hand, its dots until the mouse lets go
  std::vector<song::Pt> fEnvPts;
  int fEnvDot = -1;
  bool fEnvNew = false;
  void loopMenu(const Loop& l, SkPoint at);
  void cardMenu(const std::string& id, SkPoint at);
  void done(bool reload = false);
  void inval();
  void carry(SkPoint p);                                   // moves the ghost: dirty rectangles only
  SkRect ghostRect() const;
  void edge(SkPoint p);
  SkPoint winPt(SkPoint p) const;
  const song::Clip* inHand() const;
  std::string note(const song::SlotClip& k) const;

  ArrangeScreen* fS;
  ArrTimeline* fT;
  int fBars = 8;
  G fG = G::None;
  Loop fLoop{};
  std::string fCard, fClip;                                // what is in hand
  Zone fZone = Zone::None;
  SkPoint fP0{0, 0}, fP{0, 0};
  double fGrab = 0;                                        // beats from the clip's left edge to the pointer
  float fGrabY = 0;
  bool fMoved = false, fToldDock = false, fToldShelf = false;  // the two hints come once
  SkRect fDirty = SkRect::MakeEmpty();
  void moving(const std::function<void(const SkRect& box, float x, bool strip)>& f) const;
  std::vector<int> fLinePx;                                // where the lines were presented last (device pixels)
  struct Hear {
    std::string id, track;
    double t0 = -1, secs = 0;
    std::vector<song::Note> notes;
    std::vector<std::pair<double, int>> offs;              // when, pitch
    size_t next = 0;
    float at = 0;                                          // 0..1
  } fHear;
};

}  // namespace fn::ui
