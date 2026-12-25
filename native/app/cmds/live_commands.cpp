#include "cmds/live_commands.h"

#include <cmath>

#include "arrange/arrange.h"
#include "arrange/live_stage.h"
#include "core/app_core.h"
#include "core/parts_live.h"
#include "core/set_list.h"
#include "files/files.h"
#include "frame/frame.h"
#include "song/live_play.h"
#include "song/song.h"

namespace fn::cmds {

void installLiveCommands(AppCore& app) {
  if (!partsLive) return;
  frame::Registry& R = app.frame().cmds;
  AppCore* ap = &app;
  using A = ui::ArrangeScreen;
  using L = song::LivePlay;
  auto C = [&](const std::string& id, const std::string& title, const char* kw, std::function<void(A*, song::Song*, L&)> run, std::function<bool(song::Song*, L&)> checked = nullptr) {
    frame::CommandDef d;
    d.id = id;
    d.title = title;
    d.group = "Live";
    d.keywords = std::string("live part ") + kw;
    d.run = [ap, run] {
      A* a = ap->arrangement();
      if (!a->song()) { ap->ui().notify("Open a song first", 0); return; }
      run(a, a->song(), a->livePlay());
    };
    if (checked) d.checked = [ap, checked] { A* a = ap->arrangement(); return a->song() && checked(a->song(), a->livePlay()); };
    R.add(std::move(d));
  };
  // the part a rule or a copy is about: the one Live plays, else the one at the playhead
  auto here = [](A* a, song::Song* s, L& l) { return l.on() ? s->partById(l.part()) : s->sectionAt(a->cursor()); };
  auto none = [ap] { ap->ui().notify("No part at the playhead. Mark one under the ruler first", 0); };

  C("live.on", "Live: the part you are in goes round until you choose another", "on off loop perform stage", [](A* a, song::Song*, L& l) { l.setOn(!l.on(), a->beatNow()); },
    [](song::Song*, L& l) { return l.on(); });
  for (int n = 1; n <= 9; ++n)
    C("live.part." + std::to_string(n), "Live: play part " + std::to_string(n), "launch switch", [n, ap](A* a, song::Song* s, L& l) {
      const std::vector<int> o = s->partOrder();
      if (n > (int)o.size()) { ap->ui().notify("The song has " + std::to_string(o.size()) + (o.size() == 1 ? " part" : " parts"), 0); return; }
      s->nameParts();
      l.launch(s->sections[(size_t)o[(size_t)n - 1]].id, a->beatNow());
    });
  C("live.stage", "Live: Stage window, large part buttons, countdown, macros and pad", "perform show", [](A* a, song::Song*, L&) { ui::toggleStage(a); });
  C("live.fill", "Live: the Fill on or off, off by itself at the next part", "effect throw macro hold", [ap](A* a, song::Song* s, L& l) {
      if (!l.on()) ap->ui().notify("Switch Live on first", 0);
      else if (s->liveFill().empty()) ap->ui().notify("Put knobs on the Fill first, in the Stage window", 0);
      else a->setFill(!a->fillOn());
    });
  C("live.next", "Live: the next part", "launch forward", [none](A* a, song::Song*, L& l) { if (!l.step(1, a->beatNow())) none(); });
  C("live.prev", "Live: the part before", "launch back", [none](A* a, song::Song*, L& l) { if (!l.step(-1, a->beatNow())) none(); });
  C("live.cancel", "Live: stay in this part", "waiting cancel", [](A*, song::Song*, L& l) { l.cancel(); });
  C("live.hold", "Live: hold the selected track in its part", "track keep", [ap](A* a, song::Song* s, L& l) {
      if (!l.on()) { ap->ui().notify("Switch Live on first", 0); return; }
      if (a->selTrack < 0 || a->selTrack >= (int)s->tracks.size()) return;
      const std::string id = s->tracks[(size_t)a->selTrack].id;
      l.hold(id, !l.held(id));
    });
  C("live.release", "Live: let go of every held track", "hold", [](A*, song::Song*, L& l) { l.releaseAll(); });
  for (auto& [w, t] : {std::pair<const char*, const char*>{"bar", "on the next bar"}, {"beat", "on the next beat"}, {"end", "at the end of the part"}, {"now", "at once"}})
    C(std::string("live.when.") + w, std::string("Live: a part takes over ") + t, "switch quantise", [w = std::string(w)](A*, song::Song*, L& l) { l.setWhen(w); },
      [w = std::string(w)](song::Song*, L& l) { return l.when() == w; });
  for (int bars : {4, 8, 16})
    C("live.new." + std::to_string(bars), "Live: new empty part of " + std::to_string(bars) + " bars beside the song", "add", [bars](A* a, song::Song* s, L&) {
      int n = 1;
      auto taken = [&] { for (const song::Section& x : s->sections) if (x.name == "New " + std::to_string(n)) return true; return false; };
      while (taken()) ++n;
      if (s->addSidePart("New " + std::to_string(n), bars * s->sigs.pos(s->allEnd).len) >= 0) a->edited(false);
    });
  C("live.copy", "Live: copy this part beside the song", "duplicate variation", [here, none](A* a, song::Song* s, L& l) {
      const int i = here(a, s, l);
      if (i < 0) return none();
      if (s->copyBeside(i) >= 0) a->edited(true);
    });
  for (int n : {0, 1, 2, 4})
    C("live.times." + std::to_string(n), n ? "Live: this part plays " + std::to_string(n) + (n == 1 ? " time" : " times") + ", then the next" : std::string("Live: this part goes round until you choose another"),
      "rule follow repeat", [n, here, none](A* a, song::Song* s, L& l) {
        const int i = here(a, s, l);
        if (i < 0) return none();
        if (s->setPartRule(i, n, n && s->sections[(size_t)i].thenStop)) a->edited(false);
      });
  // the set list (core/set_list.h): these work without a song on screen, too
  auto S = [&](const char* id, const char* title, const char* kw, std::function<void(SetList&)> run) {
    frame::CommandDef d;
    d.id = id;
    d.title = title;
    d.group = "Live";
    d.keywords = std::string("set list setlist show gig concert songs ") + kw;
    d.run = [ap, run] { run(ap->setList()); };
    R.add(std::move(d));
  };
  S("set.list", "Live: the set list, several songs in a row for a show", "window open", [ap](SetList&) { openSetList(*ap); });
  S("set.next", "Live: the next song of the set", "forward", [](SetList& s) { s.step(1); });
  S("set.prev", "Live: the song before in the set", "back", [](SetList& s) { s.step(-1); });
  S("set.addSong", "Live: add this song to the set list", "put", [](SetList& s) { s.addShown(); });
  C("live.thenStop", "Live: stop after this part instead of the next one", "rule end", [here, none](A* a, song::Song* s, L& l) {
      const int i = here(a, s, l);
      if (i < 0) return none();
      const song::Section& x = s->sections[(size_t)i];
      if (s->setPartRule(i, std::max(1, x.times), !x.thenStop)) a->edited(false);
    });
  // the part's own mix (docs/native-ui/live-part-mix.md)
  C("live.mix.store", "Live: store the mix in this part", "snapshot levels pans sends mutes scene recall", [here, none](A* a, song::Song* s, L& l) {
      const int i = here(a, s, l);
      if (i < 0) return none();
      s->nameParts();
      a->storePartMix(i);
    });
  C("live.mix.choose", "Live: choose the knobs this part holds", "snapshot scene map own mix", [here, none](A* a, song::Song* s, L& l) {
      const int i = here(a, s, l);
      if (i < 0) return none();
      s->nameParts();
      a->mapPartHand(i, A::kMixKey);
    }, [ap](song::Song*, L&) { return ap->arrangement()->mapping() == A::kMixKey; });
  // recording (files/live_rec.h)
  auto rec = [ap] { return ap->fileServices().live(); };
  C("live.record", "Live: record what you play as a new song", "take capture parts performance arrangement", [rec](A*, song::Song*, L&) { rec()->toggleTake(); }, [rec](song::Song*, L&) { return rec()->takes(); });
  C("live.layers", "Live: record layers into the part, one a round", "loop overdub looper armed take", [rec](A*, song::Song*, L&) { rec()->toggleLayers(); }, [rec](song::Song*, L&) { return rec()->layers(); });
  C("live.keep", "Live: make a song of what was just played", "capture retroactive keep take", [rec](A*, song::Song*, L&) { rec()->keep(); });
  for (auto& [w, t] : {std::pair<const char*, const char*>{"auto", "layers when a track is armed, else a new song"}, {"song", "always a new song, with what you play on the armed tracks"}, {"part", "always layers into the part"}})
    C(std::string("live.recordTo.") + w, std::string("Live: Record makes ") + t, "record setting", [ap, w = std::string(w)](A*, song::Song*, L&) { ap->frame().prefs.set("live.recordTo", frame::Json(w)); },
      [ap, w = std::string(w)](song::Song*, L&) { const std::string to = ap->frame().prefs.text("live.recordTo"); return to == w || (w == "auto" && to.empty()); });
}

}  // namespace fn::cmds
