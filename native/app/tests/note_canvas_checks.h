// Fortuan Native: checks of the note canvas (pianoroll/canvas_look.cpp, canvas_lane.cpp), called from pianoroll_test.cpp.
#pragma once

template <class App, class Check, class Frame, class Settle, class Shot, class Press, class Release, class Click, class Drag, class KeyFn>
struct Rig {
  App& app;
  ui::ArrangeScreen* A;
  song::Song* S;
  ui::PianoRoll* R;
  std::string id;
  Check& check;
  Frame& frame;
  Settle& settle;
  Shot& shot;
  Press& press;
  Release& release;
  Click& click;
  Drag& drag;
  KeyFn& key;
};
template <class App, class... T>
Rig(App&, ui::ArrangeScreen*, song::Song*, ui::PianoRoll*, std::string, T&...) -> Rig<App, T...>;

template <class T>
void noteCanvasChecks(T t) {
  using ui::PrCanvas;
  auto& [app, A, S, R, id, check, frame, settle, shot, press, release, click, drag, key] = t;
  A->openPianoRoll(id);
  settle(0.4);
  const bool host = R->inClip, fold = R->fold;
  R->setHost(false);
  R->setFold(false);
  settle(0.4);
  PrCanvas* C = R->canvas();
  const auto near2 = [](double a, double b, double e) { return std::fabs(a - b) <= e; };
  int ti, ci;
  S->findClip(id, ti, ci);
  auto clip = [&]() -> const song::Clip& { return S->tracks[(size_t)ti].clips[(size_t)ci]; };
  const std::vector<pr::Note> was = S->clipNotes(id);
  const double z = clip().off, len0 = clip().len, start0 = clip().start;
  auto mk = [](double s, double l, int p, double v) { pr::Note n; n.s = s; n.l = l; n.p = p; n.v = v; return n; };
  std::vector<pr::Note> ns = {mk(z, 0.9, 64, 0.9), mk(z + 1, 0.9, 65, 0.4), mk(z + 2, 0.9, 67, 0.6), mk(z + 3, 0.9, 66, 0.7), mk(z + 0.5, 3, 60, 0.5)};
  ns.push_back(mk(z + 1.5, 0.45, 62, 0.8));
  pr::setChance(ns.back(), 0.7);
  ns.push_back(mk(z + 2, 0.45, 62, 0.8));
  ns.back().m = true;
  const int root = R->root, scale = R->scale, view = R->velView;
  const std::string lane = R->laneKey;
  const bool open = R->velLane;
  R->root = 9; R->scale = 2; R->velView = ui::PianoRoll::kFlags; R->laneKey = "vel"; R->velLane = true;
  S->setClipNotes(id, ns, false, "test notes");
  R->songChanged();
  C->fitNotes(false);
  R->selectIdx({}, false);
  settle(0.1);
  auto org = [&] { return C->winRect(); };
  auto noteAt = [&](double s, int p) { for (size_t i = 0; i < R->notes.size(); ++i) if (near2(R->notes[i].s, z + s, 1e-6) && R->notes[i].p == p) return (int)i; return -1; };
  auto val = [&](double s, int p) { const int i = noteAt(s, p); return i < 0 ? -1.0 : R->laneVal(R->notes[(size_t)i]); };

  // ---- names on notes and keys, light only on what is not selected
  check(C->notesDrawn == 7 && C->namesDrawn >= 4, "every note is drawn and wide ones say their name (" + std::to_string(C->namesDrawn) + ")");
  const int rowsSeen = (int)((C->gridBottom() - PrCanvas::RUL) / C->rowH);
  check(C->rowH < 8.5f || (C->keyNames >= rowsSeen * 7 / 12 && C->keyNames < rowsSeen), "the white keys say their names, the black ones don't (" + std::to_string(C->keyNames) + " of " + std::to_string(rowsSeen) + " rows)");
  shot("canvas-window");
  // ---- soft on the eyes: a note stands out by its body, its hairline is never near white, whatever the clip's colour
  {
    auto lum = [](SkColor c) {
      auto one = [](unsigned v) { const double x = v / 255.0; return x <= 0.04045 ? x / 12.92 : std::pow((x + 0.055) / 1.055, 2.4); };
      return 0.2126 * one(SkColorGetR(c)) + 0.7152 * one(SkColorGetG(c)) + 0.0722 * one(SkColorGetB(c));
    };
    auto ratio = [&](SkColor a, SkColor b) { const double x = lum(a) + 0.05, y = lum(b) + 0.05; return std::max(x, y) / std::min(x, y); };
    const int was2 = ui::noteContrast;
    double before = 0;
    for (int level = 0; level < 3; ++level) {
      ui::noteContrast = level;
      double lo = 99, hi = 0, eLo = 99, eHi = 0, text = 99;
      for (SkColor col : {0xff8f9bffu, 0xffe5b93cu, 0xff62d6a0u, 0xffee7a5fu, 0xffd07ae0u, 0xffa0a0a0u, 0xfffff36bu, 0xff1c3f8au})
        for (bool light : {false, true}) {
          const SkColor g = ui::calmGround(col, light);
          const ui::CalmNotes k = ui::calmNotes(col, g, false, light);
          for (SkColor b : {k.body0, k.body1}) { lo = std::min(lo, ratio(b, g)); hi = std::max(hi, ratio(b, g)); }
          eLo = std::min(eLo, ratio(k.edge, g)); eHi = std::max(eHi, ratio(k.edge, g));
          text = std::min(text, ratio(k.text, ui::mix(k.body1, k.body0, 0.75f)));
        }
      char s[160];
      std::snprintf(s, sizeof s, "contrast %d: notes %.1f to %.1f, hairline %.1f to %.1f, names on notes from %.1f", level, lo, hi, eLo, eHi, text);
      check(lo > 1.7 && hi < (level ? 5.5 : 3.2) && eHi < (level ? 11 : 6.5) && eLo > hi && text > 3.4 && lo > before, s);
      before = lo;
    }
    ui::noteContrast = was2;
    auto& prefs = app.frame().prefs;
    prefs.set("look.noteContrast", frame::Json(std::string("medium")));
    check(ui::noteContrast == 1, "Settings > Look > Note contrast: Medium");
    frame();
    shot("canvas-window-medium");
    prefs.set("look.noteContrast", frame::Json(std::string("strong")));
    check(ui::noteContrast == 2, "Strong");
    frame();
    shot("canvas-window-strong");
    prefs.reset("look.noteContrast");
    check(ui::noteContrast == 0, "Soft is the standard");
    frame();
  }
  R->selectIdx({noteAt(1, 65)}, false);
  frame();
  shot("canvas-window-lit");
  // ---- the lanes' names
  click(org().left() + C->laneNameRect("ch").centerX(), org().top() + C->laneNameRect("ch").centerY());
  check(R->laneKey == "ch" && R->velLane, "a click on Chance shows the chance lane");
  R->selectIdx({}, false);
  click(org().left() + C->xOf(z) + 1, org().top() + C->laneY(0.5));
  check(near2(pr::chanceOf(R->notes[(size_t)noteAt(0, 64)]), 0.5, 0.051), "a press in it sets the note's chance");
  R->setLane("ps");
  R->selectIdx({}, false);
  click(org().left() + C->xOf(z) + 1, org().top() + C->laneY(0.75));
  double semis = 0;
  const std::string shape = pr::slideShapeOf(R->notes[(size_t)noteAt(0, 64)], &semis);
  check(shape == "up" && near2(semis, 6, 0.01), "in Slide a note slides up by whole semitones (" + std::to_string(semis) + ")");
  shot("canvas-lane-slide");
  R->setLane("pp");
  R->selectIdx({}, false);
  click(org().left() + C->xOf(z) + 1, org().top() + C->laneY(0.6));
  check(near2(val(0, 64), 0.6, 0.03), "and Pressure sets how deep it is");
  R->setLane("pt");
  R->selectIdx({}, false);
  {
    const double rest = val(0, 64);
    click(org().left() + C->xOf(z) + 1, org().top() + C->laneY(0.8));
    const pr::Note& n = R->notes[(size_t)noteAt(0, 64)];
    check(near2(rest, 0.5, 1e-6) && near2(pr::padAt(pr::padOf(n), 0), 0.8, 0.03) && pr::slideShapeOf(n, &semis) == "up", "Pad slide sets where the finger lands, the note's own slide stays");
    for (auto& [p, s, g] : std::vector<std::tuple<int, double, pr::Glide>>{{64, 0, {{0, .8}, {.5, .3, true}, {1, .9, true}}}}) if (const int i = noteAt(s, p); i >= 0) pr::setPad(R->notes[(size_t)i], g);
    C->invalidate();
    frame();
    shot("canvas-lane-pad");
  }
  R->setLane("vel");
  frame();
  // ---- a line across the lane, and its bend
  R->selectIdx({}, false);
  const uint32_t shift = kShift;
  drag(org().left() + C->xOf(z) - 2, org().top() + C->laneY(0.2), org().left() + C->xOf(z + 3) + 2, org().top() + C->laneY(0.8), 0, shift);
  check(C->lineOn() && near2(val(0, 64), 0.2, 0.03) && near2(val(1, 65), 0.4, 0.03) && near2(val(2, 67), 0.6, 0.03) && near2(val(3, 66), 0.8, 0.03), "Shift-drag pulls a line, the notes under it follow");
  const SkPoint mid = C->linePoint(2);
  drag(org().left() + mid.x(), org().top() + mid.y(), org().left() + mid.x(), org().top() + C->laneY(0.9));
  check(C->lineOn() && val(1, 65) > 0.7 && near2(val(0, 64), 0.2, 0.04), "its middle dot bends it (" + std::to_string(val(1, 65)) + ")");
  shot("canvas-lane-curve");
  A->undo(); settle(0.1);
  check(near2(val(1, 65), 0.4, 0.03), "each drag is one undo step");
  shot("canvas-lane-undone");
  check(!C->lineOn(), "and an undo takes the line away");
  // a quick drag leaves no note out
  R->selectIdx({}, false);
  press(org().left() + C->xOf(z), org().top() + C->laneY(0.3));
  app.pointer({PointerEvent::Move, org().left() + C->xOf(z + 3), org().top() + C->laneY(0.3), 0, 1, 0});
  release(org().left() + C->xOf(z + 3), org().top() + C->laneY(0.3));
  check(near2(val(1, 65), 0.3, 0.03) && near2(val(2, 67), 0.3, 0.03), "a quick drag through the lane leaves no note out");
  // ---- the overview
  const double ppb = C->ppb;
  SkRect f = C->overFrame();
  drag(org().left() + f.right(), org().top() + 9, org().left() + (f.left() + f.right()) / 2, org().top() + 9);
  check(C->ppb > ppb * 1.3, "pulling the end of the overview's frame zooms in");
  f = C->overFrame();
  const double x0 = C->x0;
  drag(org().left() + f.centerX(), org().top() + 9, org().left() + f.centerX() + 60, org().top() + 9);
  check(C->x0 > x0 + 0.1, "dragging the frame moves the view");
  shot("canvas-overview");
  click(org().left() + C->overFrame().centerX(), org().top() + 9);
  click(org().left() + C->overFrame().centerX(), org().top() + 9, 0, 0, 2);
  check(C->xOf(clip().off + clip().len) <= C->bounds().width() + 1, "a double-click on it shows the whole clip");
  // ---- the loop, the same as on the arrangement's ruler
  const bool songOn = S->loopOn;
  const double songA = S->loopA, songB = S->loopB;
  const float ly = org().top() + (PrCanvas::RUL0 + PrCanvas::LOOPB) / 2;
  auto bx = [&](double beat) { return org().left() + C->xOf(z + beat); };  // beats of the clip
  auto loopIs = [&](bool on, double a, double b) {
    bool o = false;
    double la = 0, lb = 0;
    A->loopNow(o, la, lb);
    return o == on && near2(la, start0 + a, 1e-6) && near2(lb, start0 + b, 1e-6);
  };
  auto loopSays = [&] { bool o = false; double a = 0, b = 0; A->loopNow(o, a, b); return " (" + std::to_string(o) + " " + std::to_string(a - start0) + ".." + std::to_string(b - start0) + ")"; };
  {
    A->setLoopNow(false, 0, 0); A->loopDone();
    settle(0.1);
    size_t steps = S->store().undoSteps().size();
    drag(bx(1) + 1, ly, bx(3) + 1, ly);
    check(S->loopOn && loopIs(true, 1, 3), "a drag along the note editor's ruler draws the song's loop" + loopSays());
    check(S->store().undoSteps().size() == steps + 1, "drawing it is one undo step");
    check(A->loopButton()->on(), "the loop button lights up");
    shot("canvas-loop");
    app.pointer({PointerEvent::Move, bx(3) - 2, ly});
    settle(0.4);
    shot("canvas-loop-end");
    drag(bx(3) - 2, ly, bx(2) - 2, ly);
    check(loopIs(true, 1, 2), "its end can be pulled" + loopSays());
    drag(bx(1) + 2, ly, bx(0) + 2, ly);
    check(loopIs(true, 0, 2), "its start too" + loopSays());
    drag(bx(1), ly, bx(2), ly);
    check(loopIs(true, 1, 3), "a drag on the band moves all of it" + loopSays());
    click(bx(2), ly);
    check(loopIs(false, 1, 3) && !A->loopButton()->on(), "a click on the band turns looping off, the band stays" + loopSays());
    shot("canvas-loop-off");
    click(bx(2), ly);
    check(loopIs(true, 1, 3), "a click turns it on again");
    click(bx(2), ly, 1);
    check(loopIs(false, 1, 3), "a right-click turns it off");
    const size_t layers = app.ui().layers().size();
    click(bx(2), ly, 1);
    check(!(S->loopB > S->loopA) && app.ui().layers().size() == layers, "the next one takes it away, no menu opens");
    click(bx(2), ly);
    check(near2(A->cursor(), start0 + 2, 1e-6) && !(S->loopB > S->loopA), "a click beside a loop moves the play position");
    drag(bx(1) + 1, org().top() + PrCanvas::LOOPB + 5, bx(2) + 1, org().top() + PrCanvas::LOOPB + 5);
    check(loopIs(true, 1, 2), "the row under it draws a loop too" + loopSays());
    A->loopTo(true, start0, start0 + len0);
    settle(0.1);
  }
  // ---- the clip as a line at the ruler's foot: its end and start
  const float ry = org().top() + PrCanvas::RUL - 5;
  drag(org().left() + C->xOf(z + len0) - 1, ry, org().left() + C->xOf(z + len0 - 1) - 1, ry);
  check(near2(clip().len, len0 - 1, 1e-6) && near2(clip().start, start0, 1e-6), "dragging the line's end shortens the clip (" + std::to_string(clip().len) + ")");
  check(loopIs(true, 0, len0 - 1), "a loop around the clip stays around it" + loopSays());
  drag(org().left() + C->xOf(z) + 1, ry, org().left() + C->xOf(z + 1) + 1, ry);
  check(near2(clip().start, start0 + 1, 1e-6) && near2(clip().off, z + 1, 1e-6) && R->notes.size() == 7, "dragging its start moves the start, the notes keep their time (" + std::to_string(clip().start - start0) + ", " + std::to_string(clip().off - z) + ")");
  shot("canvas-brace");
  A->undo(); A->undo(); settle(0.1);
  check(near2(clip().len, len0, 1e-6) && near2(clip().start, start0, 1e-6) && loopIs(true, 0, len0), "each is one undo step, with its loop" + loopSays());
  R->setClipLen(len0 - 4);
  check(near2(clip().len, len0 - 4, 1e-6) && loopIs(true, 0, len0 - 4), "the length box takes the loop along" + loopSays());
  A->undo(); settle(0.1);
  check(near2(clip().len, len0, 1e-6) && loopIs(true, 0, len0), "in one undo step" + loopSays());
  A->setLoopNow(songOn, songA, songB); A->loopDone();
  // ---- every look of the lane, old settings
  for (auto& k : std::vector<ui::MenuItem>(R->viewItems()[1].kids)) { k.run(); frame(); shot("canvas-lane-" + k.label); }
  R->applySettings("{\"velView\":0}");
  check(R->velView == ui::PianoRoll::kFlags, "the old standard look becomes Flags");
  R->applySettings("{\"velView\":2}");
  check(R->velView == 2, "a look that was picked stays");
  R->velView = 6;
  const std::string js = R->settingsJson();
  R->velView = 0;
  R->applySettings(js);
  check(R->velView == 6, "Dots is remembered");
  R->velView = ui::PianoRoll::kFlags;
  // ---- in the clip
  R->setHost(true);
  settle(0.5);
  R->velLane = true; R->refreshBar();
  R->selectIdx({noteAt(1, 65), noteAt(2, 67)}, false);
  C->needFit = true; C->invalidate();
  settle(0.2);
  check(C->overRect().isEmpty() && R->winRect().top() >= C->winRect().top() - 1, "in the clip the name strip stands where the window has its overview");
  shot("canvas-in-clip");
  {  // a loop drawn in the clip is the open clip's own: the song's waits
    const float y = org().top() + (PrCanvas::RUL0 + PrCanvas::LOOPB) / 2;
    check(loopIs(true, 0, len0), "an open clip loops as a whole" + loopSays());
    shot("canvas-in-clip-loop-all");
    const size_t steps = S->store().undoSteps().size();
    click(bx(1.5), y);
    check(loopIs(false, 0, len0), "a click on the band turns it off there too" + loopSays());
    click(bx(1.5), y, 1);
    check(loopIs(false, songA - start0, songB - start0) || S->loopOn, "taken away, the song's own loop shows");
    drag(bx(1) + 1, y, bx(2) + 1, y);
    if (A->clipLoop()) check(false, "no loop of the clip's own any more");
    A->undo(); settle(0.1);
    R->close(); settle(0.5);
    A->openPianoRoll(id); settle(0.5);
    if (!R->inClip) { R->setHost(true); settle(0.5); }
    C->needFit = true; C->invalidate(); settle(0.2);
    drag(bx(len0) - 2, y, bx(len0 - 1) - 2, y);
    check(loopIs(true, 0, len0 - 1) && near2(clip().len, len0, 1e-6), "pulling its end makes the loop shorter, not the clip" + loopSays());
    shot("canvas-in-clip-loop");
    check(S->loopOn == songOn && S->loopA == songA && S->loopB == songB && S->store().undoSteps().size() == steps, "the song keeps its own loop");
    const SkRect ar = A->ruler()->winRect();
    auto ax = [&](double beat) { return A->timeline()->winRect().left() + float((start0 + beat - A->view().x0) * A->view().ppb); };
    drag(ax(len0 - 1), ar.top() + 6, ax(len0 - 2), ar.top() + 6);
    check(loopIs(true, 0, len0 - 2), "the arrangement's ruler moves the same loop" + loopSays());
    A->toggleLoop();
    check(loopIs(false, 0, len0 - 2), "the loop key turns it off");
    A->toggleLoop();
    check(loopIs(true, 0, len0 - 2), "and on again");
    A->loopTo(true, start0, start0 + len0);
    R->velLane = true; R->refreshBar();
  }
  {  // the clip's end can be dragged there too
    const SkRect o = org();
    if (const float ex = C->xOf(z + len0); ex < C->bounds().width() + 1) {
      const double step = std::max(1.0, 40 / C->ppb);
      drag(o.left() + ex - 1, o.top() + PrCanvas::RUL - 5, o.left() + C->xOf(z + len0 - step) - 1, o.top() + PrCanvas::RUL - 5);
      settle(0.2);
      check(clip().len < len0 - 0.5, "in the clip the line's end moves the clip's end (" + std::to_string(clip().len) + ")");
      A->undo(); settle(0.2);
      check(near2(clip().len, len0, 1e-6), "undone");
    }
  }
  // ---- many notes: one paint stays quick
  {
    std::vector<pr::Note> many;
    for (int i = 0; i < 4000; ++i) many.push_back(mk(z + (i % 1000) * len0 / 1000, len0 / 1100, 50 + i / 1000 * 5 + i % 5, 0.5 + 0.4 * (i % 3) / 3));
    S->setClipNotes(id, many, false, "test notes");
    R->setHost(false);
    R->songChanged();
    settle(0.4);
    for (int i = 0; i < (int)R->sel.size(); i += 16) R->sel[(size_t)i] = 1;
    C->fit(); C->invalidate(); frame();
    const auto a = std::chrono::steady_clock::now();
    for (int i = 0; i < 5; ++i) { C->invalidate(); frame(); }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count() / 5;
    std::printf("  4000 notes, 250 selected: %.1f ms a frame (CPU renderer)\n", ms);
    check(ms < 250, "4000 notes with 250 lights paint in reasonable time");
    shot("canvas-many");
  }
  S->setClipNotes(id, was, false, "test notes");
  {  // the clip's own notes in other colours and themes, in both places (pictures)
    auto& prefs = app.frame().prefs;
    const SkColor col = S->tracks[(size_t)ti].color;
    const std::string theme = prefs.text("look.theme");
    R->velView = ui::PianoRoll::kFlags; R->laneKey = "vel"; R->velLane = true;
    for (auto [name, c, th] : {std::tuple{"pad", col, "dark"}, {"yellow", (SkColor)0xffe5b93c, "dark"}, {"light", col, "light"}, {"stage", col, "stage"}}) {
      S->tracks[(size_t)ti].color = c;
      prefs.set("look.theme", frame::Json(std::string(th)));
      for (bool in : {false, true}) {
        R->setHost(in);
        R->songChanged();
        settle(0.4);
        C->fit();
        R->selectIdx({2, 3}, false);
        settle(0.2);
        shot(std::string("canvas-real-") + name + (in ? "-clip" : "-window"));
      }
    }
    S->tracks[(size_t)ti].color = col;
    prefs.set("look.theme", frame::Json(theme));
  }
  R->root = root; R->scale = scale; R->velView = view; R->laneKey = lane; R->velLane = open;
  R->setHost(host);
  R->setFold(fold);
  R->refreshBar();
  R->songChanged();
  settle(0.3);
}
