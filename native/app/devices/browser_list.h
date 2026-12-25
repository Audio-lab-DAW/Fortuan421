// Fortuan Native: the lists of the Browser that can hold thousands of things (presets, favourites, tagged things).
// One view draws only the rows that show; there are no views per row. Headings group the rows; the rows run over as many
// columns as fit, or they are cards with small or large pictures. A row: a small picture of its device (a sample: its wave), the name, where it comes from, its colour dots
// (tags) and a star (a favourite).
#pragma once
#include <utility>
#include <cmath>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "devices/catalog.h"
#include "include/core/SkPicture.h"

namespace fn::dev {

struct BrowseItem {
  enum Kind { Device, Preset, Sound, Saved } kind = Device;  // Saved: a chain, a track or a channel in the user's library
  const DeviceDef* def = nullptr;  // Sound: null
  std::string preset;              // Preset: its id, or kOwnPreset + name
  std::string path;                // Sound, Saved: its file
  std::vector<const DeviceDef*> defs;  // Saved: the devices in it that are known here
  std::string key;                 // Tags' key; Sound: its path
  std::string name, sub;           // sub: the device of a preset, what a sample is
  std::string group;               // Preset: its sound group
  std::string find;                // lower case, what a search looks through
  std::string raw;                 // a plug-in's preset: its own name, when it is shown with a tidier one
  std::string peaks;               // Sound: its small wave
  bool fav = false;
  unsigned tags = 0;               // tagBit()s
};

// The corners and the picked row of everything in the Browser (its Files and Samples pages too). The flat design language
// (docs/native-ui/design-language.md) has corners of 1 on marks and pictures, 2 on rows and cards; what is picked stands on a
// tint of the accent inside one line of it, a place that is open (a filter, a folder at the left) is solid. The other themes
// keep the corners each part always had.
void drawBrowseRow(SkCanvas* c, const ui::Theme& t, const SkRect& r, bool picked, bool hot, float own = 5);
void drawBrowsePlace(SkCanvas* c, const ui::Theme& t, const SkRect& r, bool on, bool hot, float own = 5);
inline SkColor browsePlaceInk(const ui::Theme& t, bool on, SkColor off) { return on ? (t.flat ? t.onAccent : t.ink) : off; }

enum class BrowseView { List, Small, Large };  // rows, cards with small pictures, cards with large ones

// something that is clicked but can also be dragged away: 1 it moves (after 6 points), 2 let go, 0 neither
struct Grab {
  bool held = false, moving = false;
  SkPoint at{0, 0};
  void down(const PointerEvent& e) { held = true; moving = false; at = {e.x, e.y}; }
  int step(const PointerEvent& e) {
    if (e.kind == PointerEvent::Down) held = moving = false;
    if (!held) return 0;
    if (e.kind == PointerEvent::Up) { held = false; return std::exchange(moving, false) ? 2 : 0; }
    if (e.kind == PointerEvent::Move) moving = moving || std::hypot(e.x - at.x(), e.y - at.y()) > 6;
    return moving ? 1 : 0;
  }
};

class BrowseList : public ui::View {
  Grab fGrab;
  BrowseItem fHeld;
 public:
  struct Section { std::string name; SkColor color = 0xff8a93a6; std::vector<BrowseItem> items; };
  void set(std::vector<Section> s);
  void setView(BrowseView v);
  BrowseView view() const { return fView; }
  std::function<uint64_t()> picsVersion;  // grows when a device got another picture (a plug-in's): the kept ones are drawn again
  size_t count() const { return fFlat.size(); }
  const std::vector<Section>& sections() const { return fS; }
  const BrowseItem* at(int i) const { return i >= 0 && i < (int)fFlat.size() ? &fS[(size_t)fFlat[(size_t)i].s].items[(size_t)fFlat[(size_t)i].i] : nullptr; }
  int selected() const { return fSel; }
  void select(int i);
  int next(int dx, int dy) const;  // the row that way from the selected one, -1 = none
  void mark(const std::string& key, bool fav, unsigned tags);  // a row's star and dots changed
  SkRect row(int i) const;         // local points
  SkRect star(int i) const;
  SkRect dot(int i) const;
  std::function<void(int i, int clicks)> onClick;
  std::function<void(const BrowseItem&, int phase, SkPoint win)> onDrag;  // held and moved: 1 it moves, 2 let go
  std::function<void(int i)> onStar;
  std::function<void(int i, SkPoint at)> onDot, onMenu;  // window points
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void hoverChanged() override;
  void laidOut() override;
  void wake(double now) override;
  std::string helpAt(SkPoint p, SkRect* area) const override;
  std::string describe() const override { return "browser list"; }
  static constexpr float kRow = 34, kHead = 26, kCol = 270, kGap = 10;  // a row holds a picture of 52 x 30
  static SkSize card(BrowseView v) { return v == BrowseView::Large ? SkSize{124, 100} : SkSize{100, 82}; }
  float line() const { return fView == BrowseView::List ? kRow : card(fView).height() + 6; }  // from one row to the next

 private:
  struct Place { int s, i, line, col; };  // line: rows from the section's first
  int hit(SkPoint p) const;
  void place();
  float colGap() const { return fView == BrowseView::List ? kGap : 6; }
  void picture(SkCanvas* c, const ui::Ctx& x, const BrowseItem& it, const SkRect& r);
  BrowseView fView = BrowseView::List;
  uint64_t fPicsV = 0;
  bool fPlace = false;
  std::vector<Section> fS;
  std::vector<Place> fFlat;
  std::vector<float> fTop;                 // the sections' headings
  std::vector<int> fFirst;                 // their first rows in fFlat
  int fCols = 1, fSel = -1, fHot = -1;
  float fW = 0;
  std::map<std::string, sk_sp<SkPicture>> fPics;  // drawn once per device (a card: per preset) and theme
  std::string fPicsOf;
};

// a narrow list to narrow the big one: names with how many there are, one of them (or "All") on
class FacetList : public ui::View {
 public:
  struct Row { std::string id, name; int n = 0; SkColor color = 0; };  // id "" = all; color 0 = no dot
  void set(std::vector<Row> rows, const std::string& on);
  const std::vector<Row>& rows() const { return fR; }
  const std::string& on() const { return fOn; }
  SkRect row(int i) const { return SkRect::MakeXYWH(0, i * kRow, bounds().width(), kRow); }
  std::function<void(const std::string& id)> onPick;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void hoverChanged() override { if (!hovered() && fHot >= 0) { fHot = -1; invalidate(); } }
  std::string describe() const override { return "browser filter"; }
  static constexpr float kRow = 22;

 private:
  std::vector<Row> fR;
  std::string fOn;
  int fHot = -1;
};

// a tab for favourites or one tag: a round pill in its own colour, so it is no part of the plain tabs beside it (in the flat
// look a box with one line in that colour, filled with it while it is open)
class MarkTab : public ui::View {
 public:
  MarkTab(const std::string& name, SkColor col, bool star, std::function<void()> click);
  void set(const std::string& name, int n);
  void setOn(bool on);
  bool on() const { return fOn; }
  void rename();                       // the name becomes a text field in its place; Enter or a click elsewhere keeps it
  bool renaming() const { return fEdit && !fEdit->hidden(); }
  std::function<void(const std::string&)> onName;  // set = it can be renamed
  std::function<void()> onRight;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  void wake(double now) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool key(const KeyEvent& e) override;
  bool canFocus() const override { return true; }
  std::string describe() const override { return fName->text(); }

 private:
  SkColor ink(const ui::Theme& t) const;
  void named(bool keep);
  ui::Label *fName, *fN;
  ui::TextField* fEdit = nullptr;
  bool fEndEdit = false;
  SkColor fCol;
  bool fStar, fOn = false;
  std::function<void()> fClick;
};

void drawBrowserStar(SkCanvas* c, SkPoint o, float r, SkColor col, bool full);
void drawTagDots(SkCanvas* c, SkPoint last, float r, unsigned tags);  // overlapping, the last one at `last`
float tagDotsWidth(unsigned tags);                                    // what they take left of a single one
void drawTagDot(SkCanvas* c, SkPoint o, float r, SkColor col, bool full);

}  // namespace fn::dev
