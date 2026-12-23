// Fortuan Native (task NTE): the keyboard piano window of the old web app (its tasks KBR, KBS and KQP). The computer's
// keys play the armed instrument tracks, or the selected one, at any time, with no clip open. The window shows which key
// plays which note (Piano with 1 to 5 rows, QWERTY, Pads), can be played with the mouse, moved, scaled, made compact or
// see-through, and hidden while the keys go on playing. Scale lock and chords as on Push.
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
int padOfPos(int pos);         // 0..15 (Z X C V at the bottom), -1
}  // namespace kp

class KeyPiano : public View {
 public:
  explicit KeyPiano(ArrangeScreen* a);
  bool on = false, power = true, shown = true;
  int mode = 0;            // 0 piano, 1 QWERTY, 2 pads, 3 the small Push (only while a pad controller is on)
  int rows = 1, octave = 3;
  bool compact = false, pin = false;
  kp::Cfg cfg;
  float unit[8] = {38, 720, 330, 24, 340, 256, 550, 340};  // the size per mode, per mode while compact, then both of the small Push
  float px = -1, py = -1;  // place in the window; -1 = not placed yet

  void toggle();           // the transport's keyboard button: on / off, or show it again when hidden
  void setOn(bool v);      // the same without the animation and the message: it goes and comes back with the song
  void setPower(bool on);
  void capsLock(bool on);  // Caps Lock switches the keyboard on too, for as long as it is lit
  bool active() const { return on || fCaps; }
  void hide();
  std::function<SkRect()> buttonRect;  // the transport's keyboard button in window points; empty = it is not shown
  Genie* genie() const { return fGenie; }
  bool keyEvent(const KeyEvent& e);  // true = a note, the octave or a release was played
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
  bool bare() const { return compact || pin; }  // no frame: only the tab with the handle at the top right
  View* head() const { return fHead; }
  View* body() const { return fBody; }
  void save() { if (onSettings) onSettings(); }

 private:
  SkSize fSizedFor = {0, 0};
  struct Held { int id; std::vector<std::pair<std::string, int>> notes; std::vector<int> pitches; };
  std::vector<std::string> targets() const;
  void changed();
  void flow(const std::function<void()>& change);  // shows or hides it through its button
  std::vector<MenuItem> scaleMenu(), chordMenu();
  ArrangeScreen* fA;
  Genie* fGenie = nullptr;
  std::vector<Held> fHeld;
  bool fCaps = false;
  std::string fNames[kp::kKeys + 1];
  View *fHead, *fBody, *fGrip, *fEdge;
  Toggle* fPower;
  Label *fInfo, *fOct;
  Button *fScale, *fScaleMore, *fChord, *fChordMore, *fDown, *fUp, *fMode[4], *fRows, *fCompact, *fPin, *fHide;
  bool fIconsOnly = false;
  void padsChanged(bool start);      // a pad controller came or went
  ctl::Hub* fHub = nullptr;
  MiniPush* fPads = nullptr;
  std::string fPadsName;             // "Push", "" = no pad controller is on
  bool fPadsPick = true;             // the small Push is what the user wants to see while there is one
  int fKeysAs = 0;
};
}  // namespace fn::ui
