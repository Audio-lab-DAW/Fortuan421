// Fortuan Native: more mouse tools (mouse_tools.h): their setting, which press has which tool, their buttons over the tracks.
// A press with an added tool is a press of the left button with that tool: ArrTimeline::pointer takes the tool's own keys and
// button off the event until the mouse is let go, so every tool works as it does on the left button. A key counts on clips and
// on empty ground of the tracks; on automation lines, in the ruler, in a time range and in an open editor it keeps its job.
#include "arrange/range_box.h"
#include "arrange/mouse_tools.h"

#include <algorithm>
#include <bit>
#include <sstream>

#include "arrange/draw_util.h"
#include "arrange/frame_bars.h"
#include "arrange/lane_hand.h"
#include "arrange/warp_bar.h"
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
    if (p[i].rfind("key.", 0) == 0) {  // "key.F13": a button that sends a key
      Key k;
      uint32_t none = 0;
      if (workshop::parseKey(p[i].substr(4), k, none) && !none) t.button = kKeyButton + (int)k;
    }
  }
  return !p.empty() && goodTrigger(t);
}
std::string keyId(int button) {  // no sign in it that the setting's text is cut at
  const Key k = Key(button - kKeyButton);
  return k == Key::Plus ? "Plus" : k == Key::Minus ? "Minus" : k == Key::Semicolon ? "Semicolon" : workshop::keyText(k, 0);
}
std::string writeTrigger(const MouseTrigger& t) {
  std::string s;
  if (t.mods & kPrimary) s += "mod+";
  if (t.mods & kOther) s += "other+";
  if (t.mods & kAlt) s += "alt+";
  if (t.mods & kShift) s += "shift+";
  if (isKeyButton(t.button)) return s + "key." + keyId(t.button);
  return s + (t.button < 3 ? kButtonId[t.button] : "b" + std::to_string(t.button + 1));
}
}  // namespace

bool goodTrigger(const MouseTrigger& t) {
  if (t.mods & ~kTriggerMods) return false;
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
  if (isKeyButton(t.button)) return (keys.empty() ? "" : keys + " + ") + "Button that sends " + workshop::keyText(Key(t.button - kKeyButton), 0);
  const std::string b = t.button == 0 ? "click" : t.button == 1 ? "right click" : t.button == 2 ? "middle button" : "side button " + std::to_string(t.button - 2);
  if (!keys.empty()) return keys + " + " + b;
  return std::string(1, (char)(b[0] - 'a' + 'A')) + b.substr(1);
}

std::string triggerWas(const MouseTrigger& t) {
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
  fMoreDown = fMoreHeld = fMoreLast = -1;
  for (size_t i = 0; had && i < fMore.size(); ++i) if (fMore[i].on == last) fMoreLast = (int)i;  // the fourth button stays on its tool
  if (setPref) setPref("arrange.mouseTools", writeMouseTools(fMore));
  moreButtons();
  if (fTimeline) fTimeline->invalidate();
}

// the keys have to be the ones of the tool, no more and no less: with one more they are another tool, or what they always did.
// On a button of its own the keys that are held on top do what they do with that tool (Alt: off the grid)
int ArrangeScreen::moreFor(uint32_t mods, int button) const {
  mods &= kTriggerMods;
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
  if (i >= (int)fMore.size() || i == fMoreDown) return;
  fMoreDown = i;
  if (i > 0) fMoreLast = i;  // the first one has the third button, it never shows on the fourth
  moreRedraw();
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
constexpr float kMouseW = 12, kIcon = 15, kArrow = 12;
float keysW(uint32_t mods) {
  float w = 0;
  for (const ModName& m : kMods) {
    if (!m.bit || !(mods & m.bit)) continue;
    w += kPrimary == kCmd ? 10.5f : (float)std::string(m.win).size() * 6.f + (w > 0 ? 6.f : 0.f);
  }
  return w;
}
bool showsMouse(const MouseTrigger& t) { return !t.mods || t.button; }
float triggerW(const MouseTrigger& t) { return keysW(t.mods) + (showsMouse(t) ? kMouseW : 0) + (t.mods && t.button ? 2 : 0); }
float buttonW(const MouseTrigger& t) { return 5 + triggerW(t) + 4 + kIcon + 3 + kArrow + 6; }
}  // namespace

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

int ArrTimeline::moreAt(SkPoint p, uint32_t mods, int button) const {
  const int i = fS->moreFor(mods, button);
  if (i < 0 || !fS->song() || p.x() < xOf(0) || fS->chopDrag || fS->zoomKey || fS->zoomOnce || fS->masterEdge(p.y())) return -1;
  const ArrHit h = hitAt(p);
  if (h.zone == ArrHit::Lane) return -1;
  if (button > 1) return i;
  if (fS->range.on() && (rangeZone(p) || fS->box()->part(p))) return -1;  // the keys of a time range
  if (h.clip >= 0 && (fS->editingIn(h.clipId) || (fS->tool == Tool::Warp && fS->warpBar() && fS->warpBar()->has(h.clipId)) || (fS->tool == Tool::Pitch && !fS->song()->tracks[(size_t)h.track].clips[(size_t)h.clip].midi))) return -1;
  return i;
}

void ArrTimeline::moreHover(SkPoint p, uint32_t mods) {
  if (fS->moreTools().empty()) return;
  fS->moreHeld(hovered() && p.x() >= 0 ? moreAt(p, mods, 0) : -1);
}

// the hands on the clip under the pointer (fades, gain, repeat corners) are the Pointer's
void ArrTimeline::moreChanged() {
  int t, c;
  if (!fHover.clipId.empty() && fS->song() && fS->song()->findClip(fHover.clipId, t, c)) hoverBox(t, c);
}

bool ArrTimeline::pointer(const PointerEvent& in, SkPoint p) {
  if (fS->clipWork && fG == G::None && fS->clipWork->pointer(in, p)) return true;
  PointerEvent e = in;
  if (e.kind == PointerEvent::Down) {
    const int i = moreAt(p, e.mods, e.button);
    fMoreMods = i < 0 ? 0 : fS->moreTools()[(size_t)i].on.mods;
    fS->moreDown(i);
  }
  const bool mine = fS->fMoreDown >= 0;
  if (mine) {
    e.button = 0;
    e.mods &= ~fMoreMods;
  } else if (e.button > 2) {
    e.button = 2;  // a side button without a tool is a middle one, as it always was on the Mac
  }
  const bool r = press(e, p);
  if (mine && (e.kind == PointerEvent::Up || (e.kind == PointerEvent::Down && !r))) fS->moreDown(-1);
  if (e.kind == PointerEvent::Move && fG == G::None) moreHover(p, in.mods);
  return r;
}

// ============================================================================================ the note editor's side

int PrCanvas::moreAt(SkPoint p, uint32_t mods, int button, NT& t) const {
  const ArrangeScreen* A = fR->screen();
  const int i = A ? A->moreFor(mods, button) : -1;
  if (i < 0 || !noteToolOf(A->moreTools()[(size_t)i], t)) return -1;  // on the notes only: the keys, the ruler and the lanes keep theirs
  return p.x() < KEYW || p.y() < RUL || p.y() >= gridBottom() - 5 || velBtn().contains(p.x(), p.y()) ? -1 : i;
}

void PrCanvas::moreHover(SkPoint p, uint32_t mods) {
  ArrangeScreen* A = fR->screen();
  if (!A || A->moreTools().empty()) return;
  NT t = NT::Select;
  const int i = hovered() ? moreAt(p, mods, 0, t) : -1;
  fR->addedHeld = i < 0 ? -1 : (int)t;
  if (i >= 0) fMoreMods = A->moreTools()[(size_t)i].on.mods;
  A->moreHeld(i);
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
  if (e.kind == PointerEvent::Down) {
    NT t = NT::Select;
    const int i = moreAt(p, e.mods, e.button, t);
    fR->addedDown = i < 0 ? -1 : (int)t;
    if (i >= 0) fMoreMods = A->moreTools()[(size_t)i].on.mods;
    if (A) A->moreDown(i);
  }
  const bool mine = fR->addedDown >= 0;
  if (mine) {
    e.button = 0;
    e.mods &= ~fMoreMods;
  } else if (e.button > 2) {
    e.button = 2;
  }
  const bool r = pressAll(e, p);
  if (mine && (e.kind == PointerEvent::Up || (e.kind == PointerEvent::Down && !r))) {
    fR->addedDown = -1;
    if (A) A->moreDown(-1);
  }
  if (e.kind == PointerEvent::Move && !busy()) moreHover(p, in.mods);
  return r;
}

}  // namespace fn::ui
