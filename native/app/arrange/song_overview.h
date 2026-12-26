// Fortuan Native (task SOV): the song overview, as in the web app. The whole song over the arrangement: every track as one
// row, the clips with their notes and waves faint, all automation as clear hairlines over each other, and the master's
// loudness as a simple row at the very bottom. It opens by zooming out past the far end, or with Shift+O.
//
// The way in and out is one movement (Ilja, 23 Dec 2026). Over a stretch of the zoom (kBand) the picture goes from the
// arrangement to the overview, as far as the zoom has gone; left halfway it settles to the nearer side. Shift+O, Esc and a
// double-click play the same movement by time. The rows here are drawn by the arrangement's own code (ArrTimeline::drawClip, the
// lanes, the grid) at the overview's scale and heights, so notes, waves and automation never change their place or look on the
// way. Only what is around them fades over: the arrangement is drawn once and kept as a picture for that.
//
// Its view (ArrangeScreen::fV) stays as it was, so Esc goes back to the same place. While the overview is open the
// arrangement under it is not drawn at all (alpha 0) and tells the overview when it changed.
#pragma once
#include <string>
#include <unordered_map>
#include <vector>

#include "arrange/arrange.h"
#include "core/ui/view.h"
#include "include/core/SkImage.h"
#include "include/core/SkPath.h"

namespace fn::song { struct Clip; struct Track; class Song; }

namespace fn::ui {

class SongOverview : public View {
 public:
  explicit SongOverview(ArrangeScreen* s);

  bool byZoom = true;                       // Settings: zooming all the way out opens it
  bool isOpen() const { return fOn; }
  bool moving() const { return !hidden() && (fBand || fTimed); }  // on the way in or out
  float shown() const { return hidden() ? 0 : geo().k; }          // 0 = the arrangement, 1 = the overview
  bool toggle();                            // Shift+O: the whole song fitted; false = not now (an editor is open in a clip)
  void leave();                             // Esc: back to where the arrangement was
  void leaveAt(SkPoint p);                  // double-click: the arrangement, zoomed far in around this point
  void land();                              // ends a movement by time at once
  void drop();                              // at once, without a movement (another song, another view)
  // the arrangement's zoom at its far end: how far out it goes. tall = the tracks get thinner with it: then it goes on until
  // they are at their lowest too
  double farEnd(bool tall = true) const;
  // zoomed out by f past the far end; x, y in the timeline's points. The movement that got there (arrived) ends there: only a
  // new one, and more than a touch of it, goes on into the overview (Ilja, 25 Dec 2026: it opened much too soon)
  void pushed(double f, float x, float y, bool tall, bool arrived);
  // the arrangement's wheel, pinch and Map zoom while this is open; x, y in the timeline's points
  void zoomBy(double f, float x, float y);
  void zoomAround(double f, double beat);
  void panBy(float dx, float dy);           // points, positive = further into the song / down
  void playheadTo(double beat);
  void heard(int a, int b);                 // cells of the loudness map that changed while playing
  void place();                             // after every layout: over the headers, the ruler and the timeline

  float xOf(double beat) const;             // local points
  double beatAt(float x) const;
  SkRect rowRect(int track) const;          // empty when the track is not shown
  SkRect clipRect(int track, int clip) const;
  SkRect loudRect() const;
  SkRect chipRect() const;                  // "Overview ×"
  int trackAt(float y) const;
  double ppb() const { return fPpb; }
  float rowH() const { return fRh; }
  uint64_t paints = 0;

  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOverlay(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool pinches() const override { return true; }
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  bool tick(double now) override;
  void stilled() override;
  void behind() override;
  void hoverChanged() override {}
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;
  std::string hintAt(SkPoint p) const override;

 private:
  static constexpr float kCol = 128, kTop = 34;
  struct Line { SkPath path; SkColor color; std::string key; int lane = -1; };  // beats across, 0..1 down; lane = the open lane it lies in
  struct Row { int track; std::vector<Line> lines{}; int lanes = 0; float body = 1; };  // body = the clips' share of the height, its open lanes have the rest
  // where everything is on the way: k = how far it looks like the overview, w = how far things have moved to their place
  struct Geo { float k, w, q, qy; double ppb; float x0, col, pl, pr, top, bot, low; };
  Geo geo() const;
  void rowAt(const Geo& g, int row, float& y, float& h) const;
  double songEnd() const;                               // the last clip or automation dot, whichever is later
  float tall(int track) const;                          // the arrangement's height for this row: opened by zoom with its open lanes
  void layRows();                                       // how tall the rows are among each other
  int rowUnder(float y, float& in) const;               // y in the view -> the row (the nearest one) and how far down in it
  void begin();                                         // shown, over the arrangement
  void close();                                         // the way back by time, to the arrangement's view
  void run(float to);                                   // the movement by time
  void end();                                           // the arrangement is there again
  void grab();                                          // the next frame draws the arrangement and keeps its picture
  void keep(SkCanvas* c);
  void drawKept(SkCanvas* c, const Geo& g);
  void scaleTo(double ppb, float x, float y);           // the overview's own zoom around a point of it
  bool goesHome(double beat, int row) const;
  float rowsAt(double ppb) const;                       // the row height that goes with a scale
  void arrived();                                       // all overview
  void aim(double ppb, SkPoint at);                     // the arrangement's view: this scale, and what is under this point here stays there
  void drawRows(SkCanvas* c, const Ctx& x, const Geo& g, const SkRect& dirty);
  double bandEnd() const;                               // from this scale on it is all overview
  void show(bool under);                                // draw the arrangement under it, or not
  void build();                                         // rows and automation lines, once per change of the song
  void clampView();
  uint64_t sign() const;                                // what the picture depends on besides the place and size
  int rowOf(int track) const;
  float plotL() const, plotR() const, tracksB() const;
  SkPoint inWin(SkPoint p) const { const SkRect r = winRect(); return {r.left() + p.x(), r.top() + p.y()}; }
  bool hit(SkPoint p, int& track, int& clip) const;
  double fitPpb() const;
  float fitRow() const;

  ArrangeScreen* fS;
  bool fOn = false;
  bool fBand = false, fTall = true;                     // on the way by zoom; the rows shrink with it
  SkPoint fAt{0, 0};                                    // ... around this point
  double fBandA = 1, fBandB = 1;                        // ... between these scales: all overview at A, all arrangement at B
  float fS1 = 0;                                        // ... and how far: 0 = the arrangement, 1 = the overview
  bool fOut = false;                                    // ... on the way out
  double fIdle = -1;                                    // the last zoom step (-1 = the next frame says when)
  int fGo = -1;                                         // left halfway: 0 back to the arrangement's scale, 1 the overview from here, 2 the arrangement from here
  double fGoT = -1, fGo0 = 1;
  double fInT = 0;                                      // since when it is all overview
  bool fTimed = false;                                  // on the way by time
  float fK = 0, fK0 = 0, fK1 = 0;
  double fT0 = -1;
  double pastEnd(double f, bool arrived);               // what is left of a push at the far end; 1 = nothing, it stays there
  double fEndPpb = 0, fEndT = 0, fEndLog = 0;           // the far end it stands at, the last push there and how much was pushed
  bool fEndNew = false;                                 // ... by a movement that began there
  bool fGrab = false, fGrabbed = false;
  sk_sp<SkImage> fPic;
  SkRect fPicAt = SkRect::MakeEmpty();
  double fRawRow = 74;                                  // ... and what it would be without its lowest limit (ArrangeScreen::fTallRow)
  float fInRow = 74;                                    // the arrangement's track height where it takes over
  ArrView fHome;                                        // where it was
  bool fLike = false;                                   // opened by zoom: the rows as in the arrangement, to go back to there
  bool fPanned = false;                                 // moved by hand since: the way in is around the pointer then
  std::vector<float> fTops;                             // where each row begins, in row heights (one more = the end)
  double fX0 = 0, fPpb = 1;                             // beat at the plot's left edge, points per beat
  float fSy = 0, fRh = 20;                              // rows scrolled (points), row height
  double fMinPpb = 0.1, fLeaveAt = 1;                   // fLeaveAt = the scale at which the arrangement was left
  std::vector<Row> fRows;
  std::vector<int> fRowOf;                              // track -> row, -1 = not shown
  uint64_t fBuilt = ~0ull, fSign = 0;
  size_t fPeaks = 0;
  LinePos fPlay;
  enum class G { None, Press, Pan, Head, Chip } fG = G::None;
  SkPoint fP0{0, 0}, fLast{0, 0};
};

}  // namespace fn::ui
