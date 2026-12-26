// Fortuan Native (task EASE): keys, the palette's finders and docs/commands.md. See ease.h.
#include <algorithm>
#include <cmath>
#include <map>

#include "ai/ai.h"
#include "core/live_parts.h"
#include "arrange/range_box.h"
#include "arrange/arrange.h"
#include "arrange/frame_bars.h"
#include "cmds/more_commands.h"
#include "core/app_core.h"
#include "devices/catalog.h"
#include "devices/dock.h"
#include "ease/ease.h"
#include "ease/holds.h"
#include "ease/key_sets.h"
#include "frame/settings.h"
#include "mixer/mixer.h"
#include "pianoroll/piano_roll.h"
#include "samples/install.h"

namespace fn::ease {
using frame::CommandDef;
using frame::Found;
using frame::Registry;

namespace {

// the keys of a fresh install: those of Ableton Live, and of Bitwig Studio where Live has none or the two agree (Ilja,
// 24 Dec 2026; the list with where each key comes from is docs/native-ui/shortcuts.md). One line per command: nothing else
// in the app may add a shortcut of its own. A key Fortuan had before stays as a second key where Live and Bitwig leave it free.
// where: "" = everywhere, "arrange" = while the arrangement has the keyboard, "notes" = in the note editor
struct KeyLine { const char* id; Key key; uint32_t mods; const char* where; };
#if defined(__APPLE__)
constexpr Key kDel = Key::Backspace;  // the Mac's "delete" key (the forward-delete key does the same)
constexpr uint32_t kFollowMods = kAlt | kShift;        // Follow: Option+Shift+F on the Mac, Ctrl+Shift+F elsewhere (Live)
constexpr Key kFullKey = Key::F;                       // Full screen: Ctrl+Cmd+F on the Mac, F11 elsewhere (Live)
constexpr uint32_t kFullMods = kCtrl | kCmd;
#else
constexpr Key kDel = Key::Delete;
constexpr uint32_t kFollowMods = kPrimary | kShift;
constexpr Key kFullKey = Key::F11;
constexpr uint32_t kFullMods = 0;
#endif
constexpr uint32_t P = kPrimary, PS = kPrimary | kShift, PA = kPrimary | kAlt;
const KeyLine kKeys[] = {
    // transport
    {"transport.play", Key::Space, 0, ""},
    {"transport.continue", Key::Space, kShift, ""},
    {"range.play", Key::Space, kAlt, ""},
    {"transport.home", Key::Home, 0, ""},
    {"transport.record", Key::F9, 0, ""},
    {"ses.back", Key::F10, 0, ""},
    {"transport.metronome", Key::O, 0, ""},
    {"transport.loop", Key::L, 0, ""},
    {"live.on", Key::L, kShift, ""},  // Live; while it is on 1 to 9 play the parts (AppCore::key)
    {"set.next", Key::N, kShift, ""},
    {"arr.secNext", Key::Period, kAlt, ""}, {"arr.secPrev", Key::Comma, kAlt, ""},
    {"arr.secLoopSel", Key::L, kAlt, "arrange"}, {"arr.secRenameSel", Key::Enter, 0, "arrange"},
    {"loop.selection", Key::L, P, ""},
    {"loop.select", Key::L, PS, ""},
    {"transport.capture", Key::C, PS, ""},
    {"ctl.learn", Key::M, P, ""},
    {"keyboard.play", Key::M, 0, ""},
    {"ref.flip", Key::X, kShift, ""},
    // project
    {"project.new", Key::N, PA, ""},
    {"project.save", Key::S, P, ""},
    {"project.close", Key::W, P, ""},
    {"file.export", Key::R, PS, ""},
    {"project.exportMidi", Key::E, PS, ""},
    {"project.timeMachine", Key::H, PS, ""},
    // windows and view
    {"view.mixer", Key::M, PA, ""},
    {"view.browser", Key::B, PA, ""},
    {"view.overview", Key::O, PA, ""},
    {"browser.search", Key::F, P, ""},
    {"view.follow", Key::F, kFollowMods, ""},
    {"view.fullScreen", kFullKey, kFullMods, ""},
    {"edit.again", Key::R, kAlt, ""},
    // the screens (ease/screens.cpp): bring one back, keep what is shown now
    {"view.screen1", Key::Num1, kAlt, ""}, {"view.screen2", Key::Num2, kAlt, ""}, {"view.screen3", Key::Num3, kAlt, ""},
    {"view.screen4", Key::Num4, kAlt, ""}, {"view.screen5", Key::Num5, kAlt, ""}, {"view.screen6", Key::Num6, kAlt, ""},
    {"view.screen7", Key::Num7, kAlt, ""}, {"view.screen8", Key::Num8, kAlt, ""}, {"view.screen9", Key::Num9, kAlt, ""},
    {"view.screenKeep1", Key::Num1, kAlt | kShift, ""}, {"view.screenKeep2", Key::Num2, kAlt | kShift, ""}, {"view.screenKeep3", Key::Num3, kAlt | kShift, ""},
    {"view.screenKeep4", Key::Num4, kAlt | kShift, ""}, {"view.screenKeep5", Key::Num5, kAlt | kShift, ""}, {"view.screenKeep6", Key::Num6, kAlt | kShift, ""},
    {"view.screenKeep7", Key::Num7, kAlt | kShift, ""}, {"view.screenKeep8", Key::Num8, kAlt | kShift, ""}, {"view.screenKeep9", Key::Num9, kAlt | kShift, ""},
    {"view.nextArea", Key::F6, 0, ""},
    {"view.prevArea", Key::F6, kShift, ""},
    {"help.shortcuts", Key::Slash, P, ""},
    {"help.keySheet", Key::Slash, kShift, ""},
    {"help.tutorial", Key::F1, 0, ""},
    // edit
    {"edit.undo", Key::Z, P, ""},
    {"edit.redo", Key::Z, PS, ""},
    {"edit.redoAlt", Key::Y, P, ""},
    {"edit.rename", Key::R, P, ""},
    {"clip.split", Key::E, P, ""},
    // tracks
    {"track.newAudio", Key::T, P, ""},
    {"track.newInstrument", Key::T, PS, ""},
    {"track.newReturn", Key::T, PA, ""},
    {"track.group", Key::G, P, ""},
    {"track.ungroup", Key::G, PS, ""},
    {"track.freeze", Key::F, PA | kShift, ""},
    {"track.solo", Key::S, 0, ""},
    {"rec.arm", Key::C, 0, ""},
    {"auto.mode", Key::A, 0, ""},
    // the grid
    {"grid.narrow", Key::Num1, P, ""},
    {"grid.widen", Key::Num2, P, ""},
    {"grid.triplet", Key::Num3, P, ""},
    {"snap.toggle", Key::Num4, P, ""},
    {"grid.adaptive", Key::Num5, P, ""},
    // the arrangement
    {"edit.copy", Key::C, P, "arrange"},
    {"edit.cut", Key::X, P, "arrange"},
    {"edit.paste", Key::V, P, "arrange"},
    {"edit.selectAll", Key::A, P, "arrange"},
    {"edit.delete", kDel, 0, "arrange"},
    {"edit.deactivate", Key::Num0, 0, "arrange"},
    {"clip.duplicate", Key::D, P, "arrange"},
    {"clip.glue", Key::J, P, "arrange"},
    {"clip.tie", Key::G, kShift, "arrange"},
    {"clip.crop", Key::J, PS, "arrange"},
    {"edit.bounce", Key::B, P, "arrange"},
    {"edit.pasteAudio", Key::V, PA, "arrange"},
    {"clip.fade", Key::F, PA, "arrange"},
    {"clip.fadesOff", Key::Backspace, PA, "arrange"},
    {"clip.reverse", Key::R, 0, "arrange"},
    {"clip.quantize16", Key::U, P, "arrange"},
    {"clip.newMidi", Key::M, PS, "arrange"},
    {"time.insert", Key::I, P, "arrange"},
    {"time.delete", kDel, PS, "arrange"},
    {"time.duplicate", Key::D, PS, "arrange"},
    {"time.cut", Key::X, PS, "arrange"},
    {"time.paste", Key::V, PS, "arrange"},
    {"track.fold", Key::U, 0, "arrange"},
    {"track.foldAll", Key::U, kAlt, "arrange"},
    {"track.selPrev", Key::Up, 0, "arrange"},
    {"track.selNext", Key::Down, 0, "arrange"},
    {"take.prev", Key::Up, kPrimary, "arrange"},  // the take lane above or below, as in Live
    {"take.next", Key::Down, kPrimary, "arrange"},
    {"clip.trackUp", Key::Up, kAlt, "arrange"},
    {"clip.trackDown", Key::Down, kAlt, "arrange"},
    {"nav.hitPrev", Key::Left, kAlt, "arrange"},
    {"nav.hitNext", Key::Right, kAlt, "arrange"},
    {"nav.hitPrevSel", Key::Left, kAlt | kShift, "arrange"},
    {"nav.hitNextSel", Key::Right, kAlt | kShift, "arrange"},
    {"view.zoomSel", Key::Z, 0, "arrange"},
    {"view.zoomBack", Key::X, 0, "arrange"},
    {"view.fitWidth", Key::W, 0, "arrange"},
    {"view.fitHeight", Key::H, 0, "arrange"},
    {"view.zoomTimeIn", Key::Plus, 0, "arrange"},
    {"view.zoomTimeOut", Key::Minus, 0, "arrange"},
    {"track.taller", Key::Plus, kAlt, "arrange"},
    {"track.lower", Key::Minus, kAlt, "arrange"},
    {"tool.pointer", Key::Num1, 0, "arrange"},
    {"tool.range", Key::Num2, 0, "arrange"},
    {"range.again", Key::D, kAlt, "arrange"},
    {"tool.pencil", Key::B, 0, "arrange"},
    {"tool.eraser", Key::Num4, 0, "arrange"},
    {"tool.scissors", Key::Num5, 0, "arrange"},
    {"tool.fade", Key::F, 0, "arrange"},
    {"tool.listen", Key::Y, 0, "arrange"},  // the note editor's Listen key
    {"tools.menu", Key::T, 0, "arrange"},
    {"wz.tool", Key::W, kShift, "arrange"},
    {"view.noteEditor", Key::E, 0, "arrange"},
    {"view.clips", Key::Tab, 0, "arrange"},
    {"view.devices", Key::Tab, kShift, "arrange"},
    // the note editor
    {"note.quantize", Key::U, P, "notes"},
    {"note.quantizeWindow", Key::U, PS, "notes"},
    {"note.mute", Key::Num0, 0, "notes"},
    {"note.drawMode", Key::B, 0, "notes"},
    {"note.fold", Key::F, 0, "notes"},
    {"note.fitWidth", Key::W, 0, "notes"},
    {"note.fitHeight", Key::H, 0, "notes"},
    {"note.zoomSel", Key::Z, 0, "notes"},
    {"note.zoomBack", Key::X, 0, "notes"},
    {"note.invert", Key::A, PS, "notes"},
    {"note.selPrev", Key::Left, kAlt, "notes"},
    {"note.selNext", Key::Right, kAlt, "notes"},
    {"note.selUp", Key::Up, kAlt, "notes"},
    {"note.selDown", Key::Down, kAlt, "notes"},
    {"note.velUp", Key::Up, P, "notes"},
    {"note.velDown", Key::Down, P, "notes"},
    {"note.typeVelocity", Key::V, PA, "notes"},
    {"note.tool1", Key::Num1, 0, "notes"},  // Select (Bitwig: 1 pointer, 3 pen, 4 eraser, 5 knife)
    {"note.tool3", Key::Num2, 0, "notes"},  // Paint
    {"note.tool2", Key::Num3, 0, "notes"},  // Draw
    {"note.tool5", Key::Num4, 0, "notes"},  // Erase
    {"note.tool6", Key::Num5, 0, "notes"},  // Slice
    {"note.tool4", Key::Num6, 0, "notes"},  // Velocity
    {"note.tool7", Key::Num7, 0, "notes"},  // Mute
    {"note.tool8", Key::Num8, 0, "notes"},  // Hand
    {"note.tool9", Key::Num9, 0, "notes"},  // Zoom
    {"note.tool10", Key::Y, 0, "notes"},  // Listen
    {"note.tool11", Key::G, 0, "notes"},     // Slide (glide): new in this app; 9 is Zoom
};

// more keys of the same commands: Bitwig's key where Live's is the first, and the keys Fortuan had before this table
const KeyLine kSecond[] = {
    {"transport.record", Key::R, kShift, ""},
    {"clip.split", Key::S, kShift, ""},
    {"track.newAudio", Key::A, PS, ""},
    {"track.newInstrument", Key::I, PS, ""},
    {"view.mixer", Key::M, kShift, ""},
    {"view.overview", Key::O, kShift, ""},
    {"view.browser", Key::Num5, PA, ""},
    {"view.devices", Key::F12, 0, ""}, {"view.devices", Key::Num4, PA, ""}, {"view.devices", Key::D, 0, ""}, {"view.devices", Key::D, kShift, ""},
    {"view.devices", Key::Tab, kShift, "notes"},
    {"view.noteEditor", Key::Num3, PA, ""}, {"view.noteEditor", Key::P, 0, "arrange"}, {"view.noteEditor", Key::E, 0, "notes"},
    {"app.palette", Key::Enter, P, ""},
    {"grid.narrow", Key::Comma, 0, ""}, {"grid.widen", Key::Period, 0, ""}, {"grid.adaptive", Key::Slash, 0, ""},
    {"clip.quantize16", Key::Q, 0, "arrange"},
    {"time.insert", Key::P, PS, "arrange"},
    {"time.delete", Key::Backspace, kShift, "arrange"},
    {"tool.pencil", Key::Num3, 0, "arrange"},
#if !defined(__APPLE__)
    {"nav.hitPrev", Key::Left, P, "arrange"}, {"nav.hitNext", Key::Right, P, "arrange"},  // Live on Windows: Ctrl + arrows
    {"nav.hitPrevSel", Key::Left, PS, "arrange"}, {"nav.hitNextSel", Key::Right, PS, "arrange"},
#endif
    {"note.quantize", Key::Q, 0, "notes"},
    {"note.quantizeWindow", Key::Q, kAlt, "notes"}, {"note.quantizeWindow", Key::Q, kShift, "notes"},
    {"note.tool2", Key::P, 0, "notes"}, {"note.tool5", Key::D, 0, "notes"}, {"note.tool6", Key::C, 0, "notes"}, {"note.tool7", Key::T, 0, "notes"},
};

// commands that had a key before this table and have none now (their key went to the command Live or Bitwig gives it to)
const char* const kNoKey[] = {"transport.stop", "loop.sel", "view.themeNext", "view.lightMode", "view.arrangement", "view.live",
                              "view.hud", "arr.placeAudio", "note.duplicate"};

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
  C("tool.scissors", "Scissors tool on / off", "Edit", "cut tool pointer", [ap, A] { A->setTool(A->tool == T::Scissors && !keySetOn(*ap) ? T::Pointer : T::Scissors); },
    [A] { return A->tool == T::Scissors; });
  C("view.arrangement", "Arrangement", "View", "timeline tracks", [ap, A] { ap->showArrangement(true); A->setMode(M::Arrangement); },
    [A] { return A->mode() == M::Arrangement; });
  if (liveParts) {  // put away with their views (core/live_parts.h): Tab is free until then
    C("view.clips", "Clips view on / off", "View", "launcher scenes slots", [ap, A] {
        ap->showArrangement(true);
        A->setMode(A->mode() == M::Clips ? M::Arrangement : M::Clips);
      }, [A] { return A->mode() == M::Clips; });
    C("view.live", "Live view on / off", "View", "page pads loop", [ap, A] {
        ap->showArrangement(true);
        A->setMode(A->mode() == M::Live ? M::Arrangement : M::Live);
      }, [A] { return A->mode() == M::Live; });
  }
  C("view.map", "Map on / off", "View", "bottom panel stereo spectrum wave levels overview", [A] { A->toggleMap(true); },
    [A] { return A->mapPanel() && !A->mapPanel()->hidden(); });
  C("view.nextArea", "Next area: tracks, note editor, Mixer, devices, transport", "View", "jump focus keyboard", [ap] { ap->ui().nextArea(false); });
  C("view.prevArea", "Previous area", "View", "jump focus keyboard back", [ap] { ap->ui().nextArea(true); });
  auto flip = [ap](const char* id) { return [ap, id] { auto& p = ap->frame().prefs; p.set(id, frame::Json(!p.flag(id))); }; };
  C("auto.back", "Back to automation (every lane that is off plays again)", "Edit", "override knob lanes on resume", [A] { A->backToAutomation(); });
  C("view.focus", "Focus on / off", "View", "distraction calm only arrangement transport map hide", flip("comfort.focus"), [ap] { return ap->frame().prefs.flag("comfort.focus"); });
  C("view.night", "Night on / off", "View", "dark warm brightness blue light eyes", flip("comfort.night"), [ap] { return ap->frame().prefs.flag("comfort.night"); });
  auto browsing = [ap] { return ap->devicesDock()->browserShows(); };
  C("view.browser", "Browser on / off", "View", "instruments effects presets samples favourites tags drawer", [A] { if (A->onSamples) A->onSamples(); }, browsing);
  C("view.samples", "Samples on / off", "View", "sample browser drawer loops", [ap] { ap->showBrowserTab(dev::BrowserDrawer::Samples); },
    [ap, browsing] { return browsing() && ap->devicesDock()->browser()->samplesMode(); });
  C("view.stash", "Stash on / off", "View", "stash clips kept out of the song parked browser shelf", [ap] { ap->showBrowserTab(dev::BrowserDrawer::Stash); },
    [ap, browsing] { return browsing() && ap->devicesDock()->browser()->tab() == dev::BrowserDrawer::Stash; });
  C("view.presets", "All presets on / off", "View", "preset browser search sounds", [ap] { ap->showBrowserTab(dev::BrowserDrawer::Presets); },
    [ap, browsing] { return browsing() && ap->devicesDock()->browser()->tab() == dev::BrowserDrawer::Presets; });
  C("view.library", "Your library on / off", "View", "user library saved device chains presets tracks browser", [ap] { ap->showBrowserTab(dev::BrowserDrawer::Library); },
    [ap, browsing] { return browsing() && ap->devicesDock()->browser()->tab() == dev::BrowserDrawer::Library; });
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
  installDawCommands(app);
  installSetCommands(app);
  installAgain(app);
  installScreens(app);
  installHolds(app);
  for (const char* id : kNoKey) R.setKey(id, Key::Unknown, 0);
  for (const KeyLine& k : kKeys) R.setKey(k.id, k.key, k.mods, k.where);
  R.second.clear();
  for (const KeyLine& k : kSecond) R.second.push_back({k.id, k.key, k.mods, k.where});

  installKeySets(app);  // the shortcuts of another DAW, when they are chosen

  // the key of New audio track (Cmd+T) means Transform while a marquee is drawn or clips are selected (with another DAW's keys: a marquee only), wherever the keyboard is but in the note
  // editor. Its second key (Cmd+Shift+A) and the menu entry always make a track
  R.keyMeans = [ap](const CommandDef& c) {
    return c.id == "track.newAudio" && !noteEditorHasKeys(*ap) && !ap->arrangement()->hidden() && (keySetOn(*ap) ? ap->arrangement()->box()->toggle() : ap->arrangement()->box()->transform());
  };

  // the arrangement and the note editor ask the registry for the keys of their area
  auto area = [ap, &R](const char* where) {
    return [ap, &R, where](const KeyEvent& e) {
      if (!keySetOn(*ap)) {
        const CommandDef* c = R.hit(where, e);
        return c && R.runKey(c->id);
      }
      // the shortcuts of another DAW: they come before the keys the views have of their own (Cmd+D in the note editor),
      // also the ones that work everywhere; and while the note editor has the keyboard no key reaches the clips behind it
      if (noteEditorHasKeys(*ap) && std::string(where) == "arrange") return R.press("", e);
      return R.press(where, e) || R.press("", e);
    };
  };
  A->areaKey = area("arrange");
  A->pianoRoll()->areaKey = area("notes");
  // the devices picked in the chain take Group, Copy, Delete ... while the keyboard is with them
  R.taken = [ap](const std::string& id) { return ap->devicesDock() && ap->devicesDock()->runCommand(id); };
  if (dev::DevicesDock* D = ap->devicesDock()) D->areaKey = [D, &R](const KeyEvent& e) {
    const CommandDef* c = R.hit("arrange", e);
    if (!c || !D->takesCommand(c->id)) c = R.hit("", e);
    return c && D->takesCommand(c->id) && R.run(c->id);
  };
  A->keyTaken = [&R](const KeyEvent& e) { return R.keyed("arrange", e.key, e.mods) || R.keyed("", e.key, e.mods); };

  // the hint line, the keys in tooltips, the areas of the window
  ui::Window& W = app.ui();
  R.covered = [A](Key k, uint32_t mods) { return !mods && A->holdOn(k); };
  W.keyOf = [&R](const std::string& id) { return R.keyText(id); };
  W.menuKey = [ap, &R](const std::string& spec) {
    const size_t bar = spec.find('|');
    const std::string key = R.keyText(spec.substr(0, bar));
    // the key a view has of its own: with the shortcuts of another DAW it may be another command's
    return !key.empty() || bar == std::string::npos || keySetOn(*ap) ? key : spec.substr(bar + 1);
  };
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
