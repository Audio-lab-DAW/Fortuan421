// Fortuan Native: the Tips window (see tips_window.h).
#include "tips/tips_window.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "core/app_core.h"
#include "core/safe_text.h"
#include "core/ui/theme.h"
#include "core/ui/widgets.h"
#include "core/ui/win_tab.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"
#include "tips/stage.h"

namespace fn::tips {
namespace {
using ui::Ctx;
using ui::Label;

std::string gLast;  // the tip shown last

const char* modName(uint32_t m) {
#if defined(__APPLE__)
  return m == kShift ? "Shift" : m == kAlt ? "Option" : m == kPrimary ? "Command" : "Control";
#else
  return m == kShift ? "Shift" : m == kAlt ? "Alt" : "Ctrl";
#endif
}

// The keys of a tip as key caps: the ones the hand holds now are lit
class KeyRow : public ui::View {
 public:
  explicit KeyRow(Stage* s) : fS(s) { height(kH); }
  static constexpr float kH = 30;
  void show(const Tip* t, const std::string& own) { fTip = t; fOwn = own; invalidate(); }
  void paint(SkCanvas* c, const Ctx& x) override {
    if (!fTip) return;
    float at = 0;
    const SkFont f = x.text.inter(600, 12), w = x.text.inter(400, 12);
    auto text = [&](const std::string& t, const SkFont& font, SkColor col, float px) {
      SkPaint p;
      p.setAntiAlias(true);
      p.setColor(col);
      utf8::draw(c, t, px, kH / 2 + 4.3f, font, p);
    };
    auto cap = [&](const std::string& t, bool lit) {
      const float tw = utf8::width(f, t), W = std::max(26.f, tw + 18);
      const SkRect r = SkRect::MakeXYWH(at + 0.5f, 2.5f, W, kH - 5);
      SkPaint p;
      p.setAntiAlias(true);
      p.setColor(lit ? x.th.accentFill : x.th.panel2);
      c->drawRRect(SkRRect::MakeRectXY(r, ui::ctlCorner(5), ui::ctlCorner(5)), p);
      p.setStyle(SkPaint::kStroke_Style);
      p.setStrokeWidth(1);
      p.setColor(lit ? x.th.accentFill : x.th.line);
      c->drawRRect(SkRRect::MakeRectXY(r, ui::ctlCorner(5), ui::ctlCorner(5)), p);
      text(t, f, lit ? x.th.onAccent : x.th.ink, at + (W - tw) / 2);
      at += W + 6;
    };
    // a command's own key, as it is set now, in place of the usual one
    if (!fOwn.empty()) { cap(fOwn, fS->anyKey()); return; }
    for (const Cap& k : fTip->caps) {
      if (k.mod) cap(modName(k.mod), fS->held() & k.mod);
      else if (k.key != Key::Unknown) cap(frame::Registry::shortcutText(k.key, 0), fS->pressed(k.key));
      else if (k.word) {
        if (at > 0) { text("+", w, x.th.mut, at + 1); at += 14; }
        text(k.word, w, fS->pressing() ? x.th.ink : x.th.lab, at);
        at += utf8::width(w, k.word) + 10;
      }
    }
  }
  bool hitSelf(SkPoint) const override { return false; }
  std::string describe() const override {
    std::string s;
    if (fTip) for (const Cap& k : fTip->caps) s += (s.empty() ? "" : " + ") + std::string(k.mod ? modName(k.mod) : k.word ? k.word : frame::Registry::shortcutText(k.key, 0));
    return s;
  }

 private:
  Stage* fS;
  const Tip* fTip = nullptr;
  std::string fOwn;
};

// one line of the list
class Row : public ui::View {
 public:
  Row(const Tip* t, std::function<void()> go) : tipOf(t), fGo(std::move(go)) {
    height(26);
    cursor = Cursor::Point;
  }
  const Tip* tipOf;
  void setOn(bool on) { if (on != fOn) { fOn = on; invalidate(); } }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect r = bounds();
    if (fOn || hovered()) {
      SkPaint p;
      p.setAntiAlias(true);
      p.setColor(fOn ? x.th.accentFill : SkColorSetA(x.th.ink, 18));
      c->drawRRect(SkRRect::MakeRectXY(r, ui::ctlCorner(4), ui::ctlCorner(4)), p);
    }
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(fOn ? x.th.onAccent : x.th.ink);
    utf8::draw(c, tipOf->title, 9, r.centerY() + 4.2f, x.text.inter(400, 12), p);
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind != PointerEvent::Down || e.button != 0) return false;
    fGo();
    return true;
  }
  std::string describe() const override { return tipOf->title; }

 private:
  std::function<void()> fGo;
  bool fOn = false;
};

class TipsWindow : public ui::Box {
 public:
  static constexpr float kList = 236, kStageW = 660, kStageH = 388;
  TipsWindow() : ui::Box(ui::Box::Panel2, ui::kWindowCorner, true) {
    winId = "help.tips";
    setGlass("tips");
    outset = 14;
    row().padding(14).gap(14);
    ui::addFloatPill(this, "Tips");
    fList = add<ui::ScrollView>();
    fList->width(kList).height(kStageH + 112);
    const char* area = "";
    for (const Tip& t : all()) {
      if (std::string(area) != t.area) {
        auto* h = fList->content()->add<Label>(area = t.area, 1, Label::Mut, 600);
        h->padding(9, 9);
      }
      fRows.push_back(fList->content()->add<Row>(&t, [this, id = std::string(t.id)] { pick(id); }));
    }
    View* right = add<View>();
    right->width(kStageW).gap(8);
    stage = right->add<Stage>();
    stage->width(kStageW).height(kStageH);
    fKeys = right->add<KeyRow>(stage);
    stage->onKeys = [this] { fKeys->invalidate(); };
    fTitle = right->add<Label>("", 4, Label::Ink, 600);
    fText = right->add<Label>("", 3, Label::Lab);
    fText->lines(2);
  }
  Stage* stage;

  void pick(const std::string& id) {
    const Tip* t = find(id);
    if (!t) t = &all().front();
    gLast = t->id;
    // the stage keeps its place: a taller tip is drawn smaller, never cut
    const float k = std::min(kStageW / t->size.width(), kStageH / t->size.height());
    stage->width(std::round(t->size.width() * k)).height(std::round(t->size.height() * k));
    stage->alignSelf(1);
    for (Row* r : fRows) r->setOn(r->tipOf == t);
    fTitle->setText(t->title);
    std::string s = t->text;
    for (auto [word, mod] : {std::pair{"{Alt}", (uint32_t)kAlt}, std::pair{"{Mod}", (uint32_t)kPrimary}})
      for (size_t i; (i = s.find(word)) != std::string::npos;) s.replace(i, 5, modName(mod));
    fText->setText(s);
    const bool byKey = std::any_of(t->caps.begin(), t->caps.end(), [](const Cap& c) { return c.key != Key::Unknown; });
    fKeys->show(t, byKey && t->command && window()->keyOf ? window()->keyOf(t->command) : "");
    relayout();
    window()->layoutNow();
    stage->show(t);
  }
  void step(int d) {
    const auto& T = all();
    const int n = (int)T.size();
    for (int i = 0; i < n; ++i) if (stage->tip() == &T[(size_t)i]) { pick(T[(size_t)((i + d + n) % n)].id); return; }
  }
  bool canFocus() const override { return true; }
  bool key(const KeyEvent& e) override {
    if (!e.down) return false;
    if (e.key == Key::Escape) { window()->closeLayer(this); return true; }
    if (e.key == Key::Down || e.key == Key::Right) { step(1); return true; }
    if (e.key == Key::Up || e.key == Key::Left) { step(-1); return true; }
    return false;
  }
  std::string describe() const override { return "Tips"; }

 private:
  ui::ScrollView* fList;
  std::vector<Row*> fRows;
  KeyRow* fKeys;
  Label *fTitle, *fText;
};
}  // namespace

ui::View* open(ui::Window& w, const std::string& id) {
  auto v = std::make_unique<TipsWindow>();
  TipsWindow* t = v.get();
  const SkSize s = w.size();
  w.openLayer(std::move(v), {std::max(10.f, (s.width() - 938) / 2), std::max(40.f, (s.height() - 528) / 2)}, false, false);
  w.focus(t);
  t->pick(id.empty() ? gLast : id);
  return t;
}
Stage* stageOf(ui::View* v) { return static_cast<TipsWindow*>(v)->stage; }
void pick(ui::View* v, const std::string& id) { static_cast<TipsWindow*>(v)->pick(id); }

void install(AppCore& app) {
  frame::Registry& R = app.frame().cmds;
  if (R.find("help.tips")) return;
  frame::CommandDef d;
  d.id = "help.tips";
  d.title = "Tips…";
  d.group = "Help";
  d.keywords = "tips tricks shortcuts gestures learn functions show me how picture";
  AppCore* ap = &app;
  d.run = [ap] {
    ui::Window& w = ap->ui();
    for (ui::View* l : w.layers()) if (l->winId == "help.tips") { w.closeLayer(l); return; }
    open(w);
  };
  R.add(std::move(d));
}

}  // namespace fn::tips
