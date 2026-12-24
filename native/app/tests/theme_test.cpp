// Fortuan Native: every theme over the whole main window (feature audit, "Themes reach every bar").
//   fortuan_native_theme_test --out DIR [--song FILE] [--only ID] [--scale N]   writes theme-<id>.png, theme-<id>-mixer.png (Mixer
//   open) and theme-<id>-levels.png; --scale 2 makes the pictures twice as sharp (for a before and after)
// A bar that keeps Orbit night's dark colours shows as a dark strip in a light theme: every bar must be light there, and a
// change back to Orbit night must give the first picture again.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include "arrange/arrange.h"
#include "pianoroll/piano_roll.h"
#include "core/app_core.h"
#include "core/text.h"
#include "core/ui/theme.h"
#include "core/ui/view.h"
#include "core/ui/win_tab.h"
#include "frame/frame.h"
#include "mixer/mixer.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"

namespace fs = std::filesystem;
using namespace fn;

namespace {
int fails = 0;
void check(bool ok, const std::string& what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++fails;
}
struct TestHost : Host {
  std::string dir;
  int dark = -1;
  int systemDark() override { return dark; }
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void saveFileDialog(const std::string&, std::function<void(std::string)> done) override { done(""); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};
float lum(SkColor c) { return (0.299f * SkColorGetR(c) + 0.587f * SkColorGetG(c) + 0.114f * SkColorGetB(c)) / 255; }
}  // namespace

int main(int argc, char** argv) {
  std::string out = "theme-out", song, only;
  int S = 1;  // device pixels to a point in the pictures
  for (int i = 1; i + 1 < argc; i += 2) {
    std::string a = argv[i];
    if (a == "--out") out = argv[i + 1];
    else if (a == "--song") song = argv[i + 1];
    else if (a == "--only") only = argv[i + 1];
    else if (a == "--scale") S = std::max(1, std::atoi(argv[i + 1]));
  }
  fs::create_directories(out + "/state");
  TestHost host;
  host.dir = out + "/state";
  const int W = 1440, H = 900;
  auto app = std::make_unique<AppCore>(host, 0, false);
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W * S, H * S, SkColorSpace::MakeSRGB()));
  double now = 0;
  auto frames = [&](int n) {
    for (int i = 0; i < n; ++i) {
      now += 1 / 60.0;
      if (!app->needsFrame(now)) continue;
      app->draw(surf->getCanvas(), W * S, H * S, (float)S, now);
      app->frameDone({2.0, -1, 16.7});
    }
  };
  auto shot = [&](const std::string& name) {
    SkBitmap bm;
    bm.allocN32Pixels(W * S, H * S);
    surf->readPixels(bm, 0, 0);
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, bm.pixmap(), {});
    return bm;
  };
  frames(10);
  if (!song.empty()) app->openSong(song);
  frames(60);
  auto& prefs = app->frame().prefs;
  auto same = [S](const SkBitmap& a, const SkBitmap& b) {
    int n = 0;
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) n += a.getColor(x * S, y * S) != b.getColor(x * S, y * S);
    return n;
  };
  auto mixer = [&](bool on) {
    if (app->arrangement()->mixer()->hidden() == on) app->frame().cmds.run("view.mixer");
    frames(40);
  };
  prefs.set("look.theme", frame::Json(std::string("orbit")));
  frames(60);
  for (int i = 0; i < 3; ++i) { app->ui().invalidateAll(); frames(3); }  // the lamps' light is a shader the first time and a kept picture after that
  const SkBitmap first = shot("theme-orbit-first");
  check(ui::pageC(0xff17191c) == 0xff17191c && ui::pageC(0xff4c8dff) == 0xff4c8dff, "Orbit night keeps the page's colours");
  for (const std::string& id : ui::Theme::ids()) {
    if (!only.empty() && id != only) continue;
    prefs.set("look.theme", frame::Json(id));
    frames(60);
    const SkBitmap a = shot("theme-" + id);
    const ui::Theme t = ui::Theme::load(id);
    // rows and columns of the window that stay dark in a light theme (a row is one bar when most of it is dark)
    int dark = 0, bright = 0;
    for (int y = 0; y < H - 110; y += 2) {  // the Map's scopes at the bottom are dark screens in every theme
      int d = 0;
      for (int x = 0; x < W; x += 4) d += lum(a.getColor(x * S, y * S)) < 0.35f;
      dark += d > W / 4 * 6 / 10;
      bright += d < W / 4 * 4 / 10;
    }
    if (t.lk) {  // a look of another DAW: its own lanes, title bars and fader design
      // a look without a fader design of its own (Fortuan flat) keeps the usual faders
      check(prefs.text("mixer.fader") == (t.lkFader ? std::to_string(t.lkFader) : std::string("7")) && t.palette.size() >= 8, id + ": brings its faders and track colours");
      if (t.flat) {  // the design language's theme, with Ilja's picks of 24 December: his blue, the song's own colours, sharp corners
        const ui::Theme o = ui::Theme::load("orbit");
        check(t.accent == o.accent && t.radius == 1 && t.radiusL == 3, id + ": Orbit night's accent and the sharp corner scale");
        check(t.trackCol(0xffff0000) == 0xffff0000 && t.clipCol(0xffff0000) == 0xffff0000, id + ": a track's colour is shown as it is");
        check(o.trackCol(0xffff0000) == 0xffff0000 && !o.flat, "Orbit night shows a track's colour as it is");
        // a theme may ask for one band of track colours: every colour at one lightness, its hue kept, greys stay grey
        ui::Theme b = t;
        b.lkBandL = 0.735f;
        b.lkBandC = 0.108f;
        auto light = [](SkColor k) { return 0.2126f * SkColorGetR(k) + 0.7152f * SkColorGetG(k) + 0.0722f * SkColorGetB(k); };
        const SkColor red = b.trackCol(0xffff0000), navy = b.trackCol(0xff000080), grey = b.trackCol(0xff555555);
        check(std::abs(light(red) - light(navy)) < 34 && SkColorGetR(red) > SkColorGetB(red) + 40 && SkColorGetB(navy) > SkColorGetR(navy) + 40,
              "a band of track colours: a loud red and a dark blue come out equally light, each in its hue");
        check(std::abs((int)SkColorGetR(grey) - (int)SkColorGetB(grey)) < 3, "a band of track colours: a grey track stays grey");
        check(b.clipCol(0xffff0000) == red && b.trackCol(0x80ff0000) >> 24 == 0x80, "a band of track colours: clips and headers share the colour, and it keeps its alpha");
        // step 2 of the flat look: a window's corner is the theme's (4 here, the pill's curve elsewhere), and no pane of
        // the window's foot is glass: nothing is seen through
        check(t.radiusW == 4 && o.radiusW == ui::kWindowCorner && ui::windowCorner() == 4 && ui::WinTab::corner() == 4, id + ": windows have the sharp corner, Orbit night the pill's");
        ui::ArrangeScreen* A = app->arrangement();
        check(app->ui().floating.panes && app->ui().floating.panes().empty(), id + ": no pane of the window's foot is glass");
        // the transport bar's pane: the theme's panel grey with one thin line around it
        if (ui::View* bar = A->transportRow() && !A->transportRow()->children().empty() ? A->transportRow()->children()[0].get() : nullptr) {
          const SkRect r = bar->winRect();
          auto at = [&](float x, float y) { return a.getColor((int)std::floor(x * S), (int)std::floor(y * S)); };
          const float my = std::floor(r.centerY());
          check(at(r.left() + 0.5f, my) == t.line && at(r.right() - 0.5f, my) == t.line && at(r.left() + 2.5f, my) == t.panel,
                id + ": the transport bar is a solid panel with one thin line");
        }
      }
      if (id == "studio-protools" && !song.empty()) check(bright > 100, id + ": a light arrangement (" + std::to_string(bright) + " light rows)");
    } else if (t.light) check(dark < 12, id + ": no dark bar left (" + std::to_string(dark) + " dark rows)");
    else check(bright < 60, id + ": stays dark (" + std::to_string(bright) + " light rows)");
    mixer(true);
    shot("theme-" + id + "-mixer");
    {
      ui::MixerPanel* M = app->arrangement()->mixer();
      M->opts.meters = true;
      M->optsChanged();
      frames(10);
      shot("theme-" + id + "-levels");
      M->opts.meters = false;
      M->optsChanged();
    }
    mixer(false);
  }
  prefs.set("look.theme", frame::Json(std::string("orbit")));
  frames(60);
  check(prefs.text("mixer.fader") == "7", "back to Orbit night: the usual faders");
  const int diff = same(first, shot("theme-orbit-again"));
  check(diff < 400, "back to Orbit night gives the same picture (" + std::to_string(diff) + " pixels differ)");
  // the flat look takes no picture of what is behind its panes, also while the song scrolls behind them; Orbit night's
  // glass does (the same scroll, as the proof that the check sees it)
  if (only.empty() || only == "flat") {
    ui::ArrangeScreen* A = app->arrangement();
    auto scrolled = [&] {
      frames(30);
      const int pics = A->foot()->pictures;
      for (int k = 0; k < 6; ++k) { A->scrollBy(k < 3 ? 2.0 : -2.0, 0); frames(4); }
      return A->foot()->pictures - pics;
    };
    const int glass = scrolled();
    prefs.set("look.theme", frame::Json(std::string("flat")));
    const int flat = scrolled();
    prefs.set("look.theme", frame::Json(std::string("orbit")));
    frames(30);
    check(flat == 0 && glass > 0, "flat: a scroll behind the panes takes no picture of it (" + std::to_string(flat) + "; Orbit night's glass " + std::to_string(glass) + ")");
  }
  // "Also recolour the tracks": only with the look of another DAW
  if (song::Song* sg = app->arrangement()->song(); sg && !sg->tracks.empty()) {
    const SkColor c0 = sg->tracks[0].color;
    prefs.set("look.theme", frame::Json(std::string("studio-reaper")));
    check(sg->tracks[0].color == c0, "a look leaves the tracks' colours alone");
    prefs.set("look.theme", frame::Json(std::string("orbit")));
    prefs.set("look.recolourTracks", frame::Json(true));
    prefs.set("look.theme", frame::Json(std::string("studio-cubase")));
    frames(5);
    check(sg->tracks[0].color == ui::Theme::load("studio-cubase").palette[0], "with the setting on it brings its own colours");
    prefs.set("look.recolourTracks", frame::Json(false));
    prefs.set("look.theme", frame::Json(std::string("orbit")));
    frames(5);
  }
  // the computer's light or dark mode: only the themes with two halves follow
  {
    auto id = [&] { return app->ui().theme().id; };
    host.dark = 1;
    app->systemLookChanged();
    check(id() == "orbit", "Orbit night has one half and stays");
    prefs.set("look.theme", frame::Json(std::string("blueprint")));
    check(id() == "blueprint", "Blueprint on a dark computer is dark");
    host.dark = 0;
    app->systemLookChanged();
    check(id() == "blueprint-light" && prefs.text("look.theme") == "blueprint", "the computer goes light: its light half");
    prefs.set("look.theme", frame::Json(std::string("patent")));
    prefs.set("look.theme", frame::Json(std::string("patent-dark")));
    check(id() == "patent-dark" && !prefs.flag("look.follow"), "picking the other half by hand stops the following");
    prefs.set("look.follow", frame::Json(true));
    check(id() == "patent", "Follow system appearance on again: the light half");
    host.dark = -1;
    prefs.set("look.theme", frame::Json(std::string("orbit")));
    frames(10);
  }
  // the note editors: one light, one dark theme (last: opening one selects its track)
  std::string clip;
  if (auto* sg = app->arrangement()->song()) for (auto& tr : sg->tracks) for (auto& cl : tr.clips) if (clip.empty() && cl.midi) clip = cl.id;
  if (!clip.empty() && app->arrangement()->openPianoRoll(clip))
    for (const char* id : {"chart", "blueprint", "blueprint-light"}) {
      app->arrangement()->pianoRoll()->setHost(true);
      prefs.set("look.theme", frame::Json(std::string(id)));
      frames(60);
      shot(std::string("theme-") + id + "-notes");
      app->arrangement()->pianoRoll()->setHost(false);
      frames(60);
      shot(std::string("theme-") + id + "-notes-window");
      app->arrangement()->pianoRoll()->setHost(true);
      frames(60);
    }
  std::printf("%d failed\n", fails);
  return fails ? 1 : 0;
}
