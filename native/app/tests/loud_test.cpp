// Fortuan Native: the master's loudness button and window and the see-through analyser in the whole app, headless.
//   fortuan_native_loud_test --out DIR [--song FILE] [--engine SECONDS]
// With the test clock (made-up meters): the button, its narrow forms, the window, pin, target, Reset, idle. With --engine
// (FN_ENGINE builds) the song plays in 421Thalamus and the integrated loudness must arrive and start again on Reset.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <thread>

#include "core/ui/win_tab.h"
#include "../../engine/core/spec_taps.h"
#include "../../engine/mix/meters.h"
#include "../../dsp/al_loudness.h"
#include "arrange/bar_parts.h"
#include "arrange/loudness.h"
#include "core/app_core.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"

namespace fs = std::filesystem;
using namespace fn;

namespace {
int gFails = 0;
void check(bool ok, const std::string& what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
struct TestHost : Host {
  std::string dir;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};
struct Rig {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf;
  int W = 0, H = 0;
  double now = 0;
  bool real = false;
  void size(int w, int h) { W = w; H = h; surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(w, h, SkColorSpace::MakeSRGB())); }
  int frames(int n) {
    int drawn = 0;
    for (int i = 0; i < n; ++i) {
      now += 1 / 60.0;
      if (real) std::this_thread::sleep_for(std::chrono::milliseconds(16));
      if (!app->needsFrame(now)) continue;
      app->draw(surf->getCanvas(), W, H, 1, now);
      app->frameDone({2.0, -1, 16.7});
      ++drawn;
    }
    return drawn;
  }
  void png(const std::string& p) {
    SkFILEWStream f(p.c_str());
    SkPixmap m;
    if (surf->peekPixels(&m)) SkPngEncoder::Encode(&f, m, {});
  }
  void press(SkPoint p, int button = 0) {
    PointerEvent e;
    e.x = p.x(); e.y = p.y(); e.button = button; e.clicks = 1;
    e.kind = PointerEvent::Move; app->pointer(e);
    e.kind = PointerEvent::Down; app->pointer(e);
    e.kind = PointerEvent::Up; app->pointer(e);
    frames(3);
  }
  void drag(SkPoint a, SkPoint b) {
    PointerEvent e;
    e.x = a.x(); e.y = a.y(); e.clicks = 1;
    e.kind = PointerEvent::Down; app->pointer(e);
    e.kind = PointerEvent::Move;
    for (int i = 1; i <= 8; ++i) { e.x = a.x() + (b.x() - a.x()) * i / 8; e.y = a.y() + (b.y() - a.y()) * i / 8; app->pointer(e); frames(1); }
    e.kind = PointerEvent::Up; app->pointer(e);
    frames(3);
  }
};
SkPoint mid(const ui::View* v) { SkRect r = v->winRect(); return {r.centerX(), r.centerY()}; }
ui::View* find(ui::View* v, const std::string& what) {
  if (v->describe() == what) return v;
  for (auto& k : v->children()) if (ui::View* f = find(k.get(), what)) return f;
  return nullptr;
}
// the engine's own measurement against the published test signals (EBU Tech 3341 and 3342): stereo 1 kHz sines
struct Part { double db, secs; };
void measured(const std::vector<Part>& parts, double I, double range, const char* what) {
  al::dsp::LoudnessMeter l(48000);
  long n = 0;
  for (auto& p : parts) {
    const double a = std::pow(10, p.db / 20);
    for (long k = 0; k < (long)(p.secs * 48000); ++k, ++n) { const float s = (float)(a * std::sin(2 * 3.14159265358979 * 1000 * (double)n / 48000)); l.push(s, s); }
  }
  const double gotI = l.integrated(), gotR = l.range();
  char t[160];
  std::snprintf(t, sizeof t, "%s: %.2f LUFS, range %.1f LU", what, gotI, gotR);
  check((I > 0 || std::fabs(gotI - I) <= 0.1) && (range < 0 || std::fabs(gotR - range) <= 1), t);
}
// the analyser's sound data: a 1 kHz sine lies at 1 kHz with a sensible level, equal channels correlate fully
void tapped() {
  namespace sp = al::sptap;
  const size_t N = 65536;
  std::vector<float> l(N), r(N);
  for (size_t i = 0; i < N; ++i) l[i] = r[i] = 0.5f * (float)std::sin(2 * 3.14159265358979 * 1000 * (double)i / 48000);
  auto raw = [](const uint8_t* b, size_t n) { std::string o; char t[4]; for (size_t i = 0; i < n; ++i) { std::snprintf(t, sizeof t, "%02x", b[i]); o += t; } return o; };
  auto quote = [](const std::string& s) { return "\"" + s + "\""; };
  check(sp::reader().line(48000, raw, quote).empty(), "nothing asked for: nothing reported");
  check(sp::ask("@master") == 1, "the master is asked for");
  std::string got;
  for (int k = 0; k < 12; ++k) {
    sp::master(l.data(), r.data(), N - 1, (uint64_t)k * 1600, (uint64_t)(k + 1) * 1600);
    std::this_thread::sleep_for(std::chrono::milliseconds(35));
    const std::string s = sp::reader().line(48000, raw, quote);
    if (!s.empty()) got = s;
  }
  const size_t at = got.find("[\"@master\",\"");
  check(at != std::string::npos, "a report of the master");
  if (at == std::string::npos) return;
  float best = -300;
  int bi = 0;
  for (int i = 0; i < sp::P; ++i) {
    const char* h = got.c_str() + at + 12 + 4 * i;
    auto byte = [](const char* q) { return (int)std::strtol(std::string(q, 2).c_str(), nullptr, 16); };
    const float v = (float)(int16_t)(byte(h) | byte(h + 2) << 8) / 256;
    if (v > best) { best = v; bi = i; }
  }
  const double hz = 20 * std::pow(1000, bi / double(sp::P - 1));
  char t[120];
  std::snprintf(t, sizeof t, "a 1 kHz sine at -6 dB: highest at %.0f Hz with %.1f dB", hz, best);
  check(std::fabs(hz - 1000) < 40 && best > -27 && best < -19, t);  // the web AnalyserNode: -19.6 dB in the middle bin, a little less as a mean of the band
  check(got.find(",1.000,") != std::string::npos, "equal channels: correlation 1");
  sp::ask("");
  check(sp::reader().line(48000, raw, quote).empty(), "asked for nothing again: quiet");
}
// the see-through analyser: opened by its button, every picture, menus, pin, docks, silence
ui::View* begins(ui::View* v, const std::string& what) {
  if (v->describe().rfind(what, 0) == 0) return v;
  for (auto& k : v->children()) if (ui::View* f = begins(k.get(), what)) return f;
  return nullptr;
}
double drawMs(Rig& r, int n) {  // median of n playing frames
  std::vector<double> ms;
  for (int i = 0; i < n; ++i) {
    const auto t = std::chrono::steady_clock::now();
    r.frames(1);
    ms.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count());
  }
  double sum = 0;
  for (double m : ms) sum += m;
  return sum / n;
}
// the Visualizer: from the Map's right-click menu, its pictures, places, sizes, settings, silence
void visual(Rig& r, ui::ArrangeScreen* A, const std::string& out) {
  ui::Visualizer& V = A->viz;
  auto& P = r.app->frame().prefs;
  auto pick = [&](const std::string& label) {  // an entry of the open menu, with the mouse
    ui::View* m = A->window()->topLayer();
    ui::View* e = m ? find(m, label) : nullptr;
    check(e != nullptr, "the menu has " + label);
    if (e) r.press(mid(e));
    r.frames(10);
  };
  const float body0 = A->timeline()->winRect().height(), wide0 = A->timeline()->winRect().width();
  check(!V.panel() && A->engine().spectrumIds.empty(), "the Visualizer is off, and nothing is measured for it");
  const SkRect map = A->overview()->winRect();
  const SkPoint onMap{map.left() + 12, map.centerY()};
  const double before = drawMs(r, 120);
  r.press(onMap, 1);
  r.png(out + "/viz-map-menu.png");
  pick("Visualizer");
  check(V.panel() && V.state().dock == "bottom" && P.flag("layout.viz"), "a right-click on the Map switches it on, at the bottom");
  if (!V.panel()) return;
  check(A->engine().spectrumIds == "@master", "only the master is measured");
  check(std::fabs(A->timeline()->winRect().height() - body0 + 190) < 2, "190 high, the arrangement makes room");
  r.frames(300);
  check(V.sgN > 100 && V.live && V.colRate > 60 && V.colRate < 120, "its pictures run (" + std::to_string((int)V.colRate) + " columns a second)");
  r.png(out + "/viz-bottom.png");
  const uint64_t f0 = V.panel()->frames;
  const double with = drawMs(r, 120);
  std::printf("     a frame while playing: %.2f ms, with the Visualizer %.2f ms, its picture drawn %d times in 2 s\n", before, with, int(V.panel()->frames - f0));
  check(V.panel()->frames - f0 <= 70, "drawn at most 30 times a second");
  for (const char* m : {"Spectrogram", "Spectrum", "Waveform", "Levels"}) {
    r.press(mid(find(V.panel(), m)));
    r.frames(60);
    check(V.panel()->layout().size() == 1, std::string(m) + " alone");
    r.png(out + "/viz-" + std::string(m) + ".png");
  }
  float edge = 0;
  bool apart = true;
  for (const char* m : {"All", "Spectrogram", "Spectrum", "Waveform", "Levels"}) {
    const SkRect b = find(V.panel(), m)->winRect();
    apart &= b.left() >= edge - 1 && b.width() > 40;
    edge = b.right();
  }
  check(apart, "the five buttons stand side by side");
  r.press(mid(find(V.panel(), "All")));
  SkRect w0 = V.panel()->winRect();
  r.drag({w0.centerX(), w0.top() + 2}, {w0.centerX(), w0.top() - 78});
  check(std::fabs(V.panel()->winRect().height() - 270) < 2, "its edge makes it higher");
  r.frames(60);
  r.png(out + "/viz-high.png");
  // its own right-click menu: the pictures
  w0 = V.panel()->winRect();
  r.press({w0.left() + 200, w0.top() + 100}, 1);
  r.png(out + "/viz-menu.png");
  pick("Max hold");
  check(!V.state().hold, "Max hold off");
  V.set([](ui::VizState& s) { s.map = "magma"; s.range = 60; s.hold = true; });
  r.frames(30);
  r.png(out + "/viz-magma.png");
  // the other places, from its title row, the menu and the settings
  r.press(mid(find(V.panel(), "Bottom \u25be")));
  pick("Top");
  check(V.state().dock == "top" && V.panel()->winRect().top() < A->timeline()->winRect().top(), "at the top, above the tracks");
  r.frames(60);
  r.png(out + "/viz-top.png");
  P.set("layout.vizDock", frame::Json(std::string("right")));
  r.frames(60);
  check(V.panel()->winRect().left() >= A->timeline()->winRect().right() - 1 && std::fabs(A->timeline()->winRect().width() - wide0 + 300) < 2, "the setting puts it on the right, 300 wide");
  r.png(out + "/viz-right.png");
  r.press({w0.left() + 60, A->overview()->winRect().centerY()}, 1);
  if (A->window()->topLayer() && find(A->window()->topLayer(), "In its own window")) pick("In its own window");
  else { V.setDock("float"); r.frames(10); }
  r.frames(60);
  w0 = V.panel()->winRect();
  check(V.state().dock == "float" && w0.width() == 560 && w0.height() == 300, "in its own window, 560 x 300");
  r.png(out + "/viz-window.png");
  check(find(V.panel(), "Close")->winRect().right() <= w0.right() - 4, "with its cross inside");
  r.drag({w0.left() + 200, w0.top() + 100}, {w0.left() + 300, w0.top() + 160});
  check(std::fabs(V.panel()->winRect().left() - w0.left() - 100) < 2, "the window moves by its background");
  w0 = V.panel()->winRect();
  r.drag({w0.right() - 4, w0.bottom() - 4}, {w0.right() + 96, w0.bottom() + 46});
  check(std::fabs(V.panel()->winRect().width() - 660) < 2 && std::fabs(V.panel()->winRect().height() - 350) < 2, "its corner resizes it");
  check(find(V.panel(), "Close")->winRect().right() <= V.panel()->winRect().right() - 4, "the cross is inside");
  r.press(mid(find(V.panel(), "Close")));
  r.frames(120);
  check(!V.panel() && !P.flag("layout.viz") && A->engine().spectrumIds.empty(), "the cross hides it, and the engine stops reporting");
  P.set("layout.viz", frame::Json(true));
  r.frames(10);
  check(V.panel() && V.state().dock == "float" && std::fabs(V.panel()->winRect().left() - w0.left()) < 2, "the setting shows it again, where it was");
  V.setDock("left");
  r.frames(60);
  check(V.panel()->winRect().right() <= A->timeline()->winRect().left() + 1, "on the left");
  V.show(false);
  r.frames(120);
  P.set("layout.vizDock", frame::Json(std::string("top")));  // Settings > Layout, while it is hidden
  r.frames(10);
  check(!V.panel() && !P.flag("layout.viz"), "choosing its place does not open it");
  V.show(true);
  r.frames(60);
  check(V.panel() && V.state().dock == "top" && P.text("layout.vizDock") == "top", "the next time it opens there");
  V.show(false);
  r.frames(120);
}
// the Spectrum button is on the transport bar (Ilja, 24 Dec 2026); where a narrow window or the setting put it in the bar's
// second row, the row comes up, the button is pressed, the row goes again
void pressSpectrum(Rig& r, ui::ArrangeScreen* A) {
  const bool row = A->spectrumButton()->parent()->parent() == A->shelf()->tray();
  if (row) {
    A->shelf()->pinned = true;
    A->openShelf(true);
    r.frames(30);
  }
  r.press(mid(A->spectrumButton()));
  if (row) {
    A->shelf()->pinned = false;
    A->openShelf(false);
  }
  r.frames(30);
}
void analyser(Rig& r, ui::ArrangeScreen* A, const std::string& out) {
  ui::Analysers& N = A->analysers;
  ui::WebButton* B = A->spectrumButton();
  check(B && B->parent() && A->shelf() && (B->parent()->parent() == A->transportRow()->children()[0].get() || B->parent()->parent() == A->shelf()->tray()), "the Spectrum button is on the transport bar, or in its second row in a narrow window");
  A->selTrack = 1;
  const std::string track = A->song()->tracks[1].id;
  const double before = drawMs(r, 120);
  pressSpectrum(r, A);
  ui::AnalyserView* v = N.view("main");
  check(v && N.list().size() == 1 && N.list()[0]->src == std::vector<std::string>({"@master", track}), "it opens the master and the selected track");
  if (!v) return;
  ui::AnaState& s = *N.list()[0];
  r.frames(60);
  check(v->winRect().width() == 460 && v->winRect().height() == 210, "at the web app's size");
  check(!v->moduleRect("spec").isEmpty() && s.count() == 1, "with the spectrum alone");
  check(N.source("@master").sgN > 20 && N.source(track).last.db.size() == 320, "both get the engine's reports");
  r.png(out + "/ana-float.png");
  const uint64_t f0 = v->frames;
  const double with = drawMs(r, 120);
  std::printf("     a frame while playing: %.2f ms, with the analyser open %.2f ms, its picture drawn %d times in 2 s\n", before, with, int(v->frames - f0));
  check(v->frames - f0 <= 70, "its picture is drawn at most 30 times a second");
  // the title row
  r.press(mid(begins(v, "Spectrogram:")));
  v = N.view("main");
  check(s.on("sgram") && !v->moduleRect("sgram").isEmpty(), "a module button shows its picture");
  r.press(mid(begins(v, "Spectrogram:")));
  r.press(mid(begins(v, "Spectrum:")));
  check(s.on("spec") && s.count() == 1, "one module always stays on");
  const SkPoint a = mid(begins(v, "Correlation:")), b = mid(begins(v, "Spectrum:"));
  r.drag(a, b);
  check(s.mods[0].first == "corr" && !s.on("corr"), "a module button dragged onto another takes its place");
  r.press(mid(begins(v, "Peak")));
  check(!s.hold, "Peak switches the peak line off");
  r.press(mid(begins(v, "Peak")));
  SkRect w0 = v->winRect();
  r.drag({w0.left() + 20, w0.top() - 12}, {w0.left() - 280, w0.top() + 88});  // by its name pill above the window
  check(std::fabs(v->winRect().left() - w0.left() + 300) < 2 && std::fabs(v->winRect().top() - w0.top() - 100) < 2, "it moves by its name pill");
  w0 = v->winRect();
  r.drag({w0.right() - 5, w0.bottom() - 5}, {w0.right() + 295, w0.bottom() + 95});
  check(std::fabs(v->winRect().width() - 760) < 2 && std::fabs(v->winRect().height() - 310) < 2, "its corner resizes it");
  for (auto& m : s.mods) if (!m.second) v->toggleModule(m.first);
  r.frames(240);
  r.png(out + "/ana-all.png");
  for (const char* col : {"heat", "tri", "bass", "fire", "ice", "spectral", "white", "rainbow", "logo"}) { s.col = col; v->invalidate(); r.frames(3); }
  s.col = "heat";
  v->invalidate();
  r.frames(30);
  r.png(out + "/ana-heat.png");
  std::printf("     a frame with every picture floating: %.2f ms\n", drawMs(r, 120));
  // right-click menu
  const SkPoint in{v->winRect().left() + 60, v->winRect().top() + 100};
  r.press(in, 1);
  check(v->window()->topLayer() != v, "a right-click opens its menu");
  r.png(out + "/ana-menu.png");
  r.press({20, 300});
  // docks
  const float body0 = A->timeline()->winRect().height(), wide0 = A->timeline()->winRect().width();
  for (const char* d : {"bottom", "top", "left", "right"}) {
    N.setDock(s, d);
    r.frames(60);
    v = N.view("main");
    check(v && !v->winRect().isEmpty(), std::string("docked: ") + d);
    r.png(out + "/ana-" + d + ".png");
    const SkRect t = A->timeline()->winRect();
    if (std::string(d) == "bottom") std::printf("     a frame with every picture docked: %.2f ms\n", drawMs(r, 120));
    if (std::string(d) == "bottom" || std::string(d) == "top") check(std::fabs(t.height() - body0 + 160) < 2, "  the arrangement makes room (" + std::to_string((int)t.height()) + ")");
    else check(std::fabs(t.width() - wide0 + 250) < 2, "  the arrangement makes room (" + std::to_string((int)t.width()) + ")");
  }
  w0 = v->winRect();
  r.drag({w0.left() + 2, w0.centerY()}, {w0.left() - 98, w0.centerY()});
  check(std::fabs(v->winRect().width() - 350) < 2, "a docked one is resized at its edge");
  check(r.app->frame().prefs.text("analyser.open").find("\"right\"") != std::string::npos, "a docked analyser is kept for the next start");
  N.setDock(s, "float");
  r.frames(5);
  // pinned: only the picture and two small buttons
  v = N.view("main");
  r.press(mid(begins(v, "Pin: stays")));
  r.frames(20);
  v = N.view("main");
  check(v && s.pin && v->compact(), "Pin keeps it as a bare picture");
  r.png(out + "/ana-pinned.png");
  r.press({600, 300});
  check(N.view("main") == v, "a click elsewhere leaves it open");
  // silence: nothing is drawn after two seconds
  A->stop();
  r.frames(240);
  const uint64_t f1 = v->frames;
  const int idle = r.frames(120);
  check(v->frames == f1 && idle <= 10, "stopped: its picture rests (" + std::to_string(idle) + " frames in two seconds)");
  A->play(0);
  r.frames(60);
  check(v->frames > f1 + 10, "it moves again with the sound");
}
void orbits(Rig& r, ui::ArrangeScreen* A, const std::string& out) {
  ui::TempoOrbit* o = A->orbit();
  auto& P = r.app->frame().prefs;
  check(o && o->hidden(), "the tempo orbit is off by default");
  A->play(0);
  const double before = drawMs(r, 120);
  P.set("look.tempoOrbit", frame::Json(true));
  r.frames(20);
  const SkRect t = A->timeline()->winRect();
  SkRect b = o->winRect();
  check(!o->hidden() && std::fabs(b.right() - t.right() + 10) < 2 && std::fabs(b.top() - t.top() - 10) < 2, "the switch shows it at the top right");
  uint64_t f = o->frames;
  const double with = drawMs(r, 120);
  std::printf("     a frame while playing: %.2f ms, with the tempo orbit %.2f ms, drawn %d times in 2 s\n", before, with, int(o->frames - f));
  check(o->frames > f + 10 && o->frames - f <= 80, "it moves with the song, without a redraw every frame");
  r.png(out + "/orbit.png");
  r.drag(mid(o), {t.left() + 200, t.bottom() - 100});
  b = o->winRect();
  check(o->corner() == "bl" && std::fabs(b.left() - t.left() - 10) < 2 && std::fabs(b.bottom() - t.bottom() + 10) < 2, "dragged, it lands on the nearest corner");
  r.size(1500, 900);
  r.frames(10);
  check(std::fabs(o->winRect().bottom() - A->timeline()->winRect().bottom() + 10) < 2, "it keeps to its corner in a smaller window");
  r.size(1920, 1000);
  r.frames(10);
  A->stop();
  r.frames(60);
  f = o->frames;
  r.frames(120);
  check(o->frames == f, "stopped: it is not redrawn");
  A->locate(35);
  r.frames(3);
  check(o->frames > f, "a jump of the stopped song is shown");
  r.press(mid(o), 1);
  check(o->window()->topLayer() != nullptr, "a right-click opens its menu");
  r.png(out + "/orbit-menu.png");
  r.press({900, 20});
  o->onHide();
  r.frames(5);
  check(o->hidden() && !P.flag("look.tempoOrbit"), "its menu hides it, the switch follows");
  P.set("look.tempoOrbit", frame::Json(true));
  r.frames(3);
  A->play(0);
  r.frames(10);
}
}  // namespace

int main(int argc, char** argv) {
  fn::ui::WinTab::alwaysOut = true;  // the pills stay out here: their hiding is checked by wintab_test
  std::string out = "loud-out", song = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
  double engine = 0;
  for (int i = 1; i + 1 < argc; i += 2) {
    std::string a = argv[i];
    if (a == "--out") out = argv[i + 1];
    else if (a == "--song") song = argv[i + 1];
    else if (a == "--engine") engine = std::atof(argv[i + 1]);
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
#ifdef FN_ENGINE
  if (engine > 0) song::useThalamus(argv[0]);
#endif
  if (engine <= 0) {
    measured({{-23, 20}}, -23, -1, "Tech 3341 case 1");
    measured({{-33, 20}}, -33, -1, "Tech 3341 case 2");
    measured({{-36, 10}, {-23, 60}, {-36, 10}}, -23, -1, "Tech 3341 case 3");
    measured({{-72, 10}, {-36, 10}, {-23, 60}, {-36, 10}, {-72, 10}}, -23, -1, "Tech 3341 case 4");
    measured({{-26, 20}, {-20, 20.1}, {-26, 20}}, -23, -1, "Tech 3341 case 5");
    measured({{-20, 20}, {-30, 20}}, 1, 10, "Tech 3342 case 1");
    measured({{-20, 20}, {-15, 20}}, 1, 5, "Tech 3342 case 2");
    measured({{-40, 20}, {-20, 20}}, 1, 20, "Tech 3342 case 3");
  }
  if (engine <= 0) tapped();
  {  // the plus-minus: none at first, wide for a sound that jumps, narrower the longer it is heard, settled for an even one
    auto heard = [](double secs, double jump) {
      ui::LoudModel m;
      ui::LoudWindow w(m, false, nullptr);
      song::Meter t;
      t.lufsI = -14;
      for (int i = 0; i < (int)(secs * 10); ++i) { t.lufsM = t.lufsS = (float)(-14 + (i / 4 % 2 ? jump : -jump)); m.step(i * 0.1, &t, true); }
      return m.plusMinus();
    };
    const float none = heard(1, 3), some = heard(20, 3), more = heard(200, 3), even = heard(20, 0);
    char t[120];
    std::snprintf(t, sizeof t, "Plus-minus: %.2f after 1 s, %.2f after 20, %.2f after 200, %.2f for an even sound", none, some, more, even);
    check(none < 0 && some > 0.3 && more > 0 && more < some / 2.5 && even >= 0 && even < 0.01, t);
  }
  song::setSimMeters(engine <= 0);
  Rig r;
  r.host.dir = out + "/state";
  r.size(1920, 1000);
  r.app = std::make_unique<AppCore>(r.host, 0, false);
  r.frames(10);
  check(r.app->openSong(song), "the song opens");
  r.frames(20);
  ui::ArrangeScreen* A = r.app->arrangement();
  ui::LoudModel& L = A->loud;
  ui::LoudButton* B = A->loudButton();
  if (engine > 0) {
    r.real = true;
    for (int i = 0; i < 3000 && A->engine().loading(); ++i) r.frames(1);
    A->play(128);
    r.frames(int(engine * 60));
    std::printf("421Thalamus: S %.1f I %.1f range %.1f peak %.3f\n", L.S, L.I, L.lra, L.tpMax);
    check(L.S > -60 && L.S < 3, "short-term loudness arrives from 421Thalamus");
    check(std::fabs(L.I - L.S) < 12 && L.I > -60, "integrated loudness arrives from 421Thalamus");
    check(L.tpMax > 0.01f, "the highest true peak arrives");
    check(L.count() > int(engine * 7), "the history gets about ten points a second (" + std::to_string(L.count()) + ")");
    r.press(mid(B));
    check(L.window != nullptr, "a click on the button opens the window");
    r.frames(10);
    r.png(out + "/loud-engine.png");
    A->selTrack = 1;
    r.press({900, 20});
    pressSpectrum(r, A);
    ui::AnaState& s = *A->analysers.list()[0];
    for (auto& m : s.mods) m.second = true;
    s.w = 760; s.h = 300; s.x = 500;
    A->analysers.changed(true);
    const auto t0 = std::chrono::steady_clock::now();
    r.frames(240);
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    ui::AnaSource &m = A->analysers.source("@master"), &t = A->analysers.source(A->song()->tracks[1].id);
    std::printf("421Thalamus in %.1f s: master %d columns, track %d columns\n", secs, (int)m.sgN, (int)t.sgN);
    check(std::fabs(m.sgN / secs - 60) < 8 && std::fabs(t.sgN / secs - 60) < 8, "the master's and the track's pictures arrive about 30 times a second");
    float mx = -200;
    for (float v : m.last.db) mx = std::max(mx, v);
    check(mx > -60 && mx < 0, "the master's spectrum has a sensible level (" + std::to_string(mx) + " dB)");
    r.png(out + "/ana-engine.png");
    A->stop();
    r.frames(60);
    L.reset();
    r.frames(60);
    check(L.I < -69 && L.tpMax < 0.01f, "Reset starts the integrated measurement again in the engine");
    r.app.reset();
    std::printf("%d failed\n", gFails);
    return gFails ? 1 : 0;
  }
  check(B && B->winRect().width() >= 44 && B->winRect().width() < 60, "the loudness button is in the bar, small");
  check(B->winRect().left() > A->findControl("transport.mixer")->view->winRect().right() + 2, "it is a button of its own, right of the Mixer button");
  A->play(0);
  r.frames(60 * 8);
  check(L.count() > 60, "the history fills while the song plays (" + std::to_string(L.count()) + ")");
  r.png(out + "/loud-bar.png");
  r.press(mid(B));
  check(L.window != nullptr, "a click opens the window");
  r.frames(30);
  r.png(out + "/loud-window.png");
  check(L.window && L.window->message().rfind("On target.", 0) == 0, "Spotify's -14 and -14.6 measured: on target");
  L.setTarget("psy");
  r.frames(5);
  check(L.window->message().find("7.6 dB quieter") != std::string::npos, "a target of -7: " + L.window->message());
  L.setTarget("ebu");
  r.frames(5);
  check(L.window->message().find("8.4 dB louder") != std::string::npos, "a target of -23: " + L.window->message());
  L.setTarget("spot");
  // moved by its title
  SkRect w0 = L.window->winRect();
  r.drag({w0.left() + 60, w0.top() + 18}, {w0.left() - 240, w0.top() - 182});
  SkRect w1 = L.window->winRect();
  check(std::fabs(w1.left() - w0.left() + 300) < 2 && std::fabs(w1.top() - w0.top() + 200) < 2, "the window moves by its title");
  // pinned: small, see-through, stays open
  r.press(mid(find(L.window, "Pin: stays open while you work, as see-through glass")));
  check(L.window && L.window->pinned() && std::fabs(L.window->winRect().left() - w1.left()) < 1, "Pin keeps its place");
  r.frames(20);
  r.png(out + "/loud-pinned.png");
  r.press({1400, 300});
  check(L.window != nullptr, "pinned: a click elsewhere leaves it open");
  r.press(mid(find(L.window, "Unpin")));
  check(L.window && !L.window->pinned(), "Unpin brings the full window back");
  r.press({1500, 60});
  check(L.window == nullptr, "not pinned: a click elsewhere closes it");
  r.press(mid(B));
  r.press(mid(B));
  check(L.window == nullptr, "the button closes it again");
  // the narrow forms: nothing leaves the bar
  for (int w : {1600, 1440, 1360, 1280}) {
    r.size(w, 900);
    r.frames(10);
    const SkRect c = A->cpuMeter()->winRect(), b = B->winRect();
    check(c.right() <= w - 10 && b.width() >= 44, "a window of " + std::to_string(w) + ": the bar ends at " + std::to_string((int)c.right()));
    r.png(out + "/loud-bar-" + std::to_string(w) + ".png");
  }
  r.size(1920, 1000);
  r.frames(10);
  // the loudness window opens the analyser
  r.press(mid(B));
  r.press(mid(find(L.window, "Spectrum overlay")));
  check(!L.window && A->analysers.isOpen(), "Spectrum overlay closes the loudness window and opens the analyser");
  pressSpectrum(r, A);
  check(!A->analysers.isOpen() && !A->analysers.view("main") && A->engine().spectrumIds.empty(), "the Spectrum button closes it, and the engine stops reporting");
  visual(r, A, out);
  analyser(r, A, out);
  orbits(r, A, out);
  A->viz.setDock("left");
  r.frames(10);
  // at rest nothing is drawn
  A->stop();
  r.frames(240);
  const int idle = r.frames(120);
  check(idle <= 10, "stopped: " + std::to_string(idle) + " frames drawn in two seconds");
  L.setTarget("club");
  r.app->frame().prefs.save();
  r.app.reset();
  Rig q;
  q.host.dir = out + "/state";
  q.size(1920, 1000);
  q.app = std::make_unique<AppCore>(q.host, 0, false);
  q.frames(5);
  ui::AnalyserView* kept = q.app->arrangement()->analysers.view("main");
  check(kept && kept->compact(), "the pinned analyser opens again at the next start");
  check(q.app->arrangement()->viz.panel() && q.app->arrangement()->viz.state().dock == "left" && q.app->arrangement()->viz.state().map == "magma", "the Visualizer is back where it was at the next start, with its pictures");
  check(!q.app->arrangement()->orbit()->hidden() && q.app->arrangement()->orbit()->corner() == "bl", "the tempo orbit is back in its corner at the next start");
  check(std::string(q.app->arrangement()->loud.target().id) == "club", "the target is kept for the next start");
  q.app.reset();
  std::printf("%d failed\n", gFails);
  return gFails ? 1 : 0;
}
