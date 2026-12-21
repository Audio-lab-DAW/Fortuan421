// Fortuan Native (task NUI stage 12): ctl::Model over the open song (see song_model.h).
#include "ctl/song_model.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"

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
    c.drum = c.inst && (t.name.find("rum") != std::string::npos || t.name.find("Kit") != std::string::npos);
    r.push_back(c);
  }
  return r;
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

}  // namespace fn::ctl
