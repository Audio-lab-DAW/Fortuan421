// Fortuan Native (task NUI stage 12): ctl::Model over the open song (see song_model.h).
#include "ctl/song_model.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"
#include "midiwin/midiwin.h"

namespace fn::ctl {

namespace {
const std::vector<std::pair<std::string, std::vector<int>>>& scales() {
  static const std::vector<std::pair<std::string, std::vector<int>>> s = {
      {"major", {0, 2, 4, 5, 7, 9, 11}},          {"minor", {0, 2, 3, 5, 7, 8, 10}},
      {"dorian", {0, 2, 3, 5, 7, 9, 10}},         {"phrygian", {0, 1, 3, 5, 7, 8, 10}},
      {"lydian", {0, 2, 4, 6, 7, 9, 11}},         {"mixolydian", {0, 2, 4, 5, 7, 9, 10}},
      {"harmonic minor", {0, 2, 3, 5, 7, 8, 11}}, {"major pentatonic", {0, 2, 4, 7, 9}},
      {"minor pentatonic", {0, 3, 5, 7, 10}},     {"blues", {0, 3, 5, 6, 7, 10}},
      {"chromatic", {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}}};
  return s;
}
float toDb(float lin) { return lin > 1e-6f ? 20 * std::log10(lin) : -120.f; }
}  // namespace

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
    c.arm = fArmed.count(t.id) > 0;
    c.drum = c.inst && (std::string(s->trackValue((int)r.size()).get("inst").get("type").str()) == "drums" ||
                        t.name.find("rum") != std::string::npos || t.name.find("Kit") != std::string::npos);
    r.push_back(c);
  }
  return r;
}

void SongModel::liveTracks(std::vector<std::string>& ids) {
  auto* s = fArr.song();
  if (!s) return;
  const int sel = selectedTrack();
  if (fPicked && sel >= 0) ids.push_back(s->tracks[sel].id);
  for (const std::string& id : fArmed) if (s->trackIndex(id) >= 0) ids.push_back(id);
}

int SongModel::selectedTrack() {
  auto* s = fArr.song();
  if (!s || s->tracks.empty()) return -1;
  return std::clamp(fSel, 0, (int)s->tracks.size() - 1);
}

void SongModel::setArm(int i, bool on) {
  const std::string id = idOf(i);
  if (id.empty()) return;
  if (on) fArmed.insert(id); else fArmed.erase(id);
}
void SongModel::setMute(int i, bool on) {
  auto* s = fArr.song();
  if (s && i >= 0 && i < (int)s->tracks.size() && s->tracks[i].mute != on) fArr.toggleTrack(i, "mute");
}
void SongModel::setSolo(int i, bool on) {
  auto* s = fArr.song();
  if (s && i >= 0 && i < (int)s->tracks.size() && s->tracks[i].solo != on) fArr.toggleTrack(i, "solo");
}

CParam SongModel::param(const std::string& id) {
  CParam p;
  auto* s = fArr.song();
  if (!s) return p;
  const bool vol = id.rfind("hd:", 0) == 0, pan = id.rfind("hp:", 0) == 0;
  if (!vol && !pan && id != "ms") return p;
  const std::string tid = id == "ms" ? "" : id.substr(3);
  double norm = id == "ms" ? 0.8 : 0;
  if (!tid.empty()) {
    auto it = std::find_if(s->tracks.begin(), s->tracks.end(), [&](auto& t) { return t.id == tid; });
    if (it == s->tracks.end()) return p;
    norm = vol ? it->vol : (it->pan + 1) / 2;
  }
  if (fVals.count(id)) norm = fVals[id];
  p.id = id;
  p.name = pan ? "Pan" : id == "ms" ? "Master" : "Volume";
  p.norm = norm;
  p.bipolar = pan;
  char b[32];
  if (pan) {
    const int v = (int)std::lround((norm - .5) * 200);
    std::snprintf(b, sizeof b, v == 0 ? "C" : v < 0 ? "%dL" : "%dR", std::abs(v));
  } else {
    const double db = norm > 1e-4 ? 40 * std::log10(norm / 0.8) : -120;  // 0.8 = 0 dB, the page's fader law (squared)
    if (db <= -119) std::snprintf(b, sizeof b, "-inf dB");
    else std::snprintf(b, sizeof b, "%.1f dB", db);
  }
  p.text = b;
  return p;
}

std::vector<CDevice> SongModel::devices(int track) {
  const std::string id = idOf(track);
  if (id.empty()) return {};
  return {CDevice{"Track", true, {"hd:" + id, "hp:" + id}}};
}

void SongModel::note(int track, bool on, int pitch, float vel) {
  const std::string id = idOf(track);
  if (!id.empty()) fArr.engine().live(id, on ? "on" : "off", pitch, vel);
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

std::vector<int> SongModel::scale() {
  for (auto& [n, s] : scales())
    if (n == fScale) return s;
  return scales()[0].second;
}
std::vector<std::string> SongModel::scaleNames() {
  std::vector<std::string> r;
  for (auto& [n, s] : scales()) r.push_back(n);
  return r;
}

bool SongModel::playing() { return fArr.playing(); }
void SongModel::play() { if (!fArr.playing()) fArr.togglePlay(); }
void SongModel::stop() { if (fArr.playing()) fArr.togglePlay(); }
double SongModel::beat() { return fArr.playing() ? fArr.beatNow() : fArr.cursor(); }
void SongModel::setBeat(double b) { fArr.locate(std::max(0.0, b)); }
double SongModel::bpm() { return fArr.song() ? fArr.song()->bpm : 120; }
void SongModel::setBpm(double b) { fArr.setBpm(b); }

float SongModel::levelDb(int track) {
  auto& m = fArr.meters();
  return track >= 0 && track < (int)m.size() ? toDb(std::max(m[track].l, m[track].r)) : -120.f;
}
float SongModel::masterDb() {
  float mx = 0;
  for (auto& m : fArr.meters()) mx = std::max({mx, m.l, m.r});
  return toDb(mx);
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
  const std::string id = s->addMidiClip(track, std::floor(b / 4) * 4, 8);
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
