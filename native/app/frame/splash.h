// Fortuan Native: the start-up splash.
// - openSplash(): the start-up splash (Ilja, 24 Dec 2026: "the cartouche wakes"): a full-window layer with the splash
//   card: a torch-lit wall of hieroglyphs (frame/wall.h) whose cartouche, our logo, wakes and lights the signs round it;
//   under it a dark band with "Fortuan", the version and what is going on. `step` is the loading: it is called on every
//   frame after the card is first drawn, until it returns true (so it is the real loading screen, and the light moves
//   while a step waits for another thread). Then the card stays one second, in which the cartouche is fully awake at the
//   latest after 0.75 s, and dives out; `done` runs when it is gone. A click or a key skips the wait.
// No loop or timer: it uses the window's frame clock (wakeAt while it waits, animate() only while the splash is up).
#pragma once
#include <functional>
#include <string>

#include "core/ui/view.h"

namespace fn::frame {

// the version line under the title: "v1.789 · Axolotl" (set once at start-up by the app frame)
void setArtVersion(const std::string& version, const std::string& release);
const std::string& artVersionLine();

ui::View* openSplash(ui::Window& w, std::function<bool()> step, std::function<void()> done);

}  // namespace fn::frame
