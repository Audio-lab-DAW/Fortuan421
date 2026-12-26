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

namespace { constexpr const char* kPics[5] = {"overview", "rows", "columns", "tiles", "gallery"}; }  // as kBrowseViews

ViewSwitch::ViewSwitch(unsigned views, bool pane) : fViews(views), fHasPane(pane) {
  row().alignItems(1).gap(6).shrink(0);
  fSize = add<Slider>(76);
  fSize->tip = "How large the pictures are";
  fSize->defaultValue = (100 - BrowseLook::kMin) / (BrowseLook::kMax - BrowseLook::kMin);
  auto px = [](float v) { return std::round((BrowseLook::kMin + v * (BrowseLook::kMax - BrowseLook::kMin)) / 8) * 8; };
  fSize->onChange = [this, px](float v) { if (const float z = px(v); z != fNow) { fNow = z; if (onSize) onSize(z, !fSize->dragging()); } };
  fSize->onLetGo = [this] { if (onSize) onSize(fNow, true); };
  View* seg = add<ChoiceBox>(2);
  const char* tips[5] = {"Overview: everything at once, in small rows", "List: one line for each, with columns to sort by",
                         "Columns: a group, what is in it, and what is in that", "Pictures: as large as you like", "Gallery: one large, all the others in a strip"};
  for (int i = 0; i < 5; ++i) {
    fB[i] = seg->add<FaceButton>(FaceButton::Choice, kPics[i], "", [this, i] {
      if (!fBrief) { if (onView) onView(kBrowseViews[i]); return; }
      const SkRect r = winRect();
      if (window()) openMenu(*window(), items(), {r.left(), r.bottom() + 2});
    }, 0, browseViewName(kBrowseViews[i]));
    fTips[i] = tips[i];
  }
  fPane = add<FaceButton>(FaceButton::Key, "preview", "", [this] { if (onPane) onPane(fLook.view); }, 0, "Preview");
  fPane->tip = "Preview: a large picture of what you clicked, and what it is";
  light();
}

void ViewSwitch::setBrief(bool on) {
  if (on == fBrief) return;
  fBrief = on;
  light();
  relayout();
}

void ViewSwitch::offer(unsigned views, bool pane) {
  if (views == fViews && pane == fHasPane) return;
  fViews = views;
  fHasPane = pane;
  light();
  relayout();
}

void ViewSwitch::show(const BrowseLook& look) {
  fLook = shown(look);
  light();
  fNow = fLook.size;
  if (!fSize->dragging()) fSize->setValue((fLook.size - BrowseLook::kMin) / (BrowseLook::kMax - BrowseLook::kMin));
}

void ViewSwitch::light() {
  fLook = shown(fLook);
  int n = 0;
  for (BrowseView v : kBrowseViews) n += (fViews & BrowseLook::bit(v)) != 0;
  for (int i = 0; i < 5; ++i) {
    const bool on = kBrowseViews[i] == fLook.view;
    fB[i]->setOn(on && !fBrief);  // alone it is a button like those beside it
    fB[i]->setHidden(!(fViews & BrowseLook::bit(kBrowseViews[i])) || (fBrief && !on));
    fB[i]->setEnabled(!fBrief || n > 1);
    fB[i]->tip = !fBrief ? fTips[i] : n > 1 ? std::string("View: ") + browseViewName(kBrowseViews[i]) + ". Click for another one" : "This tab has only a list";
    fB[i]->lists = fBrief && n > 1;
    fB[i]->width(fB[i]->lists ? 34 : fBrief ? 24 : 28);
  }
  fPane->setOn(fLook.pane());
  fPane->setHidden(fBrief || !fHasPane || fLook.view == BrowseView::Gallery);
  fSize->setHidden(fBrief || fLook.view != BrowseView::Pictures);
}

std::vector<ui::MenuItem> ViewSwitch::items() const {
  std::vector<ui::MenuItem> m;
  for (int i = 0; i < 5; ++i) {
    const BrowseView v = kBrowseViews[i];
    if (!(fViews & BrowseLook::bit(v))) continue;
    ui::MenuItem k{browseViewName(v), [f = onView, v] { if (f) f(v); }};
    k.check = true;
    k.checked = v == fLook.view;
    k.tip = fTips[i];
    k.icon = [i](SkCanvas* c, SkPoint o, SkColor ink) { drawGlyph(c, glyphNamed(kPics[i]), o, ink, 14); };
    m.push_back(std::move(k));
  }
  const bool sizes = fLook.view == BrowseView::Pictures, pane = fHasPane && fLook.view != BrowseView::Gallery;
  if (sizes || pane) m.push_back({"-"});
  if (sizes)  // three sizes: a menu has no slider
    for (const auto& [name, z] : {std::pair<const char*, float>{"Small", 80}, {"Medium", 136}, {"Large", 224}}) {
      ui::MenuItem k{name, [f = onSize, z] { if (f) f(z, true); }};
      k.check = true;
      k.checked = z == 80 ? fLook.size < 104 : z == 136 ? fLook.size >= 104 && fLook.size < 176 : fLook.size >= 176;
      m.push_back(std::move(k));
    }
  if (sizes && pane) m.push_back({"-"});
  if (pane) {
    ui::MenuItem k{"Preview", [f = onPane, v = fLook.view] { if (f) f(v); }};
    k.check = true;
    k.checked = fLook.pane();
    m.push_back(std::move(k));
  }
  return m;
}

void slimBar(ui::View* bar, ui::View* search, float searchW, float h, bool on) {
  YGNodeStyleSetFlexWrap(bar->node(), on ? YGWrapWrap : YGWrapNoWrap);
  if (on || h <= 0) YGNodeStyleSetHeightAuto(bar->node()); else bar->height(h);
  if (on) YGNodeStyleSetWidthPercent(search->node(), 100); else search->width(searchW);
  bar->relayout();
}

}  // namespace fn::dev
