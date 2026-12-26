// Fortuan Native: the Browser's Columns, as in the Finder: what is chosen in one column shows what is in it in the next
// (a group, its devices, a device's presets; a folder, what is in it). One view draws them all and only the rows that show;
// every column scrolls by itself, and the row of columns moves sideways when there are more than fit.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "devices/browser_list.h"

namespace fn::dev {

struct ColNode {
  std::string name, sub;     // sub: a quiet word at the right end
  std::string icon;          // menu_icons.h; "" = a dot in its colour, or the item's own picture
  SkColor color = 0;
  int n = -1;                // how many are in it, -1 = not said
  bool more = false;         // it opens another column
  bool note = false;         // a line of text that is no thing ("Reading…")
  bool item = false;         // `it` is a thing that can be used, dragged, starred
  BrowseItem it;
};

class ColumnsView : public ui::View {
 public:
  explicit ColumnsView(ItemPics* pics) : fPics(pics) { clips = true; scrolls = 1; }
  // what is in the last node of the path (none: the first column). The path's nodes stay valid only during the call
  std::function<std::vector<ColNode>(const std::vector<const ColNode*>& path)> ask;
  void reset();                                        // asks for everything again; what was open stays open where it still is there
  void clear();                                        // forgets what was open
  void put(int level, std::vector<ColNode> nodes);     // a column that came later (ask gave nothing yet)
  bool open(int level, int i, bool tell = true);       // as a click
  bool openPath(const std::vector<std::string>& names);  // by name, from the first column on; false = it went not all the way
  int levels() const { return (int)fCols.size(); }
  const std::vector<ColNode>& nodes(int level) const { return fCols[(size_t)level].nodes; }
  int picked(int level) const { return level >= 0 && level < levels() ? fCols[(size_t)level].sel : -1; }
  int level() const { return fLevel; }                 // the column the arrow keys are in
  const ColNode* current() const;                      // what was chosen last
  std::vector<const ColNode*> path() const;
  bool step(int dx, int dy);                           // the arrow keys
  void mark(const std::string& key, bool fav, unsigned tags);
  void setColumn(float w) { if (w != fW) { fW = w; reveal(); invalidate(); } }
  bool marks = true;                                   // dots and stars on things
  std::function<void(const ColNode&, int clicks)> onPick;
  std::function<void()> onLet;  // as in BrowseList
  bool pressed() const { return fGrab.held; }
  std::function<void(const ColNode&, int phase, SkPoint win)> onDrag;
  std::function<void(const ColNode&)> onStar;
  std::function<void(const ColNode&, SkPoint at)> onDot, onMenu;
  std::function<void(float w, bool done)> onColumn;    // the line between two columns was dragged
  std::string help;
  SkRect row(int level, int i) const;                  // local points
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  void hoverChanged() override;
  void laidOut() override;
  void wake(double now) override;
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;
  std::string helpAt(SkPoint p, SkRect* area) const override;
  std::string describe() const override { return "browser columns view"; }
  static constexpr float kRow = 27;

 private:
  struct Col { std::vector<ColNode> nodes; int sel = -1; float off = 0; };
  int column(float x) const { return x < 0 ? -1 : (int)((x + fOff) / fW); }
  bool hit(SkPoint p, int& level, int& i) const;
  int edge(float x) const;
  float mostX() const { return std::max(0.f, (float)fCols.size() * fW - bounds().width()); }
  float mostY(const Col& k) const { return std::max(0.f, (float)k.nodes.size() * kRow + 6 - bounds().height()); }
  SkRect star(const SkRect& r) const { return SkRect::MakeXYWH(r.right() - 22, r.centerY() - 11, 22, 22); }
  SkRect dot(const SkRect& r, const ColNode& n) const;
  void fill(int level);                                // asks for the column after this one
  void reveal();
  ItemPics* fPics;
  std::vector<Col> fCols;
  int fLevel = 0, fHotL = -1, fHotI = -1, fPull = -1;
  float fW = 210, fOff = 0, fPullX = 0, fPullW = 0;
  bool fReveal = false;
  Grab fGrab;
  ColNode fHeld;
};

}  // namespace fn::dev
