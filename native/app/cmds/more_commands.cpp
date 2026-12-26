// Fortuan Native (task NGP3): the parity list's missing commands (see more_commands.h).
#include "cmds/more_commands.h"
#include "core/live_parts.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>

#include "arrange/arrange.h"
#include "arrange/map_panel.h"
#include "arrange/notes_mark.h"
#include "arrange/rename_many.h"
#include "arrange/song_overview.h"
#include "core/app_core.h"
#include "devices/catalog.h"
#include "devices/dock.h"
#include "devices/song_link.h"
#include "edits.h"
#include "frame/frame.h"
#include "frame/json.h"
#include "pianoroll/midi_file.h"
#include "pianoroll/piano_roll.h"
#include "song/shape.h"
#include "song/song.h"

namespace fn::cmds {

namespace fs = std::filesystem;
using fm::Value;
using frame::Json;

namespace {

double wall() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

std::string fileText(const std::string& p) {
  std::ifstream f(fs::u8path(p), std::ios::binary);
  return std::string((std::istreambuf_iterator<char>(f)), {});
}

// a small box with one text field (Enter = done, Escape = close)
class AskBox : public ui::Box {
 public:
  AskBox() : ui::Box(ui::Box::Panel2, 8, true) { width(300).padding(14).gap(8); outset = 14; }
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape) { window()->closeLayer(this); return true; }
    return false;
  }
};

// hidden: timed note-offs (test notes) without a timer of its own (the window's wakeAt)
class Later : public ui::View {
 public:
  Later() { setHidden(true); }
  std::vector<std::pair<double, std::function<void()>>> due;
  void after(double secs, std::function<void()> f) {
    if (!window()) { f(); return; }
    const double t = window()->now() + secs;
    due.push_back({t, std::move(f)});
    wakeAt(t);
  }
  void wake(double now) override {
    std::vector<std::function<void()>> run;
    for (auto it = due.begin(); it != due.end();) {
      if (it->first <= now + 1e-3) { run.push_back(std::move(it->second)); it = due.erase(it); } else ++it;
    }
    for (auto& f : run) f();
    if (!due.empty()) wakeAt(due.front().first);
  }
};

struct State {
  TapTempo taps;
  std::string lastSnap = "auto";
  double clickEnd = -1;
  size_t clickKey = 0;
  Later* later = nullptr;
};

}  // namespace

namespace {

song::Song* songOf(AppCore& app) {
  ui::ArrangeScreen* a = app.arrangement();
  return a && a->song() && !a->song()->empty() ? a->song() : nullptr;
}
// for what makes a track: a song that has none (the last one was deleted) is a song, too
song::Song* anySong(AppCore& app) {
  ui::ArrangeScreen* a = app.arrangement();
  return a && !app.noSong() ? a->song() : nullptr;
}

// the selected tracks: the selected track and the tracks of the selected clips
std::vector<int> selTracks(ui::ArrangeScreen* A) {
  std::set<int> s;
  song::Song* S = A->song();
  if (!S) return {};
  for (size_t i = 0; i < S->tracks.size(); ++i) if (A->trackSel.count(S->tracks[i].id)) s.insert((int)i);
  if (s.size() > 1) return {s.begin(), s.end()};  // task RST-A: several selected headers are the answer
  if (A->selTrack >= 0 && A->selTrack < (int)S->tracks.size()) s.insert(A->selTrack);
  for (auto& id : A->selected()) { int t, c; if (S->findClip(id, t, c)) s.insert(t); }
  return {s.begin(), s.end()};
}

Value trackShell(const std::string& kind, const std::string& name, const std::string& color) {
  fm::ObjBuilder T;
  T.set(fm::key("id"), Value::str("t" + fm::edits::newId()));
  T.set(fm::key("kind"), Value::str(kind));
  T.set(fm::key("name"), Value::str(name));
  T.set(fm::key("color"), Value::str(color));
  T.set(fm::key("vol"), Value::num(0.8));
  T.set(fm::key("pan"), Value::num(0));
  T.set(fm::key("mute"), Value::boolean(false));
  T.set(fm::key("solo"), Value::boolean(false));
  T.set(fm::key("fx"), fm::makeArr({}));
  T.set(fm::key("clips"), fm::makeArr({}));
  return T.build();
}

// a new track value after track `after` (-1 = at the end) as one undo step; returns its index
int insertTrack(AppCore& app, Value track, int after, const char* label, bool join = true) {
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* S = anySong(app);
  if (!S) return -1;
  fm::Tx tx = S->store().begin(label);
  Value T = tx.root().get("tracks");
  std::vector<Value> out;
  int at = after < 0 || after >= (int)T.size() ? (int)T.size() : after + 1;
  // after a group: past its members
  if (after >= 0 && after < (int)T.size() && std::string(T.at(after).get("kind").isStr() ? T.at(after).get("kind").str() : "") == "group") {
    std::string gid(T.at(after).get("id").str());
    while (at < (int)T.size() && T.at(at).get("grp").isStr() && std::string(T.at(at).get("grp").str()) == gid) ++at;
  }
  // the new track joins the group the track before it is in
  if (join && at > 0 && at <= (int)T.size()) {
    Value prev = T.at(at - 1);
    std::string g = prev.get("grp").isStr() ? std::string(prev.get("grp").str()) : "";
    if (prev.get("kind").isStr() && std::string(prev.get("kind").str()) == "group" && at - 1 == after) g = std::string(prev.get("id").str());
    if (!g.empty()) track = fm::objWith(track, fm::key("grp"), Value::str(g));
  }
  for (size_t i = 0; i < T.size(); ++i) { if ((int)i == at) out.push_back(track); out.push_back(T.at(i)); }
  if (at >= (int)T.size()) out.push_back(track);
  tx.set({fm::Seg::key(fm::key("tracks"))}, fm::makeArr(std::move(out)));
  if (!tx.commit()) return -1;
  A->edited(true);
  A->selectTrack(at);
  return at;
}

void needSong(AppCore& app) { app.ui().notify("Open a song first", 0); }

}  // namespace

int addAudioTrackAtEnd(AppCore& app) {
  song::Song* S = anySong(app);
  if (!S) return -1;
  int n = 1;
  for (auto& t : S->tracks) n += t.kind == "audio";
  return insertTrack(app, trackShell("audio", "Audio " + std::to_string(n), "#4cc9f0"), -1, "Add an audio track", false);
}

int addInstrumentTrackAtEnd(AppCore& app, const std::string& type, const Value* inst) {
  const dev::DeviceDef* d = dev::Catalog::get().inst(type);
  if (!d || !anySong(app)) return -1;
  return insertTrack(app, fm::objWith(trackShell("inst", d->name, "#7a8bff"), fm::key("inst"), inst ? *inst : dev::newInst(*d)), -1, "Add an instrument track", false);
}

// a new track's colour: the usual one, or the next of the look's own colours (a look of another DAW)
std::string newColor(AppCore& app, const char* usual) {
  const auto& pal = app.ui().theme().palette;
  const song::Song* s = anySong(app);
  if (pal.empty() || !s) return usual;
  char b[16];
  std::snprintf(b, sizeof b, "#%06x", (unsigned)(pal[s->tracks.size() % pal.size()] & 0xffffff));
  return b;
}

int addInstrumentTrack(AppCore& app, const std::string& type, const char* label, const std::function<void(Value&)>& more) {
  const dev::DeviceDef* d = dev::Catalog::get().inst(type);
  if (!d || !anySong(app)) return -1;
  Value t = trackShell("inst", d->name, newColor(app, "#7a8bff"));
  t = fm::objWith(t, fm::key("inst"), dev::newInst(*d));
  if (more) more(t);
  return insertTrack(app, t, app.arrangement()->selTrack, label);
}

int addInstrumentTrack(AppCore& app, const std::string& type, const Value& inst) {
  return addInstrumentTrack(app, type, "Add an instrument track", [&](Value& t) { t = fm::objWith(t, fm::key("inst"), inst); });
}

bool addEffect(AppCore& app, int track, const std::string& type) {
  const dev::DeviceDef* d = dev::Catalog::get().fx(type);
  song::Song* S = songOf(app);
  if (d && d->offered && S && app.arrangement()->masterSelected() && track == app.arrangement()->selTrack) {  // the Master is the one selected
    const Value F = S->value().get("mfx");
    std::vector<Value> xs;
    for (size_t i = 0; i < F.size(); ++i) xs.push_back(F.at(i));
    xs.push_back(dev::newFx(*d, "fx" + fm::edits::newId()));
    if (!S->setTrackDevices(-1, "fx", fm::makeArr(std::move(xs)), false)) return false;
    app.arrangement()->edited(true);
    return true;
  }
  if (!d || !d->offered || !S || track < 0 || track >= (int)S->tracks.size()) return false;
  Value fx = dev::newFx(*d, "fx" + fm::edits::newId());
  bool ok = S->editTrack(track, "Add effect", [&](Value& t) {
    std::vector<Value> xs;
    Value F = t.get("fx");
    for (size_t i = 0; i < F.size(); ++i) xs.push_back(F.at(i));
    xs.push_back(fx);
    t = fm::objWith(t, fm::key("fx"), fm::makeArr(std::move(xs)));
    return true;
  });
  if (ok) app.arrangement()->edited(true);
  return ok;
}

const std::vector<std::string>& moreCommandIds() {
  static const std::vector<std::string> ids = {
    "transport.home", "transport.stop", "transport.loop", "view.follow", "transport.metronome", "transport.countIn", "transport.tapTempo",
    "transport.metronomeMenu",
    "view.overview", "view.mapOverview", "view.mapHide", "snap.toggle", "snap.next", "snap.menu", "tools.menu", "loop.sel", "time.loop",
    "edit.copy", "edit.cut", "edit.paste", "edit.delete", "edit.redoAlt", "clip.duplicate", "clip.split", "clip.glue",
    "clip.mute", "clip.rename", "clip.xfade", "clip.nudge", "clip.nudgeBig", "clip.nudgeFine", "clip.moveToTrack",
    "time.insert", "time.delete", "time.duplicate", "arr.insertBars", "arr.secDelete", "arr.secDup", "track.mute",
    "track.solo", "track.group", "track.ungroup", "track.newAudio", "track.newInstrument", "view.automation", "auto.lastKnob", "auto.simplify",
    "clip.quantize16", "clip.newSteps", "clip.toSteps", "clip.editSteps", "clip.toNotes", "smp.slice",
    "inst.fila.add", "inst.latt.add", "inst.mlth.add", "inst.quasar.add", "inst.rmat.add", "inst.topo.add", "inst.acen.add",
    "inst.starl.add", "inst.bfly.add", "inst.thrt.add", "fx.thrt.add", "inst.canvs.add",  // group G5
    "inst.carou.add", "inst.meldo.add", "inst.etrum.add",
    "fx.blackHole.add", "fx.fila.add", "fx.latt.add", "fx.prism.add", "fx.tide.add", "inst.acen.preview",
    "view.devices", "view.foldDevice", "view.foldDevices", "view.effectsBrowser", "view.instrumentBrowser", "view.pianoRoll", "view.keyboard", "keyboard.play", "view.chordLane",
    "chord.track", "ses.panel", "ses.back", "ses.stopAll", "ses.fromSections", "ses.capture", "project.save",
    "project.open", "project.saveAs", "project.export", "project.new", "project.exportMidi", "file.importMidi",
    "customise.save", "customise.open", "theme.saveFile", "theme.openFile", "view.settings", "help.palette",
    "help.keySheet", "view.lightMode",
  };
  return ids;
}

void installMoreCommands(AppCore& app) {
  frame::AppFrame& F = app.frame();
  frame::Registry& R = F.cmds;
  ui::Window& W = app.ui();
  ui::ArrangeScreen* A = app.arrangement();
  if (!A || !W.root()) return;
  auto st = std::make_shared<State>();
  st->later = W.root()->add<Later>();
  AppCore* ap = &app;

  auto C = [&](const char* id, const char* title, const char* group, const char* kw, std::function<void()> run,
               std::function<bool()> checked = nullptr) {
    if (R.find(id)) return;  // another part registered it (its own version wins)
    frame::CommandDef d;
    d.id = id;
    d.title = title;
    d.group = group;
    d.keywords = kw;
    d.run = std::move(run);
    d.checked = std::move(checked);
    R.add(std::move(d));
  };
  auto run = [&R](const char* id) { return [&R, id] { R.run(id); }; };
  // a song edit: needs a song, the arrangement shown
  auto S = [ap](std::function<void(ui::ArrangeScreen*, song::Song*)> f) {
    return [ap, f] {
      song::Song* s = songOf(*ap);
      if (!s) { needSong(*ap); return; }
      ap->showArrangement(true);
      f(ap->arrangement(), s);
    };
  };
  auto N = [ap](std::function<void(ui::ArrangeScreen*, song::Song*)> f) {  // the same for a new track: the song may have none
    return [ap, f] {
      song::Song* s = anySong(*ap);
      if (!s) { needSong(*ap); return; }
      ap->showArrangement(true);
      f(ap->arrangement(), s);
    };
  };
  auto setSnap = [ap](const std::string& v) { ap->frame().prefs.set("arrange.snap", Json(v)); };

  // ---- transport and view (stage 6)
  C("transport.home", "Go to start", "Transport", "home beginning rewind", [A] { A->home(); });
  C("transport.stop", "Stop", "Transport", "stop pause", [A] { A->stopPress(); });
  C("transport.loop", "Cycle (loop) on / off", "Transport", "loop cycle repeat", [A] { A->toggleLoop(); },
    [A] { bool on = false; double a, b; return A->loopNow(on, a, b) && on; });
  C("view.follow", "Follow the playhead", "View", "follow scroll page", [A] { A->setFollow(!A->follow); }, [A] { return A->follow; });
  C("transport.metronome", "Metronome", "Transport", "click metronome tick", [ap] {
      auto& p = ap->frame().prefs;
      p.set("midi.metronome", Json(!p.flag("midi.metronome")));
      ap->ui().notify(p.flag("midi.metronome") ? "Metronome on" : "Metronome off", 0);
    }, [ap] { return ap->frame().prefs.flag("midi.metronome"); });
  // task NGP6: count-in (Settings › Record and MIDI: midi.countIn, midi.countBars): the clicks before a play from stopped
  C("transport.countIn", "Count-in on / off", "Transport", "count in pre-roll preroll", [ap] {
      auto& p = ap->frame().prefs;
      p.set("midi.countIn", Json(!p.flag("midi.countIn")));
      ap->ui().notify(p.flag("midi.countIn") ? "Count-in on" : "Count-in off", 0);
    }, [ap] { return ap->frame().prefs.flag("midi.countIn"); });
  A->countIn = [ap]() -> double {
    auto& p = ap->frame().prefs;
    ui::ArrangeScreen* a = ap->arrangement();
    if (!p.flag("midi.countIn") || !a || !a->song()) return 0;
    if (p.text("midi.countWhen") == "rec" && !ap->fileServices().recording()) return 0;  // only before a recording
    const int bars = std::clamp(std::atoi(p.text("midi.countBars").c_str()), 1, 4);
    const song::SigPt& sig = a->song()->sigs.at(a->cursor());  // the bar and the tempo where it starts
    const CountIn c = countInLine(metroFrom(p), bars, sig.n, sig.d, a->song()->tempo.bpmAt(a->cursor()), p.flag("midi.clickCount"));
    if (!c.line.empty()) a->engine().send(c.line, nullptr);
    return c.ms;
  };
  // Tap tempo: the menu of the metronome and of the tempo, the key, a controller. Every tap after the first sets the tempo;
  // one notice shows it and is written anew by the next tap, so taps never pile up notices.
  auto tap = [st, ap]() -> double {  // one tap; from the second on the song takes the tempo
    ui::ArrangeScreen* a = ap->arrangement();
    if (!a || !a->song()) return 0;
    const double bpm = st->taps.tap(wall(), ap->frame().prefs.flag("midi.tapWhole"));
    if (bpm > 0) a->setBpm(bpm);
    return bpm;
  };
  C("transport.tapTempo", "Tap tempo", "Transport", "tap bpm tempo", S([tap](ui::ArrangeScreen* a, song::Song*) {
      const double bpm = tap();
      if (a->metroPop()) { a->metroTapped(bpm); return; }  // its menu is open: the pad there shows the tempo
      if (bpm <= 0) { a->window()->notify("tap", "Tap again to set the tempo", 0, {}, 2); return; }
      char b[48];
      std::snprintf(b, sizeof b, std::fabs(bpm - std::round(bpm)) < 0.05 ? "Tempo %.0f BPM" : "Tempo %.1f BPM", bpm);
      a->window()->notify("tap", b, 0, {}, 2);
    }));
  C("transport.metronomeMenu", "Metronome settings", "Transport", "click metronome count-in sound accent pattern tap", [ap] {
      if (ui::ArrangeScreen* a = ap->arrangement()) a->toggleMetroPop();
    });
  auto overviewToggle = [A] {
    A->mapPanel()->show('O', !A->mapPanel()->shows('O'));
  };
  C("view.overview", "Song overview", "View", "overview whole song zoom out automation loudness", [A] { A->toggleSongOverview(); },
    [A] { return A->songOverview()->isOpen(); });
  C("view.mapOverview", "Song picture in the Map: hide or show", "View", "overview map song", overviewToggle, [A] { return A->mapPanel()->shows('O'); });
  // task WLP: the Map is the web app's bottom panel again (song, wave, spectrum, stereo, levels)
  C("view.mapHide", "Map: hide or show", "View", "overview hide map bottom", [A] { A->toggleMap(true); }, [A] { return !A->mapShown(); });
  C("snap.toggle", "Snap on or off", "Edit", "snap grid magnet", [ap, st, setSnap] {
      std::string cur = ap->frame().prefs.text("arrange.snap");
      if (cur != "off") { st->lastSnap = cur.empty() ? "auto" : cur; setSnap("off"); } else setSnap(st->lastSnap);
    }, [ap] { return ap->frame().prefs.text("arrange.snap") != "off"; });
  C("snap.next", "Snap: next step", "Edit", "snap grid finer coarser", [ap, setSnap] {
      std::string cur = ap->frame().prefs.text("arrange.snap");
      const auto& L = ui::snapChoices();
      size_t i = 0;
      for (size_t k = 0; k < L.size(); ++k) if (cur == L[k].id) i = k;
      const ui::SnapChoice& n = L[(i + 1) % L.size()];
      setSnap(n.id);
      ap->ui().notify(std::string("Snap: ") + n.menu, 0);
    });
  C("snap.menu", "Snap and grid menu", "Edit", "snap grid menu", [ap, A] { ap->showArrangement(true); A->snapMenu({200, 60}); });
  C("tools.menu", "Mouse tools: left and right button", "Edit", "tool pointer scissors pencil glue eraser mute fade marquee drag", [ap, A] {
      std::vector<ui::MenuItem> items;
      A->toolItems(items, false);
      items.push_back({"-"});
      A->toolItems(items, true);
      ui::openMenu(ap->ui(), std::move(items), {200, 60});
    });
  auto loopSel = S([](ui::ArrangeScreen* a, song::Song* s) {
    double lo = 1e300, hi = -1e300;
    if (!a->timeRange(lo, hi))
    for (auto& id : a->selected()) {
      int t, c;
      if (!s->findClip(id, t, c)) continue;
      lo = std::min(lo, s->tracks[t].clips[c].start);
      hi = std::max(hi, s->tracks[t].clips[c].start + s->tracks[t].clips[c].len);
    }
    if (hi <= lo) { a->window()->notify("Select clips to loop", 0); return; }
    s->setLoop(true, lo, hi);
    a->edited(false);
    a->hRestoreLoop();
  });
  C("loop.sel", "Loop the selected clips", "Transport", "loop selection clips", loopSel);
  C("time.loop", "Loop the selected range or clips", "Transport", "loop range", loopSel);

  // ---- editing (stage 7)
  C("edit.copy", "Copy", "Edit", "copy clipboard", [A] { A->copySelection(false); });
  C("edit.cut", "Cut", "Edit", "cut clipboard", [A] { A->copySelection(true); });
  C("edit.paste", "Paste", "Edit", "paste clipboard", [A] { A->paste(); });
  C("edit.delete", "Delete selection", "Edit", "delete remove", [A] { A->deletePress(); });
  C("edit.redoAlt", "Redo (second key)", "Edit", "redo", run("edit.redo"));
  C("clip.duplicate", "Duplicate clip", "Edit", "duplicate copy clip", [A] { A->duplicateSelection(); });
  C("clip.split", "Split clip at the playhead", "Edit", "split cut clip playhead", [A] { A->splitAtPlayhead(); });
  C("clip.glue", "Join the selected clips and fill the gaps", "Edit", "glue join merge consolidate fill gaps silence empty space one clip", [A] { A->glueSelection(); });
  C("clip.stash", "Stash the selected clips", "Edit", "stash park keep out of the song clip browser shelf", [ap] {
    const std::vector<std::string> sel = ap->arrangement()->selected();
    if (sel.empty()) { ap->ui().notify("Select a clip to stash", 0); return; }
    if (const int n = ap->stashClips(sel, false)) ap->ui().notify(n == 1 ? "The clip is in the Browser's Stash" : std::to_string(n) + " clips are in the Browser's Stash", 1);
  });
  C("clip.mute", "Mute / unmute the selected clip", "Edit", "mute clip", S([](ui::ArrangeScreen* a, song::Song* s) {
      if (s->muteClips(a->selected())) a->edited(true);
    }));
  C("clip.rename", "Rename the selected clip", "Edit", "rename name clip", S([](ui::ArrangeScreen* a, song::Song* s) {
      if (ui::renameSelection(a, true)) return;  // several: one window for all of them
      auto sel = a->selected();
      int t, c;
      if (sel.empty() || !s->findClip(sel[0], t, c)) { a->window()->notify("Select a clip to rename", 0); return; }
      std::string id = sel[0];
      auto box = std::make_unique<AskBox>();
      AskBox* b = box.get();
      b->add<ui::Label>("Rename clip", 3, ui::Label::Ink, 600);
      auto* f = b->add<ui::TextField>(s->tracks[t].clips[c].name, "Clip name", 270);
      f->onEnter = [a, b, id](const std::string& v) {
        song::Song* s = a->song();
        ui::Window* w = a->window();
        if (s && s->editClip(id, "Rename clip", [&](Value& c) { c = fm::objWith(c, fm::key("name"), Value::str(v)); return true; })) a->edited(false);
        if (w) w->closeLayer(b);
      };
      ui::Window* w = a->window();
      w->openLayer(std::move(box), {260, 120}, false, true);
      w->focus(f);
    }));
  C("clip.note", "Note on the selected clip", "Edit", "note comment remark reminder memo text sticky", S([](ui::ArrangeScreen* a, song::Song* s) {
      auto sel = a->selected();
      int t, c;
      if (sel.empty() || !s->findClip(sel[0], t, c)) { a->window()->notify("Select a clip first, then write its note", 0); return; }
      const SkRect h = a->headers()->winRect();
      a->noteMarks->edit(false, sel[0], {h.right() + 16, h.top() + 40});
    }));
  C("clip.xfade", "Crossfade selected clips", "Edit", "crossfade fade overlap", S([](ui::ArrangeScreen* a, song::Song* s) {
      std::map<int, std::vector<const song::Clip*>> by;
      for (auto& id : a->selected()) { int t, c; if (s->findClip(id, t, c) && !s->tracks[t].clips[c].midi) by[t].push_back(&s->tracks[t].clips[c]); }
      struct F { std::string id; double fi, fo; };
      std::vector<F> todo;
      for (auto& [t, cs] : by) {
        std::sort(cs.begin(), cs.end(), [](auto* x, auto* y) { return x->start < y->start; });
        for (size_t i = 0; i + 1 < cs.size(); ++i) {
          const double o = cs[i]->start + cs[i]->len - cs[i + 1]->start;
          if (o <= 0.01) continue;
          todo.push_back({cs[i]->id, cs[i]->fi, o});
          todo.push_back({cs[i + 1]->id, o, cs[i + 1]->fo});
        }
      }
      if (todo.empty()) { a->window()->notify("Crossfade: select audio clips that overlap on a track", 0); return; }
      std::map<std::string, F> m;  // a clip in the middle of three gets both fades
      for (auto& f : todo) {
        auto it = m.find(f.id);
        if (it == m.end()) m[f.id] = f;
        else { it->second.fi = std::max(it->second.fi, f.fi == it->second.fi ? 0.0 : f.fi); it->second.fo = std::max(it->second.fo, f.fo); }
      }
      bool first = true;
      for (auto& [id, f] : m) {
        int t, c;
        if (!s->findClip(id, t, c)) continue;
        const song::Clip& k = s->tracks[t].clips[c];
        if (!first) s->amendNext();
        s->setFades(id, std::max(k.fi, f.fi), std::max(k.fo, f.fo), false);
        first = false;
      }
      a->edited(true);
    }));
  auto nudge = [S](double mul, double fixed, int dt) {
    return S([mul, fixed, dt](ui::ArrangeScreen* a, song::Song* s) {
      auto sel = a->selected();
      if (sel.empty()) { a->window()->notify("Select clips to move", 0); return; }
      const double st = fixed > 0 ? fixed : std::max(a->snapStep(), 0.25) * mul;
      std::vector<song::Song::ClipMove> m;
      for (auto& id : sel) {
        int t, c;
        if (!s->findClip(id, t, c)) continue;
        int to = t + dt;
        while (dt && to >= 0 && to < (int)s->tracks.size() && (s->tracks[to].hidden || s->tracks[to].bus)) to += dt;
        if (to < 0 || to >= (int)s->tracks.size()) to = t;
        m.push_back({id, s->tracks[t].clips[c].start + (dt ? 0 : st), to});
      }
      if (s->moveClips(m, false, false)) a->edited(true);
    });
  };
  C("clip.nudge", "Move selected clips later by a step (the step follows the zoom)", "Edit", "nudge move right", nudge(1, 0, 0));
  C("clip.nudgeBig", "Move clips later by a bigger step (4 times)", "Edit", "nudge move", nudge(4, 0, 0));
  C("clip.nudgeFine", "Move clips later by the finest step (1/64 note)", "Edit", "nudge fine", nudge(1, 1.0 / 16, 0));
  C("clip.moveToTrack", "Move selected clips to the track below", "Edit", "move track down", nudge(1, 0, 1));
  auto timeEdit = [S](int op) {
    return S([op](ui::ArrangeScreen* a, song::Song* s) {
      double lo, hi;
      if (!a->timeRange(lo, hi)) {
        if (!s->loopOn || s->loopB <= s->loopA) { a->window()->notify("Draw a range (right-drag with Ctrl) or set the loop first", 0); return; }
        lo = s->loopA;
        hi = s->loopB;
      }
      if (s->editTime(op, lo, hi)) a->edited(true);
    });
  };
  // with a range: at once, as long as the range. Without one the window asks how much (as in Live)
  C("time.insert", "Insert silence (as long as the time range, else it asks how much)", "Edit", "insert time silence empty gap range", S([](ui::ArrangeScreen* a, song::Song* s) {
      double lo, hi;
      if (!a->timeRange(lo, hi)) { a->askSilence(); return; }
      if (s->editTime(0, lo, hi)) a->edited(true);
    }));
  C("time.delete", "Delete time (the range, closing the gap)", "Edit", "delete time range", timeEdit(1));
  C("time.duplicate", "Duplicate time (the range, on every track)", "Edit", "duplicate time range", timeEdit(2));
  C("arr.insertBars", "Insert an empty bar at the playhead", "Edit", "insert bars", S([](ui::ArrangeScreen* a, song::Song* s) {
      const double at = s->sigs.nearestBar(a->cursor());
      if (s->editTime(0, at, at + s->sigs.at(at).barLen())) a->edited(true);
    }));
  auto section = [](song::Song* s, double beat) -> const song::Section* {
    for (auto& x : s->sections) if (beat >= x.start && beat < x.start + x.len) return &x;
    return nullptr;
  };
  C("arr.secDelete", "Delete the section at the playhead and close the gap", "Edit", "section delete", S([section](ui::ArrangeScreen* a, song::Song* s) {
      const song::Section* x = section(s, a->cursor());
      if (!x) { a->window()->notify("No section at the playhead", 0); return; }
      if (s->editTime(1, x->start, x->start + x->len)) a->edited(true);
    }));
  C("arr.secDup", "Duplicate the section at the playhead", "Edit", "section duplicate", S([section](ui::ArrangeScreen* a, song::Song* s) {
      const song::Section* x = section(s, a->cursor());
      if (!x) { a->window()->notify("No section at the playhead", 0); return; }
      if (s->editTime(2, x->start, x->start + x->len)) a->edited(true);
    }));
  C("track.mute", "Mute the selected track", "Edit", "mute track", S([](ui::ArrangeScreen* a, song::Song*) { a->toggleTrack(a->selTrack, "mute"); }));
  C("track.solo", "Solo the selected track", "Edit", "solo track", S([](ui::ArrangeScreen* a, song::Song*) { a->pressFlag(ui::ArrangeScreen::Flag::Solo, selTracks(a)); }));
  C("track.soloOther", "Solo the selected track: add it, or only it", "Edit", "solo together several more exclusive opposite", S([](ui::ArrangeScreen* a, song::Song*) { a->pressFlag(ui::ArrangeScreen::Flag::Solo, selTracks(a), true); }));
  C("track.soloOnly", "Solo only the selected tracks, and back", "Edit", "solo exclusive alone only this track", S([](ui::ArrangeScreen* a, song::Song*) { a->soloOnly(selTracks(a)); }));
  C("track.clearSolos", "Clear every solo", "Edit", "solo off unsolo all tracks", S([](ui::ArrangeScreen* a, song::Song*) { a->clearSolos(); }));
  C("track.group", "Group the selected tracks", "Edit", "group folder bus", S([ap](ui::ArrangeScreen* a, song::Song* s) {
      std::vector<int> ts = selTracks(a);
      if (ts.empty()) return;
      std::string gid;
      if (!s->groupTracks(ts, &gid)) return;
      a->setTrackSel({});
      a->edited(true);
      const int gi = s->trackIndex(gid);
      a->selectTrack(gi);
      ap->ui().notify(std::to_string(ts.size()) + " track" + (ts.size() == 1 ? "" : "s") + " grouped into " + (gi >= 0 ? s->tracks[gi].name : "a group"), 1);
    }));
  C("track.ungroup", "Ungroup", "Edit", "ungroup folder", S([](ui::ArrangeScreen* a, song::Song* s) {
      int t = a->selTrack;
      if (t < 0 || t >= (int)s->tracks.size()) return;
      if (!s->tracks[t].group) t = s->trackIndex(s->tracks[t].grp);
      if (t < 0) { a->window()->notify("The selected track is not in a group", 0); return; }
      const std::string gid = s->tracks[t].id, up = s->tracks[t].grp;
      fm::Tx tx = s->store().begin("Ungroup");
      Value T = tx.root().get("tracks");
      std::vector<Value> out;
      for (size_t i = 0; i < T.size(); ++i) {
        Value x = T.at(i);
        if ((int)i == t) continue;
        if (x.get("grp").isStr() && std::string(x.get("grp").str()) == gid)
          x = up.empty() ? fm::objWithout(x, fm::key("grp")) : fm::objWith(x, fm::key("grp"), Value::str(up));
        out.push_back(x);
      }
      tx.set({fm::Seg::key(fm::key("tracks"))}, fm::makeArr(std::move(out)));
      if (tx.commit()) a->edited(true);
    }));
  C("track.lookColors", "Colour the tracks with the theme's colours", "Edit", "recolour palette look theme", S([ap](ui::ArrangeScreen* a, song::Song* s) {
      std::vector<SkColor> pal = ap->ui().theme().palette;
      if (pal.empty()) pal = {0xff4c8dff, 0xff3ecf8e, 0xfff5c84c, 0xffff6b6b, 0xffff9a3c, 0xffb583ff, 0xff4cc9f0, 0xffff7ac8};
      fm::Tx tx = s->store().begin("Colour the tracks");
      Value T = tx.root().get("tracks");
      std::vector<Value> out;
      for (size_t i = 0; i < T.size(); ++i) {
        char b[16];
        std::snprintf(b, sizeof b, "#%06x", (unsigned)(pal[i % pal.size()] & 0xffffff));
        out.push_back(fm::objWith(T.at(i), fm::key("color"), Value::str(b)));
      }
      tx.set({fm::Seg::key(fm::key("tracks"))}, fm::makeArr(std::move(out)));
      if (tx.commit()) a->edited(true);
    }));
  C("track.newAudio", "New audio track", "Insert", "new audio track", N([ap](ui::ArrangeScreen* a, song::Song* s) {
      insertTrack(*ap, trackShell("audio", "Audio " + std::to_string(s->tracks.size() + 1), newColor(*ap, "#4cc9f0")), a->selTrack, "Add an audio track");
    }));
  C("track.newInstrument", "New instrument track", "Insert", "new instrument midi track", N([ap](ui::ArrangeScreen*, song::Song*) {
      // the browser asks first (Ilja, 22 Dec 2026): the track comes with the chosen instrument, closing it adds nothing
      dev::DevicesDock* D = ap->devicesDock();
      if (D->choosing()) return;
      const bool shown = !D->hidden(), folded = D->folded();
      ap->browserRoom();
      D->chooseInstrument([ap](const dev::DeviceDef& d, const Value& inst) { if (addInstrumentTrack(*ap, d.type, inst) >= 0) ap->showDevices(true); },
                          [ap, D, shown, folded] { if (D->browserStandsAside()) return; if (!shown) ap->showDevices(false); else D->setFolded(folded); });
    }));
  // task NGP6: fewer dots on the selected track's automation lines (one undo step); the shape stays within 1 %
  C("auto.simplify", "Simplify automation (fewer dots) on the selected track", "Edit", "automation dots thin reduce simplify", S([](ui::ArrangeScreen* a, song::Song* s) {
      const int t = a->selTrack;
      if (t < 0 || t >= (int)s->tracks.size()) return;
      const std::string pre = "t:" + s->tracks[t].id + ":";
      std::vector<std::pair<std::string, std::vector<song::Pt>>> todo;
      size_t before = 0, after = 0;
      for (auto& [id, P] : s->pauto) {
        if (id.rfind(pre, 0) != 0 || P.size() < 3) continue;
        std::vector<song::Pt> q = song::fewerPts(P, 0.01);
        if (q.size() >= P.size()) continue;
        before += P.size();
        after += q.size();
        todo.push_back({id, std::move(q)});
      }
      if (todo.empty()) { a->window()->notify("Nothing to simplify on this track", 0); return; }
      std::sort(todo.begin(), todo.end(), [](auto& x, auto& y) { return x.first < y.first; });
      for (size_t i = 0; i < todo.size(); ++i) {
        if (i) s->amendNext();
        s->setPoints(t, "p:" + todo[i].first, "", todo[i].second, false, "Simplify automation");
      }
      a->autoChanged();
      a->window()->notify("Simplified " + std::to_string(todo.size()) + " line" + (todo.size() == 1 ? "" : "s") + ": " + std::to_string(before) + " dots to " + std::to_string(after), 1);
    }));
  // the lane of the knob touched last, whatever it sits on (a dial, a fader, a send)
  if (!R.find("auto.lastKnob")) {
    frame::CommandDef d;
    d.id = "auto.lastKnob";
    d.title = "Show the automation of the last knob touched";
    d.group = "View";
    d.keywords = "automation lane last touched knob dial parameter";
    d.key = Key::A;
    d.mods = kShift;
    d.run = S([](ui::ArrangeScreen* a, song::Song*) {
      if (!a->showLastKnob()) a->window()->notify("Move a knob first, then this opens its automation lane", 0);
    });
    R.add(std::move(d));
  }
  C("view.automation", "Show automation lanes", "View", "automation lanes volume pan", S([](ui::ArrangeScreen* a, song::Song* s) {
      int t = a->selTrack;
      if (t < 0 || t >= (int)s->tracks.size()) return;
      bool shown = false;
      for (auto& l : s->tracks[t].lanes) if (l.key == "vol") shown = true;
      if (s->showLane(t, "vol", !shown)) a->edited(false);
    }));
  C("track.splitPan", "Split stereo pan on or off", "Edit", "pan stereo split left right channel place width", S([](ui::ArrangeScreen* a, song::Song* s) {
      const int t = a->selTrack;
      if (t >= 0 && t < (int)s->tracks.size()) a->splitPan(t, !s->tracks[(size_t)t].split);
    }));
  C("clip.quantize16", "Quantize the selected clip (1/16)", "Edit", "quantize sixteenth grid", S([](ui::ArrangeScreen* a, song::Song* s) {
      int n = 0;
      for (auto& id : a->selected()) {
        int t, c;
        if (!s->findClip(id, t, c) || !s->tracks[t].clips[c].midi) continue;
        auto ns = s->clipNotes(id);
        for (auto& x : ns) {
          const double q = std::round(x.s * 4) / 4;
          x.qo += q - x.s;
          x.s = q;
        }
        if (s->setClipNotes(id, ns, false, "Quantize 1/16")) ++n;
      }
      if (n) a->edited(true);
      else a->window()->notify("Select a MIDI clip to quantize", 0);
    }));
  // step clips through the piano roll's own menu entries (one place for the logic)
  auto prItem = [S](bool track, const std::string& label) {
    return S([track, label](ui::ArrangeScreen* a, song::Song* s) {
      std::vector<ui::MenuItem> items;
      ui::PianoRoll* pr = a->pianoRoll();
      if (!pr) return;
      if (track) pr->trackMenuMore(a->selTrack, items);
      else {
        auto sel = a->selected();
        if (sel.empty()) { a->window()->notify("Select a clip first", 0); return; }
        pr->clipMenuMore(sel[0], items);
      }
      for (auto& m : items)
        if (m.label == label && m.run && !m.disabled) { m.run(); return; }
      (void)s;
      a->window()->notify("\"" + label + "\" does not apply here", 0);
    });
  };
  C("clip.newSteps", "New step sequencer clip", "Insert", "steps sequencer drum pattern", prItem(true, "Add step sequencer clip here"));
  C("clip.toSteps", "Make step sequencer clip", "Edit", "steps sequencer", prItem(false, "Make step sequencer clip"));
  C("clip.toNotes", "Make normal MIDI clip", "Edit", "steps normal notes", prItem(false, "Make a normal clip (keep the notes)"));
  C("clip.editSteps", "Edit steps of the selected clip", "Edit", "steps edit", S([](ui::ArrangeScreen* a, song::Song*) {
      for (auto& id : a->selected()) if (a->openPianoRoll(id)) return;
      a->window()->notify("Select a step clip", 0);
    }));
  C("smp.slice", "Slice the selected audio clip…", "Edit", "slice audio clip", run("clip.device"));

  // ---- devices (stage 9)
  auto instAdd = [ap](const char* type) {
    return [ap, type] {
      if (!songOf(*ap)) { needSong(*ap); return; }
      if (addInstrumentTrack(*ap, type) >= 0) ap->showDevices(true);
      else ap->ui().notify(std::string("Unknown instrument ") + type, 2);
    };
  };
  C("inst.fila.add", "Add a Filament track (the physical instrument)", "Insert", "filament physical", instAdd("fila"));
  C("inst.latt.add", "Add a Lattice track (the physical instrument)", "Insert", "lattice physical", instAdd("latt"));
  C("inst.mlth.add", "Add a Monolith track (the physical instrument)", "Insert", "monolith physical", instAdd("mlth"));
  C("inst.quasar.add", "Add a Quasar track (the black hole instrument)", "Insert", "quasar black hole", instAdd("quasar"));
  C("inst.rmat.add", "Add a Resonant Matter track (the physical instrument)", "Insert", "resonant matter physical", instAdd("rmat"));
  C("inst.topo.add", "Add a Topograph track (the physical instrument)", "Insert", "topograph physical", instAdd("topo"));
  C("inst.acen.add", "Add a Proxima Centauri track (the alien spaceship synth)", "Insert", "proxima centauri alien spaceship", instAdd("acen"));
  // group G5, the creative instruments
  C("inst.starl.add", "Add a Starlings track (a flock of tones)", "Insert", "starlings flock birds murmuration", instAdd("starl"));
  C("inst.bfly.add", "Add a Butterfly track (a synth that runs on chaos)", "Insert", "butterfly chaos lorenz attractor pendulum", instAdd("bfly"));
  C("inst.meldo.add", "Add a Rosetta track (two sounds in one note that melt into each other)", "Insert", "rosetta two-part synth melt morph meld nahual two sounds halves", instAdd("meldo"));
  C("inst.etrum.add", "Add an Electrum track (melts any two instruments into one)", "Insert", "electrum melt morph merge combine layer stack split two instruments container meld", instAdd("etrum"));
  C("inst.carou.add", "Add a Carousel track (a turning drum that plucks and bows a ring of strings, bells or wood)", "Insert", "carousel music box hurdy gurdy wheel pins strings bells marimba", instAdd("carou"));
  C("inst.thrt.add", "Add a Throat track (a voice built from a real throat)", "Insert", "throat voice mouth vowel formant choir talk sing", instAdd("thrt"));
  C("inst.canvs.add", "Add a Canvas track (paint the sound)", "Insert", "canvas paint draw picture photo spectral image drawing", instAdd("canvs"));
  auto fxAdd = [ap](const char* type) {
    return [ap, type] {
      if (!songOf(*ap)) { needSong(*ap); return; }
      if (addEffect(*ap, ap->arrangement()->selTrack, type)) ap->showDevices(true);
      else ap->ui().notify("Select a track first", 0);
    };
  };
  C("fx.thrt.add", "Add Throat to the selected track", "Insert", "throat talk box mouth vowel formant vocoder copy singer", fxAdd("thrt"));
  C("fx.blackHole.add", "Add Black Hole to the selected track", "Insert", "black hole reverb", fxAdd("bhole"));
  C("fx.fila.add", "Add Filament to the selected track", "Insert", "filament", fxAdd("fila"));
  C("fx.latt.add", "Add Lattice to the selected track", "Insert", "lattice", fxAdd("latt"));
  C("fx.prism.add", "Add Prism to the selected track", "Insert", "prism", fxAdd("prism"));
  C("fx.tide.add", "Add Tide to the selected track", "Insert", "tide water waves filter pan", fxAdd("tide"));
  // creative devices, group Time
  C("fx.abac.add", "Add Abacus to the selected track", "Insert", "abacus bands echo groove", fxAdd("abac"));
  C("fx.colib.add", "Add Colibri to the selected track", "Insert", "colibri hummingbird loops grains", fxAdd("colib"));
  C("fx.bsig.add", "Add Bad Signal to the selected track", "Insert", "bad signal bit crusher dither codec mp3 packet loss cd skip radio lo-fi glitch", fxAdd("bsig"));
  C("fx.pcard.add", "Add Punch Card to the selected track", "Insert", "punch card beat repeat reverse half speed stutter roll glitch permute", fxAdd("pcard"));
  C("fx.ceiba.add", "Add Ceiba to the selected track", "Insert", "ceiba tree ring resonator", fxAdd("ceiba"));
  C("fx.obsid.add", "Add Crystal Forest to the selected track", "Insert", "crystal obsidian glass crack shatter distortion", fxAdd("obsid"));
  C("fx.serp.add", "Add Serpent to the selected track", "Insert", "serpent snake feedback loop echo drone", fxAdd("serp"));
  C("inst.acen.preview", "Proxima Centauri: play the test note for a second", "Insert", "proxima test note", S([st](ui::ArrangeScreen* a, song::Song* s) {
      std::string id;
      for (int i = 0; i < (int)s->tracks.size() && id.empty(); ++i) {
        Value inst = s->trackValue(i).get("inst");
        if (inst.isObj() && inst.get("preset").isStr() && std::string(inst.get("preset").str()) == "acen") id = s->tracks[i].id;
      }
      if (id.empty()) { a->window()->notify("Add a Proxima Centauri track first", 0); return; }
      a->engine().note(id, true, 60, 0.8f);
      ui::ArrangeScreen* ar = a;
      st->later->after(1.0, [ar, id] { ar->engine().note(id, false, 60, 0); });
    }));
  C("view.devices", "Show / hide devices", "View", "devices dock chain", [ap] {  // folds as the Devices button does: the button stays
      dev::DevicesDock* D = ap->devicesDock();
      if (D->hidden()) ap->showDevices(true); else D->setFolded(!D->folded());
    },
    [ap] { return ap->devicesDock()->shows(); });
  C("view.foldDevice", "Fold / unfold device", "View", "fold collapse device strip picked", [ap] { ap->devicesDock()->foldPicked(); });
  C("view.foldDevices", "Fold / unfold all devices", "View", "fold collapse devices chain all", [ap] { ap->devicesDock()->foldAll(); });
  C("view.effectsBrowser", "Effects browser (selected track)", "View", "effects browser add", [ap] { ap->browserRoom(); ap->devicesDock()->openBrowser(false); });
  C("view.instrumentBrowser", "Instrument browser", "View", "instruments browser add", [ap] { ap->browserRoom(); ap->devicesDock()->openBrowser(true); });
  for (const bool inst : {false, true})  // a second time closes the Browser again
    if (const frame::CommandDef* c = ap->frame().cmds.find(inst ? "view.instrumentBrowser" : "view.effectsBrowser")) {
      frame::CommandDef d = *c;
      d.shut = [ap, inst] {
        dev::DevicesDock* D = ap->devicesDock();
        if (!D || !D->browserOpen() || D->browser()->instMode() != inst) return false;
        D->closeBrowser();
        return true;
      };
      ap->frame().cmds.add(std::move(d));
    }

  // ---- piano roll, chords (stage 10)
  C("view.pianoRoll", "Open the selected clip in the piano roll", "View", "piano roll notes editor", S([](ui::ArrangeScreen* a, song::Song*) {
      for (auto& id : a->selected()) if (a->openPianoRoll(id)) return;
      a->window()->notify("Select a MIDI clip", 0);
    }));
  if (const frame::CommandDef* c = ap->frame().cmds.find("view.pianoRoll")) {
    frame::CommandDef d = *c;
    d.shut = [ap] {  // a second time closes the editor, unless another clip is selected: then it shows that one
      ui::ArrangeScreen* a = ap->arrangement();
      ui::PianoRoll* p = a->pianoRoll();
      if (!p || !p->isOpen() || (!a->sel.empty() && !a->sel.count(p->clipId))) return false;
      p->close();
      return true;
    };
    ap->frame().cmds.add(std::move(d));
  }
  C("view.keyboard", "Keyboard piano window (show / hide)", "View", "keyboard piano window qwerty keys pads", [ap] { ap->keyPiano()->toggleWindow(); }, [ap] { return ap->keyPiano()->visible(); });
  C("keyboard.play", "Play notes with the computer keyboard (on / off)", "View", "keyboard piano qwerty keys play musical typing", [ap] { ap->keyPiano()->togglePlay(); }, [ap] { return ap->keyPiano()->active(); });
  C("view.chordLane", "Chord lane on the timeline (show / hide)", "View", "chord lane", [A] { A->pianoRoll()->showChordRow(A->chordRow->hidden()); }, [A] { return !A->chordRow->hidden(); });
  C("chord.track", "Chord track and progressions…", "View", "chord track progression", [A] { A->pianoRoll()->openChords(); });

  // ---- the clip launcher (stage 11)
  // The launcher's commands that only make sense with the Clips view are put away with it (core/live_parts.h). Back to
  // arrangement and Stop all clips stay: a Push or a grid controller can still start clips.
  if (liveParts) C("ses.panel", "Clip launcher (clip slots and scenes)…", "View", "clip launcher session scenes", S([](ui::ArrangeScreen* a, song::Song*) {
      a->setMode(a->mode() == ui::ArrangeScreen::Mode::Clips ? ui::ArrangeScreen::Mode::Arrangement : ui::ArrangeScreen::Mode::Clips);
    }));
  C("ses.back", "Clip launcher: back to arrangement", "Transport", "launcher back arrangement", S([](ui::ArrangeScreen* a, song::Song*) { a->launcher().backAll(a->beatNow()); }));
  C("ses.stopAll", "Clip launcher: stop all clips", "Transport", "launcher stop all", S([](ui::ArrangeScreen* a, song::Song*) { a->launcher().stopAll(a->beatNow()); }));
  if (liveParts) {
    C("ses.fromSections", "Clip launcher: scenes from the sections", "Edit", "launcher scenes sections", S([](ui::ArrangeScreen* a, song::Song* s) {
        int n = s->scenesFromSections();
        a->hEdited(false);
        a->window()->notify(n ? std::to_string(n) + " scenes made from the sections" : "The song has no sections", n ? 1 : 0);
      }));
    C("ses.capture", "Clip launcher: capture the selection as a scene", "Edit", "launcher capture scene", S([](ui::ArrangeScreen* a, song::Song* s) {
        // the selected clips' range on their tracks, else the section at the playhead on every track
        double lo = 1e300, hi = -1;
        std::vector<std::string> only;
        std::string name;
        for (const std::string& id : a->sel) {
          int t, c;
          if (!s->findClip(id, t, c)) continue;
          const song::Clip& k = s->tracks[t].clips[c];
          lo = std::min(lo, k.start);
          hi = std::max(hi, k.start + k.len);
          only.push_back(s->tracks[t].id);
        }
        if (only.empty()) {
          const double p = a->beatNow();
          for (const song::Section& x : s->sections) if (p >= x.start - 1e-6 && p < x.start + x.len - 1e-6) { lo = x.start; hi = x.start + x.len; name = x.name; break; }
          if (hi < 0) { a->window()->notify("Select some clips first, or put the playhead inside a section.", 0); return; }
        }
        if (name.empty()) name = "Bars " + s->sigs.bar(lo) + " to " + s->sigs.bar(hi - 1e-4);
        int n = 0;
        if (s->captureScene(lo, hi, only, name, &n).empty()) { a->window()->notify("Nothing to capture there: no clips in that range.", 0); return; }
        a->hEdited(false);
        a->window()->notify("New scene " + s->ses.scenes.back().name + " with " + std::to_string(n) + " clip" + (n == 1 ? "." : "s."), 1);
      }));
  }

  // ---- files (stage 16 names of the page)
  C("project.save", "Save project", "File", "save", [ap, &R] {
      ui::ArrangeScreen* a = ap->arrangement();
      if (!a->song()) { needSong(*ap); return; }
      if (a->song()->path.empty() || a->song()->path.size() < 4 || a->song()->path.compare(a->song()->path.size() - 4, 4, ".421") != 0) { R.run("file.saveAs"); return; }
      a->save();  // says so itself, once
    });
  C("project.open", "Open project…", "File", "open", run("file.open"));
  C("project.saveAs", "Save as…", "File", "save as", run("file.saveAs"));
  C("project.export", "Export…", "File", "export bounce mixdown", run("file.export"));
  C("project.new", "New project…", "File", "new start tempo template", [ap] { ap->openNewSong(); });
  C("project.exportMidi", "Export MIDI (selected clip, or the whole song)", "File", "midi export mid", S([ap](ui::ArrangeScreen* a, song::Song* s) {
      std::vector<std::string> ids;
      for (auto& id : a->selected()) { int t, c; if (s->findClip(id, t, c) && s->tracks[t].clips[c].midi) ids.push_back(id); }
      std::string bytes = pr::midiFile(*s, ids);
      if (bytes.empty()) { ap->ui().notify("No notes to export", 0); return; }
      std::string name = (s->name.empty() ? std::string("Song") : s->name) + ".mid";
      ap->host().saveFileDialog(name, [ap, bytes](std::string p) {
        if (p.empty()) return;
        std::ofstream f(fs::u8path(p), std::ios::binary);
        f << bytes;
        ap->ui().notify(f ? "MIDI saved: " + p : "Could not write " + p, f ? 1 : 3);
      });
    }));
  C("file.importMidi", "Import MIDI file…", "File", "midi import mid", [ap] {
      if (!songOf(*ap)) { needSong(*ap); return; }
      ap->host().openFileDialog([ap](std::vector<std::string> ps) {
        int tracks = 0, notes = 0;
        // an empty song takes the first file's tempo and time signatures; a song with clips keeps its own
        bool empty = true, timed = false;
        for (auto& t : songOf(*ap)->tracks) empty = empty && t.clips.empty();
        for (auto& p : ps) {
          pr::MidiTime time;
          std::vector<pr::MidiNote> ns = pr::readMidi(fileText(p), nullptr, &time);
          std::map<int, std::vector<pr::MidiNote>> by;
          for (auto& n : ns) by[n.track].push_back(n);
          for (auto& [k, v] : by) {
            int t = addInstrumentTrack(*ap, "keys");
            song::Song* s = songOf(*ap);
            if (t < 0 || !s) continue;
            double end = 0;
            for (auto& n : v) end = std::max(end, n.beat + n.len);
            if (empty && !timed) {  // before the first clip, so it lands on the file's own bars
              timed = true;
              if (!time.tempo.empty()) { s->amendNext(); s->setTempoMap(time.tempo, false, "Import MIDI"); }
              if (!time.sigs.empty()) { s->amendNext(); s->setSigMap(time.sigs, false, "Import MIDI"); }
            }
            const double at = empty ? 0 : s->sigs.pos(std::max(0.0, ap->arrangement()->cursor())).start;
            const song::SigMap::Pos last = s->sigs.pos(at + std::max(0.0, end - 1e-6));
            if (timed) s->amendNext();
            std::string cid = s->addMidiClip(t, at, last.start + last.len - at);
            if (cid.empty()) continue;
            std::vector<song::Song::ENote> en;
            for (auto& n : v) { song::Song::ENote e; e.s = n.beat; e.l = n.len; e.p = n.p; e.v = n.v / 127.0; en.push_back(e); }
            s->amendNext();
            s->setClipNotes(cid, en, false, "Import MIDI");
            s->editTrack(t, "Name", [&](Value& tv) { tv = fm::objWith(tv, fm::key("name"), Value::str(fs::u8path(p).stem().string() + (by.size() > 1 ? " " + std::to_string(k + 1) : ""))); return true; });
            ++tracks;
            notes += (int)v.size();
          }
        }
        ap->arrangement()->edited(true);
        ap->ui().notify(tracks ? "Imported " + std::to_string(notes) + " notes on " + std::to_string(tracks) + " track" + (tracks == 1 ? "" : "s") : "No notes in that file", tracks ? 1 : 2);
      });
    });
  // settings and looks as files: every changed setting (customise) or only the look.* ones (theme)
  auto saveSet = [ap](bool look) {
    return [ap, look] {
      auto& p = ap->frame().prefs;
      Json j = Json::object();
      j.set("fortuan", Json(look ? "theme" : "customisations"));
      Json v = Json::object();
      for (auto& id : p.changedIds()) if (!look || id.rfind("look.", 0) == 0) v.set(id, p.get(id));
      if (look && !v.find("look.theme")) v.set("look.theme", p.get("look.theme"));
      j.set("settings", v);
      std::string text = j.dump(true);
      ap->host().saveFileDialog(look ? "My look.fortuan-theme.json" : "My customisations.fortuan.json", [ap, text](std::string path) {
        if (path.empty()) return;
        std::ofstream f(fs::u8path(path), std::ios::binary);
        f << text;
        ap->ui().notify(f ? "Saved " + path : "Could not write " + path, f ? 1 : 3);
      });
    };
  };
  auto openSet = [ap](bool look) {
    return [ap, look] {
      ap->host().openFileDialog([ap, look](std::vector<std::string> ps) {
        if (ps.empty()) return;
        bool ok = false;
        Json j = Json::parse(fileText(ps[0]), &ok);
        const Json* v = ok ? j.find("settings") : nullptr;
        if (!v || v->type != Json::Obj) { ap->ui().notify("Not a Fortuan settings file", 3); return; }
        int n = 0;
        for (auto& [id, val] : v->o) if (!look || id.rfind("look.", 0) == 0) { ap->frame().prefs.set(id, val); ++n; }
        ap->frame().prefs.save();
        ap->ui().notify(std::to_string(n) + " setting" + (n == 1 ? "" : "s") + " applied", 1);
      });
    };
  };
  C("customise.save", "Save my customisations as one file", "File", "settings export backup", saveSet(false));
  C("customise.open", "Open a customisations file", "File", "settings import", openSet(false));
  C("theme.saveFile", "Save my look as a theme file", "File", "theme export look", saveSet(true));
  C("theme.openFile", "Open a theme file", "File", "theme import look", openSet(true));

  // ---- the frame's own windows under the page's ids
  C("view.settings", "Settings (open or close)", "View", "settings preferences", run("app.settings"));
  C("help.palette", "Command palette (every command, and the Assistant)", "Help", "palette commands search", run("app.palette"));
  C("help.keySheet", "Key sheet (every shortcut at a glance)", "Help", "keys shortcuts sheet", run("help.shortcuts"));
  C("view.lightMode", "Light mode on / off", "View", "light dark theme", [ap] {
      auto& p = ap->frame().prefs;
      const bool light = ap->ui().theme().light;
      if (light) { std::string back = p.text("look.darkTheme"); p.set("look.theme", Json(back.empty() ? std::string(ui::Theme::kDefault) : back)); return; }
      p.set("look.darkTheme", Json(ap->ui().theme().id));
      for (auto& id : ui::Theme::ids()) if (ui::Theme::load(id).light) { p.set("look.theme", Json(id)); return; }
      ap->ui().notify("No light theme is built in", 2);
    }, [ap] { return ap->ui().theme().light; });

  // the metronome: the engine's click (pw_click) with the song's beats; sent when switched and when the song grows
  F.prefs.define("look.darkTheme", Json(std::string()));
  F.prefs.define("midi.clickPattern", Json(std::string()));  // the accents set by hand, per time signature ("7/8=2110110")
  F.prefs.define("midi.clickAdvanced", Json(false));         // the metronome's menu stands open with its advanced part
  auto sendClick = [ap, st](bool force) {
    ui::ArrangeScreen* a = ap->arrangement();
    song::Song* s = a->song();
    const bool rec = ap->fileServices().recording();
    const bool on = ap->frame().prefs.flag("midi.metronome") && ap->frame().prefs.flag(rec ? "midi.clickRec" : "midi.clickPlay");
    if (!on) { if (force) a->engine().send("{\"cmd\":\"click\",\"on\":false}", nullptr); st->clickEnd = -1; return; }
    const double end = s ? std::ceil((std::max(s->allEnd, s->loopB) + 64) / 64) * 64 : 256;
    const Metro m = metroFrom(ap->frame().prefs);
    std::string line = clickLine(end, m.gain(), s ? &s->tempo : nullptr, s ? &s->sigs : nullptr, &m);
    const size_t key = std::hash<std::string>()(line);  // the song's length, tempo changes, time signatures and the click's own settings
    if (!force && end == st->clickEnd && key == st->clickKey) return;
    st->clickEnd = end;
    st->clickKey = key;
    a->engine().send(line, nullptr);
  };
  F.prefs.observe([sendClick, ap](const std::string& id) {
    if (id == "midi.clickVolume") {  // the level alone: no new set of clicks
      char g[64];
      std::snprintf(g, sizeof g, "{\"cmd\":\"click\",\"gain\":%.3f}", metroFrom(ap->frame().prefs).gain());
      ap->arrangement()->engine().send(g, nullptr);
    } else if (id == "midi.metronome" || (id.rfind("midi.click", 0) == 0 && id != "midi.clickAdvanced")) sendClick(true);
    if (id.rfind("midi.", 0) == 0) if (ui::ArrangeScreen* a = ap->arrangement()) a->metroSync();
  });
  // the metronome's menu (arrange/metro_pop.cpp): its numbers and switches, one click to hear, a tap
  A->metro.num = [ap](const std::string& id) { return ap->frame().prefs.number(id); };
  A->metro.setNum = [ap](const std::string& id, double v) { ap->frame().prefs.set(id, Json(v)); };
  A->metro.flag = [ap](const std::string& id) { return ap->frame().prefs.flag(id); };
  A->metro.setFlag = [ap](const std::string& id, bool v) { ap->frame().prefs.set(id, Json(v)); };
  A->metro.hear = [ap](int level) {  // while the song stands: the click as it is set now, once
    ui::ArrangeScreen* a = ap->arrangement();
    if (!a || a->playing()) return;
    const Metro m = metroFrom(ap->frame().prefs);
    const std::vector<float> x = m.click(level);
    a->engine().preview(x, {}, 48000, (float)m.gain());
  };
  A->metro.levels = [ap](int n, int d) { return metroFrom(ap->frame().prefs).levels(n, d); };
  A->metro.setLevels = [ap](int n, int d, const std::string& lv) {
    ap->frame().prefs.set("midi.clickPattern", Json(metroFrom(ap->frame().prefs).withLevels(n, d, lv)));
  };
  A->metro.taps = [st] { return st->taps.count(wall()); };
  A->metro.numDefault = [ap](const std::string& id) { const Json* d = ap->frame().prefs.defaultOf(id); return d ? d->num() : 0.0; };
  A->metro.reset = [ap] {  // how the metronome came; on or off, the count-in and the open menu stay as they are
    auto& p = ap->frame().prefs;
    for (const std::string& id : p.changedIds())
      if ((id.rfind("midi.click", 0) == 0 && id != "midi.clickAdvanced") || id == "midi.countWhen" || id == "midi.tapWhole") p.reset(id);
  };
  ap->fileServices().onRecording = [sendClick, ap] { ap->arrangement()->recordingAudio = ap->fileServices().recording(); ap->arrangement()->frameStateChanged(); sendClick(true); };
  auto prevSong = A->onSongChanged;
  A->onSongChanged = [prevSong, sendClick] { if (prevSong) prevSong(); sendClick(false); };
  if (F.prefs.flag("midi.metronome")) sendClick(true);

  R.install(W);
}

}  // namespace fn::cmds
