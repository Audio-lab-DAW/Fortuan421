// Fortuan Native: Settings > Shortcuts > Keys (Ilja, 25 Dec 2026: "we do not have a shortcuts tab in the settings. I think
// that's probably very important"). Every command of the one registry with its keys, found by its name or by pressing the
// key, changed with a click. The Keyboard shortcuts window of before is this page: help.shortcuts opens Settings here.
// The search field of Settings shows the lines that match too (addKeyHits).
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "frame/commands.h"
#include "frame/settings.h"

namespace fn::frame {

struct KeyRow {
  std::string group, title, keys, id;
  bool conflict = false;  // another command has the same key
};
// the commands with a key, grouped in registration order; with a query also those without one
std::vector<KeyRow> keyRows(const Registry& r, const std::string& query = "");
std::vector<std::string> keyCaps(Key key, uint32_t mods);  // one text for each key to press: "Ctrl", "Shift", "K"
std::string keyChapter(const CommandDef& c);  // the heading it stands under on the page ("Clips", "Note editor")

// what the foot of the Settings window tells about the line under the pointer (all empty = nothing under it)
using KeySay = std::function<void(const std::string& name, const std::string& sub, const std::string& text)>;

class KeyList : public ui::View {
 public:
  KeyList(Registry& r, KeySay say, std::string hits = "");  // hits: only the lines that match, without the tools (the search of Settings)
  ~KeyList() override;
  bool key(const KeyEvent& e) override;  // true while it waits for a key: everything goes to it, Esc too
  bool canFocus() const override { return true; }
  void wake(double now) override;
  std::string describe() const override { return "List of shortcuts"; }
  bool hitSelf(SkPoint) const override { return false; }

  // for its lines
  void waitFor(const std::string& id);  // the next keys become this command's; "" = no longer
  const std::string& waits() const { return fWaits; }
  void find(const std::string& words);
  void findKey(Key key, uint32_t mods, bool any = false);  // only what is on this key (any = with whatever is held); Unknown = everything again
  Key onlyKey() const { return fKey; }
  bool listens() const { return fListen; }
  std::function<void()> onFill;  // the lines are made again: the picture of the keyboard over them follows
  void focusChanged() override;
  int shown() const { return fShown; }
  Registry& reg() { return fReg; }
  void later(std::function<void()> f);  // a click changes the list: after the click is over
  void again() { later([this] { fill(); }); }
  const KeySay& say() const { return fSay; }

 private:
  void fill();
  void chapterMenu();
  void listen(bool on);
  void ends();
  Registry& fReg;
  KeySay fSay;
  std::string fHits, fWaits, fWords, fChapter, fShow = "keys";
  Key fKey = Key::Unknown;
  uint32_t fMods = 0;
  bool fAnyMods = false;
  bool fListen = false;  // "Press a key to find it"
  int fShown = 0;
  ui::TextField* fSearch = nullptr;
  ui::Button *fPress = nullptr, *fChapters = nullptr, *fReset = nullptr;
  ui::View *fShows = nullptr, *fLines = nullptr;
  ui::Label* fCount = nullptr;
  std::vector<std::function<void()>> fLater;
};

// the commands of the running app and its computer's keyboard; empty in a test that opens Settings without the app (then the
// page only has its settings)
struct KeySource {
  Registry* cmds = nullptr;
  Host* host = nullptr;
};
KeySource& settingsKeys();
// the page: the user's keyboard with what is on every key, the settings, the list; null = without a list
KeyList* addKeysPage(ui::View* page, Prefs& p, const std::function<ui::View*(ui::View*, const SettingRow&)>& addRow, KeySay say);
// Settings on this page (help.shortcuts)
ui::View* openKeySettings(ui::Window& w, Prefs& p, std::function<void(const std::string&)> run);
// "Shortcuts › Keys" under the settings a search found; null = no command with a key matches
KeyList* addKeyHits(ui::View* page, const std::string& query, KeySay say);

}  // namespace fn::frame
