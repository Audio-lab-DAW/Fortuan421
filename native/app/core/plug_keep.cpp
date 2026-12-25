// Fortuan Native: the settings of the song's plug-ins find their way into the song (song/plugs.cpp, plugins/plugins.h).
// A touched plug-in is read two seconds after the last touch, when the song stands; a save, another tab and the end of the app
// read first. Nothing runs while nothing is touched.
#include "cmds/more_commands.h"
#include "core/app_core.h"
#include "devices/song_link.h"
#include "devices/catalog.h"
#include "devices/plug_face.h"
#include "devices/plug_pics.h"
#include "song/knobs.h"
#include "plugins/faces.h"
#include "plugins/pic_keeper.h"
#include "plugins/preset_keeper.h"
#include "plugins/plugins.h"
#include "song/song.h"
#include "yoga/Yoga.h"

#include <map>
#include <algorithm>
#include <filesystem>
#include <set>
#include <sstream>

namespace fn {

class AppCore::PlugClock : public ui::View {
 public:
  explicit PlugClock(AppCore& a) : fA(a) {
    YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
    width(0).height(0);
  }
  bool hitSelf(SkPoint) const override { return false; }
  void touch() { fAt = -1; wakeAt(now()); }  // counted from the next frame: after a rest now() is old
  void wake(double t) override {
    if (!fA.fPlug || !fA.fPlug->anyTouched()) return;
    if (fAt < 0) fAt = t + 2;
    if (t < fAt - 1e-6) { wakeAt(fAt); return; }
    if (fA.fArr->playing()) { wakeAt(t + 5); return; }  // some plug-ins hold their own sound up while they write their settings
    fA.fPlug->readTouched();
  }

 private:
  AppCore& fA;
  double fAt = -1;
};

// Looks for new and updated plug-ins once after the start: right away when none are known yet, so the browser has them the first
// time it opens; else when the start is over. Never while the song plays.
class AppCore::ScanClock : public ui::View {
 public:
  explicit ScanClock(AppCore& a) : fA(a) {
    YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
    width(0).height(0);
  }
  void begin() { wakeAt(now()); }  // not in the constructor: a view that stands nowhere yet has no clock
  bool hitSelf(SkPoint) const override { return false; }
  void wake(double t) override {
    if (fDone || !fA.fPlug || !fA.fPlug->windows() || fA.fPlug->safeMode() || !fA.fFrame->prefs.flag("plugins.scanAtStart")) return;
    if (fAt < 0) fAt = t + (fA.fPlug->list().when ? 15 : 1);
    if (t < fAt - 1e-6) { wakeAt(fAt); return; }
    if (fA.fArr->playing()) { wakeAt(t + 10); return; }
    fDone = true;
    fA.fPlug->look([&a = fA](const std::string& err) {
      if (err.empty()) a.tellPlugins(false);
      else a.fUi.notify("Plug-ins: " + err, 1);
    });
  }

 private:
  AppCore& fA;
  double fAt = -1;
  bool fDone = false;
};

void AppCore::tellPlugins(bool asked) {
  const auto& n = fPlug->news();
  const size_t all = dev::Catalog::plugins(true) + dev::Catalog::plugins(false);
  if (n.size() == 1) fUi.notify("New plug-in: " + n[0], 1);
  else if (n.size() > 1)
    fUi.notify(std::to_string(n.size()) + " new plug-ins: " + n[0] + ", " + n[1] + (n.size() > 2 ? " and " + std::to_string(n.size() - 2) + " more" : ""), 1);
  else if (all && !fToldPlugins) fUi.notify(std::to_string(all) + (all == 1 ? " plug-in found. It is" : " plug-ins found. They are") + " in the browser", 1);
  else if (asked) fUi.notify(all ? "No new plug-ins" : "No plug-ins found on this computer", 0);
  fToldPlugins = true;
}

namespace {
// the plug-in of the song with this key: its type in the catalog
std::string typeOfKey(const song::Song* s, const std::string& key) {
  const fm::Value T = s ? s->value().get("tracks") : fm::Value();
  auto is = [&](const fm::Value& d) {
    const fm::Value p = dev::songPlug(d);
    return p.isObj() && p.get("key").str() == key ? dev::plugType(std::string(p.get("path").str()), std::string(p.get("uid").str())) : std::string();
  };
  for (size_t t = 0; t < T.size(); ++t) {
    if (auto k = is(T.at(t).get("inst")); !k.empty()) return k;
    const fm::Value F = T.at(t).get("fx");
    for (size_t i = 0; i < F.size(); ++i) if (auto k = is(F.at(i)); !k.empty()) return k;
  }
  return "";
}
}  // namespace

void AppCore::wirePlugs(bool atStart) {
  fToldPlugins = fPlug->list().when != 0;
  auto& prefs = fFrame->prefs;
  prefs.define("plugins.folders", frame::Json(std::string()));  // besides the system's: one after the other, "|" between them
  auto choose = [this] {
    auto& p = fFrame->prefs;
    std::set<std::string> f;
    for (const char* k : {"plugins.vst3", "plugins.clap", "plugins.au"}) {
      const std::string name = k + 8;
      const auto here = plug::formatsHere();
      if (std::find(here.begin(), here.end(), name) != here.end() && p.flag(k)) f.insert(name);
    }
    std::vector<std::string> more;
    std::stringstream ss(p.text("plugins.folders"));
    for (std::string one; std::getline(ss, one, '|');) if (!one.empty()) more.push_back(one);
    const bool folders = more != fPlug->more();
    bool news = folders;
    for (auto& k : f) if (!fPlug->formats().count(k)) {  // switched on: was it ever looked at?
      bool any = false;
      for (auto& x : fPlug->list().plugins) any = any || plug::formatOf(x.path) == k;
      news = news || !any;
    }
    fPlug->choose(std::move(f), std::move(more), p.flag("plugins.everyFormat"));
    return news;
  };
  choose();
  prefs.observe([this, choose](const std::string& id) {
    if (id == "plugins.presets" || id == "plugins.tidyPresets") {
      if (fPresets) fPresets->set(fFrame->prefs.flag("plugins.presets"), fFrame->prefs.flag("plugins.tidyPresets"));
      return;
    }
    if (id == "plugins.onlineLogos") { if (fPics && fFrame->prefs.flag(id)) fPics->lookOnline(); return; }
    if (id.compare(0, 8, "plugins.") == 0 && fPlug && choose()) fFrame->cmds.run("plugins.scan");
  });
  fPlug->onMore = [this](std::vector<std::string> v) {
    std::string s;
    for (auto& f : v) s += (s.empty() ? "" : "|") + f;
    fFrame->prefs.set("plugins.folders", frame::Json(s));
  };
  fPlug->pickFolder = [this](std::function<void(const std::string&)> done) {
    fHost.openFileDialog([done](std::vector<std::string> p) {
      if (p.empty()) return done("");
      std::error_code ec;
      std::filesystem::path path(std::u8string(p[0].begin(), p[0].end()));
      const std::string ext = path.extension().string();
      if (!std::filesystem::is_directory(path, ec) || ext == ".vst3" || ext == ".clap") path = path.parent_path();  // a plug-in picked: its folder
      const auto u = path.u8string();
      done(std::string(u.begin(), u.end()));
    });
  };
  fDevices->browser()->scanText = [this]() -> std::string {
    if (!fPlug || !fPlug->scanning()) return "";
    const auto& g = fPlug->progress();
    return g.all ? "Looking for plug-ins: " + std::to_string(g.done) + " of " + std::to_string(g.all) : "Looking for plug-ins";
  };
  fPlug->watch(this, [this] { fDevices->browser()->scanMoved(); });
  // A song opened before the first look plays its ARA plug-ins as plain effects: it is not known yet that they are ARA
  fPlug->onList = [this](const plug::ScanList& was) {
    song::Song* s = fArr->song();
    if (!s || !fPlug->araClips()) return;
    auto ara = [](const plug::ScanList& l, const std::string& path, const std::string& uid) {
      for (auto& p : l.plugins) if (p.path == path && (uid.empty() || p.uid == uid)) return p.ara;
      return false;
    };
    const fm::Value T = s->value().get("tracks");
    for (size_t t = 0; t < T.size(); ++t) {
      const fm::Value F = T.at(t).get("fx");
      for (size_t i = 0; i < F.size(); ++i) {
        const fm::Value p = dev::songPlug(F.at(i));
        if (!p.isObj()) continue;
        const std::string path(p.get("path").str()), uid(p.get("uid").str());
        if (ara(was, path, uid) != ara(fPlug->list(), path, uid)) { fArr->sendAgain(); return; }
      }
    }
  };
  if (atStart) fUi.root()->add<ScanClock>(*this)->begin();
  dev::setPlugPicText(&fText);
  if (const std::string dir = atStart ? fHost.settingsDir() + "/plug-pics" : std::string(); !dir.empty()) {
    fPics = fUi.root()->add<plug::PicKeeper>(*fPlug, dir, [this] { fHost.wakeFromThread(); });
    fPics->playing = [this] { return fArr->playing(); };
    fPics->typeOf = [this](const std::string& key) { return typeOfKey(fArr->song(), key); };
    fPics->onMoved = [this] { if (auto* b = fDevices->browser()) b->invalidate(); };
    fPics->online = [this] { return fFrame && fFrame->prefs.flag("plugins.onlineLogos"); };
    fPics->begin();
  }
  if (atStart && fPlug->windows()) {
    fPresets = fUi.root()->add<plug::PresetKeeper>(*fPlug, fHost.settingsDir() + "/plug-presets", fPlug->engine().presetNames(), [this] { fHost.wakeFromThread(); });
    fPresets->playing = [this] { return fArr->playing(); };
    fPresets->onMoved = [this] {
      if (auto* b = fDevices->browser()) b->plugPresetsMoved();
      if (fFaces) fFaces->presetsMoved();
    };
    fPresets->set(prefs.flag("plugins.presets"), prefs.flag("plugins.tidyPresets"));
    fPresets->begin();
  }
  auto* clock = fUi.root()->add<PlugClock>(*this);
  fPlug->onTouched = [clock] { clock->touch(); };
  fPlug->onState = [this](const std::string& key, const std::string& state, bool byItself) {
    song::Song* to = fArr->song();
    if (!to || !to->knowsPlug(key)) {  // a song that was on screen a moment ago
      to = nullptr;
      for (auto& t : fTabs) if (t.song && t.song->knowsPlug(key)) { to = t.song.get(); break; }
    }
    if (!to) return;
    const bool was = to->dirty();
    if (to->setPlugState(key, state, byItself) && !was) showTabs();
  };
  fPlug->zoomOf = [this](const std::string& key) { return fArr->song() ? fArr->song()->plugZoom(key) : 0; };
  fPlug->keepZoom = [this](const std::string& key, double z) {
    if (song::Song* s = fArr->song(); s && s->knowsPlug(key)) s->setPlugZoom(key, z);
  };
  fPlug->onOf = [this](const std::string& key) { return fArr->song() ? fArr->song()->plugOn(key) : -1; };
  fPlug->setOn = [this](const std::string& key, bool on) { if (song::Song* s = fArr->song()) s->setPlugOn(key, on); };
  prefs.define("plugwin.looks", frame::Json(std::string()));  // {"Kick 3":{"z":1.5,"drag":"zoom"}}
  fPlug->lookOf = [this](const std::string& name) {
    const auto all = frame::Json::parse(fFrame->prefs.text("plugwin.looks"));
    const auto* one = all.find(name);
    return one ? *one : frame::Json::object();
  };
  fPlug->keepLook = [this](const std::string& name, const frame::Json& look) {
    auto all = frame::Json::parse(fFrame->prefs.text("plugwin.looks"));
    if (all.type != frame::Json::Obj) all = frame::Json::object();
    all.set(name, look);
    fFrame->prefs.set("plugwin.looks", frame::Json(all.dump()));
  };
  fFaces = fUi.root()->add<plug::Faces>(*fPlug);
  fFaces->onName = [this](const std::string& key, std::string& name, std::string& vendor, bool& inst, std::string& type) {
    const song::Song* s = fArr->song();
    const fm::Value T = s ? s->value().get("tracks") : fm::Value();
    auto is = [&](const fm::Value& d, bool i) {
      const fm::Value p = dev::songPlug(d);
      if (!p.isObj() || p.get("key").str() != key) return false;
      name = std::string(p.get("name").str());
      inst = i;
      type = dev::plugType(std::string(p.get("path").str()), std::string(p.get("uid").str()));
      if (const dev::DeviceDef* d2 = dev::Catalog::get().find(type, i)) vendor = d2->desc;
      return true;
    };
    for (size_t t = 0; t < T.size(); ++t) {
      if (is(T.at(t).get("inst"), true)) return;
      const fm::Value F = T.at(t).get("fx");
      for (size_t i = 0; i < F.size(); ++i) if (is(F.at(i), false)) return;
    }
  };
  fFaces->onMoved = [this](const std::string& key, bool other) {
    fDevices->plugMoved(key, other);
    plugBases();
    fArr->plugMoved();
  };
  song::Song::beforeWrite = [this](const song::Song& s) { if (&s == fArr->song()) settlePlugs(); };
  song::Song::plugCopied = [this](const std::string& key) { fPlug->touched(key); fPlug->readTouched(); };
  dev::plugLeaves = [this](const fm::Value& device) {
    settlePlugs();
    return fArr->song() ? fArr->song()->withPlugStates(device) : device;
  };
}

void AppCore::addPlugin(const plug::Found& p) {
  const std::string type = dev::plugType(p.path, p.uid);
  const bool ok = p.inst ? cmds::addInstrumentTrack(*this, type) >= 0 : cmds::addEffect(*this, fArr->selTrack, type);
  if (ok) showDevices(true);
  fUi.notify(ok ? "Added " + p.name : p.inst ? "Open a song first" : "Pick a track that takes effects first", ok ? 1 : 0);
}

void AppCore::plugBases() {
  song::Song* s = fArr->song();
  if (!s || !fFaces) return;
  std::map<std::string, std::set<std::string>> on;  // plug-in -> its modulated parameters
  const fm::Value T = s->value().get("tracks");
  for (const std::string& id : song::modulatedPids(T))
    if (dev::plugParam(id.substr(id.rfind(':') + 1)))
      if (const song::Knob k = song::findKnob(T, id); k && !k.plug.empty()) on[k.plug].insert(k.key);
  if (on.empty() && fBased.empty()) return;
  bool moved = false;
  for (auto& [plug, keys] : on) {
    fBased.insert(plug);
    dev::PlugFace* f = dev::plugFace(plug);
    if (!f) { fFaces->want(plug); continue; }
    if (!f->def) continue;  // (it comes back here once it is read)
    const fm::Value kept = s->plugBases(plug);
    for (auto& k : keys)
      if (!f->base.count(k) && f->v.count(k)) { f->base[k] = f->v[k] = kept.get(k).isNum() ? kept.get(k).num() : f->v[k]; moved = true; }
  }
  for (auto it = fBased.begin(); it != fBased.end();) {
    const auto& keys = on[*it];
    if (dev::PlugFace* f = dev::plugFace(*it); f && f->def) {
      for (auto b = f->base.begin(); b != f->base.end();) {
        if (keys.count(b->first)) { ++b; continue; }
        f->v[b->first] = b->second;  // no modulator any more: it goes back to where the hand left it
        b = f->base.erase(b);
      }
      s->setPlugBases(*it, f->base);
    }
    it = keys.empty() ? fBased.erase(it) : std::next(it);
  }
  if (moved) fArr->plugMoved(true);
}

void AppCore::unwirePlugs() {
  song::Song::beforeWrite = nullptr;
  song::Song::plugCopied = nullptr;
  dev::plugLeaves = nullptr;
  dev::setPlugPicText(nullptr);
  if (fPics) fUi.root()->removeChild(fPics);  // before the plug-ins' host it asks
  fPics = nullptr;
  if (fPresets) fUi.root()->removeChild(fPresets);
  fPresets = nullptr;
}

void AppCore::settlePlugs() {
  if (!fPlug || fSettling) return;
  fSettling = true;  // (an answer that arrives meanwhile may want to save, too)
  fPlug->settle();
  fSettling = false;
}

// ---- a plug-in's window and its device (Ilja, 23 Dec 2026) ----------------------------------------------------------
// The picture in the device is the door: a click opens the window, the next one closes it. On the track that is shown the
// windows of its plug-ins open by themselves; one that was closed by hand stays closed (the song keeps that), and the
// windows go away with their track and are back with it.
ui::View* AppCore::plugWindowOf(const std::string& key) const {
  for (ui::View* l : fUi.layers())
    if (l->describe().compare(0, 7, "editor ") == 0 && static_cast<plug::EditorFrame*>(l)->key() == key) return l;
  return nullptr;
}

void AppCore::openPlugWindow(const dev::DeviceState& s, bool byHand) {
  auto get = [&](const char* k) { auto it = s.s.find(k); return it == s.s.end() ? std::string() : it->second; };
  const std::string key = get("key");
  if (key.empty() || !fPlug || fPlugAsked.count(key)) return;
  if (ui::View* w = plugWindowOf(key)) {
    if (byHand) static_cast<plug::EditorFrame*>(w)->close();
    return;
  }
  song::Song* song = fArr ? fArr->song() : nullptr;
  if (byHand && song && song->knowsPlug(key)) song->setPlugShut(key, false);
  fPlugAsked.insert(key);
  const SkRect from = fDevices ? fDevices->plugPicRect(s.id) : SkRect::MakeEmpty();
  const std::string kind = dev::plugKind(s);
  const bool inst = s.inst;
  plug::openPluginEditor(fUi, *fPlug, plug::Loaded{key, get("name"), "", s.inst},
    [this, key, from, kind, inst, byHand](plug::EditorFrame* f) {
      fPlugAsked.erase(key);
      if (!byHand) fPlug->quietWindow(key);
      f->follows = true;
      f->onShut = [this, key] { if (song::Song* s2 = fArr ? fArr->song() : nullptr; s2 && s2->knowsPlug(key)) s2->setPlugShut(key, true); };
      f->onClosed = [this, key, f] {
        if (ui::View::alive(f)) fPlugAt[key] = {f->winRect().left(), f->winRect().top()};
        if (fDevices) fDevices->invalidate();
      };
      if (auto at = fPlugAt.find(key); at != fPlugAt.end()) fUi.placeLayer(f, at->second);
      if (fDevices) fDevices->invalidate();
      plug::flyOpen(fUi, from, f, [kind, inst](SkCanvas* c, const SkRect& r) {
        if (const dev::DeviceDef* d = dev::Catalog::get().find(kind, inst)) dev::drawPlugPic(c, r, *d, 0);
      });
    },
    [this, key, byHand] { fPlugAsked.erase(key); if (!byHand) fPlugFailed.insert(key); });
}

void AppCore::plugWindowsFollow() {
  song::Song* s = fArr ? fArr->song() : nullptr;
  if (!s || !fPlug || !fFrame || !fFrame->prefs.flag("plugins.windowsFollow")) return;
  const fm::Value all = dev::tracksAndMaster(s->value());
  std::vector<dev::DeviceState> here;
  std::string seen = std::to_string(s->plugsOpened()) + ":" + std::to_string(fDevTrack);
  if (fDevTrack >= 0 && (size_t)fDevTrack < all.size())
    for (dev::DeviceState& d : dev::devicesOfTrack(all.at((size_t)fDevTrack)))
      if (d.type == "vst3" && d.s.count("key")) { seen += " " + d.s["key"]; here.push_back(std::move(d)); }
  if (seen == fPlugSeen) return;  // the same track with the same plug-ins: nothing comes or goes
  fPlugSeen = seen;
  for (ui::View* l : fUi.layers()) {
    if (l->describe().compare(0, 7, "editor ") != 0) continue;
    auto* f = static_cast<plug::EditorFrame*>(l);
    bool stays = !f->follows;
    for (const dev::DeviceState& d : here) stays = stays || d.s.at("key") == f->key();
    if (!stays) f->hideAway();
  }
  for (const dev::DeviceState& d : here) {
    const std::string& key = d.s.at("key");
    if (!s->plugShut(key) && !fPlugFailed.count(key) && !plugWindowOf(key)) openPlugWindow(d, false);
  }
}

}  // namespace fn
