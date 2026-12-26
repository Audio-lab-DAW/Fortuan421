// Fortuan Native: more mouse tools (mouse_tools.h): their setting, which press has which tool, their buttons over the tracks.
// A press with an added tool is a press of the left button with that tool: ArrTimeline::pointer takes the tool's own keys and
// button off the event until the mouse is let go, so every tool works as it does on the left button. A modifier counts on clips
// and on empty ground of the tracks; on automation lines, in the ruler, in a time range and in an open editor it keeps its job.
// A hold key and a button of its own mean nothing but their tool: they count in a time range, in an open editor and, where the
// tool does something there, on automation lines too. The keys come from ease/holds.cpp.
#include "arrange/range_box.h"
#include "arrange/mouse_tools.h"

#include <algorithm>
#include <bit>
#include <sstream>

#include "arrange/draw_util.h"
#include "arrange/frame_bars.h"
#include "arrange/lane_hand.h"
#include "arrange/warp_bar.h"
#include "frame/commands.h"
#include "workshop/workshop.h"

namespace fn::ui {

using Tool = ArrangeScreen::Tool;
using NT = PianoRoll::Tool;

namespace {
constexpr uint32_t kOther = kPrimary == kCmd ? kCtrl : kCmd;  // Control on the Mac, the Windows key elsewhere
struct ModName { uint32_t bit; const char *id, *mac, *win; };
constexpr ModName kMods[] = {{kOther, "other", "⌃", "Win"}, {kPrimary == kCtrl ? kCtrl : 0u, "", "", "Ctrl"}, {kAlt, "alt", "⌥", "Alt"}, {kShift, "shift", "⇧", "Shift"},
                             {kPrimary == kCmd ? kCmd : 0u, "", "⌘", ""}};  // in the order each system writes them
constexpr const char* kButtonId[] = {"left", "right", "middle"};

std::vector<std::string> split(const std::string& s, char by) {
  std::vector<std::string> v;
  std::stringstream in(s);
  for (std::string t; std::getline(in, t, by);) v.push_back(t);
  return v;
}

bool readTrigger(const std::string& s, MouseTrigger& t) {
  t = {};
  const std::vector<std::string> p = split(s, '+');
  for (size_t i = 0; i < p.size(); ++i) {
    if (i + 1 < p.size()) {
      const uint32_t b = p[i] == "mod" ? (uint32_t)kPrimary : p[i] == "other" ? kOther : p[i] == "alt" ? (uint32_t)kAlt : p[i] == "shift" ? (uint32_t)kShift : 0;
      if (!b) return false;
      t.mods |= b;
      continue;
    }
    t.button = -1;
    for (int k = 0; k < 3; ++k) if (p[i] == kButtonId[k]) t.button = k;
    if (p[i].size() > 1 && p[i].size() < 4 && p[i][0] == 'b' && std::all_of(p[i].begin() + 1, p[i].end(), [](char c) { return c >= '0' && c <= '9'; }))
      t.button = std::stoi(p[i].substr(1)) - 1;  // "b4" = the first side button
    const bool hold = p[i].rfind("hold.", 0) == 0;
    if (hold || p[i].rfind("key.", 0) == 0) {  // "key.F13": a button that sends a key; "hold.Z": a key that is held
      Key k;
      uint32_t none = 0;
      if (workshop::parseKey(p[i].substr(hold ? 5 : 4), k, none) && !none) t.button = (hold ? kHoldKey : kKeyButton) + (int)k;
    }
  }
  return !p.empty() && goodTrigger(t);
}
std::string keyId(Key k) {  // no sign in it that the setting's text is cut at
  return k == Key::Plus ? "Plus" : k == Key::Minus ? "Minus" : k == Key::Semicolon ? "Semicolon" : k == Key::Slash ? "Slash" : workshop::keyText(k, 0);
}
std::string writeTrigger(const MouseTrigger& t) {
  std::string s;
  if (t.mods & kPrimary) s += "mod+";
  if (t.mods & kOther) s += "other+";
  if (t.mods & kAlt) s += "alt+";
  if (t.mods & kShift) s += "shift+";
  if (isKeyButton(t.button)) return s + "key." + keyId(Key(t.button - kKeyButton));
  if (isHoldKey(t.button)) return s + "hold." + keyId(keyOfHold(t.button));
  return s + (t.button < 3 ? kButtonId[t.button] : "b" + std::to_string(t.button + 1));
}
}  // namespace

bool canHold(Key k) {
  switch (k) {
    case Key::Unknown: case Key::Escape: case Key::Enter: case Key::Tab: case Key::Backspace: case Key::Delete: case Key::Space: case Key::Left: case Key::Right:
    case Key::Up: case Key::Down: case Key::Home: case Key::End: case Key::PageUp: case Key::PageDown: case Key::Insert: case Key::PadEnter: return false;
    default: return k <= Key::Iso;
  }
}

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
    case Tool::Lasso: return "tool.lasso";
    case Tool::Listen: return "tool.listen";
    case Tool::Warp: return "wz.tool";
    case Tool::Pitch: return "cpt.tool";
    default: return "";
  }
}

bool goodTrigger(const MouseTrigger& t) {
  if (t.mods & ~kTriggerMods) return false;
  if (isHoldKey(t.button)) return !t.mods && canHold(keyOfHold(t.button));
  if (isKeyButton(t.button)) return t.button > kKeyButton && t.button <= kKeyButton + (int)Key::Iso;
  return t.button >= 0 && t.button < kMouseButtons && (t.button > 1 || t.mods);
}

const std::vector<Tool>& moreToolChoices() {
  static const std::vector<Tool> v{Tool::Pointer, Tool::Pencil, Tool::Scissors, Tool::Glue, Tool::Eraser, Tool::Mute, Tool::Fade, Tool::Marquee, Tool::Lasso, Tool::Listen};
  return v;
}

const std::vector<NoteToolId>& noteToolIds() {
  static const std::vector<NoteToolId> v{{NT::Select, "select"}, {NT::Draw, "draw"}, {NT::Paint, "paint"}, {NT::Velocity, "velocity"}, {NT::Erase, "erase"}, {NT::Slice, "slice"},
                                         {NT::Mute, "mute"}, {NT::Hand, "hand"}, {NT::Zoom, "zoom"}, {NT::Listen, "listen"}, {NT::Slide, "slide"}};
  return v;
}

bool sameNoteTool(Tool t, NT& out) {
  switch (t) {
    case Tool::Pointer: case Tool::Marquee: case Tool::Lasso: out = NT::Select; return true;  // there the selection's box is the Select tool's
    case Tool::Pencil: out = NT::Draw; return true;
    case Tool::Scissors: out = NT::Slice; return true;
    case Tool::Eraser: out = NT::Erase; return true;
    case Tool::Mute: out = NT::Mute; return true;
    case Tool::Listen: out = NT::Listen; return true;
    default: return false;  // Glue and Fade have no like there
  }
}

bool noteToolOf(const MouseTool& t, NT& out) {
  if (t.note.empty()) return sameNoteTool(t.tool, out);
  for (auto& n : noteToolIds()) if (t.note == n.id) { out = n.tool; return true; }
  return false;
}

std::string noteToolName(const MouseTool& t) {
  NT n;
  if (!noteToolOf(t, n)) return t.note.empty() ? "Nothing: there is no such tool there" : "Nothing: it keeps its usual job";
  return std::string(t.note.empty() ? "The same there: " : "") + PianoRoll::toolName(n);
}

std::vector<MenuItem> noteToolItems(const MouseTool& t, const std::function<void(const std::string&)>& pick) {
  std::vector<MenuItem> v;
  auto add = [&](const std::string& id, const std::string& label) {
    MenuItem r;
    r.label = label;
    r.check = true;
    r.checked = t.note == id;
    r.run = [pick, id] { pick(id); };
    v.push_back(std::move(r));
  };
  auto named = [&](const char* id) { MouseTool q = t; q.note = id; return noteToolName(q); };
  add("", named(""));
  for (auto& n : noteToolIds()) add(n.id, PianoRoll::toolName(n.tool));
  if (NT same; sameNoteTool(t.tool, same)) add("-", named("-"));
  return v;
}

std::vector<MouseTool> readMouseTools(const std::string& text) {
  std::vector<MouseTool> v;
  for (const std::string& one : split(text, ';')) {
    const size_t eq = one.find('=');
    if (eq == std::string::npos) continue;
    MouseTool m;
    if (!readTrigger(one.substr(0, eq), m.on)) continue;
    std::string id = one.substr(eq + 1);
    if (const size_t s = id.find('/'); s != std::string::npos) { m.note = id.substr(s + 1); id.resize(s); }
    if (!m.note.empty() && m.note != "-" && std::none_of(noteToolIds().begin(), noteToolIds().end(), [&](auto& n) { return m.note == n.id; })) m.note.clear();
    const auto& c = moreToolChoices();
    const auto it = std::find_if(c.begin(), c.end(), [&](Tool t) { return id == toolInfo(t).id; });
    if (it == c.end() || std::any_of(v.begin(), v.end(), [&](auto& o) { return o.on == m.on; })) continue;
    m.tool = *it;
    v.push_back(m);
  }
  return v;
}

std::string writeMouseTools(const std::vector<MouseTool>& tools) {
  std::string s;
  for (const MouseTool& m : tools) s += (s.empty() ? "" : ";") + writeTrigger(m.on) + "=" + toolInfo(m.tool).id + (m.note.empty() ? "" : "/" + m.note);
  return s;
}

std::string triggerKeys(uint32_t mods) {
  std::string s;
  for (const ModName& m : kMods) {
    if (!m.bit || !(mods & m.bit)) continue;
    if (kPrimary == kCmd) s += m.mac;
    else s += (s.empty() ? "" : "+") + std::string(m.win);
  }
  return s;
}

std::string triggerName(const MouseTrigger& t) {
  const std::string keys = triggerKeys(t.mods);
  if (isHoldKey(t.button)) return "Hold " + frame::Registry::shortcutText(keyOfHold(t.button), 0);
  if (isKeyButton(t.button)) return (keys.empty() ? "" : keys + " + ") + "Button that sends " + workshop::keyText(Key(t.button - kKeyButton), 0);
  const std::string b = t.button == 0 ? "click" : t.button == 1 ? "right click" : t.button == 2 ? "middle button" : "side button " + std::to_string(t.button - 2);
  if (!keys.empty()) return keys + " + " + b;
  return std::string(1, (char)(b[0] - 'a' + 'A')) + b.substr(1);
}

std::string triggerWas(const MouseTrigger& t, const std::string& command) {
  if (isHoldKey(t.button)) return command.empty() ? "" : "Now: " + command + ". That goes while a tool is on the key";
  if (t.button == 1) return t.mods ? "A right-drag with a key held draws a time range. That goes on clips while a tool is on these keys; the Marquee tool still does it" : "";
  if (t.button == 2) return t.mods ? "" : "The middle button drags the view. That goes over the tracks while a tool is on it; dragging empty ground still does it";
  if (t.button) return "";
  switch (t.mods) {
    case kPrimary: return "It adds a clip to the selection. That goes while a tool is on it; Shift-click still does it";
    case kAlt: return "A click with it cuts the clip there, and a drag is off the grid. Both go while a tool is on it; the Scissors still cut";
    case kShift: return "A click with it adds to the selection, a drag copies the clip, and on an edge it stretches. All three go while a tool is on it";
    case kShift | kPrimary: return "A drag with these makes a linked copy. That goes while a tool is on them; the clip's menu still does it";
    case kShift | kAlt: return "A drag with these slips what is in the clip. That goes while a tool is on them";
    case kShift | kAlt | kPrimary: return "A drag with these rotates what is in the clip. That goes while a tool is on them; the clip's menu still does it";
    default: return "";
  }
}

// ============================================================================================ the screen's list

void ArrangeScreen::setMoreTools(std::vector<MouseTool> t) {
  if (t == fMore) return;
  const bool had = fMoreLast >= 0 && fMoreLast < (int)fMore.size();
  const MouseTrigger last = had ? fMore[(size_t)fMoreLast].on : MouseTrigger{};
  fMore = std::move(t);
  fMoreDown = fMoreHeld = fMoreLast = -1;  // their places in the list are other ones now
  fHolds.clear();
  for (size_t i = 0; had && i < fMore.size(); ++i) if (fMore[i].on == last) fMoreLast = (int)i;  // the fourth button stays on its tool
  if (setPref) setPref("arrange.mouseTools", writeMouseTools(fMore));
  moreButtons();
  if (fTimeline) fTimeline->invalidate();
}

// the keys have to be the ones of the tool, no more and no less: with one more they are another tool, or what they always did.
// On a button of its own the keys that are held on top do what they do with that tool (Alt: off the grid)
int ArrangeScreen::moreFor(uint32_t mods, int button) const {
  mods &= kTriggerMods;
  if (button == 0) if (const int h = holding(); h >= 0) return h;  // the modifiers beside it do what they do with that tool
  int best = -1, bits = -1;
  for (size_t i = 0; i < fMore.size(); ++i) {
    const MouseTrigger& t = fMore[i].on;
    if (t.button != button) continue;
    if (t.mods == mods) return (int)i;
    const int n = std::popcount(t.mods);
    if (button > 1 && (t.mods & mods) == t.mods && n > bits) { best = (int)i; bits = n; }
  }
  return best;
}

void ArrangeScreen::moreDown(int i) {
  if (i >= (int)fMore.size()) i = -1;
  const int was = moreLit();
  fMorePress = true;
  fMoreDown = i;
  if (i > 0) fMoreLast = i;  // the first one has the third button, it never shows on the fourth
  if (was != moreLit()) moreRedraw();
}

void ArrangeScreen::moreUp() {
  const int was = moreLit();
  fMorePress = false;
  fMoreDown = -1;
  if (was != moreLit()) moreRedraw();
}

int ArrangeScreen::holdAt(Key k) const {
  for (size_t i = 0; k != Key::Unknown && i < fMore.size(); ++i) if (fMore[i].on == holdOf(k)) return (int)i;
  return -1;
}

int ArrangeScreen::holding() const {
  for (size_t i = fHolds.size(); i-- > 0;) if (const int k = holdAt(fHolds[i]); k >= 0) return k;
  return -1;
}

bool ArrangeScreen::holdDown(Key k) {
  if (!holdOn(k)) return false;
  std::erase(fHolds, k);
  fHolds.push_back(k);
  moreRedraw();
  return true;
}

bool ArrangeScreen::holdUp(Key k) {
  if (!std::erase(fHolds, k)) return false;
  moreRedraw();
  return true;
}

void ArrangeScreen::holdsEnd() {
  if (fHolds.empty()) return;
  fHolds.clear();
  moreRedraw();
}

bool ArrangeScreen::ownHand() const {
  const int i = moreLit();
  return i >= 0 && ownTrigger(fMore[(size_t)i].on);
}

void ArrangeScreen::moreHeld(int i) {
  if (i >= (int)fMore.size() || i == fMoreHeld) return;
  fMoreHeld = i;
  moreRedraw();
}

int ArrangeScreen::moreShown() const {
  if (fMore.size() < 2) return -1;
  for (int i : {moreLit(), fMoreLast}) if (i >= 1 && i < (int)fMore.size()) return i;  // the third button has the first one
  return 1;
}

// ============================================================================================ their buttons over the tracks

namespace {
constexpr float kMouseW = 12, kIcon = 15, kArrow = 12, kCapH = 14;
std::string capOf(const MouseTrigger& t) {  // what stands on a hold key's cap
  const Key k = keyOfHold(t.button);
  if (k == Key::Iso) return "<";  // the key left of Z: its name is too long for a cap
  std::string s = frame::Registry::shortcutText(k, 0);
  if (s.rfind("Keypad ", 0) == 0) s = "Num " + s.substr(7);
  return s;
}
float keysW(uint32_t mods) {
  float w = 0;
  for (const ModName& m : kMods) {
    if (!m.bit || !(mods & m.bit)) continue;
    w += kPrimary == kCmd ? 10.5f : (float)std::string(m.win).size() * 6.f + (w > 0 ? 6.f : 0.f);
  }
  return w;
}
bool showsMouse(const MouseTrigger& t) { return !isHoldKey(t.button) && (!t.mods || t.button); }
float triggerW(const MouseTrigger& t) { return isHoldKey(t.button) ? keyCapW(capOf(t)) : keysW(t.mods) + (showsMouse(t) ? kMouseW : 0) + (t.mods && t.button ? 2 : 0); }
float buttonW(const MouseTrigger& t) { return 5 + triggerW(t) + 4 + kIcon + 3 + kArrow + 6; }
}  // namespace

float keyCapW(const std::string& text) {  // letters: close enough before a font is at hand
  size_t n = 0;
  for (unsigned char ch : text) n += (ch & 0xC0) != 0x80;
  return std::max(kCapH, std::ceil((float)n * 6.6f + 7));
}

void drawKeyCap(SkCanvas* c, const Ctx& x, const std::string& text, const SkRect& r, SkColor ink) {
  const float q = markCorner(3.5f);
  SkPaint edge = lineP(withAlpha(ink, 0.6f));
  edge.setAntiAlias(true);
  c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), q, q), edge);
  c->drawRect(SkRect::MakeLTRB(r.left() + 3, r.bottom() - 2.5f, r.right() - 3, r.bottom() - 1.5f), fillP(withAlpha(ink, 0.35f)));  // its front edge
  textAt(c, x, text, r.centerX() - textW(x, text, 10) / 2, r.centerY() + 3, 10, ink);
}

// ============================================================================================ where a tool sits, in every list of tools

std::vector<MouseTrigger> ArrangeScreen::placesOf(Tool t) const {
  std::vector<MouseTrigger> v;
  if (tool == t) v.push_back({0, 0});
  if (toolRight == t) v.push_back({0, 1});
  for (const MouseTool& m : fMore) if (m.tool == t) v.push_back(m.on);
  return v;
}

namespace {
constexpr float kChipH = 17, kChipGap = 5, kChipText = 10.5f;
struct Chip {
  int mouse = -1;            // the button filled in the small mouse in front, -1 = no mouse
  std::string text, cap;     // its words; the letter on a key after them
  bool main = false;
  float w = 0;
};
Chip chipOf(const MouseTrigger& t, bool main, const TextKit* kit) {
  Chip c;
  c.main = main;
  if (isHoldKey(t.button)) c.text = "hold", c.cap = capOf(t);
  else {
    const std::string keys = triggerKeys(t.mods);
    std::string b = t.button == 0 ? "click" : t.button == 1 ? "right click" : t.button == 2 ? "middle" : "side " + std::to_string(t.button - 2);
    if (!t.mods && t.button < 2) b = t.button ? "Right button" : "Left button";
    if (isKeyButton(t.button)) b = "sends " + workshop::keyText(Key(t.button - kKeyButton), 0);
    else c.mouse = t.button;
    c.text = keys.empty() ? b : keys + " + " + b;
  }
  float w = 6.f * (float)c.text.size();  // letters: close enough before a font is at hand
  if (kit) { SkFont f = kit->ui(); f.setSize(kChipText); w = utf8::width(f, c.text); }
  c.w = std::ceil(w) + 12 + (c.mouse >= 0 ? 13 : 0) + (c.cap.empty() ? 0 : 4 + keyCapW(c.cap) - 4);
  return c;
}
void drawChips(SkCanvas* c, const Ctx& x, const SkRect& r, bool lit, const std::vector<Chip>& v) {
  const Theme& th = x.th;
  float at = r.left();
  for (const Chip& k : v) {
    const SkRect f = SkRect::MakeXYWH(at, std::round(r.centerY() - kChipH / 2), k.w, kChipH);
    const float q = markCorner(3.5f);
    const SkColor ink = lit ? th.onAccent : k.main ? th.ink : th.lab;
    c->drawRRect(SkRRect::MakeRectXY(f, q, q), fillP(lit ? withAlpha(th.onAccent, 0.18f) : k.main ? withAlpha(th.accent, 0.3f) : withAlpha(th.ink, 0.07f)));
    float tx = at + 6;
    if (k.mouse >= 0) { drawMouse(c, SkRect::MakeXYWH(tx, f.centerY() - 6, 8.6f, 12), k.mouse, lit || !k.main ? ink : th.accent); tx += 13; }
    textAt(c, x, k.text, tx, f.centerY() + 3.5f, kChipText, ink);
    if (!k.cap.empty()) { const float w = keyCapW(k.cap); drawKeyCap(c, x, k.cap, SkRect::MakeXYWH(f.right() - w - 2, f.centerY() - 7, w, 14), lit ? th.onAccent : th.ink); }
    at += k.w + kChipGap;
  }
}
}  // namespace

void ArrangeScreen::placeChips(MenuItem& m, Tool t, int main) const {
  const TextKit* kit = window() ? &window()->text() : nullptr;
  std::vector<Chip> v;
  float w = 0;
  const std::vector<MouseTrigger> on = placesOf(t);
  for (const MouseTrigger& p : on) {
    if (v.size() == 3 && on.size() > 4) {  // a row holds four: the rest as a number
      Chip more;
      more.text = "+" + std::to_string(on.size() - 3);
      more.w = 26;
      v.push_back(std::move(more));
    } else v.push_back(chipOf(p, p == MouseTrigger{0, main}, kit));
    w += v.back().w + (v.size() > 1 ? kChipGap : 0);
    if (v.size() == 4) break;
  }
  if (const char* id = toolCommand(t); *id) m.shortcut = std::string("=") + id;  // the menu asks which key that is now
  m.main = (main ? toolRight : tool) == t;
  if (v.empty()) return;
  m.sideW = w;
  m.side = [v](SkCanvas* c, const Ctx& x, const SkRect& r, bool lit) { drawChips(c, x, r, lit, v); };
}

void ArrangeScreen::moreRedraw() {
  for (Button* b : fMoreBtn) if (b) b->invalidate();
  if (fTimeline) fTimeline->moreChanged();
}

// the fourth button is as wide as the widest of its tools needs: the bar stands still while they change
void ArrangeScreen::moreButtons() {
  if (!fMoreBtn[0]) return;
  float w[2] = {fMore.empty() ? 0 : buttonW(fMore[0].on), 0};
  for (size_t i = 1; i < fMore.size(); ++i) w[1] = std::max(w[1], buttonW(fMore[i].on));
  bool other = false;
  for (int k = 0; k < 2; ++k)
    for (auto& c : fBarControls) {
      if (c.view != fMoreBtn[k]) continue;
      other |= c.gone != (w[k] <= 0) || c.width != w[k];
      c.gone = w[k] <= 0;
      if (w[k] > 0) { c.width = w[k]; fMoreBtn[k]->width(w[k]).grow(w[k]); }
    }
  for (int k = 0; k < 2 && k < (int)fMore.size(); ++k) {
    std::string t = k == 0 || fMore.size() == 2 ? triggerName(fMore[(size_t)k].on) + ": " + toolInfo(fMore[(size_t)k].tool).name
                                                : "The added tool you used last. Click: all " + std::to_string(fMore.size() - 1) + " of them";
    for (auto& c : fBarControls) if (c.view == fMoreBtn[k]) c.tip = t;
    fMoreBtn[k]->tip = std::move(t);
  }
  if (other) applyControls();
  moreRedraw();
}

// k = 0: the third button, 1: the fourth
void ArrangeScreen::paintMore(SkCanvas* c, const Ctx& x, const SkRect& r, int k) const {
  const int i = k == 0 ? (fMore.empty() ? -1 : 0) : moreShown();
  if (i < 0) return;
  const MouseTool& m = fMore[(size_t)i];
  const bool on = moreLit() == i;
  const SkColor q = flatLook() ? on ? pageTheme().onAccent : pageTheme().lab : pageC(on ? 0xfff5c84c : 0xff8a8e99);
  const float room = r.width() - buttonW(m.on);  // narrower than the widest one: in the middle
  float at = r.left() + 5 + std::max(0.f, room / 2);
  if (isHoldKey(m.on.button)) {
    const float w = triggerW(m.on);
    drawKeyCap(c, x, capOf(m.on), SkRect::MakeXYWH(at, r.centerY() - kCapH / 2, w, kCapH), q);
    at += w;
  }
  if (m.on.mods) {
    textAt(c, x, triggerKeys(m.on.mods), at, r.centerY() + 4, 11, q);
    at += keysW(m.on.mods) + (m.on.button ? 2 : 0);
  }
  if (showsMouse(m.on)) { drawMouse(c, SkRect::MakeXYWH(at, r.centerY() - 7, 10, 14), m.on.button, q); at += kMouseW; }
  at += 4;
  drawToolIcon(c, m.tool, SkRect::MakeXYWH(at, r.centerY() - 7.5f, kIcon, kIcon), q);
  drawIcon(c, chevronIcon(), SkRect::MakeXYWH(at + kIcon + 3, r.centerY() - 6, kArrow, kArrow), q);
  if (k == 1 && fMore.size() > 2) {  // it changes: one short line for each tool that shares it, the bright one is the tool showing
    const int n = (int)fMore.size() - 1;
    const float gap = n > 12 ? 1 : 2, w = std::clamp((r.width() - 14 - gap * float(n - 1)) / float(n), 1.f, 7.f), all = w * float(n) + gap * float(n - 1);
    for (int j = 0; j < n; ++j)
      c->drawRect(SkRect::MakeXYWH(r.centerX() - all / 2 + float(j) * (w + gap), r.bottom() - 2, w, 1), fillP(withAlpha(q, j + 1 == i ? 1.f : 0.38f)));
  }
}

std::vector<MenuItem> ArrangeScreen::moreItems(int i) {
  std::vector<MenuItem> v;
  if (i < 0 || i >= (int)fMore.size()) return v;
  const MouseTool m = fMore[(size_t)i];
  auto change = [this, on = m.on](const std::function<void(std::vector<MouseTool>&, size_t)>& f) {  // the list may be another one by now
    std::vector<MouseTool> all = fMore;
    for (size_t k = 0; k < all.size(); ++k) if (all[k].on == on) { f(all, k); break; }
    setMoreTools(std::move(all));
  };
  for (Tool t : moreToolChoices()) {
    const ToolInfo& q = toolInfo(t);
    MenuItem r;
    r.label = q.name;
    r.sub = q.what;
    r.check = true;
    r.checked = m.tool == t;
    placeChips(r, t);
    r.run = [change, t] { change([t](std::vector<MouseTool>& a, size_t k) { a[k].tool = t; }); };
    v.push_back(std::move(r));
  }
  v.push_back({"-"});
  MenuItem notes;
  notes.label = "In the note editor";
  notes.kids = noteToolItems(m, [change](const std::string& id) { change([id](std::vector<MouseTool>& a, size_t k) { a[k].note = id; }); });
  v.push_back(std::move(notes));
  MenuItem set;
  set.label = "Mouse tools…";
  set.sub = "Add one, or change what you press for it";
  set.run = [this] { if (runCmd) runCmd("tool.more"); };
  v.push_back(std::move(set));
  MenuItem gone;
  gone.label = "Remove this tool";
  gone.run = [change] { change([](std::vector<MouseTool>& a, size_t k) { a.erase(a.begin() + (long)k); }); };
  v.push_back(std::move(gone));
  return v;
}

void ArrangeScreen::moreMenu(int k, View* at) {
  const SkRect r = at->winRect();
  std::vector<MenuItem> v;
  auto head = [&](const std::string& t) { MenuItem h; h.label = t; h.head = true; v.push_back(std::move(h)); };
  if (k == 0 || fMore.size() == 2) {
    if (k >= (int)fMore.size()) return;
    head(triggerName(fMore[(size_t)k].on));
    for (MenuItem& m : moreItems(k)) v.push_back(std::move(m));
  } else {  // all that share it, each with its own menu beside it
    head("On this button");
    for (int i = 1; i < (int)fMore.size(); ++i) {
      MenuItem m;
      m.label = triggerName(fMore[(size_t)i].on);
      m.value = toolInfo(fMore[(size_t)i].tool).name;
      m.icon = [t = fMore[(size_t)i].tool](SkCanvas* c, SkPoint p, SkColor col) { drawToolIcon(c, t, SkRect::MakeXYWH(p.x() - 7.5f, p.y() - 7.5f, 15, 15), col); };
      m.kids = moreItems(i);
      v.push_back(std::move(m));
    }
  }
  openMenu(*window(), std::move(v), {r.left(), r.bottom() + 2});
}

// ============================================================================================ the timeline's side

namespace {
// what a tool does on automation lanes: these draw or play over them, as they do on the left button, and the Pointer is the lane's own hand
bool onLanes(Tool t) { return t == Tool::Marquee || t == Tool::Lasso || t == Tool::Listen || t == Tool::Pointer; }
bool onlyClips(Tool t) { return t == Tool::Eraser || t == Tool::Mute || t == Tool::Glue || t == Tool::Fade; }
}  // namespace

int ArrTimeline::moreAt(SkPoint p, uint32_t mods, int button) const {
  const int i = fS->moreFor(mods, button);
  if (i < 0 || !fS->song() || p.x() < xOf(0)) return -1;
  const Tool tool = fS->moreTools()[(size_t)i].tool;
  const bool own = ownTrigger(fS->moreTools()[(size_t)i].on);
  if (!own && (fS->chopDrag || fS->zoomKey || fS->zoomOnce || fS->masterEdge(p.y()))) return -1;
  const ArrHit h = hitAt(p);
  if (h.zone == ArrHit::Lane) return own && onLanes(tool) ? i : -1;
  // a button that finds nothing to do here goes on dragging the view
  if (button > 1 && h.clip < 0 && (onlyClips(tool) || (tool == Tool::Pencil && h.track < 0))) return -1;
  if (own) return i;
  if (fS->range.on() && (rangeZone(p) || fS->box()->part(p))) return -1;  // the keys of a time range
  if (h.clip >= 0 && (fS->editingIn(h.clipId) || (fS->tool == Tool::Warp && fS->warpBar() && fS->warpBar()->has(h.clipId)) || (fS->tool == Tool::Pitch && !fS->song()->tracks[(size_t)h.track].clips[(size_t)h.clip].midi))) return -1;
  return i;
}

// which modifiers call a tool here (a hold key is known without the pointer: ArrangeScreen::holding)
void ArrTimeline::moreHover(SkPoint p, uint32_t mods) {
  if (fS->moreTools().empty()) return;
  fS->moreHeld(hovered() && p.x() >= 0 && fS->holding() < 0 ? moreAt(p, mods, 0) : -1);
}

// the hands on the clip under the pointer (fades, gain, repeat corners) are the Pointer's
void ArrTimeline::moreChanged() {
  int t, c;
  if (!fHover.clipId.empty() && fS->song() && fS->song()->findClip(fHover.clipId, t, c)) hoverBox(t, c);
}

bool ArrTimeline::pointer(const PointerEvent& in, SkPoint p) {
  const bool down = in.kind == PointerEvent::Down, up = in.kind == PointerEvent::Up;
  const int i = down ? moreAt(p, in.mods, in.button) : -1;
  if (fS->clipWork && fG == G::None && !(down ? i >= 0 && ownTrigger(fS->moreTools()[(size_t)i].on) : fS->fMoreDown >= 0) && fS->clipWork->pointer(in, p)) return true;
  PointerEvent e = in;
  if (down) {
    fMoreMods = i < 0 ? 0 : fS->moreTools()[(size_t)i].on.mods;
    fOwnHand = i >= 0 && ownTrigger(fS->moreTools()[(size_t)i].on) && fS->moreTools()[(size_t)i].tool != Tool::Pointer;
    fS->moreDown(i);
  }
  if (fS->fMoreDown >= 0) {
    e.button = 0;
    e.mods &= ~fMoreMods;
  } else if (e.button > 2) {
    e.button = 2;  // a side button without a tool is a middle one, as it always was on the Mac
  }
  const bool r = press(e, p);
  if (up || (down && !r)) { fS->moreUp(); fOwnHand = false; }
  if ((e.kind == PointerEvent::Move || up) && fG == G::None) moreHover(p, in.mods);  // after a press too: its keys may have gone up meanwhile
  return r;
}

// ============================================================================================ the note editor's side

int PrCanvas::moreAt(SkPoint p, uint32_t mods, int button, NT& t) const {
  const ArrangeScreen* A = fR->screen();
  const int i = A ? A->moreFor(mods, button) : -1;
  if (i < 0 || !noteToolOf(A->moreTools()[(size_t)i], t)) return -1;  // on the notes only: the keys, the ruler and the lanes keep theirs
  return p.x() < KEYW || p.y() < RUL || p.y() >= gridBottom() - 5 || velBtn().contains(p.x(), p.y()) ? -1 : i;
}

// the Marquee and the Lasso are the Select tool's box here. By a key or a button of their own nothing else is meant: the box
// begins on a note and on a handle too
static bool boxTool(const MouseTool& t) { return ownTrigger(t.on) && t.note.empty() && (t.tool == Tool::Marquee || t.tool == Tool::Lasso); }

bool PrCanvas::boxShown() const {
  const ArrangeScreen* A = fR->screen();
  if (fG != G::None) return fBoxHand;
  const int i = A ? A->holding() : -1;
  return i >= 0 && fR->addedHeld >= 0 && boxTool(A->moreTools()[(size_t)i]);
}

void PrCanvas::moreHover(SkPoint p, uint32_t mods) {
  ArrangeScreen* A = fR->screen();
  if (!A || A->moreTools().empty()) return;
  NT t = NT::Select;
  const int i = hovered() ? moreAt(p, mods, 0, t) : -1;
  fR->addedHeld = i < 0 ? -1 : (int)t;
  if (i >= 0) fMoreMods = A->moreTools()[(size_t)i].on.mods;
  A->moreHeld(A->holding() < 0 ? i : -1);
}

void PrCanvas::hoverChanged() {
  View::hoverChanged();
  if (!hovered() && fG != G::Loop) glowAt(0);  // the loop's ends
  if (hovered() || busy()) return;
  fR->addedHeld = -1;
  if (ArrangeScreen* A = fR->screen()) A->moreHeld(-1);
}

bool PrCanvas::pointer(const PointerEvent& in, SkPoint p) {
  PointerEvent e = in;
  ArrangeScreen* A = fR->screen();
  const bool down = e.kind == PointerEvent::Down, up = e.kind == PointerEvent::Up;
  if (down) {
    NT t = NT::Select;
    const int i = moreAt(p, e.mods, e.button, t);
    fR->addedDown = i < 0 ? -1 : (int)t;
    fMoreMods = i < 0 ? 0 : A->moreTools()[(size_t)i].on.mods;
    fBoxHand = i >= 0 && boxTool(A->moreTools()[(size_t)i]);
    if (A) A->moreDown(i);
  }
  if (fR->addedDown >= 0) {
    e.button = 0;
    e.mods &= ~fMoreMods;
  } else if (e.button > 2) {
    e.button = 2;
  }
  const bool r = pressAll(e, p);
  if (up || (down && !r)) {
    fR->addedDown = -1;
    fBoxHand = false;
    if (A) A->moreUp();
  }
  if ((e.kind == PointerEvent::Move || up) && !busy()) moreHover(p, in.mods);
  return r;
}

}  // namespace fn::ui
