// Fortuan Native: the Browser's Files tab in the app (places/files_page.h): what it asks of the app, and where a sound
// or a track of another song lands when it is dragged out of it onto the arrangement.
#include <algorithm>
#include <cmath>
#include <filesystem>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "core/track_presets.h"
#include "devices/catalog.h"
#include "devices/dock.h"
#include "devices/drag.h"
#include "files/files.h"
#include "midiwin/midiwin.h"
#include "mixer/mixer.h"
#include "places/files_page.h"
#include "places/scan.h"
#include "samples/install.h"
#include "samples/library.h"

namespace fn {

struct AppCore::Places {
  explicit Places(std::function<void()> wake) : scan(std::move(wake)) {}
  places::Scanner scan;
  places::FilesPage* page = nullptr;
  dev::DragMark* mark = nullptr;
};

namespace {
// a file's name without its ending
std::string stemOf(const std::string& path) {
  const auto s = std::filesystem::path(std::u8string(path.begin(), path.end())).stem().u8string();
  return std::string(s.begin(), s.end());
}

// where a drag out of the Files tab would land
struct Landing {
  bool ok = false, line = false, live = false;
  int track = -1;     // a sound: its track (-1 = a new one); tracks: the track they come in front of
  double beat = 0;    // a sound: where it starts (on the Live page: its beat there)
  SkRect mark = SkRect::MakeEmpty();
  std::string where;  // "on Bass", "into Drums"
};

bool under(const ui::View* v, const ui::View* top) {
  for (; v; v = v->parent()) if (v == top) return true;
  return false;
}
}  // namespace

void AppCore::placesPump() {
  if (fPlaces) fPlaces->scan.pump();
}

// 421Thalamus's preview voice, also while the song plays; at most 60 s are read
void AppCore::hearFile(const std::string& path) {
  smp::Pcm p;
  std::string err;
  if (!smp::decodeFile(path, p, 60, &err) || p.L.empty()) { fUi.notify("That sound could not be read" + (err.empty() ? std::string() : ": " + err), 2); return; }
  song::Engine& e = fArr->engine();
  e.previewStop();
  e.preview(p.L, p.ch > 1 ? p.R : std::vector<float>(), p.sr);
}

void AppCore::browserFiles() {
  fPlaces = std::make_shared<Places>([this] { fHost.wakeFromThread(); });
  smp::SamplesFeature* F = fSamples;
  dev::BrowserDrawer* B = fDevices->browser();
  fFrame->prefs.define("browser.files", frame::Json(std::string()));  // the pinned folders and the place last shown
  places::FilesHost h;
  h.recentSongs = [this] { return fFrame->session.recent; };
  h.songsFolder = [this] { return fFrame->prefs.text("project.folder"); };
  h.sampleFolders = [F] { return F->lib.folders(); };
  h.hear = [this](const std::string& path) { hearFile(path); };
  h.hush = [this] { if (fArr) fArr->engine().previewStop(); };
  h.listen = [this] { return fFrame->prefs.flag("browser.listen"); };
  h.setListen = [this, B](bool on) { fFrame->prefs.set("browser.listen", frame::Json(on)); B->setListen(on); };
  h.addAudio = [this](const std::string& path) {
    song::Song* S = fArr->song();
    if (!S) { fUi.notify("Open a song first", 2); return; }
    placeSound(path, fArr->selTrack, fArr->cursor(), false);
  };
  h.addTracks = [this](const std::string& song, const std::vector<std::string>& ids) { placeTracks(song, ids, -1); };
  h.drag = [this](const places::Drag& d, int phase, SkPoint win) { placesDrag(d, phase, win); };
  h.openSong = [this](const std::string& path) { if (fFrame->openProject) fFrame->openProject(path); };
  h.toSamples = [this, F](const std::string& dir) {
    const int n = F->lib.addFolder(dir);
    fUi.notify(n ? std::to_string(n) + " sound" + (n == 1 ? "" : "s") + " of this folder are in your samples now" : "There is no sound in this folder", n ? 1 : 0);
  };
  h.pickFolder = [F](std::function<void(const std::string&)> done) { F->sampleHost.pickFolder(std::move(done)); };
  h.instName = [](const std::string& type) {
    const dev::DeviceDef* d = dev::Catalog::get().inst(type);
    return d ? d->name : type;
  };
  h.state = [this] { return fFrame->prefs.text("browser.files"); };
  h.saveState = [this](const std::string& s) { fFrame->prefs.set("browser.files", frame::Json(s)); };
  auto page = std::make_unique<places::FilesPage>(fPlaces->scan, std::move(h));
  places::FilesPage* P = fPlaces->page = page.get();
  B->setFilesView(std::move(page), [P] { P->shown(); });
  B->filesSearch = [P] { return P->searchField(); };
}

void AppCore::dropBrowserFiles() {
  if (!fPlaces) return;
  if (fPlaces->mark) fUi.closeLayer(fPlaces->mark);
  fPlaces->mark = nullptr;
  fDevices->browser()->dropFilesView();  // the page goes before the reader it points into
  fPlaces->page = nullptr;
  fPlaces.reset();
}

places::FilesPage* AppCore::filesPage() const { return fPlaces ? fPlaces->page : nullptr; }
places::Scanner* AppCore::placesScanner() const { return fPlaces ? &fPlaces->scan : nullptr; }

// a sound as a clip: on an audio track where it was dropped, under any other track on an audio track of its own
bool AppCore::placeSound(const std::string& path, int track, double beat, bool livePage) {
  song::Song* S = fArr->song();
  if (!S) return false;
  std::string err, name = stemOf(path);
  if (livePage) {
    if (fFiles2->placeAudioAt(path, track, beat, err, true)) return true;
    fUi.notify("The sound could not be added" + (err.empty() ? std::string() : ": " + err), 3);
    return false;
  }
  files::Pcm p;
  if (!fFiles2->readForSong(path, p, err) || p.L.empty()) { fUi.notify("The sound could not be read" + (err.empty() ? std::string() : ": " + err), 3); return false; }
  const std::string buf = S->addAudio(p.L, p.R, p.sr, err);
  if (buf.empty()) { fUi.notify("The sound could not be added" + (err.empty() ? std::string() : ": " + err), 3); return false; }
  const int n = (int)S->tracks.size();
  const bool own = track >= 0 && track < n && S->tracks[(size_t)track].kind == "audio";
  int t = -1;
  const std::string id = own || track < 0 || track >= n ? S->addAudioClip(own ? track : -1, buf, beat, name, &t)
                                                        : S->addAudioTrack(track, name, buf, beat, name, "Add audio", &t);
  if (id.empty()) { fUi.notify("The clip could not be added", 3); return false; }
  fArr->selTrack = t;
  fArr->edited(true);
  return true;
}

bool AppCore::placeTracks(const std::string& song, const std::vector<std::string>& ids, int at) {
  if (!fArr->song()) { fUi.notify("Open a song first", 2); return false; }
  std::string err;
  const std::string from = stemOf(song);
  const int n = trackpresets::addFromSong(*this, song, ids, at, err);
  if (!n) { fUi.notify("The tracks of " + from + " could not be added" + (err.empty() ? std::string() : ": " + err), 3); return false; }
  const song::Song* S = fArr->song();
  const int sel = fArr->selTrack;
  const std::string first = sel >= 0 && sel < (int)S->tracks.size() ? S->tracks[(size_t)sel].name : std::string("A track");
  fUi.notify(n == 1 ? first + " came in from " + from : std::to_string(n) + " tracks came in from " + from, 1);
  return true;
}

void AppCore::soundDrag(const std::string& path, const std::string& name, int phase, SkPoint win) {
  places::Drag d;
  d.kind = places::Drag::Audio;
  d.path = path;
  d.name = name;
  d.color = 0xff46a758;
  placesDrag(d, phase, win);
}

void AppCore::placesDrag(const places::Drag& d, int phase, SkPoint win) {
  if (!fPlaces) return;
  Places& P = *fPlaces;
  auto end = [&] { if (P.mark) fUi.closeLayer(P.mark); P.mark = nullptr; };
  song::Song* S = fArr ? fArr->song() : nullptr;
  if (phase == 3 || !S) { end(); return; }
  Landing L;
  ui::ArrTimeline* tl = fArr->timeline();
  const ui::View* at = fUi.viewUnder(win, P.mark);
  const bool mixer = fArr->mixer() && !fArr->mixer()->hidden();
  if (tl && !fArr->hidden() && !tl->hidden() && !mixer && under(at, fArr)) {
    const SkRect t = tl->winRect(), h = fArr->headers()->winRect();
    const auto& V = fArr->view();
    const int n = (int)S->tracks.size();
    const float yc = win.y() - t.top() + V.y0;
    const bool rows = win.y() >= t.top() && win.y() < t.bottom() && win.x() >= h.left() && win.x() < t.right();
    if (d.kind == places::Drag::Audio && rows) {
      midiwin::Hub::DropSpot s;
      if (midiwin::hub().dropAt) s = midiwin::hub().dropAt(win);
      if (s.ok) {
        L.ok = true;
        L.track = s.track;
        L.live = s.page >= 0;
        L.beat = L.live ? s.page : s.beat;
        L.mark = s.row;
        if (L.live) L.mark = SkRect::MakeLTRB(std::max(t.left(), win.x() - 40), s.row.top(), std::min(t.right(), win.x() + 40), s.row.bottom());
        const song::Track& T = S->tracks[(size_t)s.track];
        L.where = L.live ? "on the Live page" : T.kind == "audio" ? "on " + T.name : "on a new audio track under " + T.name;
      } else if (fArr->trackAtY(yc) < 0 && win.x() >= t.left() && yc < fArr->masterTop()) {  // below the last track: a new one
        double b = V.x0 + (win.x() - t.left()) / V.ppb;
        if (const double q = fArr->snapStep(); q > 0) b = std::round(b / q) * q;
        L.ok = L.line = true;
        L.beat = std::max(0.0, b);
        const float y = t.top() + fArr->rowTop(n) - V.y0, x = t.left() + (float)((L.beat - V.x0) * V.ppb);
        L.mark = SkRect::MakeLTRB(std::max(t.left(), x), y - 1.5f, t.right(), y + 1.5f);
        L.where = "on a new track";
      }
    } else if (d.kind == places::Drag::Tracks && rows && yc < fArr->masterTop()) {
      int ret = n;
      while (ret > 0 && S->tracks[(size_t)ret - 1].kind == "return") --ret;
      int i = fArr->trackAtY(yc), to = ret;
      if (i >= 0) {
        to = yc < (fArr->rowTop(i) + fArr->rowTop(i + 1)) / 2 ? i : i + 1;
        while (to < n && S->tracks[(size_t)to].hidden) ++to;  // not into a folded group
      }
      to = std::min(to, ret);
      L.ok = L.line = true;
      L.track = to;
      const std::string grp = to < ret ? S->tracks[(size_t)to].grp : std::string();
      const int g = grp.empty() ? -1 : S->trackIndex(grp);
      if (g >= 0) L.where = "into " + S->tracks[(size_t)g].name;
      const float y = std::clamp(t.top() + fArr->rowTop(to) - V.y0, t.top() + 1.5f, t.bottom() - 1.5f);
      L.mark = SkRect::MakeLTRB(h.left() + (g >= 0 ? 14.f * S->tracks[(size_t)to].depth : 0.f), y - 1.5f, t.right(), y + 1.5f);
    }
  }
  if (phase == 2) {
    end();
    if (!L.ok) return;
    if (d.kind == places::Drag::Audio && d.fetch) {  // it comes from Splice first; by then the tracks may have moved
      const std::string id = L.track >= 0 ? S->tracks[(size_t)L.track].id : std::string();
      d.fetch(win, [this, S, id, L](const std::string& path) {
        song::Song* now = fArr ? fArr->song() : nullptr;
        const int t = now == S && !id.empty() ? now->trackIndex(id) : -1;
        if (now == S && (id.empty() || t >= 0)) placeSound(path, t, L.beat, L.live);
        else fUi.notify("The sound is on this computer now. Its place in the song is gone, so drag it in again from the Splice tab", 0);
      });
    } else if (d.kind == places::Drag::Audio) placeSound(d.path, L.track, L.beat, L.live);
    else placeTracks(d.path, d.tracks, L.track);
    return;
  }
  std::string text = d.name;
  if (d.kind == places::Drag::Tracks) {
    if (d.tracks.empty()) text = (d.count > 0 ? "All " + std::to_string(d.count) + " tracks of " : "All tracks of ") + d.name;
    else text = d.name + (d.count > 1 ? " + " + std::to_string(d.count - 1) + (d.count == 2 ? " track" : " tracks") : std::string()) + " \xC2\xB7 from " + d.from;
  }
  if (L.ok && !L.where.empty()) text += " \xC2\xB7 " + L.where;
  if (!P.mark) {
    auto m = std::make_unique<dev::DragMark>();
    m->width(fUi.size().width() - 2 * dev::DragMark::kEdge).height(fUi.size().height() - 2 * dev::DragMark::kEdge);
    P.mark = static_cast<dev::DragMark*>(fUi.openLayer(std::move(m), {0, 0}, false, false));
  }
  P.mark->show(win, L.mark, L.line, d.color, text);
}

}  // namespace fn
