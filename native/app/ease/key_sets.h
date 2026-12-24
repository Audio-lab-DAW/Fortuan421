// Fortuan Native (Ilja, 24 Dec 2026: "for people that come from other programs, it might be easier to use shortcuts that
// are based from FL Studio or Pro Tools or Logic. So you should be able to turn it on in the settings"): the shortcuts of
// other DAWs as whole sets. Settings > General > Help on screen > Shortcuts like (keys.set), and at the top of the
// Keyboard shortcuts window. The tables are in key_sets.cpp, the commands they need in set_commands.cpp, where every key
// comes from and what was left out in docs/native-ui/shortcut-sets.md.
//
// "fortuan" is the app's own table (keys.cpp) and always the start: a set lays its lines over it.
//   - a command the set names has the keys of the set and no others;
//   - every other command keeps Fortuan's key where the set leaves that key free;
//   - a key that does something in that DAW and nothing here is quiet: it says so and never runs another command;
//   - own keys (the Workshop's) lie on top and stay when the set changes.
#pragma once
#include <string>
#include <vector>

#include "platform/platform.h"

namespace fn {
class AppCore;
namespace ease {

struct KeySet { const char *id, *name; };
const std::vector<KeySet>& keySets();  // "fortuan" first
const char* keySetName(const std::string& id);

struct SetKey {
  std::string id;     // the command; "" = a quiet key
  std::string what;   // a quiet key: what it does in that DAW
  std::string where;  // "", "arrange", "notes" (CommandDef::where)
  Key key = Key::Unknown;
  uint32_t mods = 0;
};
// the lines of a set for the Mac or for Windows. The Mac's Control key only stands in lines for the Mac; it is kCtrl there,
// and where the primary key is Ctrl itself (a test on Linux) kCmd stands in for it. bad: lines that say nothing (a test)
std::vector<SetKey> keySetLines(const std::string& set, bool mac, std::vector<std::string>* bad = nullptr);

// the keys of the registry follow the set; the caller puts them on the window (workshop::rebase does it all)
void applyKeySet(AppCore& app, const std::string& set, bool mac);
void installKeySets(AppCore& app);     // at the end of installKeys: remembers Fortuan's own table and follows the setting
std::string keySetNow(AppCore& app);   // the setting, "fortuan" for anything unknown
bool keySetOn(AppCore& app);           // another DAW's set is in use
std::string homeWhere(const std::string& id);  // where Fortuan's own key of a command works (own keys keep that area)

void installSetCommands(AppCore& app);  // set_commands.cpp
bool noteEditorHasKeys(AppCore& app);   // the note editor has the keyboard (daw_keys.cpp)

}  // namespace ease
}  // namespace fn
