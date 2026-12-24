// Fortuan Native (task NUI stage 4): the basic widgets, drawn after the page's controls (button gradient and border,
// the blue "on" state, Inter text, amber units). The final materials (light engine, glass, dial screens) are stage 5:
// these are the shapes and behaviour those materials will dress. Every widget repaints only its own area.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "core/ui/anim.h"
#include "core/ui/view.h"

namespace skia::textlayout { class Paragraph; }

namespace fn::ui {

// ---- text that caches its laid-out paragraph (rebuilt only when text, width or theme changes)
class Label : public View {
 public:
  enum Role { Ink, Lab, Mut, Dis, Unit, Accent, OnAccent, Custom };
  explicit Label(std::string text, int size = 2, Role role = Lab, int weight = 400);  // size 1..4 = the page's --fs1..4
  void setText(const std::string& t);
  const std::string& text() const { return fText; }
  void setRole(Role r) { fRole = r; fP.reset(); invalidate(); }
  void setColor(SkColor c) { fRole = Custom; fColor = c; fP.reset(); invalidate(); }
  std::function<SkColor(const Theme&)> colorFn;  // Custom colour that follows the theme / owner state
  void refresh() { fP.reset(); invalidate(); }    // the colour from colorFn changed
  Label& mono(bool m = true) { fMono = m; fP.reset(); relayout(); return *this; }    // a value or a number: digits of equal width
  Label& table(bool m = true) { fTable = m; fP.reset(); relayout(); return *this; }  // columns made with spaces, or code: the typewriter face
  Label& center() { fAlign = 1; fP.reset(); return *this; }
  Label& lines(int n) { fMax = n; fP.reset(); relayout(); return *this; }
  // task CTX: never wraps (names, values, button and menu text): one line, and an ellipsis only when there is no room at all
  Label& oneLine() { return lines(1); }
  int lineCount() const;     // lines of the last layout (tests)
  bool cut() const;          // the last layout ended in an ellipsis (tests)
  SkSize measure(float maxW, bool, float, bool) override;
  void paint(SkCanvas* c, const Ctx& x) override;
  void themeChanged() override { fP.reset(); }
  bool hitSelf(SkPoint) const override { return false; }  // text never takes the pointer from its control
  std::string describe() const override { return fText; }
  const Label* asLabel() const override { return this; }

 private:
  void build(const Ctx* x, float w);
  void fit(const Ctx* x, float w);   // build, but a text that misses less than a point keeps its own width
  std::string fText;
  int fSize, fWeight, fAlign = 0, fMax = 0;
  Role fRole;
  SkColor fColor = 0;
  bool fMono = false, fTable = false;
  std::unique_ptr<skia::textlayout::Paragraph> fP;
  float fPW = -1;  // the width fP was laid out with
};

// ---- a flat box: panel, section, separator
class Box : public View {
 public:
  enum Fill { None, Panel, Panel2, Display, Chrome, Line };
  explicit Box(Fill f = None, float radius = 0, bool edge = false) : fFill(f), fRadius(radius), fEdge(edge) {}
  void paint(SkCanvas* c, const Ctx& x) override;
  bool hitSelf(SkPoint) const override { return fFill != None; }
  float cornerRadius() const override { return fRadius == kWindowCorner ? windowCorner() : fRadius; }  // a window's box: the theme's
  void setCornerRadius(float r) override { fRadius = r; invalidate(); }

 private:
  Fill fFill;
  float fRadius;
  bool fEdge;
};

// ---- push button (the page's `button`; `on` = the blue latched look of `button.on`)
class Button : public View {
 public:
  Button(std::string text, std::function<void()> onClick = {});
  void setText(const std::string& t) { fLabel->setText(t); }
  void setOn(bool on) {
    if (on == fOn) return;
    if (on && glows) { fOutset = outset; outset = std::max(outset, 21.f); }  // room for the glow (Lit::kHalo)
    fOn = on; invalidate(); fLabel->refresh();
    if (!on && glows) outset = fOutset;
  }
  bool on() const { return fOn; }
  Button& toggles() { fToggles = true; return *this; }
  std::function<void()> onClick;
  bool glows = true;  // lights the surface around it while on (a button that draws itself says no)
  void paintOver(SkCanvas* c, const Ctx& x) override;  // a corner mark on a button with a right-click menu
  std::function<void()> onRightClick;  // a right-click on the button (its settings menu)
  bool menuMark = true;  // the corner mark; false = its menu only hides and renames it
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool key(const KeyEvent& e) override;
  bool canFocus() const override { return true; }
  std::string describe() const override { return fLabel->text(); }
  Label* label() const { return fLabel; }

 protected:
  Label* fLabel;
  bool fPressed = false, fOn = false, fToggles = false;
  float fOutset = 3;
};

// ---- on or off: a tick box (it was a phone switch until 24 Dec 2026)
class Toggle : public View {
 public:
  Toggle(bool on, std::function<void(bool)> onChange = {});
  bool on() const { return fOn; }
  void setOn(bool on, bool animate = true);
  std::function<void(bool)> onChange;
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool key(const KeyEvent& e) override;
  bool canFocus() const override { return true; }
  bool tick(double now) override;
  static constexpr float kSide = 14;  // the box, points

 private:
  bool fOn;
  Tween fKnob;  // 0 off .. 1 on: the fill and the tick follow it
};

// ---- a value control's shared part: value 0..1, default, drag/keys/double-click reset, text read-out
class ValueView : public View {
 public:
  float value() const { return fV; }
  void setValue(float v, bool notify = false);
  float defaultValue = 0.5f;
  float fine = 0.1f;                                   // Shift = fine drag
  std::function<void(float)> onChange;
  std::function<void()> onDone;                        // a slider drag (or its double-click reset) ended
  std::function<std::string(float)> format;            // "−6.0 dB"; unit after the last space is drawn amber
  std::function<void()> onLook;                        // the value's look changed (a dial screen relights its walls)
  bool canFocus() const override { return true; }
  bool key(const KeyEvent& e) override;
  virtual void valueChanged() {}

 protected:
  float fV = 0.5f;
  float fDragStart = 0, fV0 = 0;
  bool fDragging = false;
};

// what moves a dial besides the hand: its automation lane and its modulators (positions in the dial's 0..1 travel)
struct DialLook {
  bool lane = false, on = false;      // has a lane; it rules (a hollow dot when it is switched off)
  float v = 0;                        // the lane's value now: the dial stands there while the lane rules
  bool mod = false;
  float lo = 0, hi = 0;               // how far the modulators push it, around where it stands
  bool live = false;                  // `now` is known: a small light runs on the range
  float now = 0;
  SkColor color = 0;                  // the range's colour (the modulator's)
  // the modulators' sum over one cycle around now (in the dial's travel, like `now`; w[kWave / 2] is now): the curve
  // drawn inside a bar dial. shown = now is drawable although `live` (exact, song-synced) may be false
  static constexpr int kWave = 25;
  bool wave = false, shown = false;
  float w[kWave] = {};
};

// ---- dial (shape only: ring track, value arc, pointer; the stage 5 dial screens go behind it)
class Dial : public ValueView {
 public:
  explicit Dial(std::string name, float size = 34);
  std::string hintAt(SkPoint) const override;
  bool bipolar = false;
  SkColor color = 0;  // value arc colour (0 = the theme's accent); a dial screen lights its walls with it
  // ---- the universal dial (Ilja's picks, 22 Dec 2026; docs/native-ui/controls.md)
  // Bar: a slim bar with a white line where it is turned to and the number inside. Quiet: the same with a dim bar, for
  // dials that matter less. Old: the simple disc, ring and pointer with the number under it, for small dials.
  // Auto = Old under 36 points, Bar from there on. A larger dial keeps the same bar width (a main dial is only bigger).
  enum Style { Auto, Bar, Quiet, Old };
  const std::string& read() const;  // the read-out as it stands in or under the dial
  void setStyle(Style s);
  Style style() const { return fStyle; }
  bool bar() const { return fStyle == Bar || fStyle == Quiet || (fStyle == Auto && fSize >= 36); }
  // what the dial is for, where that changes how it is read
  int steps = 0;         // how many states it has (2 and up; 0 = smooth). It clicks from state to state; up to 16 the ring is cut in pieces
  bool pick = false;     // a choice, not an amount: only the chosen piece is lit
  bool endless = false;  // goes round and round: no bar and no gap, only the line
  bool dryWet = false;   // a mix dial, both halves count (dry and effect): the rest of the ring is lit grey
  static bool lamps;     // bar dials shine into the light engine by their value (off: the lightest look)
  float snapped(float v) const { return steps > 1 ? std::round(std::clamp(v, 0.f, 1.f) * (steps - 1)) / (steps - 1) : v; }
  float size() const { return fSize; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  void refresh();  // the read-out again (after `format` changed)
  void setName(const std::string& n);  // task NUI13: Remote Controls slots change what they control
  bool key(const KeyEvent& e) override;
  void setLook(const DialLook& l);
  const DialLook& look() const { return fLook; }
  float shown() const { return fLook.lane && fLook.on && !fDragging ? fLook.v : fV; }
  bool held() const { return fDragging; }
  std::string describe() const override { return "dial"; }
  std::function<void()> onPress, onRelease;            // the hand takes it / lets go (moves in between come as onChange)
  std::function<void(SkPoint at)> onMenu;              // right click, window coordinates
  // while the hand turns it: how far the value has moved since the press, inside the ring, and ticks that scroll under
  // the value. Both only then: an automated or modulated dial costs nothing extra.
  bool tick(double now) override;
  const std::string& turned() const { return fTurned; }
  static bool turnNumber;  // Settings > Look: that number
  static std::string change(const std::string& from, const std::string& to);  // "1.20 kHz", "2.80 kHz" -> "+1.6k"; "" = no numbers

 private:
  void valueChanged() override;
  void turnStart();
  void paintTurn(SkCanvas* c, const Ctx& x, float cx, float cy, float r);
  void paintOld(SkCanvas* c, const Ctx& x);
  void paintBar(SkCanvas* c, const Ctx& x);
  Style fStyle = Auto;
  float fScrollAcc = 0;                                // wheel travel not yet turned into a click
  std::string fFrom, fTurned;                          // the read-out at the press; the change since then
  float fTurn = 0;                                     // 0 away .. 1 there
  bool fTurning = false;
  float fTickAt = 0, fTickLeft = 0, fTickV = 0;        // the ticks' place, how far they still have to go, the value they stand for
  double fTurnT = 0;
  void takeShown() { fV = shown(); }                   // the hand goes on from where the lane had it
  DialLook fLook;
  float fSize;
  Label *fName, *fValue;
};

// ---- horizontal slider (the page's input[type=range], accent fill)
// Four looks, one family (Ilja's picks, 22 Dec 2026): Plain = a sunk groove, its texts stand beside it (little room);
// Text = the same height with the name and the number inside (little room); Flat and Sunk = a taller bar with the name
// and the number inside (more room: Flat lies on the surface, Sunk is a well). A thin light line stands at the value.
class Slider : public ValueView {
 public:
  explicit Slider(float width = 120);
  enum Look { Plain, Text, Flat, Sunk };
  void setLook(Look l, std::string name = {});  // Text, Flat and Sunk write `name` at the left and the read-out at the right
  Look look() const { return fLook; }
  void setRead(std::string s);  // the read-out of a look with text inside (without it: `format`, else percent)
  const std::string& read() const { return fRead; }
  const std::string& name() const { return fName; }
  float pad() const { return fLook == Plain ? 7.f : 2.f; }  // the travel stops this far inside the ends
  // a slider that is a device's parameter shows what a dial shows: the red dot of its lane (hollow when the lane is
  // off), the modulators' range as a thin line along its lower edge and a dot where they hold it now
  void setMarks(const DialLook& l);
  // as on a dial: the hand takes it, lets it go (`onRelease` above is the older flag, hence the name), right-click
  std::function<void()> onPress, onLetGo;
  std::function<void(SkPoint)> onMenu;  // in window points
  const DialLook& marks() const { return fMarks; }
  // the value counts when the mouse lets go (onChange); onDrag tells what it would be meanwhile
  bool onRelease = false;
  std::string hintAt(SkPoint) const override;
  std::function<void(float)> onDrag;
  bool dragging() const { return fDragging; }
  bool number = false;  // no read-out next to it: a small number follows the knob while it is dragged (`format`, else percent)
  bool bipolar = false;  // its rest is the middle: the bar fills from there
  std::string describe() const override { return "Slider"; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;

 private:
  Look fLook = Plain;
  std::string fName, fRead;
  DialLook fMarks;
};

// A fader drawn in the family of the sliders: Narrow = a sunk groove with a thin line (F1), Bar = a flat bar that fills
// (F2). `r` is the travel, v 0..1 from the bottom, rest = where the fill starts (0 = the bottom, 0.5 = the middle).
enum class FaderKind { Narrow, Bar };
void drawFader(SkCanvas* c, const Theme& t, const SkRect& r, float v, float rest, FaderKind look, bool hot, bool on = true);

// ---- number with unit: drag up/down, arrows step, double-click or Enter to type
class NumberField : public View {
 public:
  NumberField(double value, double lo, double hi, std::string unit, int decimals = 1);
  double value() const { return fValue; }
  void setValue(double v, bool notify = false);
  double step = 0.1;
  Cursor cursorAt(SkPoint, uint32_t) const override { return fEditing ? Cursor::Text : Cursor::SizeV; }
  std::string hintAt(SkPoint) const override;
  std::function<void(double)> onChange;
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool key(const KeyEvent& e) override;
  bool text(const TextEvent& e) override;
  bool canFocus() const override { return true; }
  void focusChanged() override;
  bool editing() const { return fEditing; }
  std::string describe() const override { return "number"; }
  bool typing() const override { return fEditing; }
  void themeChanged() override { fP.reset(); }

 private:
  void commit();
  std::string shown() const;
  double fValue, fLo, fHi, fV0 = 0;
  std::string fUnit, fEdit;
  int fDec;
  bool fEditing = false, fDrag = false;
  float fY0 = 0;
  std::unique_ptr<skia::textlayout::Paragraph> fP;
  std::string fPKey;
};

// ---- single-line text field: caret, selection (Shift+arrows, drag, double-click word, Cmd/Ctrl+A), clipboard,
// input-method composing text (underlined) with the caret rectangle handed to the platform for the candidate window
class TextField : public View {
 public:
  explicit TextField(std::string text = "", std::string placeholder = "", float width = 180);
  const std::string& value() const { return fText; }
  void setValue(const std::string& t);
  void setPlaceholder(const std::string& t) { if (t != fPlaceholder) { fPlaceholder = t; fP.reset(); fPKey.clear(); invalidate(); } }
  std::function<void(const std::string&)> onChange, onEnter;
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool key(const KeyEvent& e) override;
  bool text(const TextEvent& e) override;
  bool canFocus() const override { return true; }
  void focusChanged() override;
  void wake(double now) override;
  void themeChanged() override { fP.reset(); }
  size_t caret() const { return fCaret; }
  void selectAll() { fAnchor = 0; fCaret = fText.size(); invalidate(); }  // what is typed next replaces it
  size_t anchor() const { return fAnchor; }
  const std::string& composing() const { return fComp; }
  std::string selected() const;
  bool typing() const override { return true; }
  std::string describe() const override { return fPlaceholder; }  // the field's name for tests and screen readers

 private:
  void layoutText(const Ctx& x);
  size_t indexAt(float px);
  float xOf(size_t i);
  void replaceSel(const std::string& s);
  void changed();
  void blinkRestart();
  std::string fText, fPlaceholder, fComp;
  size_t fCaret = 0, fAnchor = 0;
  float fScrollX = 0;
  bool fCaretOn = true, fDrag = false;
  std::unique_ptr<skia::textlayout::Paragraph> fP;
  std::string fPKey;
};

// ---- menus: a popup list with checks, shortcuts, separators and submenus that open on hover beside the row
struct MenuItem {
  std::string label;               // "-" = separator
  std::function<void()> run;
  std::string shortcut;            // shown on the right ("⌘C")
  bool check = false, checked = false, danger = false, disabled = false;
  std::vector<MenuItem> kids;      // submenu
  std::function<void()> preview;   // task WLP: arrow keys onto this row run it at once (hear presets live)
  std::function<void(bool on)> hover;  // the pointer or the arrow keys came onto this row (true) or left it (false, also when the menu closes)
  // task W1-C: what the web app's menus had
  bool head = false;               // a heading: the label only
  std::string sub;                 // a small second line
  bool keep = false;               // the menu stays open; a check mark turns over
  bool chips = false;              // the kids are small buttons in this row (checked = lit)
  std::vector<SkColor> swatches;   // a row of colours: swatch = the one in use
  SkColor swatch = 0;
  std::function<void(SkColor)> pick;
  // the web app's clip menu: a row of icon buttons over their names (the kids), icons in front of entries, switches
  bool icons = false;
  std::function<void(SkCanvas*, SkPoint, SkColor)> icon;  // paints it: canvas, centre, ink
  bool onOff = false;              // a switch at the right end, on when `checked`
  std::string tip;                 // what the entry does, as a tooltip
};
// returns the menu layer. from = the open layer it belongs to: that one stays open (default: the window just pressed)
View* openMenu(Window& w, std::vector<MenuItem> items, SkPoint at, View* from = nullptr);

// ---- scroll view: one content child, wheel/trackpad scroll, thin bar on the right
class ScrollView : public View {
 public:
  ScrollView();
  View* content() const { return fContent; }
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  bool dragsLayer(SkPoint p) const override;  // not from the scroll bar
  void paintOver(SkCanvas* c, const Ctx& x) override;
  float offset() const { return -scrollOff.y(); }
  void scrollTo(float y);

 private:
  View* fContent;
};

// ---- tabs: a row of tab buttons over one page at a time
class Tabs : public View {
 public:
  Tabs();
  View* addTab(const std::string& title);  // returns the page (add children to it)
  void select(int i);
  int selected() const { return fSel; }
  std::function<void(int)> onSelect;
  int count() const { return (int)fPages.size(); }

 private:
  View *fBar, *fBody;
  std::vector<Button*> fButtons;
  std::vector<View*> fPages;
  int fSel = -1;
};

// ---- the one button face (flat): used by Button, the frame bars, the track headers, the Mixer and the devices' channel strip
struct Face {
  bool on = false, hot = false, down = false, dim = false;
  bool lamp = false;     // on and shining: the colour at nearly full strength (class Lit, materials.h)
  SkColor onColor = 0;   // 0 = the theme's
  float radius = -1;     // -1 = the theme's
};
void flatFace(SkCanvas* c, const Theme& t, const SkRect& r, const Face& f);

// ---- dialog: modal panel with title, text and buttons (Enter = the last button, Escape = close)
View* openDialog(Window& w, const std::string& title, const std::string& body, std::vector<std::string> buttons,
                 std::function<void(int)> done);
// the same question small and beside the thing it is about (window points), without darkening the window; a press next to it
// = Escape. near empty (the thing is not in sight) = in the middle
View* openAsk(Window& w, const SkRect& near_, const std::string& title, const std::string& body, std::vector<std::string> buttons,
              std::function<void(int)> done);

// overlay pieces the Window makes itself
std::unique_ptr<View> makeTooltip(const std::string& text);
std::unique_ptr<View> makeToast(const std::string& text, int kind, std::vector<Window::NoteButton> buttons = {}, double seconds = 0);

}  // namespace fn::ui
