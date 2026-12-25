// Fortuan Native: the live parts are put away for now (Ilja, 25 Dec 2026). That is the Arrange / Clips / Live switch over
// the ruler, and the Clips view and the Live view behind it. (The loop dock is gone for good; clips kept out of the song are in
// the Browser's Stash tab, arrange/stash_page.h.) The live
// section is being designed anew, so nothing is deleted: the views, their commands and their menu lines stay in the code,
// and a song keeps its scenes, its loops and its Live pages untouched.
//
// While this is false there is no way into them: no button, no key, no command in the palette, no line in a menu and no
// row in Settings. A song or a saved screen that was left in one of them opens in the arrangement.
// Set it to true and every one of them is back. A test of these parts sets it first thing in main(), before the app is
// built (the buttons, the commands and the menu bar read it once, while they are made).
#pragma once

namespace fn {
inline bool liveParts = false;

// for a test: the parts are there while this lives (what was made before or after it stays as it was made)
struct WithLiveParts {
  bool was = liveParts;
  WithLiveParts() { liveParts = true; }
  ~WithLiveParts() { liveParts = was; }
};
}  // namespace fn
