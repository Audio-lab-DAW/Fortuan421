// Fortuan Native (task LGT): headless checks of the light of lit buttons (class Lit, core/ui/materials.h).
//   fortuan_native_light_test --out DIR [--song FILE]   (exit code 0 = every check passed; retina PNGs in DIR)
// Mute and Solo on a track and in the Mixer light the buttons next to them, the light goes when they go off, the
// transport buttons neither shine nor catch light, idle draws nothing, partial frames equal a full redraw.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "core/ui/materials.h"
#include "devices/dock.h"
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
}  // namespace

int main(int argc, char** argv) {
  std::string out = "light-out", songPath = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
  for (int i = 1; i + 1 < argc; i += 2) {
    std::string a = argv[i];
    if (a == "--out") out = argv[i + 1];
    else if (a == "--song") songPath = argv[i + 1];
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::create_directories(out + "/state");
  for (auto& e : fs::directory_iterator(out + "/state")) fs::remove_all(e.path());
  song::setSimMeters(true);
  ui::Lit::darkKeep = true;
  TestHost host;
  host.dir = out + "/state";
  const int K = 2, W = 1440 * K, H = 900 * K;  // a retina screen
  AppCore app(host, 0, false);
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  double now = 0;
  auto frame = [&] {
    now += 1 / 60.0;
    if (!app.needsFrame(now)) return false;
    app.draw(surf->getCanvas(), W, H, K, now);
    app.frameDone({1, -1, 1000 / 60.0});
    return true;
  };
  auto settle = [&](double s) { for (double t = 0; t < s; t += 1 / 60.0) frame(); };
  auto grab = [&](bool full) {
    if (full) app.draw(surf->getCanvas(), W, H, K, now, true);
    SkBitmap b;
    b.allocPixels(surf->imageInfo());
    surf->readPixels(b.pixmap(), 0, 0);
    return b;
  };
  auto shot = [&](const std::string& name) {
    SkBitmap b = grab(true);
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, b.pixmap(), {});
  };
  auto click = [&](SkRect r) {
    app.pointer({PointerEvent::Move, r.centerX(), r.centerY()});
    app.pointer({PointerEvent::Down, r.centerX(), r.centerY(), 0, 1, 0});
    app.pointer({PointerEvent::Up, r.centerX(), r.centerY(), 0, 1, 0});
    app.pointer({PointerEvent::Move, 700, 5});
    settle(0.2);
  };
  // the strongest colour change inside r (window points) between two pictures, 0..255
  auto change = [&](const SkBitmap& a, const SkBitmap& b, SkRect r) {
    int m = 0;
    for (int y = int(r.top() * K); y < int(r.bottom() * K); ++y)
      for (int x = int(r.left() * K); x < int(r.right() * K); ++x) {
        if (x < 0 || y < 0 || x >= W || y >= H) continue;
        SkColor p = a.getColor(x, y), q = b.getColor(x, y);
        m = std::max({m, std::abs(int(SkColorGetR(p)) - int(SkColorGetR(q))), std::abs(int(SkColorGetG(p)) - int(SkColorGetG(q))),
                      std::abs(int(SkColorGetB(p)) - int(SkColorGetB(q)))});
      }
    return m;
  };
  auto samePicture = [&](const std::string& what) {
    SkBitmap p = grab(false), f = grab(true);
    int diff = 0;
    SkIRect box = SkIRect::MakeEmpty();
    for (int y = 0; y < H; ++y)
      for (int x = 0; x < W; ++x)
        if (*p.getAddr32(x, y) != *f.getAddr32(x, y)) {
          // one step of 255 is the rounding between a light drawn by the shader and the same light kept as a picture
          const SkColor a = p.getColor(x, y), b = f.getColor(x, y);
          if (std::abs(int(SkColorGetR(a)) - int(SkColorGetR(b))) <= 1 && std::abs(int(SkColorGetG(a)) - int(SkColorGetG(b))) <= 1 &&
              std::abs(int(SkColorGetB(a)) - int(SkColorGetB(b))) <= 1) continue;
          ++diff;
          box.join(SkIRect::MakeXYWH(x, y, 1, 1));
        }
    if (diff) std::printf("     differing pixels in %d,%d - %d,%d\n", box.left(), box.top(), box.right(), box.bottom());
    check(diff < W * H / 1000, what + ": partial frames equal a full redraw (" + std::to_string(diff) + " pixels differ)");
  };
  auto idle = [&](const std::string& what) {
    settle(1);
    int n = 0;
    for (int i = 0; i < 30; ++i) n += frame();
    check(n == 0, what + ": nothing is drawn while nothing changes (" + std::to_string(n) + " frames)");
  };

  settle(0.3);
  check(app.openSong(songPath), "Fractals opens");
  ui::ArrangeScreen* A = app.arrangement();
  settle(0.6);
  song::Song* S = A->song();
  ui::ArrHeaders* hd = A->headers();
  auto onTrack = [&](int t, int which) { SkRect w = hd->winRect(); return hd->buttonRect(t, which).makeOffset(w.x(), w.y()); };
  app.pointer({PointerEvent::Move, 700, 5});
  settle(0.2);

  // ---- tracks
  SkBitmap off = grab(true);
  click(onTrack(1, 0));
  click(onTrack(2, 1));
  check(S->tracks[1].mute && S->tracks[2].solo, "Mute on track 2 and Solo on track 3 are on");
  shot("tracks");
  SkBitmap on = grab(true);
  int m = change(off, on, onTrack(1, 1)), s = change(off, on, onTrack(2, 0)), rec = change(off, on, onTrack(2, 2));
  check(m >= 40, "a lit Mute lights the Solo button next to it (" + std::to_string(m) + " of 255)");
  check(s >= 40 && rec >= 40, "a lit Solo lights Mute and record next to it (" + std::to_string(s) + ", " + std::to_string(rec) + ")");
  SkRect lamp = onTrack(2, 1);  // the Solo: a muted track's header is grey as a whole
  int glow = change(off, on, SkRect::MakeXYWH(lamp.left() + 3, lamp.top() - 3, lamp.width() - 6, 2.5f));
  // no glow at all (Ilja, 24 Dec 2026): a lit button lights the buttons beside it and nothing of the header around it
  check(glow <= 2, "it does not glow on the header around it (" + std::to_string(glow) + ")");
  {  // light that lands on a button stays inside it: nothing changes on the header just outside the Mute button beside the lit Solo
    SkRect nb = onTrack(2, 0);
    const int spill = change(off, on, SkRect::MakeXYWH(nb.left() + 3, nb.bottom() + 0.5f, nb.width() - 6, 2));
    check(spill <= 6, "the light a button catches has no glow of its own (" + std::to_string(spill) + ")");
  }
  samePicture("tracks");
  idle("tracks");
  click(onTrack(1, 0));
  click(onTrack(2, 1));
  check(change(off, grab(true), onTrack(1, 1)) <= 2 && change(off, grab(true), onTrack(2, 0)) <= 2, "off again: the light is gone");
  samePicture("tracks, off again");
  // R (Read): its light goes when it is switched off (it stayed: the lamp followed the lanes, not the button). In the flat
  // theme R is a sign without a box: its colour says that it is on, and it lights nothing beside it.
  const std::string look = app.frame().prefs.text("look.theme");
  for (const char* id : {"classic", "dark"}) {
    app.frame().prefs.set("look.theme", frame::Json(std::string(id)));
    settle(0.6);
    const bool flat = std::string(id) == "dark";
    const std::string in = std::string(" (") + id + ")";
    SkRect r = onTrack(1, 4), beside = onTrack(1, 3);  // the button beside it, which catches its light
    check(S->tracks[1].read, "R is on to start with" + in);
    SkBitmap rOn = grab(true);
    click(r);
    SkBitmap rOff = grab(true);
    const int g = change(rOn, rOff, beside);
    if (flat) check(!S->tracks[1].read && g <= 2 && change(rOn, rOff, r) >= 40, "R off: the sign changes its colour, nothing beside it does (" + std::to_string(g) + ")" + in);
    else check(!S->tracks[1].read && g >= 8, "R off: its light on the button beside it is gone at once (" + std::to_string(g) + ")" + in);
    samePicture("tracks, R off" + in);
    click(r);
    check(S->tracks[1].read && change(rOn, grab(true), r.makeOutset(ui::Lit::kHalo, ui::Lit::kHalo)) <= 2, "R on again: the same as before" + in);
    settle(8);  // the two notes about Read are gone again
  }
  app.frame().prefs.set("look.theme", frame::Json(look));
  settle(0.6);
  check(ui::Lit::stale == 0, "no button is drawn off while its lamp is on (" + std::to_string(ui::Lit::stale) + ")");
  // scrolled away: no light stays behind
  click(onTrack(2, 0));
  A->view().y0 += 90;
  A->viewChanged();
  settle(0.2);
  samePicture("tracks, scrolled");
  A->view().y0 -= 90;
  A->viewChanged();
  settle(0.2);
  click(onTrack(2, 0));

  // ---- the track strip beside the devices: record shines like Mute, Solo and phase (Ilja, 23 Dec 2026: it was drawn on without its light)
  {
    A->selectTrack(1);
    settle(0.4);
    dev::TrackStrip* st = app.devicesDock()->strip();
    auto part = [&](dev::TrackStrip::Part p) { SkRect w = st->winRect(); return st->rect(p).makeOffset(w.x(), w.y()); };
    auto above = [&](SkRect r) { return SkRect::MakeXYWH(r.left() + 3, r.top() - 2, r.width() - 6, 1.5f); };
    check(app.devicesDock()->track() == 1 && !part(dev::TrackStrip::Rec).isEmpty(), "the strip of track 2 shows beside its devices");
    for (auto [p, name] : {std::pair{dev::TrackStrip::Rec, "record"}, {dev::TrackStrip::Phase, "phase"}, {dev::TrackStrip::Mute, "Mute"}}) {
      off = grab(true);
      click(part(p));
      on = grab(true);
      const int g = change(off, on, above(part(p)));
      check(app.ui().materials().light.lampAt({part(p).centerX(), part(p).centerY()}) && g <= 2,
            std::string("the strip's ") + name + " is a lamp when it is on, without a glow (" + std::to_string(g) + ")");
      if (p == dev::TrackStrip::Rec) {
        const int nb = change(off, on, part(dev::TrackStrip::Solo));
        check(A->armed(S->tracks[1].id) && nb >= 20, "record is armed and lights Solo beside it (" + std::to_string(nb) + ")");
        shot("strip-record");
        samePicture("track strip, record on");
      }
      click(part(p));
      check(change(off, grab(true), part(p).makeOutset(ui::Lit::kHalo, ui::Lit::kHalo)) <= 2, std::string(name) + " off again: its light is gone");
    }
    check(!A->armed(S->tracks[1].id) && !S->tracks[1].mute, "the strip is as it was");
    samePicture("track strip, off again");
    // "=" beside Dry, A and B (Ilja, 26 Dec 2026: "on, but blue, but not casting any light")
    int k = -1;
    for (int i = 0; i < (int)S->tracks.size() && k < 0; ++i) if (!S->tracks[(size_t)i].fx.empty() && !S->tracks[(size_t)i].bus) k = i;
    A->selectTrack(k);
    settle(0.4);
    const SkRect eq = part(dev::TrackStrip::Even);
    auto isLamp = [&](SkRect r) { return app.ui().materials().light.lampAt({r.centerX(), r.centerY()}); };
    check(k >= 0 && !eq.isEmpty() && !isLamp(eq) && isLamp(part(dev::TrackStrip::A)), "a track with effects: A is on and a lamp, = is off and none");
    off = grab(true);
    click(eq);
    on = grab(true);
    const int nb = change(off, on, part(dev::TrackStrip::B));
    check(S->even.count(S->tracks[(size_t)k].id) > 0 && isLamp(eq) && nb >= 20, "= on is a lamp and lights B beside it (" + std::to_string(nb) + ")");
    std::printf("     = at %.0f,%.0f - %.0f,%.0f\n", eq.left(), eq.top(), eq.right(), eq.bottom());
    shot("strip-even");
    samePicture("track strip, = on");
    click(eq);
    check(!isLamp(eq) && change(off, grab(true), part(dev::TrackStrip::B)) <= 2, "= off again: its light is gone");
    A->selectTrack(1);
    settle(8);  // the note about = is gone again
  }

  // ---- the extra buttons of a grid layout (phase, mono, FX off ...) shine as Mute and Solo do
  {
    const ui::HdrLayout was = A->hdr.norm;
    ui::HdrLayout L = ui::HdrLayout::preset("all");
    L.show(ui::HpWrite, false);
    L.place(ui::HpPhase, {2, 2});  // on the third row in the place of automation write: the fourth does not fit a track of this height
    A->hdrChange(L, false);
    settle(0.3);
    auto grid = [&](int part) { SkRect w = hd->winRect(); return hd->gridRect(1, part).makeOffset(w.x(), w.y()); };
    check(A->hdrGrid(1) && !grid(ui::HpPhase).isEmpty(), "a layout with the phase button on every track");
    if (!grid(ui::HpPhase).isEmpty()) {
      const SkRect r = grid(ui::HpPhase);
      off = grab(true);
      click(r);
      on = grab(true);
      const fm::Value ph = S->value().get("tracks").at(1).get("phase");
      const int g = change(off, on, SkRect::MakeXYWH(r.left() + 2, r.top() - 2, r.width() - 4, 1.5f));
      check(ph.isBool() && ph.boolean() && app.ui().materials().light.lampAt({r.centerX(), r.centerY()}) && g <= 2,
            "phase on a track header is a lamp when it is on, without a glow (" + std::to_string(g) + ")");
      shot("tracks-phase");
      samePicture("tracks, phase on");
      click(r);
      check(change(off, grab(true), r.makeOutset(ui::Lit::kHalo, ui::Lit::kHalo)) <= 2, "phase off again: its light is gone");
    }
    A->hdrChange(was, false);
    settle(0.3);
    check(ui::Lit::stale == 0, "strip and grid layout: no button is drawn off while its lamp is on (" + std::to_string(ui::Lit::stale) + ")");
  }

  // ---- Mixer
  A->toggleMixer();
  settle(0.4);
  auto strip = [&](int i, bool solo) {
    ui::MixerStrip* q = A->mixer()->strips()[i];
    SkRect w = q->winRect();
    return (solo ? q->soloRect() : q->muteRect()).makeOffset(w.x(), w.y());
  };
  off = grab(true);
  click(strip(1, false));
  click(strip(2, true));
  click(strip(5, false));
  check(S->tracks[1].mute && S->tracks[2].solo && S->tracks[5].mute, "Mute and Solo in the Mixer are on");
  shot("mixer");
  on = grab(true);
  m = change(off, on, strip(1, true));
  s = change(off, on, strip(2, false));
  // (Ilja, 25 Dec 2026: the Mixer's buttons are flat, their shape always shows; a lit one does not shine on the next)
  check(m == 0 && s == 0, "a lit Mute or Solo in the Mixer leaves the button beside it as it is (" + std::to_string(m) + ", " + std::to_string(s) + ")");
  samePicture("Mixer");
  idle("Mixer");
  // the Master's listening buttons and the two mixes
  {
    auto tool = [&](ui::MixerStrip::Part p) {
      ui::MixerStrip* q = A->mixer()->master();
      SkRect w = q->winRect();
      return q->toolRect(p).makeOffset(w.x(), w.y());
    };
    // the strip just above a lit button: no glow falls on it
    auto glows = [&](const SkBitmap& a, const SkBitmap& b, SkRect r) { return change(a, b, SkRect::MakeXYWH(r.left() + 3, r.top() - 1.5f, r.width() - 6, 1)); };
    ui::MixerPanel* M = A->mixer();
    check(!tool(ui::MixerStrip::Mono).isEmpty() && M->mixButton(0) && M->mixButton(1), "the Master shows Mono, Dim and L/R; A and B are on the Mixer's pill");
    for (auto [p, name] : {std::pair{ui::MixerStrip::Mono, "Mono"}, {ui::MixerStrip::Dim, "Dim"}, {ui::MixerStrip::Swap, "L/R"}}) {
      off = grab(true);
      click(tool(p));
      const int g = glows(off, grab(true), tool(p));
      check(app.ui().materials().light.lampAt({tool(p).centerX(), tool(p).centerY()}) && g <= 2, std::string(name) + " is a lamp when it is on, without a glow (" + std::to_string(g) + ")");
      click(tool(p));
    }
    {  // A and B are lit buttons of the light engine on the pill: they light up, and are the same size lit and unlit
      const SkRect a = M->mixButton(0)->winRect(), b = M->mixButton(1)->winRect();
      off = grab(true);
      click(b);
      const int g = change(off, grab(true), b.makeInset(2, 2));
      check(M->mixAB() == 1 && g >= 20, "B lights up when its mix is on (" + std::to_string(g) + ")");
      auto& light = app.ui().materials().light;
      check(light.lampAt({b.centerX(), b.centerY()}) && !light.lampAt({a.centerX(), a.centerY()}), "B is a lamp then, and A is none");
      check(M->mixButton(0)->winRect() == a && M->mixButton(1)->winRect() == b, "A and B keep their size when they light up");
    }
    click(tool(ui::MixerStrip::Mono));
    click(tool(ui::MixerStrip::Dim));
    shot("mixer-master");
    samePicture("Mixer, Master buttons");
    click(tool(ui::MixerStrip::Mono));
    click(tool(ui::MixerStrip::Dim));
    click(M->mixButton(0)->winRect());
    {
      const SkRect a = M->mixButton(0)->winRect();
      check(app.ui().materials().light.lampAt({a.centerX(), a.centerY()}), "A on is a lamp");
    }
    // a send before the fader: the P at the end of its row
    int ret = -1;
    for (int i = 0; i < (int)S->tracks.size() && ret < 0; ++i) if (S->tracks[(size_t)i].kind == "return") ret = i;
    check(ret >= 0, "the song has a return");
    if (ret >= 0) {
      const std::string id = S->tracks[(size_t)ret].id;
      const bool sends0 = M->opts.sends;
      M->opts.sends = true;
      M->optsChanged();
      S->setSend(1, id, 0.5);
      M->commit(true);
      settle(0.4);
      ui::MixerStrip* q = M->strips()[1];
      const SkRect w = q->winRect(), r = q->sendRect(0).makeOffset(w.x(), w.y()), p = SkRect::MakeLTRB(r.right() - 13, r.top() + 2, r.right() - 1, r.bottom() - 2);
      auto lamp = [&] { return app.ui().materials().light.lampAt({p.centerX(), p.centerY()}); };
      const bool was = lamp();
      click(p);
      check(!was && lamp(), "a send's P on is a lamp, off it is none");
      std::printf("     P at %.0f,%.0f - %.0f,%.0f\n", p.left(), p.top(), p.right(), p.bottom());
      shot("mixer-send-pre");
      samePicture("Mixer, a send before the fader");
      click(p);
      check(!lamp(), "P off again: no lamp");
      M->opts.sends = sends0;
      M->optsChanged();
      settle(0.3);
    }
  }
  // the lightest look: no light at all
  const float pw = ui::LightEngine::power;
  ui::LightEngine::power = 0;
  uint64_t bands = app.ui().materials().light.bandsDrawn;
  grab(true);
  check(app.ui().materials().light.bandsDrawn == bands, "the lightest look draws no light");
  ui::LightEngine::power = pw;
  grab(true);
  // cost: the same full picture with and without light
  auto ms = [&] {
    double best = 1e9;
    for (int i = 0; i < 5; ++i) {
      auto t0 = std::chrono::steady_clock::now();
      app.draw(surf->getCanvas(), W, H, K, now, true);
      best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    }
    return best;
  };
  double lit = ms();
  bands = app.ui().materials().light.bandsDrawn;
  grab(true);
  const uint64_t perFull = app.ui().materials().light.bandsDrawn - bands;
  ui::LightEngine::power = 0;
  double dark = ms();
  ui::LightEngine::power = pw;
  std::printf("     full redraw %.1f ms with light, %.1f ms without, %d lit edges (CPU raster)\n", lit, dark, (int)perFull);
  // playing: meters move, the light is not drawn again unless a meter's box touches it
  grab(true);
  app.key({true, false, Key::Space, 0});
  settle(0.5);
  bands = app.ui().materials().light.bandsDrawn;
  int frames = 0;
  for (int i = 0; i < 60; ++i) frames += frame();
  const double per = double(app.ui().materials().light.bandsDrawn - bands) / std::max(1, frames);
  std::printf("     playing: %.1f lit edges a frame\n", per);
  samePicture("Mixer, playing");
  app.key({true, false, Key::Space, 0});
  settle(1.5);
  A->toggleMixer();
  settle(0.3);
  samePicture("Mixer closed again");

  // ---- the transport takes no part
  ui::View* gt = A->playButton()->parent();
  off = grab(true);
  ui::LightEngine::power = 0;
  on = grab(true);
  ui::LightEngine::power = pw;
  check(change(off, on, gt->winRect()) == 0, "no light on go to start, loop, stop, play and record");
  shot("closed");
  check(ui::Lit::stale == 0, "Mixer, devices, bars: no button is drawn off while its lamp is on (" + std::to_string(ui::Lit::stale) + ")");
  {  // and the other way round (Ilja, 26 Dec 2026: "make sure no buttons are missed"): a button drawn on is a lamp
    std::string who;
    for (const std::string& d : ui::Lit::darkLog) who += (who.empty() ? "" : "; ") + d;
    check(ui::Lit::dark == 0, "tracks, Mixer, devices, bars: every button drawn on is a lamp (" + std::to_string(ui::Lit::dark) + (who.empty() ? "" : ": " + who) + ")");
  }
  std::printf("%s: %d failed\n", gFails ? "FAILED" : "all good", gFails);
  return gFails ? 1 : 0;
}
