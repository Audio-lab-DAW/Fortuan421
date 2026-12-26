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
#include "arrange/mini_mixer.h"
#include "arrange/frame_bars.h"
#include "arrange/settings_mark.h"
#include "frame/controls.h"
#include "frame/settings_tools.h"
#include "arrange/loudness.h"
#include "arrange/live_icons.h"
#include "core/ui/notice_heard.h"
#include "song/shape.h"
#include "core/app_core.h"
#include "core/ui/live_sign.h"
#include "core/live_parts.h"
#include "frame/settings.h"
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
  double later = -1;
  void callLater(double s) override { later = s; }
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
  std::string theme, out = "bar-out", song = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
  for (int i = 1; i + 1 < argc; i += 2) {
    const std::string a = argv[i];
    if (a == "--out") out = argv[i + 1]; else if (a == "--song") song = argv[i + 1]; else if (a == "--theme") theme = argv[i + 1];  // the same checks in another theme
    else if (a == "--live-parts") fn::liveParts = std::string(argv[i + 1]) == "1";  // with the switch that is put away (core/live_parts.h)
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
  song::setSimMeters(true);
  Rig r;
  r.host.dir = out + "/state";
  r.size(1920, 900);
  r.app = std::make_unique<AppCore>(r.host, 0, false);
  if (!theme.empty()) r.app->frame().prefs.set("look.theme", frame::Json(theme));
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
  if (fn::liveParts)
    for (const char* id : {"view.arrange", "view.clips", "view.live"}) check(!static_cast<ui::WebButton*>(view(id))->lit, std::string("no light: ") + id);
  for (const char* id : {"transport.latency", "transport.mixer", "transport.capture", "transport.metronome",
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
        const int most = ui::flatLook() ? 12 : 3;  // the flat look has no box: the part's name is written in its colour
        check(coloured * 100 < n * most, std::string("loop box, look ") + names[k] + ": under " + std::to_string(most) + " % of it is coloured (" + std::to_string(coloured * 1000 / n) + " in 1000)");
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

  // ---- one view at a time, the switches beside it (put away for now: --live-parts 1 runs this)
  if (fn::liveParts) {
    r.press(mid(view("view.clips")));
    check(A->mode() == ui::ArrangeScreen::Mode::Clips, "Clips");
    bar("bar-clips");
    r.press(mid(view("view.live")));
    check(A->mode() == ui::ArrangeScreen::Mode::Live, "Live");
    bar("bar-live");
    r.press(mid(view("view.live")));
    check(A->mode() == ui::ArrangeScreen::Mode::Arrangement, "Live once more: back to the arrangement");
  }

  // ---- Capture draws what was played
  check(C->count() == 0, "nothing played: nothing on the Capture button");
  const std::string tr = S->tracks[(size_t)A->selTrack].id;
  const int notes[] = {60, 63, 67, 70, 72, 70, 67, 63};
  for (int i = 0; i < 8; ++i) { A->onPlayed(tr, notes[i], 0.8f, true, 4 - i * 0.5); A->onPlayed(tr, notes[i], 0, false, 3.6 - i * 0.5); }
  r.frames(5);
  check(C->count() == 8, "eight notes played: eight on the button");
  bar("bar-captured");
  {  // the reel turns only while something is captured, notes or sound (Ilja, 25 Dec 2026)
    auto turns = [&](int n) { const double t = C->turned(); r.frames(n); return C->turned() > t; };
    r.frames(60);
    check(!turns(30), "nothing is played: the reel stands, also with notes waiting");
    A->onPlayed(tr, 60, 0.8f, true, 0);
    check(turns(20), "a key goes down: the reel turns");
    r.frames(90);
    check(turns(20), "it is still held: it turns on");
    A->onPlayed(tr, 60, 0, false, 0);
    r.frames(40);
    check(!turns(30), "the key is up: it stands again");
    const auto keeps = C->keeps;
    const auto peak = C->inputPeak;
    auto kept = ui::CaptureButton::Mix;
    float in = 0;
    int asked = 0;
    C->keeps = [&] { return kept; };
    C->inputPeak = [&] { ++asked; return in; };
    for (int i = 0; i < 10; ++i) { C->mixLevel(0.0005f); r.frames(2); }
    check(!turns(10), "the mix is silent: it stands");
    C->mixLevel(0.2f);
    check(turns(10), "sound in the mix, which Capture keeps: it turns");
    r.frames(60);
    check(!turns(30) && asked == 0, "the sound is over: it stands, and nothing asks for the input");
    kept = ui::CaptureButton::NoSound;
    C->mixLevel(0.2f);
    check(!turns(20), "Capture keeps no sound: the mix does not turn it");
    kept = ui::CaptureButton::Input;
    C->listen();
    C->mixLevel(0.2f);
    r.frames(60);
    check(!turns(30) && asked >= 4 && asked <= 10, "it keeps the input, which is silent: it stands, and looks about 5 times a second (" + std::to_string(asked) + ")");
    in = 0.1f;
    r.frames(15);
    check(turns(60), "someone sings into the input: it turns");
    in = 0;
    r.frames(60);
    check(!turns(30), "and stands when they stop");
    kept = ui::CaptureButton::NoSound;
    r.frames(30);
    asked = 0;
    r.frames(60);
    check(asked == 0, "the input is let go: nobody looks any more");
    C->keeps = keeps;
    C->inputPeak = peak;
  }
  A->runCmd("transport.capture");
  r.frames(5);
  check(C->count() == 0, "captured: the button is empty again");
  S->undo();
  A->edited(true);

  // ---- the Mixer button's looks, with levels
  A->play(64);
  r.frames(120);
  {
    const double t = C->turned();
    r.frames(120);
    check(C->keeps && (C->turned() > t) == (C->keeps() == ui::CaptureButton::Mix), "the song plays: the reel turns when Capture keeps the mix");
  }
  for (const char* l : {"faders", "bars", "line", "volume", "sliders"}) {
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
  r.app->frame().prefs.set("look.mixerButton", frame::Json("sliders"));
  r.frames(5);
  {  // the three sliders stand where the faders stand (Ilja, 26 Dec 2026); the Mixer flows out of the button
    auto y = [&](int i) { return M->pose().y[i]; };
    auto still = [&] { return M->move() == ui::SlidersMove::None; };
    r.away();
    r.frames(120);
    const float was[3] = {y(0), y(1), y(2)};
    auto back = [&] { bool ok = still(); for (int i = 0; i < 3; ++i) ok = ok && std::fabs(y(i) - was[i]) < 0.3f; return ok; };
    check(still(), "three sliders: they stand still by themselves");
    r.press(mid(M));
    check(!A->mixer()->hidden() && A->mixer()->alpha == 0, "it opens the Mixer, which comes out of the button");
    check(M->move() == ui::SlidersMove::Open, "the sliders move when it opens");
    r.frames(4);
    bar("bar-mixer-open");
    r.png(out + "/mixer-coming.png", r.app->ui().root()->winRect());
    r.frames(14);
    check(A->mixer()->alpha == 1 && back(), "a moment later it stands and the sliders are where they were");
    A->mixerFader(0, 1.f);
    r.frames(60);
    const float top = ui::SlidersPose::at(ui::faderPos(2 * std::pow(10, S->masterDb / 20)));  // all the way up, as far as the master lets it
    check(std::fabs(y(0) - top) < 0.3f && y(0) < was[0] - 1 && std::fabs(y(2) - was[2]) < 0.3f, "the first track's fader takes the first slider with it, and it stays");
    A->mixerFader(-1, 0.f);
    r.frames(60);
    check(std::fabs(y(0) - ui::SlidersPose::kDown) < 0.3f && std::fabs(y(1) - ui::SlidersPose::kDown) < 0.3f && std::fabs(y(2) - ui::SlidersPose::kDown) < 0.3f, "the master takes all three down, and they stay down");
    bar("bar-mixer-fader");
    A->mixerFaderDone();
    r.frames(5);
    check(back(), "nothing written: as the song has it");
    const double v0 = S->tracks[0].vol;
    S->setTrackNum(0, "vol", 0.1);
    A->edited(false);
    r.frames(5);
    check(y(0) > was[0] + 2, "a track turned down in the song: its slider stands down");
    bar("bar-mixer-down");
    S->setTrackNum(0, "vol", v0);
    A->edited(false);
    r.frames(5);
    check(back(), "and up again");
    r.press(mid(M));
    check(A->mixer()->hidden(), "and closes it");
    check(M->move() == ui::SlidersMove::Close, "the button lights up as it goes in");
    r.frames(3);
    r.png(out + "/bar-mixer-closing.png", A->transportRow()->winRect());
    r.frames(20);
    check(back(), "and is as before within half a second, the sliders in their places");

    // ---- the small mixer over the button: only while the Mixer is closed
    ui::MiniMixer* Q = A->miniMixer();
    auto at = [&](SkPoint p, PointerEvent::Kind k, int clicks = 1) { PointerEvent e; e.kind = k; e.x = p.x(); e.y = p.y(); e.clicks = clicks; r.app->pointer(e); };
    auto cap = [&](int i) { const SkRect w = Q->winRect(); const SkPoint p = Q->cap(i); return SkPoint{w.left() + p.x(), w.top() + p.y()}; };
    r.away();
    r.frames(30);
    check(!Q || Q->hidden(), "nothing over the button at rest");
    r.rest(mid(M), 8);
    Q = A->miniMixer();
    if (!Q) return check(false, "the small mixer is there"), 1;
    check(r.app->ui().viewAt(cap(0)) == Q, "nothing lies over it");
    check(Q->shown() && Q->alpha == 1 && Q->winRect().bottom() <= M->winRect().top(), "the pointer comes: three faders stand over it");
    r.frames(60);
    r.png(out + "/mini-mixer.png", SkRect::MakeLTRB(Q->winRect().left() - 60, Q->winRect().top() - 12, Q->winRect().right() + 60, M->winRect().bottom() + 8));
    check(!r.app->ui().tooltipOpen(), "no tooltip lies over them");
    const int t2 = A->faderTrack(2);
    const double g0 = S->tracks[(size_t)t2].vol;
    const float s0 = y(2);
    const SkPoint c2 = cap(2);
    at(c2, PointerEvent::Move);
    r.frames(20);
    check(Q->shown(), "it stays on the way from the button to a fader");
    at(c2, PointerEvent::Down);
    at({c2.x(), c2.y() + 20}, PointerEvent::Move);
    r.frames(3);
    check(y(2) > s0 + 1, "the button's slider goes with the hand");
    at({c2.x(), c2.y() + 20}, PointerEvent::Up);
    r.frames(5);
    const double want = ui::faderGain(ui::faderPos(g0) - 20 / ui::MiniMixer::kFaderH);
    check(std::fabs(S->tracks[(size_t)t2].vol - want) < 0.01 && A->mixer()->hidden(), "the real fader moved, and the Mixer is still closed (" + std::to_string(S->tracks[(size_t)t2].vol) + " / " + std::to_string(want) + ")");
    r.png(out + "/mini-mixer-moved.png", SkRect::MakeLTRB(Q->winRect().left() - 60, Q->winRect().top() - 12, Q->winRect().right() + 60, M->winRect().bottom() + 8));
    r.frames(60);
    check(std::fabs(Q->cap(2).y() - (c2.y() + 20 - Q->winRect().top())) < 1 && y(2) > s0 + 1, "it stays down, on the icon too");
    S->undo();
    A->edited(false);
    r.frames(3);
    check(std::fabs(S->tracks[(size_t)t2].vol - g0) < 1e-6, "one undo takes it back");
    r.away();
    r.frames(20);
    check(Q->hidden() && !M->tip.empty(), "the pointer leaves: gone");
    r.rest(mid(M), 8);
    r.press(mid(M));
    check(Q->hidden() && !A->mixer()->hidden(), "a click opens the Mixer and the small one goes");
    r.away();
    r.rest(mid(M), 20);
    check(Q->hidden(), "it does not come while the Mixer is open");
    r.press(mid(M));
    r.away();
    r.frames(30);
  }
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
    check(st.dirtyRects <= 2 && st.dirtyBig.width() <= tb.width() + 8 && st.dirtyBig.height() <= tb.height() + 8, "while it glides only the tempo box is painted, and the Time Machine's hands, for the song has changed (" + std::to_string(st.dirtyRects) + " places, " + std::to_string((int)st.dirtyBig.width()) + " x " + std::to_string((int)st.dirtyBig.height()) + " points, " + std::to_string(st.viewsPainted) + " views)");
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
    // ---- a drag (Ilja, 24 Dec 2026: "it flickers between a decimal and another decimal"): every picture of it is compared
    // with the one before. The point, the decimals and BPM must stand still while the whole number is dragged, and the
    // whole number while the decimals are.
    song::Song* S = A->song();
    fs::create_directories(out + "/tempo-drag");
    int shotN = 0;
    auto ev = [&](PointerEvent::Kind k, float x, float y, uint32_t mods = 0, int clicks = 1) {
      PointerEvent e;
      e.kind = k; e.x = x; e.y = y; e.button = 0; e.clicks = clicks; e.mods = mods;
      r.app->pointer(e);
    };
    auto grabPx = [&](const SkRect& q) {  // the pixels of a part of the box
      std::vector<uint32_t> o;
      SkPixmap m;
      r.surf->peekPixels(&m);
      const SkIRect px = SkRect::MakeLTRB(q.left() * kScale, q.top() * kScale, q.right() * kScale, q.bottom() * kScale).round();
      for (int y = px.top(); y < px.bottom(); ++y) for (int x = px.left(); x < px.right(); ++x) o.push_back(*m.addr32(x, y));
      return o;
    };
    // the digits' rows only: the ruler under them scrolls on purpose
    auto wholePart = [&] { return SkRect::MakeLTRB(tb.left() + 16, tb.top() + 3, tb.left() + T->pointX() - 0.5f, tb.bottom() - 11); };
    auto decPart = [&] { return SkRect::MakeLTRB(tb.left() + T->pointX() + 0.5f, tb.top() + 3, tb.right() - 16, tb.bottom() - 11); };
    auto drag = [&](bool decimals, double from, float up, uint32_t mods, const std::string& what) {
      T->setValue(from, true);
      r.rest(mid(T), 60);
      const float x = tb.left() + T->pointX() + (decimals ? 8.f : -8.f), px0 = T->pointX();
      ev(PointerEvent::Move, x, tb.centerY(), mods);
      ev(PointerEvent::Down, x, tb.centerY(), mods);
      r.frames(4);
      const auto still = grabPx(decimals ? wholePart() : decPart());
      const auto moving0 = grabPx(decimals ? decPart() : wholePart());
      const int undo0 = (int)S->history().undoSteps().size();
      int moved = 0, changed = 0;
      auto last = moving0;
      for (int i = 1; i <= int(std::fabs(up)); ++i) {
        ev(PointerEvent::Move, x, tb.centerY() - (up < 0 ? -i : i), mods);
        r.frames(1);
        if (grabPx(decimals ? wholePart() : decPart()) != still || T->pointX() != px0) ++moved;
        const auto now = grabPx(decimals ? decPart() : wholePart());
        if (now != last) ++changed;
        last = now;
        char name[40];
        std::snprintf(name, sizeof name, "/tempo-drag/%03d.png", shotN++);
        if (i % 2 == 0 && shotN < 400) r.png(out + name, shot);
      }
      ev(PointerEvent::Up, x, tb.centerY() - up, mods);
      r.frames(30);
      check(moved == 0 && changed >= int(std::fabs(up)) / 2 - 1, what + ": the rest of the number stands still in every frame (" + std::to_string(moved) + " moved, the dragged part changed " + std::to_string(changed) + " times), " + std::to_string(from) + " to " + std::to_string(T->value()));
      check((int)S->history().undoSteps().size() == undo0 + 1, what + " is one undo step (" + std::to_string((int)S->history().undoSteps().size() - undo0) + ")");
      return T->value();
    };
    auto same = [](double a, double b) { return std::fabs(a - b) < 1e-9; };
    check(same(drag(false, 133, 24, 0, "Drag the whole number"), 145), "12 steps up are 12 BPM");
    check(same(drag(false, 133.5, -20, 0, "Drag the whole number of 133.500"), 123.5), "it keeps its decimals");
    check(same(drag(false, 105, -20, 0, "Drag past 100"), 95), "three digits to two");
    check(same(drag(true, 133.5, 30, 0, "Drag the decimals"), 133.65), "15 steps up are 15 hundredths");
    check(same(drag(true, 133.5, 30, kShift, "Drag the decimals with Shift"), 133.515), "and with Shift 15 thousandths");
    check(same(S->bpm, 133.515), "the song has the tempo to the thousandth (" + std::to_string(S->bpm) + ")");
    T->setValue(133.123, true);
    r.rest(mid(T), 40);
    tap(tb.right() - 8);
    check(same(T->value(), 134), "+ goes to the next whole BPM");
    T->setValue(133.123, true);
    tap(tb.left() + 8);
    check(same(T->value(), 133), "and − too");
    // typing: the old number is marked, the first digit replaces it
    ev(PointerEvent::Down, tb.left() + T->pointX() - 8, tb.centerY(), 0, 2);
    ev(PointerEvent::Up, tb.left() + T->pointX() - 8, tb.centerY(), 0, 2);
    r.frames(3);
    r.png(out + "/tempo-typing.png", shot);
    { TextEvent te; te.utf8 = "128.375"; r.app->text(te); KeyEvent ke; ke.key = Key::Enter; ke.down = true; r.app->key(ke); }
    check(same(T->value(), 128.375) && same(S->bpm, 128.375), "a tempo typed after a double-click replaces the old one (" + std::to_string(T->value()) + ")");
    // a song with tempo changes, playing: the playhead's tempo must not write into a number that is held
    {
      auto L = S->tempo.pts;
      L.resize(1);
      L[0].bpm = 120.125;
      L[0].ramp = true;
      song::TempoPt q;
      q.b = 64; q.bpm = 160.375;
      L.push_back(q);
      S->setTempoMap(L, false);
      A->edited(true);
      check(S->tempo.pts.size() == 2 && same(S->tempo.pts[0].bpm, 120.125) && same(S->tempo.pts[1].bpm, 160.375), "tempo changes keep three decimals");
      A->play(0);
      r.frames(90);
      const double run = T->value();
      check(run > 120.2, "the number follows the glide (" + std::to_string(run) + ")");
      const float x = tb.left() + T->pointX() - 8;
      ev(PointerEvent::Move, x, tb.centerY());
      ev(PointerEvent::Down, x, tb.centerY());
      const double g = T->value();
      int wrong = 0;
      for (int i = 0; i < 40; ++i) {
        ev(PointerEvent::Move, x, tb.centerY() - 10);
        r.frames(1);
        if (!same(T->value(), std::round((g + 5) * 1000) / 1000)) ++wrong;
      }
      ev(PointerEvent::Up, x, tb.centerY() - 10);
      check(wrong == 0, "held while the song plays through a glide: the number stays what the hand set (" + std::to_string(wrong) + " of 40 frames wrong)");
      A->stop();
      L.resize(1);
      L[0].bpm = v0;
      L[0].ramp = false;
      S->setTempoMap(L, false);
      A->edited(true);
    }
    r.away();
    r.frames(120);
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
  // Capture floats: alone in the free room between what is seen of the assistant and the loop start, in the middle of it
  auto floats = [&](const std::string& name) {
    auto* K = static_cast<ui::AskButton*>(view("transport.assistant"));
    const SkRect c = A->findControl("transport.capture")->group->winRect(), l = view("transport.locatorLeft")->winRect();
    const float a = K->winRect().left() + K->shown(), before = c.left() - a, after = l.left() - c.right();
    check(B->floats() && before >= 16 && after >= 16 && (std::fabs(before - after) <= 6 || (B->islands && before > after && before <= 55)), name + ": Capture stands in the middle between the assistant and the loop start (" + std::to_string((int)before) + " and " + std::to_string((int)after) + ")");
  };
  auto bothOnBar = [&](bool on) { A->hideControl("transport.spectrum", !on); r.frames(20); };
  {  // the Spectrum has its place by what it opens (Ilja, 24 Dec 2026): on the bar only when the user puts it there
    auto& prefs = r.app->frame().prefs;
    for (const char* id : {"transport.spectrum"}) {
      const auto* k = A->findControl(id);
      check(k && k->off && A->controlHidden(*k) && k->view->hidden(), std::string("not on the bar as built: ") + id);
    }
    check(!view("transport.latency")->hidden(), "Low latency mode stays on the bar");
    floats("1920 wide");
    r.png(out + "/capture-floats-1920.png", around(A->transportRow(), 0));
    // an order saved before that day has Capture on the left and the two on the right: it changes neither
    prefs.set("ui.order.transport", frame::Json(std::string("transport.logo,+transport.capture,transport.assistant,|1,transport.locatorLeft,transport.locatorRight,|2,+transport.keyboard,+view.dock,transport.performance")));
    A->applyControls();
    r.frames(20);
    floats("with an older order of the bar");
    check(view("transport.spectrum")->hidden(), "and it does not bring the Spectrum back");
    prefs.set("ui.order.transport", frame::Json(std::string()));
    A->applyControls();
    r.frames(20);
    // put on another place it is a part like the others
    A->setIsland("+transport.capture.free", 2);
    r.frames(20);
    check(!B->floats() && A->islandOf("+transport.capture.free") == 2, "Capture put on the right: it stands there");
    A->setIsland("+transport.capture.free", 1);
    prefs.set("ui.order.transport", frame::Json(std::string()));
    A->applyControls();
    r.frames(20);
    floats("back at its place");
    // the assistant's bubble opens into the room and moves nothing
    auto* K = static_cast<ui::AskButton*>(view("transport.assistant"));
    const SkRect c0 = view("transport.capture")->winRect();
    r.rest({K->winRect().left() + 14, K->winRect().centerY()}, 40);
    check(std::fabs(K->shown() - ui::AskButton::kOpen) < 0.5f && view("transport.capture")->winRect() == c0 && K->winRect().right() <= c0.left() + 0.5f, "the open bubble neither moves Capture nor reaches it");
    r.away();
    r.frames(30);
    bothOnBar(true);
    check(!view("transport.spectrum")->hidden() && prefs.text("ui.hide.transport.spectrum") == "0", "Customise the buttons puts it on the bar");
  }
  {  // one bar (Ilja, 24 Dec 2026), here with the Spectrum put on it beside Low latency mode, as icons
    auto& prefs = r.app->frame().prefs;
    check(!prefs.flag("look.barIslands") && !prefs.flag("look.barMoreTab"), "Settings > Look: the islands and the second row for the two switches are off as standard");
    const std::vector<SkRect> is = B->isles();
    check(is.size() == 1 && is[0].width() >= B->bounds().width() - 0.5f, "the bar is one bar from end to end (" + std::to_string(is.size()) + ")");
    {
      const float x = view("transport.locatorLeft")->winRect().left() - 10;
      const ui::View* up = r.app->ui().viewAt({x, B->winRect().centerY()});
      while (up && up != B) up = up->parent();
      check(up == B, "its free room belongs to the bar");
    }
    const float cx = (view("transport.locatorLeft")->winRect().left() + view("transport.loudness")->winRect().right()) / 2;
    check(std::fabs(cx - 960) <= 3, "its centre part is in the middle of the window (" + std::to_string(cx) + ")");
    for (const char* id : {"transport.spectrum", "transport.latency"}) check(inBar(id), std::string("on the bar: ") + id);
    check(A->islandOf("+transport.spectrum") == 2 && A->islandOf("+transport.keyboard") == 2 && view("transport.keyboard")->winRect().left() < view("transport.spectrum")->winRect().left() && view("transport.latency")->winRect().right() <= view("transport.performance")->winRect().left() + 0.5f, "on the right the keyboard comes first, then the two switches, then the CPU text");
    {
      check(view("transport.loop") == A->loopSign() && A->loopSign()->litTop == ui::loopCol(), "the loop button lights up as a whole, in the colour of the ruler's loop");
      r.png(out + "/loop-button.png", around(view("transport.loop")->parent(), 8));
    }
    check(A->shelfGrip()->hidden() && A->shelf()->tray()->children().empty(), "nothing is in the second row: it has no tab");
    // icons with their names in very small text (Ilja, 24 Dec 2026)
    for (const char* id : {"transport.spectrum", "transport.latency", "track.recordAutomation"}) {
      auto* b = static_cast<ui::WebButton*>(view(id));
      check(b && b->stacked && b->winRect().width() <= 66, std::string("an icon over a very small name: ") + id + " (" + std::to_string(b ? (int)b->winRect().width() : 0) + " wide)");
    }
    r.press(mid(view("transport.latency")));
    check(A->latency == 2, "the Low latency button on the bar switches the mode on");
    r.away();
    r.png(out + "/chips-on.png", around(view("transport.spectrum")->parent(), 8));
    A->setLatency(0);
    {  // its right-click (Ilja, 25 Dec 2026): the mode, the buffer size and reduced latency when monitoring
      r.press(mid(view("transport.latency")), 1);
      r.frames(20);
      ui::View* menu = r.app->ui().topLayer();
      const std::vector<std::string> L = menuLabels();
      for (const char* n : {"Low latency mode", "Buffer size, in samples", "Reduced latency when monitoring", "Audio settings…"})
        check(std::count(L.begin(), L.end(), n) >= 1, std::string("right-click on Low latency: ") + n);
      r.png(out + "/low-latency-menu.png", menu ? around(menu, 10) : SkRect::MakeWH(1920, 1080));
      r.png(out + "/low-latency-menu-window.png");
      check(menu && menu->winRect().bottom() <= view("transport.latency")->winRect().top(), "it stands over the bar and does not cover the button");
      std::function<const ui::View*(const ui::View*, const std::string&)> row = [&](const ui::View* v, const std::string& n) -> const ui::View* {
        for (auto& k : v->children()) { if (const ui::View* f = row(k.get(), n)) return f; }
        return v->describe() == n && !v->children().empty() ? v : nullptr;
      };
      std::function<const ui::View*(const ui::View*)> sizes = [&](const ui::View* v) -> const ui::View* {  // the row of buttons: no children, wider than a label
        for (auto& k : v->children()) if (const ui::View* f = sizes(k.get())) return f;
        return v->describe() == "Buffer size, in samples" && v->children().empty() && v->winRect().height() == 28 ? v : nullptr;
      };
      const ui::View* bs = menu ? sizes(menu) : nullptr;
      check(bs && prefs.text("audio.buffer") == "auto", "the buffer is on Automatic as it comes");
      if (bs) {
        const SkRect b = bs->winRect();  // Automatic, 32, 64, 128, 256 ...: 16 pt and 6.6 a letter each, 4 between them
        r.press({b.left() + 12 + 75.4f + 4 + 2 * (29.2f + 4) + 18, b.centerY()});
        check(prefs.text("audio.buffer") == "128" && r.app->ui().topLayer() == menu, "a click on 128 sets the buffer, the menu stays (" + prefs.text("audio.buffer") + ")");
        const ui::View* lm = row(menu, "Reduced latency when monitoring");
        check(lm && prefs.flag("audio.lowMonitor") && A->engine().lowMonitor, "reduced latency is on as it comes");
        if (lm) r.press(mid(lm));
        check(!prefs.flag("audio.lowMonitor") && !A->engine().lowMonitor && r.app->ui().topLayer() == menu, "a click switches it off, the menu stays");
        r.png(out + "/low-latency-menu-set.png", around(menu, 10));
        if (lm) r.press(mid(lm));
        check(prefs.flag("audio.lowMonitor") && A->engine().lowMonitor, "and on again");
        r.press({b.left() + 12 + 30, b.centerY()});
        check(prefs.text("audio.buffer") == "auto", "and the buffer back on Automatic");
      }
    }
    r.frames(10);
    closeMenus();
    r.png(out + "/full-bar-1920.png", around(A->transportRow(), 0));
    r.png(out + "/chips.png", around(view("transport.spectrum")->parent(), 8));
    r.png(out + "/auto-pill-rest.png", around(view("track.recordAutomation")->parent(), 8));
    // the picks of 23 Dec as a choice: three islands, and the two switches in a second row
    prefs.set("look.barIslands", frame::Json(true));
    r.frames(10);
    check(B->isles().size() == 4 && inBar("transport.spectrum"), "Transport bar as three islands: the same parts on three islands, Capture on its own between two of them");
    r.png(out + "/isles-chips-1920.png", around(A->transportRow(), 0));
    prefs.set("look.barMoreTab", frame::Json(true));
    r.frames(10);
    check(!inBar("transport.spectrum") && !inBar("transport.spectrum") && !inBar("transport.latency") && !A->shelfGrip()->hidden(), "Spectrum and Low latency in a second row: they leave the bar and the row has its tab");
  }
  {  // three islands, the middle one in the middle of the window, room between them
    const std::vector<SkRect> is = B->isles();
    check(is.size() == 4, "the bar is three islands, and Capture's (" + std::to_string(is.size()) + ")");
    if (is.size() == 4) {
      check(is[3].left() - is[0].right() >= 4 && is[1].left() - is[3].right() >= 4, "Capture's stands free between the left and the centre one");
      const float x0 = B->winRect().left(), mid = x0 + is[1].centerX();
      check(std::fabs(mid - 960) <= 1.5f, "the middle island is in the middle of the window (" + std::to_string(mid) + ")");
      check(is[1].left() - is[0].right() >= 10 && is[2].left() - is[1].right() >= 10, "the islands stand apart");
      const ui::View* at = r.app->ui().viewAt({x0 + (is[3].right() + is[1].left()) / 2, B->winRect().centerY()});
      const ui::View* up = at;
      while (up && up != B) up = up->parent();
      check(at && up != B, "between two islands the arrangement takes the pointer");
    }
    r.png(out + "/isles-1920.png", around(A->transportRow(), 0));
  }
  {  // what stands where (Ilja, 24 Dec 2026), and a part put on another island
    auto& prefs = r.app->frame().prefs;
    auto part = [&](const char* id) { const auto* k = A->findControl(id); return k->group ? k->group : k->view; };  // what stands on the bar itself
    auto isle = [&](const char* id) { return B->isleOf(part(id)); };
    auto left = [&](const char* id) { return part(id)->winRect().left(); };
    auto* K = static_cast<ui::AskButton*>(view("transport.assistant"));
    check(isle("transport.logo") == 0 && isle("transport.assistant") == 0, "left island: the pill and the assistant");
    check(left("transport.capture") > left("transport.assistant") && left("transport.capture") < left("transport.locatorLeft") && K->grows(), "the assistant is the last there: its bubble can grow; then Capture, then the loop start");
    check(isle("transport.play") == 1 && isle("track.recordAutomation") == 1 && isle("transport.tempo") == 1 && isle("transport.clock") == 1 && isle("transport.mixer") == 1, "centre island: the transport, automation, tempo, position, Mixer");
    const SkRect rec = view("transport.record")->winRect(), au = part("track.recordAutomation")->winRect();
    check(au.left() > rec.right() && au.left() - rec.right() < 12 && au.right() < left("transport.tempo"), "the automation pill stands right beside Record");
    check(left("transport.mixer") > part("transport.clock")->winRect().right() - 1, "the Mixer stands at the centre's end");
    {  // the loudness belongs to the Mixer and stands right beside it (Ilja, 24 Dec 2026)
      const SkRect mx = part("transport.mixer")->winRect(), lu = part("transport.loudness")->winRect();
      check(isle("transport.loudness") == 1 && lu.left() >= mx.right() && lu.left() - mx.right() < 12, "the loudness stands right beside the Mixer");
    }
    check(isle("transport.keyboard") == 2 && isle("transport.performance") == 2, "right island: the keyboard, CPU");
    check(left("transport.keyboard") < left("transport.performance"), "the keyboard is the right island's first part");
    check(A->islandOf("+transport.keyboard") == 2 && A->islandOf("transport.clock") == 1 && A->islandOf("transport.home") == -1, "islandOf: a group and a lone part have one, a button inside a group has not");
    check(A->islandOf("+transport.metronome") == 1, "the tempo box with the metronome is one part that can be moved");
    // to the end of the left island: behind the assistant, whose bubble then keeps its size
    A->setIsland("+transport.keyboard", 0);
    r.frames(20);
    check(isle("transport.keyboard") == 0 && left("transport.keyboard") > K->winRect().left() && !prefs.isDefault("ui.order.transport"), "the keyboard is put on the left island, and the order is a setting");
    check(!K->grows() && std::fabs(K->winRect().width() - ui::AskButton::kRest) < 0.5f && left("transport.keyboard") - K->winRect().right() < 6, "with a part behind it the assistant takes its small room");
    {
      const std::vector<SkRect> is = B->isles();
      check(is.size() == 4 && std::fabs(B->winRect().left() + is[1].centerX() - 960) <= 1.5f, "the centre island stays in the middle of the window");
      r.rest({K->winRect().left() + 14, K->winRect().centerY()}, 40);
      check(B->isles() == is && std::fabs(K->shown() - ui::AskButton::kRest) < 0.5f, "under the pointer it says Ask in the bubble and nothing moves");
      r.png(out + "/island-keyboard-left.png", around(A->transportRow(), 0));
      r.away();
      r.frames(30);
    }
    // one place later from an island's end: over the gap, to the next island
    A->moveControl("+transport.loudness", 1);
    r.frames(20);
    check(isle("transport.loudness") == 2 && left("transport.loudness") < left("transport.performance"), "one place later from the centre's end: the loudness is the right island's first part");
    A->moveControl("+transport.loudness", -1);
    r.frames(20);
    check(isle("transport.loudness") == 1 && left("transport.loudness") > left("transport.mixer"), "and one place earlier brings it back");
    // the Settings page's rows know the islands
    A->controlsPage();
    frame::ControlsApi& api = frame::controlsApi();
    int kb = -1, cap = -1, clock = -1;
    std::string kbBar;
    for (auto& row : api.rows()) {
      if (row.id == "transport.keyboard") { kb = row.island; kbBar = row.bar; }
      if (row.id == "transport.capture") cap = row.island;
      if (row.id == "transport.clock") clock = row.island;
    }
    check(kb == 0 && cap == 1 && clock == 1 && kbBar == "Transport bar: left", "Customise the buttons lists the bar as left, centre and right (" + kbBar + ")");
    api.island("transport.keyboard", 2);
    r.frames(20);
    check(isle("transport.keyboard") == 2 && left("transport.keyboard") > left("transport.performance"), "its Right button puts a part at the right island's end");
    // an island with nothing on it is not drawn
    A->setIsland("+transport.keyboard", 1);
    A->setIsland("+transport.loudness", 1);
    A->setIsland("transport.performance", 1);
    r.frames(20);
    check(B->isles().size() == 3, "an empty island is not there (" + std::to_string(B->isles().size()) + ")");
    api.resetAll();
    r.frames(30);
    check(prefs.isDefault("ui.order.transport") && isle("transport.keyboard") == 2 && isle("transport.loudness") == 1 && left("transport.keyboard") < left("transport.performance") && K->grows() && B->isles().size() == 4, "Bring all back: every part on its island again");
    check(view("transport.spectrum")->hidden(), "and the Spectrum is off the bar again");
    bothOnBar(true);
  }
  {  // Settings > Look > Customise the buttons: the transport bar island by island, with Left / Centre / Right
    ui::Window& w = r.app->ui();
    const size_t n0 = w.layers().size();
    frame::openSettingsTools(r.app->frame(), r.host, w, frame::ToolsTab::Controls, "transport bar");
    r.frames(30);
    check(w.layers().size() == n0 + 1, "the Customise page opens");
    if (w.layers().size() > n0) {
      ui::View* page = w.layers().back();
      r.png(out + "/customise-islands.png", page->winRect());
      w.closeLayer(page);
      r.frames(20);
    }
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
    check(now.size() == 4 && was.size() == 4 && now[3] == was[3] && now[0].right() > was[0].right() + 20 && now[1] == was[1], "its island grows with it and nothing else moves");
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
  {  // the buttons whose picture moves (live_icons.h, Ilja's picks of 25 Dec 2026): still, unless there is a reason
    ui::Window& W = r.app->ui();
    auto secs = [&](double s) { r.frames((int)std::lround(s * 60)); };
    auto shot = [&](const char* name, const ui::View* v, float more = 6) { r.png(out + "/move-" + name + ".png", around(v, more)); };
    r.away();
    secs(2);
    ui::ShelfButton* B = A->browserButton();
    shot("top-rest", A->bellButton()->parent()->parent());
    shot("bar-rest", A->transportRow(), 0);
    check(B->out() == 0, "Browser: the book stands in the shelf");
    r.app->frame().cmds.run("view.browser");
    secs(0.5);
    check(B->out() == 1, "Browser open: a book is out");
    shot("browser-open", B);
    r.app->frame().cmds.run("view.browser");
    secs(0.8);
    check(B->out() == 0, "Browser closed: it is back");
    // Snap
    ui::MagnetButton* G = A->magnetButton();
    A->snapHold(true);
    A->snapBeat(4.01, false);
    check(!G->running(), "Snap: taken in the hand is no snap");
    A->snapBeat(8.01, false);
    check(G->running(), "Snap: at the next line a piece jumps to the magnet");
    r.frames(7);
    shot("snap", G);
    secs(0.3);
    A->snapBeat(8.02, false);
    check(!G->running(), "Snap: over at once, and the same line is no new snap");
    A->snapHold(false);
    // Time Machine
    ui::HistoryButton* H = A->historyButton();
    check(H->left() == 0, "Time Machine: its hands stand");
    S->setTrackValue(0, "pan", 0.31, false);
    A->edited(false);
    check(H->left() > 0, "Time Machine: a change of the song turns them back");
    secs(0.4);
    shot("time-machine", H);
    secs(2);
    check(H->left() == 0, "Time Machine: once round, then they stand");
    r.rest(mid(H), 6);
    check(H->left() > 0, "Time Machine: also under the pointer");
    r.away();
    secs(2);
    A->undo();
    secs(2);
    // Messages
    ui::BellButton* K = A->bellButton();
    W.notify("A small confirmation", 1);
    check(!K->running(), "Messages: a confirmation does not ring");
    W.notify("Something to look at", 2);
    check(!K->running(), "Messages: a small warning does not either");
    W.notify("Something went wrong", 3);
    check(K->running(), "Messages: an error rings");
    secs(0.25);
    shot("bell", K);
    secs(2);
    check(!K->running(), "Messages: once");
    W.notify("The song file could not be saved: a test", ui::kMustSee);
    secs(9);
    check(!K->running() && r.frames(60) == 0, "Messages: between two rings nothing is drawn");
    A->nowAndThen(2e7, true);
    A->nowAndThen(2e7 + 5, true);
    check(K->running(), "Messages: what must not be missed rings again after a few seconds");
    secs(2.5);
    const auto& hist = r.app->frame().notices.history();
    check(hist.size() >= 3 && hist[0].kind == ui::kMustSee && hist[1].kind == 3 && hist[2].kind == 2, "Messages: all three are in the list");
    r.app->frame().cmds.run("view.notifications");
    A->nowAndThen(2e7 + 20, true);
    check(!K->running(), "Messages: the list was opened: it stops");
    closeMenus();
    while (!W.layers().empty()) W.closeLayer(W.layers().back());
    secs(0.5);
    // the keyboard window
    ui::KeysButton* P = A->pianoButton();
    const std::string tid = S->tracks[0].id;
    check(P->shown() == 0, "Keyboard: no key is down");
    for (int n : {60, 64, 66}) A->onPlayed(tid, n, 0.8f, true, 0);
    check(P->shown() == (ui::KeysButton::keyOf(60) | ui::KeysButton::keyOf(64) | ui::KeysButton::keyOf(66)), "Keyboard: the keys of the held notes are down");
    r.frames(4);
    shot("keys", P);
    secs(1);
    check(P->shown() != 0, "Keyboard: as long as they are held");
    for (int n : {60, 64, 66}) A->onPlayed(tid, n, 0, false, 0);
    secs(0.3);
    check(P->shown() == 0, "Keyboard: let go, they are up");
    // the clock and the automation line
    song::Pt a, z;
    a.b = 0; a.v = 0.1; z.b = 8; z.v = 0.9;
    const std::string pid = "t:" + tid + ":pan";
    S->showLane(0, "p:" + pid, true);
    S->setPoints(0, "p:" + pid, "", {a, z}, false, "a line");
    A->selTrack = 0;
    A->edited(false);
    ui::CurveButton* U = A->curveButton();
    ui::ArrClock* T = static_cast<ui::ArrClock*>(view("transport.clock"));
    const auto rest = U->line();
    check(T->orbit() == 0, "Clock: T+ while the song stands");
    shot("clock-rest", T, 2);
    A->play(0);
    for (int i = 1; i <= 5; ++i) { r.frames(7); shot(("clock-" + std::to_string(i)).c_str(), T, 2); }
    check(T->orbit() == 1, "Clock: the moon while it plays");
    secs(2.4);
    const double v = song::ptsAt(S->pauto[pid], A->beatNow(), 0);
    check(U->line() != rest && std::fabs(U->line().back() - v) < 0.08 && !U->writing(), "Automation: the line is what plays (" + std::to_string(U->line().back()) + ", the song has " + std::to_string(v) + ")");
    shot("auto-reads", U);
    shot("bar-playing", A->transportRow(), 0);
    A->setAutoRec(ui::ArrangeScreen::AutoRec::Touch);
    A->touchParam(0, "vol", 0.4, 0);
    for (int i = 0; i < 30; ++i) { A->touchParam(0, "vol", 0.4 + 0.5 * std::sin(i * 0.2), 1); r.frames(3); }
    check(U->writing(), "Automation: a control is written down: a red pen");
    shot("auto-writes", U->parent());
    A->touchParam(0, "vol", 0.4, 2);
    secs(0.3);
    check(!U->writing(), "Automation: let go, the pen is a dot again");
    shot("auto-armed", U->parent());
    A->stop();
    secs(1.2);
    A->setAutoRec(ui::ArrangeScreen::AutoRec::Off);
    check(T->orbit() == 0, "Clock: T+ again");
    // the metronome under the pointer
    ui::MetroButton* N = A->metronomeButton();
    const float still = N->arm();
    r.rest(mid(N), 1);
    float lo = 90, hi = -90;
    for (int i = 0; i < 80; ++i) { r.frames(1); lo = std::min(lo, N->arm()); hi = std::max(hi, N->arm()); }
    check(hi - lo > 45 && N->arm() == still, "Metronome: under the pointer it swings over and back once");
    r.away();
    // now and then
    ui::AskButton* X = A->askButton();
    ui::SettingsMark* Q = A->settingsMark();
    double clock = 3e7;  // later than anything the app itself has waited for
    int looks = 0, waves = 0;
    for (const double end = clock + 300; clock < end;) {
      clock += A->nowAndThen(clock, true);
      r.frames(1);
      looks += X->stirs();
      waves += Q->waves();
      secs(4);
      if (X->stirs() || Q->waves()) check(false, "now and then: it ends");
    }
    check(looks >= 13 && looks <= 22 && waves >= 6 && waves <= 12, "in five minutes the axolotl moves " + std::to_string(looks) + " times and the logo's wave " + std::to_string(waves));
    X->stir();
    for (int i = 0; i < 6; ++i) { r.frames(24); shot(("axolotl-" + std::to_string(i)).c_str(), X, 2); }
    secs(3);
    Q->stir();
    secs(1.1);
    shot("logo-soft", Q, 3);
    secs(3);
    check(!Q->waves(), "Settings: the soft wave is over");
    r.rest(mid(Q), 60);
    check(Q->waves(), "Settings: under the pointer the wave runs");
    shot("logo-hover", Q, 3);
    r.away();
    secs(1);
    check(!Q->waves(), "Settings: the pointer gone, it stands");
    check(r.frames(120) == 0, "nothing moves: not one frame in two seconds");
    // Low latency
    ui::BoltButton* Z = A->boltButton();
    shot("bolt-off", Z);
    r.host.later = -1;
    A->setLatency(2);
    check(Z->running() && r.host.later > 2 && r.host.later < 4, "Low latency: on, streaks pass the bolt, and the next ones wait on the platform's timer");
    r.frames(20);
    shot("bolt-on", Z);
    secs(2);
    check(!Z->running(), "Low latency: a short pass, then it stands");
    int passes = 0;
    looks = 0;
    for (const double end = clock + 60; clock < end;) { clock += A->nowAndThen(clock, true); r.frames(1); passes += Z->running(); looks += X->stirs(); secs(1.5); }
    check(passes > 10 && looks == 0, "Low latency: the bolt moves, the decoration does not");
    A->setLatency(0);
    secs(1);
    // Fewer animations: the states show, nothing moves
    ui::Tween::instant = true;
    A->onPlayed(tid, 62, 0.8f, true, 0);
    check(P->shown() == ui::KeysButton::keyOf(62), "Fewer animations: the key is down");
    A->onPlayed(tid, 62, 0, false, 0);
    check(P->shown() == 0, "Fewer animations: and up at once");
    K->ring();
    H->turn();
    X->stir();
    Q->stir();
    check(!K->running() && H->left() == 0 && !X->stirs() && !Q->waves(), "Fewer animations: nothing moves");
    ui::Tween::instant = false;
    // Archive
    auto* E = static_cast<ui::BoxButton*>(view("top.archive"));
    if (E) {
      r.rest(mid(E), 20);
      shot("archive", E);
      r.away();
      secs(1);
      check(!E->running(), "Archive: the lid is down again");
    }
  }
  {  // the cartouche in the open song's tab (Ilja, 25 Dec 2026)
    A->setTabs({{"Night drive", false}, {"The big drop", true}, {"Sketch 12", false}}, 1);
    r.frames(6);
    const SkRect s = A->tabSignBox();
    const double t = A->tabSignTurned();
    check(!s.isEmpty(), "the open song's tab has a cartouche");
    const SkRect part = SkRect::MakeXYWH(0, s.top() - 14, 640, 40);
    r.png(out + "/tab-still.png", part);
    r.frames(30);
    check(A->tabSignTurned() == t, "stopped: it stands");
    A->play(0);
    r.frames(60);
    check(A->tabSignTurned() > t + 0.4 && A->tabSignBox() == s, "the song plays: it turns, and no tab moves");
    r.png(out + "/tab-playing.png", part);
    ui::Tween::instant = true;
    r.frames(4);
    const double u = A->tabSignTurned();
    r.frames(30);
    check(A->tabSignTurned() == u, "Fewer animations: it stands while the song plays");
    ui::Tween::instant = false;
    A->stop();
    r.frames(30);
    const double e = A->tabSignTurned();
    r.frames(30);
    check(A->tabSignTurned() == e, "stopped again: it stands");
  }
  {  // the loop button while the song plays (Ilja, 25 Dec 2026): its face fills with the pass, its arrow runs round
    ui::LoopButton* K = A->loopSign();
    auto* S = A->song();
    const bool was = S->loopOn;
    const double wasA = S->loopA, wasB = S->loopB, bar = S->barBeats(0);
    S->loopA = 0;
    S->loopB = 2 * bar;
    S->loopOn = true;
    A->hRestoreLoop();
    A->loopButton()->setOn(true);
    const SkRect part = around(K->parent(), 8);
    check(K->filled() == 0 && K->turned() == 0, "stopped: the loop button is at rest");
    r.png(out + "/loop-on.png", part);
    A->play(0);
    float last = 0, most = 0, turnLast = 0;
    int back = 0, turns = 0, frames = 0;
    bool seam = true;
    for (int i = 0; i < 400 && back < 2; ++i) {
      r.frames(1);
      ++frames;
      const float f = K->filled(), t = K->turned();
      if (f < last - 4) { ++back; seam = seam && (t < 0.12f || t > 0.88f); }
      if (t < turnLast - 0.5f) ++turns;
      last = f; turnLast = t;
      most = std::max(most, f);
      if (i == 40 || i == 70 || i == 85 || i == 110 || i == 140) r.png(out + "/loop-playing-" + std::to_string(i) + ".png", part);
    }
    check(most > K->winRect().width() * 0.9f && back == 2, "while the song loops the face fills from the left and starts again (" + std::to_string((int)most) + " points, " + std::to_string(frames) + " frames)");
    check(turns >= 3 && turns <= 5 && seam, "the arrow goes round once a bar and is back when the song jumps (" + std::to_string(turns) + " turns in two passes of two bars)");
    ui::Tween::instant = true;
    r.frames(20);
    check(K->turned() == 0 && K->filled() > 0, "Fewer animations: the arrow stands, the face still shows the place");
    ui::Tween::instant = false;
    A->stop();
    r.frames(30);
    check(K->filled() == 0 && K->turned() == 0, "stopped: at rest again");
    S->loopA = wasA; S->loopB = wasB; S->loopOn = was;
    A->hRestoreLoop();
    A->loopButton()->setOn(was);
    r.frames(4);
  }
  {  // the transport's buttons (Ilja, 25 Dec 2026): on or off, a button has one size, and no neighbour lights up with it
    ui::View* G = view("transport.play")->parent();
    const SkRect g = around(G, 4);
    auto grab = [&] {
      r.away();
      r.frames(30);
      SkPixmap m;
      r.surf->peekPixels(&m);
      const SkIRect q = SkRect::MakeLTRB(g.left() * kScale, g.top() * kScale, g.right() * kScale, g.bottom() * kScale).round();
      std::vector<uint32_t> o;
      for (int y = q.top(); y < q.bottom(); ++y) for (int x = q.left(); x < q.right(); ++x) o.push_back(*m.addr32(x, y));
      return std::pair{q, o};
    };
    for (const char* id : {"transport.loop", "transport.play", "transport.record"}) {
      auto* b = static_cast<ui::WebButton*>(view(id));
      const auto real = b->onFn;
      auto look = [&](bool on) { b->onFn = [on] { return on; }; G->invalidate(); return grab(); };
      const auto [q, off] = look(false);
      const auto on = look(true).second;
      r.png(out + "/on-" + std::string(id).substr(10) + ".png", g);
      SkIRect d = SkIRect::MakeEmpty();
      const int w = q.width();
      // a redraw that ends inside a neighbour's rounded corner can shift that corner's soft pixels by a few steps: not seen, not counted
      auto differs = [](uint32_t p, uint32_t q) { for (int k = 0; k < 24; k += 8) if (std::abs(int(p >> k & 255) - int(q >> k & 255)) > 8) return true; return false; };
      for (int i = 0; i < (int)off.size(); ++i) if (differs(off[i], on[i])) d.join(SkIRect::MakeXYWH(q.left() + i % w, q.top() + i / w, 1, 1));
      const SkRect c = b->winRect(), got = SkRect::MakeLTRB(d.left() / kScale, d.top() / kScale, d.right() / kScale, d.bottom() / kScale);
      if (std::string(id) == "transport.record") check(std::fabs(got.right() - G->winRect().right()) < 0.51f, "Record's face goes to the end of its group");
      check(!d.isEmpty() && got.left() >= c.left() - 0.01f && got.right() <= std::min(c.right() + 1, G->winRect().right()) + 0.01f && got.top() >= G->winRect().top() - 0.01f && got.bottom() <= G->winRect().bottom() + 0.01f,
            std::string("on, it changes nothing outside its own place: ") + id + " (" + std::to_string(got.left() - c.left()) + " to " + std::to_string(got.right() - c.right()) + ")");
      b->onFn = real;
      G->invalidate();
      r.frames(30);
    }
    // what runs is a solid block, the loop a soft tint; it fades, and the strips under Play and Record show something real
    auto pix = [&](ui::View* v, float dx, float dy) {
      SkPixmap m;
      r.surf->peekPixels(&m);
      const SkRect b = v->winRect();
      return m.getColor(int((dx < 0 ? b.right() + dx : b.left() + dx) * kScale), int((dy < 0 ? b.bottom() + dy : b.top() + dy) * kScale));
    };
    auto lum = [](SkColor c) { return 0.299f * SkColorGetR(c) + 0.587f * SkColorGetG(c) + 0.114f * SkColorGetB(c); };
    auto* P = A->playStop();
    auto* R = A->recordLit();
    auto* L = A->loopSign();
    auto* S = A->song();
    const bool was = S->loopOn;
    S->loopOn = true;
    A->hRestoreLoop();
    A->loopButton()->setOn(true);
    r.away();
    r.frames(30);
    const SkColor soft = pix(L, 4, 4), full = ui::loopCol();
    check(L->lit() == 1 && lum(soft) < lum(full) * 0.62f && SkColorGetR(soft) > SkColorGetB(soft) + 15, "the loop, on: a soft tint of its yellow");
    const SkColor rest = pix(P, 4, 4);
    A->play(0);
    r.frames(3);
    const SkColor mid1 = pix(P, 4, 4);
    r.frames(20);
    const SkColor on = pix(P, 4, 4);
    check(P->lit() == 1 && SkColorGetG(on) > 190, "Play, on: a solid green block");
    check(SkColorGetG(mid1) > SkColorGetG(rest) + 5 && SkColorGetG(mid1) < SkColorGetG(on) - 5, "it fades in (" + std::to_string(SkColorGetG(rest)) + ", " + std::to_string(SkColorGetG(mid1)) + ", " + std::to_string(SkColorGetG(on)) + ")");
    std::set<int> seen;
    bool right = true;
    for (int i = 0; i < 160; ++i) {
      r.frames(1);
      const int want = (int)std::floor(std::fmod(A->beatNow(), S->barBeats(0)) + 1e-6) + 1;
      seen.insert(P->beat());
      right = right && (P->beat() == want || P->beat() == want - 1 || want == 1);  // 30 looks a second
      if (P->beat() == 3 && seen.size() == 3) {
        const SkColor lit = pix(P, 5, -1.5f), wait = pix(P, -7, -1.5f);
        check(lum(lit) < lum(wait) - 30 && lum(wait) < lum(on) - 10, "the third beat: the first blocks are dark, the last one waits");
        r.png(out + "/transport-beat-3.png", g);
        seen.insert(100);
      }
    }
    check(right && seen.count(1) && seen.count(2) && seen.count(3) && seen.count(4) && P->beats() == 4, "Play has a block for each beat of the bar");
    // Record, with a sound that comes in
    R->onFn = [] { return true; };
    A->recLevels({{S->tracks[0].id, 0.35f}, {S->tracks[1].id, 0.6f}});
    r.frames(20);
    check(R->level() == 0.6f, "Record shows the loudest track that records");
    check(SkColorGetR(pix(R, 5, 4)) > 200 && lum(pix(R, 5, -1.5f)) < lum(pix(R, -8, -1.5f)) - 20, "a solid red block, its strip dark as far as the level");
    r.png(out + "/transport-all-on.png", g);
    r.png(out + "/transport-all-on-bar.png", A->transportRow()->winRect());
    A->recLevels({});
    check(R->level() == 0, "nothing records: no level");
    R->onFn = [A] { return A->cmdOn && A->cmdOn("transport.record"); };
    A->stop();
    r.frames(30);
    check(P->lit() == 0 && P->beats() == 0 && pix(P, 4, 4) == rest, "stopped: at rest again");
    S->loopOn = was;
    A->hRestoreLoop();
    A->loopButton()->setOn(was);
    r.frames(20);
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
    check(A->autoRec != ui::ArrangeScreen::AutoRec::Off && !mode->hidden() && arm->parent()->winRect().width() > w0 + 30, "armed: how it writes shows beside it");
    r.away();
    r.png(out + "/auto-armed.png", around(arm->parent(), 6));
    r.press(mid(arm));
    r.frames(10);
    check(A->autoRec == ui::ArrangeScreen::AutoRec::Off && mode->hidden() && std::fabs(arm->parent()->winRect().width() - w0) < 0.5f, "off again: the one button");
  }
  {  // the Mixer's key stands up under the pointer
    r.rest(mid(M), 40);
    r.png(out + "/mixer-hover.png", around(M, 12));
    r.away();
    r.frames(30);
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
    for (const char* id : {"transport.spectrum", "transport.latency"}) check(!inBar(id), std::string("not on the bar: ") + id);
    check(inBar("transport.capture"), "Capture is on the bar");
    r.rest(mid(G), 4);
    check(!H->isOpen(), "the pointer passing over the grip does not bring it");
    r.rest(mid(G), 40);
    check(H->isOpen() && !H->hidden(), "resting on the grip brings it");
    const SkRect tray = H->tray()->winRect(), row = A->transportRow()->winRect();
    check(tray.bottom() <= row.top() + 0.5f && tray.bottom() >= row.top() - 8 && std::fabs(tray.centerX() - 960) < 2, "it stands over the bar, in the middle");
    r.png(out + "/second-row.png", SkRect::MakeLTRB(row.left(), tray.top() - 10, row.right(), row.bottom()));
    r.rest(mid(view("transport.spectrum")), 40);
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
    // bigger to rest on, fainter to look at; and a setting takes it away
    check(G->winRect().width() >= 100 && G->winRect().height() <= 12, "the tab is a wide, low place to rest on");
    r.png(out + "/more-tab-rest.png", SkRect::MakeLTRB(G->winRect().left() - 60, row.top() - 6, G->winRect().right() + 60, row.top() + 16));
    r.app->frame().prefs.set("look.barMoreTab", frame::Json(false));
    r.frames(10);
    check(G->hidden() && inBar("transport.spectrum") && inBar("transport.latency"), "the setting off: the two switches are on the bar and the tab is gone");
    r.rest({row.centerX(), row.top() + 3}, 40);
    check(!H->isOpen(), "and the row does not come");
    r.away();
    r.app->frame().prefs.set("look.barMoreTab", frame::Json(true));
    r.frames(10);
    check(!G->hidden() && !inBar("transport.spectrum"), "on again: they are in the row and the tab is back");
  }
  {  // the Map's tab and edge (Ilja's picks MT1 and MR1, 24 Dec 2026)
    ui::MapHandle* K = A->mapHandle();
    auto* M = A->mapPanel();
    const bool was = A->mapShown();
    if (!was) { A->showMap(true); r.frames(20); }
    auto ev = [&](PointerEvent::Kind kind, SkPoint at, int clicks = 1) {
      PointerEvent e;
      e.x = at.x(); e.y = at.y(); e.button = 0; e.clicks = clicks; e.kind = kind;
      r.app->pointer(e);
    };
    auto barRow = [&] { return A->transportRow()->winRect(); };
    const SkRect m = M->winRect(), k = K->winRect();
    auto shot = [&](const char* name, SkRect at) { r.png(out + "/" + name + ".png", SkRect::MakeLTRB(at.left() - 140, at.top() - 44, at.right() + 140, std::min(900.f, at.bottom() + 44))); };
    check(!K->hidden() && K->open && !K->inBar && std::fabs(k.top() - barRow().bottom()) <= 1 && k.bottom() > m.top() + 8 && std::fabs(k.centerX() - m.centerX()) < 2,
          "the Map's tab grows out of the bar's edge onto the Map");
    check(k.width() == ui::MapHandle::kW && k.height() == ui::MapHandle::kTall && k.height() >= 14, "it is the taller tab (" + std::to_string((int)k.width()) + " x " + std::to_string((int)k.height()) + ")");
    r.away();
    r.frames(30);
    shot("map-handle-shown", k);
    check(K->strength() == ui::MapHandle::kRest, "faint while the pointer is elsewhere");
    r.rest({k.right() + 15, k.centerY()}, 30);
    check(K->strength() == 1 && !K->nodding(), "clear when the pointer comes near it");
    shot("map-handle-near", k);
    r.rest(mid(K), 20);
    check(K->strength() == 1, "clear under the pointer");
    shot("map-handle-hover", k);
    r.away();
    r.frames(30);
    check(K->strength() == ui::MapHandle::kRest, "and faint again");
    for (auto* row : M->chipRows())
      for (auto& chip : row->children()) check(!SkRect::Intersects(chip->winRect(), k), "the tab does not lie over a switch of the Map: " + chip->describe());
    // the tab only clicks: dragging it changes nothing
    const float h0 = M->panelHeight;
    ev(PointerEvent::Move, mid(K));
    ev(PointerEvent::Down, mid(K));
    ev(PointerEvent::Move, {k.centerX(), k.centerY() - 30});
    r.frames(4);
    ev(PointerEvent::Up, {k.centerX(), k.centerY() - 30});
    r.frames(10);
    check(A->mapShown() && M->panelHeight == h0, "a drag on the tab neither sizes nor hides the Map");
    // the Map's whole edge sizes it: far from the tab too
    for (float x : {m.left() + 60, k.left() - 40, m.right() - 60}) {
      r.rest({x, m.top() + 2}, 4);
      check(M->edgeLit(), "the Map's edge lights up under the pointer at x " + std::to_string((int)x));
    }
    shot("map-edge-lit", k);
    r.rest({k.centerX(), m.top() + 2}, 4);
    check(!M->edgeLit(), "not through the tab");
    const SkPoint g{m.left() + 200, m.top() + 2};
    ev(PointerEvent::Move, g);
    ev(PointerEvent::Down, g);
    ev(PointerEvent::Move, {g.x(), g.y() - 40});
    r.frames(6);
    check(std::fabs(M->panelHeight - (h0 + 40)) < 1 && M->edgeLit(), "a drag on the edge makes it taller (" + std::to_string((int)M->panelHeight) + ")");
    check(std::fabs(K->winRect().top() - barRow().bottom()) <= 1, "and the tab goes with the bar");
    ev(PointerEvent::Up, {g.x(), g.y() - 40});
    r.frames(6);
    check(r.app->frame().prefs.number("layout.mapHeight") == M->panelHeight, "the height is kept");
    {
      const SkPoint g2{g.x(), M->winRect().top() + 2};
      ev(PointerEvent::Move, g2);
      ev(PointerEvent::Down, g2, 2);
      ev(PointerEvent::Up, g2, 2);
      r.frames(6);
      check(M->panelHeight == ui::ArrMapPanel::kNormalH, "a double-click on the edge: the normal height");
    }
    {  // dragged far past its smallest height and let go: it hides, and comes back as tall as it was
      const float h1 = M->panelHeight;
      const SkPoint g3{g.x(), M->winRect().top() + 2};
      ev(PointerEvent::Move, g3);
      ev(PointerEvent::Down, g3);
      ev(PointerEvent::Move, {g3.x(), g3.y() + (h1 - ui::ArrMapPanel::kMinH) + 10});
      r.frames(4);
      check(M->panelHeight == ui::ArrMapPanel::kMinH && !M->hidesOnUp() && A->mapShown(), "dragged to its smallest height it stays");
      ev(PointerEvent::Move, {g3.x(), 899});
      r.frames(4);
      check(M->hidesOnUp(), "far past it the edge says: let go hides the Map");
      shot("map-edge-let-go", K->winRect());
      ev(PointerEvent::Up, {g3.x(), 899});
      r.frames(20);
      check(!A->mapShown() && !r.app->frame().prefs.flag("layout.map"), "let go there: the Map is hidden");
      r.away();
      A->showMap(true);
      r.frames(20);
      check(A->mapShown() && M->panelHeight == h1, "shown again it is as tall as before the drag");
    }
    r.press(mid(K));
    r.frames(20);
    check(!A->mapShown() && !K->open, "a click on the tab hides the Map");
    const SkRect k2 = K->winRect();
    check(!K->hidden() && K->inBar && k2.bottom() <= 900 + 0.5f && k2.bottom() >= 900 - 2 && std::fabs(k2.centerX() - k.centerX()) < 1 && std::fabs(k2.bottom() - barRow().bottom()) <= 1,
          "hidden, the tab stands in the bar's free edge, at the same place along the bar");
    r.away();
    shot("map-handle-hidden", k2);
    // easy to click (Ilja, 24 Dec 2026): beside the tab the edge brings nothing up, so nothing moves under a click
    const float edgeY = k2.bottom() - 2;
    r.rest({k2.right() + 20, edgeY}, 60);
    check(!A->mapUp(), "resting beside the tab does not bring the Map up");
    r.rest({k2.left() - 20, edgeY}, 60);
    check(!A->mapUp(), "on its other side neither");
    r.rest({k2.right() + 300, edgeY}, 60);
    check(A->mapUp() && !A->mapShown(), "further along the edge it comes up as before");
    {
      const SkRect k3 = K->winRect();
      check(!K->hidden() && K->keeps && k3 == k2, "while it is up the tab has not moved");
      check(r.app->ui().viewAt(mid(K)) == K, "and it lies over the Map");
      shot("map-handle-keep", SkRect::MakeLTRB(k3.left(), k3.top() - 80, k3.right(), k3.bottom()));
      r.rest(mid(K), 40);
      check(A->mapUp(), "the pointer on the tab keeps it up");
      ev(PointerEvent::Down, mid(K));
      ev(PointerEvent::Up, mid(K));
      check(A->mapShown() && !A->mapUp(), "a click on it keeps the Map, at once and without a slide");
      r.frames(20);
      check(A->mapShown() && K->open && !K->keeps && r.app->frame().prefs.flag("layout.map"), "and it stays");
      check(std::fabs(K->winRect().top() - barRow().bottom()) <= 1 && !K->inBar, "the tab hangs from the bar again");
    }
    r.press(mid(K));
    r.frames(20);
    r.away();
    r.frames(20);
    check(!A->mapShown() && !A->mapUp(), "hidden again");
    {  // out of hiding it slides in: a sixth of a second, then it stands in its place
      const SkRect k4 = K->winRect();
      ev(PointerEvent::Move, mid(K));
      ev(PointerEvent::Down, mid(K));
      ev(PointerEvent::Up, mid(K));
      check(A->mapShown() && A->mapSliding() && !A->mapUp(), "a click on the tab of the hidden Map: it is on, and on its way in");
      const float bar0 = barRow().top();
      fs::create_directories(out + "/map-slide");
      std::vector<float> tops;
      bool onBar = true;
      for (int i = 0; i < 14; ++i) {
        r.frames(1);
        tops.push_back(K->winRect().top());
        onBar = onBar && std::fabs(K->winRect().top() - barRow().bottom()) <= 1;
        char name[40];
        std::snprintf(name, sizeof name, "/map-slide/%02d.png", i);
        r.png(out + name, SkRect::MakeLTRB(k4.centerX() - 300, 900 - 50 - 130, k4.centerX() + 300, 900));
      }
      bool rises = true;
      int moved = 0;
      for (size_t i = 1; i < tops.size(); ++i) { rises = rises && tops[i] <= tops[i - 1] + 0.5f; moved += tops[i] < tops[i - 1] - 0.5f; }
      check(rises && moved >= 4 && onBar, "it slides in, the tab riding on the bar's edge (" + std::to_string(moved) + " steps)");
      r.frames(10);
      const SkRect m3 = M->winRect();
      check(A->mapShown() && !A->mapSliding() && m3.height() > 50 && K->open && std::fabs(K->winRect().top() - m3.top()) <= 1, "then it stands in its place");
      check(std::fabs(barRow().top() - bar0) < 0.5f || barRow().bottom() <= m3.top() + 0.5f, "and the bar stands clear of it");
      r.away();
      r.frames(30);
      check(r.frames(60) <= 2, "and nothing moves any more");
    }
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
  {  // the Spectrum's button in the corner of the Map's spectrum
    const bool was = A->mapShown();
    if (!was) { A->showMap(true); r.frames(20); }
    ui::MapCorner* C = A->mapPanel()->specButton();
    const SkRect m = A->mapPanel()->pane('F')->winRect(), c = C->winRect();
    check(!C->hidden() && c.left() - m.left() < 24 && m.bottom() - c.bottom() < 12 && c.width() >= 24 && c.height() >= 18, "the Spectrum's button stands in the lower left corner of the Map's spectrum");
    const SkRect part = SkRect::MakeLTRB(m.left(), m.top(), m.left() + 260, m.bottom());
    r.away();
    r.png(out + "/map-corner-rest.png", part);
    r.rest({m.left() + 60, m.top() + 30}, 20);
    r.png(out + "/map-corner-map.png", part);
    r.rest(mid(C), 20);
    r.png(out + "/map-corner-hover.png", part);
    check(r.app->ui().viewAt({c.left() - 3, c.bottom() + 3}) == C, "a press a little beside it still takes it");
    r.press(mid(C));
    r.frames(20);
    check(A->analysers.isOpen(), "a click on it opens the spectrum");
    const SkRect open = A->analysers.view("main") ? A->analysers.view("main")->winRect().makeOutset(16, 34) : SkRect::MakeEmpty();
    r.away();
    r.png(out + "/map-corner-on.png", part);
    r.press(mid(C));
    r.frames(20);
    check(!A->analysers.isOpen(), "a second click closes it");
    r.away();
    r.png(out + "/spectrum-gone.png", open);
    auto look = [&] {  // the colours in that rectangle
      std::vector<SkColor> o;
      SkPixmap m;
      if (r.surf->peekPixels(&m))
        for (int y = int(open.top() * kScale); y < int(open.bottom() * kScale); ++y) for (int x = int(open.left() * kScale); x < int(open.right() * kScale); ++x) if (x >= 0 && y >= 0 && x < m.width() && y < m.height()) o.push_back(m.getColor(x, y));
      return o;
    };
    const std::vector<SkColor> left = look();
    r.app->ui().invalidateAll();
    r.frames(10);
    const std::vector<SkColor> fresh = look();
    // a hairline or an icon's curve that the edge of the repainted part runs through can differ a little there (the title above the
    // window ends inside the row of floating buttons); a rest of the window is hundreds
    int off = left.size() == fresh.size() && !left.empty() ? 0 : 99999;
    for (size_t i = 0; off < 99999 && i < left.size(); ++i)
      off += std::max(std::abs((int)SkColorGetR(left[i]) - (int)SkColorGetR(fresh[i])), std::abs((int)SkColorGetB(left[i]) - (int)SkColorGetB(fresh[i]))) > 6;
    if (off > 60) r.png(out + "/spectrum-gone-fresh.png", open);
    check(off <= 60, "and nothing of it is left on the screen (" + std::to_string(off) + " pixels)");
    r.press(mid(C), 1);
    r.frames(20);
    bool found = false;
    for (const std::string& t : menuLabels()) found = found || t == "Spectrum over everything";
    check(found, "its right-click opens the Map's menu");
    closeMenus();
    if (!was) { A->showMap(false); r.frames(20); }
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
    if (B->floats() && inBar("transport.locatorLeft")) floats(std::to_string(w) + " wide");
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
  {  // one bar, in narrow windows: the two switches are the first to go to the second row
    auto& prefs = r.app->frame().prefs;
    prefs.set("look.barIslands", frame::Json(false));
    prefs.set("look.barMoreTab", frame::Json(false));
    r.frames(30);
    check(B->isles().size() == 1 && inBar("transport.spectrum") && inBar("transport.spectrum") && inBar("transport.latency") && A->shelfGrip()->hidden(), "the standard again: one bar with the two switches on it");
    check(view("transport.spectrum")->winRect().left() >= view("transport.keyboard")->winRect().right() && view("transport.latency")->winRect().right() <= view("transport.performance")->winRect().left() + 0.5f, "at their place, between the keyboard and the CPU text");
    bool went = false;
    for (int w : {1600, 1440, 1360, 1280, 1100, 960, 820}) {
      r.size(w, 900);
      r.frames(30);
      barParts((float)w);
      if (!inBar("transport.spectrum")) {
        if (!went) {
          check(inBar("transport.performance") || w < 1100, "a window of " + std::to_string(w) + ": they go first, before the CPU text");
          r.rest(mid(A->shelfGrip()), 40);
          check(!A->shelfGrip()->hidden() && A->shelf()->isOpen() && A->shelf()->tray()->winRect().contains(view("transport.spectrum")->winRect()), "there the row has its tab and holds them");
          r.png(out + "/full-second-row-" + std::to_string(w) + ".png", SkRect::MakeLTRB(0, A->shelf()->tray()->winRect().top() - 10, (float)w, A->transportRow()->winRect().bottom()));
          r.away();
          r.frames(40);
        }
        went = true;
      }
      bar("full-bar-" + std::to_string(w));
    }
    check(went, "a narrow window sends them to the second row");
    r.size(1920, 900);
    r.frames(30);
    barParts(1920);
    check(B->folded() == 0 && inBar("transport.spectrum") && A->shelfGrip()->hidden() && view("transport.spectrum")->winRect().left() >= view("transport.keyboard")->winRect().right(), "wide again: they are back at their place and the tab is gone");
  }
  bothOnBar(false);  // as built
  floats("the standard, 1920 wide");
  for (int w : {1440, 1280, 1100}) {
    r.size(w, 900);
    r.frames(30);
    barParts((float)w);
    if (B->floats() && inBar("transport.locatorLeft")) floats("the standard, " + std::to_string(w) + " wide");
    bar("standard-" + std::to_string(w));
  }
  r.size(1920, 900);
  r.frames(30);
  A->stop();
  r.frames(300);
  const int idle = r.frames(120);
  check(idle <= 10, "stopped: " + std::to_string(idle) + " frames drawn in two seconds");
  if (!fn::liveParts) {
    // The live parts are put away (Ilja, 25 Dec 2026; core/live_parts.h): the Arrange / Clips / Live switch, the Clips and
    // Live views. The loop dock is gone. No way leads into them, and a song keeps what it has in them.
    using Mode = ui::ArrangeScreen::Mode;
    A->home();
    r.frames(20);
    r.away();
    std::vector<std::string> seen;  // what every visible button of the window says of itself
    std::function<void(const ui::View*)> walk = [&](const ui::View* v) {
      if (v->hidden()) return;
      if (v != A->liveButton()) seen.push_back(v->describe());  // the new Live's own button, beside Low latency
      for (auto& k : v->children()) walk(k.get());
    };
    walk(r.app->ui().root());
    int sw = 0, dk = 0;
    for (const std::string& t : seen) { sw += t == "Arrange" || t == "Clips" || t == "Live"; dk += t.rfind("Loop dock", 0) == 0; }
    check(seen.size() > 40 && sw == 0, "put away: no Arrange / Clips / Live switch over the ruler (" + std::to_string(sw) + ")");
    check(dk == 0, "put away: no loop dock button beside the Browser");
    for (const char* id : {"view.arrange", "view.clips", "view.live", "view.dock"}) check(!A->findControl(id), std::string("put away: not a button of the bars: ") + id);
    bool rows = false, rulerRow = false;
    for (const frame::ControlRow& k : frame::controlsApi().rows()) {
      rows = rows || k.id.rfind("view.", 0) == 0 && (k.id == "view.arrange" || k.id == "view.clips" || k.id == "view.live" || k.id == "view.dock");
      rulerRow = rulerRow || k.bar == "Over the time ruler";
    }
    check(!rows && !rulerRow, "put away: Customise the buttons does not offer them");
    const SkRect smp = view("top.samples")->winRect();
    r.png(out + "/top-row-without-dock.png", SkRect::MakeLTRB(0, 0, smp.right() + 260, 60));
    r.png(out + "/ruler-without-switch.png", SkRect::MakeLTRB(0, A->ruler()->winRect().top() - 6, 520, A->ruler()->winRect().bottom() + 90));

    frame::Registry& Rg = r.app->frame().cmds;
    for (const char* id : {"view.clips", "view.live", "ses.panel", "ses.record", "ses.fromSections", "ses.capture", "ses.layOut"})
      check(!Rg.find(id), std::string("put away: no command ") + id);
    check(Rg.find("view.arrangement") && Rg.find("ses.back") && Rg.find("ses.stopAll"), "the ways back to the arrangement stay");
    for (const frame::Match& m : Rg.search("clips view")) check(m.cmd->id != "view.clips", "put away: the palette does not find the Clips view");
    bool inMenu = false;
    std::function<void(const std::vector<MenuItem>&)> menu = [&](const std::vector<MenuItem>& items) {
      for (const MenuItem& it : items) {
        inMenu = inMenu || it.title == "Clips View" || it.title == "Live View" || it.title == "Clip Launcher" || it.title == "Clip Launcher…";
        menu(it.sub);
      }
    };
    for (const Menu& m : AppCore::menus()) menu(m.items);
    check(!inMenu, "put away: the menu bar has no Clips View, Live View or Clip Launcher");
    check(!frame::findSetting("look.stageLive") && !frame::findSetting("arrange.gridDock") && frame::findSetting("arrange.gridAfter"), "put away: Settings has no row for the Live view or the loop dock");

    // Tab, a call, a saved screen: the arrangement stays
    r.app->key({true, false, Key::Tab, 0});
    r.frames(5);
    check(A->mode() == Mode::Arrangement, "put away: Tab does not open the Clips view");
    A->setMode(Mode::Clips);
    check(A->mode() == Mode::Arrangement && A->clipsView()->hidden(), "put away: nothing switches to the Clips view");
    A->setMode(Mode::Live);
    check(A->mode() == Mode::Arrangement && A->live()->hidden() && !S->liveOn, "put away: nothing switches to the Live view");
    auto line = [&] { return A->timeline()->winRect().left() + A->timeline()->xOf(0); };  // the song start
    const float x0 = line();
    auto left = [&](const char* what, const char* name) {  // scrolled to the left of bar 1 there is empty space
      ScrollEvent w;
      const SkRect t = A->timeline()->winRect();
      w.x = t.centerX(); w.y = t.centerY(); w.dx = 1600; w.precise = true;
      r.app->scroll(w);
      r.frames(40);
      r.away();
      check(line() > x0 + 100, what);
      r.png(out + "/" + name + ".png", SkRect::MakeLTRB(0, 0, 1100, 620));
      A->home();
      r.frames(10);
    };
    left("put away: scrolled left of bar 1 the space is empty", "left-of-bar-1");

    // a clip's menu has no line that leads there
    std::string cid;
    for (auto& t : S->tracks) if (!t.clips.empty() && cid.empty()) cid = t.clips[0].id;
    A->select({cid}, false);
    bool lead = false;
    for (const ui::MenuItem& it : A->clipItems(cid)) lead = lead || it.label.find("to Live") != std::string::npos || it.label.find("Clips view") != std::string::npos || it.label.find("loop dock") != std::string::npos;
    check(!cid.empty() && !lead, "put away: a clip's menu has no Copy to Live, Copy to the Clips view or Park in the loop dock");

    // A song that has loops in the dock and a Live page, from before the loop dock went: it opens in the arrangement, and
    // everything is still in it. (The parts are switched on only to make that song.)
    size_t clips0 = 0;
    for (auto& t : S->tracks) clips0 += t.clips.size();
    fn::liveParts = true;
    S->dockClip(cid);
    r.frames(10);
    const bool made = S->ses.anyDock();
    A->toLive(cid);
    const size_t page = S->livePageClips.size();
    A->setMode(Mode::Live);
    r.frames(10);
    const bool inLive = A->mode() == Mode::Live && S->liveOn;
    std::string err;
    const std::string file = out + "/state/with-live-parts.421";
    const bool saved = S->save(file, err);
    A->setMode(Mode::Arrangement);
    r.frames(10);
    fn::liveParts = false;
    check(made && inLive && page > 0 && saved, "(a song with a loop in the dock and a clip on the Live page is made and saved in the Live view " + err + ")");
    check(r.app->openSong(file), "that song opens");
    r.frames(30);
    S = A->song();
    size_t clips1 = 0;
    for (auto& t : S->tracks) clips1 += t.clips.size();
    check(A->mode() == Mode::Arrangement && !S->liveOn && std::fabs(line() - x0) <= 1, "put away: it opens in the arrangement");
    check(S->ses.anyDock() && S->livePageClips.size() == page && clips1 > clips0, "and it still has its loop, its Live page and every clip of the song");
    const auto beside = std::count_if(S->sections.begin(), S->sections.end(), [](const auto& q) { return q.side; });
    check(beside >= 2, "Live: the loop and the Live page are parts beside the song now (" + std::to_string(beside) + ")");
    r.png(out + "/song-with-loops-opens.png");
    left("and scrolled left of bar 1 its loops do not show", "left-of-bar-1-song-with-loops");
    check(r.app->openSong(song), "(the test's song again)");
    r.frames(30);
    S = A->song();
    A->home();
    r.away();
  }
  {  // the signs on one sheet: each as it goes on, in the sizes the app has
    using ui::Sign;
    const std::vector<std::pair<Sign, const char*>> all = {{Sign::Prism, "prism"}, {Sign::Crystal, "ice crystal"}, {Sign::Radar, "radar"},
      {Sign::Dish, "dish"}, {Sign::Cradle, "cradle"}, {Sign::Roll, "piano roll"}, {Sign::Record, "record"}, {Sign::Press, "press"}};
    const int w = 1040, h = (int)all.size() * 104 + 16;
    auto sheet = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(w, h, SkColorSpace::MakeSRGB()));
    const ui::Theme& th = ui::pageTheme();
    sheet->getCanvas()->clear(th.panel);
    auto look = [&](Sign s, double t, float v) {
      auto one = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(120, 72));
      one->getCanvas()->clear(SK_ColorTRANSPARENT);
      ui::drawSign(one->getCanvas(), s, {0, 0}, 72, SK_ColorWHITE, t, v);
      SkPixmap m;
      one->peekPixels(&m);
      return std::string((const char*)m.addr(), m.computeByteSize());
    };
    float y = 16;
    for (auto& [s, name] : all) {
      float x = 16;
      for (int i = 0; i < 6; ++i) { ui::drawSign(sheet->getCanvas(), s, {x, y}, 80, th.accent, 0.31 * i, i < 1 ? -1 : i / 5.f); x += ui::signWidth(s, 80) * 0.95f + 12; }
      x = 900;
      for (float px : {30.f, 48.f}) { ui::drawSign(sheet->getCanvas(), s, {x, y + 10}, px, th.ink, 0.4, 0.7f); x += ui::signWidth(s, px) + 14; }
      y += 104;
      check(look(s, 0.1, 0.5f) != look(s, 0.1 + 0.4, 1), std::string("the ") + name + " moves");
    }
    SkPixmap m;
    sheet->peekPixels(&m);
    SkFILEWStream f((out + "/signs.png").c_str());
    SkPngEncoder::Encode(&f, m, {});
  }
  r.app.reset();
  std::printf("%d failed\n", gFails);
  return gFails ? 1 : 0;
}
