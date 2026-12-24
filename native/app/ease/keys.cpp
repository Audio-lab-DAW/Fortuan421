// Fortuan Native (task EASE): keys, the palette's finders and docs/commands.md. See ease.h.
#include <algorithm>
#include <cmath>
#include <map>

#include "ai/ai.h"
#include "arrange/arrange.h"
#include "arrange/frame_bars.h"
#include "cmds/more_commands.h"
#include "core/app_core.h"
#include "devices/catalog.h"
#include "devices/dock.h"
#include "ease/ease.h"
#include "frame/settings.h"
#include "mixer/mixer.h"
#include "pianoroll/piano_roll.h"
#include "samples/install.h"

namespace fn::ease {
using frame::CommandDef;
using frame::Found;
using frame::Registry;

namespace {

// the keys of a fresh install. A key of the old web app (commit 8264f85b, its list SCA) does here what it did there. One line per command: nothing else in the app
// may add a shortcut of its own.
// where: "" = everywhere, "arrange" = while the arrangement has the keyboard, "notes" = in the note editor
struct KeyLine { const char* id; Key key; uint32_t mods; const char* where; };
#if defined(__APPLE__)
constexpr Key kDel = Key::Backspace;  // the Mac's "delete" key (the forward-delete key does the same)
#else
constexpr Key kDel = Key::Delete;
#endif
const KeyLine kKeys[] = {
    // transport
    {"transport.play", Key::Space, 0, ""},
    {"transport.stop", Key::Space, kShift, ""},
    {"transport.home", Key::Home, 0, ""},
    {"transport.record", Key::R, kShift, ""},
    {"transport.loop", Key::L, kShift, ""},
    {"transport.metronome", Key::C, 0, ""},
    {"loop.sel", Key::U, kPrimary, ""},
    {"ref.flip", Key::X, kShift, ""},
    // project
    {"project.new", Key::N, kPrimary | kAlt, ""},
    {"project.save", Key::S, kPrimary, ""},
    {"file.export", Key::E, kPrimary, ""},
    {"project.exportMidi", Key::E, kPrimary | kShift, ""},
    {"project.timeMachine", Key::H, kPrimary | kShift, ""},
    // windows and view
    {"view.mixer", Key::M, kShift, ""},
    {"view.devices", Key::D, kShift, ""},
    {"view.overview", Key::O, kShift, ""},
    {"view.lightMode", Key::L, kPrimary | kShift, ""},
    {"view.arrangement", Key::Num3, kPrimary, ""},
    {"view.nextArea", Key::F6, 0, ""},
    {"view.prevArea", Key::F6, kShift, ""},
    {"help.shortcuts", Key::Slash, kPrimary, ""},
    {"help.keySheet", Key::Slash, kShift, ""},
    {"help.tutorial", Key::F1, 0, ""},
    // edit
    {"edit.undo", Key::Z, kPrimary, ""},
    {"edit.redo", Key::Z, kPrimary | kShift, ""},
    {"edit.redoAlt", Key::Y, kPrimary, ""},
    {"track.newAudio", Key::A, kPrimary | kShift, ""},
    {"track.newInstrument", Key::I, kPrimary | kShift, ""},
    {"track.group", Key::G, kPrimary, ""},
    {"track.ungroup", Key::G, kPrimary | kShift, ""},
    {"clip.split", Key::S, kShift, ""},
    {"tools.menu", Key::T, 0, "arrange"},
    // the arrangement
    {"edit.copy", Key::C, kPrimary, "arrange"},
    {"edit.cut", Key::X, kPrimary, "arrange"},
    {"edit.paste", Key::V, kPrimary, "arrange"},
    {"edit.selectAll", Key::A, kPrimary, "arrange"},
    {"edit.delete", kDel, 0, "arrange"},
    {"clip.duplicate", Key::D, kPrimary, "arrange"},
    {"clip.glue", Key::J, kPrimary, "arrange"},
    {"wz.tool", Key::W, 0, "arrange"},
    {"view.noteEditor", Key::P, 0, "arrange"},
    {"view.clips", Key::Tab, 0, "arrange"},
    {"view.live", Key::Tab, kShift, "arrange"},
    // the note editor
    {"note.quantize", Key::Q, 0, "notes"},
    {"note.quantizeWindow", Key::Q, kShift, "notes"},
    {"note.duplicate", Key::B, kPrimary, "notes"},
    {"note.mute", Key::M, 0, "notes"},
    {"note.tool1", Key::E, 0, "notes"},  // Select
    {"note.tool2", Key::P, 0, "notes"},  // Draw
    {"note.tool3", Key::B, 0, "notes"},  // Paint
    {"note.tool4", Key::Num4, 0, "notes"},  // Velocity: new in this app
    {"note.tool5", Key::D, 0, "notes"},  // Erase
    {"note.tool6", Key::C, 0, "notes"},  // Slice
    {"note.tool7", Key::T, 0, "notes"},  // Mute
    {"note.tool8", Key::H, 0, "notes"},  // Hand
    {"note.tool9", Key::Z, 0, "notes"},  // Zoom
    {"note.tool10", Key::Y, 0, "notes"},  // Listen
    {"note.tool11", Key::Num9, 0, "notes"},  // Slide: new in this app
};

// more keys of the same commands: the ones Fortuan Native added
const KeyLine kSecond[] = {
    {"view.mixer", Key::X, 0, ""},
    {"transport.record", Key::R, 0, ""},
    {"transport.loop", Key::L, 0, ""},
    {"edit.bounce", Key::B, kPrimary, "arrange"},
    {"edit.pasteAudio", Key::V, kPrimary | kShift, "arrange"},
    {"note.tool1", Key::Num1, 0, "notes"}, {"note.tool2", Key::Num2, 0, "notes"}, {"note.tool3", Key::Num3, 0, "notes"},
    {"note.tool5", Key::Num5, 0, "notes"}, {"note.tool6", Key::Num6, 0, "notes"}, {"note.tool7", Key::Num7, 0, "notes"},
    {"note.tool8", Key::Num8, 0, "notes"},
};

int scoreOf(const std::string& q, const std::string& title) {
  const int s = frame::fuzzyScore(q, title);
  return s < 100 ? -1 : s * 3 - 30;  // only the words as typed (not scattered letters); a command with the same words first
}

std::string lower(std::string s) {
  for (char& c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}

ui::View* findView(ui::View* v, const std::string& what) {
  if (v->describe() == what) return v;
  for (auto& k : v->children()) if (ui::View* f = findView(k.get(), what)) return f;
  return nullptr;
}

// the arrangement scrolled so that beat and track are in view
void show(AppCore& app, double beat, int track) {
  ui::ArrangeScreen* A = app.arrangement();
  app.showArrangement(true);
  A->setMode(ui::ArrangeScreen::Mode::Arrangement);
  ui::ArrView& v = A->view();
  const double w = A->timelineWidth() / v.ppb;
  if (beat >= 0 && (beat < v.x0 || beat > v.x0 + w * 0.8)) v.x0 = std::max(0.0, beat - w * 0.15);
  if (track >= 0) {
    const float h = A->timeline()->frame().height(), top = A->rowTop(track), bot = top + A->rowHeight(track);
    if (top < v.y0 || bot > v.y0 + h) v.y0 = std::max(0.f, top - h * 0.3f);
  }
  A->viewChanged();
}

void installFinders(AppCore& app) {
  AppCore* ap = &app;
  Registry& R = app.frame().cmds;
  // the open song: tracks, sections, clips, the devices on its tracks
  R.finders.push_back([ap](const std::string& q, std::vector<Found>& out) {
    ui::ArrangeScreen* A = ap->arrangement();
    song::Song* s = A->song();
    if (!s) return;
    int n = 0;
    for (size_t i = 0; i < s->sections.size(); ++i) {
      const int sc = scoreOf(q, s->sections[i].name);
      if (sc < 0) continue;
      const double at = s->sections[i].start;
      out.push_back({s->sections[i].name, "Section · bar " + std::to_string((int)(at / 4) + 1), [ap, at] {
        show(*ap, at, -1);
        ap->arrangement()->locate(at);
      }, sc + 2});
    }
    for (int t = 0; t < (int)s->tracks.size(); ++t) {
      const song::Track& tr = s->tracks[t];
      const std::string tid = tr.id;
      auto trackNow = [ap, tid] {  // by id: the song may have changed since the list was made
        song::Song* S = ap->arrangement()->song();
        if (S) for (int i = 0; i < (int)S->tracks.size(); ++i) if (S->tracks[i].id == tid) return i;
        return -1;
      };
      if (int sc = scoreOf(q, tr.name); sc >= 0)
        out.push_back({tr.name, tr.group ? "Group" : "Track", [ap, trackNow] {
          const int i = trackNow();
          if (i < 0) return;
          ap->arrangement()->selectTrack(i);
          show(*ap, -1, i);
        }, sc + 3});
      for (auto& f : tr.fx) {
        const dev::DeviceDef* d = dev::Catalog::get().fx(f.type);
        if (!d) continue;
        if (int sc = scoreOf(q, d->name); sc >= 0)
          out.push_back({d->name, "Device · " + tr.name, [ap, trackNow] {
            const int i = trackNow();
            if (i < 0) return;
            ap->arrangement()->selectTrack(i);
            show(*ap, -1, i);
            ap->showDevices(true);
          }, sc + 1});
      }
      for (auto& c : tr.clips) {
        const std::string name = c.name.empty() ? tr.name : c.name;
        const int sc = scoreOf(q, name);
        if (sc < 0 || ++n > 40) continue;
        const std::string id = c.id;
        out.push_back({name, "Clip · " + tr.name + " · bar " + std::to_string((int)(c.start / 4) + 1), [ap, id] {
          ui::ArrangeScreen* A = ap->arrangement();
          int a, b;
          if (!A->song() || !A->song()->findClip(id, a, b)) return;
          A->selectTrack(a);
          A->select({id}, false);
          show(*ap, A->song()->tracks[a].clips[b].start, a);
        }, sc});
      }
    }
  });
  // devices to add
  R.finders.push_back([ap](const std::string& q, std::vector<Found>& out) {
    for (bool inst : {false, true})
      for (auto& g : dev::Catalog::get().groups(inst))
        for (const dev::DeviceDef* d : g.items) {
          const int sc = scoreOf(q, d->name);
          if (sc < 0) continue;
          const std::string type = d->type;
          out.push_back({(inst ? "New track with " : "Add ") + d->name, inst ? "Instrument" : "Effect · selected track", [ap, type, inst] {
            const bool ok = inst ? cmds::addInstrumentTrack(*ap, type) >= 0 : cmds::addEffect(*ap, ap->arrangement()->selTrack, type);
            if (ok) ap->showDevices(true);
            else ap->ui().notify(inst ? "Open a song first" : "Pick a track that takes effects first", 0);
          }, sc - 6});
        }
  });
  // the sample library: opens the Sample browser on that sound
  R.finders.push_back([ap](const std::string& q, std::vector<Found>& out) {
    smp::SamplesFeature* S = ap->samples();
    if (!S || S->lib.size() == 0) return;
    smp::Query Q;
    Q.text = q;
    Q.limit = 30;
    for (const smp::Sample& s : S->lib.search(Q)) {
      const std::string path = s.path, name = s.name;
      const int sc = std::max(scoreOf(q, name), 100);
      out.push_back({name, "Sample", [ap, path, name] {
        ui::View* l = ap->samples()->openBrowser();
        if (ui::View* v = l ? findView(l, "samples") : nullptr) {
          auto* b = static_cast<smp::SampleBrowser*>(v);
          b->setQuery(name);
          b->select(path);
        }
      }, sc - 8});
    }
  });
  // settings: opens Settings on the row
  R.finders.push_back([ap](const std::string& q, std::vector<Found>& out) {
    for (auto& [tab, row] : frame::searchSettings(q)) {
      if (row->kind == frame::SettingRow::Header || row->kind == frame::SettingRow::Action) continue;  // an action row is a command
      const std::string label = row->label, id = tab->id;
      out.push_back({label, "Setting · " + tab->title, [ap, label, id] {
        frame::AppFrame& F = ap->frame();
        frame::openSettings(ap->ui(), F.prefs, [&F](const std::string& c) { F.cmds.run(c); }, id, label);
      }, std::max(scoreOf(q, label), 90) - 10});
    }
  });
}

}  // namespace

void installKeys(AppCore& app) {
  AppCore* ap = &app;
  Registry& R = app.frame().cmds;
  ui::ArrangeScreen* A = app.arrangement();
  auto C = [&R](const char* id, const char* title, const char* group, const char* kw, std::function<void()> run,
                std::function<bool()> checked = nullptr) {
    if (R.find(id)) return;
    CommandDef d;
    d.id = id; d.title = title; d.group = group; d.keywords = kw; d.run = std::move(run); d.checked = std::move(checked);
    R.add(std::move(d));
  };
  using M = ui::ArrangeScreen::Mode;
  using T = ui::ArrangeScreen::Tool;
  C("transport.play", "Play / stop", "Transport", "start pause space", [A] { if (A->song()) A->togglePlay(); });
  C("edit.selectAll", "Select all clips", "Edit", "select everything", [A] { A->selectAll(); });
  C("tool.scissors", "Scissors tool on / off", "Edit", "cut tool pointer", [A] { A->setTool(A->tool == T::Scissors ? T::Pointer : T::Scissors); },
    [A] { return A->tool == T::Scissors; });
  C("view.arrangement", "Arrangement", "View", "timeline tracks", [ap, A] { ap->showArrangement(true); A->setMode(M::Arrangement); },
    [A] { return A->mode() == M::Arrangement; });
  C("view.clips", "Clips view on / off", "View", "launcher scenes slots", [ap, A] {
      ap->showArrangement(true);
      A->setMode(A->mode() == M::Clips ? M::Arrangement : M::Clips);
    }, [A] { return A->mode() == M::Clips; });
  C("view.live", "Live view on / off", "View", "page pads loop", [ap, A] {
      ap->showArrangement(true);
      A->setMode(A->mode() == M::Live ? M::Arrangement : M::Live);
    }, [A] { return A->mode() == M::Live; });
  C("view.map", "Map on / off", "View", "bottom panel stereo spectrum wave levels overview", [A] { A->toggleMap(); },
    [A] { return A->mapPanel() && !A->mapPanel()->hidden(); });
  C("view.nextArea", "Next area: tracks, note editor, Mixer, devices, transport", "View", "jump focus keyboard", [ap] { ap->ui().nextArea(false); });
  C("view.prevArea", "Previous area", "View", "jump focus keyboard back", [ap] { ap->ui().nextArea(true); });
  auto flip = [ap](const char* id) { return [ap, id] { auto& p = ap->frame().prefs; p.set(id, frame::Json(!p.flag(id))); }; };
  C("auto.back", "Back to automation (every lane that is off plays again)", "Edit", "override knob lanes on resume", [A] { A->backToAutomation(); });
  C("view.focus", "Focus on / off", "View", "distraction calm only arrangement transport map hide", flip("comfort.focus"), [ap] { return ap->frame().prefs.flag("comfort.focus"); });
  C("view.night", "Night on / off", "View", "dark warm brightness blue light eyes", flip("comfort.night"), [ap] { return ap->frame().prefs.flag("comfort.night"); });
  auto browsing = [ap] { return !ap->devicesDock()->hidden() && ap->devicesDock()->browserOpen(); };
  C("view.browser", "Browser on / off", "View", "instruments effects presets samples favourites tags drawer", [A] { if (A->onSamples) A->onSamples(); }, browsing);
  C("view.samples", "Samples on / off", "View", "sample browser drawer loops", [ap] { ap->showBrowserTab(dev::BrowserDrawer::Samples); },
    [ap, browsing] { return browsing() && ap->devicesDock()->browser()->samplesMode(); });
  C("view.presets", "All presets on / off", "View", "preset browser search sounds", [ap] { ap->showBrowserTab(dev::BrowserDrawer::Presets); },
    [ap, browsing] { return browsing() && ap->devicesDock()->browser()->tab() == dev::BrowserDrawer::Presets; });
  C("view.favourites", "Favourites on / off", "View", "starred star browser tags", [ap] { ap->showBrowserTab(dev::BrowserDrawer::Favourites); },
    [ap, browsing] { return browsing() && ap->devicesDock()->browser()->tab() == dev::BrowserDrawer::Favourites; });
  C("view.noteEditor", "Note editor on / off (selected clip)", "View", "piano roll notes midi", [A] {
      ui::PianoRoll* p = A->pianoRoll();
      if (p->isOpen() && (A->sel.empty() || A->sel.count(p->clipId))) { p->close(); return; }
      for (const std::string& id : A->selected()) if (A->openPianoRoll(id)) return;
      if (A->window()) A->window()->notify("Select a MIDI clip first", 0);
    }, [A] { return A->pianoRoll()->isOpen(); });
  auto N = [A](std::function<void(ui::PianoRoll*)> f) {
    return [A, f] {
      if (A->pianoRoll()->isOpen()) f(A->pianoRoll());
      else if (A->window()) A->window()->notify("Open the note editor first", 0);
    };
  };
  C("note.quantize", "Quantize the notes", "Notes", "grid timing", N([](ui::PianoRoll* p) { p->quantize(); }));
  C("note.quantizeWindow", "Quantize window…", "Notes", "grid timing swing feel", N([](ui::PianoRoll* p) { p->openQuantize(); }));
  C("note.duplicate", "Duplicate the notes", "Notes", "copy repeat", N([](ui::PianoRoll* p) { p->duplicateSel(); }));
  C("note.mute", "Mute the selected notes", "Notes", "silence", N([](ui::PianoRoll* p) { p->muteSel(); }));
  C("note.fold", "Fold: only the key's rows and the rows that hold notes", "Notes", "fold rows pitches ableton", N([](ui::PianoRoll* p) { p->setFold(!p->foldOn()); }), [A] { return A->pianoRoll()->isOpen() && A->pianoRoll()->foldOn(); });
  for (int i = 0; i < ui::PianoRoll::kTools; ++i) {
    const std::string name = ui::PianoRoll::toolName((ui::PianoRoll::Tool)i);
    C(("note.tool" + std::to_string(i + 1)).c_str(), (name + " tool").c_str(), "Notes", "tool", N([i](ui::PianoRoll* p) { p->setTool((ui::PianoRoll::Tool)i); }));
  }
  for (const KeyLine& k : kKeys) R.setKey(k.id, k.key, k.mods, k.where);
  R.setKey("view.hud", Key::Unknown, 0);  // its key and the next one's belong to Time Machine and New instrument track
  R.setKey("arr.placeAudio", Key::Unknown, 0);
  R.second.clear();
  for (const KeyLine& k : kSecond) R.second.push_back({k.id, k.key, k.mods, k.where});

  // the arrangement and the note editor ask the registry for the keys of their area
  auto area = [&R](const char* where) {
    return [&R, where](const KeyEvent& e) {
      const CommandDef* c = R.keyed(where, e.key, e.mods);
      return c && R.run(c->id);
    };
  };
  A->areaKey = area("arrange");
  A->pianoRoll()->areaKey = area("notes");

  // the hint line, the keys in tooltips, the areas of the window
  ui::Window& W = app.ui();
  W.keyOf = [&R](const std::string& id) { return R.keyText(id); };
  W.onHint = [A](const std::string& hint, uint32_t mods) { A->hintLine()->setHint(hint, mods); };
  W.areas = [ap, A] { return std::vector<ui::View*>{A, A->pianoRoll(), A->mixer(), ap->devicesDock(), ap->bottomBar()}; };

  installFinders(app);
  R.ask = [ap](const std::string& q, bool send) {
    if (!ap->ai()) return;
    ap->ai()->openAssistant(send ? "" : q);
    if (send) ap->ai()->assistant.send(q);
  };
  // the palette's last used commands come back after a restart
  std::vector<std::string> last;
  if (const frame::Json* j = app.frame().session.extra.find("recentCommands"))
    for (auto& v : j->a) last.push_back(v.s);
  if (!last.empty()) R.setRecent(last);
  R.install(app.ui());
}

std::string commandsMarkdown(const Registry& r) {
  std::string o =
      "# Commands\n\nMade from the app's command registry, do not edit by hand: `fortuan_native_ease_test --out DIR --commands docs/commands.md` "
      "writes it. The same commands run from the menus, the palette (Cmd/Ctrl+K), keys, macros, My toolbar, OSC and the assistant.\n\n"
      "Keys are those of a fresh install; own keys are set in the Workshop. A key works everywhere, or only in the area named behind it.\n";
  size_t n = 0;
  for (const std::string& g : r.groups()) {
    o += "\n## " + g + "\n\n| Command | Key | Id |\n|---|---|---|\n";
    for (auto& c : r.all()) {
      if (c.group != g) continue;
      std::string k = r.keysText(c.id);
      for (size_t i = 0; (i = k.find("Ctrl+", i)) != std::string::npos; i += 9) k.replace(i, 5, "Cmd/Ctrl+");
      if (c.where == "arrange") k += " (arrangement)";
      if (c.where == "notes") k += " (note editor)";
      std::string t = c.title;
      for (size_t i = 0; (i = t.find('|', i)) != std::string::npos; i += 2) t.insert(i, "\\");
      o += "| " + t + " | " + k + " | `" + c.id + "` |\n";
      ++n;
    }
  }
  return o + "\n" + std::to_string(n) + " commands.\n";
}

}  // namespace fn::ease
