// Fortuan Native (task NUI stage 4): the retained view tree every screen is built from.
// - View: one node of the tree, laid out by Yoga (flexbox, the page's own layout model), paints itself in local points.
// - Window: owns the tree, the overlay layers (menus, tooltips, notifications, dialogs), the theme, input routing
//   (hit test, pointer capture, hover, focus, keyboard shortcuts) and the ONE frame clock: views never own a timer, a loop
//   or a canvas. They call invalidate() when their look changes, relayout() when their size may change, animate() to get
//   tick(now) calls on display frames, and wakeAt(t) for something due later (a tooltip, a caret blink).
// - Dirty areas: invalidated rectangles are redrawn into a retained backing surface (clipped), which is then copied to the
//   window's single GPU surface. A frame where nothing changed is not drawn at all.
// - Moving lines (task SPB): a playhead or another thin line that moves on every frame is an overlay (paintOverlay). It is
//   drawn on the window's surface after that copy, so the tracks and notes under it are never painted again for it.
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "core/text.h"
#include "core/ui/theme.h"
#include "include/core/SkColorFilter.h"
#include "include/core/SkMatrix.h"
#include "include/core/SkRRect.h"
#include "include/core/SkRect.h"
#include "include/core/SkRefCnt.h"
#include "platform/platform.h"

class SkCanvas;
class SkImage;
class SkPicture;
class SkSurface;
typedef struct YGNode* YGNodeRef;

namespace fn::ui {

class Window;
class Label;
class WinTab;
// A window's corner radius where the theme names none: the pill's curve seen from its inset (win_tab.h). The theme in use
// may have another (the flat look: 4): drawing code asks windowCorner() (theme.h). Handed to a Box, or to setCornerRadius(),
// this number stands for "the window corner of the theme in use", so an open window follows a change of theme.
constexpr float kWindowCorner = 13;
struct Materials;

struct Ctx {
  const Theme& th;
  const TextKit& text;
  double now;
};

// The side buttons of many mice (all with a number pad under the thumb) send keys of the keyboard, not buttons. A key the user
// taught as a button counts as one: kKeyButton + its Key, in PointerEvent::button.
constexpr int kKeyButton = 100;

class View {
 public:
  View();
  virtual ~View();
  View(const View&) = delete;
  View& operator=(const View&) = delete;

  // ---- tree
  template <class T, class... A>
  T* add(A&&... a) {
    auto v = std::make_unique<T>(std::forward<A>(a)...);
    T* p = v.get();
    addChild(std::move(v));
    return p;
  }
  View* addChild(std::unique_ptr<View> v);
  void removeChild(View* v);
  std::unique_ptr<View> takeChild(View* v);  // out of this view but alive, to be added somewhere else
  void clearChildren();
  void orderChildren(const std::vector<View*>& order);  // the same children in another order
  View* parent() const { return fParent; }
  const std::vector<std::unique_ptr<View>>& children() const { return fKids; }
  Window* window() const { return fWin; }

  // ---- layout (Yoga, in points); each returns *this so calls chain
  YGNodeRef node() const { return fNode; }
  View& width(float w);
  View& height(float h);
  View& widthPct(float p);
  View& minWidth(float w);
  View& grow(float g = 1);
  View& shrink(float s);
  View& row();     // children left to right (default: top to bottom)
  View& wrap();
  View& padding(float all);
  View& padding(float v, float h);
  View& margin(float all);
  View& gap(float g);
  View& alignItems(int a);    // 0 start, 1 centre, 2 end, 3 stretch
  View& alignSelf(int a);
  View& justify(int j);       // 0 start, 1 centre, 2 end, 3 space-between
  void setMeasured();         // a leaf that sizes itself with measure()
  virtual SkSize measure(float maxW, bool wExact, float maxH, bool hExact) { return {0, 0}; }

  // a modal layer before each layout: a window bigger than the space it has makes itself smaller
  virtual void fitTo(SkSize space) {}
  bool wholeWindow = false;  // a layer that covers the window from edge to edge: the splash
  bool ownSize = false;  // a layer that keeps its size and is never drawn smaller: a plug-in's window lies over a view of the system's

  // ---- geometry after layout
  SkRect frame() const { return fFrame; }  // in the parent's content space (points)
  SkRect bounds() const { return SkRect::MakeWH(fFrame.width() / fScale, fFrame.height() / fScale); }  // my own units
  // task CTX: a bar or window with more in it than its room is drawn smaller as a whole, so nothing is cut or hidden:
  // 1 = a row wider than its room, 2 = a part under the main view that leaves it too little height. Windows (layers) always.
  View& fit(int how) { fFit = how; return *this; }
  float fitScale() const { return fScale; }
  float winScale() const { float s = fScale; for (const View* p = fParent; p; p = p->fParent) s *= p->fScale; return s; }
  SkRect winRect() const;                  // in window points
  // The arrangement goes on under the bars that float over its foot (Ilja, 22 Dec 2026): `under` = how far a view is drawn
  // and takes the pointer below its frame. frame() and bounds() stay the part in the clear, so scrolling, fitting and
  // placing count only what can be seen. area() = bounds() with that piece, for painting.
  // The same at the sides: the arrangement also goes on behind the track headers, which float over it (Ilja, 23 Dec 2026).
  // Local x = 0 stays the edge of the part in the clear; what is behind the headers has x < 0 (or > bounds().width()).
  // Less than nothing cuts a piece off instead, also at the top (`over`): with `clips` that part of the children is not
  // drawn and takes no pointer (the note editor in a clip that scrolls out of view).
  void setUnder(float h, float left = 0, float right = 0, float over = 0);
  SkRect area() const { return widened(bounds(), 1); }
  SkRect winArea() const { return widened(winRect(), winScale()); }
  SkPoint toLocal(SkPoint win) const;

  // ---- state
  bool hidden() const { return fHidden; }
  void setHidden(bool h);
  bool hovered() const { return fHover; }
  bool focused() const { return fFocus; }
  static bool alive(const View* v);  // still a live view (not freed)
  bool enabled() const { return fEnabled; }
  void setEnabled(bool e);
  std::string tip;           // tooltip text ("" = none)
  std::function<std::string()> tipFirst;  // a line above the tip, asked for when it shows (for what changes by itself)
  std::string cmd;           // the command this control runs: its tooltip and hint show that command's current key
  bool question = false;     // a question or a notice with its own answer buttons: it has no pill
  View* ear = nullptr;       // a child that stands outside the frame and still takes the pointer (a window's pill)
  float headRoom = 0;        // a window keeps this much of the screen free above itself (its pill)
  float hitPad = 0;          // a small control also takes presses this far outside its frame, where no other control is (points)
  Cursor cursor = Cursor::None;  // the pointer's shape over it
  // Tutorial mode: what is under a point of this view, and the part it is about (the whole view unless changed)
  virtual std::string helpAt(SkPoint local, SkRect* area) const;
  // the hint line: one line for the thing at this point, in parts divided by " · "; a part that begins with "Shift: ",
  // "Mod: " (Cmd / Ctrl) or "Alt: " lights up while that key is held. "" = what helpAt says
  virtual std::string hintAt(SkPoint local) const { return {}; }
  bool dimsUnder = true;     // a modal layer darkens the window under it
  bool clips = false;        // clip children to the bounds
  // task CTX: this view moves its content by scrolling or zooming, so text may be cut at its edges: 1 = sideways, 2 = up and
  // down, 3 = both, 7 = a timeline (its texts may also lie over each other). The layout check reads it.
  int scrolls = 0;
  // task NPF, the order of meters: meters are drawn in one pass after the tree, so a view that must stay ON TOP of a
  // meter says so. coversMeters: everything this view paints covers the meters painted before it (an opaque panel laid
  // over the arrangement). paintsOverMeters: its paintOver covers the meters of its own children (fader caps, pan lines).
  bool coversMeters = false, paintsOverMeters = false;
  bool screen = false;       // a small screen (a device's picture, a read-out, a scope): it and all in it is painted in the theme's
                             // dark colours, also in a light theme (Theme::screen)
  float card = 0;            // an opaque card with corners this round: what holds cards lets the arrangement show between them;
                             // on the glass bar: solid, no glass is worked out under it (FloatHolder::seen)
  bool lightRoom = false;    // the light of buttons in here stays in here (a panel that floats over others, see class Lit)
  // the blue box that shows where the Push works: MarkOn, with MarkLeft / MarkRight where the box goes on into the neighbour
  enum : uint8_t { MarkOn = 1, MarkLeft = 2, MarkRight = 4 };
  uint8_t mark() const { return fMark; }
  void setMark(uint8_t m) { if (m != fMark) { fMark = m; invalidate(); } }
  static void drawMark(SkCanvas* c, const SkRect& r, uint8_t mark);
  SkPoint scrollOff{0, 0};   // children are drawn and hit-tested moved by this (scroll views)
  float outset = 3;          // how far the look may paint outside the bounds (focus ring, glow), points
  // task MWA: a layer (window, dialog) is moved by any part of it that does not use the press itself (its title row, the
  // empty space around the controls), see Window::pointer. Set on the layer's top view before openLayer():
  bool movesWindow = false;  // pressing it moves the app's own window (empty places of the song tabs' row, see AppCore::windowPart)
  bool movable = true;       // false = stays put (menus, notifications, the splash)
  bool noNotes = false;      // a window low on the screen with its buttons at the foot: notifications stand above it, not over it
  bool onTop = false;        // a layer that never goes behind Window::over (Settings, what guides one through the app)
  bool stays = false;     // a layer that Escape leaves open (a device in its own window: its owner closes it)
  SkRect nearTo = SkRect::MakeEmpty();  // a small question beside this thing (window points): next to it, never over it; empty = the middle
  bool floats = false;       // a modal window that turns into a floating one (no dim, the app stays usable) once moved
  const std::string& glassId() const { return fGlassId; }
  void setGlass(const std::string& id, bool part = false);  // part: a part of the main view, see glassPart()
  virtual void glassPanes(std::vector<SkRRect>& out) const;  // where its glass stands, window points; a window: its body
  bool glassKeeps = false;   // a glass part that is kept as a finished picture while only what is behind it changes
  bool overGlass = false;    // floats over the main view: never in the picture its glass parts show
  bool slides = false;       // a glass window on its way in: its picture reaches over the whole window until it stands
  std::string winId;         // name its place is remembered under; "" = describe(), else its first label
  float alpha = 1;           // whole-view opacity (fades); < 1 paints through one layer
  // while this view is not drawn at all (alpha 0) because another one covers it: that one hears of every change in here
  View* stand = nullptr;

  void invalidate();                    // redraw my area at the next frame
  void invalidate(const SkRect& local); // part of it
  void relayout();                      // my size may change: lay out again, then redraw what moved
  // a child its parent places by hand (position: absolute) and that has no children: its frame is set at once, without a
  // layout of the whole window, and Yoga gets the same numbers so that the next layout agrees. For things that follow a
  // scroll (the track levels): a layout per scrolled frame was the biggest cost of scrolling (benchmark B1, 23 Dec 2026)
  void placeNow(SkRect r);
  void animate();                       // tick(now) on every display frame until it returns false
  void wakeAt(double t);                // one frame at time t (seconds of the frame clock)
  void focus();
  double now() const;
  // task SPB: this view draws moving lines with paintOverlay(). overlayMoved() = they moved: present a frame, paint nothing else.
  void useOverlay();
  void overlayMoved();
  float pixelScale() const;             // device pixels per local point (to move a line by whole pixels)

  // ---- hooks for subclasses
  // what of it hides a moving line of an earlier view, window points: a view that is not a plain rectangle (round corners, a
  // tab, panels with gaps) gives its real shape, or the line stops short of it. Rounded rectangles only: they clip cheaply.
  virtual void covers(std::vector<SkRRect>& out) const { out.push_back(SkRRect::MakeRect(winRect())); }
  virtual void paint(SkCanvas* c, const Ctx& x) {}      // local points, under the children
  virtual void paintOver(SkCanvas* c, const Ctx& x) {}  // over the children (scroll bars, rings)
  // over the finished picture on every presented frame, local points; clipped to what is visible of this view: later
  // siblings that cover it (the Mixer, a bar), menus and dialogs stay on top. Keep it to a few thin shapes.
  virtual void paintOverlay(SkCanvas* c, const Ctx& x) {}
  virtual SkRect overlayArea() const { return area(); }  // where it draws: only what covers this has to be cut out of it
  virtual bool pointer(const PointerEvent& e, SkPoint local) { return false; }  // true = handled (Down: captures)
  virtual bool scroll(const ScrollEvent& e, SkPoint local) { return false; }
  // a trackpad pinch only goes to views that zoom (their scroll() gets it, ScrollEvent::pinch): it never turns a dial or moves a list
  virtual bool pinches() const { return false; }
  virtual bool key(const KeyEvent& e) { return false; }
  virtual bool keyUp(const KeyEvent& e) { return false; }  // key releases go through the focus chain (keyboard piano)
  virtual bool text(const TextEvent& e) { return false; }
  virtual bool typing() const { return false; }  // letters go into it now (the keyboard piano leaves them alone)
  View* keysTo = nullptr;  // keys nobody took in here go on to this view, not to the parent (the note window stands beside the arrangement it belongs to)
  virtual bool ownsSpace() const { return false; }  // Space does something of its own here instead of play and stop
  virtual bool canFocus() const { return false; }
  virtual bool enterPresses() const { return false; }  // a button or a tick box: Enter presses it
  virtual bool hitSelf(SkPoint local) const { return true; }  // false = transparent to the pointer (children still hit)
  virtual Cursor cursorAt(SkPoint local, uint32_t mods) const { return cursor; }  // asked when the pointer or the modifier keys change
  virtual bool dragsLayer(SkPoint local) const { return true; }  // false = a press here never moves the window (scroll bars)
  virtual void pointerAt(SkPoint win) {}         // Window::watchPointer: every move of the pointer, wherever it is
  virtual void behind() {}                       // something changed in a view this one stands for (see stand)
  virtual void hoverChanged() { invalidate(); }
  virtual bool sideButtons() const { return false; }  // true: a mouse's side buttons reach it as 3, 4 ...; the others get them as the middle one
  virtual bool keyIsButton(Key k, uint32_t mods, SkPoint local) const { return false; }  // true: this key is a button of the mouse here (Window::keyButton)
  virtual void keysChanged(SkPoint local, uint32_t mods) {}  // Shift, Cmd or Alt went down or up while the pointer rests on it
  virtual void hoverWithin(bool in) {}           // the pointer came onto this view or anything in it, or left all of it
  virtual void focusChanged() { invalidate(); }
  virtual void themeChanged() {}                 // drop cached text and colours
  virtual bool tick(double now) { return false; }  // animation step; true = keep ticking
  virtual void wake(double now) {}               // a wakeAt() came due
  virtual void laidOut() {}                      // in a layout: its own frame is set, its children's not yet (they are in Yoga); scrollOff may change here
  virtual void stilled() {}                      // it was hidden: its ticks and wakes are gone, the next animate() starts anew
  // the song knobs this view shows (ids as in song/knobs.h, local rectangles): MIDI learn picks and outlines them
  struct KnobSpot { std::string pid; SkRect r; };
  virtual void knobSpots(std::vector<KnobSpot>& out) const {}
  virtual std::string describe() const { return {}; }  // for tests and accessibility later
  virtual const class FloatHolder* asFloatHolder() const { return nullptr; }
  virtual WinTab* asWinTab() { return nullptr; }           // the window tab (core/ui/win_tab.h)
  virtual float cornerRadius() const { return 8; }
  virtual void setCornerRadius(float) {}                   // a window's box: every window has the corners of the pill         // of a window's own corners: its tab follows them
  virtual const Label* asLabel() const { return nullptr; }  // the layout check looks at every text (no RTTI in this build)

 private:
  friend class Window;
  void dropGlass();
  std::string fGlassId;
  bool fGlassPart = false;
  void attach(Window* w);
  View* fParent = nullptr;
  Window* fWin = nullptr;
  std::vector<std::unique_ptr<View>> fKids;
  YGNodeRef fNode;
  SkRect fFrame = SkRect::MakeEmpty();
  SkRect fLastWin = SkRect::MakeEmpty();
  int fFit = 0;
  float fUnder = 0, fUnderL = 0, fUnderR = 0, fOver = 0;
  SkRect widened(SkRect r, float s) const { r.fLeft -= fUnderL * s; r.fRight += fUnderR * s; r.fBottom += fUnder * s; r.fTop -= fOver * s; return r; }
  float fScale = 1;  // see fit(): my units to my parent's
  uint8_t fMark = 0;
  bool fHidden = false, fHover = false, fFocus = false, fEnabled = true;
};

// Where a moving line was last shown, in whole device pixels (task SPB): moved() is true only when it lands on another pixel,
// so a slow playhead does not present a frame for nothing. Outside lo..hi it counts as gone.
struct LinePos {
  int px = kGone;
  static constexpr int kGone = -1000000;
  bool moved(const View* v, double x, double lo, double hi);
  static float snap(const View* v, float x);  // x on a whole device pixel
  static SkRect line(const View* v, float x, float width, float top, float bottom);  // a sharp upright line there
};

// A keyboard shortcut that runs whatever has focus (registered by screens; widgets handle their own keys first).
struct Shortcut {
  Key key = Key::Unknown;
  uint32_t mods = 0;  // exact match (kPrimary, kShift, kAlt)
  std::function<void()> run;
  std::string what;
  std::string owner;  // "cmd" = from the command registry (Registry::install replaces those in place)
};

struct DrawStats {
  int dirtyRects = 0;       // rectangles redrawn in the last drawn frame
  double dirtyShare = 0;    // share of the window they covered (0..1)
  int viewsPainted = 0;     // views whose paint() ran
  uint64_t framesDrawn = 0, framesFull = 0, framesBlitOnly = 0;
  uint64_t framesSkipped = 0;  // task SPB: display frames where nothing was drawn, copied or presented
  // where the UI thread's time of the last frame went (ms): wakes and animation ticks, layout, painting the dirty areas
  double tickMs = 0, layoutMs = 0, paintMs = 0;
  uint64_t layouts = 0;        // whole-window layouts so far
  SkRect dirtyBig = SkRect::MakeEmpty();  // the biggest area redrawn in the last drawn frame (window points): says which part of the screen it was
};

class Window {
 public:
  Window(Host& host, const TextKit& text);
  ~Window();

  void setRoot(std::unique_ptr<View> root);
  void pointerShape() { updateCursor(); updateHint(); }  // a held key gave the pointer another use
  View* root() const { return fRoot.get(); }

  // ---- theme and interface size
  const Theme& theme() const { return fTheme; }
  void setTheme(const std::string& id);
  // interface size; layout happens in points / zoom. A small window takes less than asked: Settings must stay reachable
  static constexpr float kZoomMin = 0.5f, kZoomMax = 2.f;
  void setZoom(float z);
  float zoom() const { return fTheme.zoom; }
  const TextKit& text() const { return fText; }
  Host& host() { return fHost; }

  // ---- frame clock (the platform's): AppCore forwards these
  bool needsFrame(double now) const;
  // task SPB: the first half of a frame: due wakes, animation ticks, layout. false = the picture on the screen is still
  // right, so the platform takes no drawable and presents nothing. A draw() with the same size and time goes on from here.
  bool prepare(int widthPx, int heightPx, float scale, double now);
  // one colour filter over the whole picture (Night, dim when idle), on the copy to the screen: nothing is painted again
  void setVeil(sk_sp<SkColorFilter> f) { if (f == fVeil) return; fVeil = std::move(f); fPresent = true; fHost.requestFrame(); }
  bool veiled() const { return fVeil != nullptr; }
  void presentNext() { fPresent = true; }  // the next frame is presented even when nothing changed
  // Draws into the window's surface. `full` forces a whole redraw (tests compare it with the dirty-area result).
  void draw(SkCanvas* target, int widthPx, int heightPx, float scale, double now, bool full = false);
  const DrawStats& stats() const { return fStats; }
  // task CTX, the layout check: draw() lays out as always, then paints the whole window into this canvas and nothing else;
  // onPaint tells whose painting comes next (null = a layer starts)
  SkCanvas* probe = nullptr;
  std::function<void(const View*)> onPaint;
  double now() const { return fNow; }
  SkSize size() const { return fSize; }  // window in points (after zoom)

  // ---- input, platform points
  void pointer(const PointerEvent& e);
  void hoverAgain();  // views moved under a pointer that rests: what it is on now
  void scroll(const ScrollEvent& e);
  void modifiers(uint32_t mods);  // Shift / Cmd / Alt went down or up
  Cursor cursorNow() const { return fCursor; }
  bool key(const KeyEvent& e);   // false = nobody used it (AppCore then tries its menu shortcuts)
  bool runShortcut(const KeyEvent& e);  // only the shortcut table
  bool hasShortcut(Key k, uint32_t mods) const;
  std::function<bool(View* layer, const KeyEvent& e)> keyFirst;  // sees a key before the open layer does (Logic's tool menu: T, then a letter)
  bool text(const TextEvent& e);
  void focus(View* v);
  View* focused() const { return fFocus; }
  View* hovered() const { return fHover; }
  // ---- never stuck: what is held ends when its release can no longer come
  void keysLost();   // another window or program has the keyboard: the key that is a button, the press in the hand and the modifiers are let go
  void endPress();   // the press that is held ends where the pointer was last, as if the button was let go
  void askAgain();   // what a press means changed without a move of the pointer (a tool's key went down): the view under it, the pointer's shape, the hint
  bool keysElsewhere() const;       // a menu, a pop-up or a question is open, text is typed, or a new shortcut is waited for
  std::function<void()> keysTaken;  // one of them took the keyboard just now
  bool keyButton(const KeyEvent& e);  // before key(): a key that is a button of the mouse where the pointer is becomes a press there
  uint32_t mods() const { return fMods; }  // the keys held at the last pointer event (kShift...)
  View* captured() const { return fCapture; }
  void grab(View* v) { fCapture = v; }  // the button that is down belongs to v from here on (inside onHold)
  // A press that rests on a view for half a second without moving (the bars' buttons: then everything on them can be moved).
  // holds(v) = it may; onHold runs once, and the press ends without a click
  std::function<bool(View*)> holds;
  std::function<void(View*, SkPoint)> onHold;
  static constexpr double kHold = 0.5;
  View* fScrollTo = nullptr;  // the view the last wheel turn went to, with where, when and the keys held
  SkPoint fScrollPt{};
  double fScrollAt = 0;
  uint32_t fScrollMods = 0;
  void addShortcut(Shortcut s) { fShortcuts.push_back(std::move(s)); }
  // the shortcuts of one owner become `list`, at the place of the first old one (the end if there was none)
  void replaceShortcuts(const std::string& owner, std::vector<Shortcut> list);
  bool keyFocus = false;  // focus came from the keyboard (Tab): the Mixer look picker shows the part the arrows are on

  // ---- overlay layers (menus, tooltips, notifications, dialogs): above the tree, newest on top.
  // `modal` layers dim what is under them and take all input; non-modal ones close when the pointer goes down outside.
  View* openLayer(std::unique_ptr<View> v, SkPoint at, bool modal = false, bool closeOutside = true);
  void closeLayer(View* v);
  void closeLayersAbove(View* keep);  // keep = nullptr closes all non-modal menus
  void freeClosedLayers() { fGrave.clear(); }  // closed layers now, not at the next frame (the app's teardown)
  bool hasLayer(const View* v) const;
  bool isNotice(const View* v) const;  // one of the messages in the corner
  View* topLayer() const;
  void watchPointer(View* v);        // v->pointerAt() on every pointer move until it leaves the window's tree
  bool menuOpen(const View* over) const;  // a menu or pop-up is open above the layer that holds this view
  SkPoint pointerPos() const { return fPtr; }
  // Menus belong to the window they were opened from: it stays open under them, and when it closes they close too (their
  // entries point into it). menuOwner() = that window for a menu opened now: the one last pressed, null for the main view.
  View* menuOwner() const;
  void setMenuOf(View* menu, View* owner);
  void menuChosen(View* owner) { fPressLayer = owner; }  // the menu closed: a menu its entry opens has the same owner
  View* viewUnder(SkPoint p, const View* skip) const;  // the view at a point of the window as if layer `skip` were not there
  bool dialogOpen() const { for (auto& l : fLayers) if (l.modal) return true; return false; }
  std::vector<View*> layers() const { std::vector<View*> v; for (auto& l : fLayers) v.push_back(l.v.get()); return v; }
  bool tipsOn = true;  // Settings > General > tooltips
  bool tooltipOpen() const { return fTip != nullptr; }
  // ---- task EASE: the hint line, the current keys, areas
  std::function<void(const std::string& hint, uint32_t mods)> onHint;  // the hint or the held keys changed
  // "clip.split" (or "note.longer|⇧→": what stands there as long as the command has no key): what a menu shows
  std::function<std::string(const std::string& cmd)> menuKey;
  std::function<std::string(const std::string& cmd)> keyOf;            // a command's current key as text ("" = none)
  std::string tipText(const View* v) const;                            // its tip with that key
  std::function<std::vector<View*>()> areas;                           // the window's areas in the order the keyboard jumps
  View* activeArea() const { return View::alive(fArea) ? fArea : nullptr; }  // the keys work on it; nothing is drawn around it
  void nextArea(bool back);
  // MIDI learn: while set, a press goes here first; true = used up (with its release)
  std::function<bool(const PointerEvent& e, SkPoint p)> pressFilter;
  View* viewAt(SkPoint p) const { return hitTest(p); }  // the topmost view there (window points), or null
  View* rootAt(SkPoint p) const { return fRoot ? hitIn(fRoot.get(), p) : nullptr; }  // as if no layer were open
  void raise(View* v);  // to the front, under open menus and dialogs
  void homeLayer(View* v);              // back to where it opened, and its remembered place is forgotten
  bool layerMoved(const View* v) const;
  void standLayer(View* v, SkPoint at, bool closeOutside);  // its own place, also for "Back to its first place"; and whether a press outside closes it
  void placeLayer(View* v, SkPoint at, bool byHand = false);  // move (keeps it inside the window; byHand: a piece of it)
  // task MWA: where moved windows were left, by window name; onPlaced runs after a move so the app can store them
  std::map<std::string, SkPoint> places;
  std::function<void()> onPlaced;
  bool movingLayer() const { return fMove != nullptr; }
  // A part of the main view that takes part in the order of the windows (the Mixer; Ilja, 24 Dec 2026: "the mixer goes over
  // everything" but Settings, and "a VST window, when you grab it, you can put it over the mixer"). It is the root's last
  // child. When it appears or is pressed, every floating window goes behind it; a window that is pressed, opened or raised
  // comes in front of it. Menus, pop-ups, dialogs, notices and layers with View::onTop never go behind.
  View* over = nullptr;
  bool behindOver(const View* v) const;  // this layer stands behind it now
  bool bringBack(View* v);               // a window asked for again: true = it stood behind and is in front now
  // ---- the same button, key or menu entry a second time closes the window it opened (Ilja, 26 Dec 2026); again.cpp,
  // docs/native-ui/ui-toolkit.md "Press again to close"
  View* asked = nullptr;       // the layer opened or brought forward last (only compare it: it may be gone)
  bool repeating = false;      // the key being handled repeats because it is held
  static std::string layerName(const View* v);        // the name a window goes by
  void setBy(View* v, const std::string& by);         // what opened this layer: a command
  std::string byOf(const View* v) const;
  View* openedBy(const std::string& by) const;        // the newest layer that `by` opened
  bool shut(View* v);          // closed by its own way out (its X, else Escape); false = it stayed
  bool again(View* v);         // its button once more: true = it was open in front and is closed; behind the Mixer it stays
  std::function<void()> onBy;  // a window with a button came or went: the button's look follows
  void raiseOver();                      // `over` in front of the floating windows
  View* tooltip() const { return fTip; }  // the tooltip layer showing now (or null)
  bool keyCapture = false;  // the top window waits for a new shortcut: menu keys go to it too
  void notify(const std::string& text, int kind = 0);  // 0 info, 1 ok, 2 warning, 3 error
  // Notices stack up from the bottom right, and never lie on this band of the window (top and bottom, window points; both 0 =
  // none): the transport bar, whose right end is there. A notice that would touch it stands above it.
  float noteAvoidTop = 0, noteAvoidBottom = 0;
  // a notice with buttons. With `seconds` it is one small line that goes by itself (not while the pointer is on it): the
  // rule for everything that can also be done later. Without, it stays until one is clicked (or the notice itself, which
  // only closes it): only for a question that has stopped something. The same key again takes the place of the notice before
  struct NoteButton { std::string label; std::function<void()> run; };
  void notify(const std::string& key, const std::string& text, int kind, std::vector<NoteButton> buttons, double seconds = 0);  // seconds: then it goes by itself
  void dropNote(const std::string& key);

  // ---- shared materials of this window (light engine, meter pass, glass), stage 5 (materials.h)
  Materials& materials();

  // Panels that float over the foot of the main view with a kept picture of what is behind them (arrange/float_glass.cpp).
  // Changes of `main` under `rects` (window points) paint nothing: changed(points²) is told, and the panels take a new
  // picture when it is due. So a playing, scrolling arrangement does not paint the devices again.
  struct Floating {
    const View* main = nullptr;
    std::vector<SkRect> rects;
    std::function<void(float)> changed;
    // A new picture of what is behind the see-through panels, without painting what lies around and on them again (Ilja,
    // 23 Dec 2026: a sideways scroll must stay light). The window paints what comes before `glass` in the tree beside the
    // screen, hands it over with take(), and renews only the `panes`: that picture, the glass, and `kept` as a finished picture.
    const View* glass = nullptr;  // the view that paints the panels
    const View* kept = nullptr;   // what stands on the glass and does not change with a scroll (the bar and its buttons)
    std::function<SkIRect(const SkMatrix& m)> reads;  // what of the screen the glass reads, device pixels; m = its matrix
    std::function<void(SkCanvas* c, sk_sp<SkImage> behind, const SkIRect& px, const SkMatrix& m)> take;
    std::function<std::vector<SkRect>()> panes;  // the see-through panels, window points
  } floating;
  void renewGlass();  // before the next frame is drawn
  // One see-through window that stands over the main view and all its panels (the note window), a child of the root. It keeps
  // a picture of what is behind it. What changes behind it paints nothing in it; a new picture is taken when it is due: every
  // frame up to about 30 a second for a scroll, 8 a second for a level. What changes in the window itself paints the window
  // alone, nothing under it.
  struct Sheet {
    const View* v = nullptr;
    bool glass = false;             // it shows such a picture; else it is solid and nothing behind it matters
    std::function<SkRect()> pane;   // what it hides of what is under it, window points
    std::function<SkRect()> reads;  // what of the window its picture shows, window points
    std::function<void(SkCanvas* c, sk_sp<SkImage> behind, const SkRect& at, float k)> take;  // k = pixels a point
  } sheet;
  int partPictures() const;   // and for the glass parts of the main view
  void glassAgain(const View* v, SkCanvas* c, const Ctx& x, const SkRect& r) const;  // a glass part lays its own glass over what it has painted in r already (rows that slide over others)
  int glassPictures() const;  // pictures taken for the full glass windows (glass_windows.cpp; tests)
  void renewSheet();  // before the next frame is drawn
  void wakeSheet();   // from the sheet's own wake()
  bool paintingAside() const { return fAside; }  // this paint goes into a picture of what is behind the sheet
  static bool glassApart;  // false = everything around the glass is painted with it, as before (tests compare the two)
  std::function<void()> onLaidOut;  // after every layout, frames are set
  sk_sp<SkPicture> picture(View* v);  // how v looks now, in device pixels (v.outset around it), for an animation after it is gone
  bool drawingAll() const { return fDrawAll; }  // this draw paints the whole window

  // benchmark B1: every redraw a view asks for, as it asks (the report names who made the screen change); null = nobody listens
  std::function<void(const View*, const SkRect&)> onInvalid;

  // ---- used by View
  void invalidateFrom(const View* v, const SkRect& r);
  void invalidateWin(const SkRect& r);
  void invalidateAll();
  // The beat (benchmark B1, 23 Dec 2026): what is drawn at most 60 times a second (levels, waves, numbers, pictures that
  // follow the sound) changes in the same frames, so a display faster than that is given one picture per beat for all of
  // it and not one per view: a 240 Hz display got about 140 pictures a second while playing where 60 carry the same.
  // A view asks beat(t) with the frame's time besides its own interval; nextBeat() is when to wake for the next one.
  // On a 60 Hz display every frame is a beat, so nothing changes there.
  bool beat(double t);
  double nextBeat() const { return fBeatAt + kBeatGap; }
  void layoutDirty() { fLayoutDirty = true; fHost.requestFrame(); }
  void layoutNow() { if (fLayoutDirty) layoutAll(); }  // a new layer has its size before the next frame
  bool layoutPending() const { return fLayoutDirty; }
  void animate(View* v);
  void wakeAt(View* v, double t);
  void useOverlay(View* v);
  // inside paintOverlay(): the finished picture under the overlays, drawn again inside `r` (the canvas's own points), dy points
  // lower, through `p` (its colour filter makes a new colour of what is there). One small quad: nothing is read back from
  // the screen and nothing is copied. false = not in an overlay
  bool drawUnder(SkCanvas* c, const SkRect& r, float dy, const SkPaint& p);
  void overlayMoved(View* v);
  float pixelScale() const { return fScale * fTheme.zoom; }
  void dropOverlay(View* v);
  void forget(View* v);
  void tooltipTarget(View* v);

 private:
  struct Layer {
    std::unique_ptr<View> v;
    SkPoint at;
    bool modal, closeOutside;
    SkPoint home{0, 0};  // where it was asked to open
    bool centred = false;  // a dialog: opens in the middle
    bool menu = false;     // a menu, opened from the layer `from` (null = the main view)
    View* from = nullptr;
    bool moved = false;  // the user put it there: `at` counts for dialogs too, and it may hang over the edge
    View* back = nullptr;  // what had the keys when it opened: gets them again when it closes
    std::string by;        // the command that opened it
    View* opener = nullptr;  // a dialog: the small button that was pressed for it
    bool behind = false;   // behind `over` while that is on the screen; these are always the first ones in fLayers
  };
  View* hitTest(SkPoint p, View** layerOut = nullptr, const View* skip = nullptr) const;  // skip = as if this layer were not there
  View* hitOver(SkPoint p) const;
  bool overOn() const;      // `over` shows something
  bool split() const;       // and at least one window is behind it
  void noteOver();          // it appeared or went
  bool inOver(const View* v) const;
  bool keyNow(const KeyEvent& e);
  bool againModal(SkPoint p);   // a press on the dimmed button that opened the dialog on top: it closes
  View* fPressed = nullptr;     // the view that handles a press or its release right now
  View* keyLayer() const;   // topLayer() without what is behind `over`
  void invalidateLayer(const View* v);
  void paintAll(SkCanvas* c, const Ctx& x, const SkRect& r);  // the tree and the layers in their order
  bool fOverWas = false;
  const View* fSkip = nullptr;  // left out of the tree: painted after the windows behind it
  View* hitIn(View* v, SkPoint p) const;
  View* hitLayer(View* v, SkPoint p) const;  // hitIn and the layer's ear
  View* ringLayer(SkPoint p) const;          // the window whose edge is this close: a press there moves it
  std::vector<View*> fWatch;  // p in v's parent content space
  void layoutAll();
  void layoutLayer(Layer& l);
  Layer* layerOf(const View* v);
  void moveLayer(const PointerEvent& e);
  void raiseLayer(View* v);
  SkRect pixelFrame(const View* v, double ax, double ay) const;  // its place in its parent, on whole device pixels
  void collectMoved(View* v, float ox, float oy, float scale, double ax, double ay);
  void fitTree(View* v, bool reset, bool& again);
  void setFitScale(View* v, float s, float room);
  void paintTree(View* v, SkCanvas* c, const Ctx& x, const SkRect& clip);
  void paintArea(SkCanvas* c, const Ctx& x, const SkRect& r);
  bool glassAlone() const;  // the glass can be renewed by itself now
  void paintBehind(SkCanvas* c, const Ctx& x);
  void layBehind(SkCanvas* c);  // its picture onto the screen, inside the clip
  void paintPanes(SkCanvas* c, const Ctx& x);
  SkMatrix matrixOf(const View* v) const;  // its points to device pixels
  void keptStale(const View* v, const SkRect& r);
  bool keepUp(SkCanvas* c, const Ctx& x);  // the finished picture of floating.kept is right again; false = there is none
  void paintOverlays(SkCanvas* target, const Ctx& x);
  bool fInOverlays = false;
  SkMatrix fOverlayBase;  // the target's own matrix while the overlays are painted
  bool shown(const View* v) const;
  bool step(int widthPx, int heightPx, float scale, double now);
  void setHover(View* v);
  void runWakes();
  void showTip();
  void cycleFocus(bool back);
  void updateCursor();
  void updateHint();
  void setArea(View* a);
  void route(const PointerEvent& e);

  Host& fHost;
  const TextKit& fText;
  Theme fTheme;
  std::unique_ptr<View> fRoot;
  std::vector<Layer> fLayers;
  std::vector<std::unique_ptr<View>> fGrave;
  std::vector<View*> fToasts;
  View* fHoldOn = nullptr;   // the view a press rests on
  SkPoint fHoldPt{};
  double fHoldAt = -1;       // when it has rested long enough; below 0 = the next frame says
  bool fPressUsed = false;
  uint32_t fMods = 0;
  std::vector<std::pair<std::string, View*>> fNotes;  // the notices with buttons, by key (also in fToasts)
  std::vector<View*> fWithin;  // the hovered view and what it is in
  Key fKeyHand = Key::Unknown;  // the key that is held as a button of the mouse
  uint8_t fKeyPos = 0;          // and its place: with Shift down in between it can come up under another name
  bool fKeyOver = false;        // its press is over already: its release is only swallowed
  int fCapBtn = -1;             // the button that fCapture belongs to
  uint32_t fPassed = 0;         // buttons that went down while another one was held: nobody heard of them, nor hears of their release
  View *fHover = nullptr, *fCapture = nullptr, *fFocus = nullptr, *fTipFor = nullptr, *fTip = nullptr;
  double fTipDue = -1;
  Cursor fCursor = Cursor::Arrow;
  std::string fHint;
  uint32_t fHintMods = 0;
  View* fArea = nullptr;
  View* fPressLayer = nullptr;  // the layer of the last press; check hasLayer() before use
  View* fMove = nullptr;    // the layer being moved (or pressed on empty space: it moves after 3 points)
  SkPoint fMoveFrom{0, 0}, fMoveAt{0, 0};
  bool fMoving = false;
  SkPoint fPtr{-1, -1};
  std::vector<View*> fAnim;
  struct Wake { View* v; double t; };
  std::vector<Wake> fWakes;
  bool fDrawAll = false;
  // the glass renewed by itself (floating.glass)
  bool fGlassDue = false;
  enum class Part { All, Before, From } fPart = Part::All;  // paintTree: only what comes before floating.glass, or from it on
  const View* fPartAt = nullptr;  // where Part::Before ends and Part::From begins: floating.glass or sheet.v
  bool fSheetDue = false, fSheetStale = false, fSheetWay = false, fAside = false;  // way: a frame of the whole window takes the picture as it passes
  double fSheetTaken = -1;
  bool sheetOn() const;
  bool underSheet(const View* v) const;
  void sheetChanged(float area);
  void pastSheet(const View* v, const SkRect& r);
  void takeSheet(SkCanvas* c, const Ctx& x);
  void paintAside(SkCanvas* q, const Ctx& x, const SkIRect& px, float k, Part part, const View* at, const SkRect& r);  // what is behind glass, for its picture
  // full glass windows (glass_windows.cpp)
  std::shared_ptr<struct WinGlass> fWinGlass, fPartGlass;  // the windows; the parts of the main view
  bool fAsidePart = false, fPartNew = false;  // the picture being painted is the parts'; they have a new one in this frame
  const View* fNoGlass = nullptr;             // painted without its glass, for its finished picture; or whose picture is being taken
  bool isGlass(const View* v) const;
  bool behindGlass(const View* v, const SkRect& r);
  bool glassDue() const;
  void readyGlass(SkCanvas* c, const Ctx& x);
  void readyGlass(std::shared_ptr<struct WinGlass>& kept, bool part, SkCanvas* c, const Ctx& x);
  void drawGlass(const View* v, SkCanvas* c, const Ctx& x) const;
  void keepParts(SkCanvas* c, const Ctx& x);
  bool fPastGlass = false;  // Part::Before has come to it: the rest of the tree is left out
  sk_sp<SkSurface> fBehind;
  sk_sp<SkImage> fBehindPic;
  SkIRect fBehindAt = SkIRect::MakeEmpty();
  struct Kept {
    const View* v = nullptr;
    sk_sp<SkSurface> s;
    sk_sp<SkImage> pic;
    SkIRect at = SkIRect::MakeEmpty();  // device pixels
    bool all = true, use = false;       // all = nothing of it is right; use = drawn instead of the view in this frame
    std::vector<SkRect> stale;          // window points
  };
  Kept fKept;
  std::vector<Kept> fKeptParts;
  void keptStale(Kept& q, const View* v, const SkRect& r);
  bool keepUp(Kept& q, const View* v, SkCanvas* c, const Ctx& x);
  std::vector<SkRect> fDirty;
  bool fAllDirty = true, fLayoutDirty = true;
  static constexpr double kBeatGap = 1.0 / 60 - 0.002;
  double fBeatAt = -1e9, fBeatSeen = -1e9;
  bool fBeat = true;
  SkSize fSize{0, 0};
  float fZoomAsked = 1, fPtsW = 0, fPtsH = 0;  // the size asked for, and the window in points before zoom
  void fitZoom();
  float fScale = 1;
  double fNow = 0;
  sk_sp<SkSurface> fBacking;
  bool fPresent = true, fPrepared = false;
  sk_sp<SkColorFilter> fVeil;
  std::vector<View*> fOverlays;
  std::vector<Shortcut> fShortcuts;
  DrawStats fStats;
  std::unique_ptr<Materials> fMat;
};

}  // namespace fn::ui
