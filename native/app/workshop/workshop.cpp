// Fortuan Native (task NGP5): the Workshop's Commands tab (see workshop.h).
#include "workshop/workshop.h"
#include "core/safe_text.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <set>

#include "arrange/arrange.h"
#include "arrange/mouse_tools.h"
#include "core/app_core.h"
#include "core/ui/widgets.h"
#include "frame/frame.h"
#include "core/ui/win_tab.h"
#include "ease/key_sets.h"
#include "song/song.h"

namespace fn::workshop {

namespace fs = std::filesystem;
using frame::Json;

namespace {

struct Data {
  std::map<std::string, std::string> keys;  // command id -> "Mod+Shift+K"
  std::vector<std::string> toolbar;
  std::vector<Macro> macros;
};

struct Orig { Key key; uint32_t mods; std::string where; };

struct State {
  AppCore* app = nullptr;
  std::map<std::string, Orig> orig;  // the keys commands had before an own key changed them (given back when it goes)
  std::set<std::string> macroIds;    // macro.<k> in the registry now
  ui::View* win = nullptr;           // the Workshop window (a layer) while open
  std::function<void()> redraw;      // the window's list and macros (deferred)
  int running = 0;
};
State& st() { static State s; return s; }

frame::AppFrame& F() { return st().app->frame(); }

std::string trim(std::string s) {
  while (!s.empty() && std::isspace((unsigned char)s.back())) s.pop_back();
  size_t i = 0;
  while (i < s.size() && std::isspace((unsigned char)s[i])) ++i;
  return s.substr(i);
}
std::string lower(std::string s) { for (auto& c : s) c = (char)std::tolower((unsigned char)c); return s; }

std::string slug(const std::string& name) {
  std::string o;
  for (char c : lower(name)) {
    if (std::isalnum((unsigned char)c)) o += c;
    else if (!o.empty() && o.back() != '-') o += '-';
  }
  while (!o.empty() && o.back() == '-') o.pop_back();
  return o.substr(0, 30);
}

bool parseData(const Json& j, Data& d, std::vector<std::string>* bad) {
  if (j.type != Json::Obj) return false;
  if (const Json* K = j.find("keys"); K && K->type == Json::Obj)
    for (auto& [id, v] : K->o) {
      Key k;
      uint32_t m;
      if (v.str() == "none") d.keys[id] = "none";  // no key at all
      else if (parseKey(v.str(), k, m)) d.keys[id] = keyText(k, m);
      else if (bad) bad->push_back("key of " + id.substr(0, 30));
    }
  if (const Json* T = j.find("toolbar"); T && T->type == Json::Arr)
    for (auto& v : T->a) if (v.type == Json::Str && d.toolbar.size() < 12) d.toolbar.push_back(v.s);
  if (const Json* M = j.find("macros"); M && M->type == Json::Obj)
    for (auto& [k, v] : M->o) {
      bool okKey = !k.empty() && k.size() <= 30;
      for (char c : k) if (!(std::islower((unsigned char)c) || std::isdigit((unsigned char)c) || c == '-')) okKey = false;
      const Json* S = v.find("steps");
      if (!okKey || !S || S->type != Json::Arr || S->a.size() > 40) { if (bad) bad->push_back("macro " + k.substr(0, 30)); continue; }
      Macro m;
      m.key = k;
      m.name = utf8::cut(v.get("name", k), 40);
      for (auto& s : S->a) if (s.type == Json::Str) m.steps.push_back(s.s);
      d.macros.push_back(m);
    }
  return true;
}

Json toJson(const Data& d) {
  Json j = Json::object();
  j.set("audiolab", Json("commands"));
  j.set("version", Json(1));
  if (!d.keys.empty()) { Json K = Json::object(); for (auto& [id, k] : d.keys) K.set(id, Json(k)); j.set("keys", K); }
  if (!d.toolbar.empty()) { Json T = Json::array(); for (auto& id : d.toolbar) T.push(Json(id)); j.set("toolbar", T); }
  if (!d.macros.empty()) {
    Json M = Json::object();
    for (auto& m : d.macros) {
      Json x = Json::object();
      x.set("name", Json(m.name));
      Json S = Json::array();
      for (auto& s : m.steps) S.push(Json(s));
      x.set("steps", S);
      M.set(m.key, x);
    }
    j.set("macros", M);
  }
  return j;
}

Data load() {
  Data d;
  parseData(Json::parse(F().prefs.text("workshop.commands")), d, nullptr);
  return d;
}

void apply();
void save(const Data& d) {
  F().prefs.set("workshop.commands", Json(toJson(d).dump()));  // the observer below applies it
}

void fillToolbar(const Data& d) {
  ui::ArrangeScreen* A = st().app->arrangement();
  if (!A || !A->userBar) return;
  ui::View* bar = A->userBar;
  bar->clearChildren();
  frame::Registry& R = F().cmds;
  int n = 0;
  for (auto& id : d.toolbar) {
    const frame::CommandDef* c = R.find(id);
    if (!c) continue;
    std::string t = c->title;
    if (t.size() > 16) t = utf8::cut(t, 15) + "…";
    auto* b = bar->add<ui::Button>(t, [id] { F().cmds.run(id); });
    b->tip = c->title + (c->key != Key::Unknown ? " (" + frame::Registry::shortcutText(c->key, c->mods) + ")" : "") + ". From My toolbar; change it in the Workshop";
    ++n;
  }
  bar->setHidden(n == 0);
  bar->relayout();
}

// own keys: every earlier change back
void giveBack() {
  State& S = st();
  for (auto& [id, o] : S.orig) F().cmds.setKey(id, o.key, o.mods, o.where);
  S.orig.clear();
}

// the registry follows the data: macros, own keys (the loser of a clash gives its key up), shortcuts, My toolbar
void apply() {
  State& S = st();
  frame::Registry& R = F().cmds;
  const Data d = load();
  // macros
  std::set<std::string> now;
  for (auto& m : d.macros) {
    const std::string id = "macro." + m.key;
    now.insert(id);
    frame::CommandDef c;
    if (const frame::CommandDef* old = R.find(id)) { c.key = old->key; c.mods = old->mods; }
    c.id = id;
    c.title = m.name;
    c.group = "Macro";
    c.keywords = "macro my";
    std::string k = m.key;
    c.run = [k] { runMacro(k); };
    R.add(std::move(c));
  }
  for (auto& id : S.macroIds) if (!now.count(id)) { R.remove(id); S.orig.erase(id); }
  S.macroIds = now;
  giveBack();
  for (auto& [id, text] : d.keys) {
    Key k;
    uint32_t m;
    const frame::CommandDef* c = R.find(id);
    if (c && text == "none") {
      frame::CommandDef x = *c;
      if (!S.orig.count(id)) S.orig[id] = {x.key, x.mods, x.where};
      x.key = Key::Unknown;
      x.mods = 0;
      R.add(std::move(x));
      continue;
    }
    if (!c || !parseKey(text, k, m)) continue;
    for (auto& other : R.all())  // whoever has the key now loses it
      if (other.id != id && !d.keys.count(other.id) && [&] { frame::CommandDef mine = *c; mine.where = ease::homeWhere(id); mine.key = k; mine.mods = m; return frame::Registry::clash(mine, other); }()) {
        S.orig[other.id] = {other.key, other.mods, other.where};
        frame::CommandDef x = other;
        x.key = Key::Unknown;
        x.mods = 0;
        R.add(std::move(x));
        break;
      }
    c = R.find(id);
    if (!S.orig.count(id)) S.orig[id] = {c->key, c->mods, c->where};
    frame::CommandDef x = *c;
    x.where = ease::homeWhere(id);  // an own key works where Fortuan's own did, whatever the shortcuts of another DAW say
    x.key = k;
    x.mods = m;
    R.add(std::move(x));
  }
  for (auto& s : R.second) s.off = d.keys.count(s.id) > 0;
  R.install(st().app->ui());
  st().app->host().menusChanged();
  fillToolbar(d);
  if (S.redraw) S.redraw();
}

// ---- the window
class AskBox : public ui::Box {
 public:
  AskBox() : ui::Box(ui::Box::Panel2, 8, true) { width(320).padding(14).gap(8); outset = 14; }
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape) { window()->closeLayer(this); return true; }
    return false;
  }
};
void ask(const std::string& title, const std::string& value, const std::string& hint, std::function<void(std::string)> done) {
  ui::Window& W = st().app->ui();
  auto box = std::make_unique<AskBox>();
  AskBox* b = box.get();
  b->add<ui::Label>(title, 3, ui::Label::Ink, 600);
  if (!hint.empty()) b->add<ui::Label>(hint, 1, ui::Label::Mut);
  auto* f = b->add<ui::TextField>(value, "", 290);
  f->onEnter = [b, done](const std::string& v) {
    ui::Window* w = b->window();
    done(v);
    if (w) w->closeLayer(b);
  };
  const SkSize sz = W.size();
  W.openLayer(std::move(box), {sz.width() / 2 - 160, sz.height() / 2 - 60}, true, false);
  W.focus(f);
}

class WorkshopView : public ui::Box {
 public:
  WorkshopView() : ui::Box(ui::Box::Panel, 12, true) {
    width(860).height(600).padding(16).gap(10);
    outset = 16;
    auto* head = add<ui::View>();
    head->row().alignItems(1).gap(10);
    head->add<ui::Label>("Every command by its id. Keys you give here work like the shortcut list; macros chain commands and run as one undo step; My toolbar puts buttons in the top bar.", 2, ui::Label::Mut)->grow().shrink(1);
    ui::addWinTab(this, head, "Workshop · Commands", [this] { later([this] { window()->closeLayer(this); }); });
    auto* body = add<ui::View>();
    body->row().gap(14).grow();
    auto* left = body->add<ui::View>();
    left->grow().gap(6);
    search = left->add<ui::TextField>("", "Search commands by name or id", 520);
    search->onChange = [this](const std::string&) { later([this] { drawList(); }); };
    auto* sv = left->add<ui::ScrollView>();
    sv->grow();
    list = sv->content();
    list->gap(2);
    auto* right = body->add<ui::View>();
    right->width(290).gap(6);
    right->add<ui::Label>("Macros", 3, ui::Label::Ink, 600);
    right->add<ui::Button>("New macro…", [this] { later([this] { ask("Name of the new macro", "", "", [this](std::string n) { std::string k = newMacro(n); if (!k.empty()) { sel = k; msg("Add steps with + Step in the list."); } }); }); });
    auto* msv = right->add<ui::ScrollView>();
    msv->grow();
    mac = msv->content();
    mac->gap(6);
    auto* files = right->add<ui::View>();
    files->row().gap(6).wrap();
    files->add<ui::Button>("Save file…", [this] { later([this] { saveFile(); }); })->tip = "Your keys, toolbar and macros as commands.json";
    files->add<ui::Button>("Open file…", [this] { later([this] { openFile(); }); })->tip = "A commands.json; a broken file changes nothing";
    status = right->add<ui::Label>("", 2, ui::Label::Accent);
    st().win = this;
    st().redraw = [this] { later([this] { drawList(); drawMacros(); }); };
    drawList();
    drawMacros();
  }
  ~WorkshopView() override { if (st().win == this) { st().win = nullptr; st().redraw = nullptr; } }
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape) { later([this] { window()->closeLayer(this); }); return true; }
    return false;
  }
  void wake(double) override {
    auto q = std::move(fLater);
    fLater.clear();
    for (auto& f : q) {
      if (!st().win) return;  // a step closed the window
      f();
    }
  }
  void later(std::function<void()> f) { fLater.push_back(std::move(f)); if (window()) wakeAt(window()->now()); }
  void msg(const std::string& t) { status->setText(t); }

  void drawList() {
    list->clearChildren();
    frame::Registry& R = F().cmds;
    const Data d = load();
    const std::set<std::string> tb(d.toolbar.begin(), d.toolbar.end());
    std::vector<std::string> words;
    {
      std::string w, q = lower(search->value()) + " ";
      for (char c : q) { if (c == ' ') { if (!w.empty()) words.push_back(w); w.clear(); } else w += c; }
    }
    int n = 0;
    for (auto& c : R.all()) {
      const std::string txt = lower(c.title + " " + c.id + " " + c.group);
      bool hit = true;
      for (auto& w : words) if (txt.find(w) == std::string::npos) hit = false;
      if (!hit || !c.palette) continue;
      if (++n > 80) break;
      auto* row = list->add<ui::Box>(ui::Box::Panel2, 6);
      row->row().alignItems(1).gap(6).padding(4, 8);
      auto* names = row->add<ui::View>();
      names->grow().shrink(1);
      names->add<ui::Label>(c.title, 2, ui::Label::Ink)->lines(1);
      names->add<ui::Label>(c.id, 1, ui::Label::Mut)->table().lines(1);  // a command's id is code
      const bool own = d.keys.count(c.id) > 0;
      auto* k = row->add<ui::Label>(c.key != Key::Unknown ? frame::Registry::shortcutText(c.key, c.mods) : "no key", 1, own ? ui::Label::Accent : ui::Label::Mut);
      k->minWidth(70);
      std::string id = c.id;
      row->add<ui::Button>("Run", [this, id] { later([this, id] { msg(F().cmds.run(id) ? "Ran " + id + "." : "It did not run."); }); });
      row->add<ui::Button>("Key…", [this, id] { later([this, id] { askKey(id); }); })->tip = "Give it your own key";
      auto* bb = row->add<ui::Button>("Bar", [this, id] { later([this, id] { const bool on = !toolbarHas(id); setToolbar(id, on); msg(on ? "On My toolbar, in the top bar." : "Taken off My toolbar."); }); });
      bb->setOn(tb.count(id) > 0);
      bb->tip = "Put it on My toolbar in the top bar";
      if (!sel.empty() && id != "macro." + sel)
        row->add<ui::Button>("+ Step", [this, id] { later([this, id] { addStep(id); }); })->tip = "Add it to the open macro";
    }
    if (!n) list->add<ui::Label>("No command matches.", 2, ui::Label::Mut);
    list->relayout();
  }
  static bool toolbarHas(const std::string& id) { auto t = toolbar(); return std::find(t.begin(), t.end(), id) != t.end(); }
  void askKey(const std::string& id) {
    ask("Key for \"" + id + "\"", ownKey(id), "Like Shift+T or Mod+Alt+K (Mod = Cmd on Mac, Ctrl elsewhere); empty takes the key away", [this, id](std::string t) {
      std::string why, lost;
      if (setKey(id, t, &why, &lost)) msg(trim(t).empty() ? "Key taken away." : "Key set." + (lost.empty() ? "" : " \"" + lost + "\" lost this key."));
      else msg(why);
    });
  }
  void addStep(const std::string& id) {
    for (auto& m : macros())
      if (m.key == sel) { auto s = m.steps; s.push_back(id); setSteps(sel, s); msg("Step added."); return; }
  }
  void drawMacros() {
    mac->clearChildren();
    frame::Registry& R = F().cmds;
    auto ms = macros();
    if (ms.empty()) mac->add<ui::Label>("No macros yet.", 2, ui::Label::Mut);
    for (auto& m : ms) {
      auto* card = mac->add<ui::Box>(ui::Box::Panel2, 8, true);
      card->padding(8).gap(4);
      card->add<ui::Label>(m.name, 2, ui::Label::Ink, 600);
      card->add<ui::Label>("macro." + m.key + " · " + std::to_string(m.steps.size()) + " step" + (m.steps.size() == 1 ? "" : "s"), 1, ui::Label::Mut);
      auto* bs = card->add<ui::View>();
      bs->row().gap(4).wrap();
      std::string k = m.key, name = m.name;
      const bool open = sel == k;
      bs->add<ui::Button>(open ? "Close steps" : "Steps", [this, k] { later([this, k] { sel = sel == k ? "" : k; drawList(); drawMacros(); }); });
      bs->add<ui::Button>("Run", [this, k] { later([this, k] { msg(runMacro(k) ? "Macro ran (one undo step)." : "The macro stopped at a step."); }); });
      bs->add<ui::Button>("Rename…", [this, k, name] { later([this, k, name] { ask("New name", name, "", [k](std::string n) { renameMacro(k, n); }); }); });
      bs->add<ui::Button>("Delete", [this, k] { later([this, k] { deleteMacro(k); if (sel == k) sel.clear(); msg("Macro deleted."); }); });
      if (!open) continue;
      for (size_t i = 0; i < m.steps.size(); ++i) {
        auto* r = card->add<ui::View>();
        r->row().alignItems(1).gap(4);
        const frame::CommandDef* c = R.find(m.steps[i]);
        r->add<ui::Label>(std::to_string(i + 1) + ". " + (c ? c->title : m.steps[i] + " (unknown)"), 1, c ? ui::Label::Lab : ui::Label::Unit)->grow().shrink(1);
        auto mv = [this, k, i](int dir) {
          return [this, k, i, dir] { later([this, k, i, dir] {
            for (auto& x : macros()) if (x.key == k) {
              auto s = x.steps;
              const int j = (int)i + dir;
              if (dir == 0) s.erase(s.begin() + (long)i);
              else if (j >= 0 && j < (int)s.size()) std::swap(s[i], s[(size_t)j]);
              setSteps(k, s);
            }
          }); };
        };
        r->add<ui::Button>("↑", mv(-1));
        r->add<ui::Button>("↓", mv(1));
        r->add<ui::Button>("✕", mv(0));
      }
      if (m.steps.empty()) card->add<ui::Label>("Add steps with + Step in the list.", 1, ui::Label::Mut);
    }
    mac->relayout();
  }
  void saveFile() {
    st().app->host().saveFileDialog("commands.json", [this](std::string p) {
      if (p.empty()) return;
      std::ofstream f(fs::u8path(p), std::ios::binary);
      f << fileText();
      msg(f.good() ? "Saved your commands file." : "Could not save the file.");
    });
  }
  void openFile() {
    st().app->host().openFileDialog([this](std::vector<std::string> ps) {
      if (ps.empty()) return;
      std::ifstream f(fs::u8path(ps[0]), std::ios::binary);
      std::string t((std::istreambuf_iterator<char>(f)), {});
      std::string why;
      msg(applyFile(t, &why) ? "Applied the file." : why);
    });
  }

  std::string sel;  // the macro whose steps are open
  ui::TextField* search;
  ui::View *list, *mac;
  ui::Label* status;

 private:
  std::vector<std::function<void()>> fLater;
};

}  // namespace

// "F2", ";", "Keypad3": the names in the file of own keys ("+" parts the words, so the keypad's signs are words)
static std::string ownName(Key k) {
  if (k == Key::PadPlus) return "KeypadPlus";
  std::string s = frame::keyName(k);
  if (s.rfind("Keypad ", 0) == 0) s.erase(6, 1);
  return s;
}

bool parseKey(const std::string& text, Key& key, uint32_t& mods) {
  key = Key::Unknown;
  mods = 0;
  std::string t = trim(text);
  if (t.empty()) return false;
  std::vector<std::string> parts;
  std::string cur;
  for (size_t i = 0; i < t.size(); ++i) {
    if (t[i] == '+' && !cur.empty()) { parts.push_back(trim(cur)); cur.clear(); continue; }
    cur += t[i];
  }
  if (!trim(cur).empty()) parts.push_back(trim(cur));
  for (auto& p : parts) {
    const std::string l = lower(p);
    if (l == "mod" || l == "cmd" || l == "ctrl" || l == "command" || l == "control" || l == "⌘") mods |= kPrimary;
    else if (l == "ctl") mods |= (kCtrl | kCmd) & ~kPrimary;  // the Mac's Control key
    else if (l == "alt" || l == "option" || l == "opt" || l == "⌥") mods |= kAlt;
    else if (l == "shift" || l == "⇧") mods |= kShift;
    else if (key != Key::Unknown) return false;
    else if (p.size() == 1 && letterKey(p[0]) != Key::Unknown) key = letterKey(p[0]);
    else if (p == "+") key = Key::Plus;
    else if (p == "-") key = Key::Minus;
    else if (p == ",") key = Key::Comma;
    else {
      static const std::map<std::string, Key> N = {{"space", Key::Space}, {"enter", Key::Enter}, {"return", Key::Enter}, {"home", Key::Home},
        {"end", Key::End}, {"delete", Key::Delete}, {"backspace", Key::Backspace}, {"left", Key::Left}, {"right", Key::Right},
        {"up", Key::Up}, {"down", Key::Down}, {"pageup", Key::PageUp}, {"pagedown", Key::PageDown}, {"f6", Key::F6}, {"f11", Key::F11},
        {"f9", Key::F9}, {"f10", Key::F10}, {"f12", Key::F12}, {"period", Key::Period}, {".", Key::Period},
        {"f1", Key::F1}, {"slash", Key::Slash}, {"semicolon", Key::Semicolon}, {"/", Key::Slash}, {"plus", Key::Plus}, {"minus", Key::Minus}, {"comma", Key::Comma}};
      auto it = N.find(l);
      if (it != N.end()) key = it->second;
      else for (int i = (int)Key::F2; i <= (int)Key::Iso; ++i) if (l == lower(ownName(Key(i)))) key = Key(i);
      if (key == Key::Unknown) return false;
    }
  }
  if (key == Key::Unknown || key == Key::Escape || key == Key::Tab) return false;
  return true;
}

std::string keyText(Key key, uint32_t mods) {
  std::string s;
  if (mods & (kCtrl | kCmd) & ~kPrimary) s += "Ctl+";
  if (mods & kPrimary) s += "Mod+";
  if (mods & kAlt) s += "Alt+";
  if (mods & kShift) s += "Shift+";
  if (char c = keyChar(key)) return s + c;
  static const std::map<Key, const char*> N = {{Key::Space, "Space"}, {Key::Enter, "Enter"}, {Key::Home, "Home"}, {Key::End, "End"},
    {Key::Delete, "Delete"}, {Key::Backspace, "Backspace"}, {Key::Left, "Left"}, {Key::Right, "Right"}, {Key::Up, "Up"},
    {Key::Down, "Down"}, {Key::PageUp, "PageUp"}, {Key::PageDown, "PageDown"}, {Key::F1, "F1"}, {Key::Slash, "/"}, {Key::F6, "F6"}, {Key::F11, "F11"}, {Key::Comma, ","},
    {Key::F9, "F9"}, {Key::F10, "F10"}, {Key::F12, "F12"}, {Key::Period, "."}};
  auto it = N.find(key);
  if (it != N.end()) return s + it->second;
  const std::string n = ownName(key);
  return n.empty() ? "" : s + n;
}

bool setKey(const std::string& id, const std::string& text, std::string* why, std::string* lost) {
  frame::Registry& R = F().cmds;
  if (!R.find(id)) { if (why) *why = "There is no such command."; return false; }
  Data d = load();
  if (trim(text).empty()) { d.keys.erase(id); save(d); return true; }
  Key k;
  uint32_t m;
  if (!parseKey(text, k, m)) { if (why) *why = "Write a key like Shift+T or Mod+Alt+K."; return false; }
  const std::string kt = keyText(k, m);
  for (auto it = d.keys.begin(); it != d.keys.end();)
    if (it->first != id && it->second == kt) { if (lost) *lost = it->first; it = d.keys.erase(it); } else ++it;
  if (lost && lost->empty())
    for (auto& c : R.all()) {
      frame::CommandDef mine = *R.find(id);
      mine.key = k;
      mine.mods = m;
      if (c.id != id && frame::Registry::clash(mine, c)) { *lost = c.title; break; }
    }
  if (ui::ArrangeScreen* A = st().app ? st().app->arrangement() : nullptr; A && !m && A->holdOn(k)) {  // a mouse tool sits on it: the newest one has the key
    std::vector<ui::MouseTool> tools = A->moreTools();
    for (size_t i = 0; i < tools.size(); ++i)
      if (tools[i].on == ui::holdOf(k)) {
        if (lost) *lost = "Hold: " + std::string(ui::toolInfo(tools[i].tool).name);
        tools.erase(tools.begin() + (long)i--);
      }
    A->setMoreTools(std::move(tools));
  }
  d.keys[id] = kt;
  save(d);
  return true;
}

bool setToolbar(const std::string& id, bool on) {
  if (!F().cmds.find(id)) return false;
  Data d = load();
  d.toolbar.erase(std::remove(d.toolbar.begin(), d.toolbar.end(), id), d.toolbar.end());
  if (on) d.toolbar.push_back(id);
  if (d.toolbar.size() > 12) d.toolbar.erase(d.toolbar.begin());
  save(d);
  return true;
}
std::vector<std::string> toolbar() { return load().toolbar; }

std::string newMacro(const std::string& name0) {
  const std::string name = utf8::cut(trim(name0), 40);
  if (name.empty()) return "";
  Data d = load();
  std::string base = slug(name);
  if (base.empty()) base = "macro";
  std::string k = base;
  for (int n = 2;; ++n) {
    bool used = false;
    for (auto& m : d.macros) if (m.key == k) used = true;
    if (!used) break;
    k = base + "-" + std::to_string(n);
  }
  d.macros.push_back({k, name, {}});
  save(d);
  return k;
}
bool setSteps(const std::string& key, const std::vector<std::string>& steps) {
  Data d = load();
  for (auto& m : d.macros)
    if (m.key == key) {
      m.steps.clear();
      for (auto& s : steps) if (s != "macro." + key && m.steps.size() < 40) m.steps.push_back(s);
      save(d);
      return true;
    }
  return false;
}
bool renameMacro(const std::string& key, const std::string& name) {
  Data d = load();
  const std::string n = utf8::cut(trim(name), 40);
  if (n.empty()) return false;
  for (auto& m : d.macros) if (m.key == key) { m.name = n; save(d); return true; }
  return false;
}
bool deleteMacro(const std::string& key) {
  Data d = load();
  const size_t n0 = d.macros.size();
  d.macros.erase(std::remove_if(d.macros.begin(), d.macros.end(), [&](const Macro& m) { return m.key == key; }), d.macros.end());
  if (d.macros.size() == n0) return false;
  const std::string id = "macro." + key;
  d.toolbar.erase(std::remove(d.toolbar.begin(), d.toolbar.end(), id), d.toolbar.end());
  d.keys.erase(id);
  save(d);
  return true;
}
std::vector<Macro> macros() { return load().macros; }
void resetKeys(const std::string& id) {
  Data d = load();
  if (id.empty()) d.keys.clear();
  else d.keys.erase(id);
  save(d);
}
// the shortcuts window: a pressed key for a command (Unknown = none)
std::string pressedKey(const std::string& id, Key k, uint32_t m) {
  frame::Registry& R = F().cmds;
  Data d = load();
  auto o = st().orig.find(id);
  const frame::CommandDef* c = R.find(id);
  if (!c) return "";
  const Key dk = o != st().orig.end() ? o->second.key : c->key;
  const uint32_t dm = o != st().orig.end() ? o->second.mods : c->mods;
  if (k == Key::Unknown) { d.keys[id] = "none"; save(d); return ""; }
  const bool fixed = k == Key::Escape || k == Key::Tab || k == Key::Enter || k == Key::Delete || k == Key::Backspace ||
                     (m == kPrimary && (k == Key::C || k == Key::X || k == Key::V || k == Key::A || k == Key::Q));
  if (fixed) return "That key is reserved.";
  if (k == dk && m == dm) { resetKeys(id); return ""; }
  std::string why, lost;
  if (!setKey(id, keyText(k, m), &why, &lost)) return why;
  if (const frame::CommandDef* l = R.find(lost)) lost = l->title;
  return lost.empty() ? "" : frame::Registry::shortcutText(k, m) + " moved here from “" + lost + "”.";
}
std::string ownKey(const std::string& id) { Data d = load(); auto it = d.keys.find(id); return it == d.keys.end() ? "" : it->second; }

bool runMacro(const std::string& key) {
  State& S = st();
  Macro mac;
  bool found = false;
  for (auto& m : macros()) if (m.key == key) { mac = m; found = true; }
  if (!found || S.running > 4) return false;  // a macro that calls itself through another stops here
  ui::ArrangeScreen* A = S.app->arrangement();
  song::Song* song = A && A->song() && !A->song()->empty() ? A->song() : nullptr;
  const size_t steps0 = song ? song->history().undoSteps().size() : 0;
  ++S.running;
  size_t done = 0;
  for (auto& s : mac.steps) {
    if (!F().cmds.run(s)) break;
    ++done;
  }
  --S.running;
  if (song && A->song() == song && S.running == 0 && song->squashSince(steps0, mac.name)) A->edited(true);
  ui::Window& W = S.app->ui();
  if (done < mac.steps.size()) W.notify("The macro \"" + mac.name + "\" stopped at step " + std::to_string(done + 1) + ". What it did is one undo step.", 2);
  else if (S.running == 0) W.notify("Macro \"" + mac.name + "\": " + std::to_string(done) + " step" + (done == 1 ? "" : "s") + ", one undo step.", 1);
  return done == mac.steps.size();
}

std::string fileText() { return toJson(load()).dump(true); }

bool applyFile(const std::string& text, std::string* why) {
  bool ok = false;
  Json j = Json::parse(text, &ok);
  if (!ok) { if (why) *why = "This is not valid JSON."; return false; }
  if (j.get("audiolab") != "commands") { if (why) *why = "The file must start with \"audiolab\": \"commands\"."; return false; }
  if (j.getNum("version") != 1) { if (why) *why = "Only version 1 of the file is known."; return false; }
  Data d;
  std::vector<std::string> bad;
  parseData(j, d, &bad);
  save(d);
  if (why && !bad.empty()) *why = std::to_string(bad.size()) + " not usable (kept out): " + bad[0];
  return true;
}

void open() {
  State& S = st();
  if (!S.app) return;
  ui::Window& W = S.app->ui();
  if (S.win) return;
  const SkSize sz = W.size();
  W.openLayer(std::make_unique<WorkshopView>(), {std::max(10.f, sz.width() / 2 - 430), std::max(10.f, sz.height() / 2 - 300)}, true, false);
}

void rebase(const std::function<void()>& change) {
  if (!st().app) { change(); return; }
  giveBack();
  change();
  apply();
}

void install(AppCore& app) {
  State& S = st();
  S = State{};
  S.app = &app;
  F().prefs.define("workshop.commands", Json("{}"));
  F().prefs.observe([](const std::string& id) { if (id == "workshop.commands") apply(); });  // also after a reset or a restored backup
  frame::CommandDef c;
  c.id = "view.commandsTab";
  c.title = "Workshop: commands, macros and my toolbar";
  c.group = "View";
  c.keywords = "workshop macro keys shortcut toolbar customise";
  c.run = [] { open(); };
  if (!F().cmds.find(c.id)) F().cmds.add(std::move(c));
  frame::Registry& R = F().cmds;
  R.ownKey = pressedKey;
  R.resetKey = resetKeys;
  R.keyChanged = [](const std::string& id) { const Data d = load(); return id.empty() ? !d.keys.empty() : d.keys.count(id) > 0; };
  apply();
}

}  // namespace fn::workshop
