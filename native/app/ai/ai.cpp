// Fortuan Native (task NUI stage 15): AiServices, its commands, the job pump, MIDI files, sing to notes, song measuring.
#include "ai/ai.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>

#include "../engine/jobs/aj_pitch.h"
#include "ai/studio.h"
#include "frame/frame.h"
#include "song/song.h"
#include "edits.h"

namespace fs = std::filesystem;

namespace fn::ai {

// ---- the pump: a zero-size view that wakes on the window's frame clock while jobs are out (10 times a second)
class JobPump : public ui::View {
 public:
  explicit JobPump(Jobs& j) : fJ(j) { width(0).height(0); }
  void kick() { if (!fOn) { fOn = true; wakeAt(now() + 0.02); } }
  void wake(double t) override {
    fJ.pump();
    if (fJ.busy()) wakeAt(t + 0.1);
    else fOn = false;
  }
  bool hitSelf(SkPoint) const override { return false; }

 private:
  Jobs& fJ;
  bool fOn = false;
};

AiServices::AiServices(ui::Window& w, frame::AppFrame& f, SongBridge b, std::unique_ptr<Http> h, std::unique_ptr<KeyStore> k)
    : win(w),
      frame(f),
      bridge(std::move(b)),
      http(std::move(h)),
      keys(std::move(k)),
      jobs(2),
      store(w.host().settingsDir() + "/models", http.get()),
      splitter(store, f.info.platform),
      voice(store, f.info.platform, w.host().settingsDir()),
      cortex(store, f.info.platform),
      assistant(http.get(), keys.get(), jobs, skills),
      platform(f.info.platform),
      dir(w.host().settingsDir()) {
  if (w.root()) fPump = w.root()->add<JobPump>(jobs);
  assistant.usagePath = dir + "/assistant-usage.json";
  assistant.undo = [this] { return bridge.undo && bridge.undo(); };
  // the assistant's settings live in the app's settings (Prefs); the key never does
  assistant.settings.provider = f.prefs.get("assistant.provider").str("claude");
  assistant.settings.model = f.prefs.get("assistant.model").str("");
  assistant.settings.stopUsd = f.prefs.get("assistant.stopUsd").num(200);
  // the production skills get a sentence first; the built-in ones answer what is left
  studio = std::make_unique<Studio>(*this);
  Skill cmp;
  cmp.id = "versions";
  cmp.title = "Versions to compare";
  cmp.local = [this](const std::string& t) { return studio->compareRule(t); };
  skills.add(std::move(cmp));
  addMixSkills(*studio);
  addArrangeSkills(*studio);
  addWriteSkills(*studio);
  addListenSkills(*studio);
  addCheckSkills(*studio);
  addFixSkills(*studio);
  addBuiltInSkills(skills, bridge, f.cmds, *this);
  // one undo step per answer, whatever it took
  assistant.undoSteps = [this]() -> size_t { song::Song* s = studio->song(); return s ? s->history().undoSteps().size() : 0; };
  assistant.joinSteps = [this](size_t since) {
    song::Song* s = studio->song();
    if (s && s->squashSince(since, "Assistant")) { studio->restamp(); if (bridge.edited) bridge.edited(); }
  };
  assistant.answered = [this](const std::string& skill) { studio->lastSkill = skill; };
  // the listening results of earlier runs
  std::ifstream in(fs::u8path(dir + "/samples.json"));
  if (in) samples.load(frame::Json::parse(std::string((std::istreambuf_iterator<char>(in)), {})));
  registerCommands();
}

AiServices::~AiServices() { jobs.cancelAll(); }  // here, where Studio is complete

void AiServices::kick() { if (fPump) fPump->kick(); }

void AiServices::work(std::function<std::function<void()>(Jobs::Cancel)> w) {
  jobs.run(std::move(w));
  kick();
}

void AiServices::saveSamples() {
  std::ofstream(fs::u8path(dir + "/samples.json")) << samples.save().dump();
}

void AiServices::registerCommands() {
  auto& r = frame.cmds;
  auto add = [&](const char* id, const char* title, const char* group, const char* kw, std::function<void()> run, fn::Key key = fn::Key::Unknown,
                 uint32_t mods = 0) {
    frame::CommandDef c;
    c.id = id;
    c.title = title;
    c.group = group;
    c.keywords = kw;
    c.run = std::move(run);
    c.key = key;
    c.mods = mods;
    r.add(std::move(c));
  };
  add("help.assistant", "Assistant", "Help", "axolotl ai chat claude ask", [this] { openAssistant(); });
  add("note.generate", "Generate notes (Euclid, melody, transforms)…", "Edit", "generate euclid drums melody chords bass genre", [this] { openGenerate(); });
  add("note.sing", "Sing to notes…", "Edit", "voice hum pitch audio to midi", [this] {
    win.host().openFileDialog([this](std::vector<std::string> p) { if (!p.empty()) singToNotesFrom(p[0]); });
  });
  add("audio.splitStems", "Split into stems…", "Edit", "stems demucs roformer vocals drums bass karaoke separate", [this] { openSplit(); });
  add("audio.voiceAi", "AI voices: sing with another voice…", "Edit", "voice ai openvoice singer timbre convert clone", [this] { openVoices(); });
  add("smp.panel", "Sample browser: listen, find similar, fits this song…", "View", "samples similar fits key tempo library", [this] { openSamples(); });
  add("inst.cortex.models", "Cortex models (download real instruments)…", "View", "cortex models nsynth strings brass", [this] { openCortex(); });
  add("ni.mixCheck", "Check my mix (levels, clashes, mono, high-pass)", "View", "analyse mix check loudness lufs", [this] { openMixCheck(); });
  add("ni.gainStaging", "Gain staging check (tracks too hot or too quiet, the master's headroom)", "View", "gain level headroom", [this] { openMixCheck("hot"); });
  add("ni.clashes", "Show clashes between tracks", "View", "masking clash frequency", [this] { openMixCheck("clash"); });
  add("ni.monoLoss", "Mono loss map (what each track loses in mono)", "View", "mono phase width", [this] { openMixCheck("mono"); });
  add("ni.hpHints", "High-pass hints (tracks with low end they do not need)", "View", "high pass low cut rumble", [this] { openMixCheck("highpass"); });
  auto addDev = [this](const std::string& type, bool newTrack) {
    const int t = bridge.selectedTrack ? bridge.selectedTrack() : -1;
    if (!bridge.addDevice || !bridge.addDevice(newTrack ? -2 : t, type))
      win.notify("Adding devices from here comes with the device chain on tracks (stage 9 part 2).", 2);
  };
  add("inst.cortex.add", "Add a Cortex track (the physical instrument)", "Insert", "cortex instrument", [addDev] { addDev("cortex", true); });
  add("fx.snps.add", "Add Synapse to the selected track", "Insert", "synapse neural", [addDev] { addDev("snps", false); });
  r.install(win);
}

// ---- MIDI file
int writeNotesClip(song::Song& s, int track, const std::vector<GNote>& notes, const std::string& name, double& atBeat) {
  auto ok = [&](int t) { return t >= 0 && t < (int)s.tracks.size() && !s.tracks[t].bus && !s.tracks[t].group && s.tracks[t].kind != "audio"; };
  if (!ok(track)) {
    track = -1;
    for (int i = 0; i < (int)s.tracks.size() && track < 0; ++i) if (ok(i)) track = i;
  }
  if (track < 0 || notes.empty()) return -1;
  double end = 0, last = 0;
  for (auto& c : s.tracks[track].clips) end = std::max(end, c.start + c.len);
  for (auto& n : notes) last = std::max(last, n.s + n.l);
  const double start = std::ceil(end / 4 - 1e-9) * 4, len = std::max(4.0, std::ceil(last / 4 - 1e-9) * 4);
  using fm::Value;
  std::vector<Value> ns;
  for (auto& n : notes) {
    fm::ObjBuilder o;
    o.set(fm::key("s"), Value::num(std::round(n.s * 1e4) / 1e4));
    o.set(fm::key("l"), Value::num(std::round(n.l * 1e4) / 1e4));
    o.set(fm::key("p"), Value::num(n.p));
    o.set(fm::key("v"), Value::num(std::round(n.v * 1e3) / 1e3));
    ns.push_back(o.build());
  }
  fm::ObjBuilder c;
  c.set(fm::key("id"), Value::str("c" + fm::edits::newId()));
  c.set(fm::key("name"), Value::str(name));
  c.set(fm::key("start"), Value::num(start));
  c.set(fm::key("len"), Value::num(len));
  c.set(fm::key("off"), Value::num(0));
  c.set(fm::key("notes"), fm::makeArr(std::move(ns)));
  fm::Tx t = s.store().begin(("Write " + name).c_str());
  Value clips = t.root().get("tracks").at((size_t)track).get("clips");
  std::vector<Value> cl;
  for (size_t i = 0; i < clips.size(); ++i) cl.push_back(clips.at(i));
  cl.push_back(c.build());
  t.set({fm::Seg::key(fm::key("tracks")), fm::Seg::idx((uint32_t)track), fm::Seg::key(fm::key("clips"))}, fm::makeArr(std::move(cl)));
  if (!t.commit()) return -1;
  atBeat = start;
  return track;
}

bool writeMidiFile(const std::string& path, const std::vector<GNote>& notes, double bpm, std::string& err) {
  struct Ev { uint32_t t; uint8_t a, b, c; };
  std::vector<Ev> ev;
  for (auto& n : notes) {
    const uint32_t on = (uint32_t)std::lround(std::max(0.0, n.s) * 480), off = (uint32_t)std::lround(std::max(0.0, n.s + n.l) * 480);
    const uint8_t p = (uint8_t)std::clamp(n.p, 0, 127), v = (uint8_t)std::clamp((int)std::lround(n.v * 127), 1, 127);
    ev.push_back({on, 0x90, p, v});
    ev.push_back({std::max(off, on + 1), 0x80, p, 0});
  }
  std::stable_sort(ev.begin(), ev.end(), [](auto& x, auto& y) { return x.t < y.t || (x.t == y.t && x.a < y.a); });
  std::string trk;
  auto vlq = [&](uint32_t v) {
    char b[5];
    int n = 0;
    b[n++] = (char)(v & 0x7f);
    while (v >>= 7) b[n++] = (char)(0x80 | (v & 0x7f));
    while (n) trk += b[--n];
  };
  const uint32_t us = (uint32_t)std::lround(60e6 / std::max(1.0, bpm));
  vlq(0);
  trk += "\xff\x51\x03";
  trk += (char)(us >> 16); trk += (char)(us >> 8); trk += (char)us;
  uint32_t last = 0;
  for (auto& e : ev) { vlq(e.t - last); last = e.t; trk += (char)e.a; trk += (char)e.b; trk += (char)e.c; }
  vlq(0);
  trk += "\xff\x2f";
  trk += '\0';
  std::ofstream f(fs::u8path(path), std::ios::binary);
  if (!f) { err = "cannot write " + path; return false; }
  auto be32 = [&](uint32_t v) { char b[4] = {(char)(v >> 24), (char)(v >> 16), (char)(v >> 8), (char)v}; f.write(b, 4); };
  f.write("MThd", 4); be32(6);
  f.write("\0\0\0\x01\x01\xe0", 6);  // type 0, one track, 480 ticks
  f.write("MTrk", 4); be32((uint32_t)trk.size());
  f.write(trk.data(), (std::streamsize)trk.size());
  return (bool)f;
}

// ---- Sing to notes: the engine's a2m pitch track, steady stretches become notes
std::vector<GNote> singToNotes(const Audio& a, double bpm) {
  std::vector<GNote> out;
  if (!a.frames()) return out;
  std::vector<float> m = mono(a);
  al::aj::A2m r = al::aj::a2m(m.data(), m.size(), a.sr);
  const double hopS = r.H / a.sr, spb = 60 / std::max(1.0, bpm);
  std::vector<int> pit(r.F, -1);
  for (int f = 0; f < r.F; ++f)
    if (r.f0[f] > 50 && r.f0[f] < 1500 && r.rms[f] > -45 && r.ap[f] < .35) pit[f] = (int)std::lround(69 + 12 * std::log2(r.f0[f] / 440.0));
  // 5-frame median against octave slips and wobble
  std::vector<int> sm = pit;
  for (int f = 2; f + 2 < r.F; ++f) {
    int w[5];
    int n = 0;
    for (int k = -2; k <= 2; ++k) if (pit[f + k] >= 0) w[n++] = pit[f + k];
    if (n >= 3) { std::sort(w, w + n); sm[f] = pit[f] >= 0 ? w[n / 2] : -1; }
  }
  for (int f = 0; f < r.F;) {
    if (sm[f] < 0) { ++f; continue; }
    int g = f;
    double vel = 0;
    while (g < r.F && sm[g] == sm[f]) { vel = std::max(vel, (double)r.rms[g]); ++g; }
    const double s = f * hopS, l = (g - f) * hopS;
    if (l >= .06) out.push_back({s / spb, l / spb, sm[f], std::clamp((vel + 45) / 45, .2, 1.0)});
    f = g;
  }
  return out;
}

void AiServices::singToNotesFrom(const std::string& path) {
  const double bpm = bridge.song && bridge.song() ? bridge.song()->bpm : 120;
  work([this, path, bpm](Jobs::Cancel) -> std::function<void()> {
    Audio a;
    std::string err;
    std::vector<GNote> n;
    if (readWav(path, a, err)) n = singToNotes(a, bpm);
    return [this, n, err] {
      if (!err.empty()) { win.notify("Sing to notes: " + err, 3); return; }
      if (n.empty()) { win.notify("Sing to notes: no steady notes were heard.", 2); return; }
      generated = n;
      const std::string said = bridge.writeNotes ? bridge.writeNotes(n, "Sung") : "";
      win.notify("Sing to notes: " + std::to_string(n.size()) + " notes. " + said, 1);
    };
  });
}

// ---- measuring the song's audio tracks
std::vector<TrackStats> measureSong(song::Song& s, const std::string& audioDir, TrackStats* master, double maxSeconds) {
  std::vector<TrackStats> out;
  std::string err;
  std::error_code ec;
  fs::create_directories(fs::u8path(audioDir), ec);
  s.writeAudio(audioDir, err);
  const double spb = 60 / std::max(1.0, s.bpm), sr = 44100;
  const size_t total = (size_t)(std::min(maxSeconds, s.endBeat * spb) * sr);
  Audio mix;
  mix.sr = sr;
  mix.ch.assign(2, std::vector<float>(total, 0.f));
  for (auto& t : s.tracks) {
    if (t.bus) continue;
    Audio tr;
    tr.sr = sr;
    tr.ch.assign(2, std::vector<float>(total, 0.f));
    bool any = false;
    for (auto& c : t.clips) {
      if (c.midi || c.mute || c.buf.empty()) continue;
      Audio src;
      const std::string wp = s.wavPath(c.buf);  // the song's own WAV (its audio folder, or audioDir when it had none)
      if (wp.empty() || !readWav(wp, src, err)) continue;
      src = resample(stereo(src), sr);
      const double g = std::pow(10, c.gain / 20);
      const size_t at = (size_t)(c.start * spb * sr), from = (size_t)(c.off * spb * sr), len = (size_t)(c.len * spb * sr);
      for (size_t i = 0; i < len && at + i < total && from + i < src.frames(); ++i) {
        tr.ch[0][at + i] += (float)(src.ch[0][from + i] * g);
        tr.ch[1][at + i] += (float)(src.ch[1][from + i] * g);
      }
      any = true;
    }
    if (!any) continue;
    // the fader and pan as the engine applies them (equal-power pan)
    const double v = t.mute ? 0 : t.vol, pl = std::cos((t.pan + 1) * kPi / 4) * std::sqrt(2.0), pr = std::sin((t.pan + 1) * kPi / 4) * std::sqrt(2.0);
    for (size_t i = 0; i < total; ++i) {
      mix.ch[0][i] += (float)(tr.ch[0][i] * v * pl);
      mix.ch[1][i] += (float)(tr.ch[1][i] * v * pr);
    }
    out.push_back(measure(tr, t.id, t.name));
  }
  if (master) *master = measure(mix, "master", "Mix");
  return out;
}

}  // namespace fn::ai
