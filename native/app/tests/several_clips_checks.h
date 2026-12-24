// Fortuan Native: checks of editing several clips together (pianoroll/several_clips.cpp), called from pianoroll_test.cpp.
#pragma once
#include "pianoroll/clip_tabs.h"

template <class T>
void severalClipsChecks(T t) {
  using ui::PrCanvas;
  auto& [app, A, S, R, unused, check, frame, settle, shot, press, release, click, drag, key] = t;
  R->close();
  settle(0.5);
  const int steps0 = (int)S->history().undoSteps().size();
  const auto undoAll = [&] { while ((int)S->history().undoSteps().size() > steps0) A->undo(); settle(0.2); };
  // three tracks one below another that are shown: clips of our own on the first and the third, far behind the song
  std::vector<int> rows;
  for (int i = 0; i < (int)S->tracks.size() && rows.size() < 3; ++i) {
    const song::Track& k = S->tracks[(size_t)i];
    if (k.hidden || k.group || k.bus || k.clips.empty() || !k.clips[0].midi) rows.clear(); else rows.push_back(i);
  }
  check(rows.size() == 3, "the song has three MIDI tracks one below another");
  if (rows.size() < 3) return;
  double end = 0;
  for (const song::Track& k : S->tracks) for (const song::Clip& c : k.clips) end = std::max(end, c.start + c.len);
  const double at = std::ceil(end / 16) * 16 + 16;
  auto mk = [](double s, double l, int p) { pr::Note n; n.s = s; n.l = l; n.p = p; n.v = .8; return n; };
  const auto make = [&](int row, double start, double len, std::vector<pr::Note> ns) {
    const std::string id = S->addMidiClip(row, start, len);
    S->setClipNotes(id, std::move(ns), false, "t");
    return id;
  };
  const std::string a = make(rows[0], at + 4, 8, {mk(0, 1, 60), mk(1, 1, 64), mk(2.1, 1, 67)});
  const std::string b = make(rows[2], at, 8, {mk(0, 1, 48), mk(4, 1, 52), mk(6, .5, 65)});  // begins before the first
  const std::string c = make(rows[0], at + 12, 4, {mk(0, 1, 62)});                            // on the first one's track
  A->edited(true);
  const auto starts = [&](const std::string& id) { std::vector<double> r; for (const pr::Note& n : S->clipNotes(id)) r.push_back(n.s); std::sort(r.begin(), r.end()); return r; };
  const auto same = [](const std::vector<double>& x, std::vector<double> y) {
    if (x.size() != y.size()) return false;
    for (size_t i = 0; i < x.size(); ++i) if (std::fabs(x[i] - y[i]) > 1e-6) return false;
    return true;
  };
  const auto steps = [&] { return (int)S->history().undoSteps().size(); };
  const auto pickAll = [&] { std::vector<int> v; for (int i = 0; i < (int)R->notes.size(); ++i) v.push_back(i); R->selectIdx(v, false); frame(); };
  const auto lined = [&](const std::string& id) {  // the canvas of this clip lies on it, in time and in its track
    PrCanvas* k = R->canvasOf(id);
    int ti, ci;
    if (!k || k->hidden() || !S->findClip(id, ti, ci)) return false;
    const SkRect tw = A->timeline()->winRect(), box = A->timeline()->clipRect(ti, ci), w = k->winRect();
    const float x = w.left() + k->xOf(k->own().from());
    return std::fabs(x - tw.left() - A->timeline()->xOf(k->own().start)) < 1 && w.top() >= tw.top() + box.top() - 4 && w.bottom() <= tw.top() + box.bottom() + 4;
  };

  // ---- the arrangement: both selected, a double-click opens both
  R->setHost(true);
  R->setFold(false);
  A->view().ppb = 24;
  A->view().x0 = at - 6;
  A->view().y0 = std::max(0.f, A->rowTop(rows[0]) - 60);
  A->viewChanged();
  settle(0.3);
  shot("several-0-before");
  const ui::ArrView v0 = A->view();
  std::vector<float> h0;
  for (int i = 0; i < (int)S->tracks.size(); ++i) h0.push_back(A->rowHeight(i));
  A->select({a, b}, false);
  frame();
  {
    int ti, ci;
    S->findClip(a, ti, ci);
    const SkRect r = A->timeline()->clipRect(ti, ci), w = A->timeline()->winRect();
    click(w.left() + r.centerX(), w.top() + r.centerY(), 0, 0, 1);
    click(w.left() + r.centerX(), w.top() + r.centerY(), 0, 0, 2);
  }
  check(R->isOpen() && R->parts.size() == 2 && R->clipId == a && R->edits(b), "a double-click on one of two selected clips opens both");
  check(A->picMoving(), "they come together in an animation");
  settle(0.1);
  shot("several-1-moving");
  int n = 0;
  while (A->picMoving() && n++ < 120) frame();
  check(n < 30, "it is over in less than half a second (" + std::to_string(n + 6) + " frames)");
  settle(0.4);
  check(A->rowGone(rows[1]) && A->rowHeight(rows[1]) < 1, "the track between them is folded away");
  check(std::fabs(A->rowTop(rows[2]) - A->rowTop(rows[0]) - A->rowHeight(rows[0])) < 2, "they stand above each other");
  check(R->canvases().size() == 2 && lined(a) && lined(b), "each has its own keys and notes inside its own clip, the time lined up");
  {
    const SkRect bar = R->bar()->winRect(), low = R->canvasOf(b)->winRect(), tw = A->timeline()->winRect();
    check(!R->bar()->hidden() && std::fabs(bar.top() - low.bottom()) < 3 && bar.bottom() <= tw.bottom() + 1, "one bar at the foot of the lowest one");
  }
  check(R->notes.size() == 6 && std::none_of(R->notes.begin(), R->notes.end(), [](const pr::Note& q) { return q.s < 0; }), "the notes of both are there");
  int st = steps();
  pickAll();
  check(R->partsText() == "2 clips · 6 notes selected", R->partsText());
  shot("several-2-open");
  key(Key::Up);
  check(S->clipNotes(a)[0].p == 61 && S->clipNotes(b)[0].p == 49 && steps() == st + 1, "one selection serves both: the arrow key moves the notes of both, one undo step");
  A->undo(); settle(0.1);
  check(S->clipNotes(a)[0].p == 60 && S->clipNotes(b)[0].p == 48 && R->parts.size() == 2, "undo takes it back in both, both stay open");
  // a drag of one selected note moves the others too, also in the other clip
  {
    pickAll();
    PrCanvas* k = R->canvasOf(b);
    int i = 0;
    while (i < (int)R->notes.size() && !(R->notes[(size_t)i].part == 1 && R->notes[(size_t)i].p == 52)) ++i;
    const SkRect r = k->noteRect(R->notes[(size_t)i]), w = k->winRect();
    k->y0 = std::max(0.f, k->y0 + r.centerY() - (PrCanvas::RUL + k->gridBottom()) / 2);
    k->invalidate();
    frame();
    const SkRect q = k->noteRect(R->notes[(size_t)i]);
    drag(w.left() + q.centerX(), w.top() + q.centerY(), w.left() + q.centerX() + k->ppb, w.top() + q.centerY());
    check(same(starts(a), {1, 2, 3.1}) && same(starts(b), {1, 5, 7}), "a drag moves the selected notes of both clips");
    check(steps() == st + 1, "and is one undo step");
    A->undo(); settle(0.1);
    check(same(starts(a), {0, 1, 2.1}) && same(starts(b), {0, 4, 6}), "undo");
  }
  {  // a new note goes into the clip under the pointer
    PrCanvas* k = R->canvasOf(b);
    const SkRect w = k->winRect();
    const float y = w.top() + (PrCanvas::RUL + k->gridBottom()) / 2;
    const size_t na = S->clipNotes(a).size(), nb = S->clipNotes(b).size();
    click(w.left() + k->xOf(k->own().from() + 2.1), y, 0, 0, 1);
    click(w.left() + k->xOf(k->own().from() + 2.1), y, 0, 0, 2);
    settle(0.1);
    check(S->clipNotes(a).size() == na && S->clipNotes(b).size() == nb + 1, "a double-click on the lower clip draws the note there");

    while (steps() > st) A->undo();
    settle(0.1);
  }
  {  // quantize: each clip by its own bars, strays pulled in
    pickAll();
    R->quant().setStrength(100, true);
    R->quantize();
    settle(0.1);
    check(same(starts(a), {0, 1, 2}) && same(starts(b), {0, 4, 6}), "Quantize works over both");
    while (steps() > st) A->undo();
    settle(0.1);
  }
  // ---- Shift-click adds a clip and takes it away
  {
    int ti, ci;
    S->findClip(c, ti, ci);
    A->view().x0 += 2;  // it begins where the view ends
    A->viewChanged();
    settle(0.1);
    const SkRect tw = A->timeline()->winRect();
    const SkRect r = A->timeline()->clipRect(ti, ci);
    const SkPoint p{tw.left() + std::min(r.centerX(), (r.left() + tw.width()) / 2), tw.top() + r.centerY()};
    check(A->timeline()->hintAt({p.x() - tw.left(), p.y() - tw.top()}).rfind("Shift-click", 0) == 0, "the hint line says what Shift-click does: " + A->timeline()->hintAt({p.x() - tw.left(), p.y() - tw.top()}));
    click(p.x(), p.y(), 0, kShift);
    settle(0.6);
    check(R->parts.size() == 3 && R->edits(c) && R->clipId == a, "Shift-click on another clip edits it too");
    check(lined(a) && lined(b) && lined(c), "all three lie in their clips");
    check(R->canvasOf(a)->rowH == R->canvasOf(c)->rowH && R->canvasOf(a)->y0 == R->canvasOf(c)->y0, "two clips on one track show the same keys");
    shot("several-3-three");
    PrCanvas* k = R->canvasOf(c);
    const SkRect w = k->winRect();
    click(w.left() + k->xOf(k->own().from() + 1), w.top() + 8, 0, kShift);
    settle(0.6);
    check(R->parts.size() == 2 && !R->edits(c) && R->isOpen(), "Shift-click on its name strip takes it out again");
  }
  check(steps() == st, "adding and taking away leaves no undo step");
  key(Key::Escape);
  key(Key::Escape);
  if (R->isOpen()) R->close();
  check(A->picMoving(), "closing plays the animation back");
  settle(0.8);
  bool back = std::fabs(A->view().ppb - v0.ppb) < 1e-6 && std::fabs(A->view().x0 - v0.x0) < 1e-6 && std::fabs(A->view().y0 - v0.y0) < .01;
  for (int i = 0; i < (int)S->tracks.size(); ++i) back &= std::fabs(A->rowHeight(i) - h0[(size_t)i]) < .01;
  check(!R->isOpen() && back && !A->picOn(), "the view and every track are as before");

  // ---- the window: tabs
  R->setHost(false);
  A->select({a}, false);
  A->openPianoRoll(a);
  settle(0.4);
  ui::ClipTabs* tabs = R->tabRow();
  check(R->parts.size() == 1 && tabs->hidden(), "the window with one clip: no tabs");
  R->addTab(b);
  settle(0.2);
  check(!tabs->hidden() && tabs->count() == 2 && tabs->tab(0).edited && !tabs->tab(1).edited && R->notes.size() == 3 && R->canvas()->ghostsDrawn > 0, "a second clip gets a ghost tab, its notes are ghosts");
  shot("several-4-window-ghost");
  const auto tab = [&](int i, uint32_t mods) {
    const SkRect r = tabs->rect(i), w = tabs->winRect();
    click(w.left() + r.left() + 24, w.top() + r.centerY(), 0, mods);
    settle(0.2);
  };
  check(tabs->hintAt({tabs->rect(1).centerX(), tabs->rect(1).centerY()}).find("Shift-click: edit it too") != std::string::npos, "the tab says what a click does");
  tab(1, kShift);
  check(R->parts.size() == 2 && tabs->tab(1).edited && R->notes.size() == 6 && R->canvases().size() == 1, "Shift-click on the tab lights its pencil: its notes are solid beside the others");
  {
    PrCanvas* k = R->canvas();
    bool all = true;
    for (const pr::Note& q : R->notes) { const SkRect r = k->noteRect(q); all &= r.left() >= k->KEYW - 1 && r.right() <= k->winRect().width() + 1 && r.top() >= PrCanvas::RUL - 1 && r.bottom() <= k->gridBottom() + 1; }
    check(all, "the notes that came along are in view");
  }
  shot("several-5-window-both");
  st = steps();
  pickAll();
  R->noteFx(pr::Fx::Legato);
  settle(0.1);
  {
    const auto na = S->clipNotes(a);
    bool ok = false;
    for (const pr::Note& q : na) ok |= q.p == 64 && std::fabs(q.l - 1.1) < 1e-6;
    check(ok && steps() == st + 1, "Legato works clip by clip, one undo step");
  }
  A->undo(); settle(0.1);
  tab(1, 0);
  check(R->parts.size() == 1 && R->clipId == b && tabs->count() == 2 && !tabs->tab(0).edited && tabs->tab(1).edited, "a plain click edits only that clip, the other stays as a ghost");
  shot("several-6-window-only");
  R->dropTab(a);
  settle(0.2);
  check(tabs->hidden() && R->clipId == b, "with one tab left the row goes away");
  // ---- repeats and linked copies are one clip
  R->close();
  settle(0.3);
  {
    const std::vector<std::string> d = S->duplicateClips({a});
    if (!d.empty()) {
      R->setHost(false);
      R->openClips({a, d[0]});
      settle(0.2);
      const bool linked = !S->anyClip(a)->link.empty() && S->anyClip(a)->link == S->anyClip(d[0])->link;
      check(R->parts.size() == (linked ? 1u : 2u), "a linked copy opens as one, a copy of its own as two");
      R->close();
      settle(0.2);
    }
  }
  while (steps() > steps0) A->undo();
  settle(0.2);
  (void)undoAll;
}
