// Fortuan Native: see voice_in.h.
#include "files/voice_in.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <utility>

#include "arrange/arrange.h"
#include "core/ui/view.h"
#include "core/ui/widgets.h"
#include "devices/mouth_kit.h"
#include "files/files.h"
#include "frame/frame.h"
#include "frame/settings.h"
#include "midiwin/midiwin.h"
#include "scene.h"
#include "song/engine.h"
#include "song/input_peak.h"
#include "song/song.h"

namespace fn::files {
using dev::VoiceAsk;
using dev::VoiceLive;
using frame::Json;
using ui::MenuItem;

class VoiceIn::Tick : public ui::View {
 public:
  explicit Tick(VoiceIn& v) : fV(v) {}
  void wake(double) override { fV.tick(); }

 private:
  VoiceIn& fV;
};

namespace {
constexpr int kPads = dev::mouth::kPads, kFeatures = 21;
const char* const kPad[kPads] = {"kick", "snare", "chat", "ohat", "clap", "rim", "tom"};  // the engine's names, in the order of the pads
enum { ClosedHat = 2, OpenHat = 3 };
constexpr double kKeep = 4;       // seconds of singing the picture shows
constexpr int kEnough = 3;        // hits a pad needs before its own examples count
constexpr size_t kMostHits = 12;  // per pad; older ones go
const char* const kLearned = "voice.mouthKit";
const char* const kHint = "voice.headphonesHint";
const char* const kHeadphones = "Use headphones, so the speakers do not feed back into the microphone.";

const char* const kSing = "Sing, hum or play: Cortex plays it";

double wall() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
std::string quoted(const std::string& s) { return Json(s).dump(); }
fm::Value instOf(const song::Song& s, int ti) { return ti >= 0 && ti < (int)s.tracks.size() ? s.trackValue(ti).get("inst") : fm::Value(); }
// the settings of the Sing effect that plays a track's instrument: its first one that is on (as in the engine); null: none
fm::Value singOf(const song::Song& s, int ti) {
  if (ti < 0 || ti >= (int)s.tracks.size()) return {};
  const fm::Value t = s.trackValue(ti), F = t.get("fx");
  for (size_t i = 0; i < F.size(); ++i)
    if (const fm::Value f = F.at(i); f.get("type").str() == "sing" && fm::scene::fxInScene(f, fm::scene::truthy(t.get("fxByp")))) return f.get("p").isObj() ? f.get("p") : fm::emptyObj();
  return {};
}
std::string textOf(const fm::Value& v, const char* k, const char* d) { const fm::Value x = v.get(k); return x.isStr() && !x.str().empty() ? std::string(x.str()) : d; }
double numOf(const fm::Value& v, const char* k, double d) { const fm::Value x = v.get(k); return x.isNum() ? x.num() : d; }
int windowMs(const fm::Value& inst) { const std::string l = textOf(inst, "lat", "balanced"); return l == "fast" ? 12 : l == "steady" ? 30 : 20; }
int singFrames(const std::string& resp) { return resp == "instant" ? 1 : resp == "steady" ? 5 : 2; }  // of 4 ms: how many agree before Sing starts a note
std::string khz(double hz) { char b[24]; std::snprintf(b, sizeof b, "%.4g kHz", hz / 1000); return b; }
std::string problem(const std::string& error) {  // in plain words, as for Record
  std::string t = recordProblem("\"error\":" + quoted(error));
  for (size_t i; (i = t.find("press Record again")) != std::string::npos;) t.replace(i, 18, "switch the microphone on again");
  return t;
}
}  // namespace

VoiceIn::VoiceIn(FileServices& f, ui::Window& win, frame::AppFrame& frame, ui::ArrangeScreen& arr)
    : fF(f), fWin(win), fFrame(frame), fArr(arr), fTick(std::make_unique<Tick>(*this)) {
  fArr.engine().onVoice = [this](const std::string& l, double age) { line(l, age); };
}
VoiceIn::~VoiceIn() { fArr.engine().onVoice = nullptr; }

std::string VoiceIn::kind(const song::Song& s, int ti) {
  const fm::Value I = instOf(s, ti);
  const std::string p = textOf(I, "preset", "");
  return dev::hearsVoice(p) ? p : I.isObj() && singOf(s, ti).isObj() ? "sing" : "";
}

bool VoiceIn::drums(const std::string& track) const {
  const song::Song* s = fArr.song();
  return s && textOf(singOf(*s, s->trackIndex(track)), "mode", "melody") == "drums";
}

void VoiceIn::wakeSoon() { fWin.wakeAt(fTick.get(), fWin.now() + 1 / 30.0); }

void VoiceIn::state(const std::string& track, VoiceLive::Tone tone, const std::string& text) {
  VoiceLive& v = fLive[track];
  v.tone = tone;
  v.line = text;
  if (onChange) onChange(track);
}

// ------------------------------------------------------------------------------------------------ Listen

void VoiceIn::listen(const std::string& track, bool on) {
  song::Song* s = fArr.song();
  const int ti = s ? s->trackIndex(track) : -1;
  if (on == listens(track)) return;
  // Cortex plays from its notes or from the input: Listen switches that too
  auto playsFrom = [&](const char* from) {
    s->editTrack(ti, "Cortex plays from", [&](fm::Value& t) {
      t = fm::objWith(t, fm::key("inst"), fm::objWith(t.get("inst"), fm::key("src"), fm::Value::str(from)));
      return true;
    });
    fArr.edited(true);
  };
  if (!on) {
    const std::string k = fOn[track];
    fOn.erase(track);
    if (k == "vxkit") stopTeach();
    fKitSent.erase(track);
    for (Off& o : fOffs) fArr.engine().note(o.track, false, o.pitch, 0);
    fOffs.clear();
    endNotes(track);
    VoiceLive& v = fLive[track];
    v.on = false;
    v.level = -120;
    v.note = 0;
    v.sung.clear();
    v.hits.clear();
    v.tone = VoiceLive::Plain;
    v.line = k == "cortex" ? "The microphone is off. Notes play Cortex." : "";
    if (k == "cortex" && ti >= 0 && kind(*s, ti) == k && textOf(instOf(*s, ti), "src", "MIDI") == "Audio") playsFrom("MIDI");
    fF.syncMonitor();
    if (onChange) onChange(track);
    return;
  }
  const std::string k = ti >= 0 ? kind(*s, ti) : "";
  if (k.empty()) return;
  if (!mayListen(track, k)) return;
  if (k == "cortex") {
    fKeepOff.erase(track);
    const std::string from = textOf(instOf(*s, ti), "src", "MIDI");
    if (from != "Audio" && from != "Sidechain") playsFrom("Audio");
  } else {  // one voice, one Sing Synth, one Mouth Kit and one Sing
    std::vector<std::string> others;
    for (auto& [id, kk] : fOn) if (kk == k) others.push_back(id);
    for (auto& id : others) listen(id, false);
  }
  fSong = s;
  if (!listens(track)) begin(track, k);  // (the song's change above can have done it)
  if (k == "vxkit" || k == "sing") sendKit(track);
  fF.syncMonitor();
}

void VoiceIn::endNotes(const std::string& track) {
  auto it = fSinging.find(track);
  if (it == fSinging.end()) return;
  int pass = 0;
  const double b = fArr.engine().heardBeat(0, &pass);
  if (auto& tap = midiwin::hub().onNote) for (int n : it->second.notes) tap(track, n, 0, false, b, pass);
  fSinging.erase(it);
}

// the user's yes to the microphone. Not asked yet: macOS asks now and the input opens after the answer (tick), because one that
// opened before it stays silent for good
bool VoiceIn::mayListen(const std::string& track, const std::string& k) {
  const int may = fArr.engine().microphone(true);
  if (may >= 0) {
    if (may == 0 && !fAllow) { fAllow = true; fAllowAt = 0; }
    return true;
  }
  const std::string why = problem("microphone refused");
  if (k == "cortex") { fKeepOff.insert(track); state(track, VoiceLive::Bad, why); }
  fWin.notify("The microphone could not be opened. " + why, 3);
  return false;
}

void VoiceIn::begin(const std::string& track, const std::string& k) {
  fOn[track] = k;
  if (k == "cortex") { fSilent = 0; fAskAt = wall() + 0.6; }
  VoiceLive& v = fLive[track];
  v.on = true;
  v.now = wall();
  v.tone = VoiceLive::Good;
  v.line = k != "cortex" ? "" : fAllow ? "Allow the microphone in the question macOS shows" : kSing;
  if (k == "cortex" && fAllow) v.tone = VoiceLive::Warn;
  if (!fFrame.prefs.flag(kHint)) {
    fFrame.prefs.set(kHint, Json(true));
    fWin.notify(kHeadphones, 0);
  }
  if (onChange) onChange(track);
  wakeSoon();
}

void VoiceIn::failed(const std::string& error) {
  const std::string why = problem(error);
  fWin.notify("The microphone could not be opened. " + why, 3);
  std::vector<std::string> ids;
  for (auto& o : fOn) ids.push_back(o.first);
  fAllow = false;
  for (auto& id : ids) {
    if (fOn[id] != "cortex") { listen(id, false); continue; }
    fKeepOff.insert(id);  // the song keeps it on; the button tries again
    fOn.erase(id);
    fLive[id].on = false;
    fLive[id].level = -120;
    state(id, VoiceLive::Bad, why);
  }
  fF.syncMonitor();
}

void VoiceIn::songChanged() {
  song::Song* s = fArr.song();
  if (s != fSong) {  // another song: its tracks can have the same ids
    fSong = s;
    stopTeach();
    if (!fTest.empty()) testEnds(fTest);
    fOn.clear();
    fLive.clear();
    fOffs.clear();
    fLate.clear();
    fSinging.clear();
    fKitSent.clear();
    fArmed = fArr.armedTracks();
    fKeepOff.clear();
    fSeen.clear();
    fAllow = false;
    for (int i = 0; s && i < (int)s->tracks.size(); ++i)
      if (kind(*s, i) == "cortex") { fSeen.insert(s->tracks[(size_t)i].id); fKeepOff.insert(s->tracks[(size_t)i].id); }  // until its device shows
  }
  if (!s) return;
  std::vector<std::string> gone;
  for (auto& [id, k] : fOn) {
    const int ti = s->trackIndex(id);
    if (ti < 0 || kind(*s, ti) != k || (k == "cortex" && textOf(instOf(*s, ti), "src", "MIDI") == "MIDI")) gone.push_back(id);
    else if (k == "vxkit" || k == "sing") sendKit(id);
  }
  for (auto& id : gone) listen(id, false);
  // a Cortex is made for the microphone: a new one listens at once
  std::set<std::string> cortex;
  for (int i = 0; i < (int)s->tracks.size(); ++i) {
    if (kind(*s, i) != "cortex") continue;
    const std::string& id = s->tracks[(size_t)i].id;
    cortex.insert(id);
    const std::string from = textOf(instOf(*s, i), "src", "MIDI");
    if (from == "MIDI") { fKeepOff.erase(id); continue; }  // switched off; on again (Undo, the menu) counts as new
    if (!listens(id) && !fKeepOff.count(id) && mayListen(id, "cortex")) begin(id, "cortex");
  }
  for (auto& id : fSeen) if (!cortex.count(id)) fKeepOff.erase(id);
  fSeen = std::move(cortex);
}

void VoiceIn::armed() {
  const std::set<std::string> now = fArr.armedTracks(), was = std::exchange(fArmed, now);
  const song::Song* s = fArr.song();
  if (!s) return;
  for (auto& id : now) {
    if (was.count(id)) continue;
    const std::string k = kind(*s, s->trackIndex(id));
    if (k == "vxsyn" || k == "vxkit" || k == "sing") listen(id, true);
  }
}

// ------------------------------------------------------------------------------------------------ what the engine tells

void VoiceIn::line(const std::string& l, double age) {
  bool ok = false;
  const Json j = Json::parse(l, &ok);
  const std::string track = j.get("n");
  auto it = fOn.find(track);
  if (!ok || it == fOn.end()) return;
  VoiceLive& v = fLive[track];
  v.now = wall();
  if (j.get("ev") == "vxs" && it->second == "vxsyn") sang(v, track, j, age);
  else if (j.get("ev") == "vxp" && it->second == "sing") played(v, track, j, age);
  else if (j.get("ev") == "vxk" && (it->second == "vxkit" || (it->second == "sing" && drums(track)))) {
    if (j.find("m")) {
      v.level = j.getNum("m");
      if (it->second == "sing") {  // its picture shows how loud the hits are
        VoiceLive::Sung at{v.now, 0, 0};
        at.db = (float)v.level;
        v.sung.push_back(at);
        while (!v.sung.empty() && v.sung.front().t < v.now - kKeep) v.sung.pop_front();
      }
    }
    else if (j.find("h")) hit(v, track, j, age);
    else if (j.find("tl")) rang(v, track, j);
  }
}

// how long the Sing Synth listens before it is sure of a pitch: two periods of the lowest one, a step and the frames that confirm it
double VoiceIn::analysisMs(const std::string& track) const {
  const song::Song* s = fArr.song();
  const fm::Value I = s ? instOf(*s, s->trackIndex(track)) : fm::Value();
  const std::string lat = textOf(I, "lat", "balanced"), rng = textOf(I, "rng", "mid");
  const double lowest = rng == "low" ? 65 : rng == "high" ? 140 : 85, step = lat == "steady" ? 5 : 2.5;
  return 1000 / lowest + step * (1 + (lat == "fast" ? 2 : lat == "steady" ? 6 : 4)) + 4;
}

void VoiceIn::sang(VoiceLive& v, const std::string& track, const Json& j, double age) {
  const double ago = j.getNum("ago") / 1000 + age;
  v.level = j.getNum("m", -120);
  v.note = (int)std::lround(j.getNum("c"));
  v.sung.push_back({v.now - ago, (float)j.getNum("r"), (float)j.getNum("o")});
  while (!v.sung.empty() && v.sung.front().t < v.now - kKeep) v.sung.pop_front();
  // the note it plays, for Record: the take (or a clip slot) takes it when this track is recorded
  auto& tap = midiwin::hub().onNote;
  auto was = fSinging.find(track);
  if (!tap || (was == fSinging.end() ? 0 : was->second.notes.front()) == v.note) return;
  int pass = 0;
  const double beat = fArr.engine().heardBeat(ago + (analysisMs(track) + fInMs) / 1000, &pass);
  if (was != fSinging.end()) { tap(track, was->second.notes.front(), 0, false, beat, pass); fSinging.erase(was); }
  if (v.note <= 0 || !std::isfinite(beat)) return;
  tap(track, v.note, (float)std::clamp((v.level + 50) / 40, 0.3, 1.0), true, beat, pass);
  fSinging[track] = {0, {v.note}};
}

// what Sing hears and plays (native/instruments/sing_tell.h): the picture, and the notes for Record with their harmony
void VoiceIn::played(VoiceLive& v, const std::string& track, const Json& j, double age) {
  const song::Song* s = fArr.song();
  const fm::Value P = s ? singOf(*s, s->trackIndex(track)) : fm::Value();
  const double ago = j.getNum("ago") / 1000 + age, raw = j.getNum("r"), count = j.getNum("k");
  v.level = j.getNum("m", -120);
  v.note = (int)std::lround(j.getNum("c"));
  std::vector<int> now;
  if (v.note > 0) now.push_back(v.note);
  if (const Json* h = j.find("h"); h && v.note > 0) for (const Json& n : h->a) if (now.size() < 3) now.push_back((int)std::lround(n.num()));
  VoiceLive::Sung at{v.now - ago, (float)raw, (float)v.note};
  for (size_t i = 1; i < now.size(); ++i) at.with[i - 1] = (float)now[i];
  at.db = (float)v.level;
  at.no = (int)count;
  at.vel = (float)j.getNum("v", 0.8);
  v.sung.push_back(at);
  while (!v.sung.empty() && v.sung.front().t < v.now - kKeep) v.sung.pop_front();
  auto& tap = midiwin::hub().onNote;
  auto was = fSinging.find(track);
  if (!tap || (was == fSinging.end() ? now.empty() : was->second.notes == now && was->second.count == count)) return;
  // the voice began the note earlier: two periods of its pitch and the frames that had to agree
  const double heard = (raw > 0 ? 2000 / (440 * std::pow(2.0, (raw - 69) / 12)) : 8) + 4 * singFrames(textOf(P, "resp", "fast"));
  int pass = 0;
  const double beat = fArr.engine().heardBeat(ago + (heard + fInMs) / 1000, &pass);
  if (was != fSinging.end()) { for (int n : was->second.notes) tap(track, n, 0, false, beat, pass); fSinging.erase(was); }
  if (now.empty() || !std::isfinite(beat)) return;
  const double vel = std::clamp(j.getNum("v", 0.8), 0.05, 1.0), with = std::clamp(numOf(P, "hlev", 70), 0.0, 100.0) / 100;
  for (size_t i = 0; i < now.size(); ++i) tap(track, now[i], (float)(i ? std::max(0.02, vel * with) : vel), true, beat, pass);
  fSinging[track] = {count, now};
}

void VoiceIn::hit(VoiceLive& v, const std::string& track, const Json& j, double age) {
  const double ago = j.getNum("ago") / 1000 + age, peak = j.getNum("pk", -20);
  const int id = (int)j.getNum("h");
  auto show = [&](int pad, float sure, float vel = .8f) {
    v.hits.push_back({v.now, id, pad, sure, vel});
    if (v.hits.size() > 32) v.hits.pop_front();
  };
  if (const Json* f = j.find("fs")) {  // a taught hit
    if (v.teach < 0) return;
    Json one = Json::object();
    one.set("pk", Json(peak));
    for (const char* w : {"12", "20", "30"}) {
      const Json* x = f->find(w);
      if (!x || x->a.size() != kFeatures) return;
      one.set(w, *x);
    }
    Json list = learned().find(kPad[v.teach]) ? *learned().find(kPad[v.teach]) : Json::array();
    list.push(std::move(one));
    while (list.a.size() > kMostHits) list.a.erase(list.a.begin());
    learned().set(kPad[v.teach], std::move(list));
    const int pad = v.teach;
    show(pad, 1);
    play(track, pad, 0.8f);
    if (++v.taught >= VoiceLive::kTeach) {
      stopTeach();
      keepLearned();
      fWin.notify(std::string("Mouth Kit learned your ") + dev::mouth::name(pad) + ".", 1);
    }
    known();
    return;
  }
  const std::string cls = j.get("cls");
  int pad = -1;
  for (int i = 0; i < kPads; ++i) if (cls == kPad[i]) pad = i;
  if (pad < 0) return;
  float vel = (float)std::clamp(j.getNum("v", 0.8), 0.05, 1.0);
  if (const song::Song* s = fArr.song(); s && fOn[track] == "sing") {  // Sing's Loudness, as the engine played it
    const float a = (float)std::clamp(numOf(singOf(*s, s->trackIndex(track)), "vel", 100), 0.0, 100.0) / 100;
    vel = .85f * (1 - a) + a * vel;
  }
  show(pad, (float)j.getNum("conf"), vel);
  const Json* played = j.find("played");
  if (!played || !played->boolean()) play(track, pad, vel);  // another track plays the hits
  int pass = 0;
  const double beat = fArr.engine().heardBeat(ago + fInMs / 1000, &pass);
  if (!std::isfinite(beat)) return;
  const Late h{id, track, pad, std::max(0.3f, vel), beat, pass};
  if (pad == ClosedHat || pad == OpenHat) fLate.push_back(h);  // closed or open is known when it has rung out
  else write(h);
}

// 80 ms after a hit: a hat that still rings is the open one
void VoiceIn::rang(VoiceLive& v, const std::string& track, const Json& j) {
  const int id = (int)j.getNum("tl");
  const bool open = j.getNum("r") > -16;
  for (auto& h : v.hits)
    if (h.id == id && (h.pad == ClosedHat || h.pad == OpenHat)) h.pad = open ? OpenHat : ClosedHat;
  for (size_t i = 0; i < fLate.size(); ++i) {
    if (fLate[i].id != id || fLate[i].track != track) continue;
    Late h = fLate[i];
    fLate.erase(fLate.begin() + (long)i);
    const song::Song* s = fArr.song();
    if (open && h.pad == ClosedHat && s && !target(*s, s->trackIndex(track)).empty()) play(track, OpenHat, h.v * 0.8f);
    h.pad = open ? OpenHat : ClosedHat;
    write(h);
    return;
  }
}

void VoiceIn::write(const Late& h) {
  const song::Song* s = fArr.song();
  auto& tap = midiwin::hub().onNote;
  if (!s || !tap) return;
  const std::string to = target(*s, s->trackIndex(h.track));
  const std::string& t = to.empty() ? h.track : to;
  const int p = dev::mouth::kNotes[h.pad];
  tap(t, p, h.v, true, h.beat, h.pass);
  tap(t, p, 0, false, h.beat + 0.25, h.pass);
}

void VoiceIn::recordEnds() {
  for (const Late& h : std::exchange(fLate, {})) write(h);
}

// a pad heard at once: on the kit itself, or on the track it plays
void VoiceIn::play(const std::string& track, int pad, float v) {
  const song::Song* s = fArr.song();
  if (!s) return;
  const std::string to = target(*s, s->trackIndex(track));
  const std::string& t = to.empty() ? track : to;
  const int p = dev::mouth::kNotes[pad];
  for (size_t i = 0; i < fOffs.size(); ++i)
    if (fOffs[i].track == t && fOffs[i].pitch == p) { fArr.engine().note(t, false, p, 0); fOffs.erase(fOffs.begin() + (long)i); break; }
  fArr.engine().note(t, true, p, v);
  fOffs.push_back({t, p, wall() + (pad == OpenHat ? 0.9 : 0.45)});
}

// ------------------------------------------------------------------------------------------------ Mouth Kit: what it learned

std::string VoiceIn::target(const song::Song& s, int ti) const {
  const fm::Value I = instOf(s, ti), t = I.get("tgt");
  if (textOf(I, "preset", "") != "vxkit" || !t.isStr() || t.str().empty()) return "";
  const int to = s.trackIndex(std::string(t.str()));
  return to >= 0 && to != ti && instOf(s, to).isObj() ? std::string(t.str()) : "";
}

Json& VoiceIn::learned() {
  if (!fRead) {
    fRead = true;
    const Json j = fFrame.prefs.get(kLearned);
    fLearned = j.type == Json::Obj ? j : Json::object();
  }
  return fLearned;
}
void VoiceIn::keepLearned() { fFrame.prefs.set(kLearned, learned()); }
void VoiceIn::known() {
  for (auto& [id, k] : fOn) if (k == "vxkit" || k == "sing") { sendKit(id); if (onChange) onChange(id); }
}

void VoiceIn::sendKit(const std::string& track) {
  const song::Song* s = fArr.song();
  const int ti = s ? s->trackIndex(track) : -1;
  const bool sing = ti >= 0 && kind(*s, ti) == "sing";  // Sing in Drums mode has the same ear; its Gate, and its Response as the window
  if (sing && !drums(track)) { fKitSent.erase(track); return; }
  const fm::Value I = !s ? fm::Value() : sing ? singOf(*s, ti) : instOf(*s, ti);
  const std::string resp = textOf(I, "resp", "fast");
  const int window = !sing ? windowMs(I) : resp == "instant" ? 12 : resp == "steady" ? 30 : 20;
  const std::string w = std::to_string(window);
  Json ex = Json::array(), def = Json::array();
  double lo = 0, hi = -200;
  size_t hits = 0;
  for (int i = 0; i < kPads; ++i) {
    const Json* list = learned().find(kPad[i]);
    size_t n = 0;
    if (list)
      for (const Json& e : list->a) {
        const double pk = e.getNum("pk", -20);
        lo = std::min(lo, pk);
        hi = std::max(hi, pk);
        ++hits;
        const Json* f = e.find(w);
        if (list->a.size() < (size_t)kEnough || !f || f->a.size() != kFeatures) continue;
        Json x = Json::array();
        x.push(Json(i));
        for (const Json& q : f->a) x.push(q);
        ex.push(std::move(x));
        ++n;
      }
    if (!n && i <= OpenHat) def.push(Json(i));  // the built-in examples: kick, snare and the hats
  }
  if (hits < 6) { lo = -42; hi = -12; }  // how loud the user beatboxes: from the taught hits, once there are some
  else { lo -= 3; hi += 1; if (hi - lo < 12) lo = hi - 12; }
  const VoiceLive& v = fLive[track];
  Json c = Json::object();
  c.set("thr", Json(numOf(I, sing ? "gate" : "thr", -48)));
  c.set("D", Json(window));
  c.set("teach", Json(v.teach >= 0 ? 1 : 0));
  c.set("play", Json(s && target(*s, ti).empty() ? 1 : 0));
  c.set("lo", Json(lo));
  c.set("hi", Json(hi));
  c.set("def", std::move(def));
  c.set("ex", std::move(ex));
  const std::string cfg = c.dump();
  if (std::string& sent = fKitSent[track]; sent == cfg) return;
  else sent = cfg;
  fKitLast = track + cfg;
  fArr.engine().send("{\"cmd\":\"vxk\",\"track\":" + quoted(track) + ",\"cfg\":" + quoted(cfg) + "}", nullptr);
}

void VoiceIn::stopTeach() {
  for (auto& [id, v] : fLive) {
    if (v.teach < 0) continue;
    v.teach = -1;
    if (v.taught > 0) keepLearned();
    if (listens(id)) sendKit(id);
    if (onChange) onChange(id);
  }
}

// ------------------------------------------------------------------------------------------------ the buttons

const VoiceLive* VoiceIn::live(const std::string& track) {
  const song::Song* s = fArr.song();
  const int ti = s ? s->trackIndex(track) : -1;
  const std::string k = ti >= 0 ? kind(*s, ti) : "";
  if (k.empty()) return nullptr;
  VoiceLive& v = fLive[track];
  if (k == "vxkit") {
    for (int i = 0; i < kPads; ++i) { const Json* l = learned().find(kPad[i]); v.known[i] = l ? (int)l->a.size() : 0; }
    const std::string to = target(*s, ti);
    v.plays = to.empty() ? "" : s->tracks[(size_t)s->trackIndex(to)].name;
  } else if (k == "cortex") {
    names(v, ti);
    if (!v.on && fKeepOff.count(track) && v.tone != VoiceLive::Bad && textOf(instOf(*s, ti), "src", "MIDI") != "MIDI" && fShowSoon != track) {
      fShowSoon = track;  // it shows: the microphone goes on in a moment, not in the middle of drawing
      wakeSoon();
    }
    if (v.line.empty()) v.line = v.on ? kSing : "The microphone is off. Notes play Cortex.";
  }
  return &v;
}

void VoiceIn::names(VoiceLive& v, int ti) {
  const std::string uid = fFrame.prefs.text("audio.input");
  v.input = uid.empty() ? "System default" : "Chosen input (not connected)";
  for (const std::string& c : frame::settingChoices()["audio.input"])
    if (const size_t bar = c.find('|'); bar != std::string::npos && c.substr(0, bar) == uid) v.input = c.substr(bar + 1);
  const std::string in = fF.trackInput(ti);
  v.channel = in.find('+') != std::string::npos ? in.substr(0, in.find('+')) + " and " + in.substr(in.find('+') + 1) : in;
}

void VoiceIn::ask(const std::string& track, VoiceAsk what, SkPoint at) {
  song::Song* s = fArr.song();
  const int ti = s ? s->trackIndex(track) : -1;
  const std::string k = ti >= 0 ? kind(*s, ti) : "";
  if (k.empty()) {
    if (what == VoiceAsk::Listen) fWin.notify("Sing plays the instrument of its track: put it on an instrument track, switched on.", 1);
    return;
  }
  auto tick = [](const std::string& label, bool on, std::function<void()> run) {
    MenuItem m;
    m.label = label; m.check = true; m.checked = on; m.run = std::move(run);
    return m;
  };
  const int pad = std::clamp((int)numOf(instOf(*s, ti), "vsel", 0), 0, kPads - 1);
  switch (what) {
    case VoiceAsk::Listen: listen(track, !listens(track)); break;
    case VoiceAsk::Teach: {
      if (k != "vxkit") break;
      if (fLive[track].teach >= 0) { stopTeach(); break; }
      listen(track, true);
      if (!listens(track)) break;
      VoiceLive& v = fLive[track];
      v.teach = pad;
      v.taught = 0;
      sendKit(track);
      if (onChange) onChange(track);
      break;
    }
    case VoiceAsk::Forget:
    case VoiceAsk::ForgetAll: {
      Json left = Json::object();
      if (what == VoiceAsk::Forget) for (auto& [n, x] : learned().o) if (n != kPad[pad]) left.set(n, x);
      learned() = std::move(left);
      keepLearned();
      known();
      if (onChange) onChange(track);
      fWin.notify(what == VoiceAsk::Forget ? std::string("The ") + dev::mouth::name(pad) + " pad forgot your sound." : "Mouth Kit forgot every taught sound.", 0);
      break;
    }
    case VoiceAsk::Target: {
      const std::string cur = target(*s, ti);
      auto pick = [this, track](const std::string& to) {
        song::Song* s = fArr.song();
        const int ti = s ? s->trackIndex(track) : -1;
        if (ti < 0) return;
        s->editTrack(ti, "Mouth Kit plays", [&](fm::Value& t) {
          const fm::Value I = t.get("inst");
          t = fm::objWith(t, fm::key("inst"), to.empty() ? fm::objWithout(I, fm::key("tgt")) : fm::objWith(I, fm::key("tgt"), fm::Value::str(to)));
          return true;
        });
        fArr.edited(false);
        if (listens(track)) sendKit(track);
        if (onChange) onChange(track);
      };
      std::vector<MenuItem> items = {tick("Plays this kit", cur.empty(), [pick] { pick(""); })};
      for (int i = 0; i < (int)s->tracks.size(); ++i) {
        const std::string id = s->tracks[(size_t)i].id;
        if (i == ti || !instOf(*s, i).isObj()) continue;
        items.push_back(tick("Plays " + s->tracks[(size_t)i].name, cur == id, [pick, id] { pick(id); }));
      }
      ui::openMenu(fWin, items, at);
      break;
    }
    case VoiceAsk::Test: test(track, fTest != track); break;
    case VoiceAsk::Input: {
      const std::string cur = fFrame.prefs.text("audio.input");
      std::vector<MenuItem> items;
      for (const std::string& c : frame::settingChoices()["audio.input"]) {
        const size_t bar = c.find('|');
        if (bar == std::string::npos) continue;
        const std::string uid = c.substr(0, bar);
        items.push_back(tick(c.substr(bar + 1), uid == cur, [this, uid, track] {
          const bool again = fTest == track;
          if (again) testEnds(track);
          fFrame.prefs.set("audio.input", Json(uid));
          if (again) test(track, true);
          fWin.notify("Fortuan listens to and records from this input now (also in Settings > Audio).", 0);
          if (onChange) onChange(track);
        }));
      }
      ui::openMenu(fWin, items, at);
      break;
    }
    case VoiceAsk::Channel: ui::openMenu(fWin, fF.inputItems(ti), at); break;
  }
}

// ------------------------------------------------------------------------------------------------ Cortex: does the input hear me?

void VoiceIn::test(const std::string& track, bool on) {
  if (!fTest.empty()) testEnds(fTest);
  if (!on) return;
  if (fArr.engine().microphone(true) < 0) { state(track, VoiceLive::Bad, problem("microphone refused")); return; }
  fTest = track;
  fHeard = false;
  fTestOpen = !fF.monitorLine().empty();  // the input is open already
  fTestEnd = wall() + 8;
  fAskAt = 0;
  fLive[track].testing = true;
  fLive[track].level = -120;
  state(track, VoiceLive::Plain, fTestOpen ? "No signal yet: sing, speak or play into it" : "Opening the input\xE2\x80\xA6");
  wakeSoon();
  if (fTestOpen) return;
  const std::string uid = fFrame.prefs.text("audio.input");
  fArr.engine().send("{\"cmd\":\"input\",\"on\":true" + (uid.empty() ? std::string() : ",\"uid\":" + quoted(uid)) + "}", [this, track, no = ++fTestNo](const std::string& a) {
    if (no != fTestNo || fTest != track) return;
    bool ok = false;
    const Json j = Json::parse(a, &ok);
    const Json* o = j.find("ok");
    if (ok && o && o->boolean()) {
      fTestOpen = true;
      fTestEnd = wall() + 8;
      state(track, VoiceLive::Warn, "No signal yet: sing, speak or play into it");
      return;
    }
    fTest.clear();
    fLive[track].testing = false;
    state(track, VoiceLive::Bad, problem(j.get("error")));
  });
}

void VoiceIn::testEnds(const std::string& track) {
  ++fTestNo;
  fTest.clear();
  VoiceLive& v = fLive[track];
  v.testing = false;
  v.level = -120;
  if (fF.monitorLine().empty()) fArr.engine().send("{\"cmd\":\"vxin\",\"tracks\":\"[]\"}", nullptr);  // closes when nothing else needs it
  if (fHeard) state(track, VoiceLive::Good, listens(track) ? "Working: this input hears you" : "Working: this input hears you. Switch the microphone on to play Cortex");
  else state(track, VoiceLive::Warn, "No signal: check the cable, the channel or pick another input");
}

// how loud the input is: 12 times a second in a test, once a second while Cortex listens
void VoiceIn::level(const std::string& track) {
  const double t = wall();
  if (t < fAskAt || fAsking || fAllow) return;
  const bool testing = fTest == track;
  if (testing && !fTestOpen) return;
  fAskAt = t + (testing ? 0.08 : 1);
  fAsking = true;
  fArr.engine().send("{\"cmd\":\"status\"}", [this, track, testing](const std::string& a) {
    fAsking = false;
    bool ok = false;
    const Json j = Json::parse(a, &ok);
    if (!ok || !j.find("inPeak")) return;
    const double pk = song::inputPeak(song::InReader::Voice, j.getNum("inPeak")), db = pk > 1e-6 ? 20 * std::log10(pk) : -120;
    VoiceLive& v = fLive[track];
    if (testing) {
      if (fTest != track) return;
      v.level = std::max(db, v.level - 6);
      if (db > -50 && !fHeard) { fHeard = true; state(track, VoiceLive::Good, "Working: the input hears you"); }
      return;
    }
    if (!listens(track) || fTest == track) return;
    v.level = db;
    heard(db);
    fSilent = db > -100 ? 0 : fSilent + 1;
    const Json* m = j.find("monitor");
    const double in = m ? m->getNum("inRate") : 0, out = j.getNum("rate");
    if (const Json* o = j.find("inputOn"); o && !o->boolean()) state(track, VoiceLive::Bad, "No audio input is open: pick the input again");
    else if (fSilent >= 3) {  // not even noise: a microphone that is connected and allowed never gives that
      state(track, VoiceLive::Bad, "Only silence comes in: pick another input or channel");
      if (fSilent == 3) fF.syncMonitor(true);  // once more, from the start
#ifdef __APPLE__
      if (fSilent == 6) fWin.notify("The microphone gives only silence. If it is the right input: switch Fortuan off and on again in System Settings > Privacy & Security > Microphone, then start Fortuan again.", 3);
#else
      if (fSilent == 6) fWin.notify("The microphone gives only silence. Pick another input or channel in Cortex.", 3);
#endif
    }
    else state(track, VoiceLive::Good, (db > -55 ? "Cortex hears you" : std::string(kSing)) +
               (in > 0 && out > 0 && std::fabs(in - out) > 0.5 ? " (" + khz(in) + " to " + khz(out) + ")" : std::string()));
  });
}

// ------------------------------------------------------------------------------------------------ while it listens

// A voice stands out from the room: 12 dB above the quietest of the last while, so a fan or a noisy input alone does not count for
// long. The room's level falls at once and rises slowly (a held note is not the room), and what is louder than -23 dB always counts.
bool RoomNoise::voice(double db, double seconds) {
  if (db <= -100) return false;  // no input at all says nothing about the room
  fRoom = std::min({db, fRoom + 0.25 * std::clamp(seconds, 0.0, 10.0), -35.0});
  return db > std::max(-50.0, fRoom + 12);
}

void VoiceIn::heard(double db) {
  const double t = wall();
  if (fRoom.voice(db, t - fRoomAt)) fHeardAt = t;
  fRoomAt = t;
}

bool VoiceIn::cortexHears() const {
  if (wall() - fHeardAt > 8) return false;
  for (auto& [track, kind] : fOn) if (kind == "cortex") return true;
  return false;
}

void VoiceIn::tick() {
  if (const bool h = cortexHears(); h != fHears) { fHears = h; if (onHears) onHears(); }
  if (!fShowSoon.empty()) {
    const std::string id = std::exchange(fShowSoon, "");
    if (fKeepOff.erase(id)) fF.syncMonitor();
  }
  if (fOn.empty() && fTest.empty() && fOffs.empty()) return;
  wakeSoon();
  if (fAllow && wall() >= fAllowAt) {
    fAllowAt = wall() + 0.3;
    const int may = fArr.engine().microphone(false);
    if (may < 0) failed("microphone refused");
    else if (may > 0) {
      fAllow = false;
      for (auto& [id, k] : fOn) if (k == "cortex") { fAskAt = wall() + 0.6; fSilent = 0; state(id, VoiceLive::Good, kSing); }
      fF.syncMonitor(true);
    }
  }
  fArr.engine().poll();  // nothing else fetches the engine's lines this often while the song stands
  const double t = wall();
  for (size_t i = 0; i < fOffs.size();) {
    if (t < fOffs[i].at) { ++i; continue; }
    fArr.engine().note(fOffs[i].track, false, fOffs[i].pitch, 0);
    fOffs.erase(fOffs.begin() + (long)i);
  }
  if (!fTest.empty() && t > fTestEnd) testEnds(fTest);
  if (!fTest.empty()) level(fTest);
  std::vector<std::string> ids;
  for (auto& [id, k] : fOn) ids.push_back(id);
  for (auto& id : ids) {
    fLive[id].now = t;
    if (fOn[id] == "cortex" && fTest.empty()) level(id);
    else if (onChange) onChange(id);
  }
  if (!fTest.empty() && onChange) onChange(fTest);
}

}  // namespace fn::files
