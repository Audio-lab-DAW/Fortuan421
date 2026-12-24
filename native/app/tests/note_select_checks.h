// Fortuan Native: checks of the box around selected notes, its bar, Pick notes and the wheel's nudge (pianoroll/select_box.cpp,
// pick_notes.cpp), called from pianoroll_test.cpp. Alone: fortuan_native_pianoroll_test --only select
#pragma once
#include <chrono>
#include <thread>

#include "pianoroll/pick_notes.h"
#include "pianoroll/select_box.h"
#include "tests/note_canvas_checks.h"

template <class Check>
void pickChecks(Check& check) {
  auto mk = [](double s, double l, int p, double v) { pr::Note n; n.s = s; n.l = l; n.p = p; n.v = v; return n; };
  // two chords, played a little apart, with a tune that sounds over the second
  const std::vector<pr::Note> ns = {mk(0, 1, 60, .5), mk(.02, 1, 64, .6), mk(.03, 1, 67, .7), mk(1.5, 2, 72, .9), mk(2, 1, 59, .4), mk(2.01, 1, 65, .5), mk(3.25, .5, 60, .8)};
  const std::vector<int> all = {0, 1, 2, 3, 4, 5, 6};
  using P = pr::PickBy;
  using V = std::vector<int>;
  const auto beat = [](double b) { return std::fabs(b - std::round(b)) < .09; };
  check(pr::pickNotes(ns, all, P::Top) == V{2, 3}, "Top notes: the highest where it starts, a held note over it counts");
  check(pr::pickNotes(ns, all, P::Low) == V{0, 3, 4, 6}, "Lowest notes");
  check(pr::pickNotes(ns, all, P::Second) == V{3, 6}, "Every second: a chord counts as one");
  check(pr::pickNotes(ns, all, P::Louder, .65) == V{2, 3, 6} && pr::pickNotes(ns, all, P::Louder) == V{2, 3, 6}, "Louder than a number, or than their average");
  check(pr::pickNotes(ns, all, P::OffBeats, -1, beat) == V{3, 6}, "Off-beats: a chord played a little late is still on the beat");
  check(pr::pickNotes(ns, {6}, P::SamePitch) == V{0, 6}, "Same pitch: every note of the clip on it");
  check(pr::pickNotes(ns, {0, 1}, P::Top) == V{1}, "only among the notes it is given");
  check(pr::pickNotes(ns, {}, P::Top).empty() && pr::pickNotes({}, {}, P::Louder).empty(), "nothing given, nothing picked");
}

template <class T>
void noteSelectChecks(T t) {
  using ui::PrCanvas;
  auto& [app, A, S, R, id, check, frame, settle, shot, press, release, click, drag, key] = t;
  pickChecks(check);
  A->openPianoRoll(id);
  settle(0.4);
  const bool host = R->inClip, fold = R->fold;
  R->setHost(false);
  R->setFold(false);
  settle(0.4);
  PrCanvas* C = R->canvas();
  ui::SelectBar* B = R->selectBar();
  const auto is = [](double a, double b) { return std::fabs(a - b) < 1e-6; };
  const std::vector<pr::Note> was = S->clipNotes(id);
  int ti, ci;
  S->findClip(id, ti, ci);
  const double z = S->tracks[(size_t)ti].clips[(size_t)ci].off;
  auto mk = [](double s, double l, int p, double v) { pr::Note n; n.s = s; n.l = l; n.p = p; n.v = v; return n; };
  const std::vector<pr::Note> ns = {mk(z, .5, 60, .9), mk(z + 1, .5, 64, .5), mk(z + 1.5, .25, 67, .7), mk(z + 2, .9, 62, .4), mk(z + 3, .5, 72, .8)};
  const int root = R->root, scale = R->scale;
  const bool lock = R->scaleLock;
  const double snap = R->snap;
  R->root = 0; R->scale = 0; R->scaleLock = false; R->snap = .25;
  auto fresh = [&](const std::vector<pr::Note>& v, bool fit = true) {
    S->setClipNotes(id, v, false, "test notes");
    R->songChanged();
    if (fit) { C->ppb = 60; C->x0 = z - 2; C->rowH = 11; C->y0 = 0; C->y0 = C->yOf(72) - PrCanvas::RUL; }
    R->setTool(ui::PianoRoll::Tool::Select);
    R->selectIdx({0, 1, 2, 3}, false);
    frame();
  };
  auto org = [&] { return C->winRect(); };
  auto at = [&](int hand) { for (const auto& [h, p] : C->handles()) if (h == hand) return SkPoint{org().left() + p.x(), org().top() + p.y()}; return SkPoint{-1, -1}; };
  auto pull = [&](int hand, float dx, float dy, uint32_t mods = 0) { const SkPoint p = at(hand); drag(p.x(), p.y(), p.x() + dx, p.y() + dy, 0, mods); };
  auto undos = [&] { return S->history().undoSteps().size(); };
  auto back = [&] { A->undo(); settle(0.05); };
  auto rows = [&] { std::string s; for (auto& n : R->notes) s += std::to_string(n.p) + " "; return s; };
  auto times = [&] { std::string s; for (auto& n : R->notes) s += std::to_string(n.s - z) + "+" + std::to_string(n.l) + " "; return s; };

  // ---- when there is a box
  fresh(ns);
  check(C->handles().size() == 8 && B->shown(), "a box with eight handles stands around the selected notes, its bar over it (" + std::to_string(C->handles().size()) + ")");
  {
    const SkRect b = B->barRect(), box = C->boxRect().makeOffset(org().left(), org().top());
    check(b.bottom() < box.top() && b.left() >= org().left() + PrCanvas::KEYW && b.right() <= org().right(), "the bar is over the box, right of the keys");
    check(!B->quant->hidden() && !B->strength->hidden(), "in the window it begins with Quantize and Strength");
    check(app.ui().viewAt({b.left() + 2, b.top() + 2}) && app.ui().viewAt({box.centerX(), box.centerY()}) == C, "beside the bar the pointer reaches the notes");
  }
  shot("select-window");
  R->selectIdx({1}, false);
  frame();
  check(C->handles().empty() && !B->shown(), "one note has no box");
  R->selectIdx({0, 1, 2, 3}, false);
  R->setTool(ui::PianoRoll::Tool::Erase);
  check(C->handles().empty(), "Erase has no box in its way");
  R->setTool(ui::PianoRoll::Tool::Select);

  // ---- sides: time
  using H = PrCanvas::Hand;
  size_t u = undos();
  pull(H::HRight, 3 * 60 + 3, 0);  // three beats are twelve steps: twice the span
  check(is(R->notes[1].s, z + 2) && is(R->notes[2].s, z + 3) && is(R->notes[4].s, z + 4) && is(R->notes[0].l, 1) && is(R->notes[4].l, 1.8), "the right side pulled to twice the time: every start on the grid again (" + times() + ")");
  check(undos() == u + 1, "one undo step");
  check(R->selCount() == 4, "the notes stay selected");
  back();
  check(is(R->notes[1].s, z + 1) && is(R->notes[3].l, .9), "undone");
  fresh(ns);
  pull(H::HLeft, 1.5f * 60, 0);
  check(is(R->notes[0].s, z + 1.5) && is(R->notes[1].s, z + 2) && is(R->notes[0].l, .25), "the left side to half the time: the right side stays (" + times() + ")");
  back();
  fresh(ns);
  pull(H::HRight, 20, 0, kShift);
  check(R->notes[3].s > z + 2.05 && !is(std::round((R->notes[3].s - z) * 4) / 4, R->notes[3].s - z), "Shift: free of the grid (" + times() + ")");
  back();
  fresh(ns);
  pull(H::HRight, -900, 0);
  check(R->notes.size() == 5 && R->notes[1].s >= z && R->notes[0].l > 0, "pushed past the other side it stops (" + times() + ")");
  back();

  // ---- top and bottom: pitch
  fresh(ns);
  u = undos();
  pull(H::HTop, 0, -7 * 11);
  check(R->notes[0].p == 60 && R->notes[1].p == 68 && R->notes[2].p == 74 && R->notes[3].p == 64 && undos() == u + 1, "the top side spreads the pitches, the lowest stays (" + rows() + ")");
  back();
  fresh(ns);
  pull(H::HBottom, 0, -4 * 11);
  check(R->notes[0].p == 64 && R->notes[2].p == 67, "the bottom side brings them together, the highest stays (" + rows() + ")");
  back();
  R->scale = 1; R->scaleLock = true;
  fresh(ns);
  pull(H::HTop, 0, -3 * 11);
  {
    bool in = true;
    for (size_t i = 0; i < 4; ++i) in &= pr::inScale(R->notes[i].p, R->root, pr::scales()[1].mask);
    check(in && R->notes[2].p > 67, "with Scale lock they stay in the key (" + rows() + ")");
  }
  back();
  R->scale = 0; R->scaleLock = false;
  fresh(ns);
  pull(H::HRight | H::HTop, 3 * 60, -7 * 11);
  check(is(R->notes[3].s, z + 3) && R->notes[3].p == 74, "a corner does both");
  back();
  {  // while it is dragged: live, the bar away
    fresh(ns);
    const SkPoint p = at(H::HRight);
    u = undos();
    press(p.x(), p.y());
    app.pointer({PointerEvent::Move, p.x() + 90, p.y(), 0, 1, 0});
    app.pointer({PointerEvent::Move, p.x() + 180, p.y(), 0, 1, 0});
    frame();
    check(is(R->notes[1].s, z + 2) && !B->shown() && undos() == u, "the notes follow the hand, the bar is out of the way");
    shot("select-stretching");
    app.pointer({PointerEvent::Move, p.x(), p.y(), 0, 1, 0});
    release(p.x(), p.y());
    check(is(R->notes[1].s, z + 1) && undos() == u && B->shown(), "back where it began: nothing changed, no undo step");
  }

  // ---- the bar's keys
  auto tap = [&](ui::View* v) { const SkRect r = v->winRect(); click(r.centerX(), r.centerY()); frame(); };
  fresh(ns);
  tap(B->mirror);
  check(R->notes[0].p == 67 && R->notes[1].p == 63 && R->notes[2].p == 60 && R->selCount() == 4, "Mirror: upside down (" + rows() + ")");
  tap(B->mirror);
  tap(B->longer);
  check(is(R->notes[0].l, 1) && is(R->notes[2].l, .5), "Twice as long");
  tap(B->shorter);
  check(is(R->notes[0].l, .5), "Half as long");
  tap(B->legato);
  check(is(R->notes[0].l, 1) && is(R->notes[1].l, .5), "Legato: up to the next one (" + times() + ")");
  fresh(ns);
  tap(B->reverse);
  {
    double lo = 1e9;
    for (auto& n : R->notes) lo = std::min(lo, n.s);
    check(is(lo, z) && R->notes[0].p == 62, "Reverse: back to front (" + times() + ")");
  }
  check(C->focused() || R->focused(), "the keys leave the keyboard with the notes");
  {
    std::vector<pr::Note> off = ns;
    off[1].s += .06;
    fresh(off);
    tap(B->quant);
    check(is(R->notes[1].s, z + 1), "Quantize works on them");
    fresh(off);
    const size_t n0 = app.ui().layers().size();
    tap(B->adv);
    settle(0.3);
    check(app.ui().layers().size() == n0 + 1 && R->quantizeWindow(), "its arrow opens the short advanced quantize");
    shot("select-advanced");
    R->quant().setStrength(50, true);
    frame();
    check(is(R->notes[1].s, z + 1.03) && is(B->strength->value(), .5), "the bar shows the strength set there");
    R->openQuantize();
    settle(0.3);
    check(R->quantizeWindow() && app.ui().layers().size() == n0 + 1 && R->quantizeWindow()->describe() == "quantize", "its Window key turns it into the Quantize window");
    R->openQuantize();
    frame();
    check(!R->quantizeWindow(), "which closes again");
  }

  // ---- Pick notes
  fresh(ns);
  R->pickNotes(pr::PickBy::Louder, 64 / 127.);
  check(R->selCount() == 2 && R->sel[0] && R->sel[2], "Pick notes: louder than 64, among the selected ones");
  R->selectIdx({}, false);
  R->pickNotes(pr::PickBy::OffBeats);
  check(R->selCount() == 1 && R->sel[2], "off-beats, among all when nothing is selected");
  fresh(ns);
  tap(B->dots);
  settle(0.2);
  shot("select-pick");
  check(app.ui().menuOpen(nullptr) || !app.ui().layers().empty(), "the three dots open the list");
  app.ui().closeLayersAbove(nullptr);
  frame();

  // ---- the wheel
  auto wheel = [&](SkPoint p, float dy, uint32_t mods = 0) {
    ScrollEvent e;
    e.x = p.x(); e.y = p.y(); e.dy = dy; e.mods = mods;
    app.scroll(e);
    frame();
  };
  auto rest = [&] { std::this_thread::sleep_for(std::chrono::milliseconds(450)); settle(0.6); };
  auto over = [&](int i) { const SkRect r = C->noteRect(R->notes[(size_t)i]); return SkPoint{org().left() + r.centerX(), org().top() + r.centerY()}; };
  fresh(ns);
  rest();
  u = undos();
  const float y0 = C->y0;
  const SkPoint p1 = over(1);
  for (int i = 0; i < 3; ++i) wheel(p1, 48);
  check(std::fabs(R->notes[1].s - (z + 1 + 3 * R->fineStep())) < 1e-6 && std::fabs(R->notes[0].s - (z + 3 * R->fineStep())) < 1e-6 && C->y0 == y0, "the wheel on a selected note moves the selection later in fine steps, off the grid");
  wheel(p1, -48);
  rest();
  check(undos() == u + 1 && std::fabs(R->notes[1].s - (z + 1 + 2 * R->fineStep())) < 1e-6, "and back; all of it is one undo step");
  back();
  check(is(R->notes[1].s, z + 1), "undone");
  R->selectIdx({0, 1, 2, 3}, false);
  wheel(over(1), 48, kShift);
  rest();
  check(is(R->notes[1].s, z + 1.25), "Shift: one grid step (" + times() + ")");
  back();
  R->selectIdx({0, 1}, false);
  wheel(over(3), 48);
  check(C->y0 != y0 && is(R->notes[3].s, z + 2), "over a note that is not selected the wheel scrolls");
  wheel(over(1), 48);
  check(is(R->notes[1].s, z + 1), "and a scroll under way does not turn into a nudge");
  rest();
  fresh(ns);
  wheel(over(1), 48);
  R->commit("Something else");
  rest();
  check(S->history().undoSteps().size() && std::fabs(R->notes[1].s - (z + 1 + R->fineStep())) < 1e-6, "another edit takes the nudge with it");

  // ---- a new chord has no box, picking it up has
  fresh(ns);
  R->opts.stamp = 1;
  R->setTool(ui::PianoRoll::Tool::Draw);
  click(org().left() + C->xOf(z + 4.05), org().top() + C->yOf(65) + 5);
  check(R->selCount() > 1 && C->handles().empty(), "no box around a chord that was just drawn");
  R->opts.stamp = 0;
  frame();
  drag(org().left() + C->xOf(z) - 8, org().top() + C->yOf(68), org().left() + C->xOf(z + 3) - 3, org().top() + C->yOf(59), 1);
  check(R->selCount() == 4 && C->handles().size() == 8 && B->shown(), "a box pulled around notes with the right button shows it, with Draw too (" + std::to_string(R->selCount()) + ")");

  // ---- in the clip
  fresh(ns);
  R->setHost(true);
  settle(0.6);
  R->selectIdx({0, 1, 2, 3}, false);
  frame();
  check(B->shown() && B->quant->hidden() && !B->mirror->hidden(), "in the clip the bar has the shapes, Quantize is in the clip's own bar");
  {
    const SkRect b = B->barRect(), c = C->winRect();
    check(b.top() >= c.top() && b.bottom() <= c.bottom() && b.left() >= c.left() && b.right() <= c.right(), "it stays inside the clip");
  }
  check(C->handles().size() == 8, "notes at the clip's start and on its lowest row keep all eight handles (" + std::to_string(C->handles().size()) + ")");
  shot("select-in-clip");
  S->setClipNotes(id, was, false, "test notes");
  R->root = root; R->scale = scale; R->scaleLock = lock; R->snap = snap;
  R->selectIdx({}, false);
  R->setHost(host);
  R->setFold(fold);
  R->refreshBar();
  R->songChanged();
  settle(0.3);
}
