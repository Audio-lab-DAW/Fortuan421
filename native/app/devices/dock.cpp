// Fortuan Native (task NUI stage 9): the devices dock (dock.h).
#include "devices/dock.h"

#include <chrono>

#include "devices/mods.h"
#include "devices/song_link.h"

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
  fHost.changed = [this](const DeviceState& s, const std::string& k) { changed(s, k); };
  fHost.remove = [this](const std::string& id) { remove(id); };
  fHost.openPlugin = [this](const DeviceState& s) { if (openPlugin) openPlugin(s); };
  fHost.modulators = [this](const std::string& id) {
    if (modulators) modulators(id);
    if (!fMods->hidden() && fModsFor == id) closeModulators();
    else openModulators(id);
  };
  fHost.browse = [this](bool inst) { browserOpen() && fBrowser->instMode() == inst ? closeBrowser() : openBrowser(inst); };

  View* bar = add<View>();
  fBar = bar;
  bar->row().alignItems(1).gap(6).padding(4, 8).height(32);
  fTrackBtn = bar->add<Button>("No track", [this] { pickTrack(); });
  fTrackBtn->tip = "The track whose devices show here";
  bar->add<Button>("Instruments", [this] { fHost.browse(true); })->tip = "Browse instruments";
  bar->add<Button>("Effects", [this] { fHost.browse(false); })->tip = "Browse effects";
  fDrawerBtns = bar->add<View>();  // stage 9b: the own drawers' buttons (Samples, Chord sets)
  fDrawerBtns->row().alignItems(1).gap(6);
  fInfo = bar->add<Label>("", 1, Label::Lab);

  fBrowser = add<BrowserDrawer>();
  fBrowser->height(270);
  fBrowser->setHidden(true);
  fBrowser->onAdd = [this](const DeviceDef& d) { addDevice(d); };
  fBrowser->onClose = [this] { closeBrowser(); };
  fBrowser->onCards = [this](bool full) { fBrowser->height(full ? 560 : 270); relayout(); };

  fDrawerBox = add<View>();  // stage 9b: the own drawers' pages, where the browser sits
  fDrawerBox->setHidden(true);

  fMods = add<ModulatorsView>();
  fMods->height(150);
  fMods->setHidden(true);
  fMods->write = [this](const fm::Value& m) { put("mods", m, true); };
  fMods->onClose = [this] { closeModulators(); };

  fChain = add<DeviceChain>(&fHost);
  fChain->height(232);
}

std::string DevicesDock::trackId() const {
  if (fTrack < 0 || (size_t)fTrack >= fTracks.size()) return "";
  return std::string(trackValue().get("id").str());
}

void DevicesDock::setTracks(const fm::Value& tracks) {
  fTracks = tracks;
  if (fTrack >= (int)fTracks.size()) fTrack = (int)fTracks.size() - 1;
  if (fTrack < 0 && fTracks.size()) {
    // the first track that has an instrument or effects, else the first
    fTrack = 0;
    for (size_t i = 0; i < fTracks.size(); ++i)
      if (fTracks.at(i).get("inst").isObj() || fTracks.at(i).get("fx").size()) { fTrack = (int)i; break; }
  }
  if (shape() != fShape) { later(); return; }
  // same devices: values changed elsewhere (undo, another screen) go into the panels in place
  auto list = devicesOfTrack(trackValue());
  for (auto& s : list)
    if (DevicePanel* p = fChain->panel(s.id))
      if (p->state().v != s.v || p->state().s != s.s) p->setState(s);
}

void DevicesDock::setTrack(int i) {
  if (i < 0 || (size_t)i >= fTracks.size()) return;
  flush();
  if (i != fTrack && !fMods->hidden()) closeModulators();
  fTrack = i;
  rebuild();
}

void DevicesDock::rebuild() {
  if (fTrack < 0 || (size_t)fTrack >= fTracks.size()) {
    fTrackBtn->setText("No track");
    fShape.clear();
    fChain->setDevices({});
    return;
  }
  fShape = shape();
  fm::Value t = trackValue();
  std::string name(t.get("name").str());
  fTrackBtn->setText((name.empty() ? "Track " + std::to_string(fTrack + 1) : name) + "  \xE2\x96\xBE");
  auto list = devicesOfTrack(t);
  fInfo->setText(list.empty() ? "No devices on this track" : "");
  fChain->setDevices(list);
}

void DevicesDock::pickTrack() {
  if (!window()) return;
  std::vector<ui::MenuItem> items;
  for (size_t i = 0; i < fTracks.size(); ++i) {
    std::string n(fTracks.at(i).get("name").str());
    items.push_back({n.empty() ? "Track " + std::to_string(i + 1) : n, [this, i] { setTrack((int)i); }});
  }
  SkRect r = fTrackBtn->winRect();
  openMenu(*window(), items, {r.left(), r.bottom() + 2});
}

void DevicesDock::openBrowser(bool inst) {
  if (!fDrawerOn.empty()) openDrawer("");
  fBrowser->setMode(inst);
  fBrowser->setHidden(false);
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
  fBrowser->setHidden(true);
  relayout();
}

void DevicesDock::changed(const DeviceState& s, const std::string& key) {
  if (fTrack < 0) return;
  fm::Value t = trackValue();
  // a moved number goes to the engine live; everything else (on, preset, choices) needs a new scene
  bool live = key != "on" && key != "preset" && (s.v.count(key) || key.rfind("band", 0) == 0);
  fm::Value F = t.get("fx");
  int slot = -1;
  for (size_t i = 0; i < F.size(); ++i)
    if (F.at(i).get("id").str() == s.id) slot = (int)i;
  if (live && params) {
    std::string e = paramsEntry(trackId(), s.inst ? -1 : sceneFxIndex(F, slot), s, key);
    if (!e.empty()) { params("[" + e + "]"); ++paramsSent; }
    else live = false;
  }
  const char* k = s.inst ? "inst" : "fx";
  fm::Value v;
  if (s.inst) v = instValue(t.get("inst"), s);
  else if (slot >= 0) {
    std::vector<fm::Value> xs;
    for (size_t i = 0; i < F.size(); ++i) xs.push_back((int)i == slot ? fxValue(F.at(i), s) : F.at(i));
    v = fm::makeArr(std::move(xs));
  } else return;
  put(k, v, !live);
}

// the dock's own copy first (so the song coming back unchanged in shape rebuilds nothing), then the song
void DevicesDock::put(const char* key, const fm::Value& v, bool reload) {
  std::vector<fm::Value> xs;
  for (size_t i = 0; i < fTracks.size(); ++i) xs.push_back((int)i == fTrack ? fm::objWith(fTracks.at(i), fm::key(key), v) : fTracks.at(i));
  fTracks = fm::makeArr(std::move(xs));
  if (reload && shape() != fShape) later();
  if (!reload) {
    // a dial move: the engine already has it; the song gets one step once the hand rests (0.3 s), not one per pixel
    if (fPending.on && (fPending.track != fTrack || fPending.key != key)) flush();
    fPending = {true, fTrack, key, v};
    fFlushAt = now() + 0.3;
    wakeAt(fFlushAt);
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
  if (write) write(p.track, p.key.c_str(), p.v, false);
}

std::string DevicesDock::shape() const {
  std::string sig;
  if (fTrack < 0 || (size_t)fTrack >= fTracks.size()) return sig;
  for (auto& s : devicesOfTrack(trackValue())) sig += s.id + "/" + s.type + ";";
  return sig;
}

void DevicesDock::later() {  // rebuild after the click that asked returns (the button asking may be inside the chain)
  fDirty = true;
  wakeAt(now());
}
void DevicesDock::wake(double t) {
  if (fPending.on) {
    if (t >= fFlushAt - 1e-6) flush();
    else wakeAt(fFlushAt);
  }
  if (fDirty) { fDirty = false; rebuild(); }
}

void DevicesDock::remove(const std::string& id) {
  if (fTrack < 0) return;
  fm::Value t = trackValue();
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
  if (any && !fBrowser->hidden()) fBrowser->setHidden(true);
  relayout();
}

bool DevicesDock::wantsLive() const {
  if (hidden()) return false;
  for (DevicePanel* p : fChain->panels()) if (p->wantsLive()) return true;
  return false;
}

void DevicesDock::setLive(float l, float r, float corr, const std::vector<int8_t>* scope) {
  if (!wantsLive()) return;
  if (l == fLastL && r == fLastR) return;  // nothing new (stopped, or the same meter frame again)
  fLastL = l;
  fLastR = r;
  ++liveSets;
  for (DevicePanel* p : fChain->panels()) if (p->wantsLive()) p->setLive(l, r, corr, scope);
}

}  // namespace fn::dev
