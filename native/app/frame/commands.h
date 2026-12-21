// Fortuan Native (task NUI stage 14): the ONE command registry. Menus, the command palette, keyboard shortcuts and (later)
// Push buttons and the assistant's tools all run the same entries; nothing keeps a second list of what the app can do.
// This replaces the page's xtCommands registry; ids stay the same ("transport.play", "view.themeNext", ...) so the parity
// list (docs/native-ui/parity.md, `command:<id>`) maps one to one.
#pragma once
#include <functional>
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
  bool palette = true;            // false = hidden from the palette (menu-only items)
};

struct Match {
  const CommandDef* cmd;
  int score;
};

class Registry {
 public:
  CommandDef& add(CommandDef c);  // an existing id is replaced (a stage re-registers its own)
  const CommandDef* find(const std::string& id) const;
  bool remove(const std::string& id);  // task NGP5: a deleted macro
  bool run(const std::string& id);  // false = unknown or disabled
  const std::vector<CommandDef>& all() const { return fCmds; }
  // Ranked by fuzzy match on title, group and keywords; empty query = recently run first, then the rest by group.
  std::vector<Match> search(const std::string& query, size_t limit = 50) const;
  std::vector<std::string> groups() const;
  std::vector<ui::MenuItem> menuFor(const std::string& group) const;  // ui menu items, in registration order
  // Puts every shortcut on the window (call again after adding commands: it replaces the earlier ones).
  void install(ui::Window& w);
  static std::string shortcutText(Key key, uint32_t mods);  // "⌘⇧K" on Mac, "Ctrl+Shift+K" elsewhere
  // Two commands with the same shortcut: returned as "idA / idB" pairs (a test keeps this empty).
  std::vector<std::string> conflicts() const;

 private:
  std::vector<CommandDef> fCmds;
  std::vector<std::string> fRecent;  // newest first
};

int fuzzyScore(const std::string& query, const std::string& text);  // -1 = no match; higher = better

// The palette: a modal box with a search field and the best matches; Up/Down, Enter runs, Escape closes.
ui::View* openPalette(ui::Window& w, Registry& r, const std::string& initial = "");

}  // namespace fn::frame
