#include "cmds/arrange_commands.h"
#include "core/live_parts.h"

#include <cmath>

#include "arrange/range_box.h"
#include "arrange/arrange.h"
#include "arrange/rename_many.h"
#include "core/app_core.h"
#include "frame/frame.h"
#include "frame/json.h"
#include "frame/settings_decks.h"
#include "frame/settings_mouse.h"
#include "song/song.h"

namespace fn::cmds {
using frame::Json;

void installArrangeCommands(AppCore& app) {
  frame::Registry& R = app.frame().cmds;
  ui::ArrangeScreen* A = app.arrangement();
  if (!A) return;
  AppCore* ap = &app;
  auto C = [&](const char* id, const char* title, const char* group, const char* kw, std::function<void()> run, std::function<bool()> checked = nullptr) {
    if (R.find(id)) return;
    frame::CommandDef d;
    d.id = id;
    d.title = title;
    d.group = group;
    d.keywords = kw;
    d.run = std::move(run);
    d.checked = std::move(checked);
    R.add(std::move(d));
  };
  auto S = [ap](std::function<void(ui::ArrangeScreen*, song::Song*)> f) {  // a song edit: needs a song, the arrangement shown
    return [ap, f] {
      ui::ArrangeScreen* a = ap->arrangement();
      if (!a->song()) { ap->ui().notify("Open a song first", 0); return; }
      ap->showArrangement(true);
      f(a, a->song());
    };
  };
  auto& P = app.frame().prefs;
  P.define("arrange.sections", Json(false));
  A->setSectionRow(P.flag("arrange.sections"));
  // snap and the grid (arrange/snap.cpp): the choice itself is a row of Settings, the options live in its menu
  P.define("arrange.snapEdges", Json(false));
  P.define("arrange.snapRelative", Json(false));
  P.define("arrange.snapDots", Json(true));
  for (const char* id : {"arrange.snapSmartClips", "arrange.snapSmartPlaces", "arrange.snapSmartHit", "arrange.snapSmartKeep", "arrange.snapGuides"}) P.define(id, Json(true));
  P.define("arrange.gridAfter", Json("fade"));
  auto snapOptions = [ap, A] {
    auto& p = ap->frame().prefs;
    A->setSnapOptions({p.flag("arrange.snapEdges"), p.flag("arrange.snapRelative"), p.flag("arrange.snapDots"), p.flag("look.gridTicks"), p.text("arrange.gridAfter"),
                       p.flag("arrange.snapSmartClips"), p.flag("arrange.snapSmartPlaces"), p.flag("arrange.snapSmartHit"), p.flag("arrange.snapSmartKeep"), p.flag("arrange.snapGuides")});
  };
  snapOptions();
  P.observe([snapOptions](const std::string& id) { if (id.rfind("arrange.snap", 0) == 0 || id == "look.gridTicks" || id == "arrange.gridAfter") snapOptions(); });
  A->savePref = [ap](const std::string& id, const std::string& v) { ap->frame().prefs.set(id, v == "0" || v == "1" ? Json(v == "1") : Json(v)); };
  C("view.sections", "Sections and markers under the ruler (show / hide)", "View", "sections markers strip arrangement parts", [ap] {
      const bool on = !ap->arrangement()->sectionRowOn;
      ap->frame().prefs.set("arrange.sections", Json(on));
      ap->arrangement()->setSectionRow(on);
    }, [A] { return A->sectionRowOn; });
  C("arr.secAdd", "Add a section at the playhead…", "Edit", "section part verse chorus label", S([](ui::ArrangeScreen* a, song::Song*) { a->addSectionAt(a->cursor()); }));
  C("arr.secRename", "Rename the section at the playhead…", "Edit", "section name", S([](ui::ArrangeScreen* a, song::Song* s) {
      const int i = s->sectionAt(a->cursor());
      if (i < 0) a->window()->notify("No section at the playhead", 0); else a->renameSection(i);
    }));
  C("arr.secMix", "Mix of its own in the section at the playhead, as it is now", "Edit", "section mix snapshot own faders verse chorus drop volume different", S([](ui::ArrangeScreen* a, song::Song* s) {
      const int i = s->sectionAt(a->cursor());
      if (i < 0) a->window()->notify("No section at the playhead. Mark one under the ruler first", 0); else a->useMixHere(i);
    }));
  C("arr.secMixOff", "Mix of the song again in the section at the playhead", "Edit", "section mix snapshot remove off own", S([](ui::ArrangeScreen* a, song::Song* s) {
      const int i = s->sectionAt(a->cursor());
      if (i < 0 || s->sectionMix(i).empty()) a->window()->notify("The section at the playhead has no mix of its own", 0); else a->tieMix(i, "");
    }));
  C("arr.secLoop", "Loop the section at the playhead", "Transport", "section loop cycle", S([](ui::ArrangeScreen* a, song::Song* s) {
      const int i = s->sectionAt(a->cursor());
      if (i < 0) a->window()->notify("No section at the playhead", 0);
      else a->loopSection(i);
    }));
  for (int d : {1, -1})
    C(d > 0 ? "arr.secNext" : "arr.secPrev", d > 0 ? "Go to next section" : "Go to previous section", "Transport", "section part start jump locate locator", S([d](ui::ArrangeScreen* a, song::Song*) { a->goToSection(d); }));
  auto chosen = [S](std::function<void(ui::ArrangeScreen*, int)> f) {
    return S([f](ui::ArrangeScreen* a, song::Song*) {
      if (const int i = a->selectedSection(); i >= 0) f(a, i); else a->window()->notify("Click a section under the ruler first", 0);
    });
  };
  C("arr.secLoopSel", "Loop selected section", "Transport", "section loop cycle selected", chosen([](ui::ArrangeScreen* a, int i) { a->loopSection(i); }));
  C("arr.secRenameSel", "Rename selected section…", "Edit", "section name selected", chosen([](ui::ArrangeScreen* a, int i) { a->renameSection(i); }));
  C("arr.marker", "Add a marker at the playhead", "Edit", "marker flag cue locate", S([](ui::ArrangeScreen* a, song::Song*) { a->addMarkerAt(a->beatNow()); }));
  C("loop.keep", "Keep loop…", "Transport", "loop name keep save rename locator cycle place", S([](ui::ArrangeScreen* a, song::Song*) { a->nameLoop(); }));
  C("arr.places", "List of sections, markers and kept loops…", "Transport", "places list go to jump locate locators sections markers loops", S([](ui::ArrangeScreen* a, song::Song*) { a->openPlaces(); }));
  auto jump = [S](int dir) {  // the next or last section start or marker
    return S([dir](ui::ArrangeScreen* a, song::Song* s) {
      const double b = a->beatNow();
      double best = -1;
      auto look = [&](double x) {
        if (dir > 0 ? x > b + 0.05 && (best < 0 || x < best) : x < b - (a->playing() ? 1 : 0.05) && x > best) best = x;
      };
      if (dir < 0) look(0);
      for (auto& x : s->sections) { look(x.start); look(x.start + x.len); }
      for (auto& m : s->markers) look(m.b);
      if (best >= 0) a->locate(best);
    });
  };
  C("transport.nextMark", "Jump to next section or marker", "Transport", "jump marker section next", jump(1));
  C("transport.prevMark", "Jump to previous section or marker", "Transport", "jump marker section back previous", jump(-1));
  C("arr.insertSeveral", "Insert several bars at the playhead…", "Edit", "insert bars gap time", S([](ui::ArrangeScreen* a, song::Song*) { a->askInsertBars(a->cursor()); }));
  C("time.silence", "Insert silence…", "Edit", "insert silence empty time gap space bars beats seconds create all tracks", S([](ui::ArrangeScreen* a, song::Song*) { a->askSilence(); }));
  C("track.rename", "Rename the selected track", "Edit", "track name", S([](ui::ArrangeScreen* a, song::Song*) { if (!ui::renameSelection(a, false)) a->renameTrack(a->selTrack); }));
  C("track.colour", "Colour of the selected track…", "Edit", "track color colour", S([](ui::ArrangeScreen* a, song::Song* s) {
      if (a->selTrack < 0 || a->selTrack >= (int)s->tracks.size()) return;
      const SkRect w = a->headers()->winRect(), n = a->headers()->nameRect(a->selTrack);
      a->trackColor(a->selTrack, {w.left() + n.left(), w.top() + n.bottom()});
    }));
  C("tool.range", "Marquee tool (time range)", "Edit", "time range select tracks lanes", [A] { A->setTool(A->tool == ui::ArrangeScreen::Tool::Marquee ? ui::ArrangeScreen::Tool::Pointer : ui::ArrangeScreen::Tool::Marquee); },
    [A] { return A->tool == ui::ArrangeScreen::Tool::Marquee; });
  C("tool.more", "More mouse tools…", "Edit", "third tool add key hold command click middle side button settings logic", [ap] { frame::openMouseSettings(ap->frame().window(), ap->frame().prefs, [ap](const std::string& id) { ap->frame().cmds.run(id); }); });
  C("deck.page", "Macro devices…", "Edit", "stream deck loupedeck razer mirabox ajazz logitech creative console tourbox shuttle x-keys macro pad keys dials knobs settings", [ap] {
      frame::openDeckSettings(ap->frame().window(), ap->frame().prefs, [ap](const std::string& id) { ap->frame().cmds.run(id); });
    });
  auto rng = [S](std::function<void(ui::ArrangeScreen*, song::Song*)> f) {
    return S([f](ui::ArrangeScreen* a, song::Song* s) {
      double x, y;
      if (!a->timeRange(x, y)) { a->window()->notify("Draw a range first: right-drag with Ctrl held, or the Marquee tool", 0); return; }
      f(a, s);
    });
  };
  C("track.versionNew", "New empty version of the track", "Edit", "track version playlist alternative new", S([](ui::ArrangeScreen* a, song::Song*) { a->newVersion(a->selTrack, false); }));
  C("track.versionCopy", "New version of the track as a copy", "Edit", "track version playlist alternative duplicate", S([](ui::ArrangeScreen* a, song::Song*) { a->newVersion(a->selTrack, true); }));
  C("track.versionNext", "Next version of the track", "Edit", "track version switch compare", S([](ui::ArrangeScreen* a, song::Song*) { a->stepVersion(a->selTrack, 1); }));
  C("track.versionPrev", "Previous version of the track", "Edit", "track version switch compare back", S([](ui::ArrangeScreen* a, song::Song*) { a->stepVersion(a->selTrack, -1); }));
  C("track.versionRename", "Rename this version of the track…", "Edit", "track version name", S([](ui::ArrangeScreen* a, song::Song* s) {
      if (a->selTrack >= 0 && a->selTrack < (int)s->tracks.size()) a->askVersionName(a->selTrack, s->tracks[(size_t)a->selTrack].version);
    }));
  C("track.versionDelete", "Delete this version of the track", "Edit", "track version remove", S([](ui::ArrangeScreen* a, song::Song* s) {
      if (a->selTrack >= 0 && a->selTrack < (int)s->tracks.size()) a->deleteVersion(a->selTrack, s->tracks[(size_t)a->selTrack].version);
    }));
  C("range.mute", "Mute or unmute inside the range", "Edit", "time range mute", rng([](ui::ArrangeScreen* a, song::Song*) { a->rangeMute(); }));
  C("range.split", "Split clips at the range's edges", "Edit", "time range cut", rng([](ui::ArrangeScreen* a, song::Song*) { a->rangeSplit(); }));
  C("range.addNext", "Another range after this one", "Edit", "time range several second add", rng([](ui::ArrangeScreen* a, song::Song*) { a->rangeNext(); }));
  C("range.stretchHalf", "Stretch the range to half its length", "Edit", "time range stretch shorter faster", rng([](ui::ArrangeScreen* a, song::Song*) { a->rangeStretch(0.5); }));
  C("range.stretchTwice", "Stretch the range to twice its length", "Edit", "time range stretch longer slower", rng([](ui::ArrangeScreen* a, song::Song*) { a->rangeStretch(2); }));
  C("range.transform", "Transform the marquee or the selected clips: handles on / off", "Edit", "marquee time range transform free stretch slant bend tilt handles photoshop", S([](ui::ArrangeScreen* a, song::Song*) {
    if (!a->box()->transform()) a->window()->notify("Draw a marquee first, or select clips", 0);
  }), [A] { return A->box()->on(); });
  C("range.again", "Marquee: copy it and change it again", "Edit", "marquee transform again step repeat duplicate echo", rng([](ui::ArrangeScreen* a, song::Song*) { a->box()->again(); }));
  C("range.backwards", "Marquee backwards", "Edit", "marquee transform reverse flip horizontal", rng([](ui::ArrangeScreen* a, song::Song*) { a->box()->turnTime(); }));
  C("range.upsideDown", "Marquee upside down", "Edit", "marquee transform invert flip vertical mirror", rng([](ui::ArrangeScreen* a, song::Song*) { a->box()->turnOver(); }));
  C("range.play", "Marquee: play only what is in it", "Transport", "marquee time range play audition selection", [A] { A->playRange(); }, [A] { return A->playsRange(); });
  C("range.stretch", "Stretch the range…", "Edit", "time range stretch percent length", rng([](ui::ArrangeScreen* a, song::Song*) { a->askRangeStretch(); }));
  C("take.next", "Next take (the lane below)", "Edit", "takes comp lane step range", S([](ui::ArrangeScreen* a, song::Song*) { a->stepTake(1); }));
  C("take.prev", "Previous take (the lane above)", "Edit", "takes comp lane step range", S([](ui::ArrangeScreen* a, song::Song*) { a->stepTake(-1); }));
  if (liveParts) C("ses.layOut", "Lay out all scenes as a song (8 bars each)", "Edit", "scenes arrangement launcher song structure", S([](ui::ArrangeScreen* a, song::Song*) { a->layOutScenes(8); }));
}

}  // namespace fn::cmds
