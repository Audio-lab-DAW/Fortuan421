// Fortuan Native: the Mixer's part 4, the live effect signs, checked on the open Mixer with the test song (included by
// mixer_test.cpp): a bar on an effect's tile for what it does right now, in the colour of what it does; the Master's
// Clipper over the top of its level; a Pro EQ whose bands react draws its curve live, small on its tile and large as the
// EQ curve picture; the switch; and that nothing of it costs anything while the song stands still.
#pragma once

#include <cmath>
#include <string>
#include <vector>

#include "mixer_compare_checks.h"
#include "mixer/strip_draw.h"
#include "json.h"
#include "song/engine.h"

namespace fn {

inline void mixerSignChecks(MixRig& R) {
  using MP = ui::MixerPanel;
  using Sg = song::Sign;
  AppCore& app = R.app;
  ui::ArrangeScreen* A = R.A;
  MP* M = R.M;
  song::Song* S = R.S;
  auto check = R.check;
  auto num = [](double v) { char b[32]; std::snprintf(b, sizeof b, "%.3f", v); return std::string(b); };
  auto space = [&] { app.key({true, false, Key::Space, 0}); };
  const ui::MixerOpts keep = M->opts;
  M->opts.pic = ui::MixerOpts::kWave;
  M->opts.signs = true;
  M->opts.meters = false;
  M->optsChanged();
  R.settle(0.2);

  // ------------------------------------------------------------------------------------------ what has which sign
  {
    using song::signOf;
    check(signOf("comp") == Sg::Down && signOf("side") == Sg::Down && signOf("gate") == Sg::Down && signOf("limit") == Sg::Down && signOf("duck") == Sg::Down,
          "a compressor, a side-chain, a gate, a limiter and a ducker turn the sound down: orange");
    check(signOf("eq") == Sg::Shape && signOf("delay") == Sg::Shape && signOf("tdelay") == Sg::Shape && signOf("reverb") == Sg::Shape, "a Pro EQ, the delays and the reverbs shape or add: blue");
    check(signOf("drive") == Sg::Drive && signOf("sat") == Sg::Drive && signOf("clip") == Sg::Clip, "Drive and Saturate are yellow, the Clipper red");
    check(signOf("util") == Sg::None && signOf("chorus") == Sg::None, "an effect that always does the same has no sign");
    const float c6[2] = {-6, 1}, cl[3] = {3, 0, 0}, loud[1] = {0.5f}, quiet[1] = {0.0001f}, eq[3] = {0, -3, 1};
    check(std::fabs(song::signAmount("comp", c6, 2) - 0.5f) < 0.01f && song::signAmount("comp", nullptr, 0) == 0, "6 dB down is half a bar");
    check(std::fabs(song::signAmount("clip", cl, 3) - 0.5f) < 0.01f, "a Clipper that cuts 3 dB off is half a bar");
    check(song::signAmount("delay", loud, 1) > 0.9f && song::signAmount("delay", quiet, 1) == 0, "a delay's bar is as long as its echoes are loud");
    check(std::fabs(song::signAmount("eq", eq, 3) - 0.5f) < 0.01f, "a Pro EQ's bar follows the band that moves most");
    const float half[2] = {0.5f, 0}, moved[2] = {1, 0.7f};
    check(signOf("shaper") == Sg::Down && signOf("ftsf") == Sg::Down && signOf("ftms") == Sg::Shape && signOf("shaper.move") == Sg::Shape && signOf("ftsf.move") == Sg::Shape,
          "LFO Shaper and Step FX turn the sound down, with other settings they shape it, as a Multi Shaper always does");
    check(std::fabs(song::reductionDb("shaper", half, 2) - 6.02f) < 0.01f && std::fabs(song::reductionDb("ftsf", half, 2) - 6.02f) < 0.01f && song::reductionDb("shaper", moved, 2) == 0,
          "their lowest gain becomes dB");
    check(std::fabs(song::signAmount("shaper", half, 2) - 0.5f) < 0.01f && song::signAmount("shaper.move", moved, 2) == 0.7f && song::signAmount("ftsf.move", moved, 2) == 0.7f &&
          song::signAmount("ftms", moved + 1, 1) == 0.7f, "and a filter, a pan or a step shows how far it is moved");
    check(ui::strip::signColor(Sg::Down) == SkColorSetRGB(0xff, 0x9a, 0x3d) && ui::strip::signColor(Sg::Shape) == SkColorSetRGB(0x4c, 0x8d, 0xff) &&
          ui::strip::signColor(Sg::Drive) == SkColorSetRGB(0xf5, 0xc8, 0x4c) && ui::strip::signColor(Sg::Clip) == SkColorSetRGB(0xff, 0x4b, 0x4b), "the four colours of the design");
  }

  // a channel with a Pro EQ only gets Drive, a Delay and a second Pro EQ with a band that reacts
  int k = -1;
  for (size_t i = 0; i < S->tracks.size() && k < 0; ++i)
    if (!M->strips()[i]->hidden() && S->tracks[i].fx.size() == 1 && S->tracks[i].fx[0].type == "eq" && !M->strips()[i]->fxRect(0).isEmpty()) k = (int)i;
  int side = -1, comp = -1;
  for (size_t i = 0; i < S->tracks.size(); ++i) {
    if (M->strips()[i]->hidden()) continue;
    for (auto& f : S->tracks[i].fx) {
      if (f.on && f.type == "side" && side < 0) side = (int)i;
      if (f.on && f.type == "comp" && comp < 0) comp = (int)i;
    }
  }
  check(k >= 0 && comp >= 0, "the test song has a channel with a Pro EQ only and one with a compressor in view");
  if (k < 0 || comp < 0) return;
  ui::MixerStrip* ks = M->strips()[(size_t)k];
  check(ks->signView(0) == nullptr && ks->liveEqs() == 0, "a Pro EQ that stands still has no sign");
  const size_t undo0 = S->history().undoSteps().size();
  if (const ui::FxInfo* d = ui::fxInfo("drive")) S->addFx(k, "drive", d->defaults);
  if (const ui::FxInfo* d = ui::fxInfo("delay")) S->addFx(k, "delay", d->defaults);
  {
    fm::Value v;
    std::string err;
    fm::json::read(R"({"id":"sgneq001","type":"eq","on":true,"p":{"out":0,"bands":[{"t":"peaking","f":400,"g":3,"q":1,"on":true,"sl":12,"pl":"st"},)"
                   R"({"t":"peaking","f":2500,"g":-2,"q":1.2,"on":true,"sl":12,"pl":"st","dyn":true,"dr":-6,"th":-30}]}})", v, err);
    S->insertFx(k, v);
  }
  M->commit(true);
  R.settle(0.3);
  const std::vector<song::Fx>& fx = S->tracks[(size_t)k].fx;
  check(fx.size() == 4 && fx[1].type == "drive" && fx[2].type == "delay" && fx[3].type == "eq", "Drive, a Delay and a reacting Pro EQ were added");
  if (fx.size() != 4) return;

  // ------------------------------------------------------------------------------------------ the bars
  auto bar = [&](ui::MixerStrip* s, int i) { return s->signView(i); };
  check(!bar(ks, 0) && bar(ks, 1) && bar(ks, 2) && bar(ks, 3), "the three have a sign, the still Pro EQ none");
  check(ks->liveEqs() == 1, "the reacting Pro EQ is followed");
  if (!bar(ks, 1) || !bar(ks, 2) || !bar(ks, 3)) return;
  {
    bool in = true;
    for (int i = 1; i <= 3; ++i) {
      const SkRect t = ks->fxRect(i), b = bar(ks, i)->frame();
      in &= b.left() >= t.left() + 3 && b.right() <= t.right() - 3 && std::fabs(b.bottom() - t.bottom()) < 0.01f && std::fabs(b.height() - 2) < 0.01f;
    }
    check(in, "each bar runs along the lower edge of its tile, 2 points high, between the round corners");
  }
  int comps = 0, wrong = 0;
  for (size_t i = 0; i < S->tracks.size(); ++i) {
    ui::MixerStrip* s = M->strips()[i];
    if (s->hidden()) continue;
    for (size_t j = 0; j < S->tracks[i].fx.size(); ++j) {
      const song::Fx& f = S->tracks[i].fx[j];
      if (s->fxRect((int)j).isEmpty()) continue;
      const bool want = f.on && song::signOf(f.type) != Sg::None && (f.type != "eq" || ((int)i == k && j == 3));
      comps += want;
      if ((bar(s, (int)j) != nullptr) != want) ++wrong;
    }
  }
  check(comps >= 4 && !wrong, "every effect in view that is on and has a sign shows it, no other does (" + std::to_string(comps) + " signs, " + std::to_string(wrong) + " wrong)");
  check(bar(ks, 1)->shownLevel() == 0 && bar(ks, 3)->shownLevel() == 0, "the bars are empty while the song stands still");
  R.settle(4.0);  // the held peaks of the checks before fall first
  {
    int drawn = 0;
    for (int i = 0; i < 90; ++i) drawn += R.frame();
    check(drawn == 0, "and nothing is drawn for them: the app rests (" + std::to_string(drawn) + " frames in 1.5 s)");
  }

  const int glyphs0 = ks->eqGlyphsDrawn, tiles0 = ks->tileRedraws;
  space();
  for (int i = 0; i < 50; ++i) R.frame();
  check(A->playing(), "the song plays");
  check(bar(ks, 1)->shownLevel() > 0.05f && bar(ks, 2)->shownLevel() > 0.05f && bar(ks, 3)->shownLevel() > 0.05f,
        "playing, the bars show how much each effect does (Drive " + num(bar(ks, 1)->shownLevel()) + ", Delay " + num(bar(ks, 2)->shownLevel()) + ", Pro EQ " + num(bar(ks, 3)->shownLevel()) + ")");
  ui::MixerStrip* cs = M->strips()[(size_t)comp];
  int ci = 0;
  while (S->tracks[(size_t)comp].fx[(size_t)ci].type != "comp") ++ci;
  check(bar(cs, ci) && bar(cs, ci)->shownLevel() > 0.05f, "a compressor's bar shows it compressing");
  check(ks->eqGlyphsDrawn > glyphs0, "the reacting Pro EQ's small curve moves with its band (" + std::to_string(ks->eqGlyphsDrawn - glyphs0) + " times in 50 frames)");
  check(ks->tileRedraws > tiles0, "a bar that moves redraws its tile only, not the channel (" + std::to_string(ks->tileRedraws - tiles0) + " such redraws in 50 frames)");
  if (R.redrawDiff) {
    const int diff = R.redrawDiff();
    check(diff < 1300, "what the playing frames drew equals a full redraw (" + std::to_string(diff) + " pixels differ)");
  }
  R.shot("mixer-signs");
  {
    auto first = [&](ui::MeterView* v) {  // the bar's first point
      const SkRect w = v->winRect();
      return R.px((int)std::floor(w.left() + 0.5f), (int)std::floor(w.top() + 0.5f));
    };
    auto r = [](SkColor c) { return (int)SkColorGetR(c); };
    auto g = [](SkColor c) { return (int)SkColorGetG(c); };
    auto b = [](SkColor c) { return (int)SkColorGetB(c); };
    const SkColor dr = first(bar(ks, 1)), dl = first(bar(ks, 2)), cp = first(bar(cs, ci));
    check(r(dr) > b(dr) + 80 && g(dr) > b(dr) + 60 && r(dr) - g(dr) < 80, "Drive's bar is yellow");
    check(b(dl) > r(dl) + 80, "the Delay's bar is blue");
    check(r(cp) > b(cp) + 80 && r(cp) > g(cp) + 50 && g(cp) > b(cp) + 30, "the compressor's bar is orange");
  }

  // ------------------------------------------------------------------------------------------ the Master's Clipper
  ui::MixerStrip* ms = M->master();
  int clip = -1;
  for (size_t j = 0; j < S->masterFx.size(); ++j) if (S->masterFx[j].on && S->masterFx[j].type == "clip") clip = (int)j;
  check(clip >= 0 && ms->cutView() != nullptr, "the Master has a Clipper, and its zone over the level");
  if (ui::MeterView* cv = ms->cutView()) {
    const SkRect lv = ms->meterView()->frame(), z = cv->frame();
    check(z.left() >= lv.left() - 0.5f && z.right() <= lv.right() + 0.5f && z.top() >= lv.top() - 0.5f && z.bottom() <= lv.bottom() + 0.5f, "the zone lies on the Master's level");
    check(cv->shownLevel() > 0.05f, "it is lit while the Clipper cuts (" + num(cv->shownLevel()) + ")");
    const SkRect w = cv->winRect();
    auto red = [&] {  // how red the top of the level is
      int sum = 0, n = 0;
      for (float y = w.top() + 2; y < w.top() + w.height() * 0.03f + 4; y += 1)
        for (float x = w.left() + 1; x < w.right() - 1; x += 1) { const SkColor c = R.px((int)x, (int)y); sum += (int)SkColorGetR(c) - ((int)SkColorGetG(c) + (int)SkColorGetB(c)) / 2; ++n; }
      return n ? sum / n : 0;
    };
    const int lit = red();
    if (bar(ms, clip)) {
      const SkRect bw = bar(ms, clip)->winRect();
      const SkColor c = R.px((int)std::floor(bw.left() + 0.5f), (int)std::floor(bw.top() + 0.5f));
      check((int)SkColorGetR(c) > (int)SkColorGetG(c) + 80 && (int)SkColorGetR(c) > (int)SkColorGetB(c) + 80, "the Clipper's bar is red");
    }
    M->opts.signs = false;
    M->optsChanged();
    for (int i = 0; i < 4; ++i) R.frame();
    R.shot("mixer-signs-off");
    const int dark = red();
    check(lit > dark + 8, "the top of the Master's level is red while it cuts (" + std::to_string(lit) + " against " + std::to_string(dark) + " without)");
  }

  // ------------------------------------------------------------------------------------------ the switch
  M->opts.signs = false;
  M->optsChanged();
  {
    const int g0 = ks->eqGlyphsDrawn;
    for (int i = 0; i < 30; ++i) R.frame();
    int any = 0;
    for (ui::MixerStrip* s : M->strips()) for (int j = 0; j < 6; ++j) any += s->signView(j) != nullptr;
    check(!any && !ms->cutView() && !ms->signView(clip) && ks->liveEqs() == 0, "switched off there is no bar, no zone and no followed Pro EQ");
    check(ks->eqGlyphsDrawn == g0, "and no curve is worked out");
    check(cs->reductionView() && !cs->reductionView()->hidden() && cs->reductionView()->shownLevel() > 0.02f, "the bar beside the level stays: it has its own switch");
  }
  M->opts.signs = true;
  M->optsChanged();
  for (int i = 0; i < 30; ++i) R.frame();
  check(bar(ks, 1) && bar(ks, 1)->shownLevel() > 0.05f && ms->cutView(), "switched on again they are back");
  check(app.frame().prefs.flag("mixer.effectSigns"), "Settings has the switch, on at first (mixer.effectSigns)");

  // an effect switched off loses its sign, switched on it is back
  S->setFxOn(k, 1, false);
  M->commit(true);
  for (int i = 0; i < 10; ++i) R.frame();
  check(!bar(ks, 1) && bar(ks, 2), "an effect that is switched off has no bar");
  S->setFxOn(k, 1, true);
  M->commit(true);
  for (int i = 0; i < 30; ++i) R.frame();
  check(bar(ks, 1) && bar(ks, 1)->shownLevel() > 0.05f, "switched on, its bar is back");

  // ------------------------------------------------------------------------------------------ the EQ curve picture
  {
    M->opts.pic = MP::picOf("eq");
    M->optsChanged();
    for (int i = 0; i < 10; ++i) R.frame();
    int still = -1;
    for (size_t i = 0; i < S->tracks.size() && still < 0; ++i)
      if ((int)i != k && !M->strips()[i]->hidden() && !M->strips()[i]->picRect().isEmpty() && S->tracks[i].fx.size() == 1 && S->tracks[i].fx[0].type == "eq") still = (int)i;
    const int e0 = ks->eqDrawn, s0 = still >= 0 ? M->strips()[(size_t)still]->eqDrawn : 0;
    for (int i = 0; i < 60; ++i) R.frame();
    check(ks->eqDrawn > e0, "as the EQ curve picture, the reacting Pro EQ's curve moves too (" + std::to_string(ks->eqDrawn - e0) + " times a second)");
    check(ks->eqDrawn - e0 <= 40, "but only when a band has moved by half a dB");
    if (still >= 0) check(M->strips()[(size_t)still]->eqDrawn == s0, "a channel whose Pro EQ stands still does not work its curve out again");
    R.shot("mixer-signs-eq");
    if (R.redrawDiff) {
      for (int i = 0; i < 20; ++i) R.frame();
      const int diff = R.redrawDiff();
      check(diff < 1300, "the moving curves: what the playing frames drew equals a full redraw (" + std::to_string(diff) + " pixels differ)");
    }
    // the other looks of the effect tiles, with the names at the bottom: the signs and the live curves go along, and a
    // redraw of one tile draws what a full one draws
    for (int look = 1; look < ui::strip::kTileLooks; ++look) {
      M->opts.tileLook = look;
      M->opts.nameLow = look % 2 == 0;
      M->optsChanged();
      R.settle(0.2);
      const std::string what = std::string("effect tiles, ") + ui::kTileLookIds[look];
      ui::MeterView* m = bar(ks, 1);
      check(m && ks->fxRect(1).contains(m->frame()) && m->frame().bottom() == ks->fxRect(1).bottom(), what + ": the sign stands along the tile's lower edge");
      const int t0 = ks->tileRedraws;
      for (int i = 0; i < 20; ++i) R.frame();
      check(ks->tileRedraws > t0, what + ": a sign that moves redraws its tile only");
      if (R.redrawDiff) {
        const int diff = R.redrawDiff();
        check(diff < 1300, what + ": what the playing frames drew equals a full redraw (" + std::to_string(diff) + " pixels differ)");
      }
      R.shot("mixer-signs-tiles-" + std::string(ui::kTileLookIds[look]));
    }
    M->opts.tileLook = 0;
    M->opts.nameLow = false;
    M->opts.pic = ui::MixerOpts::kWave;
    M->optsChanged();
  }

  // ------------------------------------------------------------------------------------------ an opened channel
  {
    M->openSection(k, MP::kSecFx);
    R.settle(0.3);
    check(M->openTrack() == k, "the channel's effects open");
    bool under = bar(ks, 1) && bar(ks, 2) && bar(ks, 3);
    for (int i = 1; i <= 3 && under; ++i) {
      const SkRect h = ks->fxRect(i), b = bar(ks, i)->frame();
      under &= std::fabs(b.bottom() - h.bottom()) < 0.01f && b.left() >= h.left() && b.right() <= h.right();
    }
    check(under, "opened, each effect has its bar under its name");
    for (int i = 0; i < 30; ++i) R.frame();
    check(bar(ks, 1) && bar(ks, 1)->shownLevel() > 0.05f, "and it moves there too");
    R.shot("mixer-signs-open");
    M->openSection(k, MP::kSecFx);
    R.settle(0.3);
    check(M->openTrack() < 0 && bar(ks, 1), "closed again, the bars are back on the tiles");
  }

  // ------------------------------------------------------------------------------------------ the Level meters view
  {
    M->opts.meters = true;
    M->optsChanged();
    for (int i = 0; i < 10; ++i) R.frame();
    int any = 0;
    for (ui::MixerStrip* s : M->strips()) for (int j = 0; j < 6; ++j) any += s->signView(j) != nullptr;
    check(!any, "the Level meters view shows no effects, so no signs");
    M->opts.meters = false;
    M->optsChanged();
    for (int i = 0; i < 10; ++i) R.frame();
  }

  // a stop: the bars fall and the app rests
  space();
  R.settle(4.0);
  check(!A->playing() && bar(ks, 1) && bar(ks, 1)->shownLevel() == 0 && bar(ks, 3)->shownLevel() == 0 && (!ms->cutView() || ms->cutView()->shownLevel() == 0), "after a stop the bars and the zone are empty");
  {
    int drawn = 0;
    for (int i = 0; i < 90; ++i) drawn += R.frame();
    check(drawn == 0, "and the app rests again (" + std::to_string(drawn) + " frames in 1.5 s)");
  }

  // back to where the rest of the test expects the Mixer
  while (S->history().undoSteps().size() > undo0) S->undo();
  M->commit(true);
  M->opts = keep;
  M->optsChanged();
  R.settle(0.3);
  check(S->tracks[(size_t)k].fx.size() == 1 && !ks->signView(1), "the added effects are gone again, and their signs");
}

}  // namespace fn
