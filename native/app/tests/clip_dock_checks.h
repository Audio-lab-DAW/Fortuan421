// The devices of the selected audio clip in the devices dock (clipfx/dock.h), by real pointer events. Part of clip_menu_test.cpp.
#pragma once

void testDock(Rig& R) {
  R.app->showDevices(true);
  R.fresh();
  dev::DevicesDock* K = R.app->devicesDock();
  auto look = [&](const std::string& t) { return Rig::find(K, t); };
  auto where = [&](const std::string& id) {
    int t = 0;
    const song::Clip* c = R.clip(id, &t);
    const SkRect r = R.A->timeline()->winRect();
    return SkPoint{r.left() + (float)((c->start + c->len * .4 - R.A->view().x0) * R.A->view().ppb), r.top() + R.A->rowTop(t) - R.A->view().y0 + 8};
  };
  auto pick = [&](const std::string& id) { const SkPoint p = where(id); R.clickAt(p.x(), p.y()); R.settle(.2); };
  auto* row = [&] {  // hidden until a clip is picked
    std::function<ui::View*(ui::View*)> go = [&](ui::View* v) -> ui::View* {
      if (v->describe() == "clip devices") return v;
      for (auto& k : v->children()) if (ui::View* f = go(k.get())) return f;
      return nullptr;
    };
    return static_cast<clipfx::ClipDock*>(go(K));
  }();
  if (!row) { check(false, "the dock has a row for the clip's devices"); return; }
  // brings a view of the row under the pointer first: a scroll sideways, as with a trackpad
  auto show = [&](ui::View* v) {
    for (int i = 0; i < 80; ++i) {
      const SkRect a = row->winRect(), r = v->winRect();
      const float need = r.right() > a.right() - 4 ? a.right() - 4 - r.right() : r.left() < a.left() + 4 ? a.left() + 4 - r.left() : 0;
      if (std::fabs(need) < 1 || (r.width() > a.width() - 8 && r.left() <= a.left() + 5)) break;
      ScrollEvent e;
      e.x = a.centerX(); e.y = a.top() + 4;
      e.dx = std::clamp(need, -200.f, 200.f);
      const float was = row->scrollOff.x();
      R.app->scroll(e);
      R.frame();
      if (row->scrollOff.x() == was) break;
    }
  };
  auto press = [&](const std::string& card, const std::string& t) {
    ui::View* c = look("clip device " + card);
    ui::View* v = c ? Rig::find(c, t) : nullptr;
    if (!v) { check(false, "no \"" + t + "\" in " + card); return false; }
    show(v);
    const SkRect r = v->winRect();
    R.clickAt(r.centerX(), r.centerY());
    R.settle(.15);
    return true;
  };
  auto ready = [&] { return R.until([&] { return row->sound() && !row->rendering(); }); };
  auto drag = [&](ui::View* v, SkPoint a, SkPoint b, uint32_t mods = 0) {
    show(v);
    const SkRect r = v->winRect();
    R.at(PointerEvent::Move, r.left() + a.x(), r.top() + a.y());
    R.at(PointerEvent::Down, r.left() + a.x(), r.top() + a.y(), 0, 1, mods);
    for (int i = 1; i <= 8; ++i) { R.at(PointerEvent::Move, r.left() + a.x() + (b.x() - a.x()) * i / 8, r.top() + a.y() + (b.y() - a.y()) * i / 8, 0, 1, mods); R.frame(); }
    R.at(PointerEvent::Up, r.left() + b.x(), r.top() + b.y(), 0, 1, mods);
    R.settle(.15);
  };
  auto cd = [&](const std::string& id, const char* k) { return R.val(id).get("cd").get(k); };

  check(!K->clipShown() && !look("Clip"), "no clip selected: the track's devices, no switch");
  pick("c2");
  check(K->clipShown() && row->clipId() == "c2" && !row->hidden(), "a click on an audio clip shows its own devices in the dock");
  check(look("Clip") && look("Track") && look("Tune on Tune"), "the bar has Clip | Track and says which clip");
  check(K->strip()->hidden() && K->chain()->hidden(), "the track's devices wait behind the switch");
  for (const char* n : {"Audio Clip", "Pitch Editor", "Repair", "Clip FX", "Gain Line", "Slice & Rearrange"}) check(look(std::string("clip device ") + n), std::string("there is ") + n);
  check(ready(), "the clip's sound is read");
  R.shot("dock_0");
  // the switch
  { const SkRect r = look("Track")->winRect(); R.clickAt(r.centerX(), r.centerY()); R.settle(.1); }
  check(!K->clipShown() && row->hidden() && !K->strip()->hidden() && !K->chain()->hidden(), "Track shows the track's devices");
  R.shot("dock_track");
  { const SkRect r = look("Clip")->winRect(); R.clickAt(r.centerX(), r.centerY()); R.settle(.1); }
  check(K->clipShown() && !row->hidden(), "Clip brings the clip's back");

  // Audio Clip
  press("Audio Clip", "◀ Reverse");
  check(cd("c2", "rev").boolean(), "Reverse turns the clip around");
  R.app->frame().cmds.run("edit.undo"); R.settle();
  check(!cd("c2", "rev").isBool() && row->clipId() == "c2", "undo takes it back, the row stays");
  ui::View* pic = look("clip picture");
  drag(pic, {18, 22}, {90, 22});
  check(R.clip("c2")->fi > 1 && R.clip("c2")->fi < 3, "dragging the dot in the picture sets the fade in (" + std::to_string(R.clip("c2")->fi) + ")");
  R.app->frame().cmds.run("edit.undo"); R.settle();
  check(R.clip("c2")->fi == 0, "one undo step for the whole drag");
  press("Audio Clip", "Fades");
  check(look("Fade in: slow start"), "the Fades tab has the four shapes");
  R.shot("dock_fades");
  press("Audio Clip", "Warp");
  press("Audio Clip", "Warp off");
  R.until([&] { return R.clip("c2")->warpOn; }, 5);
  check(R.clip("c2")->warpOn, "Warp off / on turns warp on");
  ready();
  R.settle(.3);
  check(look("Complex") && look("Warp tool  W"), "with its modes and the Warp tool");
  R.shot("dock_warp");
  press("Audio Clip", "Clip");

  // Pitch Editor
  press("Pitch Editor", "Find the notes");
  R.until([&] { return rest::peNotes(R.val("c2")).size() >= 4; }, 10);
  R.settle(.2);
  const auto N0 = rest::peNotes(R.val("c2"));
  check(N0.size() >= 4, "Find the notes finds C E G C (" + std::to_string(N0.size()) + " notes)");
  if (ui::View* p = look("pitch picture")) {
    show(p);
    // the first note's bar: found by a click on every height at its middle
    const float w = p->bounds().width(), x = 26 + (float)((N0[0].s + N0[0].e) / 2 / 4) * (w - 30);
    float y = -1;
    for (float q = 6; q < p->bounds().height() - 6 && y < 0; q += 4) {
      const SkRect r = p->winRect();
      R.clickAt(r.left() + x, r.top() + q);
      if (row->notes.count(0)) y = q + 2;
    }
    check(y > 0, "a click picks a note");
    R.settle(.5);
    drag(p, {x, y}, {x, y - 34});
    const auto n = rest::peNotes(R.val("c2"));
    check(!n.empty() && n[0].d >= 1 && std::fabs(n[0].d + n[0].p - std::round(n[0].d + n[0].p)) < .01, "dragging it up retunes it onto a note (" + std::to_string(n[0].d) + ")");
  }
  R.shot("dock_pitch");

  // Repair: every device comes with its picture and its dials, and is heard
  for (const char* n : {"De-click", "De-hum", "De-noise", "De-reverb", "De-ess"}) {
    press("Repair", std::string("＋ ") + n);
    check(look(std::string("clip device ") + n) != nullptr, std::string(n) + " is added");
  }
  check(R.val("c2").get("cd").get("sp").get("rp").get("hum").get("p").get("h").num() == 4, "with the old app's settings");
  R.until([&] { return row->measure() && row->clicks(); }, 20);
  check(row->measure() && row->clicks(), "the clip is measured for the pictures");
  R.until([&] { return !row->rendering(); }, 30);
  for (const char* n : {"De-click", "De-noise", "De-ess"}) { show(look(std::string("clip device ") + n)); R.shot(std::string("dock_") + n); }
  press("De-hum", "60 Hz");
  check(R.val("c2").get("cd").get("sp").get("rp").get("hum").get("p").get("f").num() == 60, "De-hum: 60 Hz");
  press("De-noise", "Learn noise");
  check(R.val("c2").get("cd").get("sp").get("rp").get("noise").get("p").get("np").size() == 64, "De-noise learns the noise");
  press("De-ess", "Remove De-ess");
  check(!look("clip device De-ess"), "the cross takes a device away");

  // the beat: Clip FX, gain line, slices, out
  pick("c1");
  check(row->clipId() == "c1" && K->clipShown() && look("Loop on Beat"), "a click on another clip shows that clip's devices");
  ready();
  { const SkRect r = look("Track")->winRect(); R.clickAt(r.centerX(), r.centerY()); }
  pick("c1");
  check(!K->clipShown(), "a click on the same clip again leaves the switch where it is");
  { const SkRect r = look("Clip")->winRect(); R.clickAt(r.centerX(), r.centerY()); R.settle(.1); }
  press("Clip FX", "＋ Add effect");
  if (!R.findTop("Reverb")) check(false, "the list of effects opens");
  else R.click("Reverb");
  R.settle();
  check(cd("c1", "fx").size() == 1 && look("clip device Reverb"), "an effect is added to the clip only");
  check(R.S->value().get("tracks").at(0).get("fx").size() == 0, "not to its track");
  R.until([&] { return row->after() != nullptr; }, 20);
  check(row->after() != nullptr, "the clip is rendered with it");
  R.shot("dock_fx");
  ui::View* g = look("gain line picture");
  drag(g, {80, 60}, {80, 90});
  check(cd("c1", "gl").size() >= 1 && !cd("c1", "gl").isNull(), "a press in the gain line picture sets a dot");
  R.shot("dock_gain");
  press("Gain Line", "Reset");
  check(!cd("c1", "gl").size(), "Reset makes it flat again");
  press("Slice & Rearrange", "Slice it");
  ready();
  check(row->cuts().size() == 8, "Slice it cuts the beat at its 8 hits (" + std::to_string(row->cuts().size()) + ")");
  if (ui::View* p = look("slice pads")) {
    const float w = p->bounds().width();
    drag(p, {w * .06f, 110}, {w * .94f, 110});
    const auto P = clipfx::pads(*row);
    check(P.size() == 8 && P[7].i == 0 && P[0].i == 1 && row->slot == 7, "dragging the first pad to the end moves it there");
    show(p);
    const SkRect r = p->winRect();
    R.at(PointerEvent::Down, r.left() + w * .06f, r.top() + 110, 0, 1, kAlt);
    R.at(PointerEvent::Up, r.left() + w * .06f, r.top() + 110, 0, 1, kAlt);
    R.settle();
    check(clipfx::pads(*row)[0].m, "Alt-click mutes a pad");
  }
  R.shot("dock_slices");
  press("Slice & Rearrange", "Pad");
  press("Slice & Rearrange", "x4");
  check(clipfx::pads(*row)[(size_t)row->slot].x == 4, "the Pad tab edits the picked pad");
  R.shot("dock_pad");
  press("Slice & Rearrange", "Slices");
  press("Slice & Rearrange", "Equal parts");
  R.settle();
  check(row->cuts().size() == 8 && cd("c1", "sl").get("by").str() == "equal", "Equal parts");
  R.until([&] { return !row->rendering(); }, 20);
  press("Clip out", "Commit");
  check(R.val("c1").get("cdu").isObj(), "Commit bakes the devices into new audio");
  R.shot("dock_out");
  press("Clip out", "Uncommit");
  check(!R.val("c1").get("cdu").isObj() && cd("c1", "fx").size() == 1, "Uncommit brings them back");

  // Spread over several clips
  R.A->select({"c1", "c3"}, false);
  R.settle();
  press("Audio Clip", "Spread");
  press("Audio Clip", "Ramp up");
  R.settle();
  check(R.clip("c1")->gain < R.clip("c3")->gain, "Spread, Ramp up: the later clip is louder");
  R.shot("dock_spread");
  press("Audio Clip", "Reset");
  press("Audio Clip", "Clip");

  // at rest nothing is built or painted
  ready();
  R.settle(8);  // the last message has gone
  const uint64_t was = row->builds;
  const auto D0 = R.app->ui().stats();
  R.settle(1);
  const auto D1 = R.app->ui().stats();
  const int drawn = (int)(D1.framesDrawn - D0.framesDrawn);
  check(row->builds == was && drawn < 3, "at rest nothing is painted (" + std::to_string(drawn) + " frames in a second)");

  // the clip goes away
  R.S->deleteClips({"c1", "c3"});
  R.A->edited();
  R.settle();
  check(!K->clipShown() && row->clipId().empty(), "a deleted clip takes its devices along");
  pick("m1");
  check(!K->clipShown() && !look("Clip"), "a note clip shows its track's devices");
}
