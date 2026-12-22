// Fortuan Native: the settings of the song's plug-ins find their way into the song (song/plugs.cpp, plugins/plugins.h).
// A touched plug-in is read two seconds after the last touch, when the song stands; a save, another tab and the end of the app
// read first. Nothing runs while nothing is touched.
#include "cmds/more_commands.h"
#include "core/app_core.h"
#include "devices/song_link.h"
#include "plugins/plugins.h"
#include "song/song.h"
#include "yoga/Yoga.h"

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
    wakeAt(now());
  }
  bool hitSelf(SkPoint) const override { return false; }
  void wake(double t) override {
    if (fDone || !fA.fPlug || !fA.fPlug->windows() || fA.fPlug->safeMode() || !fA.fFrame->prefs.flag("plugins.scanAtStart")) return;
    if (fAt < 0) fAt = t + (fA.fPlug->list().when ? 15 : 1);
    if (t < fAt - 1e-6) { wakeAt(fAt); return; }
    if (fA.fArr->playing()) { wakeAt(t + 10); return; }
    fDone = true;
    fA.fPlug->look([&a = fA](const std::string& err) { if (err.empty()) a.tellPlugins(false); });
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
  if (atStart) fUi.root()->add<ScanClock>(*this);
  auto* clock = fUi.root()->add<PlugClock>(*this);
  fPlug->onTouched = [clock] { clock->touch(); };
  fPlug->onState = [this](const std::string& key, const std::string& state) {
    song::Song* to = fArr->song();
    if (!to || !to->knowsPlug(key)) {  // a song that was on screen a moment ago
      to = nullptr;
      for (auto& t : fTabs) if (t.song && t.song->knowsPlug(key)) { to = t.song.get(); break; }
    }
    if (!to) return;
    const bool was = to->dirty();
    if (to->setPlugState(key, state) && !was) showTabs();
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

void AppCore::unwirePlugs() {
  song::Song::beforeWrite = nullptr;
  song::Song::plugCopied = nullptr;
  dev::plugLeaves = nullptr;
}

void AppCore::settlePlugs() {
  if (!fPlug || fSettling) return;
  fSettling = true;  // (an answer that arrives meanwhile may want to save, too)
  fPlug->settle();
  fSettling = false;
}

}  // namespace fn
