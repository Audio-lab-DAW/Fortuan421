// Fortuan Native: the preset picker, opened with a click on a device's preset name. No box: the app goes dark behind it
// and the picker lies over it, with the picked preset in a quiet glass box on the preset name itself.
//   - the presets of the group stand above and below it as a drum: every row a little smaller, fainter and softer, so
//     the list fades out instead of ending (Ilja, 23 Dec 2026: "go into infinity", see more presets at once);
//   - the other groups stand left and right as columns that get smaller like a row of pillars; the middle cell of each
//     is the preset one would land on;
//   - all groups are tabs on a ruler above; a click on a tab or a column turns the drum there group by group;
//   - a ladder of marks beside the drum counts the presets, a longer mark every fourth;
//   - every step lands with a small bounce.
// Ilja's rules (19 Dec 2026) are as before: Up / Down load each preset at once, so it is heard while the song plays;
// Left / Right change the group and load nothing; the mouse wheel, the tabs and the columns only browse; a click on a
// preset loads it, on the picked one it also closes. Enter keeps the highlighted one, Esc puts the sound from before
// back, a click beside it keeps what plays. Everything loaded in one visit is one undo step.
// Settings > Look > Preset picker: PickerLook.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/ui/anim.h"
#include "include/core/SkImage.h"
#include "core/ui/view.h"
#include "devices/panel.h"

namespace skia::textlayout { class Paragraph; }
namespace fn { class TextKit; }

namespace fn::dev {

// Settings > Look > Preset picker
struct PickerLook {
  bool compact = false;  // smaller, fewer rows and columns
  bool columns = true;   // the other groups beside the drum
  bool soft = true;      // far rows and columns out of focus (off: they only fade)
  bool ticks = true;     // the ladder of marks and the marks on the ruler
  bool bounce = true;    // steps land with a bounce (off: at once)
  float dim = 0.46f;     // how dark the app goes behind it, 0 .. 0.8
};
inline PickerLook pickerLook;
inline std::function<void()> pickerSettings;  // the gear beside the tabs: opens those settings

class PresetWheel : public ui::View {
 public:
  PresetWheel(DevicePanel& p, DeviceHost* host, SkSize win, SkPoint anchor);
  ~PresetWheel() override;
  // opens it with the picked preset over `box` (window points); null = the device has no presets
  static PresetWheel* open(DevicePanel& p, DeviceHost* host, SkRect box);

  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  bool key(const KeyEvent& e) override;
  bool tick(double now) override;
  void wake(double now) override;
  void hoverChanged() override;
  void themeChanged() override;
  Cursor cursorAt(SkPoint local, uint32_t mods) const override;
  std::string describe() const override { return "preset wheel"; }
  std::string hintAt(SkPoint) const override;

  const std::string& group() const { return fG[(size_t)fGi].name; }
  int highlighted() const { return fG[(size_t)fGi].at[(size_t)fPi]; }  // its place in the device's list
  // Row: rel rows from the picked one, in the column `col` groups away (0 = the drum). Group: the middle cell of the
  // column `rel` groups away. Tab: rel = the group's number.
  enum Part { None, Close, Gear, Save, More, Tab, Group, Row };
  SkRect rect(Part p, int rel = 0, int col = 0) const;
  int rowsAbove() const { return fUp; }   // how many rows the drum can show above and below the picked one
  int rowsBelow() const { return fDown; }
  int columnsLeft() const;                // how many groups stand beside the drum now
  int columnsRight() const;
  bool gliding() const { return fGoal >= 0; }

 private:
  struct Hit {
    Part part = None;
    int rel = 0, col = 0;
    bool operator==(const Hit& o) const { return part == o.part && rel == o.rel && col == o.col; }
  };
  struct Slot { float y = 0, s = 1, o = 1, soft = 0; };  // a row d steps from the middle: centre, size, strength, blur
  struct Pillar { float x = 0, s = 1, o = 1, soft = 0; };
  struct Step {  // a step that lands with a bounce: runs from `from` to 0
    float from = 0;
    double t0 = 0, dur = 0;
    void start(float f, double now, double d);
    bool running(double now) const { return dur > 0 && now < t0 + dur; }
    float phase(double now) const { return running(now) ? (float)((now - t0) / dur) : 1.f; }
    float at(double now) const;
  };
  struct Para { std::unique_ptr<skia::textlayout::Paragraph> p; float w = 0, h = 0, wide = 0; };

  void measure();  // the slots and pillars for this window and these settings
  void makeVeil();
  Hit hitAt(SkPoint p) const;
  SkRect put(SkRect r) const;  // from the picker's own units (around the anchor) to the view's
  void span(int n, int up, int down, int& above, int& below) const;  // rows of a group of n around its middle, no preset twice
  float strength(int d, int most) const;  // of a row d steps away where `most` rows have room: the last ones fade out
  int tabCount() const { return (int)fG.size(); }
  void layTabs(const TextKit& tk);  // every tab as wide as its name, all a little narrower when they have no room
  void dirty(bool groups);
  void turn(int d, bool groups);
  void glide(int group, int row);  // to a group, one step at a time; row >= 0: then to that preset, loaded
  void arrive();                   // a key or the wheel during a glide: there at once
  void load();
  void revert();
  void close();
  DevicePanel* panel() const;  // null once another track or device stands there
  void act(Hit h);
  Para& para(const TextKit& tk, const std::string& s, float size, int weight, float width) const;

  DeviceHost* fHost;
  std::weak_ptr<int> fLife;  // the host is still there
  std::string fId, fTrack, fType;
  std::vector<PresetGroup> fG;
  int fGi = 0, fPi = 0;
  bool fUntouched = false;   // no preset plays and nothing was turned: the first Up / Down starts at the first one
  bool fOwn = false;         // it comes from one of the user's own presets: "..." offers Rename and Delete
  bool fPressed = false, fArmed = false, fLoaded = false, fPending = false;
  fm::Value fWas;            // the device as it was
  DeviceState fWasState;

  // the look, measured once: the picker's own units have the anchor at 0,0 and are fZoom points each
  SkSize fWin;
  SkPoint fAnchor;
  float fZoom = 1;
  PickerLook fLook;
  std::vector<Slot> fV;      // [0] = the middle
  std::vector<Pillar> fH;
  int fUp = 0, fDown = 0, fColRows = 0, fFitL = 0, fFitR = 0;
  float fReachUp = 30, fReachDown = 30, fTabRoom = 600;
  std::vector<float> fTabX;  // the tabs' edges, one more than there are tabs

  Step fStepY, fStepX;       // in rows / groups
  ui::Tween fChip, fOpen;    // the chip under the tabs (in tabs), the fade when it opens
  bool fRanX = false, fRanY = false, fRanOpen = false;
  int fGoal = -1, fGoalRow = -1, fGlideDir = 0;
  double fGlideAt = 0, fLoadAt = 0;
  bool fStale = false;       // the window changed its size: it closes
  Hit fHot, fDown_;
  float fAcc = 0;
  mutable std::unordered_map<std::string, Para> fText;
  sk_sp<SkImage> fVeil;      // the dark behind it
};

}  // namespace fn::dev
