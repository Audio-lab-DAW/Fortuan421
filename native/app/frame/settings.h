// Fortuan Native (task NUI stage 14): Settings as data. The schema below is the whole list of settings of the app (10 tabs,
// from the page's Settings rows that survived the switch audit, docs/native-ui/parity.md). The window is built from it:
// no tab is hand-drawn. Stages that need a setting add a row here and read it with Prefs::get(id).
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "frame/store.h"

namespace fn::frame {

struct SettingRow {
  enum Kind { Toggle, Choice, Slider, Number, Text, Action, Header, Info };  // Info: a read-out (settingLive)
  Kind kind = Toggle;
  std::string id;      // "look.zoom" (tab.key); an Action's id is the command it runs
  std::string label;
  std::string hint;    // one short line under the label
  Json def;            // default (bool, number or string)
  std::vector<std::string> options;  // Choice: "value|Shown name"
  double lo = 0, hi = 1, step = 0.01;  // Slider / Number
  std::string unit;    // " %", " ms", " dB"
  std::string keywords;
  bool restart = false;  // used from the next start
};

struct SettingTab {
  std::string id, title;
  std::vector<SettingRow> rows;
};

const std::vector<SettingTab>& settingsSchema();
// the four rows of the window from top to bottom ("arr", "fx", "tr", "map"), from the text of layout.order; a damaged text = the default
std::vector<std::string> layoutOrder(const std::string& text);
void addMoreSettings(std::vector<SettingTab>& tabs);  // settings_more.cpp (task NGP): the page's remaining rows
void defineSettings(Prefs& p);  // registers every default
const SettingRow* findSetting(const std::string& id);
// rows matching a search text (label, hint, keywords, tab title), in schema order
std::vector<std::pair<const SettingTab*, const SettingRow*>> searchSettings(const std::string& q);

// The Settings window: fixed size, tab list on the left, search on top, a row's ↺ puts it back to its default.
// `run` executes an Action row's command id.
ui::View* openSettings(ui::Window& w, Prefs& p, std::function<void(const std::string&)> run = {},
                       const std::string& tab = "", const std::string& search = "");
// One page of a tab in the shape of Mixer channels (settings_visual.cpp): every section a strip of small pictures with its
// rows beside it, short sections side by side. `sub` = which page of the tab (settingSubPages), addRow puts one compact row
// into a section and returns it.
void addVisualPage(ui::View* page, const SettingTab& t, int sub, Prefs& p,
                   const std::function<ui::View*(ui::View*, const SettingRow&)>& addRow);
// choices only the running app knows (the sound card names): "value|Shown name" by row id
std::map<std::string, std::vector<std::string>>& settingChoices();
// An option as it is shown: the option "display" (as fast as the screen) says how fast the screen the window is on is, "As
// fast as the screen (240 a second)". Without a known rate (the web preview) it is the label alone.
std::string optionText(const std::string& value, const std::string& label);
// how many channels each audio input has, by its uid ("" = the system's default); empty until the engine has listed them
std::map<std::string, int>& inputChannels();
// Rows that say what is going on now, by id: the read-out of an Info row, the button of an Action row (else "Open…"), the
// line under the label (else the row's hint). Read when the page opens and twice a second while such a row is on screen.
struct SettingLive { std::function<std::string()> value, button, hint; };
std::map<std::string, SettingLive>& settingLive();
std::function<void()>& settingsClosed();
// More of a page than rows: a part of the app draws its own things under the rows of a tab, by tab id (the chord sets)
std::map<std::string, std::function<void(ui::View* page)>>& settingsExtra();  // the window went away (a test tone ends with it)
inline bool hasValue(const SettingRow& r) { return r.kind != SettingRow::Header && r.kind != SettingRow::Action && r.kind != SettingRow::Info && !(r.kind == SettingRow::Slider && r.def.num() < r.lo); }  // a slider that shows the sound card has no default
// Some rows of the schema by id, as a list view of their own (the Export window shows the Export rows this way)
std::unique_ptr<ui::View> makeSettingsList(Prefs& p, const std::vector<std::string>& ids,
                                           std::function<void(const std::string&)> run = {}, bool withIds = false);
std::string settingName(const std::string& id);                 // "General › Interface size" (the id itself without a row)
std::string settingText(const std::string& id, const Json& v);  // a value as the window shows it
// a line under a row that is worked out when it is shown ("project.save": the song's name and file), by row id
std::map<std::string, std::function<std::string()>>& settingNotes();
// "What is changed": every setting that differs from its default (text lines, "Tab › Label: value")
std::vector<std::string> describeChanges(const Prefs& p);

}  // namespace fn::frame
