// Fortuan Native (task NUI stage 11): the Clips view (launcher grid), the loop dock beside the arrangement and the Live view.
// All three read the song's launcher data (Song::ses) and the Launcher's state; nothing here owns a timer or loop: the arrange
// screen's frame tick hands them the heard beat, and each invalidates only the small strips that moved (a progress line).
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "song/launcher.h"
#include "song/song.h"

namespace fn::ui {

// what the three views need from the screen that owns them
struct ClipsHost {
  virtual ~ClipsHost() = default;
  virtual song::Song* hSong() = 0;
  virtual song::Launcher& hLauncher() = 0;
  virtual double hBeat() = 0;                        // the heard beat
  virtual bool hPlaying() = 0;
  virtual void hEdited(bool reload) = 0;             // a slot edit was made (undo step exists)
  virtual void hNotify(const std::string& t, int kind) = 0;
  virtual float hRowTop(int track) = 0;              // arrangement rows (the dock lines up with them)
  virtual float hRowH(int track) = 0;
  virtual float hY0() = 0;
  virtual void hScrollY(float dy) = 0;
  virtual void hEngineLoop(bool on, double a, double b) = 0;  // Live: loop this page without touching the song's loop
  virtual void hRestoreLoop() = 0;
  virtual void hPlayFrom(double beat) = 0;
  virtual Window* hWindow() = 0;
  // a click on a slot or a scene: stopped, it plays only the launched clips (the song keeps its place)
  virtual bool hPress(const std::string& track, const std::string& scene) = 0;
  virtual int hScene(const std::string& scene) = 0;
  virtual bool hEditSlot(const std::string& track, const std::string& scene) = 0;  // its notes in the piano roll
  virtual void hSelectTrack(int track) = 0;
  virtual int hSelTrack() = 0;
  virtual std::vector<std::string> hSelClips() = 0;  // the clips selected in the arrangement
  virtual void hCommand(const std::string& id) = 0;  // a command of the app's registry
  virtual bool hCommandOn(const std::string& id) = 0;
};

// a small modal box with one text field (Enter or OK = done, Esc = cancel); used for renames
void askText(Window& w, const std::string& title, const std::string& initial, std::function<void(const std::string&)> done);

// what the playing cells last showed (task SPB): a new launch state repaints the grid once, a line that moved on by a
// device pixel only presents the overlay
struct LineSet {
  std::string state;
  std::vector<int> px;
};

// the launcher grid: scenes down, tracks across
class ClipsCanvas : public View {
 public:
  explicit ClipsCanvas(ClipsHost* h) : fH(h) { grow(); clips = true; outset = 0; }
  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOverlay(SkCanvas* c, const Ctx& x) override;  // the playing cells' progress lines (task SPB)
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  bool key(const KeyEvent& e) override;      // arrows move the box, Enter plays (Shift: the scene), Delete empties the slot
  bool keyUp(const KeyEvent& e) override;
  bool canFocus() const override { return true; }
  void select(const std::string& track, const std::string& scene);
  std::string selTrack, selScene;    // the slot the clip box shows
  std::function<void()> onSelect;
  void beatTo(double beat);          // the playing cells' progress lines
  void dataChanged() { invalidate(); }
  // geometry (tests drive the real pointer through these)
  static constexpr float kSceneW = 150, kHeadH = 44, kCellW = 108, kCellH = 44, kGap = 4;
  std::vector<int> cols() const;                       // track indexes of the columns
  std::vector<int> rows() const;                       // scene indexes (the dock's scenes are not in the grid)
  SkRect cellRect(int col, int row) const;
  SkRect sceneRect(int row) const;
  SkRect stopRect(int col) const;
  SkRect backRect(int col) const;                      // beside Stop while the track is on the launcher
  SkRect newSceneRect() const;
  float ox = 0, oy = 0;

 private:
  enum class K { None, Cell, Scene, Stop, Back, Head, NewScene };
  struct Hit { K k = K::None; int col = -1, row = -1; };
  Hit hit(SkPoint p) const;
  void cellMenu(int col, int row, SkPoint at);
  void sceneMenu(int row, SkPoint at);
  void headMenu(int col, SkPoint at);
  void emptyMenu(SkPoint at);
  void play(const std::string& track, const std::string& scene);
  void newClip(const std::string& track, const std::string& scene);
  void remove(const std::string& track, const std::string& scene);
  SkPoint winPt(SkPoint p) const { SkRect r = winRect(); return {r.left() + p.x(), r.top() + p.y()}; }
  void lines(const std::function<void(const SkRect&)>& f) const;  // every progress line now
  ClipsHost* fH;
  LineSet fLines;
  int fDragCol = -1, fDragRow = -1;  // a slot being dragged to another one
  int fOverCol = -1, fOverRow = -1;
  SkPoint fDown{0, 0}, fAt{0, 0};
  bool fDragging = false;
};

// the clip box under the toolbar: the selected clip's launch options (the page's clvBox)
class ClipBox : public Box {
 public:
  ClipBox(ClipsHost* h, ClipsCanvas* g);
  void sync();                       // after a selection or a data change
  std::vector<Button*> press, start; // Trigger Toggle Gate; Continue, From start, Synced
  Button *quant, *then, *orThen, *notes;
  NumberField *chance, *loops;
 private:
  void set(const char* key, fm::Value v);
  void setFollow(const std::string* a, const std::string* b, double chance, int loops);
  void actionMenu(bool second);
  const song::SlotClip* clip() const;
  ClipsHost* fH;
  ClipsCanvas* fG;
  Label *fName, *fLen;
};

// the Clips view: a toolbar over the grid
class ClipsView : public View {
 public:
  explicit ClipsView(ClipsHost* h);
  ClipsCanvas* canvas() const { return fCanvas; }
  ClipBox* box() const { return fBox; }
  void refresh();                    // the quantise label, after a data change
 private:
  ClipsHost* fH;
  ClipsCanvas* fCanvas;
  ClipBox* fBox;
  Button *fQ, *fRec;
};

// the loop dock: a strip left of the song start, one row per track (lined up with the arrangement), one column per dock loop
class LoopDock : public View {
 public:
  explicit LoopDock(ClipsHost* h) : fH(h) { clips = true; outset = 0; }
  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOverlay(SkCanvas* c, const Ctx& x) override;  // the sweeping lines (task SPB)
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  void beatTo(double beat);
  void dataChanged() { relayout(); invalidate(); }
  float wantedWidth() const;
  std::vector<int> dockScenes() const;                 // scene indexes of the "Dock N" scenes
  SkRect cellRect(int track, int col) const;           // in local points
  static constexpr float kHead = 30, kColW = 54;  // kHead = the arrangement ruler's height (ArrRuler::kH, task WLP)
 private:
  void cellMenu(int track, int col, SkPoint at);
  void headMenu(SkPoint at);
  SkPoint winPt(SkPoint p) const { SkRect r = winRect(); return {r.left() + p.x(), r.top() + p.y()}; }
  void lines(const std::function<void(const SkRect&)>& f) const;
  ClipsHost* fH;
  LineSet fLines;
};

// the Live view: one playhead loops a page of N bars; every track is a row of 8 step pads (display only, they never catch the mouse)
class LivePads : public View {
 public:
  explicit LivePads(ClipsHost* h) : fH(h) { grow(); clips = true; outset = 0; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool hitSelf(SkPoint) const override { return false; }
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  void beatTo(double beat);
  int bars = 4, page = 0, pending = 0;
  double pageStart() const { return page * bars * 4.0; }
  double pageEnd() const { return pageStart() + bars * 4.0; }
  int column(double beat) const;                       // the pad column the playhead is on, -1 outside the page
  bool hasContent(int track, int pad) const;
  float oy = 0;
 private:
  ClipsHost* fH;
  int fLastCol = -2;
};

class LiveView : public View {
 public:
  explicit LiveView(ClipsHost* h);
  LivePads* pads() const { return fPads; }
  void setBars(int b, double beatNow, bool playing);   // while playing the change waits for the pass end
  void movePage(int d);
  void activate();                                     // Live opened: the engine loops the page
  void deactivate();
  void beatTo(double beat, bool playing);
  bool active() const { return fOn; }
 private:
  void applyLoop();
  ClipsHost* fH;
  LivePads* fPads;
  std::vector<Button*> fLen;
  Label* fPageLbl;
  bool fOn = false;
  double fLast = 0;
};

}  // namespace fn::ui
