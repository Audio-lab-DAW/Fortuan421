// Fortuan Native: the Mixer's Stage view over 421Thalamus (run by mixer_test.cpp with --only engine, where the app is built
// with the sound engine): what the picture says is what the engine plays. A sound dragged to the left is heard on the left
// while it is still held, another room and the test sound are heard, and the song stays as loud as it was.
#pragma once

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <thread>

#include "core/app_core.h"
#include "mixer/stage.h"
#include "song/engine.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkSurface.h"

namespace fn {

inline void stageEngineChecks(Host& host, const char* argv0, const std::string& songPath, const std::function<void(bool, const std::string&)>& check) {
  using SP = ui::StagePane;
  song::useThalamus(argv0);
  auto app = std::make_unique<AppCore>(host, 0, false);
  const int W = 1440, H = 900;
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  const auto t0 = std::chrono::steady_clock::now();
  const auto clock = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); };
  double el = 0, er = 0;  // the Master's sound since the last hear()
  const auto run = [&](double s, const std::function<bool()>& until = nullptr) {  // the app's clock runs with the real one: the engine plays in real time
    const double end = clock() + s;
    while (clock() < end) {
      const double now = clock();
      app->arrangement()->engine().poll();
      if (app->needsFrame(now)) app->draw(surf->getCanvas(), W, H, 1, now);
      app->frameDone({2.0, -1, 16.7});
      if (app->arrangement()) { const song::Meter& m = app->arrangement()->masterNow(); el += m.l * m.l; er += m.r * m.r; }
      if (until && until()) return true;
      const double left = 1 / 60. - (clock() - now);
      if (left > 0) std::this_thread::sleep_for(std::chrono::duration<double>(left));
    }
    return false;
  };
  const auto num = [](double v) { char b[32]; std::snprintf(b, sizeof b, "%.1f", v); return std::string(b); };
  struct Heard { double side, loud; };  // left against right in dB (above 0 = left), both together in dB
  const auto hear = [&](double s) { el = er = 0; run(s); return Heard{10 * std::log10((el + 1e-9) / (er + 1e-9)), 10 * std::log10((el + er) / (s * 60) + 1e-9)}; };
  run(.2);
  check(app->openSong(songPath), "the song opens with 421Thalamus");
  ui::ArrangeScreen* A = app->arrangement();
  song::Song* S = A->song();
  A->toggleMixer();
  ui::MixerPanel* M = A->mixer();
  M->setView(ui::MixerOpts::kStage);
  SP* P = M->stagePane();
  run(1);
  const auto press = [&](SkPoint q, PointerEvent::Kind k) { app->pointer({k, q.x(), q.y(), 0, 1, 0}); };
  const auto tap = [&](SP::What w, int i = -1) { const SkRect a = P->winRect(), r = P->partRect(w, i); const SkPoint q{a.left() + r.centerX(), a.top() + r.centerY()}; press(q, PointerEvent::Move); press(q, PointerEvent::Down); press(q, PointerEvent::Up); };
  const auto ball = [&](int t) { const SkRect a = P->winRect(); const SP::Seen s = P->seen(t); return SkPoint{a.left() + s.at.x(), a.top() + s.at.y()}; };

  // a sound that plays all along
  int k = -1;
  for (size_t i = 0; i < S->tracks.size(); ++i) if (S->tracks[i].name == "Lead") k = (int)i;
  check(k >= 0, "the test song has a Lead");
  if (k < 0) return;
  double from = 0;
  for (const auto& c : S->tracks[(size_t)k].clips) if (!c.mute && c.len >= 8) { from = c.start; break; }
  S->setTrackFlag(k, "solo", true);
  A->edited(true);
  A->locate(from);
  A->togglePlay();
  check(run(6, [&] { return A->masterNow().l > .003f; }), "the song plays, one sound alone");
  const Heard off = hear(3);
  tap(SP::SpaceSw);
  run(1);
  A->locate(from);
  run(.5);
  const Heard on = hear(3);
  check(P->spaceOn() && std::fabs(on.loud - off.loud) < 3, "Space on: about as loud as before (" + num(off.loud) + ", then " + num(on.loud) + " dB)");

  P->setCam(ui::RoomCam::Top);
  for (int i = 0; i < 24; ++i) {  // to where no other ball lies on it
    S->movePlace(k, 1.1 * std::sin(i * .2618), 1.1 * std::cos(i * .2618), 0, false);
    A->edited(true);
    run(.6);
    const SP::Seen me = P->seen(k);
    bool free = true;
    for (int o = 0; o < (int)S->tracks.size(); ++o) if (const SP::Seen b = P->seen(o); o != k && b.track == o) free = free && std::hypot(b.at.x() - me.at.x(), b.at.y() - me.at.y()) > b.r + me.r;
    if (free) break;
  }
  const SkPoint q = ball(k);
  const SkRect a = P->winRect();
  const SkPoint you{a.left() + P->youAt().x(), a.top() + P->youAt().y()};
  const auto pull = [&](SkPoint f, SkPoint t) { for (int i = 1; i <= 10; ++i) { press({f.x() + (t.x() - f.x()) * i / 10, f.y() + (t.y() - f.y()) * i / 10}, PointerEvent::Move); run(.03); } };
  const float d = std::max(60.f, std::hypot(q.x() - you.x(), q.y() - you.y()));
  press(q, PointerEvent::Move);
  press(q, PointerEvent::Down);
  check(P->picked() == k, "a press takes that sound's ball");
  const SkPoint l{you.x() - d, you.y() - 2}, r{you.x() + d, you.y() - 2};
  pull(q, l);
  run(.4);
  A->locate(from);
  run(.3);
  const Heard left = hear(1.5);
  check(left.side > 2, "dragged to the left and still held: heard on the left (" + num(left.side) + " dB)");
  pull(l, r);
  run(.4);
  const Heard right = hear(1.5);
  check(right.side < -2, "then to the right: heard on the right (" + num(right.side) + " dB)");
  press(r, PointerEvent::Up);
  run(1);
  const Heard kept = hear(1.5);
  check(kept.side < -2 && S->place(k).x > 0.3, "let go: it stays there, in the song too (" + num(kept.side) + " dB)");
  A->togglePlay();
  run(4, [&] { return A->masterNow().l < 1e-4f && A->masterNow().r < 1e-4f; });

  // the test sound, while the song stands; no meter shows it, but the engine says where it is heard
  double x0 = 0, x1 = 0, y = 0, z = 0;
  const bool silent = !A->engine().roomTestWhere(x0, y, z);
  tap(SP::RoundSw);
  tap(SP::TestB);
  const bool plays = run(3, [&] { return A->engine().roomTestWhere(x0, y, z); });
  run(1.5);
  const bool still = A->engine().roomTestWhere(x1, y, z);
  check(silent && plays && still && P->testing() && std::fabs(x1 - x0) > .3, "the test sound goes round while the song stands (" + num(x0) + " m, then " + num(x1) + " m to the right)");
  M->setView(ui::MixerOpts::kConsole);
  check(run(5, [&] { return !A->engine().roomTestWhere(x1, y, z); }) && !P->testing(), "it stops with the Stage");
  app.reset();
}

}  // namespace fn
