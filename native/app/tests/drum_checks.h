// Fortuan Native: checks of the note editor's drum mode (pianoroll/drum_rows.h, canvas_drums.cpp), called from
// pianoroll_test.cpp after note_canvas_checks.h (its Rig).
#pragma once

inline void drumRowOps(const std::function<void(bool, const std::string&)>& check) {
  using pr::KitGroup;
  auto inst = [](const char* type) { return fm::objWith(fm::emptyObj(), fm::key("type"), fm::Value::str(type)); };
  check(pr::padsOf(inst("dual")).empty() && pr::padsOf(fm::Value()).empty(), "a synth has no pads");
  const std::vector<pr::DrumPad> kit = pr::padsOf(inst("drums"));
  check(kit.size() == 16 && kit[0].name == "Kick" && kit[0].p == 36 && kit[13].name == "Crash" && kit[13].group == KitGroup::Cymbals, "the drum kit has its 16 pads");
  check(pr::padsOf(inst("vxkit")).size() == 7, "the Mouth Kit has seven");
  std::array<bool, 128> has{};
  std::vector<pr::DrumRow> r = pr::drumRows(kit, has, {}, true);
  bool sorted = true;
  for (size_t i = 1; i < r.size(); ++i) sorted &= r[i - 1].group >= r[i].group;
  check(r.size() == 16 && sorted && r[0].p == 49 && r.back().p == 36, "cymbals on top, the kick lowest; an empty clip shows every pad");
  has[36] = has[42] = has[46] = has[60] = true;
  r = pr::drumRows(kit, has, {}, true);
  check(r.size() == 4 && r[0].p == 60 && r[0].group == KitGroup::Other && r[1].p == 46 && r[2].p == 42 && r[3].p == 36, "only pads with notes; a note beside the pads keeps a row");
  r = pr::drumRows(kit, has, {(int)KitGroup::Cymbals}, false);
  size_t shut = 0, all = 0;
  for (const pr::DrumRow& d : r) { shut += d.closed; all += d.pitches.size(); }
  check(shut == 1 && all == 17, "a folded group is one row that holds all its pads");
}

template <class T>
void drumChecks(T t) {
  using ui::PrCanvas;
  auto& [app, A, S, R, id, check, frame, settle, shot, press, release, click, drag, key] = t;
  drumRowOps([&](bool ok, const std::string& w) { check(ok, w); });
  A->openPianoRoll(id);
  settle(0.4);
  int ti, ci;
  S->findClip(id, ti, ci);
  const bool host = R->inClip, fold = R->fold, hide = R->padsHide, lane = R->velLane;
  const int scale = R->scale;
  const bool lock = R->scaleLock;
  const double snap = R->snap;
  const bool smart = R->smart;
  const std::set<int> closed = R->kitClosed;
  const fm::Value inst = S->trackValue(ti).get("inst");
  const std::vector<pr::Note> was = S->clipNotes(id);
  const double z = S->tracks[(size_t)ti].clips[(size_t)ci].off;
  PrCanvas* C = R->canvas();
  check(!R->drums() && C->KEYW == PrCanvas::KEYS, "a melody keeps its piano keys");
  auto mk = [&](double s, double l, int p, double v = 0.7) { pr::Note n; n.s = z + s; n.l = l; n.p = p; n.v = v; return n; };
  auto put = [&](std::vector<pr::Note> ns) { S->setClipNotes(id, ns, false, "test notes"); R->songChanged(); R->selectIdx({}, false); frame(); };
  auto at = [&](double beat, int p) { return SkPoint{C->winRect().left() + C->xOf(z + beat), C->winRect().top() + C->yOf(p) + C->rowH / 2}; };
  auto pad = [&](float x, int p) { return SkPoint{C->winRect().left() + x, C->winRect().top() + C->yOf(p) + C->rowH / 2}; };
  auto find = [&](double s, int p) { for (int i = 0; i < (int)R->notes.size(); ++i) if (std::fabs(R->notes[(size_t)i].s - z - s) < 1e-6 && R->notes[(size_t)i].p == p) return i; return -1; };
  R->kitClosed.clear(); R->padsHide = false; R->velLane = false; R->setSnap(0.25); R->scale = 1; R->scaleLock = true;
  S->editTrack(ti, "test kit", [](fm::Value& v) { v = fm::objWith(v, fm::key("inst"), fm::objWith(fm::emptyObj(), fm::key("type"), fm::Value::str("drums"))); return true; });
  std::vector<pr::Note> beat;
  for (int b = 0; b < 8; ++b) {
    beat.push_back(mk(b, 0.45, 36, 0.95));
    beat.push_back(mk(b + 0.5, 0.3, 42, 0.5));
    if (b % 2) { beat.push_back(mk(b, 0.4, 38, 0.85)); beat.push_back(mk(b, 0.25, 39, 0.6)); }
  }
  beat.push_back(mk(0, 2.5, 49, 0.8));
  beat.push_back(mk(3.5, 0.5, 46, 0.7));
  beat.push_back(mk(6.5, 0.4, 45, 0.7));
  beat.push_back(mk(7.25, 0.6, 43, 0.75));
  for (const bool clip : {true, false}) {
    R->setHost(clip);
    put(beat);
    C->fitNotes(false);
    settle(0.4);
    R->selectIdx({find(2, 36)}, false);
    settle(0.2);
    shot(clip ? "drums-in-clip" : "drums-window");
  }
  // ---- the column
  check(R->drums() && C->KEYW == PrCanvas::PADS && C->folded() && C->padRows().size() == 16, "on a drum kit the keys are its 16 pads");
  check(C->yOf(49) < C->yOf(42) && C->yOf(42) < C->yOf(38) && C->yOf(38) < C->yOf(36), "cymbals, drums, the kick lowest");
  check(R->pitchName(36) == "Kick" && C->keyNames >= 16, "every pad stands there with its name");
  check(std::fabs(R->notes[(size_t)find(0, 49)].l - 2.5) < 1e-9 && std::fabs(C->noteRect(R->notes[(size_t)find(0, 49)]).width() - 2.5 * C->ppb) < 2.5, "a hit keeps its length");
  R->velLane = false; R->refreshBar(); C->fitNotes(false); settle(0.2);
  check(C->yOf(36) + C->rowH <= C->velBtn().top() && C->yOf(36) > C->yOf(38), "the closed lane's name does not stand on the kick's hits");
  click(C->winRect().left() + C->velBtn().centerX(), C->winRect().top() + C->velBtn().centerY());
  settle(0.2);
  check(R->velLane && C->yOf(36) + C->rowH <= C->gridBottom() + 0.5f, "with the lane open all 16 pads still fit in the window");
  shot("drums-lane");
  R->velLane = false; R->refreshBar(); C->fitNotes(false); settle(0.2);
  SkPoint p = pad(60, 42);
  click(p.x(), p.y(), 0, kShift);
  check(R->selected().size() == 8, "Shift-click on a pad selects its hits");
  // ---- drawing and moving goes by pads, the scale lock does not pull at them
  put({mk(0, 0.5, 36), mk(1, 0.5, 38), mk(2, 0.5, 42)});
  p = at(4.1, 37);
  click(p.x(), p.y(), 0, 0, 1); click(p.x(), p.y(), 0, 0, 2);
  check(find(4, 37) >= 0, "a double-click puts a hit on the pad under the pointer");
  put({mk(0, 0.5, 36), mk(1, 0.5, 38), mk(2, 0.5, 42)});
  p = at(1.2, 38);
  SkPoint q = at(1.2, 39);
  click(p.x(), p.y());
  drag(p.x(), p.y(), q.x(), q.y());
  check(find(1, 39) >= 0 && R->notes.size() == 3, "dragged to another row it plays that pad");
  R->selectIdx({find(0, 36), find(2, 42)}, false);
  p = at(2.2, 42); q = {p.x(), p.y() + C->rowH * 3};
  drag(p.x(), p.y(), q.x(), q.y());
  check(find(0, 36) >= 0 && find(2, 42) >= 0, "two hits move together: the kick cannot go lower, so neither moves");
  R->selectIdx({find(0, 36)}, false);
  const int above = C->padRows()[C->padRows().size() - 2].p;
  R->transposeSel(1);
  check(find(0, above) >= 0, "one step up is the next pad");
  R->transposeSel(-1);
  check(find(0, 36) >= 0, "and back");
  // ---- no slides
  p = at(0.2, 36);
  click(p.x(), p.y(), 0, 0, 1); click(p.x(), p.y(), 0, 0, 2);
  bool slid = false;
  for (const pr::Note& n : R->notes) slid |= pr::hasGlide(n);
  check(!slid, "a hit does not slide");
  // ---- groups
  put(beat);
  settle(0.2);
  p = pad(6, 42);
  click(p.x(), p.y());
  settle(0.2);
  check(R->kitClosed.count((int)pr::KitGroup::Cymbals) && C->padRows()[0].closed && C->yOf(49) == C->yOf(42) && C->padRows().size() < 16, "a click on the group's bar folds it into one row");
  check(find(0, 49) >= 0 && find(0.5, 42) >= 0 && R->notes.size() == beat.size(), "its hits stay");
  shot("drums-group-folded");
  R->selectIdx({find(0.5, 42)}, false);
  p = at(0.6, 42);
  drag(p.x(), p.y(), p.x() + float(C->ppb * 0.25), p.y());
  check(find(0.75, 42) >= 0, "moved sideways in the folded row a hit keeps its pad");
  p = pad(60, 42);
  click(p.x(), p.y());
  check(!R->kitClosed.count((int)pr::KitGroup::Cymbals) && C->padRows().size() == 16, "a click on the folded row opens it");
  // ---- pads without notes
  put(beat);
  R->setFold(true);
  settle(0.2);
  check(R->padsHide && R->foldOn() && C->padRows().size() == 8, "Fold: only the pads with notes");
  shot("drums-only-used");
  const size_t menus = app.ui().layers().size();
  p = pad(60, 36);
  click(p.x(), p.y(), 1);
  settle(0.3);
  check(app.ui().layers().size() > menus, "a right-click on the pads has the menu");
  shot("drums-menu");
  key(Key::Escape);
  settle(0.2);
  R->setFold(false);
  check(C->padRows().size() == 16, "every pad again");
  // ---- back to a melody
  S->editTrack(ti, "test synth", [&](fm::Value& v) { v = fm::objWith(v, fm::key("inst"), inst); return true; });
  S->setClipNotes(id, was, false, "test notes");
  R->songChanged();
  settle(0.2);
  check(!R->drums() && C->KEYW == PrCanvas::KEYS && R->fold == fold, "another instrument: the piano keys are back, Fold as it was");
  R->kitClosed = closed; R->padsHide = hide; R->velLane = lane; R->scale = scale; R->scaleLock = lock; R->snap = snap; R->smart = smart;
  R->setHost(host);
  R->refreshBar();
  settle(0.3);
}
