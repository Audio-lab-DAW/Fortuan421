// Fortuan Native: Settings > Shortcuts > Macro devices (Ilja, 25 Dec 2026: "if there is a Loupedeck connected, that you can add
// things on that as well. And any other similar macro devices"). It works like the page of the mouse beside it: the connected device
// is shown as it looks, with what is on its keys; press a key or turn a dial of the real one, or click it in the picture, and pick
// what it does; or drag a tool or a command onto it. A pad that nobody knows and that types keys is asked for by pressing its keys.
#pragma once
#include <functional>
#include <string>

#include "decks/decks.h"
#include "frame/commands.h"
#include "frame/settings.h"

namespace fn::frame {

std::function<void()> addDeckPage(ui::View* page, Prefs& p);  // call the answer once the page stands in a window
ui::View* openDeckSettings(ui::Window& w, Prefs& p, std::function<void(const std::string&)> run = {});

// the keys a typing pad sends, "deck.pad": "101.0;102.4" = Key and modifiers of each, in the order they were pressed
std::vector<std::pair<Key, uint32_t>> readPad(const std::string& text);

// for tests: where a control stands in the picture, where a thing to drag stands (window points)
SkRect deckControlRect(ui::View* picture, int control);
SkRect deckChipRect(ui::View* tray, const std::string& action);

}  // namespace fn::frame
