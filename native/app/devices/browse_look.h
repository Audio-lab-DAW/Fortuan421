// Fortuan Native: the ways to look at what is in the Browser. One choice for all its tabs, as in the Finder: the view stays
// while one goes from tab to tab. A tab whose things make no sense in a view shows the closest one it has.
//   Overview = everything at once, small rows in as many columns as fit
//   List     = one line for each thing, in columns that can be sorted, made wider and hidden
//   Columns  = a group, what is in it, what is in that, side by side
//   Pictures = cards, as large as the slider says
//   Gallery  = one thing large, all of them in a strip under it
// List and Columns have a preview at the right, which can be put away (the other two can get one).
#pragma once
#include <functional>
#include <string>

#include "core/ui/face_button.h"
#include "core/ui/widgets.h"

namespace fn::dev {

enum class BrowseView { Overview = 0, Pictures = 1, List = 3, Columns = 4, Gallery = 5 };  // (kept by number; 2 was the large pictures)
inline constexpr BrowseView kBrowseViews[5] = {BrowseView::Overview, BrowseView::List, BrowseView::Columns, BrowseView::Pictures, BrowseView::Gallery};
const char* browseViewName(BrowseView v);

struct BrowseLook {
  static constexpr float kMin = 80, kMax = 224, kBig = 112;  // a picture's width; from kBig on the pictures take the devices' place too
  static constexpr int kCols = 6;                            // the most columns the List has
  BrowseView view = BrowseView::Overview;
  float size = 100;
  unsigned panes = bit(BrowseView::List) | bit(BrowseView::Columns);  // the views that show the preview
  unsigned off = 0;                                          // the List's hidden columns
  float wide[kCols] = {};                                    // their widths, 0 = as they come
  float column = 210;                                        // the width of one of Columns' columns
  static constexpr unsigned bit(BrowseView v) { return 1u << (unsigned)v; }
  bool pane() const { return view != BrowseView::Gallery && (panes & bit(view)); }
  bool big() const { return view == BrowseView::Gallery || (view == BrowseView::Pictures && size >= kBig); }
  std::string text() const;             // everything but the view, for the settings
  void read(const std::string& s);
  BrowseLook in(unsigned views) const;  // as a tab shows it that has only these views (bit()s): the closest one it has
  bool operator==(const BrowseLook&) const = default;
};

// the row of buttons over a page of the app's while the Browser is the narrow panel beside the song: as many rows as it needs,
// the search as wide as the panel. h = its height in the wide Browser
void slimBar(ui::View* bar, ui::View* search, float searchW, float h, bool on);

// the switch: one button for each view, the slider for the pictures' size, the preview on or off
class ViewSwitch : public ui::View {
 public:
  explicit ViewSwitch(unsigned views = ~0u, bool pane = true);  // the views there are, and whether there is a preview
  void show(const BrowseLook& l);
  BrowseLook shown(const BrowseLook& l) const { return l.in(fViews); }
  std::function<void(BrowseView)> onView;
  std::function<void(float size, bool done)> onSize;  // done: the hand let go
  std::function<void(BrowseView)> onPane;  // of this view
  ui::Slider* slider() const { return fSize; }

 private:
  ui::Button *fB[5] = {}, *fPane = nullptr;
  ui::Slider* fSize = nullptr;
  float fNow = 0;
  unsigned fViews;
  bool fHasPane;
  BrowseView fOn = BrowseView::Overview;
};

}  // namespace fn::dev
