// Fortuan Native: the checks of Remove silence (clipfx_test.cpp): what is found and made of a clip, the clips laid into the
// song while the window is open, and the window itself with a pointer. Included inside the test's namespace.
#pragma once

// 0 to 1.5 s and 2.5 to 4 s a tone, a second of nothing between them
void silenceFound() {
  Buf ss = sine(300, 3);
  for (size_t i = 48000; i < 96000; ++i) ss.ch[0][i] = 0;
  const Loud l = loudOf(ss);
  SilenceOpts o;
  o.pre = .02; o.post = .02;
  auto q = silenceFind(l, o);
  check(q.size() == 3 && q[0].keep && !q[1].keep && q[2].keep && std::fabs(q[1].a - 1.02) < .003 && std::fabs(q[1].b - 1.98) < .003, "Remove silence: a tone, a second of nothing, a tone = a pause of 0.96 s");
  o.gap = 1.2;
  check(silenceFind(l, o).size() == 1, "Remove silence: a shorter pause than asked for is left alone");
  o.gap = .25;
  const double thr = silenceThreshold(l, Kind::Vocals);
  check(thr <= -6 && thr >= -66, "Remove silence: a threshold is found (" + std::to_string((int)thr) + " dB)");
  // the second threshold: a tail 5 dB under the first one still belongs to the sound
  Buf tail = sine(300, 2, 48000, 1.f, 1);
  for (size_t i = 24000; i < 96000; ++i) tail.ch[0][i] *= i < 48000 ? .06f : 0.f;
  SilenceOpts t;
  t.thrDb = -20; t.post = t.pre = 0; t.hyst = 6;
  const auto with = silenceFind(loudOf(tail), t);
  t.hyst = 0;
  const auto without = silenceFind(loudOf(tail), t);
  check(std::fabs(with[0].b - 1) < .01 && std::fabs(without[0].b - .5) < .01, "Remove silence: a quiet tail stays with its sound");
  q = silenceFind(l, o);
  check(silenceMade(q, {1.5}, Silence::Cut).size() == 1 && silenceMade(q, {1.5, 1.6}, Silence::Cut).size() == 3, "Remove silence: a click keeps a pause, a second one lets it go");
  const auto sw = silenceMade(q, {}, Silence::Swap);
  check(sw.size() == 3 && !sw[0].keep && sw[1].keep, "Remove silence: Only pauses turns it round");
  check(silenceMade(q, {}, Silence::Ends).size() == 1, "Remove silence: Trim ends leaves the pause inside");
}

void silenceOnSong(ClipModel& m, song::Song* S) {
  Value env;
  std::string e2;
  fm::json::read(R"({"vol":[{"b":0,"v":0},{"b":12,"v":1}]})", env, e2);
  m.setClip("c2", {{"env", env}, {"fi", N(.5)}, {"fo", N(.5)}}, "Envelope");
  Buf plain, slow;
  check(usedPart(m, m.clip("c2"), plain), "Remove silence: reads the clip's audio");
  const Value was = m.clip("c2");
  Value w;
  fm::json::read(R"({"on":true,"mode":"repitch","pts":[{"s":0,"b":0},{"s":4,"b":16}]})", w, e2);
  m.setClip("c2", {{"warp", w}}, "Warp");
  usedPart(m, m.clip("c2"), slow);
  SilenceOpts o;
  o.pre = o.post = 0;
  const auto k0 = silenceFind(loudOf(plain), o), k1 = silenceFind(loudOf(slow), o);
  check(k0.size() == 3 && !k1.empty() && std::fabs(k1[0].b / k0[0].b - 2) < .03, "Remove silence: a warped clip is read as it plays");
  m.setClip("c2", {{"warp", was.get("warp")}}, "Warp");

  const Value clip = m.clip("c2");
  const ClipJob j = m.job(clip);
  std::vector<std::string> ids{"c2"};
  auto plan = [&](Silence what) { return silencePlan(clip, j, "t2", silenceMade(k0, {}, what), o, what, ids); };
  auto num = [](const Value& v, const char* k) { return v.get(k).isNum() ? v.get(k).num() : 0; };
  const size_t steps = S->history().undoSteps().size();
  song::Song::Try t;
  auto put = [&](const SilencePlan& p) { return S->tryClips(t, {{"c2", p.now}}, p.moved, p.cleared, "Remove silence"); };
  auto& C = S->tracks[1].clips;

  SilencePlan p = plan(Silence::Cut);
  check(put(p) && C.size() == 2 && C[0].id == "c2" && std::fabs(C[1].start - 5) < .01 && std::fabs(C[1].off - C[1].start) < 1e-9, "Cut out: two parts, the second one where it played");
  check(C[0].fi == .5 && std::fabs(C[0].fo - .03) < 1e-6 && std::fabs(C[1].fi - .03) < 1e-6 && C[1].fo == .5, "Cut out: a fade of 15 ms at the cuts, the clip's own at its ends");
  const std::vector<song::Pt>* v = C[1].env.count("vol") ? &C[1].env.at("vol") : nullptr;
  check(v && !v->empty() && std::fabs((*v)[0].v - C[1].start / 12) < .02, "Cut out: the second part keeps its piece of the envelope");
  const std::string second = C[1].id;
  // a fader moved meanwhile, then another result
  S->history();
  check(S->tryStands(t) && S->tryThere(t), "Laid: as it laid them");
  p = plan(Silence::Close);
  check(put(p) && C.size() == 2 && C[1].id == second && std::fabs(C[1].start - 3) < .01 && std::fabs(C[1].off - 5) < .01, "Close gaps: the second part moves up, with the name it had");
  o.leave = .5;
  p = plan(Silence::Close);
  check(put(p) && std::fabs(C[1].start - 4) < .01, "Close gaps: half a second of the pause left");
  o.leave = 0;
  p = plan(Silence::Split);
  check(put(p) && C.size() == 3 && C[1].fi == 0 && std::fabs(C[1].len - 2) < .02, "Only split: three clips, no fades");
  p = plan(Silence::Swap);
  check(put(p) && C.size() == 1 && std::fabs(C[0].start - 3) < .01 && std::fabs(C[0].len - 2) < .02, "Only pauses: the pause alone");
  p = plan(Silence::Quiet);
  check(put(p) && C.size() == 1 && num(clip, "len") == C[0].len && m.job(m.clip("c2")).gl.size() >= 4, "Turn down: one clip with a gain line");
  {
    const auto g = m.job(m.clip("c2")).gl;
    check(std::fabs(gainLineAt(g, 4) + 12) < .01 && std::fabs(gainLineAt(g, 1)) < .01 && std::fabs(gainLineAt(g, 7)) < .01, "Turn down: 12 dB in the pause, nothing outside it");
  }
  check(S->history().undoSteps().size() == steps + 1, "Every change of it is one undo step");
  put(plan(Silence::Cut));
  check(m.setClip("c3", {{"gain", N(-3)}}, "Gain") && S->tryThere(t) && S->tryStands(t), "Another clip is changed meanwhile");
  check(put(plan(Silence::Close)) && std::fabs(num(m.clip("c3"), "gain") + 3) < 1e-9 && S->history().undoSteps().size() == steps + 2, "A new result keeps that change");
  song::Song::Try keep = t;
  check(S->dropTry(t) && C.size() == 1 && fm::equal(m.clip("c2"), clip) && std::fabs(num(m.clip("c3"), "gain") + 3) < 1e-9 && S->history().undoSteps().size() == steps + 1,
        "Taken back: the clip as it was, the other change still there, no step left");
  check(!S->tryThere(keep), "Taken back: it is gone");
  S->undo();
  check(num(m.clip("c3"), "gain") == 0 && fm::equal(m.clip("c2"), clip), "Undo then takes the other change");
  t = {};
  put(plan(Silence::Cut));
  S->undo();
  check(C.size() == 1 && !S->tryThere(t), "One undo brings the clip back");
  S->redo();
  check(C.size() == 2 && S->tryThere(t) && S->tryStands(t), "Redo: the parts again");
  m.setClip(second, {{"gain", N(-1)}}, "Gain");
  check(!S->tryStands(t), "A part in the user's hand is no longer as it was laid");
}

// what sounds like what (the real recordings it learned from are not in the repository; these are made)
void silenceKinds() {
  Buf drum;
  drum.sr = 48000;
  drum.ch.assign(1, std::vector<float>(48000 * 8));
  unsigned r = 1;
  for (int h = 0; h < 32; ++h)
    for (int i = 0; i < 9000; ++i) {
      r = r * 1103515245 + 12345;
      const float n = (float)((r >> 16) & 0x7fff) / 16384.f - 1, e = std::exp(-(float)i / (h % 2 ? 900.f : 2200.f));
      drum.ch[0][(size_t)(h * 12000 + i)] = e * (h % 2 ? .6f * n : .8f * std::sin(6.2832f * 60 * (float)i / 48000 * (1 + 2 * std::exp(-(float)i / 700))) + .1f * n);
    }
  check(kindOf(drum).kind == Kind::Drums, "What it is: a beat is drums");
  Buf keys;
  keys.sr = 48000;
  keys.ch.assign(1, std::vector<float>(48000 * 8));
  const float f[4] = {220, 261.63f, 329.63f, 392};
  for (int h = 0; h < 8; ++h)
    for (int i = 0; i < 46000; ++i)
      for (int k = 0; k < 3; ++k)
        for (int o = 1; o < 5; ++o) keys.ch[0][(size_t)(h * 48000 + i)] += .15f / (float)o * std::exp(-(float)i / 20000 * (float)o) * std::sin(6.2832f * f[(h + k) % 4] * (float)o * (float)i / 48000);
  check(kindOf(keys).kind == Kind::Instrument, "What it is: chords of keys are an instrument");
  check(kindOf(keys, "Lead Vocal").p[0] > kindOf(keys).p[0], "What it is: the track's name helps");
}

void testSilence() {
  const std::string d = gOut + "/silence";
  fs::remove_all(d);
  fs::create_directories(d);
  Rig R(d + "/settings");
  R.app->showArrangement(true);
  ui::ArrangeScreen* A = R.app->arrangement();
  A->openSong(makeSong(d));
  R.settle();
  song::Song* S = A->song();
  auto& C = S->tracks[1].clips;
  auto& cmds = R.app->frame().cmds;
  const Value was = S->value();
  const size_t steps = S->history().undoSteps().size();
  auto open = [&] { A->select({"c2"}, false); const bool ok = cmds.run("clip.stripSilence"); R.settle(); return ok && R.findAny("Remove silence") && A->clipWork; };
  auto tile = [&](const char* n) { ui::View* t = R.findAny(n); if (t) R.click(t); R.settle(.3); return t != nullptr; };
  check(open(), "Remove silence opens for the selected clip");
  check(C.size() == 2 && S->history().undoSteps().size() == steps + 1, "It is live: the clip is already cut in the song");
  check(A->selected().size() == 2, "and its parts are selected");
  ui::View* pic = R.findAny("remove silence picture");
  check(pic != nullptr, "The window shows a pause");
  if (!pic) return;
  {
    const SkRect w = R.win().layers().back()->winRect(), k = A->timeline()->clipWinRect(1, 0);
    check(!SkRect::Intersects(w, k), "The window does not cover the clip");
  }
  R.shot("silence_cut");
  const double ms = R.ms();
  check(tile("Close gaps") && C.size() == 2 && C[1].start < 4, "Close gaps: the second part moves up at once");
  R.shot("silence_close");
  check(tile("Turn down") && C.size() == 1 && S->value().get("tracks").at(1).get("clips").at(0).get("cd").get("gl").isArr(), "Turn down: one clip with its gain line");
  R.shot("silence_down");
  check(tile("Only split") && C.size() == 3, "Only split: three clips");
  R.shot("silence_split");
  check(tile("Only pauses") && C.size() == 1 && C[0].start > 2.5, "Only pauses: the pause alone");
  R.shot("silence_pauses");
  check(tile("Trim ends") && C.size() == 1 && C[0].len == 8, "Trim ends: nothing to trim here");
  tile("Cut out");
  check(S->history().undoSteps().size() == steps + 1, "All of that is one undo step");
  // the end of the sound in the picture: dragged to the right it keeps more
  const double len = C[0].len;
  const SkRect P = pic->winRect();
  auto drag = [&](float x0, float y0, float x1, float y1) {
    R.app->pointer({PointerEvent::Move, x0, y0});
    R.app->pointer({PointerEvent::Down, x0, y0, 0, 1, 0});
    R.frame();
    for (int i = 1; i <= 8; ++i) { R.app->pointer({PointerEvent::Move, x0 + (x1 - x0) * (float)i / 8, y0 + (y1 - y0) * (float)i / 8, 0, 0, 0}); R.frame(); }
    R.app->pointer({PointerEvent::Up, x1, y1, 0, 1, 0});
    R.settle(.3);
  };
  const float cut = [&] {  // where the cut is: found with the pointer's shape
    for (float x = P.left() + 120; x < P.left() + 250; x += 1) if (pic->cursorAt({x - P.left(), 20}, 0) == Cursor::SizeH) return x + 4;
    return 0.f;
  }();
  check(cut > 0, "The cut can be taken in the picture");
  drag(cut, P.top() + 20, cut + 30, P.top() + 20);
  check(C.size() == 2 && C[0].len > len + .1, "Dragged, the first part gets longer");
  // on the clip: a click on the pause keeps it, a second click lets it go
  const SkRect k0 = A->timeline()->clipWinRect(1, 0), k1 = A->timeline()->clipWinRect(1, 1);
  const float gx = (k0.right() + k1.left()) / 2, gy = k0.bottom() - 8;
  auto press = [&](float x, float y) { R.app->pointer({PointerEvent::Move, x, y}); R.app->pointer({PointerEvent::Down, x, y, 0, 1, 0}); R.app->pointer({PointerEvent::Up, x, y, 0, 1, 0}); R.settle(.3); };
  press(gx, gy);
  check(C.size() == 1 && C[0].len == 8, "A click on a pause keeps it");
  press(gx, gy);
  check(C.size() == 2, "Another click lets it go again");
  // listening
  const int played = A->engine().previewsPlayed;
  for (const char* b : {"Play", "What goes", "Original", "Result"}) { if (ui::View* v = R.findAny(b)) R.click(v); R.settle(.1); }
  check(A->engine().previewsPlayed == played + 4 && A->engine().previewAt > .1, "Play, and three ways to listen that go on from the same place");
  R.shot("silence_play");
  if (ui::View* v = R.findAny("Stop")) R.click(v);
  // the X puts everything back
  if (ui::View* x = R.findAny("Close")) R.click(x);
  R.settle();
  check(!A->clipWork && fm::equal(S->value(), was) && S->history().undoSteps().size() == steps && !S->canRedo(), "X: the song is as it was, without a step in the undo list");
  // Escape does the same, the blue button keeps it, undo closes the open window
  open();
  R.app->key({true, false, Key::Escape, 0});
  R.settle();
  check(!A->clipWork && C.size() == 1, "Escape: as the X");
  open();
  S->undo();
  A->edited(true);
  R.settle();
  check(!A->clipWork && C.size() == 1 && !R.findAny("remove silence picture"), "Undo while it is open takes the cuts back and closes it");
  open();
  for (ui::View* l : R.win().layers()) {
    std::function<ui::View*(ui::View*)> go = [&](ui::View* v) -> ui::View* { for (auto& k : v->children()) { if (k->describe() == "Remove silence" && k->canFocus()) return k.get(); if (ui::View* q = go(k.get())) return q; } return nullptr; };
    if (ui::View* b = go(l)) { R.click(b); break; }
  }
  R.settle();
  check(!A->clipWork && C.size() == 2 && S->history().undoSteps().size() == steps + 1 && A->selected().size() == 2, "Remove silence keeps the cuts: one step");
  S->undo();
  A->edited(true);
  R.settle();
  // two clips
  A->select({"c1", "c2"}, false);
  cmds.run("clip.stripSilence");
  R.settle();
  R.shot("silence_two");
  {
    const auto& B = S->tracks[0].clips;
    bool same = C.size() > 2 && B.size() == C.size() + 1;  // c3 stands behind them
    for (size_t i = 0; same && i < C.size(); ++i) same = std::fabs(B[i].start - C[i].start) < 1e-6 && std::fabs(B[i].len - C[i].len) < 1e-6;
    check(A->clipWork && same, "Two microphones: the same cuts on both");
  }
  if (ui::View* x = R.findAny("Close")) R.click(x);
  R.settle();
  check(fm::equal(S->value(), was), "and back");
  std::printf("     Remove silence: %.2f ms per full frame\n", ms);
}
