// Fortuan Native: the performance impact over 421Thalamus (mixer_test --only impactEngine): the engine's own times reach
// the channels, a device that is switched on shows up in its channel, and reading them does not disturb the sound.
#pragma once

#include <chrono>
#include <cmath>
#include <memory>
#include <string>
#include <thread>

#include "core/app_core.h"
#include "mixer/mixer.h"
#include "mixer_impact_checks.h"
#include "song/engine.h"

namespace fn {

template <class Host>
inline void impactEngineChecks(Host& host, const char* argv0, const std::string& songPath, const std::string& out, const std::function<void(bool, const std::string&)>& check) {
  song::useThalamus(argv0);
  auto app = std::make_unique<AppCore>(host, 0, false);
  const int W = 1440, H = 900;
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  const auto t0 = std::chrono::steady_clock::now();
  const auto clock = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); };
  const auto run = [&](double s) {  // the app's clock runs with the real one: the engine plays in real time
    const double end = clock() + s;
    while (clock() < end) {
      const double now = clock();
      app->arrangement()->engine().poll();
      if (app->needsFrame(now)) app->draw(surf->getCanvas(), W, H, 1, now);
      app->frameDone({2.0, -1, 16.7});
      const double left = 1 / 60. - (clock() - now);
      if (left > 0) std::this_thread::sleep_for(std::chrono::duration<double>(left));
    }
  };
  run(.2);
  check(app->openSong(songPath), "the song opens with 421Thalamus");
  ui::ArrangeScreen* A = app->arrangement();
  song::Song* S = A->song();
  A->toggleMixer();
  ui::MixerPanel* M = A->mixer();
  M->opts.impact = true;
  M->optsChanged();
  run(1);
  A->play(64);
  run(6);
  int with = 0, fx = 0;
  double sum = 0, top = 0;
  std::string first;
  for (const song::Track& t : S->tracks)
    if (const ui::Impact::Load* l = M->impact.of(t.id)) {
      ++with;
      sum += l->pct;
      double parts = l->inst + l->rest;
      for (auto& [id, v] : l->fx) {
        parts += v;
        bool known = false;
        for (const song::Fx& f : t.fx) known |= f.id == id;
        if (v > 0 && known) ++fx;
      }
      if (std::fabs(parts - l->pct) > 0.01) check(false, t.name + ": the parts make the whole");
      if (l->pct > top) { top = l->pct; first = t.name; }
    }
  std::printf("     %d tracks, %d effects at work, %.1f %% of a core together, the heaviest: %s %.1f %%; the CPU number %d\n", with, fx, sum, first.c_str(), top, A->cpuMeter()->value());
  check(with == (int)S->tracks.size(), "every track has its load");
  check(fx > 3 && top > 0.05 && sum < 1000, "the engine's times reach the channels, effect by effect");
  check(!M->strips()[0]->impactShown().pct.empty() && M->impact.reads > 5, "and are read while the song plays");
  impactShot(*app, out + "/impact-engine.png", SkRect::MakeSize(app->ui().size()), app->ui().now());
  double worst = 0;  // what a reading costs the UI
  std::map<std::string, song::Engine::TrackLoad> m;
  for (int i = 0; i < 20; ++i) { run(.05); const double a = clock(); A->engine().trackLoads(m); worst = std::max(worst, clock() - a); }
  std::printf("     a reading: %.3f ms at most\n", worst * 1000);
  check(worst < 0.005, "a reading is quick");
  A->stop();
  run(.5);
}

}  // namespace fn
