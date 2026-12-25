// Fortuan Native: the ways to look at what is in the Browser (see browse_look.h).
#include "devices/browse_look.h"

#include "yoga/Yoga.h"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace fn::dev {
using namespace fn::ui;

const char* browseViewName(BrowseView v) {
  switch (v) {
    case BrowseView::Overview: return "Overview";
    case BrowseView::List: return "List";
    case BrowseView::Columns: return "Columns";
    case BrowseView::Pictures: return "Pictures";
    case BrowseView::Gallery: return "Gallery";
  }
  return "";
}

std::string BrowseLook::text() const {
  std::ostringstream o;
  o << (int)size << ' ' << panes << ' ' << off << ' ' << (int)column;
  for (float w : wide) o << ' ' << (int)w;
  return o.str();
}

void BrowseLook::read(const std::string& s) {
  std::istringstream in(s);
  float z = 0, c = 0;
  unsigned p = 0, h = 0;
  if (!(in >> z >> p >> h >> c)) return;
  size = std::clamp(z, kMin, kMax);
  panes = p;
  off = h & ~1u;  // the name always shows
  column = std::clamp(c, 130.f, 420.f);
  for (float& w : wide) { float v = 0; if (!(in >> v)) break; w = v > 0 ? std::clamp(v, 40.f, 900.f) : 0; }
}

BrowseLook BrowseLook::in(unsigned views) const {
  BrowseLook l = *this;
  if (views & bit(view)) return l;
  using V = BrowseView;
  const V next[5][4] = {{V::List, V::Pictures, V::Columns, V::Gallery}, {V::Overview, V::Columns, V::Pictures, V::Gallery}, {V::List, V::Overview, V::Pictures, V::Gallery},
                        {V::Gallery, V::Overview, V::List, V::Columns}, {V::Pictures, V::Overview, V::List, V::Columns}};
  for (int i = 0; i < 5; ++i)
    if (kBrowseViews[i] == view) for (V v : next[i]) if (views & bit(v)) { l.view = v; return l; }
  return l;
}

ViewSwitch::ViewSwitch(unsigned views, bool pane) : fViews(views), fHasPane(pane) {
  row().alignItems(1).gap(6).shrink(0);
  fSize = add<Slider>(76);
  fSize->tip = "How large the pictures are";
  fSize->defaultValue = (100 - BrowseLook::kMin) / (BrowseLook::kMax - BrowseLook::kMin);
  auto px = [](float v) { return std::round((BrowseLook::kMin + v * (BrowseLook::kMax - BrowseLook::kMin)) / 8) * 8; };
  fSize->onChange = [this, px](float v) { if (const float z = px(v); z != fNow) { fNow = z; if (onSize) onSize(z, !fSize->dragging()); } };
  fSize->onLetGo = [this] { if (onSize) onSize(fNow, true); };
  View* seg = add<ChoiceBox>(2);
  const char* pics[5] = {"overview", "rows", "columns", "tiles", "gallery"};
  const char* tips[5] = {"Overview: everything at once, in small rows", "List: one line for each, with columns to sort by",
                         "Columns: a group, what is in it, and what is in that", "Pictures: as large as you like", "Gallery: one large, all the others in a strip"};
  for (int i = 0; i < 5; ++i) {
    fB[i] = seg->add<FaceButton>(FaceButton::Choice, pics[i], "", [this, i] { if (onView) onView(kBrowseViews[i]); }, 0, browseViewName(kBrowseViews[i]));
    fB[i]->tip = tips[i];
    fB[i]->setHidden(!(views & BrowseLook::bit(kBrowseViews[i])));
  }
  fPane = add<FaceButton>(FaceButton::Key, "preview", "", [this] { if (onPane) onPane(fOn); }, 0, "Preview");
  fPane->tip = "The preview at the right: a large picture of what you clicked, and what it is";
}

void ViewSwitch::show(const BrowseLook& look) {
  const BrowseLook l = shown(look);
  fOn = l.view;
  for (int i = 0; i < 5; ++i) fB[i]->setOn(kBrowseViews[i] == l.view);
  fPane->setOn(l.pane());
  fPane->setHidden(!fHasPane || l.view == BrowseView::Gallery);
  fSize->setHidden(l.view != BrowseView::Pictures);
  fNow = l.size;
  if (!fSize->dragging()) fSize->setValue((l.size - BrowseLook::kMin) / (BrowseLook::kMax - BrowseLook::kMin));
}

void slimBar(ui::View* bar, ui::View* search, float searchW, float h, bool on) {
  YGNodeStyleSetFlexWrap(bar->node(), on ? YGWrapWrap : YGWrapNoWrap);
  if (on || h <= 0) YGNodeStyleSetHeightAuto(bar->node()); else bar->height(h);
  if (on) YGNodeStyleSetWidthPercent(search->node(), 100); else search->width(searchW);
  bar->relayout();
}

}  // namespace fn::dev
