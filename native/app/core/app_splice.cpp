// Fortuan Native: the Browser's Splice tab in the app (splice/page.h): what it asks of the app, where its files lie.
#include <filesystem>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "devices/dock.h"
#include "places/scan.h"
#include "samples/install.h"
#include "splice/client.h"
#include "splice/page.h"

namespace fn {
namespace fs = std::filesystem;

struct AppCore::SpliceTab {
  explicit SpliceTab(splice::Setup s) : client(std::move(s)) {}
  splice::Client client;
  splice::SplicePage* page = nullptr;
};

void AppCore::splicePump() {
  if (fSplice) fSplice->client.pump();
}

// after browserFiles(): sounds are heard and dragged as in the Files tab
void AppCore::browserSplice() {
#ifndef __EMSCRIPTEN__  // the browser build has no network of its own and no folders
  auto u8 = [](const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); };
  auto str = [](const fs::path& p) { auto s = p.u8string(); return std::string(s.begin(), s.end()); };
  const fs::path home = u8(places::homeFolder());
  splice::Setup s;
  s.http = [] { return splice::testHttp ? splice::testHttp() : ai::makePlatformHttp(); };
  s.keys = [] { return splice::testHttp ? std::make_unique<ai::MemoryKeyStore>() : ai::makePlatformKeyStore(); };
  s.openUrl = [this](const std::string& url) { return splice::spliceHost(url) && fHost.openUrl(url); };
  s.wake = [this] { fHost.wakeFromThread(); };
  s.index = str(u8(fHost.settingsDir()) / "splice.json");
  s.downloads = str(home / "Music" / "Fortuan" / "Splice");
  fSplice = std::make_shared<SpliceTab>(std::move(s));
  // where the Splice app saves unless its user chose another place. On a Mac only this one is looked at: a look into
  // Documents would bring up macOS's question for access before the user asked for anything
  std::error_code ec;
  std::vector<fs::path> usual = {home / "Splice"};
#ifdef _WIN32
  usual.push_back(home / "Documents" / "Splice");
#endif
  for (auto& p : usual) if (fs::is_directory(p, ec)) { fSplice->client.setFolder(str(p)); break; }

  smp::SamplesFeature* F = fSamples;
  dev::BrowserDrawer* B = fDevices->browser();
  fFrame->prefs.define("browser.splice", frame::Json(std::string()));
  splice::PageHost h;
  h.hear = [this](const std::string& path) { hearFile(path); };
  h.hush = [this] { if (fArr) fArr->engine().previewStop(); };
  h.sounding = [this] { return fArr ? fArr->engine().soundingPreview() : -1; };
  h.listen = [this] { return fFrame->prefs.flag("browser.listen"); };
  h.setListen = [this, B](bool on) { fFrame->prefs.set("browser.listen", frame::Json(on)); B->setListen(on); };
  h.addAudio = [this](const std::string& path) {
    if (!fArr->song()) { fUi.notify("Open a song first", 2); return; }
    placeSound(path, fArr->selTrack, fArr->cursor());
  };
  h.drag = [this](const places::Drag& d, int phase, SkPoint win) { placesDrag(d, phase, win); };
  h.pickFolder = [F](std::function<void(const std::string&)> done) { F->sampleHost.pickFolder(std::move(done)); };
  h.openUrl = [this](const std::string& url) { return splice::spliceHost(url) && fHost.openUrl(url); };
  h.songBpm = [F] { return F->sampleHost.song().bpm; };
  h.state = [this] { return fFrame->prefs.text("browser.splice"); };
  h.saveState = [this](const std::string& t) { fFrame->prefs.set("browser.splice", frame::Json(t)); };
  auto page = std::make_unique<splice::SplicePage>(fSplice->client, std::move(h));
  splice::SplicePage* P = fSplice->page = page.get();
  B->setSpliceView(std::move(page), [P] { P->shown(); });
  B->onSlim(dev::BrowserDrawer::Splice, [P](bool on) { P->setSlim(on); });
  B->spliceSearch = [P] { return P->searchField(); };
#endif
}

void AppCore::dropBrowserSplice() {
  if (!fSplice) return;
  fDevices->browser()->dropSpliceView();  // the page goes before the client it points into
  fSplice->page = nullptr;
  fSplice.reset();
}

splice::SplicePage* AppCore::splicePage() const { return fSplice ? fSplice->page : nullptr; }
splice::Client* AppCore::spliceClient() const { return fSplice ? &fSplice->client : nullptr; }

}  // namespace fn
