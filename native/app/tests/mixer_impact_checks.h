// Fortuan Native: the performance impact of the channels (mixer/impact.cpp), checked on the open Mixer with the test song
// and made-up times (included by mixer_test.cpp; alone: --only impact): what a channel shows, a folded group, a frozen
// track, the Master, the menus behind them and behind the arrow beside CPU, and that nothing is read while nobody looks.
// impactEngineChecks: the same over 421Thalamus, with its real times (--only impactEngine).
#pragma once

#include <cmath>
#include <string>
#include <vector>

#include "arrange/frame_bars.h"
#include "mixer/strip_draw.h"
#include "mixer_compare_checks.h"

namespace fn {

inline void impactShot(AppCore& app, const std::string& path, SkRect r, double now) {  // a part of the window at twice the size
  auto s = SkSurfaces::Raster(SkImageInfo::MakeN32Premul((int)std::ceil(r.width() * 2), (int)std::ceil(r.height() * 2), SkColorSpace::MakeSRGB()));
  const SkSize z = app.ui().size();
  auto all = SkSurfaces::Raster(SkImageInfo::MakeN32Premul((int)z.width() * 2, (int)z.height() * 2, SkColorSpace::MakeSRGB()));
  app.draw(all->getCanvas(), (int)z.width() * 2, (int)z.height() * 2, 2, now, true);
  s->getCanvas()->drawImage(all->makeImageSnapshot(), -r.left() * 2, -r.top() * 2);
  SkPixmap pm;
  s->peekPixels(&pm);
  SkFILEWStream f(path.c_str());
  SkPngEncoder::Encode(&f, pm, {});
}

inline void mixerImpactChecks(MixRig& R) {
  using Load = ui::Impact::Load;
  AppCore& app = R.app;
  ui::ArrangeScreen* A = R.A;
  ui::MixerPanel* M = R.M;
  song::Song* S = R.S;
  auto check = R.check;
  auto st = [&](int i) { return M->strips()[(size_t)i]; };
  auto at = [](ui::View* v, const SkRect& r) { const SkRect w = v->winRect(); return SkPoint{w.left() + r.centerX(), w.top() + r.centerY()}; };
  auto closeAll = [&] { for (int i = 0; i < 8 && app.ui().topLayer(); ++i) { app.key({true, false, Key::Escape, 0}); R.frame(); } R.settle(0.05); };
  std::function<ui::View*(ui::View*, const std::string&)> find = [&](ui::View* v, const std::string& t) -> ui::View* {
    if (!v) return nullptr;
    for (auto& k : v->children()) {
      if (k->hidden()) continue;
      if (k->describe().rfind(t, 0) == 0) return k.get();
      if (ui::View* r = find(k.get(), t)) return r;
    }
    return nullptr;
  };
  auto pic = [&](const std::string& n, ui::View* v) { impactShot(app, R.out + "/" + n + ".png", v ? v->winRect().makeOutset(10, 10) : SkRect::MakeSize(app.ui().size()), app.ui().now()); R.shot("impact-1x"); };  // (then the test's own surface is up to date again)
  const ui::MixerOpts keep = M->opts;
  const auto keepRead = M->impact.read;
  const auto keepGaps = M->impact.gaps;
  const auto keepCpu = A->cpuMeter()->read;

  // three channels with effects, and an own number for every track
  std::vector<int> fxT;
  int grp = -1;
  for (size_t i = 0; i < S->tracks.size(); ++i) {
    const song::Track& t = S->tracks[i];
    if (!t.group && !t.bus && !t.hidden && !t.fx.empty() && t.fx[0].on && !t.frozen) fxT.push_back((int)i);
    if (t.kind == "group" && !t.hidden && grp < 0 && i + 2 < S->tracks.size() && S->tracks[i + 1].depth > t.depth) grp = (int)i;
  }
  check(fxT.size() >= 3 && grp >= 0, "the song has channels with effects, and a group");
  if (fxT.size() < 3 || grp < 0) return;
  const int a = fxT[0], b = fxT[1], q = fxT[2];
  double heavy = 48;
  int asked = 0;
  M->impact = ui::Impact();
  M->impact.read = [&](std::map<std::string, Load>& out) {
    ++asked;
    for (size_t i = 0; i < S->tracks.size(); ++i) {
      Load l;
      const song::Track& t = S->tracks[i];
      l.inst = t.group || t.bus ? 0 : 0.3 + (i * 7 % 11) * 0.25;
      l.rest = 0.1;
      if ((int)i == a) l.inst = 12;
      if ((int)i == b) l.inst = 2;
      l.pct = l.inst + l.rest;
      for (size_t k = 0; k < t.fx.size(); ++k) {
        const double v = k ? 0.2 : (int)i == a ? heavy - 12.1 : (int)i == b ? 18 : 0.4;
        l.fx.push_back({t.fx[k].id, v});
        l.pct += v;
      }
      l.frozen = (int)i == q;
      out[t.id] = l;
    }
    return true;
  };
  long long gapsNow = 5;
  M->impact.gaps = [&] { return gapsNow; };
  A->cpuMeter()->read = [] { return 41.0; };
  A->cpuMeter()->set(41);

  // ---- off: nothing is asked for, nothing takes room
  check(!keep.impact, "it is off at first");
  R.settle(0.2);
  A->play(0);
  R.settle(1.5);
  A->stop();
  R.settle(3);
  std::printf("     off, the whole window: %d pixels differ\n", R.redrawDiff());
  A->play(0);
  R.settle(1.5);
  check(asked == 0 && st(a)->impactRect().isEmpty(), "off: the engine is not asked, no channel gives room for it");
  // ---- the arrow beside CPU
  ui::CpuMeter* cpu = A->cpuMeter();
  auto arrow = [&] { const SkPoint p = at(cpu, cpu->arrowRect()); R.click(p.x(), p.y(), 1, 0); R.settle(0.2); return app.ui().topLayer(); };
  ui::View* menu = arrow();
  check(menu && find(menu, "CPU: 41%") && find(menu, "Heaviest tracks") && find(menu, S->tracks[(size_t)a].name), "the arrow beside CPU opens a menu with the load and the heaviest tracks");
  bool every = menu != nullptr;
  for (const char* n : {"Performance impact in the Mixer", "Buffer", "Processing threads", "Low latency mode", "Freeze heavy tracks", "Frame limit", "Mixer levels", "Lightest look", "CPU and frame box", "CPU per track", "Performance settings"})
    if (!find(menu, n)) { every = false; std::printf("     missing: %s\n", n); }
  check(every, "and every setting that matters for it");
  pic("impact-cpu-menu", nullptr);
  if (ui::View* m = find(menu, "Performance impact in the Mixer")) { const SkRect r = m->winRect(); R.click(r.centerX(), r.centerY(), 1, 0); }
  R.settle(0.3);
  check(M->opts.impact && app.frame().prefs.flag("mixer.impact"), "its switch turns the performance impact on, and Settings knows");
  closeAll();
  {
    const SkPoint p = at(cpu, SkRect::MakeXYWH(4, 4, 20, 20));
    R.click(p.x(), p.y(), 1, 1);
    R.settle(0.2);
    check(app.ui().topLayer() && find(app.ui().topLayer(), "Heaviest tracks"), "a right-click on the number opens the same menu");
    closeAll();
  }

  // ---- what a channel shows
  R.settle(4);
  asked = 0;
  R.settle(3);
  check(asked >= 5 && asked <= 7, "on: read twice a second (" + std::to_string(asked) + " in 3 s)");
  const auto &sa = st(a)->impactShown(), &sb = st(b)->impactShown(), &sq = st(q)->impactShown();
  check(!st(a)->impactRect().isEmpty() && st(a)->impactRect().bottom() <= st(a)->bounds().bottom(), "every channel has its place for it");
  std::printf("     %s '%s' %.0f/%.0f, %s '%s' %.0f/%.0f\n", sa.pct.c_str(), sa.name.c_str(), sa.inst, sa.fx, sb.pct.c_str(), sb.name.c_str(), sb.inst, sb.fx);
  check(sa.heat == 2 && sb.heat == 1, "a heavy channel is red, a middling one yellow");
  check(sa.name == ui::fxShortName(S->tracks[(size_t)a].fx[0].type), "it names the device that needs the most");
  check(sa.fx >= st(a)->impactRect().width() - 1 && sb.fx > 3 && sb.fx < sa.fx * 0.6f, "the heaviest channel fills its bar, the others are as long as they are heavy");
  check(sa.inst > 5 && sa.inst < sa.fx, "the instrument's part of the bar is told apart");
  check(sq.frozen && sq.name == "Frozen", "a track that plays a recording says so");
  check(st(a)->impactHint().find("Instrument") != std::string::npos, "under the pointer the same in words: " + st(a)->impactHint());
  const int d0 = st(b)->impactDraws;
  R.settle(2);
  check(st(b)->impactDraws == d0, "a channel whose numbers stay is not drawn again");
  A->stop();
  R.settle(3);
  {  // its own places: what the frames drew bit by bit equals a full redraw (the rest of the window has checks of its own)
    std::vector<SkColor> was;
    const auto look = [&](const std::function<void(SkColor)>& f) {
      for (ui::MixerStrip* s : {st(a), st(b), st(q), M->master()}) {
        const SkRect w = s->winRect(), r = s->impactRect().makeOffset(w.left(), w.top());
        for (int y = (int)r.top(); y < (int)r.bottom(); ++y) for (int x = (int)r.left(); x < (int)r.right(); ++x) f(R.px(x, y));
      }
    };
    look([&](SkColor c) { was.push_back(c); });
    std::printf("     the whole window: %d pixels differ\n", R.redrawDiff());
    size_t i = 0;
    int diff = 0;
    look([&](SkColor c) { diff += c != was[i++]; });
    check(diff == 0, "what was drawn bit by bit equals a full redraw (" + std::to_string(diff) + ")");
  }
  R.settle(1);
  asked = 0;
  R.settle(3);
  check(asked <= 1, "a standing song: nothing is read (" + std::to_string(asked) + ")");
  check(st(a)->impactShown().pct != "\u2013", "and the numbers stay to be read");
  pic("impact-mixer", M);

  // ---- a click: the devices from heavy to light
  auto open = [&](ui::MixerStrip* s) { const SkPoint p = at(s, s->impactRect()); R.click(p.x(), p.y(), 1, 0); R.settle(0.2); return app.ui().topLayer(); };
  M->selectOnly(a);
  R.settle(0.3);
  menu = open(st(a));
  check(menu && find(menu, S->tracks[(size_t)a].name + ": ") && find(menu, "Clips, volume, pan and sends") && find(menu, "Freeze this track"), "a click lists what is in the channel, and offers to freeze it");
  pic("impact-menu", M);
  closeAll();
  menu = open(M->master());
  check(menu && find(menu, "Sound engine: 41%") && find(menu, "Heaviest tracks"), "on the Master: the whole load and the heaviest tracks");
  closeAll();

  // ---- the Master warns of gaps
  A->play(0);
  gapsNow += 3;
  R.settle(1.2);
  check(M->master()->impactShown().gaps && M->master()->impactShown().name == "3 gaps", "the Master says that the sound had gaps");
  pic("impact-gaps", M);
  R.settle(12);
  check(!M->master()->impactShown().gaps && M->master()->impactShown().pct == "41%", "and forgets them after ten seconds without one");

  // ---- the other views, and a folded group
  const std::string gid = S->tracks[(size_t)grp].id;
  double sum = 0;
  for (int i = grp; i < (int)S->tracks.size() && (i == grp || S->tracks[(size_t)i].depth > S->tracks[(size_t)grp].depth); ++i) sum += M->impact.of(S->tracks[(size_t)i].id)->pct;
  const bool folded = S->tracks[(size_t)grp].fold;
  if (!folded) { M->foldLater(grp); R.settle(1); }
  check(S->tracks[(size_t)grp].fold && std::fabs(M->impactPct(grp) - sum) < 0.5, "a folded group stands for everything in it");
  menu = open(st(grp));
  check(menu && find(menu, "The group itself"), "and its list names its channels");
  closeAll();
  if (!folded) { M->foldLater(S->trackIndex(gid)); R.settle(1); }
  M->opts.meters = true;
  M->optsChanged();
  R.settle(1);
  check(!st(a)->impactRect().isEmpty() && st(a)->impactShown().heat == 2, "the Level meters view has it too");
  pic("impact-levels", M);
  M->opts.meters = false;
  M->setView(ui::MixerOpts::kFocus);
  R.settle(1);
  check(!st(a)->impactRect().isEmpty(), "and the thin channels of the Focus view");
  pic("impact-focus", M);
  M->setView(ui::MixerOpts::kConsole);
  M->opts.nameLow = true;
  M->optsChanged();
  R.settle(1);
  check(st(a)->impactRect().bottom() <= st(a)->nameRect().top(), "names at the foot: it stands over them");
  M->opts.nameLow = false;

  // ---- hidden: nothing is read; the switch in the Mixer's own menu goes off again
  A->toggleMixer();
  R.settle(0.6);
  asked = 0;
  R.settle(2);
  check(asked == 0, "a closed Mixer reads nothing");
  A->toggleMixer();
  A->stop();
  M->opts = keep;
  M->optsChanged();
  R.settle(0.5);
  check(st(a)->impactRect().isEmpty() && !app.frame().prefs.flag("mixer.impact"), "off again: the room goes back to the levels");
  M->impact = ui::Impact();
  M->impact.read = keepRead;
  M->impact.gaps = keepGaps;
  cpu->read = keepCpu;
}

}  // namespace fn
