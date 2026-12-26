// Fortuan Native: the preset picker, opened with a click on a device's preset name: a plain list that grows out of the
// preset's box and stands above the device ("K List", Ilja's pick of 25 Dec 2026: clean, compact, one with the box, and
// the device stays in sight while its presets are tried).
//   - every group's name stands on top, on as many lines as they need, so it is plain that there are others;
//   - the presets of the picked group under them, the picked one in blue; a long group scrolls;
//   - a step glides one row, short and quick, and never past its place. Another group is there at once.
// Ilja's rules (19 Dec 2026) are as before: Up / Down load each preset at once, so it is heard while the song plays;
// Left / Right go to the next group and load its first preset at once, too (Ilja, 26 Dec 2026); the mouse wheel and a
// click on a group's name only browse, what plays stays; a click on a
// preset loads it, on the picked one it also closes. Enter keeps the highlighted one, Esc puts the sound from before
// back, a click beside it keeps what plays. Everything loaded in one visit is one undo step.
// Settings > Look > Preset picker: PickerLook.
#pragma once
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/ui/anim.h"
#include "core/ui/view.h"
#include "devices/panel.h"

namespace skia::textlayout { class Paragraph; }
namespace fn { class TextKit; }

namespace fn::dev {

// Settings > Look > Preset picker
struct PickerLook {
  bool compact = false;  // smaller, fewer rows
  bool bounce = true;    // steps glide (off: there at once)
};
inline PickerLook pickerLook;
inline std::function<void()> pickerSettings;  // the gear in its foot: opens those settings

class PresetWheel : public ui::View {
 public:
  PresetWheel(DevicePanel& p, DeviceHost* host, SkSize win, SkRect box, SkRect device);  // box: the preset's name
  ~PresetWheel() override;
  // opens it above the device whose preset name is `box` (window points); null = the device has no presets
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
  // Row: rel rows from the picked one, empty when it is not in sight. Tab: rel = the group's number. Board: all of it
  // without the preset's box
  enum Part { None, Close, Gear, Save, More, Tab, Row, Board };
  SkRect rect(Part p, int rel = 0) const;
  int rows() const { return fRows; }      // how many presets are in sight at once
  bool under() const { return fUnder; }   // it hangs under the device: no room above it
  // how far the last step still has to go, in rows (the blue bar and the list)
  float gear() const { return fGear.at(now()); }  // how plain the gear is: kGearRest, kGearNear, 1 = the pointer is on it
  static constexpr float kGearRest = 0.16f, kGearNear = 0.55f;
  float slide() const { return std::fabs(fList.at(now()) - fTop) + std::fabs(fBar.at(now()) - (fPi - fTop)); }

 private:
  struct Hit {
    Part part = None;
    int rel = 0;
    bool operator==(const Hit& o) const { return part == o.part && rel == o.rel; }
  };
  struct Para { std::unique_ptr<skia::textlayout::Paragraph> p; float w = 0, h = 0, wide = 0; };

  void layTabs(const TextKit& tk);
  void place(SkRect device);
  void show(bool atOnce);          // the picked row is in sight, the bar and the list go there
  Hit hitAt(SkPoint p) const;
  SkRect put(SkRect r) const;      // from the picker's own units (from its corner) to the view's
  int count() const { return (int)fG[(size_t)fGi].at.size(); }
  void dirty();
  void turn(int d, bool groups);
  void load();
  void loadKey(bool repeat);       // after an arrow key: at once, or once a held key rests
  void aimGear(SkPoint p);         // the pointer is there: near the gear it comes out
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

  // where it stands, worked out once: the picker's own units start at its corner and are fZoom points each
  SkSize fWin;
  SkRect fBox;                     // the preset's box it grows out of
  SkPoint fAt{0, 0};
  float fZoom = 1, fW = 240, fHead = 30;
  int fRows = 10, fTop = 0;        // rows in sight; the first one of them
  bool fUnder = false;
  std::vector<SkRect> fTab;        // the groups' names

  ui::Glide fList, fBar, fOpen;    // the first row in sight; the blue bar, in rows from the top; how far it has grown
  ui::Glide fGear;                 // the gear is very faint until the pointer comes near (Ilja, 26 Dec 2026)
  bool fRan = false, fGearRan = false;
  double fLoadAt = 0;
  bool fStale = false;       // the window changed its size: it closes
  Hit fHot, fDown_;
  float fAcc = 0;
  mutable std::unordered_map<std::string, Para> fText;
};

}  // namespace fn::dev
