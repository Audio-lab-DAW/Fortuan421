// Fortuan Native (task NUI stage 12): ctl::Model over the open song (see song_model.h).
#include "ctl/song_model.h"

#include <algorithm>
#include <cctype>
#include <cmath>

#include "arrange/arrange.h"
#include "devices/catalog.h"
#include "devices/song_link.h"
#include "edits.h"
#include "json.h"
#include "ctl/midi.h"
#include "midiwin/midiwin.h"
#include "mixer/mixer.h"
#include "pianoroll/note_ops.h"
#include "pianoroll/piano_roll.h"
#include "song/knobs.h"

namespace fn::ctl {

namespace {
float toDb(float lin) { return lin > 1e-6f ? 20 * std::log10(lin) : -120.f; }
std::string low(std::string s) {
  for (auto& c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}
std::string str(const fm::Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }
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
    c.drum = c.inst && (str(s->trackValue((int)r.size()).get("inst").get("preset")) == "drums" ||
                        t.name.find("rum") != std::string::npos || t.name.find("Kit") != std::string::npos);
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
  if (q == "ms") {
    char b[32];
    std::snprintf(b, sizeof b, n <= 0.001 ? "-inf dB" : "%.1f dB", song::taperDb(n));
    p.name = "Master";
    p.text = b;
    return p;
  }
  const song::Knob k = song::findKnob(s->value().get("tracks"), q);
  p.name = k.label;
  p.text = k.text(n);
  p.bipolar = k.kind == song::Knob::Pan || (k.def && k.def->lo < 0 && std::fabs(k.def->lo + k.def->hi) < 1e-9);
  return p;
}
void SongModel::setParam(const std::string& id, double n) { fArr.turnKnob(pid(id), n); }
void SongModel::gestureBegin(const std::string& id) { fArr.holdKnob(pid(id), true); }
void SongModel::gestureEnd(const std::string& id) { fArr.holdKnob(pid(id), false); }

std::string SongModel::paramLabel(const std::string& id) {
  auto* s = fArr.song();
  const std::string q = pid(id);
  if (!s || q.empty()) return {};
  if (q == "ms") return "Master volume";
  const song::Knob k = song::findKnob(s->value().get("tracks"), q);
  if (!k) return {};
  const std::string track = k.ti >= 0 && k.ti < (int)s->tracks.size() ? s->tracks[k.ti].name : "";
  return (track.empty() ? "" : track + ", ") + (k.device.empty() ? k.label : k.device + ": " + k.label);
}

double SongModel::paramDefault(const std::string& id) {
  auto* s = fArr.song();
  const std::string q = pid(id);
  if (q == "ms") return song::taperPos(0);
  const song::Knob k = s ? song::findKnob(s->value().get("tracks"), q) : song::Knob();
  if (k.kind == song::Knob::Pan) return .5;
  if (k.kind == song::Knob::Vol) return song::gainPos(.8);  // a new track's level
  return k.def ? k.norm(k.def->def) : k ? k.base() : 0;
}

std::string SongModel::paramText(const std::string& id, double n) {
  auto* s = fArr.song();
  const std::string q = pid(id);
  if (!s) return {};
  if (q == "ms") {
    char b[32];
    std::snprintf(b, sizeof b, n <= 0.001 ? "-inf dB" : "%.1f dB", song::taperDb(n));
    return b;
  }
  const song::Knob k = song::findKnob(s->value().get("tracks"), q);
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
  if (fDevTrack == id && fDevVersion == s->version && !fDevs.empty()) return fDevs;
  std::vector<CDevice> r;
  r.push_back(CDevice{"Track", true, {}});
  std::string last;  // the device part of the id: two of the same effect stay two devices
  for (const song::Knob& k : song::knobsOf(s->value().get("tracks"), track)) {
    if (k.kind == song::Knob::Inst || k.kind == song::Knob::Fx) {
      const std::string dev = k.pid.substr(0, k.pid.size() - k.key.size());
      if (dev != last) { r.push_back(CDevice{k.device, false, {}}); last = dev; }
    }
    r.back().params.push_back(k.pid);
  }
  fDevTrack = id;
  fDevVersion = s->version;
  fDevs = r;
  return r;
}

void SongModel::note(int track, bool on, int pitch, float vel) {
  const std::string id = idOf(track);
  if (id.empty()) return;
  fArr.engine().live(id, on ? "on" : "off", pitch, vel);
  if (on) fArr.midiSeen(pitch);  // the transport bar's MIDI light
  fArr.played(id, pitch, vel, on, midiEventAge());  // Capture and Record hear it too
}
void SongModel::pressure(int track, int pitch, float v) {
  const std::string id = idOf(track);
  if (!id.empty()) fArr.engine().live(id, "press", pitch, v);
}
void SongModel::bend(int track, float v) {
  const std::string id = idOf(track);
  if (!id.empty()) fArr.engine().live(id, "bend", 0, v);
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

bool SongModel::loop() { return fArr.song() && fArr.song()->loopOn; }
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

// ---- the clip launcher: the Clips view's scenes (the loop dock has its own)
std::string SongModel::sceneId(int row) {
  auto* s = fArr.song();
  if (!s || row < 0) return "";
  for (auto& c : s->ses.scenes)
    if (!song::Session::isDock(c) && row-- == 0) return c.id;
  return "";
}
int SongModel::scenes() {
  auto* s = fArr.song();
  int n = 0;
  if (s)
    for (auto& c : s->ses.scenes) n += !song::Session::isDock(c);
  return n;
}
Slot SongModel::slot(int track, int scene) {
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
  const std::string t = idOf(track), sc = sceneId(scene);
  if (t.empty() || sc.empty()) return;
  auto& L = fArr.launcher();
  L.transport = fArr.playing();
  if (!L.launch(t, sc, fArr.beatNow()) && app.notify) app.notify("Could not launch this clip");
  fArr.clipsView()->refresh();
}
void SongModel::launchScene(int scene) {
  const std::string sc = sceneId(scene);
  if (sc.empty()) return;
  auto& L = fArr.launcher();
  L.transport = fArr.playing();
  L.launchScene(sc, fArr.beatNow());
  fArr.clipsView()->refresh();
}
void SongModel::stopTrack(int track) {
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

CList SongModel::browse(int kind, int level, const std::vector<int>& path) {
  CList l;
  if (kind == 2) {
    const auto ds = fArr.song() ? dev::devicesOfTrack(fArr.song()->trackValue(selectedTrack())) : std::vector<dev::DeviceState>();
    const int i = at(path, 1);
    const dev::DeviceDef* d = i >= 0 && i < (int)ds.size() ? dev::Catalog::get().find(ds[(size_t)i].type, ds[(size_t)i].inst) : nullptr;
    l.title = level == 0 ? "Group" : level == 1 ? "Device" : "Preset";
    if (level == 1)
      for (auto& s : ds) {
        const dev::DeviceDef* q = dev::Catalog::get().find(s.type, s.inst);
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
  if (const dev::DeviceDef* d = dev::Catalog::get().find(s.type, s.inst))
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
  const dev::DeviceDef* d = dev::Catalog::get().find(st.type, st.inst);
  if (!d) return false;
  const auto ps = inFolder(*d, at(path, 0));
  const int i = at(path, 2);
  if (i < 0 || i >= (int)ps.size()) return false;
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

std::vector<bool> SongModel::steps(int track, int pitch, int count, double stepBeats, int* playStep) {
  std::vector<bool> on((size_t)std::max(0, count), false);
  if (playStep) *playStep = -1;
  auto* s = fArr.song();
  const std::string id = stepClip(track, false);
  int t, ci;
  if (!s || id.empty() || !s->findClip(id, t, ci)) return on;
  const song::Clip& c = s->tracks[t].clips[ci];
  for (auto& n : s->clipNotes(id)) {
    if (n.p != pitch) continue;
    const int k = (int)std::lround((n.s - c.off) / stepBeats);
    if (k >= 0 && k < count && std::fabs((n.s - c.off) - k * stepBeats) < stepBeats * 0.25) on[k] = true;
  }
  const double b = beat();
  if (playStep && b >= c.start && b < c.start + c.len) *playStep = (int)std::floor((b - c.start) / stepBeats) % std::max(1, count);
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

midiwin::Hub* SongModel::chordMatch() { return &midiwin::hub(); }

}  // namespace fn::ctl
