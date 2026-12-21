#include "frame/commands.h"

#include <algorithm>
#include <cctype>

#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"
#include "yoga/Yoga.h"

namespace fn::frame {
using namespace ui;

// ---- search

static std::string lower(const std::string& s) {
  std::string o = s;
  for (char& c : o) c = (char)std::tolower((unsigned char)c);
  return o;
}

int fuzzyScore(const std::string& q, const std::string& text) {
  if (q.empty()) return 0;
  std::string a = lower(q), b = lower(text);
  size_t at = b.find(a);
  if (at != std::string::npos) {  // a whole substring beats scattered letters; word start beats the middle
    bool start = at == 0 || b[at - 1] == ' ' || b[at - 1] == '.' || b[at - 1] == '-';
    return 200 + (start ? 60 : 0) - (int)at - (int)(b.size() - a.size()) / 4;
  }
  int score = 0, run = 0;
  size_t j = 0;
  for (char ch : a) {
    if (ch == ' ') continue;
    bool found = false;
    for (; j < b.size(); ++j) {
      if (b[j] == ch) {
        bool start = j == 0 || b[j - 1] == ' ' || b[j - 1] == '.';
        score += 10 + run * 6 + (start ? 12 : 0);
        run = (j > 0 && run >= 0) ? run + 1 : 0;
        ++j;
        found = true;
        break;
      }
      run = 0;
    }
    if (!found) return -1;
  }
  return score;
}

CommandDef& Registry::add(CommandDef c) {
  for (auto& e : fCmds)
    if (e.id == c.id) { e = std::move(c); return e; }
  fCmds.push_back(std::move(c));
  return fCmds.back();
}

const CommandDef* Registry::find(const std::string& id) const {
  for (auto& c : fCmds) if (c.id == id) return &c;
  return nullptr;
}

bool Registry::run(const std::string& id) {
  const CommandDef* c = find(id);
  if (!c || !c->run || (c->enabled && !c->enabled())) return false;
  fRecent.erase(std::remove(fRecent.begin(), fRecent.end(), id), fRecent.end());
  fRecent.insert(fRecent.begin(), id);
  if (fRecent.size() > 20) fRecent.pop_back();
  auto f = c->run;  // the command may re-register commands
  f();
  return true;
}

std::vector<Match> Registry::search(const std::string& q, size_t limit) const {
  std::vector<Match> r;
  for (auto& c : fCmds) {
    if (!c.palette) continue;
    if (q.empty()) {
      auto it = std::find(fRecent.begin(), fRecent.end(), c.id);
      r.push_back({&c, it == fRecent.end() ? 0 : 1000 - (int)(it - fRecent.begin())});
      continue;
    }
    int s = std::max({fuzzyScore(q, c.title) * 3, fuzzyScore(q, c.group + " " + c.title), fuzzyScore(q, c.keywords)});
    if (s < 0) continue;
    auto it = std::find(fRecent.begin(), fRecent.end(), c.id);
    if (it != fRecent.end()) s += 20 - (int)(it - fRecent.begin());
    r.push_back({&c, s});
  }
  std::stable_sort(r.begin(), r.end(), [](const Match& a, const Match& b) { return a.score > b.score; });
  if (r.size() > limit) r.resize(limit);
  return r;
}

std::vector<std::string> Registry::groups() const {
  std::vector<std::string> g;
  for (auto& c : fCmds) if (std::find(g.begin(), g.end(), c.group) == g.end()) g.push_back(c.group);
  return g;
}

std::string Registry::shortcutText(Key key, uint32_t mods) {
  if (key == Key::Unknown) return "";
  std::string k;
  if (char c = keyChar(key)) k = std::string(1, c);
  else switch (key) {
    case Key::Enter: k = "Enter"; break;
    case Key::Escape: k = "Esc"; break;
    case Key::Space: k = "Space"; break;
    case Key::Tab: k = "Tab"; break;
    case Key::Backspace: k = "Backspace"; break;
    case Key::Delete: k = "Delete"; break;
    case Key::Left: k = "←"; break;
    case Key::Right: k = "→"; break;
    case Key::Up: k = "↑"; break;
    case Key::Down: k = "↓"; break;
    case Key::F11: k = "F11"; break;
    case Key::Comma: k = ","; break;
    case Key::Plus: k = "+"; break;
    case Key::Minus: k = "-"; break;
    default: return "";
  }
#if defined(__APPLE__)
  std::string m;
  if (mods & kCtrl) m += "⌃";
  if (mods & kAlt) m += "⌥";
  if (mods & kShift) m += "⇧";
  if (mods & kCmd) m += "⌘";
  return m + k;
#else
  std::string m;
  if (mods & kCtrl) m += "Ctrl+";
  if (mods & kAlt) m += "Alt+";
  if (mods & kShift) m += "Shift+";
  if (mods & kCmd) m += "Win+";
  return m + k;
#endif
}

std::vector<ui::MenuItem> Registry::menuFor(const std::string& group) const {
  std::vector<ui::MenuItem> items;
  for (auto& c : fCmds) {
    if (c.group != group) continue;
    ui::MenuItem m;
    m.label = c.title;
    m.shortcut = shortcutText(c.key, c.mods);
    m.disabled = c.enabled && !c.enabled();
    if (c.checked) { m.check = true; m.checked = c.checked(); }
    std::string id = c.id;
    Registry* self = const_cast<Registry*>(this);
    m.run = [self, id] { self->run(id); };
    items.push_back(std::move(m));
  }
  return items;
}

void Registry::install(Window& w) {
  std::vector<Shortcut> list;
  for (auto& c : fCmds) {
    if (c.key == Key::Unknown) continue;
    std::string id = c.id;
    list.push_back({c.key, c.mods, [this, id] { run(id); }, c.title, "cmd"});
  }
  w.replaceShortcuts("cmd", std::move(list));  // again after a change: no stale or doubled keys
}

bool Registry::remove(const std::string& id) {
  for (auto it = fCmds.begin(); it != fCmds.end(); ++it)
    if (it->id == id) { fCmds.erase(it); return true; }
  return false;
}

std::vector<std::string> Registry::conflicts() const {
  std::vector<std::string> r;
  for (size_t i = 0; i < fCmds.size(); ++i)
    for (size_t j = i + 1; j < fCmds.size(); ++j)
      if (fCmds[i].key != Key::Unknown && fCmds[i].key == fCmds[j].key && fCmds[i].mods == fCmds[j].mods)
        r.push_back(fCmds[i].id + " / " + fCmds[j].id);
  return r;
}

// ---- palette

namespace {

class Row : public View {
 public:
  Row(std::function<void()> click) : fClick(std::move(click)) {
    row().alignItems(1).gap(10).padding(5, 10);
    fTitle = add<Label>("", 3, Label::Ink);
    fTitle->grow();
    fGroup = add<Label>("", 1, Label::Mut);
    fKey = add<Label>("", 1, Label::Unit);
    fKey->mono();
  }
  void set(const CommandDef& c, bool sel, bool enabled) {
    if (fTitle->text() != c.title) fTitle->setText(c.title);
    if (fGroup->text() != c.group) fGroup->setText(c.group);
    std::string k = Registry::shortcutText(c.key, c.mods);
    if (fKey->text() != k) fKey->setText(k);
    if (fSel != sel || fEn != enabled) { fSel = sel; fEn = enabled; invalidate(); }
    fTitle->setRole(enabled ? Label::Ink : Label::Dis);
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    if (!fSel && !hovered()) return;
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(fSel ? x.th.accentFill : withAlpha(x.th.accentFill, 0.4f));
    c->drawRRect(SkRRect::MakeRectXY(bounds(), x.th.radius, x.th.radius), p);
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Up && e.button == 0 && fClick) { fClick(); return true; }
    return e.kind == PointerEvent::Down;
  }
  std::string describe() const override { return fTitle->text(); }
  std::function<void()> fClick;
  int index = 0;

 private:
  Label *fTitle, *fGroup, *fKey;
  bool fSel = false, fEn = true;
};

class Palette : public Box {
 public:
  static constexpr int kRows = 9;
  Palette(Registry& r, const std::string& init) : Box(Box::Panel2, 8, true), fReg(r) {
    width(520).padding(10).gap(6);
    outset = 14;
    fField = add<TextField>(init, "Type a command…", 500);
    fField->onChange = [this](const std::string&) { fSel = 0; refresh(); };
    fField->onEnter = [this](const std::string&) { runSel(); };
    fList = add<View>();
    for (int i = 0; i < kRows; ++i) {
      Row* row = fList->add<Row>(std::function<void()>{});
      row->index = i;
      row->fClick = [this, i] { fSel = i; runSel(); };
    }
    fEmpty = add<Label>("No command matches", 2, Label::Mut);
    refresh();
  }
  void focusField() { window()->focus(fField); }
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape) { window()->closeLayer(this); return true; }
    if (e.key == Key::Down || (e.key == Key::Tab && !(e.mods & kShift))) { move(1); return true; }
    if (e.key == Key::Up || e.key == Key::Tab) { move(-1); return true; }
    if (e.key == Key::Enter) { runSel(); return true; }
    return false;  // typing goes to the focused field
  }
  const std::vector<Match>& matches() const { return fMatches; }
  int selected() const { return fSel; }
  TextField* field() const { return fField; }

 private:
  void move(int d) {
    int n = (int)std::min<size_t>(fMatches.size(), kRows);
    if (!n) return;
    fSel = (fSel + d + n) % n;
    refresh();
  }
  void refresh() {
    fMatches = fReg.search(fField->value(), kRows);
    for (int i = 0; i < kRows; ++i) {
      Row* r = static_cast<Row*>(fList->children()[i].get());
      bool has = i < (int)fMatches.size();
      r->setHidden(!has);
      if (has) {
        const CommandDef& c = *fMatches[i].cmd;
        r->set(c, i == fSel, !c.enabled || c.enabled());
      }
    }
    fEmpty->setHidden(!fMatches.empty());
    relayout();
  }
  void runSel() {
    if (fSel < 0 || fSel >= (int)fMatches.size()) return;
    std::string id = fMatches[fSel].cmd->id;
    Registry& r = fReg;
    Window* w = window();
    w->closeLayer(this);
    r.run(id);
  }
  Registry& fReg;
  TextField* fField;
  View* fList;
  Label* fEmpty;
  std::vector<Match> fMatches;
  int fSel = 0;
};

}  // namespace

View* openPalette(Window& w, Registry& r, const std::string& initial) {
  auto p = std::make_unique<Palette>(r, initial);
  Palette* pp = p.get();
  View* v = w.openLayer(std::move(p), {0, 0}, true);
  pp->focusField();
  return v;
}

}  // namespace fn::frame
