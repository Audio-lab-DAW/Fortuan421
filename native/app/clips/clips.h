// Fortuan Native (task NUI stage 11): the Clips view (launcher grid), the loop dock beside the arrangement and the Live view.
// All three read the song's launcher data (Song::ses) and the Launcher's state; nothing here owns a timer or loop: the arrange
// screen's frame tick hands them the heard beat, and each invalidates only the small strips that moved (a progress line).
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "clips/slot_menu.h"
#include "clips/slot_rec.h"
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
  virtual float hRowsAbove() { return 0; }           // rows between the ruler and the tracks (sections, chords)
  virtual void hLayOutScenes(double) {}              // every scene as a song, so many bars each
  virtual void hScrollY(float dy) = 0;
  virtual void hLiveChanged() = 0;                   // the Live page got another length or other clips: play and show it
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
  virtual bool hArmed(const std::string& track) = 0;  // its record button is on
  virtual void hArm(const std::string& track, bool on) = 0;
  virtual SlotRec& hSlotRec() = 0;
  virtual void hShowInDock(const std::string& track, const std::string& scene) = 0;  // the slot beside the song
  virtual void hShowInClips(const std::string& track, const std::string& scene) = 0;
  // sound for a slot (the app's recorder): start answers when the input runs, stop hands over the take
  virtual bool hSoundStart(const std::string& track, std::function<void(bool ok)> started) = 0;
  virtual void hSoundStop(std::function<void(SlotSound&& take)> done) = 0;
  virtual void hPlayClips() = 0;                     // starts the play position for launched clips alone
  virtual void hPref(const char* key, const std::string& value) = 0;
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
  explicit ClipsCanvas(ClipsHost* h) : fH(h) { grow(); clips = true; scrolls = 3; outset = 0; }
  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOverlay(SkCanvas* c, const Ctx& x) override;  // the playing cells' progress lines (task SPB)
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;  // ease/cursors.cpp
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  bool key(const KeyEvent& e) override;      // arrows move the box, Enter plays (Shift: the scene), Delete empties the slot
  bool keyUp(const KeyEvent& e) override;
  bool canFocus() const override { return true; }
  void select(const std::string& track, const std::string& scene);
  void show(const std::string& track, const std::string& scene);  // selects it and scrolls it into view
  std::string selTrack, selScene;    // the slot the clip box shows
  std::string emptyHint;             // the line an empty grid shows now
  std::function<void()> onSelect;
  void beatTo(double beat);          // the playing cells' progress lines
  void dataChanged() { invalidate(); }
  bool recordable(int col) const;    // an armed track: its empty slots record
  // geometry (tests drive the real pointer through these)
  static constexpr float kSceneW = 160, kHeadH = 44, kCellW = 108, kCellH = 44, kGap = 4;
  std::vector<int> cols() const;                       // track indexes of the columns
  std::vector<int> rows() const;                       // scene indexes: the scenes, then the docked loops
  SkRect cellRect(int col, int row) const;
  SkRect sceneRect(int row) const;
  SkRect stopRect(int col) const;
  SkRect backRect(int col) const;
  SkRect armRect(int col) const;     // the track's record button
  SkRect newSceneRect() const;
  float ox = 0, oy = 0;

 private:
  enum class K { None, Cell, Scene, Stop, Back, Arm, Head, NewScene };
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

// where Arrange / Clips / Live stand under the ruler, the same place in all three views (Ilja, 23 Dec 2026)
inline constexpr float kModesX = 5, kModesY = 4, kModesW = 148;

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
  void barHeight(float h) { fBar->height(h); }  // as high as the ruler and its rows: Arrange / Clips / Live stand under it
 private:
  View* fBar;
  ClipsHost* fH;
  ClipsCanvas* fCanvas;
  ClipBox* fBox;
  Button *fQ, *fRec, *fLen, *fDub;
};

// the Live view: one playhead loops a page of N bars with its own clips. The page is edited in the arrangement's own
// timeline (Song::showLive puts its clips on the tracks); this is the bar over it. arrange/live_page.cpp draws the page's look.
class LiveView : public View {
 public:
  explicit LiveView(ClipsHost* h);
  void setBars(int b);            // while playing the change waits for the pass end
  void stepBars(bool up);         // x2 / /2: powers of two stay powers of two, 3 and 6 walk 3, 6, 12, 24, 48
  void movePage(int d);           // past the last page: a new one, when the last has clips
  bool goPage(int i);             // i = the number of pages: a new one, also while playing. false = this page is still empty
  void doublePage();
  void beatTo(double beat, bool playing);
  void refresh();                 // the bar shows what the song has
  static constexpr float kH = 28;
  void makeRoom(bool on);         // the view switch stands at its left end: with the track headers on the right, over its own buttons
  void paint(SkCanvas* c, const Ctx& x) override;
  int nextBars = 0, nextPage = -1;  // waiting for the pass end (0, -1 = nothing)
  bool pads = true;               // 8 pads per track under the clips
  std::function<void()> onLook;   // the pads switch or a waiting length changed
 private:
  void apply();
  void pageMenu();
  int now() const;                // the length that shows as chosen
  ClipsHost* fH;
  std::vector<std::pair<int, Button*>> fLen;
  Button *fHalf, *fTwice, *fPage, *fPadsBtn;
  View* fRoom = nullptr;
  Label* fNext;
  double fLast = 0;
};

}  // namespace fn::ui
