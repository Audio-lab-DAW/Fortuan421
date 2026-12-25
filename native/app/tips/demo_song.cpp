// Fortuan Native: Tips, the small song (see demo_song.h).
#include "tips/demo_song.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

#include "core/templates.h"
#include "song/song.h"

namespace fn::tips {
namespace {
constexpr double kRate = 22050, kBpm = 120, kBeat = 60 / kBpm;
size_t gSteps = 0;
const char* const kNames[] = {"Drums", "Vocal", "Guitar", "Bass", "Chords"};

struct Noise {
  uint32_t s = 9;
  float next() { s = s * 1664525u + 1013904223u; return float(s >> 8) / float(1 << 23) - 1; }
};

// one hit: a tone that falls, some noise, both dying away
void hit(std::vector<float>& a, double beat, double f0, double f1, double secs, float tone, float noise, Noise& n) {
  const size_t at = size_t(beat * kBeat * kRate), len = size_t(secs * kRate);
  double ph = 0;
  for (size_t i = 0; i < len && at + i < a.size(); ++i) {
    const double k = double(i) / double(len), f = f1 + (f0 - f1) * std::exp(-k * 9);
    ph += f / kRate * 6.283185307;
    a[at + i] += float(std::exp(-k * 5)) * (tone * float(std::sin(ph)) + noise * n.next());
  }
}
std::vector<float> drums(double beats) {
  std::vector<float> a(size_t(beats * kBeat * kRate));
  Noise n;
  for (double b = 0; b < beats; b += 0.5) {
    if (std::fmod(b, 1) == 0) hit(a, b, 160, 48, 0.32, 0.8f, 0.05f, n);
    if (std::fmod(b, 2) == 1) hit(a, b, 220, 180, 0.2, 0.25f, 0.5f, n);
    hit(a, b, 900, 900, 0.05, 0, std::fmod(b, 1) == 0.5 ? 0.35f : 0.15f, n);
  }
  return a;
}
// sung or played phrases: words of different length and loudness with gaps between them
std::vector<float> phrases(double beats, uint32_t seed, double low, double loose = 0) {
  std::vector<float> a(size_t(beats * kBeat * kRate));
  Noise n{seed};
  const double word[8] = {0.8, 0.45, 1.3, 0.6, 1.7, 0.5, 0.9, 1.1}, gap[8] = {0.12, 0.2, 0.35, 0.1, 0.6, 0.15, 0.25, 0.4};
  double b = 0.05;
  for (int i = int(seed % 5); b < beats; ++i) {
    const double len = word[i % 8] * kBeat, f = low * std::pow(2, ((i * 5) % 7) / 12.0);
    const float loud = 0.42f + 0.33f * std::fabs(n.next());
    const double off = loose * ((i * 3) % 5 - 1.4) / 2;  // seconds beside its place
    const size_t at = size_t(std::max(0.0, b * kBeat + off) * kRate), N = size_t(len * kRate);
    double ph = 0;
    for (size_t k = 0; k < N && at + k < a.size(); ++k) {
      const double u = double(k) / double(N);
      ph += f * (1 + 0.006 * std::sin(u * len * 34)) / kRate * 6.283185307;
      const double body = std::pow(std::sin(std::min(1.0, u * 1.02) * 3.14159265), 0.55) * (0.78 + 0.22 * std::sin(u * 17 + i));
      a[at + k] += loud * float(body * (0.6 * std::sin(ph) + 0.25 * std::sin(2 * ph) + 0.15 * std::sin(3 * ph))) + 0.02f * float(body) * n.next();
    }
    b += word[i % 8] + gap[i % 8];
  }
  return a;
}
// the same drums played freely: the beat goes from 104 up to 132 and back
std::vector<float> freely(double beats) {
  std::vector<float> even = drums(beats), a;
  a.reserve(even.size() * 5 / 4);
  std::vector<double> at;  // where each half beat is, in seconds
  double t = 0;
  for (double b = 0; b <= beats; b += 0.5) { at.push_back(t); t += 30 / (104 + 28 * std::sin(b / beats * 3.14159265)); }
  a.assign(size_t(at.back() * kRate), 0.f);
  const size_t half = size_t(kBeat / 2 * kRate);
  for (size_t k = 0; k + 1 < at.size(); ++k)  // every half beat of the even ones, where it belongs now
    for (size_t i = 0, to = size_t(at[k] * kRate); i < half && k * half + i < even.size() && to + i < a.size(); ++i)
      a[to + i] += even[k * half + i] * float(std::min(1.0, double(half - i) / 400));
  return a;
}
std::string once(song::Song& s, const char* id, const std::function<std::vector<float>()>& make) {
  if (s.audio.count(id)) return id;
  std::string err;
  const std::vector<float> a = make();
  return s.addAudioAs(id, a, a, kRate, err);
}
}  // namespace

std::string freeDrums(song::Song& s) { return once(s, "tips-free", [] { return freely(16); }); }
std::string secondVocal(song::Song& s) { return once(s, "tips-second", [] { return phrases(12, 4, 220, 0.09); }); }
std::string sungAgain(song::Song& s, int n) { return once(s, n == 1 ? "tips-take-1" : "tips-take-2", [n] { return phrases(12, 4 + 3 * uint32_t(n), 220); }); }
size_t demoSteps() { return gSteps; }

std::unique_ptr<song::Song> demoSong() {
  static const char* const kColour[] = {"#f6b73c", "#f2545b", "#4fb477", "#3f8efc", "#9b6bf2"};
  auto S = std::make_unique<song::Song>();
  if (!S->openValue(tpl::empty(kBpm, 3, 2, [](int i) { return std::string(kColour[i % 5]); }), "Tips")) return S;
  return S;
}

void fillDemo(song::Song& song) {
  song::Song* S = &song;
  for (int i = 0; i < 5; ++i) S->renameTrack(i, kNames[i]);
  std::string err;
  auto audio = [&](int track, const char* id, const std::vector<float>& a, std::vector<double> at) {
    const std::string buf = S->addAudioAs(id, a, a, kRate, err);
    for (double b : at) if (!buf.empty()) S->addAudioClip(track, buf, b, kNames[track]);
  };
  audio(kDrums, "tips-drums", drums(8), {0, 8, 16});
  audio(kVocal, "tips-vocal", phrases(12, 4, 220), {2, 18});
  audio(kGuitar, "tips-guitar", phrases(8, 7, 146), {8, 16});
  auto notes = [&](int track, double start, double len, const std::vector<song::Song::ENote>& ns) {
    const std::string id = S->addMidiClip(track, start, len);
    if (!id.empty()) S->setClipNotes(id, ns, false);
  };
  auto note = [](double s, double l, int p, double v) { song::Song::ENote n; n.s = s; n.l = l; n.p = p; n.v = v; return n; };
  std::vector<song::Song::ENote> bass, chords;
  const int root[4] = {33, 29, 36, 31};
  for (int bar = 0; bar < 4; ++bar) {
    for (int k = 0; k < 4; ++k) bass.push_back(note(bar * 4 + k + (k % 2 ? 0.5 : 0), k % 2 ? 0.45 : 0.9, root[bar] + (k == 3 ? 12 : 0), k % 2 ? 0.6 : 0.9));
    const int c[4][3] = {{57, 60, 64}, {53, 57, 60}, {55, 60, 64}, {55, 59, 62}};
    for (int k = 0; k < 3; ++k) chords.push_back(note(bar * 4, 3.75, c[bar][k], 0.55 + 0.12 * k));
  }
  const std::vector<song::Song::ENote> half(bass.begin(), bass.begin() + 8);
  notes(kBass, 0, 8, half);
  notes(kBass, 12, 8, half);
  notes(kChords, 4, 16, chords);
  gSteps = S->history().undoSteps().size();
}

}  // namespace fn::tips
