// Fortuan Native (task NGP samples): app wiring (see install.h).
#include "samples/install.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <map>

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

bool ArrangeSampleHost::preview(const Sample& s, double rate, std::string* why) {
  // task NGP2: 421Thalamus's preview voice (past the meters, also while the song stands); at most 60 s are read
  if (!fArr) { if (why) *why = "No arrangement"; return false; }
  Pcm p;
  std::string err;
  if (!decodeFile(s.path, p, 60, &err) || p.L.empty()) { if (why) *why = "Could not read " + s.name + (err.empty() ? "" : ": " + err); return false; }
  song::Engine& e = fArr->engine();
  e.previewStop();  // one preview at a time from the browser: a new pick cuts the last one
  e.preview(p.L, p.ch > 1 ? p.R : std::vector<float>(), p.sr * (rate > 0 ? rate : 1.0));
  if (why) *why = "Preview: " + s.name;
  return true;
}

void ArrangeSampleHost::stopPreview() {
  if (fArr) fArr->engine().previewStop();
}

// the sample's sound in the song (saved in the .421 at the next save); "" + why when it cannot
std::string ArrangeSampleHost::intoSong(const Sample& s, std::string* why) {
  song::Song* S = fArr ? fArr->song() : nullptr;
  if (!S) { if (why) *why = "Open a song first"; return ""; }
  Pcm p;
  std::string err;
  if (!decodeFile(s.path, p, 3600, &err) || p.L.empty()) { if (why) *why = "Could not read " + s.name + (err.empty() ? "" : ": " + err); return ""; }
  std::string buf = S->addAudio(p.L, p.ch > 1 ? p.R : std::vector<float>(), p.sr, err);
  if (buf.empty() && why) *why = "Could not add " + s.name + ": " + err;
  return buf;
}

bool ArrangeSampleHost::toSampler(const Sample& s, std::string* why) {
  const std::string buf = intoSong(s, why);
  return !buf.empty() && fArr->sampleToSampler && fArr->sampleToSampler(s.name, buf);
}

bool ArrangeSampleHost::insert(const Sample& s, std::string* why) {
  // task NGP2: on the selected track at the playhead
  const std::string buf = intoSong(s, why);
  if (buf.empty()) return false;
  song::Song* S = fArr->song();
  int t = -1;
  if (S->addAudioClip(fArr->selTrack, buf, fArr->cursor(), s.name, &t).empty()) { if (why) *why = "The clip could not be added"; return false; }
  fArr->selTrack = t;
  fArr->edited(true);
  if (why) *why = s.name + " added to " + (t >= 0 && t < (int)S->tracks.size() ? S->tracks[t].name : std::string("a new track"));
  return true;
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
  clipLog.onClear = [this] { marks(); };
  if (arr) arr->onMeters = [this](double beat, bool pl, const std::vector<std::pair<std::string, song::Meter>>* m) { meters(beat, pl, m); };
}

SamplesFeature::~SamplesFeature() { lib.stopIdle(); }  // the arrangement (and its hook) may already be gone

void SamplesFeature::meters(double beat, bool pl, const std::vector<std::pair<std::string, song::Meter>>* m) {
  playing = pl;
  lastTick = wallNow();
  if (!m || !pl) return;
  if (fArr && fArr->songsOpened() != fLogOf) {  // another song: its own log
    if (fLogOf) clipLog.clear();
    fLogOf = fArr->songsOpened();
  }
  if (const song::Song* S = fArr ? fArr->song() : nullptr; S && (S != fBarsOf || S->version != fBarsAt)) { fBarsOf = S; fBarsAt = S->version; clipLog.bars = S->sigs; }
  for (auto& [id, v] : *m) clipLog.feed(id, std::max(v.l, v.r), beat);
  marks();
}

// the clip log's places as red ticks on the arrangement's clips; only looked at again when the log changed
void SamplesFeature::marks() {
  if (!fArr || clipLog.version() == fMarksAt) return;
  fMarksAt = clipLog.version();
  std::map<std::string, std::vector<double>> o;
  for (const ClipPlace& p : clipLog.places()) if (p.track != "@master") o[p.track].push_back(p.firstBeat);
  for (auto& [id, b] : o) std::sort(b.begin(), b.end());
  fArr->setOvers(std::move(o));
}

ui::View* SamplesFeature::openBrowser(SampleBrowser** out) { return openSampleBrowser(fWin, lib, sampleHost, out); }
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
