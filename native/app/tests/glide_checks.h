// Fortuan Native: checks of notes that glide (pianoroll/glide.h, canvas_glide.cpp), called from pianoroll_test.cpp after
// note_canvas_checks.h (its Rig).
#pragma once

// a melody with glides of every kind, as pictures (also what they looked like before: GLIDE_BEFORE)
template <class T>
void glidePictures(T& t) {
  auto& [app, A, S, R, id, check, frame, settle, shot, press, release, click, drag, key] = t;
  int ti, ci;
  S->findClip(id, ti, ci);
  const double z = S->tracks[(size_t)ti].clips[(size_t)ci].off;
  auto mk = [&](double s, double l, int p, double v, std::vector<std::vector<double>> ps = {}) {
    pr::Note n;
    n.s = z + s; n.l = l; n.p = p; n.v = v;
    if (ps.empty()) return n;
    std::vector<fm::Value> a;
    for (auto& q : ps) { std::vector<fm::Value> w; for (double k : q) w.push_back(fm::Value::num(k)); a.push_back(fm::makeArr(std::move(w))); }
    n.raw = fm::objWith(fm::emptyObj(), fm::key("nex"), fm::objWith(fm::emptyObj(), fm::key("ps"), fm::makeArr(std::move(a))));
    return n;
  };
  const std::vector<pr::Note> tune = {
      mk(0, 1.9, 64, 0.8, {{0, -2}, {0.2, 0, 1}, {0.75, 0}, {1, -4, 1}}), mk(2, 1.9, 60, 0.7, {{0, 0}, {0.4, 0}, {0.6, 7, 1}}),
      mk(4, 3.4, 62, 0.9, {{0, 0}, {0.25, 0}, {0.45, 4, 1}, {0.6, 4}, {0.8, 2, 1}}), mk(7.5, 0.45, 69, 0.5), mk(0, 1.9, 52, 0.5), mk(2, 1.9, 55, 0.5), mk(4, 1.9, 53, 0.6),
      mk(6, 1.9, 55, 0.6, {{0, 0}, {0.7, 0}, {1, 2}})};
  S->setClipNotes(id, tune, false, "test notes");
  R->songChanged();
  R->root = 0; R->scale = 1;
  for (const bool clip : {false, true}) {
    R->setHost(clip);
    R->setFold(false);
    settle(0.5);
    R->canvas()->fitNotes(false);
    for (int i = 0; i < (int)R->notes.size(); ++i) if (R->notes[(size_t)i].p == 62) R->selectIdx({i}, false);
    settle(0.3);
    shot(clip ? "glides-in-clip" : "glides-window");
  }
  R->setHost(false);
  settle(0.3);
}

#ifndef GLIDE_BEFORE
inline void glideOps(const std::function<void(bool, const std::string&)>& check) {
  auto mk = [](double s, double l, int p) { pr::Note n; n.s = s; n.l = l; n.p = p; n.v = 0.8; return n; };
  auto near2 = [](double a, double b) { return std::fabs(a - b) < 1e-4; };
  auto pitch = [](const pr::Note& n, double beat) { return n.p + pr::glideAt(pr::glideOf(n), (beat - n.s) / n.l); };
  pr::Note n = mk(0, 2, 60);
  pr::setGlide(n, {{0.5, 0}, {1, 4, true}});
  const pr::Glide g = pr::glideOf(n);
  check(g.size() == 3 && g[0].t == 0 && g[2].soft && near2(pr::glideAt(g, 0.75), 2) && near2(pr::glideAt(g, 0.625), 4 * 0.15625), "a glide eases into its point");
  // two notes become one that arrives in time
  pr::Note a = mk(0, 1, 60), b = mk(1.5, 1, 67);
  pr::setGlide(b, {{0, 0}, {0.5, 0}, {1, -2}});
  check(pr::joinNotes(a, b, 0.25) && near2(a.l, 2.5) && near2(pitch(a, 1.2), 60) && near2(pitch(a, 1.5), 67) && near2(pitch(a, 2), 67) && near2(pitch(a, 2.499), 65.004) && pitch(a, 1.4) > 60.1,
        "two notes join: the slide arrives where the second one starts, its own glide goes on");
  pr::Note c = mk(0, 1, 60);
  check(!pr::joinNotes(c, mk(1, 1, 60), 0.25) && !pr::joinNotes(c, mk(0, 1, 64), 0.25) && near2(c.l, 1), "one pitch or one start does not join");
  // cut in two: it sounds as before
  pr::Note left = a;
  const pr::Note right = pr::splitNote(left, 1.4);
  bool same = near2(left.l, 1.4) && near2(right.s, 1.4) && near2(right.l, 1.1);
  for (double t = 0; t < 2.5; t += 0.05) same &= std::fabs(pitch(t < 1.4 ? left : right, t) - pitch(a, t)) < 0.25;
  check(same && right.p == (int)std::lround(pitch(a, 1.4)), "a cut glide keeps its path on both sides");
  // longer and shorter: the points keep their place in time
  pr::Note r = a;
  pr::reframe(r, 0, 5);
  check(near2(pitch(r, 1.5), 67) && near2(pitch(r, 2.5), 65) && near2(pitch(r, 4), 65), "a longer note keeps its points where they are");
  pr::reframe(r, 0.5, 1.2);
  check(near2(pitch(r, 1.5), 67) && near2(pitch(r, 0.6), 60) && near2(pitch(r, 1.6999), 67), "so does a shorter one");
  // scoop and fall
  pr::Note s1 = mk(1, 1, 60);
  pr::scoop(s1, 0.75, -3, 1.25);
  check(near2(s1.s, 0.75) && near2(s1.l, 1.25) && near2(pitch(s1, 0.75), 57) && near2(pitch(s1, 1.25), 60) && near2(pitch(s1, 1.9), 60), "a scoop starts before the note and lands on it");
  pr::fall(s1, 1.75, -5, 2.5);
  check(near2(s1.s + s1.l, 2.5) && near2(pitch(s1, 1.75), 60) && near2(pitch(s1, 2.4999), 55) && near2(pitch(s1, 0.75), 57), "a fall makes it longer, the scoop stays");
  // Flip, Reverse, Glue, Chop
  std::vector<pr::Note> v = {s1};
  std::vector<char> sel = {1};
  pr::noteFx(v, sel, pr::Fx::Flip, 0.25);
  check(near2(pitch(v[0], 0.75), 63) && near2(pitch(v[0], 2.4999), 65), "Flip turns a glide over");
  v = {s1};
  pr::noteFx(v, sel, pr::Fx::Reverse, 0.25);
  check(near2(pitch(v[0], 0.7501), 55) && near2(pitch(v[0], 2.4999), 57), "Reverse plays it backwards");
  v = {mk(0, 1, 60), mk(1, 1, 60)};
  pr::setGlide(v[1], {{0, 0}, {0.5, 0}, {1, 3}});
  sel = {1, 1};
  pr::noteFx(v, sel, pr::Fx::Glue, 0.25);
  check(v.size() == 1 && near2(pitch(v[0], 0.9), 60) && near2(pitch(v[0], 1.4), 60) && std::fabs(pitch(v[0], 1.9999) - 63) < 0.01, "Glue keeps the glide of its second half");
  pr::noteFx(v, sel, pr::Fx::Chop, 0.5);
  check(v.size() == 4 && std::fabs(pitch(v[3], 1.9999) - 63) < 0.01 && !pr::hasGlide(v[0]), "Chop leaves the glide in its last piece");
  // the slide on the pad is cut, joined and turned with its note
  auto pad = [](const pr::Note& x, double beat) { return pr::padAt(pr::padOf(x), (beat - x.s) / x.l); };
  pr::Note d = mk(0, 2, 60);
  pr::setPad(d, {{0, 0}, {1, 1}});
  pr::Note d1 = d;
  const pr::Note d2 = pr::splitNote(d1, 0.5);
  check(near2(pad(d1, 0.4999), 0.24995) && near2(pad(d2, 0.5), 0.25) && near2(pad(d2, 1.9999), 0.99995), "a cut note keeps its pad slide on both sides");
  pr::Note e = mk(0, 1, 60);
  check(pr::joinNotes(e, [&] { pr::Note q = mk(1, 1, 64); pr::setPad(q, {{0, 1}, {1, 0}}); return q; }(), 0.25) && near2(pad(e, 0.5), 0.5) && near2(pad(e, 1.5), 0.5) && near2(pad(e, 1.01), 0.99),
        "joined: the first half stands in the middle, the second slides as it did");
  v = {d};
  sel = {1};
  pr::noteFx(v, sel, pr::Fx::Reverse, 0.25);
  check(near2(pad(v[0], 0.0001), 0.99995) && near2(pad(v[0], 1.9999), 0.00005), "Reverse turns the pad slide around");
  pr::setPad(d, {{0, .5}, {1, .5}});
  check(pr::padOf(d).empty() && !d.raw.get("nex").isObj(), "a finger that never leaves the middle writes nothing");
}

template <class T>
void noteGlideChecks(T t) {
  using ui::PrCanvas;
  using Tool = ui::PianoRoll::Tool;
  auto& [app, A, S, R, id, check, frame, settle, shot, press, release, click, drag, key] = t;
  glideOps([&](bool ok, const std::string& w) { check(ok, w); });
  A->openPianoRoll(id);
  settle(0.4);
  const bool host = R->inClip, fold = R->fold, lane = R->velLane;
  const int root = R->root, scale = R->scale;
  const double snap = R->snap;
  const std::vector<pr::Note> was = S->clipNotes(id);
  glidePictures(t);
  PrCanvas* C = R->canvas();
  auto near2 = [](double a, double b, double e = 0.02) { return std::fabs(a - b) <= e; };
  int ti, ci;
  S->findClip(id, ti, ci);
  const double z = S->tracks[(size_t)ti].clips[(size_t)ci].off;
  auto mk = [&](double s, double l, int p) { pr::Note n; n.s = z + s; n.l = l; n.p = p; n.v = 0.7; return n; };
  auto put = [&](std::vector<pr::Note> ns) { S->setClipNotes(id, ns, false, "test notes"); R->songChanged(); R->selectIdx({}, false); frame(); };
  auto pt = [&](double beat, double pitch) { return SkPoint{C->winRect().left() + C->xOf(z + beat), C->winRect().top() + C->pitchY(pitch)}; };
  auto find = [&](double s) { for (int i = 0; i < (int)R->notes.size(); ++i) if (near2(R->notes[(size_t)i].s, z + s, 1e-6)) return i; return -1; };
  auto pitch = [&](const pr::Note& n, double beat) { return n.p + pr::glideAt(pr::glideOf(n), (z + beat - n.s) / n.l); };
  auto pull = [&](std::vector<SkPoint> p, uint32_t mods = 0, int clicks = 1, bool let = true) {
    press(p[0].x(), p[0].y(), 0, mods, clicks);
    for (size_t i = 1; i < p.size(); ++i)
      for (int k = 1; k <= 6; ++k) { app.pointer({PointerEvent::Move, p[i - 1].x() + (p[i].x() - p[i - 1].x()) * k / 6, p[i - 1].y() + (p[i].y() - p[i - 1].y()) * k / 6, 0, 1, mods}); frame(); }
    if (let) release(p.back().x(), p.back().y(), 0, mods);
  };
  R->velLane = false; R->setSnap(0.25); R->scale = 0; R->scaleLock = false; R->opts.slideLen = 0; R->opts.slideSoft = true;
  R->refreshBar();
  put({mk(0, 4, 60), mk(5, 1, 60), mk(6, 1, 67), mk(8, 1, 55)});
  C->fitNotes(false);
  settle(0.2);
  R->setTool(Tool::Select);
  // ---- G3: points
  SkPoint p = pt(1, 60);
  click(p.x(), p.y());
  const int commits = R->stats.commits;
  pull({p, pt(1, 64)}, 0, 2, false);
  check(pr::hasGlide(R->notes[(size_t)find(0)]), "a double-click on a note adds a point and has it in the hand");
  shot("glide-point-drag");
  release(pt(1, 64).x(), pt(1, 64).y());
  pr::Note n = R->notes[(size_t)find(0)];
  check(near2(pitch(n, 1), 64) && near2(pitch(n, 3), 64) && near2(pitch(n, 0), 60) && R->stats.commits == commits + 1, "dragged to a row: the note slides there and stays; one undo step");
  p = pt(3, 64);
  click(p.x(), p.y());
  check(R->notes.size() == 4, "the note is where it is drawn: a click up there finds it");
  pull({p, pt(3, 62)}, 0, 2);
  n = R->notes[(size_t)find(0)];
  check(pr::glideOf(n).size() == 3 && near2(pitch(n, 1), 64) && near2(pitch(n, 3), 62), "a second point: up and back down");
  p = pt(1, 64);
  pull({p, pt(1.52, 64.1)});
  n = R->notes[(size_t)find(0)];
  check(near2(pr::glideOf(n)[1].t, 1.5 / 4, 1e-3) && near2(pitch(n, 1.5), 64), "dragged sideways it goes to the grid, its row stays");
  pull({pt(1.5, 64), pt(1.5, 64.5)}, kShift);
  n = R->notes[(size_t)find(0)];
  check(near2(pitch(n, 1.5), 64.5, 0.06), "Shift: between the rows (" + std::to_string(pitch(n, 1.5)) + ")");
  const SkPoint off = pt(3, 62);
  pull({off, {off.x(), C->winRect().top() + C->gridBottom() + 12}});
  n = R->notes[(size_t)find(0)];
  check(pr::glideOf(n).size() == 2, "dragged off the editor the point is gone");
  p = pt(1.5, pitch(n, 1.5));
  click(p.x(), p.y(), 1);
  check(R->notes.size() == 4 && !pr::hasGlide(R->notes[(size_t)find(0)]), "a right-click takes the last point away, not the note");
  A->undo(); settle(0.1);
  check(pr::hasGlide(R->notes[(size_t)find(0)]), "undone");
  put({mk(0, 4, 60), mk(5, 1, 60), mk(6, 1, 67), mk(8, 1, 55)});
  // ---- the end of a slid note is where it sounds
  {
    std::vector<pr::Note> ns = R->notes;
    pr::setGlide(ns[0], {{0, 0}, {0.25, 0}, {0.5, 5, true}});
    put(ns);
    const SkPoint e = pt(4, 65);
    pull({{e.x() - 3, e.y()}, {e.x() - 3 + float(0.5 * C->ppb), e.y()}});
    n = R->notes[(size_t)find(0)];
    check(near2(n.l, 4.5, 1e-6) && near2(pitch(n, 2), 65) && near2(pitch(n, 1), 60), "its end is pulled up there; the slide keeps its place in time");
  }
  // ---- G2: join
  put({mk(0, 4, 60), mk(5, 1, 60), mk(6, 1, 67), mk(8, 1, 55)});
  p = pt(6, 60);
  p.fX -= 5;
  click(p.x() - 20, p.y());
  pull({p, pt(6.4, 67)}, 0, 1, false);
  shot("glide-join-drag");
  release(pt(6.4, 67).x(), pt(6.4, 67).y());
  n = R->notes[(size_t)find(5)];
  check(R->notes.size() == 3 && near2(n.l, 2) && near2(pitch(n, 5.7), 60) && near2(pitch(n, 6), 67) && near2(pitch(n, 6.9), 67), "a note's end on the next note: they are one, with a slide between them");
  pull({pt(5.75, 60), pt(5.25, 60)});
  n = R->notes[(size_t)find(5)];
  check(near2(pitch(n, 5.25), 60) && near2(pitch(n, 6), 67) && pitch(n, 5.6) > 61, "the grip on the joint makes the slide longer");
  A->undo(); A->undo(); settle(0.1);
  check(R->notes.size() == 4 && near2(R->notes[(size_t)find(5)].l, 1), "two undos: two notes again");
  p = pt(6, 60);
  p.fX -= 5;
  pull({p, pt(6.4, 67), {p.x() + float(0.25 * C->ppb), pt(6, 61).y()}});
  check(R->notes.size() == 4 && near2(R->notes[(size_t)find(5)].l, 1.25), "back off the next note: only its length (" + std::to_string(R->notes.size()) + ", " + std::to_string(R->notes[(size_t)find(5)].l) + ")");
  // ---- G4: the Slide tool
  put({mk(1, 2, 60), mk(5, 1, 60), mk(6, 1, 67)});
  R->setTool(Tool::Slide);
  frame();
  check(R->toolButton(Tool::Slide)->on(), "the Slide tool has its key");
  pull({pt(0.5, 57), pt(0.8, 58.5), pt(1.4, 60)});
  n = R->notes[(size_t)find(0.5)];
  check(near2(n.l, 2.5, 0.05) && near2(pitch(n, 0.5), 57) && near2(pitch(n, 1.5), 60), "drawn into a note: a scoop from the row it starts on");
  pull({pt(2.5, 60), pt(3.5, 55)}, 0, 1, false);
  shot("glide-fall-drag");
  release(pt(3.5, 55).x(), pt(3.5, 55).y());
  n = R->notes[(size_t)find(0.5)];
  check(near2(n.s + n.l, z + 3.5, 0.03) && near2(pitch(n, 2.5), 60, 0.05) && near2(pitch(n, 3.49), 55, 0.05) && near2(pitch(n, 0.5), 57), "drawn out of it: a fall, the scoop stays");
  pull({pt(5.4, 60), pt(6.5, 67)});
  n = R->notes[(size_t)find(5)];
  check(R->notes.size() == 2 && near2(pitch(n, 5.4), 60, 0.05) && near2(pitch(n, 6), 67), "drawn on to the next note: they join");
  const int c0 = R->stats.commits;
  pull({pt(9, 60), pt(10, 64)});
  click(pt(9, 60).x(), pt(9, 60).y());
  check(R->stats.commits == c0 && R->notes.size() == 2, "drawn over nothing: nothing changes");
  shot("glide-slide-tool");
  // ---- the rest of the editor
  R->setTool(Tool::Slice);
  pull({pt(3.0, pitch(R->notes[0], 3.0) + 1.5), pt(3.0, pitch(R->notes[0], 3.0) - 1.5)});
  check(R->notes.size() == 3, "Slice cuts a glide where the line crosses its body");
  R->setTool(Tool::Select);
  put({mk(0, 1, 60), mk(1, 1, 64), mk(2, 1, 62)});
  R->selectAll();
  check(R->joinSel() == 2 && R->notes.size() == 1 && near2(pitch(R->notes[0], 1), 64) && near2(pitch(R->notes[0], 2.5), 62), "Join the notes with slides: a line of three");
  R->fold = true; R->foldKind = 2;
  C->invalidate(); settle(0.2);
  check(C->folded() && C->rows() == 3, "Fold keeps the rows a glide lands on (" + std::to_string(C->rows()) + ")");
  R->fold = false;
  R->laneKey = "ps"; R->velLane = true; R->refreshBar(); C->invalidate(); frame();
  R->setLaneVal(R->notes[0], 0.5 + 8.0 / 24, false);
  check(pr::glideOf(R->notes[0]).size() >= 4 && near2(pr::glidePeak(pr::glideOf(R->notes[0])), 8), "the Slide lane makes a drawn glide wider, its shape stays (" + std::to_string(pr::glidePeak(pr::glideOf(R->notes[0]))) + ")");
  R->laneKey = "vel";
  const std::string js = R->settingsJson();
  R->opts.slideSoft = false; R->opts.slideLen = 1;
  R->applySettings(js);
  check(R->opts.slideSoft && R->opts.slideLen == 0, "the Slide tool's settings are kept");
  // many
  {
    std::vector<pr::Note> many;
    for (int i = 0; i < 1000; ++i) { many.push_back(mk((i % 250) * 32.0 / 250, 0.12, 50 + i / 250 * 6)); pr::setGlide(many.back(), {{0, 0}, {0.4, 0}, {0.8, i % 2 ? 3.0 : -2.0, true}}); }
    put(many);
    C->fit(); C->invalidate(); frame();
    const auto a = std::chrono::steady_clock::now();
    for (int i = 0; i < 5; ++i) { C->invalidate(); frame(); }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count() / 5;
    std::printf("  1000 glides: %.1f ms a frame (CPU renderer)\n", ms);
    check(ms < 250, "1000 glides paint in reasonable time");
  }
  R->setTool(Tool::Select);
  S->setClipNotes(id, was, false, "test notes");
  R->root = root; R->scale = scale; R->velLane = lane; R->snap = snap;
  R->setHost(host);
  R->setFold(fold);
  R->refreshBar();
  R->songChanged();
  settle(0.3);
}
#endif
