// Fortuan Native (task NUI stage 4): the basic widgets, drawn after the page's controls (button gradient and border,
// the blue "on" state, Inter text, amber units). The final materials (light engine, glass, dial screens) are stage 5:
// these are the shapes and behaviour those materials will dress. Every widget repaints only its own area.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "core/ui/anim.h"
#include "core/ui/dial_ruler.h"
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
  void setWeight(int w) { if (w != fWeight) { fWeight = w; fP.reset(); relayout(); } }
  void setColor(SkColor c) { fRole = Custom; fColor = c; fP.reset(); invalidate(); }
  std::function<SkColor(const Theme&)> colorFn;  // Custom colour that follows the theme / owner state
  void refresh() { fP.reset(); invalidate(); }    // the colour from colorFn changed
  Label& mono(bool m = true) { fMono = m; fP.reset(); relayout(); return *this; }    // a value or a number: digits of equal width
  Label& table(bool m = true) { fTable = m; fP.reset(); relayout(); return *this; }  // columns made with spaces, or code: the typewriter face
  Label& center() { fAlign = 1; fP.reset(); return *this; }
  Label& lines(int n) { fMax = n; fP.reset(); relayout(); return *this; }
  // task CTX: never wraps (names, values, button and menu text): one line, and an ellipsis only when there is no room at all
  Label& oneLine() { return lines(1); }
  // one line that has to be read whole (a dial's number): where it misses a little room it is set smaller, down to 80 %
  Label& snug() { fSnug = true; return lines(1); }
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
  bool fMono = false, fTable = false, fSnug = false;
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
  float cornerRadius() const override;  // a window's box has the theme's window corner; in the flat look no other box is rounder than a panel
  void setCornerRadius(float r) override { fRadius = r; invalidate(); }

 private:
  Fill fFill;
  float fRadius;
  bool fEdge;
};

// ---- push button (the page's `button`; `on` = the blue latched look of `button.on`)
// a control in a list of rows (Settings) at rest: one faint tint of the ink instead of a button's face or a dark well, so a
// page of them stays calm; under the pointer it gets its full look
SkColor quietFace(const Theme& t, bool hot = false);

class Button : public View {
 public:
  Button(std::string text, std::function<void()> onClick = {});
  void setText(const std::string& t);
  // A button whose press opens a list shows one small arrow after its words (Ilja's pick DD2, 26 Dec 2026). It is
  // drawn here, never typed: drop() switches it on, and a text that ends in " \u25BE" switches it on by itself (the
  // sign is taken out of the shown words; describe() still gives the text as it was set).
  Button* drop();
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
  bool quiet = false;    // in a list of rows: a faint tint until the pointer is on it (quietFace)
  bool menuMark = true;  // the corner mark; false = its menu only hides and renames it
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool key(const KeyEvent& e) override;
  bool canFocus() const override { return true; }
  bool enterPresses() const override { return true; }
  std::string describe() const override { return fSaid.empty() ? fLabel->text() : fSaid; }
  Label* label() const { return fLabel; }

 protected:
  Label* fLabel;
  View* fArrow = nullptr;  // the room of the list arrow
  std::string fSaid;       // the text as set, where it carried the arrow sign
  bool fPressed = false, fOn = false, fToggles = false;
  float fOutset = 3;
};
void drawListArrow(SkCanvas* c, SkPoint centre, SkColor ink);  // the one arrow of everything that opens a list

// a tick box, 0 = empty .. 1 = ticked (a Toggle's box; the Mixer's small channel draws its own)
void drawTick(SkCanvas* c, const Theme& t, const SkRect& r, float k, bool hot);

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
  bool enterPresses() const override { return true; }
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
  std::function<void()> onLook;                        // the value changed, however it was set
  bool canFocus() const override { return true; }
  bool key(const KeyEvent& e) override;
  virtual void valueChanged() {}
  // typing (core/ui/type_value.h): the number the control writes, where a click opens it (empty = nowhere), and the way there
  virtual SkRect numberRect() const { return SkRect::MakeEmpty(); }
  virtual std::string numberText() const { return format ? format(fV) : std::string(); }
  bool typeValue();                                    // opens the field; false = it has no number that can be typed
  virtual bool typed(const std::string& text);         // what the field says. false = nothing like it on its travel

 protected:
  virtual int stepsNow() const { return 0; }
  virtual void takeTyped(float v) { setValue(v, true); if (onDone) onDone(); }
  bool fTypeWait = false;                              // pressed on the number: a click opens it, a drag turns the control
  SkPoint fTypeP{0, 0};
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

// ---- dial (Ilja's picks, 24 Dec 2026; docs/native-ui/controls.md and design-language.md). Flat: no light, no screen.
// Every shape means one thing, so a dial is read before its name:
//   Cap    = cap and pointer, the standard. Small it is a trim.
//   Lead   = notch and ring: the big one, the control a device is played with (one for each device or group at most)
//   Scale  = cap and scale: it has fixed positions and clicks from one to the next, one mark for each
//   Count  = the number in the cap: whole numbers with too many steps to mark (a bare number; with a unit or a name it stays a cap)
//   Moved  = cap with its bar: an automation lane or a modulator moves it. The dial is what is set, the bar what it does now
//   Needle = a balance between two names (Dry and Wet, left and right): the hand points at the side that gets more
// Auto chooses from what the dial knows of itself (dryWet or setSides, steps, its size, its DialLook); setStyle() forces one.
// Three sizes only: lead 44, standard 30, trim 22 (a lead with its two lines is as high as the main dial was: 72). The size asked for is rounded to the nearest of them.
class Dial : public ValueView {
 public:
  explicit Dial(std::string name, float size = 30);
  std::string hintAt(SkPoint) const override;
  bool bipolar = false;  // its rest is the middle: the arc grows from the top
  bool rev = false;      // the arc grows from the right end (a ceiling: what is cut away, not what is let through)
  SkColor color = 0;     // value arc colour (0 = the theme's accent): a device's own colour
  enum Style { Auto, Cap, Lead, Scale, Count, Moved, Needle };
  static constexpr float kLead = 44, kStd = 30, kTrim = 22;
  static constexpr int kMarks = 12;  // a scale has a mark for each position up to here; more of them is a count
  static float sizeClass(float asked) { return asked >= 42 ? kLead : asked >= 27 ? kStd : kTrim; }
  // how wide a dial of this face and size stands (a needle: with the room of its two names, `sideChars` letters each)
  static float room(Style face, float size, size_t sideChars = 3);
  const std::string& read() const;  // the read-out as it stands under the dial (in the cap of a count)
  void setStyle(Style s);
  Style style() const { return fStyle; }
  Style face() const;  // the face it is drawn with
  // what the dial is for, where that changes how it is read
  int steps = 0;         // how many states it has (2 and up; 0 = smooth). It clicks from state to state
  bool endless = false;  // goes round and round: a closed ring, no gap
  bool dryWet = false;   // a mix dial: a needle between Dry and Wet
  void setSides(std::string left, std::string right);  // the two names a needle stands between
  const std::string& side(int i) const { return fSides[i ? 1 : 0]; }
  bool moved() const { return (fLook.lane && fLook.on) || fLook.mod; }
  float snapped(float v) const { return steps > 1 ? std::round(std::clamp(v, 0.f, 1.f) * (steps - 1)) / (steps - 1) : v; }
  float size() const { return fSize; }  // the diameter of its ring (its centre: the middle of its width, top + 2 + size / 2)
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  void refresh();  // the read-out and the face again (after `format`, `steps` or `dryWet` changed)
  void setName(const std::string& n);  // task NUI13: Remote Controls slots change what they control
  bool key(const KeyEvent& e) override;
  void setLook(const DialLook& l);
  const DialLook& look() const { return fLook; }
  float shown() const { return fLook.lane && fLook.on && !fDragging ? fLook.v : fV; }
  bool held() const { return fDragging; }
  std::string describe() const override { return "dial"; }
  SkRect numberRect() const override;
  std::string numberText() const override { return read(); }
  std::function<void()> onPress, onRelease;            // the hand takes it / lets go (moves in between come as onChange)
  std::function<void(SkPoint at)> onMenu;              // right click, window coordinates
  // while the hand turns it: how far the value has moved since the press, written in the cap, and a ruler that goes by
  // under the dial (dial_ruler.h): its marks stand at round values, the value is at the needle in the middle. Both only
  // then: an automated or modulated dial costs nothing extra.
  bool tick(double now) override;
  bool slowText = false;  // `format` asks a plug-in: the ruler is made from fewer of its words
  const std::vector<RulerMark>& ruler() const { return fRuler; }  // made when the hand begins to turn it
  float rulerPoints() const { return fSize >= kLead ? 260.f : fSize >= kStd ? 120.f : 100.f; }  // the whole travel on the ruler
  float rulerHalf() const { return fSize >= kLead ? 24.f : fSize >= kStd ? 16.f : 13.f; }       // how much of it shows, to each side
  void themeChanged() override;  // switched off (setEnabled): it fades to grey
  const std::string& turned() const { return fTurned; }
  static bool turnNumber;  // Settings > Look: that number
  static std::string change(const std::string& from, const std::string& to);  // "1.20 kHz", "2.80 kHz" -> "+1.6k"; "" = no numbers

 private:
  void takeTyped(float v) override;
  bool press(const PointerEvent& e, SkPoint p);
  int stepsNow() const override { return steps; }
  void valueChanged() override;
  void turnStart();
  void settle();  // the layout that belongs to its face
 protected:
  void bareFace();  // drawn by a class of its own: no labels, no room for a ring
 private:
  bool fOwnFace = false;
  Style fStyle = Auto;
  float fScrollAcc = 0;                                // wheel travel not yet turned into a click
  std::string fFrom, fTurned;                          // the read-out at the press; the change since then
  float fTurn = 0;                                     // 0 away .. 1 there
  bool fTurning = false;
  std::vector<RulerMark> fRuler;
  float fTickLeft = 0, fTickV = 0;                     // how far the ruler still has to go (points), the value it goes to
  double fTurnT = 0;
  void takeShown() { fV = shown(); }                   // the hand goes on from where the lane had it
  DialLook fLook;
  std::string fSides[2];
  float fAsked, fSize, fCap = 0, fTop = 0, fMinW = 0;  // the size class asked for; the ring drawn; a count's larger cap; the room over the name
  bool fLaid = false, fWasOn = true, fMovedFace = false;
  bool fBare = false;                                  // the read-out is a bare number ("16", "â2"): it can stand in a cap
  float fLastV = 0.5f;
  Glide fStep, fOn;                                    // a stepped pointer on its way to the next mark; the fade to grey when switched off
  Label *fName, *fValue;
};

// ---- horizontal slider (Ilja's picks, 24 Dec 2026; docs/native-ui/controls.md). One family, all flat: a bar on the well
// that fills in the control's colour, the number inside at its right end.
//   Plain  = the bar alone; its texts stand beside it (Settings rows, tool windows)
//   Text, Flat = the name inside the bar, for narrow places (18 and 24 points high)
//   Named  = a device's standard slider: the name in front of the bar, the number inside
//   Under  = a value that goes two ways from the middle: the number over a thin line that grows out of the middle mark
//   Blocks = a choice: one block for each of `options`, the chosen one filled. Without options it is an amount in
//            `steps` steps: the blocks fill up to the value and the number stands behind them
class Slider : public ValueView {
 public:
  explicit Slider(float width = 120);
  enum Look { Plain, Text, Flat, Named, Under, Blocks };
  void setLook(Look l, std::string name = {});  // every look but Plain writes `name` and the read-out
  Look look() const { return fLook; }
  void setRead(std::string s);  // the read-out of a look with text inside (without it: `format`, else percent)
  const std::string& read() const { return fRead; }
  const std::string& name() const { return fName; }
  SkColor color = 0;                 // what it fills with (0 = the theme's accent): a device's own colour
  int steps = 0;                     // how many states it has (2 and up; 0 = smooth): it clicks from one to the next
  std::vector<std::string> options;  // Blocks: what stands in each block
  float nameWidth = 0;               // Named, Under, Blocks: the room of the name in front (0 = what it needs). Sliders in one column share one
  bool quiet = false;                // Plain, Text: the empty part is a faint tint, not a dark well (quietFace)
  float numberRoom = 30;             // Blocks without options: the room of the number behind the blocks
  static float nameRoom(std::string_view name);  // about how wide a name is written, before anything is drawn
  float snapped(float v) const { return steps > 1 ? std::round(std::clamp(v, 0.f, 1.f) * (steps - 1)) / (steps - 1) : v; }
  SkRect bar() const;  // where its bar (its line, its blocks) is, in its own points; the travel stops 2 points inside each end
  // a slider that is a device's parameter shows what a dial shows: the red dot of its lane (hollow when the lane is
  // off), the modulators' range as a thin line along its lower edge and a short block where they hold it now
  void setMarks(const DialLook& l);
  // as on a dial: the hand takes it, lets it go (`onRelease` below is the older flag, hence the name), right-click
  std::function<void()> onPress, onLetGo;
  std::function<void(SkPoint)> onMenu;  // in window points
  const DialLook& marks() const { return fMarks; }
  SkRect numberRect() const override;
  std::string numberText() const override;
  // the value counts when the mouse lets go (onChange); onDrag tells what it would be meanwhile
  bool onRelease = false;
  std::string hintAt(SkPoint) const override;
  std::function<void(float)> onDrag;
  bool dragging() const { return fDragging; }
  bool number = false;  // Plain: no read-out next to it, so its number stands in the bar while it is dragged (`format`, else percent)
  bool bipolar = false;  // its rest is the middle: the bar fills from there
  bool fromEnd = false;  // its rest is the right end (a high cut): the bar fills from there
  std::string describe() const override { return "Slider"; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool key(const KeyEvent& e) override;
  bool tick(double now) override;
  void themeChanged() override;  // switched off (setEnabled): it fades to grey
  void hoverChanged() override { fHot = -1; invalidate(); }

 private:
  void takeTyped(float v) override;
  bool press(const PointerEvent& e, SkPoint p);
  int stepsNow() const override { return fLook == Blocks ? blocks() : steps; }
  void valueChanged() override;
  float nameCol() const;
  int blocks() const;
  SkRect block(int k) const;
  Look fLook = Plain;
  std::string fName, fRead;
  DialLook fMarks;
  int fHot = -1;
  bool fWasOn = true;
  mutable float fNumL = 0, fNumR = 0;  // where the number was written
  float fLastV = 0.5f;
  Glide fStep, fOn;  // the filled block on its way to the next one; the fade to grey when switched off
};

// A fader: Narrow = a sunk groove with a thin line (F1), Bar = a flat bar that fills
// (F2). `r` is the travel, v 0..1 from the bottom, rest = where the fill starts (0 = the bottom, 0.5 = the middle).
enum class FaderKind { Narrow, Bar };
void drawFader(SkCanvas* c, const Theme& t, const SkRect& r, float v, float rest, FaderKind look, bool hot, bool on = true);

// ---- number with unit: drag up/down, arrows step, a click or Enter to type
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
  bool quiet = false;  // no dark well and no outline until the pointer is on it (quietFace)
  std::string describe() const override { return "number"; }
  bool typing() const override { return fEditing; }
  void themeChanged() override { fP.reset(); }

 private:
  void commit();
  std::string shown() const;
  double fValue, fLo, fHi, fV0 = 0;
  std::string fUnit, fEdit;
  int fDec;
  bool fEditing = false, fDrag = false, fTurned = false;
  bool fAll = false;  // the old number is still marked: the first thing typed replaces it
  float fX0 = 0, fY0 = 0;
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
  bool quiet = false;  // no dark well and no outline until it is written in (quietFace)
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
  std::string shortcut;            // shown on the right ("⌘C"); "=clip.split" = the key that command has now (Window::menuKey)
  bool check = false, checked = false, danger = false, disabled = false;
  std::vector<MenuItem> kids;      // submenu
  std::function<void()> preview;   // task WLP: arrow keys onto this row run it at once (hear presets live)
  std::function<void(bool on)> hover;  // the pointer or the arrow keys came onto this row (true) or left it (false, also when the menu closes)
  // task W1-C: what the web app's menus had
  bool head = false;               // a heading: the label, and its `sub` in small lines under it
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
  std::string value;               // a read-out at the right end ("12%"), plain text
  float bar = -1;                  // 0..1: a thin bar under the words, to compare the rows of a list (-1 = none)
  SkColor barCol = 0;
  // what is drawn at the right end before the shortcut (small chips), so wide; lit = the row is the blue one
  float sideW = 0;
  std::function<void(SkCanvas* c, const Ctx& x, const SkRect& r, bool lit)> side;
  bool main = false;               // the one that counts among the checked ones: its row is tinted and its words are bold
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
// = Escape. near empty (the thing is not in sight) = in the middle. go: the last button's colour, red because most of these
// questions are about taking something away
View* openAsk(Window& w, const SkRect& near_, const std::string& title, const std::string& body, std::vector<std::string> buttons,
              std::function<void(int)> done, SkColor go = 0xffd2453f);  // colour: the red of taking away, as before in every theme

// overlay pieces the Window makes itself
std::unique_ptr<View> makeTooltip(const std::string& text);
std::unique_ptr<View> makeToast(const std::string& text, int kind, std::vector<Window::NoteButton> buttons = {}, double seconds = 0);

}  // namespace fn::ui
