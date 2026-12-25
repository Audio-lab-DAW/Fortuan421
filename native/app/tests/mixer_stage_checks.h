// Fortuan Native: the Mixer's part 7, the Stage view, checked on the open Mixer with the test song (included by
// mixer_test.cpp): the room and its cameras, a sound that is dragged (pan, distance and volume in one undo step), the
// ready-made placements, another room, "Fader moves it" both ways, a path and a recorded move, the panel, the test sound,
// small windows, what is saved with the song and in the settings, and that nothing of it costs anything at rest.
#pragma once

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include <vector>

#include "json.h"
#include "mixer/stage.h"
#include "mixer_compare_checks.h"
#include "song/engine.h"

namespace fn {

inline void mixerStageChecks(MixRig& R) {
  using MO = ui::MixerOpts;
  using SP = ui::StagePane;
  using PN = ui::StagePanel;
  namespace st = ui::stage;
  AppCore& app = R.app;
  ui::ArrangeScreen* A = R.A;
  ui::MixerPanel* M = R.M;
  song::Song* S = R.S;
  auto check = R.check;
  auto num = [](double v) { char b[32]; std::snprintf(b, sizeof b, "%.3f", v); return std::string(b); };
  auto nearTo = [](double a, double b, double e) { return std::fabs(a - b) <= e; };
  auto space = [&] { app.key({true, false, Key::Space, 0}); };
  auto closeAll = [&] { for (int i = 0; i < 8 && app.ui().topLayer(); ++i) { app.key({true, false, Key::Escape, 0}); R.frame(); } R.settle(0.05); };
  auto tap = [&](ui::View* v, const SkRect& r, int clicks = 1) { const SkRect w = v->winRect(); R.click(w.left() + r.centerX(), w.top() + r.centerY(), clicks, 0); R.settle(0.1); };
  auto undos = [&] { return S->history().undoSteps().size(); };
  auto last = [&](size_t n) { std::string l; const auto& v = S->history().undoSteps(); for (size_t i = n; i < v.size(); ++i) l += (l.empty() ? "" : ", ") + v[i].label; return " [" + l + "]"; };  // the steps since
  auto undoTo = [&](size_t n) { while (undos() > n && S->undo()) {} A->edited(true); R.settle(0.45); };
  if (A->playing()) space();
  closeAll();
  const MO keep = M->opts;
  const float width0 = M->savedWidth(), height0 = M->panelHeight();
  const SkPoint place0 = M->place();
  // the history of the whole test is at its limit of 64 MB, where a new step takes an old one out: steps could not be counted
  const_cast<fm::Store&>(S->history()).setLimits(256u << 20, 0);
  const size_t undo0 = undos();
  std::vector<bool> folds;
  for (const auto& t : S->tracks) folds.push_back(t.fold);
  M->opts = MO();
  M->optsChanged();
  M->setPlace(10, 40, 0, 640);
  R.settle(0.3);

  // the tracks this works with: three sounds outside every group, a group, a kick
  std::vector<int> free;
  int group = -1, dry = -1;
  for (int i = 0; i < (int)S->tracks.size(); ++i) {
    if (st::isSound(S->tracks[(size_t)i]) && !st::staysDry(*S, i)) free.push_back(i);
    if (st::isSound(S->tracks[(size_t)i]) && st::staysDry(*S, i)) dry = i;
    if (S->tracks[(size_t)i].kind == "group" && group < 0) group = i;
  }
  check(free.size() >= 8 && dry >= 0 && group >= 0, "the test song has sounds, a kick or bass and a group");
  const int a = free[3];
  M->selectOnly(a);

  // ------------------------------------------------------------------------------------------ the view
  SP* P = M->stagePane();
  PN* Q = M->stagePanel();
  check(M->viewButton(MO::kStage) && P && Q && P->hidden() && Q->hidden(), "the pill has a button for Stage, the Console view shows");
  int before = 0;
  for (ui::MixerStrip* s : M->strips()) before += !s->hidden();
  { const SkRect r = M->viewButton(MO::kStage)->winRect(); R.click(r.centerX(), r.centerY(), 1, 0); }
  R.settle(0.3);
  auto shown = [&] { std::vector<int> v; for (ui::MixerStrip* s : M->strips()) if (!s->hidden()) v.push_back(s->track()); return v; };
  check(M->stageView() && !P->hidden() && !Q->hidden(), "a click on it opens the Stage: the room and the panel show");
  check(shown() == std::vector<int>{a} && P->picked() == a, "beside the room stands the selected channel alone, as a whole strip");
  check(P->winRect().right() <= M->strips()[(size_t)a]->winRect().left() + 0.5f && M->strips()[(size_t)a]->winRect().right() <= Q->winRect().left() + 0.5f && Q->winRect().right() <= M->master()->winRect().left() + 0.5f,
        "room, channel, panel and Master stand side by side");
  int returns = 0, groups = 0;
  for (const auto& t : S->tracks) { returns += t.kind == "return"; groups += t.kind == "group"; }
  check(P->sounds() == (int)S->tracks.size() - returns - groups, "every channel has a ball, returns and groups have none (" + std::to_string(P->sounds()) + ")");
  check(!P->spaceOn() && Q->partRect(PN::SpaceOn).width() > 10 && P->lanesRect().isEmpty(), "Space is off at first: the panel offers it, there are no lanes");
  R.shot("stage-off");

  auto ball = [&](int t) { const SkRect w = P->winRect(); const SP::Seen s = P->seen(t); return SkPoint{w.left() + s.at.x(), w.top() + s.at.y()}; };
  // the ball that lies on top there may be another one: a test drags with the others muted away from it
  std::vector<double> dragMs;
  auto dragBall = [&](int t, float dx, float dy, uint32_t mods = 0) {
    const SkPoint q = ball(t);
    app.pointer({PointerEvent::Move, q.x(), q.y(), 0, 1, mods});
    app.pointer({PointerEvent::Down, q.x(), q.y(), 0, 1, mods});
    for (int i = 1; i <= 10; ++i) { app.pointer({PointerEvent::Move, q.x() + dx * i / 10, q.y() + dy * i / 10, 0, 1, mods});
      const auto t0 = std::chrono::steady_clock::now();
      R.frame();
      dragMs.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    }
    app.pointer({PointerEvent::Up, q.x() + dx, q.y() + dy, 0, 1, mods});
    R.settle(0.1);
  };
  auto onTop = [&](int t) {  // a sound that is under no other
    const SP::Seen s = P->seen(t);
    const SP::Hit h = P->hit(s.at);
    if (h.what != SP::Ball || s.track != t) return false;
    for (int i = 0; i < (int)S->tracks.size(); ++i) if (i != t) if (const SP::Seen o = P->seen(i); o.track == i && std::hypot(o.at.x() - s.at.x(), o.at.y() - s.at.y()) < o.r + s.r) return false;
    return true;
  };

  // ------------------------------------------------------------------------------------------ Space off: pan and level
  {
    int k = -1;
    for (int t : free) if (onTop(t) && S->tracks[(size_t)t].pan != 0) k = t;
    check(k >= 0, "a sound stands free in the picture");
    const double pan = S->tracks[(size_t)k].pan, vol = S->tracks[(size_t)k].vol;
    const size_t u = undos();
    P->setCam(ui::RoomCam::Top);
    R.settle(0.2);
    dragBall(k, 40, -60);
    check(P->picked() == k && shown() == std::vector<int>{k}, "a press on a ball selects its channel, which then stands beside the room");
    check(S->tracks[(size_t)k].pan > pan + 0.02 && S->tracks[(size_t)k].vol < vol * 0.97 && undos() == u + 1,
          "Space off: dragged to the right and away it is further right and quieter, one undo step (pan " + num(pan) + " to " + num(S->tracks[(size_t)k].pan) + ", volume " + num(vol) + " to " + num(S->tracks[(size_t)k].vol) + ")");
    undoTo(u);
    check(nearTo(S->tracks[(size_t)k].pan, pan, 1e-9) && nearTo(S->tracks[(size_t)k].vol, vol, 1e-9), "undo puts both back");
    P->setCam(ui::RoomCam::Outside);
  }

  // ------------------------------------------------------------------------------------------ Space on
  std::vector<double> vols, pans;
  for (const auto& t : S->tracks) { vols.push_back(t.vol); pans.push_back(t.pan); }
  size_t u = undos();
  tap(P, P->partRect(SP::SpaceSw));
  R.settle(0.5);
  check(P->spaceOn() && S->space().get("on").boolean() && undos() == u + 1, "the tick box Space turns it on, one undo step");
  check(!S->placed(dry) && S->placed(a) && !P->seen(dry).in && P->seen(a).in, "kick and bass stay dry, the others are in the room");
  check(st::placeNow(*S) == st::kAsMixed, "it starts with the placement As mixed");
  {
    bool same = true, dir = true;
    for (size_t i = 0; i < S->tracks.size(); ++i) {
      same = same && S->tracks[i].vol == vols[i] && S->tracks[i].pan == pans[i];
      if (S->placed((int)i) && S->tracks[i].kind != "group") { const auto p = S->place((int)i); dir = dir && nearTo(p.x / std::hypot(p.x, p.y), pans[i], 0.01); }
    }
    check(same && dir, "no volume and no pan changed, every sound stands where its pan points");
  }
  check(!P->lanesRect().isEmpty(), "the three lanes show under the room");
  R.shot("stage-space");
  undoTo(u);
  check(!P->spaceOn() && !S->placed(a), "undo turns it off again");
  P->space(true);
  R.settle(0.5);
  M->selectOnly(a);

  // ------------------------------------------------------------------------------------------ the placements and the rooms
  auto dist = [&](int t) { const auto p = S->place(t); return std::hypot(p.x, p.y); };
  for (int k = 1; k < st::kPlaces; ++k) {
    u = undos();
    tap(P, P->partRect(SP::PlaceB, k));
    R.settle(0.5);
    bool in = true;
    const auto rm = st::sizeOf(st::roomOf(*S));
    for (int t : free) { const auto p = S->place(t); const auto r = st::roomOf(*S); in = in && std::fabs(p.x + r.ear.x) < rm.w / 2 && std::fabs(p.y + r.ear.y) < rm.d / 2; }
    check(undos() == u + 1 && st::placeNow(*S) == k && in && !S->placed(dry), std::string("the placement ") + st::placeName(k) + ": one undo step, lit, every sound inside the walls");
    R.shot(std::string("stage-place-") + std::to_string(k));
  }
  tap(P, P->partRect(SP::PlaceB, st::kAround));
  R.settle(0.5);
  {
    const auto r0 = st::sizeOf(st::roomOf(*S));
    const auto p0 = S->place(a);
    u = undos();
    tap(P, P->partRect(SP::RoomB, 3));
    R.settle(0.6);
    const auto r1 = st::sizeOf(st::roomOf(*S));
    const auto p1 = S->place(a);
    check(undos() == u + 1 && S->space().get("room").str() == "hall" && r1.w > r0.w, "another room, one undo step");
    check(nearTo(p1.x / r1.w, p0.x / r0.w, 0.01) && nearTo(p1.y / r1.d, p0.y / r0.d, 0.01) && st::placeNow(*S) == st::kAround, "the sounds keep their place in it (" + num(p0.x) + " to " + num(p1.x) + " m)");
    for (int w = 1; w < 4; ++w) {
      tap(P, P->partRect(SP::WallB, w));
      int n;
      check(S->space().get("wall").str() == al::stage::wallMaterials(n)[w].id, std::string("walls: ") + al::stage::wallMaterials(n)[w].name);
    }
    R.shot("stage-hall");
    tap(P, P->partRect(SP::RoomB, 5));
    R.settle(0.6);
    check(st::roomOf(*S).open && P->partRect(SP::WallB, 0).isEmpty() && P->partRect(SP::EchoSw).isEmpty(), "in open air there are no walls to choose and no echoes to show");
    R.shot("stage-open");
    tap(P, P->partRect(SP::RoomB, 1));
    tap(P, P->partRect(SP::WallB, 0));
    R.settle(0.6);
  }

  // ------------------------------------------------------------------------------------------ dragging a sound
  int k = -1;
  for (int t : free) if (onTop(t) && S->tracks[(size_t)t].vol > 0.2 && dist(t) > 1 && !(S->pauto.count("t:" + S->tracks[(size_t)t].id + ":vol") || S->pauto.count("t:" + S->tracks[(size_t)t].id + ":pan"))) k = t;
  check(k >= 0, "a sound stands free in the room");
  if (k < 0) k = a;
  const std::string id = S->tracks[(size_t)k].id;
  const int sent0 = (int)A->engine().paramsSent;
  {
    u = undos();
    const double d0 = dist(k), v0 = S->tracks[(size_t)k].vol, z0 = S->place(k).z;
    dragBall(k, 24, 30);
    const auto p = S->place(k);
    const double d1 = std::hypot(p.x, p.y);
    check(undos() == u + 1 && std::fabs(d1 - d0) > 0.05, "dragging a sound moves it, one undo step (" + num(d0) + " to " + num(d1) + " m)");
    check(nearTo(p.z, z0, 1e-3), "its height stays");
    check(nearTo(S->tracks[(size_t)k].pan, std::clamp(p.x / d1, -1.0, 1.0), 0.02), "its pan points where it stands (" + num(S->tracks[(size_t)k].pan) + ")");
    check(nearTo(20 * std::log10(S->tracks[(size_t)k].vol / v0), 20 * std::log10(d0 / d1), 0.15), "Fader moves it: twice as far away is 6 dB quieter (" + num(20 * std::log10(S->tracks[(size_t)k].vol / v0)) + " dB)");
    check((int)A->engine().paramsSent > sent0 + 5, "the engine hears it on the way");
    {  // meanwhile its strip and the panel follow the hand, the song is written once, at the end
      undoTo(u);
      M->selectOnly(k);
      R.settle(0.1);
      const SkPoint q = ball(k);
      const std::string before = Q->factText(0);
      app.pointer({PointerEvent::Move, q.x(), q.y(), 0, 1, 0});
      app.pointer({PointerEvent::Down, q.x(), q.y(), 0, 1, 0});
      for (int i = 1; i <= 6; ++i) { app.pointer({PointerEvent::Move, q.x() + 4 * i, q.y() + 5 * i, 0, 1, 0}); R.frame(); }
      check(std::fabs(M->gainNow(k) - v0) > 0.002 && Q->factText(0) != before && S->tracks[(size_t)k].vol == v0 && undos() == u, "on the way the fader beside the room and the numbers follow the hand; the song is written when it lets go");
      app.pointer({PointerEvent::Up, q.x() + 24, q.y() + 30, 0, 1, 0});
      R.settle(0.1);
      check(nearTo(M->gainNow(k), S->tracks[(size_t)k].vol, 1e-9) && undos() == u + 1, "then the song has it, one undo step");
    }
    undoTo(u);
    check(nearTo(dist(k), d0, 1e-6) && nearTo(S->tracks[(size_t)k].vol, v0, 1e-9), "undo puts it back");
    M->selectOnly(k);
    R.settle(0.1);
    dragBall(k, 0, -40, kAlt);
    check(S->place(k).z > z0 + 0.1 && nearTo(dist(k), d0, 1e-6) && nearTo(S->tracks[(size_t)k].vol, v0, 1e-9) && undos() == u + 1, "Alt-drag lifts it and changes nothing else (" + num(z0) + " to " + num(S->place(k).z) + " m)");
    R.shot("stage-picked");
    undoTo(u);
    M->selectOnly(k);
    R.settle(0.1);
    tap(Q, Q->partRect(PN::Follow));
    check(!st::follows(*S, k), "the tick box Fader moves it turns it off for this sound");
    dragBall(k, 24, 30);
    check(nearTo(S->tracks[(size_t)k].vol, v0, 1e-9) && std::fabs(dist(k) - d0) > 0.05, "then a drag leaves the volume alone");
    undoTo(u);
  }
  // against a wall: it stops 15 cm before it
  {
    M->selectOnly(k);
    R.settle(0.1);
    dragBall(k, 900, 0);
    const auto p = S->place(k);
    const auto r = st::roomOf(*S);
    check(std::fabs(p.x + r.ear.x) <= r.w / 2 - 0.14 && std::fabs(p.y + r.ear.y) <= r.d / 2 - 0.14, "no sound can be dragged through a wall (" + num(p.x) + ", " + num(p.y) + ")");
    undoTo(u);
  }

  // ------------------------------------------------------------------------------------------ the other way: the fader and the pan move it
  auto fader = [&](int t, double to) {  // the strip's own fader, by hand
    ui::MixerStrip* s = M->strips()[(size_t)t];
    const SkRect w = s->winRect(), f = s->faderRect();
    const float x = w.left() + f.centerX(), y0 = w.top() + f.bottom() - ui::faderPos(M->gainNow(t)) * f.height(), y1 = w.top() + f.bottom() - ui::faderPos(to) * f.height();
    R.drag(x, y0, x, y1, 10);
    R.settle(0.1);
  };
  {
    M->selectOnly(k);
    S->movePlace(k, 0.9, 1.4, 0, false);  // near enough to go away from there
    S->amendNext();
    S->setTrackNum(k, "pan", 0.9 / std::hypot(0.9, 1.4));
    A->edited(true);
    R.settle(0.2);
    const double d0 = dist(k), v0 = S->tracks[(size_t)k].vol;
    u = undos();
    fader(k, v0 * 0.7);
    const double v1 = S->tracks[(size_t)k].vol, d1 = dist(k);
    check(v1 < v0 * 0.95 && undos() == u + 1, "the fader of the channel beside the room moves, one undo step");
    check(nearTo(d1 * v1, d0 * v0, 0.03 * d0 * v0), "and the sound goes further away with it (" + num(d0) + " to " + num(d1) + " m at " + num(20 * std::log10(v1 / v0)) + " dB)");
    fader(k, v0 * 0.02);
    const double away = dist(k);
    fader(k, v0);
    const double back = d0 * v0 / S->tracks[(size_t)k].vol;
    check(nearTo(dist(k), back, 0.03) && away > d1, "down to nothing it stops at the wall (" + num(away) + " m), and up again it comes back to where it was (" + num(dist(k)) + ", " + num(back) + ")");
    undoTo(u);
    // in the Console view too
    M->setView(MO::kConsole);
    R.settle(0.2);
    {
      const SkRect r = M->strips()[(size_t)k]->winRect(), in = M->stripsArea()->winRect();
      check(r.left() >= in.left() - 0.5f && r.right() <= in.right() + 0.5f, "back in the Console the channel picked in the room is in sight");
    }
    fader(k, v0 * 0.7);
    check(nearTo(dist(k) * S->tracks[(size_t)k].vol, d0 * v0, 0.03 * d0 * v0) && undos() == u + 1, "the same in the Console view (" + num(dist(k)) + " m, volume " + num(v0) + " to " + num(S->tracks[(size_t)k].vol) + ")" + last(u));
    undoTo(u);
    {
      const auto p0 = S->place(k);
      ui::MixerStrip* s = M->strips()[(size_t)k];
      const SkRect w = s->winRect(), r = s->panRect();
      const double pan0 = S->tracks[(size_t)k].pan;
      const float dir = pan0 > 0 ? -18 : 18;
      R.drag(w.left() + r.centerX(), w.top() + r.centerY(), w.left() + r.centerX() + dir, w.top() + r.centerY(), 8);
      R.settle(0.1);
      const auto p1 = S->place(k);
      const double pan1 = S->tracks[(size_t)k].pan;
      check(undos() == u + 1 && std::fabs(pan1 - pan0) > 0.05 && nearTo(p1.x / std::hypot(p1.x, p1.y), pan1, 0.02) && nearTo(std::hypot(p1.x, p1.y), std::hypot(p0.x, p0.y), 0.05) && (p1.y >= 0) == (p0.y >= 0),
            "the pan turns it round the listener at the same distance (pan " + num(pan0) + " to " + num(pan1) + ")");
      undoTo(u);
    }
    M->setView(MO::kStage);
    M->selectOnly(k);
    R.settle(0.3);
    // a knob of the volume anywhere in the app (the devices, a controller)
    A->holdKnob("t:" + id + ":vol", true);
    for (int i = 0; i < 5; ++i) { A->turnKnob("t:" + id + ":vol", song::gainPos(v0) - 0.03 * (i + 1)); R.frame(); }
    A->holdKnob("t:" + id + ":vol", false);
    R.settle(0.1);
    check(undos() == u + 1 && nearTo(dist(k) * S->tracks[(size_t)k].vol, d0 * v0, 0.03 * d0 * v0) && S->tracks[(size_t)k].vol < v0, "a volume knob anywhere else moves it as well, one undo step");
    undoTo(u);
    A->touchParam(k, "vol", v0, 0);
    for (int i = 1; i <= 5; ++i) { A->touchParam(k, "vol", v0 * (1 - 0.05 * i), 1); R.frame(); }
    A->touchParam(k, "vol", v0 * 0.75, 2);
    R.settle(0.1);
    check(undos() == u + 1 && nearTo(dist(k) * S->tracks[(size_t)k].vol, d0 * v0, 0.03 * d0 * v0) && S->tracks[(size_t)k].vol < v0 * 0.8, "so does the volume in the track's header");
    undoTo(u);
  }

  std::sort(dragMs.begin(), dragMs.end());
  std::printf("     a frame while a sound is dragged: %.1f ms, at most %.1f\n", dragMs[dragMs.size() / 2], dragMs.back());

  // ------------------------------------------------------------------------------------------ in and out, a group
  {
    M->selectOnly(dry);
    R.settle(0.1);
    u = undos();
    tap(Q, Q->partRect(PN::In));
    check(S->placed(dry) && undos() == u + 1, "In the room puts the kick into it");
    tap(Q, Q->partRect(PN::In));
    check(!S->placed(dry), "and out again");
    undoTo(u);
    M->selectOnly(group);
    R.settle(0.2);
    const int n = P->sounds();
    tap(Q, Q->partRect(PN::In));
    R.settle(0.4);
    int inside = 0;
    for (int i = 0; i < (int)S->tracks.size(); ++i) {
      int g = i;
      for (int q = 0; q < 12 && !S->tracks[(size_t)g].grp.empty() && g != group; ++q) { g = S->trackIndex(S->tracks[(size_t)g].grp); if (g < 0) break; }
      if (g == group && i != group && S->tracks[(size_t)i].kind != "group") ++inside;
    }
    check(S->placed(group) && P->sounds() == n - inside + 1, "a group in the room is one ball instead of its " + std::to_string(inside) + " channels");
    check(nearTo(Q->heightSlider()->value(), (S->place(group).z + 1.2 - .15) / (P->room().h - .3), 0.02), "the panel says how high it stands, not where it came from");
    R.shot("stage-group");
    undoTo(u);
    M->selectOnly(k);
    R.settle(0.2);
  }

  // ------------------------------------------------------------------------------------------ the panel's sliders
  {
    auto slide = [&](ui::Slider* s, float n) {
      const SkRect b = s->bar(), w = s->winRect();
      R.drag(w.left() + b.left() + b.width() * std::clamp(s->value(), .03f, .97f), w.top() + b.centerY(), w.left() + b.left() + b.width() * n, w.top() + b.centerY(), 6);
      R.settle(0.1);
    };
    u = undos();
    const double h0 = S->place(k).z;
    slide(Q->heightSlider(), 0.9f);
    check(S->place(k).z > h0 + 0.2 && undos() == u + 1, "Height lifts it, one undo step");
    slide(Q->widthSlider(), 0.8f);
    check(S->place(k).w > 0.6 && undos() == u + 2, "Width, one undo step (" + num(S->place(k).w) + ")" + last(u));
    slide(Q->trimSlider(), 0.9f);
    check(S->place(k).amt > 1 && undos() == u + 3, "its share of the room, one undo step (" + num(S->place(k).amt) + " dB)");
    slide(Q->amountSlider(), 0.9f);
    check(S->space().get("amt").isNum() && S->space().get("amt").num() > 1 && undos() == u + 4, "the room's Amount, one undo step");
    slide(Q->tailSlider(), 0.9f);
    check(S->space().get("tail").isNum() && S->space().get("tail").num() > 120 && undos() == u + 5, "the room's Tail, one undo step");
    tap(Q, Q->partRect(PN::Phones));
    check(S->space().get("out").str() == "headphones" && undos() == u + 6, "Headphones");
    R.shot("stage-panel");
    undoTo(u);
    check(Q->factText(0).find(" m") != std::string::npos && !Q->factText(1).empty() && Q->factText(2).back() == '%', "the panel says how far, in which direction and how much of the room is heard (" + Q->factText(0) + ", " + Q->factText(1) + ", " + Q->factText(2) + ")");
  }

  // ------------------------------------------------------------------------------------------ a path and a recorded move
  auto laned = [&](int ax) { auto i = S->pauto.find(st::axisPid(*S, k, ax)); return i == S->pauto.end() ? 0 : (int)i->second.size(); };
  {
    M->selectOnly(k);
    u = undos();
    tap(Q, Q->partRect(PN::DrawB));
    check(P->drawing(), "Draw a path waits for the line");
    const SkRect w = P->winRect(), v = P->viewRect();
    const float cx = w.left() + v.centerX(), cy = w.top() + v.centerY() + 20;
    app.pointer({PointerEvent::Move, cx + 90, cy, 0, 1, 0});
    app.pointer({PointerEvent::Down, cx + 90, cy, 0, 1, 0});
    for (int i = 1; i <= 24; ++i) { app.pointer({PointerEvent::Move, cx + 90 * std::cos(i * 0.26f), cy + 60 * std::sin(i * 0.26f), 0, 1, 0}); R.frame(); if (i == 18) R.shot("stage-drawing"); }
    app.pointer({PointerEvent::Up, cx + 90, cy, 0, 1, 0});
    R.settle(0.2);
    check(!P->drawing() && laned(0) > 4 && laned(1) > 4 && laned(2) == 0 && undos() == u + 1, "a line on the floor becomes two lanes, one undo step (" + std::to_string(laned(0)) + " and " + std::to_string(laned(1)) + " points)" + last(u));
    check(P->seen(k).moves && st::hasMove(*S, k), "the picture shows the way");
    R.shot("stage-path");
    space();
    R.settle(0.5);
    const SkPoint q0 = P->seen(k).at;
    R.settle(0.5);
    const SkPoint q1 = P->seen(k).at;
    check(std::hypot(q1.x() - q0.x(), q1.y() - q0.y()) > 2, "while the song plays the ball goes along it");
    const double d0 = dist(k);
    {  // moved by its lanes: the fader leaves its place alone
      const double v0 = S->tracks[(size_t)k].vol;
      fader(k, v0 * 0.7);
      check(nearTo(dist(k), d0, 1e-9), "a sound with a move in the song is not moved by its fader");
    }
    space();
    R.settle(0.6);
    {  // another room: the move is scaled with it
      const double x0 = al::stage::laneToMetres(0, S->pauto.at(st::axisPid(*S, k, 0))[2].v), w0 = st::sizeOf(st::roomOf(*S)).w;
      const size_t n = undos();
      P->takeRoom("club");
      R.settle(0.5);
      const double x1 = al::stage::laneToMetres(0, S->pauto.at(st::axisPid(*S, k, 0))[2].v), w1 = st::sizeOf(st::roomOf(*S)).w;
      check(undos() == n + 1 && nearTo(x1 / w1, x0 / w0, 0.02), "another room takes the move along, in the same undo step (" + num(x0) + " to " + num(x1) + " m)");
      undoTo(n);
    }
    M->selectOnly(k);
    R.settle(0.1);
    const size_t n = undos();
    tap(Q, Q->partRect(PN::ClearB));
    check(laned(0) == 0 && laned(1) == 0 && undos() == n + 1, "Clear takes the move out again, one undo step");
    undoTo(u);
  }
  {
    M->selectOnly(k);
    R.settle(0.2);
    A->locate(0);
    R.settle(0.1);
    u = undos();
    tap(Q, Q->partRect(PN::RecB));
    check(P->recording(), "Record waits for the hand");
    const SkPoint q = ball(k);
    app.pointer({PointerEvent::Move, q.x(), q.y(), 0, 1, 0});
    app.pointer({PointerEvent::Down, q.x(), q.y(), 0, 1, 0});
    check(P->taking() && A->playing(), "grabbing the sound starts the song and the recording");
    for (int i = 1; i <= 50; ++i) { app.pointer({PointerEvent::Move, q.x() + 40 * std::sin(i * 0.12f), q.y() + 24 * std::sin(i * 0.2f), 0, 1, 0}); R.frame(); }
    R.shot("stage-recording");
    app.pointer({PointerEvent::Up, q.x(), q.y(), 0, 1, 0});
    R.settle(0.2);
    if (A->playing()) space();
    R.settle(0.5);
    check(!P->recording() && laned(0) > 3 && laned(1) > 3 && laned(2) > 0 && undos() == u + 1, "letting go writes three lanes, one undo step (" + std::to_string(laned(0)) + ", " + std::to_string(laned(1)) + ", " + std::to_string(laned(2)) + " points)");
    // a click on a lane shows it in the arrangement
    const SkRect r = P->partRect(SP::Lane, 1);
    check(!r.isEmpty(), "its lanes stand under the room");
    tap(P, r);
    M->selectOnly(k);
  }

  // ------------------------------------------------------------------------------------------ saved with the song
  {
    S->setSpace("wall", fm::Value::str("glass"));
    const std::string file = R.out + "/stage.421";
    std::string err;
    check(S->saveCopy(file, err), "the song is written " + err);
    song::Song T;
    check(T.open(file, err), "and opens again " + err);
    const auto p = S->place(k), q = T.place(k);
    const std::string pid = st::axisPid(*S, k, 0);
    check(T.space().get("on").boolean() && T.space().get("wall").str() == "glass" && T.placed(k) && !T.placed(dry) && nearTo(p.x, q.x, 1e-6) && nearTo(p.y, q.y, 1e-6) && nearTo(p.z, q.z, 1e-6) &&
          T.pauto.count(pid) && T.pauto.at(pid).size() == S->pauto.at(pid).size(), "Space, the room, every place and the move are in the song file");
    undoTo(u);
    M->selectOnly(k);
    R.settle(0.2);
  }

  // ------------------------------------------------------------------------------------------ the test sound
  {
    song::Engine& E = A->engine();
    const int n = E.roomTests;
    tap(P, P->partRect(SP::TestB));
    check(P->testing() && E.roomTests == n + 1, "Test sound plays in the room");
    const SkRect w = P->winRect();
    const SkPoint q = P->testAt();
    R.drag(w.left() + q.x(), w.top() + q.y(), w.left() + q.x() + 70, w.top() + q.y() - 20, 6);
    check(E.roomTests > n + 2 && std::hypot(P->testAt().x() - q.x() - 70, P->testAt().y() - q.y() + 20) < 4, "its marker is dragged, the sound goes with it");
    R.shot("stage-test");
    tap(P, P->partRect(SP::RoundSw));
    R.settle(0.6);
    check(P->testRound(), "Goes round");
    P->setTestRound(false);
    const int m = E.roomTests;
    M->setView(MO::kConsole);
    R.settle(0.2);
    check(!P->testing() && E.roomTests == m + 1, "leaving the Stage stops it");
    M->setView(MO::kStage);
    R.settle(0.3);
    P->setTest(true);
    M->opts.meters = true;
    M->optsChanged();
    R.settle(0.2);
    check(P->hidden() && !P->testing(), "so do the Level meters over it");
    M->opts.meters = false;
    M->optsChanged();
    R.settle(0.2);
    check(!P->hidden() && M->stageView(), "and without them the Stage is back");
  }

  // ------------------------------------------------------------------------------------------ the camera
  {
    const SkRect w = P->winRect(), v = P->viewRect();
    const float yaw = M->opts.stYaw;
    R.drag(w.left() + v.left() + 30, w.top() + v.bottom() - 60, w.left() + v.left() + 130, w.top() + v.bottom() - 80, 8);
    R.settle(0.1);
    check(M->opts.stYaw > yaw + 0.1f, "dragging the ground turns the room");
    const size_t un = undos();
    tap(P, P->partRect(SP::ZoomB, 1));
    check(M->opts.stZoom > 1.1f && undos() == un, "+ makes it larger; looking is no undo step");
    tap(P, P->partRect(SP::CamB, 1));
    check(M->opts.stCam == ui::RoomCam::Inside, "Inside");
    R.shot("stage-inside");
    const auto js = app.frame().prefs.get("window.mixerView");
    check(js.get("view") == "stage" && nearTo(js.getNum("cam", -1), 1, 0.01) && nearTo(js.getNum("zoom", -1), M->opts.stZoom, 0.01) && nearTo(js.getNum("yaw", -9), M->opts.stYaw, 0.01), "the settings keep the view and the camera (" + js.dump() + ")");
    tap(P, P->partRect(SP::CamB, 2));
    R.shot("stage-top");
    tap(P, P->partRect(SP::CamB, 0));
    R.click(w.left() + v.left() + 30, w.top() + v.bottom() - 60, 1, 0);
    R.click(w.left() + v.left() + 30, w.top() + v.bottom() - 60, 2, 0);
    R.settle(0.1);
    check(nearTo(M->opts.stZoom, 1, 1e-6) && nearTo(M->opts.stYaw, MO().stYaw, 1e-6), "a double-click on the ground puts it back");
  }

  // ------------------------------------------------------------------------------------------ what it costs
  auto differs = [&](const char* when) {  // round shapes cut by a redraw's edge may differ by a shade: 24 of 255
    std::vector<SkColor> px;
    const SkRect r = M->winRect();
    for (int y = (int)r.top(); y < (int)r.bottom(); ++y) for (int x = (int)r.left(); x < (int)r.right(); ++x) px.push_back(R.px(x, y));
    R.shot("stage-redrawn");
    size_t i = 0;
    int n = 0, sx = 0, sy = 0;
    for (int y = (int)r.top(); y < (int)r.bottom(); ++y)
      for (int x = (int)r.left(); x < (int)r.right(); ++x, ++i) {
        const SkColor p = R.px(x, y);
        const int d = std::max({std::abs((int)SkColorGetR(p) - (int)SkColorGetR(px[i])), std::abs((int)SkColorGetG(p) - (int)SkColorGetG(px[i])), std::abs((int)SkColorGetB(p) - (int)SkColorGetB(px[i]))});
        if (d > 24) { ++n; sx = x; sy = y; }
      }
    check(n < 30, std::string("frames so far equal a full redraw ") + when + " (" + std::to_string(n) + " pixels differ" + (n ? ", one at " + std::to_string(sx) + "," + std::to_string(sy) : "") + ")");
  };
  auto still = [&](const char* when) {
    R.settle(4);  // (a wake that waits for something else in the window is over)
    int n = 0;
    const uint64_t d0 = app.ui().stats().framesDrawn, b0 = app.ui().stats().framesBlitOnly;
    for (int i = 0; i < 40; ++i) n += R.frame();
    if (n) std::printf("     playing %d, meters fall %d, gliding %d, test %d, drawn %d, only copied %d\n", (int)A->playing(), (int)M->metersIdle(), (int)P->gliding(), (int)P->testing(), (int)(app.ui().stats().framesDrawn - d0), (int)(app.ui().stats().framesBlitOnly - b0));
    check(n == 0, std::string("standing still it draws nothing ") + when + " (" + std::to_string(n) + " frames)");
  };
  M->selectOnly(k);
  R.settle(1.5);
  differs("at rest");
  still("with Space on");
  {
    space();
    R.settle(0.8);
    const int b0 = P->backs, l0 = P->lanePics;
    R.settle(1);
    check(P->seen(a).level > 0.02f, "the sounds show their levels while the song plays");
    check(P->backs == b0 && P->lanePics == l0, "while it plays the room and the lanes are not drawn again (" + std::to_string(P->backs - b0) + ", " + std::to_string(P->lanePics - l0) + ")");
    differs("while playing");
    P->setCam(ui::RoomCam::Inside);
    R.settle(0.5);
    differs("while playing, from inside");
    P->setCam(ui::RoomCam::Outside);
    space();
    R.settle(1.2);
    differs("after a stop");
    still("after a stop");
    check(P->seen(a).level < 0.02f, "the levels fell");
  }

  // ------------------------------------------------------------------------------------------ any size of the Mixer
  {
    int bad = 0, small = 0;
    std::string first;
    for (const float w : {0.f, 1100.f, 940.f, 820.f, 700.f, 600.f, 520.f, 440.f, 360.f})
      for (const float h : {640.f, 420.f, 300.f, 220.f}) {
        M->setPlace(10, 40, w, h);
        R.settle(0.05);
        const SkRect in = P->bounds();
        std::vector<SkRect> all;
        for (int what = SP::SpaceSw; what <= SP::RoundSw; ++what) for (int i = -1; i < 7; ++i) if (const SkRect r = P->partRect((SP::What)what, i); !r.isEmpty()) all.push_back(r);
        std::string why;
        for (size_t i = 0; i < all.size(); ++i) {
          if (!in.contains(all[i])) why = "a button stands outside";
          for (size_t j = 0; j < i; ++j) if (all[i] != all[j] && SkRect::Intersects(all[i].makeInset(.5f, .5f), all[j].makeInset(.5f, .5f))) why = "two buttons overlap";
        }
        if (!Q->hidden()) {
          std::vector<SkRect> q;
          for (int what = PN::SpaceOn; what <= PN::Speakers; ++what) if (const SkRect r = Q->partRect((PN::What)what); !r.isEmpty()) q.push_back(r);
          for (ui::Slider* s : {Q->heightSlider(), Q->widthSlider(), Q->trimSlider(), Q->amountSlider(), Q->tailSlider()}) if (!s->hidden()) q.push_back(s->frame());
          for (size_t i = 0; i < q.size(); ++i) {
            if (!Q->bounds().contains(q[i])) why = "the panel's part stands outside";
            for (size_t j = 0; j < i; ++j) if (SkRect::Intersects(q[i].makeInset(.5f, .5f), q[j].makeInset(.5f, .5f))) why = "two parts of the panel overlap";
          }
        }
        if (P->winRect().right() > M->winRect().right() + .5f || (M->opts.pinMaster && w >= 700 && P->winRect().right() > M->master()->winRect().left() + .5f)) why = "the room reaches under the Master";
        if (!why.empty()) { if (!bad++) first = " " + std::to_string((int)w) + " x " + std::to_string((int)h) + ": " + why; }
        if (w == 700 || w == 440 || w == 1100) R.shot("stage-size-" + std::to_string((int)w) + "x" + std::to_string((int)h));
        ++small;
      }
    check(bad == 0, "in " + std::to_string(small) + " sizes nothing overlaps or is cut off" + first);
    M->setPlace(10, 40, 0, 640);
    R.settle(0.2);
  }

  // ------------------------------------------------------------------------------------------ and back
  {
    auto tapOn = [&](ui::View* v) { const SkRect r = v->winRect(); R.click(r.centerX(), r.centerY(), 1, 0); R.settle(0.1); };
    tapOn(M->showButton());
    for (const auto& row : app.ui().topLayer()->children()) if (row->describe() == "Cables") { tapOn(row.get()); break; }
  }
  R.settle(0.2);
  check(M->view() == MO::kConsole && M->opts.cables, "Cables goes to the Console: no channels stand in the Stage for them");
  M->setCables(false);
  R.settle(0.2);
  check(P->hidden() && Q->hidden() && (int)shown().size() == before, "back in the Console every channel shows again (" + std::to_string(shown().size()) + " of " + std::to_string(before) + ")");
  while (undos() > undo0 && S->undo()) {}
  const_cast<fm::Store&>(S->history()).setLimits(64u << 20, 0);
  for (size_t i = 0; i < folds.size() && i < S->tracks.size(); ++i) if (S->tracks[i].fold != folds[i]) S->setFold((int)i, folds[i]);
  A->edited(true);
  M->opts = keep;
  M->optsChanged();
  M->setPlace(place0.x(), place0.y(), width0, height0);
  R.settle(0.3);
}

}  // namespace fn
