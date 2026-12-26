// Fortuan Native: more mouse tools (Ilja, 25 Dec 2026: "a function like Logic Pro where you can add a third tool ... up to how
// many tools there actually are"). Beside the tools of the left and the right button, a tool can sit on a key held with a click
// or on another mouse button, or on a key that lends it to the left button for as long as it is held (a hold key). None until
// the user adds one in Settings > Shortcuts > Mouse tools. Which one is in the hand: ArrangeScreen::moreLit, toolNow, toolShown.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "arrange/arrange.h"
#include "pianoroll/piano_roll.h"

namespace fn::ui {

using MouseTrigger = ArrangeScreen::MouseTrigger;
using MouseTool = ArrangeScreen::MouseTool;
constexpr uint32_t kTriggerMods = kShift | kAlt | kCtrl | kCmd;
constexpr int kMouseButtons = 16;  // as many as a mouse can have here; from kKeyButton on: keys that a mouse sends (core/ui/view.h)
constexpr int kHoldKey = 1000;     // from here on in MouseTrigger::button: a key that is held, with the left button. Never a button of an event
inline bool isKeyButton(int button) { return button >= kKeyButton && button < kHoldKey; }
inline bool isHoldKey(int button) { return button >= kHoldKey; }
inline Key keyOfHold(int button) { return Key(button - kHoldKey); }
inline MouseTrigger holdOf(Key k) { return {0, kHoldKey + (int)k}; }
// it has a key or a button of its own (not a modifier with the left or right button, which means something else in many places)
inline bool ownTrigger(const MouseTrigger& t) { return t.button > 1; }
bool canHold(Key k);  // letters, digits, signs, F keys, the keypad; not Space, Enter, Escape, Tab, Delete, the arrows and the like

// the setting "arrange.mouseTools" as text: "mod+left=marquee;middle=scissors/slice;hold.Z=eraser". "mod" is Cmd on the Mac and Ctrl elsewhere, so a
// settings file goes from one to the other. What can't be read, a plain left or right click, and a second tool on the same
// trigger are left out
std::vector<MouseTool> readMouseTools(const std::string& text);
std::string writeMouseTools(const std::vector<MouseTool>& tools);

bool goodTrigger(const MouseTrigger& t);                 // not a plain left or right click: these have their own tool
std::string triggerName(const MouseTrigger& t);          // "⌘ + click", "Ctrl + right click", "Middle button"
std::string triggerKeys(uint32_t mods);                  // "⌥⌘", "Ctrl+Alt"; empty without a key
// what it did on clips until it got a tool; empty = nothing. command: for a hold key, the name of the command that has this key
std::string triggerWas(const MouseTrigger& t, const std::string& command = "");
const char* toolCommand(ArrangeScreen::Tool t);          // the command whose key picks a tool up; "" = none
void drawKeyCap(SkCanvas* c, const Ctx& x, const std::string& text, const SkRect& r, SkColor ink);  // a small key with its letter
float keyCapW(const std::string& text);                  // how wide it is
const std::vector<ArrangeScreen::Tool>& moreToolChoices();  // the tools it can have: Warp and Pitch open a view, so they stay with the left button
void drawMouse(SkCanvas* c, const SkRect& r, int button, SkColor col);  // a small mouse with that button filled (10 x 14)
void drawToolIcon(SkCanvas* c, ArrangeScreen::Tool t, const SkRect& r, SkColor col);

// the note editor's tools, for the second pick
struct NoteToolId { PianoRoll::Tool tool; const char* id; };
const std::vector<NoteToolId>& noteToolIds();
bool noteToolOf(const MouseTool& t, PianoRoll::Tool& out);  // false: it has none there, the press stays what it is
std::string noteToolName(const MouseTool& t);             // "The same there: Select", "Slice", or why it has none
std::vector<MenuItem> noteToolItems(const MouseTool& t, const std::function<void(const std::string& id)>& pick);  // the list to choose it from
bool sameNoteTool(ArrangeScreen::Tool t, PianoRoll::Tool& out);  // the note editor's tool that does the same

}  // namespace fn::ui
