#include "frame/settings.h"
#include "core/ui/win_tab.h"
#include "frame/settings_backup.h"
#include "frame/settings_look.h"
#include "plugins/settings_page.h"
#include "frame/axolotl.h"
#include "frame/splash.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"
#include "yoga/Yoga.h"

namespace fn::frame {
using namespace ui;

std::map<std::string, int>& inputChannels() {
  static std::map<std::string, int> m;
  return m;
}
std::map<std::string, std::vector<std::string>>& settingChoices() {
  static std::map<std::string, std::vector<std::string>> m;
  return m;
}
std::map<std::string, std::function<std::string()>>& settingNotes() {
  static std::map<std::string, std::function<std::string()>> n;
  return n;
}
std::map<std::string, SettingLive>& settingLive() { static std::map<std::string, SettingLive> m; return m; }
std::function<void()>& settingsClosed() { static std::function<void()> f; return f; }
std::map<std::string, std::function<void(ui::View*)>>& settingsExtra() { static std::map<std::string, std::function<void(ui::View*)>> m; return m; }

static const std::vector<std::string>& optionsOf(const SettingRow& r) {
  auto it = settingChoices().find(r.id);
  return it == settingChoices().end() ? r.options : it->second;
}

std::vector<std::pair<const SettingTab*, const SettingRow*>> searchSettings(const std::string& q) {
  std::vector<std::pair<const SettingTab*, const SettingRow*>> r;
  auto low = [](std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; };
  std::string needle = low(q);
  for (auto& t : settingsSchema())
    for (auto& row : t.rows) {
      if (row.kind == SettingRow::Header) continue;
      std::string hay = low(row.label + " " + row.hint + " " + row.keywords + " " + t.title);
      if (hay.find(needle) != std::string::npos) r.push_back({&t, &row});
    }
  return r;
}

static std::string valueText(const SettingRow& r, const Json& v) {
  char b[48];
  switch (r.kind) {
    case SettingRow::Toggle: return v.boolean() ? "on" : "off";
    case SettingRow::Choice:
      if (r.id == "look.theme") return Theme::load(v.str()).name;
      for (auto& o : optionsOf(r)) {
        size_t bar = o.find('|');
        if (o.substr(0, bar) == v.str()) return bar == std::string::npos ? o : o.substr(bar + 1);
      }
      return v.str();
    case SettingRow::Slider: case SettingRow::Number:
      std::snprintf(b, sizeof b, std::fabs(r.step - std::round(r.step)) < 1e-9 ? "%.0f" : "%.2f", v.num());
      return std::string(b) + r.unit;
    default: return v.str();
  }
}

std::string settingName(const std::string& id) {
  if (id == "workshop.commands") return "Workshop › Your shortcuts, macros and toolbar";
  if (id.rfind("ui.hide.", 0) == 0) return "Hidden control: " + id.substr(8);
  if (id.rfind("ui.name.", 0) == 0) return "Renamed control: " + id.substr(8);
  if (id == "ui.extras") return "Extra parts of the transport bar";
  if (id == "auto.shapes") return "Your automation shapes";
  if (id.rfind("ui.order.", 0) == 0) return "Order of the buttons: " + id.substr(9);
  for (auto& t : settingsSchema()) for (auto& row : t.rows) if (row.id == id) return t.title + " › " + row.label;
  return id;
}
std::string settingText(const std::string& id, const Json& v) {
  if (id == "workshop.commands") return "your own";
  if (id == "auto.shapes") return std::to_string(std::count(v.str().begin(), v.str().end(), '\n'));
  if (id.rfind("ui.hide.", 0) == 0) return v.str() == "1" ? "hidden" : "shown";
  if (id == "ui.extras") return v.str().empty() ? "none" : std::to_string(1 + std::count(v.str().begin(), v.str().end(), ','));
  if (id.rfind("ui.order.", 0) == 0) return v.str().empty() ? "as it came" : "changed";
  if (id.rfind("ui.name.", 0) == 0) return v.str().empty() ? "its own name" : "“" + v.str() + "”";
  const SettingRow* r = findSetting(id);
  std::string s = r ? valueText(*r, v) : v.type == Json::Bool ? (v.b ? "on" : "off") : v.type == Json::Str ? v.s : v.dump();
  if (s.empty()) return "empty";
  return s;
}

std::vector<std::string> describeChanges(const Prefs& p) {
  std::vector<std::string> out;
  for (auto& id : p.changedIds()) {
    const SettingRow* r = findSetting(id);
    if (!r && id.rfind("arrange.", 0) == 0) continue;    // the tool and drag mode picked in the top bar
    if (!r && ownData(p, id)) continue;
    if (id.rfind("ui.hide.", 0) == 0) { out.push_back("Hidden control: " + id.substr(8)); continue; }
    if (id.rfind("ui.name.", 0) == 0) { out.push_back("Renamed control: " + id.substr(8) + ", now " + p.text(id)); continue; }
    out.push_back(settingName(id) + ": " + settingText(id, p.get(id)));
  }
  return out;
}

namespace {

std::vector<std::pair<std::string, std::string>> choices(const SettingRow& r) {
  std::vector<std::pair<std::string, std::string>> o;
  if (r.id == "look.theme") {
    for (auto& id : Theme::ids()) o.push_back({id, Theme::load(id).name});
    return o;
  }
  for (auto& s : optionsOf(r)) {
    size_t bar = s.find('|');
    o.push_back({s.substr(0, bar), bar == std::string::npos ? s : s.substr(bar + 1)});
  }
  return o;
}

// one row: label + hint on the left, the control on the right, ↺ when the value is not the default
class RowView : public View {
 public:
  RowView(const SettingRow& r, Prefs& p, std::function<void(const std::string&)> run, const std::string& tabTitle)
      : fRow(r), fPrefs(p) {
    row().alignItems(1).gap(12).padding(7, 4);
    View* left = add<View>();
    left->grow().shrink(1).gap(1);
    auto* l = left->add<Label>(r.label, 3, Label::Ink);
    l->lines(2);
    fTabTitle = tabTitle;
    if (auto it = settingLive().find(r.id); it != settingLive().end()) fLive = &it->second;
    std::string h = hintText();
    if (auto note = settingNotes().find(r.id); note != settingNotes().end()) { fNote = note->second; h = fNote(); }
    if (!h.empty() || (fLive && fLive->hint)) { fHint = left->add<Label>(h, 1, Label::Mut); fHint->lines(fLive && fLive->hint ? 8 : 2); }
    fReset = add<Button>("↺", [this] { fPrefs.reset(fRow.id); });
    fReset->tip = "Put back to the default";
    View* ctl = add<View>();
    ctl->row().alignItems(1).gap(8);
    switch (r.kind) {
      case SettingRow::Toggle:
        fToggle = ctl->add<Toggle>(false, [this](bool on) { fPrefs.set(fRow.id, Json(on)); });
        break;
      case SettingRow::Choice:
        if (inlineChoices(r)) {  // two to four short choices: all in sight, one click
          ctl->gap(3);
          for (auto& o : choices(r)) {
            Button* b = ctl->add<Button>(o.second, [this, v = o.first] { fPrefs.set(fRow.id, Json(v)); });
            fSegs.push_back({o.first, b});
          }
          break;
        }
        fChoice = ctl->add<Button>("", [this] { openChoices(); });
        fChoice->minWidth(150);
        break;
      case SettingRow::Slider:
        fSlider = ctl->add<Slider>(150.f);
        fSlider->onChange = [this](float v) {
          fPrefs.set(fRow.id, Json(sliderAt(v)));
          sync();  // the knob sits on the step, also when the value stayed the same
        };
        if (r.id == "look.zoom") {  // Ilja 22 Dec 2026: sized live, the slider moves away under the mouse
          fSlider->onRelease = true;
          fSlider->onDrag = [this](float v) { fValue->setText(valueText(fRow, Json(sliderAt(v)))); };
        }
        fSlider->defaultValue = (float)((r.def.num() - r.lo) / (r.hi - r.lo));
        fValue = ctl->add<Label>("", 2, Label::Unit);
        fValue->mono();
        fValue->width(92);
        fValue->lines(1);
        break;
      case SettingRow::Number:
        fNumber = ctl->add<NumberField>(r.def.num(), r.lo, r.hi, r.unit, fabs(r.step - std::round(r.step)) < 1e-9 ? 0 : 2);
        fNumber->step = r.step;
        fNumber->onChange = [this](double v) { fPrefs.set(fRow.id, Json(v)); };
        fNumber->minWidth(84);
        break;
      case SettingRow::Text:
        fText = ctl->add<TextField>("", "default", 190.f);
        fText->onChange = [this](const std::string& s) { fPrefs.set(fRow.id, Json(s)); };
        break;
      case SettingRow::Action:
        fAction = ctl->add<Button>(fLive && fLive->button ? fLive->button() : r.options.empty() ? std::string("Open…") : r.options[0], [run, id = r.id] { if (run) run(id); });
        break;
      case SettingRow::Info:
        ctl->shrink(1);
        fValue = ctl->add<Label>(fLive && fLive->value ? fLive->value() : "", 2, Label::Lab);
        fValue->lines(2);
        break;
      default: break;
    }
    sync();
  }
  // the control shows the stored value (called after any change, also from outside)
  void sync() {
    Json v = fPrefs.get(fRow.id);
    if (fNote && fHint) { const std::string n = fNote(); if (fHint->text() != n) fHint->setText(n); }
    if (fToggle && fToggle->on() != v.boolean()) fToggle->setOn(v.boolean(), false);
    for (auto& s : fSegs) s.second->setOn(s.first == v.str());
    if (fChoice) fChoice->setText(valueText(fRow, v) + "  ▾");
    if (fSlider && !fSlider->dragging()) {
      float f = (float)((v.num() - fRow.lo) / (fRow.hi - fRow.lo));
      if (fRow.def.num() < fRow.lo) fSlider->defaultValue = std::clamp(f, 0.f, 1.f);  // a value read from elsewhere has no default
      if (std::fabs(fSlider->value() - f) > 1e-4f) fSlider->setValue(f);
      std::string t = valueText(fRow, v);
      if (fValue->text() != t) fValue->setText(t);
    }
    if (fNumber && !fNumber->editing() && fNumber->value() != v.num()) fNumber->setValue(v.num());
    if (fText && fText->value() != v.str() && window() && window()->focused() != fText) fText->setValue(v.str());
    syncLive();
    fReset->setHidden(!hasValue(fRow) || fPrefs.isDefault(fRow.id));
  }
  bool live() const { return fLive != nullptr; }
  void syncLive() {
    if (!fLive) return;
    auto put = [](Label* l, const std::string& s) { if (l && l->text() != s) l->setText(s); };
    if (fRow.kind == SettingRow::Info && fLive->value) put(fValue, fLive->value());
    if (fLive->hint) put(fHint, hintText());
    if (fAction && fLive->button) { std::string t = fLive->button(); if (t != fButton) fAction->setText(fButton = t); }
  }
  const SettingRow& setting() const { return fRow; }
  std::string describe() const override { return fRow.label; }
  void paint(SkCanvas* c, const Ctx& x) override {  // a hairline between rows (the flat look)
    if (last) return;
    SkRect b = bounds();
    c->drawRect(SkRect::MakeLTRB(4, b.bottom() - 1, b.right() - 4, b.bottom()), [&] { SkPaint p; p.setColor(withAlpha(x.th.ink, 0.06f)); return p; }());
  }

  bool last = false;  // the last row of its card has no line under it

 private:
  std::string hintText() const {
    std::string h = fLive && fLive->hint ? fLive->hint() : fRow.hint;
    if (!fTabTitle.empty()) h = fTabTitle + (h.empty() ? "" : " · " + h);
    if (fRow.restart) h += (h.empty() ? "" : " · ") + std::string("from the next start");
    return h;
  }
  static bool inlineChoices(const SettingRow& r) {
    if (r.id == "look.theme" || settingChoices().count(r.id)) return false;
    auto o = choices(r);
    size_t n = 0;
    for (auto& c : o) n += c.second.size();
    return o.size() >= 2 && o.size() <= 4 && n <= 24;
  }
  std::vector<std::pair<std::string, Button*>> fSegs;
  double sliderAt(float v) const {
    double x = fRow.lo + v * (fRow.hi - fRow.lo);
    return std::clamp(std::round(x / fRow.step) * fRow.step, fRow.lo, fRow.hi);
  }
  void openChoices() {
    std::vector<ui::MenuItem> items;
    std::string cur = fPrefs.get(fRow.id).str();
    for (auto& c : choices(fRow)) {
      ui::MenuItem m;
      m.label = c.second;
      m.check = true;
      m.checked = c.first == cur;
      m.run = [this, v = c.first] { fPrefs.set(fRow.id, Json(v)); };
      if (fRow.id == "look.theme") {  // task VMN: each theme with its own colours in front of its name
        const Theme th = Theme::load(c.first);
        m.icon = [bg = th.bg, ac = th.accent, ink = th.ink](SkCanvas* cv, SkPoint at, SkColor) {
          SkPaint p;
          p.setAntiAlias(true);
          const SkRect r = SkRect::MakeXYWH(at.x() - 8, at.y() - 6, 16, 12);
          p.setColor(bg);
          cv->drawRRect(SkRRect::MakeRectXY(r, 3, 3), p);
          p.setColor(ac);
          cv->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(r.x() + 2.5f, r.y() + 3, 6, 2.5f), 1, 1), p);
          p.setColor(ink);
          cv->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(r.x() + 2.5f, r.y() + 7, 10, 2), 1, 1), p);
          p.setStyle(SkPaint::kStroke_Style);
          p.setColor(SkColorSetARGB(70, 128, 128, 128));
          cv->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), 3, 3), p);
        };
      }
      items.push_back(std::move(m));
    }
    SkRect r = fChoice->winRect();
    openMenu(*window(), std::move(items), {r.x(), r.bottom() + 2});
  }
  const SettingRow& fRow;
  Prefs& fPrefs;
  Button *fReset, *fChoice = nullptr, *fAction = nullptr;
  Toggle* fToggle = nullptr;
  Slider* fSlider = nullptr;
  NumberField* fNumber = nullptr;
  TextField* fText = nullptr;
  Label *fValue = nullptr, *fHint = nullptr;
  const SettingLive* fLive = nullptr;
  std::string fTabTitle, fButton;
  std::function<std::string()> fNote;
};

class TabItem : public View {
 public:
  TabItem(std::string id, std::string title, std::function<void()> click) : fClick(std::move(click)), fId(std::move(id)) {
    padding(7, 10);
    YGNodeStyleSetPadding(node(), YGEdgeLeft, 34);
    cursor = Cursor::Point;
    fL = add<Label>(std::move(title), 3, Label::Lab);
    row().alignItems(1);
    fL->grow().shrink(1);
    fN = add<Label>("", 1, Label::Accent);
    fN->setHidden(true);
    clips = false;
  }
  void setCount(int n) {  // changed settings on this page
    const std::string t = n ? std::to_string(n) : "";
    if (fN->text() == t) return;
    fN->setText(t);
    fN->setHidden(!n);
    tip = n ? t + (n == 1 ? " setting on this page differs" : " settings on this page differ") + " from the default" : "";
  }
  void setOn(bool on) { if (on != fOn) { fOn = on; fL->setRole(on ? Label::OnAccent : Label::Lab); fN->setRole(on ? Label::OnAccent : Label::Accent); invalidate(); } }
  void paint(SkCanvas* c, const Ctx& x) override {
    if (fOn || hovered()) {
      SkPaint p;
      p.setAntiAlias(true);
      p.setColor(fOn ? x.th.accentFill : withAlpha(x.th.accentFill, 0.35f));
      c->drawRRect(SkRRect::MakeRectXY(bounds(), x.th.radius, x.th.radius), p);
    }
    drawTabIcon(c, fId, SkRect::MakeXYWH(10, bounds().centerY() - 7.5f, 15, 15), fOn ? x.th.onAccent : tabColor(fId, x.th));
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Up && e.button == 0) { fClick(); return true; }
    return e.kind == PointerEvent::Down;
  }
  std::string describe() const override { return fL->text(); }

 private:
  std::function<void()> fClick;
  std::string fId;
  Label *fL, *fN;
  bool fOn = false;
};

class SettingsView : public Box {
 public:
  SettingsView(Prefs& p, std::function<void(const std::string&)> run) : Box(Box::Panel2, kWindowCorner, true), fPrefs(p) {
    // after a command (Save) the rows show what is true now
    fRun = [this, run = std::move(run), alive = std::weak_ptr<int>(fAlive)](const std::string& id) {
      if (run) run(id);
      if (!alive.expired()) for (RowView* r : fRows) r->sync();
    };
    width(fW).height(fH).padding(14).gap(10);
    outset = 14;
    View* top = add<View>();
    top->row().alignItems(1).gap(10);
    fSearch = top->add<TextField>("", "Search settings", 240.f);
    fSearch->onChange = [this](const std::string&) { fill(); };
    // the pill every window has, here only its X: the window says what it is by itself (Ilja, 23 Dec 2026)
    addWinTab(this, top, "Settings")->onlyX();
    View* body = add<View>();
    body->row().gap(14).grow();
    View* side = fSide = body->add<View>();
    side->width(170);
    auto* sideScroll = side->add<ScrollView>();
    sideScroll->grow();
    View* tabs = sideScroll->content();
    tabs->gap(2);
    int idx = 0;
    for (auto& t : settingsSchema()) {
      int i = idx++;
      fTabs.push_back(tabs->add<TabItem>(t.id, t.title, [this, i] { select(i); }));
    }
    // the Fortuan card under the tabs (Ilja, 23 Dec 2026): the wireframe axolotl turning, the name and the version under it
    fArt = side->add<AxolotlCard>();
    fArt->height(172);
    fArt->onClick = [this] { if (fRun) fRun("app.about"); };
    fScroll = body->add<ScrollView>();
    fScroll->grow();
    View* foot = add<View>();
    foot->row().alignItems(1).gap(10);
    foot->add<View>()->grow();
    foot->add<Button>("Done", [this] { window()->closeLayer(this); })->setOn(true);
    fObs = fPrefs.observe([this](const std::string&) { for (RowView* r : fRows) r->sync(); marks(); });
    fill();
  }
  ~SettingsView() override {
    fPrefs.unobserve(fObs);
    if (settingsClosed()) settingsClosed()();
  }
  void wake(double now) override {
    if (!fUndo.empty()) {
      if (now >= fUndoUntil) { fUndo.clear(); marks(); }
      else wakeAt(fUndoUntil);
    }
    liveRows();
  }
  void select(int i) {
    fTab = i;
    fSearch->setValue("");
    fill();
  }
  void setSearch(const std::string& q) { fSearch->setValue(q); fill(); }
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape) { window()->closeLayer(this); return true; }
    return false;
  }
  // as tall as the window allows, to see many rows at once (Ilja 22 Dec 2026). A big interface size or a small window:
  // the picture goes, the tabs scroll. Never narrower than kMinW: the window draws it smaller instead (task CTX), so the
  // row names are not squeezed to nothing
  void fitTo(SkSize s) override {
    const float w = std::max(kMinW, std::min(820.f, s.width() - 16)), h = std::min(860.f, s.height() - (s.height() > 500 ? 48 : 16));
    if (w == fW && h == fH) return;
    fW = w; fH = h;
    width(w).height(h);
    fArt->setHidden(h < 560);
  }
  static constexpr float kMinW = 660;
  int tab() const { return fTab; }
  const std::vector<RowView*>& rows() const { return fRows; }
  TextField* search() const { return fSearch; }

 private:
  void liveRows() {  // the rows that say what is going on now; no wake while none is on the page
    bool any = false;
    for (RowView* r : fRows) if (r->live()) { r->syncLive(); any = true; }
    if (any && window()) wakeAt(window()->now() + 0.5);
  }
  void fill() {
    View* c = fScroll->content();
    c->clearChildren();
    c->gap(8);
    YGNodeStyleSetPadding(c->node(), YGEdgeRight, 14);  // clear of the scroll bar
    fRows.clear();
    fCard = nullptr;
    fPage = nullptr;
    std::string q = fSearch->value();
    if (q.empty()) {
      const SettingTab& t = settingsSchema()[fTab];
      for (size_t i = 0; i < fTabs.size(); ++i) fTabs[i]->setOn((int)i == fTab);
      View* head = addPageHead(c, t.id, t.title, tabAbout(t.id));  // task VMN: the page's picture and colour
      fPage = head->add<Button>("Reset this page", [this] { resetPage(); });
      fPage->tip = "Puts the settings on this page back to the default. Other pages are untouched; you can undo it for 10 seconds";
      addPreview(c, t.id, fPrefs);
      if (t.id == "mixer")
        addMixerPage(c, fPrefs, [this](View* to, const char* id) {
          if (const SettingRow* r = findSetting(id)) { fRows.push_back(to->add<RowView>(*r, fPrefs, fRun, "")); fRows.back()->last = true; }
        });
      else if (t.id == "plugins")
        plug::addPluginsPage(c, fPrefs, [this](View* to, const char* id) {
          if (const SettingRow* r = findSetting(id)) { fRows.push_back(to->add<RowView>(*r, fPrefs, fRun, "")); fRows.back()->last = true; }
        });
      else  // task SVT: every other page as cards of picture tiles; what has no picture stays a row in its card
        addVisualPage(c, t, fPrefs, [this](View* to, const SettingRow& r) { fRows.push_back(to->add<RowView>(r, fPrefs, fRun, "")); fRows.back()->last = true; }, fRun);
      if (auto ex = settingsExtra().find(t.id); ex != settingsExtra().end() && ex->second) { endCard(); ex->second(c); }
    } else {
      for (auto* tb : fTabs) tb->setOn(false);
      auto hits = searchSettings(q);
      if (hits.empty()) c->add<Label>("No setting matches “" + q + "”", 2, Label::Mut);
      for (auto& h : hits) addRow(c, *h.second, h.first->title);
    }
    endCard();
    YGNodeStyleSetPadding(c->node(), YGEdgeBottom, 14);
    fScroll->scrollTo(0);
    c->relayout();
    marks();
    liveRows();
    if (window() && !Tween::instant) {  // task VMN: the new page fades in, the frame of the window stays
      fTurn.start(0.4f, 1, window()->now(), 0.09);
      c->alpha = 0.4f;
      animate();
    }
  }
  bool tick(double n) override {
    View* c = fScroll->content();
    c->alpha = fTurn.at(n);
    c->invalidate();
    return fTurn.running(n);
  }
  Tween fTurn;
  // the changed settings of each page: a number beside its name, and the page's reset button
  void marks() {
    const auto& sch = settingsSchema();
    int here = 0;
    for (size_t i = 0; i < sch.size() && i < fTabs.size(); ++i) {
      int n = 0;
      for (auto& r : sch[i].rows) n += hasValue(r) && !fPrefs.isDefault(r.id);
      fTabs[i]->setCount(n);
      if ((int)i == fTab) here = n;
    }
    if (!fPage) return;
    const bool undo = fUndoTab == fTab && !fUndo.empty();
    const std::string t = undo ? "Undo the reset" : here ? "Reset this page (" + std::to_string(here) + ")" : "Reset this page";
    if (fPage->label()->text() != t) fPage->setText(t);
    fPage->setHidden(!here && !undo);
  }
  void resetPage() {
    if (fUndoTab == fTab && !fUndo.empty()) {
      const auto was = std::move(fUndo);
      fUndo.clear();
      for (auto& kv : was) fPrefs.set(kv.first, kv.second);
      marks();
      return;
    }
    fUndo.clear();
    fUndoTab = fTab;
    for (auto& r : settingsSchema()[fTab].rows)
      if (hasValue(r) && !fPrefs.isDefault(r.id)) fUndo.emplace_back(r.id, fPrefs.get(r.id));
    const auto list = fUndo;
    for (auto& kv : list) fPrefs.reset(kv.first);
    fUndoUntil = window()->now() + 10;
    wakeAt(fUndoUntil);
    marks();
  }
  void endCard() {
    if (fCard && !fRows.empty()) fRows.back()->last = true;
    fCard = nullptr;
  }
  void addRow(View* c, const SettingRow& r, const std::string& tabTitle) {
    if (r.kind == SettingRow::Header) {  // a section title with room above it
      addSectionHead(c, tabTitle.empty() ? settingsSchema()[fTab].id : std::string(), r.label);
      endCard();
      return;
    }
    if (!fCard) fCard = c->add<Card>();
    RowView* rv = fCard->add<RowView>(r, fPrefs, fRun, tabTitle);
    fRows.push_back(rv);
  }
  Prefs& fPrefs;
  std::function<void(const std::string&)> fRun;
  TextField* fSearch;
  ScrollView* fScroll;
  AxolotlCard* fArt = nullptr;  // the Fortuan card: a click opens About
  View *fSide = nullptr, *fCard = nullptr;
  float fW = 820, fH = 700;
  std::vector<TabItem*> fTabs;
  std::vector<RowView*> fRows;
  int fTab = 0, fObs = 0, fUndoTab = -1;
  Button* fPage = nullptr;
  std::vector<std::pair<std::string, Json>> fUndo;  // what the page's reset took away, for 10 seconds
  double fUndoUntil = 0;
  std::shared_ptr<int> fAlive = std::make_shared<int>(0);
};

// stage 16: a few rows of the schema in another window (the Export window), kept in step with the stored values
class SettingsList : public View {
 public:
  SettingsList(Prefs& p, const std::vector<std::string>& ids, std::function<void(const std::string&)> run, bool withIds) : fPrefs(p) {
    gap(0);
    for (auto& id : ids)
      if (const SettingRow* r = findSetting(id)) fRows.push_back(add<RowView>(*r, fPrefs, run, withIds ? id + " · default " + settingText(id, r->def) : ""));
    fObs = fPrefs.observe([this](const std::string&) { for (RowView* r : fRows) r->sync(); });
  }
  ~SettingsList() override { fPrefs.unobserve(fObs); }

 private:
  Prefs& fPrefs;
  std::vector<RowView*> fRows;
  int fObs = 0;
};

}  // namespace

std::unique_ptr<View> makeSettingsList(Prefs& p, const std::vector<std::string>& ids, std::function<void(const std::string&)> run, bool withIds) {
  return std::make_unique<SettingsList>(p, ids, std::move(run), withIds);
}

View* openSettings(Window& w, Prefs& p, std::function<void(const std::string&)> run, const std::string& tab,
                   const std::string& search) {
  auto v = std::make_unique<SettingsView>(p, std::move(run));
  SettingsView* sv = v.get();
  const auto& sch = settingsSchema();
  for (size_t i = 0; i < sch.size(); ++i) if (sch[i].id == tab) sv->select((int)i);
  if (!search.empty()) sv->setSearch(search);
  sv->winId = "settings";
  sv->floats = true;  // moved aside, it leaves the song usable next to it
  View* l = w.openLayer(std::move(v), {0, 0}, true);
  l->wakeAt(w.now());  // the live rows start
  return l;
}

}  // namespace fn::frame
