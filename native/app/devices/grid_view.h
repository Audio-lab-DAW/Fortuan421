// Fortuan Native: the Grid's patch you can touch, as in the old web app: modules, cables, knobs, "+ Add", the big editor in
// its own window, Fit, zoom and the help card. GridView is used twice: small in the device (a map of the patch while the
// big editor is open) and big in the window. It draws only when something changed, and up to 30 times a second while its
// notes sound: the cables flow, the modules light up, the waves run (Heard, the shared frame). It has no timer.
#pragma once
#include <functional>
#include <memory>
#include <string>

#include "core/ui/widgets.h"
#include "devices/grid_patch.h"
#include "devices/heard.h"

namespace fn::dev {

// where a patch comes from and what happens to an edit of it
struct GridHost {
  std::function<fm::Value()> patch;                                      // the instrument's "g" now; null: it is gone
  // the edited patch. key: "g" (modules, cables or words: a new sound), "gk:<module>:<knob>" (a number, live), "gpos" (places only)
  std::function<void(const fm::Value& g, const std::string& key)> edit;
  std::function<void(int pitch, bool on)> hear;                          // a click on empty space, a new cable
  std::function<void()> bigEditor;                                       // the Editor button (small view only)
  std::function<bool()> bigOpen;
};

// the part of the patch a view shows: its left top corner (points of the patch) and the zoom
struct GridLook { float x = 0, y = 0, z = 0; };  // z 0: not looked at yet, fits by itself

class GridView : public ui::View {
 public:
  GridView(GridHost host, bool big, GridLook look = {});
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool pinches() const override { return true; }
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  bool dragsLayer(SkPoint) const override { return false; }
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;
  void hoverChanged() override;
  void heard(const std::vector<NoteIn>& in, float level, bool stopped);  // the notes its track plays, once a frame
  bool tick(double now) override;
  void invalidate() { fStill.stale = true; View::invalidate(); }  // the modules under the moving parts too
  bool moving() const { return fMove.on; }
  int movePaints = 0;                                                    // tests
  int stillPaints() const { return fStill.paints; }
  std::string describe() const override { return fBig ? "grid editor" : "grid"; }
  void fit();
  void zoom(float by, SkPoint at);  // by: factor; at: the point that stays (local)
  void zoomStep(int d) { zoom(d > 0 ? 1.3f : 1 / 1.3f, {bounds().width() / 2, bounds().height() / 2}); }
  void addMenu(SkPoint winAt, bool here, SkPoint cell);  // here: a module goes to that cell, else to the patch's corner
  void help(SkPoint winAt);
  const GridLook& look() const { return fLook; }
  void setLook(const GridLook& l) { fLook = l; invalidate(); }
  std::function<void()> onLook;     // it was moved or zoomed
  const grid::Patch& patch() const;
  SkPoint toView(SkPoint world) const { return {(world.x() - fLook.x) * fLook.z, (world.y() - fLook.y) * fLook.z}; }
  SkPoint toWorld(SkPoint local) const { return {local.x() / fLook.z + fLook.x, local.y() / fLook.z + fLook.y}; }
  std::function<bool(SkRect&)> frameOf;  // small view: the part the big editor shows (points of the patch)
  void bigChanged();                     // the big editor opened or closed

 private:
  struct Hit { int mod = -1, ctl = -1, in = -1, out = -1; };
  static bool plugAt(const Hit& h) { return h.in >= 0 || h.out >= 0; }
  Hit at(SkPoint world) const;
  void edit(const grid::Patch& p, const std::string& key);
  void looked();
  void place();  // the zoom and corner that show every module
  void wake(double) override { if (onLook) onLook(); }
  void hearNote();
  void moduleMenu(int m, SkPoint winAt, int ctl);  // ctl: the control under the mouse, -1 = none
  void drawModule(SkCanvas* c, const ui::Ctx& x, const grid::Mod& m, const grid::Kind& k, const grid::Layout& L, int index);
  void paintGround(SkCanvas* c);
  void paintModules(SkCanvas* c, const ui::Ctx& x, const std::vector<grid::Layout>& L);
  float loud() const;  // how lit the modules are, 0..1
  Moving fMove;
  StillCopy fStill;
  GridHost fHost;
  bool fBig;
  GridLook fLook, fKept;
  bool fFit = false;
  mutable grid::Patch fPatch;
  mutable fm::Value fRead;
  std::string fSel;
  enum { None, Cable, Turn, Move, Pan } fDrag = None;
  Hit fHot, fHeld;
  std::string fHeldId;
  SkPoint fFrom{0, 0}, fTo{0, 0}, fGrab{0, 0};
  double fNorm = 0;
  bool fMoved = false;
  ui::Button* fEditor = nullptr;
};

// the big editor's window. It closes by itself when its instrument is gone (refresh()).
class GridWindow : public ui::View {
 public:
  GridWindow(std::string title, GridHost host, SkSize size);
  ~GridWindow() override;
  std::function<void()> onGone;            // it closed
  std::function<bool(SkRect& device)> device;  // where the device's small view is on the screen (window points)
  std::function<void()> onLook;            // another part of the patch shows
  GridView* view() const { return fView; }
  void refresh();                          // the song changed
  void close();
  void setTitle(const std::string& t);
  SkRect shown() const;                    // the part of the patch it shows
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool key(const KeyEvent& e) override;
  bool canFocus() const override { return true; }
  void hoverChanged() override {}
  void focusChanged() override {}
  void fitTo(SkSize space) override;
  Cursor cursorAt(SkPoint p, uint32_t) const override { return corner(p) ? Cursor::SizeH : Cursor::None; }
  bool dragsLayer(SkPoint p) const override { return !corner(p); }
  std::string describe() const override { return "Grid editor window"; }
  // the two lines from the window down (or up) to the part of the small view it shows
  struct Link { bool on = false, up = false; float l = 0, r = 0, y = 0; SkRect part = SkRect::MakeEmpty(); };
  Link link() const;

 private:
  void wake(double now) override;
  bool corner(SkPoint p) const { return p.x() > bounds().width() - 16 && p.y() > bounds().height() - 16; }
  GridHost fHost;
  GridView* fView;
  ui::WinTab* fTab;
  Link fDrawn;
  SkSize fSize, fSpace{0, 0};
  bool fSizing = false;
  SkPoint fGrab{0, 0};
};

}  // namespace fn::dev
