// Note lengths on ms and Hz dials (devices/note_lengths.h): the right-click menu, what the dial shows, the tempo, undo, files.
// Part of extras_test.cpp (its App, seed and check).
#pragma once

void testNoteLengths(const std::string& out) {
  using dev::Catalog;
  auto is = [](const Value& v, double x) { return v.isNum() && std::fabs(v.num() - x) <= 1e-6 * std::max(1.0, std::fabs(x)); };
  {  // the numbers
    const dev::ParamDef ms{"t", "Time", "ms", 0, 5000, 100, false}, s{"t", "Time", "s", 0.02, 2, .25, false}, hz{"r", "Rate", "Hz", 0.02, 20, 1, true}, pct{"m", "Mix", "%", 0, 100, 25, false};
    check(std::fabs(dev::noteValue(ms, .5, 120) - 250) < 1e-9 && std::fabs(dev::noteValue(s, .75, 90) - .5) < 1e-9 && std::fabs(dev::noteValue(hz, 4, 120) - .5) < 1e-9,
          "1/8 at 120 is 250 ms, a dotted 1/8 at 90 is 0.5 s, one turn a bar at 120 is 0.5 Hz");
    check(dev::timeDial(ms) && dev::timeDial(s) && dev::timeDial(hz) && !dev::timeDial(pct), "ms, s and Hz have note lengths, percent has none");
    check(dev::noteShort(.5) == "1/8" && dev::noteShort(.75) == "1/8D" && dev::noteShort(1 / 3.0) == "1/8T" && dev::noteShort(4) == "1 bar" && dev::noteShort(2048) == "512 bars" && dev::noteShort(.0078125) == "1/512" && dev::noteShort(.6).empty(),
          "their short names, from 1/512 to 512 bars");
    dev::setPicTempo(120);
    double got = 0;
    ui::MenuItem m = dev::noteMenu(s, .5, [&](double b) { got = b; }, [] {});
    bool fits = true, marked = false;
    for (auto& k : m.kids) {
      if (k.label == "1/8") { marked = k.checked && k.value == s.format(.25); k.run(); }
      if (k.label == "1/128" || k.label == "2 bars") fits = false;  // 15.6 ms and 4 s: outside 0.02 to 2 s
    }
    check(m.label == "Note length" && marked && got == .5 && fits, "the menu: only what the dial can reach, each with its number, a tick at the one in use");
    check(dev::noteMenu(pct, 0, [](double) {}, nullptr).label.empty(), "no such row on a percent dial");
    int dials = 0, odd = 0;
    std::string first;
    for (auto* list : {&Catalog::get().effects(), &Catalog::get().instruments()})
      for (auto& d : *list)
        for (auto& q : d.params) {
          if (q.k == "noteLen") first = d.type + " has a setting named like the list of lengths";  // an instrument's settings lie beside it
          if (!dev::timeDial(q)) continue;
          ++dials;
          if (auto [c, v] = dev::freeChoice(d.type, q.k); !c.empty()) {
            const dev::ChoiceDef* ch = d.choice(c);
            bool there = false;
            if (ch) for (auto& [ov, ol] : ch->opts) there = there || ov == v;
            there = there || (ch && ch->check && v == "0");
            if (!there) { ++odd; if (first.empty()) first = d.type + "." + q.k + " " + c + "=" + v; }
          }
        }
    check(dials > 300 && !odd && first.empty(), std::to_string(dials) + " dials have note lengths; every rhythm list has the entry that frees its dial " + first);
  }

  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
  seed(R"({"bpm":120,"master":0,"mfx":[{"id":"mc","type":"comp","on":true,"p":{}}],"tracks":[
   {"id":"ta","name":"Kick","kind":"inst","color":"#7a8bff","vol":0.8,"pan":0,"inst":{"preset":"kick"},"sends":{},"lanes":[],"clips":[],
    "fx":[{"id":"d1","type":"delay","on":true,"p":{}},{"id":"c1","type":"comp","on":true,"p":{}},{"id":"q1","type":"etape","on":true,"p":{}}]}]})",
       out + "/notelen0.421");
  App a(out, out + "/notelen0.421", 2400);
  a.app->arrangement()->selectTrack(0);
  a.settle();
  auto P = [&](const char* id) { return a.dock()->chain()->panel(id); };
  auto menu = [&](ui::View* v) { const SkRect r = v->winRect(); a.click({r.centerX(), r.centerY()}, 1); };
  auto dial = [&](const char* id, const char* k) -> ui::ValueView* {
    if (ui::Dial* d = P(id)->dial(k)) return d;
    return P(id)->slider(k);
  };
  auto reads = [&](const char* id, const char* k) { ui::ValueView* v = dial(id, k); return v && v->format ? v->format(v->value()) : std::string("?"); };
  auto steps = [&] { return a.song()->history().undoSteps().size(); };

  auto bpm = [&](double b) { a.app->arrangement()->setBpm(b); a.settle(.5); };  // as the tempo field does

  // the Echo delay stands in its own rhythm list; a note length on the Time dial takes over
  dev::DevicePanel* d1 = P("d1");
  const dev::ParamDef time = *d1->def().param("time");
  size_t u = steps();
  check(dial("d1", "time") != nullptr, "the Echo delay's Time shows");
  if (!dial("d1", "time")) return;
  menu(dial("d1", "time"));
  check(a.find("Note length") != nullptr, "right-click on Time: Note length");
  if (ui::View* n = a.find("Note length")) { const SkRect r = n->winRect(); a.app->pointer({PointerEvent::Move, r.centerX(), r.centerY()}); a.settle(.5); }
  a.png("note-length-menu.png");
  if (ui::View* n = a.find("Dotted")) { const SkRect r = n->winRect(); a.app->pointer({PointerEvent::Move, r.centerX(), r.centerY()}); a.settle(.5); }
  a.png("note-length-dotted.png");
  check(a.pick("1/8 dotted"), "Dotted, 1/8");
  a.settle(.8);
  check(is(a.param(0, 0, "time"), .375) && is(a.fx(0).at(0).get("noteLen").get("time"), .75) && a.param(0, 0, "sync").str() == "free", "the song has 0.375 s, the length beside it, and the rhythm list is on Free");
  check(reads("d1", "time") == "1/8D" && steps() == u + 1, "the dial says 1/8D, one undo step (" + reads("d1", "time") + ")");
  a.png("note-length-dial.png");

  // held times on the Compressor, the Master and the instrument
  P("c1")->setNote("release", .5);
  a.settle(.8);
  check(is(a.param(0, 1, "release"), dev::noteValue(*P("c1")->def().param("release"), .5, 120)), "the Compressor's release at 1/8");
  a.app->arrangement()->selectTrack(0);
  u = steps();
  bpm(90);
  check(is(a.param(0, 0, "time"), .5) && is(a.param(0, 1, "release"), dev::noteValue(*P("c1")->def().param("release"), .5, 90)), "90 BPM: both are the same notes, with new numbers");
  check(reads("d1", "time") == "1/8D" && std::fabs(dial("d1", "time")->value() - time.toNorm(.5)) < 1e-4, "the dial has turned and still says 1/8D");
  check(steps() == u + 1, "the tempo and its dials are one undo step");
  a.app->frame().cmds.run("edit.undo");
  a.settle(.5);
  check(a.song()->bpm == 120 && is(a.param(0, 0, "time"), .375) && reads("d1", "time") == "1/8D", "Undo takes both back");
  a.app->frame().cmds.run("edit.redo");
  a.settle(.5);
  check(is(a.param(0, 0, "time"), .5), "Redo brings both again");
  bpm(20);  // a dotted 1/8 lasts 2.25 s here, the dial ends at 2 s
  check(is(a.param(0, 0, "time"), 2), "too slow for the dial: it waits at its end");
  bpm(120);
  check(is(a.param(0, 0, "time"), .375) && reads("d1", "time") == "1/8D", "and comes back with the tempo");

  // saved and opened again
  std::string err;
  check(a.song()->save(out + "/notelen1.421", err), "saved " + err);
  {
    song::Song s;
    check(s.open(out + "/notelen1.421", err), "opened again " + err);
    const Value f = s.value().get("tracks").at(0).get("fx").at(0);
    check(is(f.get("noteLen").get("time"), .75), "the file keeps the length");
    s.setBpm(60);
    check(is(s.value().get("tracks").at(0).get("fx").at(0).get("p").get("time"), .75), "and it follows there too");
  }

  // letting go: the menu, the hand, a preset
  menu(dial("d1", "time"));
  if (ui::View* n = a.find("Note length")) { const SkRect r = n->winRect(); a.app->pointer({PointerEvent::Move, r.centerX(), r.centerY()}); a.settle(.5); }
  a.png("note-length-held.png");
  check(a.pick("Follow the tempo"), "the menu's tick can be taken off");
  a.settle(.8);
  check(!a.fx(0).at(0).get("noteLen").find("time") && is(a.param(0, 0, "time"), .375) && reads("d1", "time") != "1/8D", "the number stays and is shown (" + reads("d1", "time") + ")");
  bpm(140);
  check(is(a.param(0, 0, "time"), .375), "it no longer follows");
  bpm(120);
  P("d1")->setNote("time", .5);
  a.settle(.8);
  check(reads("d1", "time") == "1/8", "1/8 again");
  if (ui::ValueView* v = dial("d1", "time")) v->setValue(v->value() + .1f, true);
  a.settle(.8);
  check(!a.fx(0).at(0).get("noteLen").find("time") && reads("d1", "time") != "1/8", "a turn by hand lets the length go");
  P("d1")->setNote("time", .5);
  a.settle(.8);
  P("d1")->applyPreset(0);
  a.settle(.8);
  check(!a.fx(0).at(0).get("noteLen").find("time"), "so does a preset");

  // both sides of the Echo Tape share one rhythm list
  P("q1")->setNote("time", 1);
  a.settle(.8);
  check(a.param(0, 2, "sync").str() == "free" && is(a.param(0, 2, "time"), 500), "Echo Tape: a length on Time puts its list on Free");

  // the instrument: its values lie flat on the song's inst
  auto inst = [&] { return a.song()->value().get("tracks").at(0).get("inst"); };
  dev::DevicePanel* K = P("inst");
  check(K != nullptr, "the Kick shows");
  if (K) {
    K->setNote("len", .5);
    a.settle(.8);
    check(is(inst().get("len"), .25) && is(inst().get("noteLen").get("len"), .5), "Kick: Length at 1/8");
    bpm(100);
    check(is(inst().get("len"), .3), "and it follows the tempo");
    bpm(120);
  }

  // Remote Controls: the same name and the same menu
  P("c1")->setNote("release", .25);
  a.settle(.5);
  {
    auto pages = P("c1")->remotes();
    pages[0].s[0] = "release";
    auto st = P("c1")->state();
    st.rc = pages;
    P("c1")->setState(st);
    P("c1")->showRemotes(true);
    a.settle(.6);
    ui::Dial* r = P("c1")->remoteDial(0);
    check(r && r->format(r->value()) == "1/16", "a Remote Control reads the note too");
    if (r) { menu(r); check(a.find("Note length") != nullptr, "and has the menu"); a.app->key({true, false, Key::Escape, 0}); a.settle(.2); }
    P("c1")->showRemotes(false);
    a.settle(.4);
  }

  // modulators: an envelope's Attack, an LFO's Rate
  auto mods = [&] { return a.song()->value().get("tracks").at(0).get("mods"); };
  a.dock()->openModulators("d1");
  dev::ModulatorsView* M = a.dock()->modulatorsView();
  check(M != nullptr, "the modulators open");
  if (M) {
    M->addMod("env");
    a.settle(.6);
    M->setNote(*dev::modTime("env", "a"), .5);
    a.settle(.6);
    const size_t e = mods().size() - 1;
    check(is(mods().at(e).get("p").get("a"), 250) && is(mods().at(e).get("noteLen").get("a"), .5), "an envelope's Attack at 1/8 is 250 ms");
    a.png("note-length-envelope.png");
    bpm(60);
    check(is(mods().at(e).get("p").get("a"), 500), "and follows the tempo");
    bpm(120);
    M->addMod("lfo");
    a.settle(.6);
    const size_t l = mods().size() - 1;
    M->setNote(*dev::modTime("lfo", "hz"), 1);
    a.settle(.5);
    check(mods().at(l).get("p").get("syn").boolean() && is(mods().at(l).get("p").get("sync"), 1), "an LFO's Rate at 1/4 is its own synced rate");
    M->setNote(*dev::modTime("lfo", "hz"), 0);
    a.settle(.5);
    check(!mods().at(l).get("p").get("syn").boolean() && is(mods().at(l).get("p").get("hz"), 2), "let go, it stays at 2 Hz");
    M->setNote(*dev::modTime("lfo", "hz"), 48);
    a.settle(.5);
    check(!mods().at(l).get("p").get("syn").boolean() && is(mods().at(l).get("p").get("hz"), 1 / 24.0) && is(mods().at(l).get("noteLen").get("hz"), 48), "8 bars dotted, which its list does not know, is held in Hz");
    M->addMod("tide");
    a.settle(.6);
    const size_t w = mods().size() - 1;
    M->setNote(*dev::modTime("tide", "ca"), 1);
    M->setNote(*dev::modTime("tide", "hz"), 6);
    a.settle(.5);
    check(is(mods().at(w).get("p").get("ca"), .5) && !mods().at(w).get("p").get("syn").boolean() && is(mods().at(w).get("p").get("hz"), 1 / 3.0), "Tide's stones calm after a 1/4, its wave is a bar and a half long");
    bpm(60);
    check(is(mods().at(w).get("p").get("ca"), 1) && is(mods().at(w).get("p").get("hz"), 1 / 6.0), "and both follow the tempo");
    bpm(120);
  }

  // the Master's effects
  {
    song::Song s;
    Value v = a.song()->value(), f = v.get("mfx").at(0);
    f = fm::objWith(f, fm::key("p"), fm::objWith(f.get("p"), fm::key("release"), Value::num(250)));
    fm::ObjBuilder nl;
    nl.set(fm::key("release"), Value::num(.5));
    f = fm::objWith(f, fm::key("noteLen"), nl.build());
    v = fm::objWith(v, fm::key("mfx"), fm::makeArr({f}));
    check(s.openValue(v, "Master"), "a song with a held Master effect");
    s.setBpm(60);
    check(is(s.value().get("mfx").at(0).get("p").get("release"), 500), "the Master's effects follow too");
  }
}
