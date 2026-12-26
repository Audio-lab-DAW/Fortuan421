// Fortuan Native (task NUI stage 9): the devices dock (dock.h).
#include "core/ui/glass_windows.h"
#include "core/ui/win_tab.h"
#include "core/ui/flat.h"
#include "devices/pic_controls.h"
#include "devices/dice_window.h"
#include "devices/melt_places.h"
#include "devices/main_dials.h"
#include "devices/note_lengths.h"
#include "devices/dock.h"
#include "devices/quick_add.h"
#include "devices/sketch_picker.h"
#include "devices/plug_pics.h"

#include "devices/canvas_paper.h"
#include "frame/store.h"
#include "devices/train_box.h"
#include "devices/plug_face.h"
#include "devices/drum_pads.h"

#include "devices/track_pick.h"

#include <random>
#include <chrono>
#include <sstream>

#include "devices/dev_mods.h"
#include "devices/mods.h"
#include "song/mod_dials.h"
#include "devices/song_link.h"
#include "scene.h"
#include "song/fx_groups.h"
#include "song/knobs.h"
#include "song/pad_slide.h"
#include "song/song.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"
#include "yoga/Yoga.h"

namespace fn::dev {
using namespace fn::ui;

namespace {
std::string newId(const char* p) {
  static unsigned n = 0;
  auto t = std::chrono::steady_clock::now().time_since_epoch().count();
  return std::string(p) + std::to_string((unsigned long long)(t / 1000) % 100000000ULL) + "_" + std::to_string(++n);
}
}  // namespace

namespace {
// the row over the panel: only its button (and the Clip | Track switch) lie over the arrangement, the rest lets it through
class OverBar : public View {
 public:
  void paint(SkCanvas* c, const Ctx& x) override {
    for (auto& k : children()) {
      const Label* l = k->asLabel();
      if (k->hidden() || k->frame().width() < 1 || (l && l->text().empty())) continue;
      SkPaint p;
      p.setAntiAlias(true);
      p.setColor(pageC(0xff17181d));
      const SkRect r = l || k->children().size() > 1 ? k->frame().makeOutset(6, 3) : k->frame();
      c->drawRRect(cornered(r, 6), p);
    }
  }
  bool hitSelf(SkPoint) const override { return false; }
};
}  // namespace

DevicesDock::DevicesDock() {
  song::fxIsNote = [](const fm::Value& f) {
    const DeviceDef* d = Catalog::get().fx(std::string(f.get("type").str()));
    return d && d->midi;
  };
  clips = true;
  lightRoom = true;
  fHost.changed = [this](const DeviceState& s, const std::string& k) { changed(s, k); };
  fHost.remove = [this](const std::string& id) { remove(id); };
  fHost.openPluginWindow = [this](const DeviceState& s) { if (openPluginWindow) openPluginWindow(s); };
  fHost.openPlugin = [this](const DeviceState& s) { if (openPlugin) openPlugin(s); };
  fHost.pluginWindowOpen = [this](const DeviceState& s) { return pluginWindowOpen && pluginWindowOpen(s); };
  fHost.sidechainName = [this](const DeviceState& s) {
    std::string n = trackName(fTracks, s.keySrc);
    return n.empty() ? std::string("missing track") : n;
  };
  fHost.sidechainMenu = [this](const DeviceState& s, std::function<void(std::string)> pick) {
    return trackPickItems(fTracks, trackId(), s.keySrc, std::move(pick), true);
  };
  fHost.noteTracks = [this](const std::string& current, bool own, std::function<void(std::string)> pick) {
    return noteTrackItems(fTracks, own ? std::string() : trackId(), current, std::move(pick));
  };
  fHost.triggerTrack = [this](const DeviceState& s, bool notes) { return triggerFor(fTracks, trackId(), s.keySrc, notes); };
  fHost.trackNotes = [this](const std::string& id) { return notesOf(fTracks, id); };
  fHost.starts = [this](const DeviceState& s) -> const std::vector<double>& {
    Starts& k = fStarts[s.id];
    fm::Value t;
    for (size_t i = 0; i < fTracks.size() && !s.keySrc.empty(); ++i) if (fTracks.at(i).get("id").str() == s.keySrc) t = fTracks.at(i);
    const auto nf = s.s.find("nf");
    const std::string only = nf == s.s.end() ? std::string() : nf->second;
    if (!k.clips.sameNode(t.get("clips")) || k.only != only || k.src != s.keySrc) {
      k = {t.get("clips"), s.keySrc, only, {}};
      if (t.isObj()) k.at = fm::scene::noteStarts(t, only.empty() ? -1 : std::atoi(only.c_str()));
    }
    return k.at;
  };
  fHost.modulators = [this](const std::string& id) {
    if (onMaster()) { if (window()) window()->notify("Modulators work on tracks, not on the Master."); return; }
    if (modulators) modulators(id);
    if (!fMods->hidden() && fModsFor == id) closeModulators();
    else openModulators(id);
  };
  fHost.touch = [this](const DeviceState& s, const std::string& k, int phase) {
    if (s.pad >= 0 || pads::own(k)) return;  // a drum pad's dials have no lanes
    const std::string pid = pidOf(s.id, k);
    // a grab point of a picture can hold two knobs at once
    if (phase == 0) fHeldKnobs.push_back(pid);
    else fHeldKnobs.clear();
    const DeviceDef* d = defOf(s);
    const ParamDef* q = d ? d->param(k) : nullptr;
    if (!touch || !q) return;
    DevicePanel* p = panelOf(s.id);
    ui::Dial* dl = p ? p->dial(k) : nullptr;
    touch(pid, dl ? dl->value() : q->toNorm(s.get(*d, k)), phase);
    if (phase == 2 && s.type == "vst3" && s.s.count("key")) plugMoved(s.s.at("key"), false);  // what it answered while the dial was held
  };
  fHost.hear = [this](int pitch, bool on) { if (hear && fTrack >= 0) hear(trackId(), pitch, on); };
  fHost.similar = [this](const std::string& what, int dir, SkPoint at) { if (onSimilar && cur() >= 0) onSimilar(what, dir, at); };
  fHost.zones = [this] { if (zones && fTrack >= 0) zones(trackId()); };
  fHost.tablesEditor = [this] { if (tablesEditor && fTrack >= 0) tablesEditor(trackId()); };
  fHost.rackWindow = [this](const std::string& id) { if (rackWindow && fTrack >= 0) { flush(); rackWindow(trackId(), id); } };
  fHost.tables = [this] { return tables ? tables() : std::vector<std::pair<std::string, std::string>>(); };
  fHost.casts = [this] { return casts ? casts() : std::vector<std::pair<std::string, std::string>>(); };
  fHost.castAsk = [this](const DeviceState&, int osc, const std::string& what) {
    flush();
    if (castAsk && fTrack >= 0) castAsk(trackId(), osc, what);
  };
  fHost.castCan = [this](const std::string& what) { return castCan && castCan(what); };
  fHost.castBusy = [this](int osc) { return castBusy && fTrack >= 0 && castBusy(trackId(), osc); };
  fHost.gridEditor = [this] { gridEditor(); };
  fHost.openPlace = [this](int place) { openPlace(place); };
  fHost.gridOpen = [this] { return fGridWin && fTrack >= 0 && trackId() == fGridOn; };
  fHost.gridFrame = [this](SkRect& r) {
    if (!fGridWin || trackId() != fGridOn) return false;
    r = fGridWin->shown();
    return !r.isEmpty();
  };
  fHost.gridLook = [this] { return &fGridLooks[trackId()]; };
  fHost.voice = [this](const DeviceState& s) { return voice && ((s.inst && s.pad < 0) || s.type == "sing") && fTrack >= 0 ? voice(trackId()) : nullptr; };
  fHost.voiceAsk = [this](const DeviceState&, VoiceAsk what, SkPoint at) {
    flush();  // a dial that was just turned goes into the song first
    if (voiceAsk && fTrack >= 0) voiceAsk(trackId(), what, at);
  };
  fHost.train = [this] { return train ? train() : nullptr; };
  fHost.trainAsk = [this](const DeviceState&, TrainAsk what, const std::string& text) {
    flush();
    if (trainAsk && cur() >= 0) trainAsk(std::string(trackValue().get("id").str()), what, text);
  };
  fHost.models = [this] { return models ? models() : std::vector<std::pair<std::string, std::string>>(); };
  fHost.useModel = [this](const DeviceState&, const std::string& key, const std::string& id) {
    flush();
    if (useModel && cur() >= 0) useModel(std::string(trackValue().get("id").str()), key, id);
  };
  fHost.samples = [this] { return samples ? samples() : std::vector<std::pair<std::string, std::string>>(); };
  fHost.loadSample = [this](std::function<void(const std::string&)> done) {
    // the file dialog can outlive the panel: the sample goes to the track that was open, if it still has its Sampler
    const std::string t = trackId();
    if (loadSample) loadSample([this, t, done = std::move(done)](const std::string& id) { if (trackId() == t) done(id); });
  };
  fHost.loadPicture = [this](std::function<void(const std::string&)> done) {
    const std::string t = trackId();
    if (loadPicture) loadPicture([this, t, done = std::move(done)](const std::string& sheet) { if (trackId() == t) done(sheet); });
  };
  fHost.knobMenu = [this](const DeviceState& s, const std::string& k, SkPoint at) { knobMenu(s, k, at); };
  fHost.look = [this](const std::string& id, const std::string& k) { return look ? look(pidOf(id, k)) : ui::DialLook(); };
  fHost.modLook = [this](const std::string& pid) { return look ? look(pid) : ui::DialLook(); };
  fHost.modTouch = [this](const std::string& pid, double n, int phase) {
    if (phase == 0) fHeldKnobs.push_back(pid); else if (phase == 2) fHeldKnobs.clear();
    return touch ? touch(pid, n, phase) : 0;
  };
  fHost.modNotes = [this](const std::string& mod) { if (rainNotes) rainNotes(fTrack, mod); };
  fHost.modTrack = [this](const char* label, const std::function<fm::Value(const fm::Value&, int)>& f) { flush(); if (editTrack && !onMaster()) editTrack(fTrack, label, f); };
  fHost.modPull = [this](const std::vector<std::string>& pids) { return pullKnobs && pullKnobs(pids); };
  fHost.modMenu = [this](const std::string& pid, SkPoint at, std::vector<ui::MenuItem> more) { modMenu(pid, at, std::move(more)); };
  // a plug-in's presets belong to that plug-in, not to all plug-ins
  static auto kind = [](const DeviceState& s) { return s.type == "vst3" ? plugKind(s) : s.type; };
  static auto inst = [](const DeviceState& s) { return s.type != "vst3" && s.inst; };
  fHost.ownNames = [this](const DeviceState& s) { return fOwn.names(kind(s), inst(s)); };
  fHost.ownApply = [this](const std::string& id, const std::string& n) { ownApply(id, n); };
  fHost.ownSave = [this](const DeviceState& s, const std::string& n) { ownSave(s, n); };
  fHost.ownRename = [this](const DeviceState& s, const std::string& a, const std::string& b) {
    if (!fOwn.rename(kind(s), inst(s), a, b)) return;
    if (saveOwn) saveOwn(fOwn.toText());
    if (const DeviceDef* d = Catalog::get().find(s.type, s.inst)) fBrowser->presetRenamed(*d, a, OwnPresets::clean(b));
  };
  fHost.ownRemove = [this](const DeviceState& s, const std::string& n) {
    const std::string f = fOwn.sounds(kind(s), inst(s), n);
    if (!fOwn.remove(kind(s), inst(s), n)) return;
    if (saveOwn) saveOwn(fOwn.toText());
    if (!f.empty() && dropSounds) dropSounds(f);
    if (const DeviceDef* d = Catalog::get().find(s.type, s.inst)) fBrowser->presetRenamed(*d, n, "");
  };
  fHost.deviceMenu = [this](const std::string& id, SkPoint at) {
    if (fTrack == cur() && fHost.pick && !fHost.picked(id)) pick({id});
    auto items = scoped(fPicks.size() > 1 && fTrack == cur() ? pickedMenu() : id == "inst" ? areaMenu(id) : effectMenu(id));
    if (window() && !items.empty()) openMenu(*window(), std::move(items), at);
  };
  fHost.remotesView = [this](const std::string& id) {
    const fm::Value v = viewValue ? viewValue("remotes").get(trackId() + "/" + id) : fm::Value();
    return std::pair<bool, int>(v.get("open").boolean(), (int)v.get("pg").num());
  };
  fHost.setRemotesView = [this](const std::string& id, bool open, int page) {
    if (!viewValue || !setViewValue) return;
    const fm::Value v = viewValue("remotes");
    fm::ObjBuilder b;
    b.set(fm::key("open"), fm::Value::boolean(open));
    b.set(fm::key("pg"), fm::Value::num(page));
    setViewValue("remotes", fm::objWith(v.isObj() ? v : fm::emptyObj(), fm::key(trackId() + "/" + id), b.build()));
  };
  fHost.modsView = [this](const std::string& id) {
    const fm::Value v = viewValue ? viewValue("devMods").get(trackId() + "/" + id) : fm::Value();
    return std::pair<bool, std::string>(v.get("open").boolean(), std::string(v.get("ed").str()));
  };
  fHost.setModsView = [this](const std::string& id, bool open, const std::string& mod) {
    if (!viewValue || !setViewValue) return;
    const fm::Value v = viewValue("devMods");
    fm::ObjBuilder b;
    b.set(fm::key("open"), fm::Value::boolean(open));
    b.set(fm::key("ed"), fm::Value::str(mod));
    setViewValue("devMods", fm::objWith(v.isObj() ? v : fm::emptyObj(), fm::key(trackId() + "/" + id), b.build()));
  };
  fHost.picView = [this](const std::string& id) { return viewValue ? std::string(viewValue("picControls").get(trackId() + "/" + id).str()) : std::string(); };
  fHost.setPicView = [this](const std::string& id, const std::string& mode) {
    if (!viewValue || !setViewValue) return;
    const fm::Value v = viewValue("picControls");
    setViewValue("picControls", fm::objWith(v.isObj() ? v : fm::emptyObj(), fm::key(trackId() + "/" + id), fm::Value::str(mode)));
  };
  fHost.shownView = [this](const std::string& id) {
    if (!viewValue || !setViewValue) return -1;
    return (int)viewValue("devShown").get(trackId() + "/" + id).num();
  };
  fHost.setShownView = [this](const std::string& id, int bits) {
    if (!viewValue || !setViewValue) return;
    const fm::Value v = viewValue("devShown");
    setViewValue("devShown", fm::objWith(v.isObj() ? v : fm::emptyObj(), fm::key(trackId() + "/" + id), fm::Value::num(bits)));
  };
  fHost.foldDevice = [this](const std::string& id, bool fold, bool all) { foldDevices(all ? std::vector<std::string>() : std::vector<std::string>{id}, fold, id); };
  fHost.modsTrack = [this] { return cur() >= 0 && (size_t)cur() < fTracks.size() ? trackValue() : fm::Value(); };
  fHost.seconds = [this](double b) { return seconds ? seconds(b) : b / 2; };
  fHost.modsTracks = [this] { return fTracks; };
  fHost.partAt = [this](song::PartAt& at) { return partAt && partAt(cur(), at); };
  fHost.setMods = [this](const fm::Value& m) { put("mods", song::vmFix(m), !mods); looks(); syncMods(); };
  fHost.mapMod = [this](const std::string& id, SkRect from) { mapMod(id, from); };
  fHost.addMacros = [this] { addMacros(); };
  fHost.panelOf = [this](const std::string& id) { return panelOf(id); };
  fHost.trackId = [this] { return trackId(); };
  fHost.deviceValue = [this](const std::string& id) { return deviceValue(id); };
  fHost.putDevice = [this](const std::string& id, const fm::Value& v, const std::string& preset) { putDevice(id, v, preset); };
  fHost.presetStep = [this](int phase) {
    if (phase < 2) flush();  // a dial that still moves is a step of its own
    return presetStep && presetStep(phase);
  };
  fHost.floatDevice = [this](const std::string& id) { floatDevice(id); };
  fHost.openDuck = [this](const std::string& id) {  // the device's Window button: a second press closes it
    if (DuckWindow* w = duckWindow(id); w && window() && !window()->behindOver(w)) closeDuck(id);
    else openDuck(trackId(), id);
  };
  fHost.trackLook = [this](const std::string& tid) { return trackLook(tid.empty() ? trackId() : tid); };
  fHost.unfloat = [this](const std::string& id) { unfloat(trackId(), id); };
  fHost.raiseFloat = [this](const std::string& id) { raise(trackId(), id); };
  fHost.floating = [this](const std::string& id) { return floating(id); };
  fHost.askName = [this](const std::string& title, const std::string& first, std::function<void(const std::string&)> done) {
    if (askName) askName(title, first, std::move(done));
  };
  fHost.change = [this](const std::string& id) {
    const bool same = fChg.on && fChg.id == id;
    if (fChg.on) endChange(true);
    if (!same) beginChange(id);
  };
  fHost.drag = [this](const std::string& id, int phase, SkPoint win, bool copy) { dragDevice(id, phase, win, copy); };
  fHost.pick = [this](const std::string& id, uint32_t mods) { pickDevice(id, mods); };
  fHost.picked = [this](const std::string& id) { return std::find(fPicks.begin(), fPicks.end(), id) != fPicks.end(); };
  fHost.pickGroup = [this](const std::string& g, uint32_t mods) {
    const ChainGroup* k = groupOf(g);
    if (!k) return;
    std::vector<std::string> ids = k->ids;
    if (mods & (kPrimary | kShift)) ids.insert(ids.end(), fPicks.begin(), fPicks.end());
    pick(std::move(ids));
  };
  fHost.dragGroup = [this](const std::string& g, int phase, SkPoint win, bool copy) {
    const ChainGroup* k = groupOf(g);
    if (!k) { dragEnd(); return; }
    dragSome(k->ids, k->name, phase, win, copy);
  };
  fHost.foldGroup = [this](const std::string& g) { foldGroup(g); };
  fHost.switchGroup = [this](const std::string& g) { if (auto* k = groupOf(g)) switchDevices(k->ids); };
  fHost.saveGroup = [this](const std::string& g) { if (auto* k = groupOf(g); k && saveChain) { flush(); saveChain(fTrack, k->ids, k->name); } };
  fHost.groupMenu = [this](const std::string& g, SkPoint at) { if (window()) openMenu(*window(), groupMenu(g), at); };
  fHost.modeItems = [this](const std::string& id) { return scoped(modeItems(id)); };
  fHost.fair = [this](const std::string& id) { flush(); if (fair && fTrack >= 0) fair(fTrack, id); };
  fHost.difference = [this](const std::string& id) { listenDifference(id); };
  fHost.match = [this](const std::string& id, std::function<void(bool, double)> done) {
    flush();
    if (!onMaster() && added) { added(cur(), id, std::move(done)); return; }
    const DevicePanel* p = panelOf(id);  // the Master: what the engine told last
    const bool known = p && p->levelNow().in > -70 && p->levelNow().out > -90;
    done(known, known ? p->levelNow().louder : 0);
  };
  fHost.openCorner = [this](DevicePanel& p, SkRect at) {
    fCornerCard = CornerCard::open(p, p.host(), at);
    fCornerTrack = trackId();
  };
  fHost.cornerSync = [this](const std::string& id) { if (CornerCard* c = cornerCard(); c && c->deviceId() == id && fCornerTrack == trackId()) c->sync(); };
  fHost.differs = [this](const std::string& id) { return cur() >= 0 && differs(trackId(), id); };
  fHost.delay = [this](const std::string& id) -> std::string {
    if (!delay) return "";
    int at = -1;
    if (id != "inst") {
      const fm::Value fx = trackValue().get("fx");
      for (size_t i = 0; i < fx.size(); ++i) if (fx.at(i).get("id").str() == id) at = (int)i;
      if (at < 0) return "";
    }
    const DeviceState s = stateOf(deviceValue(id), id == "inst");
    const std::string d = delay(trackId(), at);
    return s.on ? d : "Off: no delay";
  };
  fHost.sketchMenu = [this](SkPoint at) { pickSketch(at); };
  fHost.insertAt = [this](bool note, const std::string& before, bool plug) { quickAdd(window()->pointerPos(), note, before, plug); };
  fHost.plugEffects = [] { return Catalog::plugins(false) > 0; };
  fHost.browse = [this](bool inst) {
    if (!window()) return;
    if (inst) quickInstrument(window()->pointerPos(), {}); else quickAdd(window()->pointerPos());
  };

  // task WLP: the web dock: no button bar, only the "Devices" button at the top left: a click folds the panel, a right-click has the browsers, drawers and tracks
  View* bar = add<OverBar>();
  fBar = bar;
  bar->row().alignItems(1).justify(0).gap(8).padding(2, 0).height(26);
  // over the first card, the track's strip (Ilja, 23 Dec 2026)
  fTrackBtn = bar->add<ui::PillButton>("Devices", [this] { setFolded(!fFolded); }, true);  // the window pill's look
  fTrackBtn->onRightClick = [this] { devicesMenu(); };
  fTrackBtn->tip = "Fold the devices away, or bring them back. Right-click: the Browser, Chord sets and which track shows here";
  fClipBtns = bar->add<View>();  // Clip | Track: only while an audio clip is selected
  fClipBtns->row().alignItems(1).gap(2);
  fClipB = fClipBtns->add<Button>("Clip", [this] { setFolded(false); showClip(true); });
  fClipB->tip = "The selected clip's own devices";
  fTrackB = fClipBtns->add<Button>("Track", [this] { setFolded(false); showClip(false); });
  fTrackB->tip = "The devices of the track the clip is on";
  fClipB->height(20);
  fTrackB->height(20);
  fClipName = fClipBtns->add<Label>("", 1, Label::Lab);
  fClipBtns->setHidden(true);
  fInfo = bar->add<Label>("", 1, Label::Lab);
  fInfo->shrink(1);
  fDrawerBtns = bar->add<View>();  // stage 9b: the own drawers' buttons live in the Devices menu (kept for their state)
  fDrawerBtns->row().alignItems(1).gap(6);
  fDrawerBtns->setHidden(true);

  fBrowser = add<BrowserDrawer>();
  fBrowser->height(270);
  setGlass("devices", true);
  glassKeeps = true;
  fBrowser->setHidden(true);
  fBrowser->onAdd = [this](const DeviceDef& d) { pickDevice(d, ""); };
  fBrowser->onDrag = [this](const DeviceDef& d, const std::string& p, int phase, SkPoint win) { dragNew(d, p, phase, win); };
  fBrowser->onAddPreset = [this](const DeviceDef& d, const std::string& p) { pickDevice(d, p); };
  fBrowser->onTry = [this](const DeviceDef& d, const std::string& p) { tryDevice(d, p); };
  fBrowser->onAlso = [this](const DeviceDef& d, const std::string& p) { endTry(); addDevice(d, p); };
  fBrowser->onEscape = [this] { closeBrowser(true); };
  fBrowser->onPick = [this](const DeviceDef& d) { swapDevice(d); };
  fBrowser->onPickPreset = [this](const DeviceDef& d, const std::string& p) { swapDevice(d, p); };
  fBrowser->ownNames = [this](const DeviceDef& d) { return d.plug() ? std::vector<std::string>() : fOwn.names(d.type, d.inst); };
  fBrowser->ownMenu = [this](const DeviceDef& d, const std::string& name) {
    const DeviceState s = DeviceState::fresh(d, "own");
    std::vector<ui::MenuItem> v;
    v.push_back({"Rename\xE2\x80\xA6", [this, s, name] {
      if (askName) askName("New name", name, [this, s, name](const std::string& to) { if (!OwnPresets::clean(to).empty()) fHost.ownRename(s, name, to); });
    }});
    ui::MenuItem del{"Delete", [this, s, name] {
      if (!window()) return;
      ui::openDialog(*window(), "Delete the preset \xE2\x80\x9C" + name + "\xE2\x80\x9D?", "Songs that use it keep their sound.", {"Cancel", "Delete"}, [this, s, name](int i) { if (i == 1) fHost.ownRemove(s, name); });
    }};
    del.danger = true;
    v.push_back(std::move(del));
    return v;
  };
  fBrowser->onClose = [this] { closeBrowser(); };
  fBrowser->onHeight = [this](float h) { browserHeight(h); };
  fBrowser->onSize = [this] { return browserSpace(); };
  fBrowser->onFloat = [this](bool on) { floatBrowser(on); };
  fBrowser->onPlace = [this](BrowserAt at) { setBrowserAt(at); };
  fBrowser->place = [this] { return browserAt(); };
  fBrowser->canSide = [this] { return sideHost && sideHost(); };
  fBrowser->onPull = [this](SkPoint at, SkPoint grab, bool done) { pullBrowser(at, grab, done); };
  fBrowser->onRoom = [this] { return fBrowserWin || fBrowserSide ? browserSpace().height() : browserRoom(!fChosen); };

  fDrawerBox = add<View>();  // stage 9b: the own drawers' pages, where the browser sits
  fDrawerBox->setHidden(true);

  fMods = add<ModulatorsView>();
  fMods->height(150);
  fMods->setHidden(true);
  fMods->write = [this](const fm::Value& m) { put("mods", song::vmFix(m), !mods); looks(); syncMods(); };
  fMods->tracks = [this] { return fTracks; };
  fMods->onClose = [this] { closeModulators(); };
  fMods->lookOf = fHost.modLook;
  fMods->touch = fHost.modTouch;
  fMods->rainNotes = fHost.modNotes;
  fMods->pullKnobs = fHost.modPull;
  fMods->editTrack = fHost.modTrack;
  fMods->askName = [this](const std::string& t, const std::string& a, std::function<void(const std::string&)> f) { if (askName) askName(t, a, std::move(f)); };
  fMods->knobMenu = fHost.modMenu;

  // one row that scrolls as a whole, from edge to edge of the window: the track's strip, a "+", the devices (Ilja, 23 Dec 2026)
  fMain = add<Box>();
  fMain->row().alignItems(0).padding(1, 0).gap(0);  // the devices fill the panel from edge to edge (Ilja, 22 Dec)
  fChain = fMain->add<DeviceChain>(&fHost);
  fChain->height(214).grow(1).shrink(1);
  fStrip = fChain->lead()->add<TrackStrip>();
  fStrip->onPick = [this] { pickTrack(); };
  fStrip->delay = [this] { return delay && !trackId().empty() ? delay(trackId(), -2) : std::string(); };
  fStrip->onNum = [this](const char* k, double v, bool commit) { if (fTrack >= 0 && trackNum) trackNum(fTrack, k, v, commit); };
  fStrip->onKey = [this](const char* k, fm::Value v) { if (fTrack >= 0 && trackKey) trackKey(fTrack, k, std::move(v)); };
  fStrip->autoNow = [this](double v, double p) { return fTrack >= 0 && trackNow ? trackNow(fTrack, v, p) : std::pair{v, p}; };
  fStrip->onToggle = [this](const char* k) { if (fTrack >= 0 && toggleTrack) toggleTrack(fTrack, k); };
  fStrip->onRecord = [this](bool other) { if (record) record(other); };
  fStrip->armed = [this] { return armed && armed(); };
  fStrip->onFxOn = [this] { fxOnOff(); };
  fStrip->onLane = [this](const std::string& pid) { if (showLane) showLane(pid); };
  fStrip->moves = [this](const std::string& pid) {
    if (!look || pid.empty()) return 0;
    const ui::DialLook L = look(pid);
    return L.lane ? L.on ? 1 : 2 : L.mod ? 3 : 0;
  };
  fStrip->knobAt = [this](const std::string& pid) { const ui::DialLook L = look ? look(pid) : ui::DialLook(); return L.lane && L.on ? (double)L.v : -1.0; };
  fStrip->onMenu = [this](const std::string& pid, std::vector<ui::MenuItem> own, SkPoint at) {
    if (!window()) return;
    std::vector<ui::MenuItem> items;
    if (!pid.empty() && !onMaster()) knobMenuMoving(items, DeviceState(), pid);  // as on every dial: its lane, its modulators, MIDI learn
    for (ui::MenuItem& m : own) items.push_back(std::move(m));
    openMenu(*window(), scoped(std::move(items)), at);
  };
  fArrow = fChain->lead()->add<ChainPlus>(&fHost, false, "");  // before the first device; rebuild() says what it adds
  fChain->setFirst(fArrow);
  fChain->onEdge = [this] { if (auto f = fDragOn) f(); };
  fStrip->onAB = [this](char act) { if (fTrack >= 0 && trackAB) trackAB(fTrack, act); };

  fMacros = fChain->front()->add<MacroPanel>();
  fMacros->onTurn = [this](const std::string& id, double v, double v2, int phase) { if (turnMacro) turnMacro(fTrack, id, v, v2, phase); };
  fMacros->write = [this](const fm::Value& m, bool live) { flush(); if (setMacro) setMacro(fTrack, m, live); };
  fMacros->onLearn = [this](const std::string& id) { if (learnMacro) learnMacro(fTrack, id); };
  fMacros->onClosed = [this](bool c) {
    if (viewValue && setViewValue) {
      const fm::Value v = viewValue("macrosClosed");
      setViewValue("macrosClosed", fm::objWith(v.isObj() ? v : fm::emptyObj(), fm::key(trackId()), fm::Value::boolean(c)));
    }
    fMacros->setClosed(c);
  };
  fMacros->onRemove = [this] {
    if (!window()) return;
    ui::openDialog(*window(), "Remove the macro device?", "Its controls and links go. The knobs keep where they are.", {"Keep", "Remove"}, [this, tid = trackId()](int i) {
      const int t = trackIndex(tid);
      if (i != 1 || t < 0) return;
      flush();
      if (setMacro) setMacro(t, fm::Value(), false);
    });
  };
  sideRoom();
}

// everything but the rows of devices keeps free of the window's edges, like the transport bar; those rows run to the edges and
// begin and end at the same distance (DeviceChain::kSide)
void DevicesDock::sideRoom() {
  for (View* v : {(View*)fBar, (View*)fBrowser, (View*)fDrawerBox, (View*)fMods}) YGNodeStyleSetMargin(v->node(), YGEdgeHorizontal, v == fBrowser && fBrowser->parent() != this ? 0 : DeviceChain::kSide);
}

static float kPanelR() { return windowCorner(); }  // an open browser's or drawer's corners

void DevicesDock::eachCard(const std::function<void(const SkRect& r, float radius, bool paintsItself)>& f) const {
  for (const View* v : {(const View*)fBrowser, (const View*)fDrawerBox, (const View*)fMods}) if (v && !v->hidden() && v->parent() == this) f(v->frame(), kPanelR(), false);
  if (!fMain || fMain->hidden()) return;
  const std::function<void(const View*, SkRect)> in = [&](const View* v, SkRect clip) {  // clip: window points
    if (v->clips && !clip.intersect(v->winRect())) return;
    for (auto& k : v->children()) {
      if (k->hidden()) continue;
      if (k->card <= 0) { in(k.get(), clip); continue; }
      SkRect r = k->winRect();
      if (!r.intersect(clip)) continue;
      const SkPoint a = toLocal({r.left(), r.top()}), b = toLocal({r.right(), r.bottom()});
      f(SkRect::MakeLTRB(a.x(), a.y(), b.x(), b.y()), cardCorner(k->card), true);
    }
  };
  in(fMain, winRect());
}

bool DevicesDock::hitSelf(SkPoint p) const {
  bool on = false;
  eachCard([&](const SkRect& r, float, bool) { on = on || r.contains(p.x(), p.y()); });
  return on;
}

void DevicesDock::floatPanels(std::vector<FloatHolder::Panel>& panels, std::vector<SkRect>& extras) const {
  const bool glass = glassPart("devices");  // the dock's own glass; a Browser over the devices has the glass of windows
  eachCard([&](const SkRect& r, float radius, bool own) { panels.push_back({r, radius, own || (glass && !browserCard(r)) ? SkColor(0) : cardBody(pageC(0xff111217)), 1.f, false, true}); });
  for (auto& k : fBar->children())
    if (!k->hidden() && k->frame().width() > 1) extras.push_back(k->frame().makeOffset(fBar->frame().left(), fBar->frame().top()));
  if (!fMain || fMain->hidden() || fChain->hidden()) return;
  fChain->between([&](const SkRect& r) {  // the playhead stops at "Add note effect" and the like, too (Ilja, 26 Dec 2026)
    const SkPoint a = toLocal({r.left(), r.top()}), b = toLocal({r.right(), r.bottom()});
    extras.push_back(SkRect::MakeLTRB(a.x(), a.y(), b.x(), b.y()));
  });
}

bool DevicesDock::browserCard(const SkRect& r) const { return fBrowser && !fBrowser->hidden() && fBrowser->parent() == this && r == fBrowser->frame(); }

void DevicesDock::glassPanes(std::vector<SkRRect>& out) const {
  const SkRect w = winRect();
  const float s = winScale();
  eachCard([&](const SkRect& r, float radius, bool) {
    if (!browserCard(r)) out.push_back(SkRRect::MakeRectXY(SkRect::MakeXYWH(w.left() + r.left() * s, w.top() + r.top() * s, r.width() * s, r.height() * s), radius * s, radius * s));
  });
}

void DevicesDock::paint(SkCanvas* c, const Ctx& x) {
  // the frame of an open browser or drawer; the devices bring their own
  eachCard([&](const SkRect& r, float radius, bool own) {
    if (own) return;
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(cardBody(pageC(0xff111217)));
    if (!FloatHolder::behind(this)) c->drawRRect(SkRRect::MakeRectXY(r, radius, radius), p);
    p.setStyle(SkPaint::kStroke_Style);
    p.setStrokeWidth(1);
    p.setColor(cardEdge(withAlpha(pageC(SK_ColorWHITE), 0.09f)));
    c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), radius, radius), p);
  });
}

ui::View* DevicesDock::setClipRow(std::unique_ptr<View> row) {
  if (fClipRow) { fMain->removeChild(fClipRow); fClipRow = nullptr; }
  if (row) {
    fClipRow = fMain->addChild(std::move(row));
    fClipRow->height(214).grow(1).shrink(1);
    fClipRow->setHidden(true);
  } else setClip("", "");
  return fClipRow;
}

void DevicesDock::setClip(const std::string& clip, const std::string& track) {
  fHasClip = fClipRow && !(clip.empty() && track.empty());
  fClipName->setText(clip + " on " + track);
  fClipBtns->setHidden(!fHasClip);
  if (!fHasClip) showClip(false);
}

// the track's strip and chain are only hidden: their panels, open tabs and scroll place stay
void DevicesDock::showClip(bool on) {
  on = on && fHasClip;
  if (on && fChg.on) endChange(true);
  if (on && !fMods->hidden()) closeModulators();
  fClipOn = on;
  fClipB->setOn(on);
  fTrackB->setOn(!on);
  if (fClipRow) fClipRow->setHidden(!on);
  fChain->setHidden(on);
  fInfo->setHidden(on);
  syncDifference();
  relayout();
  invalidate();
}

void DevicesDock::setFolded(bool on) {
  if (on == fFolded) return;
  if (on) {  // what is open in the panel goes with it
    if (!fDrawerOn.empty()) openDrawer("");
    if (fChg.on) endChange(true);
    if (!fBrowser->hidden() && place() == Place::Drawer) closeBrowser();
    if (!fMods->hidden()) closeModulators();
  }
  fFolded = on;
  syncDifference();
  fMain->setHidden(on);
  static_cast<ui::PillButton*>(fTrackBtn)->setOpen(!on);  // its arrow: down = open, right = folded away
  relayout();
  if (window()) window()->invalidateAll();  // the arrangement takes the room, or gives it back
}

void DevicesDock::devicesMenu() {
  if (!window()) return;
  std::vector<ui::MenuItem> items;
  auto tab = [&](const char* name, BrowserDrawer::Tab t) {
    const bool on = browserOpen() && fBrowser->tab() == t;
    ui::MenuItem m{name, [this, t, on] {
      if (on) { closeBrowser(); return; }
      openBrowser(t == BrowserDrawer::Instruments || (t != BrowserDrawer::Effects && fBrowser->instMode()));
      fBrowser->showTab(t);
    }};
    m.check = true;
    m.checked = on;
    items.push_back(std::move(m));
  };
  tab("Instruments", BrowserDrawer::Instruments);
  tab("Effects", BrowserDrawer::Effects);
  tab("Presets", BrowserDrawer::Presets);
  if (fBrowser->hasLibrary()) tab("Library", BrowserDrawer::Library);
  if (fBrowser->hasSamples()) tab("Samples", BrowserDrawer::Samples);
  tab("Favourites", BrowserDrawer::Favourites);
  for (auto& d : fDrawers) {
    ui::MenuItem m{d.name, [this, n = d.name] { openDrawer(fDrawerOn == n ? "" : n); }};
    m.check = true;
    m.checked = fDrawerOn == d.name;
    items.push_back(m);
  }
  if (fTrack >= 0 && !onMaster() && !trackValue().get("macro").isObj()) {
    ui::MenuItem m{"Add macros", [this] { addMacros(); }};
    m.sub = "Dials, sliders, XY pads and buttons that move many knobs";
    items.push_back(m);
  }
  ui::MenuItem tr{"Show the devices of"};
  for (size_t i = 0; i < fTracks.size(); ++i) {
    std::string n(fTracks.at(i).get("name").str());
    ui::MenuItem m{n.empty() ? "Track " + std::to_string(i + 1) : n, [this, i] { showClip(false); setTrack((int)i); }};
    m.check = true;
    m.checked = (int)i == fTrack;
    tr.kids.push_back(m);
  }
  if (!tr.kids.empty()) items.push_back(tr);
  SkRect r = fTrackBtn->winRect();
  openMenu(*window(), items, {r.left(), r.bottom() + 2});
}

void DevicesDock::syncMacros() {
  if (fTrack < 0 || (size_t)fTrack >= fTracks.size()) { fMacros->set(fm::Value(), fTracks, ""); return; }
  const fm::Value M = trackValue().get("macro");
  fMacros->set(M, fTracks, trackId());
  const fm::Value c = viewValue ? viewValue("macrosClosed").get(trackId()) : fm::Value();
  fMacros->setClosed(c.isBool() ? c.boolean() : fm::scene::truthy(M.get("c")));
}

void DevicesDock::addMacros() {
  if (fTrack < 0 || onMaster() || trackValue().get("macro").isObj() || !setMacro) return;
  flush();
  setMacro(fTrack, macroNew(), false);
  fMacros->setDesign(true);
  if (window()) window()->notify("Macros added. Click the link button on a control, then move any knob or fader to link it.");
}

// FX on / off: the track's effects are skipped, each device keeps its own switch (t.fxByp); one step, a new scene
void DevicesDock::fxOnOff() {
  if (fTrack < 0 || onMaster() || !trackKey) return;
  flush();
  trackKey(fTrack, "fxByp", fm::Value::boolean(!fxOff()));
}

bool DevicesDock::fxOff() const { return fTrack >= 0 && fm::scene::truthy(trackValue().get("fxByp")); }

void DevicesDock::editFx(const std::function<void(std::vector<fm::Value>&)>& f, const char* label) {
  if (cur() < 0) return;
  flush();
  fm::Value F = trackValue().get("fx");
  std::vector<fm::Value> xs;
  for (size_t i = 0; i < F.size(); ++i) xs.push_back(F.at(i));
  f(xs);
  if (label && writeEffects) writeFx({{cur(), fm::makeArr(std::move(xs))}}, label);
  else put("fx", fm::makeArr(std::move(xs)), true);
}

// as put(): the dock's own copy first, so what follows the change sees it already
void DevicesDock::writeFx(std::vector<std::pair<int, fm::Value>> perTrack, const char* label) {
  std::vector<fm::Value> xs;
  for (size_t i = 0; i < fTracks.size(); ++i) {
    xs.push_back(fTracks.at(i));
    for (auto& [t, v] : perTrack) if (t == (int)i) xs.back() = fm::objWith(xs.back(), fm::key("fx"), v);
  }
  fTracks = fm::makeArr(std::move(xs));
  if (shape() != fShape) later();
  ++writes;
  writeEffects(perTrack, label);
}

bool DevicesDock::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down && e.button == 0 && !fPicks.empty()) pick({});  // a click beside the names: none is picked
  if (e.kind == PointerEvent::Down && e.button == 0 && e.clicks >= 2 && fTrack >= 0 && !fClipOn && window() && fMain->frame().contains(p.x(), p.y())) {
    quickAdd({e.x, e.y}, false, beforeAt(e.x));  // between two devices: there, else at the end
    return true;
  }
  if (e.kind != PointerEvent::Down || e.button != 1 || fTrack < 0 || fClipOn || !window() || !fMain->frame().contains(p.x(), p.y())) return false;
  openMenu(*window(), areaMenu(), {e.x, e.y});
  return true;
}

std::vector<ui::MenuItem> DevicesDock::effectMenu(const std::string& id) {
  const fm::Value f = deviceValue(id);
  std::vector<ui::MenuItem> items;
  if (!f.isObj()) return items;
  ui::MenuItem head{fxTitle(f) + " \xC2\xB7 " + std::string(trackValue().get("name").str())};
  head.head = true;
  items.push_back(std::move(head));
  // where the device is when the entry is picked (the menu may stay open while the song changes)
  auto at = [id](const std::vector<fm::Value>& xs) {
    for (size_t i = 0; i < xs.size(); ++i) if (xs[i].get("id").str() == id) return (int)i;
    return -1;
  };
  const fm::Value on = f.get("on");
  const bool isOn = !(on.isBool() && !on.boolean());
  items.push_back({isOn ? "Turn off" : "Turn on", [this, at, isOn] {
    editFx([&](std::vector<fm::Value>& xs) { if (int i = at(xs); i >= 0) xs[(size_t)i] = fm::objWith(xs[(size_t)i], fm::key("on"), fm::Value::boolean(!isOn)); });
  }});
  if (const DeviceDef* d = Catalog::get().fx(std::string(f.get("type").str())); difference && isOn && !(d && d->midi)) {
    ui::MenuItem m{"Difference: hear only what it changes", [this, id] { listenDifference(id); }};
    m.check = true;
    m.checked = differs(trackId(), id);
    items.push_back(std::move(m));
  }
  if (auto modes = modeItems(id); !modes.empty()) {
    ui::MenuItem m{"Mode"};
    m.kids = std::move(modes);
    items.push_back(std::move(m));
  }
  if (f.get("type").str() == "duck") items.push_back({"Open the sidechain window", [this, id] { openDuck(trackId(), id); }});
  ui::MenuItem copy{"Copy device", [this, id] {
    flush();
    const fm::Value v = deviceValue(id);
    if (!v.isObj()) return;
    deviceClip() = song::fxTagged(cloneFx(v), {});  // (a plug-in: with its settings)
    if (window()) window()->notify(fxTitle(v) + " copied. Right-click another track's devices or Mixer slots to paste.");
  }};
  copy.sub = "With all its settings";
  items.push_back(std::move(copy));
  ui::MenuItem paste{"Paste after this", [this, at] {
    editFx([&](std::vector<fm::Value>& xs) { if (int i = at(xs); i >= 0) { xs.insert(xs.begin() + i + 1, cloneFx(deviceClip())); song::fxSettle(xs, (size_t)i + 1, 1); } });
  }};
  paste.disabled = !deviceClip().isObj();
  items.push_back(std::move(paste));
  items.push_back({"Duplicate", [this, at] {
    editFx([&](std::vector<fm::Value>& xs) { if (int i = at(xs); i >= 0) { fm::Value c = cloneFx(xs[(size_t)i]); xs.insert(xs.begin() + i + 1, c); song::fxSettle(xs, (size_t)i + 1, 1); } });
  }});
  const std::string kind(trackValue().get("kind").str());
  if (freezeUpTo && kind != "group" && kind != "return" && !trackValue().get("frz").isObj() && cur() >= 0) {
    ui::MenuItem z{"Freeze up to here", [this, id] { flush(); if (fTrack >= 0) freezeUpTo(fTrack, id); }};
    z.sub = "Plays a recording up to this effect; later ones stay live";
    items.push_back(std::move(z));
  }
  if (cur() == fTrack) foldItems(items, {id});
  items.push_back({"-"});
  ui::MenuItem del{"Delete", [this, id] { flush(); remove(id); }};
  del.danger = true;
  items.push_back(std::move(del));
  return cur() == fTrack ? withGroup(std::move(items), id) : items;
}

std::vector<ui::MenuItem> DevicesDock::modeItems(const std::string& id) {
  std::vector<ui::MenuItem> items;
  const DeviceState s = stateOf(deviceValue(id), id == "inst");
  const DeviceFamily* f = familyOfType(s.type, id == "inst");
  if (!f) return items;
  const int now = modeOf(*f, s);
  for (int i = 0; i < (int)f->modes.size(); ++i) {
    ui::MenuItem m{f->modes[(size_t)i].label, [this, id, i] { switchMode(id, i); }};
    m.sub = f->modes[(size_t)i].tip;
    m.check = true;
    m.checked = i == now;
    items.push_back(std::move(m));
  }
  return items;
}

std::vector<ui::MenuItem> DevicesDock::modeItemsOn(int track, const std::string& id) {
  if (track < 0) track = (int)fTracks.size() - 1;
  if (track < 0 || track >= (int)fTracks.size()) return {};
  Scope at(this, track);
  return scoped(modeItems(id));
}

void DevicesDock::switchMode(const std::string& id, int mode) {
  if (cur() < 0) return;
  if (fChg.on) endChange(true);
  flush();
  const bool inst = id == "inst";
  const fm::Value old = deviceValue(id);
  const std::string type(old.get(inst ? "preset" : "type").str());
  const DeviceFamily* f = familyOfType(type, inst);
  if (!f || mode < 0 || mode >= (int)f->modes.size() || modeOf(*f, stateOf(old, inst)) == mode) return;
  const std::string at = trackId() + "/" + id + "/", to = f->modes[(size_t)mode].type;
  const DeviceDef* d = Catalog::get().find(to, inst);
  if (!d) return;
  fModeWas[at + type] = old;
  auto was = fModeWas.find(at + to);
  fm::Value v = inMode(old, *f, mode, to != type && was != fModeWas.end() ? was->second : fm::Value());
  if (!inst) v = song::fxTagged(v, song::fxTag(old));  // it stays in its group
  if (swapMode) swapMode(cur(), id, v, knobMoves(type, to, inst), d->name, f->name + ": " + f->modes[(size_t)mode].label);
  else if (inst) put("inst", v, true);
  else editFx([&](std::vector<fm::Value>& xs) { for (auto& x : xs) if (x.get("id").str() == id) x = v; });
}

std::vector<ui::MenuItem> DevicesDock::areaMenu(const std::string& id) {
  std::vector<ui::MenuItem> items;
  ui::MenuItem head{"Devices \xC2\xB7 " + std::string(trackValue().get("name").str())};
  head.head = true;
  items.push_back(std::move(head));
  items.push_back({"Add effect\xE2\x80\xA6", [this, at = window()->pointerPos()] { quickAdd(at); }});
  const auto& clip = devicesClip();
  ui::MenuItem paste{clip.size() > 1 ? "Paste " + std::to_string(clip.size()) + " devices" : "Paste device", [this] { pasteDevices(""); }};
  paste.disabled = clip.empty();
  paste.sub = clip.empty() ? "Copy a device first" : clip.size() == 1 ? fxTitle(clip[0]) : "";
  items.push_back(std::move(paste));
  if (ui::MenuItem slide = song::padSlideItem(trackValue(), [this](const fm::Value& v) { setPadSlide(v); }); !slide.label.empty()) items.push_back(std::move(slide));
  if (const DevicePanel* p = panelOf("inst"); p && !diceGroups(p->def()).empty()) {
    ui::MenuItem m{"Dice\xE2\x80\xA6", [this] { openDice(); }};
    m.tip = "Roll the dials of this instrument for a new sound, a close one or a strange one. What you like can be locked";
    items.push_back(std::move(m));
  }
  foldItems(items, id.empty() ? std::vector<std::string>() : std::vector<std::string>{id});
  return items;
}

void DevicesDock::openDice() {
  if (!window()) return;
  if (fDice && window()->hasLayer(fDice)) { window()->raise(fDice); return; }
  auto w = std::make_unique<DiceWindow>();
  fDice = w.get();
  fDice->winId = "Dice";
  fDice->onClose = [this] {
    DiceWindow* d = fDice;
    fDice = nullptr;
    if (d && window() && window()->hasLayer(d)) window()->closeLayer(d);
  };
  fDice->onRoll = [this](double howFar, const std::set<std::string>& locked) {
    const DevicePanel* p = instPanel();
    const fm::Value v = instNow();
    if (!p || !v.isObj()) return;
    std::random_device seed;
    const std::string was = fm::json::toText(v);
    fm::Value w = v;
    for (int i = 0; i < 20 && fm::json::toText(w) == was; ++i) w = rollInst(p->def(), v, howFar, locked, seed());  // a small roll can miss every dial: then again
    putInst(w, "");
  };
  const SkSize V = window()->size();
  SkPoint at{std::max(8.f, V.width() * 0.5f - 160), std::max(60.f, V.height() * 0.5f - 200)};
  if (auto it = window()->places.find(fDice->winId); it != window()->places.end()) at = it->second;
  window()->openLayer(std::move(w), at, false, false);
  syncDice();
}

void DevicesDock::syncDice() {
  if (fDice && !(window() && window()->hasLayer(fDice))) fDice = nullptr;  // closed from elsewhere
  if (!fDice) return;
  const fm::Value v = cur() >= 0 ? trackValue().get("inst") : fm::Value();
  fDice->setInstrument(v.isObj() ? Catalog::get().inst(std::string(v.get("preset").str())) : nullptr);
}

void DevicesDock::setPadSlide(const fm::Value& v) {
  flush();
  put("slide", v, true);
}

// ---- the user's own presets (own_presets.h)
void DevicesDock::setOwnPresets(const std::string& json) { fOwn.fromText(json); fBrowser->ownPresetsChanged(); }

fm::Value DevicesDock::deviceValue(const std::string& id) const {
  if (cur() < 0) return fm::Value();
  if (id == "inst") return trackValue().get("inst");
  fm::Value F = trackValue().get("fx");
  for (size_t i = 0; i < F.size(); ++i) if (F.at(i).get("id").str() == id) return F.at(i);
  return fm::Value();
}

void DevicesDock::ownSave(const DeviceState& s, const std::string& name) {
  if (s.type == "vst3") {  // the plug-in hands over all it is set to
    if (!plugSettings || !s.s.count("key")) return;
    plugSettings(s.s.at("key"), [this, kind = plugKind(s), name](const std::string& st) {
      // (kept in the app's settings: a sampler that packs its sounds into its state would make them huge)
      const char* why = st.empty() ? "The plug-in gave no settings to keep" : st.size() > 4u << 20 ? "This plug-in's settings are too large for a preset" : nullptr;
      if (why) { if (window()) window()->notify(why, 2); return; }
      fm::Value v = fm::objWith(fm::objWith(fm::emptyObj(), fm::key("type"), fm::Value::str("vst3")), fm::key("p"),
                                fm::objWith(fm::emptyObj(), fm::key("state"), fm::Value::str(st)));
      if (fOwn.save(kind, false, name, v) && saveOwn) saveOwn(fOwn.toText());
    });
    return;
  }
  fm::Value v = deviceValue(s.id);
  const std::string was = fOwn.sounds(s.type, s.inst, OwnPresets::clean(name));
  std::string file;
  if (keepSounds && v.isObj()) {
    fm::Value body = s.inst ? v : v.get("p");
    file = keepSounds(s.inst, body);
    if (!file.empty()) v = s.inst ? body : fm::objWith(v, fm::key("p"), body);
  }
  if (!fOwn.save(s.type, s.inst, name, v, file)) return;
  if (!was.empty() && dropSounds) dropSounds(was);
  if (saveOwn) saveOwn(fOwn.toText());
  fBrowser->ownPresetsChanged();
}

void DevicesDock::ownApply(const std::string& id, const std::string& name) {
  DevicePanel* p = panelOf(id);
  if (!p) return;
  const bool inst = p->state().inst;
  flush();
  if (const DeviceState s = p->state(); s.type == "vst3") {
    const fm::Value st = fOwn.apply(plugKind(s), false, name, fm::objWith(fm::emptyObj(), fm::key("p"), fm::emptyObj())).get("p").get("state");
    if (!st.isStr() || !plugLoad || !s.s.count("key")) return;
    makePlugFace(s.s.at("key")).preset = kOwnPreset + name;
    plugLoad(s.s.at("key"), std::string(st.str()));
    plugMoved(s.s.at("key"), false);
    return;
  }
  if (const std::string f = fOwn.sounds(p->state().type, inst, name); !f.empty() && !(bringSounds && bringSounds(f))) return;
  const fm::Value v = fOwn.apply(p->state().type, inst, name, deviceValue(id));
  if (v.isObj()) putDevice(id, v, kOwnPreset + name);
}

void DevicesDock::putDevice(const std::string& id, const fm::Value& v, const std::string& preset) {
  DevicePanel* p = panelOf(id);
  if (!p) return;
  if (p->state().inst) put("inst", v, true);
  else {
    fm::Value F = trackValue().get("fx");
    std::vector<fm::Value> xs;
    for (size_t i = 0; i < F.size(); ++i) xs.push_back(F.at(i).get("id").str() == id ? v : F.at(i));
    put("fx", fm::makeArr(std::move(xs)), true);
  }
  for (auto& s : devicesOfTrack(trackValue()))
    if (s.id == id) { s.preset = preset; p->setState(s); }
}

fm::Value DevicesDock::instNow() {
  flush();
  if (cur() < 0 || (size_t)cur() >= fTracks.size()) return {};
  return trackValue().get("inst");
}

void DevicesDock::putInst(const fm::Value& v, const std::string& preset) {
  if (cur() < 0 || !v.isObj()) return;
  flush();
  putDevice("inst", v, preset);
}

void DevicesDock::plugMoved(const std::string& key, bool other) {
  if (other) {
    if (shape() != fShape) later();
    syncFloats();
    return;
  }
  auto show = [&](DevicePanel& p, const fm::Value& t) {
    auto k = p.state().s.find("key");
    if (p.state().type != "vst3" || k == p.state().s.end() || k->second != key) return;
    if (!fHeldKnobs.empty()) { p.texts(); return; }  // the dial in the hand says where it stands
    for (auto& s : devicesOfTrack(t)) if (s.id == p.state().id) p.setState(s);
  };
  if (cur() >= 0) for (DevicePanel* p : fChain->panels()) show(*p, trackValue());
  eachFloat([&](int t, DevicePanel& p) { if (t >= 0 && (size_t)t < fTracks.size()) show(p, fTracks.at((size_t)t)); });
  if (fTrack >= 0 && plugFace(key) && !plugFace(key)->def && !plugFace(key)->why.empty()) later();  // it could not be read: its card says so
}

std::string DevicesDock::trackId() const {
  if (cur() < 0 || (size_t)cur() >= fTracks.size()) return "";
  return std::string(trackValue().get("id").str());
}

void DevicesDock::setTracks(const fm::Value& tracks) {
  Scope here(this, -1);
  const bool master = fTrack >= 0 && (size_t)fTrack < fTracks.size() && isMaster(trackValue());
  fTracks = tracks;
  if (fPending.on && fPending.key != "mods" && (size_t)fPending.track < fTracks.size()) {  // a dial move the song gets in a moment stays
    std::vector<fm::Value> xs;
    for (size_t i = 0; i < fTracks.size(); ++i) xs.push_back((int)i == fPending.track ? fm::objWith(fTracks.at(i), fm::key(fPending.key), fPending.v) : fTracks.at(i));
    fTracks = fm::makeArr(std::move(xs));
  }
  // the Master is behind the tracks: it stays the one shown when tracks come and go, and is never chosen by itself
  const int n = (int)fTracks.size() - (fTracks.size() && isMaster(fTracks.at(fTracks.size() - 1)) ? 1 : 0);
  if (master && n < (int)fTracks.size()) fTrack = n;
  else if (fTrack >= n) fTrack = n - 1;
  if (fGridWin) fGridWin->refresh();
  syncPlaces();
  if (fTrack < 0 && n) {
    // the first track that has an instrument or effects, else the first
    fTrack = 0;
    for (size_t i = 0; i < (size_t)n; ++i)
      if (fTracks.at(i).get("inst").isObj() || fTracks.at(i).get("fx").size()) { fTrack = (int)i; break; }
  }
  syncFloats();
  syncDucks();
  syncDice();
  syncMacros();
  syncDifference();
  if (shape() != fShape) { later(); return; }
  syncSketch();
  if (fTrack >= 0) stripTrack();
  if (fTrack < 0) return;
  fGroups = groupsNow();
  for (auto& g : fGroups) if (auto* h = fChain->head(g.id)) h->setOn(g.on);
  // same devices: values changed elsewhere (undo, another screen) go into the panels in place
  auto list = shownDevices(trackValue());
  for (auto& s : list)
    if (DevicePanel* p = fChain->panel(s.id))
      if (!p->state().same(s) || !(p->state().rc == s.rc) || p->state().on != s.on) {
        if (!s.inst && s.preset.empty())  // the song keeps no preset name for an effect: undo back to a preset shows it again
          s.preset = presetLike(p->def(), s, true);
        p->setState(s);
      }
  if (!fMods->hidden() && fTrack >= 0 && !trackValue().get("mods").sameNode(fMods->mods())) {  // changed elsewhere (undo)
    DevicePanel* p = panelOf(fModsFor);
    fMods->set(trackValue().get("mods"), trackId(), p ? &p->def() : nullptr, fModsFor);
  }
  looks();
  syncMods();
}

void DevicesDock::syncMods() {
  for (DevicePanel* p : fChain->panels()) p->syncMods();
  eachFloat([](int, DevicePanel& p) { p.syncMods(); });
  if (!fMods->hidden() && fTrack >= 0 && !fTracks.at((size_t)fTrack).get("mods").sameNode(fMods->mods())) {
    Scope here(this, -1);
    DevicePanel* p = panelOf(fModsFor);
    fMods->set(trackValue().get("mods"), trackId(), p ? &p->def() : nullptr, fModsFor);
  }
}

void DevicesDock::mapMod(const std::string& modId, SkRect from) {
  if (!window() || cur() < 0) return;
  auto stop = [this] {
    if (fMapper && window() && window()->hasLayer(fMapper)) window()->closeLayer(fMapper);
    fMapper = nullptr;
  };
  stop();
  const std::string tid = trackId();
  auto mod = [this, tid, modId] {
    const int t = trackIndex(tid);
    const fm::Value M = t < 0 ? fm::Value() : fTracks.at((size_t)t).get("mods");
    for (size_t i = 0; i < M.size(); ++i) if (M.at(i).get("id").str() == modId) return (int)i;
    return -1;
  };
  if (mod() < 0) return;
  auto m = std::make_unique<ModMapper>(from, ModulatorsView::colorOf(trackValue().get("mods").at((size_t)mod())));
  ModMapper* v = m.get();
  // the track's knobs that show: in the chain (not the ones scrolled out of it), its strip, its devices' own windows
  v->targets = [this, tid, v, modId] {
    std::vector<ModMapper::Target> out;
    const int t = trackIndex(tid);
    if (t < 0 || !window()) return out;
    auto add = [&](const std::string& pid, const View* k, SkRect r) {
      const View* h = window()->viewUnder({r.centerX(), r.centerY()}, v);
      while (h && h != k) h = h->parent();
      if (h && song::findKnob(fTracks, pid)) out.push_back({pid, r});
    };
    const fm::Value M = fTracks.at((size_t)t).get("mods");
    auto modulator = [&](const std::string& pid, const ui::View* d) { if (!song::modLoops(M, modId, pid)) add(pid, d, d->winRect()); };
    auto panel = [&](DevicePanel& p) {
      const std::string id = p.state().id, own = id == "inst" ? "i:" + tid + ":" : "f:" + tid + ":" + id + ":";
      p.eachDial([&](const std::string& key, const ui::View* d) { add(own + key, d, d->winRect()); });
      if (PicControls* c = p.picControls(); !c->hidden())
        for (auto& s : c->spots()) add(own + s.what, c, s.r.makeOffset(c->winRect().left(), c->winRect().top()));
      if (p.modsOpen() && p.modsColumn() && p.modsColumn()->controls()) p.modsColumn()->controls()->eachDial(modulator);  // another modulator's own dials
    };
    if (t == fTrack) {
      const SkRect s = fStrip->winRect();
      add("t:" + tid + ":vol", fStrip, fStrip->rect(TrackStrip::Fader).makeOffset(s.left(), s.top()));
      add("t:" + tid + ":pan", fStrip, fStrip->rect(TrackStrip::Pan).makeOffset(s.left(), s.top()));
      for (TrackStrip::Part p : {TrackStrip::Send0, TrackStrip::Send1, TrackStrip::Gain, TrackStrip::Width})
        if (const std::string pid = fStrip->pidOf(p); !pid.empty()) add(pid, fStrip, fStrip->rect(p).makeOffset(s.left(), s.top()));
      for (DevicePanel* p : fChain->panels()) panel(*p);
    }
    eachFloat([&](int ti, DevicePanel& p) { if (ti == t) panel(p); });
    return out;
  };
  v->passes = [this, v](SkPoint p) {  // the devices' tabs stay usable, to reach a knob on another one
    bool tab = false;
    const View* under = window() ? window()->viewUnder(p, v) : nullptr;
    auto in = [&](const DevicePanel& d) { for (const View* h = under; h; h = h->parent()) tab = tab || h == d.tabsBar(); };
    for (DevicePanel* d : fChain->panels()) in(*d);
    eachFloat([&](int, DevicePanel& d) { in(d); });
    return tab;
  };
  v->onDone = [this, tid, mod, stop, modId](const std::string& pid) {
    const auto close = stop;  // (closing frees this handler)
    const int t = trackIndex(tid), i = mod();
    if (!pid.empty() && i >= 0) {
      Scope at(this, t);
      const fm::Value M = trackValue().get("mods"), one = M.at((size_t)i), R = one.get("routes");
      bool has = false;
      std::vector<fm::Value> rs, ms;
      for (size_t k = 0; k < R.size(); ++k) { rs.push_back(R.at(k)); has = has || R.at(k).get("pid").str() == pid; }
      if (!has && !song::modFull(one) && !song::modLoops(M, modId, pid)) {
        fm::ObjBuilder r;
        r.set(fm::key("pid"), fm::Value::str(pid));
        r.set(fm::key("d"), fm::Value::num(.35));
        rs.push_back(r.build());
        for (size_t k = 0; k < M.size(); ++k) ms.push_back((int)k == i ? fm::objWith(one, fm::key("routes"), fm::makeArr(std::move(rs))) : M.at(k));
        fHost.setMods(fm::makeArr(std::move(ms)));
      }
    }
    close();
  };
  fMapper = window()->openLayer(std::move(m), {0, 0}, true, false);
  fMapper->focus();
}

void DevicesDock::tablesChanged() {
  DevicePanel* p = fTrack >= 0 ? fChain->panel("inst") : nullptr;
  if (p && (p->def().type == "wtab" || p->def().type == "venom")) p->setState(DeviceState(p->state()));
}

bool DevicesDock::canvasDrop(SkPoint win, const std::string& path) {
  if (!shows() || fTrack < 0) return false;
  DevicePanel* p = fChain->panel("inst");
  if (!p || p->def().type != "canvs" || !p->picture()) return false;
  for (const View* v = p->picture(); v; v = v->parent()) if (v->hidden()) return false;
  if (!p->picture()->winRect().contains(win.x(), win.y())) return false;
  auto put = [this, t = trackId()](const char* key, const std::string& text) {
    DevicePanel* q = trackId() == t ? fChain->panel("inst") : nullptr;
    if (q && q->def().type == "canvs" && !text.empty()) q->canvasPut(key, text);
  };
  if (!canvasPhotoFile(path)) { if (soundFile) soundFile(path, [put](const std::string& id) { put("buf", id); }); return true; }
  std::string bytes;
  frame::readFile(path, &bytes);
  const std::string sheet = canvasPhoto(bytes);
  if (sheet.empty() && window()) window()->notify("Could not read that picture: PNG and JPEG work", 3);
  put("pic", sheet);
  return true;
}

bool DevicesDock::castDrop(SkPoint win, const std::string& path) {
  if (!castFile || !shows() || fTrack < 0) return false;
  DevicePanel* p = fChain->panel("inst");
  if (!p || p->def().type != "venom" || !p->picture()) return false;
  for (const View* v = p->picture(); v; v = v->parent()) if (v->hidden()) return false;
  if (!p->picture()->winRect().contains(win.x(), win.y())) return false;
  const SkRect r = p->picture()->winRect();
  castFile(trackId(), p->tab() < 2 && picView(p->state().id).both ? win.x() >= r.centerX() : p->tab() == 1, path);  // both side by side: the one under the pointer
  return true;
}

// ---- the Grid's big editor: it stays on its track while the dock shows another one
int DevicesDock::gridTrack() const {
  for (size_t i = 0; i < fTracks.size(); ++i)
    if (fTracks.at(i).get("id").str() == fGridOn && fTracks.at(i).get("inst").get("preset").str() == "grid") return (int)i;
  return -1;
}

GridView* DevicesDock::gridView() const {
  DevicePanel* p = fChain->panel("inst");
  return p ? p->grid() : nullptr;
}

// ---- Electrum's places
void DevicesDock::openPlace(int place) {
  if (!window() || cur() < 0) return;
  place &= 1;
  const std::string id = trackId();
  if (PlaceWindow* w = fMeltWins[place]) {
    if (fPlaceOn[place] == id) { w->close(); return; }
    w->close();
  }
  fPlaceOn[place] = id;
  auto at = [this, id] {
    const int i = trackIndex(id);
    return i >= 0 && fTracks.at((size_t)i).get("inst").get("preset").str() == "etrum" ? i : -1;
  };
  auto shown = [this](int i) { DevicePanel* p = i == fTrack ? fChain->panel("inst") : nullptr; return p && p->def().type == "etrum" ? p : nullptr; };
  auto get = [this, at, shown, w = std::weak_ptr<int>(fAlive)] {
    const int i = w.expired() ? -1 : at();
    if (i < 0) return DeviceState();
    if (const DevicePanel* p = shown(i)) return p->state();
    return stateOf(fTracks.at((size_t)i).get("inst"), true);
  };
  auto edit = [this, at, shown, place, w = std::weak_ptr<int>(fAlive)](const DeviceState& in, const std::string& key) {
    const int i = w.expired() ? -1 : at();
    if (i < 0) return;
    if (DevicePanel* p = shown(i)) { p->editPlace(place, in, key); return; }
    DeviceState s = stateOf(fTracks.at((size_t)i).get("inst"), true);  // another track shows in the dock
    melts::put(s, place, in);
    const int was = fTrack;
    fTrack = i;
    fAside = true;
    changed(s, std::string(place ? "b:" : "a:") + key);
    fAside = false;
    fTrack = was;
  };
  auto win = std::make_unique<PlaceWindow>(place, get, edit, fHost);
  PlaceWindow* pw = fMeltWins[place] = win.get();
  pw->onGone = [this, place, w = std::weak_ptr<int>(fAlive)] { if (!w.expired()) fMeltWins[place] = nullptr; };
  pw->setTrack(std::string(trackValue().get("name").str()));
  const SkRect r = winRect();
  SkPoint p{60.f + 40 * place, std::max(46.f, r.top() - 330 - 40 * place)};
  if (auto it = window()->places.find(pw->winId); it != window()->places.end()) p = it->second;
  window()->openLayer(std::move(win), p, false, false)->focus();
}

void DevicesDock::closePlaces() { for (int i = 0; i < 2; ++i) if (fMeltWins[i]) fMeltWins[i]->close(); }
void DevicesDock::syncPlaces() {
  for (int i = 0; i < 2; ++i)
    if (PlaceWindow* w = fMeltWins[i]) {
      if (const int t = trackIndex(fPlaceOn[i]); t >= 0) w->setTrack(std::string(fTracks.at((size_t)t).get("name").str()));
      w->refresh();
    }
}

void DevicesDock::closeGrid() { if (fGridWin) fGridWin->close(); }

void DevicesDock::gridEditor() {
  if (!window() || fTrack < 0) return;
  const std::string id = trackId();
  const bool again = fGridWin && fGridOn == id;
  closeGrid();
  if (again) return;
  fGridOn = id;
  GridHost h;
  h.patch = [this, w = std::weak_ptr<int>(fAlive)] {
    const int i = w.expired() ? -1 : gridTrack();
    if (i < 0) return fm::Value();
    const fm::Value g = fTracks.at((size_t)i).get("inst").get("g");
    return g.isObj() ? g : Catalog::get().inst("grid")->start.get("g");
  };
  h.edit = [this](const fm::Value& g, const std::string& key) {
    const int i = gridTrack();
    if (i < 0) return;
    DevicePanel* p = i == fTrack ? fChain->panel("inst") : nullptr;
    if (p && p->grid()) { p->editGrid(g, key); return; }
    DeviceState s = devicesOfTrack(fTracks.at((size_t)i)).at(0);  // another track shows in the dock
    s.nest["g"] = g;
    const int shown = fTrack;
    fTrack = i;
    fAside = true;
    changed(s, key);
    fAside = false;
    fTrack = shown;
  };
  h.hear = [this](int pitch, bool on) { if (hear) hear(fGridOn, pitch, on); };
  // above the devices, as large as fits
  const SkRect r = winRect();
  const SkSize W = window()->size();
  const bool above = r.top() > 260;
  const SkSize size{std::min(1300.f, W.width() - (above ? 120 : 180)), above ? std::clamp(r.top() - 46 - 70, 240.f, 760.f) : std::min(760.f, W.height() - 140)};
  auto win = std::make_unique<GridWindow>(std::string(trackValue().get("name").str()), std::move(h), size);
  fGridWin = win.get();
  win->onGone = [this, w = std::weak_ptr<int>(fAlive)] {
    if (w.expired()) return;
    fGridWin = nullptr;
    if (GridView* v = gridView()) v->bigChanged();
  };
  win->device = [this, w = std::weak_ptr<int>(fAlive)](SkRect& d) {
    if (w.expired()) return false;
    GridView* v = !hidden() && fTrack >= 0 && trackId() == fGridOn ? gridView() : nullptr;
    if (!v || v->look().z <= 0 || !fGridWin) return false;
    for (const View* q = v; q; q = q->parent()) if (q->hidden()) return false;
    const SkRect s = fGridWin->shown(), b = v->winRect();
    const SkPoint a = v->toView({s.left(), s.top()}), e = v->toView({s.right(), s.bottom()});
    d = SkRect::MakeLTRB(b.left() + a.x(), b.top() + a.y(), b.left() + e.x(), b.top() + e.y());
    return !s.isEmpty() && d.intersect(b) && d.intersect(winRect());
  };
  win->onLook = [this] { if (GridView* v = trackId() == fGridOn ? gridView() : nullptr) v->invalidate(); };
  window()->openLayer(std::move(win), above ? SkPoint{60, 46} : SkPoint{90, 70}, false, false)->focus();
  if (GridView* v = gridView()) v->bigChanged();
}

std::string DevicesDock::pidOf(const std::string& id, const std::string& key) const {
  return id == "inst" ? "i:" + trackId() + ":" + key : "f:" + trackId() + ":" + id + ":" + key;
}

void DevicesDock::voiceChanged(const std::string& id) {
  if (id != trackId()) return;
  if (DevicePanel* p = fChain->panel("inst")) p->voiceChanged(!hidden());
  for (DevicePanel* p : fChain->panels()) if (p->def().type == "sing") p->voiceChanged(!hidden());
}

void DevicesDock::modelsChanged() {
  auto look = [](DevicePanel& p) { if (p.def().inst && p.def().type == "cortex") p.setState(DeviceState(p.state())); };
  for (DevicePanel* p : fChain->panels()) look(*p);
  eachFloat([&](int, DevicePanel& p) { look(p); });
}

void DevicesDock::trainChanged() {
  for (DevicePanel* p : fChain->panels()) if (p->trainBox()) p->trainBox()->sync();
  eachFloat([](int, DevicePanel& p) { if (p.trainBox()) p.trainBox()->sync(); });
}

bool DevicesDock::trainAt(SkPoint win) const {
  bool on = false;
  auto look = [&](DevicePanel& p) {
    const TrainBox* b = p.trainBox();
    if (!b) return;
    for (const View* v = b; v; v = v->parent()) if (v->hidden()) return;
    on = on || p.winRect().contains(win.x(), win.y());
  };
  if (shows()) for (DevicePanel* p : fChain->panels()) look(*p);
  eachFloat([&](int, DevicePanel& p) { look(p); });
  return on;
}

void DevicesDock::looks() {
  if (!look) return;
  for (DevicePanel* p : fChain->panels()) p->updateLooks(false);
  eachFloat([](int, DevicePanel& p) { p.updateLooks(false); });
  if (!fMods->hidden()) fMods->updateLooks(false);
  modsMoving();
}

void DevicesDock::lanesChanged() {
  Scope here(this, -1);
  looks();
  fStrip->movesChanged();
}

// Modulated dials go on moving while the song stands (Ilja, 22 Dec 2026). While it plays, every frame brings a new
// beat (updateLooks below); standing, the dock asks for frames itself, 60 times a second, and only while a shown dial
// has such a modulator. Only those dials are drawn again.
void DevicesDock::modsMoving() {
  fModsMove = !fMods->hidden() && fMods->dialsMove();
  if (!hidden()) for (DevicePanel* p : fChain->panels()) fModsMove = fModsMove || p->modsMove();
  eachFloat([this](int, DevicePanel& p) { fModsMove = fModsMove || p.modsMove(); });
  if (fModsMove) animate();
}

bool DevicesDock::tick(double t) {
  if ((hidden() && !floats()) || !look || !fModsMove) return false;
  if (t - fBeatT < 0.2 && t >= fBeatT) return true;                 // the song plays: its frames do it
  // its own clock: sharing updateLooks' gate would starve the playing song's looks whenever this ran first in a frame
  if (t - fIdleT < ui::MeterView::gapNow() && t >= fIdleT) return true;
  fIdleT = t;
  if (!hidden()) for (DevicePanel* p : fChain->panels()) p->updateLooks(true);
  eachFloat([](int, DevicePanel& p) { p.updateLooks(true); });
  modsMoving();
  return fModsMove;
}

void DevicesDock::updateLooks(double beat) {
  syncDifference();  // the devices may have gone out of sight with their page
  if ((hidden() && !floats()) || !look || beat == fLookBeat) return;
  if (fLookBeat >= 0) fBeatT = now();  // the beat moves: the song's frames feed the dials, tick() stands back
  if (now() - fLookT < ui::MeterView::gapNow() && now() >= fLookT) return;
  if (window() && !window()->beat(now())) return;  // with the levels and waves, in the same frames
  fLookBeat = beat;
  fLookT = now();
  if (!hidden()) for (DevicePanel* p : fChain->panels()) { p->updateLooks(true); p->setBeat(beat); }
  eachFloat([beat](int, DevicePanel& p) { p.updateLooks(true); p.setBeat(beat); });
  if (!hidden() && !fMods->hidden()) { fMods->setTime(beat, fHost.seconds(beat)); fMods->updateLooks(true); }
  modsMoving();
}

// the lane and the modulators of a dial
void DevicesDock::knobMenuMoving(std::vector<ui::MenuItem>& items, const DeviceState& s, const std::string& pid) {
  const ui::DialLook L = look ? look(pid) : ui::DialLook();
  if (showLane) items.push_back({"Show automation", [this, pid] { showLane(pid); }});
  if (L.lane && laneOff) items.push_back({L.on ? "Automation off" : "Automation on", [this, pid, off = L.on] { laneOff(pid, off); }});
  // every modulator of the track with a tick when it moves this knob, then a new one
  ui::MenuItem mod{"Modulate with"};
  auto open = [this, id = s.id] {
    if (cur() != fTrack && selectTrack) selectTrack(cur());  // from a device's own window: its track shows in the dock
    if (fMods->hidden() || fModsFor != id) openModulators(id);
  };
  fm::Value M = trackValue().get("mods");
  for (size_t i = 0; i < M.size(); ++i) {
    ui::MenuItem m{ModulatorsView::modName(M, (int)i)};
    m.check = true;
    fm::Value R = M.at(i).get("routes");
    for (size_t r = 0; r < R.size(); ++r) m.checked = m.checked || R.at(r).get("pid").str() == pid;
    m.run = [this, open, i, pid, on = m.checked] {
      open();
      fMods->select((int)i);
      if (on) fMods->removePid(pid); else fMods->addPid(pid);
    };
    mod.kids.push_back(m);
  }
  if (!mod.kids.empty()) mod.kids.push_back({"-"});
  for (auto& [type, name] : ModulatorsView::types())
    mod.kids.push_back({"New " + name, [this, open, t = type, pid] { open(); fMods->addMod(t); fMods->addPid(pid); }});
  items.push_back(mod);
  if (knobItems) knobItems(pid, items);
  items.push_back({"-"});
}

void DevicesDock::knobMenu(const DeviceState& s, const std::string& key, SkPoint at) {
  if (!window() || cur() < 0) return;
  const std::string pid = pidOf(s.id, key);
  const bool band = key.rfind("band.", 0) == 0;
  std::vector<ui::MenuItem> items;
  const DevicePanel* dp = panelOf(s.id);
  // a drum pad's dials and those of a Pro EQ band have no lanes
  if (!onMaster() && s.pad < 0 && !pads::own(key) && !band && (!dp || dp->def().automates())) knobMenuMoving(items, s, pid);
  if (const ParamDef* q = !dp || s.type == "vst3" ? nullptr : band ? &eqBandParam(key) : dp->def().param(key)) {  // (a plug-in's numbers are its own)
    std::function<void()> stop;
    if (!band) stop = [this, id = s.id, key] { if (DevicePanel* p = panelOf(id)) p->freeNote(key); };
    ui::MenuItem note = noteMenu(*q, band ? 0 : dp->noteHeld(key), [this, id = s.id, key](double beats) { if (DevicePanel* p = panelOf(id)) p->setNote(key, beats); }, stop);
    if (!note.label.empty()) items.push_back(std::move(note));
  }
  if (dp && s.id == "inst" && s.pad < 0 && key == glideDial(dp->def())) {
    const bool on = deviceValue("inst").get("gkey").num() >= .5;
    ui::MenuItem m{"Glide in steps of the key", [this, on] {
      const fm::Value v = instNow();
      if (v.isObj()) putDevice("inst", on ? fm::objWithout(v, fm::key("gkey")) : fm::objWith(v, fm::key("gkey"), fm::Value::num(1)), "");
    }};
    m.check = true;
    m.checked = on;
    m.tip = "On its way to the next note the glide lands only on notes of the song's key: a quick run instead of a slide";
    items.push_back(std::move(m));
  }
  if (const auto slides = s.id == "inst" ? song::padSlideDials(trackValue()) : std::vector<const ParamDef*>();
      std::any_of(slides.begin(), slides.end(), [&](const ParamDef* q) { return q->k == key; })) {
    const song::PadSlide now = song::padSlide(trackValue());
    const bool on = now.dial && now.dial->k == key;
    ui::MenuItem m{"Slide on the pads moves this", [this, key, on, a = now.amount ? now.amount : 0.5] { setPadSlide(song::padSlideValue(on ? "-" : key, a)); }};
    m.check = true;
    m.checked = on;
    m.tip = "A finger that slides up or down its pad (Push 3, Seaboard, LinnStrument) moves this dial, for its own note only";
    items.push_back(std::move(m));
  }
  items.push_back({"Back to the default", [this, id = s.id, key, band] {
    DevicePanel* p = panelOf(id);
    const ParamDef* q = !p ? nullptr : band ? &eqBandParam(key) : p->def().param(key);
    if (q) p->setValue(key, q->def);
  }});
  openMenu(*window(), scoped(std::move(items)), at);
}

// a dial of a modulator: its lane, the modulators that move it, its default
void DevicesDock::modMenu(const std::string& pid, SkPoint at, std::vector<ui::MenuItem> more) {
  std::string tid, mid, key;
  if (!window() || cur() < 0 || !song::modPidParts(pid, tid, mid, key)) return;
  const fm::Value M = trackValue().get("mods");
  const int own = song::modIndex(M, mid);
  if (own < 0) return;
  std::vector<ui::MenuItem> items;
  const ui::DialLook L = look ? look(pid) : ui::DialLook();
  if (showLane) items.push_back({"Show automation", [this, pid] { showLane(pid); }});
  if (L.lane && laneOff) items.push_back({L.on ? "Automation off" : "Automation on", [this, pid, off = L.on] { laneOff(pid, off); }});
  ui::MenuItem mod{"Modulate with"};
  // the list again when it is clicked: the song can change under an open menu
  auto link = [this, pid](const std::string& by, const std::string& type, const std::string& device) {
    const fm::Value M = trackValue().get("mods");
    std::vector<fm::Value> xs;
    for (size_t i = 0; i < M.size(); ++i) xs.push_back(M.at(i));
    int to = song::modIndex(M, by);
    if (to < 0 && !type.empty()) { xs.push_back(ModulatorsView::modNew(type, device)); to = (int)xs.size() - 1; }
    if (to < 0) return;
    const fm::Value one = xs[(size_t)to], R = one.get("routes");
    std::vector<fm::Value> rs;
    bool had = false;
    for (size_t r = 0; r < R.size(); ++r) if (R.at(r).get("pid").str() == pid) had = true; else rs.push_back(R.at(r));
    if (!had) {
      if (song::modFull(one)) return;
      fm::ObjBuilder r;
      r.set(fm::key("pid"), fm::Value::str(pid));
      r.set(fm::key("d"), fm::Value::num(.35));
      rs.push_back(r.build());
    }
    xs[(size_t)to] = fm::objWith(one, fm::key("routes"), fm::makeArr(std::move(rs)));
    fHost.setMods(fm::makeArr(std::move(xs)));
  };
  const std::string device = ModulatorsView::deviceOf(trackValue(), M.at((size_t)own));
  for (size_t i = 0; i < M.size(); ++i) {
    const std::string id(M.at(i).get("id").str());
    if (song::modLoops(M, id, pid)) continue;  // itself, or one that it moves
    ui::MenuItem m{ModulatorsView::modName(M, (int)i), [link, id] { link(id, "", ""); }};
    m.check = true;
    const fm::Value R = M.at(i).get("routes");
    for (size_t r = 0; r < R.size(); ++r) m.checked = m.checked || R.at(r).get("pid").str() == pid;
    mod.kids.push_back(std::move(m));
  }
  if (!mod.kids.empty()) mod.kids.push_back({"-"});
  for (auto& [type, name] : ModulatorsView::types()) mod.kids.push_back({"New " + name, [link, t = type, device] { link("", t, device); }});
  items.push_back(std::move(mod));
  if (knobItems) knobItems(pid, items);
  for (ui::MenuItem& m : more) items.push_back(std::move(m));  // a note length for a dial that counts time
  items.push_back({"-"});
  items.push_back({"Back to the default", [this, mid, key] {
    const fm::Value M = trackValue().get("mods");
    const int i = song::modIndex(M, mid);
    const song::ModDial* q = i < 0 ? nullptr : song::modDial(std::string(M.at((size_t)i).get("type").str()), key);
    if (!q) return;
    std::vector<fm::Value> xs;
    for (size_t k = 0; k < M.size(); ++k) xs.push_back((int)k == i ? song::modDialSet(M.at(k), key, q->def.def) : M.at(k));
    fHost.setMods(fm::makeArr(std::move(xs)));
  }});
  openMenu(*window(), scoped(std::move(items)), at);
}

void DevicesDock::knobSpots(std::vector<KnobSpot>& out) const {
  if (fTrack < 0 || (size_t)fTrack >= fTracks.size()) return;
  auto add = [&](const std::string& pid, const View* v, SkRect r) {
    const SkRect a = v->winRect(), b = winRect();
    const float to = 1 / winScale(), k = v->winScale() * to;  // the devices are drawn at a size of their own
    out.push_back({pid, SkRect::MakeXYWH((a.left() - b.left()) * to + r.left() * k, (a.top() - b.top()) * to + r.top() * k, r.width() * k, r.height() * k)});
  };
  const std::string t = "t:" + trackId() + ":";
  add(onMaster() ? "ms" : t + "vol", fStrip, fStrip->rect(TrackStrip::Fader));
  if (!onMaster()) add(t + "pan", fStrip, fStrip->rect(TrackStrip::Pan));
  for (TrackStrip::Part p : {TrackStrip::Send0, TrackStrip::Send1, TrackStrip::Gain, TrackStrip::Width})
    if (const std::string pid = fStrip->pidOf(p); !pid.empty()) add(pid, fStrip, fStrip->rect(p));
  for (DevicePanel* p : fChain->panels()) {
    p->eachDial([&](const std::string& key, const ui::View* d) { add(pidOf(p->state().id, key), d, d->bounds()); });
    if (PicControls* c = p->picControls(); !c->hidden())
      for (auto& s : c->spots()) if (p->dial(s.what) || p->slider(s.what)) add(pidOf(p->state().id, s.what), c, s.r);
  }
}

void DevicesDock::setTrack(int i) {
  if (i < 0 || (size_t)i >= fTracks.size()) return;
  if (i != fTrack && fChg.on) endChange(true);
  if (i != fTrack) endTry();
  if (QuickAdd* q = quickWindow(); q && i != fTrack) q->close();  // it was for the other track
  if (SketchPicker* p = sketchWindow(); p && i != fTrack) p->close();
  Scope here(this, -1);
  flush();
  if (i != fTrack && !fMods->hidden()) closeModulators();
  if (i != fTrack) fPicks.clear(), fPickFrom.clear();
  fTrack = i;
  syncDifference();
  rebuild();
}

// ---- a device in the hand: one of the row by its name, or one out of the browser. Over the row the devices part where it lands
bool DevicesDock::overRow(SkPoint win) const {
  return !fChain->hidden() && !fMain->hidden() && !hidden() && fChain->winRect().contains(win.x(), win.y());
}

int DevicesDock::landing(SkPoint win, bool note) {
  const bool over = overRow(win);
  const float in = 40 * winScale();
  const SkRect r = fChain->winRect();
  fChain->edge(!over ? 0 : win.x() < r.left() + in ? -1 : win.x() > r.right() - in ? 1 : 0);
  const int g = over ? fChain->gapAt(win.x()) : -1;
  return fChain->takes(g, note) ? g : -1;
}

void DevicesDock::dragMark(SkPoint win, SkRect mark, bool line, SkColor col, const std::string& text) {
  if (!fDrag) {
    auto m = std::make_unique<DragMark>();
    m->width(window()->size().width() - 2 * DragMark::kEdge).height(window()->size().height() - 2 * DragMark::kEdge);
    fDrag = static_cast<DragMark*>(window()->openLayer(std::move(m), {0, 0}, false, false));
  }
  fDrag->show(win, mark, line, col, text);
}

void DevicesDock::dragEnd() {
  if (fDrag && window()) window()->closeLayer(fDrag);
  fDrag = nullptr;
  fDragOn = nullptr;
  fLibOn = fLibIn = false;
  fChain->edge(0);
  fChain->slot(-1);
}

void DevicesDock::dragDevice(const std::string& id, int phase, SkPoint win, bool copy) {
  if (cur() == fTrack && fPicks.size() > 1 && fHost.picked(id)) {
    dragSome(fPicks, std::to_string(fPicks.size()) + " devices", phase, win, copy);
    return;
  }
  dragSome({id}, "", phase, win, copy);
}

void DevicesDock::dragNew(const DeviceDef& d, const std::string& preset, int phase, SkPoint win) {
  if (phase == 3 || fTrack < 0 || !window()) { dragEnd(); return; }
  const bool over = overRow(win);
  const int g = landing(win, d.midi && !d.inst);
  SkRect mark = SkRect::MakeEmpty();
  std::string text = d.name;
  bool lands = false;
  // on a track of the song or a channel of the Mixer: it goes to that one
  int to = -1;
  auto overBrowser = [&] {
    for (const View* v = window()->viewUnder(win, fDrag); v; v = v->parent()) if (v == fBrowser) return true;
    return false;
  };
  if (!over && trackAt && !overBrowser()) {
    SkRect r = SkRect::MakeEmpty();
    to = trackAt(win, r);
    if (to == -1 && fTracks.size() && isMaster(fTracks.at(fTracks.size() - 1))) to = (int)fTracks.size() - 1;
    if (to >= 0 && (size_t)to < fTracks.size()) {
      const fm::Value t = fTracks.at((size_t)to);
      const std::string name = isMaster(t) ? "the Master" : std::string(t.get("name").str());
      mark = r;
      if (d.inst) {
        lands = t.get("kind").str() == "inst";
        text = lands ? (t.get("inst").isObj() ? "Change " + name + " to " + d.name : d.name + " for " + name) : name + " takes effects only";
      } else {
        lands = !(d.midi && t.get("kind").str() != "inst");
        text = lands ? "Add " + d.name + " to " + name : d.name + ": for tracks with an instrument";
      }
    } else to = -1;
  }
  if (to >= 0) {
    if (phase == 2) {
      dragEnd();
      if (!lands) return;
      fBrowser->used(d);
      const Insert was = std::exchange(fInsert, Insert{});
      {
        Scope at(this, to);
        addDevice(d, preset);
      }
      fInsert = was;
      if (to != fTrack && !hidden() && selectTrack) selectTrack(to);  // they show what they have now
      else if (hidden()) window()->notify(d.name + " is on " + std::string(fTracks.at((size_t)to).get("name").str()), 1);
      return;
    }
    fChain->slot(-1);
    dragMark(win, mark, false, d.color, text);
    fDragOn = nullptr;
    return;
  }
  if (d.inst) {  // it takes the place of the instrument, no gap opens
    lands = over && !onMaster();
    if (over && onMaster()) text = "The Master takes effects only";
    for (auto& s : fChain->spots()) if (lands && s.inst && mark.isEmpty()) mark = s.v->winRect();
    if (lands) text = (mark.isEmpty() ? "Use " : "Change to ") + d.name;
    if (!mark.intersect(fChain->winRect())) mark = SkRect::MakeEmpty();
  } else if (over) {
    lands = fChain->takes(g, d.midi);
    text = lands ? "Add " + d.name : d.name + (d.midi ? ": before the instrument" : ": after the instrument");
  }
  if (phase == 2) {
    const std::string before = !d.inst && lands ? fChain->gap(g)->before() : "";
    dragEnd();
    if (!lands) return;
    fBrowser->used(d);
    const Insert was = fInsert;
    fInsert = {!d.inst, d.midi, before, false};
    addDevice(d, preset);
    fInsert = was;
    return;
  }
  fChain->slot(d.inst ? -1 : g, d.color);
  dragMark(win, mark, false, d.color, text);
  fDragOn = [this, &d, preset, win] { dragNew(d, preset, 1, win); };
}

// the channel panel beside the devices: the track as it is now, and whether one of its effects turns it down
void DevicesDock::stripTrack() {
  const fm::Value t = trackValue(), fx = t.get("fx");
  fStrip->setTrack(t, fTrack, fTracks);
  fDowns.clear();
  if (turnsDown && !t.get("fxByp").boolean())
    for (size_t i = 0; i < fx.size(); ++i)
      if (const std::string id(fx.at(i).get("id").str()); turnsDown(id)) fDowns.push_back(id);
  fStrip->setTurnsDown(!fDowns.empty());
}

void DevicesDock::rebuild() {
  if (fDrag) dragEnd();  // the device in the hand is about to go
  Scope here(this, -1);
  if (fGridWin) fGridWin->refresh();
  syncPlaces();
  if (fTrack < 0 || (size_t)fTrack >= fTracks.size()) {
    fStrip->setTrack(fm::Value(), -1);
    fShape.clear();
    fGroups.clear();
    fPicks.clear();
    fChain->setDevices({});
    return;
  }
  fShape = shape();
  syncMacros();
  fm::Value t = trackValue();
  stripTrack();
  auto list = shownDevices(t);
  fInfo->setText(!list.empty() ? "" : onMaster() ? "No effects on the Master. Press \xEF\xBC\x8B Add effect to choose one" : "No devices on this track. Press \xEF\xBC\x8B Add effect to choose one");
  for (auto& s : list) {
    DevicePanel* p = fChain->panel(s.id);
    if (p && s.type != "vst3" && p->state().type == s.type && p->state().v == s.v && p->state().s == s.s) s.preset = p->state().preset;  // a device added or removed beside it: this one still shows its preset's name
    else if (!s.inst && s.preset.empty() && s.pad < 0)  // a song just opened, another track: the name comes from the settings
      if (const DeviceDef* d = Catalog::get().fx(s.type)) s.preset = presetLike(*d, s);
  }
  for (auto& s : list)
    for (auto& b : fBack) if (b.id == s.id && b.type == s.type && b.v == s.v && b.s == s.s) s.preset = b.preset;
  fBack.clear();
  {  // the "+" before the first device: on a track with an instrument it adds a note effect
    bool inst = false;
    for (auto& s : list) inst |= s.inst;
    fArrow->set(inst, list.empty() || list[0].inst ? "" : list[0].id, !list.empty());
  }
  fGroups = groupsNow();
  syncSketch();
  fChain->setDevices(list, trackId(), fGroups);
  showPicks();
  looks();
}

void DevicesDock::pickTrack() {
  if (!window()) return;
  std::vector<ui::MenuItem> items;
  for (size_t i = 0; i < fTracks.size(); ++i) {
    std::string n(fTracks.at(i).get("name").str());
    items.push_back({n.empty() ? "Track " + std::to_string(i + 1) : n, [this, i] { setTrack((int)i); }});
  }
  SkRect r = fStrip->winRect();
  SkRect n = fStrip->rect(TrackStrip::Name);
  openMenu(*window(), items, {r.left() + n.left(), r.top() + n.bottom() + 2});
}

void DevicesDock::pickDevice(const DeviceDef& d, const std::string& preset) {
  if (fChosen) {  // "+ Instrument": now the track is made, with this instrument
    const fm::Value v = freshDevice(d, preset);
    if (!v.isObj()) return;
    auto made = std::move(fChosen);
    closeBrowser();
    made(d, v);
    return;
  }
  if (!fChg.on) {  // the click before it has it on the track already
    if (tryDevice(d, preset)) closeBrowser();
    else addDevice(d, preset);
    return;
  }
  swapDevice(d, preset);
  endChange(true);
}

fm::Value DevicesDock::freshDevice(const DeviceDef& d, const std::string& preset, bool sounds) {
  const std::string id = d.inst ? "inst" : newId("fx");
  const fm::Value v = d.inst ? newInst(d) : newFx(d, id);
  if (preset.compare(0, kOwnPreset.size(), kOwnPreset) == 0) {
    const std::string n = preset.substr(kOwnPreset.size());
    if (const std::string f = fOwn.sounds(d.type, d.inst, n); !f.empty() && (!sounds || !(bringSounds && bringSounds(f)))) return {};
    return fOwn.apply(d.type, d.inst, n, v);
  }
  if (d.plug() && !preset.empty()) {  // one of its own (devices/plug_presets.h)
    Preset p;
    p.id = preset;
    return newDevice(d, id, p);
  }
  for (auto& p : d.presets) if (!preset.empty() && p.id == preset) return newDevice(d, id, p);
  return v;
}

// the song keeps no preset name for an effect or a preset of the user's own: its panel is told
void DevicesDock::showPreset(const std::string& id, const std::string& preset) {
  if (preset.empty()) return;
  for (auto& s : devicesOfTrack(trackValue())) {
    if (s.id != id) continue;
    s.preset = preset;
    if (DevicePanel* p = panelOf(id); p && p->state().type == s.type) p->setState(s);
    else fBack.push_back(s);
  }
}

void DevicesDock::beginChange(const std::string& id) {
  if (fChg.on) endChange(true);
  if (cur() < 0) return;
  const fm::Value t = trackValue();
  Chg c;
  c.on = true;
  c.track = trackId();
  c.id = id;
  c.inst = id == "inst";
  if (c.inst) c.was = t.get("inst");
  else {
    const fm::Value F = t.get("fx");
    for (size_t i = 0; i < F.size(); ++i) if (F.at(i).get("id").str() == id) c.was = F.at(i);
  }
  c.type = c.now = deviceType(c.was);
  if (c.type.empty()) return;
  flush();  // a dial that still moves belongs before this visit
  openBrowser(c.inst);
  fChg = c;
  if (changeStep) changeStep(0);
  fBrowser->setChanging(c.type);
  fBrowser->focus();
}

void DevicesDock::swapDevice(const DeviceDef& d, const std::string& preset) {
  const int at = fChg.on ? trackIndex(fChg.track) : -1;
  if (at < 0 || (d.type == fChg.now && preset == fChg.preset)) return;
  Scope there(this, at);  // (it may be a device in a window of its own, on another track)
  // the next preset of a plug-in that this visit brought in: it stays loaded and only gets the preset. The one that was there
  // before is never touched: Escape brings it back as it was
  if (d.type == fChg.now && !fChg.preset.empty() && plugTakes(fChg.id, d, preset)) { fChg.preset = preset; return; }
  std::string id;
  if (!exchange(fChg.id, d, preset, id)) return;
  fChg.id = id;
  fChg.preset = preset;
  fChg.now = d.type;
  ++fChg.swaps;
}

bool DevicesDock::plugTakes(const std::string& id, const DeviceDef& d, const std::string& preset) {
  if (!d.plug() || !plugPreset || preset.empty()) return false;
  const std::string key(songPlug(deviceValue(id)).get("key").str());
  if (key.empty()) return false;
  plugPreset(key, preset);
  return true;
}

std::string DevicesDock::placeOf(const std::string& id) const {
  const std::string at = trackId() + "/";
  if (id == "inst") return at + id;
  const auto it = fPlaces.find(id);
  return at + (it == fPlaces.end() ? id : it->second);
}

static bool sameValue(const fm::Value& a, const fm::Value& b) { return a.sameNode(b) || fm::json::toText(a) == fm::json::toText(b); }

bool DevicesDock::untouched(const std::string& id) const { return fGave.at == trackId() + "/" + id && sameValue(fGave.v, deviceValue(id)); }

// before `next` comes into its place. A preset nobody turned anything on never takes the place of the user's own settings
void DevicesDock::keepSettings(const std::string& id, const std::string& next) {
  flush();  // a dial that still moves belongs to it
  const fm::Value v = deviceValue(id);
  const std::string type = v.isObj() ? deviceType(v) : "";
  if (type.empty()) return;
  const bool plug = songPlug(v).isObj();
  if (plug && plugLeaves) plugLeaves(v);  // its settings are read now; the song keeps them by its key, also while it is away
  Seen s{v, "", true};
  if (untouched(id)) { s.preset = fGave.preset; s.own = fGave.own || plug; }
  else if (DevicePanel* p = panelOf(id); p && deviceType(v) == p->def().type) s.preset = p->state().preset;
  auto& had = fSeen[placeOf(id)];
  if (!s.own) if (auto it = had.find(type); type == next || (it != had.end() && it->second.own)) return;
  had[type] = s;
}

bool DevicesDock::exchange(const std::string& id, const DeviceDef& d, const std::string& preset, std::string& now) {
  const std::string place = placeOf(id);
  Seen come;
  if (preset.empty())
    if (auto p = fSeen.find(place); p != fSeen.end())
      if (auto it = p->second.find(d.type); it != p->second.end()) come = it->second;
  keepSettings(id, d.type);
  if (!come.v.isObj()) come = {freshDevice(d, preset), preset, false};
  if (!come.v.isObj()) return false;
  now = id;
  if (id == "inst") {
    put("inst", come.v, true);
  } else {
    const fm::Value F = trackValue().get("fx");
    std::vector<fm::Value> xs;
    bool found = false;
    for (size_t i = 0; i < F.size(); ++i) {
      fm::Value f = F.at(i);
      if (f.get("id").str() == id) {
        found = true;
        now = std::string(come.v.get("id").str());
        for (size_t t = 0; t < fTracks.size() && now != id; ++t)  // (Undo may have brought it back somewhere)
          for (size_t k = 0, n = fTracks.at(t).get("fx").size(); k < n; ++k)
            if (fTracks.at(t).get("fx").at(k).get("id").str() == now) { now = newId("fx"); t = fTracks.size() - 1; break; }
        come.v = song::fxTagged(fm::objWith(fm::objWith(come.v, fm::key("id"), fm::Value::str(now)), fm::key("on"), f.get("on")), song::fxTag(f));
        f = come.v;
      }
      xs.push_back(f);
    }
    if (!found) return false;
    fPlaces[now] = place.substr(place.find('/') + 1);
    put("fx", fm::makeArr(std::move(xs)), true);
  }
  fGave = {trackId() + "/" + now, come.v, come.preset, come.own};
  showPreset(now, come.preset);
  return true;
}

bool DevicesDock::tryDevice(const DeviceDef& d, const std::string& preset) {
  if (fChosen || fChg.on || cur() < 0) return false;
  const fm::Value t = trackValue();
  if ((d.inst || d.midi) && (onMaster() || t.get("kind").str() != "inst")) return false;
  flush();
  if (fTry.on && (fTry.track != trackId() || (fTry.id == "inst") != d.inst || !deviceValue(fTry.id).isObj())) endTry();
  if (fTry.on && d.type == fTry.type && preset == fTry.preset) return true;
  if (fTry.on && d.type == fTry.type && !fTry.preset.empty() && plugTakes(fTry.id, d, preset)) { fTry.preset = preset; return true; }
  auto begin = [&](const std::string& id) {
    fTry = {true, trackId(), id, d.type, preset};
    if (tryStep) tryStep(0);
  };
  auto step = [&](const std::function<void()>& f) {
    if (tryStep) tryStep(1);
    f();
    if (tryStep) tryStep(2);
  };
  if (d.inst) {
    const fm::Value was = t.get("inst");
    const std::string type = was.isObj() ? deviceType(was) : "";
    if (!fTry.on) {
      if (type == d.type && preset.empty()) return true;  // it is there already
      begin("inst");
      fBrowser->setBefore(type.empty() ? "" : "inst:" + type);
    } else if (!untouched("inst") && tryStep) tryStep(0);  // something was turned since: that is a step of its own
    step([&] {
      std::string now;
      if (type.empty()) addDevice(d, preset); else exchange("inst", d, preset, now);
    });
  } else {
    const DeviceDef* old = fTry.on ? Catalog::get().fx(fTry.type) : nullptr;
    if (fTry.on && !untouched(fTry.id) && tryStep) tryStep(0);
    if (fTry.on && old && old->midi == d.midi) {
      std::string now = fTry.id;
      step([&] { exchange(fTry.id, d, preset, now); });
      fTry.id = now;
    } else {
      const std::string gone = fTry.on ? fTry.id : "";
      if (!gone.empty()) keepSettings(gone, d.type), step([&] { remove(gone); });  // a note effect stands elsewhere
      else begin("");
      step([&] { addDevice(d, preset); });
      fTry.id = fAdded;
    }
  }
  fTry.type = d.type;
  fTry.preset = preset;
  return true;
}

void DevicesDock::endTry() {
  fTry = {};
  fBrowser->setBefore("");
}

void DevicesDock::songOpened(long no) {
  if (no == fSongNo) return;
  fSongNo = no;
  endTry();
  fSeen.clear();
  fPlaces.clear();
  fGave = {};
}

void DevicesDock::endChange(bool keep) {
  if (!fChg.on) return;
  const Chg c = fChg;
  bool same = c.now == c.type && c.preset.empty();
  if (same) {  // the first one again: nothing happened, or something was turned on it
    Scope there(this, trackIndex(c.track));
    flush();
    same = sameValue(deviceValue(c.id), c.was);
  }
  if (!keep && c.swaps) {  // what was turned on it is there again when it is chosen again
    Scope there(this, trackIndex(c.track));
    if (cur() >= 0) keepSettings(c.id, c.now);
  }
  if (!keep || same) {
    if (changeStep) { if (c.swaps) changeStep(2); }
    else if (const DeviceDef* d = Catalog::get().find(c.type, c.inst)) swapDevice(*d);
  } else if (changeStep && c.swaps) changeStep(1);
  fChg = Chg();
  if (fBrowser->onHush) fBrowser->onHush();
  fBrowser->setChanging("");
  showBrowser(false);
  fMain->setHidden(fFolded);  // (Cards had taken its room)
  relayout();
}

// a "+" in the chain: the browser opens for that place. Note effects: only their group shows (the search finds the rest)
void DevicesDock::insertAt(bool note, const std::string& before, bool plug) {
  if (fTrack < 0) return;
  if (browserOpen() && fInsert.on && !fInsert.used && fInsert.note == note && fInsert.before == before && fInsert.plug == plug) { closeBrowser(); return; }  // the same "+" again
  openBrowser(false);
  fInsert = {true, note, before, false, plug};
  if (plug) fBrowser->setOnly(BrowserDrawer::Plugins);
  if (note) fBrowser->setGroup("MIDI");
  fChain->hold(true, note, before, plug);
}

// the effect that a device added at this place would stand before ("" = at the end of the row)
std::string DevicesDock::beforeAt(float x) const {
  for (auto& s : fChain->spots())
    if (!s.inst && !s.note && s.v && s.v->winRect().left() >= x) return s.id;
  return "";
}

void DevicesDock::syncSketch() {
  fChain->setSketch(cur() < 0 ? nullptr : sketchOf(fTracks, (size_t)cur()));
  if (SketchPicker* p = sketchWindow()) p->show(fChain->sketch());
}

void DevicesDock::setSketch(const std::string& id) {
  if (cur() < 0) return;
  if (onMaster()) {
    if (setMasterSketch) setMasterSketch(id.empty() ? fm::Value() : withSketch(fm::emptyObj(), id).get("sk"));
  } else if (editTrack) {
    editTrack(fTrack, "Choose a drawing", [id](const fm::Value& T, int t) { return withSketch(T.at((size_t)t), id); });
  }
}

void DevicesDock::setHiddenSketches(const std::string& ids) {
  hiddenSketches.clear();
  std::istringstream in(ids);
  for (std::string s; in >> s;) if (findSketch(s)) hiddenSketches.insert(s);
}

SketchPicker* DevicesDock::sketchWindow() const { return View::alive(fSketchPick) && fSketchPick->window() ? static_cast<SketchPicker*>(fSketchPick) : nullptr; }

void DevicesDock::pickSketch(SkPoint at) {
  if (cur() < 0 || !window()) return;
  if (SketchPicker* old = sketchWindow()) old->close();
  if (QuickAdd* q = quickWindow()) q->close();
  auto p = std::make_unique<SketchPicker>(trackValue(), fChain->sketch());
  SketchPicker* P = p.get();
  p->onPick = [this](const std::string& id) { setSketch(id); };
  p->onHide = [this] {
    std::string ids;
    for (auto& s : hiddenSketches) ids += (ids.empty() ? "" : " ") + s;
    if (saveHiddenSketches) saveHiddenSketches(ids);
    syncSketch();
  };
  // the dock lets go when the window does: View::alive() alone says only that some view lives at that address
  p->onGone = [this, a = std::weak_ptr<int>(fAlive)] {
    if (a.lock()) fSketchPick = nullptr;
  };
  fSketchPick = P;
  // over the strip, or beside it where there is no room: the drawing on the track stays in sight
  const SkRect s = fChain->addSlot() ? fChain->addSlot()->winRect() : SkRect::MakeXYWH(at.x(), at.y(), 1, 1);
  const float over = s.top() - 10 - SketchPicker::kH;
  window()->openLayer(std::move(p), over >= 4 ? SkPoint{s.centerX() - SketchPicker::kW / 2, over} : SkPoint{s.left() - 10 - SketchPicker::kW, s.bottom() - SketchPicker::kH}, false, true);
  window()->focus(P->searchField());
}

void DevicesDock::openQuick(std::unique_ptr<QuickAdd> q, SkPoint at) {
  if (QuickAdd* old = quickWindow()) old->close();
  QuickAdd* Q = q.get();
  // the dock lets go when the window does: View::alive() alone says only that some view lives at that address
  q->onGone = [this, Q, before = std::move(q->onGone), a = std::weak_ptr<int>(fAlive)] {
    if (!a.expired() && fQuick == Q) fQuick = nullptr;
    if (before) before();
  };
  fQuick = Q;
  // under the pointer; over it where there is no room, so what was pressed stays in sight
  const float under = at.y() + 14, over = at.y() - 24 - QuickAdd::kH;
  window()->openLayer(std::move(q), {at.x() - 24, under + QuickAdd::kH > window()->size().height() - 4 && over > 0 ? over : under}, false, true);
  window()->focus(Q->searchField());
}

QuickAdd* DevicesDock::quickWindow() const { return View::alive(fQuick) && fQuick->window() ? static_cast<QuickAdd*>(fQuick) : nullptr; }

void DevicesDock::quickAdd(SkPoint at, bool note, const std::string& before, bool plug) {
  if (fTrack < 0 || !window()) return;
  if (QuickAdd* old = quickWindow()) old->close();
  const std::string who = onMaster() ? "the Master" : std::string(trackValue().get("name").str());
  auto q = std::make_unique<QuickAdd>(plug ? "Add a plug-in to " + who : note ? "Add a note effect to " + who : "Add an effect to " + who,
                                      [this, note, plug](const std::string& w) { return fBrowser->quickFind(w, false, note, plug, onMaster()); }, plugPicVersion);
  const bool placed = note || plug || !before.empty();
  fInsert = {placed, note, before, false, plug};
  if (placed) fChain->hold(true, note, before, plug);
  q->onPick = [this](const DeviceDef& d, const std::string& preset) {
    fBrowser->used(d);
    addDevice(d, preset);
  };
  q->onWhole = [this, placed, note, before, plug](const std::string& w) {
    if (placed) insertAt(note, before, plug); else openBrowser(false);
    if (!w.empty()) fBrowser->setQuery(w);
    fBrowser->focus();
  };
  q->onGone = [this, no = ++fQuickNo, a = std::weak_ptr<int>(fAlive)] {
    if (a.expired() || no != fQuickNo) return;  // (a press beside it: it may be told after the next one opened)
    fInsert = {};
    fChain->hold(false);
  };
  openQuick(std::move(q), at);
}

void DevicesDock::quickInstrument(SkPoint at, std::function<void(const DeviceDef&, const fm::Value&)> made) {
  if (!window() || (!made && (fTrack < 0 || onMaster()))) return;
  auto q = std::make_unique<QuickAdd>(made ? "New track with the instrument" : "An instrument for " + std::string(trackValue().get("name").str()),
                                      [this](const std::string& w) { return fBrowser->quickFind(w, true, false, false, false); }, plugPicVersion);
  q->onPick = [this, made](const DeviceDef& d, const std::string& preset) {
    fBrowser->used(d);
    if (!made) { addDevice(d, preset); return; }
    if (const fm::Value v = freshDevice(d, preset); v.isObj()) made(d, v);
  };
  q->onWhole = [this, made](const std::string& w) {
    if (made) chooseInstrument(made); else openBrowser(true);
    if (!w.empty()) fBrowser->setQuery(w);
    fBrowser->focus();
  };
  openQuick(std::move(q), at);
}

void DevicesDock::openBrowser(bool inst) {
  fInsert = {};
  endTry();
  fChain->hold(false);
  if (fChg.on) endChange(true);
  const bool aside = browserStandsAside();
  if (!fDrawerOn.empty() && !aside) openDrawer("");
  fAskDone = nullptr;
  if (!aside) setFolded(false);
  if (fChosen) closeBrowser();  // another way into the browser: the waiting "+ Instrument" is dropped
  showBrowser(true);
  fBrowser->clearSearch();
  fBrowser->setMode(inst);
  relayout();
}
void DevicesDock::toggleBrowser() {
  if (browserOpen()) { closeBrowser(); return; }
  const auto [t, tag] = fBrowser->lastTab();
  openBrowser(fBrowser->instMode());
  fBrowser->showTab(t, tag);
  fBrowser->focus();
}
void DevicesDock::openSamples() {
  openBrowser(fBrowser->instMode());
  fBrowser->showSamples();
}
void DevicesDock::openPluginBrowser(bool inst) {
  openBrowser(inst);
  fBrowser->setOnly(BrowserDrawer::Plugins);
}
void DevicesDock::openModulators(const std::string& deviceId) {
  if (cur() < 0) return;
  setFolded(false);
  fModsFor = deviceId;
  const DeviceDef* def = nullptr;
  if (DevicePanel* p = panelOf(deviceId)) def = &p->def();
  fMods->set(trackValue().get("mods"), trackId(), def, deviceId);
  fMods->setHidden(false);
  relayout();
}
void DevicesDock::closeModulators() {
  fMods->setHidden(true);
  fModsFor.clear();
  relayout();
}

void DevicesDock::closeBrowser(bool back) {
  if (fChg.on) { endChange(!back); return; }
  if (fTry.on && back) {
    flush();
    if (untouched(fTry.id) && tryStep) tryStep(3);  // (once something was turned on it, it is the user's: it stays)
  }
  endTry();
  fChosen = nullptr;
  if (fBrowser->onHush) fBrowser->onHush();
  fInsert = {};
  fChain->hold(false);
  showBrowser(false);
  fBrowser->setAsk(false);
  fMain->setHidden(fFolded);
  relayout();
  auto done = std::move(fAskDone);
  fAskDone = nullptr;
  if (done) done();
}

// "+ Instrument": the browser asks which one first; `made` runs with the choice, closing the browser drops it
void DevicesDock::chooseInstrument(std::function<void(const DeviceDef&, const fm::Value&)> made, std::function<void()> done) {
  openBrowser(true);
  fChosen = std::move(made);
  fAskDone = std::move(done);
  fBrowser->setAsk(true);
  if (place() == Place::Drawer) fMain->setHidden(true);  // the shown devices belong to another track
  fBrowser->focus();
}

// what is left for the browser between the arrangement's ruler and the bars under the dock
float DevicesDock::browserRoom(bool withDevices) const {
  if (!parent() || !window()) return 560;
  float h = window()->size().height() - 26 - 62 - (withDevices ? 216 : 0);  // the dock's bar, top bar + ruler, the devices
  bool after = false;
  for (auto& k : parent()->children()) {
    if (after && !k->hidden()) h -= k->frame().height();
    after |= k.get() == this;
  }
  return std::max(200.f, h);
}

// ---- the Browser as a window of its own (Ilja, 23 Dec 2026): the same view, moved out of the dock and back
class BrowserWindow : public View {
 public:
  BrowserWindow(float w, float h) {
    winId = "Browser";
    stays = true;  // Escape goes to the Browser itself, which closes by its own way out
    outset = 14;
    width(w).height(h).alignItems(3);
  }
  std::function<void(SkSize, bool done)> onResize;
  std::string describe() const override { return "browser window"; }
  float cornerRadius() const override { return windowCorner(); }
  bool dragsLayer(SkPoint p) const override { return !sizer().contains(p.x(), p.y()); }
  void paint(SkCanvas* c, const Ctx&) override {
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(withAlpha(SK_ColorBLACK, 0.16f));
    for (float o : {10.f, 6.f, 3.f}) c->drawRRect(SkRRect::MakeRectXY(bounds().makeOutset(o, o).makeOffset(0, 2), windowCorner() + o, windowCorner() + o), p);
  }
  void paintOver(SkCanvas* c, const Ctx& x) override {
    SkPaint p;
    p.setAntiAlias(true);
    p.setStroke(true);
    p.setStrokeWidth(1);
    p.setColor(winEdge(withAlpha(x.th.ink, 0.16f)));
    c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(.5f, .5f), windowCorner(), windowCorner()), p);
    p.setColor(withAlpha(x.th.ink, 0.4f));
    const SkRect s = sizer();
    for (float k : {5.f, 9.f}) c->drawLine(s.right() - 5 - k, s.bottom() - 5, s.right() - 5, s.bottom() - 5 - k, p);
  }
  SkRect sizer() const { const SkRect b = bounds(); return SkRect::MakeLTRB(b.right() - 18, b.bottom() - 18, b.right(), b.bottom()); }
};

namespace {
class BrowserSizer : public View {  // the lower right corner: another size
 public:
  explicit BrowserSizer(BrowserWindow* w) : fW(w) {
    YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
    YGNodeStyleSetPosition(node(), YGEdgeRight, 0);
    YGNodeStyleSetPosition(node(), YGEdgeBottom, 0);
    width(18).height(18);
    tip = "Drag for another size";
  }
  bool dragsLayer(SkPoint) const override { return false; }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.button != 0) return false;
    const SkRect r = winRect();
    const SkPoint at{r.left() + p.x(), r.top() + p.y()};
    if (e.kind == PointerEvent::Down) { fAt = at; fFrom = {fW->frame().width(), fW->frame().height()}; fOn = true; return true; }
    if (!fOn) return false;
    if (e.kind == PointerEvent::Up) fOn = false;
    if (fW->onResize) fW->onResize({fFrom.width() + at.x() - fAt.x(), fFrom.height() + at.y() - fAt.y()}, e.kind == PointerEvent::Up);
    return true;
  }

 private:
  BrowserWindow* fW;
  SkPoint fAt{0, 0};
  SkSize fFrom{0, 0};
  bool fOn = false;
};
constexpr float kBrowserMinW = 620, kBrowserMinH = 260;

class SideGrip : public View {  // the panel's edge at the song: another width
 public:
  explicit SideGrip(bool right) : fRight(right) {
    YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
    for (YGEdge e : {right ? YGEdgeLeft : YGEdgeRight, YGEdgeTop, YGEdgeBottom}) YGNodeStyleSetPosition(node(), e, 0);
    width(5);
    outset = 0;
    cursor = Cursor::SizeH;
    tip = "Drag for another width. Double-click: as wide as it was";
  }
  std::function<void(float x, bool done)> onMove;  // window points
  std::function<void()> onUsual;
  void hoverChanged() override { invalidate(); }
  void paint(SkCanvas* c, const Ctx& x) override {
    if (!hovered() && !fOn) return;
    SkPaint p;
    p.setColor(x.th.accent);
    c->drawRect(SkRect::MakeXYWH(fRight ? 0 : bounds().right() - 2, 0, 2, bounds().bottom()), p);
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.button != 0) return false;
    const float at = winRect().left() + p.x() * winScale();
    if (e.kind == PointerEvent::Down) {
      if (e.clicks >= 2) { if (onUsual) onUsual(); return true; }
      fOn = true;
      fOff = (fRight ? winRect().left() : winRect().right()) - at;
      return true;
    }
    if (!fOn) return false;
    if (e.kind == PointerEvent::Up) { fOn = false; invalidate(); }
    if (onMove) onMove(at + fOff, e.kind == PointerEvent::Up);
    return true;
  }

 private:
  const bool fRight;
  bool fOn = false;
  float fOff = 0;
};
}  // namespace

// the Browser as a tall panel beside the song (dock.h): only its ground, the line at the song and the grip on it
class BrowserSide : public View {
 public:
  const bool right;
  BrowserSide(float w, float h, bool atRight) : right(atRight) {
    YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
    YGNodeStyleSetPosition(node(), YGEdgeLeft, 0);
    YGNodeStyleSetPosition(node(), YGEdgeTop, 0);
    width(w).height(h).alignItems(3);
    clips = true;
    outset = 0;
  }
  std::string describe() const override { return "browser panel"; }
  bool pointer(const PointerEvent& e, SkPoint) override { return e.kind == PointerEvent::Down; }
  void paint(SkCanvas* c, const Ctx& x) override {
    if (glassPart("browser")) return;  // the Browser in it is glass and stands over the song
    SkPaint p;
    p.setColor(x.th.flat ? x.th.panel : mix(x.th.chrome, x.th.bg, 0.5f));
    c->drawRect(bounds(), p);
  }
  void paintOver(SkCanvas* c, const Ctx& x) override {
    SkPaint p;
    p.setColor(x.th.line);
    c->drawRect(SkRect::MakeXYWH(right ? 0 : bounds().right() - 1, 0, 1, bounds().bottom()), p);
  }
};

ui::View* DevicesDock::browserWindow() const { return fBrowserWin; }

// what the browser can fill, as if it were a drawer over the whole width
SkSize DevicesDock::browserSpace() const {
  if (fBrowserWin) return {fFloatSize.width() + 2 * DeviceChain::kSide, fFloatSize.height()};
  if (fBrowserSide) return {fSideW + 2 * DeviceChain::kSide, fSideH};
  return window() ? window()->size() : SkSize{1280, 800};
}

void DevicesDock::placeBrowser(Place to) {
  if (!window() || (to == place() && !(fBrowserSide && fBrowserSide->right != fRight))) return;
  Window* w = window();
  BrowserWindow* oldWin = std::exchange(fBrowserWin, nullptr);
  BrowserSide* oldSide = std::exchange(fBrowserSide, nullptr);
  std::unique_ptr<View> v = fBrowser->parent()->takeChild(fBrowser);
  if (to == Place::Drawer) {
    addChild(std::move(v));
    std::vector<View*> o;  // to its place above the drawers
    for (auto& k : children()) if (k.get() != fBrowser) { if (k.get() == fDrawerBox) o.push_back(fBrowser); o.push_back(k.get()); }
    orderChildren(o);
    fBrowser->grow(0);
    YGNodeStyleSetFlexBasisAuto(fBrowser->node());
    fBrowser->shrink(1);
    fBrowser->height(270);
  } else {
    YGNodeStyleSetHeightAuto(fBrowser->node());
    if (to == Place::Side) {
      View* host = sideHost();
      fSideW = std::min(fSideW, std::max(kSideW, std::floor(w->size().width() * 0.5f)));  // kept from a larger window
      auto s = std::make_unique<BrowserSide>(fSideW, fSideH, fRight);
      BrowserSide* p = fBrowserSide = s.get();
      p->addChild(std::move(v));
      auto* g = p->add<SideGrip>(p->right);
      auto put = [this, p](float wide, bool done) {
        wide = std::floor(std::clamp(wide, kSideW, std::max(kSideW, std::min(kSideMost, window()->size().width() * 0.5f))));
        if (wide != fSideW) {
          fSideW = wide;
          p->width(wide);
          fBrowser->setSlimWidth(wide);
          fBrowser->invalidate();
          if (onSide) onSide();
        }
        if (done) sideSaved();
      };
      g->onMove = [put, p](float x, bool done) { put((p->right ? p->winRect().right() - x : x - p->winRect().left()) / p->winScale(), done); };
      g->onUsual = [put] { put(kSideW, true); };
      host->addChild(std::move(s));
    } else {
      const SkSize s = w->size();
      if (fFloatSize.isEmpty()) fFloatSize = {std::min(1040.f, s.width() - 60), std::min(560.f, s.height() - 140)};
      fFloatSize = {std::clamp(fFloatSize.width(), kBrowserMinW, std::max(kBrowserMinW, s.width() - 16)), std::clamp(fFloatSize.height(), kBrowserMinH, std::max(kBrowserMinH, s.height() - 60))};
      auto win = std::make_unique<BrowserWindow>(fFloatSize.width(), fFloatSize.height());
      BrowserWindow* b = win.get();
      b->onResize = [this, b](SkSize z, bool done) {
        const SkSize s = window()->size();
        const SkRect r = b->frame();
        z = {std::clamp(z.width(), kBrowserMinW, std::max(kBrowserMinW, s.width() - r.left())), std::clamp(z.height(), kBrowserMinH, std::max(kBrowserMinH, s.height() - r.top()))};
        if (z != fFloatSize) { fFloatSize = z; b->width(z.width()).height(z.height()); b->relayout(); fBrowser->invalidate(); }
        if (done) floatSaved();
      };
      w->openLayer(std::move(win), {std::floor((s.width() - fFloatSize.width()) / 2), 84}, false, false);
      fBrowserWin = b;
      b->addChild(std::move(v));
      b->add<BrowserSizer>(b);
    }
    fBrowser->grow(1);
  }
  if (oldWin) w->closeLayer(oldWin);
  if (oldSide) oldSide->parent()->removeChild(oldSide);
  sideRoom();
  fBrowser->setSlimWidth(fSideW);
  fBrowser->setSlim(fBrowserSide != nullptr);
  fBrowser->setFloating(fBrowserWin != nullptr);
  relayout();
}

void DevicesDock::showBrowser(bool on) {
  if (on) placeBrowser(wanted());
  if (on) fBrowser->setSlim(fBrowserSide != nullptr);
  fBrowser->setHidden(!on);
  if (!on) placeBrowser(Place::Drawer);
  if (onSide) onSide();
}

bool DevicesDock::browserShows() const {
  if (!browserOpen()) return false;
  for (const View* v = fBrowser; v; v = v->parent()) if (v->hidden()) return false;
  return true;
}

// the panel stands in another place now (beside the song, or over it as glass)
void DevicesDock::sideMoved() {
  if (!fBrowserSide) return;
  View* host = sideHost ? sideHost() : nullptr;
  if (!host || fBrowserSide->parent() == host) return;
  host->addChild(fBrowserSide->parent()->takeChild(fBrowserSide));
  relayout();
  if (onSide) onSide();
}

void DevicesDock::setSideHeight(float h) {
  if (h == fSideH || h < 60) return;
  fSideH = h;
  if (fBrowserSide) { fBrowserSide->height(h); fBrowser->invalidate(); }
}

void DevicesDock::setBrowserAt(BrowserAt at) {
  fFloat = at == BrowserAt::Window;
  if (!fFloat) fRight = at == BrowserAt::Right;  // (the window keeps the side it came from)
  if (browserOpen()) {
    placeBrowser(wanted());
    if (place() != Place::Drawer) fMain->setHidden(fFolded);
    if (onSide) onSide();
    fBrowser->focus();
  }
  sideSaved();
  floatSaved();
}

void DevicesDock::sideSaved() { if (saveBrowserPlace) saveBrowserPlace((fRight ? "right " : "left ") + std::to_string((int)fSideW)); }
void DevicesDock::setBrowserPlace(const std::string& s) {
  std::string how;
  float w = 0;
  std::istringstream(s) >> how >> w;
  fRight = how == "right";  // ("side" and "wide" of versions before: left)
  if (w >= kSideW) fSideW = std::min(w, kSideMost);
}

void DevicesDock::floatBrowser(bool on) {
  fFloat = on;
  if (browserOpen()) placeBrowser(wanted());
  if (onSide) onSide();
  if (on && fMain) fMain->setHidden(fFolded);
  floatSaved();
}

// The window let go with the pointer at the left or right edge of the app becomes the panel there. While it is held there, the
// place it would take is lit
int DevicesDock::edgeAt(SkPoint win) const {
  constexpr float kNear = 28;
  const Window* w = window();
  if (!w || !sideHost || !sideHost()) return 0;
  return win.x() < kNear ? -1 : win.x() > w->size().width() - kNear ? 1 : 0;
}

void DevicesDock::showEdge(int edge) {
  Window* w = window();
  if (!edge || !w) {
    if (fEdge && w) w->closeLayer(fEdge);
    fEdge = nullptr;
    return;
  }
  if (!fEdge) {
    auto m = std::make_unique<DragMark>();
    m->width(w->size().width() - 2 * DragMark::kEdge).height(w->size().height() - 2 * DragMark::kEdge);
    fEdge = static_cast<DragMark*>(w->openLayer(std::move(m), {0, 0}, false, false));
  }
  const SkRect host = sideArea ? sideArea() : sideHost()->parent()->winRect();
  fEdge->show({0, 0}, SkRect::MakeXYWH(edge < 0 ? host.left() : host.right() - fSideW, host.top(), fSideW, host.height()), false, w->theme().accent, "");
}

void DevicesDock::browserMoved(View* layer, SkPoint at, bool done) {
  if (!fBrowserWin || layer != fBrowserWin) return;
  const int edge = edgeAt(at);
  showEdge(done ? 0 : edge);
  if (!done || !edge) return;
  window()->places.erase("Browser");  // the next time it opens in the middle, not half outside
  if (window()->onPlaced) window()->onPlaced();
  setBrowserAt(edge < 0 ? BrowserAt::Left : BrowserAt::Right);
}

void DevicesDock::pullBrowser(SkPoint at, SkPoint grab, bool done) {
  Window* w = window();
  if (!w) return;
  if (!fBrowserWin) floatBrowser(true);
  if (!fBrowserWin) return;
  const float gx = std::min(grab.x(), fFloatSize.width() - 60);  // held where it was taken
  const SkPoint p{std::clamp(at.x() - gx, 60 - fFloatSize.width(), w->size().width() - 60), std::clamp(at.y() - grab.y(), 0.f, w->size().height() - 40)};
  w->placeLayer(fBrowserWin, p);
  if (done) { w->places["Browser"] = p; if (w->onPlaced) w->onPlaced(); }
  browserMoved(fBrowserWin, at, done);
}

void DevicesDock::floatSaved() {
  if (saveBrowserFloat) saveBrowserFloat(std::to_string((int)fFloat) + " " + std::to_string((int)fFloatSize.width()) + " " + std::to_string((int)fFloatSize.height()));
}
void DevicesDock::setBrowserFloat(const std::string& s) {
  int on = 0;
  float w = 0, h = 0;
  std::istringstream(s) >> on >> w >> h;
  fFloat = on != 0;
  fFloatSize = {std::max(0.f, w), std::max(0.f, h)};
}
void DevicesDock::browserHome() {
  if (place() == Place::Drawer) return;
  fBrowser->setHidden(true);
  placeBrowser(Place::Drawer);
}

// Cards (h = 0) takes all of that; the devices step aside meanwhile
void DevicesDock::browserHeight(float h) {
  if (fBrowser->hidden()) return;
  if (fBrowserWin || fBrowserSide) { fMain->setHidden(fFolded); return; }  // it takes nothing from the devices
  fMain->setHidden(h <= 0 || (bool)fChosen);
  // h < 0: a page that things are dragged out of onto the tracks (Files): the devices step aside as for the large
  // pictures, and the tracks keep room above it
  fBrowser->height(h < 0 ? std::clamp(browserRoom(false) - 300, 240.f, 460.f) : h == 0 ? browserRoom(false) : std::max(200.f, h));
  relayout();
}

void DevicesDock::changed(const DeviceState& st, const std::string& key) {
  if (cur() < 0) return;
  DeviceState s = st;  // (the panel's own state: it can be read again from the song below)
  fm::Value t = trackValue();
  if (s.type == "sdly" && !s.inst) { delayChanged(s, key); return; }
  // a moved number goes to the engine live; everything else (on, preset, choices) needs a new scene
  bool live = key != "on" && key != "preset" && (s.v.count(key) || liveText(s, key) || key.rfind("band", 0) == 0 || (key == "steps" && !s.steps.empty()));
  const bool plug = s.type == "vst3" && s.s.count("key");
  if (plug && key == "preset") { if (plugPreset) plugPreset(s.s.at("key"), s.preset); return; }
  const std::string turned = plug ? key.compare(0, 2, "c:") == 0 ? key.substr(2) : key : "";
  fm::Value F = t.get("fx");
  int slot = -1;
  for (size_t i = 0; i < F.size(); ++i)
    if (F.at(i).get("id").str() == s.id) slot = (int)i;
  int owned = 0;
  if (live && touch && s.pad < 0 && !pads::own(key)) {
    const DeviceDef* d = defOf(s);
    if (const ParamDef* q = d ? d->param(key) : nullptr) {
      const std::string pid = pidOf(s.id, key);
      owned = touch(pid, q->toNorm(s.get(*d, key)), std::find(fHeldKnobs.begin(), fHeldKnobs.end(), pid) != fHeldKnobs.end() ? 1 : 3);
      if (owned == 2) return;  // Touch / Latch: the lane takes it
      if (DevicePanel* p = panelOf(s.id)) if (p->state().v != s.v) p->setState(s);
      t = trackValue();        // (an automation that just went off came back through setTracks)
      F = t.get("fx");
    }
  }
  if (plug && plugParam(turned)) {  // the plug-in keeps it, not the song
    turnPlug(s.s.at("key"), turned, turned == key ? s.v[key] : s.s[turned] == "1" ? 1 : 0);
    return;
  }
  if (live && params && !owned && key != "psel") {
    std::string e = paramsEntry(trackId(), s.inst ? -1 : sceneFxIndex(F, slot, fxOff()), s, key);
    if (!e.empty()) { params("[" + e + "]"); ++paramsSent; }
    else live = false;
  }
  const char* k = s.inst ? "inst" : "fx";
  fm::Value v;
  if (s.pad >= 0) v = pads::withKick(t.get("inst"), s);  // the Kick designer inside a drum pad
  else if (s.inst) v = instValue(t.get("inst"), s);
  else if (slot >= 0) {
    std::vector<fm::Value> xs;
    for (size_t i = 0; i < F.size(); ++i) xs.push_back((int)i == slot ? fxValue(F.at(i), s) : F.at(i));
    v = fm::makeArr(std::move(xs));
  } else return;
  put(k, v, !live && key != "c:an" && key != "eqs" && key != "rc" && key != "noteLen" && key != "gpos");  // the Pro EQ's spectrum, the Remote Controls and a note length let go are no sound: no new scene
}

fm::Value DevicesDock::fxList(const std::string& tid, const std::string& id, const char* key) const {
  if (cur() < 0 || trackId() != tid) return {};
  const DevicePanel* p = panelOf(id);
  if (!p) return {};
  auto it = p->state().nest.find(key);
  return it == p->state().nest.end() ? fm::Value() : it->second;
}

bool DevicesDock::setFxList(const std::string& tid, const std::string& id, const char* key, fm::Value v) {
  DevicePanel* p = cur() < 0 || trackId() != tid ? nullptr : panelOf(id);
  if (!p) return false;
  DeviceState s = p->state();
  s.nest[key] = std::move(v);
  p->setState(s);
  changed(s, key);
  return true;
}

// Sample Delay moves the whole track (and, played earlier, all the others): that is a new plan for the engine, not a knob
// value. While the hand moves only the song's copy follows; the scene goes once it rests (Pending, 0.3 s), as one step.
void DevicesDock::delayChanged(DeviceState s, const std::string& key) {
  fm::Value t = trackValue(), F = t.get("fx");
  std::vector<fm::Value> xs;
  int slot = -1;
  for (size_t i = 0; i < F.size(); ++i) {
    if (F.at(i).get("id").str() == s.id) slot = (int)i;
    xs.push_back(F.at(i));
  }
  if (slot < 0) return;
  xs[(size_t)slot] = fxValue(F.at((size_t)slot), s);
  if (t.get("kind").str() == "return") {
    const double sum = fm::scene::timingMs(fm::objWith(t, fm::key("fx"), fm::makeArr(std::vector<fm::Value>(xs))));
    if (sum < 0) {
      s.v["ms"] = std::max(s.v["ms"], s.v["ms"] - sum);
      xs[(size_t)slot] = fxValue(F.at((size_t)slot), s);
      if (DevicePanel* p = panelOf(s.id)) p->setState(s);
      if (window()) window()->notify("A return can only be played later: its sound comes from the sends.", 2);
    }
  }
  const bool now = key == "on" || key == "preset";
  put("fx", fm::makeArr(std::move(xs)), now);
  if (!now && key == "ms") fPending.scene = true;
}

// the dock's own copy first (so the song coming back unchanged in shape rebuilds nothing), then the song
void DevicesDock::put(const char* key, const fm::Value& v, bool reload) {
  std::vector<fm::Value> xs;
  for (size_t i = 0; i < fTracks.size(); ++i) xs.push_back((int)i == cur() ? fm::objWith(fTracks.at(i), fm::key(key), v) : fTracks.at(i));
  fTracks = fm::makeArr(std::move(xs));
  if (reload && !fAside && shape() != fShape) later();
  if (!reload) {
    // a dial move: the engine already has it; the song gets one step once the hand rests (0.3 s), not one per pixel
    if (fPending.on && (fPending.track != cur() || fPending.key != key)) flush();
    fPending = {true, cur(), key, v, fPending.on && fPending.scene};
    fFlushAt = -1;  // counted from the next frame: after a rest, now() is still the time of the last frame drawn
    wakeAt(now());
    if (fPending.key == "mods") mods(cur(), v, false);
    return;
  }
  flush();
  ++writes;
  if (write) write(cur(), key, v, reload);
}

void DevicesDock::flush() {
  if (fStrip) fStrip->flush();
  if (!fPending.on) return;
  Pending p = fPending;
  fPending.on = false;
  ++writes;
  if (p.key == "mods") { if (mods) mods(p.track, p.v, true); return; }
  if (write) write(p.track, p.key.c_str(), p.v, p.scene);
}

// the track's devices as the dock shows them: a drum pad's Kick designer stands beside its kit
std::vector<DeviceState> DevicesDock::shownDevices(const fm::Value& t) {
  auto list = devicesOfTrack(t);
  if (!list.empty() && list[0].type == "drums" && pads::kickPad(list[0]) >= 0) list.insert(list.begin() + 1, pads::kickOf(list[0]));
  // the devices that change the notes stand before the instrument, where they act (Ilja, 23 Dec 2026); the rest keeps its order
  std::stable_partition(list.begin(), list.end(), [](const DeviceState& s) {
    if (s.inst) return false;
    const DeviceDef* d = Catalog::get().fx(s.type);
    return d && d->midi;
  });
  return list;
}

std::string DevicesDock::shape() const {
  std::string sig;  // of the shown track
  if (fTrack < 0 || (size_t)fTrack >= fTracks.size()) return sig;
  const fm::Value t = fTracks.at((size_t)fTrack);
  const std::string tid(t.get("id").str());
  for (auto& g : groupsNow()) sig += g.id + "=" + g.name + (g.folded ? "-" : "+") + g.ids.front() + "," + g.ids.back() + ";";
  for (auto& s : shownDevices(t)) sig += s.id + "/" + s.type + (s.type == "vst3" && s.s.count("key") ? s.s.at("key") + "@" + std::to_string((uintptr_t)defOf(s)) : "") + (s.pad >= 0 ? std::to_string(s.pad) : "") + (floatOf(tid, s.id) ? "*;" : ";");
  return sig;
}

void DevicesDock::later() {  // rebuild after the click that asked returns (the button asking may be inside the chain)
  fDirty = true;
  wakeAt(now());
}
void DevicesDock::wake(double t) {
  if (fPending.on) {
    if (fFlushAt < 0 || (fPending.key == "inst" && sheetHeld())) fFlushAt = t + 0.3;
    if (t >= fFlushAt - 1e-6) flush();
    else wakeAt(fFlushAt);
  }
  if (fDirty) { fDirty = false; rebuild(); }
}

void DevicesDock::remove(const std::string& id) {
  if (cur() < 0) return;
  fm::Value t = trackValue();
  if (id == "kd") {  // the pad becomes a plain kick again
    DeviceState s = devicesOfTrack(t).at(0);
    pads::select(s, pads::kickPad(s));
    s.s["pad:type"] = "kick";
    pads::typed(s);
    put("inst", instValue(t.get("inst"), s), true);
    return;
  }
  if (id == "inst") return;  // an instrument is swapped from the browser, never left empty
  fm::Value F = t.get("fx");
  std::vector<fm::Value> xs;
  for (size_t i = 0; i < F.size(); ++i)
    if (F.at(i).get("id").str() != id) xs.push_back(F.at(i));
  put("fx", fm::makeArr(std::move(xs)), true);
}

void DevicesDock::addDevice(const DeviceDef& d, const std::string& preset) {
  if (cur() < 0) return;
  fm::Value t = trackValue();
  if (d.inst && onMaster()) { if (window()) window()->notify("The Master takes effects only. Pick a track for " + d.name + "."); return; }
  const fm::Value v = freshDevice(d, preset);
  if (!v.isObj()) return;
  if (d.inst) {
    keepSettings("inst", d.type);
    put("inst", v, true);
    fGave = {trackId() + "/inst", v, preset, false};
    showPreset("inst", preset);
  } else {
    fm::Value F = t.get("fx");
    std::vector<fm::Value> xs;
    for (size_t i = 0; i < F.size(); ++i) xs.push_back(F.at(i));
    // where it goes: the place of the "+" that was pressed; a note effect else after the last note effect (they show before
    // the instrument, in this order); anything else at the end
    auto isNote = [](const fm::Value& f) { const DeviceDef* x = Catalog::get().fx(std::string(f.get("type").str())); return x && x->midi; };
    size_t at = xs.size();
    bool placed = false;
    if (fInsert.on && fInsert.note == d.midi && !fInsert.before.empty())
      for (size_t i = 0; i < xs.size() && !placed; ++i) if (xs[i].get("id").str() == fInsert.before) { at = i; placed = true; }
    if (!placed && d.midi) {
      at = 0;
      for (size_t i = 0; i < xs.size(); ++i) if (isNote(xs[i])) at = i + 1;
    }
    fInsert.used = true;
    xs.insert(xs.begin() + (std::ptrdiff_t)at, v);
    song::fxSettle(xs, at, 1);  // between two devices of a group: it joins them
    fAdded = std::string(v.get("id").str());
    fGave = {trackId() + "/" + fAdded, xs[at], preset, false};
    put("fx", fm::makeArr(std::move(xs)), true);
    showPreset(std::string(v.get("id").str()), preset);
  }
}

// ---- stage 9b: own drawers (Samples, Chord sets) and live levels

void DevicesDock::addDrawer(const std::string& name, std::unique_ptr<ui::View> page, const std::string& tip) {
  if (drawer(name)) return;
  View* box = fDrawerBox->add<View>();
  box->height(270).padding(4, 8);
  box->clips = true;
  box->addChild(std::move(page))->grow(1);
  box->setHidden(true);
  Button* b = fDrawerBtns->add<Button>(name, [this, name] { openDrawer(fDrawerOn == name ? "" : name); });
  b->tip = tip.empty() ? "Open the " + name + " drawer" : tip;
  fDrawers.push_back({name, box, b});
  relayout();
}

void DevicesDock::clearDrawers() {
  fDrawers.clear();
  fDrawerOn.clear();
  fDrawerBox->clearChildren();
  fDrawerBtns->clearChildren();
}

ui::View* DevicesDock::drawer(const std::string& name) const {
  for (auto& d : fDrawers) if (d.name == name) return d.page->children().empty() ? nullptr : d.page->children()[0].get();
  return nullptr;
}

void DevicesDock::openDrawer(const std::string& name) {
  if (!name.empty()) setFolded(false);
  bool any = false;
  for (auto& d : fDrawers) {
    bool on = d.name == name;
    d.page->setHidden(!on);
    d.btn->setOn(on);
    any |= on;
  }
  fDrawerOn = any ? name : "";
  fDrawerBox->setHidden(!any);
  if (any && !fBrowser->hidden() && place() == Place::Drawer) { fAskDone = nullptr; closeBrowser(); }
  relayout();
}

bool DevicesDock::wantsNotes() const {
  if (!shows() || !Heard::motion) return false;
  for (DevicePanel* p : fChain->panels()) if (p->wantsNotes()) return true;
  return false;
}

void DevicesDock::heard(const std::vector<NoteIn>& in, float level, bool stopped, const std::vector<float>* report) {
  if (!shows()) return;
  for (DevicePanel* p : fChain->panels()) if (p->wantsNotes()) p->heard(in, level, stopped, report);
  if (fGridWin && trackId() == fGridOn && !trackId().empty()) fGridWin->view()->heard(in, level, stopped);
  for (int i = 0; i < 2; ++i) if (fMeltWins[i] && trackId() == fPlaceOn[i] && !trackId().empty()) fMeltWins[i]->heard(in, level, stopped);
}

bool DevicesDock::wantsLive() const {
  if (!shows()) return false;
  for (DevicePanel* p : fChain->panels()) if (p->wantsLive()) return true;
  return false;
}

CornerCard* DevicesDock::cornerCard() const { return fCornerCard && window() && window()->hasLayer(fCornerCard) ? fCornerCard : nullptr; }

std::string DevicesDock::levelsOf() const {
  if (shows() && fTrack >= 0 && (size_t)fTrack < fTracks.size()) return std::string(fTracks.at((size_t)fTrack).get("id").str());
  std::string of;
  eachFloat([&](int t, DevicePanel&) { if (of.empty() && t >= 0 && (size_t)t < fTracks.size()) of = fTracks.at((size_t)t).get("id").str(); });
  return of;
}

void DevicesDock::setLevel(const std::string& track, const std::string& id, const LevelNow& l) {
  if (shows() && fTrack >= 0 && (size_t)fTrack < fTracks.size() && fTracks.at((size_t)fTrack).get("id").str() == track)
    for (DevicePanel* p : fChain->panels()) if (p->state().id == id) p->setLevel(l);
  eachFloat([&](int t, DevicePanel& p) { if (p.state().id == id && t >= 0 && (size_t)t < fTracks.size() && fTracks.at((size_t)t).get("id").str() == track) p.setLevel(l); });
  if (CornerCard* c = cornerCard(); c && c->deviceId() == id && fCornerTrack == track) c->setLevel(l);
}

void DevicesDock::setReductions(const std::function<float(const std::string&)>& dB) {
  if (!shows()) return;
  for (DevicePanel* p : fChain->panels()) if (p->wantsReduction()) p->setReduction(dB(p->state().id));
  if (fDowns.empty()) return;
  float all = 0;
  for (const std::string& id : fDowns) all += std::fabs(dB(id));
  fStrip->setReduction(all);
}

void DevicesDock::showDevice(const std::string& id) {
  flush();
  fChain->reveal(id);
}

void DevicesDock::setLive(float l, float r, float average, float alike) {
  if (hidden()) return;
  if (l == fLastL && r == fLastR) return;  // nothing new (stopped, or the same meter frame again)
  fLastL = l;
  fLastR = r;
  ++liveSets;
  fStrip->heard(l, r, average, alike);
  if (!wantsLive()) return;
  for (DevicePanel* p : fChain->panels()) if (p->wantsLive()) p->setLive(l, r);
}

// ---- devices in their own windows (pinned). The song keeps the list (song/song.h viewValue "pins"), not the undo history

DevicesDock::Float* DevicesDock::floatOf(const std::string& tid, const std::string& id) const {
  for (auto& f : fFloats) if (f->fid == id && f->tid == tid) return f.get();
  return nullptr;
}

int DevicesDock::trackIndex(const std::string& tid) const {
  for (size_t i = 0; i < fTracks.size(); ++i) if (fTracks.at(i).get("id").str() == tid) return (int)i;
  return -1;
}

SkRect DevicesDock::plugPicRect(const std::string& id) const {
  const DevicePanel* p = hidden() || !window() ? nullptr : panelOf(id);
  if (!p || !p->picture()) return SkRect::MakeEmpty();
  SkRect r = p->picture()->winRect();
  const SkSize s = window()->size();
  return r.width() > 8 && r.intersect(SkRect::MakeWH(s.width(), s.height())) ? r : SkRect::MakeEmpty();
}

DevicePanel* DevicesDock::panelOf(const std::string& id) const {
  if (Float* f = floatOf(trackId(), id); f && f->win) return f->win->panel();
  return cur() == fTrack ? fChain->panel(id) : nullptr;
}

FloatWindow* DevicesDock::floatWindow(const std::string& tid, const std::string& id) const {
  Float* f = floatOf(tid, id);
  return f ? f->win : nullptr;
}

size_t DevicesDock::floats() const {
  size_t n = 0;
  for (auto& f : fFloats) n += f->win != nullptr;
  return n;
}

void DevicesDock::eachFloat(const std::function<void(int track, DevicePanel& p)>& f) const {
  for (auto& x : fFloats)
    if (x->win) if (int t = trackIndex(x->tid); t >= 0) f(t, *x->win->panel());
}

std::vector<ui::MenuItem> DevicesDock::scoped(std::vector<ui::MenuItem> items) {
  if (cur() == fTrack) return items;
  for (auto& m : items) {
    if (m.run) m.run = [this, tid = trackId(), run = m.run] {
      const int t = trackIndex(tid);
      if (t < 0) return;
      Scope at(this, t);
      run();
    };
    m.kids = scoped(std::move(m.kids));
  }
  return items;
}

// the host of a window's device: the dock's own, with that window's track as the current one while a call runs
DeviceHost* DevicesDock::floatHost(const std::string& tid) {
  auto& h = fHosts[tid];
  if (h) return h.get();
  h = std::make_unique<DeviceHost>(fHost);
  h->changed = within(tid, fHost.changed);
  h->remove = within(tid, fHost.remove);
  h->sidechainMenu = within(tid, fHost.sidechainMenu);
  h->noteTracks = within(tid, fHost.noteTracks);
  h->triggerTrack = within(tid, fHost.triggerTrack);
  h->touch = within(tid, fHost.touch);
  h->trainAsk = within(tid, fHost.trainAsk);
  h->useModel = within(tid, fHost.useModel);
  h->knobMenu = within(tid, fHost.knobMenu);
  h->similar = within(tid, fHost.similar);
  h->look = within(tid, fHost.look);
  h->ownApply = within(tid, fHost.ownApply);
  h->ownSave = within(tid, fHost.ownSave);
  h->deviceMenu = within(tid, fHost.deviceMenu);
  h->drag = within(tid, fHost.drag);
  h->modeItems = within(tid, fHost.modeItems);
  h->panelOf = within(tid, fHost.panelOf);
  h->match = within(tid, fHost.match);
  h->openCorner = within(tid, fHost.openCorner);
  h->cornerSync = within(tid, fHost.cornerSync);
  h->trackId = within(tid, fHost.trackId);
  h->deviceValue = within(tid, fHost.deviceValue);
  h->putDevice = within(tid, fHost.putDevice);
  h->presetStep = within(tid, fHost.presetStep);
  h->remotesView = within(tid, fHost.remotesView);
  h->setRemotesView = within(tid, fHost.setRemotesView);
  h->modsView = within(tid, fHost.modsView);
  h->setModsView = within(tid, fHost.setModsView);
  h->modsTrack = within(tid, fHost.modsTrack);
  h->setMods = within(tid, fHost.setMods);
  h->mapMod = within(tid, fHost.mapMod);
  h->modTouch = within(tid, fHost.modTouch);
  h->modNotes = within(tid, fHost.modNotes);
  h->modPull = within(tid, fHost.modPull);
  h->modMenu = within(tid, fHost.modMenu);
  h->difference = within(tid, fHost.difference);
  h->differs = within(tid, fHost.differs);
  h->addMacros = [this, tid] { if (trackIndex(tid) == fTrack) fHost.addMacros(); };
  h->unfloat = within(tid, fHost.unfloat);
  h->openDuck = within(tid, fHost.openDuck);
  h->trackLook = within(tid, fHost.trackLook);
  h->raiseFloat = within(tid, fHost.raiseFloat);
  h->floating = [](const std::string&) { return true; };
  h->shownView = nullptr;  // folding is the row's; a window keeps its own until the app closes
  h->setShownView = nullptr;
  h->foldDevice = nullptr;
  // these open in the dock, so the dock shows the track first
  auto show = [this, tid] {
    const int t = trackIndex(tid);
    if (t >= 0 && selectTrack) selectTrack(t);
    return t >= 0 && t == fTrack;
  };
  h->modulators = [this, show](const std::string& id) { if (show()) fHost.modulators(id); };
  h->browse = [this, show](bool inst) { if (show()) fHost.browse(inst); };
  h->change = [this, show](const std::string& id) { if (show()) fHost.change(id); };
  return h.get();
}

// the Pro EQ's large graph: 900 by 380 where the app window has the room, smaller in a small one
void DevicesDock::fitBigEq() {
  const SkSize V = window() ? window()->size() : SkSize{1440, 900};
  DevicePanel::bigEq = {std::clamp(V.width() - 140, 520.f, 900.f), std::clamp(V.height() - 70 - 290, 200.f, 380.f)};
}

void DevicesDock::open(Float& f, const DeviceState& s, const DeviceDef& d) {
  f.type = s.type;
  if (s.type == "eq") fitBigEq();
  auto w = std::make_unique<FloatWindow>(d, s, floatHost(f.tid), "dev:" + f.tid + "/" + f.fid);
  f.win = w.get();
  window()->openLayer(std::move(w), {f.x, f.y}, false, false);
}

void DevicesDock::close(Float& f) {
  if (f.win && window() && window()->hasLayer(f.win)) window()->closeLayer(f.win);
  f.win = nullptr;
}

void DevicesDock::floatDevice(const std::string& id) {
  if (!window() || fTrack < 0) return;
  Scope here(this, -1);
  if (floating(id)) { raise(trackId(), id); return; }
  DevicePanel* p = fChain->panel(id);
  if (!p) return;
  // above the device, over the arrangement; down and right while it would cover more than a quarter of another one
  const SkRect r = p->winRect();
  const SkSize V = window()->size();
  float W = r.width() + 10, H = r.height() + 37;
  if (p->def().type == "eq") { fitBigEq(); W = DevicePanel::bigEqWindow().width(); H = DevicePanel::bigEqWindow().height(); }
  const float top = winRect().top(), bottom = top - H > 70 ? top : V.height();
  float x = std::clamp(r.left(), 0.f, std::max(0.f, V.width() - W)), y = std::max(70.f, std::min(r.top() - H - 70, bottom - H));
  auto covers = [&](float px, float py) {
    float most = 0;
    for (auto& f : fFloats) {
      if (!f->win) continue;
      SkRect q = f->win->winRect(), o = SkRect::MakeXYWH(px, py, W, H);
      const float area = std::max(1.f, std::min(W * H, q.width() * q.height()));
      if (o.intersect(q)) most = std::max(most, o.width() * o.height() / area);
    }
    return most;
  };
  float bx = x, by = y, best = covers(x, y);
  for (int i = 0; i < 30 && best > 0.25f; ++i) {
    y += 56;
    if (y + H > bottom) { y = 70; x += 90; if (x + W > V.width()) x = 0; }
    if (float c = covers(x, y); c < best) { best = c; bx = x; by = y; }
  }
  auto f = std::make_unique<Float>();
  f->tid = trackId();
  f->fid = id;
  f->x = std::round(bx);
  f->y = std::round(by);
  open(*f, p->state(), p->def());
  f->win->flash();
  fFloats.push_back(std::move(f));
  syncFloats();
  pinsChanged();
  later();
}

void DevicesDock::unfloat(const std::string& tid, const std::string& id) {
  for (size_t i = 0; i < fFloats.size(); ++i) {
    Float& f = *fFloats[i];
    if (f.tid != tid || f.fid != id) continue;
    if (f.win) fBack.push_back(f.win->panel()->state());
    close(f);
    fFloats.erase(fFloats.begin() + (long)i);
    pinsChanged();
    later();
    return;
  }
}

void DevicesDock::raise(const std::string& tid, const std::string& id) {
  Float* f = floatOf(tid, id);
  if (!f || !f->win || !window()) return;
  window()->raise(f->win);
  f->win->flash();
}

void DevicesDock::pinsChanged() {
  std::vector<fm::Value> xs;
  for (auto& f : fFloats) {
    fm::ObjBuilder b;
    b.set(fm::key("tid"), fm::Value::str(f->tid));
    b.set(fm::key("fid"), fm::Value::str(f->fid));
    b.set(fm::key("x"), fm::Value::num(f->x));
    b.set(fm::key("y"), fm::Value::num(f->y));
    xs.push_back(b.build());
  }
  fPins = fm::makeArr(std::move(xs));
  if (savePins) savePins(fPins);
}

void DevicesDock::setPins(const fm::Value& pins) {
  if (pins.sameNode(fPins) || (!pins.size() && !fPins.size())) { fPins = pins; return; }
  fPins = pins;
  for (auto& f : fFloats) close(*f);
  fFloats.clear();
  for (size_t i = 0; i < pins.size(); ++i) {
    auto f = std::make_unique<Float>();
    f->tid = std::string(pins.at(i).get("tid").str());
    f->fid = std::string(pins.at(i).get("fid").str());
    if (f->tid.empty() || f->fid.empty() || floatOf(f->tid, f->fid)) continue;
    const fm::Value x = pins.at(i).get("x"), y = pins.at(i).get("y");
    f->x = x.isNum() ? (float)x.num() : 180;
    f->y = y.isNum() ? (float)y.num() : 140;
    fFloats.push_back(std::move(f));
  }
}

bool DevicesDock::placed() {
  if (!window()) return false;
  bool any = false;
  for (auto& f : fFloats) {
    auto it = f->win ? window()->places.find(f->win->winId) : window()->places.end();
    if (it == window()->places.end()) continue;
    f->x = std::round(it->second.x());
    f->y = std::round(it->second.y());
    window()->places.erase(it);
    any = true;
  }
  if (any) pinsChanged();
  return any;
}

// the windows against the song: values, names, a removed device's window closes and comes back when that is undone
void DevicesDock::syncFloats() {
  if (!window()) return;
  bool moved = false;
  for (auto& fp : fFloats) {
    Float& f = *fp;
    const int t = trackIndex(f.tid);
    if (t < 0) { close(f); continue; }
    const fm::Value T = fTracks.at((size_t)t), F = T.get("fx");
    if (f.fid != "inst") {
      int at = -1;
      for (size_t i = 0; i < F.size(); ++i) if (F.at(i).get("id").str() == f.fid) at = (int)i;
      if (at < 0 && f.at >= 0 && (int)F.size() == f.count && f.at < f.count) {  // another effect took its place: the window follows
        const std::string id(F.at((size_t)f.at).get("id").str());
        if (!floatOf(f.tid, id)) { close(f); f.fid = id; at = f.at; moved = true; }
      }
      if (at >= 0) { f.at = at; f.count = (int)F.size(); }
    }
    const DeviceState* st = nullptr;
    auto list = devicesOfTrack(T);
    for (auto& s : list) if (s.id == f.fid) st = &s;
    const DeviceDef* d = st ? defOf(*st) : nullptr;
    if (!d) {
      if (st && st->type == "vst3" && st->s.count("key") && plugWanted && !plugFace(st->s.at("key"))) plugWanted(st->s.at("key"));  // it opens once the plug-in is read
      close(f);
      continue;
    }
    if (f.win && &f.win->panel()->def() != d) close(f);
    if (f.win && f.type != st->type) close(f);
    if (!f.win) open(f, *st, *d);
    else if (f.win->panel()->state().v != st->v || f.win->panel()->state().s != st->s || f.win->panel()->state().on != st->on || !(f.win->panel()->state().rc == st->rc) || f.win->panel()->state().nl != st->nl) f.win->panel()->setState(*st);
    const fm::Value col = T.get("color");
    f.win->setTrack(std::string(T.get("name").str()), song::parseColor(col.isStr() ? col.str() : "", 0xff888888));
  }
  if (moved) pinsChanged();
}

// ---- the Ducker's sidechain window

std::pair<std::string, SkColor> DevicesDock::trackLook(const std::string& tid) const {
  const int t = trackIndex(tid);
  if (t < 0) return {tid.empty() ? "" : "missing track", 0xff888888};
  const fm::Value col = fTracks.at((size_t)t).get("color");
  return {trackName(fTracks, tid), song::parseColor(col.isStr() ? col.str() : "", 0xff888888)};
}

DuckWindow* DevicesDock::duckWindow(const std::string& id) const {
  for (auto& d : fDucks) if (d.fid == id) return d.win;
  return nullptr;
}

void DevicesDock::closeDuck(const std::string& id) {
  for (size_t i = 0; i < fDucks.size(); ++i) {
    if (fDucks[i].fid != id) continue;
    DuckWindow* w = fDucks[i].win;
    fDucks.erase(fDucks.begin() + (long)i);
    if (w && window() && window()->hasLayer(w)) window()->closeLayer(w);
    return;
  }
}

void DevicesDock::openDuck(const std::string& tid, const std::string& id) {
  if (!window()) return;
  for (auto& d : fDucks) if (d.fid == id && d.win) { window()->raise(d.win); return; }
  fDucks.push_back({tid, id, nullptr});
  syncDucks();
}

// the windows against the song. A Ducker that is gone closes its window; it comes back when that is undone
void DevicesDock::syncDucks() {
  if (!window()) return;
  for (size_t i = 0; i < fDucks.size(); ++i) {
    Duck& k = fDucks[i];
    std::optional<DeviceState> st;
    for (size_t t = 0; t < fTracks.size() && !st; ++t)  // (it may have moved to another track: swapped, or that undone)
      for (auto& s : devicesOfTrack(fTracks.at(t)))
        if (s.id == k.fid && s.type == "duck") {
          st = s;
          const std::string tid(fTracks.at(t).get("id").str());
          if (tid != k.tid && k.win) { window()->closeLayer(k.win); k.win = nullptr; }
          k.tid = tid;
          break;
        }
    if (!st) {
      if (k.win) window()->closeLayer(k.win);
      k.win = nullptr;
      continue;
    }
    auto look = [this](const std::string& tid) { auto [n, c] = trackLook(tid); return TrackLook{n, c}; };
    if (!k.win) {
      const DeviceDef* d = Catalog::get().find("duck", false);
      if (!d) return;
      auto w = std::make_unique<DuckWindow>(*d, *st, floatHost(k.tid));
      DuckWindow* W = w.get();
      const std::string id = k.fid;
      W->winId = "Sidechain";
      W->onClose = [this, id] { closeDuck(id); };
      W->onSwap = [this, id] { swapDuck(id); };
      W->onShow = [this, id] {
        for (auto& d : fDucks) if (d.fid == id && selectTrack) { selectTrack(trackIndex(d.tid)); return; }
      };
      W->onPick = [this, id](SkPoint at) {
        std::string tid;
        for (auto& d : fDucks) if (d.fid == id) tid = d.tid;
        DuckWindow* w = duckWindow(id);
        if (!w) return;
        auto items = trackPickItems(fTracks, tid, w->state().keySrc, [this, tid, id](std::string src) {
          DuckWindow* w = duckWindow(id);
          if (!w) return;
          DeviceState s = w->state();
          s.keySrc = std::move(src);
          floatHost(tid)->changed(s, "sidechain");
        }, true);
        openMenu(*window(), std::move(items), at);
      };
      k.win = W;
      const SkSize V = window()->size();
      const float n = 26.f * (float)i;
      SkPoint at{std::max(8.f, V.width() * 0.5f - 186 + n), std::max(60.f, V.height() * 0.5f - 280 + n)};
      if (auto it = window()->places.find(W->winId); it != window()->places.end()) at = {it->second.x() + n, it->second.y() + n};
      window()->openLayer(std::move(w), at, false, false);
    } else {
      k.win->setState(*st);
    }
    k.win->setTracks(st->keySrc.empty() ? TrackLook{} : look(st->keySrc), look(k.tid));
  }
}

void DevicesDock::swapDuck(const std::string& id) {
  flush();
  std::string tid, src;
  for (auto& d : fDucks) if (d.fid == id && d.win) { tid = d.tid; src = d.win->state().keySrc; }
  const int b = trackIndex(tid), a = trackIndex(src);
  if (a < 0 || b < 0 || a == b || !writeEffects) return;
  if (isMaster(fTracks.at((size_t)b))) { window()->notify("Not possible: every track plays into the Master."); return; }
  // without this Ducker: does the trigger's sound go into this track (a group, a send)? Then it cannot listen to it
  std::vector<fm::Value> xs, to;
  fm::Value moved;
  const fm::Value F = fTracks.at((size_t)b).get("fx"), G = fTracks.at((size_t)a).get("fx");
  for (size_t i = 0; i < F.size(); ++i) F.at(i).get("id").str() == id ? (void)(moved = F.at(i)) : xs.push_back(F.at(i));
  if (!moved.isObj()) return;
  std::vector<fm::Value> T;
  for (size_t i = 0; i < fTracks.size(); ++i) T.push_back((int)i == b ? fm::objWith(fTracks.at(i), fm::key("fx"), fm::makeArr(std::vector<fm::Value>(xs))) : fTracks.at(i));
  if (feeds(fm::makeArr(std::move(T)), src, tid)) {
    window()->notify("Not possible: " + trackName(fTracks, src) + " plays into " + trackName(fTracks, tid) + ".");
    return;
  }
  for (size_t i = 0; i < G.size(); ++i) to.push_back(G.at(i));
  to.push_back(withSidechain(moved, tid));
  const std::string says = trackName(fTracks, src) + " now ducks when " + trackName(fTracks, tid) + " plays.";
  writeEffects({{b, fm::makeArr(std::move(xs))}, {a, fm::makeArr(std::move(to))}}, "Swap the sidechain");
  window()->notify(says);
}

void DevicesDock::eachTelling(const std::function<void(const std::string&, const TakeReport&)>& f) {
  auto panel = [&](DevicePanel& p) {
    if (!p.state().on || !p.visualShown()) return;
    if (p.def().type == "duck") f(p.state().id, [&p](int n, const std::vector<float>& v) { if (v.size() > 1) p.picture()->setDuck(n, v[0], v[1]); });
    else if (p.picture()->inst() && p.picture()->inst()->told) f(p.state().id, [&p](int, const std::vector<float>& v) { p.picture()->told(v); });
  };
  if (!hidden()) for (DevicePanel* p : fChain->panels()) panel(*p);
  eachFloat([&](int, DevicePanel& p) { panel(p); });
  for (auto& d : fDucks) if (d.win && d.win->state().on) f(d.fid, [w = d.win](int n, const std::vector<float>& v) { if (v.size() > 1) w->put(n, v[0], v[1]); });
}

}  // namespace fn::dev
