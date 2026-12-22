// Fortuan Native (task SPN, Ilja 21 Dec 2026): Ilja's two axolotl pictures and the title drawn live on them.
// - Art::Splash: the tall picture (splash, Settings card), Art::About: the wide one (About window). Both are compiled in
//   (res/splash.jpg, res/about.jpg; tools/edits/spn paints the baked-in text out of Ilja's originals).
// - drawArt() fills a rectangle with a picture (cover) and draws "Fortuan", "4 : 2 : 1" and "v<version> · Axolotl" exactly
//   where Ilja's picture had them: every size and position is measured on his original picture, in its pixels, so the
//   title scales with the picture. The web page draws the same (index.html #spwCss / #abaCss, task SPN).
// - openSplash(): the start-up splash, a full-window layer with the splash card; `work` runs on the frame after it is first
//   drawn (so it is the real loading screen), `done` once it has dived out. A click or a key skips the wait.
// No loop or timer: it uses the window's frame clock (wakeAt while it waits, animate() only during the 0.8 s dive).
#pragma once
#include <functional>
#include <string>

#include "core/ui/view.h"

class SkCanvas;

namespace fn::frame {

enum class Art { Splash, About };

// the version line under the title: "v1.789 · Axolotl" (set once at start-up by the app frame)
void setArtVersion(const std::string& version, const std::string& release);
const std::string& artVersionLine();

// draws the picture into dst (cover; ax/ay = which part stays when it is cut: 0 left/top, 0.5 centre, 1 right/bottom)
// and, with title, the three title lines on it. Clips to dst. False when the picture is missing (a dark fill is drawn).
bool drawArt(SkCanvas* c, const SkRect& dst, Art art, const TextKit& text, bool title = true, float ax = 0.5f, float ay = 0.5f);

// a view that shows one picture with its title (About header, Settings card)
// draws only the title lines of the picture (for a picture with a shade between it and the title)
void drawArtTitle(SkCanvas* c, const SkRect& dst, Art art, const TextKit& text, float ax, float ay);

class ArtView : public ui::View {
 public:
  std::function<void()> onClick;  // the Settings card opens the About page
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool key(const KeyEvent& e) override;
  bool canFocus() const override { return !!onClick; }
  ArtView(Art art, float ax, float ay, float radius) : fArt(art), fAx(ax), fAy(ay), fR(radius) {}
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  std::string describe() const override { return "Fortuan 4:2:1 " + artVersionLine(); }
  Art art() const { return fArt; }

 private:
  Art fArt;
  float fAx, fAy, fR;
};

ui::View* openSplash(ui::Window& w, std::function<void()> work, std::function<void()> done);

}  // namespace fn::frame
