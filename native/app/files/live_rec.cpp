// Fortuan Native: see live_rec.h.
#include "files/live_rec.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <thread>

#include "arrange/arrange.h"
#include "arrange/takes.h"
#include "core/ui/view.h"
#include "edits.h"
#include "files/files.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "pianoroll/piano_roll.h"
#include "song/engine.h"
#include "song/live_play.h"
#include "song/song.h"

namespace fn::song { std::string flacBytes(const std::vector<float>& L, const std::vector<float>& R, double sr, int bits = 24); }

namespace fn::files {
namespace fs = std::filesystem;
using frame::Json;

namespace {
constexpr double kAhead = 0.45;    // seconds before a round ends its layer is written, so that the next round has it from the first beat
constexpr double kSettle = 0.2;    // seconds after it: the last sound has come in
constexpr double kSoon = 0.12;     // beats: a key pressed so little before a round belongs to its first beat
constexpr float kQuiet = 0.0016f;  // -56 dB: below that a round was silent
std::string quoted(const std::string& s) { return Json(s).dump(); }
bool has(const std::vector<std::string>& v, const std::string& x) { return std::find(v.begin(), v.end(), x) != v.end(); }
}  // namespace

struct LiveRecorder::Job {
  std::thread thread;
  std::atomic<bool> ready{false};
  std::vector<Slice> out;
  std::function<void(std::vector<Slice>&)> done;
  ~Job() { if (thread.joinable()) thread.join(); }
};

LiveRecorder::LiveRecorder(FileServices& f, ui::Window& win, frame::AppFrame& frame, ui::ArrangeScreen& arr) : fF(f), fWin(win), fFrame(frame), fArr(arr) {
  // the macros, the XY pad and the Fill of the parts (arrange/part_hands.cpp): what a hand moves is written down like a knob
  fArr.onPartHand = [this](const std::string& pid, double v, int phase) {
    if (!fArr.livePlay().on() || !fArr.playing()) return;
    const bool fill = fArr.fillOn();
    if (fill && phase == 0) fFill.insert(pid);
    else if (!fill && fFill.count(pid)) {  // the Fill was let go: its knobs go back
      if (phase != 2) return;
      fFill.erase(pid);
      phase = 4;
    }
    fArr.liveLog.turned(pid, v, phase);
  };
}
LiveRecorder::~LiveRecorder() { fArr.onPartHand = nullptr; }

bool LiveRecorder::song() const { return fArr.song() && fArr.song() == fSong; }
double LiveRecorder::tickNow() const { return fArr.liveLog.log.end; }
double LiveRecorder::perTick(double rate) const { return rate * 60 / fArr.song()->tempo.first(); }

void LiveRecorder::changed() {
  ui::ArrangeScreen::LiveRec& r = fArr.liveRec;
  const song::LiveLog& log = fArr.liveLog.log;
  r.take = fTake;
  r.layers = fLayers;
  r.layerCount = fCount;
  r.seconds = fTake && fHeard && !log.empty() && song() ? std::max(0.0, log.end - (fT0 < 0 ? log.begin() : fT0)) * 60 / fArr.song()->tempo.first() : 0;
  if (fArr.onParts) fArr.onParts();
  fArr.livePartsChanged();
  fArr.frameStateChanged();
}
double LiveRecorder::seconds() const { return (tickNow() - fT0) * 60 / fArr.song()->tempo.first(); }

// ------------------------------------------------------------------------------------------------ what you press

void LiveRecorder::toggle() {
  if (on()) { stop(); return; }
  const std::string to = fFrame.prefs.text("live.recordTo");
  if (to == "song") begin(true, false);
  else if (to == "part") begin(false, true);
  else begin(fArr.armedTracks().empty(), !fArr.armedTracks().empty());
}

void LiveRecorder::toggleTake() {
  if (fStarting || fEnding) return;
  if (!fTake) { begin(true, false); return; }
  if (!fLayers) { stop(); return; }
  fT1 = tickNow();  // the layers go on
  finishTake({});
  fTake = false;
  changed();
}

void LiveRecorder::toggleLayers() {
  if (fStarting || fEnding) return;
  if (!fLayers) { begin(false, true); return; }
  stop();
}

void LiveRecorder::begin(bool take, bool layers) {
  song::Song* s = fArr.song();
  if (!s) { fWin.notify("Open a song first", 2); return; }
  if (!on() && fF.recording()) { fWin.notify("A recording is running already. End it first.", 1); return; }
  song::LivePlay& L = fArr.livePlay();
  if (layers && fOwn) { fWin.notify("What you play goes into the new song already. End that recording first.", 1); return; }
  std::vector<std::string> audio, notes;
  auto add = [&](int ti) {
    const song::Track& t = s->tracks[(size_t)ti];
    if (fF.onAudioTrack(ti)) audio.push_back(t.id);
    else if (!t.bus && !t.group) notes.push_back(t.id);
  };
  const bool own = take && !layers && !fLayers && fFrame.prefs.text("live.recordTo") == "song";
  if (layers || own) {
    for (int i = 0; i < (int)s->tracks.size(); ++i) if (fArr.armed(s->tracks[(size_t)i].id)) add(i);
    if (layers && audio.empty() && notes.empty() && fArr.selTrack >= 0 && fArr.selTrack < (int)s->tracks.size()) add(fArr.selTrack);
    if (layers && audio.empty() && notes.empty()) { fWin.notify("Arm a track first: what you play on it goes into the part, one layer a round", 0); return; }
  }
  if (!on()) {
    fSong = s;
    fHeard = false;
    fCount = 0;
    fParts.clear();
    fErr.clear();
    fPlayed.clear();
    fRound.clear();
    fOver.clear();
    fStart.clear();
    fFinal.clear();
    fAudio.clear();
    fNotes.clear();
    fOwn = fSound = fBusy = false;
  }
  if (!L.on()) L.setOn(true, fArr.playing() ? fArr.beatNow() : fArr.cursor());
  const double t = fArr.playing() && !fArr.liveLog.log.empty() ? tickNow() : -1;
  if (take) { fTake = true; fT0 = t; }
  if (layers) { fLayers = true; fFrom = t; }
  if (layers || own) { fAudio = audio; fNotes = notes; fOwn = own && !(audio.empty() && notes.empty()); }
  if ((layers || own) && !audio.empty()) {
    song::Engine& e = fArr.engine();
    std::string list;
    for (const std::string& id : audio) list += std::string(list.empty() ? "" : ",") + "{\"id\":" + quoted(id) + ",\"ch\":" + inputChannels(fF.trackInput(s->trackIndex(id))) + "}";
    const std::string dir = (s->audioDir().empty() ? fs::temp_directory_path().string() : fs::path(s->audioDir()).parent_path().string()) + "/takes";
    std::error_code ec;
    fs::create_directories(dir, ec);
    fStarting = true;
    e.refreshLatency();
    e.recordInput = fFrame.prefs.text("audio.input");
    changed();
    e.recordStart("[" + list + "]", dir, [this](bool ok, std::string res) {
      fStarting = false;
      if (ok) fSound = true;
      else {
        fAudio.clear();
        fWin.notify((fNotes.empty() ? "What you play is not recorded. " : "Only notes are recorded. The input did not start: ") + recordProblem(res), 3);
        if (fNotes.empty()) { fLayers = fOwn = false; if (!fTake) { fF.recChanged(); changed(); return; } }
      }
      go();
    });
    return;
  }
  go();
}

void LiveRecorder::go() {
  if (!song()) { fTake = fLayers = false; return; }
  if (!fArr.playing()) fArr.play(fArr.livePlay().partStart());  // the part from its beginning, with the count-in
  fF.recChanged();
  changed();
  const std::string key = fFrame.cmds.keyText("transport.record"), end = key.empty() ? "" : " Press " + key + " again to stop.";
  fWin.notify(fTake && fLayers ? "Recording a new song, and layers into the part." + end
              : fTake          ? "Recording: the parts as you play them become a new song." + end
                               : "Recording into the part, one layer a round. Undo takes the last one away." + end, 2);
  fWin.wakeAt(fF.tickView(), fWin.now() + 0.05);
}

void LiveRecorder::keep() {
  if (!fArr.song()) { fWin.notify("Open a song first", 2); return; }
  const song::LiveLog& log = fArr.liveLog.log;
  if (log.empty()) { fWin.notify("Play some parts in Live first. What you played can then be kept as a song", 0); return; }
  const song::LiveTake t = song::makeTake(log, log.begin(), log.end);
  if (!t.root.isObj() || !onTake) { fWin.notify("There is nothing to keep yet", 0); return; }
  onTake(t.root);
}

// ------------------------------------------------------------------------------------------------ notes

bool LiveRecorder::note(const std::string& track, int p, double v, bool down, double beat) {
  if (!(fLayers || fOwn) || fEnding || !song() || !has(fNotes, track)) return false;
  const double now = std::max(tickNow(), fArr.engine().liveNow().tick);
  double t = std::isfinite(beat) ? fArr.liveLog.log.tickOf(beat, now + 0.05) : -1;
  if (t < 0 || now - t > 2) t = now;  // a part this frame has not seen yet
  for (auto it = fPlayed.rbegin(); it != fPlayed.rend(); ++it) if (it->t1 < 0 && it->p == p && it->track == track) { it->t1 = std::max(t, it->t0 + 1 / 64.0); break; }
  if (down) fPlayed.push_back({track, p, v, t, -1});
  return true;
}

// ------------------------------------------------------------------------------------------------ rounds

LiveRecorder::Round LiveRecorder::now(const std::string& held) const {
  const song::LiveLog& log = fArr.liveLog.log;
  Round r;
  r.held = held;
  std::string part;
  if (held.empty()) {
    int i = 0;
    log.placeAt(log.end, &r.t0, &i);
    const auto& s = log.main[(size_t)i];
    r.a = s.a; r.b = s.b; r.la = s.la; r.lb = s.lb;
    part = s.part;
  } else
    for (const auto& h : log.held) if (h.track == held && h.t1 < 0) {
      const double n = std::max(1e-6, h.lb - h.la);
      r.a = h.a; r.b = h.b; r.la = h.la; r.lb = h.lb;
      r.t0 = h.base + std::floor((log.end - h.base) / n + 1e-9) * n;
      part = h.part;
    }
  r.t1 = r.t0 + r.lb - r.la;
  if (const int i = fArr.song()->partById(part); i >= 0) r.part = fArr.song()->sections[(size_t)i].name;
  return r;
}

std::vector<std::string> LiveRecorder::tracksOf(const std::vector<std::string>& in, const std::string& held) const {
  std::vector<std::string> r;
  for (const std::string& t : in) if (held.empty() ? !fArr.livePlay().held(t) : t == held) r.push_back(t);
  return r;
}

void LiveRecorder::rounds() {
  const song::LiveLog& log = fArr.liveLog.log;
  const double secs = 60 / fArr.song()->tempo.first();
  std::set<std::string> keys;
  for (const auto* v : {&fAudio, &fNotes}) for (const std::string& t : *v) keys.insert(fArr.livePlay().held(t) ? t : "");
  auto over = [&](Round r, double t1) {
    r.t1 = std::min(r.t1, t1);
    r.due = fWin.now() + kSettle;
    fOver.push_back(r);
  };
  for (auto it = fRound.begin(); it != fRound.end();) {
    if (keys.count(it->first)) { ++it; continue; }
    over(it->second, log.end);
    it = fRound.erase(it);
  }
  for (const std::string& k : keys) {
    const Round n = now(k);
    if (!(n.lb > n.la)) continue;
    auto it = fRound.find(k);
    if (it == fRound.end()) { fRound[k] = n; continue; }
    Round& r = it->second;
    if (std::fabs(n.t0 - r.t0) > 0.02 || std::fabs(n.a - r.a) > 1e-6) {
      over(r, k.empty() && log.main.back().t > r.t0 + 1e-6 ? log.main.back().t : log.end);
      r = n;
    } else if (!r.early && !fBusy && (r.t1 - log.end) * secs < kAhead && (r.lb - r.la) * secs > 1.5) {
      r.early = true;
      write(r, false);
    }
  }
}

void LiveRecorder::write(Round r, bool last) {
  // Record pressed again just after a round began: what was heard in that first beat is no layer
  const bool sliver = fEnding && fCount && !r.counted && r.t1 - r.t0 < 1 && r.lb - r.la > 2;
  const std::vector<std::string> audio = !sliver && (fSound || !fFinal.empty()) ? tracksOf(fAudio, r.held) : std::vector<std::string>();
  if (audio.empty()) { std::vector<Slice> none; place(r, last, none); return; }
  fBusy = true;
  const double t0 = std::max(r.t0, fFrom);
  auto got = [this, r, last, t0, audio](const Json& takes) {
    Json mine = Json::array();
    for (const Json& t : takes.a) if (has(audio, t.get("id"))) mine.push(t);
    read(mine, t0, last ? r.t1 : std::min(r.t1, tickNow()), [this, r, last](std::vector<Slice>& in) {
      fBusy = false;
      if (last && fFinal.empty() && r.tries < 6 && std::any_of(in.begin(), in.end(), [](const Slice& s) { return s.late; })) {  // a slow input: once more in a moment
        Round again = r;
        ++again.tries;
        again.due = fWin.now() + 0.15;
        fOver.insert(fOver.begin(), again);
        return;
      }
      place(r, last, in);
    });
  };
  if (!fFinal.empty()) {
    bool ok = false;
    const Json j = Json::parse("{" + fFinal + "}", &ok);
    got(ok && j.find("takes") ? *j.find("takes") : Json::array());
    return;
  }
  fArr.engine().recordNow([this, got](bool ok, std::string res) {
    if (!song()) { fBusy = false; return; }
    bool read = false;
    const Json j = Json::parse("{" + res + "}", &read);
    if (!ok) fErr = recordProblem(res);
    got(ok && read && j.find("takes") ? *j.find("takes") : Json::array());
  });
}

double LiveRecorder::fileStart(const std::string& path, double beat, double frames, double rate) {
  if (auto it = fStart.find(path); it != fStart.end()) return it->second;
  const song::LiveLog& log = fArr.liveLog.log;
  // where about it began, by how long it is; exactly there where the song stood at the beat it names
  const double about = std::max(tickNow(), log.end) - frames / perTick(rate);
  double best = about, least = 1e9;
  auto closest = [&](double place, double less) {
    for (double by = about + 2; by > about - 2;) {
      const double t = log.tickOf(place, by);
      if (t < 0) break;
      if (std::fabs(t - less - about) < least) { least = std::fabs(t - less - about); best = t - less; }
      by = std::min(by, t) - 1e-3;
    }
  };
  closest(beat, 0);
  const song::TempoMap& m = fArr.song()->tempo;
  for (const auto& s : log.main) if (beat < s.a && s.a - beat < 0.5) closest(s.a, s.la - m.line(beat));  // the first sound came in before the part did
  if (!log.empty() && beat <= 1e-9 && log.main.front().from == 0) closest(0, 0);
  return fStart[path] = best;
}

// the files' sound from tick t0 to t1, read and packed on another thread
void LiveRecorder::read(const Json& takes, double t0, double t1, std::function<void(std::vector<Slice>&)> done) {
  struct Want { std::string track, path; double t0, rate; long long f0, f1; bool late; };
  std::map<std::string, Want> want;
  for (const Json& t : takes.a) {
    const double rate = t.getNum("rate"), pre = t.getNum("pre"), frames = t.getNum("frames");
    if (!(rate > 0)) continue;
    const double k = perTick(rate), start = fileStart(t.get("path"), t.getNum("beat"), frames - pre, rate), z = start + (frames - pre) / k;
    if (z <= t0 || start >= t1) continue;
    const double a = std::max(t0, start);
    want[t.get("id")] = {t.get("id"), t.get("path"), a, rate, std::llround(pre + (a - start) * k), std::min((long long)frames, std::llround(pre + (t1 - start) * k)), z < t1 - 0.005 * rate / k};
  }
  if (want.empty()) { std::vector<Slice> none; done(none); return; }
  fJob = std::make_shared<Job>();
  fJob->done = std::move(done);
  std::vector<Want> list;
  for (auto& [id, w] : want) list.push_back(w);
  Job* j = fJob.get();
  j->thread = std::thread([j, list] {
    for (const Want& w : list) {
      Slice s;
      s.track = w.track;
      s.sr = w.rate;
      s.t0 = w.t0;
      s.late = w.late;
      const size_t n = (size_t)std::max(0LL, w.f1 - w.f0);
      std::vector<float> x(2 * n);
      if (std::FILE* f = std::fopen(w.path.c_str(), "rb")) {  // the engine's own file: 44 bytes, then stereo floats
        const bool ok = std::fseek(f, (long)(44 + w.f0 * 8), SEEK_SET) == 0;
        const size_t got = ok ? std::fread(x.data(), 8, n, f) : 0;
        x.resize(2 * got);
        std::fclose(f);
      } else { x.clear(); s.err = "a recorded file could not be read"; }
      bool mono = true;
      float loud = 0;
      for (size_t i = 0; i + 1 < x.size(); i += 2) { mono = mono && x[i] == x[i + 1]; loud = std::max(loud, std::max(std::fabs(x[i]), std::fabs(x[i + 1]))); }
      s.heard = loud >= kQuiet;
      if (s.heard) {
        for (size_t i = 0; i + 1 < x.size(); i += 2) { s.L.push_back(x[i]); if (!mono) s.R.push_back(x[i + 1]); }
        s.flac = song::flacBytes(s.L, s.R, s.sr);
      }
      j->out.push_back(std::move(s));
    }
    j->ready.store(true, std::memory_order_release);
  });
}

// a round's layer into the song: one undo step. Written before the round ended (last = false) it is written again when it is over
void LiveRecorder::place(Round r, bool last, std::vector<Slice>& in) {
  if (!song()) return;
  song::Song& s = *fArr.song();
  Round* cur = nullptr;  // the same round as it is known now
  for (auto& [k, q] : fRound) if (q.held == r.held && std::fabs(q.t0 - r.t0) < 1e-6) cur = &q;
  for (Round& q : fOver) if (q.held == r.held && std::fabs(q.t0 - r.t0) < 1e-6) cur = &q;
  const bool drop = last && r.seq && s.store().seq() != r.seq && !s.history().redoSteps().empty();  // you took it back before it was over
  const double end = tickNow();
  std::vector<Note> mine;
  const std::vector<std::string> tracks = tracksOf(fNotes, r.held);
  for (const Note& n : fPlayed) {
    if (!has(tracks, n.track)) continue;
    const double z = n.t1 < 0 ? end : n.t1;
    if (!last && n.t1 < 0) continue;
    if (n.t0 >= r.t1 - 1e-9 || (n.t0 < r.t0 ? r.t0 - n.t0 > kSoon || z <= r.t0 : r.t1 - n.t0 < kSoon && z > r.t1)) continue;
    mine.push_back(n);
  }
  if (last && !fOwn)
    fPlayed.erase(std::remove_if(fPlayed.begin(), fPlayed.end(), [&](const Note& n) {
      const double z = n.t1 < 0 ? end : n.t1;
      return has(tracks, n.track) && n.t0 < r.t1 && !(r.t1 - n.t0 < kSoon && z > r.t1);
    }), fPlayed.end());
  bool sound = false;
  for (const Slice& x : in) { sound = sound || x.heard; if (!x.err.empty()) fErr = x.err; }
  if (drop || (mine.empty() && !sound)) return;
  if (r.seq && s.store().seq() == r.seq) s.undo();  // the one written ahead goes, all of the round comes
  const size_t steps = s.history().undoSteps().size();
  const fm::Value before = s.value();
  const song::TempoMap m = s.tempo;
  auto beatOf = [&](double t) { return std::clamp(t <= r.t0 + 1e-3 ? r.a : m.unline(r.la + t - r.t0), r.a, r.b); };
  std::set<std::string> touched;
  if (!mine.empty()) {
    NoteRec rec;
    rec.quantize = fFrame.prefs.flag("midi.recQuantize");
    if (fArr.pianoRoll()) { rec.q = fArr.pianoRoll()->q; rec.snap = fArr.pianoRoll()->snapStep(); }
    rec.begin(r.a, true, r.a, r.b);
    for (const Note& n : mine) {
      rec.noteOn(n.track, n.p, n.v, beatOf(n.t0), 0);
      rec.noteOff(n.track, n.p, n.t1 < 0 || n.t1 >= r.t0 + r.lb - r.la ? r.b : std::max(beatOf(n.t1), beatOf(n.t0) + 1 / 64.0), 0);
    }
    for (const std::string& t : rec.write(s, true, r.b, 0)) touched.insert(t);
  }
  std::string err;
  std::vector<std::string> bufs;
  for (Slice& x : in) {
    const int ti = s.trackIndex(x.track);
    if (!x.heard || ti < 0) continue;
    const std::string buf = s.addAudioAs(fm::edits::newId(), x.L, x.R, x.sr, err, std::move(x.flac));
    if (buf.empty()) { fErr = err; continue; }
    const std::string clip = s.addAudioClip(ti, buf, beatOf(x.t0), "Layer " + std::to_string(fCount + (r.counted ? 0 : 1)));
    if (clip.empty()) continue;
    takes::recorded(s, ti, clip, false, 0, 0, "Layer");
    bufs.push_back(buf);
    touched.insert(x.track);
  }
  if (touched.empty() || s.value().sameNode(before)) return;
  if (!s.squashSince(steps, "Layer")) {  // one step already, under another name
    const fm::Value after = s.value();
    s.undo();
    s.restore(after, "Layer");
  }
  if (!r.counted) { ++fCount; if (!r.part.empty()) fParts.insert(r.part); }
  if (cur) { cur->seq = s.store().seq(); cur->counted = true; cur->bufs = bufs; }
  fArr.edited(false);
  for (const std::string& t : touched) {  // the next round plays it: only these tracks' clips are swapped, nothing is loaded again
    fArr.liveLog.layer(s.value(), t, r.t0);
    if (!fArr.playing()) continue;
    double at = fArr.beatNow();
    if (!r.held.empty()) fArr.livePlay().heldBeat(t, at);
    if (const std::string node = s.trackClipsJson(t); !node.empty() && !fArr.engine().launch(t, node, at)) fArr.edited(true);
  }
  if (!fArr.playing()) fArr.edited(true);
  changed();
}

// ------------------------------------------------------------------------------------------------ while it runs

void LiveRecorder::tick() {
  if (!on()) return;
  if (!song()) {  // another song was opened: there is no place for it any more
    if (fSound) fArr.engine().recordStop([](bool, std::string) {});
    fTake = fLayers = fStarting = fEnding = fSound = fOwn = fBusy = fDrop = fStopInput = false;
    fJob.reset();
    fSong = nullptr;
    fF.recChanged();
    changed();
    return;
  }
  fWin.wakeAt(fF.tickView(), fWin.now() + 0.05);
  if (fJob && fJob->ready.load(std::memory_order_acquire)) {
    std::shared_ptr<Job> j = std::move(fJob);
    fJob = nullptr;
    j->thread.join();
    j->done(j->out);
    if (!on()) return;
  }
  if (fStarting) return;
  const bool pl = fArr.playing() && fArr.livePlay().on() && !fArr.livePlay().now().rest;
  if (pl && !fArr.liveLog.log.empty() && fArr.livePlay().fresh()) {
    if (!fHeard) {  // the first look: what was recorded before belongs to its beginning
      fHeard = true;
      if (fT0 < 0) fT0 = fArr.liveLog.log.begin();
      if (fFrom < 0) fFrom = fArr.liveLog.log.begin();
    }
  }
  if (fHeard && !pl && !fEnding) { stop(); return; }  // Stop, a rule that says stop, or Live switched off
  if (fHeard && !fEnding) {
    if (fLayers) rounds();
    if (fTake) {
      if ((int)seconds() != (int)fArr.liveRec.seconds) fArr.liveRec.seconds = seconds();  // the row of parts looks at it itself
    }
    repaint();
  }
  pump();
}

void LiveRecorder::pump() {
  if (fStopInput) {  // a round that is on its way into the song first: it still reads the files
    if (fBusy) return;
    fStopInput = false;
    fBusy = true;
    fArr.engine().recordStop([this](bool ok, std::string res) {
      fSound = fBusy = false;
      if (!song()) return;
      if (!ok) fErr = recordProblem(res);
      fFinal = ok ? res : "\"takes\":[]";
      pump();
    });
    return;
  }
  while (!fBusy && !fOver.empty() && (fEnding || fOver.front().due <= fWin.now())) {
    const Round r = fOver.front();
    fOver.erase(fOver.begin());
    write(r, true);
  }
  if (fEnding && !fBusy && fOver.empty()) ended();
}

void LiveRecorder::repaint() {
  ui::ArrTimeline* tl = fArr.timeline();
  const auto& v = fArr.view();
  const song::Song& s = *fArr.song();
  if (!(fLayers || fOwn)) return;
  for (const auto* list : {&fAudio, &fNotes})
    for (const std::string& t : *list) {
      const int ti = s.trackIndex(t);
      if (ti < 0 || s.tracks[(size_t)ti].hidden) continue;
      double b = fArr.beatNow();
      fArr.livePlay().heldBeat(t, b);
      double& was = fDrawn[t];
      const float y = fArr.rowTop(ti) - v.y0, h = fArr.rowHeight(ti);
      if (b < was) tl->invalidate(SkRect::MakeXYWH(0, y, tl->bounds().width(), h));  // a new round
      else {
        const float x0 = float((was - v.x0) * v.ppb) - 2, x1 = float((b - v.x0) * v.ppb) + 2;
        if (x1 > 0 && x0 < tl->bounds().width()) tl->invalidate(SkRect::MakeLTRB(x0, y, x1, y + h));
      }
      was = b;
    }
}

bool LiveRecorder::from(double& beat) const {
  if (!fHeard || !(fTake || fLayers) || fEnding || !song()) return false;
  beat = fArr.livePlay().partStart();
  return true;
}

void LiveRecorder::draw(SkCanvas* c, const SkRect& area) const {
  if (!fHeard || !(fLayers || fOwn) || fEnding || !song()) return;
  const song::Song& s = *fArr.song();
  const auto& v = fArr.view();
  auto X = [&](double b) { return float((b - v.x0) * v.ppb); };
  SkPaint body, head, ink;
  body.setColor(SkColorSetARGB(60, 216, 64, 74));  // colour: the red of a recording is the same in every theme
  head.setColor(SkColorSetARGB(190, 216, 64, 74));  // colour: the red of a recording is the same in every theme
  ink.setColor(SkColorSetARGB(235, 255, 214, 214));  // colour: the red of a recording is the same in every theme
  for (const auto* list : {&fAudio, &fNotes})
    for (const std::string& t : *list) {
      const int ti = s.trackIndex(t);
      if (ti < 0 || s.tracks[(size_t)ti].hidden) continue;
      const float y = fArr.rowTop(ti) - v.y0 + 2, h = fArr.rowHeight(ti) - 4;
      if (y > area.bottom() || y + h < 0) continue;
      const Round r = now(fArr.livePlay().held(t) ? t : "");
      auto place = [&](double tick) { return std::clamp(s.tempo.unline(r.la + tick - r.t0), r.a, r.b); };
      const auto d = fDrawn.find(t);
      const double a = std::max(r.t0, fLayers ? fFrom : fT0) > r.t0 ? place(std::max(r.t0, fLayers ? fFrom : fT0)) : r.a, z = d == fDrawn.end() ? place(tickNow()) : d->second;
      if (z <= a) continue;
      c->drawRect(SkRect::MakeLTRB(X(a), y, X(z), y + h), body);
      c->drawRect(SkRect::MakeLTRB(X(a), y, X(z), y + 3), head);
      if (list == &fAudio) continue;
      for (const Note& n : fPlayed) {
        if (n.track != t || (n.t1 >= 0 ? n.t1 : tickNow()) < r.t0) continue;
        const float k = float(std::clamp(n.p, 24, 107) - 24) / 83.f, ny = y + 5 + (1 - k) * (h - 10), x = X(place(n.t0));
        c->drawRect(SkRect::MakeLTRB(x, ny, std::max(X(n.t1 < 0 ? z : place(n.t1)), x + 2), ny + 2.5f), ink);
      }
    }
}

// ------------------------------------------------------------------------------------------------ the end

void LiveRecorder::stop() {
  if (!on() || fEnding) return;
  if (fStarting) { fWin.notify("The input is still starting", 0); return; }
  fEnding = true;
  fT1 = tickNow();
  for (Note& n : fPlayed) if (n.t1 < 0) n.t1 = std::max(fT1, n.t0 + 1 / 64.0);
  if (fLayers && fHeard)
    for (auto& [k, r] : fRound) { r.t1 = std::min(r.t1, fT1); fOver.push_back(r); }
  fRound.clear();
  changed();
  fWin.wakeAt(fF.tickView(), fWin.now() + 0.05);
  fStopInput = fSound;
  pump();
}

void LiveRecorder::discard() {
  fDrop = fTake;
  stop();
}

void LiveRecorder::ended() {
  // what you played goes into the new song: its sound is read first
  if (fTake && !fDrop && fOwn && !fAudio.empty() && !fFinal.empty()) {
    bool ok = false;
    const Json j = Json::parse("{" + fFinal + "}", &ok);
    fFinal.clear();
    const song::LiveTake t = song::makeTake(fArr.liveLog.log, fT0, fT1);
    if (ok && j.find("takes") && !t.pieces.empty()) {
      fBusy = true;
      read(*j.find("takes"), t.pieces.front().t, fT1, [this](std::vector<Slice>& in) { fBusy = false; fOwnSound = std::move(in); ended(); });
      return;
    }
  }
  const bool take = fTake && !fDrop, layers = fLayers;
  if (fDrop) fWin.notify("The new song was thrown away", 0);
  if (take && fHeard) finishTake(fOwnSound);
  fOwnSound.clear();
  fTake = fLayers = fEnding = fOwn = fBusy = fDrop = false;
  fRound.clear();
  fPlayed.clear();
  fDrawn.clear();
  fFinal.clear();
  fSong = nullptr;
  fArr.engine().recordInput.clear();
  fF.recChanged();
  changed();
  fArr.timeline()->invalidate();
  if (layers) {
    std::string into;
    for (const std::string& p : fParts) into += (into.empty() ? "" : ", ") + p;
    if (fCount) fWin.notify("Recorded " + std::to_string(fCount) + (fCount == 1 ? " layer" : " layers") + (into.empty() ? "" : " into " + into) + ". Undo takes the last one away" + (fErr.empty() ? "" : ". " + fErr), fErr.empty() ? 1 : 2);
    else fWin.notify(fErr.empty() ? "No layer was recorded: nothing was played or heard" : "No layer was recorded. " + fErr, fErr.empty() ? 0 : 3);
  }
}

void LiveRecorder::finishTake(const std::vector<Slice>& own) {
  song::LiveTake t = song::makeTake(fArr.liveLog.log, fT0, fT1);
  if (!t.root.isObj()) { fWin.notify("Nothing was played, so there is no new song", 0); return; }
  if (fOwn) {
    song::Song& s = *fArr.song();
    song::Song T;
    T.openValue(t.root, "take");
    std::string err;
    for (const Slice& x : own) {
      const int ti = T.trackIndex(x.track);
      if (!x.heard || ti < 0) continue;
      const std::string buf = s.addAudioAs(fm::edits::newId(), x.L, x.R, x.sr, err, x.flac);  // (the new song is written with this one's sounds)
      if (buf.empty()) { fErr = err; continue; }
      T.audio[buf] = s.audio[buf];
      const std::string clip = T.addAudioClip(ti, buf, t.beatOf(x.t0), "Live");
      if (!clip.empty()) takes::recorded(T, ti, clip, false, 0, 0, "Record a take");
    }
    NoteRec rec;
    rec.quantize = fFrame.prefs.flag("midi.recQuantize");
    if (fArr.pianoRoll()) { rec.q = fArr.pianoRoll()->q; rec.snap = fArr.pianoRoll()->snapStep(); }
    rec.begin(0, false, 0, 0);
    for (const Note& n : fPlayed) {
      const double b = t.beatOf(n.t0);
      if (n.t0 < t.pieces.front().t - kSoon || b >= t.beats) continue;
      rec.noteOn(n.track, n.p, n.v, b, 0);
      rec.noteOff(n.track, n.p, std::max(b + 1 / 64.0, t.beatOf(n.t1 < 0 ? fT1 : n.t1)), 0);
    }
    rec.write(T, true, t.beats, 0);
    t.root = T.value();
  }
  if (onTake) onTake(t.root);
}

}  // namespace fn::files
