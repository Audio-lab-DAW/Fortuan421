// Fortuan Native: every theme over the whole main window (feature audit, "Themes reach every bar").
//   fortuan_native_theme_test --out DIR [--song FILE] [--only ID] [--scale N]   writes theme-<id>.png, theme-<id>-mixer.png (Mixer
//   open) and theme-<id>-levels.png; --scale 2 makes the pictures twice as sharp (for a before and after)
// First the theme maker (core/ui/theme_maker.h) on its own: every place of the sliders gives a theme that can be read. Then
// every saved theme on the app: a bar that keeps its dark colours shows as a dark strip in a light theme, so every bar must be
// light there, and a change back to Dark must give the first picture again.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include "arrange/arrange.h"
#include "pianoroll/piano_roll.h"
#include "core/app_core.h"
#include "core/live_parts.h"
#include "core/text.h"
#include "core/ui/theme.h"
#include "core/ui/theme_maker.h"
#include "core/ui/view.h"
#include "core/ui/win_tab.h"
#include "frame/frame.h"
#include "frame/settings_theme.h"
#include "mixer/mixer.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkData.h"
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

// ---- the theme maker

int apartOf(SkColor a, SkColor b) {
  return std::max({std::abs((int)SkColorGetR(a) - (int)SkColorGetR(b)), std::abs((int)SkColorGetG(a) - (int)SkColorGetG(b)), std::abs((int)SkColorGetB(a) - (int)SkColorGetB(b))});
}
// how far two colours are apart in lightness, strength and hue together (OKLab, times 100)
float feel(SkColor a, SkColor b) {
  float L1, C1, h1, L2, C2, h2;
  ui::toOklch(a, L1, C1, h1);
  ui::toOklch(b, L2, C2, h2);
  const float r = 0.0174533f, da = C1 * std::cos(h1 * r) - C2 * std::cos(h2 * r), db = C1 * std::sin(h1 * r) - C2 * std::sin(h2 * r);
  return 100 * std::sqrt((L1 - L2) * (L1 - L2) + da * da + db * db);
}
void makerChecks() {
  using namespace ui;
  // the code
  ThemeCode c;
  check(parseThemeCode("FT-24.90.-10.100.262", c) && c.b == 24 && c.c == 90 && c.w == -10 && c.k == 100 && c.a == 262 && printThemeCode(c) == "FT-24.90.-10.100.262", "a theme code is read and written the same");
  bool round = true;
  for (auto& s : builtInThemes()) { ThemeCode q; round &= parseThemeCode(s.code, q) && printThemeCode(q) == s.code; }
  check(round, "the code of every saved theme too");
  check(parseThemeCode("  ft-24.90.-10.100.262 \n", c) && printThemeCode(c) == "FT-24.90.-10.100.262", "spaces and small letters around a code do no harm");
  int taken = 0;
  for (const char* bad : {"", "FT-", "FT-1.2.3", "hello", "FT-1.2.3.4.5.6.7", "FT-a.b.c.d.e", "FT-50.50.0.70", "FT-50.50.0.70.262.99", "FT-1000000000000.5.5.5.5", "FT-50,50,0,70,262"}) taken += parseThemeCode(bad, c);
  check(taken == 0, "what is no theme code is refused (" + std::to_string(taken) + " taken)");
  // the default is the flat look as Ilja picked it on 24 December (his tones, his blue)
  const Theme d = Theme::load("dark");
  check(apartOf(d.bg, 0xff161618) <= 2 && apartOf(d.panel, 0xff1e1f20) <= 2 && apartOf(d.strip, 0xff292a2c) <= 2 && apartOf(d.line, 0xff2d2e2f) <= 2 && apartOf(d.display, 0xff0e0f10) <= 2 &&
        apartOf(d.ink, 0xffe4e4e6) <= 2 && d.accent == 0xff4c8dff && d.accentFill == 0xff2f6fe6 && d.flat && d.radius == 1 && d.radiusL == 3 && d.radiusW == 4,
        "Dark is the flat look: its greys, its blue, its sharp corners");
  // Bright dark: lighter panels, and clips that stand out more from the lane than in Dark
  const Theme v = Theme::load("bright-dark");
  const SkColor clip = 0xff4c8dff;
  check(contrastOf(v.panel, SK_ColorBLACK) > contrastOf(d.panel, SK_ColorBLACK) && !v.light && contrastOf(mix(clip, v.lkLane, v.lkClipA), v.lkLane) > 1.4f * contrastOf(mix(clip, d.lkLane, d.lkClipA), d.lkLane),
        "Bright dark: lighter panels, and its clips stand out more than in Dark");
  check(contrastOf(v.ink, v.panel) >= 7 && contrastOf(v.ink, v.strip) >= 7 && contrastOf(v.ink, v.bg) >= 7 && contrastOf(v.lab, v.panel) >= 4.5f && contrastOf(v.onAccent, v.accentFill) >= 4.5f, "and its writing reads as well as in every other theme");
  // every place of the sliders can be read
  float ink = 99, lab = 99, on = 99, steps = 99;
  std::string worst;
  int n = 0;
  for (int b = 0; b <= 100; b += 4) for (int k = 0; k <= 100; k += 20) for (int w : {-100, 0, 100}) for (int a = 0; a < 360; a += 45) {
    ThemeCode q;
    q.b = b; q.c = k; q.w = w; q.k = 70; q.a = a;
    const Theme t = makeTheme(q);
    ++n;
    const float i = std::min({contrastOf(t.ink, t.panel), contrastOf(t.ink, t.strip), contrastOf(t.ink, t.bg)});
    if (i < ink) { ink = i; worst = printThemeCode(q); }
    lab = std::min(lab, contrastOf(t.lab, t.panel));
    on = std::min(on, contrastOf(t.onAccent, t.accentFill));
    steps = std::min(steps, feel(t.panel, t.strip));
  }
  auto two = [](float v) { char s[16]; std::snprintf(s, sizeof s, "%.2f", v); return std::string(s); };
  check(ink >= 7, "writing stands out at least 7 to 1 on " + std::to_string(n) + " places of the sliders (" + two(ink) + " at " + worst + ")");
  check(lab >= 4.5f && on >= 4.5f, "quiet writing and the writing on lit buttons at least 4.5 to 1 (" + two(lab) + ", " + two(on) + ")");
  check(steps > 1, "a control can always be told from its panel (" + two(steps) + ")");
  // colour-blind eyes: Mute, Solo and Record, and the three steps of a level, stay apart for all three kinds
  ThemeFlags safe;
  safe.safe = true;
  float least = 99, usual = 99;
  for (const char* id : {"dark", "bright-dark", "light", "contrast", "stage"}) for (int kind = 0; kind < 3; ++kind) {
    const Theme t = makeTheme(themeCodeOf(id), safe), u = makeTheme(themeCodeOf(id));
    const SkColor lit[] = {litColor(t, 0xffe0a03b), litColor(t, kSoloBlue), litColor(t, 0xffd8404a)};
    const SkColor was[] = {litColor(u, 0xffe0a03b), litColor(u, kSoloBlue), litColor(u, 0xffd8404a)};
    for (int i = 0; i < 3; ++i) for (int j = 0; j < i; ++j) {
      least = std::min(least, feel(asColourBlind(lit[i], kind), asColourBlind(lit[j], kind)));
      usual = std::min(usual, feel(asColourBlind(was[i], kind), asColourBlind(was[j], kind)));
    }
    for (int i = 1; i < 4; ++i) least = std::min(least, feel(asColourBlind(t.meter[i], kind), asColourBlind(t.meter[i - 1], kind)));
    check(litColor(t, 0xffef4b4b) == litColor(t, 0xffd8404a) && litColor(t, 0xffd8404a) != litColor(u, 0xffd8404a), std::string("colour-blind safe: every red of Record is the one, ") + id);
  }
  check(least > 15, "colour-blind safe: Mute, Solo, Record and the level's steps stay apart for all three kinds of eyes (" + two(least) + "; the usual buttons " + two(usual) + ")");
  // the accent of a track
  ThemeFlags green;
  green.accentHue = 145;
  float L, C, h;
  toOklch(makeTheme(themeCodeOf("dark"), green).accent, L, C, h);
  check(std::fabs(h - 145) < 8 && makeTheme(themeCodeOf("dark"), green).bg == d.bg, "the accent takes a track's hue and leaves the greys alone");
}
}  // namespace

int main(int argc, char** argv) {
  fn::liveParts = true;  // this test is also about the live parts that are put away for now (core/live_parts.h)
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
  makerChecks();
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
  auto wear = [&](const std::string& id) { prefs.set("look.theme", frame::Json(id)); };
  prefs.reset("look.theme");
  frames(60);
  for (int i = 0; i < 3; ++i) { app->ui().invalidateAll(); frames(3); }  // the lamps' light is a shader the first time and a kept picture after that
  const SkBitmap first = shot("theme-dark-first");
  check(app->ui().theme().id == "dark", "the app starts in Dark");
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
      int l = 0;
      for (int x = 0; x < W; x += 4) { const float v = lum(a.getColor(x * S, y * S)); d += v < 0.35f; l += v > 0.45f; }
      dark += d > W / 4 * 6 / 10;
      bright += l > W / 4 * 6 / 10;
    }
    const ui::ArrangeScreen* A = app->arrangement();
    check(t.flat && prefs.text("mixer.fader") == "7" && t.palette.size() >= 8, id + ": the one flat look, the usual faders");
    if (t.light) check(dark < 12, id + ": no dark bar left (" + std::to_string(dark) + " dark rows)");
    else check(bright < 60, id + ": stays dark (" + std::to_string(bright) + " light rows)");
    check(t.radiusW == 4 && ui::windowCorner() == 4 && ui::WinTab::corner() == 4 && app->ui().floating.panes && app->ui().floating.panes().empty(), id + ": sharp windows, no glass at the window's foot");
    // the transport bar's pane: the theme's panel grey with one thin line around it
    if (const ui::View* bar = A->transportRow() && !A->transportRow()->children().empty() ? A->transportRow()->children()[0].get() : nullptr) {
      const SkRect r = bar->winRect();
      auto at = [&](float x, float y) { return a.getColor((int)std::floor(x * S), (int)std::floor(y * S)); };
      const float my = std::floor(r.centerY());
      check(at(r.left() + 0.5f, my) == t.line && at(r.right() - 0.5f, my) == t.line && at(r.left() + 2.5f, my) == t.panel, id + ": the transport bar is a solid panel with one thin line");
    }
    if (id == "dark") {
      const ui::Theme o = ui::Theme::load("classic");
      check(t.accent == o.accent && t.radius == 1 && t.radiusL == 3 && o.radiusW == ui::kWindowCorner && !o.flat, "dark: the accent the app always had and the sharp corner scale");
      check(t.trackCol(0xffff0000) == 0xffff0000 && o.clipCol(0xffff0000) == 0xffff0000, "dark: the Mixer shows a track's colour as it is, Classic its clips too");
      for (SkColor k : {0xffff0000, 0xffffff00, 0xff000080, 0xff40ff40}) {  // tracks in full colour: whatever was picked, white reads on it
        const SkColor q = t.clipCol(k);
        check(ui::contrastOf(SK_ColorWHITE, q) > 2.5f && ui::contrastOf(SK_ColorWHITE, q) < 4.6f && ui::contrastOf(SK_ColorWHITE, t.tone(k, -0.2025f, 0.9f)) > 5.5f, "tracks and clips: one lightness for every colour, white writing reads on it");
      }
      // less Colour puts the track colours in one band: every colour at one lightness, its hue kept, greys stay grey
      const ui::Theme b = ui::Theme::load("FT-22.50.0.60.262");
      auto light = [](SkColor k) { return 0.2126f * SkColorGetR(k) + 0.7152f * SkColorGetG(k) + 0.0722f * SkColorGetB(k); };
      const SkColor red = b.trackCol(0xffff0000), navy = b.trackCol(0xff000080), grey = b.trackCol(0xff555555);
      check(std::abs(light(red) - light(navy)) < 34 && SkColorGetR(red) > SkColorGetB(red) + 40 && SkColorGetB(navy) > SkColorGetR(navy) + 40,
            "Colour at 60: a loud red and a dark blue come out equally light, each in its hue");
      check(std::abs((int)SkColorGetR(grey) - (int)SkColorGetB(grey)) < 3, "Colour at 60: a grey track stays grey");
      check(b.clipCol(0x80ff0000) >> 24 == 0x80 && b.trackCol(0x80ff0000) >> 24 == 0x80, "Colour at 60: a colour keeps its alpha");
    }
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
  wear("dark");
  frames(60);
  const int diff = same(first, shot("theme-dark-again"));
  check(diff < 400, "back to Dark gives the same picture (" + std::to_string(diff) + " pixels differ)");
  // the flat look takes no picture of what is behind its panes, also while the song scrolls behind them; the old look's
  // glass does (the same scroll, as the proof that the check sees it)
  if (only.empty() || only == "dark") {
    ui::ArrangeScreen* A = app->arrangement();
    auto scrolled = [&] {
      frames(30);
      const int pics = A->foot()->pictures;
      for (int k = 0; k < 6; ++k) { A->scrollBy(k < 3 ? 2.0 : -2.0, 0); frames(4); }
      return A->foot()->pictures - pics;
    };
    wear("classic");
    const int glass = scrolled();
    wear("dark");
    const int flat = scrolled();
    check(flat == 0 && glass > 0, "a scroll behind the panes takes no picture of it (" + std::to_string(flat) + "; the old look's glass " + std::to_string(glass) + ")");
  }
  // "Also recolour the tracks": only with the look of another DAW
  if (song::Song* sg = app->arrangement()->song(); sg && !sg->tracks.empty()) {
    const SkColor c0 = sg->tracks[0].color;
    wear("studio-reaper");
    check(sg->tracks[0].color == c0, "a look leaves the tracks' colours alone");
    prefs.set("look.recolourTracks", frame::Json(true));
    wear("light");
    check(sg->tracks[0].color == c0, "with the setting on, a theme of Fortuan's own leaves them alone too");
    wear("studio-cubase");
    frames(5);
    check(sg->tracks[0].color == ui::Theme::load("studio-cubase").palette[0], "... and the look of another DAW brings its own colours");
    prefs.set("look.recolourTracks", frame::Json(false));
    wear("dark");
    frames(5);
  }
  auto id = [&] { return app->ui().theme().id; };
  // day and night: a theme for each half of the computer's appearance
  {
    host.dark = 0;
    app->systemLookChanged();
    check(id() == "dark", "off by default: a light computer changes nothing");
    prefs.set("look.follow", frame::Json(true));
    check(id() == "light", "Follow on: the day theme on a light computer");
    host.dark = 1;
    app->systemLookChanged();
    check(id() == "dark", "the computer goes dark: the night theme");
    wear("stage");
    host.dark = 0;
    app->systemLookChanged();
    host.dark = 1;
    app->systemLookChanged();
    check(id() == "stage" && prefs.text("look.nightTheme") == "stage", "a theme picked by hand at night is the night theme from then on");
    prefs.set("look.follow", frame::Json(false));
    prefs.reset("look.nightTheme");
    host.dark = -1;
    wear("dark");
    frames(10);
  }
  // Stage by itself in the Live view
  {
    using M = ui::ArrangeScreen::Mode;
    ui::ArrangeScreen* A = app->arrangement();
    A->setMode(M::Live);
    frames(5);
    check(id() == "dark", "Stage in the Live view is off by default");
    A->setMode(M::Arrangement);
    prefs.set("look.stageLive", frame::Json(true));
    A->setMode(M::Live);
    frames(5);
    check(id() == "stage" && prefs.text("look.theme") == "dark", "with the setting on, the Live view wears Stage and the picked theme is remembered");
    shot("theme-stage-live");
    A->setMode(M::Arrangement);
    frames(5);
    check(id() == "dark", "and gives it back");
    prefs.reset("look.stageLive");
    wear("light");  // the other two views on paper, for the eye
    A->setMode(M::Clips);
    frames(20);
    shot("theme-light-clips");
    A->setMode(M::Live);
    frames(20);
    shot("theme-light-live");
    A->setMode(M::Arrangement);
    wear("dark");
    frames(5);
  }
  // the accent follows the selected track, in a few steps and then rests
  if (song::Song* sg = app->arrangement()->song(); sg && sg->tracks.size() > 1) {
    const SkColor before = app->ui().theme().accent, bg = app->ui().theme().bg;
    app->arrangement()->selectTrack(1);
    sg->tracks[0].color = 0xff2fb46a;
    prefs.set("look.accentTrack", frame::Json(true));
    frames(20);
    app->arrangement()->selectTrack(0);
    frames(60);
    float L, C, h, L2, C2, h2;
    ui::toOklch(app->ui().theme().accent, L, C, h);
    ui::toOklch(0xff2fb46a, L2, C2, h2);
    check(std::fabs(h - h2) < 8 && app->ui().theme().bg == bg, "Accent follows the track: the accent has its hue, the greys stay");
    prefs.reset("look.accentTrack");
    frames(60);
    check(app->ui().theme().accent == before, "off again: the theme's own accent");
  }
  // colours for colour-blind eyes, on the app
  prefs.set("look.safe", frame::Json(true));
  frames(5);
  check(app->ui().theme().safe && ui::litColor(app->ui().theme(), 0xffe0a03b) == 0xffedc82f, "Colour-blind safe reaches the app");
  prefs.reset("look.safe");
  // own themes, and one from a picture
  {
    ui::ThemeCode c;
    ui::parseThemeCode("FT-40.60.20.80.30", c);
    frame::saveOwnTheme(prefs, "Evening", c);
    frame::saveOwnTheme(prefs, "Evening", c);
    check(frame::ownThemes(prefs).size() == 1 && frame::themeName(prefs, "FT-40.60.20.80.30") == "Evening" && frame::themeChoices(prefs).size() == ui::builtInThemes().size() + 1, "a theme of the user's own: kept once, found by its code");
    wear("FT-40.60.20.80.30");
    check(app->ui().theme().bg == ui::makeTheme(c).bg, "... and worn");
    frame::removeOwnTheme(prefs, "Evening");
    check(frame::ownThemes(prefs).empty() && frame::themeName(prefs, "FT-40.60.20.80.30") == "Your own", "... and deleted; what the app wears stays");
    wear("dark");
    auto picture = [](SkColor most, SkColor some) {
      auto sf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(320, 200, SkColorSpace::MakeSRGB()));
      sf->getCanvas()->clear(most);
      SkPaint p;
      p.setColor(some);
      sf->getCanvas()->drawRect(SkRect::MakeXYWH(40, 40, 120, 90), p);
      SkPixmap pm;
      sf->peekPixels(&pm);
      SkDynamicMemoryWStream w;
      SkPngEncoder::Encode(&w, pm, {});
      sk_sp<SkData> d = w.detachAsData();
      return std::string((const char*)d->data(), d->size());
    };
    float L, C, h;
    ui::toOklch(0xffd9542b, L, C, h);
    check(frame::themeFromPicture(picture(0xff101418, 0xffd9542b), c) && !c.light() && std::abs(c.a - (int)h) <= 10, "a dark picture with an orange: a dark theme with that orange (" + ui::printThemeCode(c) + ")");
    check(frame::themeFromPicture(picture(0xfff4efe4, 0xff2a8f6d), c) && c.light() && c.w > 0, "a page of paper: a light, warm theme (" + ui::printThemeCode(c) + ")");
    check(!frame::themeFromPicture("no picture at all", c), "a file that is no picture is refused");
  }
  // what a step of a slider costs: a new theme for the whole window
  {
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 40; ++i) wear("FT-" + std::to_string(10 + i % 20) + ".50.0.100.262");
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 40;
    std::printf("     a step of a slider takes %.2f ms before the frame\n", ms);
    wear("dark");
    frames(10);
  }
  // the note editors: one light, one dark theme (last: opening one selects its track)
  std::string clip;
  if (auto* sg = app->arrangement()->song()) for (auto& tr : sg->tracks) for (auto& cl : tr.clips) if (clip.empty() && cl.midi) clip = cl.id;
  if (!clip.empty() && app->arrangement()->openPianoRoll(clip))
    for (const char* id : {"light", "dark"}) {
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
