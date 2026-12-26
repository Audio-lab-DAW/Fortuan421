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
  size_t j = 0, last = 0;  // last = one past the letter found before
  for (char ch : a) {
    if (ch == ' ') continue;
    bool found = false;
    for (; j < b.size(); ++j) {
      if (b[j] == ch) {
        bool start = j == 0 || b[j - 1] == ' ' || b[j - 1] == '.';
        score += 10 + run * 6 + (start ? 12 : 0);
        if (last) score -= (int)std::min<size_t>(j - last, 8);  // letters close together beat letters spread over a sentence
        run = (j > 0 && run >= 0) ? run + 1 : 0;
        last = ++j;
        found = true;
        break;
      }
      run = 0;
    }
    if (!found) return -1;
  }
  return score;
}

bool wordsIn(const std::string& q, const std::string& text) {
  const std::string a = lower(q), b = lower(text);
  for (size_t i = 0; i < a.size();) {
    const size_t e = std::min(a.find(' ', i), a.size());
    if (e > i && b.find(a.substr(i, e - i)) == std::string::npos) return false;
    i = e + 1;
  }
  return true;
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
  fGot = nullptr;
  const CommandDef* c = find(id);
  if (!c || !c->run || (allowed && !allowed(*c)) || (c->enabled && !c->enabled())) return false;
  if (taken && taken(id)) return true;
  auto f = c->run;  // the command may re-register commands
  const std::string ran = id;  // `id` may live in a command that is replaced meanwhile
  if (onRun) onRun(ran, false);
  if (!fWin) f();
  else {
    const std::string by = mark(ran);  // before it runs: it may select something else
    const ui::View* before = fWin->asked;
    fWin->asked = nullptr;
    fMarked = false;
    f();
    // a command that runs another one ("Settings" stands in two menus): the inner name counts, so either of them closes it
    if (!fMarked && fWin->asked && fWin->hasLayer(fWin->asked) && !fWin->isNotice(fWin->asked)) {
      fWin->setBy(fWin->asked, by);
      fMarked = true;
    }
    fGot = fWin->asked;  // nullptr: this command has no window
    if (!fWin->asked) fWin->asked = const_cast<ui::View*>(before);
  }
  if (onRun) onRun(ran, true);
  return true;
}

// The window of a clip, a track or a device is another one when something else is selected: then it opens for that.
std::string Registry::mark(const std::string& id) const {
  for (const char* of : {"clip.", "audio.", "track.", "fx.", "inst.", "auto."})
    if (id.rfind(of, 0) == 0) return id + "|" + (about ? about() : "");
  return id;
}

bool Registry::isOpen(const std::string& id) const {
  if (!fWin) return false;
  const std::string m = mark(id);
  if (fWin->openedBy(m)) return true;
  const auto it = fRuns.find(id);
  return it != fRuns.end() && it->second != m && fWin->openedBy(it->second);
}

bool Registry::tap(const std::string& id) {
  const CommandDef* c = find(id);
  if (!c) return false;
  if (!fWin) return run(id);
  if (c->shut && c->shut()) return true;
  auto close = [&](const std::string& by) {
    View* v = fWin->openedBy(by);
    if (!v) return false;
    const View* f = fWin->focused();
    const bool writing = f && f->typing();
    if (!v->movable && writing) return false;  // a name that is written in its place stays
    if (fWin->repeating) return true;          // a held key does not flicker
    if (v->question && !writing) return true;  // yes or no: it waits for the answer; one that asks for a text closes
    if (fWin->behindOver(v)) return fWin->bringBack(v);  // behind the Mixer: first in front
    return fWin->again(v);
  };
  if (c->acts) return run(id);
  if (!c->checked) {  // one with a tick does its own switching
    if (close(mark(id))) return true;
    if (const auto it = fRuns.find(id); it != fRuns.end() && close(it->second)) return true;
  }
  // The window may be there from somewhere else (a menu of another window, the palette): then the command only brought it
  // forward, or opened it a second time over the first. Both mean that it was asked for again.
  struct Was { View* v; std::string by, name; bool front; };
  std::vector<Was> was;
  for (View* v : fWin->layers()) if (v->movable && !v->question) was.push_back({v, fWin->byOf(v), Window::layerName(v), !fWin->behindOver(v)});
  const std::string ran = id;
  if (!run(ran)) return false;
  View* v = fGot;  // not `asked`: that may be the window of an earlier command
  if (!v || !fWin->hasLayer(v)) return true;
  const std::string by = fWin->byOf(v);
  if (by.empty()) return true;
  if (by != mark(ran)) fRuns[ran] = by;
  const std::string name = Window::layerName(v);
  for (const Was& w : was) {
    if (w.v == v) { if (w.front && w.by.empty()) fWin->again(v); break; }
    if (w.by == by && !name.empty() && w.name == name) {
      if (w.front) { fWin->shut(v); fWin->shut(w.v); }  // (the older one may be gone: it was replaced)
      break;
    }
  }
  return true;
}

bool Registry::runKey(const std::string& id, bool second) {
  const CommandDef* c = find(id);
  if (c && !second && keyMeans && (!allowed || allowed(*c)) && keyMeans(*c)) return true;
  return (c && onKey && (!allowed || allowed(*c)) && onKey(*c)) || tap(id);
}

void Registry::used(const std::string& id) {
  fRecent.erase(std::remove(fRecent.begin(), fRecent.end(), id), fRecent.end());
  fRecent.insert(fRecent.begin(), id);
  if (fRecent.size() > 20) fRecent.pop_back();
}

std::vector<Match> Registry::search(const std::string& q, size_t limit) const {
  std::vector<Match> r;
  for (auto& c : fCmds) {
    if (!c.palette || (allowed && !allowed(c))) continue;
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

std::string keyName(Key key) {
  if (key >= Key::Pad0 && key <= Key::Pad9) return std::string("Keypad ") + char('0' + (int(key) - int(Key::Pad0)));
  if (key >= Key::F13 && key <= Key::F24) return "F" + std::to_string(13 + int(key) - int(Key::F13));
  switch (key) {
    case Key::Iso: return "Key left of Z";
    case Key::F2: return "F2";
    case Key::F3: return "F3";
    case Key::F4: return "F4";
    case Key::F5: return "F5";
    case Key::F7: return "F7";
    case Key::F8: return "F8";
    case Key::Insert: return "Insert";
    case Key::Semicolon: return ";";
    case Key::Quote: return "'";
    case Key::LeftBracket: return "[";
    case Key::RightBracket: return "]";
    case Key::Backslash: return "\\";
    case Key::Grave: return "`";
    case Key::PadEnter: return "Keypad Enter";
    case Key::PadPlus: return "Keypad +";
    case Key::PadMinus: return "Keypad -";
    case Key::PadStar: return "Keypad *";
    case Key::PadSlash: return "Keypad /";
    case Key::PadPeriod: return "Keypad .";
    default: return "";
  }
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
    case Key::Home: k = "Home"; break;
    case Key::End: k = "End"; break;
    case Key::PageUp: k = "PageUp"; break;
    case Key::PageDown: k = "PageDown"; break;
    case Key::F6: k = "F6"; break;
    case Key::F11: k = "F11"; break;
    case Key::F9: k = "F9"; break;
    case Key::F10: k = "F10"; break;
    case Key::F12: k = "F12"; break;
    case Key::Period: k = "."; break;
    case Key::Comma: k = ","; break;
    case Key::Slash: k = "/"; break;
    case Key::F1: k = "F1"; break;
    case Key::Plus: k = "+"; break;
    case Key::Minus: k = "-"; break;
    default: k = keyName(key); if (k.empty()) return "";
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
    else if (isOpen(c.id)) m.check = m.checked = true;
    std::string id = c.id;
    Registry* self = const_cast<Registry*>(this);
    m.run = [self, id] { self->tap(id); };
    items.push_back(std::move(m));
  }
  return items;
}

void Registry::install(Window& w) {
  fWin = &w;
  std::vector<Shortcut> list;
  for (auto& c : fCmds) {
    if (c.key == Key::Unknown || !c.where.empty()) continue;  // an area's own keys: the area asks keyed()
    std::string id = c.id;
    list.push_back({c.key, c.mods, [this, id] { runKey(id); }, c.title, "cmd"});
  }
  for (auto& s : second)
    if (s.where.empty() && free(s)) list.push_back({s.key, s.mods, [this, id = s.id] { runKey(id, true); }, s.id, "cmd"});
  for (auto& q : quiet)
    if (q.where.empty() && !keyed("", q.key, q.mods)) list.push_back({q.key, q.mods, [this, t = q.what] { if (onQuiet) onQuiet(t); }, "", "cmd"});
  w.replaceShortcuts("cmd", std::move(list));  // again after a change: no stale or doubled keys
}

bool Registry::remove(const std::string& id) {
  for (auto it = fCmds.begin(); it != fCmds.end(); ++it)
    if (it->id == id) { fCmds.erase(it); return true; }
  return false;
}

bool Registry::clash(const CommandDef& a, const CommandDef& b) {
  if (a.key == Key::Unknown || a.key != b.key || a.mods != b.mods) return false;
  if (a.where == b.where) return true;
  // the note editor's own keys win while it has the keyboard (C: the metronome, in the note editor the slice tool)
  return (a.where.empty() || b.where.empty()) && a.where != "notes" && b.where != "notes";
}

const CommandDef* Registry::keyed(const std::string& where, Key key, uint32_t mods) const {
  if (key == Key::Unknown) return nullptr;
  mods &= kShift | kAlt | kCtrl | kCmd;
  for (auto& c : fCmds) if (c.key == key && c.mods == mods && c.where == where) return &c;
  for (auto& s : second) if (s.key == key && s.mods == mods && s.where == where && free(s)) return find(s.id);
  return nullptr;
}

const CommandDef* Registry::hit(const std::string& where, const KeyEvent& e) const {
  if (const CommandDef* c = keyed(where, e.pad, e.mods)) return c;
  if (!where.empty())  // a keypad key that works everywhere comes before the same character's key in this area
    if (const CommandDef* c = keyed("", e.pad, e.mods)) return c;
  return keyed(where, e.key, e.mods);
}

bool Registry::press(const std::string& where, const KeyEvent& e) {
  const uint32_t mods = e.mods & (kShift | kAlt | kCtrl | kCmd);
  for (const Key k : {e.pad, e.key}) {  // everything the keypad's own key does comes before the character it types
    if (k == Key::Unknown) continue;
    const CommandDef* c = keyed(where, k, mods);
    if (!c && k == e.pad) c = keyed("", k, mods);
    if (c) return runKey(c->id, c->key != k || c->mods != mods);
    for (auto& q : quiet)
      if (q.key == k && q.mods == mods && (q.where == where || (k == e.pad && q.where.empty())) && !keyed("", k, mods)) {
        if (onQuiet) onQuiet(q.what);
        return true;
      }
  }
  return false;
}

bool Registry::setKey(const std::string& id, Key key, uint32_t mods, const std::string& where) {
  for (auto& c : fCmds)
    if (c.id == id) { c.key = key; c.mods = mods; c.where = where; return true; }
  return false;
}

std::string Registry::keyText(const std::string& id) const {
  const CommandDef* c = find(id);
  if (!c) return "";
  if (c->key == Key::Unknown || !covered || !covered(c->key, c->mods)) return shortcutText(c->key, c->mods);
  for (auto& s : second) if (s.id == id && free(s) && !covered(s.key, s.mods)) return shortcutText(s.key, s.mods);
  return "";
}

bool Registry::free(const SecondKey& s) const {
  if (s.off) return false;
  CommandDef d;
  d.key = s.key; d.mods = s.mods; d.where = s.where;
  return std::none_of(fCmds.begin(), fCmds.end(), [&](const CommandDef& c) { return clash(c, d); });
}

std::string Registry::keysText(const std::string& id) const {
  std::string t = keyText(id);
  for (auto& s : second) {
    if (s.id != id || !free(s) || (covered && covered(s.key, s.mods))) continue;
    if (const std::string k = shortcutText(s.key, s.mods); k != t) t += (t.empty() ? "" : " / ") + k;
  }
  return t;
}

std::vector<Found> Registry::findThings(const std::string& q, size_t limit) const {
  std::vector<Found> r;
  if (q.size() < 2) return r;
  for (auto& f : finders) f(q, r);
  std::stable_sort(r.begin(), r.end(), [](const Found& a, const Found& b) { return a.score > b.score; });
  if (r.size() > limit) r.resize(limit);
  return r;
}

std::vector<std::string> Registry::conflicts() const {
  std::vector<std::string> r;
  for (size_t i = 0; i < fCmds.size(); ++i)
    for (size_t j = i + 1; j < fCmds.size(); ++j)
      if (clash(fCmds[i], fCmds[j]))
        r.push_back(fCmds[i].id + " / " + fCmds[j].id);
  for (auto& s : second) if (!free(s)) r.push_back("second key of " + s.id);
  return r;
}

// ---- palette

namespace {

// one line of the palette: a command, or something that was found
struct Hit {
  std::string title, group, key, id;  // id "" = a found thing
  std::function<void()> run;
  bool enabled = true;
  int score = 0;
  bool whole = false;  // every typed word is in it, not just the letters
};

class Row : public View {
 public:
  Row(std::function<void()> click) : fClick(std::move(click)) {
    cursor = Cursor::Point;
    row().alignItems(1).gap(10).padding(5, 10);
    fTitle = add<Label>("", 3, Label::Ink);
    fTitle->lines(1);
    fTitle->grow().shrink(1);
    fGroup = add<Label>("", 1, Label::Mut);
    fKey = add<Label>("", 1, Label::Unit);
    fKey->mono();
  }
  void set(const Hit& c, bool sel) {
    if (fTitle->text() != c.title) fTitle->setText(c.title);
    if (fGroup->text() != c.group) fGroup->setText(c.group);
    if (fKey->text() != c.key) fKey->setText(c.key);
    if (fSel != sel || fEn != c.enabled) { fSel = sel; fEn = c.enabled; invalidate(); }
    fTitle->setRole(c.enabled ? Label::Ink : Label::Dis);
    fGroup->setRole(sel ? Label::Ink : Label::Mut);  // grey and orange are hard to read on the blue line
    fKey->setRole(sel ? Label::Ink : Label::Unit);
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    if (!fSel && !hovered()) return;
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(fSel ? x.th.accentFill : ui::faceBody(withAlpha(x.th.accentFill, 0.4f)));
    c->drawRRect(SkRRect::MakeRectXY(bounds(), ui::ctlCorner(x.th.radius), ui::ctlCorner(x.th.radius)), p);
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Up && e.button == 0 && fClick) { fClick(); return true; }
    return e.kind == PointerEvent::Down;
  }
  std::string describe() const override { return fTitle->text(); }
  std::function<void()> fClick;

 private:
  Label *fTitle, *fGroup, *fKey;
  bool fSel = false, fEn = true;
};

// The list shows kRows lines of all the results; wheel, arrows, Page Up / Down move through them. Only the lines on
// screen are views, so a long result costs the same as a short one.
class Palette : public Box {
 public:
  static constexpr int kRows = 12;
  Palette(Registry& r, const std::string& init) : Box(Box::Panel2, 8, true), fReg(r) {
    width(560).padding(10).gap(6);
    outset = 14;
    fField = add<TextField>(init, "Type a command, track, clip, section, device, sample or setting…", 540);
    fField->onChange = [this](const std::string&) { fSel = fTop = 0; search(); };
    fField->onEnter = [this](const std::string&) { runSel(); };
    fList = add<View>();
    for (int i = 0; i < kRows; ++i) {
      Row* row = fList->add<Row>(std::function<void()>{});
      row->fClick = [this, i] { fSel = fTop + i; runSel(); };
    }
    fEmpty = add<Label>("Nothing matches", 2, Label::Mut);
    fCount = add<Label>("", 1, Label::Mut);
    search();
  }
  void focusField() { window()->focus(fField); }
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape) { window()->closeLayer(this); return true; }
    if (e.key == Key::K && (e.mods & kPrimary) && fReg.ask) {  // the palette's key again: the Assistant, with what was typed
      Registry& r = fReg;
      const std::string q = fField->value();
      window()->closeLayer(this);
      r.ask(q, false);
      return true;
    }
    if (e.key == Key::Slash && (e.mods & kShift) && fField->value().empty()) {  // ? : the key sheet
      Registry& r = fReg;
      window()->closeLayer(this);
      r.run("help.keySheet");
      return true;
    }
    if (e.key == Key::Down || (e.key == Key::Tab && !(e.mods & kShift))) { move(1, true); return true; }
    if (e.key == Key::Up || e.key == Key::Tab) { move(-1, true); return true; }
    if (e.key == Key::PageDown) { move(kRows - 1, false); return true; }
    if (e.key == Key::PageUp) { move(1 - kRows, false); return true; }
    if (e.key == Key::Enter) { runSel(); return true; }
    return false;  // typing goes to the focused field
  }
  bool scroll(const ScrollEvent& e, SkPoint) override {
    fWheel += e.dy;
    const int n = (int)(fWheel / 24);
    if (!n) return true;
    fWheel -= n * 24;
    const int top = std::clamp(fTop - n, 0, std::max(0, (int)fHits.size() - kRows));
    if (top != fTop) { fTop = top; show(); }
    return true;
  }
  void paintOver(SkCanvas* c, const Ctx& x) override {
    const int n = (int)fHits.size();
    if (n <= kRows) return;
    const SkRect l = fList->frame();
    const float h = std::max(24.f, l.height() * kRows / n), y = l.top() + (l.height() - h) * fTop / (n - kRows);
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(withAlpha(x.th.lab, 0.5f));
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(l.right() + 3, y, 4, h), ui::markCorner(2), ui::markCorner(2)), p);
  }
  std::string describe() const override { return "palette"; }

 private:
  void move(int d, bool wrap) {
    const int n = (int)fHits.size();
    if (!n) return;
    fSel = wrap ? (fSel + d + n) % n : std::clamp(fSel + d, 0, n - 1);
    fTop = std::clamp(fTop, fSel - kRows + 1, fSel);
    show();
  }
  void search() {
    fHits.clear();
    const std::string& q = fField->value();
    for (const Match& m : fReg.search(q, 2000)) {
      const CommandDef& c = *m.cmd;
      fHits.push_back({c.title, c.group, Registry::shortcutText(c.key, c.mods), c.id, nullptr, !c.enabled || c.enabled(), m.score,
                       wordsIn(q, c.group + " " + c.title + " " + c.keywords)});
    }
    auto found = fReg.findThings(q);
    if (!found.empty()) {
      for (Found& f : found) {
        const bool whole = wordsIn(q, f.kind + " " + f.title);
        fHits.push_back({std::move(f.title), std::move(f.kind), "", "", std::move(f.run), true, f.score, whole});
      }
      std::stable_sort(fHits.begin(), fHits.end(), [](const Hit& a, const Hit& b) { return a.score > b.score; });
    }
    // scattered letters ("nxt thm") only count when nothing holds the typed words
    if (!q.empty() && std::any_of(fHits.begin(), fHits.end(), [](const Hit& h) { return h.whole; }))
      fHits.erase(std::remove_if(fHits.begin(), fHits.end(), [](const Hit& h) { return !h.whole; }), fHits.end());
    if (!q.empty() && fReg.ask)
      fHits.push_back({"Ask the Assistant: “" + q + "”", "Assistant", "", "", [ask = fReg.ask, q] { ask(q, true); }, true, 0, true});
    show();
  }
  void show() {
    const int n = (int)fHits.size();
    for (int i = 0; i < kRows; ++i) {
      Row* r = static_cast<Row*>(fList->children()[i].get());
      const int k = fTop + i;
      r->setHidden(k >= n);
      if (k < n) r->set(fHits[k], k == fSel);
    }
    fEmpty->setHidden(n > 0);
    fCount->setHidden(n <= kRows);
    if (n > kRows) fCount->setText(std::to_string(fTop + 1) + " to " + std::to_string(fTop + kRows) + " of " + std::to_string(n));
    relayout();
    invalidate();
  }
  void runSel() {
    if (fSel < 0 || fSel >= (int)fHits.size()) return;
    Hit h = fHits[fSel];
    Registry& r = fReg;
    Window* w = window();
    w->closeLayer(this);
    if (h.id.empty()) { if (h.run) h.run(); }
    else { r.used(h.id); r.run(h.id); }
  }
  Registry& fReg;
  TextField* fField;
  View* fList;
  Label *fEmpty, *fCount;
  std::vector<Hit> fHits;
  int fSel = 0, fTop = 0;
  float fWheel = 0;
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
