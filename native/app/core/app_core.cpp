// Fortuan Native (task NUI stage 3/4): see app_core.h.
#include "fn_version.h"
#include "arrange/live_icons.h"
#include "core/ui/anim.h"
#include "core/ui/glass_windows.h"
#include "core/ui/notice_heard.h"
#include "arrange/settings_mark.h"
#include "arrange/warp_bar.h"
#include "arrange/loop_hand.h"
#include "core/app_core.h"
#include "core/preset_sounds.h"
#include "devices/plug_pics.h"
#include "core/templates.h"
#include "core/sound_page.h"
#include "ctl/focus_box.h"
#include "core/library.h"
#include "core/parts_live.h"
#include "core/live_setup.h"
#include "core/set_list.h"
#include "core/track_presets.h"
#include "mixer/mixer.h"
#include "spectral/view.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>

#include "bench/b1.h"
#include "ease/ease.h"
#include "ease/holds.h"
#include "ease/key_sets.h"
#include "pianoroll/piano_roll.h"
#include "plugins/pic_keeper.h"
#include "plugins/preset_keeper.h"
#include "arrange/float_glass.h"
#include "clipfx/dock.h"
#include "yoga/Yoga.h"
#include "clipfx/install.h"
#include "devices/canvas_paper.h"
#include "devices/catalog.h"
#include "devices/gauge.h"
#include "devices/preset_wheel.h"
#include "files/audio.h"
#include "clips/clips.h"
#include "cmds/arrange_commands.h"
#include "cmds/live_commands.h"
#include "cmds/more_commands.h"
#include "rest/clip_menu.h"
#include "cmds/track_menu.h"
#include "rest/analysis.h"
#include "rest/rest_util.h"
#include "rest/rest.h"
#include "lessons/lessons.h"
#include "tips/tips_window.h"
#include "workshop/workshop.h"
#include "include/core/SkCanvas.h"
#include "frame/settings_playhead.h"
#include "frame/settings_mouse.h"
#include "frame/settings_theme.h"
#include "frame/windows_more.h"  // task NGP settings
#include "frame/axolotl.h"
#include "frame/settings.h"
#include <map>
#include "midiwin/midiwin.h"
#include "rest/preset_listen.h"
#include "samples/install.h"
#include "similar/install.h"
#include "json.h"
#include "pf421.h"
#include "scene.h"

namespace fn {

namespace {
// What stands over the whole frame: the Mixer (Ilja, 24 Dec 2026: "the mixer goes over everything", only Settings stays in
// front). It is the window's last view, after the devices and the transport bar; as large as the window, it takes no
// pointer itself and hides only what the Mixer hides.
class OverFrame : public ui::View {
 public:
  OverFrame() {
    YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
    YGNodeStyleSetPosition(node(), YGEdgeLeft, 0);
    YGNodeStyleSetPosition(node(), YGEdgeTop, 0);
    YGNodeStyleSetPosition(node(), YGEdgeRight, 0);
    YGNodeStyleSetHeightPercent(node(), 100);
  }
  bool hitSelf(SkPoint) const override { return false; }
  void covers(std::vector<SkRRect>& out) const override {
    for (auto& k : children()) if (!k->hidden() && k->alpha > 0.004f) k->covers(out);
  }
  // a key the Mixer does not use goes on to the arrangement, as when the Mixer was one of its views
  ui::View* keys = nullptr;
  bool key(const KeyEvent& e) override { return keys && !keys->hidden() && keys->key(e); }
  bool keyUp(const KeyEvent& e) override { return keys && !keys->hidden() && keys->keyUp(e); }
};
// Where a glass Browser stands: over the tracks and the devices instead of beside them (Ilja, 26 Dec 2026: "it goes over it
// because it's glass"). It slides in from the left edge.
class SideOver : public ui::View {
 public:
  SideOver() {
    YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
    clips = overGlass = coversMeters = true;
    outset = 0;
    setHidden(true);
  }
  std::string describe() const override { return "browser over the song"; }
  bool hitSelf(SkPoint) const override { return false; }
  void covers(std::vector<SkRRect>& out) const override {
    for (auto& k : children()) if (!k->hidden()) k->covers(out);
  }
  void place(const SkRect& r) {
    if (r == fAt) return;
    fAt = r;
    YGNodeStyleSetPosition(node(), YGEdgeLeft, r.left());
    YGNodeStyleSetPosition(node(), YGEdgeTop, r.top());
    width(r.width()).height(r.height());
    relayout();
  }
  void come(ui::View* glass, bool right) {  // from outside the window, on its side, to its place
    fGlass = glass;
    fRight = right;
    fIn.w.jump(0); fIn.to = 0;
    fIn.aim(1, 0.17);
    move(0);
    animate();
  }
  bool tick(double t) override {
    const bool runs = fIn.step(t);
    move(t);
    return runs;
  }

 private:
  void move(double t) {
    const float v = fIn.at(t);
    scrollOff.fX = (fRight ? 1 : -1) * std::round((1 - v) * fAt.width());
    if (fGlass && ui::View::alive(fGlass)) fGlass->slides = v < 1;
    invalidate();
  }
  SkRect fAt = SkRect::MakeEmpty();
  bool fRight = false;
  ui::Glide fIn;
  ui::View* fGlass = nullptr;
};
// the undo history window (stage 14) over the open song's store (stage 2)
class SongHistory : public frame::HistoryModel {
 public:
  explicit SongHistory(ui::ArrangeScreen* a) : fA(a) {}
  std::vector<frame::HistoryEntry> undoList() const override {
    std::vector<frame::HistoryEntry> o;
    if (song::Song* s = fA->song()) { auto& u = s->history().undoSteps(); for (size_t i = u.size(); i-- > 0;) o.push_back(entry(u[i])); }
    return o;
  }
  std::vector<frame::HistoryEntry> redoList() const override {
    std::vector<frame::HistoryEntry> o;
    if (song::Song* s = fA->song()) { auto& r = s->history().redoSteps(); for (size_t i = r.size(); i-- > 0;) o.push_back(entry(r[i])); }
    return o;
  }
  // what the step touched: the track it changed (whole tracks that stayed are the same value, so this compares pointers)
  static frame::HistoryEntry entry(const fm::Step& s) {
    frame::HistoryEntry e{s.label, "", "", s.time};
    fm::Value a = s.before.get("tracks"), b = s.after.get("tracks");
    int n = 0;
    std::string name;
    for (size_t i = 0; i < b.size(); ++i) {
      if (i < a.size() && same(a.at(i), b.at(i))) continue;
      name = std::string(b.at(i).get("name").str());
      ++n;
    }
    if (a.size() != b.size() || n > 1) name = n > 1 && a.size() == b.size() ? std::to_string(n) + " tracks" : "";
    if (!name.empty() && s.label.find(name) == std::string::npos) e.name = name;
    return e;
  }
  static bool same(const fm::Value& a, const fm::Value& b) { return a.isObj() && b.isObj() && a.obj() == b.obj(); }
  void jump(int steps) override { for (int i = 0; i < std::abs(steps); ++i) fA->undoRedo(steps > 0); }

 private:
  ui::ArrangeScreen* fA;
};

// a device of songNotesFx (model/scene.h) that asks for the song's key: every source but its own scale and "any note"
bool songNotesInKey(const fm::Value& p) {
  const auto src = p.get("src").str(), type = p.get("preset").str();
  auto on = [&](const char* k) { return p.get(k).isNum() && p.get(k).num() > 0; };
  if (type == "venom" ? !on("aks") && !on("bks") : type == "wtab" && !on("ust")) return false;  // only their unison in steps of the key asks
  return src != "scale" && src != "off" && src != "semi";
}
// a Keystone that keeps the song's key: every source but its own scale and Listen (the chord lane and a MIDI track fall
// back to the song's key where nothing sounds). One from before the key reached it (no "kv": 1) stays in C major.
bool keystoneInKey(const fm::Value& f) {
  if (f.get("type").str() == "filter2" && f.get("p").get("model").str() != "ring") return false;  // only its Ring in key listens to the key
  if (fm::scene::songNotesFx(f.get("type").str())) return songNotesInKey(f.get("p"));
  const fm::Value p = f.get("p");
  // Tide: its bands on the song's notes; Tide Notes: its melody
  if (f.get("type").str() == "tide") return !p.get("src").str().empty() && p.get("src").str() != "even";
  if (f.get("type").str() == "ntide") return p.get("src").str() != "held" && p.get("src").str() != "off";
  if (f.get("type").str() != "kstone") return false;
  const auto src = p.get("src").str();
  return p.get("kv").isNum() && p.get("kv").num() == 1 && src != "scale" && src != "learn";
}
// Filament, Resonant Matter and Lattice (an effect's settings or the instrument) that ring at the song's key, or whose strings do
bool bodyInKey(std::string_view type, const fm::Value& p) {
  if (type != "fila" && type != "rmat" && type != "latt") return false;
  return p.get("kv").isNum() && p.get("kv").num() == 1 && (p.get("ksrc").str() == "Song key" || (type == "fila" && p.get("syset").str() == "Song key"));
}
// a MIDI Toolkit, Sing Synth or Keystone that follows the song's key ("Project key") is in the song
bool usesProjectKey(const song::Song& s) {
  fm::Value T = s.value().get("tracks");
  for (size_t i = 0; i < T.size(); ++i) {
    if (fm::Value I = T.at(i).get("inst"); I.get("preset").str() == "vxsyn" && (I.get("key").str().empty() || I.get("key").str() == "project")) return true;
    if (fm::Value I = T.at(i).get("inst"); fm::scene::songNotesFx(I.get("preset").str()) && songNotesInKey(I)) return true;
    if (fm::Value I = T.at(i).get("inst"); bodyInKey(I.get("preset").str(), I)) return true;
    fm::Value M = T.at(i).get("mods");  // a modulator that goes in key
    for (size_t k = 0; k < M.size(); ++k) if (M.at(k).get("type").str() == "tide" && M.at(k).get("p").get("key").isBool() && M.at(k).get("p").get("key").boolean()) return true; else if (song::modKeyed(M.at(k)) == 1) return true;
    fm::Value F = T.at(i).get("fx");
    for (size_t k = 0; k < F.size(); ++k) {
      if (const auto ty = F.at(k).get("type").str(); (ty == "mutil" || ty == "nrand" || ty == "nseq") && F.at(k).get("p").get("scale").str() == "project") return true;
      if (keystoneInKey(F.at(k)) || bodyInKey(F.at(k).get("type").str(), F.at(k).get("p"))) return true;
    }
  }
  fm::Value M = s.value().get("mfx");  // Keystone on the Master
  for (size_t k = 0; k < M.size(); ++k) if (keystoneInKey(M.at(k)) || bodyInKey(M.at(k).get("type").str(), M.at(k).get("p"))) return true;
  return false;
}
void putKey(song::Song& s, int root, const std::string& scale) {
  fm::ObjBuilder o;
  o.set(fm::key("root"), fm::Value::num(root));
  o.set(fm::key("scale"), fm::Value::str(scale));
  s.setSongKey("prKey", o.build());
}
}  // namespace

ui::Gallery (*AppCore::testScreens)(ui::Window&, int) = nullptr;

AppCore::AppCore(Host& host, int shapes, bool startup) : fHost(host), fText(host.fontMgr()), fUi(host, fText), fStartup(startup) {
  if (testScreens) fG = testScreens(fUi, shapes);  // test programs only: the app is built without the gallery
  // the window's root holds the screens: the widget gallery and (stage 6) the arrangement, one shown at a time
  auto root = std::make_unique<ui::View>();
  if (fG.root) {
    fGalleryRoot = root->addChild(std::move(fG.root));
    fGalleryRoot->grow();
  }
  fArr = root->add<ui::ArrangeScreen>(song::makeEngine());
  fArr->setHidden(true);
  fArr->engine().whenReady([this] { fHost.wakeFromThread(); });
  fArr->wakeApp = [this] { fHost.wakeFromThread(); };
  // stage 9: the devices dock under the arrangement: the selected track's instrument and effects, the browser drawer
  fDevices = root->add<dev::DevicesDock>();
  fDevices->setHidden(true);
  fDevices->fit(2);
  fDevices->write = [this](int t, const char* k, fm::Value v, bool reload) {
    song::Song* s = fArr->song();
    if (!s || !s->setTrackDevices(isMasterAt(t) ? -1 : t, k, std::move(v), false)) return;
    if (reload && usesProjectKey(*s) && !s->value().get("prKey").isObj()) putKey(*s, fArr->pianoRoll()->root, fArr->pianoRoll()->scaleKey());
    fArr->edited(reload);
  };
  fDevices->writeEffects = [this](const std::vector<std::pair<int, fm::Value>>& x, const char* label) {
    auto per = x;
    for (auto& p : per) if (isMasterAt(p.first)) p.first = -1;
    if (song::Song* s = fArr->song(); s && s->setEffects(per, label)) fArr->edited(true);
  };
  fDevices->trackAt = [this](SkPoint w, SkRect& r) {
    if (ui::MixerPanel* m = fArr->mixer(); m && !m->hidden())
      if (const ui::View* s = m->stripAt(w)) { r = s->winRect(); return m->trackUnder(w); }
    return fArr->trackUnder(w, r);
  };
  fDevices->onMoved = [this](int to, bool copy) {
    song::Song* s = fArr->song();
    if (s) fUi.notify(std::string(copy ? "Copied" : "Moved") + " to " + (isMasterAt(to) ? "Master" : s->tracks[(size_t)to].name), 1);
  };
  fDevices->writeDevices = [this](int t, fm::Value inst, fm::Value fx, const char* label) {
    song::Song* s = fArr->song();
    if (!s || t < 0 || t >= (int)s->tracks.size()) return;
    fm::Tx tx = s->store().begin(label);
    const fm::Path at{fm::Seg::key(fm::key("tracks")), fm::Seg::idx((uint32_t)t)};
    tx.set({at[0], at[1], fm::Seg::key(fm::key("inst"))}, std::move(inst));
    tx.set({at[0], at[1], fm::Seg::key(fm::key("fx"))}, std::move(fx));
    if (tx.commit()) fArr->edited(true);
  };
  fDevices->swapMode = [this](int t, const std::string& id, fm::Value v, const std::vector<dev::KnobMove>& moves, const std::string& device, const std::string& label) {
    song::Song* s = fArr->song();
    if (!s) return;
    std::vector<song::Song::KnobGoes> go;
    for (auto& m : moves) go.push_back({m.from, m.to, device, m.b->label, [m](double n) { return m.norm(n); }});
    if (s->swapDevice(isMasterAt(t) ? -1 : t, id, std::move(v), go, label.c_str())) fArr->edited(true);
  };
  fDevices->params = [this](const std::string& list) { fArr->engine().params(list); };  // stage 8: live values
  // a device's dials: Touch / Latch / override, lanes, modulators (song/knobs.h ids)
  fDevices->touch = [this](const std::string& pid, double n, int phase) {
    if (fArr->macroLinked(pid)) {  // a macro and its other knobs go along: the screen writes them all
      if (phase == 0 || phase == 2) fArr->holdKnob(pid, phase == 0);
      else fArr->turnKnob(pid, n);
      return 2;
    }
    return (int)fArr->touchKnob(pid, n, phase);
  };
  fDevices->rainNotes = [this](int t, const std::string& id) {  // over the loop when it is on, else four bars from the playhead
    song::Song* s = fArr->song();
    if (!s || t < 0) return;
    const fm::Value M = s->value().get("tracks").at((size_t)t).get("mods");
    for (size_t i = 0; i < M.size(); ++i) {
      if (M.at(i).get("id").str() != id) continue;
      const song::SigMap::Pos bar = s->sigs.pos(std::max(0.0, fArr->cursor()));
      const double a = s->loopOn ? s->loopA : bar.start, b = s->loopOn ? s->loopB : bar.start + 4 * bar.len;
      std::string why;
      if (song::wtNotes(*s, t, M.at(i), a, b, &why).empty()) fUi.notify(why, 1);
      else { fArr->edited(true); fUi.notify("The rain is a clip now", 0); }
      return;
    }
  };
  fDevices->editTrack = [this](int t, const char* label, const std::function<fm::Value(const fm::Value&, int)>& f) {
    song::Song* s = fArr->song();
    if (!s) return;
    const fm::Value T = s->value().get("tracks");
    if (s->editTrack(t, label, [&](fm::Value& v) { fm::Value w = f(T, t); if (!w.isObj()) return false; v = std::move(w); return true; })) fArr->edited(true);
  };
  fDevices->setMasterSketch = [this](fm::Value sk) { if (song::Song* s = fArr->song()) { s->setTop("msk", std::move(sk), "Choose a drawing"); fArr->edited(true); } };
  fDevices->pullKnobs = [this](const std::vector<std::string>& pids) { return fArr->pullKnobs(pids); };
  fDevices->turnMacro = [this](int t, const std::string& id, double v, double v2, int phase) { fArr->turnMacro(t, id, v, v2, phase); };
  fDevices->setMacro = [this](int t, fm::Value m, bool live) { fArr->setMacro(t, std::move(m), live); };
  fDevices->learnMacro = [this](int t, const std::string& id) { fArr->learnMacro(t, id); };
  fArr->onMacroLearn = [this](const std::string& id) { fDevices->macros()->setLearning(id); };
  fDevices->viewValue = [this](const char* k) { song::Song* s = fArr->song(); return s ? s->viewValue(k) : fm::Value(); };
  fDevices->setViewValue = [this](const char* k, fm::Value v) { if (song::Song* s = fArr->song()) s->setViewValue(k, std::move(v)); };
  fDevices->showLane = [this](const std::string& pid) { fArr->showKnobLane(pid); };
  fDevices->laneOff = [this](const std::string& pid, bool off) { fArr->knobLaneOff(pid, off); };
  fDevices->mods = [this](int t, fm::Value v, bool done) { fArr->modsEdited(t, std::move(v), done); };
  fDevices->seconds = [this](double b) { const song::Song* s = fArr->song(); return s ? s->tempo.secOf(b) : 0; };
  fDevices->partAt = [this](int t, song::PartAt& at) { const song::Song* s = fArr->song(); return s && t >= 0 && t < (int)s->tracks.size() && fArr->partAtNow(s->tracks[(size_t)t].id, at); };
  fDevices->look = [this](const std::string& pid) {
    const auto k = fArr->knobLook(pid);
    ui::DialLook l;
    l.lane = k.lane; l.on = k.on; l.v = (float)k.v;
    l.mod = k.mod.any; l.lo = (float)k.mod.lo; l.hi = (float)k.mod.hi; l.live = k.mod.live; l.now = (float)k.mod.now;
    l.shown = k.mod.shown; l.wave = k.mod.wave;
    static_assert(ui::DialLook::kWave == song::ModReach::kWave, "the curve in a dial");
    for (int i = 0; i < ui::DialLook::kWave; ++i) l.w[i] = k.mod.w[i];
    l.color = 0xff4cc9f0;
    return l;
  };
  // task WLP: the dock's track strip (vol / pan live like the Mixer's fader, then one undo step; trim / width / phase
  // need a new scene; mute / solo and record as in the headers and the transport)
  fDevices->trackNum = [this](int t, const char* k, double v, bool commit) {
    song::Song* s = fArr->song();
    if (s && isMasterAt(t) && std::string(k) == "vol") { fArr->setMaster(v < 0.001 ? -60 : 20 * std::log10(v), commit); return; }
    if (!s || t < 0 || t >= (int)s->tracks.size()) return;
    const song::Track& tr = s->tracks[t];
    // an automated one goes on as in the track's header: it writes the lane while that records, else the lane is switched off
    const std::string pid = "t:" + tr.id + ":" + k;
    const auto lane = s->pauto.find(pid);
    double held = 0;
    if (fStripTurns || fArr->liveKnob(pid, held) || (lane != s->pauto.end() && !lane->second.empty() && !s->laneOff(pid)) || !fArr->severalTracks(t).empty()) {
      const bool pan = std::string(k) == "pan";
      const double n = pan ? (v + 1) / 2 : v;
      if (!fStripTurns) fArr->withStart(t, k, pan ? (tr.pan + 1) / 2 : tr.vol);  // the other selected tracks go along (many_tracks.cpp)
      if (!fStripTurns || !commit) fArr->touchParam(t, k, n, fStripTurns ? 1 : 0);
      fArr->withMove(n);
      if (commit) { fArr->touchParam(t, k, n, 2); fArr->withEnd(); }
      fStripTurns = !commit;
      return;
    }
    double live = v;
    if (std::string(k) == "vol") {
      bool solo = false;
      for (auto& o : s->tracks) solo |= o.solo;
      live = tr.mute || (solo && !tr.solo && !tr.bus) ? 0 : v * s->vcaGain(tr);
    }
    char num[40];
    std::snprintf(num, sizeof num, "%.6g", live);
    fArr->engine().params("[{\"n\":\"" + tr.id + "\",\"k\":\"" + k + "\",\"v\":" + num + "}]");
    const bool pan = std::string(k) == "pan";
    fArr->mixer()->alongBegin(t);  // a sound in the Stage's room goes along
    if (commit) {
      s->label((pan ? "Pan " : "Volume ") + tr.name);
      s->setTrackNum(t, k, v);
    }
    fArr->mixer()->along(t, pan ? -9 : v, pan ? s->tracks[t].split ? song::panSide((s->tracks[t].panL + s->tracks[t].panR) / 2, v) : v : -9, commit ? 2 : 0);
    if (!commit) return;
    fArr->edited(false);
  };
  wireStrip();
  fDevices->trackNow = [this](int t, double v, double p) {
    const song::Song* s = fArr->song();
    return s && t >= 0 && t < (int)s->tracks.size() ? std::pair{fArr->volNow(s->tracks[t]), fArr->panNow(s->tracks[t])} : std::pair{v, p};
  };
  // the dock keeps the tracks it was given last: without this the strip beside the devices stood on the old volume, Mute and Solo
  fArr->onMix = [this] { if (song::Song* s = fArr->song(); s && fDevices) fDevices->setTracks(dev::tracksAndMaster(s->shown())); };
  fArr->onNumbers = [this] { fDevices->strip()->follow(); };
  fDevices->trackKey = [this](int t, const char* k, fm::Value v) {
    song::Song* s = fArr->song();
    if (s && isMasterAt(t) && std::string(k) == "bmono") {
      s->setSongKey("bmono", std::move(v), "Bass mono on the Master");
      fArr->edited(true);
      return;
    }
    if (!s || t < 0 || t >= (int)s->tracks.size()) return;
    s->label(std::string(k) == "trimIn" ? "Where the Gain sits" : std::string(k) == "bmono" ? "Bass mono" : std::string(k) == "fxByp" ? "Track effects on / off" : "Track phase");
    s->setMixValue(t, k, std::move(v));
    fArr->edited(true);
  };
  fDevices->trackAB = [this](int t, char act) {
    song::Song* s = fArr->song();
    if (!s || !s->fxAB(t, act)) return;
    if (act == 'c' || act == 'o') fUi.notify(act == 'c' ? "Devices copied to the other version" : "This version has the other one's devices now", 1);
    fArr->edited(act != 'c');
  };
  fDevices->toggleTrack = [this](int t, const char* k) {
    fArr->pressFlag(*k == 'm' ? ui::ArrangeScreen::Flag::Mute : ui::ArrangeScreen::Flag::Solo, {t}, std::string_view(k) == "soloOther");
    if (song::Song* s = fArr->song()) fDevices->setTracks(dev::tracksAndMaster(s->shown()));
  };
  fDevices->savePins = [this](const fm::Value& pins) { if (song::Song* s = fArr->song()) s->setViewValue("pins", pins); };
  fDevices->record = [this](bool other) { fFrame->cmds.run(other ? "rec.armOther" : "rec.arm"); };
  fDevices->armed = [this] { song::Song* s = fArr->song(); return s && fDevTrack >= 0 && fDevTrack < (int)s->tracks.size() && fArr->armed(s->tracks[(size_t)fDevTrack].id); };
  fDevices->selectTrack = [this](int t) { showDevices(true); if (isMasterAt(t)) fArr->selectMaster(); else fArr->selectTrack(t); };
  fDevices->changeStep = [this, from = std::make_shared<size_t>(0)](int phase) {  // Change: one undo step for the whole visit
    song::Song* s = fArr->song();
    if (!s) return;
    if (phase == 0) *from = s->history().undoSteps().size();
    else if (phase == 1) { s->squashSince(*from, "Change device"); fArr->edited(true); }
    else while (s->history().undoSteps().size() > *from && fArr->undoRedo(false)) {}
  };
  // the preset wheel: all presets heard in one visit are one undo step, and Esc takes that step back
  auto oneStep = [this] { return [this, mine = std::make_shared<size_t>(0), had = std::make_shared<size_t>(0)](int phase) {
    song::Song* s = fArr->song();
    if (!s) return false;
    const size_t n = s->history().undoSteps().size();
    const bool ours = *mine && n == *mine;  // the newest step is the wheel's own
    if (phase == 0) *mine = 0;
    else if (phase == 1) { *had = n; if (ours) s->amendNext(); else *mine = 0; }
    else if (phase == 2) { s->amendNext(false); if (!ours) *mine = n == *had + 1 ? n : 0; }
    else if (phase == 3) { *mine = 0; return ours && fArr->undoRedo(false); }
    return true;
  }; };
  fDevices->presetStep = oneStep();
  fDevices->tryStep = oneStep();  // the same for devices tried in the Browser
  dev::setPicSample([this](const std::string& id) -> const std::vector<int16_t>* {  // the Sampler draws the song's own audio
    song::Song* s = fArr ? fArr->song() : nullptr;
    if (!s) return nullptr;
    auto it = s->peaks.find(id);
    return it == s->peaks.end() ? nullptr : &it->second.mm;
  });
  dev::setPicAudio([this](const std::string& id, double& sr) {  // Emit draws its spectrum
    song::Song* s = fArr ? fArr->song() : nullptr;
    const std::string path = s ? s->wavPath(id) : "";
    files::Pcm p;
    std::string err;
    if (path.empty() || !files::readAudio(path, p, err)) return std::vector<float>();
    for (size_t i = 0; i < p.R.size() && i < p.L.size(); ++i) p.L[i] = (p.L[i] + p.R[i]) * .5f;
    sr = p.sr;
    return std::move(p.L);
  });
  fDevices->samples = [this] {
    std::vector<std::pair<std::string, std::string>> o;
    song::Song* s = fArr->song();
    if (!s) return o;
    std::map<std::string, std::string> names;  // as the first clip that plays it is called
    for (auto& t : s->tracks) for (auto& c : t.clips) if (!c.buf.empty() && !c.name.empty()) names.emplace(c.buf, c.name);
    int n = 0;
    for (auto& [id, x] : std::map<std::string, song::Audio>(s->audio.begin(), s->audio.end())) {
      ++n;
      auto it = names.find(id);
      o.push_back({id, it == names.end() ? "Audio " + std::to_string(n) : it->second});
    }
    return o;
  };
  fDevices->loadSample = [this](std::function<void(const std::string&)> done) { fileServices().importSample(std::move(done)); };
  fDevices->soundFile = [this](const std::string& path, std::function<void(const std::string&)> done) { fileServices().importSample(std::move(done), path); };
  fDevices->loadPicture = [this](std::function<void(const std::string&)> done) {
    this->host().openFileDialog([this, done = std::move(done)](std::vector<std::string> paths) {
      if (paths.empty()) return;
      std::string bytes;
      frame::readFile(paths[0], &bytes);
      const std::string sheet = dev::canvasPhoto(bytes);
      if (sheet.empty()) fUi.notify("Could not read that picture: PNG and JPEG work", 3); else done(sheet);
    });
  };
  fDevices->hear = [this](const std::string& t, int p, bool on) {
    song::Song* s = fArr->song();
    const std::string to = s && fFiles2 && fFiles2->voice() ? fFiles2->voice()->target(*s, s->trackIndex(t)) : "";  // a Mouth Kit that plays another track
    fArr->engine().note(to.empty() ? t : to, on, p, 0.9f);
  };
  fDevices->voice = [this](const std::string& t) { return fFiles2 && fFiles2->voice() ? fFiles2->voice()->live(t) : nullptr; };
  fDevices->voiceAsk = [this](const std::string& t, dev::VoiceAsk what, SkPoint at) { if (fFiles2 && fFiles2->voice()) fFiles2->voice()->ask(t, what, at); };
  fDevices->freezeUpTo = [this](int t, const std::string& fx) { cmds::freezeUpTo(*this, t, fx); };
  fDevices->delay = [this](const std::string& t, int fx) {
    song::Engine& e = fArr->engine();
    e.askLatencies();
    return fx == -2 ? e.delayOfAll(t) : e.delayOf(t, fx);
  };
  fDevices->added = [this](int t, const std::string& fx, std::function<void(bool, double)> done) { if (fArr->onAdded) fArr->onAdded(t, fx, std::move(done)); else done(false, 0); };
  fDevices->fair = [this](int t, const std::string& fx) { if (fArr->onFair) fArr->onFair(t, fx); };
  fDevices->difference = [this](const std::string& t, int at, const std::string& fx, bool on, std::function<void(bool)> done) {
    fArr->engine().send("{\"cmd\":\"difference\",\"n\":" + frame::Json(t).dump() + ",\"i\":" + std::to_string(at) + ",\"fx\":" + frame::Json(fx).dump() + ",\"on\":" + (on ? "true}" : "false}"),
                        [done = std::move(done)](const std::string& a) { if (done) done(a.find("\"ok\":true") != std::string::npos); });
  };
  fDevices->openPlugin = [this](const dev::DeviceState& s) {  // stage 13: the plug-in's own panel
    auto get = [&](const char* k) { auto it = s.s.find(k); return it == s.s.end() ? std::string() : it->second; };
    plug::openPluginDevice(fUi, plugins(), plug::Loaded{get("key"), get("name"), "", s.inst});
  };
  fDevices->openPluginWindow = [this](const dev::DeviceState& s) { openPlugWindow(s, true); };
  fDevices->pluginWindowOpen = [this](const dev::DeviceState& s) { auto it = s.s.find("key"); return it != s.s.end() && plugWindowOf(it->second) != nullptr; };
  fDevices->askName = [this](const std::string& title, const std::string& first, std::function<void(const std::string&)> done) {
    ui::askText(fUi, title, first, std::move(done));
  };
  // stage 9b: Chord sets = its own drawer in the dock (Ilja 17 Dec, task BTS), the Chord Match preset picker
  fDevices->addDrawer("Chord sets", midiwin::makeChordPicker(midiwin::hub()), "Chord Match presets: pick the chord set the pads play");
  fArr->onAutoChanged = [this] { fDevices->lanesChanged(); };  // a dial's first lane: the song's frames only ask dials that have one
  fArr->onSongChanged = [this] {
    song::Song* s = fArr->song();
    if (!s) return;
    themeTrack();
    if (fSet) fSet->screenChanged();
    if (fCtl) fCtl->hub().appChangedSoon();
    if (fFaces && fFacesOf != s->plugsOpened()) { fFaces->forget(); fBased.clear(); fFacesOf = s->plugsOpened(); }
    fDevices->songOpened(s->plugsOpened());
    const fm::Value pins = s->viewValue("pins");
    fDevices->setPins(pins.isArr() ? pins : s->value().get("pins"));  // (a song of the web app has them in the song itself)
    dev::setPicTempo(s->bpm, s->tempo.on());  // Psy Bass and Fractal draw note lengths, dials are held to them
    fDevices->setTracks(dev::tracksAndMaster(s->shown()));
    plugBases();
    const fm::Value key = s->value().get("prKey");
    const int keyWas = dev::picKeyRoot();
    const std::string scaleWas = dev::picKeyScale();
    dev::setPicKey(key.isObj() && key.get("scale").str() != "none" && key.get("scale").str() != "chromatic" ? (int)key.get("root").num() : -1, std::string(key.get("scale").str()));
    if (keyWas != dev::picKeyRoot() || scaleWas != dev::picKeyScale()) fDevices->invalidate();  // Keystone and the Sing Synth draw the song's key
    if (fm::Value k = s->value().get("prKey"); k.isObj()) fArr->pianoRoll()->setKey((int)k.get("root").num(), std::string(k.get("scale").str()));
    const int show = fArr->masterSelected() ? (int)s->tracks.size() : fArr->selTrack;
    // (a new track can be selected before the dock knows it: then the dock took the Master, which stood there until now)
    if (show != fDevTrack || show != fDevices->track()) { fDevTrack = show; fDevices->setTrack(fDevTrack); }
    syncClipDock();
    plugWindowsFollow();
  };
  fArr->engine().onNote = [this] { fArr->animate(); };  // a key played while the song stands: the pictures look at once
  // stage 9b: the dock follows the selected track (header and clip clicks), not only song changes
  fArr->devicesHeight = [this] { const float h = fDevices ? fDevices->frame().height() : 0; return h > 40 ? h : 242.f; };
  fArr->onEditTrack = [this](int) { showDevices(true); fDevices->showClip(false); };  // task WLP2: the header's e button
  fArr->onMode = [this] { fFrame->liveView(fArr->mode() == ui::ArrangeScreen::Mode::Live); };
  fArr->onSelTrack = [this](int t) {
    themeTrack();
    if (fCtl) fCtl->hub().appChangedSoon();
    if (t == fDevTrack || !fArr->song()) return;
    fDevTrack = t;
    fDevices->setTrack(t);
    if (fKeys) fKeys->refresh();  // its name in the keyboard's head
    plugWindowsFollow();
  };
  // the Master row, its FX button or the Mixer's Master strip: the Master's effects show
  fArr->onSelMaster = [this] {
    song::Song* s = fArr->song();
    if (!s) return;
    fDevices->setTracks(dev::tracksAndMaster(s->shown()));  // (its level may have moved since)
    fDevTrack = (int)s->tracks.size();
    fDevices->setTrack(fDevTrack);
    plugWindowsFollow();
  };
  // task WLP: the web app's transport bar and Map go under the devices dock (the screen made them)
  if (auto bottom = fArr->takeBottom()) { fArrBottom = root->addChild(std::move(bottom)); fArrBottom->setHidden(true); fArrBottom->fit(2); }
  // the devices and the transport bar float over the arrangement, which goes on behind them
  fArr->foot()->floats(fDevices, [this](auto& panels, auto& extras) { fDevices->floatPanels(panels, extras); });
  fUi.onLaidOut = [this] {
    fArr->placeFloats();
    placeSide();
    // the bar's second row and the Map's handle join the window's views at the first layout: the Mixer stays the last one
    if (ui::View* r = fUi.root(); r && fOver && r->children().back().get() != fOver) r->addChild(r->takeChild(fOver));
  };
  fArr->quickInstrument = [this](int t, SkPoint at) {
    if (t >= 0) { fArr->selectTrack(t); fDevices->quickInstrument(at, {}); return; }
    fDevices->quickInstrument(at, [this](const dev::DeviceDef& d, const fm::Value& inst) {
      if (cmds::addInstrumentTrackAtEnd(*this, d.type, &inst) >= 0) showDevices(true);
    });
  };
  auto* sideOver = root->add<SideOver>();
  fSideOver = sideOver;
  fDevices->sideHost = [this]() -> ui::View* { return ui::glassPart("browser") ? fSideOver : fArr->sideRoom(); };
  fDevices->sideArea = [this] { return fArr->sideRoom()->parent()->winRect(); };
  fDevices->onSide = [this] { placeSide(); };
  fUi.onLayerMove = [this](ui::View* v, SkPoint at, bool done) { fDevices->browserMoved(v, at, done); };
  fArr->onSamples = [this] {
    if (fDevices->browserShows()) { fDevices->closeBrowser(); return; }
    browserRoom();
    if (!fDevices->browserOpen()) fDevices->toggleBrowser();
  };
  fB1 = root->add<bench::B1Runner>(*this);  // task NBM: hidden, ticks only while a benchmark runs
  // the Mixer stands over the devices and the transport bar too: it moves from the screen to the end of the window's views
  auto* over = root->add<OverFrame>();
  over->keys = fArr;
  fOver = over;
  fOver->setHidden(true);
  fOver->addChild(fArr->takeChild(fArr->mixer()));
  fUi.holds = [this](ui::View* v) { return fArr->holdMoves(v); };
  fUi.onHold = [this](ui::View* v, SkPoint) { fArr->moveButtons(fArr->controlAt(v)); };
  fUi.over = over;  // and it takes part in the order of the floating windows
  wireWindowTop(root.get());
  fUi.setRoot(std::move(root));
  if (fG.themeBtn) fG.themeBtn->onClick = [this] { fFrame->cmds.run("view.themePick"); };
  frame::FrameInfo fi;
  fi.version = FN_APP_VERSION;
  fi.product = FN_DAW_VERSION;  // task SPN: the version the splash, About and Settings card show
  fi.platform = FN_APP_PLATFORM;
  fFrame = std::make_unique<frame::AppFrame>(host, fUi, fi);
  fFrame->begin();
  fFrame->prefs.define("voice.mouthKit", frame::Json());          // the sounds the user taught the Mouth Kit (files/voice_in.h)
  fFrame->prefs.define("voice.headphonesHint", frame::Json(false));  // the headphones hint was shown
  fFrame->prefs.define("devices.ownPresets", frame::Json(std::string()));
  fFrame->prefs.define("devices.favourites", frame::Json(std::string()));  // devices/browser.h setMarks
  fFrame->prefs.define("devices.recent", frame::Json(std::string()));
  fFrame->prefs.define("devices.slimChannel", frame::Json(false));  // the channel panel beside the devices is folded
  fDevices->strip()->setSlim(fFrame->prefs.flag("devices.slimChannel"));
  fDevices->strip()->onSlim = [this](bool on) { fFrame->prefs.set("devices.slimChannel", frame::Json(on)); };
  fFrame->prefs.define("devices.hiddenSketches", frame::Json(std::string()));  // drawings of + Add effect that are never used (add_sketch.h)
  fDevices->setHiddenSketches(fFrame->prefs.text("devices.hiddenSketches"));
  fDevices->saveHiddenSketches = [this](const std::string& ids) { fFrame->prefs.set("devices.hiddenSketches", frame::Json(ids)); };
  fDevices->browser()->setMarks(fFrame->prefs.text("devices.favourites"), fFrame->prefs.text("devices.recent"));
  fDevices->browser()->saveMarks = [this](const std::string& f, const std::string& r) {
    fFrame->prefs.set("devices.favourites", frame::Json(f));
    fFrame->prefs.set("devices.recent", frame::Json(r));
  };
  fFrame->prefs.define("browser.tags", frame::Json(std::string()));  // devices/tags.h
  fFrame->prefs.define("browser.tab", frame::Json(std::string()));
  fFrame->prefs.define("browser.listen", frame::Json(true));
  fFrame->prefs.define("browser.look", frame::Json(std::string()));   // view, sorting, groups
  fFrame->prefs.define("browser.float", frame::Json(std::string()));  // a window of its own, and its size
  dev::BrowserDrawer* br = fDevices->browser();
  br->setTags(fFrame->prefs.text("browser.tags"));
  br->saveTags = [this](const std::string& t) { fFrame->prefs.set("browser.tags", frame::Json(t)); };
  br->setLastTab(fFrame->prefs.text("browser.tab"));
  br->saveTab = [this](const std::string& t) { fFrame->prefs.set("browser.tab", frame::Json(t)); };
  br->setListen(fFrame->prefs.flag("browser.listen"));
  br->saveListen = [this](bool on) { fFrame->prefs.set("browser.listen", frame::Json(on)); };
  br->setPicsVersion(dev::plugPicVersion);
  br->setLook(fFrame->prefs.text("browser.look"));
  br->saveLook = [this](const std::string& t) { fFrame->prefs.set("browser.look", frame::Json(t)); };
  fDevices->setBrowserFloat(fFrame->prefs.text("browser.float"));
  fDevices->saveBrowserFloat = [this](const std::string& t) { fFrame->prefs.set("browser.float", frame::Json(t)); };
  fFrame->prefs.define("browser.place", frame::Json(std::string()));  // left or right of the song, and its width
  fDevices->setBrowserPlace(fFrame->prefs.text("browser.place"));
  fDevices->saveBrowserPlace = [this](const std::string& t) { fFrame->prefs.set("browser.place", frame::Json(t)); };
  br->onHear = [this](const dev::DeviceDef& d, const std::string& preset) { rest::hearPreset(*this, d, fDevices->freshDevice(d, preset, false)); };
  br->onHush = [this] { rest::hushPreset(*this); };
  fDevices->setOwnPresets(fFrame->prefs.text("devices.ownPresets"));
  fDevices->saveOwn = [this](const std::string& json) { fFrame->prefs.set("devices.ownPresets", frame::Json(json)); };
  const std::string soundDir = host.settingsDir() + "/preset-sounds";
  fDevices->keepSounds = [this, soundDir](bool inst, fm::Value& v) {
    std::string err, f;
    if (song::Song* s = fArr->song()) f = presetsounds::keep(soundDir, *s, inst, v, err);
    if (!err.empty()) fUi.notify("The preset is kept without its sample: " + err, 2);
    return f;
  };
  fDevices->bringSounds = [this, soundDir](const std::string& f) {
    std::string err;
    song::Song* s = fArr->song();
    if (s && presetsounds::bring(soundDir, f, *s, err)) return true;
    fUi.notify("The preset's sample could not be read: " + err, 3);
    return false;
  };
  fDevices->dropSounds = [soundDir](const std::string& f) { presetsounds::drop(soundDir, f); };
  fArr->onCommand = [this](const std::string& id) { fFrame->cmds.tap(id); };  // task WLP2: + Audio / + Instrument
  // task NGP settings: more Settings rows, keyboard shortcuts, CPU box, What is new; Snap and Follow reach the arrangement
  frame::installMore(*fFrame, {[this](const std::string& s) { fArr->snap = s; fArr->snapChanged(); }, [this](bool on) { fArr->follow = on; fArr->frameStateChanged(); },
                               [this](const std::string& m, bool resume) { if (!m.empty()) fArr->followMode = m; fArr->followResume = resume; },
                               [this] {
                                 fArr->phLook = frame::playheadLook(fFrame->prefs);
                                 const SkColor was = ui::loopCol();
                                 ui::setLoopColour(fFrame->prefs.text("arrange.loopColor"));
                                 if (was != ui::loopCol()) fUi.invalidateAll();
                                 fArr->playheadLookChanged();
                               }});
  dev::pickerSettings = [this] { frame::openSettings(fFrame->window(), fFrame->prefs, [this](const std::string& id) { fFrame->cmds.run(id); }, "", "preset picker"); };
  fArr->onPlayheadLook = [this] { frame::openPlayheadSettings(fFrame->window(), fFrame->prefs, [this](const std::string& id) { fFrame->cmds.run(id); }); };
  fArr->onPlayheadSet = [this](const std::string& id, const std::string& v) { fFrame->prefs.set(id, frame::Json(v)); };  // the playhead's own menu
  // the playhead's menu and the Follow button write the settings, so the choice stays after a restart
  fArr->onFollowChanged = [this] {
    auto& P = fFrame->prefs;
    if (P.flag("arrange.follow") != fArr->follow) P.set("arrange.follow", frame::Json(fArr->follow));
    if (P.text("arrange.followMode") != fArr->followMode) P.set("arrange.followMode", frame::Json(fArr->followMode));
    if (P.flag("arrange.followResume") != fArr->followResume) P.set("arrange.followResume", frame::Json(fArr->followResume));
  };
  // the gallery's own size slider and theme button write the setting, so they persist and stay in step with Settings
  if (fG.size) fG.size->onChange = [this](float v) { fFrame->prefs.set("look.zoom", frame::Json(0.5 + std::round(v * 30) * 0.05)); };
  fFrame->prefs.observe([this](const std::string& id) {
    if (id == "look.theme" && fG.themeBtn) fG.themeBtn->setText("Theme: " + fUi.theme().name);
    if (id == "look.zoom" && fG.size) fG.size->setValue((fUi.zoom() - 0.5f) / 1.5f);
    if (id == "performance.hud" || id == "performance.hudStyle") fUi.invalidateAll();
  });
  // task MWA: moved windows and the frame-rate read-out come back where they were left
  {
    frame::Prefs& P = fFrame->prefs;
    P.define("view.windowPlaces", frame::Json::object());
    P.define("performance.hudPos", frame::Json::object());
    for (auto& [name, at] : P.get("view.windowPlaces").o)
      fUi.places[name] = {(float)at.getNum("x"), (float)at.getNum("y")};
    fUi.onPlaced = [this] {
      fDevices->placed();  // a device's own window: the song keeps its place
      frame::Json all = frame::Json::object();
      for (auto& [name, at] : fUi.places) all.set(name, frame::Json::object().set("x", (double)at.x()).set("y", (double)at.y()));
      fFrame->prefs.set("view.windowPlaces", std::move(all));
    };
    const frame::Json h = P.get("performance.hudPos");
    if (h.find("x")) { fHudPlaced = true; fHudAt = {(float)h.getNum("x"), (float)h.getNum("y")}; }
  }
  if (fG.themeBtn) fG.themeBtn->setText("Theme: " + fUi.theme().name);
  // stage 10b: the piano roll's own settings (tools, snap, key, quantize, capture, where it opens) live in Prefs
  // task WLP5e: the warp bar's Snap ("<mode>,<also hits 1|0>")
  fFrame->prefs.define("warp.snap", frame::Json(std::string("song,1")));
  {
    const std::string ws = fFrame->prefs.text("warp.snap");
    const size_t cm = ws.find(',');
    if (cm != std::string::npos && cm > 0) { fArr->wzSnap = ws.substr(0, cm); fArr->wzSnapHits = ws.substr(cm + 1) != "0"; }
  }
  fFrame->prefs.define("warp.amount", frame::Json(1.0));
  fFrame->prefs.define("warp.sensitivity", frame::Json(0.5));
  if (fArr->warpBar()) fArr->warpBar()->setTools(fFrame->prefs.number("warp.amount"), fFrame->prefs.number("warp.sensitivity"));
  fArr->onWarpPrefs = [this] {
    fFrame->prefs.set("warp.snap", frame::Json(fArr->wzSnap + (fArr->wzSnapHits ? ",1" : ",0")));
    fFrame->prefs.set("warp.amount", frame::Json(fArr->wzAmount));
    fFrame->prefs.set("warp.sensitivity", frame::Json(fArr->wzSens));
  };
  fFrame->prefs.define("pianoroll.state", frame::Json(std::string()));
  fArr->pianoRoll()->applySettings(fFrame->prefs.text("pianoroll.state"));
  // the keyboard piano: over the whole window, under menus and dialogs
  fKeys = fUi.root()->add<ui::KeyPiano>(fArr);
  fArr->overNotes = fKeys;
  fFrame->prefs.define("keyboard.state", frame::Json(std::string()));
  fKeys->onSettings = [this] { if (const std::string s = fKeys->settings(); fFrame->prefs.text("keyboard.state") != s) fFrame->prefs.set("keyboard.state", frame::Json(s)); };
  fKeys->onState = [this] { fArr->frameStateChanged(); };
  fKeys->onSilent = [this](const KeyEvent& e) {
    const frame::CommandDef* c = fFrame->cmds.hit("arrange", e);
    if (!c) c = fFrame->cmds.hit("", e);
    if (!c) return false;
    fUi.notify(frame::Registry::shortcutText(e.key, 0) + " has no note. While the keyboard piano is on, its keys are no shortcuts.", 0);
    return true;
  };
  fKeys->buttonRect = [this] { return fArr->keysButton(); };
  fKeys->apply(fFrame->prefs.text("keyboard.state"));
  fArr->pianoRoll()->newInstrument = [this](const char* type, const char* name, const char* label, const std::function<void(fm::Value&)>& more) {
    return cmds::addInstrumentTrack(*this, type, label, [&](fm::Value& t) {
      t = fm::objWith(t, fm::key("name"), fm::Value::str(name));
      if (more) more(t);
    });
  };
  fArr->pianoRoll()->chordSetNow = [](std::string& name) {  // the chords on the top rows of the set in use
    const midiwin::ChordSet& s = midiwin::hub().cm.current();
    name = s.name;
    pr::Lane l;
    for (int i = 0; i < 16; ++i) if (s.has[(size_t)i]) { pr::LaneChord c; c.r = s.ch[(size_t)i].r; c.q = pr::chordQ(s.ch[(size_t)i].q).id; l.push_back(c); }
    return l;
  };
  fArr->pianoRoll()->micInput = [this] { return fFrame->prefs.text("audio.input"); };
  fArr->pianoRoll()->onKey = [this](int root, const std::string& scale) {  // the key belongs to the song; a MIDI Toolkit set to it hears it at once
    song::Song* s = fArr->song();
    if (!s) return;
    s->label("Song key");
    putKey(*s, root, scale);
    fArr->edited(usesProjectKey(*s));
  };
  fArr->pianoRoll()->onSettings = [this](const std::string& s) {
    if (fFrame->prefs.text("pianoroll.state") != s) fFrame->prefs.set("pianoroll.state", frame::Json(s));
  };
  // automation: which controls got a lane (the Add automation list puts them first)
  fFrame->prefs.define("automation.mode", frame::Json(std::string("write")));
  fFrame->prefs.define("automation.glide", frame::Json(std::string("250")));
  fFrame->prefs.define("automation.simplify", frame::Json(true));
  {
    using R = ui::ArrangeScreen::AutoRec;
    const std::string m = fFrame->prefs.text("automation.mode");
    fArr->autoMode = m == "touch" ? R::Touch : m == "latch" ? R::Latch : R::Write;
    fArr->autoGlideMs = std::clamp(std::atof(fFrame->prefs.text("automation.glide").c_str()), 0.0, 5000.0);
    fArr->autoSimplify = fFrame->prefs.get("automation.simplify").boolean();
    fArr->onAutoPrefs = [this] {
      fFrame->prefs.set("automation.mode", frame::Json(std::string(fArr->autoMode == R::Touch ? "touch" : fArr->autoMode == R::Latch ? "latch" : "write")));
      fFrame->prefs.set("automation.glide", frame::Json(std::to_string(std::lround(fArr->autoGlideMs))));
      fFrame->prefs.set("automation.simplify", frame::Json(fArr->autoSimplify));
    };
  }
  fFrame->prefs.define("automation.laneHistory", frame::Json(std::string()));
  fArr->laneHistory = fFrame->prefs.text("automation.laneHistory");
  fArr->onLaneHistory = [this](const std::string& s) { fFrame->prefs.set("automation.laneHistory", frame::Json(s)); };
  // task MWV: the Map's switches, playhead place, line style and zoom
  fFrame->prefs.define("map.state", frame::Json(std::string()));
  if (auto* map = fArr->mapPanel()) {
    map->applyState(fFrame->prefs.text("map.state"));
    map->onState = [this](const std::string& s) { fFrame->prefs.set("map.state", frame::Json(s)); };
  }
  // stage 13: plug-ins through the engine; safe mode (after a crash) keeps every plug-in out
  fPlug = std::make_unique<plug::PluginHost>(fArr->engine(), startup ? host.settingsDir() : std::string());
  fPlug->setSafeMode(fFrame->safeMode());
  wirePlugs(startup);
  wireAra();
  fFrame->fillAbout = [this](frame::AboutInfo& a) {
    if (a.build.empty()) {  // "Dec 22 2026" -> "22 December 2026"
      static const char* full[12] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
      const std::string d = __DATE__;
      for (const char* m : full)
        if (d.compare(0, 3, m, 3) == 0) a.build = std::to_string(std::atoi(d.c_str() + 4)) + " " + m + " " + d.substr(7);
    }
    const double sr = fFrame->prefs.text("audio.sampleRate") == "auto" ? 0 : std::atof(fFrame->prefs.text("audio.sampleRate").c_str());
    if (sr > 0) { char k[24]; std::snprintf(k, sizeof k, " · %g kHz", sr / 1000); a.engine += k; }
    a.instruments = (int)dev::Catalog::get().instruments().size();
    a.effects = 0;
    for (const auto& d : dev::Catalog::get().effects()) a.effects += d.offered ? 1 : 0;
    if (!fPlug->list().empty()) a.plugins = (int)fPlug->list().plugins.size();
  };
  fPlug->setAraClips(fFrame->prefs.flag("audio.araClips"));
  fFrame->prefs.observe([this](const std::string& id) {
    if (id == "audio.araClips") fPlug->setAraClips(fFrame->prefs.flag("audio.araClips"));
  });
  {
    frame::CommandDef d;
    d.id = "plugins.list"; d.title = "Plug-ins…"; d.group = "View"; d.keywords = "vst vst3 clap au plugin scan ara melodyne";
    d.run = [this] { plug::openPluginsWindow(fUi, *fPlug, [this](const plug::Found& p) { addPlugin(p); }); };
    fFrame->cmds.add(std::move(d));
    frame::CommandDef b;
    b.id = "plugins.add"; b.title = "Add a plug-in…"; b.group = "Insert"; b.keywords = "vst vst3 clap au plugin effect instrument browser";
    b.run = [this] { browserRoom(); fDevices->openPluginBrowser(false); };
    fFrame->cmds.add(std::move(b));
    fDevices->browser()->onScan = [this] { fFrame->cmds.run("plugins.scan"); };
    frame::CommandDef s;
    s.id = "plugins.scan"; s.title = "Look for new plug-ins"; s.group = "View"; s.keywords = "vst vst3 clap au plugin scan rescan";
    s.run = [this] {
      fPlug->look([this](const std::string& err) { if (err.empty()) tellPlugins(true); else fUi.notify("Plug-ins: " + err, 2); });
    };
    fFrame->cmds.add(std::move(s));
  }
  // controllers (stage 12): the real MIDI system only in the app itself, never in the gallery tests
  fCtlModel = std::make_unique<ctl::SongModel>(*fArr);
  fCtl = std::make_unique<ctl::Controllers>(*fFrame, fUi, *fCtlModel, startup ? ctl::makePlatformMidi() : nullptr);
  fCtl->livePage = [this] { return makeLiveSetup(*this); };
  fKeys->setHub(&fCtl->hub());
  fCtl->padsShown = [this] { return fKeys && fKeys->visible(); };
  fCtlModel->app.run = [this](const std::string& id) { fFrame->cmds.run(id); };
  fCtlModel->app.on = [this](const std::string& id) {
    const frame::CommandDef* d = fFrame->cmds.find(id);
    return d && d->checked && d->checked();
  };
  fCtlModel->app.focus = [this](const std::string& kind, int first, int count, int device) {
    ctl::markFocus(*fArr, *fDevices, kind, first, count, device);
  };
  fCtlModel->app.recording = [this] { return fFiles2 && fFiles2->recording(); };
  fCtlModel->app.fixedBars = [this](bool* on) {
    if (on) *on = fFrame->prefs.flag("rec.fixed");
    const int n = std::atoi(fFrame->prefs.text("rec.fixedBars").c_str());
    return n > 0 ? n : 4;
  };
  fCtlModel->app.setFixedBars = [this](int n, bool on) {
    fFrame->prefs.set("rec.fixedBars", frame::Json(std::to_string(n)));
    fFrame->prefs.set("rec.fixed", frame::Json(on));
    if (fArr) fArr->frameStateChanged();
  };
  fCtlModel->app.metroLevel = [this] { return fFrame->prefs.number("midi.clickVolume") / 100; };
  fCtlModel->app.setMetroLevel = [this](double v) { fFrame->prefs.set("midi.clickVolume", frame::Json(std::round(std::clamp(v, 0.0, 1.0) * 100))); };
  fCtlModel->app.notify = [this](const std::string& t) { fUi.notify(t, 0); };
  fCtlModel->app.addInstrument = [this](const std::string& type, const fm::Value& inst) { cmds::addInstrumentTrack(*this, type, inst); };
  fDevices->knobItems = [this](const std::string& pid, std::vector<ui::MenuItem>& items) {
    fArr->partKnobItems(pid, items);
    ctl::Maps& maps = fCtl->hub().maps();
    items.push_back({"MIDI learn", [&maps, pid] { maps.learnOne(pid); }});
    if (const ctl::Mapping* m = maps.of(pid))
      items.push_back({"Remove the link to " + ctl::Maps::messageName(*m), [&maps, pid] { maps.unmap(pid); }});
  };
  setDecks(startup ? decks::makeDeckSystem() : nullptr);
  fArr->onHeard = [this] { fDevices->invalidate(); };
  fArr->onState = [this] { trainHold(); if (fCtl) fCtl->hub().appChangedSoon(); if (fDecks) fDecks->soon(); };  // the controllers' lights and screens follow the app
  fFrame->openProject = [this](const std::string& p) {
    fFiles = {p};
    if (fG.files) fG.files->setText("Opened 1 file: " + p);
    if (openSong(p)) {
      fFrame->session.project = p;
      fFrame->session.addRecent(p);
    }
  };
  fFrame->newProject = [this](const frame::Template& t) {
    if (newSong(t.key, t.bpm)) { fSessionLive = true; noteSession(); }
  };
  smp::SamplesFeature* smpf = fSamples = smp::installSamples(*fFrame, fUi, fArr);  // task NGP: Sample browser, Where it clipped (samples/)
  fSimilar = sim::installSimilar(*this, *fFrame, fUi);  // similar sounds: swap a pad, a kit, a preset, a sample or a clip
  browserSounds();
  browserFiles();
  browserSplice();
  browserStash();
  fArr->onOpenFile = [this] { fFrame->cmds.run("file.open"); };
  fFiles2 = std::make_unique<files::FileServices>(host, fUi, *fFrame, fArr);
  fFiles2->onSavedAs = [this] { noteTab(); showTabs(); fDevices->endDifference(); };
  fArr->onSaved = [this] { fDevices->endDifference(); };
  fFiles2->front = [this] { return !fInBack; };
  fFiles2->addAudio = [this](std::vector<std::string> p, int track, double beat) { rest::addAudioFiles(*this, std::move(p), track, beat); };
  if (files::VoiceIn* v = fFiles2->voice()) {
    v->onChange = [this](const std::string& track) { fDevices->voiceChanged(track); };
    v->onHears = [this] { trainHold(); };
  }
  fArr->onArmed = [this, monitor = fArr->onArmed] { if (monitor) monitor(); fDevices->invalidate(); };
  fArr->onHistory = [this](SkPoint at, int dir) {
    if (fHist) frame::openHistory(fUi, *fHist, at, dir, [this] { fFrame->cmds.run("project.timeMachine"); },
                                   at.y() < fUi.size().height() / 2 ? "Customise top row" : "Customise transport bar", [this] { fArr->moveButtons(); });
  };
  fArr->onTimeMachine = [this] { fFrame->cmds.run("project.timeMachine"); };
  // task WLP: the frame bars' buttons run the app's commands and show their checked states
  fArr->runCmd = [this](const std::string& id) { fFrame->cmds.tap(id); };  // a second press closes what the first opened
  fUi.onBy = [this] { fArr->frameStateChanged(); };
  fFrame->cmds.about = [this] {
    std::string s = std::to_string(fArr->selTrack);
    for (const std::string& c : fArr->sel) s += " " + c;
    return s;
  };
  {
    frame::CommandDef d;
    d.id = "view.moveButtons"; d.title = "Customise transport bar"; d.group = "View"; d.keywords = "move the buttons transport bar top row rearrange drag gap shelf";
    d.run = [this] { fArr->moveButtons(); };
    fFrame->cmds.add(std::move(d));
  }
  fArr->hasCmd = [this](const std::string& id) { return fFrame->cmds.find(id) != nullptr; };
  fArr->pref = [this](const std::string& id) {
    const frame::Json v = fFrame->prefs.get(id);
    return v.type == frame::Json::Bool ? std::string(v.boolean() ? "1" : "") : v.str();
  };
  fArr->setPref = [this](const std::string& id, const std::string& v) {
    if (v.empty()) fFrame->prefs.reset(id); else fFrame->prefs.set(id, frame::Json(v));
  };
  fArr->cmdOn = [this](const std::string& id) {
    const frame::CommandDef* d = fFrame->cmds.find(id);
    return d && (d->checked ? d->checked() : fFrame->cmds.isOpen(id));
  };
  spectral::install(fFrame->cmds, fUi, fArr);  // task NGP: Spectrum view + repair of audio clips (audio.spectral*)
  midiwin::install(*fFrame, fUi, fArr);  // task NGP: Capture and Chord Match commands
  fClipFx = clipfx::install(fFrame->cmds, fUi, *fArr);  // task NGP clipfx: clip devices, renders, Remove silence, Bounce
  // stage 8: undo (the song model's store) and the Mixer's commands, in the one registry (menus, palette, shortcuts)
  fHist = std::make_unique<SongHistory>(fArr);
  fFrame->history = fHist.get();
  auto C = [this](const char* id, const char* title, const char* group, std::function<void()> run, Key k = Key::Unknown, uint32_t m = 0) {
    frame::CommandDef d;
    d.id = id; d.title = title; d.group = group; d.run = std::move(run); d.key = k; d.mods = m;
    fFrame->cmds.add(std::move(d));
  };
  auto mx = [this](std::function<void(ui::MixerPanel*)> f) {
    return [this, f] {
      if (!fArr->song()) { fUi.notify("Open a song first", 0); return; }
      showArrangement(true);
      if (fArr->mixer()->hidden()) fArr->toggleMixer();
      f(fArr->mixer());
    };
  };
  C("edit.undo", "Undo", "Edit", [this] { if (!fArr->undoRedo(false)) fUi.notify("Nothing to undo", 0); }, Key::Z, kPrimary);
  C("edit.redo", "Redo", "Edit", [this] { if (!fArr->undoRedo(true)) fUi.notify("Nothing to redo", 0); }, Key::Z, kPrimary | kShift);
  C("view.mixer", "Mixer window", "View", [this] { if (fArr->song()) { showArrangement(true); fArr->toggleMixer(); } });
  if (const frame::CommandDef* m = fFrame->cmds.find("view.mixer")) {  // its tick in the menus
    frame::CommandDef d = *m;
    d.checked = [this] { return fArr->mixer() && !fArr->mixer()->hidden(); };
    fFrame->cmds.add(std::move(d));
  }
  for (int v = 0; v < ui::MixerOpts::kViews; ++v)
    C((std::string("mix.view.") + ui::MixerOpts::viewId(v)).c_str(), (std::string("Mixer view: ") + ui::MixerOpts::viewName(v)).c_str(), "View", mx([v](ui::MixerPanel* m) { m->setView(v); }));
  C("mix.vca", "VCA faders", "View", mx([](ui::MixerPanel* m) { m->openVca(); }));
  C("mix.snaps", "Mix snapshots", "View", mx([](ui::MixerPanel* m) { m->openSnapshots(); }));
  C("mix.routing", "Routing map", "View", mx([](ui::MixerPanel* m) { m->openRouting(); }));
  C("mix.guardToggle", "Headroom guard: on or off", "Edit", mx([](ui::MixerPanel* m) { m->setGuard(!m->guardOn()); }));
  C("mix.guardReset", "Headroom guard: reset to 0 dB", "Edit", mx([](ui::MixerPanel* m) { m->resetGuard(); }));
  {  // the performance impact: switching it on also opens the Mixer, where it is to be seen
    frame::CommandDef d;
    d.id = "mixer.impact"; d.title = "Performance impact in the Mixer"; d.group = "View"; d.keywords = "cpu load processor heavy tracks devices usage";
    d.run = [this, mx] {
      auto turn = [](ui::MixerPanel* m) { m->opts.impact = !m->opts.impact; m->optsChanged(); };
      if (fArr->mixer()->opts.impact) turn(fArr->mixer());
      else mx(turn)();
    };
    d.checked = [this] { return fArr->mixer()->opts.impact; };
    fFrame->cmds.add(std::move(d));
  }
  fArr->mixer()->impact.read = [this](std::map<std::string, song::Engine::TrackLoad>& out) { return fArr->engine().trackLoads(out); };
  fArr->mixer()->impact.gaps = [this] { return fArr->engine().dropouts(); };
  fArr->mixer()->freeze = [this](int t, bool on) { on ? cmds::freezeAsk(*this, {t}) : cmds::unfreezeTracks(*this, {t}); };
  fArr->mixer()->runCmd = [this](const std::string& id) { fFrame->cmds.tap(id); };  // task WLP4: the Master's Fit to headroom

  // the Mixer as in the web app: a double-click on a channel or an effect goes to the devices; Mono, Dim and L/R
  fArr->mixer()->modeItems = [this](int track, const std::string& fx) { return fDevices->modeItemsOn(track, fx); };
  fArr->mixer()->goDevice = [this](int track, const std::string& fx) {
    fArr->selectTrack(track);
    showDevices(true);
    fDevices->showDevice(fx);
  };
  fArr->mixer()->openDuck = [this](const std::string& track, const std::string& fx) { fDevices->openDuck(track, fx); };
  // (the strip kept the mix it had read before: after a switch it showed the other mix's volume, pan, mute and solo)
  fArr->mixer()->onRecall = [this] { if (song::Song* s = fArr->song()) fDevices->setTracks(dev::tracksAndMaster(s->shown())); };
  fArr->mixer()->onBlind = [this](bool on) {  // the strip beside the devices shows the track's volume, pan, mute and solo
    if (dev::TrackStrip* s = fDevices ? fDevices->strip() : nullptr) s->setCovered(on);
  };
  fArr->mixer()->sendListen = [this] { sendListen(); return !fFrame->prefs.flag("audio.bitPerfect"); };
  fArr->mixer()->checkOn = [this](ui::MixerStrip::Part p) {
    return p == ui::MixerStrip::Dim ? fDim : fFrame->prefs.flag(p == ui::MixerStrip::Mono ? "audio.monoCheck" : "audio.swapLR");
  };
  fArr->mixer()->toggleCheck = [this](ui::MixerStrip::Part p) {
    if (p == ui::MixerStrip::Dim) { fDim = !fDim; sendListen(); return; }
    const char* k = p == ui::MixerStrip::Mono ? "audio.monoCheck" : "audio.swapLR";
    const char* other = p == ui::MixerStrip::Mono ? "audio.swapLR" : "audio.monoCheck";
    const bool on = !fFrame->prefs.flag(k);
    if (on) fFrame->prefs.set(other, frame::Json(false));  // one of the two at a time, as in the web app
    fFrame->prefs.set(k, frame::Json(on));
  };

  // task NBM: the benchmark B1 (replaces the app frame's placeholder; the Performance window's button runs it too)
  auto B = [this](const char* id, const char* title, std::function<void()> run, const char* kw) {
    frame::CommandDef d;
    d.id = id; d.title = title; d.group = "Help"; d.run = std::move(run); d.keywords = kw;
    fFrame->cmds.add(std::move(d));
  };
  fArr->prefItem = [this](const std::string& id, const std::string& label) {
    ui::MenuItem m;
    m.label = label;
    const frame::SettingRow* r = frame::findSetting(id);
    if (!r) { m.disabled = true; return m; }
    m.tip = r->hint;
    if (r->kind == frame::SettingRow::Toggle) {
      m.check = true;
      m.checked = fFrame->prefs.flag(id);
      m.run = [this, id] { fFrame->prefs.set(id, frame::Json(!fFrame->prefs.flag(id))); };
      return m;
    }
    for (const std::string& o : r->options) {
      const size_t bar = o.find('|');
      ui::MenuItem k;
      const std::string value = o.substr(0, bar);
      k.label = frame::optionText(value, o.substr(bar == std::string::npos ? 0 : bar + 1));
      k.check = true;
      k.checked = fFrame->prefs.text(id) == value;
      if (k.checked) m.value = value == "display" ? k.label : k.label.substr(0, k.label.find(" ("));  // what is chosen now stands in the row
      k.run = [this, id, v = value] { fFrame->prefs.set(id, frame::Json(v)); };
      m.kids.push_back(std::move(k));
    }
    return m;
  };
  if (auto* cpu = fArr->cpuMeter()) {
    cpu->read = [this] { return fArr->engine().engineLoad(); };
    cpu->playing = [this] { return fArr->playing(); };
    fFrame->engineLoad = [cpu] { return cpu->value(); };
  }
  fFrame->engineBlock = [this] { return fArr->engine().blockFrames(); };
  fFrame->engineLines = [this]() -> std::vector<std::string> {
    if (!fArr->engine().hasSound()) return {};
    char b[64];
    std::snprintf(b, sizeof b, "Late buffers     %6lld", fArr->engine().dropouts());
    return {b};
  };
  std::function<void()> frameBench;  // the app frame's own scripted steps (tests set benchmarkSteps) stay as they were
  if (const frame::CommandDef* d = fFrame->cmds.find("help.benchmark")) frameBench = d->run;
  B("help.benchmark", "Run the benchmark (B1: Light, Normal, Heavy)…", [this, frameBench] {
      if (fFrame->benchmarkSteps && frameBench) frameBench(); else fB1->start("all", false); }, "performance test fps cpu gpu bench");
  B("help.benchmarkTrace", "Run the benchmark with an Instruments trace…", [this] { fB1->start("all", true); }, "performance test trace instruments signpost");
  B("help.benchmarkLight", "Run the benchmark, Light only…", [this] { fB1->start("light", false); }, "performance test quick");
  B("help.benchmarkStop", "Stop the benchmark", [this] { fB1->stopRun(); }, "performance test cancel");
  fAi = std::make_unique<ai::AiServices>(fUi, *fFrame, songBridge());
  wireTraining();
  cmds::installMoreCommands(*this);  // task NGP3: the parity list's missing commands (cmds/more_commands.cpp)
  fSet = std::make_unique<SetList>(*this);  // before the Live commands: some are about it
  cmds::installLiveCommands(*this);     // Live with parts, behind core/parts_live.h
  cmds::installArrangeCommands(*this);  // task W1-C: sections, markers, scenes as a song
  cmds::installTrackMenu(*this);  // task RST-A: the track menus and the menu under the tracks (cmds/track_menu.cpp)
  rest::install(*this);              // task NGP7: the features behind the last parity commands (rest/)
  lessons::install(*this);           // task NGP4: Lessons (help.lessons, lm.*)
  tips::install(*this);              // the Tips window (help.tips)
  tpl::install(*this);               // templates, New song (core/templates.cpp)
  wireClipDock();
  library::install(*this);           // the user's library (core/library.cpp)
  trackpresets::install(*this);      // your own track presets (core/track_presets.cpp)
  fComfort = std::make_unique<Comfort>(*this);
  ui::SettingsMark* mark = fArr->settingsMark();
  mark->front = [this] { return !fInBack && !fComfort->idle(); };
  frame::axolotlHost().later = [this](double s) { fHost.callLater(s); };  // the turning axolotl of the Settings card
  frame::axolotlHost().front = mark->front;
  fArr->onNowAndThen = [this] { nowAndThen(); };
  fArr->bellButton()->urgent = [this] { return fFrame->notices.urgent(); };
  ui::noticeHeard = [this](const std::string& text, int kind) {
    fFrame->notices.heard(text, kind);
    if (kind >= 3) fArr->bellButton()->ring();  // an error; the many small warnings do not ring
    if (kind >= ui::kMustSee) nowAndThen();  // it rings again until the list is opened
  };
  mark->settingsOpen = [this] {
    for (ui::View* l : fUi.layers()) if (l->winId == "settings") return true;
    return false;
  };
  wireSettings();
  // the loudness target is the app's, as in the web app; the window opens from its button or the palette
  fFrame->prefs.define("loud.target", frame::Json(std::string("spot")));
  fArr->loud.setTarget(fFrame->prefs.text("loud.target"));
  fArr->loud.onTarget = [this](const std::string& id) { fFrame->prefs.set("loud.target", frame::Json(id)); };
  // pinned and docked analysers open again next time (also the app's, as in the web app)
  fFrame->prefs.define("analyser.open", frame::Json(std::string("[]")));
  fArr->analysers.restore(fFrame->prefs.text("analyser.open"));
  fArr->analysers.onSave = [this](const std::string& s) { fFrame->prefs.set("analyser.open", frame::Json(s)); };
  // the Visualizer's window: shown or not is a setting, its pictures and size are kept beside it
  {
    frame::Prefs& P = fFrame->prefs;
    P.define("visualizer", frame::Json(std::string("{}")));
    fArr->viz.restore(P.text("visualizer"));
    auto apply = [this] { if (!fVizSet) fArr->viz.show(fFrame->prefs.flag("layout.viz")); };  // fVizSet: our own change
    apply();
    P.observe([apply](const std::string& id) { if (id == "layout.viz") apply(); });
    fArr->viz.onChange = [this] {
      fVizSet = true;
      frame::Prefs& P = fFrame->prefs;
      P.set("layout.viz", frame::Json(fArr->viz.state().on));
      P.set("visualizer", frame::Json(fArr->viz.save()));
      fVizSet = false;
    };
    frame::CommandDef d;
    d.id = "view.visualizer"; d.title = "Visualizer"; d.group = "View"; d.keywords = "spectrogram spectrum waveform levels clipping panel";
    d.run = [this] { fArr->viz.show(!fArr->viz.state().on); };
    d.checked = [this] { return fArr->viz.state().on; };
    fFrame->cmds.add(std::move(d));
  }
  // the tempo orbit: a switch in Settings > Look, its corner is kept
  fFrame->prefs.define("look.tempoOrbitCorner", frame::Json(std::string("tr")));
  auto orbit = [this] { fArr->orbit()->setCorner(fFrame->prefs.text("look.tempoOrbitCorner")); fArr->orbit()->show(fFrame->prefs.flag("look.tempoOrbit")); };
  orbit();
  fFrame->prefs.observe([orbit](const std::string& id) { if (id.rfind("look.tempoOrbit", 0) == 0) orbit(); });
  fArr->orbit()->onCorner = [this](const std::string& c) { fFrame->prefs.set("look.tempoOrbitCorner", frame::Json(c)); };
  fArr->orbit()->onHide = [this] { fFrame->prefs.set("look.tempoOrbit", frame::Json(false)); };
  fArr->loud.onReset = [this] { fArr->engine().loudnessReset(); };
  dev::gauges().onReset = [this](const std::string& id) { fArr->engine().measureReset(id); };
  {
    frame::CommandDef d;
    d.id = "view.loudness"; d.title = "Master loudness"; d.group = "View"; d.keywords = "lufs true peak integrated target streaming spotify meter";
    d.run = [this] { fArr->toggleLoudness(); };
    d.checked = [this] { return fArr->loud.window != nullptr; };
    fFrame->cmds.add(std::move(d));
  }
  wireUpdates();
  {
    frame::CommandDef d;
    d.id = "view.spectrum"; d.title = "Spectrum overlay"; d.group = "View"; d.keywords = "analyser analyzer spectrogram stereo field waveform correlation eq master";
    d.run = [this] { fArr->toggleSpectrum(); };
    d.checked = [this] { return fArr->analysers.isOpen(); };
    fFrame->cmds.add(std::move(d));
  }
  {
    frame::CommandDef d;
    d.id = "view.tempoOrbit"; d.title = "Tempo orbit"; d.group = "View"; d.keywords = "bar beat bpm position floating";
    d.run = [this] { fFrame->prefs.set("look.tempoOrbit", frame::Json(!fFrame->prefs.flag("look.tempoOrbit"))); };
    d.checked = [this] { return fFrame->prefs.flag("look.tempoOrbit"); };
    fFrame->cmds.add(std::move(d));
  }
  ease::installKeys(*this);          // task EASE: the key table, the palette's finders
  workshop::install(*this);          // task NGP5: Workshop commands tab, macros, own keys, My toolbar (last: sees every command)
  ease::toolKeysToHolds(*this);
}

// stage 15: what analysis and AI may do to the song. Song changes other stages own are used when they exist
// (checked at compile time), so this keeps working as stages 7, 8 and 10 land.
ai::SongBridge AppCore::songBridge() {
  ai::SongBridge b;
  b.song = [this]() -> song::Song* { return fArr->song() && !fArr->song()->empty() ? fArr->song() : nullptr; };
  b.toggle = [this](int t, const char* k) { fArr->toggleTrack(t, k); };
  b.startLoop = [this](const std::string& g, const ai::MusicKey& k, int bars, uint32_t seed) { return tpl::startLoop(*this, {g, k, bars, seed}); };
  b.setBpm = [this](double v) { fArr->setBpm(v); };
  b.playing = [this] { return fArr->playing(); };
  b.selectedTrack = [this] { return fArr->song() ? fArr->selTrack : -1; };
  b.edited = [this] { fArr->edited(true); };
  b.selectTrack = [this](int t) { if (fArr->song() && t >= 0 && t < (int)fArr->song()->tracks.size()) fArr->selectTrack(t); };
  b.selectedClips = [this] { return fArr->selected(); };
  b.openClip = [this] { return fArr->pianoRoll() && fArr->pianoRoll()->isOpen() ? fArr->pianoRoll()->clipId : std::string(); };
  b.noteKey = [this]() -> std::pair<int, int> { auto* r = fArr->pianoRoll(); return r ? std::pair{r->root, r->scale} : std::pair{0, 0}; };
  b.selectedNotes = [this] { auto* r = fArr->pianoRoll(); return r && r->isOpen() ? r->selected() : std::vector<int>(); };
  b.notesRect = [this] { auto* r = fArr->pianoRoll(); return !r || !r->isOpen() ? SkRect::MakeEmpty() : r->inClip && r->canvas() ? r->canvas()->winRect() : r->winRect(); };
  b.play = [this](double beat) { fArr->play(beat); };
  b.stop = [this] { fArr->stop(); };
  b.chordSet = [this] { std::string n; auto* r = fArr->pianoRoll(); return r && r->chordSetNow ? r->chordSetNow(n) : std::vector<song::Song::LaneChord>(); };
  b.chordsChanged = [this] { if (auto* r = fArr->pianoRoll()) r->chordLaneChanged(); };
  b.hearClip = [this](const std::string& id, std::function<void(ai::Audio)> done) {
    song::Song* s = fArr->song();
    int t = -1;
    const song::Clip* c = s ? s->anyClip(id, &t) : nullptr;
    if (!c || t < 0) return done({});
    song::Song::BouncePart p;
    p.tracks = {s->tracks[(size_t)t].id};
    p.clips = {id};
    p.fx = p.level = false;
    rest::renderPart(*this, p, c->start, c->start + c->len, 0, [done](files::Pcm a) {
      ai::Audio o;
      o.sr = a.sr;
      o.ch.push_back(std::move(a.L));
      if (!a.R.empty()) o.ch.push_back(std::move(a.R));
      done(std::move(o));
    }, [done] { done({}); });
  };
#ifndef __EMSCRIPTEN__  // the browser preview has no sound engine to listen with
  struct Heard { fm::Value of; song::Song song; };
  b.listen = [this, heard = std::make_shared<std::unique_ptr<Heard>>()](const fm::Value& v, const std::vector<std::string>& ids, double from, double to, double tail, std::function<void(const std::string&)> done) {
    song::Song* s = fArr->song();
    if (!s) return done("");
    static const std::string own = "/ear-" + std::to_string(std::chrono::system_clock::now().time_since_epoch().count()) + "-";  // two open apps share the folder
    static int n = 0;
    // the lanes and modulators of the song that is heard (v), not of the open one, and only those of the tracks that sound
    auto same = [&](const char* k) { return (*heard)->of.get(k).sameNode(v.get(k)); };
    if (!*heard || !same("tracks") || !same("pauto") || !same("pautoOff") || !same("sections") || !same("snaps") || !same("mixFade") || !same("master")) {
      *heard = std::make_unique<Heard>();
      (*heard)->of = v;
      (*heard)->song.openValue(v, "");
    }
    song::Song::AutoArgs lanes;
    lanes.only = ids;
    song::Engine::BounceJob j;
    j.scene = s->sceneJsonOf(v, 48000, s->audioDir(), ids);
    j.autoList = (*heard)->song.autoListJson(lanes);
    j.out = rest::renderDir() + own + std::to_string(++n) + ".wav";
    j.from = from;
    j.to = to;
    j.tail = tail;
    j.rate = 48000;
    rest::bouncePending(*this, 1);
    fArr->engine().bounce(j, rest::renderDir(), [this, done, out = j.out](bool ok, std::string) {
      rest::bouncePending(*this, -1);
      done(ok ? out : "");
    });
  };
#endif
  // several tracks are meant by selecting clips on them; else it is the selected track
  b.selectedTracks = [this] {
    std::vector<int> out;
    song::Song* s = fArr->song();
    if (!s) return out;
    for (int t = 0; t < (int)s->tracks.size(); ++t)
      for (auto& c : s->tracks[t].clips) if (fArr->sel.count(c.id)) { out.push_back(t); break; }
    if (out.size() < 2) { out.clear(); if (fArr->selTrack >= 0 && fArr->selTrack < (int)s->tracks.size()) out.push_back(fArr->selTrack); }
    return out;
  };
  // task NGP3: Add a Cortex track / Add Cortex or Synapse to the selected track (track -2 = a new instrument track)
  b.addDevice = [this](int t, const std::string& type) {
    if (t == -2) { bool ok = cmds::addInstrumentTrack(*this, type) >= 0; if (ok) showDevices(true); return ok; }
    bool ok = cmds::addEffect(*this, t, type);
    if (ok) showDevices(true);
    return ok;
  };
  b.setNum = [this](int t, const char* k, double v) {
    auto set = [&](auto& s) -> bool {
      if constexpr (requires { s.setTrackNum(t, k, v); }) { s.setTrackNum(t, k, v); return true; }
      else return false;
    };
    return fArr->song() && set(*fArr->song());
  };
  b.undo = [this] {
    return fArr->song() && fArr->undo();
  };
  b.writeNotes = [this](const std::vector<ai::GNote>& n, const std::string& name) -> std::string {
    std::error_code ec;
    const std::string dir = fHost.settingsDir() + "/generated";
    std::filesystem::create_directories(dir, ec);
    std::string safe;
    for (char c : name) safe += std::isalnum((unsigned char)c) ? c : '-';
    const std::string p = dir + "/" + safe + ".mid";
    std::string err;
    const double bpm = fArr->song() ? fArr->song()->bpm : 120;
    if (!ai::writeMidiFile(p, n, bpm, err)) return err;
    double at = 0;
    const int t = fArr->song() && !fArr->song()->empty() ? ai::writeNotesClip(*fArr->song(), fArr->selTrack, n, name, at) : -1;
    if (t < 0) return "Saved as " + p + " (open a song with an instrument track to write it into a clip).";
    fArr->edited(true);
    return "Written into " + fArr->song()->tracks[t].name + " at bar " + std::to_string((int)(at / 4) + 1) + " (undo takes it back). Also saved as " + p + ".";
  };
  // stage 15b: split stems / sung takes become new audio tracks from the song's start, one undo step for the set
  b.addAudio = [this](const std::vector<std::string>& wavs, const std::string& name) -> std::string {
    song::Song* s = fArr->song();
    if (!s || s->empty()) return "";
    int added = 0, first = -1;
    std::string err;
    for (auto& w : wavs) {
      ai::Audio a;
      if (!ai::readWav(w, a, err) || !a.frames()) continue;
      const std::string buf = s->addAudio(a.ch[0], a.ch.size() > 1 ? a.ch[1] : std::vector<float>(), a.sr, err);
      if (buf.empty()) continue;
      if (added) s->amendNext();
      const std::string tn = wavs.size() == 1 ? name : [&] { auto u = std::filesystem::u8path(w).stem().u8string(); return std::string(u.begin(), u.end()); }();
      int t = -1;
      if (s->addAudioClip(-1, buf, 0, tn, &t).empty()) continue;
      if (first < 0) first = t;
      ++added;
    }
    if (!added) return err.empty() ? "" : "Could not add the audio: " + err;
    fArr->selTrack = first;
    fArr->edited(true);
    return added == 1 ? "Added as the track " + name + " (undo takes it back)."
                      : "Added " + std::to_string(added) + " tracks (" + name + " stems; one undo takes them back).";
  };
  b.addStems = [this](const std::string& clip, const std::vector<ai::StemPart>& v, const std::string& name, std::string& said) {
    said.clear();
    song::Song* s = fArr->song();
    if (!s || s->empty() || v.empty()) return false;
    int t = 0, c = 0, first = -1;
    const bool there = !clip.empty() && s->findClip(clip, t, c);
    if (there && s->tracks[(size_t)t].frozen) { said = "Unfreeze the track first, then add the stems."; return false; }
    std::vector<song::Song::Stem> stems;
    std::string err;
    for (auto& p : v) {
      const std::string buf = s->addAudio(*p.L, *p.R, p.rate, err);
      if (!buf.empty()) stems.push_back({p.name, buf, p.color});
    }
    if (stems.empty() || !s->addStems(there ? clip : "", stems, &first)) { said = "Could not add the stems" + (err.empty() ? "." : ": " + err); return false; }
    fArr->selTrack = first;
    fArr->edited(true);
    const std::string n = std::to_string(stems.size()) + (stems.size() == 1 ? " track" : " tracks");
    said = there ? n + (stems.size() == 1 ? " takes" : " take") + " the place of " + name + ". Undo brings it back."
                 : "Added " + n + " from the song's start" + (clip.empty() ? "." : ": the clip is no longer there.") + " Undo takes " + (stems.size() == 1 ? "it" : "them") + " back.";
    return true;
  };
  b.hear = [this](const ai::StemPart& p, double at) {
    song::Engine& e = fArr->engine();
    e.previewStop();
    e.previewFrom(p.L, p.R, p.rate, at);
    return e.previewsPlayed + e.previewStops;
  };
  b.hearing = [this](int n) {
    song::Engine& e = fArr->engine();
    e.previewing();
    return e.previewsPlayed + e.previewStops == n;
  };
  b.hush = [this] { fArr->engine().previewStop(); };
  return b;
}

void AppCore::frameDone(const FrameTiming& t) {
  fStats.add(t);
  feedDock();
  fFrame->frameDone(t, fUi.stats().dirtyShare);
  fB1->frame(t, fUi.stats().dirtyShare);
  if (fVersionDue >= 0 && fUi.now() >= fVersionDue) versionTick();
}

bool AppCore::isMasterAt(int t) const { return fArr->song() && t == (int)fArr->song()->tracks.size(); }

// the channel panel beside the devices (devices/track_strip.h): what the Mixer, the arrangement and the recorder have for it
void AppCore::wireStrip() {
  dev::TrackStrip* p = fDevices->strip();
  p->screen = fArr;
  auto track = [this]() -> const song::Track* {
    const song::Song* s = fArr->song();
    const int t = fDevices->track();
    return s && t >= 0 && t < (int)s->tracks.size() ? &s->tracks[(size_t)t] : nullptr;
  };
  auto at = [this] { return fDevices->track(); };
  p->say = [this](const std::string& m) { fUi.notify(m, 1); };
  p->onRename = [this, at](const std::string& n) { if (song::Song* s = fArr->song(); s && s->renameTrack(at(), n)) fArr->edited(false); };
  // a send is turned as from a controller: its lane, the other selected tracks, one undo step and a first connection
  p->onSend = [this, track](const std::string& ret, double v, int phase) {
    const song::Track* t = track();
    if (!t) return;
    const std::string pid = "t:" + t->id + ":sd-" + ret;
    const int ti = fDevices->track();
    if (phase == 0 || phase == 3) {
      bool sends = false;
      for (auto& q : t->sends) sends |= q.first == ret && q.second > 0;
      fNewSend = !sends;
      fArr->noteKnob(pid);
      if (phase == 0) fArr->holdKnob(pid, true);
    }
    if (phase) fArr->turnKnob(pid, v);
    if (phase != 2) return;
    fArr->holdKnob(pid, false);
    if (!std::exchange(fNewSend, false) || !fArr->mixer()->opts.sendPre || v <= 0) return;
    song::Song* s = fArr->song();
    s->amendNext();
    s->setSendPre(ti, ret, true);
    fArr->edited(true);
  };
  p->onOwn = [this, track](const char* key, double v, int phase) {  // its own Gain and Width, in the same way
    const song::Track* t = track();
    if (!t) return;
    const std::string pid = "t:" + t->id + ":" + key;
    if (phase == 0 || phase == 3) fArr->noteKnob(pid);
    if (phase == 0) fArr->holdKnob(pid, true);
    if (phase) fArr->turnKnob(pid, std::string(key) == "gain" ? (v + 24) / 48 : v / 200);
    if (phase == 2) fArr->holdKnob(pid, false);
  };
  p->onSendPre = [this, at](const std::string& ret, bool pre) { if (song::Song* s = fArr->song()) { s->setSendPre(at(), ret, pre); fArr->edited(true); } };
  p->onSendOff = [this, at](const std::string& ret) { if (song::Song* s = fArr->song()) { s->removeSend(at(), ret); fArr->edited(true); } };
  p->onOut = [this, at](SkPoint q) { fArr->mixer()->outputMenu(at(), q); };
  p->onNewSend = [this, at](SkPoint q) { if (fDevices->window()) ui::openMenu(*fDevices->window(), fArr->mixer()->newReturnItems(at()), q); };
  p->input = [this, at] { return fArr->inputOf ? fArr->inputOf(at()) : std::string("1+2"); };
  p->onInput = [this, at](SkPoint q) { if (fArr->onInputMenu) fArr->onInputMenu(at(), q); };
  p->listens = [this, at] { return fArr->monitorOf ? fArr->monitorOf(at()) : -1; };
  p->onListen = [this, at](int m) { if (fArr->onMonitorPick) fArr->onMonitorPick(at(), m); };
  p->hears = [this, at] { return fArr->monitorHears && fArr->monitorHears(at()); };
  p->onListenMenu = [this, at](SkPoint q) { if (fArr->onMonitorMenu) fArr->onMonitorMenu(at(), q); };
  p->onArmMenu = [this, at](SkPoint q) { if (fArr->onArmMenu) fArr->onArmMenu(at(), q); };
  static constexpr ui::MixerStrip::Part kChecks[] = {ui::MixerStrip::Mono, ui::MixerStrip::Dim, ui::MixerStrip::Swap};
  p->checkOn = [this](int i) { return fArr->mixer()->checkOn && fArr->mixer()->checkOn(kChecks[i]); };
  p->even = [this, track] { const song::Track* t = track(); return t && fArr->song()->even.count(t->id) > 0; };
  p->onEven = [this, track] {
    const song::Track* t = track();
    song::Song* s = fArr->song();
    if (!t) return;
    const bool on = !s->even.count(t->id);
    const std::vector<double> was = s->liveVols();
    s->setEven(t->id, on);
    for (const char* v : {"a", "b"}) fEvenDone.erase(t->id + v);
    fArr->levelsNow(was);
    if (on) fUi.notify(fArr->playing() ? "Same loudness: listening to what the devices add" : "Same loudness is on. It listens while the song plays", 1);
  };
  p->onCheck = [this](int i) { if (fArr->mixer()->toggleCheck) { fArr->mixer()->toggleCheck(kChecks[i]); fArr->mixer()->valuesChanged(); } };
  fDevices->turnsDown = [this](const std::string& fx) { return fArr->signKind(fx) == song::Sign::Down; };
}

void AppCore::feedDock() {
  trainHold();
  if (auto* cpu = fArr->cpuMeter()) cpu->sample(fArr->playing());  // the sound engine's load, at most once a second
  fArr->mixer()->impactStep();  // and each channel's share, twice a second while the Mixer shows it
  // stage 9b: the shown track's levels into the meters of the dock's analysis devices (the dock skips unchanged values)
  auto meterOf = [this](int t) -> const song::Meter* {
    if (isMasterAt(t)) return &fArr->masterNow();
    return t >= 0 && (size_t)t < fArr->meters().size() ? &fArr->meters()[(size_t)t] : nullptr;
  };
  if (const song::Meter* mp = !fDevices->shows() ? nullptr : meterOf(fDevices->track())) {
    fDevices->setLive(mp->l, mp->r, mp->rms, mp->corr);
    if (isMasterAt(fDevices->track())) fDevices->strip()->setLoudness(fArr->loud.S, fArr->loud.target().lufs, fArr->loud.lra);
  }
  fDevices->eachFloat([&](int t, dev::DevicePanel& p) {
    const song::Meter* mp = p.wantsLive() ? meterOf(t) : nullptr;
    if (mp) p.setLive(mp->l, mp->r);
  });
  fDevices->setReductions([this](const std::string& id) { return fArr->reduction(id); });
  feedEqs();
  feedMeasures();
  feedReports();
  feedLevels();
  feedNotes();
  if (fArr->song()) fDevices->followSong(fArr->beatNow(), fArr->song()->tempo.bpmAt(fArr->beatNow()));
  if ((fDevices->shows() || fDevices->floats()) && fArr->song()) fDevices->updateLooks(fArr->beatNow());  // automated and modulated dials
}

// the devices whose picture shows what their engine tells of them (the Ducker, Synapse): asked for only while it can be seen
void AppCore::feedReports() {
  std::string ids;
  fDevices->eachTelling([&](const std::string& id, const auto&) { if (("," + ids + ",").find("," + id + ",") == std::string::npos) ids += (ids.empty() ? "" : ",") + id; });
  song::Engine& e = fArr->engine();
  if (ids != e.reportIds) e.wantReports(ids);
  if (ids.empty() || !e.deviceReports(fReports)) return;
  fDevices->eachTelling([&](const std::string& id, const auto& take) {
    for (auto& r : fReports) if (r.id == id && !r.v.empty()) take(r.count, r.v);
  });
}

// the level at each device in sight, for the line in its corner (devices/corner.h): with the other meters, 30 times a second
void AppCore::feedLevels() {
  song::Engine& e = fArr->engine();
  const std::string of = fDevices->levelsOf();
  if (of != e.levelsOf) e.showLevels(of);
  const double slot = std::floor(fUi.now() * 30);
  if (of.empty() || slot == fLevelSlot) return;
  fLevelSlot = slot;
  if (!e.deviceLevels(fLevels)) return;
  for (auto& l : fLevels) {
    fDevices->setLevel(of, l.id, {l.peak, l.louder, l.in, l.out});
    if (l.id == "inst" && of == fDevices->trackId()) fDevices->strip()->source(l.out, l.peak);
  }
  evenStep(of, fUi.now());
}

// "=" on the channel panel: the version that plays is heard, what goes into its devices against what comes out. It is
// matched after half a second, better after three, and stays as it is after seven, so a quiet part does not pump. New
// settings in a device: heard again.
void AppCore::evenStep(const std::string& of, double t) {
  song::Song* s = fArr->song();
  const auto it = s ? s->even.find(of) : decltype(s->even.find(of)){};
  if (!s || it == s->even.end() || it->second.dry || !fArr->playing()) { fEven.t0 = -1; return; }
  const int v = it->second.b;
  const fm::Value F = s->trackValue(s->trackIndex(of)).get("fx");
  const std::string id = of + (v ? "b" : "a");
  if (const auto d = fEvenDone.find(id); d != fEvenDone.end() && d->second.sameNode(F)) return;
  if (fEven.t0 < 0 || fEven.track != of || fEven.v != v || !fEven.fx.sameNode(F)) { fEven = {}; fEven.track = of; fEven.v = v; fEven.fx = F; fEven.t0 = t; return; }
  if (t - fEven.t0 < 1.2) return;  // the levels are about a second long: until now they told of what played before
  auto level = [&](std::string_view q) -> const song::Engine::DeviceLevel* { for (auto& l : fLevels) if (l.id == q) return &l; return nullptr; };
  const auto* in = level(fm::scene::kFrontFx);
  if (!in) in = level("inst");
  const song::Engine::DeviceLevel* out = nullptr;
  for (size_t i = F.size(); i-- > 0 && !out;) if (fm::scene::fxInScene(F.at(i), false)) out = level(F.at(i).get("id").str());
  if (!in || !out || in->out < -70 || out->out < -70) return;  // nothing plays now
  fEven.in += std::pow(10, in->out / 10);
  fEven.out += std::pow(10, out->out / 10);
  static constexpr int kAt[] = {15, 90, 210};  // 30 a second
  if (++fEven.n < kAt[fEven.told]) return;
  const double db = std::clamp(-10 * std::log10(fEven.out / fEven.in), -18.0, 18.0);
  if (++fEven.told == 3) fEvenDone[id] = F;
  if (std::fabs(db - it->second.db[v]) < 0.2) return;
  const std::vector<double> was = s->liveVols();
  it->second.db[v] = db;
  fArr->levelsNow(was);
}

// the Pro EQs that show their graph: 421Thalamus measures only those (asked again every 1.5 s, it forgets after 6)
void AppCore::feedEqs() {
  std::string ids, pre;
  std::vector<dev::DevicePanel*> shown;
  auto look = [&](dev::DevicePanel& p) {
    const std::string w = p.wantsSpectrum();
    if (w.empty()) return;
    ids += (ids.empty() ? "" : ",") + p.state().id;
    if (w == "prepost") pre += (pre.empty() ? "" : ",") + p.state().id;
    shown.push_back(&p);
  };
  if (fDevices->shows()) for (dev::DevicePanel* p : fDevices->chain()->panels()) look(*p);
  fDevices->eachFloat([&](int, dev::DevicePanel& p) { look(p); });
  song::Engine& e = fArr->engine();
  const double t = fUi.now();
  if (ids != e.eqIds || pre != e.eqPre || (!ids.empty() && t - fEqAsked > 1.5)) {
    e.eqSpectrum(ids, pre);
    fEqAsked = t;
  }
  if (ids.empty() || !e.eqSpectra(fEqGot)) return;
  for (dev::DevicePanel* p : shown)
    for (size_t i = fEqGot.size(); i-- > 0;)  // the newest one
      if (fEqGot[i].id == p->state().id) { p->picture()->setSpectrum(fEqGot[i].post, fEqGot[i].pre, fEqGot[i].moves); break; }
}

// Loudness, Meter, Spectrum and Tuner: the engine is asked for what their pictures show now, and every report goes to the
// device's gauge (devices/gauge.h), also the loudness of the ones that do not show
void AppCore::feedMeasures() {
  std::vector<song::MeasureAsk> want;
  std::vector<dev::DevicePanel*> shown;
  auto look = [&](dev::DevicePanel& p) {
    song::MeasureAsk a = p.wantsMeasure();
    if (a.id.empty()) return;
    auto view = p.state().s.find("view");
    dev::gauges().of(a.id).wantGram(view != p.state().s.end() && view->second == "sgram");
    want.push_back(std::move(a));
    shown.push_back(&p);
  };
  if (fDevices->shows()) for (dev::DevicePanel* p : fDevices->chain()->panels()) look(*p);
  fDevices->eachFloat([&](int, dev::DevicePanel& p) { look(p); });
  song::Engine& e = fArr->engine();
  if (want != e.measuring) e.measureFor(want);
  if (!e.measured(fMeasures)) return;
  for (auto& m : fMeasures) dev::gauges().of(m.id).put(m, fUi.now());
  for (dev::DevicePanel* p : shown)
    if (std::any_of(fMeasures.begin(), fMeasures.end(), [&](const song::DeviceMeasure& m) { return m.id == p->state().id; })) p->picture()->measured();
}

// the notes the shown instrument plays: its picture moves with them. The engine writes down only this one track's
void AppCore::feedNotes() {
  dev::Heard::rate = ui::MeterView::rateNow();  // the last notes ring out as smoothly as the levels fall
  song::Engine* e = &fArr->engine();
  std::string id;
  if (e && fArr->song() && fDevTrack >= 0 && fDevices->wantsNotes()) id = std::string(fArr->song()->value().get("tracks").at((size_t)fDevTrack).get("id").str());
  if (id != fNotesOf) {
    fNotesOf = id;
    if (e) e->watchNotes(id);
  }
  if (id.empty()) return;
  std::vector<song::PlayedNote> n;
  e->playedNotes(n);
  std::vector<dev::NoteIn> in;
  in.reserve(n.size());
  for (const auto& q : n) in.push_back({q.pitch, q.vel, q.seconds});
  const bool pl = fArr->playing(), stopped = fNotesPlay && !pl;
  fNotesPlay = pl;
  const song::Meter* m = (size_t)fDevTrack < fArr->meters().size() ? &fArr->meters()[(size_t)fDevTrack] : nullptr;
  std::vector<float> rep;
  const bool told = e->playedReport(rep);
  fDevices->heard(in, m ? std::max(m->l, m->r) : 0, stopped, told ? &rep : nullptr);
}

AppCore::~AppCore() {
  if (fSimilar) fSimilar->close();  // its prints are saved; a render that is still out finds nobody
  fReading.reset();  // a file still being read for the start: wait for it
  fSet.reset();      // so is the next song of the set list
  frame::axolotlHost().later = nullptr;
  ui::noticeHeard = nullptr;
  dev::pickerSettings = nullptr;
  frame::mouseToolsOf() = nullptr;
  frame::mouseKeysOf() = nullptr;
  dev::gauges().onReset = nullptr;
  frame::axolotlHost().front = nullptr;
  if (fKeys) fKeys->setHub(nullptr);  // the small Push listens to the controllers
  frame::settingNotes().erase("project.save");
  fArr->engine().whenReady({});
  song::setCortexFiles({});
  song::Song::beforeSave = nullptr;
  song::Song::afterSave = nullptr;
  song::Song::previews = nullptr;  // it reads this app's settings
  song::Song::versionsForFile = nullptr;
  rest::syncShutdown();  // task NGP8: the MIDI clock thread sends through the controllers' MIDI and reads the engine
  // stage 9b: the dock's drawer pages point into features that are siblings in the root; the root's children are
  // destroyed in an order the C++ library picks (libc++: last first), so the pages go now
  fClipDock = nullptr;
  fDevices->setClipRow(nullptr);
  fDevices->clearDrawers();
  fDevices->browserHome();  // out of its own window: the windows go below
  dropBrowserStash();
  dropBrowserSplice();
  dropBrowserFiles();
  fDevices->browser()->dropSamplesView();
  dev::setPicSample({});
  dev::setPicAudio({});
  dev::setPicModel({});
  // the plug-in windows and panels go before the engine they talk to
  for (ui::View* l : fUi.layers()) fUi.closeLayer(l);
  fUi.freeClosedLayers();  // task NGP7: closed layers wait for the next frame; a plug-in panel among them must go before fPlug
  unwireAra();
  unwirePlugs();
  fPlug.reset();
}

void AppCore::windowMoved() {
  for (ui::View* l : fUi.layers())
    if (l->describe().rfind("editor ", 0) == 0) static_cast<plug::EditorFrame*>(l)->place();
}

void AppCore::themeTrack() {  // Settings > Look > Accent follows the track
  const song::Song* s = fArr->song();
  const int t = fArr->selTrack;
  fFrame->trackColor(s && fArr->trackShown(t) && t >= 0 && t < (int)s->tracks.size() ? s->tracks[(size_t)t].color : 0);
}

void AppCore::systemLookChanged() {
  if (!fFrame) return;
  fFrame->applyLook();
  applyRates();
}

// the moves that come by themselves (the assistant's axolotl, the logo's wave, the bolt of Low latency mode): the platform
// calls back once when the next one is due, so waiting costs no frame. Behind another app nothing waits
void AppCore::nowAndThen() {
  const double clock = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
  fMoveDue = 0;
  if (fInBack || !fArr) return;
  const double in = fArr->nowAndThen(clock, !fComfort->idle());
  fMoveDue = clock + in;
  fHost.callLater(in);
}

void AppCore::timeUp() {
  if (fMoveDue > 0 && std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count() >= fMoveDue - 0.02) nowAndThen();
  if (fArr) fArr->settingsMark()->turn();
  frame::axolotlTimeUp();
  if (fComfort) fComfort->later();
  if (fDecks) fDecks->timeUp();
  if (fFiles2) fFiles2->hearLater();
}

void AppCore::appShown(bool shown) {
  if (fPlug) fPlug->setAppShown(shown);
  fInBack = !shown;
  if (shown && fComfort) nowAndThen();
  if (fFiles2) fFiles2->hear();
  if (shown && fComfort) { fComfort->input(); fComfort->apply("comfort.night"); }  // the computer may have slept past the hour
  applyRates();
  if (shown && fDecks) fDecks->front();
  if (!shown) songTick(true);
  else if (!fStartup) fFrame->checkUpdatesQuietly();  // (before the first frame the start itself looks, once the splash is gone)
}

// The plug-ins' own windows are system windows above the app. Where a menu, Settings or another window lies over one, it
// lets the app show through (Ilja, 23 Dec 2026: no black boxes; before, the plug-ins went away for as long as a menu was open).
void AppCore::plugCovered() {
  const std::vector<ui::View*> L = fUi.layers();
  for (size_t i = 0; i < L.size(); ++i) {
    if (L[i]->describe().compare(0, 7, "editor ") != 0) continue;
    std::vector<SkRect> over;
    for (size_t k = i + 1; k < L.size(); ++k)
      if (L[k] != fUi.tooltip() && L[k]->describe() != "plug-in opening" && SkRect::Intersects(L[i]->winRect(), L[k]->winRect())) over.push_back(L[k]->winRect());
    if (fUi.behindOver(L[i])) {  // the Mixer stands in front of it
      std::vector<SkRRect> mixer;
      fUi.over->covers(mixer);
      for (const SkRRect& m : mixer) if (SkRect::Intersects(L[i]->winRect(), m.rect())) over.push_back(m.rect());
    }
    static_cast<plug::EditorFrame*>(L[i])->setOver(std::move(over));
  }
}

// the devices of the selected audio clip in the dock (clipfx/dock.h)
void AppCore::wireClipDock() {
  clipfx::ClipDockHooks h;
  auto cmd = [this](const std::string& id, const char* c) { fArr->select({id}, false); fFrame->cmds.run(c); };
  h.work = [this](std::function<std::function<void()>()> w) { rest::background(*this, std::move(w)); };
  h.normalize = [this](const std::vector<std::string>& ids) { rest::normalizeClips(*this, ids, -1); };
  h.warp = [this](const std::string& id) {
    song::Song* s = fArr->song();
    if (!s) return;
    int t = 0, i = 0;
    if (!s->findClip(id, t, i)) return;
    if (!s->tracks[(size_t)t].clips[(size_t)i].warpOn) {
      if (!s->clipValue(id).get("warp").get("mp").isStr()) rest::warpAuto(*this, id);
      else if (s->setWarp(id, true, nullptr, false)) fArr->edited();
      return;
    }
    if (s->setWarp(id, false, nullptr, false)) fArr->edited();
  };
  h.warpMode = [this](const std::string& id, const std::string& m) { if (song::Song* s = fArr->song(); s && s->setWarpMode(id, m)) fArr->edited(); };
  h.warpTool = [this](const std::string& id) { rest::openWarp(*this, id); };
  h.quantize = [this](const std::string& id, double g, double a) { rest::quantizeAudio(*this, id, g, a); };
  h.pitchTool = [this, cmd](const std::string& id) {
    if (fArr->tool == ui::ArrangeScreen::Tool::Pitch) fArr->setTool(ui::ArrangeScreen::Tool::Pointer);
    cmd(id, "cpt.tool");
  };
  h.spectral = [cmd](const std::string& id) { cmd(id, "audio.spectral"); };
  h.slicer = [this](const std::string& id) { rest::openSlicer(*this, id); };
  h.hear = [this](const clipfx::Buf& b) {
    if (!b.frames()) return;
    fArr->engine().previewStop();
    fArr->engine().preview(b.ch.front(), b.ch.back(), b.sr);
  };
  h.snap = [this](double b, bool free) { return fArr->snapBeat(b, free); };
  h.key = [this](int& root, std::string& scale) { root = fArr->pianoRoll()->root; scale = fArr->pianoRoll()->scaleKey(); };
  h.track = [this] { fDevices->showClip(false); };
  h.trackFx = [this](const std::string&) {
    song::Song* s = fArr->song();
    return s && fClipTrack >= 0 ? (int)s->value().get("tracks").at((size_t)fClipTrack).get("fx").size() : 0;
  };
  fFrame->prefs.define("clip.dockState", frame::Json(std::string()));
  h.save = [this](const std::string& json) { fFrame->prefs.set("clip.dockState", frame::Json(json)); };
  auto row = std::make_unique<clipfx::ClipDock>(fClipFx, std::move(h));
  row->setKept(fFrame->prefs.text("clip.dockState"));
  fClipDock = static_cast<clipfx::ClipDock*>(fDevices->setClipRow(std::move(row)));
}

// which clip the dock shows: the one it shows while that stays selected, else the first audio clip of the selection.
// A clip picked anew brings its devices up, as in the old app; the switch stays as the user left it otherwise
void AppCore::syncClipDock() {
  if (!fClipDock) return;
  song::Song* s = fArr->song();
  std::string id;
  int track = -1;
  const song::Clip* clip = nullptr;
  if (s) {
    for (const std::string& q : fArr->selected()) {
      int t = 0, i = 0;
      if (!s->findClip(q, t, i) || s->tracks[(size_t)t].clips[(size_t)i].midi) continue;
      if (clip && q != fClipDock->clipId()) continue;
      id = q; track = t; clip = &s->tracks[(size_t)t].clips[(size_t)i];
    }
  }
  const bool fresh = id != fClipDock->clipId();
  if (!fresh && track == fClipTrack && (!clip || clip->name == fClipShown)) return;
  fClipTrack = track;
  fClipShown = clip ? clip->name : "";
  fDevices->setClip(clip ? (clip->name.empty() ? "Audio clip" : clip->name) : "", clip ? s->tracks[(size_t)track].name : "");
  if (!fresh) return;
  fClipDock->show(id);
  if (clip) fDevices->showClip(true);
}

void AppCore::showDevices(bool on) {
  if (!on && fDevices->choosing()) fDevices->closeBrowser();  // hiding = cancel
  fDevicesOn = on;
  if (on) fDevices->setFolded(false);
  fDevices->setHidden(!on || fArr->hidden());
  fUi.invalidateAll();
}

void AppCore::showArrangement(bool on) {
  if (fNoSong) on = false;
  fArr->setHidden(!on);
  if (fArrBottom) fArrBottom->setHidden(!on);
  if (fOver) fOver->setHidden(!on);
  fDevices->setHidden(!on || !fDevicesOn);
  if (fGalleryRoot) fGalleryRoot->setHidden(on || fNoSong);
  fUi.invalidateAll();
}

bool AppCore::openSong(const std::string& p) {
  noteTab();
  for (int i = 0; i < (int)fTabs.size(); ++i) {  // open already: its tab (an unchanged one on screen is read again)
    if (fTabs[i].path != p || p.empty()) continue;
    if (i != fTab) { fSessionLive = true; return switchTab(i); }
    if (fTabs[i].dirty) { fUi.notify("“" + fTabs[i].name + "” is open already, with unsaved changes", 0); return true; }
    fTabs[i].blank = true;  // read into the same tab
    fArr->song()->path.clear();
  }
  showArrangement(true);
  std::string err;
  fSessionLive = true;
  if (!inNewTab([&] { return fArr->open(p, err); })) {
    if (!err.empty()) fUi.notify("This song " + err, 3);
    if (fArr->song() && fArr->song()->path.empty() && !fTabs.empty()) fArr->song()->path = fTabs[fTab].path;  // still the old one
    return false;
  }
  return true;
}

bool AppCore::newSong(const std::string& key, double bpm) {
  showArrangement(true);
  std::string err;
  const bool ok = inNewTab([&] {
    if (key.rfind(tpl::kMine, 0) == 0)  // one of your own: it opens as a new song, the template's file stays as it is
      return fArr->open(fHost.settingsDir() + "/templates/" + key.substr(3), err, [](song::Song& s) { s.name = "Untitled"; s.path.clear(); });
    auto s = std::make_unique<song::Song>();
    return s->openValue(tpl::builtin(key, bpm), "Untitled") && fArr->openSong(std::move(s));
  }, key.empty());
  if (!err.empty()) fUi.notify("The template " + err, 3);
  return ok;
}

bool AppCore::newDefault() {
  const std::string key = fFrame->prefs.text("project.newTemplate");
  double bpm = 120;
  for (auto& t : frame::builtinTemplates()) if (t.key == key) bpm = t.bpm;
  std::error_code ec;
  if (key.rfind(tpl::kMine, 0) == 0 && !std::filesystem::exists(std::filesystem::u8path(fHost.settingsDir() + "/templates/" + key.substr(3)), ec))
    fFrame->prefs.set("project.newTemplate", frame::Json(std::string()));  // its file is gone
  else if (newSong(key, bpm)) {
    fFrame->session.project.clear();
    fSessionLive = true;
    noteSession();
    return true;
  }
  if (!newSong("")) return false;
  fSessionLive = true;
  noteSession();
  return true;
}

// the Browser needs the devices only when it opens over them: beside the song and as a window it stands on its own
void AppCore::browserRoom() {
  const bool aside = fDevices->browserStandsAside();
  if (aside ? !fArr->hidden() : !fDevices->hidden()) return;
  if (!fArr->song()) return;
  if (!aside) fDevicesOn = true;
  showArrangement(true);
}

// The Browser beside the song (Ilja, 25 Dec 2026, BR2; left or right, 26 Dec): the tracks, the devices and the Mixer move over by its width.
// It reaches down to the transport bar, so the devices stand beside it.
void AppCore::placeSide() {
  if (!fArr || !fOver) return;
  const float w = !fArr->hidden() ? fDevices->sideWidth() : 0;
  const bool right = fDevices->browserRight();
  const bool over = ui::glassPart("browser");  // glass: over the song, which stays where it is
  fArr->setSideRoom(over ? 0 : w, right);
  bool beside = w > 0 && fDevices->parent() == fArrBottom && !fDevices->hidden();
  if (beside)  // the first in the foot, or the panel would end above what stands over them
    for (auto& k : fArrBottom->children()) {
      if (k.get() == fDevices) break;
      if (!k->hidden() && k->frame().height() > 0) beside = false;
    }
  const float in = beside && !over ? w / fArrBottom->fitScale() : 0;
  const bool turned = right != fSideRight;
  fSideRight = right;
  if (in != fSideIn || turned) {
    fSideIn = in;
    YGNodeStyleSetMargin(fDevices->node(), YGEdgeLeft, right ? 0 : in);
    YGNodeStyleSetMargin(fDevices->node(), YGEdgeRight, right ? in : 0);
    fDevices->relayout();
  }
  if (w != fSideW || turned) {
    fSideW = w;
    YGNodeStyleSetPosition(fOver->node(), YGEdgeLeft, right ? 0 : w);
    YGNodeStyleSetPosition(fOver->node(), YGEdgeRight, right ? w : 0);
    fOver->relayout();
    fUi.invalidateAll();
  }
  if (over && w > 0) {
    const SkRect at = fArr->sideRoom()->parent()->winRect();
    const float h = std::floor(at.height() + (beside ? fDevices->frame().height() * fArrBottom->fitScale() : 0));
    static_cast<SideOver*>(fSideOver)->place(SkRect::MakeXYWH(right ? at.right() - w : at.left(), at.top(), w, h));
    fDevices->setSideHeight(h);
  }
  if (fSideOver->hidden() != !(over && w > 0) || (turned && over && w > 0)) {
    fSideOver->setHidden(!(over && w > 0));
    if (over && w > 0) static_cast<SideOver*>(fSideOver)->come(fDevices->browser(), right);
  }
  if (!over && w > 0) fDevices->setSideHeight(std::floor(fArr->sideRoom()->frame().height() + (beside ? fDevices->frame().height() * fArrBottom->fitScale() : 0)));
}

void AppCore::showBrowserTab(int tab) {
  const auto t = (dev::BrowserDrawer::Tab)tab;
  dev::BrowserDrawer* B = fDevices->browser();
  if (fDevices->browserShows() && B->tab() == t) { fDevices->closeBrowser(); return; }
  browserRoom();
  fDevices->openBrowser(B->instMode());
  B->showTab(t);
}

// the user's samples in the Browser: their own tab, and those with a star or a colour in the tabs of what is marked
void AppCore::browserSounds() {
  smp::SamplesFeature* F = fSamples;
  dev::BrowserDrawer* B = fDevices->browser();
  auto page = std::make_unique<smp::SampleBrowser>(F->lib, F->sampleHost, true, &F->sound);
  smp::SampleBrowser* P = page.get();
  P->onMarks = [B] { B->marksChanged(); };
  F->onFolder = [this, B, P](const std::string& dir, bool open) {
    if (open && !(fDevices->browserShows() && B->tab() == dev::BrowserDrawer::Samples)) showBrowserTab(dev::BrowserDrawer::Samples);
    P->showFolder(dir);
  };
  auto color = [](int tag) { return tag ? dev::kTagColors[tag - 1] : 0u; };
  auto bits = [color](const smp::Sample& s) {
    unsigned b = 0;
    for (int t = 1; t <= dev::kTags; ++t) if (s.has(color(t))) b |= dev::tagBit(t);
    return b;
  };
  auto setTags = [F, color](const std::string& p, unsigned b) { for (int t = 1; t <= dev::kTags; ++t) F->lib.putColor(p, color(t), b & dev::tagBit(t)); };
  P->tagMenu = [B, P, bits, setTags](const smp::Sample& s) {
    return B->tagItems(bits(s), [P, setTags, p = s.path](unsigned b) { setTags(p, b); P->marked(); });
  };
  auto hear = [this, F](const std::string& path, bool add) {
    smp::Sample s;
    std::string why;
    if (!F->lib.get(path, &s)) return;
    if (add ? !F->sampleHost.insert(s, &why) : !F->sampleHost.preview(s, 1, &why)) fUi.notify(why.empty() ? "That did not work" : why, 2);
    else if (add) fUi.notify(why, 1);
  };
  B->sounds.list = [F, color, bits](bool fav, int tag) {
    std::vector<dev::BrowseItem> v;
    for (auto& s : fav || tag ? F->lib.allMarked(fav, color(tag)) : F->lib.all()) {
      dev::BrowseItem it;
      it.kind = dev::BrowseItem::Sound;
      it.path = it.key = s.path;
      it.name = s.name;
      it.sub = s.a.kind;
      it.find = s.name + " " + s.folder + " " + s.a.kind;
      for (auto& t : s.tags) it.find += " " + t;
      for (auto& ch : it.find) ch = (char)std::tolower((unsigned char)ch);
      it.peaks = s.a.peaks;
      it.fav = s.fav;
      it.tags = bits(s);
      v.push_back(std::move(it));
    }
    return v;
  };
  B->sounds.count = [F, color](bool fav, int tag) { return F->lib.marked(fav, color(tag)); };
  B->sounds.setFav = [F](const std::string& p, bool on) { F->lib.setFav(p, on); };
  B->sounds.setTags = setTags;
  B->sounds.clearTag = [F, color](int tag) { F->lib.clearColor(color(tag)); };
  B->sounds.hear = [hear](const std::string& p) { hear(p, false); };
  B->sounds.add = [hear](const std::string& p) { hear(p, true); };
  B->sounds.drag = [this](const std::string& p, const std::string& name, int phase, SkPoint win) { soundDrag(p, name, phase, win); };
  P->onDrag = [this](const smp::Sample& s, int phase, SkPoint win) { soundDrag(s.path, s.name, phase, win); };
  B->sounds.shown = [P] { P->refresh(); };
  P->tagBits = bits;
  B->setSamplesView(std::move(page));
  B->onSlim(dev::BrowserDrawer::Samples, [P](bool on) { P->setSlim(on); });
  B->join(dev::BrowserDrawer::Samples, P->viewSwitch(), [P](const dev::BrowseLook& l) { P->setLook(l); });
  B->samplesSearch = [P] { return P->searchField(); };
  B->marksChanged();
}

void AppCore::setDecks(std::unique_ptr<decks::DeckSystem> s) {
  fDecks.reset();
  decks::Actions::App a;
  a.cmds = &fFrame->cmds;
  a.model = fCtlModel.get();
  a.follow = &fCtl->hub().follow();
  a.arr = fArr;
  a.notes = [this] { return ease::noteEditorHasKeys(*this); };
  a.now = [] { return decks::Decks::clock(); };
  fDecks = std::make_unique<decks::Decks>(*fFrame, fUi, std::move(a), std::move(s), [this] { fHost.wakeFromThread(); }, [this](const std::string& name) { return fHost.programRuns(name); }, [this](double s) { fHost.callLater(s); });
  decks::decksOf() = fDecks.get();
}

void AppCore::engineReady() {
  if (auto* a = arrangement()) { a->engine().poll(); a->stepExtras(fUi.now()); if (fSet) fSet->frame(); noteAwake(); }
  if (fAi) fAi->jobs.pump();  // the training helper said something
  if (fPics) fPics->pump();
  if (fDecks) fDecks->pump();  // a key of a macro device
  if (fPresets) fPresets->pump();
  if (fSamples) fSamples->sound.pump();  // the words of a search were read
  placesPump();  // a folder is read, a song's tracks are known
  splicePump();  // Splice answered
}

void AppCore::noteAwake() {
  const bool on = fArr && (fArr->playing() || (fFiles2 && fFiles2->recording()));
  if (on != fAwake) fHost.keepAwake(fAwake = on);
}

bool AppCore::needsFrame(double now) const { return fUi.needsFrame(now); }

bool AppCore::prepare(int widthPx, int heightPx, float scale, double now) {
  if (fB1) fB1->frameBegins();
  fScale = scale;
  fDrawnAt = now;
  // The frame-rate read-out asks for no frame of its own (until 24 Dec 2026 it had every display frame presented: on a
  // still screen that was 240 pictures a second for its number alone, and benchmark B1 counted them). It is drawn with
  // every frame that is presented anyway, and a frame nothing changed in is a frame kept up with.
  if (fStartup) fUi.presentNext();
  if (fArr) fArr->stepExtras(now);
  noteAwake();
  if (fComfort) fComfort->frame();
  if (fUi.zoom() != fTopZoom) placeWindowTop();
  if (fUi.prepare(widthPx, heightPx, scale, now)) return true;
  plugCovered();
  feedDock();
  if (fVersionDue >= 0 && now >= fVersionDue) versionTick();
  return false;
}

void AppCore::draw(SkCanvas* c, int widthPx, int heightPx, float scale, double now, bool full) {
  fScale = scale;
  fDrawnAt = now;
  fViewW = widthPx / scale;
  fViewH = heightPx / scale;
  if (fArr) fArr->stepExtras(now);
  if (fSet) fSet->frame();
  noteAwake();
  if (fUi.zoom() != fTopZoom) placeWindowTop();
  fUi.draw(c, widthPx, heightPx, scale, now, full);
  if (fUi.zoom() != fTopZoom) placeWindowTop();  // a small window took a smaller interface: the next frame
  if (fKeys && fKeys->sizedFor() != fUi.size()) fKeys->refresh();  // a smaller window or a bigger interface: it stays inside
  plugCovered();
  if (fStartup) {  // the first frame exists: now the app frame may open its windows
    fStartup = false;
    // the app opens on the DAW, never on the widget gallery: an empty song now, the restored project or the
    // start screen's pick replaces it (the gallery stays in View > Widget Gallery for the toolkit tests)
    if (!fArr->song()) newSong("");
    fFrame->showStartup();
    if (fFiles2) fFiles2->autoImportFromElectron();  // task NUI16: the old app's hand-over, once
  }
  if (hudVisible()) {
    if (now - fHudFpsT > 0.25 || now < fHudFpsT) {  // a number that can be read: 4 a second
      const double iv = fStats.avgInterval(60);
      fHudFps = iv > 0 ? 1000.0 / iv : 0;
      fHudFpsT = now;
    }
    const ui::DrawStats& d = fUi.stats();
    HudInfo hi{fHost.backendName(), fHost.displayHz(), shapeCount(), animating(), scale, widthPx, heightPx};
    hi.dirtyShare = d.dirtyShare;
    hi.dirtyRects = d.dirtyRects;
    hi.views = d.viewsPainted;
    hi.shapesShown = fG.shapes && fG.shapes->shown();
    c->save();
    c->scale(scale, scale);
    if (hudSimple()) drawHudSimple(c, fText, fHudFps, hudBox());
    else drawHud(c, fText, fStats, hi, hudBox());
    c->restore();
  }
}

SkRect AppCore::hudBox() const { return hudRect(hudSimple(), fHudPlaced ? &fHudAt : nullptr, fViewW, fViewH); }

bool AppCore::hudPointer(const PointerEvent& e) {
  if (!hudVisible()) { fHudDrag = false; return false; }
  const SkRect r = hudBox();
  if (fHudDrag) {
    if (e.kind == PointerEvent::Move) {
      fHudAt = {e.x - fHudGrab.x(), e.y - fHudGrab.y()};
      fHudPlaced = true;
      const SkRect n = hudBox();
      fHudAt = {n.x(), n.y()};
      fUi.invalidateWin(SkRect::MakeXYWH(0, 0, 1, 1));  // the read-out is drawn over the finished picture: any frame moves it
    } else if (e.kind == PointerEvent::Up) {
      fHudDrag = false;
      if (fHudPlaced) fFrame->prefs.set("performance.hudPos", frame::Json::object().set("x", (double)fHudAt.x()).set("y", (double)fHudAt.y()));
    }
    return true;
  }
  if (e.kind == PointerEvent::Leave || fUi.captured() || fUi.movingLayer() || !r.contains(e.x, e.y)) return false;
  if (e.kind == PointerEvent::Move) {  // nothing under it lights up
    PointerEvent l = e;
    l.kind = PointerEvent::Leave;
    fUi.pointer(l);
    return true;
  }
  if (e.kind != PointerEvent::Down) return true;
  auto style = [this](const char* s) { fFrame->prefs.set("performance.hudStyle", frame::Json(std::string(s))); };
  if (e.button == 1) {
    std::vector<ui::MenuItem> m(4);
    m[0].label = "Only the frame rate"; m[0].check = true; m[0].checked = hudSimple(); m[0].run = [style] { style("simple"); };
    m[1].label = "Everything"; m[1].check = true; m[1].checked = !hudSimple(); m[1].run = [style] { style("full"); };
    m[2].label = "-";
    m[3].label = "Hide"; m[3].run = [this] { fFrame->prefs.set("performance.hud", frame::Json(false)); };
    ui::openMenu(fUi, std::move(m), {r.left() / fUi.zoom(), (r.bottom() + 4) / fUi.zoom()});
  } else if (e.button == 0 && e.clicks == 2) {
    style(hudSimple() ? "full" : "simple");
  } else if (e.button == 0) {
    fHudDrag = true;
    fHudGrab = {e.x - r.x(), e.y - r.y()};
  }
  return true;
}

void AppCore::pointer(const PointerEvent& e) {
  fComfort->input();
  if (fArr) fArr->acted(fUi.now());
  if (fArr && e.kind == PointerEvent::Down) fArr->picLand();  // the zoom into a clip gives way at once
  if (heldPointer) heldPointer(e, false);
  if (!hudPointer(e)) fUi.pointer(e);
  if (heldPointer) heldPointer(e, true);
  if (fArr) fArr->mapPointer(e);
  if (fVersionDue >= 0) { fUi.presentNext(); fHost.requestFrame(); }  // the Time Machine's version is made after a frame
  if (e.kind == PointerEvent::Up) syncClipDock();
}
void AppCore::scroll(const ScrollEvent& e) {
  fComfort->input();
  if (fArr) { fArr->acted(fUi.now()); fArr->picLand(); }
  fUi.scroll(e);
}

void AppCore::pinch(const PinchEvent& e) {
  fComfort->input();
  if (fArr) fArr->picLand();
  // trackpad pinch: the same path as Ctrl + wheel, to whatever is under the pointer (the shape test zooms)
  ScrollEvent s;
  s.x = e.x;
  s.y = e.y;
  s.dy = -std::log(std::max(0.01f, e.scale)) / 0.01f;
  s.mods = kCtrl | (e.mods & (kShift | kAlt)) | (e.mods & kCtrl ? kCmd : 0);  // kCmd here = Control is held (ArrangeScreen::zoomBy)
  s.pinch = true;
  s.precise = true;
  fUi.scroll(s);
}

void AppCore::capsLock(bool lit) { if (fKeys) fKeys->capsLock(lit && !fNoSong); }

// While Live is on 1 to 9 play the parts and 0 is the Fill for as long as it is held, unless something is typed or asked, or the
// note editor has the keyboard (there they are its tools)
bool AppCore::partKey(const KeyEvent& e) {
  if (e.key == Key::Num0 && fFillKey && (!e.down || e.repeat)) {  // the Fill is held
    if (!e.down) { fFillKey = false; if (fArr) fArr->setFill(false); }
    return true;
  }
  if (!partsLive || !e.down || e.repeat || e.mods || e.key < Key::Num0 || e.key > Key::Num9 || fUi.keyCapture) return false;
  if (!fArr || fArr->hidden() || !fArr->song() || !fArr->livePlay().on() || fUi.dialogOpen()) return false;
  if (e.key == Key::Num0 && fArr->song()->liveFill().empty()) return false;  // no Fill yet: 0 stays what it is
  if (const ui::View* f = fUi.focused()) {
    if (f->typing()) return false;
    for (; f; f = f->parent()) if (f == fArr->pianoRoll()) return false;
  }
  if (e.key == Key::Num0) {
    if (fArr->fillOn()) return true;
    fFillKey = fFrame->cmds.run("live.fill");
    return true;
  }
  return fFrame->cmds.run("live.part." + std::to_string((int)e.key - (int)Key::Num1 + 1));
}

void AppCore::key(const KeyEvent& ev) {
  KeyEvent e = ev;
  fComfort->input();
  if (fFillKey && !e.down && partKey(e)) return;
  // the keyboard piano plays before the shortcuts, except while text is typed or a question is open; releases always reach it
  const bool typing = (fUi.focused() && fUi.focused()->typing()) || fUi.dialogOpen();
  bool toPiano = fKeys && !fUi.keyCapture && (!e.down || !typing);
  if (toPiano && e.down) {
    if (fKeys->shiftRuns(e)) { e.mods &= ~kShift; toPiano = false; }  // the user lets Shift + a key be that key's shortcut
    else if (fKeys->owns(e)) {  // before the tools on a held key, too
      // the letter that switches the piano on (M, as in Ableton Live) is a note now: with Shift it switches it off
      if ((e.mods & kShift) && !e.repeat) {
        KeyEvent plain = e;
        plain.mods &= ~kShift;
        for (const KeyEvent& k : {e, plain})
          if (const frame::CommandDef* c = fFrame->cmds.hit("", k); c && c->id == "keyboard.play") { fFrame->cmds.run(c->id); return; }
      }
      fKeys->keyEvent(e);
      return;
    }
  }
  if (fUi.keyButton(e)) { syncClipDock(); return; }
  if (heldKey && heldKey(e)) return;
  if (toPiano && fKeys->keyEvent(e)) return;
  if (partKey(e)) return;  // Live is on: 1 to 9 are the parts of the song
  const bool used = fUi.key(e);
  if (e.down) syncClipDock();
  if (used) return;
  if (fArr) fArr->acted(fUi.now());
  // nothing has the keyboard and no window is open: the arrangement takes the key
  if (e.down && !fUi.focused() && !fUi.topLayer() && !fArr->hidden() && fArr->key(e)) { syncClipDock(); return; }
  if (!e.down || !(e.mods & kPrimary)) {
    if (e.down && e.key == Key::F11) command(Command::FullScreen);
    return;
  }
  // the toolkit test screens: only in test builds (Ilja 21 Dec), keys kept for the gallery/web checks
  // (with Alt and Shift: Cmd/Ctrl+1 and 2 alone are the grid keys, as in Ableton Live)
  const bool sh = e.mods & kShift, both = sh && (e.mods & kAlt);
  if (e.key == Key::Num1 && both) { command(Command::ShowGallery); return; }
  if (e.key == Key::Num2 && both) { command(Command::ShowShapes); return; }
  if (e.key == Key::P && !sh && fGalleryRoot) { command(Command::ToggleAnimation); return; }
  if (e.key == Key::Plus && sh) { command(Command::MoreShapes); return; }
  if (e.key == Key::Minus && sh) { command(Command::FewerShapes); return; }
  if (e.key == Key::Q && !keyUsed(Key::Q, e.mods & (kShift | kAlt | kCtrl | kCmd))) command(Command::Quit);  // FL Studio's Ctrl+Q quantizes
}

void AppCore::keysLost() {
  fUi.keysLost();  // the press in the hand first: it ends with the tool it began with
  if (heldLost) heldLost();
  if (std::exchange(fFillKey, false) && fArr) fArr->setFill(false);
}

void AppCore::text(const TextEvent& e) {
  if (heldText && heldText()) return;  // the letter of a key that is held for its tool
  fUi.text(e);
}

void AppCore::filesDropped(const std::vector<std::string>& paths, float x, float y) {
  fFiles = paths;
  const bool none = fNoSong;
  if (fDevices && fAi && fDevices->trainAt(SkPoint::Make(x / fUi.zoom(), y / fUi.zoom()))) {  // Cortex's Train page: recordings
    for (const std::string& p : paths) fAi->trainer.add(p);
    return;
  }
  if (setListTakes(*this, paths, x / fUi.zoom(), y / fUi.zoom())) return;
  if (paths.size() == 1 && frame::onThemePage(SkPoint::Make(x / fUi.zoom(), y / fUi.zoom())) && fFrame->themePicture(paths[0])) return;
  auto sound = [](const std::string& p) {  // never a song: no "damaged song" message for it
    std::string x = std::filesystem::path(p).extension().string();
    for (char& c : x) c = (char)std::tolower((unsigned char)c);
    for (const char* k : {".wav", ".wave", ".flac", ".aif", ".aiff", ".mp3", ".m4a", ".ogg"}) if (x == k) return true;
    return false;
  };
  if (fDevices && !paths.empty() && (sound(paths[0]) || dev::canvasPhotoFile(paths[0])) && fDevices->canvasDrop(SkPoint::Make(x / fUi.zoom(), y / fUi.zoom()), paths[0])) return;
  if (fDevices && !paths.empty() && sound(paths[0]) && fDevices->castDrop(SkPoint::Make(x / fUi.zoom(), y / fUi.zoom()), paths[0])) return;  // Ballistic's picture: a cast
  for (const std::string& p : paths)
    if (!sound(p) && openSong(p)) { fFrame->session.project = p; fFrame->session.addRecent(p); return; }
  if (!paths.empty() && !fArr->hidden() && fArr->takesReference(SkPoint::Make(x / fUi.zoom(), y / fUi.zoom()))) {  // the Master row, the Map, the Mixer
    fArr->onReference(paths);
    return;
  }
  if (!fArr->hidden() && fArr->song()) {  // stage 16: audio files dropped on the arrangement go in at the playhead
    // on the track row and the snapped beat under the pointer (task NGP2), below the last track on a new one, else at the playhead
    const SkPoint at = SkPoint::Make(x / fUi.zoom(), y / fUi.zoom());  // window points, as pointer events
    int track = fArr->selTrack;
    double beat = fArr->cursor();
    midiwin::Hub::DropSpot d;
    if (midiwin::hub().dropAt) d = midiwin::hub().dropAt(at);
    ui::ArrTimeline* tl = fArr->timeline();
    if (d.ok) { track = d.track; beat = d.beat; }
    else if (tl && !tl->hidden() && tl->winRect().contains(at.x(), at.y())) {
      const auto& V = fArr->view();
      track = -1;
      beat = fArr->landBeat(V.x0 + (at.x() - tl->winRect().left()) / V.ppb);
    }
    std::vector<std::string> audio;
    for (const std::string& p : paths) {
      std::string low = p;
      for (char& c : low) c = (char)std::tolower((unsigned char)c);
      for (const std::string e : {".wav", ".wave", ".flac", ".mp3", ".aif", ".aiff", ".m4a", ".ogg"})
        if (low.size() > e.size() && low.compare(low.size() - e.size(), e.size(), e) == 0) { audio.push_back(p); break; }
    }
    if (!audio.empty()) { rest::addAudioFiles(*this, std::move(audio), track, beat); return; }
  }
  if (none) {
    if (!paths.empty() && sound(paths[0])) fUi.notify("Make or open a project first, then drop the sound in it", 0);
    return;
  }
  if (!paths.empty()) fFrame->session.addRecent(paths[0]);
  std::string s = "Dropped " + std::to_string(paths.size()) + " file(s): ";
  for (size_t i = 0; i < paths.size() && i < 3; ++i) s += (i ? ", " : "") + paths[i];
  if (fG.files) fG.files->setText(s);
  fUi.notify(s, 1);
}

void AppCore::command(Command c, bool byKey) {
  if (!menuEnabled(c)) return;
  if (fUi.keyCapture)  // the shortcuts window waits for a key: the menu bar's key goes there, it runs nothing
    for (const MenuItem& it : menuItems(menusNow()))
      if (it.cmd == c && it.key != Key::Unknown) {
        fUi.key({true, false, it.key, kPrimary | (it.shiftShortcut ? kShift : 0u) | (it.altShortcut ? kAlt : 0u)});
        return;
      }
  // the focused field does the edit; with nothing focused, the arrangement
  auto edit = [this](Key k) {
    const KeyEvent e{true, false, k, kPrimary};
    if (!fUi.key(e) && !fUi.focused() && !fArr->hidden()) fArr->key(e);
  };
  // a focused field other than the arrangement takes Undo / Redo itself
  auto editField = [this](Key k, uint32_t mods) {
    ui::View* f = fUi.focused();
    if (!f || f == fArr || fArr->hidden()) return false;
    if (!f->typing() && ease::keySetOn(*this)) return false;  // that key can be another command there: the menu means this one
    return fUi.key({true, false, k, kPrimary | mods});
  };
  if (c >= Command::FirstById) {
    if (const char* id = menuCommand(c)) {
      const frame::Registry& R = fFrame->cmds;
      const frame::CommandDef* d = byKey ? R.find(id) : nullptr;
      if (!d || !R.keyMeans || !R.keyMeans(*d)) fFrame->cmds.tap(id);
    }
    return;
  }
  switch (c) {
    case Command::OpenFile: fFrame->cmds.run("file.open"); break;
    case Command::Settings: fFrame->cmds.tap("app.settings"); break;
    case Command::Palette: fFrame->cmds.tap("app.palette"); break;
    case Command::StartScreen: fFrame->cmds.tap("file.start"); break;
    case Command::TimeMachine: fFrame->cmds.tap("project.timeMachine"); break;
    case Command::BringBack: fFrame->cmds.run("project.openAutosave"); break;
    case Command::SaveTemplate: fFrame->cmds.run("project.saveTemplate"); break;
    case Command::Performance: fFrame->cmds.tap("view.performance"); break;
    case Command::Benchmark: fFrame->cmds.run("help.benchmark"); break;
    case Command::BenchmarkTrace: fFrame->cmds.run("help.benchmarkTrace"); break;
    case Command::CheckUpdates: fFrame->cmds.tap("help.checkUpdates"); break;
    case Command::About: fFrame->cmds.tap("app.about"); break;
    case Command::Cut: edit(Key::X); break;
    case Command::Copy: edit(Key::C); break;
    case Command::Paste: edit(Key::V); break;
    case Command::SelectAll: edit(Key::A); break;
    case Command::ToggleHud: fFrame->cmds.run("view.hud"); break;
    case Command::ToggleAnimation:
      if (!fG.shapes) break;
      fG.shapes->playing = !fG.shapes->playing;
      fG.shapes->start();
      break;
    case Command::ShowGallery: if (!fGalleryRoot) break; showArrangement(false); fG.tabs->select(0); break;
    case Command::ShowShapes: if (!fGalleryRoot) break; showArrangement(false); fG.tabs->select(3); fG.shapes->start(); break;
    case Command::ShowArrangement: fFrame->cmds.run("view.arrangement"); break;
    // arrangement edits (stage 7); a focused text field keeps its own undo / clipboard keys
    case Command::Undo: if (!editField(Key::Z, 0)) fArr->undo(); break;
    case Command::Redo: if (!editField(Key::Z, kShift)) fArr->redo(); break;
    case Command::Save:  // a new song has no file yet: Save asks where, like Save As
      if (fArr->song() && fArr->song()->path.empty()) fFrame->cmds.run("file.saveAs");
      else fArr->save();
      break;
    case Command::SaveAs: fFrame->cmds.run("file.saveAs"); break;
    case Command::Export: fFrame->cmds.tap("file.export"); break;
    case Command::ImportAudio: fFrame->cmds.run("arr.placeAudio"); break;
    case Command::Duplicate:
      if (ease::keySetOn(*this) && ease::noteEditorHasKeys(*this)) fFrame->cmds.run("note.duplicate");
      else if (!editField(Key::D, 0)) fArr->duplicateSelection();
      break;
    case Command::Delete:  // the note editor or a text field deletes its own things
      if (fUi.focused() && fUi.focused() != fArr && !fArr->hidden() && fUi.key({true, false, Key::Delete, 0})) break;
      fArr->deleteSelection();
      break;
    case Command::SplitAtPlayhead: fFrame->cmds.run("clip.split"); break;  // with a time range: at its edges (ease/daw_keys.cpp)
    case Command::Glue: fArr->glueSelection(); break;
    case Command::NextTheme: fFrame->cmds.run("view.themeNext"); break;
    case Command::ZoomIn: fFrame->cmds.run("view.zoomIn"); break;
    case Command::ZoomOut: fFrame->cmds.run("view.zoomOut"); break;
    case Command::ZoomReset: fFrame->cmds.run("view.zoomReset"); break;
    case Command::MoreShapes: if (!fG.shapes) break; fG.shapes->scene().setCount(std::min(shapeCount() + 1000, 50000)); fG.shapes->invalidate(); break;
    case Command::FewerShapes: if (!fG.shapes) break; fG.shapes->scene().setCount(std::max(shapeCount() - 1000, 0)); fG.shapes->invalidate(); break;
    case Command::FullScreen: fHost.toggleFullScreen(); break;
    case Command::Minimize: fHost.minimize(); break;
    case Command::Quit: fFrame->cmds.run("app.quit"); break;
    default: break;
  }
}

}  // namespace fn
