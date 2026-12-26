// Fortuan Native: the small menu under the ? button and the Tutorials window (Ilja's picks HM3, HJ1 and LS2 of 26 Dec 2026). The
// menu: a search that finds tutorials, short films and commands, then the two ways: point at things, or tutorials. The window:
// every tutorial by what it is for, and the short films (tips/) under them.
#include "core/safe_text.h"
#include "core/ui/win_tab.h"
#include "include/core/SkPathBuilder.h"
#include "lessons/runner.h"
#include "tips/stage.h"
#include "tips/tips_window.h"
#include "yoga/Yoga.h"

namespace fn::lessons {

using namespace fn::ui;

namespace {
SkPaint fillOf(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
SkPaint lineOf(SkColor c, float w) { SkPaint p = fillOf(c); p.setStyle(SkPaint::kStroke_Style); p.setStrokeWidth(w); return p; }

// a line that can be clicked: a name, and at its right a key, a time or what it is
class HelpLine : public View {
 public:
  enum Mark { No, Open, Done, Film };
  HelpLine(const std::string& name, const std::string& right, std::function<void()> go, Mark m = No) : fGo(std::move(go)), fMark(m) {
    row().alignItems(1).gap(10);
    height(26);
    YGNodeStyleSetPadding(node(), YGEdgeLeft, m == No ? 8 : 28);
    YGNodeStyleSetPadding(node(), YGEdgeRight, 8);
    cursor = Cursor::Point;
    fName = add<Label>(name, 2, Label::Ink);
    fName->oneLine();
    fName->grow();
    fName->shrink(1);
    if (!right.empty()) { Label* r = add<Label>(right, 1, Label::Mut); r->oneLine(); r->shrink(0); }
  }
  void pick(bool on) { if (on != fPicked) { fPicked = on; invalidate(); } }
  void go() { if (fGo) fGo(); }
  void paint(SkCanvas* c, const Ctx& x) override {
    if (hovered() || fPicked) c->drawRRect(SkRRect::MakeRectXY(bounds(), ctlCorner(5), ctlCorner(5)), fillOf(withAlpha(x.th.ink, fPicked ? .13f : .08f)));
    const SkRect r = SkRect::MakeXYWH(8, bounds().height() / 2 - 6, 12, 12);
    if (fMark == Open) c->drawOval(r.makeInset(.5f, .5f), lineOf(x.th.mut, 1));
    if (fMark == Done) {
      c->drawOval(r, fillOf(x.th.ok));
      SkPathBuilder b;
      b.moveTo(r.left() + 3.2f, r.top() + 6.3f).lineTo(r.left() + 5.3f, r.top() + 8.3f).lineTo(r.left() + 8.9f, r.top() + 4);
      c->drawPath(b.detach(), lineOf(inkOn(x.th.ok), 1.5f));
    }
    if (fMark == Film) {
      SkPathBuilder b;
      b.moveTo(r.left() + 3, r.top() + 1.5f).lineTo(r.left() + 10.5f, r.centerY()).lineTo(r.left() + 3, r.bottom() - 1.5f).close();
      c->drawPath(b.detach(), fillOf(x.th.mut));
    }
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down) return e.button == 0;
    if (e.kind == PointerEvent::Up) { if (bounds().contains(p.x(), p.y())) go(); return true; }
    return false;
  }
  std::string describe() const override { return fName->text(); }

 private:
  std::function<void()> fGo;
  Mark fMark;
  Label* fName;
  bool fPicked = false;
};

// one of the two ways: a small picture, its name and a line under it
class Door : public View {
 public:
  Door(bool point, std::function<void()> go) : fPoint(point), fGo(std::move(go)) {
    width(140).padding(9).gap(3);
    YGNodeStyleSetPadding(node(), YGEdgeTop, 76);
    cursor = Cursor::Point;
    add<Label>(point ? "Point at things" : "Tutorials", 2, Label::Ink, 600);
    add<Label>(point ? "Move over anything and read what it does." : "Step by step in your song, and short films.", 1, Label::Mut)->lines(2);
  }
  bool canFocus() const override { return true; }
  bool enterPresses() const override { return true; }
  bool key(const KeyEvent& e) override { if (e.key != Key::Enter) return false; fGo(); return true; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& t = x.th;
    const float r = ctlCorner(8);
    c->drawRRect(SkRRect::MakeRectXY(bounds(), r, r), fillOf(withAlpha(t.ink, hovered() ? .1f : .05f)));
    c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(.5f, .5f), r, r), lineOf(hovered() || focused() ? t.accent : withAlpha(t.ink, .12f), 1));
    c->save();
    const SkRect s = SkRect::MakeXYWH(9, 9, bounds().width() - 18, 60);
    c->clipRRect(SkRRect::MakeRectXY(s, ctlCorner(5), ctlCorner(5)), true);
    c->drawRect(s, fillOf(t.bg));
    auto bar = [&](float X, float Y, float W, float H, SkColor col, float q = 2) { c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(s.left() + X, s.top() + Y, W, H), q, q), fillOf(col)); };
    const SkColor soft = withAlpha(t.ink, .16f);
    if (fPoint) {
      for (int k = 0; k < 4; ++k) bar(8 + 18.f * k, 9, 14, 10, k == 1 ? t.accent : soft);
      bar(38, 27, 72, 26, t.tip | 0xff000000, 4);
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(s.left() + 38.5f, s.top() + 27.5f, 71, 25), 4, 4), lineOf(t.tipEdge, 1));
      bar(45, 33, 30, 4, withAlpha(t.tipInk, .85f));
      bar(45, 42, 56, 3, withAlpha(t.tipInk, .4f));
      tips::drawHand(c, Cursor::Arrow, {s.left() + 34, s.top() + 15}, .85f, pixelScale());
    } else {
      for (int k = 0; k < 4; ++k) bar(7, 9 + 12.f * k, 48, 8, soft);
      const SkRect ring = SkRect::MakeXYWH(s.left() + 5, s.top() + 19, 52, 12);
      for (int k = 0; k < 3; ++k) bar(10 + 15.f * k, 22, 11, 6, withAlpha(t.ok, .9f), 1.5f);
      c->drawRRect(SkRRect::MakeRectXY(ring, 3, 3), lineOf(t.accent, 1.6f));
      bar(68, 8, 45, 44, t.flat ? t.panel : t.panel2, 4);
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(s.left() + 68.5f, s.top() + 8.5f, 44, 43), 4, 4), lineOf(t.tipEdge, 1));
      bar(74, 15, 5, 5, t.ok, 2.5f);
      bar(83, 16, 24, 3, soft);
      bar(74, 24, 5, 5, t.accent, 2.5f);
      bar(83, 25, 20, 3, withAlpha(t.ink, .6f));
      bar(85, 38, 23, 8, t.accentFill, 2);
    }
    c->restore();
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down) return e.button == 0;
    if (e.kind == PointerEvent::Up) { if (bounds().contains(p.x(), p.y())) fGo(); return true; }
    return false;
  }
  std::string describe() const override { return fPoint ? "Point at things" : "Tutorials"; }

 private:
  bool fPoint;
  std::function<void()> fGo;
};

bool allIn(const std::string& where, const std::vector<std::string>& words) {
  const std::string l = lower(where);
  for (auto& w : words) if (l.find(w) == std::string::npos) return false;
  return !words.empty();
}

class HelpMenu : public Box {
 public:
  explicit HelpMenu(AppCore& a) : Box(Box::Panel2, kWindowCorner, true), app(a) {
    width(310).padding(10).gap(8);
    movable = false;
    outset = 14;
    winId = "help.menu";
    fField = add<TextField>("", "Search help", 290);
    fField->onChange = [this](const std::string& t) { find(t); };
    fHits = add<View>();
    fHits->setHidden(true);
    fDoors = add<View>();
    fDoors->row().gap(10);
    fDoors->add<Door>(true, [this] { run("help.tutorial"); });
    fDoors->add<Door>(false, [this] { run("help.lessons"); });
    fFoot = add<View>();
    fFoot->row().gap(4);
    for (auto& [n, id] : {std::pair{"Keys", "help.shortcuts"}, std::pair{"What is new", "help.whatsNew"}}) {
      Button* b = fFoot->add<Button>(n, [this, id = std::string(id)] { run(id); });
      b->quiet = true;
      b->menuMark = false;
    }
  }
  void open() { window()->focus(fField); }
  TextField* searchField() const { return fField; }
  std::string describe() const override { return "Help"; }
  bool key(const KeyEvent& e) override {
    const int n = (int)fLines.size();
    if (e.key == Key::Escape) { window()->closeLayer(this); return true; }
    if ((e.key == Key::Down || e.key == Key::Up) && n) { pick((fAt + (e.key == Key::Down ? 1 : n - 1)) % n); return true; }
    if (e.key == Key::Enter && n && window()->focused() == fField) { fLines[(size_t)fAt]->go(); return true; }
    return false;
  }
  void wake(double) override {  // never inside the line's own click
    if (!fThen) return;
    auto then = std::move(fThen);
    window()->closeLayer(this);
    then();
  }

 private:
  void later(std::function<void()> f) { fThen = std::move(f); wakeAt(window()->now()); }
  void run(const std::string& id) { AppCore* a = &app; later([a, id] { a->frame().cmds.run(id); }); }
  void pick(int k) { for (int i = 0; i < (int)fLines.size(); ++i) fLines[(size_t)i]->pick(i == k); fAt = k; }
  void find(const std::string& typed) {
    std::vector<std::string> words;
    std::string w;
    for (char c : lower(typed) + " ") { if (c == ' ') { if (!w.empty()) words.push_back(w); w.clear(); } else w += c; }
    fLines.clear();
    fHits->clearChildren();
    auto line = [&](const std::string& n, const std::string& right, std::function<void()> go) { fLines.push_back(fHits->add<HelpLine>(n, right, std::move(go))); };
    AppCore* a = &app;
    std::set<std::string> seen;
    auto lessonsBy = [&](bool steps) {  // by name, or by what its steps teach
      for (const LessonDef* l : ordered()) {
        std::string in = l->title;
        if (steps) { in += std::string(" ") + l->goal; for (auto& s : l->steps) in += std::string(" ") + s.title; }
        if (seen.size() < 3 && !seen.count(l->id) && allIn(in, words)) { seen.insert(l->id); line(l->title, "Tutorial · " + std::to_string(l->minutes) + " min", [this, id = std::string(l->id)] { run(id); }); }
      }
    };
    std::set<std::string> films;
    auto filmsBy = [&](bool all) {
      for (auto& t : tips::all())
        if (films.size() < 3 && !films.count(t.id) && allIn(std::string(t.title) + (all ? std::string(" ") + t.text : ""), words)) { films.insert(t.id); line(t.title, "Short film", [this, a, id = std::string(t.id)] { later([a, id] { tips::open(a->ui(), id); }); }); }
    };
    lessonsBy(false);
    filmsBy(false);
    int k = 0;
    if (!words.empty())
      for (auto& m : app.frame().cmds.search(typed, 60)) {
        if (k >= 4) break;
        const std::string& id = m.cmd->id;
        if (id.rfind("lm.", 0) == 0 || id == "help.menu" || !allIn(m.cmd->title + " " + m.cmd->keywords, words)) continue;
        ++k;
        line(m.cmd->title, app.frame().cmds.keyText(id), [this, id] { run(id); });
      }
    lessonsBy(true);
    filmsBy(true);
    if (!words.empty() && fLines.empty()) fHits->add<Label>("Nothing found", 2, Label::Mut)->padding(5, 8);
    fHits->setHidden(words.empty());
    fDoors->setHidden(!words.empty());
    fFoot->setHidden(!words.empty());
    pick(0);
    relayout();
    invalidate();
  }
  AppCore& app;
  TextField* fField;
  View *fHits, *fDoors, *fFoot;
  std::vector<HelpLine*> fLines;
  int fAt = 0;
  std::function<void()> fThen;
};

// Tutorials by what they are for, then the short films by their area
class ListWin : public Box {
 public:
  explicit ListWin(AppCore& a) : Box(Box::Panel2, kWindowCorner, true), app(a) {
    padding(12).gap(6);
    outset = 14;
    winId = "help.lessons";
    addFloatPill(this, "Tutorials");
    const float H = std::clamp(a.ui().size().height() - 190, 240.f, 610.f);
    fList = add<ScrollView>();
    fList->width(400).height(H);
    View* L = fList->content();
    YGNodeStyleSetPadding(L->node(), YGEdgeRight, 10);  // the scroll bar's own room
    auto head = [&](const std::string& t) { L->add<Label>(t, 1, Label::Mut, 600)->padding(8, 8); };
    for (auto* g : goals()) {
      head(g);
      for (auto& l : all()) {
        if (std::string(l.goal) != g) continue;
        const int p = progress(l.id), n = (int)l.steps.size();
        const std::string id = l.id;
        L->add<HelpLine>(l.title, p > 0 && p < n ? "Step " + std::to_string(p + 1) + " of " + std::to_string(n) : std::to_string(l.minutes) + " min",
                     [this, id, p, n] { later([id, p, n] { lessons::start(id, p < n ? p : 0); }); }, p >= n ? HelpLine::Done : HelpLine::Open);
      }
    }
    AppCore* ap = &app;
    std::string area;
    for (auto& t : tips::all()) {
      if (area != t.area) head("Short films · " + (area = t.area));
      L->add<HelpLine>(t.title, "", [this, ap, id = std::string(t.id)] { later([ap, id] { tips::open(ap->ui(), id); }); }, HelpLine::Film);
    }
  }
  std::string describe() const override { return "Tutorials"; }
  bool key(const KeyEvent& e) override {
    if (e.key != Key::Escape) return false;
    window()->closeLayer(this);
    return true;
  }
  void wake(double) override {
    if (!fThen) return;
    auto then = std::move(fThen);
    window()->closeLayer(this);
    then();
  }

 private:
  void later(std::function<void()> f) { fThen = std::move(f); wakeAt(window()->now()); }
  AppCore& app;
  ScrollView* fList;
  std::function<void()> fThen;
};

View* layerCalled(AppCore& app, const char* id) {
  for (View* l : app.ui().layers()) if (l->winId == id) return l;
  return nullptr;
}
}  // namespace

Place helpPlace(Runner& R, const char* cmd, const char* typed) {
  Place p;
  if (View* v = layerCalled(R.app, "help.menu")) {
    HelpMenu* m = static_cast<HelpMenu*>(v);
    const frame::CommandDef* d = R.app.frame().cmds.find(cmd);
    p.r = viewRect(R, findView(m, [&](View* q) { return q != m && d && q->describe() == d->title; }));
    if (p.r.isEmpty()) { p.r = viewRect(R, m->searchField()); p.type = typed; }
    p.around = m->winRect();
  } else if (R.A()->helpButton()) p.r = viewRect(R, R.A()->helpButton());
  return p;
}

void openHelpMenu(AppCore& app) {
  Window& W = app.ui();
  if (View* v = layerCalled(app, "help.menu")) { W.closeLayer(v); return; }
  auto m = std::make_unique<HelpMenu>(app);
  HelpMenu* p = m.get();
  SkRect r = SkRect::MakeXYWH(W.size().width() - 60, 6, 30, 24);
  if (ArrangeScreen* A = app.arrangement(); A && A->helpButton() && !A->helpButton()->winRect().isEmpty()) r = A->helpButton()->winRect();
  const bool low = r.centerY() > W.size().height() / 2;  // the bars can stand at the foot
  W.openLayer(std::move(m), {std::clamp(r.right() - 310, 6.f, std::max(6.f, W.size().width() - 316)), low ? r.top() - 280 : r.bottom() + 6}, false, true);
  p->open();
}

void openList(AppCore& app) {
  Window& W = app.ui();
  if (View* v = layerCalled(app, "help.lessons")) { W.closeLayer(v); return; }
  W.openLayer(std::make_unique<ListWin>(app), {std::max(10.f, W.size().width() / 2 - 212), 86}, false, true);
}

}  // namespace fn::lessons
