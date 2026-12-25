// Fortuan Native: a Settings page in the shape of Mixer channels (Ilja, 23 Dec 2026: the tiles of the round before were
// "too many squares" and took too much room; "like how a channel shows, how it has one visual on one side and then all
// the toggles on the other side").
//
// What was looked at first (Windows 11 app settings, Apple's settings guidance, Android's settings guidelines, Unity's
// preferences pattern, GitHub Primer's segmented control, Logic's and Live's settings windows, the options screen of
// Gears Tactics) agrees on a few things, and the page follows them:
//   - one kind of control per kind of setting: a switch for on and off, two to five short choices side by side in one
//     sunk-in row, a longer list as a drop-down, an amount as a bar with its number inside, a command as a button;
//   - the name on the left, the control on the right, one line per setting; what a setting does is said in one place
//     (the line at the foot of the window) while the pointer is on it, not under every row;
//   - no more than ten to fifteen settings in sight: a big tab has pages of its own inside it ("tabs inside tabs"),
//     and short sections stand side by side;
//   - pictures show state, they are not buttons: a small picture at the left of each row (lit when on, the chosen
//     option's picture for a choice, a small gauge for an amount);
//   - the eye follows a row, not a column: no box around a section, only a hair-thin line between its rows, and picture,
//     name and control stand on the row's middle (Ilja, 25 Dec 2026: a strip around all pictures of a section tied the pictures
//     to each other and not to their names).
// The page is still built from the schema, row by row: a setting needs no code here, and a picture only when it should
// have one (settings_pics.cpp).
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <utility>

#include "core/safe_text.h"
#include "core/ui/materials.h"
#include "frame/settings.h"
#include "frame/settings_look.h"
#include "frame/settings_theme.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "mixer/mixer.h"
#include "mixer/mixer_look.h"
#include "mixer/pic_view.h"
#include "yoga/Yoga.h"

namespace fn::frame {
using namespace ui;

// ---- the name column. The width is worked out when the page is laid out (a row made before its window is there has no
// font yet) and kept until a name comes or goes or the theme changes: one measuring of each name, not one per row.
struct NameGroup {
  std::vector<NameLabel*> names;
  float w = -1, fs = 0;
  float width() {
    const Window* win = nullptr;
    for (NameLabel* n : names) if ((win = n->window())) break;
    if (!win) return 0;
    if (w >= 0 && fs == win->theme().fs2) return w;
    float most = 0;
    for (NameLabel* n : names) most = std::max(most, n->Label::measure(4000, false, 0, false).width());
    fs = win->theme().fs2;
    return w = std::min(kNameMost, most);
  }
};
namespace {

SkPaint inkOf(SkColor col) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(col);
  return p;
}
SkPaint penOf(SkColor col, float w = 1.3f) {
  SkPaint p = inkOf(col);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(w);
  p.setStrokeCap(SkPaint::kRound_Cap);
  p.setStrokeJoin(SkPaint::kRound_Join);
  return p;
}
size_t letters(const std::string& s) {
  size_t n = 0;
  for (unsigned char ch : s) n += (ch & 0xC0) != 0x80;
  return n;
}
float segW(const std::string& label) { return std::max(26.f, 5.9f * (float)letters(label) + 13); }

// a theme as itself, without what is laid over the one in use
const Theme& themeOf(const std::string& id) {
  static std::map<std::string, Theme> m;
  static Theme own;  // a code: the sliders make a new one with every move, so only the last is kept
  if (!builtInTheme(id)) {
    const ThemeCode c = themeCodeOf(id);
    if (own.id != printThemeCode(c)) own = makeTheme(c);
    return own;
  }
  auto it = m.find(id);
  if (it == m.end()) it = m.emplace(id, makeTheme(themeCodeOf(id))).first;
  return it->second;
}

std::vector<std::pair<std::string, std::string>> optionsOf(const SettingRow& r) {
  std::vector<std::pair<std::string, std::string>> o;
  auto it = settingChoices().find(r.id);
  for (auto& s : it == settingChoices().end() ? r.options : it->second) {
    const size_t bar = s.find('|');
    const std::string value = s.substr(0, bar);
    o.push_back({value, optionText(value, bar == std::string::npos ? s : s.substr(bar + 1))});
  }
  return o;
}

// ---- one option of a SegRow
class Seg : public View {
 public:
  Seg(SegRow* row, std::string value, std::string label) : fRow(row), fValue(std::move(value)), fLabel(std::move(label)) {
    width(segW(fLabel));
    alignSelf(3);
    cursor = Cursor::Point;
  }
  bool canFocus() const override { return true; }
  std::string describe() const override { return fRow->said() + ": " + fLabel; }
  void hoverChanged() override {
    invalidate();
    if (fRow->onPoint) fRow->onPoint(hovered() ? fValue : std::string());
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& t = x.th;
    const SkRect r = bounds();
    const bool on = fRow->value() == fValue, hot = hovered();
    // the chosen value is filled with the accent (Ilja, 24 Dec 2026, his pick CS2: a setting's value in the accent, not
    // a tinted outline). A row with a colour of its own (the pages of a tab) is no value: it keeps its tint and outline.
    const float rad = std::min(3.5f, t.radius + 1);
    if (on && fRow->color) {
      const SkColor col = fRow->color(t);
      c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), inkOf(withAlpha(col, t.light ? 0.9f : 0.26f)));  // white letters need a full colour on a light well
      c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), rad, rad), penOf(withAlpha(col, 0.75f), 1));
    } else if (on) {
      c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), inkOf(t.accentFill));
    } else if (hot) {
      c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), inkOf(withAlpha(SK_ColorWHITE, 0.07f)));
    }
    lookText(c, x, fLabel, r.centerX(), r.centerY() + 3.8f, 10.5f, on ? (fRow->color ? SK_ColorWHITE : t.onAccent) : hot ? t.ink : t.lab, r.width() - 6, true, on);
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down) { fDown = true; return true; }
    if (e.kind == PointerEvent::Up && std::exchange(fDown, false) && bounds().contains(p.x(), p.y())) {
      if (e.button == 1) {
        const SkRect w = winRect();
        if (fRow->onMenu) fRow->onMenu({w.left() + p.x(), w.top() + p.y()});
      } else {
        fRow->pick(fValue);
      }
      return true;
    }
    return e.kind == PointerEvent::Up;
  }
  bool key(const KeyEvent& e) override {
    if (e.key != Key::Enter && e.key != Key::Space) return false;
    fRow->pick(fValue);
    return true;
  }

 private:
  SegRow* fRow;
  std::string fValue, fLabel;
  bool fDown = false;
};

// ---- the theme as one drop-down (Ilja, 23 Dec 2026: tiles for every theme took too much room). The closed menu shows the
// theme in use as a picture of itself; the open list has a picture beside every name, and the app wears a theme while
// the pointer or the arrow keys are on it.
class ThemeDrop : public View {
 public:
  explicit ThemeDrop(Prefs& p) : fP(p) {
    width(214).height(32);
    shrink(0);
    cursor = Cursor::Point;
  }
  std::string describe() const override { return "Theme: " + themeName(fP, fP.text("look.theme")); }
  bool canFocus() const override { return true; }
  std::string hintAt(SkPoint) const override { return "Theme: click to choose. Each one shows on the app while the pointer is on it"; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& t = x.th;
    const SkRect b = bounds();
    SkPaint line = penOf(withAlpha(t.ink, hovered() || focused() ? 0.3f : 0.14f), 1);
    const SkRRect rr = SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), ui::ctlCorner(6), ui::ctlCorner(6));
    c->drawRRect(rr, inkOf(mix(t.ink, t.panel2, hovered() ? 0.12f : 0.05f)));
    c->drawRRect(rr, line);
    const std::string id = fP.text("look.theme");
    drawThemePic(c, themeOf(id), SkRect::MakeXYWH(b.left() + 4, b.top(), 52, b.height()));
    lookText(c, x, themeName(fP, id), b.left() + 62, b.centerY() + 4.5f, 12.5f, t.ink, b.width() - 90, false, true);
    SkPaint v = penOf(t.lab, 1.6f);  // the arrow that says it opens
    const float cx = b.right() - 15, cy = b.centerY();
    SkPathBuilder a;
    a.moveTo(cx - 4.5f, cy - 2).lineTo(cx, cy + 2.5f).lineTo(cx + 4.5f, cy - 2);
    c->drawPath(a.detach(), v);
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down) { fDown = true; return true; }
    if (e.kind == PointerEvent::Up && std::exchange(fDown, false) && bounds().contains(p.x(), p.y())) {
      if (e.button == 1) {
        ui::MenuItem m;
        m.label = "Put back to the default";
        m.disabled = fP.isDefault("look.theme");
        m.run = [&q = fP] { q.reset("look.theme"); };
        const SkRect r = winRect();
        openMenu(*window(), {m}, {r.left() + p.x(), r.top() + p.y()});
      } else open();
      return true;
    }
    return e.kind == PointerEvent::Up;
  }
  bool key(const KeyEvent& e) override {
    if (e.key != Key::Enter && e.key != Key::Space && e.key != Key::Down) return false;
    open();
    return true;
  }
  void hoverChanged() override { invalidate(); }

 private:
  void open() {
    // the theme in use when the list opened comes back when the pointer leaves a row; a click makes the row's theme that one
    auto keep = std::make_shared<std::string>(fP.text("look.theme"));
    Prefs* q = &fP;
    std::vector<ui::MenuItem> items;
    std::vector<std::pair<std::string, std::string>> all;  // head, id
    const char* heads[] = {"Fortuan", "Like other software", "More"};
    for (int g = 0; g < 3; ++g) {
      for (auto& t : builtInThemes()) if (t.group == g) all.push_back({heads[g], t.id});
      if (g == 0) for (auto& o : ownThemes(fP)) all.push_back({"Your own", o.code});
    }
    std::string head;
    for (auto& [title, id] : all) {
      if (title != head) {
        ui::MenuItem h;
        h.head = true;
        h.label = head = title;
        items.push_back(h);
      }
      ui::MenuItem m;
      m.label = themeName(fP, id);
      m.check = true;
      m.checked = id == *keep;
      m.icon = [id = id](SkCanvas* c, SkPoint at, SkColor) {
        c->save();
        c->translate(at.x(), at.y());
        c->scale(0.5f, 0.5f);
        drawThemePic(c, themeOf(id), SkRect::MakeXYWH(-24, -14, 48, 28));
        c->restore();
      };
      auto wear = [q](const std::string& v) { if (q->text("look.theme") != v) q->set("look.theme", Json(v)); };
      m.hover = [keep, id = id, wear](bool on) { wear(on ? id : *keep); };
      m.preview = [id = id, wear] { wear(id); };
      m.run = [keep, id = id, wear] { *keep = id; wear(id); };
      items.push_back(std::move(m));
    }
    const SkRect r = winRect();
    openMenu(*window(), std::move(items), {r.left(), r.bottom() + 2});
  }
  Prefs& fP;
  bool fDown = false;
};

// ---- the pages of the tabs, and the order of the sections on each: THE place that says where a section stands (Ilja,
// 24 Dec 2026: "go through everything ... rearrange a lot of things to make more sense"; Live's and Bitwig's settings were
// looked at for it). A page is a list of the schema's section titles ("" = the rows before the first title), drawn in this
// order whatever the order of the rows in the schema is; two blocks of rows under the same title are one section. A tab
// with one line here is one page. A section nobody lists goes to the end of the last page of its tab, so a new section
// shows without a line in this table.
// own = a page that a part of the app draws itself (the playhead): only the sections named here are on it.
// What goes where: the size of everything is the first thing of the first tab; Look holds colours and what is drawn; a
// thing that a bar or a view of the window shows or hides is in Layout; what the sound card needs is on one page, what is
// set once and left alone comes after it.
struct SubDef { const char* tab; const char* name; std::vector<const char*> heads; bool own = false; };
const std::vector<SubDef>& subDefs() {
  static const std::vector<SubDef> v = {
      {"general", "", {"Size and motion", "When Fortuan starts", "Help on screen", "Notifications", "Updates", "Your settings"}},
      {"look", "Theme", {""}, true},
      {"look", "Clips and grid", {"Clips", "Note editor", "Arrangement grid", "Waveforms and drawings"}},
      {"look", "On screen", {"Measuring", "Preset picker"}},
      {"look", "Night and focus", {"Night", "OLED care", "Focus"}},
      {"layout", "", {"", "Map", "Visualizer", "Over the tracks", "Top bar and transport bar", "Track controls", "Floating extras"}},
      {"keys", "Keys", {"Your keyboard"}, true},
      {"keys", "Mouse tools", {"Mouse tools"}, true},
      {"keys", "Macro devices", {"Macro devices"}, true},
      {"arrange", "Arrangement", {"Grid", "Loop", "Live", "Zoom and scroll", "Time clock"}},
      {"arrange", "Playing and clips", {"Stop, solo and record", "New clips"}},
      {"arrange", "Playhead", {"Following the playhead", "Playhead marker", "Playhead line", "The playhead shows", "Playhead and mouse"}, true},
      {"audio", "Sound card", {"Sound card", "Recording input", "Recording delay", "Running now"}},
      {"audio", "Setups", {"Listening and Recording", "Interface and DAC"}},
      {"audio", "Listening and test", {"Listening", "Safe volume", "Test tone"}},
      {"midi", "Recording", {"Count-in and metronome", "Recording notes", "Where recording stops", "Recording automation"}},
      {"midi", "Capture and controllers", {"Capture", "Controllers"}},
      {"project", "", {"Current project", "New songs", "Autosave and backups", "Files", "Time Machine"}},
      {"export", "File", {"Preset", "File", "What to export"}},
      {"export", "Loudness and extras", {"Loudness", "The same file every time", "Extra files and name"}},
      {"performance", "", {"Drawing", "Sound engine", "Measure"}},
      {"developer", "", {"Workshop", "Help and repair"}},
  };
  return v;
}
std::vector<const SubDef*> subsOf(const std::string& tab) {
  std::vector<const SubDef*> v;
  for (auto& s : subDefs()) if (tab == s.tab) v.push_back(&s);
  return v;
}
// the page of a section title; the place among that page's sections (the table's order, unlisted ones after them)
std::pair<int, int> placeOf(const std::vector<const SubDef*>& subs, const std::string& head) {
  for (size_t i = 0; i < subs.size(); ++i)
    for (size_t k = 0; k < subs[i]->heads.size(); ++k)
      if (head == subs[i]->heads[k]) return {(int)i, (int)k};
  int last = (int)subs.size() - 1;
  while (last > 0 && subs[last]->own) --last;
  return {head.empty() ? 0 : last, 1000};
}

struct Sec {
  std::string title;
  std::vector<const SettingRow*> rows;
  int order = 0;
};
bool shownRow(const SettingTab& t, const SettingRow& r) {
  return !(t.id == "layout" && (r.id == "layout.order" || r.id == "layout.headersRight"));  // the picture and the presets are these two
}
std::vector<Sec> sectionsOf(const SettingTab& t, int sub) {
  const auto subs = subsOf(t.id);
  std::vector<Sec> all;
  all.push_back({});
  size_t cur = 0;  // the section the next rows belong to: a title met a second time goes on with its first block
  for (auto& r : t.rows) {
    if (r.kind == SettingRow::Header) {
      for (cur = 1; cur < all.size() && all[cur].title != r.label;) ++cur;
      if (cur == all.size()) all.push_back({r.label, {}, 0});
      continue;
    }
    if (shownRow(t, r)) all[cur].rows.push_back(&r);
  }
  std::vector<Sec> out;
  int n = 0;
  for (auto& s : all) {
    if (s.rows.empty()) continue;
    const auto at = subs.empty() ? std::pair<int, int>{0, 0} : placeOf(subs, s.title);
    if (at.first != sub) continue;
    s.order = at.second * 1000 + n++;
    out.push_back(std::move(s));
  }
  std::stable_sort(out.begin(), out.end(), [](const Sec& a, const Sec& b) { return a.order < b.order; });
  return out;
}

// ---- how wide a row wants to be: short sections stand side by side, so a row must fit half a page (name in up to two
// lines beside its control) for its section to be one of those
std::string shownName(const SettingRow& r) {
  const std::string s = settingPicName(r.id);
  return s.empty() ? r.label : s;
}
std::vector<std::pair<std::string, std::string>> shortOptions(const SettingRow& r) {
  auto o = optionsOf(r);
  for (auto& q : o) {
    const std::string n = settingPicName(r.id + "=" + q.first);
    if (!n.empty()) q.second = n;
  }
  return o;
}
float controlWidth(const SettingRow& r) {
  switch (r.kind) {
    case SettingRow::Toggle: return 30;
    case SettingRow::Choice: {
      if (r.id == "look.theme") return 214;
      const auto o = shortOptions(r);
      if (sideBySide(r, o)) return SegRow::widthOf(o);
      size_t longest = 8;
      for (auto& q : o) longest = std::max(longest, letters(q.second));  // the button says the short name
      return std::min(330.f, 6.6f * (float)longest + 34);
    }
    case SettingRow::Slider: return r.id == "look.zoom" ? 230 : 150;
    case SettingRow::Number: return 84;
    case SettingRow::Text: return 150;
    case SettingRow::Action: return 6.8f * (float)letters(r.options.empty() ? std::string("Open…") : r.options[0]) + 24;
    case SettingRow::Info: return 150;
    default: return 0;
  }
}
// the narrowest a row can be: picture, name on up to two lines, control
float nameMin(const SettingRow& r) {
  const std::string s = shownName(r);
  size_t n = 0, longest = 0, cur = 0;
  for (unsigned char ch : s) {
    if ((ch & 0xC0) == 0x80) continue;
    ++n;
    if (ch == ' ') { longest = std::max(longest, cur); cur = 0; } else ++cur;
  }
  longest = std::max(longest, cur);
  return 6.2f * (float)(n <= 14 ? n : std::max(longest, (n + 1) / 2 + 3)) + 4;
}
float rowNeeds(const SettingRow& r) { return kStripW + kStripGap + nameMin(r) + 8 + controlWidth(r) + 8; }
constexpr float kPageW = 654;     // both columns together, at the full width of the window
constexpr float kHalfMost = 322;  // half a page of the window at its full width
bool fitsHalf(const SettingRow& r) {
  if (settingLive().count(r.id) && settingLive()[r.id].hint) return false;  // a line that tells what is going on needs room
  if (settingNotes().count(r.id)) return false;
  return rowNeeds(r) <= kHalfMost;
}

// ---- the small picture of a row, in its place at the left of the row
void pictogram(SkCanvas* c, const Ctx& x, const SettingRow& r, const Prefs& p, const SkRect& cell, bool lit) {
  const Theme& t = x.th;
  const float cx = cell.centerX(), cy = cell.centerY();
  std::string key;
  if (r.kind == SettingRow::Toggle || r.kind == SettingRow::Action) key = r.id;
  else if (r.kind == SettingRow::Choice) key = r.id + "=" + p.text(r.id);
  if (r.id == "look.theme") {
    c->save();
    c->translate(cx, cy);
    c->scale(0.66f, 0.66f);
    drawThemePic(c, themeOf(p.text("look.theme")), SkRect::MakeXYWH(-24, -14, 48, 28));
    c->restore();
    return;
  }
  if (r.id.rfind("mixer.", 0) == 0) {  // the Mixer's own pictures (mixer/mixer_look)
    static const std::map<std::string, std::string> looks = {
        {"mixer.peakHold", "hold"}, {"mixer.levelWells", "levels"}, {"mixer.pinMaster", "pinMaster"}, {"mixer.clipFlash", "clipFlash"},
        {"mixer.groupBand", "groupBand"}, {"mixer.effectSigns", "effectSigns"}, {"mixer.impact", "impact"}, {"mixer.sendsOnOpen", "sendsOnOpen"}, {"mixer.compact", "width.compact"}};
    std::string look;
    if (auto it = looks.find(r.id); it != looks.end()) look = it->second;
    else if (r.id == "mixer.meterBallistics") look = "speed." + p.text(r.id);
    else if (r.id == "mixer.names") look = "names." + p.text(r.id);
    else if (r.id == "mixer.tileLook") look = "tiles." + std::to_string(tileLookOf(p.text(r.id)));
    else if (r.id == "mixer.panControl") look = "pan." + p.text(r.id);
    else if (r.id == "mixer.stereoPicture") look = "scope." + std::to_string(PicView::scopeOf(p.text(r.id)));
    else if (r.id == "mixer.sendMode") look = "send." + p.text(r.id);
    if (!look.empty()) {
      c->save();
      c->translate(cx, cy);
      c->scale(0.72f, 0.72f);
      drawMixerLook(c, x, look, SkRect::MakeXYWH(-24, -15, 48, 30), lit);
      c->restore();
      return;
    }
  }
  if (key.empty() || !hasSettingPic(key)) key = r.id;  // a number, a bar, a list or a text with a picture of its own
  if (hasSettingPic(key)) {
    c->save();
    c->translate(cx, cy);
    c->scale(0.78f, 0.78f);
    drawSettingPic(c, x, key, SkRect::MakeXYWH(-24, -14, 48, 28), lit);
    c->restore();
    return;
  }
  const SkColor hi = withAlpha(t.lab, lit ? 0.9f : 0.45f), lo = withAlpha(t.mut, 0.55f);
  switch (r.kind) {
    case SettingRow::Slider: {  // a small gauge at the value
      const double v = p.number(r.id);
      const float k = r.hi > r.lo ? std::clamp((float)((v - r.lo) / (r.hi - r.lo)), 0.f, 1.f) : 0, l = cx - 12, e = cx + 12;
      c->drawLine(l, cy, e, cy, penOf(lo, 3));
      if (k > 0.01f) c->drawLine(l, cy, l + (e - l) * k, cy, penOf(t.accent, 3));
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(l + (e - l) * k - 1.2f, cy - 5, l + (e - l) * k + 1.2f, cy + 5), ui::markCorner(1.2f), ui::markCorner(1.2f)), inkOf(t.ink));
      break;
    }
    case SettingRow::Number: {  // up and down
      SkPathBuilder b;
      b.moveTo(cx - 4, cy - 2).lineTo(cx, cy - 6).lineTo(cx + 4, cy - 2);
      b.moveTo(cx - 4, cy + 2).lineTo(cx, cy + 6).lineTo(cx + 4, cy + 2);
      c->drawPath(b.detach(), penOf(hi, 1.5f));
      break;
    }
    case SettingRow::Choice: {
      const auto o = optionsOf(r);
      const std::string v = p.text(r.id);
      std::string said = v;
      int at = 0;
      for (size_t i = 0; i < o.size(); ++i) if (o[i].first == v) { at = (int)i; said = o[i].second; }
      if (r.id == "audio.output") {  // where the sound goes: a loudspeaker
        SkPathBuilder b;
        b.moveTo(cx - 9, cy - 3).lineTo(cx - 5, cy - 3).lineTo(cx, cy - 7).lineTo(cx, cy + 7).lineTo(cx - 5, cy + 3).lineTo(cx - 9, cy + 3).close();
        c->drawPath(b.detach(), inkOf(hi));
        c->drawArc(SkRect::MakeLTRB(cx - 3, cy - 4, cx + 5, cy + 4), -55, 110, false, penOf(t.accent, 1.5f));
        c->drawArc(SkRect::MakeLTRB(cx - 5, cy - 8, cx + 10, cy + 8), -50, 100, false, penOf(withAlpha(t.accent, 0.6f), 1.5f));
        break;
      }
      if (r.id == "audio.input") {  // where it comes from: a microphone
        c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(cx - 3, cy - 8, cx + 3, cy + 2), ui::ctlCorner(3), ui::ctlCorner(3)), inkOf(hi));
        c->drawArc(SkRect::MakeLTRB(cx - 6, cy - 5, cx + 6, cy + 5), 0, 180, false, penOf(t.accent, 1.5f));
        c->drawLine(cx, cy + 5, cx, cy + 8, penOf(t.accent, 1.5f));
        c->drawLine(cx - 3.5f, cy + 8, cx + 3.5f, cy + 8, penOf(t.accent, 1.5f));
        break;
      }
      if (r.id == "keys.set") {  // two keycaps change places
        for (int i = 0; i < 2; ++i) c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(cx - 15 + i * 17, cy - 3, 13, 11), ui::markCorner(2.5f), ui::markCorner(2.5f)), i ? inkOf(t.accent) : penOf(hi, 1.3f));
        c->drawArc(SkRect::MakeLTRB(cx - 8, cy - 11, cx + 8, cy + 1), 200, 130, false, penOf(hi, 1.3f));
        c->drawLine(cx + 5.8f, cy - 8.6f, cx + 6.6f, cy - 5.2f, penOf(hi, 1.3f));
        c->drawLine(cx + 3.2f, cy - 6.2f, cx + 6.6f, cy - 5.2f, penOf(hi, 1.3f));
        break;
      }
      // a short value is the picture itself, as on the rows with a picture of their own ("Auto", "24 bit"); a key to hold
      // is a keycap
      const bool key = r.id.size() > 3 && r.id.compare(r.id.size() - 3, 3, "Key") == 0;
      if (const size_t plus = said.find(" + "); key && plus != std::string::npos && said.find(" + ", plus + 1) == std::string::npos) {  // two keys together
        for (int i = 0; i < 2; ++i) {
          const float X = cx + (i ? 10.5f : -10.5f);
          c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(X - 9.5f, cy - 8, X + 9.5f, cy + 8), ui::ctlCorner(3.5f), ui::ctlCorner(3.5f)), penOf(lo, 1.2f));
          lookText(c, x, i ? said.substr(plus + 3) : said.substr(0, plus), X, cy + 2.8f, 7.5f, withAlpha(t.ink, 0.95f), 17, true, true);
        }
        break;
      }
      if (letters(said) <= (key ? 5u : 6u) && !said.empty()) {
        if (key) c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(cx - 16, cy - 8, cx + 16, cy + 8), ui::ctlCorner(3.5f), ui::ctlCorner(3.5f)), penOf(lo, 1.2f));
        lookText(c, x, said, cx, cy + 3.6f, letters(said) > 4 ? 9.f : 10.f, withAlpha(t.ink, lit ? 0.95f : 0.5f), kStripW - 6, true, true);
        break;
      }
      // else a short list, the chosen line lit
      const int n = (int)std::clamp<size_t>(o.size(), 3, 4), sel = o.size() <= 4 ? at : (int)std::lround(at * 3.0 / std::max<size_t>(1, o.size() - 1));
      for (int i = 0; i < n; ++i) {
        const float y = cy + (i - (n - 1) / 2.f) * 4.6f;
        c->drawLine(cx - 10, y, cx + (i == sel ? 6 : 2), y, penOf(i == sel ? t.accent : lo, 2));
      }
      SkPathBuilder b;
      b.moveTo(cx + 8, cy - 1.5f).lineTo(cx + 11, cy + 1.5f).lineTo(cx + 14, cy - 1.5f);
      c->drawPath(b.detach(), penOf(hi, 1.3f));
      break;
    }
    case SettingRow::Text: {  // a line of writing and the caret
      c->drawLine(cx - 10, cy + 4, cx + 4, cy + 4, penOf(lo, 2));
      c->drawLine(cx + 8, cy - 6, cx + 8, cy + 6, penOf(hi, 1.5f));
      break;
    }
    case SettingRow::Action: {  // something opens or runs
      SkPathBuilder b;
      b.moveTo(cx - 8, cy).lineTo(cx + 6, cy).moveTo(cx + 2, cy - 4.5f).lineTo(cx + 7, cy).lineTo(cx + 2, cy + 4.5f);
      c->drawPath(b.detach(), penOf(hi, 1.6f));
      break;
    }
    case SettingRow::Info: {  // a read-out: a small lamp
      c->drawCircle(cx, cy, 5, penOf(lo, 1.3f));
      c->drawCircle(cx, cy, 2.2f, inkOf(t.ok));
      break;
    }
    default: {  // a switch without a picture of its own: a lamp
      c->drawCircle(cx, cy, 4, lit ? inkOf(t.accent) : penOf(lo, 1.3f));
      break;
    }
  }
}

// ---- one section: its title and its rows, a hair-thin line between any two
class Section : public View {
 public:
  // more = the second half of a long section, beside its first half: the room of the title, no title
  Section(const std::string& title, Prefs& p, bool more = false) : fTitle(title), fP(p), fMore(more) {
    gap(0);
    YGNodeStyleSetMinWidth(node(), 0);
    if (!title.empty()) {
      View* h = add<View>();
      h->height(22);
      YGNodeStyleSetPadding(h->node(), YGEdgeLeft, 6);
      if (!more) h->add<Label>(title, 2, Label::Ink, 600)->lines(1);
    }
    live().insert(this);
  }
  ~Section() override { live().erase(this); }
  static std::set<const View*>& live() { static std::set<const View*> s; return s; }  // see liveNames()
  // the row's name joins the name column of the sections that stand in this column of the page
  void took(View* row, const SettingRow* r) {
    fRows.push_back({row, r, nameOfRow(row)});
    if (!fNames && parent())
      for (auto& k : parent()->children())
        if (Section* q = live().count(k.get()) ? static_cast<Section*>(k.get()) : nullptr; q && q != this && q->fNames) { fNames = q->fNames; break; }
    if (!fNames) fNames = std::make_shared<NameGroup>();
    if (NameLabel* n = fRows.back().name) n->join(fNames);
  }
  void shareNames(std::shared_ptr<NameGroup> g) { fNames = std::move(g); }  // before its rows: the column of names of the whole page
  bool empty() const { return fRows.empty(); }
  std::string describe() const override { return fTitle.empty() ? std::string("Settings section") : "Section " + fTitle + (fMore ? ", more" : ""); }
  bool hitSelf(SkPoint) const override { return false; }
  void paint(SkCanvas* c, const Ctx& x) override {
    if (fRows.empty()) return;
    const Theme& t = x.th;
    const float w = bounds().width();
    bool first = true;
    const View* under = window() ? window()->hovered() : nullptr;
    for (auto& [v, r, name] : fRows) {
      if (v->hidden()) continue;
      const SkRect f = v->frame();
      if (!std::exchange(first, false)) c->drawRect(SkRect::MakeLTRB(kStripW + kStripGap, f.top() - 0.5f, w - 6, f.top() + 0.5f), inkOf(withAlpha(t.ink, 0.055f)));
      bool hot = false;  // the picture wakes with its row
      for (const View* q = under; q && !hot; q = q->parent()) hot = q == v;
      // the picture stands at the height of the name, also where the row is taller than one line
      const float y = name ? name->winRect().centerY() - winRect().top() : f.centerY();
      const bool lit = r->kind != SettingRow::Toggle || fP.flag(r->id);
      const SkRect cell = SkRect::MakeLTRB(2, y - kRowH / 2, 2 + kStripW, y + kRowH / 2);
      if (hot) c->save();
      else c->saveLayerAlphaf(&cell, 0.76f);
      c->translate(cell.centerX(), y);
      c->scale(0.86f, 0.86f);
      c->translate(-cell.centerX(), -y);
      pictogram(c, x, *r, fP, cell, lit);
      c->restore();
    }
  }

 private:
  std::string fTitle;
  Prefs& fP;
  bool fMore;
  struct Row { View* view; const SettingRow* row; NameLabel* name; };
  std::vector<Row> fRows;
  std::shared_ptr<NameGroup> fNames;
};

// ---- the page
class VisualPage : public View {
 public:
  VisualPage(const SettingTab& t, int sub, Prefs& p, const std::function<View*(View*, const SettingRow&)>& addRow) : fP(p) {
    gap(16);
    const auto subs = subsOf(t.id);
    if (t.id == "layout" && sub == 0) {  // the window itself: its blocks are dragged in the picture
      View* card = add<View>();
      card->gap(7);
      lookHead(card, "Arrange the window", [&p] { return layoutPresetName(p); }, true);
      addLayoutPreview(card, p);
    }
    const std::vector<Sec> secs = sectionsOf(t, sub);
    // every section that begins at the page's left edge shares one column of names, so the controls down the page begin on
    // one line, whether a section has the whole width or half of it
    const auto names = std::make_shared<NameGroup>();
    View* rightCol = nullptr;
    // rows [from, until) of a section; more = its second half beside the first
    auto make = [&](View* to, const Sec& s, size_t from = 0, size_t until = 1000, bool more = false) {
      Section* q = to->add<Section>(s.title, p, more);
      if (!more && to != rightCol) q->shareNames(names);
      for (size_t n = from; n < std::min(until, s.rows.size()); ++n) q->took(addRow(q, *s.rows[n]), s.rows[n]);
    };
    auto half = [](const Sec& s) {
      for (const SettingRow* r : s.rows) if (!fitsHalf(*r)) return false;
      return true;
    };
    auto tall = [](const Sec& s) { return (s.title.empty() ? 0.f : 22.f) + kRowH * (float)s.rows.size() + 14; };
    for (size_t i = 0; i < secs.size();) {
      size_t j = i;
      while (j < secs.size() && half(secs[j])) ++j;
      const bool alone = j - i == 1;
      if (j == i || (alone && secs[i].rows.size() < 6)) {  // a wide section, or a short one with no neighbour: the whole width
        make(this, secs[i]);
        ++i;
        continue;
      }
      // short sections side by side: the left column is filled first, to about half of their height together. A long one
      // with no neighbour stands beside itself: its second half in the right column
      float all = 0, left = 0;
      for (size_t k = i; k < j; ++k) all += tall(secs[k]);
      View* band = add<View>();
      band->row().wrap().gap(18);
      View* cols[2];
      float need[2] = {260, 260};
      std::set<size_t> inRight;  // the sections of the right column
      for (View*& col : cols) {
        col = band->add<View>();
        col->gap(14).grow(1).shrink(1);
      }
      rightCol = cols[1];
      if (alone) {
        const size_t n = secs[i].rows.size(), h = (n + 1) / 2;
        make(cols[0], secs[i], 0, h);
        make(cols[1], secs[i], h, n, true);
        for (size_t q = 0; q < n; ++q) need[q >= h] = std::max(need[q >= h], rowNeeds(*secs[i].rows[q]));
      } else {
        bool right = false;
        for (size_t k = i; k < j; ++k) {
          right = right || (k > i && (k + 1 == j || left + tall(secs[k]) / 2 > all / 2));
          make(cols[right], secs[k]);
          if (right) inRight.insert(k);
          if (!right) left += tall(secs[k]);
          for (const SettingRow* r : secs[k].rows) need[right] = std::max(need[right], rowNeeds(*r));
        }
      }
      // room for the widest name with the widest control behind it, so that no control has to leave the line the others begin
      // on; what is left over at the full window is shared out when there is not enough for both
      float want[2] = {need[0], need[1]};
      for (int q = 0; q < 2; ++q) {
        float n = 0, k = 0;
        for (size_t s = q ? i : 0; s < (q ? j : secs.size()); ++s)
          for (size_t l = 0; l < secs[s].rows.size(); ++l) {
            const SettingRow& r = *secs[s].rows[l];
            const bool here = s >= i && s < j && (alone ? (l >= (secs[s].rows.size() + 1) / 2) == (q == 1) : (inRight.count(s) > 0) == (q == 1));
            if (here) k = std::max(k, controlWidth(r));
            if (here || (q == 0 && (s < i || s >= j))) n = std::max(n, std::min(kNameMost, 6.2f * (float)letters(shownName(r))));
          }
        want[q] = std::max(want[q], kStripW + kStripGap + n + 8 + k + 8);
      }
      const float spare = kPageW - need[0] - need[1], more = want[0] - need[0] + want[1] - need[1];
      if (more > 0 && spare > 0)
        for (int q = 0; q < 2; ++q) need[q] += (want[q] - need[q]) * std::min(1.f, spare / more);
      for (int q = 0; q < 2; ++q) {  // a window too narrow for both: the second column goes under the first
        YGNodeStyleSetFlexBasis(cols[q]->node(), need[q]);
        YGNodeStyleSetMinWidth(cols[q]->node(), need[q]);
      }
      i = j;
    }
    fObs = p.observe([this](const std::string&) { invalidate(); });
  }
  ~VisualPage() override { fP.unobserve(fObs); }
  std::string describe() const override { return "Settings page in pictures"; }

 private:
  Prefs& fP;
  int fObs = 0;
};

}  // namespace

// the program is built without run-time type information: a view is known to be a name (or a section) by its address
// among the live ones, which each of them enters when it is made and leaves when it goes
static std::set<const View*>& liveNames() { static std::set<const View*> s; return s; }
NameLabel::NameLabel(std::string text, int size, Role role) : Label(std::move(text), size, role) { liveNames().insert(this); }
NameLabel::~NameLabel() {
  liveNames().erase(this);
  if (!fGroup) return;
  auto& v = fGroup->names;
  v.erase(std::remove(v.begin(), v.end(), this), v.end());
  fGroup->w = -1;
}
void NameLabel::join(std::shared_ptr<NameGroup> g) {
  if (g == fGroup) return;
  if (fGroup) { auto& v = fGroup->names; v.erase(std::remove(v.begin(), v.end(), this), v.end()); fGroup->w = -1; }
  fGroup = std::move(g);
  if (fGroup) { fGroup->names.push_back(this); fGroup->w = -1; }
}
void NameLabel::themeChanged() {
  Label::themeChanged();
  if (fGroup) fGroup->w = -1;
}
SkSize NameLabel::measure(float maxW, bool wExact, float maxH, bool hExact) {
  if (!fGroup || wExact) return Label::measure(maxW, wExact, maxH, hExact);
  const float col = fGroup->width();
  if (col <= 0) return Label::measure(maxW, wExact, maxH, hExact);
  const float w = std::min(maxW, col);  // a narrow window squeezes the column: the name breaks then
  return {w, Label::measure(w, true, maxH, hExact).height()};
}
NameLabel* nameOfRow(View* row) {
  std::function<NameLabel*(View*, int)> in = [&](View* v, int deep) -> NameLabel* {
    for (auto& k : v->children()) {
      if (liveNames().count(k.get())) return static_cast<NameLabel*>(k.get());
      if (deep > 0) if (NameLabel* n = in(k.get(), deep - 1)) return n;
    }
    return nullptr;
  };
  return in(row, 2);
}

// ---- SegRow
SegRow::SegRow(std::vector<std::pair<std::string, std::string>> opts, std::string said, std::function<void(const std::string&)> pick, float h)
    : fSaid(std::move(said)), fPick(std::move(pick)) {
  row().padding(2);
  height(h);
  shrink(0);
  for (auto& o : opts) add<Seg>(this, o.first, o.second);
}
void SegRow::setValue(const std::string& v) {
  if (v == fValue) return;
  fValue = v;
  invalidate();
}
bool sideBySide(const SettingRow& r, const std::vector<std::pair<std::string, std::string>>& opts) {
  return !settingChoices().count(r.id) && r.id != "mixer.tileLook" && SegRow::fits(opts);
}
bool SegRow::fits(const std::vector<std::pair<std::string, std::string>>& opts) {
  if (opts.size() < 2 || opts.size() > 5) return false;
  size_t all = 0;
  for (auto& o : opts) {
    const size_t n = letters(o.second);
    if (n > 16) return false;
    all += n;
  }
  return all <= 30;
}
float SegRow::widthOf(const std::vector<std::pair<std::string, std::string>>& opts) {
  float w = 4;
  for (auto& o : opts) w += segW(o.second);
  return w;
}
void SegRow::paint(SkCanvas* c, const Ctx& x) {
  const float rad = std::min(5.f, x.th.radiusL);
  if (quiet) { c->drawRRect(SkRRect::MakeRectXY(bounds(), rad, rad), inkOf(quietFace(x.th))); return; }
  drawWell(c, x.th, SkRRect::MakeRectXY(bounds(), rad, rad), x.th.light ? pageC(0xff0b0c10) : mix(x.th.display, SK_ColorBLACK, 0.35f));
}

std::vector<std::string> settingSubPages(const std::string& tab) {
  std::vector<std::string> v;
  const auto subs = subsOf(tab);
  if (subs.size() > 1) for (const SubDef* s : subs) v.push_back(s->name);  // one line in the table: the tab is one page
  return v;
}
int settingSubPage(const std::string& tab, const std::string& rowId) {
  const auto subs = subsOf(tab);
  if (subs.size() < 2) return 0;
  for (auto& t : settingsSchema()) {
    if (t.id != tab) continue;
    std::string head;
    for (auto& r : t.rows) {
      if (r.kind == SettingRow::Header) head = r.label;
      else if (r.id == rowId) return placeOf(subs, head).first;
    }
  }
  return 0;
}

View* addThemeDrop(View* to, Prefs& p) { return to->add<ThemeDrop>(p); }

View* addStripSection(View* to, const std::string&, const std::string& title, const std::vector<const char*>& ids, Prefs& p,
                      const std::function<View*(View*, const SettingRow&)>& addRow) {
  Section* q = to->add<Section>(title, p);
  for (const char* id : ids)
    if (const SettingRow* r = findSetting(id)) q->took(addRow(q, *r), r);
  return q;
}

void addVisualPage(View* page, const SettingTab& t, int sub, Prefs& p, const std::function<View*(View*, const SettingRow&)>& addRow) {
  page->add<VisualPage>(t, sub, p, addRow);
}

}  // namespace fn::frame
