// Fortuan Native: what the parts of the Browser are made of (Ilja's picks of 26 Dec 2026, docs/native-ui/design-language.md
// "The Browser"): a part's heading on a faint band with an arrow that is always there, the number beside it in a badge, the
// line that says where you are, and the faint outline round the part under the pointer. Every page of the Browser uses these.
#pragma once
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "core/ui/widgets.h"
#include "devices/browser_list.h"

namespace fn::dev {

inline constexpr SkColor kFolderCol = 0xffe0b25a;  // colour: a folder is the same in Files, Samples and the Files tab's sign
inline constexpr float kPagePad = 8;  // left and right of a page's bar and its last line; its parts run from edge to edge

void drawFoldArrow(SkCanvas* c, SkPoint centre, bool open, SkColor col);
// a number in a badge; returns its width. right: px is its right end. chosen: it stands on a chosen row
float drawCount(SkCanvas* c, const ui::Ctx& x, float px, float cy, int n, bool right = false, bool chosen = false);
// a group's heading in a list: the arrow, a dot in its colour (0 = none), its name, how many
void drawGroupHead(SkCanvas* c, const ui::Ctx& x, const SkRect& r, const std::string& name, int n, bool open, bool hot, SkColor dot = 0);

// a part's heading: a click folds the part
class PartHead : public ui::View {
 public:
  static constexpr float kH = 26, kArrow = 20;
  explicit PartHead(std::function<void()> click);
  void set(const std::string& name, int n, bool open);  // n < 0: no number
  void setAlone(bool on);                               // only its arrow, laid over the names of a List's columns
  const std::string& name() const { return fName; }
  int count() const { return fN; }
  bool open() const { return fOpen; }
  float keep = 0;                                       // room at its right end that is its owner's (a cross)
  bool hitSelf(SkPoint p) const override { return p.x() < bounds().width() - keep; }
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  std::string describe() const override { return "fold " + fName; }

 private:
  std::function<void()> fClick;
  std::string fName;
  int fN = -1;
  bool fOpen = true, fAlone = false;
};

// the heading of a part that can be a List: then the names of its columns stand on the band
class ListHead : public ui::View {
 public:
  ListHead(const TableColumns* t, std::function<void()> fold);
  TableHead* table() const { return fTable; }
  PartHead* fold() const { return fFold; }
  void set(const std::string& name, int n, bool open, bool list);
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  std::string describe() const override { return "part heading"; }

 private:
  TableHead* fTable;
  PartHead* fFold;
};

// one part: what is in it stands under each other; a faint outline while the pointer is on it
class BrowsePart : public ui::View {
 public:
  BrowsePart() { alignItems(3); }
  bool lit() const { return fLit; }
  void hoverWithin(bool in) override;
  void paintOver(SkCanvas* c, const ui::Ctx& x) override;
  std::string describe() const override { return "browser part"; }

 private:
  void edge();
  bool fLit = false;
};

// where you are, over the list: each step but the last is a way back
class PathLine : public ui::View {
 public:
  static constexpr float kH = 24;
  struct Step { std::string name, id; };  // id "" = it cannot be clicked
  PathLine() { height(kH); shrink(0); }
  std::function<void(const std::string& id)> onPick;
  void set(std::vector<Step> s);
  const std::vector<Step>& steps() const { return fS; }
  SkRect box(int i) const { return i >= 0 && i < (int)fBoxes.size() ? fBoxes[(size_t)i] : SkRect::MakeEmpty(); }  // local, as last drawn
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void hoverChanged() override { if (!hovered() && fHot >= 0) { fHot = -1; invalidate(); } }
  std::string helpAt(SkPoint p, SkRect* area) const override;
  std::string describe() const override;

 private:
  std::vector<Step> fS;
  std::vector<SkRect> fBoxes;
  int fHot = -1;
};
// draws steps in one line, the nearest ones first to stay; fills boxes
void drawPath(SkCanvas* c, const ui::Ctx& x, const SkRect& r, const std::vector<std::string>& names, int hot, std::vector<SkRect>& boxes);

}  // namespace fn::dev
