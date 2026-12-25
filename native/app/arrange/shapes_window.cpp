// Fortuan Native: the list of shapes. See shapes_window.h.
#include "arrange/shapes_window.h"

#include <algorithm>

#include "arrange/arrange.h"
#include "arrange/auto_editor.h"
#include "arrange/draw_util.h"
#include "include/core/SkPath.h"
#include "song/shape.h"

namespace fn::ui {

namespace {
const char* kSetting = "auto.shapes";
constexpr float kFoot = 38;

// a small picture of the shape over its name
class ShapeTile : public View {
 public:
  static constexpr float kH = 60;
  ShapeTile(std::string name, const std::vector<song::Pt>& p, bool on, std::function<void()> pick) : fName(std::move(name)), fOn(on), fLine(!p.empty()), fPick(std::move(pick)) {
    width(76).height(kH);
    cursor = Cursor::Point;
    for (int i = 0; i <= 80; ++i) fY[i] = (float)std::clamp(song::ptsAt(p, i / 80.0, 0.5), 0.0, 1.0);
  }
  std::function<void()> remove;
  bool canFocus() const override { return true; }
  std::string describe() const override { return fName; }
  SkRect cross() const { return SkRect::MakeXYWH(bounds().width() - 19, 3, 16, 16); }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& th = x.th;
    const SkRect r = SkRect::MakeWH(bounds().width(), 44);
    c->drawRRect(SkRRect::MakeRectXY(r, ctlCorner(5), ctlCorner(5)), fillP(wellBody(th.chrome)));
    SkPaint e = lineP(fOn ? th.accent : hovered() ? th.lab : th.line, fOn ? 1.5f : 1);
    e.setAntiAlias(true);
    c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), ctlCorner(5), ctlCorner(5)), e);
    SkPath p;
    for (int i = 0; i <= 80; ++i) {
      const float X = 5 + (r.width() - 10) * i / 80, Y = 6 + (1 - fY[i]) * (r.height() - 12);
      if (i) p.lineTo(X, Y); else p.moveTo(X, Y);
    }
    SkPaint l = lineP(th.accent, 1.5f);
    l.setAntiAlias(true);
    if (fLine) c->drawPath(p, l);
    else textAt(c, x, "No shape", (r.width() - textW(x, "No shape", 10.5f)) / 2, r.centerY() + 4, 10.5f, th.lab);
    std::string n = fName;
    if (textW(x, n, 10) > bounds().width()) { while (!n.empty() && textW(x, n + "\xE2\x80\xA6", 10) > bounds().width()) utf8::pop(n); n += "\xE2\x80\xA6"; }
    textAt(c, x, n, (bounds().width() - textW(x, n, 10)) / 2, 56, 10, fOn ? th.ink : th.lab);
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
  bool fOn, fLine;
  std::function<void()> fPick;
  float fY[81];
};
}  // namespace

ShapesWindow::ShapesWindow(ArrangeScreen* s, AutoEditor* e) : Box(Box::Panel2, winCorner(8), true), fS(s), fE(e) {
  width(kW).padding(12).gap(8);
  outset = 12;
  movable = false;
  fList = add<ScrollView>();
  View* r = add<View>();
  r->row().alignItems(1).gap(8).height(kFoot - 8);
  field = r->add<TextField>("", "Save the range as a shape: its name", 300.f);
  field->onEnter = [this](const std::string&) { this->save(); };
  r->add<Button>("Save", [this] { this->save(); })->tip = "Keeps the line in the range as a shape of your own, for every song";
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
  to->gap(6);
  fShown = 0;
  View* row = nullptr;
  std::string group;
  int inRow = 0;
  float h = 0;
  auto put = [&](const std::string& g, const std::string& name, const std::vector<song::Pt>& p, bool on, std::function<void()> pick) -> ShapeTile* {
    if (group != g) {
      group = g;
      to->add<Label>(g, 2, Label::Lab, 600)->oneLine().height(16);
      row = to->add<View>();
      row->row().wrap().gap(6);
      h += 16 + 12;
      inRow = 0;
    }
    if (inRow++ % 7 == 0) h += ShapeTile::kH + (inRow > 1 ? 6 : 0);
    ++fShown;
    return row->add<ShapeTile>(name, p, on, std::move(pick));
  };
  auto pick = [this](const std::string& id, std::vector<song::Pt> own = {}) {
    AutoEditor* e = fE;
    if (window()) window()->closeLayer(this);
    if (View::alive(e)) e->pickShape(id, own);
  };
  const std::vector<SavedShape> mine = fS->pref ? readShapes(fS->pref(kSetting)) : std::vector<SavedShape>{};
  for (size_t i = 0; i < mine.size(); ++i)
    put("Yours", mine[i].name, mine[i].pts, fE->gen == "mine" && fE->mine.size() == mine[i].pts.size(), [pick, p = mine[i].pts] { pick("mine", p); })->remove = [this, i] { remove(i); };
  const auto& all = autoShapes();
  put(all.empty() ? "" : all[0].group, "None", {}, fE->gen.empty(), [pick] { pick(""); });
  for (const AutoShape& s : all) {
    AutoControls c;
    c.gen = s.id;
    c.lo = 0.08; c.hi = 0.92;
    if (c.gen == "flat") c.lo = c.hi = 0.5;
    const double n = !s.rate ? 1 : c.gen == "random" ? 8 : c.gen == "smooth" ? 5 : s.usual > 1 ? 2 : 1;
    put(s.group, s.name, autoGenerate(c, 0, 1, n), fE->gen == s.id, [pick, id = std::string(s.id)] { pick(id); });
  }
  const float seen = std::min(h, 480.f);
  fList->height(seen);
  fTall = seen + 24 + 8 + kFoot - 8;
  invalidate();
}

}  // namespace fn::ui
