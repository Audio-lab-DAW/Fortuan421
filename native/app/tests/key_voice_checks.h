// The whole song to another key and one track per voice (song/song_key.h, song/voice_split.h): included by clip_menu_test.cpp.
#pragma once

Value readJson(const std::string& t) { Value v; std::string e; if (!fm::json::read(t, v, e)) check(false, "test json: " + e); return v; }

// a song with notes in every place that keeps notes
void keySong(Rig& R) {
  auto inst = [](const char* p) { return fm::json::toText(dev::newInst(*dev::Catalog::get().inst(p))); };
  const std::string n = R"([{"s":0,"l":1,"p":60,"v":0.8},{"s":1,"l":1,"p":64,"v":0.8}])";
  const std::vector<song::Song::ENote> own = song::Song::notesFrom(readJson(n));
  const std::string text = R"({"bpm":120,"prKey":{"root":2,"scale":"minor"},"chords":[{"b":0,"l":4,"r":11,"q":"min"},{"b":4,"l":4,"r":2,"q":"min"}],"tracks":[
    {"id":"k","kind":"inst","name":"Kit","color":"#f72585","vol":0.8,"pan":0,"fx":[],"inst":)" + inst("drums") + R"(,"clips":[{"id":"kc","name":"Beat","start":0,"len":4,"off":0,"notes":[{"s":0,"l":0.25,"p":36,"v":0.8},{"s":1,"l":0.25,"p":38,"v":0.8},{"s":0.5,"l":0.25,"p":42,"v":0.8}]}]},
    {"id":"l","kind":"inst","name":"Lead","color":"#80ed99","vol":0.8,"pan":0,"chf":{"m":"fit"},"inst":)" + inst("pluck") + R"(,
      "fx":[{"id":"f1","type":"nrand","on":true,"p":{"scale":"minor","root":"11"}},{"id":"f2","type":"nrand","on":true,"p":{"scale":"project","root":"3"}},{"id":"f3","type":"pcorr","on":true,"p":{"cus":true,"mask":[true,false,true,false,false,false,false,false,false,false,false,false]}}],
      "clips":[{"id":"lc","name":"Tune","start":0,"len":4,"off":0,"link":"L1","ver":0,"notes":)" + n + R"(,"clnS":)" + n + R"(,"clnH":")" + pr::notesHash(own) + R"(",
          "vers":[{"notes":)" + n + R"(}]},
        {"id":"ls","name":"Steps","start":4,"len":4,"off":0,"notes":)" + n + R"(,"steps":{"v":1,"n":16,"res":0.25,"mode":"key","rows":[{"p":60,"nm":")" + pr::noteName(60) + R"("},{"p":64,"nm":"own"}],"g":[[],[]]}}],
      "tv":{"cur":"v1","list":[{"id":"v1"},{"id":"v2","lanes":[],"clips":[{"id":"vc","start":0,"len":4,"off":0,"notes":)" + n + R"(}]}]},
      "tk":{"id":"x","a":0,"L":4,"P":[{"k":0,"x0":0,"x1":4,"cl":[{"id":"tc","start":0,"len":4,"notes":)" + n + R"(}]}],"comp":[]}},
    {"id":"m","kind":"inst","name":"Copy","color":"#4cc9f0","vol":0.8,"pan":0,"fx":[],"inst":)" + inst("pluck") + R"(,"clips":[{"id":"mc","name":"Tune","start":8,"len":4,"off":0,"link":"L1","notes":)" + n + R"(}]},
    {"id":"a","kind":"audio","name":"Vocal","color":"#4cc9f0","vol":0.8,"pan":0,"fx":[],"clips":[{"id":"ac","name":"Vox","buf":"b1","start":0,"len":4,"off":0,"dur":4,"cd":{"st":1}}]}],
    "ses":{"v":1,"sc":[{"id":"s1","name":"A"}],"sl":{"l":{"s1":{"id":"sc","start":0,"len":4,"off":0,"notes":)" + n + R"(}},"k":{"s1":{"id":"sk","start":0,"len":4,"off":0,"notes":)" + n + R"(}}}},
    "live":{"on":0,"cur":0,"pg":[{"id":"A","name":"","bars":8,"t":{"l":[{"id":"pc","start":0,"len":4,"off":0,"notes":)" + n + R"(}]}}]},
    "shelf":[{"id":"q1","tk":"l","b":-8,"yo":0,"c":{"id":"qc","start":0,"len":4,"off":0,"notes":)" + n + R"(}}],
    "arch":[{"id":"r1","kind":"tracks","label":"Old","tracks":[{"id":"o","kind":"inst","name":"Old","fx":[],"inst":)" + inst("pluck") + R"(,"clips":[{"id":"oc","start":0,"len":4,"off":0,"notes":)" + n + R"(}]}]}]})";
  R.closeAll();
  auto s = std::make_unique<song::Song>();
  std::string err;
  s->openValue(readJson(text), "key test " + std::to_string(++R.songs));
  s->writeAudio(R.dir + "/audio" + std::to_string(R.songs), err);
  const auto x = hits(2, .5);
  if (s->addAudioAs("b1", x, x, 48000, err).empty()) check(false, "the test audio: " + err);
  R.A->openSong(std::move(s));
  R.S = R.A->song();
  R.settle();
}

// the lowest note of a list of notes (or step rows); the song's lists: every place on its own
int first(const Value& list) { return list.size() ? (int)list.at(0).get("p").num() : -1; }
std::string places(song::Song* S) {
  const Value R = S->value(), l = R.get("tracks").at(1), C = l.get("clips");
  std::string o;
  for (const Value& v : {C.at(0).get("notes"), C.at(0).get("clnS"), C.at(0).get("vers").at(0).get("notes"), C.at(1).get("notes"), C.at(1).get("steps").get("rows"), l.get("tv").get("list").at(1).get("clips").at(0).get("notes"), l.get("tk").get("P").at(0).get("cl").at(0).get("notes"),
                         R.get("ses").get("sl").get("l").get("s1").get("notes"), R.get("live").get("pg").at(0).get("t").get("l").at(0).get("notes"), R.get("shelf").at(0).get("c").get("notes"), R.get("arch").at(0).get("tracks").at(0).get("clips").at(0).get("notes")})
    o += std::to_string(first(v)) + " ";
  return o;
}
std::string all(int p) { std::string o; for (int i = 0; i < 11; ++i) o += std::to_string(p) + " "; return o; }

void testKey(Rig& R) {
  keySong(R);
  song::Song*& S = R.S;
  auto steps = [&] { return S->history().undoSteps().size(); };
  auto root = [&] { return (int)S->value().get("prKey").get("root").num(); };
  auto fx = [&](int i) { return S->trackValue(1).get("fx").at((size_t)i).get("p"); };
  ui::KeyPiano* K = R.app->keyPiano();
  K->cfg.lock = true;
  K->cfg.root = 2;
  R.app->frame().cmds.run("song.key");
  R.settle();
  ui::View* n = R.findTop("song key number");
  if (!n) { check(false, "the Song key window opens"); return; }
  check(R.findTop("Kit") && R.findTop("Vocal") && R.findTop("drum kit, stays unless ticked") && R.findTop("audio, stays unless ticked"), "it lists the tracks, and says why the drums and the audio stay");
  check(R.findTop("D Minor") || R.findTop("D minor"), "it names the key");
  const Value before = S->value();
  const size_t s0 = steps();
  // a drag: live, one step
  { const SkRect r = n->winRect();
    const float x = r.centerX(), y = r.centerY();
    R.at(PointerEvent::Down, x, y);
    R.at(PointerEvent::Move, x, y - 14);
    R.frame();
    check(places(S) == all(61), "while it is dragged the notes move along: " + places(S));
    R.at(PointerEvent::Move, x, y - 14 * 40);
    R.frame();
    check(places(S) == all(72), "it ends at 12: " + places(S));
    R.at(PointerEvent::Move, x, y - 14 * 3);
    R.at(PointerEvent::Up, x, y - 14 * 3);
    R.settle(); }
  check(places(S) == all(63), "three half steps up, in every place that keeps notes (versions, track versions, takes, step clips, Clips view, Live page, clip dock, archive): " + places(S));
  check(steps() == s0 + 1 && S->undoLabel() == "Song key", "the drag is one undo step");
  check(R.findTop("D minor to F minor") || R.findTop("D Minor to F Minor"), "the window says from which key to which");
  R.shot("song_key");
  check(first(S->clipNotes("kc").empty() ? Value() : S->clipValue("kc").get("notes")) == 36 && first(S->value().get("ses").get("sl").get("k").get("s1").get("notes")) == 60, "the drums stay, in the Clips view too");
  check(S->clipValue("ac").get("cd").get("st").num() == 1, "the audio stays");
  const auto ch = S->chords();
  check(ch.size() == 2 && ch[0].r == 2 && ch[1].r == 5 && root() == 5, "the chord lane and the song's key move, round the octave");
  check(fx(0).get("root").str() == "2" && fx(1).get("root").str() == "3", "a device with a key of its own moves, one that follows the song's is left alone");
  { const Value m = fx(2).get("mask"); check(m.at(3).boolean() && m.at(5).boolean() && !m.at(0).boolean() && !m.at(2).boolean(), "own notes of a pitch correction move"); }
  check(std::string(S->clipValue("lc").get("clnH").str()) == pr::notesHash(S->clipNotes("lc")), "a clip that follows the chord lane still knows its notes");
  check(S->clipValue("ls").get("steps").get("rows").at(0).get("nm").str() == pr::noteName(63), "a step clip's rows have their new names");
  check(R.A->pianoRoll()->root == 5 && K->cfg.root == 5, "the note editor and the locked keyboard follow");
  S->undo(); R.A->edited(true); R.settle();
  check(fm::equal(S->value(), before) && K->cfg.root == 2 && R.A->pianoRoll()->root == 2, "one Undo and all is as it was, the keyboard too");
  check(R.findTop("D minor") || R.findTop("D Minor"), "and the window shows it");
  S->redo(); R.A->edited(true); R.settle();
  check(places(S) == all(63) && K->cfg.root == 5, "Redo");
  // a tick while the song is moved: that track catches up, or goes back
  R.click("Vocal"); R.settle();
  check(S->clipValue("ac").get("cd").get("st").num() == 4, "ticked now, the audio goes the same way");
  R.click("Copy"); R.settle();
  check(first(S->clipValue("mc").get("notes")) == 60 && first(S->clipValue("lc").get("notes")) == 63, "a track without its tick goes back alone, though its clip is a linked copy");
  check(S->clipValue("mc").get("link").str() != S->clipValue("lc").get("link").str(), "the copies are no longer linked, their notes differ");
  // no note is lost at the edge
  R.closeAll();
  { auto ns = S->clipNotes("lc"); ns[1].p = 125; S->setClipNotes("lc", ns, false); R.A->edited(true); }
  R.app->frame().cmds.run("song.key");
  R.settle();
  for (int i = 0; i < 4; ++i) R.click("+");
  check(S->clipNotes("lc")[1].p == 127 && R.findTop("No higher: \"Lead\" has no room above."), "it stops where a note would leave the keyboard, and says which track");
  R.click("\xE2\x88\x92"); R.click("\xE2\x88\x92");
  check(S->clipNotes("lc")[1].p == 125 && S->clipNotes("lc")[0].p == 63, "and nothing was squeezed there");
  // saved and opened again
  R.click("+");
  std::string err;
  const std::string file = R.dir + "/key.421", was = places(S);
  check(S->saveCopy(file, err), "save: " + err);
  song::Song b;
  check(b.open(file, err) && places(&b) == was && song::keyMoved(b.value()) == song::keyMoved(S->value()), "a saved song opens in its new key");
  R.closeAll();
  // Chord Match: a set in the song's key goes along, once, when the hand lets go
  auto& cm = midiwin::hub().cm;
  cm.editable().cfg.kr = R.A->pianoRoll()->root;
  cm.editable().cfg.ks = "minor";
  const int at = cm.current().cfg.kr;
  R.app->frame().cmds.run("song.key"); R.settle(); R.click("\xE2\x88\x92"); R.settle();
  check(cm.current().cfg.kr == (at + 11) % 12, "Chord Match follows");
  S->undo(); R.A->edited(true);
  check(cm.current().cfg.kr == at, "and goes back with Undo");
  K->cfg.lock = false;
  R.closeAll();
}

void testVoices(Rig& R) {
  using N = song::Song::ENote;
  auto V = [](std::vector<std::array<double, 3>> l, int n) {
    std::vector<N> ns;
    for (auto& a : l) { N e; e.s = a[0]; e.l = a[1]; e.p = (int)a[2]; ns.push_back(e); }
    std::string o = std::to_string(song::voicesIn(ns)) + ":";
    for (int v : song::voicesOf(ns, n)) o += std::to_string(v);
    return o;
  };
  auto is = [&](const std::string& got, const char* want, const char* what) { check(got == want, std::string(what) + " (" + got + ")"); };
  is(V({{0, 1, 60}, {0, 1, 64}, {0, 1, 67}, {1.02, 1, 59}, {1, 1, 65}, {1, 1, 67}}, 3), "3:210210", "chords by voice, struck by hand");
  is(V({{0, 1.05, 60}, {1, 1.05, 62}, {2, 1, 64}}, 1), "1:000", "a legato tune is one voice");
  is(V({{0, 1, 60}, {0, 1, 67}, {1, 1, 72}, {2, 1, 72}, {2, 1, 64}, {2, 1, 60}}, 3), "3:200012", "two notes are High and Low, a single one High");
  is(V({{0, 4, 72}, {0, 1, 60}, {1, 1, 62}, {2, 1, 64}}, 2), "2:0111", "a held note keeps its voice");
  is(V({{0, 1, 60}, {0, 1, 64}, {0, 1, 67}, {0, 1, 71}}, 2), "4:1100", "fewer voices than notes: nothing is lost");

  R.fresh();
  song::Song*& S = R.S;
  auto steps = [&] { return S->history().undoSteps().size(); };
  auto heard = [&](const std::string& id) { std::multiset<std::pair<int, int>> o; for (auto& e : S->clipNotes(id)) o.insert({(int)std::lround((e.s + R.clip(id)->start) * 100), e.p}); return o; };
  auto whole = heard("m1");
  for (auto& x : heard("m2")) whole.insert(x);
  const Value before = S->value();
  const size_t s0 = steps();
  R.A->select({"m1", "m2"}, false);
  R.menu("m1");
  check(R.findTop("Split into tracks…"), "the MIDI clip's menu has Split into tracks");
  R.click("Split into tracks…");
  R.settle();
  check(R.findTop("3 new tracks with the same instrument: Pluck High, Pluck Middle, Pluck Low"), "the window says what will come");
  R.shot("split_voices");
  R.click("Split");
  R.settle();
  check(S->tracks.size() == 6 && S->tracks[3].name == "Pluck High" && S->tracks[4].name == "Pluck Middle" && S->tracks[5].name == "Pluck Low", "three tracks below, the highest on top");
  if (S->tracks.size() == 6) {
    std::multiset<std::pair<int, int>> got;
    bool one = true, sound = true;
    for (int t = 3; t < 6; ++t) {
      one &= S->tracks[(size_t)t].clips.size() == 2;
      sound &= S->trackValue(t).get("inst").get("preset").str() == "pluck";
      for (auto& c : S->tracks[(size_t)t].clips) { one &= S->clipNotes(c.id).size() == 2 && !c.mute; for (auto& x : heard(c.id)) got.insert(x); }
    }
    check(one && got == whole, "each has both clips with one note at a time, together every note of the chords");
    check(sound, "each has the instrument");
    auto high = S->clipNotes(S->tracks[3].clips[0].id);
    check(high.size() == 2 && high[0].p == 64 && high[1].p == 60, "High plays the top notes");
  }
  check(R.clip("m1")->mute && R.clip("m2")->mute && steps() == s0 + 1 && S->undoLabel() == "Split into tracks", "the first clips are muted, all in one undo step");
  check(R.A->selected().size() == 6, "the new clips are selected");
  R.shot("split_voices_done");
  S->undo(); R.A->edited(true); R.settle();
  check(fm::equal(S->value(), before), "one Undo takes all of it back");
  // the choice is remembered; fewer voices
  R.A->select({"m1"}, false);
  R.app->frame().cmds.run("clip.splitVoices"); R.settle();
  R.click("Removed"); R.click("2"); R.click("Split"); R.settle();
  check(S->tracks.size() == 5 && !R.clip("m1") && R.clip("m2") && !R.clip("m2")->mute, "Removed: the first clip is gone, the one that was not picked stays");
  check(R.app->frame().prefs.text("clip.splitVoices.first") == "remove", "the choice is remembered");
  R.app->frame().prefs.set("clip.splitVoices.first", frame::Json(std::string("mute")));

  keySong(R);
  R.A->select({"kc"}, false);
  R.app->frame().cmds.run("clip.splitVoices"); R.settle();
  R.shot("split_drums");
  R.click("Split"); R.settle();
  { std::string names;
    for (size_t i = 1; i < 4 && i < S->tracks.size(); ++i) names += S->tracks[i].name + ", ";
    bool one = S->tracks.size() == 7;
    for (size_t i = 1; i < 4 && one; ++i) one = S->tracks[i].clips.size() == 1 && S->clipNotes(S->tracks[i].clips[0].id).size() == 1;
    check(one, "a drum clip: a track per drum (" + names + ")"); }
  // linked copies stay linked, voice by voice; a step clip becomes notes; a clip the chord lane writes is a plain one
  keySong(R);
  S->editClip("lc", "test", [](Value& v) { v = fm::objWith(v, fm::key("notes"), readJson(R"([{"s":0,"l":1,"p":60,"v":0.8},{"s":0,"l":1,"p":64,"v":0.8}])")); return true; });
  { const auto made = S->splitVoices({"lc", "mc"}, {});
    std::map<std::string, int> links;
    bool plain = true;
    for (auto& id : made) { const Value v = S->clipValue(id); ++links[std::string(v.get("link").str())]; plain &= !v.find("clnH") && !v.find("vers"); }
    check(made.size() == 4 && links.size() == 2 && links.begin()->second == 2 && !links.count("L1") && plain, "linked copies are linked again, voice by voice"); }
  R.closeAll();
}
