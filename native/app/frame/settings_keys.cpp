#include "frame/settings_keys.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <utility>

#include "core/safe_text.h"
#include "frame/keyboard_pic.h"
#include "frame/settings_look.h"
#include "frame/settings_mouse.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "mixer/mixer_look.h"
#include "yoga/Yoga.h"

namespace fn::frame {
using namespace ui;

namespace {
constexpr float kLineH = 30, kBackX = 6, kNameX = 26, kKeysX = 322;  // the keys stand right behind the names, not at the far edge
constexpr float kCapH = 18, kCapGap = 3, kTextSize = 12;
constexpr uint32_t kHeld = kCtrl | kCmd | kShift | kAlt;

std::string lower(std::string s) {
  for (char& c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}
// the chapters in the order of the page, with the colour of the Settings tab of the same kind and the registry's groups in
// each; a group nobody lists comes under "More"
struct Chapter { const char *name, *tab; std::vector<const char*> groups; };
const std::vector<Chapter>& chapters() {
  static const std::vector<Chapter> v = {
      {"Play and record", "midi", {"Transport"}},
      {"Edit", "arrange", {"Edit", "Arrange"}},
      {"Clips and tracks", "mixer", {"Clip", "Clips", "Tracks", "Insert"}},
      {"Note editor", "chords", {"Notes"}},
      {"Devices and sound", "layout", {"Devices", "Sound", "Audio"}},
      {"Mixer", "audio", {"Mixer", "Mix"}},
      {"View", "look", {"View"}},
      {"File", "project", {"File"}},
      {"Help", "general", {"Help"}},
      {"Your macros", "performance", {"Macro"}},
      {"More", "developer", {}},
  };
  return v;
}
// how a key is written in words, so "cmd e", "ctrl+e" and "option" find the signs of the Mac too
std::string spelled(Key k, uint32_t m) {
  if (k == Key::Unknown) return {};
  std::string s;
  if (m & kPrimary) s += "cmd command ctrl control ";
#if defined(__APPLE__)
  if (m & kCtrl) s += "ctrl control ";
#endif
  if (m & kAlt) s += "alt option ";
  if (m & kShift) s += "shift ";
  return s;
}
// a title as it fits on a key of the picture: without what is in brackets, the other half of a pair, and small words
std::string onKeycap(std::string t) {
  for (const char* end : {" (", ": ", " / ", " on or off", "…", ", "})
    if (const size_t at = t.find(end); at != std::string::npos && at > 2) t.resize(at);
  for (const std::string w : {" on", " the", " selected", " a", " of", " to"}) {
    if (t.size() > w.size() && t.compare(t.size() - w.size(), w.size(), w) == 0) t.resize(t.size() - w.size());
    for (size_t at; (at = t.find(w + " ")) != std::string::npos && at;) t.erase(at, w.size());
  }
  return t;
}
const Chapter& chapterOf(const CommandDef& c) {
  for (auto& ch : chapters())
    for (const char* g : ch.groups) if (c.group == g) return ch;
  return chapters().back();
}
bool changedKey(const Registry& r, const std::string& id) { return r.keyChanged && r.keyChanged(id); }
bool clashes(const Registry& r, const CommandDef& c, std::string* with = nullptr) {
  for (auto& o : r.all())
    if (&o != &c && Registry::clash(o, c)) {
      if (with) *with = o.title;
      return true;
    }
  return false;
}
std::string placeOf(const CommandDef& c) {
  return c.where == "notes" ? "in the note editor" : c.where == "arrange" ? "in the arrangement" : "";
}

// ---- one command: its name, its keys as keycaps, what else there is to say
class KeyLine : public View {
 public:
  KeyLine(KeyList& l, const CommandDef& c) : fL(l), fId(c.id), fTitle(c.title), fPlace(c.group == "Notes" ? "" : placeOf(c)) {
    height(kLineH);
    clips = true;
    if (c.key != Key::Unknown) fKeys.push_back(keyCaps(c.key, c.mods));
    for (auto& s : l.reg().second)
      if (s.id == c.id && !s.off && l.reg().keyed(s.where, s.key, s.mods) == &c) fKeys.push_back(keyCaps(s.key, s.mods));
    fText = l.reg().keysText(c.id);
    fChanged = changedKey(l.reg(), c.id);
    if (clashes(l.reg(), c, &fWith)) fPlace = "also on “" + fWith + "”";
  }
  std::string describe() const override { return fL.waits() == fId ? "Press the new keys for " + fTitle : fTitle + ": " + (fText.empty() ? "no key" : fText); }
  bool canFocus() const override { return true; }
  void hoverChanged() override { invalidate(); tell(hovered()); }
  void keysChanged(SkPoint, uint32_t m) override {
    fDown = m & kHeld;
    if (waiting()) invalidate();
  }
  Cursor cursorAt(SkPoint p, uint32_t) const override { return part(p) == Nothing ? Cursor::Arrow : Cursor::Point; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& t = x.th;
    const SkRect b = bounds();
    const float mid = b.centerY(), base = mid + 4.2f;
    auto fill = [](SkColor col) { SkPaint p; p.setAntiAlias(true); p.setColor(col); return p; };
    if (hovered() || waiting()) c->drawRect(b, fill(withAlpha(t.ink, 0.05f)));
    if (fChanged) drawBack(c, kBackX + 7, mid, t.accent);
    lookText(c, x, fTitle, kNameX, base, kTextSize, fKeys.empty() ? t.lab : t.ink, kKeysX - kNameX - 12, false, false);
    float at = kKeysX;
    if (waiting()) {
      std::string say = "Press the new keys. Esc: leave it";
      if (fDown) { say.clear(); for (auto& s : keyCaps(Key::Unknown, fDown)) say += s + " "; say += "…"; }
      const float w = textW(x.text, say) + 18;
      const SkRRect r = SkRRect::MakeRectXY(SkRect::MakeXYWH(at, mid - 10, w, 20), ctlCorner(4), ctlCorner(4));
      c->drawRRect(r, fill(t.accentFill));
      lookText(c, x, say, at + 9, base, kTextSize, t.onAccent, w - 12, false, true);
      return;
    }
    if (fKeys.empty()) {
      lookText(c, x, hovered() ? "Click to give it a key" : "no key", at, base, 11, t.mut, 200, false, false);
      at += hovered() ? 128 : 48;
    }
    for (size_t i = 0; i < fKeys.size(); ++i) {
      if (i) {
        lookText(c, x, "or", at + 4, base, 11, t.mut, 20, false, false);
        at += 22;
      }
      for (auto& cap : fKeys[i]) {
        const float w = capW(x.text, cap);
        const SkRect r = SkRect::MakeXYWH(at, mid - kCapH / 2, w, kCapH);
        const float rad = ctlCorner(4);
        c->drawRRect(SkRRect::MakeRectXY(r.makeOffset(0, 1), rad, rad), fill(withAlpha(SK_ColorBLACK, t.light ? 0.16f : 0.4f)));
        c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), fill(mix(t.ink, t.panel2, t.light ? 0.04f : 0.14f)));
        SkPaint line = fill(!fWith.empty() ? t.rec : withAlpha(t.ink, 0.22f));
        line.setStyle(SkPaint::kStroke_Style);
        line.setStrokeWidth(1);
        c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), rad, rad), line);
        lookText(c, x, cap, r.centerX(), base - 0.2f, 11.5f, i ? t.lab : t.ink, w - 4, true, i == 0);
        at += w + kCapGap;
      }
    }
    fAfter = at + 5;
    if (hovered() && !fKeys.empty()) {  // the ✕ that takes the key away, right behind it
      SkPaint q = fill(fOver == Off ? t.ink : t.mut);
      q.setStyle(SkPaint::kStroke_Style);
      q.setStrokeWidth(1.5f);
      q.setStrokeCap(SkPaint::kRound_Cap);
      const float cx = fAfter + 7;
      c->drawLine(cx - 3.2f, mid - 3.2f, cx + 3.2f, mid + 3.2f, q);
      c->drawLine(cx - 3.2f, mid + 3.2f, cx + 3.2f, mid - 3.2f, q);
    }
    if (!fPlace.empty()) lookText(c, x, fPlace, fAfter + 22, base, 11, fWith.empty() ? t.mut : t.rec, std::max(10.f, b.width() - fAfter - 30), false, false);
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Move) {
      if (const Part q = part(p); q != fOver) { fOver = q; invalidate(); }
      return false;
    }
    if (e.kind == PointerEvent::Down) { fPress = part(p); return e.button <= 1; }
    if (e.kind != PointerEvent::Up || !bounds().contains(p.x(), p.y())) return e.kind == PointerEvent::Up;
    const SkRect w = winRect();
    if (e.button == 1) menu({w.left() + p.x(), w.top() + p.y()});
    else if (part(p) == fPress) act(fPress);
    return true;
  }
  bool key(const KeyEvent& e) override {
    if (waiting() || (e.key != Key::Enter && e.key != Key::Delete && e.key != Key::Backspace)) return false;
    act(e.key == Key::Enter ? Change : Off);
    return true;
  }

 private:
  enum Part { Nothing, Change, Back, Off };
  bool waiting() const { return fL.waits() == fId; }
  Part part(SkPoint p) const {
    if (!fL.reg().ownKey) return Nothing;
    if (fChanged && p.x() < kNameX - 2) return Back;
    if (!fKeys.empty() && fAfter > 0 && p.x() >= fAfter && p.x() < fAfter + 15) return Off;
    return Change;
  }
  void act(Part q) {
    KeyList* l = &fL;
    const std::string id = fId;
    if (q == Change) l->later([l, id] { l->waitFor(l->waits() == id ? "" : id); });
    if (q == Back) l->later([l, id] { l->reg().resetKey(id); l->again(); });
    if (q == Off && !fKeys.empty()) l->later([l, id] { l->reg().ownKey(id, Key::Unknown, 0); l->again(); });
  }
  void menu(SkPoint at) {
    auto item = [this](const char* label, Part q, bool off) {
      ui::MenuItem m;
      m.label = label;
      m.disabled = off || !fL.reg().ownKey;
      m.run = [this, q] { act(q); };
      return m;
    };
    openMenu(*window(), {item(fKeys.empty() ? "Give it a key…" : "Change the key…", Change, false), item("Take the key away", Off, fKeys.empty()), item("Put back to the default", Back, !fChanged)}, at);
  }
  void tell(bool in) {
    if (!fL.say()) return;
    if (!in) { fL.say()("", "", ""); return; }
    std::string t = fKeys.empty() ? "Click, then press the keys it should have." : "Click, then press the new keys. ✕ takes the key away.";
    const CommandDef* c = fL.reg().find(fId);
    if (c && !placeOf(*c).empty()) t += " Works " + placeOf(*c) + ".";
    if (!fWith.empty()) t = "Two commands share this key: also “" + fWith + "”. Click, then press another one.";
    fL.say()(fTitle, fChanged ? "Your own key · ↺ back to the default" : fText.empty() ? "No key" : fText, t);
  }
  static SkFont capFont(const TextKit& k) {
    SkFont f = k.ui();
    f.setSize(11.5f);
    f.setEmbolden(true);
    return f;
  }
  static float textW(const TextKit& k, const std::string& s) { return utf8::width(capFont(k), s); }
  static float capW(const TextKit& k, const std::string& s) { return std::max(kCapH + 2, std::ceil(textW(k, s)) + 11); }
  static void drawBack(SkCanvas* c, float cx, float cy, SkColor col) {  // the ↺ of the other pages
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(col);
    p.setStyle(SkPaint::kStroke_Style);
    p.setStrokeWidth(1.4f);
    p.setStrokeCap(SkPaint::kRound_Cap);
    p.setStrokeJoin(SkPaint::kRound_Join);
    const float q = 3.6f;
    SkPathBuilder b;
    b.addArc(SkRect::MakeLTRB(cx - q, cy - q, cx + q, cy + q), -50, 290);
    b.moveTo(cx - q - 2.6f, cy - 0.2f).lineTo(cx - q, cy - 2.6f).lineTo(cx - q + 2.4f, cy - 0.4f);
    c->drawPath(b.detach(), p);
  }
  KeyList& fL;
  std::string fId, fTitle, fText, fPlace, fWith;
  std::vector<std::vector<std::string>> fKeys;
  bool fChanged = false;
  uint32_t fDown = 0;
  float fAfter = 0;
  Part fPress = Nothing, fOver = Nothing;
};

// the title of a chapter, and its lines with one hair-thin line between any two of them (the look of every group of Settings)
class ChapterHead : public View {
 public:
  explicit ChapterHead(std::string title) {
    padding(0, 4);
    YGNodeStyleSetPadding(node(), YGEdgeLeft, 6);
    YGNodeStyleSetPadding(node(), YGEdgeBottom, 5);
    add<Label>(std::move(title), 2, Label::Ink, 600);
  }
};
class LineBox : public View {
 public:
  void paintOver(SkCanvas* c, const Ctx& x) override {
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(withAlpha(x.th.ink, 0.055f));
    bool first = true;
    for (auto& k : children())
      if (!std::exchange(first, false)) c->drawRect(SkRect::MakeXYWH(kNameX, k->frame().top() - 0.5f, bounds().width() - kNameX - 6, 1), p);
  }
  bool hitSelf(SkPoint) const override { return false; }
};

// a key of another DAW that does nothing here: a search for it finds an answer
class QuietLine : public View {
 public:
  QuietLine(std::string what, std::string keys) : fWhat(std::move(what)), fKeys(std::move(keys)) { height(kLineH); }
  std::string describe() const override { return fWhat + ": " + fKeys + ", not in Fortuan"; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const float base = bounds().centerY() + 4.2f;
    lookText(c, x, fWhat, kNameX, base, kTextSize, x.th.mut, kKeysX - kNameX - 12, false, false);
    lookText(c, x, fKeys, kKeysX, base, kTextSize, x.th.mut, 200, false, false);
  }

 private:
  std::string fWhat, fKeys;
};
}  // namespace

KeySource& settingsKeys() { static KeySource s; return s; }

std::vector<std::string> keyCaps(Key key, uint32_t mods) {
  std::vector<std::string> v;
#if defined(__APPLE__)
  if (mods & kCtrl) v.push_back("⌃");
  if (mods & kAlt) v.push_back("⌥");
  if (mods & kShift) v.push_back("⇧");
  if (mods & kCmd) v.push_back("⌘");
#else
  if (mods & kCtrl) v.push_back("Ctrl");
  if (mods & kAlt) v.push_back("Alt");
  if (mods & kShift) v.push_back("Shift");
  if (mods & kCmd) v.push_back("Win");
#endif
  if (key != Key::Unknown) v.push_back(Registry::shortcutText(key, 0));
  return v;
}

std::string keyChapter(const CommandDef& c) {
  return chapterOf(c).name;
}

std::vector<KeyRow> keyRows(const Registry& r, const std::string& query) {
  const std::string q = lower(query);
  std::vector<KeyRow> out;
  for (auto& g : r.groups())
    for (const bool keyed : {true, false})  // in a group the commands with a key come first
      for (auto& c : r.all()) {
        if (c.group != g || c.title.empty() || (c.key != Key::Unknown) != keyed) continue;
        if (!keyed && q.empty() && !changedKey(r, c.id)) continue;  // a search also finds commands without a key
        KeyRow k{c.group, c.title, r.keysText(c.id), c.id, clashes(r, c)};
        if (!q.empty() && !wordsIn(q, k.title + " " + k.group + " " + keyChapter(c) + " " + k.keys + " " + spelled(c.key, c.mods) + " " + c.keywords)) continue;
        out.push_back(std::move(k));
      }
  return out;
}

// ---------------------------------------------------------------- the list

KeyList::KeyList(Registry& r, KeySay say, std::string hits) : fReg(r), fSay(std::move(say)), fHits(std::move(hits)) {
  gap(8);
  if (fHits.empty()) {
    View* tools = add<View>();
    tools->row().wrap().alignItems(1).gap(8);
    fSearch = tools->add<TextField>("", "Find a command or a key", 170.f);
    fSearch->onChange = [this](const std::string& s) { fWords = s; again(); };
    fPress = tools->add<Button>("Press a key", [this] { later([this] { if (fKey != Key::Unknown) findKey(Key::Unknown, 0); else listen(!fListen); }); });
    fPress->tip = "Press any keys and see what they do";
    fPress->quiet = true;
    fChapters = tools->add<Button>("", [this] { chapterMenu(); })->drop();
    fChapters->tip = "Only one kind of command";
    fChapters->quiet = true;
    auto* show = tools->add<SegRow>(std::vector<std::pair<std::string, std::string>>{{"keys", "With a key"}, {"own", "Yours"}, {"all", "All"}}, "Show",
                                    [this](const std::string& v) { fShow = v; again(); });
    show->quiet = true;
    fShows = show;
    View* end = tools->add<View>();
    end->row().alignItems(1).gap(8);
    fSearch->quiet = true;
    fCount = end->add<Label>("", 1, Label::Mut);
    fReset = end->add<Button>("Reset all…", [this] {
      openDialog(*window(), "Put every shortcut back?", "All keys you set yourself go. Your macros and settings stay.", {"Cancel", "Reset all keys"},
                 [this](int i) { if (i == 1 && View::alive(this)) { fReg.resetKey(""); again(); } });
    });
  }
  if (fReset) fReset->quiet = true;
  fLines = add<View>();
  fLines->gap(0);
  if (fHits.empty()) fReg.keysChanged = [this] { again(); };
  fill();
}

KeyList::~KeyList() {
  if (fHits.empty()) fReg.keysChanged = nullptr;
  if (window() && (fListen || !fWaits.empty())) window()->keyCapture = false;
}

void KeyList::later(std::function<void()> f) {
  fLater.push_back(std::move(f));
  if (window()) wakeAt(window()->now());
}
void KeyList::wake(double) {
  auto q = std::move(fLater);
  fLater.clear();
  for (auto& f : q) f();
}

void KeyList::ends() {
  fListen = false;
  fWaits.clear();
  if (window()) window()->keyCapture = false;
}
void KeyList::waitFor(const std::string& id) {
  ends();
  fWaits = id;
  if (!id.empty()) { window()->keyCapture = true; window()->focus(this); }
  fLines->invalidate();
  if (fPress) fill();
}
void KeyList::listen(bool on) {
  ends();
  fListen = on;
  if (on) { window()->keyCapture = true; window()->focus(this); }
  fill();
}
void KeyList::focusChanged() {  // a click into something else: it no longer waits
  if (focused() || (!fListen && fWaits.empty())) return;
  ends();
  again();
}
void KeyList::find(const std::string& words) {
  if (fSearch) fSearch->setValue(words);
  fWords = words;
  fill();
}
void KeyList::findKey(Key key, uint32_t mods, bool any) {
  fKey = key;
  fMods = mods;
  fAnyMods = any;
  fill();
}

bool KeyList::key(const KeyEvent& e) {
  if (!fListen && fWaits.empty()) return false;
  if (e.key == Key::Unknown || e.repeat) return true;
  const Key k = e.pad != Key::Unknown ? e.pad : e.key;
  const uint32_t m = e.mods & kHeld;
  const std::string id = fWaits;
  const bool look = fListen;
  ends();
  if (look) {
    if (e.key == Key::Escape && !m) fill();
    else findKey(k, m);
    return true;
  }
  if (e.key != Key::Escape) {
    const std::string say = fReg.ownKey(id, k, m);
    if (!say.empty()) window()->notify(say, 0);
  }
  fill();
  return true;
}

void KeyList::chapterMenu() {
  std::vector<ui::MenuItem> items;
  auto add = [&](const std::string& id, const std::string& name) {
    ui::MenuItem m;
    m.label = name;
    m.check = true;
    m.checked = fChapter == id;
    m.run = [this, id] { fChapter = id; again(); };
    items.push_back(std::move(m));
  };
  add("", "Every kind");
  for (auto& ch : chapters())
    if (std::any_of(fReg.all().begin(), fReg.all().end(), [&](const CommandDef& c) { return !c.title.empty() && keyChapter(c) == ch.name; })) add(ch.name, ch.name);
  const SkRect r = fChapters->winRect();
  openMenu(*window(), std::move(items), {r.left(), r.bottom() + 2}, fChapters);
}

void KeyList::fill() {
  const std::string words = lower(fHits.empty() ? fWords : fHits);
  const bool byKey = fKey != Key::Unknown;
  fLines->clearChildren();
  fShown = 0;
  auto onKey = [&](const CommandDef& c) {
    if (c.key == fKey && (fAnyMods || c.mods == fMods)) return true;
    return std::any_of(fReg.second.begin(), fReg.second.end(), [&](const SecondKey& s) { return s.id == c.id && s.key == fKey && (fAnyMods || s.mods == fMods) && fReg.keyed(s.where, s.key, s.mods) == &c; });
  };
  auto wanted = [&](const CommandDef& c) {
    if (c.title.empty()) return false;
    if (byKey) return onKey(c);
    const bool keyed = c.key != Key::Unknown, own = changedKey(fReg, c.id);
    if (!fHits.empty() && !keyed) return false;
    if (fHits.empty() && fShow == "own" && !own) return false;
    if (fHits.empty() && fShow == "keys" && !keyed && !own && words.empty()) return false;  // words also find what has no key yet
    if (!fChapter.empty() && keyChapter(c) != fChapter) return false;
    return words.empty() || wordsIn(words, c.title + " " + c.group + " " + keyChapter(c) + " " + fReg.keysText(c.id) + " " + spelled(c.key, c.mods) + " " + c.keywords);
  };
  View* box = nullptr;
  int most = fHits.empty() ? 100000 : 12;  // the search of Settings shows the first few, the page has them all
  for (auto& ch : chapters()) {
    bool head = !fHits.empty();
    if (head && !box) box = fLines->add<LineBox>();
    for (const bool keyed : {true, false})
      for (auto& c : fReg.all()) {
        if ((c.key != Key::Unknown) != keyed || keyChapter(c) != ch.name || !wanted(c) || most <= 0) continue;
        if (!head) {
          if (fShown) fLines->add<View>()->height(14);
          fLines->add<ChapterHead>(ch.name);
          head = true;
          box = fLines->add<LineBox>();
        }
        box->add<KeyLine>(*this, c);
        ++fShown;
        --most;
      }
  }
  // what a key does in the DAW whose shortcuts are on, and not here
  if (fHits.empty() && fShow != "own" && fChapter.empty()) {
    bool head = false;
    const std::string set = fReg.keySet ? fReg.keySet() : "";
    std::string name;
    for (auto& s : fReg.keySets) if (s.first == set) name = s.second;
    for (auto& q : fReg.quiet) {
      if (fReg.keyed(q.where, q.key, q.mods) || (byKey && (q.key != fKey || (!fAnyMods && q.mods != fMods)))) continue;  // an own key took it
      const std::string keys = Registry::shortcutText(q.key, q.mods);
      if (!byKey && !words.empty() && !wordsIn(words, q.what + " " + keys + " " + spelled(q.key, q.mods))) continue;
      if (!head) {
        if (fShown) fLines->add<View>()->height(14);
        fLines->add<ChapterHead>("In " + name + ", not in Fortuan");
        box = fLines->add<LineBox>();
        head = true;
      }
      box->add<QuietLine>(q.what, keys);
    }
  }
  if (fHits.empty()) {
    const std::string at = byKey ? Registry::shortcutText(fKey, fAnyMods ? 0 : fMods) : "";
    if (!fShown)
      fLines->add<Label>(byKey ? "Nothing is on " + at + ". It is free" : fShow == "own" && words.empty() ? "You have not changed a key yet. Click a key in the list, then press the new one" : "No command matches “" + fWords + "”", 2, Label::Mut)->lines(3);
    fPress->setText(fListen ? "Press any keys…" : byKey ? at + "  ✕" : "Press a key");
    fPress->setOn(fListen || byKey);
    fChapters->setText((fChapter.empty() ? std::string("Every kind") : fChapter) + "  ▾");
    static_cast<SegRow*>(fShows)->setValue(fShow);
    int bad = 0;
    for (auto& c : fReg.all()) bad += !c.title.empty() && clashes(fReg, c);
    fCount->setText(std::to_string(fShown) + " shown" + (bad ? " · " + std::to_string(bad) + " share a key" : ""));
    fReset->setHidden(!changedKey(fReg, ""));
  }
  if (fSay) fSay("", "", "");
  relayout();
  if (onFill) onFill();
}

KeyList* addKeyHits(View* page, const std::string& query, KeySay say) {
  Registry* r = settingsKeys().cmds;
  std::string q = query;
  while (!q.empty() && q.back() == ' ') q.pop_back();
  if (!r || q.size() < 2) return nullptr;
  const auto rows = keyRows(*r, q);
  if (std::none_of(rows.begin(), rows.end(), [](const KeyRow& k) { return !k.keys.empty(); })) return nullptr;
  addSectionHead(page, "keys", "Shortcuts › Keys");
  return page->add<KeyList>(*r, std::move(say), q);
}

// ---------------------------------------------------------------- the page

namespace {
// shortcuts while the keyboard piano plays: off, and said in a few plain words for who wants them (Ilja, 26 Dec 2026)
void addPianoKeys(View* page, Prefs& p, const std::function<View*(View*, const SettingRow&)>& addRow) {
  View* q = addStripSection(page, "keys", "Advanced: shortcuts while you play", {}, p, addRow);
  View* t = q->add<View>();
  t->padding(6);
  t->add<Label>("With the keyboard piano on, letters, numbers and signs only play notes. Space, Enter and " + std::string(kPrimary == kCmd ? "Cmd" : "Ctrl") +
                " shortcuts still work. Want more shortcuts while you play? Choose how:", 2, Label::Lab);
  addStripSection(q, "keys", "", {"keyboard.shiftKeys", "keyboard.keepKeys"}, p, addRow);
}

// the user's keyboard with what is on it: hold or click Shift, Ctrl and so on to see the other keys; a click on a key shows
// in the list everything that is on it, a right-click changes it
class KeysPage : public View {
 public:
  KeysPage(Registry& r, Host* host, Prefs& p, const std::function<View*(View*, const SettingRow&)>& addRow, KeySay say) : fReg(r), fHost(host), fP(p) {
    gap(12);
    if (host) {
      fPic = add<KeyboardPic>(keyboardInUse(*host, p));
      fPic->mark = [this](Key k, uint32_t m) { return markOf(k, m); };
      fPic->onKey = [this](Key k, uint32_t m, SkRect) {
        if (!fList->waits().empty() || fList->listens()) {  // clicked instead of pressed
          KeyEvent e;
          e.key = k;
          e.mods = m;
          fList->key(e);
          fPic->setMods(0);
        } else if (fList->onlyKey() == k) fList->findKey(Key::Unknown, 0);
        else fList->findKey(k, 0, true);
      };
      fPic->onKeyMenu = [this](Key k, uint32_t m, SkRect cap) { menu(k, m, cap); };
    }
    addStripSection(this, "keys", "", {"keys.set", "keys.layout", "view.commandsTab"}, p, addRow);
    addPianoKeys(this, p, addRow);
    fList = add<KeyList>(r, std::move(say));
    fList->onFill = [this] {
      if (!fPic) return;
      fPic->setSelected(fList->onlyKey());
      fPic->invalidate();
    };
    fObs = p.observe([this](const std::string& id) { if (id == "keys.layout" && fPic) fPic->setKeyboard(keyboardInUse(*fHost, fP)); });
  }
  ~KeysPage() override { fP.unobserve(fObs); }
  std::string describe() const override { return "Shortcuts page"; }
  KeyList* list() const { return fList; }

 private:
  std::vector<const CommandDef*> on(Key k, uint32_t m) const {
    std::vector<const CommandDef*> v;
    for (const char* where : {"", "arrange", "notes"})
      if (const CommandDef* c = fReg.keyed(where, k, m); c && !c->title.empty() && std::find(v.begin(), v.end(), c) == v.end()) v.push_back(c);
    return v;
  }
  KeyMark markOf(Key k, uint32_t m) const {
    KeyMark q;
    const auto v = on(k, m);
    if (const ui::ArrangeScreen* A = m ? nullptr : mouseToolsOf(); A && A->holdOn(k)) {  // a mouse tool that is held comes first (Mouse tools, the page beside this one)
      const auto t = A->moreTools()[(size_t)A->holdAt(k)].tool;
      q.icon = [t](SkCanvas* c, const SkRect& r, SkColor col) { ui::drawToolIcon(c, t, r, col); };
      q.color = window()->theme().accent;
      q.tip = ui::triggerName(ui::holdOf(k)) + ": " + ui::toolInfo(t).name + " while it is held, from Mouse tools" + (v.empty() ? "" : ". " + v[0]->title + " waits until the tool is off it");
      return q;
    }
    if (v.empty()) return q;
    q.text = onKeycap(v[0]->title);
    q.color = tabColor(chapterOf(*v[0]).tab, window()->theme());
    q.tip = Registry::shortcutText(k, m) + ": " + v[0]->title;
    for (size_t i = 1; i < v.size(); ++i) q.tip += ". " + std::string(v[i]->where == "notes" ? "In the note editor: " : "In the arrangement: ") + v[i]->title;
    return q;
  }
  void menu(Key k, uint32_t m, SkRect cap) {
    std::vector<ui::MenuItem> items;
    for (const CommandDef* c : on(k, m)) {
      ui::MenuItem a, b;
      a.label = "Change the key of “" + c->title + "”…";
      a.disabled = b.disabled = !fReg.ownKey;
      a.run = [this, id = c->id, k] { fList->later([this, id, k] { fList->findKey(k, 0, true); fList->waitFor(id); }); };
      b.label = "Take the key away from “" + c->title + "”";
      b.run = [this, id = c->id] { fList->later([this, id] { fReg.ownKey(id, Key::Unknown, 0); fList->again(); }); };
      items.push_back(std::move(a));
      items.push_back(std::move(b));
    }
    if (items.empty()) {
      ui::MenuItem f;
      f.label = "Nothing is on " + Registry::shortcutText(k, m) + ". It is free";
      f.disabled = true;
      items.push_back(std::move(f));
    }
    openMenu(*window(), std::move(items), {cap.left(), cap.bottom() + 2}, this);
  }
  Registry& fReg;
  Host* fHost;
  Prefs& fP;
  KeyboardPic* fPic = nullptr;
  KeyList* fList = nullptr;
  int fObs = 0;
};
}  // namespace

KeyList* addKeysPage(View* page, Prefs& p, const std::function<View*(View*, const SettingRow&)>& addRow, KeySay say) {
  const KeySource s = settingsKeys();
  if (!s.cmds) {  // a test that opens Settings without the app: only the rows
    addStripSection(page, "keys", "", {"keys.set", "keys.layout", "view.commandsTab"}, p, addRow);
    addPianoKeys(page, p, addRow);
    return nullptr;
  }
  return page->add<KeysPage>(*s.cmds, s.host, p, addRow, std::move(say))->list();
}

View* openKeySettings(Window& w, Prefs& p, std::function<void(const std::string&)> run) {
  const auto& sch = settingsSchema();
  for (size_t i = 0; i < sch.size(); ++i)
    if (sch[i].id == "keys") p.run["settings.page." + std::to_string(i)] = 0;
  return openSettings(w, p, std::move(run), "keys");
}

}  // namespace fn::frame
