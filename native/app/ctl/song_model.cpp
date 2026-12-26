// Fortuan Native (task NUI stage 12): ctl::Model over the open song (see song_model.h).
#include "devices/plug_face.h"
#include "ctl/song_model.h"
#include "core/parts_live.h"
#include "core/safe_text.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <set>

#include "arrange/arrange.h"
#include "devices/catalog.h"
#include "devices/mods.h"
#include "devices/song_link.h"
#include "edits.h"
#include "json.h"
#include "ctl/midi.h"
#include "midiwin/midiwin.h"
#include "mixer/mixer.h"
#include "pianoroll/note_ops.h"
#include "pianoroll/piano_roll.h"
#include "song/knobs.h"
#include "scene.h"

namespace fn::ctl {

namespace {
float toDb(float lin) { return lin > 1e-6f ? 20 * std::log10(lin) : -120.f; }
std::string low(std::string s) {
  for (auto& c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}
std::string shortText(const std::string& s) { return s.empty() ? "Clip" : utf8::cut(s, 24); }
std::string str(const fm::Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }
CLiveRow::Clip clipsIn(const song::Track& t, const song::Section& p) {  // what a track has in a part
  CLiveRow::Clip has = CLiveRow::None;
  for (const song::Clip& c : t.clips) {
    if (c.start >= p.start + p.len - 1e-6 || c.start + c.len <= p.start + 1e-6) continue;
    if (!c.mute) return CLiveRow::Sounds;
    has = CLiveRow::Muted;
  }
  return has;
}
}  // namespace

// Chord Match's note pads use the Push's key when their set has none
SongModel::SongModel(ui::ArrangeScreen& arr) : fArr(arr) {
  midiwin::hub().cm.pushKey = [this] { return midiwin::PadKey{keyRoot(), scale()}; };
}
SongModel::~SongModel() { midiwin::hub().cm.pushKey = nullptr; }

std::string SongModel::idOf(int i) {
  auto* s = fArr.song();
  return s && i >= 0 && i < (int)s->tracks.size() ? s->tracks[i].id : std::string();
}

std::vector<CTrack> SongModel::tracks() {
  std::vector<CTrack> r;
  auto* s = fArr.song();
  if (!s) return r;
  for (auto& t : s->tracks) {
    CTrack c;
    c.id = t.id;
    c.name = t.name;
    c.rgb = t.color & 0xffffff;
    c.inst = t.kind == "inst" || t.kind == "midi" || t.kind == "instrument";
    c.group = t.kind == "group";
    c.mute = t.mute;
    c.solo = t.solo;
    c.arm = fArr.armed(t.id);
    c.drum = c.inst && song::playsAsKit(str(s->trackValue((int)r.size()).get("inst").get("preset")), t.name);
    r.push_back(c);
  }
  return r;
}

int SongModel::selectedTrack() {
  auto* s = fArr.song();
  if (!s || s->tracks.empty()) return -1;
  return std::clamp(fArr.selTrack, 0, (int)s->tracks.size() - 1);
}
void SongModel::selectTrack(int i) {
  if (idOf(i).empty()) return;
  fArr.selectTrack(i);
  fArr.showRow(i);
  fArr.headers()->invalidate();
}

void SongModel::setArm(int i, bool on) {
  const std::string id = idOf(i);
  if (id.empty() || fArr.armed(id) == on) return;
  fArr.arm(id, on);
}
void SongModel::newTrack() { run("track.newInstrument"); }
void SongModel::setMute(int i, bool on) {
  auto* s = fArr.song();
  if (s && i >= 0 && i < (int)s->tracks.size() && s->tracks[i].mute != on) fArr.toggleTrack(i, "mute");
}
void SongModel::setSolo(int i, bool on) {
  auto* s = fArr.song();
  if (s && i >= 0 && i < (int)s->tracks.size() && s->tracks[i].solo != on) fArr.toggleTrack(i, "solo");
}
void SongModel::pressSolo(int i, bool other) { fArr.pressFlag(ui::ArrangeScreen::Flag::Solo, {i}, other); }
void SongModel::pressArm(int i, bool other) { fArr.pressFlag(ui::ArrangeScreen::Flag::Arm, {i}, other); }

// ---- parameters
std::string SongModel::pid(const std::string& id) {
  if (id.rfind("hd:", 0) == 0) return "t:" + id.substr(3) + ":vol";
  if (id.rfind("hp:", 0) == 0) return "t:" + id.substr(3) + ":pan";
  return id;
}

std::vector<std::pair<std::string, std::string>> SongModel::returns() {
  std::vector<std::pair<std::string, std::string>> r;
  if (auto* s = fArr.song())
    for (auto& t : s->tracks) if (t.kind == "return") r.push_back({t.id, t.name});
  return r;
}

CParam SongModel::param(const std::string& id) {
  CParam p;
  auto* s = fArr.song();
  if (!s) return p;
  const std::string q = pid(id);
  const double n = fArr.knobNow(q);
  if (n < 0) return p;
  p.id = id;
  p.norm = n;
  if (const int m = ui::ArrangeScreen::liveMacroOf(q); m >= 0) {  // a macro of the part Live plays
    p.name = fArr.liveMacroName(m);
    p.text = paramText(id, n);
    return p;
  }
  if (q == "ms") {
    char b[32];
    std::snprintf(b, sizeof b, n <= 0.001 ? "-inf dB" : "%.1f dB", song::taperDb(n));
    p.name = "Master";
    p.text = b;
    return p;
  }
  const song::Knob k = song::findKnob(song::knobTracks(s->shown(), q), q);
  p.name = k.label;
  p.text = k.text(n);
  p.bipolar = k.kind == song::Knob::Pan || (k.kind == song::Knob::Stage && k.key != "z") || (k.def && k.def->lo < 0 && std::fabs(k.def->lo + k.def->hi) < 1e-9);
  return p;
}
void SongModel::setParam(const std::string& id, double n) { fArr.turnKnob(pid(id), n); }
void SongModel::gestureBegin(const std::string& id) { fArr.holdKnob(pid(id), true); }
void SongModel::gestureEnd(const std::string& id) { fArr.holdKnob(pid(id), false); }

std::string SongModel::paramLabel(const std::string& id) {
  auto* s = fArr.song();
  const std::string q = pid(id);
  if (!s || q.empty()) return {};
  if (const int m = ui::ArrangeScreen::liveMacroOf(q); m >= 0)
    return m == ui::ArrangeScreen::kFillKey ? "Live, Fill" : "Live, " + (m == song::kPadX ? std::string("XY pad left to right") : m == song::kPadY ? "XY pad down to up" : "macro " + std::to_string(m + 1)) + " of the part that plays";
  if (q == "ms") return "Master volume";
  const song::Knob k = song::findKnob(song::knobTracks(s->shown(), q), q);
  if (!k) return {};
  const std::string track = k.ti >= 0 && k.ti < (int)s->tracks.size() ? s->tracks[k.ti].name : "";
  return (track.empty() ? "" : track + ", ") + (k.device.empty() ? k.label : k.device + ": " + k.label);
}

double SongModel::paramDefault(const std::string& id) {
  auto* s = fArr.song();
  const std::string q = pid(id);
  if (const int m = ui::ArrangeScreen::liveMacroOf(q); m >= 0) return m == song::kPadX || m == song::kPadY ? 0.5 : 0;
  if (q == "ms") return song::taperPos(0);
  const song::Knob k = s ? song::findKnob(song::knobTracks(s->shown(), q), q) : song::Knob();
  if (k.kind == song::Knob::Pan) return .5;
  if (k.kind == song::Knob::Vol) return song::gainPos(.8);  // a new track's level
  if (k.kind == song::Knob::Stage) return k.norm(k.key == "y" ? fm::scene::kStageY : 0);  // two metres in front, at ear height
  return k.def ? k.norm(k.def->def) : k ? k.base() : 0;
}

std::string SongModel::paramText(const std::string& id, double n) {
  auto* s = fArr.song();
  const std::string q = pid(id);
  if (!s) return {};
  if (const int m = ui::ArrangeScreen::liveMacroOf(q); m >= 0) return m == ui::ArrangeScreen::kFillKey ? n >= 0.5 ? "on" : "off" : std::to_string((int)std::lround(n * 100)) + " %";
  if (q == "ms") {
    char b[32];
    std::snprintf(b, sizeof b, n <= 0.001 ? "-inf dB" : "%.1f dB", song::taperDb(n));
    return b;
  }
  const song::Knob k = song::findKnob(song::knobTracks(s->shown(), q), q);
  return k ? k.text(n) : std::string();
}

std::string SongModel::songMaps() {
  auto* s = fArr.song();
  const fm::Value v = s ? s->value().get("ctl") : fm::Value();
  return v.isObj() ? fm::json::toText(v) : std::string();
}
void SongModel::setSongMaps(const std::string& text) {
  auto* s = fArr.song();
  if (!s) return;
  fm::Value v;
  std::string err;
  if (!text.empty() && !fm::json::read(text, v, err)) return;
  s->setTop("ctl", v, "Controller mappings");
  fArr.edited(false);
}

std::vector<CDevice> SongModel::devices(int track) {
  auto* s = fArr.song();
  const std::string id = idOf(track);
  if (id.empty()) return {};
  const bool live = fArr.livePlay().on();
  if (fDevTrack == id && fDevVersion == s->version && fDevLive == live && !fDevs.empty()) return fDevs;
  std::vector<CDevice> r;
  r.push_back(CDevice{"Track", true, {}});
  std::string last;  // the device part of the id: two of the same effect stay two devices
  for (const song::Knob& k : song::knobsOf(s->shown().get("tracks"), track, true)) {
    if (k.kind == song::Knob::Inst || k.kind == song::Knob::Fx || k.kind == song::Knob::Mod) {
      const std::string dev = k.pid.substr(0, k.pid.size() - k.key.size());
      if (dev != last) { r.push_back(CDevice{k.device, false, {}}); last = dev; }
    }
    r.back().params.push_back(k.pid);
  }
  if (live) {  // Live: the macros and the pad of the part that plays, behind the track's devices so those keep their places
    r.push_back(CDevice{"Live macros", false, {}});
    for (int m = 0; m < song::kPartHands; ++m) r.back().params.push_back(ui::ArrangeScreen::liveMacroPid(m));
  }
  fDevLive = live;
  fDevTrack = id;
  fDevVersion = s->version;
  fDevs = r;
  return r;
}

void SongModel::note(int track, bool on, int pitch, float vel) {
  const std::string id = idOf(track);
  if (id.empty()) return;
  fArr.engine().live(id, on ? "on" : "off", pitch, vel);
  if (!on && fPress.count(id) && fPress[id].count(pitch)) pressure(track, pitch, 0);  // a pad that was let go presses no more
  if (on) fArr.midiSeen(pitch);  // the transport bar's MIDI light
  fArr.played(id, pitch, vel, on, midiEventAge());  // Capture and Record hear it too
}
void SongModel::pressure(int track, int pitch, float v) {
  const std::string id = idOf(track);
  if (id.empty()) return;
  if (v > .2f) addPressure(track, id);
  // the instrument has one pressure for all its notes: the hardest pad counts
  std::map<int, float>& held = fPress[id];
  auto most = [&] { float m = 0; for (auto& [p, x] : held) m = std::max(m, x); return m; };
  const float before = most();
  if (v > 0) held[pitch] = v; else held.erase(pitch);
  if (const float now = most(); now != before) fArr.engine().live(id, "press", pitch, now);
}
// The first firm press on an instrument gives its track a Pressure modulator on the knob that suits it, once (the old app's way).
// Taken out or undone it stays out: the track remembers ("przNo"), and so does this run.
void SongModel::addPressure(int track, const std::string& id) {
  auto* s = fArr.song();
  if (!s) return;
  const fm::Value T = s->value().get("tracks"), t = T.at((size_t)track), M = t.get("mods"), no = t.get("przNo");
  if (!fPressAsked.insert(id + " " + str(t.get("inst").get("preset"))).second || no.isNum() || (no.isBool() && no.boolean())) return;
  for (size_t i = 0; i < M.size(); ++i) if (M.at(i).get("type").str() == "prs") return;
  const std::string pid = song::pressureKnob(T, track);
  if (pid.empty()) return;
  fm::ObjBuilder r;
  r.set(fm::key("pid"), fm::Value::str(pid));
  r.set(fm::key("d"), fm::Value::num(.35));
  std::vector<fm::Value> mods;
  for (size_t i = 0; i < M.size(); ++i) mods.push_back(M.at(i));
  mods.push_back(fm::objWith(fm::objWith(dev::newModulator("prs"), fm::key("dev"), fm::Value::str("inst")), fm::key("routes"), fm::makeArr({r.build()})));
  s->editTrack(track, "Pressure modulator", [&](fm::Value& v) {
    v = fm::objWith(fm::objWith(v, fm::key("mods"), fm::makeArr(std::move(mods))), fm::key("przNo"), fm::Value::num(1));
    return true;
  });
  fArr.hEdited(false);
}
void SongModel::bend(int track, float v) {
  const std::string id = idOf(track);
  if (!id.empty()) fArr.engine().live(id, "bend", 0, v);
}
void SongModel::mpe(int track, const char* kind, int channel, int pitch, float v) {
  const std::string id = idOf(track), k = kind;
  if (id.empty()) return;
  fArr.engine().mpe(id, kind, channel, pitch, v);
  if (k == "on") fArr.midiSeen(pitch);
  if (k == "on" || k == "off") fArr.played(id, pitch, v, k == "on", midiEventAge());
  else if (fArr.onPlayedExpr) fArr.onPlayedExpr(id, pitch, k[0], v, midiEventAge());
}
// The voices for the fingers cost memory and a new scene, so a track gets them when it is first played this way and keeps
// them: going back and forth between tracks loads nothing again.
void SongModel::mpeTracks(const std::vector<int>& tracks) {
  auto* s = fArr.song();
  if (!s) return;
  std::set<std::string> now;
  for (int t : tracks) if (const std::string id = idOf(t); !id.empty()) now.insert(id);
  std::set<std::string> next = s->mpeTracks;
  next.insert(now.begin(), now.end());
  if (now.empty() || next.size() > 4) next = now;
  if (next == s->mpeTracks) return;
  s->mpeTracks = std::move(next);
  fArr.sendAgain();
}
void SongModel::cc(int track, int num, float v) {
  const std::string id = idOf(track);
  if (!id.empty()) fArr.engine().live(id, "cc", num, v);
}

// ---- the key: the piano roll's. Without one there the pads keep their own (C major to start with)
void SongModel::syncKey() {
  const ui::PianoRoll* r = fArr.pianoRoll();
  if (r && r->scale > 0) { fRoot = r->root; fScale = r->scale; }
}
std::string SongModel::scaleName() {
  syncKey();
  return low(pr::scales()[(size_t)fScale].name);
}
std::vector<int> SongModel::scale() {
  syncKey();
  std::vector<int> r;
  for (int i = 0; i < 12; i++)
    if (pr::scales()[(size_t)fScale].mask >> i & 1) r.push_back(i);
  return r;
}
std::vector<std::string> SongModel::scaleNames() {
  std::vector<std::string> r;
  for (auto& s : pr::scales()) r.push_back(low(s.name));
  return r;
}
void SongModel::setKey(int root, const std::string& s) {
  fRoot = (root % 12 + 12) % 12;
  for (size_t i = 0; i < pr::scales().size(); ++i)
    if (low(pr::scales()[i].name) == s) fScale = (int)i;
  if (ui::PianoRoll* r = fArr.pianoRoll()) r->setKey(fRoot, fScale);
}

bool SongModel::playing() { return fArr.playing(); }
void SongModel::play() { if (!fArr.playing()) fArr.togglePlay(); }
void SongModel::stop() { if (fArr.playing()) fArr.togglePlay(); }
double SongModel::beat() { return fArr.playing() ? fArr.beatNow() : fArr.cursor(); }
void SongModel::setBeat(double b) { fArr.locate(std::max(0.0, b)); }
double SongModel::bpm() { return fArr.song() ? fArr.song()->bpm : 120; }
double SongModel::tempoNow() { return fArr.song() ? fArr.song()->tempo.bpmAt(beat()) : 120; }
Model::BarPos SongModel::barAt(double b) {
  if (!fArr.song()) return Model::barAt(b);
  const song::SigMap::Pos p = fArr.song()->sigs.pos(std::max(0.0, b));
  return {p.bar, p.start, p.len, 4.0 / p.sig->d};
}
void SongModel::setBpm(double b) { fArr.setBpm(b); }

bool SongModel::loop() { bool on = false; double a, b; return fArr.loopNow(on, a, b) && on; }  // an open clip's own loop too
void SongModel::setLoop(bool on) { if (on != loop()) fArr.toggleLoop(); }
bool SongModel::mixerOpen() { return !fArr.mixer()->hidden(); }
void SongModel::openMixer(bool o) { if (fArr.song() && o != mixerOpen()) fArr.toggleMixer(); }

// the selected MIDI clips, else the selected track's clip at the playhead
void SongModel::quantize(int perBeat, double amount) {
  auto* s = fArr.song();
  if (!s || perBeat < 1) return;
  std::vector<std::string> ids = fArr.selected();
  if (ids.empty()) ids = {stepClip(selectedTrack(), false)};
  const size_t steps = s->history().undoSteps().size();
  int n = 0;
  for (auto& id : ids) {
    int t, c;
    if (!s->findClip(id, t, c) || !s->tracks[t].clips[c].midi) continue;
    auto ns = s->clipNotes(id);
    for (auto& x : ns) {
      const double q = (std::round(x.s * perBeat) / perBeat - x.s) * amount;
      x.qo += q;
      x.s += q;
    }
    n += s->setClipNotes(id, std::move(ns), false, "Quantize");
  }
  if (n > 1) s->squashSince(steps, "Quantize");
  if (n) fArr.edited(true);
  else if (app.notify) app.notify("Select a MIDI clip to quantize");
}

float SongModel::levelDb(int track) {
  auto& m = fArr.meters();
  return track >= 0 && track < (int)m.size() ? toDb(std::max(m[track].l, m[track].r)) : -120.f;
}
float SongModel::masterDb() { return toDb(fArr.masterLv); }

// ---- Session mode of the grids (ctl/grid.h): a row = a part of the song, as Live plays them. Without Live (core/parts_live.h) the
// clip launcher: the rows of the Clips view, the docked loops last
std::string SongModel::sceneId(int row) {
  auto* s = fArr.song();
  if (!s || row < 0) return "";
  const auto o = s->ses.order();
  return row < (int)o.size() ? s->ses.scenes[o[row]].id : "";
}
int SongModel::scenes() {
  auto* s = fArr.song();
  if (partsLive) return s ? (int)s->sections.size() : 0;
  return s ? (int)s->ses.scenes.size() : 0;
}
Slot SongModel::slot(int track, int scene) {
  if (partsLive) {
    auto* s = fArr.song();
    if (!s || track < 0 || track >= (int)s->tracks.size() || scene < 0 || scene >= scenes()) return Slot::Empty;
    const song::Track& t = s->tracks[(size_t)track];
    const song::Section& p = s->sections[(size_t)s->partOrder()[(size_t)scene]];
    if (clipsIn(t, p) == CLiveRow::None) return Slot::Empty;
    const song::LivePlay& L = fArr.livePlay();
    if (!L.on() || !playing() || p.id.empty()) return Slot::Stopped;
    if (!L.held(t.id) && p.id == L.waiting()) return Slot::Queued;
    return p.id == (L.held(t.id) ? L.heldPart(t.id) : L.part()) ? Slot::Playing : Slot::Stopped;
  }
  const std::string t = idOf(track), sc = sceneId(scene);
  if (t.empty() || sc.empty() || !fArr.song()->ses.slot(t, sc)) return Slot::Empty;
  const song::LaunchState* st = fArr.launcher().state(t);
  if (st && st->queued == sc) return Slot::Queued;
  return st && st->playing == sc ? Slot::Playing : Slot::Stopped;
}
uint32_t SongModel::slotColor(int track, int) {
  auto* s = fArr.song();
  return s && track >= 0 && track < (int)s->tracks.size() ? s->tracks[track].color & 0xffffff : 0;
}
void SongModel::launch(int track, int scene) {
  if (partsLive) { launchScene(scene); return; }
  const std::string t = idOf(track), sc = sceneId(scene);
  if (t.empty() || sc.empty()) return;
  auto& L = fArr.launcher();
  L.transport = fArr.playing();
  // by the same rules as a click on the slot; a pad does not say when it is let go, so a "held" clip starts and plays on
  const bool held = fArr.song()->ses.pressOf(t, sc) == "hold";
  if (!(held ? L.launch(t, sc, fArr.beatNow()) : fArr.hPress(t, sc)) && app.notify) app.notify("Could not launch this clip");
  fArr.clipsView()->refresh();
}
void SongModel::launchScene(int scene) {
  if (partsLive) { if (scene < scenes()) livePart(scene, false); return; }
  const std::string sc = sceneId(scene);
  if (sc.empty()) return;
  auto& L = fArr.launcher();
  L.transport = fArr.playing();
  fArr.hScene(sc);
  fArr.clipsView()->refresh();
}
void SongModel::stopTrack(int track) {
  if (partsLive) return;
  const std::string t = idOf(track);
  auto& L = fArr.launcher();
  if (t.empty() || !L.state(t)) return;  // it plays its song clips: an empty pad leaves them alone
  L.transport = fArr.playing();
  L.stop(t, fArr.beatNow());
  fArr.clipsView()->refresh();
}

// ---- the browser on the display: the app's catalog
namespace {
struct Grp { std::string name; uint32_t rgb = 0; std::vector<const dev::DeviceDef*> items; };
std::vector<Grp> groupsOf(int kind) {
  std::vector<Grp> r;
  auto add = [&](bool inst) {
    for (auto& g : dev::Catalog::get().groups(inst)) r.push_back({g.name, g.color & 0xffffff, g.items});
  };
  if (kind != 1) add(true);
  if (kind != 3) add(false);
  return r;
}
std::string folderOf(const dev::Preset& p) { return p.folder.empty() ? "Presets" : p.folder; }
std::vector<std::string> foldersOf(const dev::DeviceDef& d) {
  std::vector<std::string> r;
  for (auto& p : d.presets)
    if (std::find(r.begin(), r.end(), folderOf(p)) == r.end()) r.push_back(folderOf(p));
  return r;
}
std::vector<const dev::Preset*> inFolder(const dev::DeviceDef& d, int g) {
  std::vector<const dev::Preset*> r;
  const auto fs = foldersOf(d);
  if (g >= 0 && g < (int)fs.size())
    for (auto& p : d.presets)
      if (folderOf(p) == fs[(size_t)g]) r.push_back(&p);
  return r;
}
// the preset the device stands on now: every value it sets is there
bool matches(const dev::DeviceDef& d, const dev::DeviceState& s, const dev::Preset& p) {
  for (auto& [k, v] : p.num)
    if (d.param(k) && std::fabs(s.get(d, k) - v) > 1e-6 * std::max(1.0, std::fabs(v))) return false;
  for (auto& [k, v] : p.text) {
    auto it = s.s.find(k);
    if (it == s.s.end() || it->second != v) return false;
  }
  return !p.num.empty() || !p.text.empty();
}
int at(const std::vector<int>& p, size_t i) { return i < p.size() ? p[i] : 0; }
}  // namespace

// ---- Live: the parts as the row on the screen has them
CLive SongModel::live() {
  CLive r;
  auto* s = fArr.song();
  r.can = partsLive && s;
  if (!r.can) return r;
  const song::LivePlay& L = fArr.livePlay();
  r.on = L.on();
  r.when = L.when();
  for (const int i : s->partOrder()) {
    const song::Section& p = s->sections[(size_t)i];
    const int n = (int)r.parts.size();
    r.parts.push_back({p.name, p.color & 0xffffff});
    if (!r.on || p.id.empty()) continue;
    if (p.id == L.part()) { r.part = n; r.times = p.times; r.stops = p.times > 0 && p.thenStop && L.waiting().empty(); }
    if (p.id == L.waiting()) r.wait = n;
    else if (p.id == L.following()) r.next = n;
  }
  if (r.on) { r.round = std::max(1, L.now().pass); r.left = L.left(); }
  if (r.on) { r.song = fArr.liveNext.name; r.songSays = fArr.liveNext.words; r.songWaits = fArr.liveNext.waits; }
  return r;
}
CLiveRow SongModel::liveRow(int track) {
  CLiveRow r;
  auto* s = fArr.song();
  if (!s || track < 0 || track >= (int)s->tracks.size()) return r;
  const song::Track& t = s->tracks[(size_t)track];
  const song::LivePlay& L = fArr.livePlay();
  r.held = L.held(t.id);
  const std::string in = L.heldPart(t.id);
  for (const int i : s->partOrder()) {
    const song::Section& p = s->sections[(size_t)i];
    if (r.held && p.id == in) r.heldPart = (int)r.clips.size();
    r.clips.push_back(clipsIn(t, p));
  }
  return r;
}
void SongModel::setLive(bool on) {
  if (partsLive && fArr.song()) fArr.livePlay().setOn(on, fArr.beatNow());
}
std::string SongModel::livePart(int part, bool copy) {
  auto* s = fArr.song();
  if (!s || part < 0) return "";
  const std::vector<int> o = s->partOrder();
  if (part < (int)o.size()) { fArr.playPart(o[(size_t)part]); return ""; }
  if (copy && !(fArr.livePlay().on() && s->partById(fArr.livePlay().part()) >= 0)) return "Play the part to copy first";
  run(copy ? "live.copy" : "live.new.8");
  const std::vector<int> now = s->partOrder();
  if (now.size() <= o.size()) return "";
  const std::string name = s->sections[(size_t)now.back()].name;
  return copy ? name + ": a copy to change, beside the song" : name + ": 8 empty bars beside the song";
}
void SongModel::liveHold(int track) {
  auto& L = fArr.livePlay();
  const std::string t = idOf(track);
  if (!t.empty() && L.on()) L.hold(t, !L.held(t));
}

CList SongModel::browse(int kind, int level, const std::vector<int>& path) {
  CList l;
  if (kind == 2) {
    const auto ds = fArr.song() ? dev::devicesOfTrack(fArr.song()->trackValue(selectedTrack())) : std::vector<dev::DeviceState>();
    const int i = at(path, 1);
    const dev::DeviceDef* d = i >= 0 && i < (int)ds.size() ? dev::defOf(ds[(size_t)i]) : nullptr;
    l.title = level == 0 ? "Group" : level == 1 ? "Device" : "Preset";
    if (level == 1)
      for (auto& s : ds) {
        const dev::DeviceDef* q = dev::defOf(s);
        l.items.push_back(q ? q->name : s.type);
      }
    else if (d && level == 0) l.items = foldersOf(*d);
    else if (d)
      for (auto* p : inFolder(*d, at(path, 0))) l.items.push_back(p->name);
    return l;
  }
  const auto gs = groupsOf(kind);
  const int g = at(path, 0);
  if (level == 0) {
    l.title = "Group";
    for (auto& x : gs) { l.items.push_back(x.name); l.colors.push_back(x.rgb); }
    return l;
  }
  if (g < 0 || g >= (int)gs.size()) return l;
  const auto& ds = gs[(size_t)g].items;
  l.newTrack = !ds.empty() && ds[0]->inst;
  if (level == 1) {
    l.title = l.newTrack ? "Instrument" : "Effect";
    for (auto* d : ds) { l.items.push_back(d->name); l.colors.push_back(gs[(size_t)g].rgb); }
    return l;
  }
  l.title = "Preset";
  l.items.push_back("Default");
  const int i = at(path, 1);
  if (i >= 0 && i < (int)ds.size())
    for (auto& p : ds[(size_t)i]->presets) l.items.push_back(p.name);
  return l;
}

std::vector<int> SongModel::browseStart(int kind, int device, int row) {
  if (kind != 2 || !fArr.song()) return {0, 0, 0};
  const auto ds = dev::devicesOfTrack(fArr.song()->trackValue(selectedTrack()));
  if (row < 0) row = device > 0 ? device - 1 : 0;  // devices() starts with the track's own controls
  row = std::clamp(row, 0, std::max(0, (int)ds.size() - 1));
  if (ds.empty()) return {0, 0, 0};
  const dev::DeviceState& s = ds[(size_t)row];
  if (const dev::DeviceDef* d = dev::defOf(s))
    for (int g = 0; g < (int)foldersOf(*d).size(); ++g) {
      const auto ps = inFolder(*d, g);
      for (int i = 0; i < (int)ps.size(); ++i)
        if (matches(*d, s, *ps[(size_t)i])) return {g, row, i};
    }
  return {0, row, 0};
}

bool SongModel::applyPreset(const std::vector<int>& path, bool live) {
  auto* s = fArr.song();
  const int t = selectedTrack();
  if (!s || t < 0) return false;
  const fm::Value T = s->trackValue(t);
  auto ds = dev::devicesOfTrack(T);
  const int row = at(path, 1);
  if (row < 0 || row >= (int)ds.size()) return false;
  dev::DeviceState st = ds[(size_t)row];
  const dev::DeviceDef* d = dev::defOf(st);
  if (!d) return false;
  const auto ps = inFolder(*d, at(path, 0));
  const int i = at(path, 2);
  if (i < 0 || i >= (int)ps.size()) return false;
  if (st.type == "vst3") {  // the plug-in's own list; its settings are not the song's
    if (dev::plugPreset) dev::plugPreset(st.s["key"], ps[(size_t)i]->id);
    return true;
  }
  const char* key = st.inst ? "inst" : "fx";
  if (!fTry.on) { s->endGesture(); fTry = {true, idOf(t), key, T.get(key), s->history().undoSteps().size()}; }
  st.apply(*d, *ps[(size_t)i]);
  fm::Value v;
  if (st.inst) v = dev::instValue(T.get("inst"), st);
  else {
    std::vector<fm::Value> xs;
    const fm::Value F = T.get("fx");
    for (size_t k = 0; k < F.size(); ++k) xs.push_back(str(F.at(k).get("id")) == st.id ? dev::fxValue(F.at(k), st) : F.at(k));
    v = fm::makeArr(std::move(xs));
  }
  if (!s->setTrackDevices(t, key, std::move(v), true)) return false;
  if (!live) { s->endGesture(); fTry = Try(); }
  fArr.edited(true);
  return true;
}

void SongModel::browsePreview(int kind, const std::vector<int>& path) { if (kind == 2) applyPreset(path, true); }

void SongModel::browseCancel() {
  if (!fTry.on) return;
  const Try y = fTry;
  fTry = Try();
  auto* s = fArr.song();
  const int t = s ? s->trackIndex(y.track) : -1;
  if (t < 0) return;
  s->endGesture();
  if (s->history().undoSteps().size() == y.steps + 1) s->undo();  // only the trying: it leaves no step behind
  else s->setTrackDevices(t, y.key, y.was, false);
  fArr.edited(true);
}

void SongModel::browseAdd(int kind, const std::vector<int>& path) {
  if (kind == 2) { applyPreset(path, false); return; }
  auto* s = fArr.song();
  const auto gs = groupsOf(kind);
  const int g = at(path, 0), i = at(path, 1), p = at(path, 2) - 1;  // preset 0 = Default
  if (!s || g < 0 || g >= (int)gs.size() || i < 0 || i >= (int)gs[(size_t)g].items.size()) return;
  const dev::DeviceDef& d = *gs[(size_t)g].items[(size_t)i];
  dev::DeviceState st = dev::DeviceState::fresh(d, d.inst ? "inst" : "fx" + fm::edits::newId());
  if (p >= 0 && p < (int)d.presets.size()) st.apply(d, d.presets[(size_t)p]);
  if (d.inst) {
    if (app.addInstrument) app.addInstrument(d.type, dev::instValue(fm::Value(), st));
    fArr.showRow(selectedTrack());
    return;
  }
  const int t = selectedTrack();
  const bool ok = s->editTrack(t, "Add effect", [&](fm::Value& v) {
    std::vector<fm::Value> xs;
    const fm::Value F = v.get("fx");
    for (size_t k = 0; k < F.size(); ++k) xs.push_back(F.at(k));
    xs.push_back(dev::fxValue(fm::Value(), st));
    v = fm::objWith(v, fm::key("fx"), fm::makeArr(std::move(xs)));
    return true;
  });
  if (ok) fArr.edited(true);
}

// ---- drum kits: the kit's 16 pads (inst.pads) in their type colours (the page's DTYPE); a kit without pads gets the usual 16
namespace {
uint32_t padRgb(const std::string& type, const std::string& name) {
  std::string k = type + " " + name;
  for (auto& c : k) c = (char)std::tolower((unsigned char)c);
  auto has = [&](const char* w) { return k.find(w) != std::string::npos; };
  if (has("off") || has("empty")) return 0x555555;
  if (has("kick") || has("bd")) return 0xff3b3b;
  if (has("snare") || has("sd")) return 0xff8c1a;
  if (has("clap") || has("rim")) return 0xffd21a;
  if (has("hat") || has("hh") || has("shak")) return 0x3ddc5a;
  if (has("tom")) return 0x9b5cff;
  if (has("crash") || has("ride") || has("cym")) return 0x22d3ee;
  if (has("conga") || has("cow") || has("bell") || has("perc")) return 0xff4fa3;
  if (has("smp") || has("slice")) return 0x3b82f6;
  return 0x8a8aa0;
}
}  // namespace

std::vector<CDrumPad> SongModel::drumPads(int track) {
  auto* s = fArr.song();
  if (!s || track < 0 || track >= (int)s->tracks.size()) return {};
  std::vector<CDrumPad> r;
  fm::Value pads = s->trackValue(track).get("inst").get("pads");
  if (pads.isArr() && pads.size() > 0) {
    for (size_t i = 0; i < pads.size() && i < 16; i++) {
      fm::Value p = pads.at(i);
      CDrumPad d;
      d.name = std::string(p.get("name").str());
      const std::string type(p.get("type").str());
      d.empty = type == "off";
      d.mute = p.get("mute").isBool() && p.get("mute").boolean();
      d.rgb = padRgb(type, d.name);
      r.push_back(d);
    }
    return r;
  }
  static const char* names[16] = {"Kick", "Snare", "Clap", "Closed hat", "Open hat", "Low tom", "Mid tom", "High tom",
                                  "Crash", "Ride", "Rim", "Shaker", "Conga", "Cowbell", "Perc 1", "Perc 2"};
  for (auto* n : names) r.push_back(CDrumPad{n, padRgb("", n), false, false});
  return r;
}

std::string SongModel::stepClip(int track, bool make) {
  auto* s = fArr.song();
  if (!s || track < 0 || track >= (int)s->tracks.size()) return "";
  const double b = beat();
  const song::Clip* first = nullptr;
  for (auto& c : s->tracks[track].clips) {
    if (!c.midi) continue;
    if (b >= c.start && b < c.start + c.len) return c.id;
    if (!first || c.start < first->start) first = &c;
  }
  if (first) return first->id;
  if (!make) return "";
  const std::string id = s->addMidiClip(track, s->sigs.barAt(b), 2 * s->sigs.at(b).barLen());
  if (!id.empty()) fArr.edited(true);
  return id;
}

std::vector<bool> SongModel::steps(int track, int pitch, int count, double stepBeats, int* playStep, int first) {
  std::vector<bool> on((size_t)std::max(0, count), false);
  if (playStep) *playStep = -1;
  auto* s = fArr.song();
  const std::string id = stepClip(track, false);
  int t, ci;
  if (!s || id.empty() || !s->findClip(id, t, ci)) return on;
  const song::Clip& c = s->tracks[t].clips[ci];
  for (auto& n : s->clipNotes(id)) {
    if (n.p != pitch) continue;
    const int k = (int)std::lround((n.s - c.off) / stepBeats), i = k - first;
    if (i >= 0 && i < count && std::fabs((n.s - c.off) - k * stepBeats) < stepBeats * 0.25) on[(size_t)i] = true;
  }
  const double b = beat();
  const int now = (int)std::floor((b - c.start) / stepBeats) - first;
  if (playStep && b >= c.start && b < c.start + c.len && now >= 0 && now < count) *playStep = now;
  return on;
}

void SongModel::setStep(int track, int pitch, int step, double stepBeats, bool on, float vel) {
  auto* s = fArr.song();
  const std::string id = stepClip(track, on);
  int t, ci;
  if (!s || id.empty() || !s->findClip(id, t, ci)) return;
  const double off = s->tracks[t].clips[ci].off, at = off + step * stepBeats;
  auto ns = s->clipNotes(id);
  const size_t before = ns.size();
  ns.erase(std::remove_if(ns.begin(), ns.end(), [&](auto& n) { return n.p == pitch && std::fabs(n.s - at) < stepBeats * 0.25; }), ns.end());
  if (on) {
    song::Song::ENote n;
    n.s = at;
    n.l = stepBeats;
    n.v = std::clamp(vel, 0.05f, 1.f);
    n.p = pitch;
    ns.push_back(n);
  } else if (ns.size() == before) {
    return;
  }
  if (s->setClipNotes(id, std::move(ns), false, on ? "Add a step" : "Remove a step")) fArr.edited(true);
}

double SongModel::stepBeats(int track) {
  auto* s = fArr.song();
  int t, c;
  return s && s->findClip(stepClip(track, false), t, c) ? s->tracks[(size_t)t].clips[(size_t)c].len : 0;
}

// ---- the clip of a track: the loop that plays instead of its song clips, a selected clip, the one at the playhead, its first
std::string SongModel::workClip(int track) {
  auto* s = fArr.song();
  const std::string id = idOf(track);
  if (id.empty()) return "";
  if (const song::LaunchState* st = fArr.launcher().state(id); st && !st->playing.empty())
    if (const song::SlotClip* c = s->ses.slot(id, st->playing)) return c->id;
  const auto& cs = s->tracks[(size_t)track].clips;
  const double b = beat();
  const song::Clip *here = nullptr, *first = nullptr;
  for (auto& c : cs) {
    if (fArr.sel.count(c.id)) return c.id;
    if (!here && b >= c.start - 1e-6 && b < c.start + c.len - 1e-6) here = &c;
    if (!first || c.start < first->start) first = &c;
  }
  return here ? here->id : first ? first->id : "";
}

namespace {
std::string lenText(double beats, double bar) {
  char b[32];
  const double bars = beats / std::max(0.25, bar);
  if (std::fabs(bars - std::round(bars)) < 1e-6) std::snprintf(b, sizeof b, "%d bar%s", (int)std::lround(bars), std::lround(bars) == 1 ? "" : "s");
  else std::snprintf(b, sizeof b, "%.4g bt", beats);
  return b;
}
}  // namespace

CClip SongModel::clip(int track) {
  CClip r;
  auto* s = fArr.song();
  const std::string id = workClip(track);
  if (id.empty()) return r;
  r.id = id;
  std::string st, ss;
  if (s->findSlot(id, st, ss)) {
    const song::SlotClip* c = s->ses.slot(st, ss);
    r.slot = true;
    r.name = c->name;
    r.len = c->len;
    r.lenText = lenText(c->len, s->sigs.pos(0).len);
    return r;
  }
  int t, ci;
  if (!s->findClip(id, t, ci)) return CClip();
  const auto& cs = s->tracks[(size_t)t].clips;
  r.name = cs[(size_t)ci].name;
  double end = 0;
  r.start = 1e12;
  const auto chain = s->chainOf(id);
  for (auto& c : cs)
    if (std::find(chain.begin(), chain.end(), c.id) != chain.end()) { r.start = std::min(r.start, c.start); end = std::max(end, c.start + c.len); }
  r.len = end - r.start;
  r.repeats = (int)chain.size();
  const auto p = s->sigs.pos(r.start);
  char b[32];
  const double in = p.in + 1;
  std::snprintf(b, sizeof b, std::fabs(in - std::round(in)) < 1e-6 ? "%d.%.0f" : "%d.%.2f", p.bar + 1, in);
  r.startText = b;
  r.lenText = lenText(r.len, p.len);
  return r;
}

std::string SongModel::doubleClip(int track) {
  auto* s = fArr.song();
  if (!s) return "";
  s->endGesture();
  const std::string id = workClip(track);
  if (id.empty()) return "No clip on this track";
  const std::string why = s->doubleClip(id);
  if (!why.empty()) return why;
  const CClip c = clip(track);
  if (c.slot) fArr.hEdited(false); else fArr.edited(true);
  return shortText(c.name) + (c.repeats > 1 ? ": " + std::to_string(c.repeats) + " repeats now" : ": " + c.lenText + " now");
}

void SongModel::turnClip(int track, ClipPart part, int steps, double q) {
  auto* s = fArr.song();
  if (!s || !steps) return;
  const CClip c = clip(track);
  if (c.id.empty() || (c.slot && part != ClipPart::Length)) return;
  if (!fTurned.empty() && fTurned != c.id) clipDone();
  auto to = [&](double v) { return (std::round(v / q) + steps) * q; };
  if (c.slot) {
    std::string st, ss;
    s->findSlot(c.id, st, ss);
    const double len = std::clamp(to(c.len), 0.25, 1024.0);
    if (len == c.len || !s->putSlot(st, ss, fm::objWith(s->slotValue(st, ss), fm::key("len"), fm::Value::num(len)), "Slot loop length", true)) return;
    fTurned = c.id;
    fArr.hEdited(false);
    return;
  }
  int t, ci;
  if (!s->findClip(c.id, t, ci)) return;
  // the clips before and after are the walls: a knob never pushes a clip over another one
  const auto chain = s->chainOf(c.id);
  double lo = 0, hi = 1e9;
  for (auto& o : s->tracks[(size_t)t].clips) {
    if (std::find(chain.begin(), chain.end(), o.id) != chain.end()) continue;
    if (o.start + o.len <= c.start + 1e-6) lo = std::max(lo, o.start + o.len);
    if (o.start >= c.start + c.len - 1e-6) hi = std::min(hi, o.start);
  }
  bool ok = false;
  if (part == ClipPart::Start) {
    const double d = std::clamp(to(c.start), lo, std::max(lo, hi - c.len)) - c.start;
    std::vector<song::Song::ClipMove> m;
    for (auto& o : s->tracks[(size_t)t].clips)
      if (std::find(chain.begin(), chain.end(), o.id) != chain.end()) m.push_back({o.id, o.start + d, -1});
    ok = std::fabs(d) > 1e-9 && s->moveClips(m, false, true);
  } else {
    song::Song::Repeats r;
    if (!s->openRepeats(chain.front(), r)) return;
    const double len = part == ClipPart::Repeats ? (std::ceil(c.len / r.l - 1e-6) + steps) * r.l : to(c.len);
    const double end = c.start + std::max(part == ClipPart::Repeats ? r.l : std::min(q, c.len), len);
    if (end > hi + 1e-6 || std::fabs(end - c.start - c.len) < 1e-9) return;
    ok = part == ClipPart::Repeats || chain.size() > 1 ? s->layRepeats(r, r.a, end, true) : s->setClipEdges(c.id, c.start, end - c.start, true);
  }
  if (!ok) return;
  fTurned = c.id;
  fArr.edited(false);
}

void SongModel::clipDone() {
  if (fTurned.empty()) return;
  std::string st, ss;
  auto* s = fArr.song();
  const bool slot = s && s->findSlot(fTurned, st, ss);
  fTurned.clear();
  if (!s) return;
  s->endGesture();
  if (slot) fArr.hEdited(false); else fArr.edited(true);
}

// ---- the Master, and how automation is recorded
std::vector<std::string> SongModel::masterParams() {
  std::vector<std::string> r{"ms"};
  auto* s = fArr.song();
  if (!s) return r;
  const fm::Value T = dev::tracksAndMaster(s->shown());
  for (const song::Knob& k : song::knobsOf(T, (int)T.size() - 1, true))
    if (k.kind == song::Knob::Fx) r.push_back(k.pid);
  return r;
}
void SongModel::showMaster(bool on) { if (fArr.song() && on != fArr.masterSelected()) fArr.selectMaster(on); }

bool SongModel::autoRecording() { return fArr.autoRec != ui::ArrangeScreen::AutoRec::Off; }
std::string SongModel::nextAutoMode() {
  using M = ui::ArrangeScreen::AutoRec;
  static constexpr struct { M mode; const char* name; } kAll[] = {{M::Off, "Read"}, {M::Write, "Write"}, {M::Touch, "Touch"}, {M::Latch, "Latch"}};
  size_t i = 0;
  while (i < 3 && kAll[i].mode != fArr.autoRec) ++i;
  i = (i + 1) % 4;
  if (kAll[i].mode != M::Off) fArr.setAutoMode(kAll[i].mode);  // the settings keep it
  fArr.setAutoRec(kAll[i].mode);
  return kAll[i].name;
}

midiwin::Hub* SongModel::chordMatch() { return &midiwin::hub(); }

// ---- the Push's second screen, its history and loop pages, the shape of a drum step
CStep SongModel::step(int track, int pitch, int step, double stepBeats) {
  CStep r;
  auto* s = fArr.song();
  const std::string id = stepClip(track, false);
  int t, ci;
  if (!s || id.empty() || !s->findClip(id, t, ci)) return r;
  const double at = s->tracks[(size_t)t].clips[(size_t)ci].off + step * stepBeats;
  for (auto& n : s->clipNotes(id))
    if (n.p == pitch && std::fabs(n.s - at) < stepBeats * .25 + 1e-9) return {true, (float)n.v, n.l / stepBeats, (n.s - at) / stepBeats};
  return r;
}
void SongModel::shapeStep(int track, int pitch, int step, double stepBeats, const CStep& to) {
  auto* s = fArr.song();
  const std::string id = stepClip(track, false);
  int t, ci;
  if (!s || id.empty() || !s->findClip(id, t, ci)) return;
  const double at = s->tracks[(size_t)t].clips[(size_t)ci].off + step * stepBeats;
  auto ns = s->clipNotes(id);
  for (auto& n : ns) {
    if (n.p != pitch || std::fabs(n.s - at) >= stepBeats * .25 + 1e-9) continue;
    n.v = std::clamp(to.vel, .05f, 1.f);
    n.l = std::max(.25, to.len) * stepBeats;
    n.s = std::max(0.0, at + std::clamp(to.shift, -.24, .24) * stepBeats);
    if (s->setClipNotes(id, std::move(ns), false, "Shape a step")) fArr.edited(true);
    return;
  }
}
bool SongModel::clearPitch(int track, int pitch) {
  auto* s = fArr.song();
  const std::string id = stepClip(track, false);
  if (!s || id.empty()) return false;
  auto ns = s->clipNotes(id);
  const size_t was = ns.size();
  ns.erase(std::remove_if(ns.begin(), ns.end(), [&](auto& n) { return n.p == pitch; }), ns.end());
  if (ns.size() == was || !s->setClipNotes(id, std::move(ns), false, "Delete a pad's notes")) return false;
  fArr.edited(true);
  return true;
}

std::vector<CSection> SongModel::sections() {
  std::vector<CSection> r;
  if (auto* s = fArr.song())
    for (const int i : s->partOrder()) {
      const song::Section& p = s->sections[(size_t)i];
      if (!p.side) r.push_back({p.name, p.color & 0xffffff, p.start, p.len});
    }
  return r;
}
double SongModel::songBeats() {
  double end = 0;
  if (auto* s = fArr.song()) {
    double side = 1e18;
    for (auto& p : s->sections) {
      if (p.side) side = std::min(side, p.start);
      else end = std::max(end, p.start + p.len);
    }
    for (auto& t : s->tracks)
      for (auto& c : t.clips)
        if (c.start < side) end = std::max(end, c.start + c.len);
  }
  return end;
}
std::vector<CNote> SongModel::clipNotes(int track, double* len, double* at) {
  std::vector<CNote> r;
  if (len) *len = 0;
  if (at) *at = -1;
  auto* s = fArr.song();
  const std::string id = stepClip(track, false);
  int t, ci;
  if (!s || id.empty() || !s->findClip(id, t, ci)) return r;
  const song::Clip& c = s->tracks[(size_t)t].clips[(size_t)ci];
  if (len) *len = c.len;
  if (const double b = beat(); at && b >= c.start && b < c.start + c.len) *at = b - c.start;
  for (auto& n : s->clipNotes(id))
    if (n.s + n.l > c.off && n.s < c.off + c.len) r.push_back({n.p, n.s - c.off, n.l, (float)n.v});
  return r;
}
int SongModel::undoSteps(std::string* last) {
  auto* s = fArr.song();
  if (!s) return 0;
  const auto& u = s->history().undoSteps();
  if (last) *last = u.empty() ? "" : u.back().label;
  return (int)u.size();
}
int SongModel::redoSteps() {
  auto* s = fArr.song();
  return s ? (int)s->history().redoSteps().size() : 0;
}
int SongModel::countIn(double* part) {
  const auto& F = fArr.phFx;
  if (F.cinT < 0 || !fArr.window() || !fArr.playing() || F.cinBeat <= 0) return 0;
  const double left = F.cinLen - (fArr.window()->now() - F.cinT);
  if (left <= 0) return 0;
  const int n = (int)std::ceil(left / F.cinBeat - 1e-6);
  if (part) *part = n - left / F.cinBeat;
  return n;
}
bool SongModel::loopRange(double* a, double* b) {
  bool on = false;
  return fArr.loopNow(on, *a, *b) && on;
}
void SongModel::setLoopRange(double a, double b) {
  fArr.loopTo(true, a, b);
}
bool SongModel::deleteTrack(int track) {
  const std::string id = idOf(track);
  if (id.empty()) return false;
  fArr.deleteTracksAsk({id});
  return idOf(track) != id;
}

}  // namespace fn::ctl
