// Fortuan Native (task NGP5): the Workshop's Commands tab (the page's xtMc*, lane H) in C++.
// Every command with its key; your own keys (Shift+T, Mod+Alt+K); macros that chain commands and run as one undo step
// (registered as macro.<name>); My toolbar (buttons for chosen commands in the arrangement's top bar). Everything is
// kept in the settings (workshop.commands) in the page's commands.json form, which can be saved and opened as a file:
//   {"audiolab":"commands","version":1,"keys":{"id":"Shift+T"},"toolbar":["id"],"macros":{"k":{"name":"..","steps":["id"]}}}
// Command: view.commandsTab ("Workshop: commands, macros and my toolbar").
// The page's other Workshop tabs (CSS snippets, scripts, make from text, controls picker) edit the web page itself and
// have no native counterpart.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "platform/platform.h"

namespace fn {
class AppCore;
}

namespace fn::workshop {

struct Macro {
  std::string key, name;
  std::vector<std::string> steps;
};

void install(AppCore& app);
// the default keys change (the shortcuts of another DAW, ease/key_sets.h): `change` sees the registry without the own keys,
// which are laid over the new ones afterwards
void rebase(const std::function<void()>& change);

// "Shift+T", "Mod+Alt+K" -> key and mods (false = not a key); and back ("Mod+Shift+K")
bool parseKey(const std::string& text, Key& key, uint32_t& mods);
std::string keyText(Key key, uint32_t mods);

// what the Commands tab does (the tests call these too); each saves and applies at once
bool setKey(const std::string& id, const std::string& text, std::string* why = nullptr, std::string* lost = nullptr);  // "" = take it away
bool setToolbar(const std::string& id, bool on);
std::vector<std::string> toolbar();
std::string newMacro(const std::string& name);  // its key ("" = no name)
bool setSteps(const std::string& key, const std::vector<std::string>& steps);
bool renameMacro(const std::string& key, const std::string& name);
bool deleteMacro(const std::string& key);
std::vector<Macro> macros();
bool runMacro(const std::string& key);  // false = a step did not run (what ran stays, as one undo step)
std::string ownKey(const std::string& id);  // the own key's text ("" = none)
void resetKeys(const std::string& id);      // back to the first key ("" = every command)

std::string fileText();
bool applyFile(const std::string& text, std::string* why = nullptr);  // a broken file changes nothing

void open();  // the window

}  // namespace fn::workshop
