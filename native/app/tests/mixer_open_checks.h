// Fortuan Native: an opened channel with more effects than fit, checked on the open Mixer with the test song (included by
// mixer_test.cpp): every effect is there, the rows scroll inside the opened box, and the signs, dials and drags follow. Also the
// signs of the effects that turn the sound down with one setting and only shape it with another (LFO Shaper, Step FX) and of
// the Multi Shaper.
#pragma once

#include <cmath>
#include <string>
#include <vector>

#include "json.h"
#include "mixer/strip_draw.h"
#include "mixer_compare_checks.h"
#include "song/engine.h"

namespace fn {

inline void mixerOpenChecks(MixRig& R) {
  using MP = ui::MixerPanel;
  using Sg = song::Sign;
  AppCore& app = R.app;
  ui::ArrangeScreen* A = R.A;
  MP* M = R.M;
  song::Song* S = R.S;
  auto check = R.check;
  const ui::MixerOpts keep = M->opts;
  const float width0 = M->savedWidth(), height0 = M->panelHeight();
  const SkPoint place0 = M->place();
  M->opts.pic = ui::MixerOpts::kWave;
  M->opts.signs = true;
  M->opts.meters = false;
  M->optsChanged();
  M->openSection(-1, MP::kSecNone);
  R.settle(0.2);

  int k = -1;
  for (size_t i = 0; i < S->tracks.size() && k < 0; ++i)
    if (!M->strips()[i]->hidden() && S->tracks[i].fx.size() == 1 && S->tracks[i].fx[0].type == "eq") k = (int)i;
  check(k >= 0, "opened channel: the test song has a channel with a Pro EQ only");
  if (k < 0) return;
  const size_t undo0 = S->history().undoSteps().size();
  auto add = [&](const std::string& json) {
    fm::Value v;
    std::string err;
    const bool ok = fm::json::read(json, v, err);
    check(ok, "opened channel: an effect to add " + err);
    if (ok) S->insertFx(k, v);
  };
  const std::string curve = R"("pts":[{"x":0,"y":0,"c":0},{"x":1,"y":1,"c":0}])";
  add(R"({"id":"opn1","type":"shaper","on":true,"p":{"tgt":"vol",)" + curve + "}}");
  add(R"({"id":"opn2","type":"shaper","on":true,"p":{"tgt":"filter",)" + curve + "}}");
  add(R"({"id":"opn3","type":"ftms","on":true,"p":{"on_flt":true}})");
  add(R"({"id":"opn4","type":"ftsf","on":true,"p":{"steps":[{"t":0,"a":0.6},{"t":3,"a":0.6}]}})");
  add(R"({"id":"opn5","type":"ftsf","on":true,"p":{"steps":[{"t":1,"a":0.6},{"t":4,"a":0.6}]}})");
  for (int i = 6; i <= 11; ++i) add(R"({"id":"opn)" + std::to_string(i) + R"(","type":"comp","on":true,"p":{}})");
  M->commit(true);
  R.settle(0.3);
  ui::MixerStrip* s = M->strips()[(size_t)k];
  const std::vector<song::Fx>& fx = S->tracks[(size_t)k].fx;
  const int n = (int)fx.size();
  check(n == 12, "opened channel: a channel with twelve effects (" + std::to_string(n) + ")");
  if (n != 12) return;

  // ------------------------------------------------------------------------------------------ which colour
  check(A->signKind(fx[1].id) == Sg::Down && A->signKind(fx[2].id) == Sg::Shape, "an LFO Shaper on the volume turns the sound down (orange), on the filter it shapes it (blue)");
  check(A->signKind(fx[3].id) == Sg::Shape, "a Multi Shaper shapes the sound (blue)");
  check(A->signKind(fx[4].id) == Sg::Down && A->signKind(fx[5].id) == Sg::Shape, "Step FX with a Gate step turns the sound down, without one it shapes it");
  check(A->signKind(fx[0].id) == Sg::None && !A->signed_(fx[0].id), "the still Pro EQ has none");

  // ------------------------------------------------------------------------------------------ opened, with room for all
  auto inside = [](const SkRect& a, const SkRect& b) { return a.top() >= b.top() - 0.6f && a.bottom() <= b.bottom() + 0.6f; };
  auto inView = [&] { int c = 0; for (int i = 0; i < n; ++i) c += inside(s->headRect(i), s->openListRect()); return c; };
  auto rows = [&] {  // the effects' names stand under each other, in order, none missing
    bool ok = true;
    for (int i = 0; i < n; ++i) ok &= !s->headRect(i).isEmpty() && (i == 0 || s->headRect(i).top() >= s->headRect(i - 1).bottom());
    return ok;
  };
  auto signsIn = [&](bool& stray) {
    int c = 0;
    stray = false;
    for (int i = 0; i < n; ++i) {
      ui::MeterView* m = s->signView(i);
      if (!m) continue;
      ++c;
      stray |= !inside(m->frame(), s->openListRect()) || std::fabs(m->frame().bottom() - s->headRect(i).bottom()) > 0.6f;
    }
    return c;
  };
  auto wheel = [&](float dy) {
    const SkRect w = s->winRect(), l = s->openListRect();
    ScrollEvent e{};
    e.x = w.left() + l.centerX();
    e.y = w.top() + l.centerY();
    e.dy = dy;
    app.ui().scroll(e);
    R.frame();
  };
  bool stray = false;
  M->setPlace(10, 20, 0, 700);
  R.settle(0.2);
  M->openSection(k, MP::kSecFx, 0);
  R.settle(0.3);
  check(M->openTrack() == k && rows() && s->openScrollMax() == 0 && inView() == n, "in a tall Mixer the opened channel shows all twelve effects at once");
  check(signsIn(stray) == 11 && !stray, "each with its sign under its name, the still Pro EQ without");
  check(s->meterView()->frame().height() >= 84, "and the level keeps its room");
  R.shot("mixer-open-all");
  M->openSection(k, MP::kSecPic);
  R.settle(0.3);
  {
    int tiles = 0;
    for (int i = 0; i < n; ++i) tiles += s->hit({s->fxRect(i).centerX(), s->fxRect(i).centerY()}).part == ui::MixerStrip::FxSlot;
    check(M->openSec() == MP::kSecPic && tiles == n, "opened at its picture, a tall channel has a tile for each of them too (" + std::to_string(tiles) + ")");
  }
  R.shot("mixer-open-picture-all");

  // ------------------------------------------------------------------------------------------ opened, too low for all
  M->openSection(-1, MP::kSecNone);
  M->setPlace(10, 20, 0, 300);
  R.settle(0.2);
  M->openSection(k, MP::kSecFx, n - 1);
  R.settle(0.3);
  const SkRect box = s->moreRect(), list = s->openListRect();
  check(M->openTrack() == k && rows() && s->openScrollMax() > 0, "in a low Mixer they do not fit: the rows can be scrolled by " + std::to_string((int)s->openScrollMax()) + " points");
  check(inView() < n && inside(s->headRect(n - 1), list) && s->dialsOf(n - 1) > 0 && inside(s->dialRect(n - 1, 0), list), "the effect that was clicked, the last one, is in view with its dials");
  check(s->meterView()->frame().top() >= box.bottom() && s->meterView()->frame().height() >= 60, "the box ends above the level, which stays usable (" + std::to_string((int)s->meterView()->frame().height()) + " points)");
  R.shot("mixer-open-scrolled");
  const SkPoint off0 = M->stripsArea()->scrollOff;
  std::vector<bool> seen((size_t)n, false);
  wheel(4000);
  check(s->openScroll() == 0 && inside(s->headRect(0), list), "the wheel over them goes to the top");
  check(s->moreRect() == box, "the box stays where it is");
  for (int step = 0; step < 60; ++step) {
    for (int i = 0; i < n; ++i) if (inside(s->headRect(i), list)) seen[(size_t)i] = true;
    signsIn(stray);
    if (stray) break;
    wheel(-14);
  }
  int all = 0;
  for (bool b : seen) all += b;
  check(all == n, "and down every effect comes by (" + std::to_string(all) + " of " + std::to_string(n) + ")");
  check(!stray, "the signs go along and none stands outside the box");
  check(s->openScroll() == s->openScrollMax() && M->stripsArea()->scrollOff == off0, "at the end the wheel does not move the channels instead");
  if (R.redrawDiff) {
    wheel(20);
    for (int i = 0; i < 4; ++i) R.frame();
    const int diff = R.redrawDiff();
    check(diff < 1300, "a scroll draws what a full redraw draws (" + std::to_string(diff) + " pixels differ)");
  }
  {  // what is scrolled away cannot be pressed: a press beside the list means what stands there
    wheel(4000);
    const auto add0 = s->moreAt({list.centerX(), box.bottom() - 8});
    check(add0.kind == ui::MixerStrip::MoreAt::AddFx, "+ effect stays at the foot of the box");
    const SkRect r = s->headRect(1);
    const auto m = s->moreAt({r.centerX(), r.centerY()});
    check(m.kind == ui::MixerStrip::MoreAt::Head && m.index == 1, "an effect in view can be pressed");
    wheel(-4000);
    const SkRect l = s->headRect(n - 1), w = s->winRect();
    const auto q = s->moreAt({l.centerX(), l.centerY()});
    check(q.kind == ui::MixerStrip::MoreAt::Head && q.index == n - 1, "scrolled down, the last one can be");
    // its dot switches the effect that stands there now, and the box stays scrolled
    const float at = s->openScroll();
    R.click(w.left() + l.left() + 5, w.top() + l.centerY(), 1, 0);
    R.settle(0.1);
    s = M->strips()[(size_t)k];
    check(!S->tracks[(size_t)k].fx[(size_t)n - 1].on && std::fabs(s->openScroll() - at) < 0.6f, "its dot switches it off, and the box stays scrolled where it was");
    S->undo();
    M->commit(true);
    R.settle(0.1);
    s = M->strips()[(size_t)k];
  }
  {  // a drag by its name, scrolled down: the last effect goes before the one above it
    wheel(-4000);
    const std::string last = S->tracks[(size_t)k].fx[(size_t)n - 1].id;
    const SkRect f = s->headRect(n - 1), t = s->headRect(n - 2), w = s->winRect();
    R.drag(w.left() + f.centerX(), w.top() + f.centerY(), w.left() + t.centerX(), w.top() + t.top() + 3, 6);
    R.settle(0.2);
    check(S->tracks[(size_t)k].fx[(size_t)n - 2].id == last && (int)S->tracks[(size_t)k].fx.size() == n, "scrolled down, an effect is still dragged to another place by its name");
    S->undo();
    M->commit(true);
    R.settle(0.1);
    s = M->strips()[(size_t)k];
    check(M->openTrack() == k, "and the channel stays open");
  }
  {  // playing: the signs in view move
    app.key({true, false, Key::Space, 0});
    wheel(4000);
    for (int i = 0; i < 50; ++i) R.frame();
    check(s->signView(1) && s->signView(1)->shownLevel() > 0.05f, "while the song plays their signs move");
    R.shot("mixer-open-playing");
    app.key({true, false, Key::Space, 0});
    R.settle(3.0);
  }
  {
    int drawn = 0;
    for (int i = 0; i < 60; ++i) drawn += R.frame();
    check(drawn == 0, "stopped, an opened and scrolled channel draws nothing (" + std::to_string(drawn) + " frames in a second)");
  }

  M->openSection(-1, MP::kSecNone);
  while (S->history().undoSteps().size() > undo0) S->undo();
  M->commit(true);
  M->opts = keep;
  M->optsChanged();
  M->setPlace(place0.x(), place0.y(), width0, height0);
  R.settle(0.3);
  check(M->openTrack() < 0 && S->tracks[(size_t)k].fx.size() == 1, "closed, and the added effects are gone again");
}

}  // namespace fn
