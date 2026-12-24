// Fortuan Native: the start-up splash and the About picture.
// - openSplash(): the start-up splash (Ilja, 24 Dec 2026: "the cartouche wakes"): a full-window layer with the splash
//   card: a torch-lit wall of hieroglyphs (frame/wall.h) whose cartouche, our logo, wakes and lights the signs round it;
//   under it a dark band with "Fortuan", the version and what is going on. `step` is the loading: it is called on every
//   frame after the card is first drawn, until it returns true (so it is the real loading screen, and the light moves
//   while a step waits for another thread). Then the card stays one second, in which the cartouche is fully awake at the
//   latest after 0.75 s, and dives out; `done` runs when it is gone. A click or a key skips the wait.
// - Art::About: Ilja's wide axolotl picture of the About window (task SPN, 21 Dec 2026), compiled in (res/about.jpg;
//   tools/edits/spn paints the baked-in text out of his original). drawArt() fills a rectangle with it (cover) and draws
//   "Fortuan", "4 : 2 : 1" and "v<version> · Axolotl" exactly where his picture had them: every size and position is
//   measured on the original picture, in its pixels, so the title scales with the picture.
// No loop or timer: it uses the window's frame clock (wakeAt while it waits, animate() only while the splash is up).
#pragma once
#include <functional>
#include <string>

#include "core/ui/view.h"

class SkCanvas;

namespace fn::frame {

enum class Art { About };

// the version line under the title: "v1.789 · Axolotl" (set once at start-up by the app frame)
void setArtVersion(const std::string& version, const std::string& release);
const std::string& artVersionLine();

// draws the picture into dst (cover; ax/ay = which part stays when it is cut: 0 left/top, 0.5 centre, 1 right/bottom)
// and, with title, the three title lines on it. Clips to dst. False when the picture is missing (a dark fill is drawn).
bool drawArt(SkCanvas* c, const SkRect& dst, Art art, const TextKit& text, bool title = true, float ax = 0.5f, float ay = 0.5f);

// draws only the title lines of the picture (for a picture with a shade between it and the title)
void drawArtTitle(SkCanvas* c, const SkRect& dst, Art art, const TextKit& text, float ax, float ay);

ui::View* openSplash(ui::Window& w, std::function<bool()> step, std::function<void()> done);

}  // namespace fn::frame
