#include "frame/settings.h"
#include "core/ui/win_tab.h"
#include "frame/settings_backup.h"
#include "frame/settings_look.h"
#include "frame/settings_playhead.h"
#include "frame/settings_decks.h"
#include "frame/settings_mouse.h"
#include "frame/settings_keys.h"
#include "frame/settings_theme.h"
#include "plugins/settings_page.h"
#include "frame/axolotl.h"
#include "frame/splash.h"
#include "mixer/mixer.h"
#include "mixer/mixer_look.h"
#include "mixer/pic_view.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <utility>

#include "include/core/SkCanvas.h"
#include "include/core/SkPathBuilder.h"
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

std::string optionText(const std::string& value, const std::string& label) {
  if (value != "display" || !settingsKeys().host) return label;
  const long hz = std::lround(settingsKeys().host->displayHz());
  return hz > 0 ? label + " (" + std::to_string(hz) + " a second)" : label;
}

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
      if (r.id == "look.theme") { const ui::SavedTheme* s = ui::builtInTheme(v.str()); return s ? s->name : v.str(); }
      for (auto& o : optionsOf(r)) {
        size_t bar = o.find('|');
        if (o.substr(0, bar) == v.str()) return optionText(v.str(), bar == std::string::npos ? o : o.substr(bar + 1));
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
  if (id == "ui.bars") return "Your saved bars";
  if (id.rfind("ui.space.", 0) == 0) return "Width of a space on the bars: " + id.substr(9);
  if (id.rfind("ui.picture.", 0) == 0) return "Picture of a button: " + id.substr(11);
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
  if (id == "ui.bars") return v.str().empty() ? "none" : std::to_string(1 + std::count(v.str().begin(), v.str().end(), '\n'));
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
    for (auto& s : ui::builtInThemes()) o.push_back({s.id, s.name});
    return o;
  }
  for (auto& s : optionsOf(r)) {
    size_t bar = s.find('|');
    const std::string value = s.substr(0, bar);
    o.push_back({value, optionText(value, bar == std::string::npos ? s : s.substr(bar + 1))});
  }
  return o;
}

// what the pointer is on: a row and, on a choice that stands side by side, one of its options ("" = the row itself)
using PointFn = std::function<void(const SettingRow*, const std::string& option)>;

// one row: label + hint on the left, the control on the right, ↺ when the value is not the default.
// Compact (the rows of the Settings pages, settings_visual.cpp): one line, a short name, room at its left for the
// small picture that its section draws; what the setting does is told through `point` while the pointer is on it, a click
// anywhere on a switch's row turns it, a right-click offers the default.
class RowView : public View {
 public:
  RowView(const SettingRow& r, Prefs& p, std::function<void(const std::string&)> run, PointFn point) : fRow(r), fPrefs(p), fCompact(true), fPoint(std::move(point)) {
    row().alignItems(1).gap(8).padding(2, 6);
    YGNodeStyleSetPadding(node(), YGEdgeLeft, kStripW + kStripGap);
    YGNodeStyleSetMinHeight(node(), kRowH);
    if (auto it = settingLive().find(r.id); it != settingLive().end()) fLive = &it->second;
    if (auto note = settingNotes().find(r.id); note != settingNotes().end()) fNote = note->second;
    // The name stands in the column of names of its part of the page, and the control begins right behind that column
    // (Ilja, 24 Dec 2026: a control at the far right edge was too far from its name). Only a line that is worked out now
    // (what was measured, which song) is written on the row: it follows the control and takes the room that is left, and
    // goes under the two in a narrow window. The fixed explanations are told at the foot of the window.
    const bool told = fNote || (fLive && fLive->hint);
    View* line = this;
    if (told) {
      wrap();
      padding(5, 6);  // its explanation can be two lines: clear of the lines between the rows
      YGNodeStyleSetPadding(node(), YGEdgeLeft, kStripW + kStripGap);
      YGNodeStyleSetAlignContent(node(), YGAlignCenter);  // on the row's middle, as every other row
      line = add<View>();
      line->row().alignItems(1).gap(8).shrink(1);
      YGNodeStyleSetMinWidth(line->node(), 0);
    }
    View* left = line->add<View>();
    left->shrink(1).gap(0);
    const std::string brief = settingPicName(r.id);
    fName = left->add<NameLabel>(brief.empty() ? r.label : brief, 2, Label::Ink);
    fName->lines(2);
    // no ↺ button here: a changed row draws a small ↺ between its picture and its name (a click there puts the default
    // back), so a row keeps its width and nothing jumps while a value is dragged away from its default
    fReset = nullptr;
    View* ctl = line->add<View>();
    ctl->row().alignItems(1).gap(6);
    if (r.kind == SettingRow::Info && !told) ctl->grow().shrink(1);  // a read-out: its text follows the name and takes the room
    else ctl->shrink(r.kind == SettingRow::Info ? 1 : 0);
    switch (r.kind) {
      case SettingRow::Toggle:
        fToggle = ctl->add<Toggle>(false, [this](bool on) { fPrefs.set(fRow.id, Json(on)); });
        cursor = Cursor::Point;
        break;
      case SettingRow::Choice: {
        if (r.id == "look.theme") { addThemeDrop(ctl, fPrefs); break; }
        auto o = choices(r);
        for (auto& q : o) if (const std::string n = settingPicName(r.id + "=" + q.first); !n.empty()) q.second = n;
        if (sideBySide(r, o)) {  // two to five short choices: all in sight, one click
          fSeg = ctl->add<SegRow>(o, r.label, [this](const std::string& v) { fPrefs.set(fRow.id, Json(v)); });
          fSeg->quiet = true;
          fSeg->onPoint = [this](const std::string& v) { if (fPoint && fHot) fPoint(&fRow, v); };
          fSeg->onMenu = [this](SkPoint at) { backMenu(at); };
          break;
        }
        fChoice = ctl->add<Button>("", [this] { openChoices(); });
        small(fChoice);
        fChoice->quiet = true;
        YGNodeStyleSetMaxWidth(fChoice->node(), 330);
        break;
      }
      case SettingRow::Slider:
        fSlider = ctl->add<Slider>(r.id == "look.zoom" ? 230.f : 150.f);  // the size of everything: a long bar, easy to set
        fSlider->setLook(Slider::Text);
        fSlider->quiet = true;
        // where a column is short of room the bar gives way, not the name: the name stays on one line and the bar still
        // begins in the column of the controls
        fSlider->shrink(1);
        YGNodeStyleSetMinWidth(fSlider->node(), 96);
        ctl->shrink(1);
        YGNodeStyleSetMinWidth(ctl->node(), 96);
        left->shrink(0);
        fSlider->onChange = [this](float v) {
          fPrefs.set(fRow.id, Json(sliderAt(v)));
          sync();
        };
        fSlider->format = [this](float v) { return valueText(fRow, Json(sliderAt(v))); };  // what can be typed
        if (r.id == "look.zoom") {
          fSlider->onRelease = true;
          fSlider->onDrag = [this](float v) { fSlider->setRead(valueText(fRow, Json(sliderAt(v)))); };
        }
        fSlider->defaultValue = (float)((r.def.num() - r.lo) / (r.hi - r.lo));
        break;
      case SettingRow::Number:
        fNumber = ctl->add<NumberField>(r.def.num(), r.lo, r.hi, r.unit, fabs(r.step - std::round(r.step)) < 1e-9 ? 0 : 2);
        fNumber->step = r.step;
        fNumber->onChange = [this](double v) { fPrefs.set(fRow.id, Json(v)); };
        fNumber->minWidth(72);
        fNumber->quiet = true;
        break;
      case SettingRow::Text:
        fText = ctl->add<TextField>("", r.id == "keyboard.keepKeys" ? "None. Type AF" : "default", 150.f);
        fText->quiet = true;
        fText->onChange = [this](const std::string& s) { fPrefs.set(fRow.id, Json(s)); };
        break;
      case SettingRow::Action:
        fAction = ctl->add<Button>(fLive && fLive->button ? fLive->button() : r.options.empty() ? std::string("Open…") : r.options[0], [run, id = r.id] { if (run) run(id); });
        small(fAction);
        fAction->quiet = true;
        break;
      case SettingRow::Info:
        fValue = ctl->add<Label>(fLive && fLive->value ? fLive->value() : "", 2, Label::Lab);
        fValue->lines(2);
        fValue->shrink(1);
        fName->setRole(Label::Lab);
        break;
      default: break;
    }
    if (told) {
      View* tail = add<View>();
      tail->grow().shrink(1);
      YGNodeStyleSetFlexBasis(tail->node(), 210);
      YGNodeStyleSetMinWidth(tail->node(), 0);
      fHint = tail->add<Label>(fNote ? fNote() : hintText(), 1, Label::Mut);
      fHint->lines(8);  // a long note stays whole at 200 % size too
    }
    sync();
  }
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
    if (!h.empty() || (fLive && fLive->hint)) { fHint = left->add<Label>(h, 1, Label::Mut); fHint->lines(fLive && fLive->hint ? 8 : 3); }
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
        fSlider->format = [this](float v) { return valueText(fRow, Json(sliderAt(v))); };  // what can be typed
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
        fText = ctl->add<TextField>("", r.id == "keyboard.keepKeys" ? "None. Type AF" : "default", 190.f);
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
    if (fToggle && fName) fName->setRole(v.boolean() ? Label::Ink : Label::Lab);  // compact: an off switch's name steps back
    for (auto& s : fSegs) s.second->setOn(s.first == v.str());
    if (fSeg) fSeg->setValue(v.str());
    syncChoice(v);
    if (fSlider && !fSlider->dragging()) {
      float f = (float)((v.num() - fRow.lo) / (fRow.hi - fRow.lo));
      if (fRow.def.num() < fRow.lo) fSlider->defaultValue = std::clamp(f, 0.f, 1.f);  // a value read from elsewhere has no default
      if (std::fabs(fSlider->value() - f) > 1e-4f) fSlider->setValue(f);
      std::string t = valueText(fRow, v);
      if (!fValue) fSlider->setRead(t);
      else if (fValue->text() != t) fValue->setText(t);
    }
    if (fNumber && !fNumber->editing() && fNumber->value() != v.num()) fNumber->setValue(v.num());
    if (fText && fText->value() != v.str() && window() && window()->focused() != fText) fText->setValue(v.str());
    syncLive();
    if (fReset) fReset->setHidden(!hasValue(fRow) || fPrefs.isDefault(fRow.id));
    else invalidate();  // the ↺ the row draws itself
  }
  void syncChoice(const Json& v) {
    if (!fChoice) return;
    // compact: the option's short name when it has one; the open list says it in full
    const std::string brief = fCompact ? settingPicName(fRow.id + "=" + v.str()) : std::string();
    const std::string t = (brief.empty() ? valueText(fRow, v) : brief) + "  ▾";
    if (fChoice->label()->text() != t) fChoice->setText(t);
  }
  // "as fast as the screen" names the rate of the screen the window is on, and the window can go to another one
  bool ofScreen() const { return fChoice && fRow.kind == SettingRow::Choice && fRow.def.str() == "display"; }
  bool live() const { return fLive || ofScreen(); }
  void syncLive() {
    if (ofScreen()) syncChoice(fPrefs.get(fRow.id));
    if (!fLive) return;
    auto put = [](Label* l, const std::string& s) { if (l && l->text() != s) l->setText(s); };
    if (fRow.kind == SettingRow::Info && fLive->value) put(fValue, fLive->value());
    if (fLive->hint) put(fHint, hintText());
    if (fAction && fLive->button) { std::string t = fLive->button(); if (t != fButton) fAction->setText(fButton = t); }
  }
  const SettingRow& setting() const { return fRow; }
  std::string describe() const override { return fRow.label; }
  // compact: what the foot of the window says about this row, and its option when the pointer is on one
  std::string hintAt(SkPoint) const override {
    if (!fCompact) return {};
    const std::string h = hintText();
    return h.empty() ? fRow.label : fRow.label + " · " + h;
  }
  void hoverWithin(bool in) override {
    if (!fCompact || in == fHot) return;
    fHot = in;
    invalidate();
    if (fPoint) fPoint(in ? &fRow : nullptr, "");
  }
  bool changed() const { return hasValue(fRow) && !fPrefs.isDefault(fRow.id); }
  bool onBack(SkPoint p) const { return changed() && p.x() >= kStripW - 1 && p.x() <= kStripW + kStripGap + 2; }  // the ↺
  Cursor cursorAt(SkPoint p, uint32_t) const override { return fCompact && onBack(p) ? Cursor::Point : cursor; }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (!fCompact) return false;
    if (e.kind == PointerEvent::Down) {
      fBack = e.button == 0 && onBack(p);
      return fDown = fBack || (e.button == 0 && fToggle) || (e.button == 1 && hasValue(fRow));
    }
    if (e.kind == PointerEvent::Up && std::exchange(fDown, false)) {
      if (!bounds().contains(p.x(), p.y())) return true;
      const SkRect w = winRect();
      if (e.button == 1) backMenu({w.left() + p.x(), w.top() + p.y()});
      else if (fBack) fPrefs.reset(fRow.id);
      else fPrefs.set(fRow.id, Json(!fPrefs.get(fRow.id).boolean()));
      return true;
    }
    return false;
  }
  void paint(SkCanvas* c, const Ctx& x) override {  // a hairline between rows (the flat look)
    if (fCompact) {  // the row under the pointer, picture and all (as a part of the channel in Settings > Mixer)
      SkPaint p;
      p.setAntiAlias(true);
      if (fHot) {
        p.setColor(withAlpha(x.th.ink, 0.05f));  // a veil: the picture and a quiet button still show on it
        c->drawRect(bounds().makeInset(1, 0.5f), p);  // from line to line, all of the row
      }
      if (changed()) {  // not the default: a small ↺ between the picture and the name
        const float cx = kStripW + kStripGap / 2 - 1.5f, cy = fName->winRect().centerY() - winRect().top(), q = 3.6f;
        p.setColor(x.th.accent);
        p.setStyle(SkPaint::kStroke_Style);
        p.setStrokeWidth(1.4f);
        p.setStrokeCap(SkPaint::kRound_Cap);
        p.setStrokeJoin(SkPaint::kRound_Join);
        SkPathBuilder b;
        b.addArc(SkRect::MakeLTRB(cx - q, cy - q, cx + q, cy + q), -50, 290);
        b.moveTo(cx - q - 2.6f, cy - 0.2f).lineTo(cx - q, cy - 2.6f).lineTo(cx - q + 2.4f, cy - 0.4f);
        c->drawPath(b.detach(), p);
      }
      return;
    }
    if (last) return;
    SkRect b = bounds();
    c->drawRect(SkRect::MakeLTRB(4, b.bottom() - 1, b.right() - 4, b.bottom()), [&] { SkPaint p; p.setColor(withAlpha(x.th.ink, 0.06f)); return p; }());
  }

  bool last = false;  // the last row of its card has no line under it

 private:
  static void small(Button* b) {  // a button in a one-line row
    YGNodeStyleSetMinHeight(b->node(), 22);
    b->padding(2, 8);
    b->shrink(0);
  }
  void backMenu(SkPoint at) {
    ui::MenuItem m;
    m.label = "Put back to the default";
    m.disabled = !hasValue(fRow) || fPrefs.isDefault(fRow.id);
    m.run = [this] { fPrefs.reset(fRow.id); };
    openMenu(*window(), {m}, at);
  }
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
      if (fCompact && hasSettingPic(fRow.id + "=" + c.first)) {  // the option's own small picture in front of its name
        m.icon = [w = window(), key = fRow.id + "=" + c.first](SkCanvas* cv, SkPoint at, SkColor) {
          const Ctx x{w->theme(), w->text(), w->now()};
          cv->save();
          cv->translate(at.x(), at.y());
          cv->scale(0.5f, 0.5f);
          drawSettingPic(cv, x, key, SkRect::MakeXYWH(-24, -14, 48, 28), true);
          cv->restore();
        };
        if (fPoint) m.hover = [this, v = c.first](bool on) { if (on) fPoint(&fRow, v); };
      } else if (fRow.id == "mixer.stereoPicture" || fRow.id == "mixer.tileLook") {  // these draw themselves (mixer/mixer_look)
        const std::string pic = fRow.id == "mixer.tileLook" ? "tiles." + std::to_string(ui::tileLookOf(c.first)) : "scope." + std::to_string(ui::PicView::scopeOf(c.first));
        m.icon = [w = window(), look = pic](SkCanvas* cv, SkPoint at, SkColor) {
          const Ctx x{w->theme(), w->text(), w->now()};
          ui::drawMixerLook(cv, x, look, SkRect::MakeXYWH(at.x() - 9, at.y() - 6.5f, 18, 13), true);
        };
      }
      if (fRow.id == "look.theme") {  // task VMN: each theme with its own colours in front of its name
        const Theme th = Theme::load(c.first);
        m.icon = [bg = th.bg, ac = th.accent, ink = th.ink](SkCanvas* cv, SkPoint at, SkColor) {
          SkPaint p;
          p.setAntiAlias(true);
          const SkRect r = SkRect::MakeXYWH(at.x() - 8, at.y() - 6, 16, 12);
          p.setColor(bg);
          cv->drawRRect(SkRRect::MakeRectXY(r, ui::ctlCorner(3), ui::ctlCorner(3)), p);
          p.setColor(ac);
          cv->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(r.x() + 2.5f, r.y() + 3, 6, 2.5f), ui::markCorner(1), ui::markCorner(1)), p);
          p.setColor(ink);
          cv->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(r.x() + 2.5f, r.y() + 7, 10, 2), ui::markCorner(1), ui::markCorner(1)), p);
          p.setStyle(SkPaint::kStroke_Style);
          p.setColor(SkColorSetARGB(70, 128, 128, 128));
          cv->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), ui::ctlCorner(3), ui::ctlCorner(3)), p);
        };
      }
      items.push_back(std::move(m));
    }
    SkRect r = fChoice->winRect();
    openMenu(*window(), std::move(items), {r.x(), r.bottom() + 2});
  }
  const SettingRow& fRow;
  Prefs& fPrefs;
  bool fCompact = false, fHot = false, fDown = false, fBack = false;
  PointFn fPoint;
  SegRow* fSeg = nullptr;
  Label* fName = nullptr;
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
      p.setColor(fOn ? x.th.accentFill : ui::faceBody(withAlpha(x.th.accentFill, 0.35f)));
      c->drawRRect(SkRRect::MakeRectXY(bounds(), ui::ctlCorner(x.th.radius), ui::ctlCorner(x.th.radius)), p);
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

// The foot of the window says in words what the row under the pointer does: its name and default at the left, the
// explanation beside them. One fixed place for it, so every row on a page stays one line (the status line of the top bar
// and the description panel of game options do the same). Painted from three small texts: a new row costs no layout.
class InfoLine : public View {
 public:
  InfoLine() {
    height(30);
    grow().shrink(1);
    YGNodeStyleSetMinWidth(node(), 0);
  }
  void set(std::string name, std::string sub, std::string text) {
    if (name == fName && sub == fSub && text == fText) return;
    fName = std::move(name);
    fSub = std::move(sub);
    fText = std::move(text);
    fA.reset();
    invalidate();
  }
  const std::string& name() const { return fName; }
  const std::string& text() const { return fText; }
  void themeChanged() override { fA.reset(); }
  bool hitSelf(SkPoint) const override { return false; }
  std::string describe() const override { return "About: " + fName + (fSub.empty() ? "" : " · " + fSub) + (fText.empty() ? "" : " · " + fText); }
  void paint(SkCanvas* c, const Ctx& x) override {
    const float w = bounds().width();
    if (w < 40) return;
    if (!fA || fW != w) {
      fW = w;
      TextStyle st;
      st.size = x.th.fs2;
      st.weight = 600;
      st.color = x.th.ink;
      st.maxLines = 1;
      fLeft = std::min(200.f, std::floor(w * 0.36f));
      fA = x.text.layout(fName, st, fLeft);
      st.size = x.th.fs1;
      st.weight = 400;
      st.color = x.th.mut;
      fB = x.text.layout(fSub, st, fLeft);
      st.color = x.th.lab;
      st.maxLines = 2;
      fC = x.text.layout(fText, st, w - fLeft - 14);
    }
    fA->paint(c, 0, 0);
    fB->paint(c, 0, 16);
    SkPaint line;
    line.setColor(withAlpha(x.th.ink, 0.14f));
    c->drawRect(SkRect::MakeXYWH(fLeft + 5, 2, 1, bounds().height() - 4), line);
    fC->paint(c, fLeft + 14, std::round((bounds().height() - fC->getHeight()) / 2));
  }

 private:
  std::string fName, fSub, fText;
  std::unique_ptr<skia::textlayout::Paragraph> fA, fB, fC;
  float fW = -1, fLeft = 0;
};

// the page last looked at, for as long as the app runs: Settings opens where you left it (the system settings of the Mac
// and Windows do the same). It is kept with the settings themselves (Prefs::run), never under their address: a second
// set of settings at the address of an earlier one would open on that one's page
const char* const kLastTab = "settings.tab";
std::string lastSubKey(int tab) { return "settings.page." + std::to_string(tab); }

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
      // a little room where another kind of thing begins: how the app looks, the song's two views, sound in and out,
      // files, the machine (the order is the schema's, settings_schema.cpp)
      if (t.id == "arrange" || t.id == "audio" || t.id == "project" || t.id == "performance") tabs->add<View>()->height(7);
      fTabs.push_back(tabs->add<TabItem>(t.id, t.title, [this, i] { select(i); }));
    }
    // the Fortuan card under the tabs (Ilja, 23 Dec 2026): the wireframe axolotl turning, the name and the version under it
    fArt = side->add<AxolotlCard>();
    fArt->height(172);
    fArt->onClick = [this] { if (fRun) fRun("app.about"); };
    // the page: its name, the pages inside it ("tabs inside tabs") and the page's reset stay in place; the rows scroll
    View* main = body->add<View>();
    main->grow().shrink(1).gap(8);
    YGNodeStyleSetMinWidth(main->node(), 0);
    View* head = main->add<View>();
    head->row().alignItems(1).gap(12).shrink(0);
    YGNodeStyleSetMinHeight(head->node(), 28);
    YGNodeStyleSetPadding(head->node(), YGEdgeRight, 14);
    fTitle = head->add<PageTitle>();
    fSubs = head->add<View>();
    fSubs->row().alignItems(1).shrink(0);
    fScroll = main->add<ScrollView>();
    fScroll->grow();
    // the foot: what the row under the pointer does, the page's reset (there only when something on it is changed), Done
    View* foot = add<View>();
    foot->row().alignItems(1).gap(12);
    fInfo = foot->add<InfoLine>();
    fPage = foot->add<Button>("Reset this page", [this] { resetPage(); });
    fPage->tip = "Puts the settings on this page back to the default. Other pages are untouched; you can undo it for 10 seconds";
    fPage->shrink(0);
    foot->add<Button>("Done", [this] { window()->closeLayer(this); })->setOn(true);
    fObs = fPrefs.observe([this](const std::string&) { for (RowView* r : fRows) r->sync(); marks(); if (fAbout) point(fAbout, fAboutOpt); });
    if (const auto it = fPrefs.run.find(kLastTab); it != fPrefs.run.end() && it->second >= 0 && it->second < (int)settingsSchema().size()) fTab = it->second;
    fSub = subOf(fTab);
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
    if (fPlaced) std::exchange(fPlaced, nullptr)();
  }
  void select(int i) {
    fTab = i;
    fSub = subOf(i);
    fPrefs.run[kLastTab] = i;
    fSearch->setValue("");
    fill();
  }
  // a page inside the tab
  void selectSub(int k) {
    if (k == fSub && fSearch->value().empty()) return;
    fSub = k;
    fPrefs.run[lastSubKey(fTab)] = k;
    fSearch->setValue("");
    fill();
  }
  int sub() const { return fSub; }
  void setSearch(const std::string& q) { fSearch->setValue(q); fill(); }
  bool key(const KeyEvent& e) override {
    if (fKeys && fKeys->key(e)) return true;  // a line of the Shortcuts page waits for its new keys, Esc too
    if (e.key == Key::Escape) { window()->closeLayer(this); return true; }
    return false;
  }
  // as tall as the window allows, to see many rows at once (Ilja 22 Dec 2026). A big interface size or a small window:
  // the picture goes, the tabs scroll. Never narrower than kMinW: the window draws it smaller instead (task CTX), so the
  // row names are not squeezed to nothing
  void fitTo(SkSize s) override {
    const float w = std::max(kMinW, std::min(kMaxW, s.width() - 16)), h = std::min(860.f, s.height() - (s.height() > 500 ? 48 : 16));
    if (w == fW && h == fH) return;
    fW = w; fH = h;
    width(w).height(h);
    fArt->setHidden(h < 560);
  }
  static constexpr float kMinW = 660, kMaxW = 900;  // wide enough for two columns of short sections side by side
  int tab() const { return fTab; }
  const std::vector<RowView*>& rows() const { return fRows; }
  TextField* search() const { return fSearch; }

 private:
  void liveRows() {  // the rows that say what is going on now; no wake while none is on the page
    bool any = false;
    for (RowView* r : fRows) if (r->live()) { r->syncLive(); any = true; }
    if (any && window()) wakeAt(window()->now() + 0.5);
  }
  int subOf(int tab) const {
    const int n = (int)settingSubPages(settingsSchema()[tab].id).size();
    const auto it = fPrefs.run.find(lastSubKey(tab));
    return it == fPrefs.run.end() || it->second >= n ? 0 : std::max(0, it->second);
  }
  // what the foot says: the row under the pointer (and the option, on a choice that stands side by side), else the page
  void point(const SettingRow* r, const std::string& option) {
    fAbout = r;
    fAboutOpt = option;
    if (auto& watch = settingPointWatch()) watch(r, option);
    if (!r) {
      const SettingTab& t = settingsSchema()[fTab];
      const auto subs = settingSubPages(t.id);
      if (!fSearch->value().empty()) fInfo->set("Search", "", "Every setting and every shortcut that matches, from all tabs. Clear the field to go back to the tabs");
      else fInfo->set(t.title + (subs.empty() ? "" : " › " + subs[std::min<size_t>(fSub, subs.size() - 1)]), "", tabAbout(t.id) + (t.id == "mixer" || t.id == "plugins" || t.id == "chords" ? "" : ". Point at a row to read what it does; right-click puts it back to the default"));
      return;
    }
    std::string name = r->label, sub, text = r->hint;
    if (auto it = settingLive().find(r->id); it != settingLive().end() && it->second.hint) text = it->second.hint();
    if (!option.empty())
      for (auto& o : choices(*r)) if (o.first == option) name += ": " + o.second;
    if (hasValue(*r)) sub = fPrefs.isDefault(r->id) ? "Default" : "↺ back to " + settingText(r->id, r->def);
    if (r->restart) sub += (sub.empty() ? "" : " · ") + std::string("from the next start");
    fInfo->set(std::move(name), std::move(sub), std::move(text));
  }
  KeySay keySay() {  // the foot tells about a line of the list of shortcuts as it does about a row
    return [this](const std::string& name, const std::string& sub, const std::string& text) {
      if (name.empty()) point(nullptr, "");
      else fInfo->set(name, sub, text);
    };
  }
  void fill() {
    View* c = fScroll->content();
    fKeys = nullptr;
    c->clearChildren();
    c->gap(8);
    YGNodeStyleSetPadding(c->node(), YGEdgeRight, 14);  // clear of the scroll bar
    fRows.clear();
    fCard = nullptr;
    std::string q = fSearch->value();
    if (q.empty()) {
      const SettingTab& t = settingsSchema()[fTab];
      for (size_t i = 0; i < fTabs.size(); ++i) fTabs[i]->setOn((int)i == fTab);
      fTitle->setTab(t.id, t.title);  // task VMN: the page's picture and colour
      const auto subs = settingSubPages(t.id);
      if (fSubsOf != fTab) {  // the pages of another tab. Not rebuilt by a click on one of them: that click is still in it
        fSubsOf = fTab;
        fSubs->clearChildren();
        fSubRow = nullptr;
        if (subs.size() > 1) {
          std::vector<std::pair<std::string, std::string>> o;
          for (size_t i = 0; i < subs.size(); ++i) o.push_back({std::to_string(i), subs[i]});
          fSubRow = fSubs->add<SegRow>(o, "Page", [this](const std::string& v) { selectSub(std::atoi(v.c_str())); }, 24);
          fSubRow->color = [id = t.id](const Theme& th) { return tabColor(id, th); };
        }
      }
      fSubs->setHidden(false);
      if (fSubRow) fSubRow->setValue(std::to_string(fSub));
      // one line per setting, with room at its left for its small picture (settings_visual.cpp)
      const std::function<View*(View*, const SettingRow&)> line = [this](View* to, const SettingRow& r) -> View* {
        fRows.push_back(to->add<RowView>(r, fPrefs, fRun, PointFn([this](const SettingRow* row, const std::string& o) { point(row, o); })));
        return fRows.back();
      };
      if (t.id == "mixer") addMixerPage(c, fPrefs, line);
      else if (t.id == "plugins") plug::addPluginsPage(c, fPrefs, line);
      else if (t.id == "arrange" && fSub < (int)subs.size() && subs[fSub] == "Playhead") addPlayheadPage(c, fPrefs, line);  // the small playhead that shows what its rows do
      else if (t.id == "keys" && fSub < (int)subs.size() && subs[fSub] == "Mouse tools") {
        fPlaced = addMousePage(c, fPrefs);
        if (window()) std::exchange(fPlaced, nullptr)();
      }
      else if (t.id == "keys" && fSub < (int)subs.size() && subs[fSub] == "Macro devices") {
        fPlaced = addDeckPage(c, fPrefs);
        if (window()) std::exchange(fPlaced, nullptr)();
      }
      else if (t.id == "keys" && (subs.empty() || subs[fSub] == "Keys")) fKeys = addKeysPage(c, fPrefs, line, keySay());
      else if (t.id == "look" && fSub == 0) addThemePage(c, fPrefs, line);
      else {
        // every other page: sections of rows, a small picture at the left of each row
        if (fSub == (t.id == "look" ? 1 : 0)) addPreview(c, t.id, fPrefs);
        addVisualPage(c, t, fSub, fPrefs, line);
      }
      if (auto ex = settingsExtra().find(t.id); ex != settingsExtra().end() && ex->second) { endCard(); ex->second(c); }
    } else {
      for (auto* tb : fTabs) tb->setOn(false);
      fTitle->setTab("search", "Search");
      fSubs->setHidden(true);
      auto hits = searchSettings(q);
      // what was found looks as it does on its page: a section for each page it comes from, with the page's
      // name over it ("Look › On screen"), so the place to find it next time is learned on the way
      const std::function<View*(View*, const SettingRow&)> line = [this](View* to, const SettingRow& r) -> View* {
        fRows.push_back(to->add<RowView>(r, fPrefs, fRun, PointFn([this](const SettingRow* row, const std::string& o) { point(row, o); })));
        return fRows.back();
      };
      for (size_t i = 0; i < hits.size();) {
        const SettingTab* t = hits[i].first;
        const auto subs = settingSubPages(t->id);
        const int sub = settingSubPage(t->id, hits[i].second->id);
        std::vector<const char*> ids;
        size_t j = i;
        for (; j < hits.size() && hits[j].first == t && settingSubPage(t->id, hits[j].second->id) == sub; ++j) ids.push_back(hits[j].second->id.c_str());
        addStripSection(c, t->id, t->title + (sub < (int)subs.size() ? " › " + subs[sub] : ""), ids, fPrefs, line);
        i = j;
      }
      fKeys = addKeyHits(c, q, keySay());  // the commands with a key that match: "split" finds Ctrl+E
      if (hits.empty() && !fKeys) c->add<Label>("No setting matches “" + q + "”", 2, Label::Mut);
    }
    endCard();
    YGNodeStyleSetPadding(c->node(), YGEdgeBottom, 14);
    fScroll->scrollTo(0);
    relayout();
    point(nullptr, "");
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
    }
    for (auto& r : sch[fTab].rows) here += onPage(r) && hasValue(r) && !fPrefs.isDefault(r.id);
    if (!fSearch->value().empty()) { fPage->setHidden(true); return; }
    const bool undo = fUndoTab == fTab && fUndoSub == fSub && !fUndo.empty();
    const std::string t = undo ? "Undo the reset" : here ? "Reset this page (" + std::to_string(here) + ")" : "Reset this page";
    if (fPage->label()->text() != t) fPage->setText(t);
    fPage->setHidden(!here && !undo);
  }
  // a row of the page in sight: in a tab with pages inside it, "Reset this page" means that page, not the pages out of sight
  bool onPage(const SettingRow& r) const {
    const std::string& tab = settingsSchema()[fTab].id;
    return r.kind != SettingRow::Header && (settingSubPages(tab).empty() || settingSubPage(tab, r.id) == fSub);
  }
  void resetPage() {
    if (fUndoTab == fTab && fUndoSub == fSub && !fUndo.empty()) {
      const auto was = std::move(fUndo);
      fUndo.clear();
      for (auto& kv : was) fPrefs.set(kv.first, kv.second);
      marks();
      return;
    }
    fUndo.clear();
    fUndoTab = fTab;
    fUndoSub = fSub;
    for (auto& r : settingsSchema()[fTab].rows)
      if (onPage(r) && hasValue(r) && !fPrefs.isDefault(r.id)) fUndo.emplace_back(r.id, fPrefs.get(r.id));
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
  Prefs& fPrefs;
  std::function<void()> fPlaced;  // the page waits for its window (addMousePage)
  std::function<void(const std::string&)> fRun;
  TextField* fSearch;
  ScrollView* fScroll;
  AxolotlCard* fArt = nullptr;  // the Fortuan card: a click opens About
  View *fSide = nullptr, *fCard = nullptr, *fSubs = nullptr;
  PageTitle* fTitle = nullptr;
  KeyList* fKeys = nullptr;   // the list of shortcuts, while it is on the page
  SegRow* fSubRow = nullptr;  // the pages inside the tab, when it has more than one
  InfoLine* fInfo = nullptr;
  const SettingRow* fAbout = nullptr;  // the row the foot tells about
  std::string fAboutOpt;
  float fW = 820, fH = 700;
  std::vector<TabItem*> fTabs;
  std::vector<RowView*> fRows;
  int fTab = 0, fSub = 0, fSubsOf = -1, fObs = 0, fUndoTab = -1, fUndoSub = 0;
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
  sv->onTop = true;   // the Mixer goes over everything but Settings (Ilja, 24 Dec 2026)
  View* l = w.openLayer(std::move(v), {0, 0}, true);
  l->wakeAt(w.now());  // the live rows start
  return l;
}

}  // namespace fn::frame
