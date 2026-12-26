// Fortuan Native (task NUI stage 3): what the platform layer gives the app core, and what it calls on it.
// One thin layer per platform (mac/ Cocoa + CAMetalLayer + display link, win/ Win32 + DXGI + Direct3D 12, headless/ CPU
// raster for tests). The core never sees a platform type; the platform never draws. Each window owns ONE GPU surface and
// ONE frame clock tied to the display refresh; a frame is drawn only when the core says something changed.
#pragma once
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "include/core/SkRefCnt.h"

class SkFontMgr;

namespace fn {

enum Mod : uint32_t { kShift = 1, kCtrl = 2, kAlt = 4, kCmd = 8 };  // kCmd = Command on Mac, Windows key on Windows

// The shortcut modifier the user means by "Cmd/Ctrl": Command on Mac, Ctrl elsewhere.
#if defined(__APPLE__)
constexpr uint32_t kPrimary = kCmd;
#else
constexpr uint32_t kPrimary = kCtrl;
#endif

enum class Phase : uint8_t { None, Begin, Change, End };  // trackpad gestures and momentum scrolling

struct PointerEvent {
  enum Kind : uint8_t { Down, Up, Move, Leave } kind = Move;
  float x = 0, y = 0;  // logical points from the window's top-left (not pixels)
  int button = 0;      // 0 left, 1 right, 2 middle, 3 and up the side buttons (a view that did not ask for them gets 2: View::sideButtons)
  int clicks = 1;
  uint32_t mods = 0;
  int held = -1;       // with Down: the buttons that are down now, one bit each (1 << button); -1 = the platform does not say. It
                       // tells a second button beside a held one from a press whose release never came (Window::route)
};

struct ScrollEvent {
  float x = 0, y = 0;    // pointer position, points
  float dx = 0, dy = 0;  // points; positive dy = content moves down (natural scrolling already applied by the OS)
  bool precise = false;  // trackpad / precision touchpad (pixel deltas) vs. wheel notches
  Phase phase = Phase::None;
  bool momentum = false;
  uint32_t mods = 0;
  // made from a trackpad pinch (AppCore::pinch), zooms whatever the zoom key is. dy > 0 = the fingers spread = closer, as with
  // the wheel turned up: one rule for every view. Only views that say so get it (ui::View::pinches)
  bool pinch = false;
  // how much closer a pinch comes (1.02 = 2 %): at speed 1 exactly what the fingers do
  double pinchZoom(double speed = 1) const { return std::exp(dy * 0.01 * speed); }
};

struct PinchEvent {
  float x = 0, y = 0;
  float scale = 1;  // relative to the previous event (1.02 = 2 % bigger)
  Phase phase = Phase::None;
  uint32_t mods = 0;  // the keys held meanwhile
};

// Keys the core cares about by name; everything else arrives as text (TextEvent) or code 0.
// Letters A..Z and digits Num0..Num9 are contiguous (platform maps use Key(int(Key::A) + n)).
enum class Key : uint16_t {
  Unknown = 0, Escape, Enter, Tab, Backspace, Delete, Space, Left, Right, Up, Down, Home, End, PageUp, PageDown,
  A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
  Num0, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9, Plus, Minus, F11, Comma, F6, F1, Slash, Grave,  // Grave: the ` key, left of 1
  F9, F10, F12, Period,  // the keys Ableton Live and Bitwig use that the app had no name for (new names go at the end: tutorial.cpp reads the order)
  // the keys the shortcuts of other DAWs need (ease/key_sets.cpp)
  F2, F3, F4, F5, F7, F8, Insert, Semicolon, Quote, LeftBracket, RightBracket, Backslash,
  // the numeric keypad: only ever in KeyEvent::pad and in shortcuts, KeyEvent::key keeps the usual name (Enter, Plus ...)
  Pad0, Pad1, Pad2, Pad3, Pad4, Pad5, Pad6, Pad7, Pad8, Pad9, PadEnter, PadPlus, PadMinus, PadStar, PadSlash, PadPeriod,
  // what the side buttons of some mice send (arrange/mouse_tools.h), and the key between Shift and Z of European keyboards
  F13, F14, F15, F16, F17, F18, F19, F20, F21, F22, F23, F24, Iso
};
inline Key letterKey(char c) {  // 'a'..'z' / 'A'..'Z' / '0'..'9', else Unknown
  if (c >= 'a' && c <= 'z') return Key(int(Key::A) + (c - 'a'));
  if (c >= 'A' && c <= 'Z') return Key(int(Key::A) + (c - 'A'));
  if (c >= '0' && c <= '9') return Key(int(Key::Num0) + (c - '0'));
  return Key::Unknown;
}
inline char keyChar(Key k) {  // the shortcut's character ('A'..'Z', '0'..'9', '+', '-'), 0 for other keys
  if (k >= Key::A && k <= Key::Z) return char('A' + (int(k) - int(Key::A)));
  if (k >= Key::Num0 && k <= Key::Num9) return char('0' + (int(k) - int(Key::Num0)));
  if (k == Key::Plus) return '+';
  if (k == Key::Minus) return '-';
  return 0;
}

struct KeyEvent {
  bool down = true;
  bool repeat = false;
  Key key = Key::Unknown;
  uint32_t mods = 0;
  // the key's place whatever the layout (keyboard piano): 1..13 number row, 14..25 Q row, 26..36 A row, 37..46 Z row, 0 = another key
  uint8_t pos = 0;
  // pressed on the numeric keypad: which key there (Pad0 ... PadPeriod). A shortcut of the keypad key comes first, then `key`
  Key pad = Key::Unknown;
};
// The key at a place of the keyboard (KeyEvent::pos) as an American keyboard has it: for a shortcut on a layout, or with
// Shift, where the key gives a character that is no key of its own (Shift+1, the ( of a French keyboard)
inline Key keyAtPos(uint8_t pos) {
  static constexpr Key K[47] = {Key::Unknown, Key::Grave, Key::Num1, Key::Num2, Key::Num3, Key::Num4, Key::Num5, Key::Num6, Key::Num7, Key::Num8, Key::Num9, Key::Num0,
      Key::Minus, Key::Plus, Key::Q, Key::W, Key::E, Key::R, Key::T, Key::Y, Key::U, Key::I, Key::O, Key::P, Key::LeftBracket, Key::RightBracket,
      Key::A, Key::S, Key::D, Key::F, Key::G, Key::H, Key::J, Key::K, Key::L, Key::Semicolon, Key::Quote,
      Key::Z, Key::X, Key::C, Key::V, Key::B, Key::N, Key::M, Key::Comma, Key::Period, Key::Slash};
  return pos < 47 ? K[pos] : Key::Unknown;
}

// Committed text from the keyboard or an input method; composing (marked) text comes as TextEvent with composing=true.
struct TextEvent {
  std::string utf8;
  bool composing = false;
};

// Commands of the native menu bar (and the same shortcuts on every platform).
enum class Command : uint16_t {
  None = 0, About, OpenFile, Copy, Paste, ToggleHud, ToggleAnimation, MoreShapes, FewerShapes, FullScreen, Minimize, Quit,
  Cut, SelectAll, ShowGallery, ShowShapes, NextTheme, ZoomIn, ZoomOut, ZoomReset,
  Settings, Palette, StartScreen, TimeMachine, Performance, CheckUpdates, ShowArrangement,
  Undo, Redo, Save, Duplicate, Delete, SplitAtPlayhead, Glue, Benchmark, BenchmarkTrace,
  SaveAs, Export, ImportAudio,  // stage 16
  BringBack, SaveTemplate,
  FirstById = 1000  // task EASE: from here on AppCore::menuIds()[cmd - FirstById], a command of the registry
};

struct MenuItem {
  std::string title;  // empty = separator
  Command cmd = Command::None;
  Key key = Key::Unknown;  // shortcut key, with kPrimary (+ shift when shiftShortcut, + alt when altShortcut)
  bool shiftShortcut = false;
  bool altShortcut = false;
  std::vector<MenuItem> sub;  // not empty = a submenu that opens beside the item; cmd is None then
  // every key of the command as words ("Shift+M / X"), also keys without Cmd/Ctrl. For menu bars that only show the
  // key and leave the pressing to the app (Windows); "" = show `key`.
  std::string keyText;
};
struct Menu {
  std::string title;
  std::vector<MenuItem> items;
};

// GPU timing of one presented frame, filled by the platform's GPU backend.
struct FrameTiming {
  double cpuMs = 0;     // UI thread: core draw + Skia flush/submit
  double gpuMs = -1;    // GPU execution time when the backend reports it, else -1
  double intervalMs = 0;  // display-link time since the previous drawn frame
  // part of cpuMs: the UI thread waited this long for the display to hand out the next picture to draw into (Mac:
  // nextDrawable, which blocks while the GPU or the screen is behind); -1 = not measured on this platform
  double waitMs = -1;
};

// The pointer's shape. None = no wish of its own: the view above decides, an arrow at the end. Pen, Curve and Scissors are
// pictures of our own (cursorPicture), the rest are the system's.
enum class Cursor : uint8_t { None, Arrow, Point, Text, SizeH, SizeV, Grab, Grabbing, Cross, Copy, Move, No, Pen, Curve, Scissors, Stretch };
// Each platform keeps one entry per shape: size those tables with these, never with a number (Stretch was once added
// past the end of the Mac's table, and Shift over a clip's edge crashed the app). A new shape goes last: name it here.
constexpr int kCursors = (int)Cursor::Stretch + 1;
constexpr int kOwnCursors = kCursors - (int)Cursor::Pen;  // Pen and all after it are cursorPicture's
constexpr int ownCursor(Cursor c) { return (int)c - (int)Cursor::Pen; }  // below 0: a system shape
// a picture shape as 24 x 24 points of premultiplied RGBA at `scale`, with its hot spot in points; false = a system shape
bool cursorPicture(Cursor c, float scale, std::vector<uint32_t>& rgba, int& side, float& hotX, float& hotY);

// The window has no title bar: its buttons stand in the song tabs' row (Ilja, 23 Dec 2026). What the platform has there now,
// in points: free room at the row's two ends, and what the core draws itself (Windows; the Mac's buttons are its own).
struct WindowTop {
  float left = 0, right = 0;  // 0 and 0 = an ordinary title bar, full screen, or no window at all (tests, browser)
  bool menu = false;          // the button that opens the menu bar, at the left end of the room
  bool buttons = false;       // minimize, maximize and close, over the room at the right
  bool maximized = false;
};
// What is at a point of that row for the platform: empty places of it move the window.
enum class WindowPart : uint8_t { None, Drag, Minimize, Maximize, Close };

// Services the platform gives the core. Everything is called on the UI thread.
// a mouse that is connected, as the computer knows it (0 = unknown)
struct MouseDevice {
  uint16_t vendor = 0, product = 0;  // USB or Bluetooth ids
  std::string name;                  // what it calls itself
  bool asking = false;               // a receiver that is being asked which mouse is its own: look again in a moment
  bool operator==(const MouseDevice&) const = default;
};
// The keyboard in use: its shape, and what each key writes without Shift. By place: 1..46 as KeyEvent::pos, 47 the \ key of
// an American keyboard (on a European one the key left of Enter), 48 the key between the left Shift and Z
struct KeyboardInfo {
  enum Shape : uint8_t { Unknown, Ansi, Iso, Jis } shape = Unknown;
  std::string name;       // "Belgian", "" = the computer does not say
  std::string device;     // what the keyboard calls itself: "MX MCHNCL M"
  std::string label[49];  // UTF-8; empty = unknown
  bool operator==(const KeyboardInfo&) const = default;
};

class Host {
 public:
  virtual ~Host() = default;
  // the mice and the keyboard, for Settings > Shortcuts > Mouse tools. Read when asked; empty where nothing is known (tests, browser)
  virtual std::vector<MouseDevice> mice() { return {}; }
  virtual KeyboardInfo keyboard() { return {}; }
  virtual void requestFrame() = 0;  // something changed: draw at the next display refresh
  // The one call that may come from any thread: runs AppCore::engineReady() on the UI thread soon, without drawing.
  virtual void wakeFromThread() {}
  virtual void setClipboardText(const std::string& utf8) = 0;
  virtual std::string clipboardText() = 0;
  // opens an https page in the user's web browser; false = it could not (tests, headless, the browser build)
  virtual bool openUrl(const std::string& url) { return false; }
  // Opens the platform's file dialog; the callback gets the chosen paths (empty when cancelled).
  virtual void openFileDialog(std::function<void(std::vector<std::string>)> done) = 0;
  // stage 16: the platform's save dialog, starting with `suggested` (a file name, or a full path); the callback gets the
  // chosen path ("" = cancelled). Without one (tests, headless): the suggested name in the settings folder.
  virtual void saveFileDialog(const std::string& suggested, std::function<void(std::string)> done) {
    done(suggested.find_first_of("/\\") != std::string::npos ? suggested : settingsDir() + "/" + suggested);
  }
  virtual void setCursor(Cursor c) {}  // called only when the shape changes
  virtual void menusChanged() {}  // the menu bar's keys changed: build it again from AppCore::menusNow()
  virtual void toggleFullScreen() = 0;
  virtual WindowTop windowTop() { return {}; }  // a change: AppCore::windowTopChanged()
  virtual void windowTopHeight(float h) {}      // how high the tabs' row is now, points: the Mac centres its buttons in it
  virtual void popMenuBar(float x, float y) {}  // the whole menu bar as one menu at this window point (WindowTop::menu)
  virtual void minimize() = 0;
  virtual void quit() = 0;
  virtual void toFront() {}  // a question waits in the window: not minimised any more, in front of other apps
  virtual std::string settingsDir() = 0;  // own folder, never the Electron app's ("Fortuan Native")
  // The user's library (core/library.h): a folder a person finds and can copy to another computer. Tests and the browser keep
  // it with the settings; the apps have it in Music/Fortuan, where other music programs keep theirs too.
  virtual std::string libraryDir() { return settingsDir() + "/User Library"; }
  // The installed app that an update replaces: the .app on the Mac, the program's folder on Windows. "" = none (tests,
  // self-tests, browser): then the app never looks for updates.
  virtual std::string appPath() { return {}; }
  // Moves a file or an app to the Trash, where the user can still take it back; false = it stayed. Any thread.
  virtual bool moveToTrash(const std::string& path) { return false; }
  virtual bool appRunning(const std::string& path) { return false; }  // is the app at this path open? UI thread
  virtual bool programRuns(const std::string& name) { return false; }  // is a program of this name open ("Elgato Stream Deck")? UI thread
  virtual std::string updatesBy() { return {}; }  // who else keeps this copy up to date ("Microsoft Store"); "" = Fortuan itself
  virtual sk_sp<SkFontMgr> fontMgr() = 0;
  virtual std::string backendName() = 0;  // "Metal", "Direct3D 12", "CPU raster"
  virtual std::string buildLabel() { return ""; }  // which build this is beyond its version (the live preview: its commit); for reports
  virtual int systemDark() { return -1; }  // the computer's look: 1 dark, 0 light, -1 unknown. A change: AppCore::systemLookChanged()
  virtual int reduceMotion() { return -1; }    // the computer's "Reduce motion" (Windows: no animation effects): 1, 0, -1 unknown
  virtual int dimFlashing() { return -1; }     // the Mac's "Dim flashing lights". A change of either: AppCore::systemLookChanged()
  virtual void callLater(double seconds) {}    // one AppCore::timeUp() on the UI thread after this long, without a frame
  // on while the song plays or records: neither the display nor the computer goes to sleep by itself. Called on the UI thread, only on a change
  virtual void keepAwake(bool on) {}
  // The computer's volume keys go to SoundPage::volumeKey() while the app is in front; what that does not use goes on to the
  // computer. Called on the UI thread, only on a change.
  virtual void volumeKeys(bool on) {}
  virtual bool volumeKeysAllowed() { return true; }  // false: the computer wants to be asked first (the Mac: Accessibility)
  virtual void askVolumeKeys() {}
  virtual double displayHz() = 0;         // refresh rate of the window's display (0 unknown)
  // Where the text caret is (window points), so the input method's candidate window opens next to it. Optional.
  virtual void setTextInputRect(float x, float y, float w, float h) {}
  // task NUI13: a window point (points, top-left) as the plug-in panels place themselves: on the Mac points with a top-left
  // origin on the main screen, on Windows physical screen pixels. False where there is no screen (headless, browser).
  virtual bool screenPoint(float x, float y, double& sx, double& sy) { return false; }
};

}  // namespace fn
