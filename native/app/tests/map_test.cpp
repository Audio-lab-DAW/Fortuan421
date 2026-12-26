// Fortuan Native: the Map (Ilja's picks of 25 Dec 2026, "Song first"). Real pointer events on the five pictures: the song's
// picture grows with the song up to its limit, the switches inside the pictures, every look in colour and in black and
// white, the pictures' order and widths by hand, a part by a click, the places last worked on, what comes next, the
// reference song's line, and that everything comes back after a start.
//   fortuan_native_map_test --out DIR [--song FILE] [--sound FILE] [--scale 2] [--only looks|hands|box|song|pinch]      (exit 0 = every check passed)
// --sound: a recording of the song; the pictures then show it in place of the made-up tone.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>
#include <vector>

#include "arrange/arrange.h"
#include "arrange/loudness.h"
#include "arrange/bar_buttons.h"
#include "arrange/bar_parts.h"
#include "arrange/map_panel.h"
#include "core/app_core.h"
#include "files/audio.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "platform/fontmgr.h"
#include "song/engine.h"
#include "song/sim_hooks.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;

namespace {
int gFails = 0, gChecks = 0;
void check(bool ok, const std::string& what) {
  ++gChecks;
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
  void saveFileDialog(const std::string& s, std::function<void(std::string)> done) override { done(dir + "/" + fs::path(s).filename().string()); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};

// `bars` bars of 4 beats in parts of 16 bars, on two tracks; the second has automation when asked for
std::string songOf(int bars, bool automation) {
  std::string clips, parts;
  static constexpr const char* names[] = {"Intro", "Build", "Drop", "Break"};
  for (int b = 0; b < bars; b += 4)
    clips += (b ? "," : "") + ("{\"id\":\"c" + std::to_string(b) + "\",\"name\":\"Part\",\"start\":" + std::to_string(b * 4) + ",\"len\":16,\"off\":0,\"notes\":[{\"s\":0,\"l\":15,\"p\":60,\"v\":0.8}]}");
  for (int b = 0, i = 0; b < bars; b += 16, ++i)
    parts += (b ? "," : "") + ("{\"id\":\"s" + std::to_string(i) + "\",\"name\":\"" + names[i % 4] + "\",\"start\":" + std::to_string(b * 4) + ",\"len\":" + std::to_string(std::min(16, bars - b) * 4) + ",\"color\":\"#4cc9f0\"}");
  std::string s = "{\"bpm\":140,\"master\":-3,\"sections\":[" + parts + "],\"tracks\":[{\"id\":\"t0\",\"name\":\"Lead\",\"kind\":\"inst\",\"color\":\"#7a8bff\",\"vol\":0.8,\"pan\":0,\"inst\":{\"preset\":\"saw\"},\"fx\":[],\"sends\":{},\"lanes\":[],\"clips\":[" + clips +
                  "]},{\"id\":\"t1\",\"name\":\"Bass\",\"kind\":\"inst\",\"color\":\"#3ecf8e\",\"vol\":0.8,\"pan\":0,\"inst\":{\"preset\":\"saw\"},\"fx\":[],\"sends\":{},\"lanes\":[],\"clips\":[]}]";
  if (automation) s += ",\"pauto\":{\"t:t0:vol\":[{\"b\":0,\"v\":0.2},{\"b\":" + std::to_string(bars * 4) + ",\"v\":0.9}]}";
  return s + "}";
}
}  // namespace

int main(int argc, char** argv) {
  std::string only, out = "map-out", song = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab", sound;
  float K = 1;
  for (int i = 1; i + 1 < argc; ++i) {
    if (std::string(argv[i]) == "--out") out = argv[i + 1];
    if (std::string(argv[i]) == "--song") song = argv[i + 1];
    if (std::string(argv[i]) == "--sound") sound = argv[i + 1];
    if (std::string(argv[i]) == "--only") only = argv[i + 1];
    if (std::string(argv[i]) == "--scale") K = (float)std::atof(argv[i + 1]);
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
  TestHost host;
  host.dir = out + "/state";
  const int W = 1500, H = 950;
  AppCore app(host, 0, false);
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(int(W * K), int(H * K), SkColorSpace::MakeSRGB()));
  double now = 0;
  auto frame = [&](double dt = 1 / 60.0) {
    now += dt;
    if (!app.needsFrame(now)) return false;
    app.draw(surf->getCanvas(), int(W * K), int(H * K), K, now);
    app.frameDone({2.0, -1, dt * 1000});
    return true;
  };
  auto settle = [&](double s = 0.5) { for (double t = 0; t < s; t += 1 / 60.0) frame(); };

  // the recording in place of the made-up tone
  files::Pcm rec;
  std::string err;
  if (!sound.empty() && files::readAudio(sound, rec, err)) {
    song::setSimMaster([&rec, at = 0.0, lu = std::vector<double>(3, 0.0)](double t, song::Meter& m) mutable {
      if (t < at || t - at > 0.5) at = std::max(0.0, t - 1 / 30.0);
      const size_t a = (size_t)(at * rec.sr), b = std::min(rec.frames(), (size_t)(t * rec.sr));
      at = t;
      m.pcm.clear();
      m.rate = rec.sr;
      m.l = m.r = 0;
      double e = 0, lr = 0, ll = 0, rr = 0;
      for (size_t i = a; i < b; ++i) {
        const float l = rec.L[i], r = rec.R.empty() ? l : rec.R[i];
        m.pcm.push_back((int16_t)std::lround(std::clamp(l, -1.f, 1.f) * 32767));
        m.pcm.push_back((int16_t)std::lround(std::clamp(r, -1.f, 1.f) * 32767));
        m.l = std::max(m.l, std::fabs(l));
        m.r = std::max(m.r, std::fabs(r));
        ll += l * l; rr += r * r; lr += l * r;
      }
      if (b <= a) return;
      const double n = double(b - a);
      e = (ll + rr) / n;
      m.corr = (float)(lr / std::max(1e-9, std::sqrt(ll * rr)));
      m.rms = (float)std::sqrt(std::max(ll, rr) / n);
      for (int k = 0; k < 3; ++k) lu[(size_t)k] += (e - lu[(size_t)k]) * std::min(1.0, n / rec.sr / (k == 0 ? 0.2 : k == 1 ? 1.5 : 6));
      auto db = [](double v) { return (float)(-0.7 + 10 * std::log10(std::max(1e-7, v))); };
      m.lufsM = db(lu[0]); m.lufsS = db(lu[1]); m.lufsI = db(lu[2]);
      m.tp = std::max(m.l, m.r);
      m.tpMax = std::max(m.tpMax, m.tp);
      m.scope.assign(512, 0);
      const float peak = std::max(1e-4f, std::max(m.l, m.r));
      for (size_t i = 0; i < 256 && b >= 256 + i; ++i) {
        m.scope[2 * i] = (int8_t)std::lround(127 * std::clamp(rec.L[b - 256 + i] / peak, -1.f, 1.f));
        m.scope[2 * i + 1] = (int8_t)std::lround(127 * std::clamp((rec.R.empty() ? rec.L : rec.R)[b - 256 + i] / peak, -1.f, 1.f));
      }
    });
  }

  settle(0.2);
  check(app.openSong(song), "the song opens");
  settle(0.6);
  ui::ArrangeScreen* A = app.arrangement();
  ui::ArrMapPanel* M = A->mapPanel();
  ui::ArrOverview* O = A->overview();
  if (M->hidden()) A->toggleMap();
  auto shot = [&](const std::string& n) {  // the Map alone
    const SkRect r = M->winRect();
    const SkIRect q = SkRect::MakeLTRB(r.left() * K, (r.top() - 14) * K, r.right() * K, r.bottom() * K).roundOut();
    SkPixmap pm, part;
    SkFILEWStream f((out + "/" + n + ".png").c_str());
    if (surf->peekPixels(&pm) && pm.extractSubset(&part, q)) SkPngEncoder::Encode(&f, part, {});
  };
  auto ptr = [&](PointerEvent::Kind k, SkPoint p, int button = 0, int clicks = 1) { app.pointer({k, p.x(), p.y(), button, clicks, 0}); };
  auto click = [&](SkPoint p, int button = 0, int clicks = 1) { ptr(PointerEvent::Move, p); ptr(PointerEvent::Down, p, button, clicks); ptr(PointerEvent::Up, p, button, clicks); };
  auto drag = [&](SkPoint a, SkPoint b) {
    ptr(PointerEvent::Move, a);
    ptr(PointerEvent::Down, a);
    for (int i = 1; i <= 12; ++i) { ptr(PointerEvent::Move, {a.x() + (b.x() - a.x()) * (float)i / 12, a.y() + (b.y() - a.y()) * (float)i / 12}); frame(); frame(); }
    ptr(PointerEvent::Up, b);
    settle(0.3);
  };
  auto mid = [](const ui::View* v) { return SkPoint{v->winRect().centerX(), v->winRect().centerY()}; };
  auto away = [&] { ptr(PointerEvent::Move, {700, 300}); };
  auto play = [&](bool on) { if (A->playing() != on) app.key({true, false, Key::Space, 0}); };
  // how many of a picture's points are clearly coloured, 0..1
  auto colour = [&](char id) {
    SkPixmap pm;
    surf->peekPixels(&pm);
    const SkRect r = M->pane(id)->winRect();
    int n = 0, all = 0;
    for (int y = int((r.top() + 20) * K); y < int(r.bottom() * K); ++y)
      for (int x = int((r.left() + 2) * K); x < int((r.right() - 3) * K); ++x, ++all) {
        const SkColor c = pm.getColor(x, y);
        const int hi = std::max({(int)SkColorGetR(c), (int)SkColorGetG(c), (int)SkColorGetB(c)}), lo = std::min({(int)SkColorGetR(c), (int)SkColorGetG(c), (int)SkColorGetB(c)});
        n += hi - lo > 60;
      }
    return all ? n / (double)all : 0.0;
  };
  auto part = [&](const char* name) { return only.empty() || only == name; };
  const std::string usual = M->state();
  std::printf("the usual state: %s\n", usual.c_str());
  song::setSimMeters(true);
  if (rec.frames()) {
    A->master.update(*A->song());
    A->master.measured(ui::MasterMap::analyse(sound, A->song()->tempo, A->song()->bpm, A->master.cells(), 1));
    O->drop();
  }

  if (part("looks")) {  // the usual look: every picture is there, in Ilja's order, with its look in colour
    check(M->order() == "OFWSL", "the song first, then the spectrum, the wave, the stereo picture and the levels");
    check(M->wave()->style == ui::MapWave::Double && M->spectrum()->style == ui::MapSpectrum::Range && O->clipsOn && O->soundOn && O->autoOn && !M->refLine,
          "the usual looks: double heat, the range in many colours, clips and sound with the automation, no reference line");
    float x = -1;
    bool sorted = true;
    for (char k : M->order()) { const SkRect r = M->pane(k)->winRect(); sorted = sorted && r.left() >= x && r.width() >= 60; x = r.right() - 1; }
    check(sorted && std::fabs(x + 1 - M->winRect().right()) < 2, "the pictures stand beside each other and fill the Map");
    A->locate(320);
    away();
    play(true);
    settle(4);
    shot("usual");
    {
      SkPixmap pm;
      SkFILEWStream f((out + "/window.png").c_str());
      if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
    }
    {  // what the pictures cost while the song plays
      const auto t0 = std::chrono::steady_clock::now();
      int n = 0;
      double share = 0;
      for (int i = 0; i < 120; ++i) if (frame()) { ++n; share += app.ui().stats().dirtyShare; }
      std::printf("     playing: %d of 120 frames drawn, %.1f ms each on one core, %.0f %% of the window\n", n, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / std::max(1, n), 100 * share / std::max(1, n));
    }
    ptr(PointerEvent::Move, {M->pane('W')->winRect().centerX(), M->winRect().top() + 20});
    settle(0.4);
    shot("usual-pointer");
    for (char k : std::string("WFSL")) check(colour(k) > 0.005, std::string(M->pane(k)->name()) + " is in colour (" + std::to_string(colour(k)) + ")");
  }

  if (part("looks")) {  // every look draws, in colour and in black and white
    away();
    auto grey = [&](bool on) { for (const char* k = ui::ArrMapPanel::kOrder; *k; ++k) M->setGrey(*k, on); settle(0.4); };
    for (int i = 0; i < ui::MapWave::kStyles; ++i) {
      M->wave()->style = (ui::MapWave::Style)i;
      if (i < ui::MapSpectrum::kStyles) M->spectrum()->style = (ui::MapSpectrum::Style)i;
      M->stereo()->style = (ui::MapStereo::Style)i;
      if (i < ui::MapLevels::kStyles) M->levels()->style = (ui::MapLevels::Style)i;
      M->sync(false);
      settle(2.5);
      shot("look-" + std::to_string(i));
      const double w = colour('W'), f = colour('F'), s = colour('S'), l = colour('L');
      grey(true);
      settle(0.6);
      if (i < 2) shot("grey-" + std::to_string(i));
      const double gw = colour('W'), gf = colour('F'), gs = colour('S'), gl = colour('L');
      check(gw < 0.002 && gf < 0.002 && gs < 0.002 && gl < 0.002, "looks " + std::to_string(i) + " in black and white have no colour (" + std::to_string(gw) + " " + std::to_string(gf) + " " + std::to_string(gs) + " " + std::to_string(gl) + ")");
      grey(false);
      check(w > 0.001 && f > 0.001 && s > 0.001 && l > 0.001, "and in colour they have (" + std::to_string(w) + " " + std::to_string(f) + " " + std::to_string(s) + " " + std::to_string(l) + ")");
    }
    for (int i = 5; i < ui::MapStereo::kStyles; ++i) {
      M->stereo()->style = (ui::MapStereo::Style)i;
      M->sync(false);
      settle(2.5);
      shot("stereo-" + std::to_string(i));
      check(colour('S') > 0.001, std::string("Stereo: ") + ui::MapStereo::styleName(i) + " is in colour");
    }
    M->applyState(usual);
    settle(0.5);
  }

  if (part("looks")) {  // low and tall
    for (float h : {60.f, 200.f}) {
      M->setPanelHeight(h);
      settle(1.5);
      shot("height-" + std::to_string((int)h));
    }
    M->setPanelHeight(ui::ArrMapPanel::kNormalH);
    settle(0.3);
  }

  if (part("hands")) {  // the switches inside the pictures
    auto chip = [&](int row, int i) { return M->chipRows()[(size_t)row]->children()[(size_t)i].get(); };  // 0 = the dots
    play(false);
    settle(0.5);
    click(mid(chip(0, 1)));
    settle(0.3);
    check(!O->clipsOn && O->soundOn, "Clips off: only the sound");
    shot("song-sound");
    click(mid(chip(0, 2)));
    settle(0.3);
    check(O->clipsOn && !O->soundOn, "Sound off too: the clips come back, one of the two always stays");
    shot("song-clips");
    click(mid(chip(0, 2)));
    settle(0.3);
    check(O->clipsOn && O->soundOn, "and both again");
    for (int row = 1; row < 5; ++row) {  // the drop-down of looks
      const std::string was = M->state();
      click(mid(chip(row, 1)));
      settle(0.4);
      check(M->chipRows()[(size_t)row]->held(), "a click on the look of picture " + std::to_string(row) + " opens its list");
      if (row == 1) shot("wave-list");
      app.key({true, false, Key::Down, 0});
      app.key({true, false, Key::Down, 0});
      app.key({true, false, Key::Enter, 0});
      settle(0.4);
      if (app.ui().topLayer()) app.ui().closeLayersAbove(nullptr);
      check(M->state() != was, "and another look is taken with the keys");
      M->applyState(usual);
      settle(0.2);
    }
    for (auto* row : M->chipRows())
      for (size_t i = 0; i < row->children().size(); ++i) {
        const SkRect r = row->children()[i]->winRect(), p = row->parent()->winRect();
        if (!row->children()[i]->hidden()) check(r.left() >= p.left() && r.right() <= p.right() + 0.5f, "switch " + std::to_string(i) + " of " + row->parent()->describe() + " is inside its picture");
      }
  }

  if (part("hands")) {  // the pictures move: by their dots, and by themselves where a press has no other use
    M->setOrder(ui::ArrMapPanel::kOrder);  // the song, the wave, the spectrum, the stereo picture, the levels
    settle(0.3);
    drag(mid(M->chipRows()[0]->children()[0].get()), {M->pane('W')->winRect().centerX() + 40, M->winRect().centerY()});
    check(M->order() == "WOFSL", "the song dragged by its dots past the wave (" + M->order() + ")");
    drag({M->pane('L')->winRect().centerX(), M->winRect().bottom() - 30}, {M->pane('S')->winRect().left() + 10, M->winRect().bottom() - 30});
    check(M->order() == "WOFLS", "the levels dragged by themselves (" + M->order() + ")");
    const std::string o = M->order();
    drag({M->pane('W')->winRect().centerX(), M->winRect().bottom() - 30}, {M->pane('F')->winRect().centerX(), M->winRect().bottom() - 30});
    check(M->order() == o, "a drag in the wave moves the wave, not the picture");
    drag({M->pane('O')->winRect().centerX(), M->winRect().bottom() - 30}, {M->pane('F')->winRect().centerX(), M->winRect().bottom() - 30});
    check(M->order() == o, "nor does a drag in the song");
    shot("moved");
    M->setOrder(ui::ArrMapPanel::kOrder);
    settle(0.3);
    // the line between two pictures
    const float w0 = M->pane('W')->winRect().width(), f0 = M->pane('F')->winRect().width(), o0 = M->pane('O')->winRect().width();
    const float x = M->pane('W')->winRect().right() - 1, y = M->winRect().centerY() + 10;
    drag({x, y}, {x - 60, y});
    const float w1 = M->pane('W')->winRect().width(), f1 = M->pane('F')->winRect().width();
    check(std::fabs(w1 - w0 + 60) < 3 && std::fabs(f1 - f0 - 60) < 3 && std::fabs(M->pane('O')->winRect().width() - o0) < 2, "the line between the wave and the spectrum sizes the two (" + std::to_string(w1 - w0) + " " + std::to_string(f1 - f0) + ")");
    drag({M->pane('O')->winRect().right() - 1, y}, {M->pane('O')->winRect().right() - 81, y});
    check(std::fabs(M->pane('O')->winRect().width() - o0 + 80) < 3, "and the one beside the song sizes the song (" + std::to_string(M->pane('O')->winRect().width() - o0) + ")");
    const std::string kept = M->state();
    M->applyState(usual);
    M->applyState(kept);
    check(M->state() == kept, "the widths are kept");
    M->normalSizes();
    M->applyState(usual);
    settle(0.3);
    check(std::fabs(M->pane('O')->winRect().width() - o0) < 2 && std::fabs(M->pane('W')->winRect().width() - w0) < 2, "Normal widths brings them back");
    away();
    settle(0.3);
    {
      SkPixmap pm;
      surf->peekPixels(&pm);
      const SkRect q = M->pane('O')->winRect();
      const SkColor k = pm.getColor(int((q.right() - 1.5f) * K), int((q.centerY() + 8) * K));
      check(SkColorGetB(k) < SkColorGetR(k) + 60, "no line stays lit once the pointer is gone (hot " + std::to_string(M->pane('O')->split->hovered()) + ")");
    }
    // pictures left out
    M->show('F', false);
    M->show('S', false);
    settle(0.3);
    shot("two-out");
    check(M->pane('F')->hidden() && M->pane('W')->winRect().width() > w0 + 100, "a picture left out gives its room to the wave");
    M->show('W', false);
    settle(0.3);
    shot("song-levels");
    M->show('L', false);
    M->show('O', false);
    check(M->shows('O') || M->shows('L'), "the last picture stays");
    M->applyState(usual);
    settle(0.3);
    // black and white alone, by the menu
    ptr(PointerEvent::Down, {M->pane('L')->winRect().centerX(), M->winRect().bottom() - 30}, 1);
    ptr(PointerEvent::Up, {M->pane('L')->winRect().centerX(), M->winRect().bottom() - 30}, 1);
    settle(0.3);
    ui::View* menu = app.ui().topLayer();
    check(menu != nullptr, "a right-click on the levels opens their menu");
    app.key({true, false, Key::Escape, 0});
    settle(0.3);
  }

  if (part("hands")) {  // a part by its name; where last worked; the large views
    const auto& parts = A->song()->sections;
    check(!parts.empty(), "the song has parts");
    if (parts.size() > 2) {
      const auto& p = parts[2];
      const SkRect r = O->winRect();
      const ui::ArrOverview::Geo g = O->geo();
      const float px = r.left() + 6 + (r.width() - 12) * float((p.start + p.len / 2) / A->song()->allEnd);
      click({px, r.top() + g.row + g.names / 2});
      settle(0.6);
      const double a = A->view().x0, b = a + A->timelineWidth() / A->view().ppb;
      check(a <= p.start + 0.1 && b >= p.start + p.len - 0.1 && b - a < p.len * 1.6, "a click on " + p.name + " shows that part (" + std::to_string(a) + " to " + std::to_string(b) + ")");
      shot("part");
      click({px, r.top() + g.row + g.names / 2}, 0, 2);
      settle(0.2);
      check(A->playing() && std::fabs(A->beatNow() - p.start) < 2, "a double-click plays from it");
      play(false);
    }
    O->editedAt(100);
    O->editedAt(300);
    O->editedAt(303);
    O->editedAt(500);
    O->editedAt(200);
    check(O->recent().size() == 3 && O->recent()[0] == 303 && O->recent()[2] == 200, "the last three places worked on are remembered, one mark a place");
    O->invalidate();
    settle(0.2);
    shot("worked");
    click({M->pane('F')->winRect().centerX(), M->winRect().centerY() + 10}, 0, 2);
    settle(0.4);
    check(A->analysers.isOpen(), "a double-click on the spectrum opens the large one");
    A->toggleSpectrum();
    settle(0.4);
  }

  if (part("box")) {  // the view box: its look, and what a press takes where two things lie over each other
    const bool follow = A->follow;
    A->setFollow(false);
    away();
    play(false);
    settle(0.5);
    const double full = A->song()->allEnd + 4;
    auto box = [&] { return O->viewBox().makeOffset(O->winRect().left(), O->winRect().top()); };
    // the view shows these beats, from this far down the tracks
    auto see = [&](double a, double b, float y0) {
      A->setTrackScale(0.4f);  // so the box is tall enough to have a middle
      A->view().ppb = A->timelineWidth() / (b - a);
      A->view().x0 = a;
      A->view().y0 = y0;
      A->viewChanged();
      settle(0.1);
    };
    auto beatX = [&](double b) { return O->winRect().left() + ui::ArrOverview::kFootPad + float(b / full) * (O->bounds().width() - 2 * ui::ArrOverview::kFootPad); };
    auto put = [&](double beat) { A->locate(beat); settle(0.1); };
    auto to = [&](SkPoint p, uint32_t mods = 0) { app.pointer({PointerEvent::Move, p.x(), p.y(), 0, 1, mods}); frame(); };
    auto press = [&](SkPoint a, float dx, uint32_t mods = 0) {  // a drag sideways; what was lit before it is in `was`
      to(a, mods);
      app.pointer({PointerEvent::Down, a.x(), a.y(), 0, 1, mods});
      for (int i = 1; i <= 6; ++i) to({a.x() + dx * (float)i / 6, a.y()}, mods);
      app.pointer({PointerEvent::Up, a.x() + dx, a.y(), 0, 1, mods});
      app.pointer({PointerEvent::Move, a.x() + dx, a.y(), 0, 1, 0});
      settle(0.1);
    };
    ui::View* line = M->pane('O')->split;
    auto cursor = [&] { return app.ui().cursorNow(); };
    std::string hint;
    const auto keep = app.ui().onHint;
    app.ui().onHint = [&](const std::string& h, uint32_t) { hint = h; };
    auto pixel = [&](float x, float y) {
      SkPixmap pm;
      surf->peekPixels(&pm);
      return pm.getColor(int(x * K), int(y * K));
    };
    auto low = [](SkColor c) { return (int)std::min({SkColorGetR(c), SkColorGetG(c), SkColorGetB(c)}); };

    put(4);
    see(full * 0.35, full * 0.6, 200);
    shot("box-middle");
    see(full * 0.35, full * 0.6, 1e5f);
    shot("box-foot");
    see(full * 0.35, full * 0.6, 200);
    {
      const SkRect b = box();
      // how many pixel rows (or columns) at a side are the line: light over nearly all of its length
      auto thick = [&](bool rows, float from, float a, float z) {
        int n = 0;
        for (int i = int(from * K); i < int((from + 6) * K); ++i) {
          int hit = 0, all = 0;
          for (int j = int(a * K) + 4; j < int(z * K) - 4; ++j, ++all) hit += low(rows ? pixel(((float)j + 0.5f) / K, ((float)i + 0.5f) / K) : pixel(((float)i + 0.5f) / K, ((float)j + 0.5f) / K)) > 130;
          n += hit > all * 0.85;
        }
        return n;
      };
      const int t = thick(true, b.top() - 2, b.left(), b.right()), f = thick(true, b.bottom() - 5, b.left(), b.right()), l = thick(false, b.left() - 2, b.top(), b.bottom()), r = thick(false, b.right() - 4, b.top(), b.bottom());
      check(t == (int)K && f == t && l == t && r == t, "the box's foot is as thin as its other sides (top " + std::to_string(t) + " foot " + std::to_string(f) + " left " + std::to_string(l) + " right " + std::to_string(r) + " pixels)");
      see(full * 0.35, full * 0.6, 1e5f);
      check(O->viewBox().bottom() <= O->geo().end - 1, "it stays clear of the picture's lowest line");
      see(0, full * 3, 0);
      check(O->viewBox().right() <= O->bounds().width() - ui::ArrOverview::kFootPad + 0.01f, "and of its right end");
    }
    {  // the playhead against the box
      see(full * 0.3, full * 0.6, 200);
      put(full * 0.45);
      const SkRect b = box();
      const float x = std::round(beatX(full * 0.45) * K) / K + 0.25f / K;
      const int in = low(pixel(x, b.centerY())), gap = low(pixel(x, b.top() - 1)), gap2 = low(pixel(x, b.top() + 2)), out1 = low(pixel(x, b.top() - 5));
      check(in > 240 && out1 > 240 && gap < 200 && gap2 < 200, "the playhead leaves the box's line whole (" + std::to_string(in) + " " + std::to_string(out1) + " " + std::to_string(gap) + " " + std::to_string(gap2) + ")");
      put(full * 0.3);
      shot("box-playhead-side");
      const float sx = std::round(beatX(full * 0.3) * K) / K + 0.25f / K;
      const SkColor s1 = pixel(sx, b.top() + 8), s2 = pixel(sx, b.top() - 6);
      check(SkColorGetB(s1) > SkColorGetR(s1) + 60 && low(s2) > 240, "on a side it takes the accent colour, over the box's height only");
      see(full * 0.4, full * 0.7, 200);
      const SkColor s3 = pixel(sx, b.top() + 8);
      check(low(s3) > 240, "and is white again once the box has moved");
    }

    // the box at the right end: its side lies under the line that sizes the pictures
    put(4);
    auto atEnd = [&] { see(full * 0.6, full, 200); };
    atEnd();
    const float o0 = M->pane('O')->winRect().width();
    const double p0 = A->view().ppb;
    {
      const SkRect b = box();
      const SkPoint on{b.right() - 0.5f, b.centerY()};
      check(line->winRect().contains(on.x(), on.y()), "the box's right side lies in the pictures' line");
      to(on);
      settle(0.2);
      shot("box-end-side");
      check(O->lit() == 'r' && !line->hovered() && cursor() == Cursor::SizeH && hint.find("Drag: zoom") != std::string::npos && hint.find("Alt: the line between") != std::string::npos, "pointing at it lights the box's side, and the hint says so (" + hint + ")");
      press(on, -30);
      check(A->view().ppb > p0 * 1.05 && std::fabs(M->pane('O')->winRect().width() - o0) < 0.5f, "a press on it resizes the box, not the pictures");
      away();
      atEnd();
      const SkPoint up{on.x(), b.top() - 10};
      to(up);
      check(line->hovered() && O->lit() == 0 && hint.find("size the two pictures") != std::string::npos && hint.find("Alt") == std::string::npos, "10 points above the box the line between the pictures is lit");
      press(up, -30);
      check(std::fabs(M->pane('O')->winRect().width() - o0 + 30) < 3 && std::fabs(A->view().ppb - p0) < 1e-6, "and a press there sizes the pictures");
      M->applyState(usual);
      settle(0.3);
      atEnd();
      // from above straight down onto the side
      to(up);
      to(on);
      check(O->lit() == 'r' && !line->hovered(), "from above down onto the side: the side");
      away();
      to({b.right() + 3, on.y()});
      check(line->hovered() && O->lit() == 0 && hint.find("Alt: the view box's side") != std::string::npos, "right of the box's side the line has its outer points (" + hint + ")");
    }
    {  // Alt takes the other one
      away();
      const SkRect b = box();
      const SkPoint on{b.right() - 0.5f, b.centerY()};
      to(on);
      app.ui().modifiers(kAlt);
      check(line->hovered() && O->lit() == 0, "Alt held over the side: the line lights up at once");
      app.ui().modifiers(0);
      check(!line->hovered() && O->lit() == 'r', "let go: the side again");
      press(on, -30, kAlt);
      check(std::fabs(M->pane('O')->winRect().width() - o0 + 30) < 3 && std::fabs(A->view().ppb - p0) < 1e-6, "Alt and a press on the side size the pictures");
      M->applyState(usual);
      settle(0.3);
      atEnd();
      away();
      press({b.right() + 3, b.centerY()}, -30, kAlt);
      check(A->view().ppb > p0 * 1.05 && std::fabs(M->pane('O')->winRect().width() - o0) < 0.5f, "Alt and a press on the line resize the box");
      atEnd();
    }
    {  // no flicker between the two
      away();
      const SkRect b = box();
      const float y = b.centerY(), edge = b.right() + 1;  // the border
      to({edge - 3, y});
      std::string seen;
      for (float x : {edge - 0.5f, edge + 1, edge + 1.8f, edge + 2.5f, edge + 0.5f, edge - 1, edge - 1.8f, edge - 2.5f}) {
        to({x, y});
        check(line->hovered() != (O->lit() == 'r'), "one of the two is lit");
        seen += line->hovered() ? "L" : "S";
      }
      check(seen == "SSSLLLLS", "what is lit stays lit for 2 points past the border (" + seen + ")");
      away();
      to({edge + 0.5f, y});
      check(line->hovered(), "coming from elsewhere the border itself counts");
    }
    {  // the playhead and the box's side
      see(full * 0.3, full * 0.6, 200);
      const SkRect b = box();
      const float side = b.left() + 0.5f, y = b.centerY();
      auto phAt = [&](float x) { put((x - O->winRect().left() - ui::ArrOverview::kFootPad) / (O->bounds().width() - 2 * ui::ArrOverview::kFootPad) * full); };
      away();
      phAt(side + 5);
      to({side + 1, y});
      check(O->lit() == 'l' && cursor() == Cursor::SizeH, "nearer to the box's side: the side");
      shot("box-side-near-playhead");
      to({side + 4, y});
      check(O->lit() == 'l', "it holds on a little");
      to({side + 5, y});
      check(O->lit() == 'p' && hint.find("Alt: the box's side") != std::string::npos, "at the playhead: the playhead (" + hint + ")");
      app.ui().modifiers(kAlt);
      check(O->lit() == 'l', "with Alt the side");
      app.ui().modifiers(0);
      to({side, b.top() - 3});
      check(O->lit() == 'p', "above the box the playhead has all of its 6 points");
      away();
      const double cur = A->cursor(), q0 = A->view().ppb;
      press({side, y}, 20);
      check(A->view().ppb > q0 * 1.02 && A->cursor() == cur, "a press on the side beside the playhead resizes the box");
      see(full * 0.3, full * 0.6, 200);
      away();
      press({side + 5, y}, 40);
      check(std::fabs(A->view().ppb - q0) < 1e-6 && A->cursor() > cur + 1, "a press on the playhead moves it");
      phAt(side);
      away();
      to({side, y});
      check(O->lit() == 'l', "one on the other: the box's side");
      phAt(side + 5);
      click({side + 5, y}, 0, 2);
      settle(0.1);
      check(A->playing(), "a double-click on the playhead plays from it");
      play(false);
    }
    {  // a song with automation: under the box is its strip
      const std::string f = out + "/strip.421";
      song::Song made;
      fm::Value v;
      fm::json::read(songOf(64, true), v, err);
      made.openValue(v, "strip");
      check(made.save(f, err) && app.openSong(f), "a song with automation opens " + err);
      settle(0.6);
      const double all = A->song()->allEnd + 4;
      see(all * 0.6, all, 0);
      put(all * 0.6);
      away();
      const SkRect b = box();
      const float foot = O->winRect().bottom() - 4;
      check(O->geo().end < O->bounds().height() && b.bottom() < foot - 4, "the box ends above the automation's strip");
      to({b.right() - 0.5f, foot});
      check(line->hovered(), "under the box the line between the pictures has all of its zone");
      to({b.right() - 0.5f, b.centerY()});
      check(O->lit() == 'r', "and beside it the side again");
      to({b.left() + 0.5f, foot});
      check(O->lit() == 'p', "under the box the playhead has its 6 points too");
      shot("box-strip");
    }
    app.ui().onHint = keep;
    A->setFollow(follow);
    away();
    settle(8);
    int n = 0;
    for (int i = 0; i < 30; ++i) n += frame();
    check(n <= 1, "and nothing is drawn at rest (" + std::to_string(n) + ")");
    check(app.openSong(song), "and the first song again");
    settle(0.6);
    M->applyState(usual);
    settle(0.3);
  }

  if (part("song")) {  // the reference song's line
    A->song()->setSongKey("refs", fm::makeArr({}));
    const std::string file = sound.empty() ? out + "/ref.wav" : sound;
    if (sound.empty()) {
      files::Pcm p;
      for (int i = 0; i < 48000 * 6; ++i) { const float v = 0.2f * (float)std::sin(i * 0.05) + 0.1f * (float)std::sin(i * 0.4); p.L.push_back(v); p.R.push_back(v); }
      check(files::writeAudio(file, p, {}, err), "a reference is written");
    }
    fm::Value j;
    fm::json::read("[{\"name\":\"Night drive\",\"path\":\"" + file + "\",\"lufs\":-10}]", j, err);
    A->song()->setSongKey("refs", j);
    app.frame().cmds.run("ref.line");
    check(M->refLine, "the command switches the reference's line on");
    for (int i = 0; i < 400 && !M->spectrum()->refShown(); ++i) { std::this_thread::sleep_for(std::chrono::milliseconds(20)); frame(); }
    check(M->spectrum()->refShown(), "and the line is there once the file is read");
    A->locate(400);
    play(true);
    away();
    settle(3);
    shot("reference");
    check(M->state().find("ref:1") != std::string::npos, "it is kept");
    app.frame().cmds.run("ref.line");
    check(!M->refLine && !M->spectrum()->refShown(), "and off again");
    play(false);
    settle(0.4);
  }

  if (part("song")) {  // at rest nothing is drawn
    away();
    settle(8);
    int n = 0;
    for (int i = 0; i < 60; ++i) n += frame();
    check(n == 0, "stopped, the Map draws nothing (" + std::to_string(n) + ")");
  }

  if (part("song")) {  // the choices of an earlier version, and a broken text
    M->applyState("1 111 1110 11111 1 2 2.0000");
    check(M->wave()->zoom == 2 && M->wave()->place == ui::MapWave::Middle && M->wave()->style == ui::MapWave::Double, "an earlier version's text keeps the zoom and the place; the look is the new one");
    M->applyState(usual);
    M->applyState("nonsense");
    M->applyState("2 order:OOOOO wave:99,99,1 stereo:-4,1 size:nan,0,1,1,1");
    check(M->order().size() == 5 && M->wave()->style < ui::MapWave::kStyles && M->stereo()->style < ui::MapStereo::kStyles, "a broken text does no harm (" + M->state() + ")");
    M->applyState(usual);
    check(M->state() == usual, "every choice comes back");
  }

  if (part("sides")) {  // on every side of the tracks the same Map, and one of it (Ilja, 26 Dec 2026)
    using ui::MapSide;
    frame::Prefs& P = app.frame().prefs;
    auto window = [&](const std::string& n) {
      SkPixmap pm;
      SkFILEWStream f((out + "/" + n + ".png").c_str());
      if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
    };
    std::function<ui::View*(ui::View*, const std::string&)> named = [&](ui::View* v, const std::string& t) -> ui::View* {
      if (v->describe() == t) return v;
      for (auto& k : v->children()) if (!k->hidden()) if (ui::View* q = named(k.get(), t)) return q;
      return nullptr;
    };
    // the right-click menu on a picture of a Map, and an entry of "Move the Map" in it
    auto entry = [&](const std::string& t) {
      ui::View* e = app.ui().topLayer() ? named(app.ui().topLayer(), t) : nullptr;
      check(e != nullptr, "the menu has " + t);
      if (e) click(mid(e));
      settle(0.4);
    };
    auto menuOf = [&](ui::ArrMapPanel* m, char id) { const SkRect r = m->pane(id)->winRect(); click({r.centerX(), r.bottom() - 12}, 1); settle(0.3); };
    auto moveBy = [&](ui::ArrMapPanel* m, char id, const std::string& to) { menuOf(m, id); entry("Move the Map"); entry(to); away(); settle(0.4); };
    const SkRect tracks0 = A->timeline()->winRect(), foot = M->winRect();
    play(true);
    settle(1);
    window("side-bottom");
    const char* pictures = "OFWSL";
    for (MapSide s : {MapSide::Left, MapSide::Right, MapSide::Top}) {
      const std::string name = ui::mapSideName(s);
      moveBy(M, *pictures++, name);
      check(M->side() == s && A->mapShown() && P.text("layout.mapSide") == ui::mapSideId(s), name + ": the Map moved there from the right-click menu, and it is kept");
      const SkRect m = M->winRect(), t = A->timeline()->winRect();
      check(s == MapSide::Left ? m.right() <= A->headers()->winRect().left() + 1 && m.left() < 1 : s == MapSide::Right ? m.left() >= t.right() - 1 && m.right() > 1499 : m.bottom() <= t.top() + 1,
            name + ": it stands beside the tracks there");
      check(s == MapSide::Top ? std::fabs(m.height() - ui::ArrMapPanel::kNormalH) < 1 : std::fabs(m.width() - ui::ArrMapPanel::kNormalW) < 1, name + ": in its normal size");
      check(A->maps().size() == 1 && !A->mapAt(MapSide::Bottom) && t.bottom() >= tracks0.bottom() + (s == MapSide::Top ? -1 : 60), name + ": nothing is left at the bottom, the tracks have its room");
      float end = -1;
      bool sorted = true;
      for (char k : M->order()) {
        const SkRect r = M->pane(k)->winRect();
        sorted = sorted && (M->column() ? r.top() >= end && r.height() >= 48 && std::fabs(r.left() - M->pane('O')->winRect().left()) < 1 : r.left() >= end);
        end = (M->column() ? r.bottom() : r.right()) - 1;
      }
      check(sorted && std::fabs(end + 1 - (M->column() ? m.bottom() : m.right())) < 2, name + ": the pictures stand in their order and fill it");
      ptr(PointerEvent::Move, {M->pane('W')->winRect().centerX(), M->pane('W')->winRect().top() + 20});
      settle(3);
      int chips = 0;
      const SkRect tab = A->mapHandle()->winRect();
      for (auto* row : M->chipRows()) for (auto& k : row->children()) if (!k->hidden()) { ++chips; check(!SkRect::Intersects(k->winRect(), tab), name + ": the tab lies over no switch: " + k->describe()); }
      check(chips >= 17, name + ": with every switch the bottom one has (" + std::to_string(chips) + ")");
      for (char k : std::string("WFSL")) check(colour(k) > 0.001, name + ": " + M->pane(k)->name() + " runs (" + std::to_string(colour(k)) + ")");
      away();
      settle(0.5);
      window("side-" + name);
      if (M->column()) {  // no line at the song's right end here: the view box keeps its whole side, the line is under the song
        const auto keep = A->view();
        const double full = A->song()->allEnd + 4;
        A->setFollow(false);
        A->view().ppb = A->timelineWidth() / (full * 0.4);
        A->view().x0 = full * 0.6;
        A->viewChanged();
        settle(0.2);
        const SkRect b = O->viewBox().makeOffset(O->winRect().left(), O->winRect().top());
        ui::View* line = M->pane('O')->split;
        ptr(PointerEvent::Move, {b.right() - 1, b.centerY()});
        settle(0.1);
        check(O->lit() == 'r' && !line->hovered(), name + ": the view box's right side can be taken at the song's end");
        ptr(PointerEvent::Move, {O->winRect().centerX(), line->winRect().centerY()});
        settle(0.1);
        check(line->hovered() && O->lit() == 0 && app.ui().cursorNow() == Cursor::SizeV, name + ": the line under the song sizes the pictures");
        away();
        A->view() = keep;
        A->viewChanged();
        A->setFollow(true);
        settle(0.2);
      }
      // its edge towards the tracks sizes it
      const SkPoint g = s == MapSide::Left ? SkPoint{m.right() - 2, m.top() + 80} : s == MapSide::Right ? SkPoint{m.left() + 2, m.top() + 80} : SkPoint{m.left() + 200, m.bottom() - 2};
      const SkPoint by = s == MapSide::Left ? SkPoint{50, 0} : s == MapSide::Right ? SkPoint{-50, 0} : SkPoint{0, 50};
      drag(g, g + by);
      check(std::fabs((M->column() ? M->winRect().width() - m.width() : M->winRect().height() - m.height()) - 50) < 1.5f, name + ": its edge makes it larger");
      check(P.number(M->column() ? "layout.mapWidth" : "layout.mapHeight") == M->panelSize(), name + ": and the size is kept");
      drag(g + by, g);
      // hidden and back, the way the bottom one goes
      click(mid(A->mapHandle()));
      settle(0.5);
      check(!A->mapShown() && M->hidden() && !P.flag("layout.map") && !A->mapHandle()->hidden(), name + ": a click on its tab hides it, the tab stays");
      away();
      settle(0.5);
      if (M->column()) {
        const SkRect full = A->timeline()->winRect();
        check(full.width() > t.width() + 290, name + ": the tracks have all the room");
        const SkPoint rest{s == MapSide::Left ? 2.f : 1498.f, full.top() + 60};
        ptr(PointerEvent::Move, rest);
        settle(0.7);
        check(A->mapUp() && !M->hidden() && A->timeline()->winRect() == full && std::fabs(M->winRect().width() - m.width()) < 2 && std::fabs(M->winRect().height() - m.height()) < 2, name + ": it comes up at its edge and moves nothing");
        window("side-" + name + "-peek");
        away();
        settle(0.5);
        check(!A->mapUp() && M->hidden(), name + ": and goes when the pointer leaves");
        window("side-" + name + "-hidden");
        ptr(PointerEvent::Move, {m.centerX(), 948});
        settle(0.7);
        check(!A->mapUp(), name + ": at the bottom nothing comes up");
        away();
      }
      click(mid(A->mapHandle()));
      check(A->mapSliding(), name + ": a click on the tab slides it in");
      settle(0.5);
      check(A->mapShown() && !A->mapSliding() && M->winRect() == m, name + ": it stands where it was");
      drag(g, g - SkPoint{by.x() * 30, by.y() * 6});
      check(!A->mapShown() && M->hidden(), name + ": dragged far past its smallest size it hides");
      A->toggleMap();
      away();
      settle(0.4);
      check(M->winRect() == m, name + ": and comes back in the size it had");
    }
    check(P.text("layout.order") == "map,arr,fx,tr", "over the tracks it is the first row in Settings, too");
    moveBy(M, 'L', "Bottom");
    check(P.text("layout.order") == "arr,fx,tr,map" && M->winRect() == foot && A->timeline()->winRect() == tracks0, "back at the bottom everything is as it was");

    // a column's pictures: moved by their dots, sized by the line between them
    moveBy(M, 'S', "Right");
    drag(mid(M->chipRows()[0]->children()[0].get()), {M->pane('F')->winRect().centerX(), M->pane('F')->winRect().centerY() + 20});
    check(M->order() == "FOWSL", "in a column a picture moves down by its dots (" + M->order() + ")");
    {
      const float s0 = M->pane('S')->winRect().height(), l0 = M->pane('L')->winRect().height(), y = M->pane('S')->winRect().bottom() - 2, x = M->pane('S')->winRect().centerX();
      drag({x, y}, {x, y - 30});
      check(std::fabs(M->pane('S')->winRect().height() - s0 + 30) < 2 && std::fabs(M->pane('L')->winRect().height() - l0 - 30) < 2, "and the line under one sizes the two beside it");
      const std::string kept = M->state();
      M->applyState(usual);
      settle(0.2);
      check(std::fabs(M->pane('S')->winRect().height() - s0) < 2, "the normal sizes");
      M->applyState(kept);
      check(M->state() == kept, "the heights are kept");
      M->applyState(usual);
    }

    // several at once: only where it is asked for
    menuOf(M, 'W');
    entry("Move the Map");
    window("menu-move");
    entry("Several Maps at once");
    away();
    settle(1);
    check(P.flag("layout.mapSeveral") && A->maps().size() == 2 && A->mapAt(MapSide::Left), "switched on in the menu, a second Map stands on the other side");
    if (A->maps().size() < 2) return 1;
    ui::ArrMapPanel* B = A->maps()[1];
    check(B->state() == M->state() && A->mapShown(B) && A->mapShown(), "it begins like the first one");
    B->stereo()->style = (ui::MapStereo::Style)2;
    B->show('O', false);
    settle(0.3);
    check(!B->shows('O') && M->shows('O') && P.text("map.others").find("off:O") != std::string::npos, "each has its own pictures, and they are kept");
    A->addMap(MapSide::Bottom);
    A->addMap(MapSide::Top);
    settle(3);
    check(A->maps().size() == 4 && !A->addMap(MapSide::Top), "one on each side, not more");
    window("several");
    {
      int n = 0;
      const auto t0 = std::chrono::steady_clock::now();
      for (int i = 0; i < 60; ++i) n += frame();
      std::printf("     four Maps while playing: %.1f ms a frame\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / std::max(1, n));
    }
    A->moveMap(M, MapSide::Left);
    settle(0.4);
    check(M->side() == MapSide::Left && B->side() == MapSide::Right && P.text("layout.mapSide") == "left", "moved onto another one the two change places");
    ui::ArrMapPanel *C = A->mapAt(MapSide::Bottom), *D = A->mapAt(MapSide::Top);
    click(mid(A->tabOf(C)));
    settle(0.5);
    check(!A->mapShown(C) && A->mapShown() && A->mapShown(B) && A->mapShown(D), "each tab hides its own Map");
    A->removeMap(D);
    away();
    settle(0.4);
    check(A->maps().size() == 3 && !A->mapAt(MapSide::Top) && D->hidden() && A->tabOf(D)->hidden(), "one is taken away, its tab with it");
    const std::string others = P.text("map.others");
    {  // the next start
      app.frame().prefs.save();
      TestHost h2;
      h2.dir = host.dir;
      AppCore two(h2, 0, false);
      ui::ArrangeScreen* Z = two.arrangement();
      check(Z->maps().size() == 3 && Z->mapDock().side == MapSide::Left && Z->mapAt(MapSide::Right) && !Z->mapAt(MapSide::Right)->shows('O') && !Z->mapShown(Z->mapAt(MapSide::Bottom)) && Z->otherMaps() == others,
            "the next start has the same Maps");
    }
    P.set("layout.mapSeveral", frame::Json(false));
    settle(0.5);
    check(A->maps().size() == 1 && B->hidden() && A->tabOf(B)->hidden() && A->mapShown(), "switched off in Settings there is one again");
    P.set("layout.mapSeveral", frame::Json(true));
    settle(0.5);
    check(A->maps().size() == 3 && A->mapShown(B) && !B->shows('O') && !A->mapShown(C), "switched on again the others are back as they were");
    P.set("layout.mapSeveral", frame::Json(false));
    P.set("layout.mapSide", frame::Json(std::string("bottom")));
    settle(0.5);
    check(M->winRect() == foot && A->timeline()->winRect() == tracks0, "and at the bottom everything is as it was");
    play(false);
    settle(9);
    int n = 0;
    for (int i = 0; i < 60; ++i) n += frame();
    check(n == 0, "stopped, nothing is drawn (" + std::to_string(n) + ")");
  }

  if (part("song")) {  // the song's picture is as wide as the song is long
    auto width = [&](int bars, bool automation, const std::string& name) {
      const std::string f = out + "/" + name + ".421";
      song::Song made;
      fm::Value v;
      fm::json::read(songOf(bars, automation), v, err);
      made.openValue(v, name);
      check(made.save(f, err) && app.openSong(f), "a song of " + std::to_string(bars) + " bars opens " + err);
      settle(0.6);
      A->locate(16);
      settle(0.3);
      shot(name);
      return M->pane('O')->winRect().width();
    };
    const float a = width(8, false, "short"), b = width(64, true, "middle"), c = width(100, true, "longer"), d = width(400, true, "long"), e = width(2000, true, "endless");
    std::printf("widths: %g %g %g %g %g of %g\n", a, b, c, d, e, M->winRect().width());
    check(a < b - 60 && b < c - 60 && c < d, "the longer the song, the wider its picture");
    check(d <= M->winRect().width() * 0.47f && std::fabs(d - e) < 1, "up to a limit that leaves room for the others");
    for (char k : std::string("WFSL")) check(M->pane(k)->winRect().width() >= 100, std::string(M->pane(k)->name()) + " keeps its room beside the longest song");
    check(app.openSong(out + "/middle.421"), "back to the 64 bars");
    settle(0.6);
    A->locate(16);
    settle(0.3);
    check(O->next() == "Build in 12 bars", "it says what comes next (" + O->next() + ")");
    const float end = O->geo().end;
    click(mid(M->chipRows()[0]->children()[3].get()));
    settle(0.3);
    check(!O->autoOn && O->geo().end > end + 8, "Auto off: the automation's strip gives its room to the song");
    click(mid(M->chipRows()[0]->children()[3].get()));
    settle(0.3);
    check(O->geo().end == end, "and on again");
    A->locate(62);
    settle(0.3);
    check(O->next() == "Build in 1 bar", "and counts down (" + O->next() + ")");
    A->locate(200);
    settle(0.3);
    check(O->next() == "Ends in 14 bars", "and where it ends (" + O->next() + ")");
    song::Song* S = A->song();
    int t = -1, q = -1;
    check(S->findClip("c60", t, q), "the last clip is there");
    A->sel = {"c60"};
    S->moveClips({{"c60", 400}}, false, false);
    A->edited(true);
    frame();
    const float w0 = M->pane('O')->winRect().width();
    settle(0.1);
    const float w1 = M->pane('O')->winRect().width();
    settle(0.6);
    const float w2 = M->pane('O')->winRect().width();
    check(w0 < w2 - 60 && w1 > w0 && w1 < w2, "the picture grows while the song gets longer, smoothly (" + std::to_string(w0) + " " + std::to_string(w1) + " " + std::to_string(w2) + ")");
    check(!O->recent().empty(), "and the place is marked as worked on");
  }

  if (part("pinch")) {  // as on a touch screen: fingers apart = closer (Ilja, 26 Dec 2026)
    auto pinch = [&](ui::View* v, float by) {
      const SkRect r = v->winRect();
      const float z = app.ui().zoom();
      app.pinch({r.centerX() * z, r.centerY() * z, by});
      settle(0.4);
    };
    ui::MapWave* V = M->wave();
    V->zoom = 2;
    pinch(V, 1.25f);
    check(std::fabs(V->zoom - 2.5) < 0.01, "the wave in the Map: fingers apart zoom in, as far as the fingers go (" + std::to_string(V->zoom) + ")");
    pinch(V, 0.8f);
    check(std::fabs(V->zoom - 2) < 0.01, "fingers together zoom out (" + std::to_string(V->zoom) + ")");
    const double p0 = A->view().ppb;
    pinch(O, 1.25f);
    const double p1 = A->view().ppb;
    check(p1 > p0 * 1.1, "the song in the Map zooms the same way");
    pinch(O, 0.8f);
    app.frame().prefs.set("arrange.pinchFlip", frame::Json(true));
    pinch(V, 1.25f);
    check(V->zoom < 1.7, "the setting turns the wave round (" + std::to_string(V->zoom) + ")");
    const double p2 = A->view().ppb;
    pinch(O, 1.25f);
    check(A->view().ppb < p2 / 1.1, "and the song");
    app.frame().prefs.reset("arrange.pinchFlip");
    const double db = A->song()->masterDb;
    std::function<ui::View*(ui::View*)> dial = [&](ui::View* v) -> ui::View* {
      if (v->hidden()) return nullptr;
      if (dynamic_cast<ui::MixerButton*>(v) && !v->winArea().isEmpty()) return v;
      for (auto& c : v->children()) if (ui::View* f = dial(c.get())) return f;
      return nullptr;
    };
    ui::View* b = dial(app.ui().root());
    check(b != nullptr, "the Mixer button is there");
    if (b) { pinch(b, 1.3f); check(A->song()->masterDb == db, "a pinch over a level does not turn it"); }
  }

  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
