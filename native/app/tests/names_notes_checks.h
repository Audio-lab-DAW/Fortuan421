// Fortuan Native: checks for renaming several, notes on tracks and clips, the screens on the number keys and "do that again"
// (numbers 37, 46, 45 and 47 of 24 Dec 2026). Included by clip_menu_test.cpp after its Rig: --only names
#pragma once
#include "arrange/notes_mark.h"
#include "arrange/rename_many.h"
#include "devices/dock.h"
#include "devices/browser.h"
#include "mixer/mixer.h"

namespace {
int stepsOf(Rig& R) { return (int)R.S->history().undoSteps().size(); }
void press(Rig& R, Key k, uint32_t mods) { R.A->focus(); R.app->key({true, false, k, mods}); R.settle(.1); }
void typeText(Rig& R, const std::string& s) { R.app->text({s, false}); R.frame(); }
SkRect clipBox(Rig& R, const std::string& id) {
  int t, c;
  R.S->findClip(id, t, c);
  return R.A->timeline()->clipWinRect(t, c);
}

void testRenameMany(Rig& R) {
  using ui::newNames;
  const std::vector<std::string> old = {"Voc a", "voc b", "Bass"};
  check(newNames(old, {false, "Vocal"}) == std::vector<std::string>{"Vocal 1", "Vocal 2", "Vocal 3"}, "one name: numbers behind it");
  check(newNames(old, {false, "Vocal 7"}) == std::vector<std::string>{"Vocal 7", "Vocal 8", "Vocal 9"}, "a number at the end is where it begins");
  check(newNames(old, {false, "Vocal", false}) == std::vector<std::string>{"Vocal", "Vocal", "Vocal"}, "without numbers all have the same name");
  check(newNames(old, {false, "  "}) == old, "no name: nothing changes");
  check(newNames(old, {true, "", true, "VOC", "Lead"}) == std::vector<std::string>{"Lead a", "Lead b", "Bass"}, "a word is replaced in every name that has it, capitals or not");
  check(newNames({"Bass", "Bass 2"}, {true, "", true, "bass", ""}) == std::vector<std::string>{"Bass", "2"}, "a name is never left empty");
  check(newNames({"Grüße a", "x"}, {true, "", true, "üß", "u"}) == std::vector<std::string>{"Grue a", "x"}, "letters beyond the plain ones");
  check(newNames({"a", "b"}, {false, std::string(60, 'x')})[1] == std::string(38, 'x') + " 2", "a long name is cut, its number stays");

  R.fresh();
  R.A->selectTrack(0);
  R.A->setTrackSel({"t1", "t2", "t3"});
  const int n0 = stepsOf(R);
  press(R, Key::R, kPrimary);
  check(R.findTop("Rename 3 tracks") != nullptr, "Rename with three tracks selected opens the window for all of them");
  typeText(R, "Vocal");
  check(R.A->shownName("t2", "Tune") == "Vocal 2" && R.S->tracks[1].name == "Tune", "while typing the headers show the new names and the song is untouched");
  R.shot("rename_tracks");
  R.app->key({true, false, Key::Escape, 0});
  R.settle(.1);
  check(R.A->namePreview.empty() && R.S->tracks[1].name == "Tune" && stepsOf(R) == n0, "Escape brings the old names back");
  press(R, Key::R, kPrimary);
  typeText(R, "Vocal");
  R.click("Rename");
  R.settle(.1);
  check(R.S->tracks[0].name == "Vocal 1" && R.S->tracks[2].name == "Vocal 3" && stepsOf(R) == n0 + 1 && R.A->namePreview.empty(), "Rename names all three, one undo step");
  R.S->undo();
  R.A->edited(true);
  check(R.S->tracks[0].name == "Beat" && R.S->tracks[2].name == "Pluck", "one Undo brings all of them back");

  R.A->setTrackSel({});
  R.A->select({"c1", "c3", "c2"}, false);
  press(R, Key::R, kPrimary);
  check(R.findTop("Rename 3 clips") != nullptr, "three clips: the window for clips");
  R.click("Replace a word");
  typeText(R, "loop");
  check(R.A->namePreview.empty(), "a name that is only this word waits for what stands there instead");
  R.app->key({true, false, Key::Tab, 0});
  typeText(R, "Beat");
  check(R.A->shownName("c1", "") == "Beat" && R.A->namePreview.count("c2") == 0, "only the clips with the word get another name");
  R.shot("rename_clips");
  R.app->key({true, false, Key::Enter, 0});
  R.settle(.1);
  check(R.clip("c1")->name == "Beat" && R.clip("c3")->name == "Beat" && R.clip("c2")->name == "Tune", "Enter replaces the word in all of them");
  R.A->select({"c2"}, false);
  press(R, Key::R, kPrimary);
  check(R.findTop("Rename clip") != nullptr, "one clip: its own small window as before");
  R.closeAll();
}

void testNoteMarks(Rig& R) {
  R.fresh();
  R.run("c2", "Add a note…");
  check(R.findTop("Note on Tune") != nullptr, "Add a note opens a field for it");
  typeText(R, "too loud here?");
  R.app->key({true, false, Key::Enter, 0});
  R.settle(.1);
  check(R.clip("c2")->note == "too loud here?" && R.S->undoLabel() == "Note on clip", "the note is in the song, one undo step");
  SkRect b = clipBox(R, "c2");
  SkRect mk = ui::NoteMarks::clipMark(b);
  R.at(PointerEvent::Move, mk.centerX(), mk.centerY());
  R.settle(.1);
  check(R.A->noteMarks->card() != nullptr && R.findTop("too loud here?") != nullptr, "the pointer on the mark shows the text");
  R.shot("note_clip");
  R.at(PointerEvent::Move, b.centerX(), b.centerY());
  R.settle(.1);
  check(!R.A->noteMarks->card(), "away from the mark it goes");
  const double len = R.clip("c2")->len;
  R.clickAt(mk.centerX(), mk.centerY());
  R.settle(.1);
  check(R.findTop("Keep") && R.clip("c2")->len == len, "a click on the mark opens the note");
  R.closeAll();
  R.at(PointerEvent::Move, b.right() - 3, b.top() + 4);
  R.at(PointerEvent::Down, b.right() - 3, b.top() + 4);
  R.at(PointerEvent::Move, b.right() + 40, b.top() + 4);
  R.at(PointerEvent::Move, b.right() + 150, b.top() + 4);
  R.at(PointerEvent::Up, b.right() + 150, b.top() + 4);
  R.settle(.1);
  check(!R.findTop("Keep") && R.S->tracks[1].clips.size() > 2, "a drag from the corner beside it still repeats the clip");
  R.shot("note_repeats");
  b = clipBox(R, "c2");  // of the first repeat
  mk = ui::NoteMarks::clipMark(b);
  R.at(PointerEvent::Move, mk.centerX(), mk.centerY());
  R.settle(.1);
  check(!R.A->noteMarks->card(), "a repeated clip has no mark at the end of its first repeat");
  for (const song::Clip& c : R.S->tracks[1].clips) if (c.repI > 0) { const SkRect q = clipBox(R, c.id); b.join(q); }
  mk = ui::NoteMarks::clipMark(b);
  R.at(PointerEvent::Move, mk.centerX(), mk.centerY());
  R.settle(.1);
  check(R.A->noteMarks->card() != nullptr, "but one at the end of the whole clip");
  R.at(PointerEvent::Move, b.centerX(), b.bottom() - 10);
  R.S->undo();
  R.A->edited(true);

  R.A->select({"c2"}, false);
  const std::vector<std::string> copy = R.S->duplicateClips({"c2"});
  check(copy.size() == 1 && R.clip(copy[0]) && R.clip(copy[0])->note == "too loud here?", "a copy of the clip has the note");
  R.run("c2", "Edit the note…");
  R.click("Remove");
  R.settle(.1);
  check(R.clip("c2")->note.empty() && R.S->clipValue("c2").get("note").isNull(), "Remove takes it away");

  R.A->setTrackSel({});
  R.A->selectTrack(2);
  R.app->frame().cmds.run("track.note");
  R.settle(.1);
  typeText(R, "ask about the chords");
  R.app->key({true, false, Key::Enter, 0});
  R.settle(.1);
  check(R.S->tracks[2].note == "ask about the chords", "a track's note, the one its Mixer channel shows");
  const SkRect h = R.A->headers()->winRect(), k = R.A->headers()->card(2);
  R.at(PointerEvent::Move, h.left() + k.right() - 3, h.top() + k.top() + 3);
  R.settle(.1);
  check(R.findTop("ask about the chords") != nullptr, "the pointer on the header's corner shows it");
  R.shot("note_track");
  R.clickAt(h.left() + k.right() - 3, h.top() + k.top() + 3);
  R.settle(.1);
  check(R.findTop("Note on Pluck") != nullptr, "a click opens it");
  R.closeAll();
  // saved and opened again
  R.S->editClip("m1", "Note on clip", [](Value& v) { v = fm::objWith(v, fm::key("note"), Value::str("keep")); return true; });
  Value v;
  std::string err;
  fm::json::read(fm::json::toText(R.S->history().root()), v, err);
  song::Song again;
  again.openValue(v, "again");
  int t, c;
  check(again.findClip("m1", t, c) && again.tracks[t].clips[c].note == "keep" && again.tracks[2].note == "ask about the chords", "a saved song has its notes when it opens again");
}

void testScreens(Rig& R) {
  R.fresh();
  ui::ArrangeScreen* A = R.A;
  auto& P = R.app->frame().prefs;
  P.reset("view.screens");
  if (!A->mixer()->hidden()) A->toggleMixer();
  R.app->showDevices(true);
  A->view().ppb = 30;
  A->view().x0 = 2;
  A->viewChanged();
  R.settle(.1);
  press(R, Key::Num1, kAlt | kShift);
  check(R.S && stepsOf(R) == 0 && !P.isDefault("view.screens"), "Alt+Shift+1 keeps the screen in the settings, not in the song");
  A->toggleMixer();
  R.app->showDevices(false);
  A->view().ppb = 11;
  A->view().x0 = 0;
  A->viewChanged();
  R.settle(.1);
  press(R, Key::Num2, kAlt | kShift);
  press(R, Key::Num1, kAlt);
  R.settle(.5);
  check(A->mixer()->hidden() && R.app->devicesOn() && std::fabs(A->view().ppb - 30) < 1e-6 && std::fabs(A->view().x0 - 2) < 1e-6, "Alt+1 brings back the Mixer, the devices, the zoom and the place");
  press(R, Key::Num2, kAlt);
  R.settle(.5);
  check(!A->mixer()->hidden() && !R.app->devicesOn() && std::fabs(A->view().ppb - 11) < 1e-6, "Alt+2 the other one");
  A->toggleMixer();
  R.app->showBrowserTab(dev::BrowserDrawer::Presets);
  A->select({"m1"}, false);
  A->openPianoRoll("m1");
  R.settle(.3);
  press(R, Key::Num3, kAlt | kShift);
  R.app->devicesDock()->closeBrowser();
  A->pianoRoll()->close();
  R.settle(.3);
  press(R, Key::Num3, kAlt);
  R.settle(.5);
  check(A->pianoRoll()->isOpen() && R.app->devicesDock()->browserOpen() && R.app->devicesDock()->browser()->tab() == dev::BrowserDrawer::Presets, "with the note editor and the Browser's tab");
  press(R, Key::Num1, kAlt);
  R.settle(.5);
  check(!A->pianoRoll()->isOpen() && !R.app->devicesDock()->browserOpen(), "and a screen without them closes them");
  const float ppb = (float)A->view().ppb;
  press(R, Key::Num9, kAlt);
  check(A->view().ppb == ppb, "an empty one changes nothing");
  R.app->frame().cmds.run("view.screens");
  R.settle(.2);
  R.shot("screens");
  R.closeAll();
  frame::Json j = P.get("view.screens");
  j.a[0].set("name", "Mixing");
  P.set("view.screens", j);
  bool named = false;
  for (const Menu& m : R.app->menusNow()) for (const auto& it : m.items) for (const auto& s : it.sub) named |= s.title == "Screen 1: Mixing";
  check(named && R.app->frame().cmds.find("view.screen1")->title == "Screen 1: Mixing" && R.app->frame().cmds.find("view.screen1")->key == Key::Num1, "its name stands in the View menu, the key stays");
  P.reset("view.screens");
  check(R.app->frame().cmds.find("view.screen1")->title == "Screen 1", "without a name the number");
  R.app->showDevices(true);
}

void testAgain(Rig& R) {
  R.fresh();
  ui::ArrangeScreen* A = R.A;
  auto again = [&] { press(R, Key::R, kAlt); };
  auto edited = [&] { R.S->endGesture(); A->edited(true); };
  again();
  check(stepsOf(R) == 0, "nothing was changed yet: nothing happens");
  // drags on clips
  R.S->setClipGain("c1", 3);
  edited();
  A->select({"c2"}, false);
  again();
  check(std::fabs(R.clip("c2")->gain - 3) < 1e-6 && R.S->undoLabel().size(), "gain: +3 dB on the other clip");
  again();
  check(std::fabs(R.clip("c2")->gain - 6) < 1e-6 && stepsOf(R) == 3, "once more: +3 dB again, one undo step each");
  A->select({"m1"}, false);
  const int n = stepsOf(R);
  again();
  check(stepsOf(R) == n, "a clip with notes has no gain: nothing changes");
  R.S->setFades("c1", 1, .5, false);
  edited();
  A->select({"c2", "c4"}, false);
  again();
  check(R.clip("c2")->fi == 1 && R.clip("c4")->fo == .5 && stepsOf(R) == n + 2, "fades: the same on two clips, one step");
  R.S->moveClips({{"c3", 9, 0}}, false, false);
  edited();
  A->select({"c4"}, false);
  again();
  check(R.clip("c4")->start == 13, "a move: one beat later");
  R.S->setClipEdges("c3", 9, 3, false);
  edited();
  again();
  check(R.clip("c4")->len == 7, "a length: one beat shorter");
  // the clip menu
  R.run("m1", "Transpose +1 octave");
  A->select({"m2"}, false);
  again();
  check(R.S->clipNotes("m2")[0].p == 69 && R.S->clipNotes("m1")[0].p == 69, "an entry of the clip menu runs again: Transpose +1 octave");
  R.run("c1", "Reverse");
  A->select({"c2"}, false);
  again();
  check(R.clip("c2")->rev && R.clip("c1")->rev, "Reverse");
  // commands
  A->select({"c1"}, false);
  R.app->frame().cmds.run("clip.mute");
  A->select({"c2", "c4"}, false);
  again();
  check(R.clip("c2")->mute && R.clip("c4")->mute, "Mute mutes");
  again();
  check(R.clip("c2")->mute && R.clip("c4")->mute, "and does not turn over the second time");
  // notes in the editor
  A->select({"m1"}, false);
  A->openPianoRoll("m1");
  R.settle(.3);
  auto ns = R.S->clipNotes("m1");
  for (auto& x : ns) x.p += 2;
  R.S->setClipNotes("m1", ns, false, "Transpose");
  edited();
  A->pianoRoll()->songChanged();
  A->pianoRoll()->selectIdx({0}, false);
  const int p0 = R.S->clipNotes("m1")[0].p, p1 = R.S->clipNotes("m1")[1].p;
  R.app->key({true, false, Key::R, kAlt});
  R.settle(.1);
  check(R.S->clipNotes("m1")[0].p == p0 + 2 && R.S->clipNotes("m1")[1].p == p1, "with notes selected: only those");
  A->pianoRoll()->close();
  R.settle(.2);
  // tracks
  A->select({}, false);
  R.S->setTrackColor(0, 0xff3ecf8e, false);
  edited();
  A->selectTrack(1);
  again();
  check((R.S->tracks[1].color & 0xffffff) == 0x3ecf8e, "a track's colour");
  R.S->setTrackValue(0, "vol", .5, false);
  edited();
  again();
  check(std::fabs(R.S->tracks[1].vol - .5) < 1e-3, "a track's volume");
  R.shot("again");
  // what can't be done again
  R.S->addMidiClip(2, 20, 4);
  edited();
  const int k = stepsOf(R);
  again();
  check(stepsOf(R) == k, "a new clip drawn by hand can't be done again: it says so and changes nothing");
}

void testNames(Rig& R) {
  testRenameMany(R);
  testNoteMarks(R);
  testScreens(R);
  testAgain(R);
}
}  // namespace
