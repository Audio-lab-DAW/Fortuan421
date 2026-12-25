// Fortuan Native: the preview in the Browser: a large picture of what was clicked, its name, what it is, a few facts and what
// can be done with it. At the right end of a view, or wide over the strip of the Gallery.
#pragma once
#include <functional>
#include <string>
#include <utility>
#include <vector>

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

class PreviewPane : public ui::View {
 public:
  explicit PreviewPane(ItemPics* pics);
  void show(PreviewInfo p);
  const PreviewInfo& shown() const { return fP; }
  void setWide(bool on);                // over the Gallery's strip: the picture left, the words beside it
  std::string empty = "Click something to see it here";
  std::function<void()> onUse, onHear, onStar;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  Cursor cursorAt(SkPoint p, uint32_t mods) const override { return onStar && fP.has && fP.marks && fStar.contains(p.x(), p.y()) ? Cursor::Point : Cursor::None; }
  std::string helpAt(SkPoint p, SkRect* area) const override;
  std::string describe() const override { return "browser preview"; }
  static constexpr float kWidth = 236;

 private:
  ItemPics* fPics;
  PreviewInfo fP;
  bool fWide = false;
  SkRect fStar = SkRect::MakeEmpty();
  ui::Button *fUse, *fHear;
};

}  // namespace fn::dev
