// Fortuan Native: the user's library (library.h).
#include "core/library.h"

#include <algorithm>
#include <filesystem>
#include <map>
#include <memory>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "core/track_presets.h"
#include "clips/clips.h"
#include "devices/browser.h"
#include "devices/catalog.h"
#include "devices/dock.h"
#include "devices/own_presets.h"
#include "places/files_page.h"
#include "places/scan.h"

namespace fn::library {
namespace fs = std::filesystem;

namespace {
constexpr const char* kFolder[] = {"Device chains", "Tracks", "Channels"};
fs::path u8(const std::string& s) { return fs::u8path(s); }
std::string str(const fs::path& p) { auto s = p.u8string(); return std::string(s.begin(), s.end()); }
std::string stem(const std::string& file) { return str(u8(file).stem()); }
int kindOf(const std::string& file) {
  const std::string dir = str(u8(file).parent_path().filename());
  for (int k = 0; k < 3; ++k) if (dir == kFolder[k]) return k;
  return Chains;
}
std::string lower(std::string s) {
  for (char& c : s) if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
  return s;
}

struct Known {  // what a file holds, read again only when it changed
  fs::file_time_type at;
  uintmax_t size = 0;
  dev::BrowseItem item;
  bool inst = false, note = false, ok = false;
};
using Cache = std::map<std::string, Known>;

const Known& known(Cache& C, const std::string& file, Kind kind) {
  std::error_code ec;
  const auto at = fs::last_write_time(u8(file), ec);
  const uintmax_t size = fs::file_size(u8(file), ec);
  Known& k = C[file];
  if (!k.item.key.empty() && k.at == at && k.size == size) return k;
  k = Known();
  k.at = at;
  k.size = size;
  dev::BrowseItem& it = k.item;
  it.kind = dev::BrowseItem::Saved;
  it.path = file;
  it.name = stem(file);
  it.key = keyOf(kind, it.name);
  it.group = kFolder[kind];
  const places::SongPeek P = places::peekSong(file);
  k.ok = P.ok && !P.tracks.empty();
  if (!k.ok) it.sub = "This file could not be read";
  else if (P.tracks.size() > 1) it.sub = std::to_string(P.tracks.size()) + " tracks";
  if (k.ok) {
    const places::PeekTrack& t = P.tracks[0];
    std::vector<std::string> names;
    bool notes = !t.fxTypes.empty();
    auto put = [&](const std::string& type, bool inst) {
      const dev::DeviceDef* d = dev::Catalog::get().find(type, inst);
      names.push_back(d ? d->name : type == "vst3" ? "Plug-in" : type);
      if (d) it.defs.push_back(d);
      notes = notes && d && d->midi;
    };
    k.inst = !t.inst.empty() && kind != Channels;
    if (k.inst) put(t.inst, true);
    for (auto& f : t.fxTypes) put(f, false);
    k.note = notes && !k.inst;
    if (it.sub.empty()) for (auto& n : names) it.sub += (it.sub.empty() ? "" : ", ") + n;
    if (!it.defs.empty()) it.def = it.defs[0];
    for (auto& n : names) it.find += " " + n;
  }
  it.find = lower(it.name + " " + it.group + it.find);
  return k;
}

std::vector<dev::BrowseItem> all(AppCore& app, Cache& C) {
  std::vector<dev::BrowseItem> v;
  std::error_code ec;
  for (Kind kind : {Chains, Tracks, Channels}) {
    std::vector<std::string> files;
    for (fs::directory_iterator it(u8(folder(app, kind)), ec), end; !ec && it != end; it.increment(ec)) {
      const std::string f = str(it->path());
      if (places::isSong(f) && str(it->path().filename())[0] != '.') files.push_back(f);
    }
    std::sort(files.begin(), files.end(), places::nameLess);
    for (auto& f : files) v.push_back(known(C, f, kind).item);
  }
  return v;
}

void show(AppCore& app, const std::string& key) {
  dev::DevicesDock* D = app.devicesDock();
  if (!D->browserShows() || D->browser()->tab() != dev::BrowserDrawer::Library) app.showBrowserTab(dev::BrowserDrawer::Library);
  D->browser()->showSaved(key);
}

void addChain(AppCore& app, int track, const std::string& file, const std::string& before) {
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* S = A->song();
  dev::DevicesDock* D = app.devicesDock();
  if (!S) { app.ui().notify("Open a song first", 2); return; }
  D->flush();
  std::vector<std::string> ids;
  std::string err;
  if (track >= (int)S->tracks.size()) track = -1;  // the dock counts the Master behind the tracks
  if (!trackpresets::addChain(*S, track, file, before, app.host().settingsDir() + "/presets", ids, err)) {
    app.ui().notify("“" + stem(file) + "” could not be added: " + err, 3);
    return;
  }
  A->edited(true);
  const std::string at = track < 0 ? dev::kMasterId : S->tracks[(size_t)track].id;
  if (D->trackId() == at) D->pick(ids);
  else app.ui().notify("“" + stem(file) + "” is on " + (track < 0 ? std::string("the Master") : S->tracks[(size_t)track].name), 1);
}

void rename(AppCore& app, const std::string& file) {
  AppCore* ap = &app;
  ui::askText(app.ui(), "New name", stem(file), [ap, file](const std::string& typed) {
    const std::string name = trackpresets::safeName(typed);
    if (name.empty() || name == stem(file)) return;
    const fs::path to = u8(file).parent_path() / u8(name + ".421");
    std::error_code ec;
    if (fs::exists(to, ec) && !fs::equivalent(u8(file), to, ec)) { ap->ui().notify("There is one called “" + name + "” already", 2); return; }
    fs::rename(u8(file), to, ec);
    if (ec) { ap->ui().notify("It could not be renamed: " + ec.message(), 3); return; }
    moved(*ap, file, str(to));
  });
}
}  // namespace

std::string folder(AppCore& app, Kind k) { return app.host().libraryDir() + "/" + kFolder[k]; }

std::string keyOf(Kind k, const std::string& name) { return std::string("lib:") + kFolder[k] + "/" + name; }

void saved(AppCore& app, const std::string& file) {
  AppCore* ap = &app;
  const std::string key = keyOf((Kind)kindOf(file), stem(file));
  dev::DevicesDock* D = app.devicesDock();
  const std::string text = "Saved “" + stem(file) + "” in your library";
  if (D->browserOpen() && !D->choosing() && !D->changing()) {  // it is open: there it is
    D->browser()->showSaved(key);
    app.ui().notify(text, 1);
    return;
  }
  app.ui().notify("library.saved", text, 1, {{"Show it", [ap, key] { show(*ap, key); }}}, 8);
}

void moved(AppCore& app, const std::string& from, const std::string& to) {
  const Kind k = (Kind)kindOf(from);
  app.devicesDock()->browser()->savedRenamed(keyOf(k, stem(from)), to.empty() ? "" : keyOf(k, stem(to)));
}

void install(AppCore& app) {
  AppCore* ap = &app;
  std::error_code ec;
  // what was saved before the library had a folder of its own is copied there once; the old files stay
  for (auto& [k, old] : {std::pair<Kind, const char*>{Tracks, "tracks"}, {Channels, "channels"}}) {
    const fs::path from = u8(app.host().settingsDir()) / "presets" / old, to = u8(folder(app, k));
    if (fs::exists(to, ec) || !fs::is_directory(from, ec)) continue;
    fs::create_directories(to, ec);
    if (!ec) fs::copy(from, to, fs::copy_options::recursive | fs::copy_options::skip_existing, ec);
  }
  auto cache = std::make_shared<Cache>();
  dev::DevicesDock* D = app.devicesDock();
  dev::BrowserLibrary L;
  L.list = [ap, cache] { return all(*ap, *cache); };
  L.add = [ap, D](const dev::BrowseItem& it) {
    if (!ap->arrangement()->song()) { ap->ui().notify("Open a song first", 2); return; }
    switch (kindOf(it.path)) {
      case Tracks: trackpresets::add(*ap, it.path); break;
      case Channels:
        if (ap->arrangement()->masterSelected()) ap->ui().notify("A channel goes on a track, not on the Master", 2);
        else trackpresets::applyTo(*ap, D->track(), it.name);
        break;
      default: addChain(*ap, D->track(), it.path, "");
    }
  };
  L.drag = [ap, D, cache](const dev::BrowseItem& it, int phase, SkPoint win) {
    const int kind = kindOf(it.path);
    if (kind == Tracks) {
      places::Drag d;
      d.kind = places::Drag::Tracks;
      d.path = it.path;
      d.name = it.name;
      d.count = 0;
      ap->placesDrag(d, phase, win);
      return;
    }
    const Known& k = known(*cache, it.path, (Kind)kind);
    D->dragChain({it.path, it.name, k.inst, k.note}, phase, win);
  };
  L.menu = [ap](const dev::BrowseItem& it) {
    std::vector<ui::MenuItem> v;
    v.push_back({"Rename…", [ap, f = it.path] { rename(*ap, f); }});
    v.push_back({"Show its folder in Files", [ap, f = it.path] {
      ap->showBrowserTab(dev::BrowserDrawer::Files);
      if (auto* P = ap->filesPage()) P->showPlace(str(u8(f).parent_path()));
    }});
    ui::MenuItem del{"Delete…", [ap, f = it.path] { trackpresets::drop(*ap, f); }};
    del.danger = true;
    v.push_back(std::move(del));
    return v;
  };
  D->browser()->setLibrary(std::move(L));
  D->addChain = [ap](int track, const std::string& path, const std::string& before) { addChain(*ap, track, path, before); };
  D->saveChain = [ap, D](int track, const std::vector<std::string>& ids, const std::string& name) {
    song::Song* S = ap->arrangement()->song();
    if (!S) return;
    const bool master = track >= (int)S->tracks.size();
    trackpresets::ask(*ap, "Save in your library", name, folder(*ap, Chains), [ap, D, ids, tid = master ? std::string() : S->tracks[(size_t)track].id](const std::string& file, std::string& err) {
      song::Song* s = ap->arrangement()->song();
      if (!s) { err = "no song is open"; return false; }
      D->flush();
      const int t = tid.empty() ? -1 : s->trackIndex(tid);
      if (!tid.empty() && t < 0) { err = "its track is gone"; return false; }
      return trackpresets::saveChain(*s, t, ids, stem(file), file, err);
    });
  };
}

}  // namespace fn::library
