// Fortuan Native: checks of the moves of the notes (Ilja's picks 11, 20, 21, 22, 27 of 24 Dec 2026): pianoroll/note_moves.cpp,
// moves_window.cpp, moves_canvas.cpp. Called from pianoroll_test.cpp. Alone: fortuan_native_pianoroll_test --only moves
#pragma once
#include <set>

#include "pianoroll/note_moves.h"
#include "tests/note_canvas_checks.h"

template <class Check>
void moveChecks(Check& check) {
  using V = std::vector<pr::Note>;
  using C = std::vector<char>;
  auto mk = [](double s, double l, int p, double v) { pr::Note n; n.s = s; n.l = l; n.p = p; n.v = v; return n; };
  auto is = [](double a, double b) { return std::fabs(a - b) < 1e-6; };
  auto sorted = [](V n) { std::stable_sort(n.begin(), n.end(), [](const pr::Note& a, const pr::Note& b) { return a.s < b.s; }); return n; };
  auto rows = [&](const V& n) { std::vector<int> r; for (auto& x : sorted(n)) r.push_back(x.p); return r; };
  using I = std::vector<int>;
  const V chord = {mk(0, 1, 60, .5), mk(0, 1, 64, .6), mk(0, 1, 67, .7)};
  {  // ---- arpeggiate
    V n = chord; C s(3, 1);
    check(pr::arpeggiate(n, s, {}) == 1 && rows(n) == I{60, 64, 67, 60} && is(sorted(n)[3].s, .75) && is(sorted(n)[3].l, .25), "Arpeggiate up: sixteenths as long as the chord");
    check(s == C(4, 1), "the new notes are selected");
    n = chord; s.assign(3, 1);
    pr::arpeggiate(n, s, {pr::Arp::Down, .25, 50});
    check(rows(n) == I{67, 64, 60, 67} && is(n[0].l, .125), "down, half as long");
    n = chord; s.assign(3, 1);
    pr::arpeggiate(n, s, {pr::Arp::UpDown, .125, 100});
    check(rows(n) == I{60, 64, 67, 64, 60, 64, 67, 64}, "up and down: the ends come once");
    n = {mk(.02, 1, 60, .5), mk(0, 1, 67, .5), mk(.04, 1, 64, .5)}; s.assign(3, 1);
    pr::arpeggiate(n, s, {pr::Arp::Played, .25, 100});
    check(rows(n)[0] == 67 && rows(n)[1] == 60 && rows(n)[2] == 64, "as played: in the order they start");
    n = {mk(0, 4, 60, .5), mk(0, 4, 64, .5), mk(1, 1, 62, .5), mk(1, 1, 65, .5), mk(3, 1, 72, .5)}; s = {1, 1, 1, 1, 0};
    check(pr::arpeggiate(n, s, {pr::Arp::Up, .5, 100}) == 2 && rows(n) == I{60, 64, 62, 65, 72} && std::count(s.begin(), s.end(), 1) == 4, "a chord plays until the next one; what is not selected stays");
    n = {mk(0, 1, 60, .5), mk(1, 1, 64, .5)}; s.assign(2, 1);
    check(pr::arpeggiate(n, s, {}) == 0 && n.size() == 2, "notes one after the other are no chord");
  }
  {  // ---- shuffle
    const V line = {mk(0, .5, 60, .2), mk(1, .25, 62, .4), mk(2, 1, 64, .6), mk(3, .75, 65, .8)};
    const C all(4, 1);
    bool differs = true, keeps = true, again = true;
    I last;
    for (unsigned k = 1; k <= 30; ++k) {
      V n = line;
      pr::shuffle(n, all, {k, 0, 0});
      I r = rows(n), q = r;
      std::sort(q.begin(), q.end());
      differs &= r != rows(line);
      keeps &= q == rows(line) && is(n[2].s, 2) && is(n[2].v, .6) && is(n[2].l, 1);
      V m = line;
      pr::shuffle(m, all, {k, 0, 0});
      again &= rows(m) == r;
    }
    check(differs && keeps && again, "Shuffle: the same pitches in another order, everything else stays, a number always gives the same order");
    V n = line;
    pr::shuffle(n, all, {0, 3, 5});
    std::multiset<double> v, l;
    for (auto& x : n) { v.insert(x.v); l.insert(x.l); }
    check(rows(n) == rows(line) && v == std::multiset<double>{.2, .4, .6, .8} && l == std::multiset<double>{.25, .5, .75, 1}, "velocities and lengths change places, pitches stay");
    n = line;
    pr::shuffle(n, {1, 1, 0, 0}, {1, 0, 0});
    check(rows(n) == I{62, 60, 64, 65}, "only the selected ones");
    bool clean = true;
    for (unsigned k = 1; k <= 30; ++k) {
      V c = {mk(0, 1, 60, .5), mk(0, 1, 64, .5), mk(1, 1, 60, .5), mk(1, 1, 64, .5)};
      pr::shuffle(c, C(4, 1), {k, 0, 0});
      clean &= c[0].p != c[1].p && c[2].p != c[3].p;
    }
    check(clean, "a chord never gets the same pitch twice");
  }
  {  // ---- speed
    pr::Warp w;
    check(w.straight() && is(w.at(.3), .3), "a straight curve changes nothing");
    w.amount(.5);
    V n;
    for (int i = 0; i < 8; ++i) n.push_back(mk(4 + i * .5, .5, 60 + i, .5));
    const V was = n;
    pr::warp(n, C(8, 1), w);
    bool less = true;
    for (int i = 1; i < 7; ++i) less &= n[(size_t)i + 1].s - n[(size_t)i].s < n[(size_t)i].s - n[(size_t)i - 1].s && n[(size_t)i].l < n[(size_t)i - 1].l;
    check(less && is(n[0].s, 4) && is(n[7].s + n[7].l, 8), "faster to the end: every step shorter, the first start and the last end stay");
    n = was;
    w.amount(-.5);
    pr::warp(n, C(8, 1), w);
    check(n[1].s - n[0].s < n[7].s - n[6].s, "slower to the end");
    n = was;
    w.lengths = false;
    pr::warp(n, C(8, 1), w);
    check(is(n[3].l, .5) && !is(n[3].s, was[3].s), "without the lengths");
    bool up = true;
    for (double a = -1; a <= 1; a += .1) {
      w.amount(a);
      for (double t = 0; t < 1; t += .01) up &= w.at(t + .01) > w.at(t);
      up &= std::fabs(w.amount() - a) < 1e-9;
    }
    check(up, "time never stands still or runs back");
  }
  {  // ---- flam
    V n = {mk(1, .5, 38, .8), mk(2, .5, 38, .8)}; C s = {1, 0};
    check(pr::flam(n, s, {2, 30, 50, 0}, 120, 0) == 0 && n.size() == 4 && is(n[2].s, 1 - .06) && is(n[3].s, 1 - .12) && is(n[2].v, .4) && n[3].v < n[2].v && is(n[2].s + n[2].l, 1), "Flam: two soft notes 30 ms apart before the hit, at 120 bpm");
    check(s == C{1, 0, 1, 1}, "they are selected with it");
    n = {mk(0, .5, 38, .8), mk(.5, .5, 38, .8)}; s = {1, 1};
    check(pr::flam(n, s, {1, 30, 50, 0}, 120, 0) == 1 && n.size() == 3 && n[0].l < .5 && is(n[0].l, .44), "no room before the clip's start; the note before it makes room");
    n = {mk(1, .5, 60, .8)}; s = {1};
    pr::flam(n, s, {1, 30, 50, -1}, 120, 0);
    check(n[1].p == 59, "a grace note from below");
  }
}

template <class T>
void noteMovesChecks(T t) {
  using ui::PrCanvas;
  using K = ui::MoveEdit;
  auto& [app, A, S, R, id, check, frame, settle, shot, press, release, click, drag, key] = t;
  moveChecks(check);
  A->openPianoRoll(id);
  settle(0.4);
  R->setHost(false);
  R->setFold(false);
  settle(0.4);
  PrCanvas* C = R->canvas();
  auto& cmds = app.frame().cmds;
  auto is = [](double a, double b, double e = 1e-6) { return std::fabs(a - b) < e; };
  int ti, ci;
  S->findClip(id, ti, ci);
  const double z = S->tracks[(size_t)ti].clips[(size_t)ci].off;
  auto mk = [](double s, double l, int p, double v) { pr::Note n; n.s = s; n.l = l; n.p = p; n.v = v; return n; };
  const std::vector<pr::Note> line = {mk(z, .5, 60, .5), mk(z + 1, .5, 64, .6), mk(z + 2, .5, 67, .7), mk(z + 3, .5, 62, .3)};
  const std::vector<pr::Note> chords = {mk(z, 1, 60, .5), mk(z, 1, 64, .5), mk(z, 1, 67, .5), mk(z + 1, 1, 62, .5), mk(z + 1, 1, 65, .5)};
  const std::vector<pr::Note> before = S->clipNotes(id);
  const int root = R->root, scale = R->scale;
  const bool lock = R->scaleLock;
  const double snap = R->snap;
  R->root = 0; R->scale = 0; R->scaleLock = false; R->snap = .25;
  auto fresh = [&](const std::vector<pr::Note>& v, const std::vector<int>& sel) {
    if (ui::View* w = R->toolWindow(ui::PianoRoll::WMoves)) { w->key({true, false, Key::Escape, 0}); frame(); }
    S->setClipNotes(id, v, false, "test notes");
    R->songChanged();
    C->ppb = 60; C->x0 = z - 2; C->rowH = 11; C->y0 = 0; C->y0 = C->yOf(74) - PrCanvas::RUL;
    R->setTool(ui::PianoRoll::Tool::Select);
    R->selectIdx(sel, false);
    frame();
  };
  auto org = [&] { return C->winRect(); };
  auto mid = [&](int i) { const SkRect r = C->noteRect(R->notes[(size_t)i]); return SkPoint{org().left() + r.centerX(), org().top() + r.centerY()}; };
  auto undos = [&] { return S->history().undoSteps().size(); };
  auto undo = [&] { A->undo(); settle(0.05); };
  auto open = [&] { return R->toolWindow(ui::PianoRoll::WMoves) != nullptr; };
  const uint32_t both = kPrimary | kAlt;

  // ---- 11: velocity on the note
  fresh(line, {0, 1});
  size_t u = undos();
  SkPoint p = mid(1);
  press(p.x(), p.y(), 0, both);
  app.pointer({PointerEvent::Move, p.x(), p.y() - 20, 0, 1, both});
  frame();
  shot("moves-velocity");
  release(p.x(), p.y() - 20, 0, both);
  settle(0.05);
  check(is(R->notes[0].v, .5 + 20 / 127., 2e-3) && is(R->notes[1].v, .6 + 20 / 127., 2e-3) && is(R->notes[2].v, .7, 2e-3), "Cmd + Option and up on a selected note: all selected are 20 louder (" + std::to_string(R->notes[1].v * 127) + ")");
  check(undos() == u + 1 && R->notes.size() == 4 && is(R->notes[1].s, z + 1) && R->notes[1].p == 64, "one undo step; nothing copied, nothing moved");
  undo();
  check(is(R->notes[1].v, .6, 2e-3), "undone");
  p = mid(3);
  drag(p.x(), p.y(), p.x(), p.y() + 300, 0, both);
  settle(0.05);
  check(is(R->notes[3].v, 1 / 127., 2e-3) && is(R->notes[1].v, .6, 2e-3) && R->selected() == std::vector<int>{3}, "on another note: that one alone, never below 1");
  R->selectIdx({0, 1}, false);
  p = mid(3);
  click(p.x(), p.y(), 0, both);
  check(R->selected() == std::vector<int>({0, 1, 3}), "a click with the keys: the note joins the selection");
  p = mid(1);
  const SkPoint in{p.x() - org().left(), p.y() - org().top()};
  check(C->cursorAt(in, both) == Cursor::SizeV && C->cursorAt(in, 0) == Cursor::Move, "the pointer shows it");
  check(C->hintAt(in).find("velocity") != std::string::npos, "the hint says it");
  p = mid(1);
  press(p.x(), p.y(), 0, kAlt);  // Option first, Cmd while it goes: a copy off the grid, as before
  app.pointer({PointerEvent::Move, p.x() + 20, p.y(), 0, 1, both});
  release(p.x() + 20, p.y(), 0, both);
  settle(0.05);
  check(R->notes.size() == 7, "Option first and Cmd during the drag still copies, off the grid");

  // ---- typed
  fresh(line, {0, 2});
  u = undos();
  auto type = [&](const char* what) { for (const char* c = what; *c; ++c) app.text({std::string(1, *c)}); frame(); };
  C->focus();
  key(Key::V, both);
  settle(0.05);
  shot("moves-type-velocity");
  type("100");
  key(Key::Enter);
  settle(0.05);
  check(is(R->notes[0].v, 100 / 127., 2e-3) && is(R->notes[2].v, 100 / 127., 2e-3) && is(R->notes[1].v, .6, 2e-3) && undos() == u + 1, "Cmd + Option + V, 100, Enter: the selected notes have velocity 100");
  check(C->focused(), "and the keys go to the notes again");
  key(Key::V, both);
  type("+10");
  key(Key::Enter);
  check(is(R->notes[0].v, 110 / 127., 2e-3), "+10 adds to what each has");
  key(Key::V, both);
  type("300");
  key(Key::Enter);
  key(Key::Escape);
  check(is(R->notes[0].v, 110 / 127., 2e-3) && C->focused(), "300 is none; Escape leaves it");
  R->selectIdx({}, false);
  key(Key::V, both);
  check(C->focused(), "nothing selected: no box");

  // ---- 20: arpeggiate
  fresh(chords, {0, 1, 2, 3, 4});
  u = undos();
  cmds.run("note.arpeggiate");
  settle(0.1);
  check(open() && R->notes.size() == 8 && R->selCount() == 8 && undos() == u + 1, "Arpeggiate: two chords become eight sixteenths at once, one undo step (" + std::to_string(R->notes.size()) + ")");
  shot("moves-arpeggiate");
  R->moves().arp.step = .5;
  R->moves().apply(true);
  check(R->notes.size() == 4, "another speed: worked out from the chords again");
  undo();
  check(R->notes.size() == 8 && R->selCount() == 8 && is(R->moves().arp.step, .25), "undo: the notes and the setting of before");
  undo();
  check(R->notes.size() == 5 && R->selCount() == 5, "undo again: the chords, selected");
  R->moves().arp.order = pr::Arp::Down;
  R->moves().apply(true);
  check(R->notes.size() == 8 && R->notes[0].p == 67, "and on from there");
  R->moves().putBack();
  check(R->notes.size() == 5 && is(S->clipNotes(id)[0].l, 1), "Put back");
  R->moves().arp.order = pr::Arp::Up;
  cmds.run("note.arpeggiate");
  settle(0.05);
  check(!open() && R->notes.size() == 5, "the command again closes it");

  // ---- 21: shuffle
  fresh(line, {0, 1, 2, 3});
  auto rows = [&] { std::vector<int> r; for (auto& n : R->notes) r.push_back(n.p); return r; };
  const std::vector<int> was = rows();
  cmds.run("note.shufflePitch");
  settle(0.1);
  const std::vector<int> one = rows();
  shot("moves-shuffle");
  bool other = false;
  for (int i = 0; i < 6 && !other; ++i) { cmds.run("note.shufflePitch"); settle(0.02); other = rows() != one; }
  std::vector<int> set = rows(), set0 = was;
  std::sort(set.begin(), set.end()); std::sort(set0.begin(), set0.end());
  check(open() && one != was && other && set == set0, "Shuffle: other places for the same pitches, again = another order");
  cmds.run("note.shuffleVel");
  settle(0.05);
  std::vector<double> v;
  for (auto& n : R->notes) v.push_back(n.v);
  std::sort(v.begin(), v.end());
  check(rows() != was && is(v[0], .3, 2e-3) && is(v[3], .7, 2e-3), "the velocities too, the pitches keep their order");
  R->selectIdx({0, 1}, false);
  check(!R->moves().made(), "another selection starts anew");

  // ---- 22: speed
  fresh(line, {0, 1, 2, 3});
  u = undos();
  cmds.run("note.speed");
  settle(0.1);
  check(open() && undos() == u && !C->curveRect().isEmpty() && is(R->notes[1].s, z + 1), "Speed: the curve lies over the notes, nothing has changed yet");
  auto dot = [&] { const SkPoint d = C->curveDot(); return SkPoint{org().left() + d.x(), org().top() + d.y()}; };
  p = dot();
  const SkPoint od{p.x() - org().left(), p.y() - org().top()};
  check(C->cursorAt(od, 0) == Cursor::Move && C->hintAt(od).find("faster") != std::string::npos, "its dot says what it does");
  drag(p.x(), p.y(), p.x() + 30, p.y() + 20);
  settle(0.1);
  shot("moves-speed");
  check(R->notes[1].s > z + 1.1 && R->notes[3].s - R->notes[2].s < R->notes[1].s - R->notes[0].s && is(R->notes[3].s + R->notes[3].l, z + 3.5, 1e-4) && undos() == u + 1, "the dot down and right: faster to the end, one undo step");
  const double there = R->notes[1].s;
  undo();
  check(is(R->notes[1].s, z + 1) && R->moves().curve.straight() && R->selCount() == 4, "undo: the notes and the curve are straight");
  A->redo();
  settle(0.05);
  check(is(R->notes[1].s, there, 1e-4) && !R->moves().curve.straight(), "redo: both again");
  p = dot();
  app.pointer({PointerEvent::Down, p.x(), p.y(), 0, 2, 0});
  app.pointer({PointerEvent::Up, p.x(), p.y(), 0, 2, 0});
  settle(0.05);
  check(is(R->notes[1].s, z + 1, 1e-4), "double-click: as they were");
  R->moves().start(K::None);
  cmds.run("note.speed");
  settle(0.05);

  // ---- 27: flam
  fresh(line, {1, 2});
  u = undos();
  cmds.run("note.flam");
  settle(0.1);
  shot("moves-flam");
  check(open() && R->notes.size() == 6 && R->selCount() == 4 && undos() == u + 1, "Flam: a small note before each selected note");
  R->moves().flam.count = 3;
  R->moves().apply(true);
  check(R->notes.size() == 10, "three each, not on top of the first ones");
  R->moves().flam.count = 1;
  R->moves().putBack();
  check(R->notes.size() == 4, "Put back");

  // ---- the lists
  fresh(line, {0});
  bool all = true;
  for (const char* c : {"note.arpeggiate", "note.shufflePitch", "note.shuffleVel", "note.shuffleLen", "note.speed", "note.flam", "note.typeVelocity"}) all &= cmds.find(c) != nullptr;
  int listed = 0;
  for (const auto& m : R->shapeItems()) if (m.label.find("...") != std::string::npos) ++listed;
  check(all && listed == 6, "commands for all of it; the Shape menu lists the six moves");
  fresh(before, {});  // as it was, for the checks after these
  R->root = root; R->scale = scale; R->scaleLock = lock; R->snap = snap;
}
