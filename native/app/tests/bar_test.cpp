// Fortuan Native: the transport bar in the whole app, headless: the view switch, the loop's ends with their part of the song,
// Capture with its notes, the four Mixer buttons, the CPU text, narrow windows. Pictures of the bar at twice the size.
//   fortuan_native_bar_test --out DIR [--song FILE]
#include <fstream>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <set>
#include <string>

#include "arrange/bar_buttons.h"
#include "arrange/loudness.h"
#include "core/app_core.h"
#include "mixer/mixer.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"
#include "song/engine.h"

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
constexpr float kScale = 2;
struct Rig {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf;
  int W = 0, H = 0;
  double now = 0;
  void size(int w, int h) { W = int(w * kScale); H = int(h * kScale); surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB())); }
  int frames(int n) {
    int drawn = 0;
    for (int i = 0; i < n; ++i) {
      now += 1 / 60.0;
      if (!app->needsFrame(now)) continue;
      app->draw(surf->getCanvas(), W, H, kScale, now);
      app->frameDone({2.0, -1, 16.7});
      ++drawn;
    }
    return drawn;
  }
  void png(const std::string& p, SkRect r = SkRect::MakeEmpty()) {  // r in points; empty = everything
    SkFILEWStream f(p.c_str());
    SkPixmap m, part;
    if (!surf->peekPixels(&m)) return;
    SkIRect px = SkRect::MakeLTRB(r.left() * kScale, r.top() * kScale, r.right() * kScale, r.bottom() * kScale).roundOut();
    if (r.isEmpty() || !px.intersect(SkIRect::MakeWH(W, H)) || !m.extractSubset(&part, px)) part = m;
    SkPngEncoder::Encode(&f, part, {});
  }
  void press(SkPoint p, int button = 0) {
    PointerEvent e;
    e.x = p.x(); e.y = p.y(); e.button = button; e.clicks = 1;
    e.kind = PointerEvent::Move; app->pointer(e);
    e.kind = PointerEvent::Down; app->pointer(e);
    e.kind = PointerEvent::Up; app->pointer(e);
    frames(6);
  }
  void away() { PointerEvent e; e.kind = PointerEvent::Move; e.x = 700; e.y = 300; app->pointer(e); frames(20); }
};
SkPoint mid(const ui::View* v) { SkRect r = v->winRect(); return {r.centerX(), r.centerY()}; }
}  // namespace

int main(int argc, char** argv) {
  std::string out = "bar-out", song = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
  for (int i = 1; i + 1 < argc; i += 2) {
    const std::string a = argv[i];
    if (a == "--out") out = argv[i + 1]; else if (a == "--song") song = argv[i + 1];
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
  song::setSimMeters(true);
  Rig r;
  r.host.dir = out + "/state";
  r.size(1920, 900);
  r.app = std::make_unique<AppCore>(r.host, 0, false);
  r.frames(10);
  check(r.app->openSong(song), "the song opens");
  r.frames(20);
  ui::ArrangeScreen* A = r.app->arrangement();
  song::Song* S = A->song();
  auto view = [&](const char* id) -> ui::View* { const auto* k = A->findControl(id); check(k != nullptr, id); return k ? k->view : nullptr; };
  auto bar = [&](const std::string& name) { r.away(); r.png(out + "/" + name + ".png", A->transportRow()->winRect()); };
  auto* L = static_cast<ui::LocatorLcd*>(view("transport.locatorLeft"));
  auto* R = static_cast<ui::LocatorLcd*>(view("transport.locatorRight"));
  auto* M = static_cast<ui::MixerButton*>(view("transport.mixer"));
  ui::CaptureButton* C = A->captureButton();

  check(!A->findControl("transport.soloLamp"), "no solo lamp on the bar");
  for (const char* id : {"view.arrange", "view.clips", "view.live", "view.dock", "transport.map", "transport.latency", "transport.mixer", "transport.capture", "transport.metronome",
                         "top.samples", "top.undo", "top.redo", "top.timeMachine", "top.help", "top.notifications", "top.follow", "top.archive", "top.snap", "top.drag"})
    check(!static_cast<ui::WebButton*>(view(id))->lit, std::string("no light: ") + id);
  {  // Ilja, 23 Dec: the top bar's buttons are plain: one that is on changes nothing on the button beside it
    A->setFollow(true);
    r.frames(10);
    r.away();
    const SkRect f = view("top.follow")->winRect(), n = view("top.notifications")->winRect();
    r.png(out + "/top-buttons.png", SkRect::MakeLTRB(view("top.undo")->winRect().left() - 10, n.top() - 4, f.right() + 6, n.bottom() + 4));
    r.png(out + "/bell-on.png", n);
    A->setFollow(false);
    r.frames(10);
    r.away();
    r.png(out + "/bell-off.png", n);
    auto bytes = [](const std::string& p) { std::ifstream i(p, std::ios::binary); return std::string(std::istreambuf_iterator<char>(i), {}); };
    const std::string on = bytes(out + "/bell-on.png");
    check(!on.empty() && on == bytes(out + "/bell-off.png"), "Follow on or off: the button beside it looks the same");
    A->setFollow(true);
    r.frames(10);
  }

  // ---- the loop's ends say which part of the song they are in
  while (!S->sections.empty()) S->removeSection(0);
  S->addSection("Intro", 0, 32);
  S->addSection("The big drop", 32, 64);
  S->setLoop(true, 32, 96);
  A->edited(false);
  r.frames(10);
  check(L->part() && L->part()->name == "The big drop" && R->part() && R->part()->name == "The big drop", "a loop over the drop: both ends are in the drop");
  bar("bar-drop");
  S->setLoop(true, 0, 64);
  A->edited(false);
  check(L->part()->name == "Intro" && R->part()->name == "The big drop", "a loop from the intro into the drop");
  bar("bar-intro-drop");
  {  // the box stays a dark screen: the part's colour is one small mark, never the whole face (Ilja, 23 Dec)
    const SkRect both = SkRect::MakeLTRB(L->winRect().left() - 6, L->winRect().top() - 5, R->winRect().right() + 6, R->winRect().bottom() + 5);
    const char* names[] = {"dot", "line", "flag"};
    for (int k = 2; k >= 0; --k) {
      ui::LocatorLcd::look = k;
      L->invalidate(); R->invalidate();
      r.away();
      r.png(out + "/loop-ends-" + names[k] + ".png", both);
      SkPixmap m;
      r.surf->peekPixels(&m);
      for (ui::LocatorLcd* v : {L, R}) {
        const SkRect w = v->winRect();
        int n = 0, coloured = 0;
        for (int y = int(w.top() * kScale); y < int(w.bottom() * kScale); ++y)
          for (int x = int(w.left() * kScale); x < int(w.right() * kScale); ++x, ++n) {
            const SkColor q = m.getColor(x, y);
            const int mx = std::max({SkColorGetR(q), SkColorGetG(q), SkColorGetB(q)}), mn = std::min({SkColorGetR(q), SkColorGetG(q), SkColorGetB(q)});
            if (mx - mn > 80) ++coloured;  // a pixel with colour in it
          }
        check(coloured * 100 < n * 3, std::string("loop box, look ") + names[k] + ": under 3 % of it is coloured (" + std::to_string(coloured * 1000 / n) + " in 1000)");
      }
    }
  }
  S->setLoop(true, 128, 160);
  A->edited(false);
  check(!L->part() && !R->part(), "outside every part: the position alone");
  bar("bar-no-part");
  r.press(mid(L), 1);
  r.png(out + "/parts-menu.png");
  ui::View* row = nullptr;
  std::function<void(ui::View*)> look = [&](ui::View* v) { if (v->describe().rfind("The big drop", 0) == 0) row = v; for (auto& k : v->children()) look(k.get()); };
  look(r.app->ui().root());
  for (ui::View* v : r.app->ui().layers()) look(v);
  check(row != nullptr, "right-click lists the parts of the song");
  if (row) r.press(mid(row));
  check(S->loopOn && S->loopA == 32 && S->loopB == 96, "picking one loops it");

  // ---- one view at a time, the switches beside it
  r.press(mid(view("view.clips")));
  check(A->mode() == ui::ArrangeScreen::Mode::Clips, "Clips");
  bar("bar-clips");
  r.press(mid(view("view.live")));
  check(A->mode() == ui::ArrangeScreen::Mode::Live, "Live");
  bar("bar-live");
  r.press(mid(view("view.live")));
  check(A->mode() == ui::ArrangeScreen::Mode::Arrangement, "Live once more: back to the arrangement");

  // ---- Capture draws what was played
  check(C->count() == 0, "nothing played: nothing on the Capture button");
  const std::string tr = S->tracks[(size_t)A->selTrack].id;
  const int notes[] = {60, 63, 67, 70, 72, 70, 67, 63};
  for (int i = 0; i < 8; ++i) { A->onPlayed(tr, notes[i], 0.8f, true, 4 - i * 0.5); A->onPlayed(tr, notes[i], 0, false, 3.6 - i * 0.5); }
  r.frames(5);
  check(C->count() == 8, "eight notes played: eight on the button");
  bar("bar-captured");
  A->runCmd("transport.capture");
  r.frames(5);
  check(C->count() == 0, "captured: the button is empty again");
  S->undo();
  A->edited(true);

  // ---- the Mixer button's looks, with levels
  A->play(64);
  r.frames(240);
  for (const char* l : {"faders", "bars", "line", "volume"}) {
    r.app->frame().prefs.set("look.mixerButton", frame::Json(l));
    r.frames(30);
    check(M->look == ui::MixerButton::lookOf(l) && std::fabs(M->winRect().width() - M->room()) < 1, std::string("Mixer button: ") + l);
    bar(std::string("bar-mixer-") + l);
  }
  r.app->frame().prefs.set("look.mixerButton", frame::Json("line"));
  r.frames(5);
  // the Line look is the master's left and right level: up at once, down step by step, each side by itself
  M->levels({}, 0, 0);
  M->levels({}, 0.9f, 0.1f);
  const int l0 = M->level(0), r0 = M->level(1);
  M->levels({}, 0.05f, 0.1f);
  check(l0 > r0 + 20 && M->level(0) < l0 && M->level(0) > 30 && M->level(1) == r0, "Line: the two sides move on their own (" + std::to_string(l0) + " / " + std::to_string(r0) + ")");
  M->levels({}, 0, 0);
  check(M->level(0) == 0 && M->level(1) == 0, "Line: silence is an empty line");
  std::set<int> seen;
  for (int i = 0; i < 90; ++i) { r.frames(1); seen.insert(M->level(0)); }
  check(seen.size() > 5, "Line: it moves with the song (" + std::to_string(seen.size()) + " lengths in 90 frames)");
  r.press(mid(M));
  check(!A->mixer()->hidden(), "it opens the Mixer");
  bar("bar-mixer-open");
  r.press(mid(M));
  check(A->mixer()->hidden(), "and closes it");
  A->cpuMeter()->read = [] { return 37.0; };
  A->cpuMeter()->set(37);
  bar("bar-cpu");
  A->setLatency(1);
  bar("bar-latency");
  A->setLatency(0);

  {  // the tempo box (Ilja, 23 Dec): the ruler glides when the tempo moves, reaches from − to +, and a small BPM stands by the number
    const bool played = A->playing();
    A->stop();
    r.frames(300);
    auto* T = static_cast<ui::TempoLcd*>(A->tempoField());
    const SkRect tb = T->winRect();
    const SkRect shot = tb.makeOutset(6, 5);
    fs::create_directories(out + "/tempo");
    r.away();
    r.frames(60);
    const double v0 = T->value();
    check(r.frames(60) == 0, "the tempo box standing still draws nothing");
    r.png(out + "/tempo-box.png", shot);
    int n = 0;
    auto film = [&](int frames) { for (int i = 0; i < frames; ++i) { r.frames(1); char name[32]; std::snprintf(name, sizeof name, "/tempo/%03d.png", n++); r.png(out + name, shot); } };
    auto tap = [&](float x) {
      PointerEvent e;
      e.x = x; e.y = tb.centerY(); e.button = 0; e.clicks = 1;
      e.kind = PointerEvent::Move; r.app->pointer(e);
      e.kind = PointerEvent::Down; r.app->pointer(e);
      e.kind = PointerEvent::Up; r.app->pointer(e);
    };
    film(6);
    tap(tb.right() - 8);
    r.frames(3);
    const double mid1 = T->shown();
    const auto st = r.app->ui().stats();
    check(T->value() == v0 + 1 && mid1 > v0 + 0.05 && mid1 < v0 + 0.95, "after + the ruler is on its way (" + std::to_string(mid1 - v0) + " of 1 BPM after three frames)");
    check(st.dirtyRects == 1 && st.dirtyBig.width() <= tb.width() + 8 && st.dirtyBig.height() <= tb.height() + 8, "while it glides only the tempo box is painted (" + std::to_string((int)st.dirtyBig.width()) + " x " + std::to_string((int)st.dirtyBig.height()) + " points, " + std::to_string(st.viewsPainted) + " views)");
    film(30);
    check(std::fabs(T->shown() - T->value()) < 1e-9, "and arrives");
    for (int i = 0; i < 6; ++i) { tap(tb.right() - 8); film(5); }  // quick presses run into one another
    film(30);
    for (int i = 0; i < 9; ++i) { tap(tb.left() + 8); film(4); }
    film(36);
    check(T->value() == v0 - 2 && std::fabs(T->shown() - T->value()) < 1e-9, "six quick presses up and nine down end two BPM lower, the ruler with them (" + std::to_string(T->value() - v0) + ", ruler " + std::to_string(T->shown() - v0) + ")");
    r.away();
    r.frames(30);
    check(r.frames(120) == 0, "afterwards it asks for no more frames");
    T->setValue(v0, true);
    r.frames(60);
    if (played) A->togglePlay();
    r.frames(20);
  }
  // ---- narrow windows: nothing leaves the bar, no button lies on another one
  for (int w : {1600, 1440, 1360, 1280}) {
    r.size(w, 900);
    r.frames(20);
    float end = 0;
    bool apart = true;
    for (auto& k : A->transportRow()->children()[0]->children()) {
      if (k->hidden() || k->winRect().width() < 1) continue;
      apart = apart && k->winRect().left() >= end - 0.5f;
      end = k->winRect().right();
    }
    check(apart && end <= w - 12, "a window of " + std::to_string(w) + ": the bar ends at " + std::to_string((int)end));
    bar("bar-" + std::to_string(w));
  }
  r.png(out + "/window-1280.png");
  A->stop();
  r.frames(300);
  const int idle = r.frames(120);
  check(idle <= 10, "stopped: " + std::to_string(idle) + " frames drawn in two seconds");
  r.app.reset();
  std::printf("%d failed\n", gFails);
  return gFails ? 1 : 0;
}
