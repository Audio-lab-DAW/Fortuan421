// Fortuan Native: the Shapes window. See shapes_window.h.
#include "core/ui/win_tab.h"
#include "arrange/shapes_window.h"

#include <algorithm>
#include <cctype>

#include "arrange/arrange.h"
#include "arrange/auto_editor.h"
#include "arrange/draw_util.h"
#include "include/core/SkPath.h"
#include "song/shape.h"

namespace fn::ui {

namespace {
const char* kSetting = "auto.shapes";
std::string lower(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }

// a small picture of the shape over its name
class ShapeTile : public View {
 public:
  ShapeTile(std::string name, const std::vector<song::Pt>& p, std::function<void()> pick) : fName(std::move(name)), fPick(std::move(pick)) {
    width(84).height(66);
    tip = fName;
    for (int i = 0; i <= 80; ++i) fY[i] = (float)std::clamp(song::ptsAt(p, i / 80.0, 0.5), 0.0, 1.0);
  }
  std::function<void()> remove;
  bool canFocus() const override { return true; }
  std::string describe() const override { return fName; }
  SkRect cross() const { return SkRect::MakeXYWH(bounds().width() - 19, 3, 16, 16); }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& th = x.th;
    const SkRect r = SkRect::MakeWH(bounds().width(), 48);
    c->drawRRect(SkRRect::MakeRectXY(r, ctlCorner(5), ctlCorner(5)), fillP(wellBody(th.chrome)));
    SkPaint e = lineP(hovered() ? th.accent : th.line);
    e.setAntiAlias(true);
    c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), ctlCorner(5), ctlCorner(5)), e);
    SkPath p;
    for (int i = 0; i <= 80; ++i) {
      const float X = 5 + (r.width() - 10) * i / 80, Y = 6 + (1 - fY[i]) * (r.height() - 12);
      if (i) p.lineTo(X, Y); else p.moveTo(X, Y);
    }
    SkPaint l = lineP(th.accent, 1.5f);
    l.setAntiAlias(true);
    c->drawPath(p, l);
    std::string n = fName;
    if (textW(x, n, 10) > bounds().width()) { while (!n.empty() && textW(x, n + "\xE2\x80\xA6", 10) > bounds().width()) utf8::pop(n); n += "\xE2\x80\xA6"; }
    textAt(c, x, n, (bounds().width() - textW(x, n, 10)) / 2, 61, 10, th.lab);
    if (remove && hovered()) {
      const SkRect k = cross();
      c->drawRRect(SkRRect::MakeRectXY(k, ctlCorner(4), ctlCorner(4)), fillP(th.line));
      SkPaint q = lineP(th.ink, 1.3f);
      q.setAntiAlias(true);
      c->drawLine(k.left() + 5, k.top() + 5, k.right() - 5, k.bottom() - 5, q);
      c->drawLine(k.left() + 5, k.bottom() - 5, k.right() - 5, k.top() + 5, q);
    }
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down && e.button == 0) return true;
    if (e.kind != PointerEvent::Up || !bounds().contains(p.x(), p.y())) return false;
    const auto f = remove && cross().contains(p.x(), p.y()) ? remove : fPick;  // the tile may go away while it runs
    if (f) f();
    return true;
  }
  bool key(const KeyEvent& e) override {
    if (e.key != Key::Enter) return false;
    const auto f = fPick;
    if (f) f();
    return true;
  }

 private:
  std::string fName;
  std::function<void()> fPick;
  float fY[81];
};
}  // namespace

ShapesWindow::ShapesWindow(ArrangeScreen* s, AutoEditor* e, bool save) : Box(Box::Panel2, 8, true), fS(s), fE(e), fSave(save) {
  width(400).padding(16).gap(10);
  outset = 12;
  winId = "Shapes";
  add<View>()->height(WinTab::kBand - 16);  // the room of its pill, which stands in the corner
  addWinTab(this, nullptr, describe());
  View* r = add<View>();
  r->row().alignItems(1).gap(8);
  field = r->add<TextField>("", save ? "Name this shape" : "Search shapes", save ? 270.f : 366.f);
  if (save) {
    field->onEnter = [this](const std::string&) { this->save(); };
    r->add<Button>("Save", [this] { this->save(); })->setOn(true);
  } else field->onChange = [this](const std::string&) { fill(); };
  fList = add<ScrollView>();
  fList->height(330);
  fill();
}

void ShapesWindow::save() {
  if (!View::alive(fE) || !fS->pref || !fS->setPref) return;
  SavedShape n;
  n.pts = fE->rangeShape();
  if (n.pts.size() < 2) { if (window()) window()->notify("Draw or record some automation first", 0); return; }
  std::vector<SavedShape> all = readShapes(fS->pref(kSetting));
  n.name = utf8::cut(field->value(), 24);
  if (n.name.find_first_not_of(' ') == std::string::npos) n.name = "Shape " + std::to_string(all.size() + 1);
  all.push_back(std::move(n));
  if (all.size() > 12) all.erase(all.begin(), all.end() - 12);
  fS->setPref(kSetting, writeShapes(all));
  field->setValue("");
  fill();
}

void ShapesWindow::remove(size_t i) {
  if (!fS->pref || !fS->setPref) return;
  std::vector<SavedShape> all = readShapes(fS->pref(kSetting));
  if (i >= all.size()) return;
  all.erase(all.begin() + (long)i);
  fS->setPref(kSetting, writeShapes(all));
  fill();
}

void ShapesWindow::fill() {
  View* to = fList->content();
  to->clearChildren();
  to->gap(8);
  fShown = 0;
  const std::string q = fSave ? "" : lower(field->value());
  View* row = nullptr;
  std::string group;
  auto put = [&](const char* g, const std::string& name, const std::vector<song::Pt>& p, std::function<void()> pick) -> ShapeTile* {
    if (!q.empty() && lower(name).find(q) == std::string::npos && lower(g).find(q) == std::string::npos) return nullptr;
    if (group != g) {
      group = g;
      to->add<Label>(g, 2, Label::Lab, 600)->oneLine();
      row = to->add<View>();
      row->row().wrap().gap(8);
    }
    ++fShown;
    return row->add<ShapeTile>(name, p, std::move(pick));
  };
  const std::vector<SavedShape> mine = fS->pref ? readShapes(fS->pref(kSetting)) : std::vector<SavedShape>{};
  for (size_t i = 0; i < mine.size(); ++i)
    if (ShapeTile* t = put("Saved", mine[i].name, mine[i].pts, [this, p = mine[i].pts] { if (View::alive(fE)) fE->pickShape("mine", p); })) t->remove = [this, i] { remove(i); };
  if (!fSave)
    for (bool extra : {false, true})
      for (const AutoShape& s : autoShapes()) {
        if (s.button == extra || std::string(s.id) == "flat") continue;
        AutoControls c;
        c.gen = s.id;
        c.lo = 0.08; c.hi = 0.92;
        put(extra ? "Extra" : "Standard", s.name, autoGenerate(c, 0, 1, 2), [this, id = std::string(s.id)] { if (View::alive(fE)) fE->pickShape(id); });
      }
  if (!fShown) to->add<Label>(fSave ? "Nothing saved yet. Name what is in the range and press Save." : "No shape matches that.", 2, Label::Mut)->lines(2);
  fList->scrollTo(0);
  invalidate();
}

}  // namespace fn::ui
