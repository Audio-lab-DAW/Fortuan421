// Fortuan Native (task NUI stage 9): the devices dock (dock.h).
#include "devices/dock.h"
#include "devices/drum_pads.h"

#include "devices/track_pick.h"

#include <chrono>

#include "devices/mods.h"
#include "devices/song_link.h"
#include "scene.h"
#include "song/knobs.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"

namespace fn::dev {
using namespace fn::ui;

namespace {
std::string newId(const char* p) {
  static unsigned n = 0;
  auto t = std::chrono::steady_clock::now().time_since_epoch().count();
  return std::string(p) + std::to_string((unsigned long long)(t / 1000) % 100000000ULL) + "_" + std::to_string(++n);
}
}  // namespace

DevicesDock::DevicesDock() {
  clips = true;
  lightRoom = true;
  fHost.changed = [this](const DeviceState& s, const std::string& k) { changed(s, k); };
  fHost.remove = [this](const std::string& id) { remove(id); };
  fHost.openPlugin = [this](const DeviceState& s) { if (openPlugin) openPlugin(s); };
  fHost.sidechainName = [this](const DeviceState& s) {
    std::string n = trackName(fTracks, s.keySrc);
    return n.empty() ? std::string("missing track") : n;
  };
  fHost.sidechainMenu = [this](const DeviceState& s, std::function<void(std::string)> pick) {
    return trackPickItems(fTracks, trackId(), s.keySrc, std::move(pick), true);
  };
  fHost.modulators = [this](const std::string& id) {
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
    const DeviceDef* d = Catalog::get().find(s.type, s.inst);
    const ParamDef* q = d ? d->param(k) : nullptr;
    if (!touch || !q) return;
    DevicePanel* p = fChain->panel(s.id);
    ui::Dial* dl = p ? p->dial(k) : nullptr;
    touch(pid, dl ? dl->value() : q->toNorm(s.get(*d, k)), phase);
  };
  fHost.hear = [this](int pitch, bool on) { if (hear && fTrack >= 0) hear(trackId(), pitch, on); };
  fHost.zones = [this] { if (zones && fTrack >= 0) zones(trackId()); };
  fHost.tablesEditor = [this] { if (tablesEditor && fTrack >= 0) tablesEditor(trackId()); };
  fHost.tables = [this] { return tables ? tables() : std::vector<std::pair<std::string, std::string>>(); };
  fHost.gridEditor = [this] { gridEditor(); };
  fHost.gridOpen = [this] { return fGridWin && fTrack >= 0 && trackId() == fGridOn; };
  fHost.gridFrame = [this](SkRect& r) {
    if (!fGridWin || trackId() != fGridOn) return false;
    r = fGridWin->shown();
    return !r.isEmpty();
  };
  fHost.gridLook = [this] { return &fGridLooks[trackId()]; };
  fHost.samples = [this] { return samples ? samples() : std::vector<std::pair<std::string, std::string>>(); };
  fHost.loadSample = [this](std::function<void(const std::string&)> done) {
    // the file dialog can outlive the panel: the sample goes to the track that was open, if it still has its Sampler
    const std::string t = trackId();
    if (loadSample) loadSample([this, t, done = std::move(done)](const std::string& id) { if (trackId() == t) done(id); });
  };
  fHost.knobMenu = [this](const DeviceState& s, const std::string& k, SkPoint at) { knobMenu(s, k, at); };
  fHost.look = [this](const std::string& id, const std::string& k) { return look ? look(pidOf(id, k)) : ui::DialLook(); };
  fHost.ownNames = [this](const DeviceState& s) { return fOwn.names(s.type, s.inst); };
  fHost.ownApply = [this](const std::string& id, const std::string& n) { ownApply(id, n); };
  fHost.ownSave = [this](const DeviceState& s, const std::string& n) { ownSave(s, n); };
  fHost.ownRename = [this](const DeviceState& s, const std::string& a, const std::string& b) {
    if (fOwn.rename(s.type, s.inst, a, b) && saveOwn) saveOwn(fOwn.toText());
  };
  fHost.ownRemove = [this](const DeviceState& s, const std::string& n) {
    if (fOwn.remove(s.type, s.inst, n) && saveOwn) saveOwn(fOwn.toText());
  };
  fHost.deviceMenu = [this](const std::string& id, SkPoint at) {
    auto items = effectMenu(id);
    if (window() && !items.empty()) openMenu(*window(), std::move(items), at);
  };
  fHost.panelOf = [this](const std::string& id) { return fChain->panel(id); };
  fHost.askName = [this](const std::string& title, const std::string& first, std::function<void(const std::string&)> done) {
    if (askName) askName(title, first, std::move(done));
  };
  fHost.browse = [this](bool inst) { browserOpen() && fBrowser->instMode() == inst ? closeBrowser() : openBrowser(inst); };

  // task WLP: the web dock: no button bar, only the "Devices" drop-down at the top right (browsers, drawers, tracks)
  View* bar = add<View>();
  fBar = bar;
  bar->row().alignItems(1).justify(2).gap(6).padding(2, 12).height(26);
  fInfo = bar->add<Label>("", 1, Label::Lab);
  fInfo->grow(1);
  fDrawerBtns = bar->add<View>();  // stage 9b: the own drawers' buttons live in the Devices menu (kept for their state)
  fDrawerBtns->row().alignItems(1).gap(6);
  fDrawerBtns->setHidden(true);
  fTrackBtn = bar->add<Button>("Devices  \xE2\x96\xBE", [this] { devicesMenu(); });
  fTrackBtn->tip = "Instruments, effects, Samples, Chord sets and which track shows here";
  fTrackBtn->height(22);

  fBrowser = add<BrowserDrawer>();
  fBrowser->height(270);
  fBrowser->setHidden(true);
  fBrowser->onAdd = [this](const DeviceDef& d) {
    if (fChosen) {  // "+ Instrument": now the track is made, with this instrument
      auto made = std::move(fChosen);
      closeBrowser();
      made(d);
      return;
    }
    addDevice(d);
  };
  fBrowser->onClose = [this] { closeBrowser(); };
  fBrowser->onHeight = [this](float h) { browserHeight(h); };
  fBrowser->onRoom = [this] { return browserRoom(!fChosen); };

  fDrawerBox = add<View>();  // stage 9b: the own drawers' pages, where the browser sits
  fDrawerBox->setHidden(true);

  fMods = add<ModulatorsView>();
  fMods->height(150);
  fMods->setHidden(true);
  fMods->write = [this](const fm::Value& m) { put("mods", m, !mods); looks(); };
  fMods->tracks = [this] { return fTracks; };
  fMods->onClose = [this] { closeModulators(); };

  // the track strip, an arrow, then the chain, in one framed row
  fMain = add<View>();
  fMain->row().alignItems(0).padding(6, 8).gap(0);
  fStrip = fMain->add<TrackStrip>();
  fStrip->onPick = [this] { pickTrack(); };
  fStrip->onNum = [this](const char* k, double v, bool commit) { if (fTrack >= 0 && trackNum) trackNum(fTrack, k, v, commit); };
  fStrip->onKey = [this](const char* k, fm::Value v) { if (fTrack >= 0 && trackKey) trackKey(fTrack, k, std::move(v)); };
  fStrip->onToggle = [this](const char* k) { if (fTrack >= 0 && toggleTrack) toggleTrack(fTrack, k); };
  fStrip->onRecord = [this] { if (record) record(); };
  fStrip->onFxOn = [this] { fxOnOff(); };
  fStrip->onAB = [this](char act) { if (fTrack >= 0 && trackAB) trackAB(fTrack, act); };
  fMain->add<ChainArrow>()->width(18).height(214);
  fChain = fMain->add<DeviceChain>(&fHost);
  fChain->height(226).grow(1).shrink(1);
}

void DevicesDock::paint(SkCanvas* c, const Ctx& x) {
  // task WLP: the web dock's frame around the strip and the devices
  if (!fMain) return;
  SkRect r = fMain->frame().makeInset(2, 1);
  SkRRect rr = SkRRect::MakeRectXY(r, 12, 12);
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(0xff111217);
  c->drawRRect(rr, p);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(1);
  p.setColor(withAlpha(SK_ColorWHITE, 0.09f));
  c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), 12, 12), p);
}

void DevicesDock::devicesMenu() {
  if (!window()) return;
  std::vector<ui::MenuItem> items;
  ui::MenuItem inst{"Instruments", [this] { fHost.browse(true); }};
  inst.check = true;
  inst.checked = browserOpen() && fBrowser->instMode();
  items.push_back(inst);
  ui::MenuItem fx{"Effects", [this] { fHost.browse(false); }};
  fx.check = true;
  fx.checked = browserOpen() && !fBrowser->instMode();
  items.push_back(fx);
  for (auto& d : fDrawers) {
    ui::MenuItem m{d.name, [this, n = d.name] { openDrawer(fDrawerOn == n ? "" : n); }};
    m.check = true;
    m.checked = fDrawerOn == d.name;
    items.push_back(m);
  }
  ui::MenuItem tr{"Show the devices of"};
  for (size_t i = 0; i < fTracks.size(); ++i) {
    std::string n(fTracks.at(i).get("name").str());
    ui::MenuItem m{n.empty() ? "Track " + std::to_string(i + 1) : n, [this, i] { setTrack((int)i); }};
    m.check = true;
    m.checked = (int)i == fTrack;
    tr.kids.push_back(m);
  }
  if (!tr.kids.empty()) items.push_back(tr);
  SkRect r = fTrackBtn->winRect();
  openMenu(*window(), items, {r.left(), r.bottom() + 2});
}

// FX on / off: the track's effects are skipped, each device keeps its own switch (t.fxByp); one step, a new scene
void DevicesDock::fxOnOff() {
  if (fTrack < 0 || !trackKey) return;
  flush();
  trackKey(fTrack, "fxByp", fm::Value::boolean(!fxOff()));
}

bool DevicesDock::fxOff() const { return fTrack >= 0 && fm::scene::truthy(trackValue().get("fxByp")); }

void DevicesDock::editFx(const std::function<void(std::vector<fm::Value>&)>& f) {
  if (fTrack < 0) return;
  flush();
  fm::Value F = trackValue().get("fx");
  std::vector<fm::Value> xs;
  for (size_t i = 0; i < F.size(); ++i) xs.push_back(F.at(i));
  f(xs);
  put("fx", fm::makeArr(std::move(xs)), true);
}

bool DevicesDock::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind != PointerEvent::Down || e.button != 1 || fTrack < 0 || !window() || !fMain->frame().contains(p.x(), p.y())) return false;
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
  ui::MenuItem copy{"Copy device", [this, id] {
    flush();
    const fm::Value v = deviceValue(id);
    if (!v.isObj()) return;
    deviceClip() = v;
    if (window()) window()->notify(fxTitle(v) + " copied. Right-click another track's devices or Mixer slots to paste.");
  }};
  copy.sub = "With all its settings";
  items.push_back(std::move(copy));
  ui::MenuItem paste{"Paste after this", [this, at] {
    editFx([&](std::vector<fm::Value>& xs) { if (int i = at(xs); i >= 0) xs.insert(xs.begin() + i + 1, cloneFx(deviceClip())); });
  }};
  paste.disabled = !deviceClip().isObj();
  items.push_back(std::move(paste));
  items.push_back({"Duplicate", [this, at] {
    editFx([&](std::vector<fm::Value>& xs) { if (int i = at(xs); i >= 0) { fm::Value c = cloneFx(xs[(size_t)i]); xs.insert(xs.begin() + i + 1, c); } });
  }});
  items.push_back({"-"});
  ui::MenuItem del{"Delete", [this, id] { flush(); remove(id); }};
  del.danger = true;
  items.push_back(std::move(del));
  return items;
}

std::vector<ui::MenuItem> DevicesDock::areaMenu() {
  std::vector<ui::MenuItem> items;
  ui::MenuItem head{"Devices \xC2\xB7 " + std::string(trackValue().get("name").str())};
  head.head = true;
  items.push_back(std::move(head));
  items.push_back({"Add effect\xE2\x80\xA6", [this] { openBrowser(false); }});
  ui::MenuItem paste{"Paste device", [this] {
    editFx([](std::vector<fm::Value>& xs) { xs.push_back(cloneFx(deviceClip())); });
  }};
  paste.disabled = !deviceClip().isObj();
  paste.sub = paste.disabled ? "Copy a device first" : fxTitle(deviceClip());
  items.push_back(std::move(paste));
  return items;
}

// ---- the user's own presets (own_presets.h)
void DevicesDock::setOwnPresets(const std::string& json) { fOwn.fromText(json); }

fm::Value DevicesDock::deviceValue(const std::string& id) const {
  if (fTrack < 0) return fm::Value();
  if (id == "inst") return trackValue().get("inst");
  fm::Value F = trackValue().get("fx");
  for (size_t i = 0; i < F.size(); ++i) if (F.at(i).get("id").str() == id) return F.at(i);
  return fm::Value();
}

void DevicesDock::ownSave(const DeviceState& s, const std::string& name) {
  if (!fOwn.save(s.type, s.inst, name, deviceValue(s.id))) return;
  if (saveOwn) saveOwn(fOwn.toText());
}

void DevicesDock::ownApply(const std::string& id, const std::string& name) {
  DevicePanel* p = fChain->panel(id);
  if (!p) return;
  const bool inst = p->state().inst;
  flush();
  const fm::Value v = fOwn.apply(p->state().type, inst, name, deviceValue(id));
  if (!v.isObj()) return;
  if (inst) put("inst", v, true);
  else {
    fm::Value F = trackValue().get("fx");
    std::vector<fm::Value> xs;
    for (size_t i = 0; i < F.size(); ++i) xs.push_back(F.at(i).get("id").str() == id ? v : F.at(i));
    put("fx", fm::makeArr(std::move(xs)), true);
  }
  for (auto& s : devicesOfTrack(trackValue()))
    if (s.id == id) { s.preset = kOwnPreset + name; p->setState(s); }
}

std::string DevicesDock::trackId() const {
  if (fTrack < 0 || (size_t)fTrack >= fTracks.size()) return "";
  return std::string(trackValue().get("id").str());
}

void DevicesDock::setTracks(const fm::Value& tracks) {
  fTracks = tracks;
  if (fPending.on && fPending.key != "mods" && (size_t)fPending.track < fTracks.size()) {  // a dial move the song gets in a moment stays
    std::vector<fm::Value> xs;
    for (size_t i = 0; i < fTracks.size(); ++i) xs.push_back((int)i == fPending.track ? fm::objWith(fTracks.at(i), fm::key(fPending.key), fPending.v) : fTracks.at(i));
    fTracks = fm::makeArr(std::move(xs));
  }
  if (fGridWin) fGridWin->refresh();
  if (fTrack >= (int)fTracks.size()) fTrack = (int)fTracks.size() - 1;
  if (fTrack < 0 && fTracks.size()) {
    // the first track that has an instrument or effects, else the first
    fTrack = 0;
    for (size_t i = 0; i < fTracks.size(); ++i)
      if (fTracks.at(i).get("inst").isObj() || fTracks.at(i).get("fx").size()) { fTrack = (int)i; break; }
  }
  if (shape() != fShape) { later(); return; }
  if (fTrack >= 0) fStrip->setTrack(trackValue(), fTrack);
  // same devices: values changed elsewhere (undo, another screen) go into the panels in place
  auto list = shownDevices(trackValue());
  for (auto& s : list)
    if (DevicePanel* p = fChain->panel(s.id))
      if (!p->state().same(s)) p->setState(s);
  if (!fMods->hidden() && fTrack >= 0 && !trackValue().get("mods").sameNode(fMods->mods())) {  // changed elsewhere (undo)
    DevicePanel* p = fChain->panel(fModsFor);
    fMods->set(trackValue().get("mods"), trackId(), p ? &p->def() : nullptr, fModsFor);
  }
  looks();
}

void DevicesDock::tablesChanged() {
  DevicePanel* p = fTrack >= 0 ? fChain->panel("inst") : nullptr;
  if (p && (p->def().type == "wtab" || p->def().type == "venom")) p->setState(DeviceState(p->state()));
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

void DevicesDock::looks() {
  if (!look) return;
  for (DevicePanel* p : fChain->panels()) p->updateLooks(false);
}

void DevicesDock::updateLooks(double beat) {
  if (hidden() || !look || beat == fLookBeat || (now() - fLookT < 1 / 30.0 && now() >= fLookT)) return;
  fLookBeat = beat;
  fLookT = now();
  for (DevicePanel* p : fChain->panels()) p->updateLooks(true);
}

void DevicesDock::knobMenu(const DeviceState& s, const std::string& key, SkPoint at) {
  if (!window() || fTrack < 0 || s.pad >= 0 || pads::own(key)) return;
  const std::string pid = pidOf(s.id, key);
  std::vector<ui::MenuItem> items;
  const ui::DialLook L = look ? look(pid) : ui::DialLook();
  if (showLane) items.push_back({"Show automation", [this, pid] { showLane(pid); }});
  if (L.lane && laneOff) items.push_back({L.on ? "Automation off" : "Automation on", [this, pid, off = L.on] { laneOff(pid, off); }});
  // every modulator of the track with a tick when it moves this knob, then a new one
  ui::MenuItem mod{"Modulate with"};
  auto open = [this, id = s.id] { if (fMods->hidden() || fModsFor != id) openModulators(id); };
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
  items.push_back({"Back to the default", [this, id = s.id, key] {
    DevicePanel* p = fChain->panel(id);
    const ParamDef* q = p ? p->def().param(key) : nullptr;
    if (q) p->setValue(key, q->def);
  }});
  openMenu(*window(), items, at);
}

void DevicesDock::knobSpots(std::vector<KnobSpot>& out) const {
  if (fTrack < 0 || (size_t)fTrack >= fTracks.size()) return;
  auto add = [&](const std::string& pid, const View* v, SkRect r) {
    const SkRect a = v->winRect(), b = winRect();
    out.push_back({pid, r.makeOffset(a.left() - b.left(), a.top() - b.top())});
  };
  const std::string t = "t:" + trackId() + ":";
  add(t + "vol", fStrip, fStrip->rect(TrackStrip::Fader));
  add(t + "pan", fStrip, fStrip->rect(TrackStrip::Pan));
  for (DevicePanel* p : fChain->panels()) {
    p->eachDial([&](const std::string& key, const ui::Dial* d) { add(pidOf(p->state().id, key), d, d->bounds()); });
  }
}

void DevicesDock::setTrack(int i) {
  if (i < 0 || (size_t)i >= fTracks.size()) return;
  flush();
  if (i != fTrack && !fMods->hidden()) closeModulators();
  fTrack = i;
  rebuild();
}

void DevicesDock::rebuild() {
  if (fGridWin) fGridWin->refresh();
  if (fTrack < 0 || (size_t)fTrack >= fTracks.size()) {
    fStrip->setTrack(fm::Value(), -1);
    fShape.clear();
    fChain->setDevices({});
    return;
  }
  fShape = shape();
  fm::Value t = trackValue();
  fStrip->setTrack(t, fTrack);
  auto list = shownDevices(t);
  fInfo->setText(list.empty() ? "No devices on this track" : "");
  for (auto& s : list)  // a device added or removed beside it: this one still shows its preset's name
    if (DevicePanel* p = fChain->panel(s.id))
      if (p->state().type == s.type && p->state().v == s.v && p->state().s == s.s) s.preset = p->state().preset;
  fChain->setDevices(list);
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

void DevicesDock::openBrowser(bool inst) {
  if (!fDrawerOn.empty()) openDrawer("");
  fAskDone = nullptr;
  if (fChosen) closeBrowser();  // another way into the browser: the waiting "+ Instrument" is dropped
  fBrowser->setHidden(false);
  fBrowser->clearSearch();
  fBrowser->setMode(inst);
  relayout();
}
void DevicesDock::openModulators(const std::string& deviceId) {
  if (fTrack < 0) return;
  fModsFor = deviceId;
  const DeviceDef* def = nullptr;
  if (DevicePanel* p = fChain->panel(deviceId)) def = &p->def();
  fMods->set(trackValue().get("mods"), trackId(), def, deviceId);
  fMods->setHidden(false);
  relayout();
}
void DevicesDock::closeModulators() {
  fMods->setHidden(true);
  fModsFor.clear();
  relayout();
}

void DevicesDock::closeBrowser() {
  fChosen = nullptr;
  fBrowser->setHidden(true);
  fBrowser->setAsk(false);
  fMain->setHidden(false);
  relayout();
  auto done = std::move(fAskDone);
  fAskDone = nullptr;
  if (done) done();
}

// "+ Instrument": the browser asks which one first; `made` runs with the choice, closing the browser drops it
void DevicesDock::chooseInstrument(std::function<void(const DeviceDef&)> made, std::function<void()> done) {
  openBrowser(true);
  fChosen = std::move(made);
  fAskDone = std::move(done);
  fBrowser->setAsk(true);
  fMain->setHidden(true);  // the shown devices belong to another track
  fBrowser->focus();
}

// what is left for the browser between the arrangement's ruler and the bars under the dock
float DevicesDock::browserRoom(bool withDevices) const {
  if (!parent() || !window()) return 560;
  float h = window()->size().height() - 26 - 62 - (withDevices ? 242 : 0);  // the dock's bar, top bar + ruler, the devices
  bool after = false;
  for (auto& k : parent()->children()) {
    if (after && !k->hidden()) h -= k->frame().height();
    after |= k.get() == this;
  }
  return std::max(200.f, h);
}

// Cards (h = 0) takes all of that; the devices step aside meanwhile
void DevicesDock::browserHeight(float h) {
  if (fBrowser->hidden()) return;
  fMain->setHidden(h <= 0 || (bool)fChosen);
  fBrowser->height(h <= 0 ? browserRoom(false) : std::max(200.f, h));
  relayout();
}

void DevicesDock::changed(const DeviceState& st, const std::string& key) {
  if (fTrack < 0) return;
  const DeviceState s = st;  // (the panel's own state: it can be read again from the song below)
  fm::Value t = trackValue();
  // a moved number goes to the engine live; everything else (on, preset, choices) needs a new scene
  bool live = key != "on" && key != "preset" && (s.v.count(key) || liveText(s, key) || key.rfind("band", 0) == 0 || (key == "steps" && !s.steps.empty()));
  fm::Value F = t.get("fx");
  int slot = -1;
  for (size_t i = 0; i < F.size(); ++i)
    if (F.at(i).get("id").str() == s.id) slot = (int)i;
  int owned = 0;
  if (live && touch && s.pad < 0 && !pads::own(key)) {
    const DeviceDef* d = Catalog::get().find(s.type, s.inst);
    if (const ParamDef* q = d ? d->param(key) : nullptr) {
      const std::string pid = pidOf(s.id, key);
      owned = touch(pid, q->toNorm(s.get(*d, key)), std::find(fHeldKnobs.begin(), fHeldKnobs.end(), pid) != fHeldKnobs.end() ? 1 : 3);
      if (owned == 2) return;  // Touch / Latch: the lane takes it
      if (DevicePanel* p = fChain->panel(s.id)) if (p->state().v != s.v) p->setState(s);
      t = trackValue();        // (an automation that just went off came back through setTracks)
      F = t.get("fx");
    }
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
  put(k, v, !live && key != "gpos");  // a Grid module that only moved changes nothing you hear
}

// the dock's own copy first (so the song coming back unchanged in shape rebuilds nothing), then the song
void DevicesDock::put(const char* key, const fm::Value& v, bool reload) {
  std::vector<fm::Value> xs;
  for (size_t i = 0; i < fTracks.size(); ++i) xs.push_back((int)i == fTrack ? fm::objWith(fTracks.at(i), fm::key(key), v) : fTracks.at(i));
  fTracks = fm::makeArr(std::move(xs));
  if (reload && !fAside && shape() != fShape) later();
  if (!reload) {
    // a dial move: the engine already has it; the song gets one step once the hand rests (0.3 s), not one per pixel
    if (fPending.on && (fPending.track != fTrack || fPending.key != key)) flush();
    fPending = {true, fTrack, key, v};
    fFlushAt = -1;  // counted from the next frame: after a rest, now() is still the time of the last frame drawn
    wakeAt(now());
    if (fPending.key == "mods") mods(fTrack, v, false);
    return;
  }
  flush();
  ++writes;
  if (write) write(fTrack, key, v, reload);
}

void DevicesDock::flush() {
  if (!fPending.on) return;
  Pending p = fPending;
  fPending.on = false;
  ++writes;
  if (p.key == "mods") { if (mods) mods(p.track, p.v, true); return; }
  if (write) write(p.track, p.key.c_str(), p.v, false);
}

// the track's devices as the dock shows them: a drum pad's Kick designer stands beside its kit
std::vector<DeviceState> DevicesDock::shownDevices(const fm::Value& t) {
  auto list = devicesOfTrack(t);
  if (!list.empty() && list[0].type == "drums" && pads::kickPad(list[0]) >= 0) list.insert(list.begin() + 1, pads::kickOf(list[0]));
  return list;
}

std::string DevicesDock::shape() const {
  std::string sig;
  if (fTrack < 0 || (size_t)fTrack >= fTracks.size()) return sig;
  for (auto& s : shownDevices(trackValue())) sig += s.id + "/" + s.type + (s.pad >= 0 ? std::to_string(s.pad) : "") + ";";
  return sig;
}

void DevicesDock::later() {  // rebuild after the click that asked returns (the button asking may be inside the chain)
  fDirty = true;
  wakeAt(now());
}
void DevicesDock::wake(double t) {
  if (fPending.on) {
    if (fFlushAt < 0) fFlushAt = t + 0.3;
    if (t >= fFlushAt - 1e-6) flush();
    else wakeAt(fFlushAt);
  }
  if (fDirty) { fDirty = false; rebuild(); }
}

void DevicesDock::remove(const std::string& id) {
  if (fTrack < 0) return;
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

void DevicesDock::addDevice(const DeviceDef& d) {
  if (fTrack < 0) return;
  fm::Value t = trackValue();
  if (d.inst) {
    put("inst", newInst(d), true);
  } else {
    fm::Value F = t.get("fx");
    std::vector<fm::Value> xs;
    for (size_t i = 0; i < F.size(); ++i) xs.push_back(F.at(i));
    xs.push_back(newFx(d, newId("fx")));
    put("fx", fm::makeArr(std::move(xs)), true);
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
  bool any = false;
  for (auto& d : fDrawers) {
    bool on = d.name == name;
    d.page->setHidden(!on);
    d.btn->setOn(on);
    any |= on;
  }
  fDrawerOn = any ? name : "";
  fDrawerBox->setHidden(!any);
  if (any && !fBrowser->hidden()) { fAskDone = nullptr; closeBrowser(); }
  relayout();
}

bool DevicesDock::wantsNotes() const {
  if (hidden() || !Heard::motion) return false;
  for (DevicePanel* p : fChain->panels()) if (p->wantsNotes()) return true;
  return false;
}

void DevicesDock::heard(const std::vector<NoteIn>& in, float level, bool stopped, const std::vector<float>* report) {
  if (hidden()) return;
  for (DevicePanel* p : fChain->panels()) if (p->wantsNotes()) p->heard(in, level, stopped, report);
  if (fGridWin && trackId() == fGridOn && !trackId().empty()) fGridWin->view()->heard(in, level, stopped);
}

bool DevicesDock::wantsLive() const {
  if (hidden()) return false;
  for (DevicePanel* p : fChain->panels()) if (p->wantsLive()) return true;
  return false;
}

void DevicesDock::setLive(float l, float r, float corr, const std::vector<int8_t>* scope) {
  if (hidden()) return;
  if (l == fLastL && r == fLastR) return;  // nothing new (stopped, or the same meter frame again)
  fLastL = l;
  fLastR = r;
  ++liveSets;
  fStrip->setLevel(l, r);  // task WLP: the track strip's meter (the window's one meter pass)
  if (!wantsLive()) return;
  for (DevicePanel* p : fChain->panels()) if (p->wantsLive()) p->setLive(l, r, corr, scope);
}

}  // namespace fn::dev
