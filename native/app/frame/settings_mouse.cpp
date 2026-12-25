// Fortuan Native: Settings > Arrange > Mouse tools (frame/settings_mouse.h). Nothing here moves by itself.
#include "frame/settings_mouse.h"

#include <algorithm>

#include "arrange/draw_util.h"
#include "arrange/frame_bars.h"
#include "frame/settings_look.h"
#include "yoga/Yoga.h"

namespace fn::frame {
using namespace ui;
using Tool = ArrangeScreen::Tool;

ArrangeScreen*& mouseToolsOf() {
  static ArrangeScreen* a = nullptr;
  return a;
}

namespace {
const MouseTrigger kLeft{0, 0}, kRight{0, 1};
constexpr const char* kPref = "arrange.mouseTools";

SkPaint ring(SkColor col, float w) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setStroke(true);
  p.setStrokeWidth(w);
  p.setColor(col);
  return p;
}
void face(SkCanvas* c, const Theme& th, const SkRect& r, bool on, bool hot) {
  const SkRRect box = SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), ctlCorner(6), ctlCorner(6));
  c->drawRRect(box, fillP(on ? withAlpha(th.accent, 0.16f) : withAlpha(th.ink, hot ? 0.09f : 0.045f)));
  c->drawRRect(box, ring(on ? th.accent : withAlpha(th.ink, hot ? 0.32f : 0.14f), on ? 1.5f : 1));
}
float triggerWide(const Ctx& x, const MouseTrigger& t, float size) {
  const std::string k = triggerKeys(t.mods);
  return (k.empty() ? 0 : textW(x, k, size) + 5) + 11;
}
void trigger(SkCanvas* c, const Ctx& x, const MouseTrigger& t, float at, float cy, float size, SkColor col) {
  if (const std::string k = triggerKeys(t.mods); !k.empty()) {
    textAt(c, x, k, at, cy + size * 0.36f, size, col);
    at += textW(x, k, size) + 5;
  }
  drawMouse(c, SkRect::MakeXYWH(at + (t.button > 2 ? 1 : 0), cy - 7, 10, 14), t.button, col);
}

// a thing to click that says what it is
class Tap : public View {
 public:
  explicit Tap(std::string said) : fSaid(std::move(said)) { cursor = Cursor::Point; shrink(0); }
  std::function<void()> run;
  std::string describe() const override { return fSaid; }
  bool canFocus() const override { return true; }
  bool enterPresses() const override { return true; }
  void hoverChanged() override { invalidate(); }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind != PointerEvent::Down) return false;
    if (e.button == 0) go();
    return true;
  }
  bool key(const KeyEvent& e) override {
    if (!e.down || (e.key != Key::Enter && e.key != Key::Space)) return false;
    go();
    return true;
  }

 private:
  void go() { if (run) run(); }
  std::string fSaid;
};

// one tool of the mouse, or the plus
class ToolBox : public Tap {
 public:
  ToolBox(const MouseTrigger& t, Tool tool, bool lit) : Tap(triggerName(t) + ": " + toolInfo(tool).name), fOn(t), fTool(tool), fLit(lit) { width(96); height(98); }
  ToolBox() : Tap("Add a mouse tool"), fPlus(true) { width(96); height(98); }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& th = x.th;
    const SkRect b = SkRect::MakeWH(bounds().width(), bounds().height());
    if (fPlus) {
      const float cx = b.centerX();
      if (fLit) face(c, th, b, true, hovered());
      else c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), ctlCorner(6), ctlCorner(6)), ring(withAlpha(th.ink, hovered() ? 0.4f : 0.2f), 1));
      const SkColor q = hovered() || fLit ? th.ink : th.lab;
      c->drawRect(SkRect::MakeXYWH(cx - 9, 42, 18, 1.6f), fillP(q));
      c->drawRect(SkRect::MakeXYWH(cx - 0.8f, 33.8f, 1.6f, 18), fillP(q));
      const std::string s = "Add a tool";
      textAt(c, x, s, cx - textW(x, s, 11) / 2, 84, 11, q);
      return;
    }
    face(c, th, b, fLit, hovered());
    trigger(c, x, fOn, b.centerX() - triggerWide(x, fOn, 12) / 2, 17, 12, th.lab);
    drawToolIcon(c, fTool, SkRect::MakeXYWH(b.centerX() - 15, 32, 30, 30), fLit ? th.accent : th.ink);
    const std::string n = toolInfo(fTool).name;
    textAt(c, x, n, b.centerX() - textW(x, n, 11.5f) / 2, 84, 11.5f, th.ink);
  }
  void light(bool on) { fLit = on; }

 private:
  MouseTrigger fOn;
  Tool fTool = Tool::Pointer;
  bool fLit = false, fPlus = false;
};

// a tool to choose: its picture and its name
class ToolTile : public Tap {
 public:
  ToolTile(Tool t, bool on) : Tap(std::string("Tool: ") + toolInfo(t).name), fTool(t), fOn(on) { width(104); height(30); tip = toolInfo(t).what; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect b = SkRect::MakeWH(bounds().width(), bounds().height());
    face(c, x.th, b, fOn, hovered());
    drawToolIcon(c, fTool, SkRect::MakeXYWH(9, 7, 16, 16), fOn ? x.th.accent : x.th.lab);
    textAt(c, x, toolInfo(fTool).name, 32, 19, 11.5f, x.th.ink);
  }

 private:
  Tool fTool;
  bool fOn;
};

// a usual one, to add with a click
class TriggerChip : public Tap {
 public:
  explicit TriggerChip(const MouseTrigger& t) : Tap("Add on " + triggerName(t)), fOn(t) { height(24); }
  void paint(SkCanvas* c, const Ctx& x) override {
    face(c, x.th, SkRect::MakeWH(bounds().width(), bounds().height()), false, hovered());
    const std::string s = triggerName(fOn);
    textAt(c, x, s, (bounds().width() - textW(x, s, 11)) / 2, 16, 11, x.th.lab);
  }

 private:
  MouseTrigger fOn;
};

// the field that learns a trigger: it is pressed with the keys and the button that are wanted
class LearnField : public View {
 public:
  std::function<void(const MouseTrigger&)> took;
  LearnField() { height(74); cursor = Cursor::Point; }
  std::string describe() const override { return "Press here with the keys and the button you want"; }
  bool sideButtons() const override { return true; }
  void hoverChanged() override { fMods = 0; invalidate(); }
  void keysChanged(SkPoint, uint32_t mods) override { fMods = mods & kTriggerMods; invalidate(); }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind != PointerEvent::Down) return false;
    if (took) took({e.mods & kTriggerMods, std::min(e.button, kMouseButtons - 1)});
    return true;
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& th = x.th;
    const SkRect b = SkRect::MakeWH(bounds().width(), bounds().height());
    c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), ctlCorner(6), ctlCorner(6)), fillP(withAlpha(th.accent, hovered() ? 0.16f : 0.08f)));
    c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), ctlCorner(6), ctlCorner(6)), ring(withAlpha(th.accent, hovered() ? 1 : 0.6f), 1));
    const std::string keys = triggerKeys(fMods);
    const std::string one = keys.empty() ? "Hold the keys you want and click here with the button you want" : keys + " is held: now click";
    const std::string two = keys.empty() ? "For example hold " + triggerKeys(kPrimary) + " and click, or press the middle button here" : "With the left, the right or any other button";
    textAt(c, x, one, b.centerX() - textW(x, one, 12.5f) / 2, 33, 12.5f, th.ink);
    textAt(c, x, two, b.centerX() - textW(x, two, 11) / 2, 52, 11, th.lab);
  }

 private:
  uint32_t fMods = 0;
};

class MousePage : public View {
 public:
  explicit MousePage(Prefs& p) : fP(p) {
    gap(12);
    build();
    fObs = p.observe([this](const std::string& id) { if ((id == kPref || id == "arrange.toolRight") && !fMine) again(); });
  }
  ~MousePage() override { fP.unobserve(fObs); }
  std::string describe() const override { return "Mouse tools page"; }
  void wake(double) override { build(); }

 private:
  enum class Open { Nothing, Add, Tool, Change };
  std::vector<MouseTool> list() const { return readMouseTools(fP.text(kPref)); }
  void write(const std::vector<MouseTool>& v) {
    fMine = true;
    fP.set(kPref, Json(writeMouseTools(v)));
    fMine = false;
    again();
  }
  void show(Open o, MouseTrigger t = {}) { fOpen = o; fAt = t; fSay.clear(); again(); }

  Tool rightNow() const {
    const std::string r = fP.text("arrange.toolRight");
    for (auto& i : arrangeTools()) if (r == i.id) return i.tool;
    return Tool::Menu;
  }

  // the page is made again on the next frame: the click that asks for it is still in one of its views
  void again() { if (window()) wakeAt(window()->now()); else build(); }

  void build() {
    clearChildren();
    ArrangeScreen* A = mouseToolsOf();
    const std::vector<MouseTool> v = list();
    if ((fOpen == Open::Tool || fOpen == Open::Change) && !(fAt == kLeft) && !(fAt == kRight) && std::none_of(v.begin(), v.end(), [&](auto& m) { return m.on == fAt; })) fOpen = Open::Nothing;
    Card* c = add<Card>();
    c->padding(12, 12).gap(10);
    c->add<Label>("The left and the right click each have a tool. Add more: one on a key you hold while you click, or on another mouse button", 2, Label::Lab)->lines(2);
    View* row = c->add<View>();
    row->row().wrap().gap(8);
    auto box = [&](const MouseTrigger& t, Tool tool) {
      ToolBox* b = row->add<ToolBox>(t, tool, (fOpen == Open::Tool || fOpen == Open::Change) && fAt == t);
      b->run = [this, t] { if (fOpen == Open::Tool && fAt == t) show(Open::Nothing); else show(Open::Tool, t); };
    };
    box(kLeft, A ? A->tool : Tool::Pointer);
    box(kRight, rightNow());
    for (const MouseTool& m : v) box(m.on, m.tool);
    ToolBox* plus = row->add<ToolBox>();
    plus->light(fOpen == Open::Add);
    plus->run = [this] { show(fOpen == Open::Add ? Open::Nothing : Open::Add); };
    if (fOpen == Open::Add || fOpen == Open::Change) learn(v);
    if (fOpen == Open::Tool) editor(A, v);
    c = add<Card>();
    c->padding(10, 12).gap(4);
    for (const char* s : {"An added tool works on the clips and on the empty ground of the tracks, and in the note editor on the notes. The ruler, automation lines and a selected time range keep what these keys always do there.",
                          "The bar over the tracks shows up to four tools. With more, the fourth button is the added tool you used last."})
      c->add<Label>(s, 1, Label::Mut)->lines(3);
    relayout();
  }

  View* head(Card* c, const std::string& title) {
    View* h = c->add<View>();
    h->row().gap(6);
    YGNodeStyleSetAlignItems(h->node(), YGAlignCenter);
    h->add<Label>(title, 2, Label::Ink, 600);
    h->add<View>()->grow(1);
    return h;
  }

  void learn(const std::vector<MouseTool>& v) {
    const bool change = fOpen == Open::Change;
    Card* c = add<Card>();
    c->padding(12, 12).gap(10);
    head(c, change ? "Another key or button for " + std::string(toolOf(v).name) : "A new tool: what do you press for it?")->add<Button>("Cancel", [this, change] { if (change) show(Open::Tool, fAt); else show(Open::Nothing); });
    c->add<LearnField>()->took = [this](const MouseTrigger& t) { take(t); };
    if (!fSay.empty()) c->add<Label>(fSay, 2, Label::Accent)->lines(2);
    View* chips = c->add<View>();
    chips->row().wrap().gap(6);
    YGNodeStyleSetAlignItems(chips->node(), YGAlignCenter);
    chips->add<Label>("Or one of these:", 1, Label::Mut);
    std::vector<MouseTrigger> usual{{kPrimary, 0}, {kAlt, 0}, {kShift, 0}, {0, 2}, {0, 3}, {0, 4}};
    if (kPrimary == kCmd) usual.insert(usual.begin() + 3, {kCtrl, 0});
    for (const MouseTrigger& t : usual) {
      if (std::any_of(v.begin(), v.end(), [&](auto& m) { return m.on == t; })) continue;
      TriggerChip* b = chips->add<TriggerChip>(t);
      b->width(float(triggerName(t).size()) * 6.f + 16);
      b->run = [this, t] { take(t); };
    }
  }

  static const ToolInfo& infoOf(const std::vector<MouseTool>& v, const MouseTrigger& t) {
    for (auto& m : v) if (m.on == t) return toolInfo(m.tool);
    return toolInfo(Tool::Pointer);
  }
  const ToolInfo& toolOf(const std::vector<MouseTool>& v) const { return infoOf(v, fAt); }

  void take(const MouseTrigger& t) {
    std::vector<MouseTool> v = list();
    if (!goodTrigger(t)) {
      fSay = triggerName(t) + " has its own tool already. Hold a key with it, or press another button";
      again();
      return;
    }
    if (std::any_of(v.begin(), v.end(), [&](auto& m) { return m.on == t; }) && !(fOpen == Open::Change && t == fAt)) {
      fOpen = Open::Tool;
      fAt = t;
      fSay = triggerName(t) + " has a tool already. Change it here";
      again();
      return;
    }
    if (fOpen == Open::Change) {
      for (MouseTool& m : v) if (m.on == fAt) m.on = t;
    } else {  // the first tool that is nowhere yet
      MouseTool n;
      n.on = t;
      ArrangeScreen* A = mouseToolsOf();
      for (Tool k : {Tool::Marquee, Tool::Scissors, Tool::Pencil, Tool::Eraser, Tool::Mute, Tool::Fade, Tool::Glue, Tool::Listen, Tool::Pointer})
        if (!(A && A->tool == k) && rightNow() != k && std::none_of(v.begin(), v.end(), [&](auto& m) { return m.tool == k; })) { n.tool = k; break; }
      v.push_back(n);
    }
    fOpen = Open::Tool;
    fAt = t;
    fSay.clear();
    write(v);
  }

  void editor(ArrangeScreen* A, const std::vector<MouseTool>& v) {
    Card* c = add<Card>();
    c->padding(12, 12).gap(10);
    View* h = head(c, triggerName(fAt));
    View* tiles = c->add<View>();
    tiles->row().wrap().gap(6);
    if (fAt == kLeft || fAt == kRight) {  // the same choice as in the menus of their buttons over the tracks
      const bool right = fAt == kRight;
      if (!right && !A) return;
      if (right) {
        for (auto& i : arrangeTools()) {
          if (i.tool == Tool::Pointer || i.tool == Tool::Warp || i.tool == Tool::Pitch || i.tool == Tool::Listen) continue;
          tiles->add<ToolTile>(i.tool, rightNow() == i.tool)->run = [this, t = i.tool] {
            fMine = true;
            if (ArrangeScreen* q = mouseToolsOf()) q->setToolRight(t);
            else fP.set("arrange.toolRight", Json(std::string(t == Tool::Menu ? "" : toolInfo(t).id)));
            fMine = false;
            again();
          };
        }
        return;
      }
      for (Tool t : moreToolChoices()) tiles->add<ToolTile>(t, A->tool == t)->run = [this, t] { if (ArrangeScreen* q = mouseToolsOf()) q->setTool(t); again(); };
      c->add<Label>("Warp and Pitch open their view on a clip: they are in the menu of the button over the tracks", 1, Label::Mut)->lines(2);
      return;
    }
    const auto it = std::find_if(v.begin(), v.end(), [&](auto& m) { return m.on == fAt; });
    if (it == v.end()) return;
    h->add<Button>("Change the key…", [this] { show(Open::Change, fAt); });
    h->add<Button>("Remove this tool", [this] {
      std::vector<MouseTool> all = list();
      std::erase_if(all, [&](auto& m) { return m.on == fAt; });
      fOpen = Open::Nothing;
      write(all);
    });
    for (Tool t : moreToolChoices())
      tiles->add<ToolTile>(t, it->tool == t)->run = [this, t] { edit([t](MouseTool& m) { m.tool = t; }); };
    View* n = c->add<View>();
    n->row().gap(8);
    YGNodeStyleSetAlignItems(n->node(), YGAlignCenter);
    n->add<Label>("In the note editor", 2, Label::Lab);
    Button* b = n->add<Button>(noteToolName(*it));
    b->onClick = [this, b, m = *it] {
      const SkRect r = b->winRect();
      openMenu(*window(), noteToolItems(m, [this](const std::string& id) { edit([id](MouseTool& q) { q.note = id; }); }), {r.left(), r.bottom() + 2}, this);
    };
    if (!fSay.empty()) c->add<Label>(fSay, 2, Label::Accent)->lines(2);
    if (const std::string was = triggerWas(fAt); !was.empty()) c->add<Label>(was, 1, Label::Mut)->lines(3);
  }

  void edit(const std::function<void(MouseTool&)>& f) {
    std::vector<MouseTool> all = list();
    for (MouseTool& m : all) if (m.on == fAt) f(m);
    fSay.clear();
    write(all);
  }

  Prefs& fP;
  Open fOpen = Open::Nothing;
  MouseTrigger fAt;
  std::string fSay;
  bool fMine = false;
  int fObs = 0;
};
}  // namespace

void addMousePage(View* page, Prefs& p) { page->add<MousePage>(p); }

View* openMouseSettings(Window& w, Prefs& p, std::function<void(const std::string&)> run) {
  const auto& sch = settingsSchema();
  const auto subs = settingSubPages("arrange");
  for (size_t i = 0; i < sch.size(); ++i) {
    if (sch[i].id != "arrange") continue;
    for (size_t k = 0; k < subs.size(); ++k)
      if (subs[k] == "Mouse tools") p.run["settings.page." + std::to_string(i)] = (int)k;
  }
  return openSettings(w, p, std::move(run), "arrange");
}

}  // namespace fn::frame
