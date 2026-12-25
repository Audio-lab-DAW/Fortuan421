#include "frame/pick_list.h"

#include <algorithm>
#include <sstream>

#include "arrange/draw_util.h"
#include "core/ui/widgets.h"
#include "yoga/Yoga.h"

namespace fn::frame {
using namespace ui;

namespace {
constexpr float kW = 340, kListH = 372, kRow = 40, kLow = 24, kHead = 24;
constexpr size_t kMost = 80;  // rows of a search

std::string lower(std::string s) {
  for (char& c : s) if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
  return s;
}

class PickPanel;
class PickRows : public View {
 public:
  explicit PickRows(PickPanel* p) : fP(p) { width(kW - 12).height(kListH); clips = true; outset = 0; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;

 private:
  int rowAt(float y) const;
  PickPanel* fP;
};

class PickPanel : public Box {
 public:
  PickPanel(const std::string& title, const std::string& hint, std::vector<PickRow> rows) : Box(Box::Panel2, 8, true), all(std::move(rows)), fTitle(title) {
    width(kW).padding(6).gap(6);
    outset = 10;
    View* h = add<Label>(title, 2, Label::Lab, 600);
    YGNodeStyleSetMargin(h->node(), YGEdgeLeft, 4);
    field = add<TextField>("", hint, kW - 12);
    field->onChange = [this](const std::string&) { sel = 0; y0 = 0; fill(); };
    list = add<PickRows>(this);
    YGNodeStyleSetFlexShrink(list->node(), 0);
    fill();
    for (size_t i = 0; i < pickable.size(); ++i) if (all[(size_t)lines[(size_t)pickable[i]].row].checked) { sel = (int)i; show(); break; }
  }
  std::string describe() const override { return fTitle; }
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Up || e.key == Key::Down) {
      if (!pickable.empty()) { sel = (sel + (e.key == Key::Down ? 1 : (int)pickable.size() - 1)) % (int)pickable.size(); show(); }
      return true;
    }
    if (e.key == Key::Enter) { if (sel < (int)pickable.size()) pick(lines[(size_t)pickable[(size_t)sel]].row); return true; }
    if (e.key == Key::Escape) {
      if (field->value().empty()) window()->closeLayer(this);
      else { field->setValue(""); sel = 0; y0 = 0; fill(); }
      return true;
    }
    return false;
  }
  void pick(int row) {
    const auto run = all[(size_t)row].run;
    window()->closeLayer(this);  // this is gone now
    if (run) run();
  }
  void fill() {
    lines.clear();
    pickable.clear();
    height = 0;
    std::vector<std::string> words;
    { std::stringstream in(lower(field->value())); for (std::string w; in >> w;) words.push_back(w); }
    std::string head;
    auto line = [&](int row, const std::string& text) {
      if (row >= 0) pickable.push_back((int)lines.size());
      const float h = row < 0 ? kHead : all[(size_t)row].picture ? kRow : kLow;
      lines.push_back({row, text, height, h});
      height += h;
    };
    for (bool found : {false, true})  // what the search found besides the list comes after it
      for (size_t i = 0; i < all.size() && pickable.size() < (words.empty() ? all.size() : kMost); ++i) {
        const PickRow& r = all[i];
        if (r.found != found || (words.empty() && found)) continue;
        const std::string hay = lower(r.label + " " + r.sub + " " + r.head);
        if (!std::all_of(words.begin(), words.end(), [&](const std::string& w) { return hay.find(w) != std::string::npos; })) continue;
        if (r.head != head) { head = r.head; if (!head.empty()) line(-1, head); }
        line((int)i, "");
      }
    sel = std::clamp(sel, 0, std::max(0, (int)pickable.size() - 1));
    y0 = std::clamp(y0, 0.f, std::max(0.f, height - kListH));
    if (list) list->invalidate();
  }
  void show() {  // the marked row comes into view
    const Line& l = lines[(size_t)pickable[(size_t)sel]];
    y0 = std::clamp(y0, std::max(0.f, l.top + l.h - kListH), sel == 0 ? 0 : std::max(0.f, l.top - kHead));
    list->invalidate();
  }
  struct Line {
    int row;  // -1 = a heading
    std::string text;
    float top, h;
  };
  std::vector<PickRow> all;
  std::vector<Line> lines;
  std::vector<int> pickable;
  float height = 0, y0 = 0;
  int sel = 0;
  TextField* field = nullptr;
  PickRows* list = nullptr;

 private:
  std::string fTitle;
};

int PickRows::rowAt(float y) const {
  y += fP->y0;
  for (size_t i = 0; i < fP->lines.size(); ++i) if (y >= fP->lines[i].top && y < fP->lines[i].top + fP->lines[i].h) return (int)i;
  return -1;
}
bool PickRows::pointer(const PointerEvent& e, SkPoint p) {
  const auto it = std::find(fP->pickable.begin(), fP->pickable.end(), rowAt(p.y()));
  if (e.kind == PointerEvent::Move) {
    if (it != fP->pickable.end() && fP->sel != int(it - fP->pickable.begin())) { fP->sel = int(it - fP->pickable.begin()); invalidate(); }
    return false;
  }
  if (e.kind == PointerEvent::Up && it != fP->pickable.end() && bounds().contains(p.x(), p.y())) fP->pick(fP->lines[(size_t)*it].row);
  return true;
}
bool PickRows::scroll(const ScrollEvent& e, SkPoint) {
  const float y = std::clamp(fP->y0 - e.dy, 0.f, std::max(0.f, fP->height - kListH));
  if (y != fP->y0) { fP->y0 = y; invalidate(); }
  return true;
}
void PickRows::paint(SkCanvas* c, const Ctx& x) {
  c->clipRect(bounds());
  const Theme& t = x.th;
  const float w = bounds().width();
  if (fP->pickable.empty()) { textAt(c, x, "Nothing in the list by that name. Try another word.", 6, 18, 11, t.mut); return; }
  const int marked = fP->pickable[(size_t)fP->sel];
  for (size_t i = 0; i < fP->lines.size(); ++i) {
    const auto& l = fP->lines[i];
    const float y = l.top - fP->y0;
    if (y + l.h < 0) continue;
    if (y > bounds().height()) break;
    if (l.row < 0) { textAt(c, x, l.text, 6, y + 16, 10.5f, t.mut, false, true); continue; }
    const PickRow& r = fP->all[(size_t)l.row];
    const bool m = (int)i == marked;
    if (m) c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(0, y, w - 6, l.h), ctlCorner(4), ctlCorner(4)), fillP(t.accentFill));
    float at = 8;
    if (r.picture) {
      r.picture(c, SkRect::MakeXYWH(5, y + 3, 40, l.h - 6), x);
      at = 54;
    }
    c->save();
    c->clipRect(SkRect::MakeXYWH(at, y, w - at - 26, l.h));
    const bool two = !r.sub.empty() && l.h > kLow;
    textAt(c, x, r.label, at, y + l.h / 2 + (two ? -2 : 4), 11.5f, m ? t.onAccent : t.ink);
    if (two) textAt(c, x, r.sub, at, y + l.h / 2 + 12, 9.5f, m ? withAlpha(t.onAccent, 0.8f) : t.mut);
    c->restore();
    if (r.checked) c->drawCircle(w - 17, y + l.h / 2, 3, fillP(m ? t.onAccent : t.accent));
  }
  if (fP->height > kListH) {  // where the list stands
    const float bh = std::max(24.f, kListH * kListH / fP->height), by = (kListH - bh) * fP->y0 / (fP->height - kListH);
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(w - 4, by, 3, bh), markCorner(1.5f), markCorner(1.5f)), fillP(withAlpha(t.ink, 0.25f)));
  }
}
}  // namespace

View* openPickList(Window& w, const std::string& title, const std::string& hint, std::vector<PickRow> rows, SkPoint at, View* from) {
  auto v = std::make_unique<PickPanel>(title, hint, std::move(rows));
  TextField* f = v->field;
  View* l = w.openLayer(std::move(v), at);
  w.setMenuOf(l, from);
  w.focus(f);
  return l;
}

}  // namespace fn::frame
