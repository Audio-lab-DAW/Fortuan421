// Fortuan Native (task SOV): the song overview, as in the web app. The whole song over the arrangement: every track as one
// row, the clips with their notes and waves faint, all automation as clear hairlines over each other, and the master's
// loudness as a simple row at the very bottom. It opens when zooming out is pushed past the far end, or with Shift+O.
//
// The arrangement's own view (ArrangeScreen::fV) stays as it was while the overview is open, so Esc goes back to the same
// place. Once the fade is over, the arrangement under it is not drawn at all (alpha 0) and tells the overview when it changed.
#pragma once
#include <string>
#include <unordered_map>
#include <vector>

#include "core/ui/anim.h"
#include "core/ui/view.h"
#include "include/core/SkPath.h"

namespace fn::song { struct Clip; struct Track; class Song; }

namespace fn::ui {
class ArrangeScreen;

class SongOverview : public View {
 public:
  explicit SongOverview(ArrangeScreen* s);

  bool byZoom = true;                       // Settings: zooming all the way out opens it
  bool isOpen() const { return fOn; }
  bool toggle();                            // Shift+O: the whole song fitted; false = not now (an editor is open in a clip)
  void leave();                             // Esc: back to where the arrangement was
  void leaveAt(SkPoint p);                  // double-click: the arrangement, zoomed far in around this point
  void drop();                              // at once, without a fade (another song, another view)
  // the arrangement's zoom at its far end: how far out it goes, and what is pushed past it (the log of a factor, <= 0)
  double farEnd() const;
  void pushed(double past);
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
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  bool tick(double now) override;
  void stilled() override;
  void behind() override;
  void hoverChanged() override {}
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;
  std::string hintAt(SkPoint p) const override;

 private:
  static constexpr float kCol = 128, kTop = 34;
  struct Line { SkPath path; SkColor color; };          // beats across, 0..1 down
  struct Row { int track; std::vector<Line> lines; double a = 0, b = 0; };  // a..b: a group's clips
  struct Art { SkPath path; bool wave = false; };       // beats from the clip's start, 0..1 down
  void open(bool zoomed);
  void close();                                         // starts the fade out towards the arrangement's view
  void show(bool under);                                // draw the arrangement under it, or not
  void build();                                         // rows and automation lines, once per change of the song
  const Art& art(const song::Clip& c);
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
  void fadeTo(float a);
  Tween fFade;
  bool fStart = false;                                  // the fade begins with the next frame
  double fX0 = 0, fPpb = 1;                             // beat at the plot's left edge, points per beat
  float fSy = 0, fRh = 20;                              // rows scrolled (points), row height
  double fMinPpb = 0.1, fRowPer = 1, fLeaveAt = 1;      // fRowPer = row height per ppb
  double fOpenedAt = -1e9, fClosedAt = -1e9;
  double fPush = 0, fPush0 = 0, fPushT = -1e9;          // zoom-out past the far end: how much, since when, last
  std::vector<Row> fRows;
  std::vector<int> fRowOf;                              // track -> row, -1 = not shown
  std::unordered_map<std::string, Art> fArt;
  uint64_t fBuilt = ~0ull, fSign = 0;
  size_t fPeaks = 0;
  LinePos fPlay;
  enum class G { None, Press, Pan, Head, Chip } fG = G::None;
  SkPoint fP0{0, 0}, fLast{0, 0};
};

}  // namespace fn::ui
