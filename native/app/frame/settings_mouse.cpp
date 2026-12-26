// Fortuan Native: Settings > Shortcuts > Mouse tools (frame/settings_mouse.h). Nothing here moves by itself but the name of a
// pressed button, which fades once; while the page is open it looks every two seconds whether another mouse was plugged in.
#include "frame/settings_mouse.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <sstream>

#include "arrange/draw_util.h"
#include "arrange/frame_bars.h"
#include "frame/keyboard_pic.h"
#include "frame/pick_list.h"
#include "frame/settings_look.h"
#include "include/core/SkImage.h"
#include "include/core/SkSurface.h"
#include "include/effects/SkDashPathEffect.h"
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
constexpr const char* kDots = "⋯";
constexpr double kAgain = 4;     // seconds: a second press of the same button within them opens its tools (Ilja, 26 Dec 2026)
constexpr double kStays = 1.4;   // how long a button stays lit after it is let go
constexpr double kFade = 0.2;    // then it goes
constexpr size_t kPresses = 5;   // the line "Last presses"

SkPaint ring(SkColor col, float w) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setStroke(true);
  p.setStrokeWidth(w);
  p.setColor(col);
  return p;
}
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
    if (t.substr(eq + 1) == "none") { m[std::stoi(t.substr(0, eq))] = -1; continue; }
    const std::vector<MouseTool> one = readMouseTools(t.substr(eq + 1) + "=marquee");  // the same words as in the tools' setting
    if (one.size() == 1 && !one[0].on.mods) m[std::stoi(t.substr(0, eq))] = one[0].on.button;
  }
  return m;
}
std::string writeButtonMap(const std::map<int, int>& m) {
  std::string s;
  for (auto& [b, code] : m) {
    if (code < 0) { s += (s.empty() ? "" : ";") + std::to_string(b) + "=none"; continue; }
    const std::string one = writeMouseTools({{{0, code}, Tool::Marquee, ""}});
    if (!one.empty()) s += (s.empty() ? "" : ";") + std::to_string(b) + "=" + one.substr(0, one.find('='));
  }
  return s;
}

MouseNow mouseNow(Host& host, const Prefs& p) {
  MouseNow n;
  // a picture that was chosen or found is "id" or "id|name"
  auto kept = [&](const std::string& pref) {
    const std::string v = p.text(pref);
    const size_t bar = v.find('|');
    n.model = mice::model(v.substr(0, bar));
    if (n.model) n.name = bar == std::string::npos ? mice::nameOf(*n.model) : v.substr(bar + 1);
    return n.chosen = n.model != nullptr;
  };
  auto of = [&](const MouseDevice& d) {
    char b[16];
    std::snprintf(b, sizeof b, "%04x%04x", d.vendor, d.product);
    n.number = b;
    n.find = "mouse.find." + n.number;
    n.map = "mouse.map." + n.number;
  };
  auto pad = [](const mice::Model* m) { return std::string(m->id).find("pad") != std::string::npos; };
  const std::vector<MouseDevice> all = host.mice();
  for (const MouseDevice& d : all) {
    of(d);
    if (kept(n.find)) { n.said = "plugged in now"; return n; }
  }
  for (bool pads : {false, true}) {
    for (const MouseDevice& d : all) {
      const mice::Model* m = mice::modelOf(d);
      if (!m || pad(m) != pads) continue;
      of(d);
      n.model = m;
      n.name = mice::nameOf(d);
      n.map = std::string("mouse.map.") + m->id;
      n.said = pads ? "in use now" : "plugged in now";
      return n;
    }
    if (pads) break;  // a trackpad is there beside most mice: it comes last
    for (const MouseDevice& d : all) {
      if (mice::modelOf(d)) continue;
      of(d);
      n.model = mice::model(kUsual);
      n.name = d.name.empty() ? "Your mouse" : d.name;
      n.asking = d.asking;
      n.unknown = !d.asking;
      n.said = d.asking ? "Asking the receiver which mouse is its own" : "not in the list yet";
      return n;
    }
  }
  n.number.clear();
  n.find = "mouse.model";
  if (kept(n.find)) n.said = "chosen by you";
  else {
    n.model = mice::model(kUsual);
    n.name = mice::nameOf(*n.model);
    n.said = "This computer doesn't say which mouse it has";
  }
  n.map = std::string("mouse.map.") + n.model->id;
  return n;
}

View* openKeyboardList(Window& w, Prefs& p, SkPoint at, View* from) {
  std::vector<PickRow> v;
  for (auto& [id, name] : keyboardLayouts()) {
    PickRow r;
    r.label = id.empty() ? "What the computer says" : name;
    r.head = id.empty() ? "" : "All keyboards";
    r.checked = p.text("keys.layout") == id;
    r.run = [&p, id = id] { p.set("keys.layout", Json(id)); };
    v.push_back(std::move(r));
  }
  return openPickList(w, "Your keyboard", "Search: azerty, French, Dvorak", std::move(v), at, from);
}

namespace {
class MousePage;

// the mouse, its buttons each with a line to what they do, and a square to rest the pointer on. A button that is pressed over it is
// lit with its row, its line and a pill with its name, as long as it is held and a moment longer
class MouseView : public View {
 public:
  explicit MouseView(MousePage& p) : fPage(p) { setMeasured(); }
  void setModel(const mice::Model& m);
  int buttonAt(SkPoint p) { place(); return at(p); }
  void hot(int b) { if (b != fHot) { fHot = b; invalidate(); } }
  int hotNow() const { return fHot; }
  SkRect boxOf(int button) const { for (auto& k : fCalls) if (k.button == button) return k.r; return SkRect::MakeEmpty(); }
  SkRect square() { place(); return fPad; }
  void show(int button, const std::string& name, bool held);  // this one is pressed; -1 = it is on no picture
  void rename(const std::string& name) { if (fShown && name != fName) { invalidate(shownArea()); fName = name; invalidate(shownArea()); } }  // it got another tool
  void unshow() { if (fShown) { invalidate(shownArea()); fShown = false; } }
  void release();  // it was let go
  int shownNow() const { return fShown ? fShows : -1; }
  const std::string& pillNow() const { static const std::string none; return fShown ? fName : none; }

  std::string describe() const override { return fPic ? "Mouse: " + mice::nameOf(fPic->model()) : "Mouse"; }
  bool sideButtons() const override { return true; }
  bool canFocus() const override { return true; }
  bool keyIsButton(Key k, uint32_t, SkPoint) const override { return k != Key::Escape && k != Key::Space && k != Key::Unknown; }
  SkSize measure(float maxW, bool, float, bool) override { return {maxW, height()}; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void hoverChanged() override;
  void keysChanged(SkPoint, uint32_t mods) override;
  bool key(const KeyEvent& e) override;
  void wake(double now) override { if (fShown && !fHeld) { if (now >= fGoes) animate(); else wakeAt(fGoes); } }
  bool tick(double now) override;

 private:
  struct Call {
    int button;
    bool left;
    SkRect r;
    SkPoint spot;
  };
  float height() const;
  bool onLeft(int button, const SkRect& box) const;
  void place();
  int at(SkPoint p) const;
  SkRect box() const;
  SkRect pill() const;
  SkRect shownArea() const;
  void rest(bool on) { if (on != fResting) { fResting = on; invalidate(fPad.makeOutset(2, 2)); } }

  MousePage& fPage;
  std::unique_ptr<mice::Picture> fPic;
  std::vector<Call> fCalls;
  SkSize fFor{0, 0};
  int fHot = -1, fDown = -1;  // the button under the pointer; the one the left button went down on
  SkPoint fFrom{0, 0};
  bool fDrag = false;
  bool fLeft = false;         // the left button is down over the picture or the square: a press to show, unless it pulls a tool away
  SkRect fPad = SkRect::MakeEmpty();  // the square
  bool fResting = false;      // the pointer rests on it
  bool fShown = false, fHeld = false;  // a pressed button is shown; it is still down
  int fShows = -1;
  std::string fName;          // on its pill
  double fGoes = 0;           // when it begins to go
  float fSeen = 1;            // 1 .. 0 while it goes
  sk_sp<SkImage> fArt;  // the picture at this size; its lights and shadows are drawn once
  std::string fArtKey;
};

// one line under the mouse: the last presses, the newest first. Always as high, so a press lays nothing out again
class PressLine : public View {
 public:
  explicit PressLine(MousePage& p) : fPage(p) { height(20); }
  std::string describe() const override;
  void paint(SkCanvas* c, const Ctx& x) override;

 private:
  MousePage& fPage;
};

// the tools to drag from: each one a small plate
class ToolTray : public View {
 public:
  explicit ToolTray(MousePage& p) : fPage(p) { setMeasured(); }
  std::string describe() const override { return "Tools to drag"; }
  SkRect boxOf(Tool t) { place(bounds().width()); for (auto& c : fChips) if (c.tool == t) return c.r; return SkRect::MakeEmpty(); }
  SkSize measure(float maxW, bool, float, bool) override { return {maxW, place(maxW)}; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void hoverChanged() override { if (!hovered()) hot(-1); }

 private:
  struct Chip {
    Tool tool;
    SkRect r;
  };
  float place(float w);
  int at(SkPoint p) { for (size_t i = 0; i < fChips.size(); ++i) if (fChips[i].r.contains(p.x(), p.y())) return (int)i; return -1; }
  void hot(int i) { if (i != fHot) { fHot = i; invalidate(); } }
  MousePage& fPage;
  std::vector<Chip> fChips;
  int fHot = -1, fDown = -1;
  SkPoint fFrom{0, 0};
  bool fDrag = false;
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
  ~MousePage() override { fP.unobserve(fObs); }
  std::string describe() const override { return "Mouse tools…: the page"; }
  void wake(double now) override {
    if (fAgain) { fAgain = false; build(); }
    else if (auto m = window()->host().mice(); m != fSeen) build();
    else if (auto k = keyboardInUse(window()->host(), fP); fKeys && !(k == fKeys->keyboard())) build();
    wakeAt(now + (fNow.asking ? 0.3 : 2));
  }

  // ---- what the pictures ask
  uint32_t mods() const { return fMods; }
  int learning() const { return fLearn; }
  int asking() const { return fAsk; }
  bool finding() const { return fFind; }
  bool pressedOnce(int code) const { return std::find(fHeard.begin(), fHeard.end(), code) != fHeard.end(); }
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
  int buttonOf(int c) const {
    for (int b = 0; b < (int)fModel->buttons.size(); ++b) if (*fModel->buttons[(size_t)b].name && code(b) == c) return b;
    return -1;
  }

  void setHeld(uint32_t m) {  // keys held over the mouse
    const uint32_t was = fMods;
    fMods = (fKeys ? fKeys->mods() : 0) | (m & kTriggerMods);
    if (was != fMods) modsMoved();
  }

  // ---- what they tell
  void clicked(int b, SkRect at) {  // the row of a button
    if (fAsk >= 0) { teach(b, std::exchange(fAsk, -1), at, true); return; }
    if (code(b) < 0) { learn(b); return; }
    openMenu(*window(), itemsFor({fMods, code(b)}, b, false), {at.left(), at.bottom() + 2}, this);
  }
  // a button of the real mouse, over the picture or the square: the first press shows which one it is, a second one soon after
  // opens its tools
  void pressed(int c, SkPoint at) {
    if (fFind) {
      if (!pressedOnce(c)) {
        fHeard.push_back(c);
        found(false);
      }
      show(c);
      count(c);
      return;
    }
    if (fLearn >= 0) { teach(fLearn, c, SkRect::MakeXYWH(at.x(), at.y(), 1, 1)); return; }
    if (buttonOf(c) < 0 && takeIn(c) >= 0) fNew = c;
    show(c);
    if (count(c)) toolsOf(c, at);
  }
  void toolsOf(int c, SkPoint at) { openMenu(*window(), itemsFor({fMods, c}, buttonOf(c), c == fNew), {at.x() + 6, at.y() + 6}, this); }
  void show(int c, bool held = true) {
    fShows = {fMods, c};
    fMouse->show(buttonOf(c), pillText(), held);
  }
  bool count(int c) {  // into the line of the last presses; true = the same button again
    const MouseTrigger on{fMods, c};
    const double t = window()->now();
    const bool again = on == fLast && t - fLastAt <= kAgain;
    fLast = on;
    fLastAt = t;
    fPresses.insert(fPresses.begin(), {on, toolName(on)});
    if (fPresses.size() > kPresses) fPresses.resize(kPresses);
    if (fPressLine) fPressLine->invalidate();
    return again;
  }
  void letGo() { if (fMouse && fMouse->shownNow() >= 0) fLastAt = window()->now(); }  // the four seconds begin when it comes up
  std::vector<std::string> presses() const {
    std::vector<std::string> v;
    for (auto& [on, tool] : fPresses) v.push_back(pressName(on) + (tool.empty() ? "" : " → " + tool));
    return v;
  }
  void learn(int b) {
    if (b == fLearn) return;
    fLearn = b;
    fAsk = -1;
    if (!fMouse) return;
    if (b >= 0) window()->focus(fMouse);  // for Escape
    else fGive = Tool::Menu;
    say(b >= 0 ? "Now press " + nameOf(b) + " on your mouse, once, with the pointer over the picture. If nothing happens, your mouse sends nothing for it: give it a key in the mouse's own program" : "");
    fMouse->invalidate();
  }
  // picture button b sends code c from now on; the two change places where another one had it
  void teach(int b, int c, SkRect at, bool told = false) {  // told: clicked after the press, not pressed now
    const Tool give = fGive;
    learn(-1);
    if (c < 2 && b > 1) {
      say(triggerName({0, c}) + " is the button you click with. Press another one, or give this one a key in your mouse's own program");
      return;
    }
    const int was = code(b), other = buttonOf(c);
    if (other >= 0 && other != b) fMap[other] = was;
    fMap[b] = c;
    keepMap();
    if (give != Tool::Menu) assign({fMods, c}, give);
    show(c, !told);
    if (!told) count(c);
    if (give == Tool::Menu) openMenu(*window(), itemsFor({fMods, c}, b, false), {at.left(), at.bottom() + 2}, this);
  }

  // ---- dragging a tool: from the row of tools, or from a button (it moves, and dropped beside everything it is gone)
  void dragTo(Tool t, SkPoint win, const MouseTrigger* from) {
    if (!fDragging) {
      fDragging = true;
      fDragTool = t;
      fDragFrom = from ? *from : MouseTrigger{};
      fDragOwn = from && goodTrigger(*from);
    }
    fDragAt = toLocal(win);
    const Drop d = dropAt(win);
    say(d.b >= 0 ? "Drop it on " + nameOf(d.b) : d.bit ? "Drop it here: " + triggerKeys(d.bit) + " and a click has this tool" : d.key != Key::Unknown ? (canHold(d.key) ? holdSays(d.key, t) : Registry::shortcutText(d.key, 0) + " keeps its own job. Drop it on a letter, a number, a sign or an F key") :
        fDragOwn ? "Let go here to take the tool away" : "Drop it on a button of the mouse, or on a key");
    invalidate();
  }
  void drop(SkPoint win) {
    if (!fDragging) return;
    fDragging = false;
    invalidate();
    const Drop d = dropAt(win);
    const Tool t = fDragTool;
    fMouse->hot(-1);
    if (d.b >= 0 && code(d.b) < 0) {  // it is not known yet what this one sends: the tool waits for the press
      if (fDragOwn) remove(fDragFrom);
      learn(d.b);
      fGive = t;
      return;
    }
    if (d.key != Key::Unknown) { drop(t, d.key); return; }
    if (d.b < 0 && !d.bit) {
      say("");
      if (fDragOwn) remove(fDragFrom);
      return;
    }
    const MouseTrigger on = d.bit ? MouseTrigger{fMods | d.bit, 0} : MouseTrigger{fMods, code(d.b)};
    if (fDragOwn && on == fDragFrom) { say(""); return; }
    Tool there;
    const bool had = goodTrigger(on) && toolAt(on.mods, on.button, there);
    if (fDragOwn) { if (had) assign(fDragFrom, there); else remove(fDragFrom); }  // two tools change places
    assign(on, t);
  }

  // on a key: it is a hold key, whatever else was held while the tool was dropped. One that comes from another place moves
  void drop(Tool t, Key key) {
    if (!canHold(key)) { say(Registry::shortcutText(key, 0) + " keeps its own job: a tool can sit on a letter, a number, a sign or an F key"); return; }
    if (fDragOwn && holdOf(key) == fDragFrom) { say(""); return; }
    if (fDragOwn) remove(fDragFrom);
    assign(holdOf(key), t);
    say(holdSays(key, t));
  }

  void paintOver(SkCanvas* c, const Ctx& x) override {
    if (!fDragging) return;
    const std::string name = toolInfo(fDragTool).name;
    const SkRect r = SkRect::MakeXYWH(std::round(fDragAt.x() + 8), std::round(fDragAt.y() - 12), 34 + textW(x, name, 11.5f), 24);
    const SkRRect face = SkRRect::MakeRectXY(r, ctlCorner(5), ctlCorner(5));
    c->drawRRect(face, fillP(x.th.accentFill));
    drawToolIcon(c, fDragTool, SkRect::MakeXYWH(r.left() + 7, r.centerY() - 7, 14, 14), x.th.onAccent);
    textAt(c, x, name, r.left() + 26, r.centerY() + 4, 11.5f, x.th.onAccent);
  }

  void forget() { fAsk = -1; say(""); redraw(); }
  void build();

 private:
  std::string pressName(const MouseTrigger& on) const {
    const int b = buttonOf(on.button);
    return (on.mods ? triggerKeys(on.mods) + " + " : std::string()) + (b >= 0 ? nameOf(b) : triggerName({0, on.button}));
  }
  std::string toolName(const MouseTrigger& on) const {  // "" = none; while the finder asks nobody thinks of tools
    Tool t;
    return !fFind && toolAt(on.mods, on.button, t) ? toolInfo(t).name : "";
  }
  std::string pillText() const {
    const std::string tool = toolName(fShows);
    return pressName(fShows) + (tool.empty() ? "" : ": " + tool);
  }
  void forgetPresses() {
    fPresses.clear();
    fLast = {0, -1};
    fNew = -1;
  }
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
  // ---- the tools
  void write(const std::vector<MouseTool>& v) {
    set(kPref, writeMouseTools(v));
    fTools = readMouseTools(fP.text(kPref));
    say("");
    redraw();
  }
  void assign(const MouseTrigger& on, Tool t) {
    ArrangeScreen* A = mouseToolsOf();
    if (on == MouseTrigger{0, 0}) {  // the same choice as in the menus of their buttons over the tracks
      if (A) A->setTool(t);
      say("");
      redraw();
      return;
    }
    if (on == MouseTrigger{0, 1}) {
      if (t == Tool::Pointer || t == Tool::Listen) { say("The right button can't have the " + std::string(toolInfo(t).name) + ". Every other tool fits"); return; }
      fMine = true;
      if (A) A->setToolRight(t);
      else fP.set("arrange.toolRight", Json(std::string(t == Tool::Menu ? "" : toolInfo(t).id)));
      fMine = false;
      say("");
      redraw();
      return;
    }
    std::vector<MouseTool> all = fTools;
    // a key is one thing: held on the keyboard, or sent by a button of the mouse. The newest one has it
    if (isHoldKey(on.button)) std::erase_if(all, [&](auto& m) { return m.on == MouseTrigger{0, kKeyButton + (int)keyOfHold(on.button)}; });
    if (isKeyButton(on.button) && !on.mods) std::erase_if(all, [&](auto& m) { return m.on == holdOf(Key(on.button - kKeyButton)); });
    const auto k = std::find_if(all.begin(), all.end(), [&](auto& m) { return m.on == on; });
    if (k != all.end()) k->tool = t;
    else all.push_back({on, t, ""});
    write(all);
  }
  void remove(const MouseTrigger& on) {
    std::vector<MouseTool> all = fTools;
    std::erase_if(all, [&](auto& m) { return m.on == on; });
    write(all);
  }
  static std::string holdSays(Key k, Tool t) { return triggerName(holdOf(k)) + ": " + toolInfo(t).name + " while it is held"; }

  // ---- the mouse itself
  void keepMap() { set(fNow.map, writeButtonMap(fMap)); }
  void adopt(const mice::Model& m, const std::vector<int>& sends) {
    const bool own = std::string(fNow.name) != mice::nameOf(*fNow.model);
    set(fNow.find, std::string(m.id) + (own ? "|" + fNow.name : ""));
    fModel = &m;
    fMap.clear();
    for (int b = 0; b < (int)sends.size(); ++b) if (sends[(size_t)b] != m.buttons[(size_t)b].code) fMap[b] = sends[(size_t)b];
    fNow = mouseNow(window()->host(), fP);
    keepMap();
    fMouse->setModel(m);
  }
  // a press that no button of the picture sends: the next free one gets it, a plain mouse grows by one
  int takeIn(int c) {
    if (c < 2) return c;
    const auto& v = fModel->buttons;
    for (int b = 0; b < (int)v.size(); ++b)
      if (*v[(size_t)b].name && code(b) < 0) { fMap[b] = c; keepMap(); fMouse->invalidate(); return b; }
    if (std::string(fModel->id).rfind("generic-", 0) || fModel->id[8] < '0' || fModel->id[8] > '9') return -1;
    std::vector<int> all, sends;
    for (int b = 0; b < (int)v.size(); ++b) if (code(b) >= 0) all.push_back(code(b));
    all.push_back(c);
    const mice::Model& m = mice::modelFor(all, &sends);
    if (std::find(sends.begin(), sends.end(), c) == sends.end()) return -1;
    adopt(m, sends);
    return buttonOf(c);
  }
  void find(bool on) {
    fFind = on;
    fHeard.clear();
    fSaid.clear();
    say("");
    learn(-1);
    again();  // its buttons come and go
  }
  // the finder: the plain mouse that has the buttons pressed so far; done = that is all of them
  void found(bool done) {
    std::vector<int> sends;
    const mice::Model& m = mice::modelFor(fHeard, &sends);
    if (done) {
      fFind = false;
      fHeard.clear();
      adopt(m, sends);
      fSaid = "That's your mouse. Press a button twice over the picture to choose its tool";
      again();
      return;
    }
    fModel = &m;
    fMap.clear();
    for (int b = 0; b < (int)sends.size(); ++b) fMap[b] = sends[(size_t)b];
    fMouse->setModel(m);
    const size_t n = fHeard.size();
    say(!n ? "Fortuan doesn't know this mouse yet. Keep the pointer over the picture and press each of its buttons once: left, right, the wheel, then all the others"
           : (n == 1 ? std::string("1 button") : std::to_string(n) + " buttons") + " so far. Press the next one, or choose “That's all of them”");
  }

  void redraw() {
    if (fMouse) {
      fMouse->rename(pillText());
      fMouse->invalidate();
    }
    if (fKeys) fKeys->invalidate();
  }
  void say(const std::string& s) {
    fSay = s;
    tell();
  }
  void tell() {
    if (!fLine) return;
    std::string s = fSay.empty() ? fSaid : fSay;
    if (s.empty() && fMods) s = "With " + triggerKeys(fMods) + " held the mouse has these tools. Press a button to see it, once more to choose its tool";
    if (s.empty()) s = "Press a button over the mouse or the square to see which it is, once more for its tools. Or drag a tool onto it";
    fLine->setText(s);
    fLine->setRole(fLearn >= 0 || fAsk >= 0 || fFind ? Label::Accent : Label::Lab);
  }
  void modsMoved() {
    if (fFind) return;
    if (fLearn < 0 && fAsk < 0 && !fDragging) fSay.clear();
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

  // every mouse, behind the "⋯": hardly anyone needs it, the mouse is found by itself
  void openMice(SkPoint at) {
    std::vector<PickRow> v;
    const std::string pref = fNow.find;
    // the pictures are drawn once, when their row is seen
    auto drawn = std::make_shared<std::map<const mice::Model*, sk_sp<SkImage>>>();
    auto pic = [drawn](const mice::Model* m) {
      return [drawn, m](SkCanvas* c, const SkRect& r, const Ctx& x) {
        sk_sp<SkImage>& i = (*drawn)[m];
        const float k = std::max(1.f, c->getTotalMatrix().getScaleX());
        if (!i)
          if (auto s = SkSurfaces::Raster(SkImageInfo::MakeN32Premul((int)std::ceil(r.width() * k), (int)std::ceil(r.height() * k)))) {
            s->getCanvas()->scale(k, k);
            mice::Picture(*m).draw(s->getCanvas(), SkRect::MakeWH(r.width(), r.height()).makeInset(1, 1), x.th.light);
            i = s->makeImageSnapshot();
          }
        if (i) c->drawImageRect(i, r, SkSamplingOptions(SkFilterMode::kLinear));
      };
    };
    auto choose = [this, pref](const std::string& value) {
      return [this, pref, value] {
        set(fNow.map, "");
        set(pref, value);
        fFind = false;
        again();
      };
    };
    if (!fNow.number.empty()) {
      PickRow own;
      own.label = "The one that is plugged in";
      own.checked = !fNow.chosen;
      own.run = choose("");
      v.push_back(std::move(own));
    }
    PickRow ask;
    ask.label = "Find it by pressing its buttons…";
    ask.run = [this] { find(true); };
    v.push_back(std::move(ask));
    auto groupsOf = [](const mice::Model& m) {
      std::vector<std::string> g;
      for (const mice::Group& q : mice::groups()) if (std::strchr(m.groups, q.letter)) g.push_back(q.name);
      return g;
    };
    std::vector<std::string> groups;
    for (const mice::Group& q : mice::groups()) groups.push_back(q.name);
    for (const mice::Model& m : mice::models()) {
      PickRow k;
      k.label = m.name;
      k.groups = groupsOf(m);
      for (const std::string& g : k.groups) k.sub += (k.sub.empty() ? "" : ", ") + g;
      k.head = m.brand;
      k.picture = pic(&m);
      k.checked = fNow.chosen && fNow.model == &m;
      k.run = choose(m.id);
      v.push_back(std::move(k));
    }
    for (const mice::Known& q : mice::knownMice()) {
      const mice::Model& m = mice::models()[(size_t)q.model];
      PickRow k;
      k.label = q.name;
      k.sub = "Shown as " + mice::nameOf(m);
      k.head = "More mice by name";
      k.groups = groupsOf(m);
      k.picture = pic(&m);
      k.found = true;
      k.run = choose(std::string(m.id) + "|" + q.name);
      v.push_back(std::move(k));
    }
    openPickList(*window(), "Your mouse", "Search " + std::to_string(mice::models().size() + mice::knownMice().size()) + " mice", std::move(v), at, this, std::move(groups));
  }

  Item toolItem(Tool t, bool on, std::function<void()> run, bool right = false) {
    Item m;
    m.label = toolInfo(t).name;
    m.tip = toolInfo(t).what;
    m.icon = toolIcon(t);
    m.check = true;
    m.checked = on;
    if (ArrangeScreen* A = mouseToolsOf()) A->placeChips(m, t, right ? 1 : 0);
    m.run = std::move(run);
    return m;
  }

  // what every added tool has at the end of its menu
  void ownItems(std::vector<Item>& v, const MouseTrigger& on) {
    const auto it = std::find_if(fTools.begin(), fTools.end(), [&](auto& m) { return m.on == on; });
    if (it == fTools.end()) return;
    Item n;
    n.label = "In the note editor";
    n.value = noteToolName(*it);
    n.kids = noteToolItems(*it, [this, on](const std::string& id) {
      std::vector<MouseTool> all = fTools;
      for (MouseTool& m : all) if (m.on == on) m.note = id;
      write(all);
    });
    v.push_back(std::move(n));
    v.push_back({"Take the tool away", [this, on] { remove(on); }});
  }

  std::vector<Item> itemsFor(const MouseTrigger& on, int b, bool fresh) {
    std::vector<Item> v;
    Item h;
    h.label = triggerName(on);
    if (b >= 0 && (b > 2 || on.button > 2)) h.label = nameOf(b) + (on.button > 2 ? " (" + h.label + ")" : "");
    h.head = true;
    h.sub = triggerWas(on);
    v.push_back(std::move(h));
    Tool now = Tool::Menu;
    const bool has = toolAt(on.mods, on.button, now), right = on == MouseTrigger{0, 1};
    if (right) v.push_back(toolItem(Tool::Menu, now == Tool::Menu, [this, on] { assign(on, Tool::Menu); }, right));
    for (Tool t : moreToolChoices())
      if (!right || (t != Tool::Pointer && t != Tool::Listen)) v.push_back(toolItem(t, has && now == t, [this, on, t] { assign(on, t); }, right));
    if (!goodTrigger(on)) return v;
    if (has || b > 1) v.push_back({"-", {}});
    if (has) ownItems(v, on);
    if (b > 1)
      v.push_back({fresh ? "It is another one in the picture…" : "This is another button of my mouse…", [this, c = on.button] {
        fAsk = c;
        say("Click the button in the picture that you pressed");
        redraw();
      }});
    return v;
  }

  // ---- the keyboard
  const CommandDef* commandOn(Key key, uint32_t m) const {
    Registry* r = mouseKeysOf();
    if (!r || key == Key::Unknown) return nullptr;
    const CommandDef* c = r->keyed("arrange", key, m);
    return c ? c : r->keyed("", key, m);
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
    for (const MouseTool& q : fTools)
      if (!m && q.on == holdOf(key)) {
        k.icon = [t = q.tool](SkCanvas* c, const SkRect& r, SkColor col) { drawToolIcon(c, t, r, col); };
        k.color = tint();
        k.tip = holdSays(key, q.tool);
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

  std::vector<Item> keyItems(Key key, uint32_t) {  // the tool of a key that is held; the modifiers belong to the mouse
    std::vector<Item> v;
    const CommandDef* c = commandOn(key, 0);
    const MouseTrigger on = holdOf(key);
    Item h;
    h.head = true;
    if (!canHold(key)) {
      h.label = Registry::shortcutText(key, 0);
      h.sub = "This key keeps its own job. A tool can sit on a letter, a number, a sign or an F key";
      v.push_back(std::move(h));
      return v;
    }
    Tool now = Tool::Menu;
    const bool has = toolAt(0, on.button, now);
    h.label = triggerName(on);
    h.sub = c ? triggerWas(on, c->title) : "";
    v.push_back(std::move(h));
    for (Tool t : moreToolChoices()) v.push_back(toolItem(t, has && t == now, [this, t, on] { assign(on, t); say(holdSays(keyOfHold(on.button), t)); }));
    if (has) {
      v.push_back({"-", {}});
      ownItems(v, on);
    }
    return v;
  }

  struct Drop {
    int b = -1;
    Key key = Key::Unknown;
    uint32_t bit = 0;
  };
  Drop dropAt(SkPoint win) {
    Drop d;
    if (!fMouse || !fKeys) return d;
    d.b = fMouse->buttonAt(fMouse->toLocal(win));
    fMouse->hot(d.b);
    fKeys->target(fKeys->toLocal(win), d.key, d.bit);
    if (d.key == Key::Escape) d.key = Key::Unknown;
    return d;
  }

  Prefs& fP;
  const mice::Model* fModel = nullptr;
  MouseNow fNow;
  std::vector<MouseDevice> fSeen;
  std::vector<MouseTool> fTools;
  std::map<int, int> fMap;  // the picture's button -> what it sends, where that is not what the model says
  uint32_t fMods = 0;
  int fLearn = -1, fAsk = -1;   // the button that waits for a press; a press that waits for its button
  Tool fGive = Tool::Menu;      // the tool that was dropped on the button that waits
  bool fFind = false;           // the finder is on, and what it was given so far
  std::vector<int> fHeard;
  bool fDragging = false, fDragOwn = false;
  Tool fDragTool = Tool::Menu;
  MouseTrigger fDragFrom;
  SkPoint fDragAt{0, 0};
  std::string fSay, fSaid;      // the line under the mouse; what it says when there is nothing newer
  MouseView* fMouse = nullptr;
  KeyboardPic* fKeys = nullptr;
  Label* fLine = nullptr;
  std::vector<std::pair<MouseTrigger, std::string>> fPresses;  // the last ones, the newest first, each with the tool it had then
  MouseTrigger fLast{0, -1}, fShows{0, 0};  // the last press; the one that is shown
  double fLastAt = 0;
  int fNew = -1;                // what a button sends that was unknown until its first press
  PressLine* fPressLine = nullptr;
  bool fMine = false, fAgain = false;
  int fObs = 0;
};

// ============================================================================================ the page

void MousePage::build() {
  if (!window()) return;
  fMouse = nullptr;
  fKeys = nullptr;
  fLine = nullptr;
  fPressLine = nullptr;
  clearChildren();
  fLearn = fAsk = -1;
  fTools = readMouseTools(fP.text(kPref));
  fSeen = window()->host().mice();
  const std::string was = fNow.number;
  fNow = mouseNow(window()->host(), fP);
  if (was != fNow.number) { fHeard.clear(); fSaid.clear(); fSay.clear(); fFind = false; }
  if (was != fNow.number || fModel != fNow.model) forgetPresses();
  if (fNow.unknown) fFind = true;
  fModel = fNow.model;
  fMap = readButtonMap(fP.text(fNow.map));

  Card* c = add<Card>();
  c->padding(12, 12).gap(8);
  View* h = head(c, "Your mouse");
  h->add<Label>(fNow.name, 2, Label::Lab)->shrink(1);
  h->add<Label>(fNow.said, 1, Label::Mut)->lines(2).grow(1);
  Button* b = h->add<Button>(kDots);
  b->quiet = true;
  b->tip = "Not your mouse? Every mouse is in here";
  b->onClick = [this, b] { openMice({b->winRect().right() - 340, b->winRect().bottom() + 2}); };
  fMouse = c->add<MouseView>(*this);
  fMouse->setModel(*fModel);
  fPressLine = c->add<PressLine>(*this);
  fLine = c->add<Label>("", 2, Label::Lab);
  fLine->lines(3);
  if (fFind) {
    View* q = c->add<View>();
    q->row().gap(8);
    q->add<Button>("That's all of them", [this] { found(true); });
    q->add<Button>("Start again", [this] { find(true); });
    if (!fNow.unknown) q->add<Button>("Never mind", [this] { find(false); });
  }
  c->add<ToolTray>(*this);

  c = add<Card>();
  c->padding(12, 12).gap(8);
  h = head(c, "Your keyboard");
  const KeyboardInfo k = keyboardInUse(window()->host(), fP);
  const std::string board = keyboardName(k), lay = k.name.empty() ? "" : k.name;
  h->add<Label>(board.empty() ? lay : lay.empty() ? board : board + ", " + lay, 2, Label::Lab)->shrink(1);
  h->add<Label>("Press a key over the picture to put a tool on it: you have it while you hold the key. " + triggerKeys(kPrimary) + ", " + triggerKeys(kAlt) + " and " + triggerKeys(kShift) + " give the mouse more tools", 1, Label::Mut)->lines(2).grow(1);
  b = h->add<Button>(kDots);
  b->quiet = true;
  b->tip = "Other letters on your keys? Every keyboard is in here";
  b->onClick = [this, b] { openKeyboardList(*window(), fP, {b->winRect().right() - 340, b->winRect().bottom() + 2}, this); };
  fKeys = c->add<KeyboardPic>(k);
  fKeys->pressed = true;
  fKeys->setMods(fMods);
  fKeys->mark = [this](Key key, uint32_t m) { return markOf(key, m); };
  fKeys->modMark = [this](uint32_t bit) { return modMarkOf(bit); };
  fKeys->onMods = [this](uint32_t m) { if (fMods != m) { fMods = m; modsMoved(); } };
  fKeys->onKey = [this](Key key, uint32_t m, SkRect at) { openMenu(*window(), keyItems(key, m), {at.left(), at.bottom() + 2}, this); };
  fKeys->onKeyMenu = fKeys->onKey;

  c = add<Card>();
  c->padding(10, 12).gap(4);
  for (const std::string& s : std::vector<std::string>{"A tool on a key you hold, or on another button of the mouse, works on the clips and on the empty ground of the tracks, and in the note editor on the notes. The Marquee, the Lasso and the Listen tool work on automation lines too.",
                        "With " + triggerKeys(kPrimary) + ", " + triggerKeys(kAlt) + " or " + triggerKeys(kShift) + " and a click, automation lines and a selected time range keep what these keys always do there.",
                        "The bar over the tracks shows up to four tools. With more, the fourth button is the added tool you used last."})
    c->add<Label>(s, 1, Label::Mut)->lines(3);
  if (fFind) found(false);
  else tell();
  relayout();
  wakeAt(window()->now() + (fNow.asking ? 0.3 : 2));
}

// ============================================================================================ the mouse

constexpr float kCallW = 176, kPicH = 262;
constexpr float kPadH = 56, kPadMax = 104, kPadGap = 14;  // the square under the rows: at least and at most as high, and the space over it

void MouseView::setModel(const mice::Model& m) {
  fPic = std::make_unique<mice::Picture>(m);
  fArt = nullptr;
  fArtKey.clear();
  fFor = {0, 0};
  fShown = false;
  fHot = -1;
  relayout();
  invalidate();
}

float MouseView::height() const {
  int n[2] = {0, 0};
  if (fPic) for (int i = 0; i < (int)fPic->model().buttons.size(); ++i) if (*fPic->model().buttons[(size_t)i].name) ++n[onLeft(i, SkRect::MakeWH(300, kPicH - 36))];
  return std::max({kPicH, 8 + 25.f * (float)std::max(n[0], n[1]), 8 + 25.f * (float)std::min(n[0], n[1]) + kPadGap + kPadH});
}
// the side its words stand on. Left button, wheel and right button stand together (Ilja, 26 Dec 2026), on the side with the fewer
// others: opposite the thumb. The others stand where the button is
bool MouseView::onLeft(int i, const SkRect& b) const {
  const auto& v = fPic->model().buttons;
  auto left = [&](int k) { return fPic->spot(b, k).x() - b.centerX() < -3; };
  if (i > 2) return left(i);
  int n = 0;  // more on the left than on the right
  for (int k = 3; k < (int)v.size(); ++k) if (*v[(size_t)k].name) n += left(k) ? 1 : -1;
  return n < 0;
}
SkRect MouseView::box() const {
  const float w = bounds().width(), h = bounds().height(), side = std::min(kCallW, w * 0.29f) + 26;
  return SkRect::MakeLTRB(side, 14, w - side, h - 22);
}

// every button's words: first Left button, Wheel pressed and Right button, then the others from above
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
      fCalls.push_back({i, onLeft(i, b), {}, s});
    }
  // the square stands under the rows on the right; with many there, on the side that has fewer
  const auto onRight = std::count_if(fCalls.begin(), fCalls.end(), [](const Call& k) { return !k.left; });
  const bool padLeft = onRight > 5 && onRight * 2 > (long)fCalls.size();
  for (bool left : {true, false}) {
    std::vector<Call*> side;
    for (Call& k : fCalls) if (k.left == left) side.push_back(&k);
    auto rank = [](const Call* k) { return k->button == 0 ? 0 : k->button == 2 ? 1 : k->button == 1 ? 2 : 3; };
    std::stable_sort(side.begin(), side.end(), [&](Call* a, Call* c) { return rank(a) != rank(c) ? rank(a) < rank(c) : rank(a) == 3 && a->spot.y() < c->spot.y(); });
    size_t mains = 0;
    while (mains < side.size() && rank(side[mains]) < 3) ++mains;
    const float n = (float)side.size(), foot = now.height() - 4 - (left == padLeft ? kPadGap + kPadH : 0), step = std::min(38.f, (foot - 4) / std::max(1.f, n));
    float y = 4;
    for (size_t i = 0; i < side.size(); ++i) {  // as high as its button where there is room, never over the next one
      const float room = foot - (n - (float)i) * step;
      if (i >= mains) y = std::max(y, std::min(side[i]->spot.y() - h / 2, room));  // the main ones begin at the top
      side[i]->r = SkRect::MakeXYWH(left ? 0 : now.width() - w, std::round(y), w, h);
      y += step;
    }
    // no two lines of the others cross: two that do get shorter by changing places. The main ones can't: the one that is farthest away is on top
    auto length = [&](const SkPoint& s, const SkRect& r) { return SkPoint::Distance(s, {left ? r.right() + 12 : r.left() - 12, r.centerY()}); };
    for (bool again = true; again;) {
      again = false;
      for (size_t i = mains; i < side.size(); ++i)
        for (size_t j = i + 1; j < side.size(); ++j)
          if (length(side[i]->spot, side[j]->r) + length(side[j]->spot, side[i]->r) + 0.01f < length(side[i]->spot, side[i]->r) + length(side[j]->spot, side[j]->r)) {
            std::swap(side[i]->r, side[j]->r);
            again = true;
          }
    }
    if (left == padLeft) {
      float low = 0;
      for (const Call* k : side) low = std::max(low, k->r.bottom());
      const float top = low + kPadGap;
      fPad = SkRect::MakeXYWH(left ? 0 : now.width() - w, top, w, std::min(kPadMax, now.height() - 4 - top));
    }
  }
}

// ---- the button that is pressed
void MouseView::show(int button, const std::string& name, bool held) {
  place();
  unshow();
  fShown = true;
  fShows = button;
  fName = name;
  fSeen = 1;
  fHeld = true;
  invalidate(shownArea());
  if (!held) release();
}
void MouseView::release() {
  if (!fShown || !fHeld) return;
  fHeld = false;
  fGoes = now() + kStays;
  wakeAt(fGoes);
}
bool MouseView::tick(double now) {
  if (!fShown || fHeld || now < fGoes) return false;  // pressed again
  fSeen = 1 - (float)std::min(1., (now - fGoes) / kFade);
  if (fSeen <= 0) { unshow(); return false; }
  invalidate(shownArea());
  return true;
}
SkRect MouseView::pill() const {  // over the button, between the rows where there is room
  SkFont f = window()->text().ui();
  f.setSize(12);
  f.setEmbolden(true);
  const SkRect b = box();
  const float w = std::ceil(utf8::width(f, fName)) + 22, h = 23;
  SkPoint s{b.centerX(), b.centerY()};
  for (auto& k : fCalls) if (k.button == fShows) s = k.spot;
  const bool fits = w <= b.width() + 40;
  const float lo = fits ? b.left() - 20 : 1, hi = (fits ? b.right() + 20 : bounds().width() - 1) - w;
  const float y = s.y() - h - 13;
  return SkRect::MakeXYWH(std::round(std::clamp(s.x() - w / 2, lo, std::max(lo, hi))), std::round(y < 1 ? s.y() + 13 : y), w, h);
}
SkRect MouseView::shownArea() const {
  SkRect r = pill();
  for (auto& k : fCalls)
    if (k.button == fShows) {
      r.join(k.r);
      r.join(SkRect::MakeXYWH(k.spot.x() - 3, k.spot.y() - 3, 6, 6));
      r.join(fPic->area(box(), fShows));
    }
  return r.makeOutset(3, 3);
}

int MouseView::at(SkPoint p) const {
  for (auto& k : fCalls) if (k.r.contains(p.x(), p.y())) return k.button;
  const int b = fPic ? fPic->at(box(), p) : -1;
  return b >= 0 && b < (int)fPic->model().buttons.size() && *fPic->model().buttons[(size_t)b].name ? b : -1;
}

bool MouseView::pointer(const PointerEvent& e, SkPoint p) {
  place();
  const SkPoint win{winRect().left() + p.x(), winRect().top() + p.y()};
  if (e.kind == PointerEvent::Move) {
    if (fDown >= 0 || fLeft) {  // a tool is pulled off its button
      Tool t;
      if (!fDrag && fDown >= 0 && SkPoint::Distance(p, fFrom) > 4 && fPage.toolAt(fPage.mods(), fPage.code(fDown), t) && t != Tool::Menu) {
        fDrag = true;
        if (std::exchange(fLeft, false)) unshow();  // it was no press
      }
      if (fDrag) {
        const MouseTrigger from{fPage.mods(), fPage.code(fDown)};
        fPage.toolAt(from.mods, from.button, t);
        fPage.dragTo(t, win, &from);
      }
      return true;
    }
    fPage.setHeld(e.mods);
    const int b = at(p);
    const bool row = boxOf(b).contains(p.x(), p.y());
    hot(b);
    rest(fPad.contains(p.x(), p.y()));
    cursor = row ? Cursor::Point : Cursor::None;
    tip.clear();
    if (b >= 0 && !fPage.finding()) tip = fPage.nameOf(b) + (fPage.code(b) < 0 ? ": press it once on your mouse, so Fortuan knows it" : row ? ": click for its tools" : "");
    return false;
  }
  if (e.kind == PointerEvent::Up) {
    const int b = std::exchange(fDown, -1);
    const bool left = std::exchange(fLeft, false);
    release();
    fPage.letGo();
    if (std::exchange(fDrag, false)) fPage.drop(win);
    else if (left) { if (fPage.count(0)) fPage.toolsOf(0, win); }
    else if (b >= 0) {
      SkRect r = boxOf(b);
      r.offset(winRect().left(), winRect().top());
      fPage.clicked(b, r);
    }
    return true;
  }
  if (e.kind != PointerEvent::Down) return false;
  const int c = e.button >= kKeyButton ? e.button : std::min(e.button, kMouseButtons - 1);
  const int b = at(p);
  if (fPage.finding() || c > 1) { fPage.pressed(c, win); return true; }
  const bool row = boxOf(b).contains(p.x(), p.y());
  if (c == 0 && (row || (b >= 0 && fPage.asking() >= 0))) {  // what it is, a click or a pull, shows when it moves or comes up
    fDown = b;
    fFrom = p;
    return true;
  }
  if (c == 1 && row) {
    SkRect r = boxOf(b);
    r.offset(winRect().left(), winRect().top());
    fPage.clicked(b, r);
    return true;
  }
  // pressed on the mouse or on the square: that is the left or the right button
  if ((b < 0 && !box().contains(p.x(), p.y()) && !fPad.contains(p.x(), p.y())) || fPage.learning() >= 0 || fPage.asking() >= 0) { fPage.learn(-1); return true; }
  if (c == 1) { fPage.pressed(c, win); return true; }
  fLeft = true;  // it counts when it comes up; until then it may still pull the tool off the button under it
  fDown = b;
  fFrom = p;
  fPage.show(0);
  return true;
}
void MouseView::hoverChanged() {
  if (hovered()) {  // a text field that still has the focus would get the keys that a mouse button sends
    if (window()->focused() && window()->focused()->typing()) window()->focus(this);
    return;
  }
  if (fDown >= 0 || fLeft) return;
  hot(-1);
  rest(false);
  fPage.setHeld(0);
}
void MouseView::keysChanged(SkPoint, uint32_t mods) { if (fDown < 0 && !fLeft) fPage.setHeld(mods); }
bool MouseView::key(const KeyEvent& e) {
  if (e.key != Key::Escape || !e.down || (fPage.learning() < 0 && fPage.asking() < 0)) return false;
  fPage.learn(-1);
  fPage.forget();
  return true;
}

// ============================================================================================ the row of tools

float ToolTray::place(float w) {
  fChips.clear();
  const TextKit* kit = window() ? &window()->text() : nullptr;
  const float h = 26, gap = 4;  // all of them stand in one row at the usual size of Settings
  float x = 0, y = 0;
  for (Tool t : moreToolChoices()) {
    const std::string name = toolInfo(t).name;
    float tw = 6.2f * (float)name.size();
    if (kit) { SkFont f = kit->ui(); f.setSize(11.5f); tw = utf8::width(f, name); }
    const float cw = std::ceil(26 + tw);
    if (x > 0 && x + cw > w) { x = 0; y += h + gap; }
    fChips.push_back({t, SkRect::MakeXYWH(x, y, cw, h)});
    x += cw + gap;
  }
  return y + h;
}
bool ToolTray::pointer(const PointerEvent& e, SkPoint p) {
  place(bounds().width());
  const SkPoint win{winRect().left() + p.x(), winRect().top() + p.y()};
  if (e.kind == PointerEvent::Move) {
    if (fDown >= 0) {
      if (SkPoint::Distance(p, fFrom) > 4) fDrag = true;
      if (fDrag) fPage.dragTo(fChips[(size_t)fDown].tool, win, nullptr);
      return true;
    }
    const int i = at(p);
    hot(i);
    cursor = i >= 0 ? Cursor::Grab : Cursor::None;
    tip = i >= 0 ? std::string(toolInfo(fChips[(size_t)i].tool).what) + ". Drag it onto a button of the mouse or onto a key" : std::string();
    return false;
  }
  if (e.kind == PointerEvent::Up) {
    fDown = -1;
    if (std::exchange(fDrag, false)) fPage.drop(win);
    return true;
  }
  if (e.kind != PointerEvent::Down || e.button != 0) return false;
  fDown = at(p);
  fFrom = p;
  return fDown >= 0;
}
void ToolTray::paint(SkCanvas* c, const Ctx& x) {
  place(bounds().width());
  const Theme& th = x.th;
  for (size_t i = 0; i < fChips.size(); ++i) {
    const SkRect& r = fChips[i].r;
    const bool hot = (int)i == fHot;
    const SkRRect face = SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), ctlCorner(5), ctlCorner(5));
    c->drawRRect(face, fillP(withAlpha(th.ink, hot ? 0.13f : 0.07f)));
    if (hot) c->drawRRect(face, ring(withAlpha(th.ink, 0.3f), 1));
    drawToolIcon(c, fChips[i].tool, SkRect::MakeXYWH(r.left() + 5, r.centerY() - 7, 14, 14), th.ink);
    textAt(c, x, toolInfo(fChips[i].tool).name, r.left() + 21, r.centerY() + 4, 11.5f, th.ink);
  }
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
    const bool finding = fPage.finding(), heard = finding && fPage.pressedOnce(code);
    const bool has = finding ? heard : fPage.toolAt(mods, code, t), hot = q.button == fHot && !finding && !fShown, learn = fPage.learning() == q.button || fPage.asking() >= 0;
    if (has || hot || learn) fPic->light(c, b, q.button, th.accent, hot || fPage.learning() == q.button ? 0.45f : has ? 0.2f : 0.1f);
    const float on = fShown && q.button == fShows ? fSeen : 0;  // it is pressed
    if (on > 0) fPic->light(c, b, q.button, th.accentFill, 0.85f * on);
    // the line from the button to its words
    const SkColor line = hot || learn || on > 0 ? th.accent : withAlpha(th.ink, has ? 0.5f : 0.22f);
    const float ex = q.left ? q.r.right() : q.r.left(), ey = q.r.centerY(), bend = q.left ? ex + 12 : ex - 12;
    const float thick = 1 + 1.2f * on;
    c->drawLine(ex, ey, bend, ey, ring(line, thick));
    if (th.light) c->drawLine(bend, ey, q.spot.x(), q.spot.y(), ring(withAlpha(SK_ColorWHITE, 0.55f), 1));  // over a dark mouse on a light page
    c->drawLine(bend, ey, q.spot.x(), q.spot.y(), ring(line, thick));
    c->drawCircle(q.spot, 2.6f, fillP(on > 0 ? th.onAccent : hot || learn || has ? th.accent : th.light ? SK_ColorWHITE : th.lab));
    c->drawCircle(q.spot, 2.6f, ring(withAlpha(SK_ColorBLACK, 0.5f), 1));
    // the words; one whose button is not known yet is fainter
    const bool blank = !finding && code < 0;
    const SkRRect face = SkRRect::MakeRectXY(q.r.makeInset(0.5f, 0.5f), ctlCorner(5), ctlCorner(5));
    c->drawRRect(face, fillP(has ? withAlpha(th.accent, hot ? 0.24f : 0.13f) : withAlpha(th.ink, hot ? 0.1f : blank ? 0.025f : 0.05f)));
    if (has || hot || learn) c->drawRRect(face, ring(has || learn ? withAlpha(th.accent, 0.7f) : withAlpha(th.ink, 0.3f), 1));  // the free ones stay quiet, like the rows of Settings
    if (on > 0) c->drawRRect(face, fillP(withAlpha(th.accentFill, on)));
    auto col = [&](SkColor own) { return on > 0 ? mix(th.onAccent, own, on) : own; };
    c->save();
    c->clipRect(q.r.makeInset(3, 0));
    const float base = q.r.centerY() + 4;
    const std::string name = fPage.nameOf(q.button);
    if (finding) {
      textAt(c, x, name, q.r.left() + 8, base, 11, col(heard ? th.ink : th.mut));
      if (heard) {
        const float cx = q.r.right() - 14, cy = q.r.centerY();
        c->drawLine(cx - 4, cy, cx - 1, cy + 3, ring(col(th.accent), 1.6f));
        c->drawLine(cx - 1, cy + 3, cx + 5, cy - 4, ring(col(th.accent), 1.6f));
      }
    } else if (has) {
      drawToolIcon(c, t, SkRect::MakeXYWH(q.r.left() + 6, q.r.centerY() - 7, 14, 14), col(th.ink));
      const std::string tool = toolInfo(t).name;
      textAt(c, x, tool, q.r.left() + 26, base, 11.5f, col(th.ink));
      const float w = textW(x, name, 9.5f);
      if (26 + textW(x, tool, 11.5f) + 8 + w < q.r.width() - 7) textAt(c, x, name, q.r.right() - 7 - w, base - 0.5f, 9.5f, col(th.mut));
    } else {
      std::string s = blank ? "press it once" : "+";
      float fs = blank ? 9.5f : 12, big = 11;
      if (blank) {  // a long name and the words share the row: both a little smaller, and in a very narrow one a "?"
        const float k = (q.r.width() - 21) / (textW(x, name, big) + textW(x, s, fs));
        if (k < 0.75f) s = "?", fs = 12;
        else if (k < 1) fs *= k, big *= k;
      }
      textAt(c, x, name, q.r.left() + 8, base, big, col(blank && !hot ? mix(th.lab, th.dis, 0.4f) : th.lab));
      const float w = textW(x, s, fs);
      textAt(c, x, s, q.r.right() - (blank ? 7 : 9) - w, base - (blank ? 0.5f : 0), fs, col(hot ? th.ink : th.mut));
    }
    c->restore();
  }
  if (!fPad.isEmpty()) {  // the square
    const SkRRect face = SkRRect::MakeRectXY(fPad.makeInset(0.5f, 0.5f), cardCorner(6), cardCorner(6));
    c->drawRRect(face, fillP(fResting ? withAlpha(th.accent, 0.09f) : withAlpha(th.ink, 0.03f)));
    SkPaint edge = ring(fResting ? th.accent : withAlpha(th.ink, 0.35f), 1);
    const SkScalar dash[] = {5, 4};
    edge.setPathEffect(SkDashPathEffect::Make(dash, 0));
    c->drawRRect(face, edge);
    const char* say[] = {"Rest the pointer here", "and press any button"};
    const float fs = std::min(12.f, 12 * (fPad.width() - 14) / std::max(1.f, textW(x, say[0], 12)));
    for (int i = 0; i < 2; ++i) textAt(c, x, say[i], std::round(fPad.centerX() - textW(x, say[i], fs) / 2), fPad.centerY() - 4 + 17.f * (float)i, fs, fResting ? th.ink : th.mut);
  }
  if (fShown) {  // the name of the pressed button, at the button
    const SkRect r = pill();
    c->drawRRect(SkRRect::MakeRectXY(r.makeOutset(1.5f, 1.5f), r.height(), r.height()), fillP(withAlpha(th.panel, fSeen)));
    c->drawRRect(SkRRect::MakeRectXY(r, r.height() / 2, r.height() / 2), fillP(withAlpha(th.accentFill, fSeen)));
    textAt(c, x, fName, r.left() + 11, r.centerY() + 4.3f, 12, withAlpha(th.onAccent, fSeen), false, true);
  }
}

// ============================================================================================ the last presses

std::string PressLine::describe() const {
  std::string s;
  for (const std::string& t : fPage.presses()) s += (s.empty() ? "" : " | ") + t;
  return s.empty() ? "Last presses show here." : "Last presses: " + s;
}
void PressLine::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const std::vector<std::string> v = fPage.presses();
  const float mid = bounds().height() / 2;
  if (v.empty()) { textAt(c, x, "Last presses show here.", 0, mid + 4, 11.5f, th.mut); return; }
  textAt(c, x, "Last presses:", 0, mid + 4, 11.5f, th.mut);
  const float from = textW(x, "Last presses:", 11.5f) + 8, gap = 5, in = 7;
  auto width = [&](float fs) { float w = -gap; for (auto& t : v) w += textW(x, t, fs) + in * 2 + gap; return w; };
  float fs = 11;  // five long ones are written smaller, before the oldest gives way
  while (fs > 9 && width(fs) > bounds().width() - from) fs -= 0.5f;
  float at = from;
  for (const std::string& t : v) {
    const float w = std::ceil(textW(x, t, fs)) + in * 2;
    if (at + w > bounds().width() + 0.5f) break;
    const SkRect r = SkRect::MakeXYWH(at, 0, w, bounds().height());
    const SkRRect face = SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), ctlCorner(4), ctlCorner(4));
    c->drawRRect(face, fillP(withAlpha(th.ink, 0.07f)));
    c->drawRRect(face, ring(withAlpha(th.ink, 0.16f), 1));
    textAt(c, x, t, at + in, mid + fs * 0.36f, fs, th.ink);
    at += w + gap;
  }
}

}  // namespace

SkRect toolPlate(View* row, Tool t) {
  auto* v = row && row->describe() == "Tools to drag" ? static_cast<ToolTray*>(row) : nullptr;
  return v ? v->boxOf(t) : SkRect::MakeEmpty();
}

SkRect mouseRow(View* picture, int button) {
  auto* v = picture && picture->describe().rfind("Mouse: ", 0) == 0 ? static_cast<MouseView*>(picture) : nullptr;
  return v ? v->boxOf(button) : SkRect::MakeEmpty();
}
SkRect mouseSquare(View* picture) {
  auto* v = picture && picture->describe().rfind("Mouse: ", 0) == 0 ? static_cast<MouseView*>(picture) : nullptr;
  return v ? v->square() : SkRect::MakeEmpty();
}
std::string mousePill(View* picture, int* button) {
  auto* v = picture && picture->describe().rfind("Mouse: ", 0) == 0 ? static_cast<MouseView*>(picture) : nullptr;
  if (button) *button = v ? v->shownNow() : -1;
  return v ? v->pillNow() : "";
}

// it asks the window's host for the mice and the keyboard, so it is filled once it stands in a window
std::function<void()> addMousePage(View* page, Prefs& p) {
  MousePage* m = page->add<MousePage>(p);
  return [m] { if (View::alive(m)) m->build(); };
}

View* openMouseSettings(Window& w, Prefs& p, std::function<void(const std::string&)> run) {
  const auto& sch = settingsSchema();
  const auto subs = settingSubPages("keys");
  for (size_t i = 0; i < sch.size(); ++i) {
    if (sch[i].id != "keys") continue;
    for (size_t k = 0; k < subs.size(); ++k)
      if (subs[k] == "Mouse tools") p.run["settings.page." + std::to_string(i)] = (int)k;
  }
  return openSettings(w, p, std::move(run), "keys");
}

}  // namespace fn::frame
