// Fortuan Native: the lists of the Browser that can hold thousands of things (presets, favourites, tagged things).
// One view draws only the rows that show; there are no views per row. Headings group the rows (a click folds one); the rows
// run over as many columns as fit (Overview), they are lines of a table (List), cards with pictures (Pictures) or one strip
// that runs sideways (Gallery); see browse_look.h. A row: a small picture of its device (a sample: its wave), the name, where it comes from, its colour dots
// (tags) and a star (a favourite).
#pragma once
#include <utility>
#include <cmath>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "devices/browse_look.h"
#include "devices/catalog.h"
#include "include/core/SkPicture.h"

namespace fn::dev {

struct BrowseItem {
  // Saved: a chain, a track or a channel in the user's library. Own: a thing of one of the app's pages (a folder, a song, a
  // clip), which draws its picture itself (ItemPics::own)
  enum Kind { Device, Preset, Sound, Saved, Own } kind = Device;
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
  int id = -1;                     // Own: its number on its page
};

inline constexpr SkColor kStarCol = 0xffffd166;  // colour: a favourite's star is the same yellow everywhere

// the pictures of things, kept as drawing commands: once per device (large ones: per preset), width and theme
class ItemPics {
 public:
  std::function<uint64_t()> version;  // grows when a device got another picture (a plug-in's): the kept ones are drawn again
  std::function<bool(SkCanvas*, const ui::Ctx&, const BrowseItem&, const SkRect&)> own;  // a page's own pictures; false = the plain one
  // row = a small one in a line: never a preset's own curve, at most two devices of a chain
  void draw(SkCanvas* c, const ui::Ctx& x, const BrowseItem& it, const SkRect& r, bool row);

 private:
  std::map<std::string, sk_sp<SkPicture>> fPics;
  std::string fTheme;
  uint64_t fV = 0;
};

// one line of text, an ellipsis when it does not fit; returns its width. align: 0 left, 1 middle, 2 right
float browseWords(SkCanvas* c, const ui::Ctx& x, const std::string& s, float px, float cy, float w, float size, SkColor col, int weight = 400, int align = 0);

// The picked row of everything in the Browser (its Files and Samples pages too), as Ilja chose it on 26 Dec 2026
// (docs/native-ui/design-language.md "The Browser"): solid in the accent, with writing that reads on it (browseInk, and
// browseQuiet for what is less important). A row that runs from edge to edge has no corners (own = 0). A card (Pictures,
// Gallery) stands on a tint of the accent inside one line of it, so its picture stays the first thing seen.
inline constexpr float kBrowseRow = 21;  // a row of a list, a tree, the places, a column, a filter
void drawBrowseRow(SkCanvas* c, const ui::Theme& t, const SkRect& r, bool picked, bool hot, float own = 0);
void drawBrowsePlace(SkCanvas* c, const ui::Theme& t, const SkRect& r, bool on, bool hot, float own = 0);
void drawBrowseCard(SkCanvas* c, const ui::Theme& t, const SkRect& r, bool picked, bool hot, float own = 5);
inline SkColor browseInk(const ui::Theme& t, bool picked, SkColor off) { return picked && t.flat ? t.onAccent : off; }
inline SkColor browseQuiet(const ui::Theme& t, bool picked, SkColor off) { return picked && t.flat ? ui::withAlpha(t.onAccent, 0.8f) : off; }
inline SkColor browsePlaceInk(const ui::Theme& t, bool on, SkColor off) { return on ? (t.flat ? t.onAccent : t.ink) : off; }

// something that is clicked but can also be dragged away: 1 it moves (after 6 points), 2 let go, 0 neither
struct Grab {
  bool held = false, moving = false, let = false;  // let: pressed and let go in its place, not dragged
  SkPoint at{0, 0};
  void down(const PointerEvent& e) { held = true; moving = false; at = {e.x, e.y}; }
  int step(const PointerEvent& e) {
    if (e.kind == PointerEvent::Down) held = moving = false;
    if (!held) return 0;
    if (e.kind == PointerEvent::Up) { held = false; let = !moving; return std::exchange(moving, false) ? 2 : 0; }
    if (e.kind == PointerEvent::Move) moving = moving || std::hypot(e.x - at.x(), e.y - at.y()) > 6;
    return moving ? 1 : 0;
  }
};

// the columns of a List, the name first
struct TableColumns {
  struct Column { std::string name; float w = 0; bool right = false, sorts = true, off = false; };  // w = 0: it shares what the others leave
  struct Slot { int col; float x, w; };
  std::vector<Column> all;
  bool marks = true;                       // the star and the dots stand at the right end
  static constexpr float kMarks = 50;      // their room
  std::vector<Slot> slots(float w) const;  // where the columns stand that show and fit in this width
};

class BrowseList : public ui::View {
  Grab fGrab;
  BrowseItem fHeld;
 public:
  struct Section { std::string name; SkColor color = 0xff8a93a6; std::vector<BrowseItem> items; };
  explicit BrowseList(ItemPics* pics) : fPics(pics) {}
  void set(std::vector<Section> s);
  void setView(BrowseView v, float size);  // size: a picture's width
  BrowseView view() const { return fView; }
  void setColumns(std::vector<TableColumns::Column> c) { cols.all = std::move(c); invalidate(); }
  TableColumns cols;
  std::function<std::string(const BrowseItem&, int col)> cell;  // what stands in every column but the first
  void foldAll(bool on);
  bool folded(const std::string& section) const { return fFold.count(section) > 0; }
  size_t count() const { return fFlat.size(); }
  const std::vector<Section>& sections() const { return fS; }
  const BrowseItem* at(int i) const { return i >= 0 && i < (int)fFlat.size() ? &fS[(size_t)fFlat[(size_t)i].s].items[(size_t)fFlat[(size_t)i].i] : nullptr; }
  int selected() const { return fSel; }
  void select(int i);
  int find(const std::string& key) const;  // -1 = not there (or folded away)
  int next(int dx, int dy) const;  // the row that way from the selected one, -1 = none
  void mark(const std::string& key, bool fav, unsigned tags);  // a row's star and dots changed
  SkRect row(int i) const;         // local points
  SkRect star(int i) const;
  SkRect dot(int i) const;
  std::function<void(int i, int clicks)> onClick;
  std::function<void()> onLet;             // the press of a click is over (it was no drag)
  bool pressed() const { return fGrab.held; }
  std::function<void(const BrowseItem&, int phase, SkPoint win)> onDrag;  // held and moved: 1 it moves, 2 let go
  std::function<void(int i)> onStar;
  std::function<void(int i, SkPoint at)> onDot, onMenu;  // window points
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void hoverChanged() override;
  void laidOut() override;
  void wake(double now) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;  // Gallery: the strip runs sideways
  void reveal(int i);                                     // Gallery: this one into sight
  std::string help;                                       // what a click does, for the tutorial line
  std::string helpAt(SkPoint p, SkRect* area) const override;
  std::string describe() const override { return "browser list"; }
  static constexpr float kRow = 27, kLine = kBrowseRow, kHead = 26, kCol = 270, kGap = 10;  // a row holds a picture of 42 x 24, a line of the List one of 30 x 17
  static bool tall(float size) { return size >= BrowseLook::kBig; }
  static SkSize card(float size) { return {size, 4 + std::round((size - 8) * 0.577f) + (tall(size) ? 36 : 25)}; }
  static SkSize stripCard() { return card(100); }
  static float stripHeight() { return kHead + stripCard().height() + 8; }
  float line() const { return fView == BrowseView::Overview ? kRow : fView == BrowseView::List ? kLine : cardNow().height() + 6; }  // from one row to the next

 private:
  struct Place { int s, i, line, col; };  // line: rows from the section's first
  int hit(SkPoint p) const;
  int head(SkPoint p) const;       // the section whose heading is there, -1 = none
  void place();
  void again(const std::function<void()>& change);
  float colGap() const { return fView == BrowseView::Overview ? kGap : 6; }
  bool rows() const { return fView == BrowseView::Overview || fView == BrowseView::List; }
  SkSize cardNow() const { return fView == BrowseView::Gallery ? stripCard() : card(fSize); }
  int shown(size_t s) const { return fView != BrowseView::Gallery && folded(fS[s].name) ? 0 : (int)fS[s].items.size(); }
  float cellW() const;
  bool flush() const { return rows() && fCols == 1; }  // one column: its rows run from edge to edge
  float most() const;              // Gallery: the furthest it runs
  ItemPics* fPics;
  std::set<std::string> fFold;     // the sections that are folded, by name
  BrowseView fView = BrowseView::Overview;
  float fSize = 100, fOff = 0;
  int fHotHead = -1;
  bool fPlace = false;
  std::vector<Section> fS;
  std::vector<Place> fFlat;
  std::vector<float> fTop;                 // the sections' headings
  std::vector<int> fFirst;                 // their first rows in fFlat
  int fCols = 1, fSel = -1, fHot = -1;
  float fW = 0;
};

// the line over the List: the names of its columns. A click sorts by one (again: the other way round), the line between two
// makes the left one wider, a right-click hides and shows them; the star at the right end puts the favourites first
class TableHead : public ui::View {
 public:
  explicit TableHead(const TableColumns* t) : fT(t) { height(kH); shrink(0); }
  const TableColumns& columns() const { return *fT; }
  int sorted() const { return fCol; }
  bool back() const { return fBack; }
  void setSort(int col, bool back) { if (col != fCol || back != fBack) { fCol = col; fBack = back; invalidate(); } }  // -1 = none, kStar
  static constexpr int kStar = 99;
  std::function<void(int col)> onSort;
  std::function<void(int col, float w, bool done)> onWidth;  // w 0 = as it comes (a double-click)
  std::function<void(SkPoint win)> onMenu;
  SkRect name(int col) const;      // local points (tests)
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;
  void hoverChanged() override { fHot = -1; invalidate(); }
  std::string helpAt(SkPoint p, SkRect* area) const override;
  std::string describe() const override { return "browser columns"; }
  static constexpr float kH = 26;
  float lead = 0;                  // room in front of the first name (the arrow that folds the list stands there)
  void setCount(int n) { if (n != fN) { fN = n; invalidate(); } }  // how many rows there are, in a badge beside the first name; -1 = not said
  int count() const { return fN; }

 private:
  int edge(SkPoint p) const;       // the column whose right edge is there, -1
  int at(SkPoint p) const;
  const TableColumns* fT;
  int fCol = -1, fHot = -1, fPull = -1, fN = -1;
  bool fBack = false;
  float fPullX = 0, fPullW = 0;
};

// a scroll view that never stands past its content's end, also after the content got shorter or the view higher
class ListScroll : public ui::ScrollView {
 public:
  void laidOut() override;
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
  static constexpr float kRow = kBrowseRow;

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
  void setBrief(bool on);              // only its star or dot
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
  bool fStar, fOn = false, fBrief = false;
  std::function<void()> fClick;
};

void drawBrowserStar(SkCanvas* c, SkPoint o, float r, SkColor col, bool full);
void drawTagDots(SkCanvas* c, SkPoint last, float r, unsigned tags);  // overlapping, the last one at `last`
float tagDotsWidth(unsigned tags);                                    // what they take left of a single one
void drawTagDot(SkCanvas* c, SkPoint o, float r, SkColor col, bool full);

}  // namespace fn::dev
