// Fortuan Native: more mouse tools (Ilja, 25 Dec 2026: "a function like Logic Pro where you can add a third tool ... up to how
// many tools there actually are"). Beside the tools of the left and the right button, a tool can sit on a key held with a click
// or on another mouse button. None until the user adds one in Settings > Arrange > Mouse tools.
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
constexpr int kMouseButtons = 16;  // as many as a mouse can have here
// The side buttons of many mice (all with a number pad under the thumb) send keys of the keyboard, not buttons. A key the user
// taught as a button counts as one: kKeyButton + its Key. Pressed over the tracks or the notes it is a press of that tool.
constexpr int kKeyButton = 100;
inline bool isKeyButton(int button) { return button >= kKeyButton; }

// the setting "arrange.mouseTools" as text: "mod+left=marquee;middle=scissors/slice". "mod" is Cmd on the Mac and Ctrl elsewhere, so a
// settings file goes from one to the other. What can't be read, a plain left or right click, and a second tool on the same
// trigger are left out
std::vector<MouseTool> readMouseTools(const std::string& text);
std::string writeMouseTools(const std::vector<MouseTool>& tools);

bool goodTrigger(const MouseTrigger& t);                 // not a plain left or right click: these have their own tool
std::string triggerName(const MouseTrigger& t);          // "⌘ + click", "Ctrl + right click", "Middle button"
std::string triggerKeys(uint32_t mods);                  // "⌥⌘", "Ctrl+Alt"; empty without a key
std::string triggerWas(const MouseTrigger& t);           // what it did on clips until it got a tool; empty = nothing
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
