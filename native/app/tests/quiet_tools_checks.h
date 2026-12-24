// Fortuan Native: checks of the note editor's quieter tools (pianoroll/quiet_tools.cpp, song/clip_versions.cpp), called
// from pianoroll_test.cpp.
#pragma once

template <class T>
void quietToolsChecks(T t) {
  using ui::PrCanvas;
  auto& [app, A, S, R, unused, check, frame, settle, shot, press, release, click, drag, key] = t;
  R->close();
  settle(0.5);
  const int steps0 = (int)S->history().undoSteps().size();
  std::vector<int> rows;
  for (int i = 0; i < (int)S->tracks.size() && rows.size() < 2; ++i)
    if (const song::Track& k = S->tracks[(size_t)i]; !k.hidden && !k.group && !k.bus && !k.clips.empty() && k.clips[0].midi) rows.push_back(i);
  check(rows.size() == 2, "two MIDI tracks");
  if (rows.size() < 2) return;
  double end = 0;
  for (const song::Track& k : S->tracks) for (const song::Clip& c : k.clips) end = std::max(end, c.start + c.len);
  const double at = std::ceil(end / 16) * 16 + 16;
  auto mk = [](double s, double l, int p) { pr::Note n; n.s = s; n.l = l; n.p = p; n.v = .8; return n; };
  const std::string a = S->addMidiClip(rows[0], at, 8), b = S->addMidiClip(rows[1], at - 4, 16);
  S->setClipNotes(a, {mk(0, .5, 60), mk(3, .5, 64)}, false, "t");
  S->setClipNotes(b, {mk(4, .1, 36), mk(5.3, .1, 36), mk(6.9, .1, 36), mk(9.05, .1, 36)}, false, "t");  // in a's beats 0, 1.3, 2.9, 5.05
  A->edited(true);
  const auto note = [&](int p) { for (const pr::Note& n : S->clipNotes(a)) if (n.p == p) return n.s; return -1.0; };
  const auto is = [](double x, double y) { return std::fabs(x - y) < 1e-6; };
  const auto steps = [&] { return (int)S->history().undoSteps().size(); };
  R->setHost(false);
  R->setFold(false);
  R->setSnap(.25);
  A->openPianoRoll(a);
  settle(0.4);
  PrCanvas* C = R->canvas();
  C->fit();
  frame();

  // ---- snap to the hits of another track
  check(R->snapHits().empty() && C->hitsDrawn == 0, "at first notes snap to the grid");
  const std::vector<ui::MenuItem> menu = R->snapItems();
  check(menu.back().label == "Snap to the hits of" && menu.back().kids.size() > 2, "the Grid menu ends with Snap to the hits of and the tracks");
  bool ran = false;
  for (const ui::MenuItem& m : menu.back().kids) if (m.label == S->tracks[(size_t)rows[1]].name && !ran) { m.run(); ran = true; }
  settle(0.1);
  check(ran && R->snapTrack() == S->tracks[(size_t)rows[1]].id && C->hitsDrawn == 4, "a track picked there shows its hits under the notes (" + std::to_string(C->hitsDrawn) + ")");
  check(R->bar()->snap->label()->text().rfind("To ", 0) == 0, "the Grid button says so: " + R->bar()->snap->label()->text());
  shot("quiet-1-hits");
  const auto grab = [&](int p, float dx, uint32_t mods) {
    for (const pr::Note& n : R->notes)
      if (n.p == p) {
        const SkRect r = C->noteRect(n), w = C->winRect();
        drag(w.left() + r.centerX(), w.top() + r.centerY(), w.left() + r.centerX() + dx, w.top() + r.centerY(), 0, mods);
        return;
      }
  };
  grab(60, C->ppb * 1.1f, 0);
  check(is(note(60), 1.3), "a dragged note locks to the nearest hit (" + std::to_string(note(60)) + ")");
  key(Key::Right);
  check(is(note(60), 2.9), "the right arrow takes it to the next hit");
  key(Key::Left);
  check(is(note(60), 1.3), "and the left one back");
  grab(60, C->ppb * .5f, kPrimary);
  check(std::fabs(note(60) - 1.8) < .05, "Cmd moves it freely");
  R->setSnapTrack({});
  settle(0.1);
  check(C->hitsDrawn == 0 && R->snapHits().empty() && R->bar()->snap->label()->text() == "1/16", "back to the grid");
  while (steps() > steps0 + 4) A->undo();
  settle(0.1);
  check(is(note(60), 0), "undo");

  // ---- step input
  const auto send = [&](Key k, bool down) { app.key({down, false, k, 0}); frame(); };
  R->selectIdx({}, false);
  A->locate(at + 1);
  settle(0.1);
  {
    ui::NoteKey* s = R->bar()->step;
    const SkRect r = s->winRect();
    click(r.centerX(), r.centerY());
  }
  check(R->stepIn(), "the keyboard key beside Capture switches step input on");
  C->focus();
  const int st = steps();
  const size_t n0 = S->clipNotes(a).size();
  send(Key::A, true); send(Key::A, false);
  check(S->clipNotes(a).size() == n0 + 1 && is(A->beatNow(), at + 1.25), "a typed note goes in at the playhead, which steps on by the grid");
  check(steps() == st + 1, "one undo step");
  send(Key::A, true); send(Key::D, true); send(Key::A, false);
  check(is(A->beatNow(), at + 1.25), "keys held together stay on one step");
  send(Key::D, false);
  int chord = 0;
  for (const pr::Note& n : S->clipNotes(a)) chord += is(n.s, 1.25);
  check(chord == 2 && is(A->beatNow(), at + 1.5) && steps() == st + 2, "a chord is one step and one undo step");
  send(Key::Right, true); send(Key::Right, false);
  check(is(A->beatNow(), at + 1.75) && S->clipNotes(a).size() == n0 + 3, "the right arrow leaves a rest");
  shot("quiet-2-step");
  send(Key::Backspace, true); send(Key::Backspace, false);
  send(Key::Backspace, true); send(Key::Backspace, false);
  check(is(A->beatNow(), at + 1.25) && S->clipNotes(a).size() == n0 + 1, "Backspace goes back a step and takes its notes away");
  A->played(R->trackId, 72, 0.6f, true, 0);  // a controller
  A->played(R->trackId, 72, 0, false, 0);
  frame();
  check(is(note(72), 1.25), "notes played on a controller go in too");
  A->locate(at + 8);
  frame();
  send(Key::A, true); send(Key::A, false);
  check(S->anyClip(a)->len > 8 && S->clipNotes(a).size() == n0 + 3, "at the clip's end it goes on, the clip grows by a bar");
  send(Key::Escape, true);
  check(!R->stepIn() && R->isOpen(), "Escape switches it off, the editor stays");
  while (steps() > st) A->undo();
  settle(0.1);
  check(S->clipNotes(a).size() == n0, "undo");

  // ---- versions
  const auto names = [&] { std::string r, now; for (const std::string& v : S->clipVersions(a, &now)) r += v; return r + ":" + now; };
  const auto pick = [&](const std::string& label) {
    for (const ui::MenuItem& m : R->versionItems()) if (m.label == label && !m.disabled) { m.run(); settle(0.1); return true; }
    return false;
  };
  R->setHost(false);
  check(names() == "A:A" && R->versionNow() == "A", "a clip starts with version A");
  check(pick("New version from A") && names() == "AB:B" && S->clipNotes(a).size() == n0, "a new version is a copy: " + names());
  S->setClipNotes(a, {mk(0, 1, 72)}, false, "t");
  R->songChanged();
  check(pick("Version A") && names() == "AB:A" && S->clipNotes(a).size() == n0 && R->notes.size() == n0, "back to A: its notes are as they were");
  check(pick("Version B") && S->clipNotes(a).size() == 1 && S->clipNotes(a)[0].p == 72, "and B keeps its own");
  {
    const SkRect r = C->noteRect(R->notes[0]);
    check(r.top() >= PrCanvas::RUL && r.bottom() <= C->gridBottom(), "its notes are in view");
  }
  shot("quiet-3-version");
  {
    const std::string file = (std::filesystem::temp_directory_path() / "fn-versions.421").string();
    std::string err;
    song::Song again;
    std::string now;
    check(S->saveCopy(file, err) && again.open(file, err) && again.clipVersions(a, &now).size() == 2 && now == "B" && again.clipNotes(a).size() == 1, "a saved song keeps both " + err);
    std::filesystem::remove(file);
  }
  check(pick("Delete version B") && names() == "A:A" && S->clipNotes(a).size() == n0, "deleting B leaves A");
  A->undo(); settle(0.1);
  check(names() == "AB:B", "undo brings it back");
  R->close();
  settle(0.3);
  while (steps() > steps0) A->undo();
  settle(0.2);
}
