// Fortuan Native: Settings > Arrange > Mouse tools (frame/settings_mouse.h). Nothing here moves by itself; while the page is open
// it looks every two seconds whether another mouse was plugged in.
#include "frame/settings_mouse.h"

#include <algorithm>
#include <cmath>
#include <sstream>

#include "arrange/draw_util.h"
#include "arrange/frame_bars.h"
#include "frame/keyboard_pic.h"
#include "frame/settings_look.h"
#include "include/core/SkImage.h"
#include "include/core/SkSurface.h"
#include "workshop/workshop.h"
#include "yoga/Yoga.h"

namespace fn::frame {
using namespace ui;
using Tool = ArrangeScreen::Tool;
using Item = ui::MenuItem;

ArrangeScreen*& mouseToolsOf() {
  static ArrangeScreen* a = nullptr;
  return a;
}
Registry*& mouseKeysOf() {
  static Registry* r = nullptr;
  return r;
}

namespace {
constexpr const char* kPref = "arrange.mouseTools";
constexpr const char* kUsual = "generic-5";

// the command whose key picks a tool up
const char* toolCommand(Tool t) {
  switch (t) {
    case Tool::Pointer: return "tool.pointer";
    case Tool::Pencil: return "tool.pencil";
    case Tool::Scissors: return "tool.scissors";
    case Tool::Glue: return "tool.glue";
    case Tool::Eraser: return "tool.eraser";
    case Tool::Mute: return "tool.mute";
    case Tool::Fade: return "tool.fade";
    case Tool::Marquee: return "tool.range";
    case Tool::Listen: return "tool.listen";
    default: return "";
  }
}

SkPaint ring(SkColor col, float w) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setStroke(true);
  p.setStrokeWidth(w);
  p.setColor(col);
  return p;
}
std::string brandAnd(const mice::Model& m) { return std::string(m.brand) == "Other mice" ? m.name : std::string(m.brand) + " " + m.name; }

std::function<void(SkCanvas*, SkPoint, SkColor)> toolIcon(Tool t) {
  return [t](SkCanvas* c, SkPoint p, SkColor col) { drawToolIcon(c, t, SkRect::MakeXYWH(p.x() - 7.5f, p.y() - 7.5f, 15, 15), col); };
}
}  // namespace

std::map<int, int> readButtonMap(const std::string& text) {
  std::map<int, int> m;
  std::stringstream in(text);
  for (std::string t; std::getline(in, t, ';');) {
    const size_t eq = t.find('=');
    if (eq == std::string::npos || eq == 0 || eq > 2 || !std::all_of(t.begin(), t.begin() + (long)eq, [](char c) { return c >= '0' && c <= '9'; })) continue;
    const std::vector<MouseTool> one = readMouseTools(t.substr(eq + 1) + "=marquee");  // the same words as in the tools' setting
    if (one.size() == 1 && !one[0].on.mods) m[std::stoi(t.substr(0, eq))] = one[0].on.button;
  }
  return m;
}
std::string writeButtonMap(const std::map<int, int>& m) {
  std::string s;
  for (auto& [b, code] : m) {
    const std::string one = writeMouseTools({{{0, code}, Tool::Marquee, ""}});
    if (!one.empty()) s += (s.empty() ? "" : ";") + std::to_string(b) + "=" + one.substr(0, one.find('='));
  }
  return s;
}

const mice::Model& mouseInUse(Host& host, const Prefs& p, std::string* said) {
  auto say = [&](const std::string& s) { if (said) *said = s; };
  if (const mice::Model* m = mice::model(p.text("mouse.model"))) { say("chosen by you"); return *m; }
  const mice::Model* pad = nullptr;
  std::string many, unknown;
  for (const MouseDevice& d : host.mice()) {
    if (const mice::Model* m = mice::modelOf(d)) {
      if (std::string(m->id).find("pad") == std::string::npos) { say("plugged in now"); return *m; }
      pad = m;
    } else if (mice::manyMice(d)) many = "A Logitech receiver doesn't say which mouse it belongs to: choose yours";
    else if (!d.name.empty()) unknown = "\"" + d.name + "\" is not in the list by that name: choose the one that looks most like it";
  }
  if (!many.empty() || !unknown.empty()) { say(many.empty() ? unknown : many); return *mice::model(kUsual); }
  if (pad) { say("in use now"); return *pad; }
  say("Choose yours, so the buttons are where you have them");
  return *mice::model(kUsual);
}

namespace {
class MousePage;

// the mouse, its buttons each with a line to what they do
class MouseView : public View {
 public:
  explicit MouseView(MousePage& p) : fPage(p) { setMeasured(); }
  void setModel(const mice::Model& m);
  void hot(int b) { if (b != fHot) { fHot = b; invalidate(); } }
  int hotNow() const { return fHot; }
  SkRect boxOf(int button) const { for (auto& k : fCalls) if (k.button == button) return k.r; return SkRect::MakeEmpty(); }

  std::string describe() const override { return fPic ? "Mouse: " + brandAnd(fPic->model()) : "Mouse"; }
  bool sideButtons() const override { return true; }
  bool canFocus() const override { return true; }
  bool ownsSpace() const override;
  SkSize measure(float maxW, bool, float, bool) override { return {maxW, height()}; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void hoverChanged() override;
  void keysChanged(SkPoint, uint32_t mods) override;
  bool key(const KeyEvent& e) override;

 private:
  struct Call {
    int button;
    bool left;
    SkRect r;
    SkPoint spot;
  };
  float height() const;
  void place();
  int at(SkPoint p) const;
  SkRect box() const;

  MousePage& fPage;
  std::unique_ptr<mice::Picture> fPic;
  std::vector<Call> fCalls;
  SkSize fFor{0, 0};
  int fHot = -1;
  sk_sp<SkImage> fArt;  // the picture at this size; its lights and shadows are drawn once
  std::string fArtKey;
};

class MousePage : public View {
 public:
  explicit MousePage(Prefs& p) : fP(p) {
    gap(12);
    fObs = p.observe([this](const std::string& id) {
      if (fMine) return;
      if (id == kPref || id == "arrange.toolRight" || id == "keys.layout" || id.rfind("mouse.", 0) == 0) again();
    });
  }
  ~MousePage() override {
    learn(-1);
    fP.unobserve(fObs);
  }
  std::string describe() const override { return "Mouse tools page"; }
  void wake(double now) override {
    if (fAgain) { fAgain = false; build(); }
    else if (auto m = window()->host().mice(); m != fSeen) build();
    else if (auto k = keyboardInUse(window()->host(), fP); fKeys && !(k == fKeys->keyboard())) build();
    wakeAt(now + 2);
  }

  // ---- what the pictures ask
  uint32_t mods() const { return fMods; }
  int learning() const { return fLearn; }
  int asking() const { return fAsk; }
  int code(int b) const {
    if (const auto it = fMap.find(b); it != fMap.end()) return it->second;
    const auto& v = fModel->buttons;
    return b >= 0 && b < (int)v.size() ? v[(size_t)b].code : -1;
  }
  // the tool of a button while these keys are held; false = it has none of the user's
  bool toolAt(uint32_t m, int code, Tool& t) const {
    if (code < 0) return false;
    if (!m && code < 2) {
      ArrangeScreen* A = mouseToolsOf();
      t = code == 0 ? (A ? A->tool : Tool::Pointer) : rightNow();
      return true;
    }
    for (const MouseTool& k : fTools) if (k.on == MouseTrigger{m, code}) { t = k.tool; return true; }
    return false;
  }
  std::string nameOf(int b) const { return fModel->buttons[(size_t)b].name; }

  void setHeld(uint32_t m) {  // keys held over the mouse
    const uint32_t was = fMods;
    fMods = (fKeys ? fKeys->mods() : 0) | (m & kTriggerMods);
    if (was != fMods) modsMoved();
  }

  // ---- what they tell
  void menu(int b, SkRect at) {
    if (fAsk >= 0) { teach(b, fAsk); return; }
    if (code(b) < 0) { learn(b); return; }
    openMenu(*window(), itemsFor({fMods, code(b)}, b), {at.left(), at.bottom() + 2}, this);
  }
  void pressed(int c) {  // a button of the real mouse over its picture
    if (fLearn >= 0) { teach(fLearn, c); return; }
    for (int b = 0; b < (int)fModel->buttons.size(); ++b)
      if (*fModel->buttons[(size_t)b].name && code(b) == c) {
        fMouse->hot(b);
        Tool t;
        say(toolAt(fMods, c, t) ? triggerName({fMods, c}) + ": " + toolInfo(t).name : "That is " + nameOf(b) + ". Click it in the picture to give it a tool");
        return;
      }
    fAsk = c;
    say("Your mouse pressed " + triggerName({0, c}) + ". Which one is it? Click it in the picture");
  }
  void learn(int b) {
    if (window()) window()->keyCapture = b >= 0;
    if (b == fLearn) return;
    fLearn = b;
    fAsk = -1;
    if (!fMouse) return;
    if (b >= 0) window()->focus(fMouse);
    say(b >= 0 ? "Now press " + nameOf(b) + " on your mouse, once, with the pointer over the picture" : "");
    fMouse->invalidate();
  }
  void teach(int b, int c) {
    if (c < 2) {
      learn(-1);
      say(triggerName({0, c}) + " is the button you click with. Press another one, or give this one something to send in your mouse's own program");
      return;
    }
    std::map<int, int> m = fMap;
    for (int k = 0; k < (int)fModel->buttons.size(); ++k) if (k != b && code(k) == c) m[k] = -1;  // one button, one place
    m[b] = c;
    std::erase_if(m, [](auto& k) { return k.second < 0; });
    fAsk = -1;
    learn(-1);
    set(std::string("mouse.map.") + fModel->id, writeButtonMap(m));
    fMap = std::move(m);
    say(isKeyButton(c) ? nameOf(b) + " sends the key " + triggerName({0, c}) + ". With a tool on it, that key is the tool over the tracks and stays a key everywhere else"
                       : "Got it. Click " + nameOf(b) + " again to give it a tool");
    fMouse->invalidate();
  }

  void build();

 private:
  Tool rightNow() const {
    const std::string r = fP.text("arrange.toolRight");
    for (auto& i : arrangeTools()) if (r == i.id) return i.tool;
    return Tool::Menu;
  }
  void set(const std::string& id, const std::string& v) {
    fMine = true;
    fP.set(id, Json(v));
    fMine = false;
  }
  void write(const std::vector<MouseTool>& v) {
    set(kPref, writeMouseTools(v));
    fTools = readMouseTools(fP.text(kPref));
    say("");
    redraw();
  }
  void redraw() {
    if (fMouse) fMouse->invalidate();
    if (fKeys) fKeys->invalidate();
  }
  void say(const std::string& s) {
    fSay = s;
    tell();
  }
  void tell() {
    if (!fLine) return;
    std::string s = fSay;
    if (s.empty() && fMods) s = "With " + triggerKeys(fMods) + " held the mouse has these tools. Click a button to choose one";
    if (s.empty()) s = "Click a button of the mouse to choose its tool. Hold a key, or click it below, and every button can have one more";
    fLine->setText(s);
    fLine->setRole(fLearn >= 0 || fAsk >= 0 ? Label::Accent : Label::Lab);
  }
  void modsMoved() {
    fSay.clear();
    tell();
    redraw();
  }
  // the page is made again on the next frame: the click that asks for it is still in one of its views
  void again() {
    fAgain = true;
    if (window()) wakeAt(window()->now());
  }

  View* head(Card* c, const std::string& title) {
    View* h = c->add<View>();
    h->row().gap(8);
    YGNodeStyleSetAlignItems(h->node(), YGAlignCenter);
    h->add<Label>(title, 2, Label::Ink, 600)->shrink(0);
    return h;
  }

  std::vector<Item> modelItems() {
    std::vector<Item> v;
    const std::string now = fP.text("mouse.model");
    auto pick = [this](const std::string& id) { return [this, id] { fP.set("mouse.model", Json(id)); }; };
    Item own;
    own.label = "The one that is plugged in";
    own.check = true;
    own.checked = now.empty();
    own.run = pick("");
    v.push_back(std::move(own));
    v.push_back({"-", {}});
    for (const mice::Model& m : mice::models()) {
      if (v.back().label != m.brand) {
        Item b;
        b.label = m.brand;
        v.push_back(std::move(b));
      }
      Item k;
      k.label = m.name;
      k.check = true;
      k.checked = now == m.id;
      k.run = pick(m.id);
      v.back().kids.push_back(std::move(k));
    }
    return v;
  }

  Item toolItem(Tool t, bool on, std::function<void()> run) {
    Item m;
    m.label = toolInfo(t).name;
    m.tip = toolInfo(t).what;
    m.icon = toolIcon(t);
    m.check = true;
    m.checked = on;
    m.run = std::move(run);
    return m;
  }

  std::vector<Item> itemsFor(const MouseTrigger& on, int b) {
    std::vector<Item> v;
    Item h;
    h.label = triggerName(on);
    h.head = true;
    h.sub = triggerWas(on);
    v.push_back(std::move(h));
    ArrangeScreen* A = mouseToolsOf();
    if (!on.mods && on.button == 0) {  // the same choice as in the menus of their buttons over the tracks
      for (Tool t : moreToolChoices()) v.push_back(toolItem(t, A && A->tool == t, [this, t] { if (ArrangeScreen* q = mouseToolsOf()) q->setTool(t); redraw(); }));
      return v;
    }
    if (!on.mods && on.button == 1) {
      for (auto& i : arrangeTools()) {
        if (i.tool == Tool::Pointer || i.tool == Tool::Warp || i.tool == Tool::Pitch || i.tool == Tool::Listen) continue;
        v.push_back(toolItem(i.tool, rightNow() == i.tool, [this, t = i.tool] {
          fMine = true;
          if (ArrangeScreen* q = mouseToolsOf()) q->setToolRight(t);
          else fP.set("arrange.toolRight", Json(std::string(t == Tool::Menu ? "" : toolInfo(t).id)));
          fMine = false;
          redraw();
        }));
      }
      return v;
    }
    const auto it = std::find_if(fTools.begin(), fTools.end(), [&](auto& m) { return m.on == on; });
    const bool has = it != fTools.end();
    for (Tool t : moreToolChoices())
      v.push_back(toolItem(t, has && it->tool == t, [this, on, t] {
        std::vector<MouseTool> all = fTools;
        const auto k = std::find_if(all.begin(), all.end(), [&](auto& m) { return m.on == on; });
        if (k != all.end()) k->tool = t;
        else all.push_back({on, t, ""});
        write(all);
      }));
    v.push_back({"-", {}});
    if (has) {
      Item n;
      n.label = "In the note editor";
      n.value = noteToolName(*it);
      n.kids = noteToolItems(*it, [this, on](const std::string& id) {
        std::vector<MouseTool> all = fTools;
        for (MouseTool& m : all) if (m.on == on) m.note = id;
        write(all);
      });
      v.push_back(std::move(n));
      v.push_back({"Take the tool away", [this, on] {
        std::vector<MouseTool> all = fTools;
        std::erase_if(all, [&](auto& m) { return m.on == on; });
        write(all);
      }});
    }
    if (b > 1) v.push_back({"This button sends something else…", [this, b] { learn(b); }});
    return v;
  }

  // ---- the keyboard
  const CommandDef* commandOn(Key key, uint32_t m) const {
    Registry* r = mouseKeysOf();
    return r && key != Key::Unknown ? r->keyed("arrange", key, m) : nullptr;
  }
  static bool toolOfCommand(const CommandDef* c, Tool& t) {
    if (c) for (Tool k : moreToolChoices()) if (c->id == toolCommand(k)) { t = k; return true; }
    return false;
  }
  KeyMark markOf(Key key, uint32_t m) const {
    KeyMark k;
    for (const MouseTool& q : fTools)
      if (q.on == MouseTrigger{m, kKeyButton + (int)key}) {
        k.icon = [t = q.tool](SkCanvas* c, const SkRect& r, SkColor col) { drawToolIcon(c, t, r, col); };
        k.color = tint();
        k.tip = triggerName(q.on) + ", sent by your mouse: " + toolInfo(q.tool).name;
        return k;
      }
    const CommandDef* c = commandOn(key, m);
    if (Tool t; toolOfCommand(c, t)) {
      k.icon = [t](SkCanvas* cv, const SkRect& r, SkColor col) { drawToolIcon(cv, t, r, col); };
      k.color = tint();
      k.tip = Registry::shortcutText(key, m) + ": " + toolInfo(t).name + ". Press it to take the tool, hold it to have it only that long";
    } else if (c) k.tip = Registry::shortcutText(key, m) + ": " + c->title;
    return k;
  }
  KeyMark modMarkOf(uint32_t bit) const {
    KeyMark k;
    for (const MouseTool& q : fTools)
      if (q.on == MouseTrigger{bit, 0}) {
        k.icon = [t = q.tool](SkCanvas* c, const SkRect& r, SkColor col) { drawToolIcon(c, t, r, col); };
        k.color = tint();
        k.tip = triggerName(q.on) + ": " + toolInfo(q.tool).name;
        return k;
      }
    int n = 0;
    for (const MouseTool& q : fTools) n += (q.on.mods & bit) != 0;
    if (n) k.color = tint(), k.dim = true;
    k.tip = triggerKeys(bit) + ": click to see the mouse with it";
    return k;
  }
  SkColor tint() const { return window() ? window()->theme().accent : SK_ColorGRAY; }

  std::vector<Item> keyItems(Key key, uint32_t m) {
    std::vector<Item> v;
    const CommandDef* c = commandOn(key, m);
    Tool now = Tool::Menu;
    const bool has = toolOfCommand(c, now);
    Item h;
    h.label = Registry::shortcutText(key, m);
    h.head = true;
    h.sub = has ? "Picks this tool up; held, only that long" : c ? "Now: " + c->title : "Free";
    v.push_back(std::move(h));
    Registry* r = mouseKeysOf();
    if (!r || key == Key::Escape) return v;
    auto give = [this](const std::string& id, const std::string& text) {
      std::string why, lost;
      const bool ok = workshop::setKey(id, text, &why, &lost);
      say(!ok ? why : lost.empty() ? "" : lost);
      redraw();
    };
    const std::string text = workshop::keyText(key, m);
    for (Tool t : moreToolChoices())
      if (r->find(toolCommand(t))) v.push_back(toolItem(t, has && t == now, [give, t, text] { give(toolCommand(t), text); }));
    if (has) {
      v.push_back({"-", {}});
      v.push_back({"Take the tool away", [give, now] { give(toolCommand(now), ""); }});
    }
    return v;
  }

  Prefs& fP;
  const mice::Model* fModel = nullptr;
  std::vector<MouseDevice> fSeen;
  std::vector<MouseTool> fTools;
  std::map<int, int> fMap;  // the picture's button -> what it sends, where the user taught it
  uint32_t fMods = 0;
  int fLearn = -1, fAsk = -1;  // the button that waits for a press; a press that waits for its button
  std::string fSay;
  MouseView* fMouse = nullptr;
  KeyboardPic* fKeys = nullptr;
  Label* fLine = nullptr;
  bool fMine = false, fAgain = false;
  int fObs = 0;
};

// ============================================================================================ the page

void MousePage::build() {
  if (!window()) return;
  learn(-1);
  clearChildren();
  fMouse = nullptr;
  fKeys = nullptr;
  fLine = nullptr;
  fTools = readMouseTools(fP.text(kPref));
  fSeen = window()->host().mice();
  std::string said;
  fModel = &mouseInUse(window()->host(), fP, &said);
  fMap = readButtonMap(fP.text(std::string("mouse.map.") + fModel->id));

  Card* c = add<Card>();
  c->padding(12, 12).gap(8);
  View* h = head(c, "Your mouse");
  Button* b = h->add<Button>(brandAnd(*fModel) + "  ▾");
  b->tip = "Choose your mouse";
  b->onClick = [this, b] { openMenu(*window(), modelItems(), {b->winRect().left(), b->winRect().bottom() + 2}, this); };
  h->add<Label>(said, 1, Label::Mut)->lines(2).grow(1);
  fMouse = c->add<MouseView>(*this);
  fMouse->setModel(*fModel);
  fLine = c->add<Label>("", 2, Label::Lab);
  fLine->lines(3);

  c = add<Card>();
  c->padding(12, 12).gap(8);
  h = head(c, "Your keyboard");
  const KeyboardInfo k = keyboardInUse(window()->host(), fP);
  b = h->add<Button>((k.name.empty() ? std::string("The computer's own") : k.name) + "  ▾");
  b->tip = "Choose another keyboard";
  b->onClick = [this, b] {
    std::vector<Item> v;
    for (auto& [id, name] : keyboardLayouts()) {
      Item m;
      m.label = name;
      m.check = true;
      m.checked = fP.text("keys.layout") == id;
      m.run = [this, id = id] { fP.set("keys.layout", Json(id)); };
      v.push_back(std::move(m));
      if (id.empty()) v.push_back({"-", {}});
    }
    openMenu(*window(), std::move(v), {b->winRect().left(), b->winRect().bottom() + 2}, this);
  };
  h->add<Label>("Click " + triggerKeys(kPrimary) + ", " + triggerKeys(kAlt) + " or " + triggerKeys(kShift) + " to see the mouse with it, or any other key to put a tool on it", 1, Label::Mut)->lines(2).grow(1);
  fKeys = c->add<KeyboardPic>(k);
  fKeys->setMods(fMods);
  fKeys->mark = [this](Key key, uint32_t m) { return markOf(key, m); };
  fKeys->modMark = [this](uint32_t bit) { return modMarkOf(bit); };
  fKeys->onMods = [this](uint32_t m) { if (fMods != m) { fMods = m; modsMoved(); } };
  fKeys->onKey = [this](Key key, uint32_t m, SkRect at) { openMenu(*window(), keyItems(key, m), {at.left(), at.bottom() + 2}, this); };
  fKeys->onKeyMenu = fKeys->onKey;

  c = add<Card>();
  c->padding(10, 12).gap(4);
  for (const char* s : {"A tool on a held key or on another button works on the clips and on the empty ground of the tracks, and in the note editor on the notes. The ruler, automation lines and a selected time range keep what these keys always do there.",
                        "The bar over the tracks shows up to four tools. With more, the fourth button is the added tool you used last."})
    c->add<Label>(s, 1, Label::Mut)->lines(3);
  tell();
  relayout();
  wakeAt(window()->now() + 2);
}

// ============================================================================================ the mouse

constexpr float kCallW = 176, kPicH = 300;

void MouseView::setModel(const mice::Model& m) {
  fPic = std::make_unique<mice::Picture>(m);
  fArt = nullptr;
  fArtKey.clear();
  fFor = {0, 0};
  relayout();
}
bool MouseView::ownsSpace() const { return fPage.learning() >= 0; }

float MouseView::height() const {
  int n = 0;
  if (fPic) for (auto& b : fPic->model().buttons) n += *b.name != 0;
  return std::max(kPicH, 24.f + 25.f * std::ceil((float)n * 0.72f));
}
SkRect MouseView::box() const {
  const float w = bounds().width(), h = bounds().height(), side = std::min(kCallW, w * 0.29f) + 26;
  return SkRect::MakeLTRB(side, 14, w - side, h - 22);
}

// every button's words: on the side where the button is, in the order of the buttons from above
void MouseView::place() {
  const SkSize now{bounds().width(), bounds().height()};
  if (!fPic || fFor == now) return;
  fFor = now;
  fCalls.clear();
  const SkRect b = box();
  const auto& v = fPic->model().buttons;
  const float w = std::min(kCallW, now.width() * 0.29f), h = 22;
  for (int i = 0; i < (int)v.size(); ++i)
    if (*v[(size_t)i].name) {
      const SkPoint s = fPic->spot(b, i);
      fCalls.push_back({i, i == 0 || (i != 1 && i != 2 && s.x() < b.centerX() - 3), {}, s});
    }
  for (bool left : {true, false}) {
    std::vector<Call*> side;
    for (Call& k : fCalls) if (k.left == left) side.push_back(&k);
    std::stable_sort(side.begin(), side.end(), [](Call* a, Call* c) { return a->spot.y() < c->spot.y(); });
    const float n = (float)side.size(), step = std::min(38.f, (now.height() - 8) / std::max(1.f, n));
    float y = 4;
    for (size_t i = 0; i < side.size(); ++i) {  // as high as its button where there is room, never over the next one
      const float room = now.height() - 4 - (n - (float)i) * step;
      y = std::max(y, std::min(side[i]->spot.y() - h / 2, room));
      side[i]->r = SkRect::MakeXYWH(left ? 0 : now.width() - w, std::round(y + (step - h) / 2 * 0), w, h);
      y += step;
    }
  }
}

int MouseView::at(SkPoint p) const {
  for (auto& k : fCalls) if (k.r.contains(p.x(), p.y())) return k.button;
  const int b = fPic ? fPic->at(box(), p) : -1;
  return b >= 0 && b < (int)fPic->model().buttons.size() && *fPic->model().buttons[(size_t)b].name ? b : -1;
}

bool MouseView::pointer(const PointerEvent& e, SkPoint p) {
  place();
  if (e.kind == PointerEvent::Move) {
    fPage.setHeld(e.mods);
    const int b = at(p);
    hot(b);
    cursor = b >= 0 ? Cursor::Point : Cursor::None;
    tip.clear();
    if (b >= 0) tip = fPage.code(b) < 0 ? fPage.nameOf(b) + ": click, then press it once on your mouse, so Fortuan knows it" : fPage.nameOf(b);
    return false;
  }
  if (e.kind != PointerEvent::Down) return false;
  if (e.button > 1) { fPage.pressed(std::min(e.button, kMouseButtons - 1)); return true; }
  const int b = at(p);
  if (b < 0) {
    fPage.learn(-1);
    return true;
  }
  SkRect r = boxOf(b);
  r.offset(winRect().left(), winRect().top());
  fPage.menu(b, r);
  return true;
}
void MouseView::hoverChanged() {
  if (hovered()) return;
  hot(-1);
  fPage.setHeld(0);
}
void MouseView::keysChanged(SkPoint, uint32_t mods) { fPage.setHeld(mods); }
bool MouseView::key(const KeyEvent& e) {
  if (fPage.learning() < 0 || !e.down) return false;
  if (e.repeat || e.key == Key::Unknown) return true;
  if (e.key == Key::Escape) fPage.learn(-1);
  else fPage.pressed(kKeyButton + (int)e.key);
  return true;
}

void MouseView::paint(SkCanvas* c, const Ctx& x) {
  if (!fPic) return;
  place();
  const Theme& th = x.th;
  const SkRect b = box();
  const float k = std::max(1.f, c->getTotalMatrix().getScaleX());
  const std::string key = std::to_string((int)std::lround(b.width() * k)) + "x" + std::to_string((int)std::lround(b.height() * k)) + (th.light ? "l" : "d");
  if (key != fArtKey) {
    fArtKey = key;
    const SkRect all = b.makeOutset(20, 20);
    if (auto s = SkSurfaces::Raster(SkImageInfo::MakeN32Premul((int)std::ceil(all.width() * k), (int)std::ceil(all.height() * k)))) {
      s->getCanvas()->scale(k, k);
      s->getCanvas()->translate(-all.left(), -all.top());
      fPic->draw(s->getCanvas(), b, th.light);
      fArt = s->makeImageSnapshot();
    }
  }
  if (fArt) c->drawImageRect(fArt, b.makeOutset(20, 20), SkSamplingOptions(SkFilterMode::kLinear));
  const uint32_t mods = fPage.mods();
  for (const Call& q : fCalls) {
    const int code = fPage.code(q.button);
    Tool t = Tool::Pointer;
    const bool has = fPage.toolAt(mods, code, t), hot = q.button == fHot, learn = fPage.learning() == q.button || fPage.asking() >= 0;
    if (has || hot || learn) fPic->light(c, b, q.button, th.accent, hot || fPage.learning() == q.button ? 0.45f : has ? 0.2f : 0.1f);
    // the line from the button to its words
    const SkColor line = hot || learn ? th.accent : withAlpha(th.ink, has ? 0.5f : 0.22f);
    const float ex = q.left ? q.r.right() : q.r.left(), ey = q.r.centerY(), bend = q.left ? ex + 12 : ex - 12;
    c->drawLine(ex, ey, bend, ey, ring(line, 1));
    c->drawLine(bend, ey, q.spot.x(), q.spot.y(), ring(line, 1));
    c->drawCircle(q.spot, 2.6f, fillP(hot || learn || has ? th.accent : th.lab));
    c->drawCircle(q.spot, 2.6f, ring(withAlpha(SK_ColorBLACK, 0.5f), 1));
    // the words
    const SkRRect face = SkRRect::MakeRectXY(q.r.makeInset(0.5f, 0.5f), ctlCorner(5), ctlCorner(5));
    c->drawRRect(face, fillP(has ? withAlpha(th.accent, hot ? 0.24f : 0.13f) : withAlpha(th.ink, hot ? 0.1f : 0.04f)));
    c->drawRRect(face, ring(has ? withAlpha(th.accent, 0.7f) : withAlpha(th.ink, hot ? 0.34f : 0.13f), 1));
    c->save();
    c->clipRect(q.r.makeInset(3, 0));
    const float base = q.r.centerY() + 4;
    const std::string name = fPage.nameOf(q.button);
    if (has) {
      drawToolIcon(c, t, SkRect::MakeXYWH(q.r.left() + 6, q.r.centerY() - 7, 14, 14), th.ink);
      const std::string tool = toolInfo(t).name;
      textAt(c, x, tool, q.r.left() + 26, base, 11.5f, th.ink);
      const float w = textW(x, name, 9.5f);
      if (26 + textW(x, tool, 11.5f) + 8 + w < q.r.width() - 7) textAt(c, x, name, q.r.right() - 7 - w, base - 0.5f, 9.5f, th.mut);
    } else {
      textAt(c, x, name, q.r.left() + 8, base, 11, th.lab);
      const std::string s = code < 0 ? "?" : "+";
      textAt(c, x, s, q.r.right() - 9 - textW(x, s, 12), base, 12, hot ? th.ink : th.mut);
    }
    c->restore();
  }
}

}  // namespace

// it asks the window's host for the mice and the keyboard, so it is filled once it stands in a window
std::function<void()> addMousePage(View* page, Prefs& p) {
  MousePage* m = page->add<MousePage>(p);
  return [m] { if (View::alive(m)) m->build(); };
}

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
