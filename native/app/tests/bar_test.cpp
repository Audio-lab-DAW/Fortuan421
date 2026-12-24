// Fortuan Native: the transport bar in the whole app, headless: the view switch, the loop's ends with their part of the song,
// Capture with its notes, the four Mixer buttons, the CPU text, narrow windows. Pictures of the bar at twice the size.
//   fortuan_native_bar_test --out DIR [--song FILE]
#include <fstream>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <set>
#include <string>

#include "arrange/bar_buttons.h"
#include "arrange/bar_parts.h"
#include "arrange/settings_mark.h"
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
  void rest(SkPoint p, int n = 30) { PointerEvent e; e.kind = PointerEvent::Move; e.x = p.x(); e.y = p.y(); app->pointer(e); frames(n); }  // the pointer lies there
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
  for (const char* id : {"view.arrange", "view.clips", "view.live", "view.dock", "transport.latency", "transport.mixer", "transport.capture", "transport.metronome",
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
  // ---- Ilja's picks from the proposal page (23 Dec 2026)
  auto* B = static_cast<ui::BottomBar*>(A->transportRow()->children()[0].get());
  auto menuLabels = [&] {  // the rows of the menu that is open
    std::vector<std::string> o;
    std::function<void(const ui::View*)> walk = [&](const ui::View* v) { o.push_back(v->describe()); for (auto& k : v->children()) walk(k.get()); };
    if (!r.app->ui().layers().empty()) walk(r.app->ui().layers().back());
    return o;
  };
  auto closeMenus = [&] { while (!r.app->ui().layers().empty()) { r.app->ui().closeLayer(r.app->ui().layers().back()); r.frames(3); } };
  auto around = [&](const ui::View* v, float pad = 10) { return v->winRect().makeOutset(pad, pad); };
  auto inBar = [&](const char* id) { const auto* k = A->findControl(id); const ui::View* v = k ? k->view : nullptr; while (v && v != B) v = v->parent(); return v == B; };
  A->stop();
  r.size(1920, 900);
  r.frames(30);
  r.away();
  {  // three islands, the middle one in the middle of the window, room between them
    const std::vector<SkRect> is = B->isles();
    check(is.size() == 3, "the bar is three islands (" + std::to_string(is.size()) + ")");
    if (is.size() == 3) {
      const float x0 = B->winRect().left(), mid = x0 + is[1].centerX();
      check(std::fabs(mid - 960) <= 1.5f, "the middle island is in the middle of the window (" + std::to_string(mid) + ")");
      check(is[1].left() - is[0].right() >= 10 && is[2].left() - is[1].right() >= 10, "the islands stand apart");
      const ui::View* at = r.app->ui().viewAt({x0 + (is[0].right() + is[1].left()) / 2, B->winRect().centerY()});
      const ui::View* up = at;
      while (up && up != B) up = up->parent();
      check(at && up != B, "between two islands the arrangement takes the pointer");
    }
    r.png(out + "/isles-1920.png", around(A->transportRow(), 0));
  }
  {  // Play and Stop are one button
    check(!A->findControl("transport.stop"), "no Stop button of its own");
    auto* P = static_cast<ui::PlayStop*>(view("transport.play"));
    check(P->describe() == "Play" && P->square() == 0, "stopped: the triangle");
    r.png(out + "/play-stopped.png", around(P));
    r.press(mid(P));
    r.frames(30);
    check(A->playing() && P->describe() == "Stop" && P->square() == 1, "a press plays: the square");
    r.away();
    r.png(out + "/play-playing.png", around(P));
    const SkRect h = view("transport.home")->winRect();
    check(P->winRect().width() > h.width() && P->winRect().width() <= h.width() + 8 && P->winRect().height() == h.height(), "it is a little wider than its neighbours, and as tall");
    r.press(mid(P));
    r.frames(30);
    check(!A->playing() && P->square() == 0, "a second press stops");
    r.away();
  }
  {  // the assistant: a speech bubble that says Ask under the pointer
    auto* K = static_cast<ui::AskButton*>(view("transport.assistant"));
    check(std::fabs(K->shown() - ui::AskButton::kRest) < 0.5f, "the assistant at rest: the bubble alone");
    const std::vector<SkRect> was = B->isles();
    r.png(out + "/ask-rest.png", around(K, 8));
    r.rest({K->winRect().left() + 14, K->winRect().centerY()}, 40);
    check(std::fabs(K->shown() - ui::AskButton::kOpen) < 0.5f, "under the pointer it says Ask");
    const std::vector<SkRect> now = B->isles();
    check(now.size() == 3 && was.size() == 3 && now[0].right() > was[0].right() + 20 && now[1] == was[1], "its island grows with it and nothing else moves");
    r.png(out + "/ask-open.png", around(K, 8));
    r.away();
    r.frames(30);
    check(std::fabs(K->shown() - ui::AskButton::kRest) < 0.5f, "and goes back");
  }
  {  // the tempo: big at rest, its buttons and ruler come under the pointer; the metronome is in the box
    auto* T = static_cast<ui::TempoLcd*>(view("transport.tempo"));
    ui::MetroButton* K = A->metronomeButton();
    check(K && K->parent() == T->parent() && K->winRect().right() <= T->winRect().left() + 0.5f, "the metronome is in the tempo box, left of the number");
    check(T->opened() < 0.01f, "at rest: the number alone");
    r.png(out + "/tempo-rest.png", around(T->parent(), 6));
    r.rest(mid(T), 40);
    check(T->opened() > 0.99f, "under the pointer: − + and the ruler");
    r.png(out + "/tempo-open.png", around(T->parent(), 6));
    r.away();
    r.frames(30);
    check(T->opened() < 0.01f, "and they go again");
    if (A->cmdOn("transport.metronome")) r.press(mid(K));
    const float still = K->arm();
    r.press(mid(K));
    check(A->cmdOn("transport.metronome"), "a press on it switches the metronome on");
    A->play(0);
    float lo = 90, hi = -90;
    for (int i = 0; i < 60; ++i) { r.frames(2); lo = std::min(lo, K->arm()); hi = std::max(hi, K->arm()); }
    check(hi - lo > 30, "while the song plays its arm swings (" + std::to_string((int)lo) + " to " + std::to_string((int)hi) + " degrees)");
    r.png(out + "/tempo-playing.png", around(T->parent(), 6));
    A->stop();
    r.frames(30);
    check(K->arm() == still, "stopped: it rests");
    r.press(mid(K));
  }
  {  // BAR and T+: names under the numbers; stacked when room is short
    auto* K = static_cast<ui::ArrClock*>(view("transport.clock"));
    check(!K->stacked(), "a wide window: BAR and T+ side by side, names under the numbers");
    r.png(out + "/clock-wide.png", around(K, 6));
  }
  {  // the automation pill: a part is there while it is needed
    ui::View* back = view("top.backToAutomation");
    ui::View* arm = view("track.recordAutomation");
    ui::View* mode = A->autoModeButton();
    A->setAutoRec(ui::ArrangeScreen::AutoRec::Off);
    r.frames(10);
    check(back->hidden() && !arm->hidden() && mode->hidden(), "automation at rest: the one button");
    const float w0 = arm->parent()->winRect().width();
    r.away();
    r.png(out + "/auto-rest.png", around(arm->parent(), 6));
    r.press(mid(arm));
    r.frames(10);
    check(A->autoRec != ui::ArrangeScreen::AutoRec::Off && !mode->hidden() && arm->parent()->winRect().width() > w0 + 40, "armed: how it writes shows beside it");
    r.away();
    r.png(out + "/auto-armed.png", around(arm->parent(), 6));
    r.press(mid(arm));
    r.frames(10);
    check(A->autoRec == ui::ArrangeScreen::AutoRec::Off && mode->hidden() && std::fabs(arm->parent()->winRect().width() - w0) < 0.5f, "off again: the one button");
  }
  {  // the Mixer peeks out
    r.rest(mid(M), 40);
    check(M->peek() == 1, "under the pointer the Mixer peeks out over its button");
    r.png(out + "/mixer-peek.png", around(M, 12));
    r.away();
    r.frames(30);
    check(M->peek() == 0, "and goes back");
  }
  {  // Low latency mode: off by default, in the pill's menu, a blue dot on the pill
    ui::SettingsMark* K = A->settingsMark();
    check(A->latency == 0 && K->lowLatency && K->lowLatency() == 0, "Low latency mode is off by default: no dot");
    r.png(out + "/pill-plain.png", around(K, 8));
    A->setLatency(2);
    r.frames(10);
    check(K->lowLatency() == 2, "on: the pill has its dot");
    r.png(out + "/pill-low-latency.png", around(K, 8));
    r.press(mid(K), 1);
    r.frames(20);
    r.png(out + "/pill-menu.png");
    bool found = false;
    for (const std::string& t : menuLabels()) found = found || t.rfind("Low latency mode", 0) == 0;
    check(found, "the pill's right-click menu has Low latency mode");
    closeMenus();
    r.frames(10);
    A->setLatency(0);
    r.frames(10);
  }
  {  // the second row
    ui::BarShelf* H = A->shelf();
    ui::ShelfGrip* G = A->shelfGrip();
    check(H && G && !H->isOpen() && H->hidden(), "the second row is away");
    for (const char* id : {"view.dock", "transport.spectrum", "transport.latency"}) check(!inBar(id), std::string("not on the bar: ") + id);
    check(inBar("transport.capture"), "Capture is on the bar");
    r.rest(mid(G), 4);
    check(!H->isOpen(), "the pointer passing over the grip does not bring it");
    r.rest(mid(G), 40);
    check(H->isOpen() && !H->hidden(), "resting on the grip brings it");
    const SkRect tray = H->tray()->winRect(), row = A->transportRow()->winRect();
    check(tray.bottom() <= row.top() + 0.5f && tray.bottom() >= row.top() - 8 && std::fabs(tray.centerX() - 960) < 2, "it stands over the bar, in the middle");
    r.png(out + "/second-row.png", SkRect::MakeLTRB(row.left(), tray.top() - 10, row.right(), row.bottom()));
    r.rest(mid(view("view.dock")), 40);
    check(H->isOpen(), "on its buttons it stays");
    r.away();
    r.frames(40);
    check(!H->isOpen() && H->hidden(), "the pointer gone: it goes");
    r.press(mid(G));
    r.away();
    r.frames(40);
    check(H->isOpen() && H->pinned, "a click on the grip keeps it");
    r.press(mid(view("transport.latency")));
    check(A->latency == 2, "its Low latency button switches the mode on");
    A->setLatency(0);
    r.press(mid(G));
    r.away();
    r.frames(40);
    check(!H->isOpen(), "a second click lets it go");
  }
  {  // the Map's handle
    ui::MapHandle* K = A->mapHandle();
    const bool was = A->mapShown();
    if (!was) { A->showMap(true); r.frames(20); }
    const SkRect m = A->mapPanel()->winRect(), k = K->winRect();
    check(!K->hidden() && K->open && k.top() < m.top() && k.bottom() > m.top() && std::fabs(k.centerX() - m.centerX()) < 2, "the Map's handle is half over the Map's edge");
    r.away();
    r.png(out + "/map-handle-shown.png", SkRect::MakeLTRB(k.left() - 120, k.top() - 30, k.right() + 120, k.bottom() + 30));
    r.rest(mid(K), 20);
    r.png(out + "/map-handle-hover.png", SkRect::MakeLTRB(k.left() - 120, k.top() - 30, k.right() + 120, k.bottom() + 30));
    r.press(mid(K));
    r.frames(20);
    check(!A->mapShown() && !K->open, "a click on it hides the Map");
    const SkRect k2 = K->winRect();
    check(!K->hidden() && k2.bottom() <= 900 + 0.5f && k2.bottom() >= 900 - 12, "the handle stays at the edge the Map comes out of");
    r.away();
    r.png(out + "/map-handle-hidden.png", SkRect::MakeLTRB(k2.left() - 120, k2.top() - 40, k2.right() + 120, 900));
    r.press(mid(K));
    r.frames(20);
    check(A->mapShown(), "and a click shows it again");
    r.press(mid(K), 1);
    r.frames(20);
    bool found = false;
    for (const std::string& t : menuLabels()) found = found || t == "Spectrum over everything";
    check(found, "its right-click menu has the Spectrum");
    closeMenus();
    r.frames(10);
    if (!was) { A->showMap(false); r.frames(20); }
    r.away();
  }
  {  // the loop dock's grip at the song start
    ui::DockGrip* K = A->dockGrip();
    A->home();
    r.frames(20);
    r.away();
    check(K && K->shown() && !K->isNear() && std::fabs(K->winRect().left() + ui::DockGrip::kLine - (A->timeline()->winRect().left() + A->timeline()->xOf(0))) <= 1, "a grip stands at the song start");
    const SkRect k = K->winRect();
    r.png(out + "/dock-grip.png", SkRect::MakeLTRB(k.left() - 60, k.top() - 40, k.right() + 80, k.bottom() + 40));
    const float start = k.left() + ui::DockGrip::kLine;
    for (float dx : {1.f, 10.f, 30.f}) {  // a clip's edge and its fade handle at bar 1
      r.rest({start + dx, k.centerY()}, 30);
      check(!K->isNear() && r.app->ui().viewAt({start + dx, k.centerY()}) != K, "right of the song start the clips keep the pointer (" + std::to_string((int)dx) + " points)");
    }
    r.rest({k.left() + 2, k.centerY()}, 30);
    check(K->isNear(), "on it the Dock button shows");
    r.png(out + "/dock-grip-near.png", SkRect::MakeLTRB(k.left() - 60, k.top() - 40, k.right() + 80, k.bottom() + 40));
    r.press({k.left() + 40, k.centerY()});
    r.frames(20);
    check(A->dockShown(), "a click on it opens the loop dock");
    r.away();
    const SkRect k3 = K->winRect();
    r.png(out + "/dock-grip-open.png", SkRect::MakeLTRB(k3.left() - 160, k3.top() - 40, k3.right() + 80, k3.bottom() + 40));
    r.press({K->winRect().left() + 2, K->winRect().centerY()});
    r.frames(20);
    check(!A->dockShown(), "a click on the grip closes it");
    r.away();
  }
  r.png(out + "/window-1920.png");
  A->play(0);
  r.frames(40);

  // ---- narrow windows: the clock stacks, then parts go to the second row; Capture is the last to go. No part lies on another
  auto barParts = [&](float w) {
    float end = 0;
    bool apart = true;
    for (auto& k : B->children()) {
      if (k.get() == B->gapL || k.get() == B->gapR || k->hidden() || k->winRect().width() < 1) continue;
      apart = apart && k->winRect().left() >= end - 0.5f;
      end = k->winRect().right();
    }
    check(apart && end <= w - 12, "a window of " + std::to_string((int)w) + ": the bar ends at " + std::to_string((int)end));
  };
  for (int w : {1600, 1440, 1360, 1280, 1100, 960, 820}) {
    r.size(w, 900);
    r.frames(30);
    barParts((float)w);
    bar("bar-" + std::to_string(w));
  }
  {
    auto* K = static_cast<ui::ArrClock*>(view("transport.clock"));
    check(K->stacked(), "a narrow window: BAR over T+");
    r.png(out + "/clock-stacked.png", around(K, 6));
    check(!inBar("transport.performance") && !inBar("transport.locatorLeft"), "820 wide: the CPU text and the loop's ends are in the second row");
    check(B->folded() < (int)B->folds.size() ? inBar("transport.capture") : true, "Capture is the last to leave the bar");
    r.rest(mid(A->shelfGrip()), 40);
    check(A->shelf()->isOpen(), "the second row comes");
    const SkRect tray = A->shelf()->tray()->winRect();
    check(tray.left() >= 0 && tray.right() <= 820, "and fits the window (" + std::to_string((int)tray.width()) + " wide)");
    for (const char* id : {"transport.performance", "transport.locatorLeft", "transport.locatorRight"}) {
      const SkRect v = view(id)->winRect();
      check(tray.contains(v), std::string("in the second row: ") + id);
    }
    r.png(out + "/second-row-820.png", SkRect::MakeLTRB(0, tray.top() - 10, 820, A->transportRow()->winRect().bottom()));
    r.away();
    r.frames(40);
  }
  r.size(1280, 900);
  r.frames(30);
  r.png(out + "/window-1280.png");
  r.size(1920, 900);
  r.frames(30);
  {  // wide again: everything is back, in its order
    barParts(1920);
    check(B->folded() == 0, "wide again: nothing is folded");
    for (const char* id : {"transport.performance", "transport.loudness", "transport.keyboard", "transport.locatorLeft", "transport.locatorRight", "transport.capture"}) check(inBar(id), std::string("back on the bar: ") + id);
    const float cap = view("transport.capture")->winRect().left(), ll = view("transport.locatorLeft")->winRect().left(), lr = view("transport.locatorRight")->winRect().left(),
                home = view("transport.home")->winRect().left(), cpu = view("transport.performance")->winRect().left(), mx = view("transport.mixer")->winRect().left();
    check(cap < ll && ll < lr && lr < home && mx < cpu, "in the order they had");
  }
  A->stop();
  r.frames(300);
  const int idle = r.frames(120);
  check(idle <= 10, "stopped: " + std::to_string(idle) + " frames drawn in two seconds");
  r.app.reset();
  std::printf("%d failed\n", gFails);
  return gFails ? 1 : 0;
}
