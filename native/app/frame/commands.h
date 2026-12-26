// Fortuan Native (task NUI stage 14): the ONE command registry. Menus, the command palette, keyboard shortcuts and (later)
// Push buttons and the assistant's tools all run the same entries; nothing keeps a second list of what the app can do.
// This replaces the page's xtCommands registry; ids stay the same ("transport.play", "view.themeNext", ...) so the parity
// list (docs/native-ui/parity.md, `command:<id>`) maps one to one.
#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "core/ui/widgets.h"

namespace fn::frame {

struct CommandDef {
  std::string id;        // "view.themeNext"
  std::string title;     // "Next theme"
  std::string group;     // menu / palette group: "File", "Edit", "View", "Help", ...
  std::string keywords;  // extra words the palette matches ("colour skin look")
  Key key = Key::Unknown;
  uint32_t mods = 0;     // exact modifiers (kPrimary, kShift, kAlt); Unknown key = no shortcut
  std::function<void()> run;
  std::function<bool()> enabled;  // null = always
  std::function<bool()> checked;  // null = not a toggle
  // a button, a key or a menu entry a second time: closes what this command opened when that is no window (the Browser).
  // true = it was open and is closed. Windows need nothing: Registry::tap knows them.
  std::function<bool()> shut;
  bool acts = false;  // it does its work every time and only sometimes shows a window (the flip to the reference): never closes that
  bool palette = true;            // false = hidden from the palette (menu-only items, second names of another command)
  // where the key works: "" = everywhere; "arrange" / "notes" = only while that area has the keyboard (that area asks
  // Registry::keyed). A key does one job in each area, never two in one;
  // the note editor's keys win over the same key elsewhere.
  std::string where;
};

// something that is not a command but can be found in the palette: a track, a clip, a section, a device, a sample, a setting
struct Found {
  std::string title, kind;   // "Lead vocal", "Track"
  std::function<void()> run;
  int score = 0;
};

struct Match {
  const CommandDef* cmd;
  int score;
};

// one more key for a command (Shift+S also splits); it steps aside when another command gets that key
struct SecondKey {
  std::string id;
  Key key = Key::Unknown;
  uint32_t mods = 0;
  std::string where;
  bool off = false;  // the command has an own key or none: only that one counts
};

// a key that does something in the DAW whose shortcuts are on, and nothing in this app: it does not run Fortuan's own
// command on that key (a surprise for the hands), it says what is missing. what = "Strip silence window"
struct QuietKey {
  Key key = Key::Unknown;
  uint32_t mods = 0;
  std::string where, what;
};

class Registry {
 public:
  std::vector<SecondKey> second;
  std::vector<QuietKey> quiet;
  std::function<void(const std::string& what)> onQuiet;
  // own keys (the Workshop keeps them); the shortcuts window calls these
  std::function<std::string(const std::string& id, Key key, uint32_t mods)> ownKey;  // Unknown = no key; answers what to tell
  std::function<void(const std::string& id)> resetKey;        // back to the default ("" = every key)
  std::function<bool(const std::string& id)> keyChanged;      // ("" = any)
  // the shortcuts of other DAWs (ease/key_sets.h): what can be chosen, the one in use, and choosing one
  std::vector<std::pair<std::string, std::string>> keySets;  // {"logic", "Logic Pro"}
  std::function<std::string()> keySet;
  std::function<void(const std::string& id)> useKeySet;
  std::function<void()> keysChanged;  // the open shortcuts window: the keys are other ones now
  CommandDef& add(CommandDef c);  // an existing id is replaced (a stage re-registers its own)
  const CommandDef* find(const std::string& id) const;
  bool remove(const std::string& id);  // task NGP5: a deleted macro
  bool run(const std::string& id);  // false = unknown or disabled
  // the same from a button, a key or a menu: a second time closes the window that the first time opened (Ilja, 26 Dec 2026).
  // run() never closes one: that is for the palette, the assistant and code that wants the window there.
  bool tap(const std::string& id);
  bool isOpen(const std::string& id) const;  // the window this command opened is there
  std::function<std::string()> about;  // what is selected: a window of a clip or a track is another one for another clip
  std::function<void(const std::string& id, bool after)> onRun;  // before and after every command that runs ("do that again": ease/again.cpp)
  // a key ran into this command: onKey may take it (a key that is held means more than a tap, ease/holds.h), else it runs
  // `second`: it was not the command's first key (Shift+S for Split)
  bool runKey(const std::string& id, bool second = false);
  // the first key of a command may mean something else right now (New audio track's: Transform while there is a marquee). true = done.
  // The Mac's menu bar takes a Cmd key before the app does and asks here too (AppCore::command)
  std::function<bool(const CommandDef&)> keyMeans;
  std::function<bool(const CommandDef&)> onKey;
  std::function<bool(const std::string& id)> taken;  // asked first: true = something else did it (the picked devices take Copy, Group, Delete)
  std::function<bool(const CommandDef&)> allowed;  // false = not now (no song is open): it does not run and the palette leaves it out; null = all
  const std::vector<CommandDef>& all() const { return fCmds; }
  // Ranked by fuzzy match on title, group and keywords; empty query = recently run first, then the rest by group.
  std::vector<Match> search(const std::string& query, size_t limit = 50) const;
  // the other things the palette finds (from two letters on), best first
  std::vector<std::function<void(const std::string& query, std::vector<Found>& out)>> finders;
  std::function<void(const std::string& text, bool send)> ask;  // the Assistant, with the palette's words
  std::vector<Found> findThings(const std::string& query, size_t limit = 60) const;
  // the commands picked in the palette last, newest first (keys and buttons do not count; kept in the session file, so the palette still knows them after a restart)
  const std::vector<std::string>& recent() const { return fRecent; }
  void used(const std::string& id);
  void setRecent(std::vector<std::string> r) { fRecent = std::move(r); }
  std::vector<std::string> groups() const;
  std::vector<ui::MenuItem> menuFor(const std::string& group) const;  // ui menu items, in registration order
  // Puts every shortcut on the window (call again after adding commands: it replaces the earlier ones).
  void install(ui::Window& w);
  static std::string shortcutText(Key key, uint32_t mods);  // "⌘⇧K" on Mac, "Ctrl+Shift+K" elsewhere
  // the command whose key this is in the area `where` ("arrange", "notes"); null = none
  const CommandDef* keyed(const std::string& where, Key key, uint32_t mods) const;
  const CommandDef* hit(const std::string& where, const KeyEvent& e) const;  // the same for a pressed key, the keypad's own keys first
  bool press(const std::string& where, const KeyEvent& e);                   // runs it; true = the key is used up
  bool setKey(const std::string& id, Key key, uint32_t mods, const std::string& where = "");  // false = no such command
  // both have a key, it is the same one, and there is an area where both would answer
  static bool clash(const CommandDef& a, const CommandDef& b);
  // the shortcut of a command as shown ("" = none); a second name of a command shows the key of the first
  std::string keyText(const std::string& id) const;
  std::string keysText(const std::string& id) const;  // all its keys: "Ctrl+E / Shift+S"
  // true: this key does something else first (a mouse tool is held with it), so no menu and no tooltip promises it
  std::function<bool(Key key, uint32_t mods)> covered;
  // Two commands with the same shortcut: returned as "idA / idB" pairs (a test keeps this empty).
  std::vector<std::string> conflicts() const;

 private:
  std::string mark(const std::string& id) const;  // under which name its window is remembered
  ui::Window* fWin = nullptr;
  bool fMarked = false;  // the command that runs now has its window
  ui::View* fGot = nullptr;  // the window the last command that ran opened or brought forward
  std::map<std::string, std::string> fRuns;  // a command that only runs another one, and the name its window has
  bool free(const SecondKey& s) const;  // no command has it as its own key there
  std::vector<CommandDef> fCmds;
  std::vector<std::string> fRecent;  // newest first
};

std::string keyName(Key key);  // "F2", "Keypad 3": the keys shortcutText() has no sign for; "" = none
bool wordsIn(const std::string& query, const std::string& text);  // every word of the query is somewhere in the text
int fuzzyScore(const std::string& query, const std::string& text);  // -1 = no match; higher = better

// The palette: a modal box with a search field and the best matches; Up/Down, Enter runs, Escape closes.
ui::View* openPalette(ui::Window& w, Registry& r, const std::string& initial = "");

}  // namespace fn::frame
