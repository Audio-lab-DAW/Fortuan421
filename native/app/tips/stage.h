// Fortuan Native: Tips, the stage. It shows a function on the real thing (Ilja, 24 Dec 2026: "visualized with the actual real
// program mixed with your own visuals, so everything looks exactly like it does in the real program"): a window of its own
// inside the Tips window, with the app's own arrangement, headers, note editor and Mixer, a small song and no sound. A tip is a
// list of steps; a hand of ours goes there, presses, drags and holds keys, as real pointer and key events. So a tip can never
// show something the app does not do, and it changes with the app and its theme by itself.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "arrange/arrange.h"
#include "core/ui/view.h"
#include "platform/platform.h"

namespace fn::tips {

class Stage;
using Screen = ui::ArrangeScreen;
using At = std::function<SkPoint(Screen&)>;  // a point of the stage's window, asked for when the hand sets off
using Do = std::function<void(Screen&)>;

// what the hand does, one step after the other
class Act {
 public:
  Act& to(At p, double secs = 0.7);     // goes there
  Act& hold(uint32_t mods);             // these keys are down from now on (0 = none)
  Act& down(int clicks = 1, int button = 0);  // presses (button 1 = the right one)
  Act& up();
  Act& click(At p, int clicks = 1) { return to(std::move(p)).down(clicks).up(); }
  Act& drag(At p, double secs = 1.3, int button = 0) { return down(1, button).to(std::move(p), secs).wait(0.25).up(); }
  Act& key(Key k, uint32_t mods, Do run);  // a key: it lights up, and `run` does what its command does
  Act& keep(Key k, uint32_t mods = 0, Do run = {});  // a key that stays down until let()
  Act& let(Do run = {});
  Act& wait(double secs);
  Act& run(Do f);

  struct Step {
    enum Kind { To, Mods, Down, Up, Press, Keep, Let, Wait, Run } kind;
    At at;
    Do run;
    double secs = 0;
    uint32_t mods = 0;
    Key k = Key::Unknown;
    int clicks = 1, button = 0;
  };
  std::vector<Step> steps;
};

// one key or action of a tip's key line: a modifier, a key, or a word ("drag an edge")
struct Cap {
  uint32_t mod = 0;
  Key key = Key::Unknown;
  const char* word = nullptr;
};

struct Tip {
  const char* id;     // stays the same for good: "clip.stretch"
  const char* area;   // "Clips", "Tracks", "Mixer", "Automation", "Notes", "Time", "Live", "Tools"
  const char* title;
  const char* text;   // two lines at most; {Alt} and {Mod} are named as on this computer (Option, Command; Alt, Ctrl)
  std::vector<Cap> caps;
  SkSize size;        // the stage's window in points: small = everything large
  Do set;             // the song and the view before the hand comes
  std::function<void(Act&)> act;
  std::function<bool(Screen&)> proof;  // after the last step: the function did what the tip says (tests/tips_test.cpp)
  const char* command = nullptr;       // its command: the key line ends with that command's current key
};
const std::vector<Tip>& all();      // the order of the list (tips.cpp)
const Tip* find(const std::string& id);

// the pointer as the computer shows it, drawn at `at`, k times as large (the hand of the tips and of the tutorials)
void drawHand(SkCanvas* c, Cursor shape, SkPoint at, float k, float pixels);

class Stage : public ui::View {
 public:
  Stage();
  ~Stage() override;
  void show(const Tip* t);          // from its beginning; again and again until another one comes
  const Tip* tip() const { return fTip; }
  uint32_t held() const { return fMods; }        // the keys lit now
  bool pressed(Key k) const { return k != Key::Unknown && (k == fKeyNow || k == fKept); }
  bool anyKey() const { return fKeyNow != Key::Unknown || fKept != Key::Unknown; }
  bool pressing() const { return fDown; }
  std::function<void()> onKeys;     // one of the three changed
  Screen* screen() const { return fScr; }
  int rounds() const { return fRounds; }         // how often it has been shown to its end
  bool proved() const { return fProved; }        // the last round's proof
  bool ending() const { return fTip && fStep >= fAct.steps.size(); }  // the result stands there for a moment

  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool tick(double now) override;
  void themeChanged() override;
  std::string describe() const override { return fTip ? std::string("Tip: ") + fTip->title : "Tips"; }

 private:
  struct Inner;
  void build();
  void reset();
  void advance(double now);
  void send(PointerEvent::Kind k, int clicks = 1);
  void setMods(uint32_t m);
  void lay(double now);
  std::unique_ptr<Inner> fIn;
  Screen* fScr = nullptr;
  const Tip* fTip = nullptr;
  Act fAct;
  size_t fStep = 0;
  double fStepAt = -1, fDownAt = -1, fUpAt = -10, fKeyAt = -10;
  SkPoint fHand{0, 0}, fFrom{0, 0}, fGoal{0, 0};
  uint32_t fMods = 0;
  Key fKeyNow = Key::Unknown, fKept = Key::Unknown;  // fKept: down until let()
  uint32_t fKeptMods = 0;
  int fButton = 0;
  bool fDown = false, fProved = false, fFresh = false;
  int fRounds = 0;
  size_t fBase = 0;  // undo steps of the song as it was before the tip
};

}  // namespace fn::tips
