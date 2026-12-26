// Fortuan Native (task NTE): the keyboard piano window of the old web app (its tasks KBR, KBS and KQP). The computer's
// keys play the armed instrument tracks, or the selected one, at any time, with no clip open. The window shows which key
// plays which note (Piano with 1 to 5 rows, QWERTY, Pads), can be played with the mouse, moved, scaled, made compact, and
// hidden while the keys go on playing. While the pointer is away only the keys show, a little see-through; near them the row
// with the buttons comes out above the keys, which stay where they are (Ilja, 23 Dec 2026). Scale lock and chords as on Push.
// AppCore gives it every key before the shortcuts; keys go by their place on the keyboard (KeyEvent::pos), so every
// language layout plays the same shape. Played notes go to the engine and to Capture (midiwin::Hub::noteOn).
#pragma once
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "core/ui/widgets.h"

namespace fn::ctl { class Hub; }

namespace fn::ui {
class ArrangeScreen;
class MiniPush;  // the pads of a Push, Launchpad or APC (mini_push.h)

class Genie;  // the window being sucked into its button (genie.h)

namespace kp {  // pure parts, tested on their own
struct ScaleDef { const char *id, *name; std::vector<int> notes; };
struct ChordDef { const char *id, *name; std::vector<int> degrees, fixed; };  // degrees: in the scale (empty = always the same shape)
const std::vector<ScaleDef>& scales();
const std::vector<ChordDef>& chords();
struct Cfg {
  bool lock = false, inKey = true, fixed = false;
  int root = 0, scale = 0;
  int layPiano = 0, layQwerty = 1;  // piano style, 4ths, 3rds, octaves
  int chord = -1, chordLast = 0, voicing = 0, inversion = 0;
};
constexpr int kKeys = 46;  // places: 1..13 number row, 14..25 Q row, 26..36 A row, 37..46 Z row; 0 = none of them
// the note offset from the octave's C for every place (index 0 unused); kNone = plays nothing
constexpr int kNone = -1000;
std::vector<int> keyMap(const Cfg& c, bool piano);
bool inScale(const Cfg& c, int pitch);
std::vector<int> chordNotes(const Cfg& c, int pitch);
int posOfKey(Key k);           // the US place of a key without a position (tests, old events)
const char* posName(int pos);  // the US letter
int placeOf(const KeyEvent& e);  // where the key is; 0 = no letter, number or sign key (the number pad's keys never are)
int padOfPos(int pos);         // 0..15 (Z X C V at the bottom), -1
}  // namespace kp

class KeyPiano : public View {
 public:
  explicit KeyPiano(ArrangeScreen* a);
  // the computer's keys play notes, and the window shows. The window only shows while they play (Ilja, 26 Dec 2026): it goes
  // when they stop, and showing it switches them on. It can be hidden while they go on playing.
  bool play = false, shown = false;
  int mode = 0;            // 0 piano, 1 QWERTY, 2 pads, 3 the small Push (only while a pad controller is on)
  int rows = 1, octave = 3;
  bool compact = false;
  kp::Cfg cfg;
  float unit[8] = {38, 720, 330, 24, 340, 256, 550, 340};  // the size per mode, per mode while compact, then both of the small Push
  float px = -1, py = -1;  // place in the window; -1 = not placed yet

  void togglePlay();       // the transport's button: the keys play notes / are shortcuts, and no window
  void setPlay(bool v);
  void toggleWindow();     // the small one beside it: shows or hides the window, with its animation
  void setAway(bool v);    // no song is open: neither, until the next song
  void capsLock(bool on);  // Caps Lock switches both on too, for as long as it is lit
  bool active() const { return !fAway && (play || fCapsPlay); }      // the keys play
  bool visible() const { return !fAway && (shown || fCapsWin); }     // the window shows
  void hide();
  std::function<SkRect()> buttonRect;  // where the window hides to: its button in the transport bar, in window points; empty = it is not shown
  Genie* genie() const { return fGenie; }
  bool keyEvent(const KeyEvent& e);  // true = it is the piano's: a note, the octave, a release, or a key without a note
  // While the keys play, every letter, number and sign key is the piano's alone, also one without a note (Ilja, 26 Dec 2026:
  // "it should be dedicated to playing the keyboard and not have multiple shortcuts through each other"). With Cmd, Ctrl or
  // Alt they are shortcuts as ever. Settings > Shortcuts > Advanced lets some through:
  bool shiftKeys = false;            // Shift + a key runs the shortcut of the key alone
  std::string keepKeys;              // these stay shortcuts and play nothing: "AFK"
  bool owns(const KeyEvent& e) const;  // this press is the piano's and no shortcut
  bool shiftRuns(const KeyEvent& e) const;  // this press with Shift is the shortcut of the key alone
  std::function<bool(const KeyEvent&)> onSilent;  // a key without a note was pressed; true = the user was told, don't ask again
  void releaseAll();
  std::vector<int> lit() const;
  std::string settings() const;
  void apply(const std::string& json);
  std::function<void()> onSettings, onState;  // save; the transport button's light
  SkSize sizedFor() const { return fSizedFor; }  // the window's size at the last refresh()
  void refresh();                    // the head's texts, the size and the picture
  void press(int id, int pitch, float vel, bool chord = true);
  void release(int id);
  void setUnit(float u);
  void moveTo(float x, float y, bool snap);
  int pitchOf(int off) const { return octave * 12 + off; }
  int snapIn(int off) const;         // a dimmed key plays the nearest note of the key below it
  int keys() const { return mode == 3 ? fKeysAs : mode; }  // what the computer's keys play: beside the small Push as before it
  bool act() const { return cfg.lock && keys() != 2; }
  int sizeAt() const { return mode == 3 ? (compact ? 7 : 6) : mode + (compact ? 3 : 0); }
  float curUnit() const { return unit[sizeAt()]; }
  void setHub(ctl::Hub* hub);        // the controllers; null before they go
  MiniPush* pads() const { return fPads; }
  SkSize bodySize() const;
  std::string keyName(int pos) const { return fNames[pos]; }
  std::string noteLabel(int pitch) const;
  void paint(SkCanvas* c, const Ctx& x) override;
  bool hitSelf(SkPoint p) const override;
  void covers(std::vector<SkRRect>& out) const override;
  void pointerAt(SkPoint win) override;
  void wake(double now) override;
  bool tick(double now) override;
  void stilled() override;
  // the row with the buttons: 1 = out, 0 = only the keys
  float shown01() const { return fShow; }
  float eased() const { return fShow * fShow * (3 - 2 * fShow); }
  SkRect panel() const;                 // what there is of the window now, local points
  View* head() const { return fHead; }
  View* body() const { return fBody; }
  void save() { if (onSettings) onSettings(); }

 private:
  SkSize fSizedFor = {0, 0};
  struct Held { int id; std::vector<std::pair<std::string, int>> notes; std::vector<int> pitches; };
  std::vector<std::string> targets() const;
  void changed();
  bool nearIt(SkPoint win) const;    // the pointer is on the window or close to it
  bool inUse() const;                // something in it is being dragged or held
  void open(bool out);               // brings the row out or puts it away
  void setShow(float s);
  void sayOn();                      // what the keys play now
  void flow(const std::function<void()>& change);  // shows or hides it through its button
  std::vector<MenuItem> scaleMenu(), chordMenu();
  ArrangeScreen* fA;
  Genie* fGenie = nullptr;
  std::vector<Held> fHeld;
  bool fTold = false;                // onSilent said something since the keys were switched on
  bool fCaps = false, fCapsPlay = false, fCapsWin = false, fAway = false;  // what Caps Lock holds on, until it goes out or is overruled
  std::string fNames[kp::kKeys + 1];
  View *fHead, *fBody, *fGrip, *fEdge;
  Toggle* fPower;
  Label *fInfo, *fOct;
  Button *fScale, *fScaleMore, *fChord, *fChordMore, *fDown, *fUp, *fMode[4], *fRows, *fCompact, *fHide;
  bool fIconsOnly = false;
  float fShow = 0, fWant = 0;
  double fLast = 0, fAwayAt = -1;    // the last step of the slide; when the row goes, -1 = it stays
  SkRect fRest = SkRect::MakeEmpty();  // the window while the pointer is away
  void padsChanged(bool start);      // a pad controller came or went
  ctl::Hub* fHub = nullptr;
  MiniPush* fPads = nullptr;
  std::string fPadsName;             // "Push", "" = no pad controller is on
  bool fPadsPick = true;             // the small Push is what the user wants to see while there is one
  int fKeysAs = 0;
};
}  // namespace fn::ui
