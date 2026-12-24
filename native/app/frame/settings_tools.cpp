#include "frame/settings_tools.h"

#include "frame/controls.h"

#include <algorithm>
#include <cctype>
#include <ctime>
#include <memory>
#include <set>

#include "core/ui/widgets.h"
#include "frame/frame.h"
#include "frame/settings.h"
#include "frame/settings_backup.h"
#include "core/ui/win_tab.h"
#include "yoga/Yoga.h"

namespace fn::frame {
using namespace ui;
namespace {
const char* kReset = "before Reset my customisations";

long long unixNow() { return (long long)std::time(nullptr); }
std::string low(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }
std::string count(size_t n, const char* what) { return std::to_string(n) + " " + what + (n == 1 ? "" : "s"); }

// one setting without a row in Settings: a switch, or its value as text (Enter takes it)
class RawRow : public View {
 public:
  RawRow(Prefs& p, const std::string& id) : fP(p), fId(id) {
    row().alignItems(1).gap(12).padding(7, 4);
    View* left = add<View>();
    left->grow().shrink(1).gap(1);
    left->add<Label>(id, 2, Label::Ink)->table().lines(1);  // a setting's id is code
    const Json* d = p.defaultOf(id);
    const bool kept = ownData(p, id);
    left->add<Label>(kept ? "Kept by the app, not a setting: a reset leaves it alone" : "no control in Settings · default " + (d ? settingText(id, *d) : std::string("none")), 1, Label::Mut)->lines(2);
    if (kept) {
      const Json v = p.get(id);
      add<Label>(v.type == Json::Str ? count(v.s.size(), "character") : settingText(id, v), 1, Label::Lab)->lines(1);
      return;
    }
    fReset = add<Button>("↺", [this] { fP.reset(fId); });
    fReset->tip = "Put back to the default";
    if ((d ? *d : p.get(id)).type == Json::Bool) fToggle = add<Toggle>(p.flag(id), [this](bool on) { fP.set(fId, Json(on)); });
    else {
      fText = add<TextField>(p.get(id).dump(), "value", 120.f);
      fText->tip = "Enter takes the new value";
      fText->onEnter = [this](const std::string& t) {
        bool ok = false;
        const Json v = Json::parse(t, &ok);
        if (ok && v.type == fP.get(fId).type) fP.set(fId, v);
        sync();
      };
    }
    sync();
  }
  void sync() {
    if (fReset) fReset->setHidden(fP.isDefault(fId));
    if (fToggle && fToggle->on() != fP.flag(fId)) fToggle->setOn(fP.flag(fId), false);
    if (fText && fText->value() != fP.get(fId).dump()) fText->setValue(fP.get(fId).dump());
  }
  std::string describe() const override { return fId; }

 private:
  Prefs& fP;
  std::string fId;
  Button* fReset = nullptr;
  Toggle* fToggle = nullptr;
  TextField* fText = nullptr;
};

class ToolsView : public Box {
 public:
  ToolsView(AppFrame& f, Host& h, ToolsTab tab, const std::string& search) : Box(Box::Panel2, 8, true), fF(f), fHost(h), fTab(tab) {
    width(fW).height(fH).padding(14).gap(10);
    outset = 14;
    View* top = add<View>();
    top->row().alignItems(1).gap(6);
    View* tabs = top->add<View>();  // a narrow window at a big interface size: the tabs take a second line, Done stays in reach
    tabs->row().wrap().alignItems(1).gap(6).grow().shrink(1).minWidth(0);
    const char* names[] = {"Every setting", "What is changed", "Backups", "Controls"};
    for (int i = 0; i < 4; ++i) fTabs[i] = tabs->add<Button>(names[i], [this, i] { show((ToolsTab)i); });
    addWinTab(this, top, "Workshop");
    fSearch = add<TextField>(search, "Search by name or id", 0.f);
    YGNodeStyleSetWidthPercent(fSearch->node(), 100);
    fSearch->onChange = [this](const std::string&) { fill(); };
    fAbout = add<Label>("", 1, Label::Mut);
    fAbout->lines(3);
    fBar = add<View>();
    fBar->row().alignItems(1).gap(6).wrap();
    fScroll = add<ScrollView>();
    fScroll->grow();
    fObs = f.prefs.observe([this](const std::string&) {
      for (RawRow* r : fRaw) r->sync();
      if (fTab != ToolsTab::All) later([this] { fill(); });
    });
    fOpenView = this;
    fill();
  }
  ~ToolsView() override { fF.prefs.unobserve(fObs); if (fOpenView == this) fOpenView = nullptr; }
  void show(ToolsTab t) { fSearch->setValue(""); fTab = t; fill(); }
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape) { window()->closeLayer(this); return true; }
    return false;
  }
  void fitTo(SkSize s) override {
    const float w = std::min(780.f, s.width() - 16), h = std::min(760.f, s.height() - (s.height() > 500 ? 48 : 16));
    if (w == fW && h == fH) return;
    width(fW = w).height(fH = h);
  }
  void wake(double) override {  // a row's button changes the list it stands in: after its click
    const auto q = std::move(fLater);
    fLater.clear();
    for (auto& f : q) f();
  }

 private:
  void later(std::function<void()> f) {
    if (!window()) return;
    fLater.push_back(std::move(f));
    wakeAt(window()->now());
  }
  Button* bar(const char* text, const char* tip, std::function<void()> run) {
    Button* b = fBar->add<Button>(text, [this, run = std::move(run)] { later(run); });
    b->tip = tip;
    return b;
  }
  void command(const char* id) { fF.cmds.run(id); }

  void fill() {
    for (int i = 0; i < 4; ++i) fTabs[i]->setOn(i == (int)fTab);
    fSearch->setHidden(fTab != ToolsTab::All && fTab != ToolsTab::Controls);
    dimsUnder = fTab != ToolsTab::Controls;  // the bars stay readable while their buttons move
    if (window()) window()->invalidateAll();
    fRaw.clear();
    fBar->clearChildren();
    View* c = fScroll->content();
    c->clearChildren();
    c->gap(6);
    YGNodeStyleSetPadding(c->node(), YGEdgeRight, 14);
    if (fTab == ToolsTab::All) all(c); else if (fTab == ToolsTab::Changed) changed(c); else if (fTab == ToolsTab::Controls) controls(c); else backups(c);
    fBar->setHidden(fBar->children().empty());
    c->relayout();
    relayout();
  }

  void all(View* c) {
    std::vector<std::string> words;
    std::string w;
    for (char ch : low(fSearch->value()) + " ") { if (ch != ' ') w += ch; else if (!w.empty()) { words.push_back(w); w.clear(); } }
    auto hit = [&](const std::string& t) { return std::all_of(words.begin(), words.end(), [&](auto& x) { return t.find(x) != std::string::npos; }); };
    std::set<std::string> rest;
    for (auto& id : fF.prefs.definedIds()) rest.insert(id);
    for (auto& id : fF.prefs.changedIds()) rest.insert(id);
    std::vector<std::string> rows;
    size_t total = 0;
    for (auto& t : settingsSchema())
      for (auto& r : t.rows) {
        if (!hasValue(r)) continue;
        rest.erase(r.id);
        ++total;
        if (hit(low(r.id + " " + r.label + " " + r.hint + " " + r.keywords + " " + t.title))) rows.push_back(r.id);
      }
    std::vector<std::string> raw;
    for (auto& id : rest) if (hit(low(id))) raw.push_back(id);
    total += rest.size();
    fAbout->setText("Every setting by its id, also those without a control in Settings. A change takes effect at once; ↺ puts it back. " +
                    std::to_string(rows.size() + raw.size()) + " of " + std::to_string(total));
    if (!rows.empty()) c->addChild(makeSettingsList(fF.prefs, rows, {}, true));
    for (auto& id : raw) fRaw.push_back(c->add<RawRow>(fF.prefs, id));
    if (rows.empty() && raw.empty()) c->add<Label>("No setting matches “" + fSearch->value() + "”", 2, Label::Mut);
  }

  // the buttons of the bars: hide, rename, move, back as it came
  void controls(View* c) {
    ControlsApi& api = controlsApi();
    if (!api.rows) { fAbout->setText("The bars are not there yet"); return; }
    const std::vector<ControlRow> rows = api.rows();
    size_t n = 0;
    for (auto& r : rows) n += r.changed();
    fAbout->setText("Every button of the two bars. A hidden one keeps its key and its command. The transport bar has a left, a centre and a right part: Left, Centre and Right put a button there. " + (n ? count(n, "button") + " changed." : std::string("All as they came.")));
    bar("Pick one on the screen", "Point at a button of the bars and click it", [this] { pick(fF, fHost); });
    if (n) bar("Bring all back", "Every button as it came: shown, with its own name, in its old place", [] { controlsApi().resetAll(); });
    if (!api.kinds.empty()) {
      c->add<Label>("Add to the transport bar", 2, Label::Mut, 600);
      View* a = c->add<View>();
      a->row().wrap().gap(6);
      for (auto& k : api.kinds)
        a->add<Button>("+ " + k.name, [this, id = k.id] { later([id] { controlsApi().add(id); }); })->tip = k.hint;
    }
    std::string group;
    const std::string want = low(fSearch->value());
    for (auto& r : rows) {
      if (!want.empty() && low(r.id + " " + r.name + " " + r.shown + " " + r.bar).find(want) == std::string::npos) continue;
      if (r.bar != group) c->add<Label>(group = r.bar, 2, Label::Mut, 600);
      Box* b = c->add<Box>(Box::Panel, 6);
      b->row().alignItems(1).gap(6).padding(5, 10);
      View* t = b->add<View>();
      t->grow().shrink(1);
      std::string name = r.name;
      name[0] = (char)std::toupper((unsigned char)name[0]);
      t->add<Label>(r.shown.empty() ? name : name + ": “" + r.shown + "”", 2, r.hidden ? Label::Mut : Label::Ink, r.group ? 600 : 400)->lines(1);
      if (r.extra) {
        b->add<Button>("Remove", [this, id = r.id] { later([id] { controlsApi().remove(id); }); })->tip = "Takes this part off the bar";
      } else if (!r.group) {
        Button* h = b->add<Button>(r.hidden ? "Show" : "Hide", [this, r] { later([r] { controlsApi().hide(r.id, !r.hidden); }); });
        h->setEnabled(!r.keep);
        h->tip = r.keep ? "Fortuan always shows this one" : r.hidden ? "Back on the bar" : "Off the bar. Its key and command still work";
        if (r.rename) b->add<Button>("Rename…", [id = r.id] { controlsApi().rename(id); });
      }
      if (r.island >= 0 && api.island) {  // a part of the transport bar: which of its three islands it stands on
        static const char* const names[3] = {"Left", "Centre", "Right"};
        for (int i = 0; i < 3; ++i) {
          Button* m = b->add<Button>(names[i], [this, id = r.id, i] { later([id, i] { controlsApi().island(id, i); }); });
          m->tip = i == r.island ? "It stands there" : std::string("To the end of the bar's ") + (i == 0 ? "left" : i == 1 ? "centre" : "right") + " part";
          m->setEnabled(i != r.island);
        }
      }
      for (int d : {-1, 1}) {
        Button* m = b->add<Button>(d < 0 ? "←" : "→", [this, id = r.id, d] { later([id, d] { controlsApi().move(id, d); }); });
        m->tip = d < 0 ? (r.island >= 0 ? "One place earlier; from the first place of the centre or the right to the part before it" : "One place earlier") : (r.island >= 0 ? "One place later; from the last place of the left or the centre to the part after it" : "One place later");
        m->setEnabled(d < 0 ? !r.first : !r.last);
      }
      Button* back = b->add<Button>("↺", [this, id = r.id] { later([id] { controlsApi().reset(id); }); });
      back->tip = "Back as it came";
      back->setEnabled(r.changed());
    }
  }

  void changed(View* c) {
    size_t n = 0;
    for (auto& id : fF.prefs.changedIds()) {
      if (ownData(fF.prefs, id)) continue;
      ++n;
      Box* b = c->add<Box>(Box::Panel, 6);
      b->row().alignItems(1).gap(10).padding(7, 10);
      View* t = b->add<View>();
      t->grow().shrink(1).gap(1);
      t->add<Label>(settingName(id), 2, Label::Ink)->lines(2);
      const Json* d = fF.prefs.defaultOf(id);
      t->add<Label>(id == "workshop.commands" ? "Set in the Workshop's commands window" : settingText(id, fF.prefs.get(id)) + " now, " + (d ? settingText(id, *d) : std::string("nothing")) + " by default", 1, Label::Mut)->lines(2);
      if (const SettingRow* r = findSetting(id))
        b->add<Button>("Show", [this, label = r->label] { openSettings(*window(), fF.prefs, [f = &fF](const std::string& x) { f->cmds.run(x); }, "", label); })->tip = "Opens it in Settings";
      Button* x = b->add<Button>("✕", [this, id] { fF.prefs.reset(id); });
      x->tip = "Back to the default";
    }
    fAbout->setText(n ? count(n, "customisation") + ". Projects are never part of this list." : "Nothing is changed: Fortuan is as it came.");
    if (n) bar("Reset my customisations…", "Everything in this list back to the default, after a backup", [this] { command("customise.reset"); });
    for (auto& b : backupsOf().list()) if (b.why == kReset) {
      bar("Bring them back", "Your customisations as they were before the last reset", [this] { command("customise.bringBack"); });
      break;
    }
    bar("Save as a file…", "Every customisation as one file. The sound cards are never in it", [this] { command("customise.save"); });
    bar("Open a file…", "You see what it changes before anything happens", [this] { command("customise.open"); });
  }

  void backups(View* c) {
    const auto list = backupsOf().list();
    fAbout->setText("Fortuan keeps the last 3 backups of every setting on this computer. A reset and a restore make one first. Your projects are not touched.");
    bar("Back up now", "A copy of every setting on this computer", [this] { command("settings.backupNow"); fill(); });
    bar("Open a file…", "You see what it changes before anything happens", [this] { command("customise.open"); });
    if (list.empty()) c->add<Label>("No backup yet", 2, Label::Mut);
    for (size_t i = 0; i < list.size(); ++i) {
      const SettingsBackup b = list[i];
      const auto diff = backupsOf().differences(b);
      Box* box = c->add<Box>(Box::Panel, 6);
      box->padding(9, 10).gap(5);
      View* l = box->add<View>();
      l->row().alignItems(1).gap(8);
      View* t = l->add<View>();
      t->grow().shrink(1).gap(1);
      t->add<Label>(backupTime(b.at) + (b.why.empty() ? "" : ", " + b.why), 2, Label::Ink)->lines(2);
      t->add<Label>((diff.empty() ? std::string("The same as now") : count(diff.size(), "setting") + (diff.size() == 1 ? " differs" : " differ") + " from now") +
                        (b.version.empty() ? "" : " · made with " + b.version), 1, Label::Mut);
      if (!diff.empty()) l->add<Button>(fOpen == b.at ? "Hide" : "What differs", [this, at = b.at] { later([this, at] { fOpen = fOpen == at ? 0 : at; fill(); }); });
      l->add<Button>("Restore…", [this, b] { restoreAsk(fF, *window(), b, "Restore the settings from " + backupTime(b.at) + "?"); })->tip = "Your settings as they are now are backed up first";
      l->add<Button>("Save as a file…", [this, b] { saveFile(fF, fHost, b); });
      if (fOpen == b.at) for (auto& d : diff) box->add<Label>(d, 1, Label::Lab)->lines(3);
    }
  }
  SettingsBackups backupsOf() { return SettingsBackups(fF.prefs, fF.info.product.empty() ? fF.info.version : fF.info.product); }

 public:
  // the window goes away, a click on the screen picks a button, and the window is back with that one
  static void pick(AppFrame& f, Host& h) {
    Window* w = fOpenView ? fOpenView->window() : nullptr;
    if (!w) return;
    w->closeLayer(fOpenView);
    controlsApi().pick([&f, &h, w](const std::string& id) { openSettingsTools(f, h, *w, ToolsTab::Controls, id); });
  }
  static void saveFile(AppFrame& f, Host& h, const SettingsBackup& b) {
    const std::string text = SettingsBackups(f.prefs, b.version).fileText(b);
    h.saveFileDialog("fortuan-customisations.json", [&f, text](std::string path) {
      if (path.empty()) return;
      if (writeFileAtomic(path, text)) f.notices.post("Saved: " + path, 1, Notices::Loud);
      else f.notices.post("The file could not be written: " + path, 3, Notices::Loud);
    });
  }
  static void restoreAsk(AppFrame& f, Window& w, const SettingsBackup& b, const std::string& title) {
    const std::string v = f.info.product.empty() ? f.info.version : f.info.product;
    const auto diff = SettingsBackups(f.prefs, v).differences(b);
    if (diff.empty()) { f.notices.post("Nothing to change: the settings are the same as now", 0, Notices::Loud); return; }
    std::string body = "Your settings as they are now are backed up first. Your projects are not touched.\n";
    for (size_t i = 0; i < diff.size() && i < 10; ++i) body += "\n" + diff[i];
    if (diff.size() > 10) body += "\n… and " + std::to_string(diff.size() - 10) + " more";
    openDialog(w, title, body, {"Cancel", "Restore"}, [&f, b, v](int i) {
      if (i != 1) return;
      SettingsBackups s(f.prefs, v);
      if (!s.keep("before a restore", unixNow())) { f.notices.post("The backup could not be saved, so nothing was changed", 3, Notices::Loud); return; }
      f.notices.post(count((size_t)s.restore(b), "setting") + " changed", 1, Notices::Loud);
    });
  }

 private:
  AppFrame& fF;
  Host& fHost;
  ToolsTab fTab;
  Button* fTabs[4] = {};
  TextField* fSearch;
  Label* fAbout;
  View* fBar;
  ScrollView* fScroll;
  std::vector<RawRow*> fRaw;
  std::vector<std::function<void()>> fLater;
  long long fOpen = 0;  // the backup whose differences are listed
  float fW = 780, fH = 700;
  int fObs = 0;
  static inline View* fOpenView = nullptr;
};
}  // namespace

ControlsApi& controlsApi() { static ControlsApi a; return a; }

void openSettingsTools(AppFrame& f, Host& host, Window& w, ToolsTab tab, const std::string& search) {
  w.openLayer(std::make_unique<ToolsView>(f, host, tab, search), {0, 0}, true);
}

void addSettingsTools(AppFrame& f, Host& host, Window& w) {
  auto add = [&](const char* id, const char* title, const char* group, const char* keywords, std::function<void()> run) {
    CommandDef d;
    d.id = id; d.title = title; d.group = group; d.keywords = keywords; d.run = std::move(run);
    f.cmds.add(std::move(d));
  };
  auto store = [&f] { return SettingsBackups(f.prefs, f.info.product.empty() ? f.info.version : f.info.product); };
  auto reset = [&f, store](const char* why, bool shortcuts) {
    SettingsBackups s = store();
    if (!s.keep(why, unixNow())) { f.notices.post("The backup could not be saved, so nothing was reset", 3, Notices::Loud); return; }
    f.notices.post(count((size_t)s.resetAll(shortcuts), "setting") + " back at the default. Workshop › Backups brings them back", 1, Notices::Loud);
  };
  add("view.workshop", "Workshop: every setting by its id", "View", "advanced settings list id", [&f, &host, &w] { openSettingsTools(f, host, w, ToolsTab::All); });
  add("view.whatIsChanged", "What is changed", "View", "customisation reset", [&f, &host, &w] { openSettingsTools(f, host, w, ToolsTab::Changed); });
  add("view.controls", "Customise the buttons…", "View", "controls hide rename move transport top bar toolbar", [&f, &host, &w] { openSettingsTools(f, host, w, ToolsTab::Controls); });
  add("view.controlsReset", "Bring all buttons back", "View", "controls hidden renamed moved reset transport bar", [&f] {
    if (!controlsApi().resetAll) return;
    controlsApi().resetAll();
    f.notices.post("Every button is back as it came", 1, Notices::Loud);
  });
  add("settings.backups", "Settings backups…", "View", "restore backup settings", [&f, &host, &w] { openSettingsTools(f, host, w, ToolsTab::Backups); });
  add("settings.backupNow", "Back up every setting now", "View", "backup settings", [&f, store] {
    if (store().keep("made by hand", unixNow())) f.notices.post("Settings backed up", 1, Notices::Loud);
    else f.notices.post("The backup could not be saved", 3, Notices::Loud);
  });
  add("customise.save", "Save my customisations as one file", "View", "settings export file", [&f, &host, store] {
    SettingsBackup b;
    b.at = unixNow(); b.why = "saved as a file"; b.version = f.info.product.empty() ? f.info.version : f.info.product;
    for (auto& id : f.prefs.changedIds()) if (!ownData(f.prefs, id)) b.values.set(id, f.prefs.get(id));
    ToolsView::saveFile(f, host, b);
  });
  add("customise.open", "Open a customisations file", "View", "settings import file", [&f, &host, &w] {
    host.openFileDialog([&f, &w](std::vector<std::string> paths) {
      if (paths.empty()) return;
      std::string text, why;
      SettingsBackup b;
      if (!readFile(paths[0], &text)) why = "The file could not be read";
      else if (SettingsBackups::fromText(text, b, &why)) { ToolsView::restoreAsk(f, w, b, "Use the settings in this file?"); return; }
      f.notices.post(why, 3, Notices::Loud);
    });
  });
  add("customise.reset", "Reset my customisations…", "View", "defaults settings shortcuts", [&w, reset] {
    openDialog(w, "Reset my customisations?", "Settings, your shortcuts, macros and toolbar go back to the defaults. A backup is kept first, and “Bring them back” undoes it. Your projects are not touched.",
               {"Cancel", "Reset my customisations"}, [reset](int i) { if (i == 1) reset(kReset, true); });
  });
  add("customise.bringBack", "Bring my customisations back", "View", "undo reset settings", [&f, &w, store] {
    for (auto& b : store().list()) if (b.why == kReset) { ToolsView::restoreAsk(f, w, b, "Bring your customisations back?"); return; }
    f.notices.post("No reset to undo", 0, Notices::Loud);
  });
  add("help.resetAll", "Reset every setting…", "Help", "defaults", [&w, reset] {
    openDialog(w, "Reset every setting?", "All settings go back to their defaults. A backup is kept first (Workshop › Backups). Your projects and your keyboard shortcuts are not touched.",
               {"Cancel", "Reset"}, [reset](int i) { if (i == 1) reset("before Reset every setting", false); });
  });
}

}  // namespace fn::frame
