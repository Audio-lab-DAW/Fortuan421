// Fortuan Native (task NGP samples): app wiring (see install.h).
#include "samples/install.h"

#include "frame/settings.h"

#include "mixer/mixer.h"
#include "timing/auto_warp.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <map>

namespace fn::smp {

namespace {
double wallNow() {
  return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
SoundSearch::Setup soundSetup(frame::AppFrame& f) {
  SoundSearch::Setup s;
  s.models = f.host().settingsDir() + "/models";
  s.platform = f.info.platform;
  s.http = ai::makePlatformHttp();
  s.wake = [h = &f.host()] { h->wakeFromThread(); };
  s.keep = [p = &f.prefs](bool on) { p->set(kSoundSearchPref, frame::Json(on)); };
  return s;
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
std::string ArrangeSampleHost::intoSong(const Sample& s, std::string* why, Pcm* sound) {
  song::Song* S = fArr ? fArr->song() : nullptr;
  if (!S) { if (why) *why = "Open a song first"; return ""; }
  Pcm p;
  std::string err;
  if (!decodeFile(s.path, p, 3600, &err) || p.L.empty()) { if (why) *why = "Could not read " + s.name + (err.empty() ? "" : ": " + err); return ""; }
  std::string buf = S->addAudio(p.L, p.ch > 1 ? p.R : std::vector<float>(), p.sr, err);
  if (buf.empty() && why) *why = "Could not add " + s.name + ": " + err;
  if (sound) *sound = std::move(p);
  return buf;
}

bool ArrangeSampleHost::toSampler(const Sample& s, std::string* why) {
  const std::string buf = intoSong(s, why);
  return !buf.empty() && fArr->sampleToSampler && fArr->sampleToSampler(s.name, buf);
}

bool ArrangeSampleHost::insert(const Sample& s, std::string* why) {
  // task NGP2: on the selected track at the playhead
  Pcm p;
  const std::string buf = intoSong(s, why, &p);
  if (buf.empty()) return false;
  song::Song* S = fArr->song();
  int t = -1;
  const size_t steps = S->history().undoSteps().size();
  const std::string id = S->addAudioClip(fArr->selTrack, buf, fArr->cursor(), s.name, &t);
  if (id.empty()) { if (why) *why = "The clip could not be added"; return false; }
  if (fArr->autoWarp) timing::warpNewClip(*S, id, p.L.data(), p.ch > 1 ? p.R.data() : nullptr, p.L.size(), p.sr, s.name, steps);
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
    ClipTrackInfo i;
    i.id = t.id;
    i.name = t.name;
    i.color = t.color;
    if (!t.group) for (auto& c : t.clips) i.clips.push_back({c.start, c.len});
    v.push_back(std::move(i));
  }
  return v;
}

double ArrangeClipHost::songBeats() {
  song::Song* S = fArr ? fArr->song() : nullptr;
  return S ? S->endBeat : 64;
}

std::vector<ClipWaveCell> ArrangeClipHost::wave() {  // the Master row's levels: heard while it played, else worked out from the clips
  std::vector<ClipWaveCell> v;
  song::Song* S = fArr ? fArr->song() : nullptr;
  if (!S) return v;
  ui::MasterMap& m = fArr->master;
  m.update(*S);
  const float g = (float)ui::masterGainOf(*S);
  v.resize((size_t)m.cells());
  for (int i = 0; i < m.cells(); ++i) v[i] = {m.cell(i).pk * g, m.state(i) != ui::MasterMap::Estimated};
  return v;
}

std::string ArrangeClipHost::clock(double beat) {
  song::Song* S = fArr ? fArr->song() : nullptr;
  const int d = S ? (int)std::lround(10 * std::max(0.0, S->tempo.secOf(beat))) : 0;  // tenths, so 59.97 is 1:00.0
  char s[32];
  std::snprintf(s, sizeof s, "%d:%02d.%d", d / 600, d / 10 % 60, d % 10);
  return s;
}

void ArrangeClipHost::locate(double beat) { if (fArr) fArr->locate(beat); }

void ArrangeClipHost::go(const ClipPlace& p) {
  song::Song* S = fArr ? fArr->song() : nullptr;
  if (!S) return;
  const double bar = fLog.bars.barStart(p.bar - 1);
  fArr->locate(bar);
  ui::ArrView& V = fArr->view();
  const double shown = fArr->timelineWidth() / V.ppb;
  if (p.beat < V.x0 || p.beat > V.x0 + shown * 0.85) V.x0 = std::max(0.0, bar - shown * 0.25);
  const int t = p.track == "@master" ? -1 : S->trackIndex(p.track);
  if (t >= 0) {
    fArr->sel.clear();
    for (auto& c : S->tracks[t].clips) if (!c.mute && c.start <= p.beat && c.start + c.len > p.beat) { fArr->sel = {c.id}; break; }
  }
  fArr->viewChanged();
  if (t >= 0) fArr->showRow(t);
  if (t >= 0 || p.track == "@master") fArr->showInMixer(t);  // opens it, scrolls to the channel and frames it for a moment
}

SkRect ArrangeClipHost::shown(const ClipPlace& p) {
  song::Song* S = fArr ? fArr->song() : nullptr;
  const int t = !S || p.track == "@master" ? -1 : S->trackIndex(p.track);
  if (!S || (t < 0 && p.track != "@master") || !fArr->mixer() || fArr->mixer()->hidden()) return SkRect::MakeEmpty();
  return fArr->mixer()->stripRect(t);
}

void ArrangeClipHost::why(const ClipPlace& p) {
  fLog.choose(p.track, p.bar);
  if (fArr && fArr->runCmd) fArr->runCmd("ni.clipExplain");
}

// ---- the feature
SamplesFeature::SamplesFeature(frame::AppFrame& f, ui::Window& w, ui::ArrangeScreen* arr)
    : lib(f.prefs.dir().empty() ? "" : f.prefs.dir() + "/samples.json"), sound(lib, soundSetup(f)), sampleHost(f.host(), arr), clipHost(arr, clipLog), fWin(w), fArr(arr) {
  setHidden(true);
  lib.load();
  lib.startIdle([this] {
    // playing as the meter hook last saw it; a hook that went quiet for 1.5 s means the transport stopped
    return playing.load() && wallNow() - lastTick.load() < 1.5;
  });
  f.prefs.define(kSoundSearchPref, frame::Json(false));
  if (f.prefs.flag(kSoundSearchPref)) sound.start();
  f.prefs.observe([this, p = &f.prefs](const std::string& id) {  // the switch in Settings, a reset, a restored backup
    if (id == kSoundSearchPref && p->flag(id) != sound.on()) p->flag(id) ? sound.enable() : sound.disable();
  });
  frame::settingNotes()[kSoundSearchPref] = [this]() -> std::string {
    const std::string what = "Finds samples that sound like what you type";
    if (sound.state() == SoundSearch::State::Failed) return what + ". It failed: " + sound.error();
    const int mb = (int)std::lround(sound.downloadMb());
    return mb < 1 ? what : what + ". Downloads " + std::to_string(mb) + " MB once";
  };
  clipLog.onClear = [this] { marks(); };
  if (arr) arr->onMeters = [this](double beat, bool pl, const std::vector<std::pair<std::string, song::Meter>>* m) { meters(beat, pl, m); };
}

SamplesFeature::~SamplesFeature() {
  frame::settingNotes().erase(kSoundSearchPref);
  lib.stopIdle();
}  // the arrangement (and its hook) may already be gone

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

// the clip log's places as red ticks on the arrangement's clips, the master's ("@master") in the Map; only looked at again when the log changed
void SamplesFeature::marks() {
  if (!fArr || clipLog.version() == fMarksAt) return;
  fMarksAt = clipLog.version();
  std::map<std::string, std::vector<double>> o;
  for (const ClipPlace& p : clipLog.places()) o[p.track].push_back(p.firstBeat);
  for (auto& [id, b] : o) std::sort(b.begin(), b.end());
  fArr->setOvers(std::move(o));
}

ui::View* SamplesFeature::openBrowser(SampleBrowser** out) { return openSampleBrowser(fWin, lib, sampleHost, out, &sound); }
ui::View* SamplesFeature::openClips() {  // one window: asked for again it comes to the front
  if (fClips && fWin.hasLayer(fClips)) fWin.raise(fClips);
  else fClips = openClipLog(fWin, clipLog, clipHost);
  return fClips;
}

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
