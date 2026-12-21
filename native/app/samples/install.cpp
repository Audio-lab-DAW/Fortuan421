// Fortuan Native (task NGP samples): app wiring (see install.h).
#include "samples/install.h"

#include <chrono>
#include <filesystem>

namespace fn::smp {

namespace {
double wallNow() {
  return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
}  // namespace

// ---- the song as the sample screens see it
SongInfo ArrangeSampleHost::song() {
  SongInfo s;
  song::Song* S = fArr ? fArr->song() : nullptr;
  if (!S) return s;
  std::vector<std::pair<int, double>> notes;
  for (auto& t : S->tracks)
    for (auto& c : t.clips)
      if (c.midi && !c.mute)
        for (auto& n : c.notes) notes.push_back({n.p, n.l});
  return songKeyFromNotes(notes, S->bpm);
}

bool ArrangeSampleHost::preview(const Sample&, double, std::string* why) {
  // 421Thalamus has no preview voice (no command plays a file outside the song); stage 8+ will add one.
  if (why) *why = "Preview needs a preview voice in 421Thalamus (not there yet)";
  return false;
}

bool ArrangeSampleHost::insert(const Sample&, std::string* why) {
  // song::Song reads audio only from the .421's own parts; it cannot take in a new audio file yet.
  if (why) *why = "Adding a sample to a track needs audio import in the song (not there yet)";
  return false;
}

void ArrangeSampleHost::pickFolder(std::function<void(const std::string&)> done) {
  fHost.openFileDialog([done](std::vector<std::string> p) {
    if (p.empty()) return done("");
    std::error_code ec;
    std::filesystem::path path(std::u8string(p[0].begin(), p[0].end()));
    if (!std::filesystem::is_directory(path, ec)) path = path.parent_path();  // a file picked: its folder
    auto u = path.u8string();
    done(std::string(u.begin(), u.end()));
  });
}

// ---- the song as Where it clipped sees it
std::vector<ClipTrackInfo> ArrangeClipHost::tracks() {
  std::vector<ClipTrackInfo> v;
  song::Song* S = fArr ? fArr->song() : nullptr;
  if (!S) return v;
  for (auto& t : S->tracks) {
    if (t.group) continue;
    ClipTrackInfo i;
    i.id = t.id;
    i.name = t.name;
    i.color = t.color;
    for (auto& c : t.clips) i.clips.push_back({c.start, c.len});
    v.push_back(std::move(i));
  }
  return v;
}

double ArrangeClipHost::songBeats() {
  song::Song* S = fArr ? fArr->song() : nullptr;
  return S ? S->endBeat : 64;
}

void ArrangeClipHost::locate(const std::string& track, double beat) {
  if (!fArr) return;
  fArr->locate(beat);
  if (song::Song* S = fArr->song()) {
    int i = S->trackIndex(track);
    if (i >= 0) { fArr->selTrack = i; fArr->viewChanged(); }
  }
  // stage 8 (Mixer) can open the Mixer and flash the strip here
}

// ---- the feature
SamplesFeature::SamplesFeature(frame::AppFrame& f, ui::Window& w, ui::ArrangeScreen* arr)
    : lib(f.prefs.dir().empty() ? "" : f.prefs.dir() + "/samples.json"), sampleHost(f.host(), arr), clipHost(arr), fWin(w), fArr(arr) {
  setHidden(true);
  lib.load();
  lib.startIdle([this] {
    // playing as the meter hook last saw it; a hook that went quiet for 1.5 s means the transport stopped
    return playing.load() && wallNow() - lastTick.load() < 1.5;
  });
  if (arr) arr->onMeters = [this](double beat, bool pl, const std::vector<std::pair<std::string, song::Meter>>* m) { meters(beat, pl, m); };
}

SamplesFeature::~SamplesFeature() { lib.stopIdle(); }  // the arrangement (and its hook) may already be gone

void SamplesFeature::meters(double beat, bool pl, const std::vector<std::pair<std::string, song::Meter>>* m) {
  playing = pl;
  lastTick = wallNow();
  if (!m || !pl) return;
  for (auto& [id, v] : *m) clipLog.feed(id, std::max(v.l, v.r), beat);
}

ui::View* SamplesFeature::openBrowser() { return openSampleBrowser(fWin, lib, sampleHost); }
ui::View* SamplesFeature::openClips() { return openClipLog(fWin, clipLog, clipHost); }

SamplesFeature* installSamples(frame::AppFrame& f, ui::Window& w, ui::ArrangeScreen* arr) {
  if (!w.root()) return nullptr;
  auto* s = w.root()->add<SamplesFeature>(f, w, arr);
  auto C = [&f](const char* id, const char* title, const char* group, std::function<void()> run, const char* kw) {
    frame::CommandDef d;
    d.id = id;
    d.title = title;
    d.group = group;
    d.run = std::move(run);
    d.keywords = kw;
    f.cmds.add(std::move(d));
  };
  C("smp.panel", "Sample browser…", "View", [s] { s->openBrowser(); }, "samples library loops one-shots find similar fits this song");
  C("smp.addFolder", "Add a sample folder…", "File", [s] {
      s->sampleHost.pickFolder([s](const std::string& d) {
        if (d.empty()) return;
        int n = s->lib.addFolder(d);
        s->window()->notify("Sample folder added: " + std::to_string(n) + " sounds", 1);
      });
    }, "samples library import");
  C("smp.rescan", "Look for new samples", "File", [s] { s->lib.rescan(); }, "samples rescan folders");
  C("mix.whereClipped", "Where it clipped…", "View", [s] { s->openClips(); }, "clipping overs clip log red over 0 dB");
  C("mix.clearClips", "Clear the clip log", "Edit", [s] { s->clipLog.clear(); }, "clipping overs where it clipped");
  return s;
}

}  // namespace fn::smp
