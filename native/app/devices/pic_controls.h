// Fortuan Native: a device's controls on its picture, while its parameters are hidden (the web app's "Hover reveal" and
// "On the picture", picked with a right click on the twin button).
// Hover reveal: a clean picture with a line of values; the controls come up at its bottom while the mouse is over the device.
// On the picture: each control is a chip beside the part of the picture it changes, the rest is behind "More".
// One view over the picture. A chip has no value of its own: it shows and turns the panel's own dial, so automation,
// modulators, undo and the double click are the same. It paints only when a value, the size or the pointer changed.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "core/ui/anim.h"
#include "core/ui/view.h"
#include "modules/skparagraph/include/Paragraph.h"

namespace fn::dev {

class DevicePanel;

class CornerValue;
class PicControls : public ui::View {
 public:
  explicit PicControls(DevicePanel* p);
  static bool ready(const DevicePanel& p);  // this device's controls have a place on its picture
  void setMode(bool onPicture);
  bool onPicture() const { return fOnPic; }
  void setInside(bool in);  // the mouse came over the device or left it
  void changed();           // a value, a choice or the preset may be another one
  bool open() const { return fOpen; }  // the dock or the drawer shows

  // what shows now, in this view's points
  struct Spot { std::string what; SkRect r; };  // a parameter's key, "c:<choice>", "og", "preset", "prev", "next", "more", "page"
  std::vector<Spot> spots();

  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  bool hitSelf(SkPoint p) const override;
  bool dragsLayer(SkPoint p) const override { return !hitSelf(p); }
  Cursor cursorAt(SkPoint p, uint32_t) const override;
  void hoverChanged() override;
  bool tick(double now) override;
  void wake(double now) override;
  void themeChanged() override { fSize = {-1, -1}; }
  std::string describe() const override { return "picture controls"; }

 private:
  struct Text {
    std::string s;
    SkColor col = 0;
    std::unique_ptr<skia::textlayout::Paragraph> p;
    float w = 0;
  };
  struct Chip {
    std::string what, label;
    SkRect r = SkRect::MakeEmpty();
    bool docked = false;  // in the dock or the drawer, not on the picture
    std::string value;    // as last painted
    float at = -1;
    bool lit = false;
    Text tl, tv;
  };
  void build();   // which chips there are
  void place();   // where they are
  CornerValue* corner(const std::string& k) const;  // the Gain and the Mix (corner.h)
  void read(Chip& c);  // its value as it is now
  void run(Chip& c, SkPoint win);
  void show(bool on);
  int hit(SkPoint p) const;
  std::vector<std::string> onPictureKeys() const;
  float shape(Text& t, const std::string& s, SkColor col, float size, bool bold = false);  // its width
  void paintChip(SkCanvas* c, const ui::Ctx& x, Chip& k, bool hot);
  std::string line();
  SkRect lineRect() const;

  DevicePanel* fP;
  bool fOnPic = false, fInside = false, fOpen = false, fBuilt = false;
  std::vector<Chip> fChips;
  std::string fMade;               // what fChips was made for
  SkRect fDock = SkRect::MakeEmpty();
  SkSize fSize{-1, -1};
  SkPoint fPillAt{0, -1};
  std::string fLine;               // the line of values at rest
  Text fLineText;
  int fPage = 0, fPages = 1;
  int fHot = -1, fHeld = -1;
  float fHeldFrom = 0, fHeldV = 0, fAcc = 0;
  ui::Tween fFade;
  bool fTurn = false, fLeft = false;  // the fade starts with the next frame; the mouse left, the wait starts with the next one
  double fCloseAt = -1;
};

}  // namespace fn::dev
