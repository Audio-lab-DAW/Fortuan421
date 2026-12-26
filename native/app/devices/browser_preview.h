// Fortuan Native: the preview in the Browser: a large picture of what was clicked, its name, what it is, a few facts and what
// can be done with it. At the right end of a view, wide over the strip of the Gallery, or, in the panel beside the song, under
// the list.
#pragma once
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "devices/browse_part.h"
#include "devices/browser_list.h"

namespace fn::dev {

struct PreviewInfo {
  bool has = false;
  BrowseItem it;                    // its picture, name, star and tags
  std::string kind, about;          // "Reverb"; what it does
  std::vector<std::pair<std::string, std::string>> facts;  // "Maker", "Fortuan"
  std::string use;                  // the word on the button that uses it, "" = none
  bool hear = false, marks = true;
  std::vector<std::pair<std::string, SkColor>> tags;
};

class PreviewPane : public BrowsePart {
 public:
  explicit PreviewPane(ItemPics* pics);
  void show(PreviewInfo p);
  const PreviewInfo& shown() const { return fP; }
  // Beside: a column at the right end. Wide: over the Gallery's strip, the picture left, the words beside it. Under: a low part
  // under the list. Both have a heading that folds them and a cross that puts them away. Tall: over the Gallery's strip in the panel, the words under the picture
  enum Shape { Beside, Wide, Under, Tall };
  void setShape(Shape s);
  bool headed() const { return fShape == Under || fShape == Beside; }
  bool folded() const { return fShut && headed(); }
  void setFolded(bool on);
  Shape shape() const { return fShape; }
  static Shape shapeFor(bool gallery, bool panel) { return gallery ? (panel ? Tall : Wide) : panel ? Under : Beside; }
  std::function<void()> onHide;         // the cross
  std::string empty = "Click something to see it here";
  std::function<void()> onUse, onHear, onStar;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  void paintOver(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  Cursor cursorAt(SkPoint p, uint32_t mods) const override { return (onStar && fP.has && fP.marks && fStar.contains(p.x(), p.y())) || cross().contains(p.x(), p.y()) ? Cursor::Point : Cursor::None; }
  std::string helpAt(SkPoint p, SkRect* area) const override;
  std::string describe() const override { return "browser preview"; }
  static constexpr float kWidth = 236, kUnder = 142 + PartHead::kH;
  SkRect cross() const { return headed() && onHide ? SkRect::MakeXYWH(bounds().right() - 26, 3, 20, 20) : SkRect::MakeEmpty(); }

 private:
  ItemPics* fPics;
  PreviewInfo fP;
  Shape fShape = Beside;
  SkRect fStar = SkRect::MakeEmpty();
  void size();
  bool fShut = false;
  PartHead* fHead;
  View* fRow;
  ui::Button *fUse, *fHear;
};

}  // namespace fn::dev
