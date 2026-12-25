// Fortuan Native: the metronome without its window (see metronome.h).
#include "cmds/metronome.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <utility>

#include "frame/json.h"
#include "frame/store.h"

namespace fn::cmds {

std::string b64(const std::vector<float>& x) {
  static const char* T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  const uint8_t* p = (const uint8_t*)x.data();
  const size_t n = x.size() * 4;
  std::string o;
  o.reserve((n + 2) / 3 * 4);
  for (size_t i = 0; i < n; i += 3) {
    uint32_t v = (uint32_t)p[i] << 16 | (i + 1 < n ? (uint32_t)p[i + 1] << 8 : 0) | (i + 2 < n ? p[i + 2] : 0);
    o += T[(v >> 18) & 63];
    o += T[(v >> 12) & 63];
    o += i + 1 < n ? T[(v >> 6) & 63] : '=';
    o += i + 2 < n ? T[v & 63] : '=';
  }
  return o;
}

// ---- the sounds. Each is made here, once per change of a setting: nothing is read from disk and nothing runs while
// the song plays (the engine only copies the samples to their beats).
std::vector<float> metroSound(const std::string& kind, double hz, double amp, double sr) {
  const double pi2 = 6.283185307179586;
  amp = std::clamp(amp, 0.0, 1.0);
  hz = std::clamp(hz, 60.0, sr * 0.2);
  auto secs = [sr](double s) { return (size_t)std::max(8.0, s * sr); };
  std::vector<float> v;
  uint32_t seed = 22222;
  auto noise = [&seed] { seed = seed * 1664525u + 1013904223u; return (double)(seed >> 8) / 8388608.0 - 1.0; };
  if (kind == "wood") {  // a wood block: two partials that die fast, and the stick's tap
    v.resize(secs(0.08));
    for (size_t i = 0; i < v.size(); ++i) {
      const double t = (double)i / sr;
      v[i] = (float)(std::sin(pi2 * hz * 0.9 * t) * std::exp(-t / 0.012) + 0.6 * std::sin(pi2 * hz * 1.42 * t) * std::exp(-t / 0.007) +
                     0.3 * noise() * std::exp(-t / 0.0015));
    }
  } else if (kind == "beep") {  // a plain tone that holds for a moment
    v.resize(secs(0.07));
    for (size_t i = 0; i < v.size(); ++i) {
      const double t = (double)i / sr;
      const double env = t < 0.0015 ? t / 0.0015 : t < 0.045 ? 1.0 : 0.5 + 0.5 * std::cos((t - 0.045) / 0.025 * 3.141592653589793);
      v[i] = (float)(std::sin(pi2 * hz * 0.55 * t) * env);
    }
  } else if (kind == "sticks") {  // two drum sticks: a short burst of noise that rings at one pitch
    v.resize(secs(0.035));
    const double w = pi2 * std::min(hz * 1.5, sr * 0.3) / sr, r = std::pow(0.97, 48000.0 / sr);
    double y1 = 0, y2 = 0;
    for (size_t i = 0; i < v.size(); ++i) {
      const double t = (double)i / sr;
      const double y = noise() * std::exp(-t / 0.004) + 2 * r * std::cos(w) * y1 - r * r * y2;
      y2 = y1;
      y1 = y;
      v[i] = (float)(y * std::exp(-t / 0.008));
    }
  } else if (kind == "bell") {  // a cowbell: two square tones a fifth apart
    v.resize(secs(0.2));
    for (size_t i = 0; i < v.size(); ++i) {
      const double t = (double)i / sr;
      double x = 0;
      for (double f : {hz * 0.54, hz * 0.8})
        for (int h = 1; h <= 9 && f * h < sr * 0.45; h += 2) x += std::sin(pi2 * f * h * t) / h;
      v[i] = (float)(x * (0.6 * std::exp(-t / 0.012) + 0.4 * std::exp(-t / 0.07)));
    }
  } else {  // "click": 25 ms, a sine with a fast fall; the click the app always had
    v.resize((size_t)(0.025 * sr));
    for (size_t i = 0; i < v.size(); ++i) v[i] = (float)(std::sin(pi2 * hz * (double)i / sr) * std::exp(-(double)i / (0.004 * sr)) * 0.9 * amp);
    return v;
  }
  float pk = 0;
  for (float x : v) pk = std::max(pk, std::fabs(x));
  const float k = pk > 0 ? (float)(0.9 * amp / pk) : 0;
  const size_t tail = std::min(v.size(), secs(0.002));  // the end goes to nothing: no tick when it stops
  for (size_t i = 0; i < v.size(); ++i) {
    const size_t left = v.size() - 1 - i;
    v[i] *= k * (left < tail ? (float)left / (float)tail : 1.f);
  }
  return v;
}

// ---- the settings
namespace {
std::string cleanLevels(const std::string& lv, int n) {
  if ((int)lv.size() != n) return {};
  for (char c : lv) if (c < '0' || c > '3') return {};
  return lv;
}
std::string keyOf(int n, int d) { return std::to_string(n) + "/" + std::to_string(d); }
double square(double pc) { const double x = std::clamp(pc, 0.0, 100.0) / 100; return x * x; }
}  // namespace

std::string Metro::usual(int n, int d) {
  n = std::clamp(n, 1, 64);
  std::string s((size_t)n, '1');
  if (d == 8 && n > 3 && n % 3 == 0) for (int i = 0; i < n; ++i) s[(size_t)i] = i % 3 ? '3' : '1';
  s[0] = '2';
  return s;
}

std::string Metro::levels(int n, int d) const {
  n = std::clamp(n, 1, 64);
  const std::string key = keyOf(n, d) + "=";
  size_t i = 0;
  while (i < pattern.size()) {
    size_t j = pattern.find(',', i);
    if (j == std::string::npos) j = pattern.size();
    if (pattern.compare(i, key.size(), key) == 0) {
      const std::string lv = cleanLevels(pattern.substr(i + key.size(), j - i - key.size()), n);
      if (!lv.empty()) return lv;
    }
    i = j + 1;
  }
  return usual(n, d);
}

std::string Metro::withLevels(int n, int d, const std::string& lv) const {
  n = std::clamp(n, 1, 64);
  const std::string key = keyOf(n, d) + "=";
  std::string out;
  size_t i = 0;
  while (i < pattern.size()) {  // every other kind of bar stays
    size_t j = pattern.find(',', i);
    if (j == std::string::npos) j = pattern.size();
    if (j > i && pattern.compare(i, key.size(), key) != 0) out += (out.empty() ? "" : ",") + pattern.substr(i, j - i);
    i = j + 1;
  }
  const std::string c = cleanLevels(lv, n);
  if (!c.empty() && c != usual(n, d)) out += (out.empty() ? "" : ",") + key + c;
  return out;
}

double Metro::perQuarter() const { return rhythm == "8" ? 2 : rhythm == "8t" ? 3 : rhythm == "16" ? 4 : 0; }

double Metro::gain() const { return square(volume); }

std::vector<float> Metro::click(int level, double rate) const {
  const double up = std::pow(2.0, std::clamp(pitch, -24.0, 24.0) / 12);
  switch (level) {
    case 2: return metroSound(sound, 1600 * up, square(accent), rate);
    case 3: return metroSound(sound, 1000 * up, square(beat) * 0.5, rate);
    case 4: return metroSound(sound, 800 * up, square(between), rate);
    default: return metroSound(sound, 1000 * up, square(beat), rate);
  }
}

Metro metroFrom(const frame::Prefs& p) {
  Metro m;
  auto num = [&p](const char* id, double d) { const frame::Json v = p.get(id); return v.type == frame::Json::Num ? v.num() : d; };
  auto text = [&p](const char* id, const std::string& d) { const frame::Json v = p.get(id); return v.type == frame::Json::Str && !v.s.empty() ? v.s : d; };
  m.sound = text("midi.clickSound", m.sound);
  m.volume = num("midi.clickVolume", m.volume);
  m.accent = num("midi.clickAccent", m.accent);
  m.beat = num("midi.clickBeat", m.beat);
  m.between = num("midi.clickBetween", m.between);
  m.pitch = num("midi.clickPitch", m.pitch);
  m.rhythm = text("midi.clickRhythm", m.rhythm);
  m.pattern = p.get("midi.clickPattern").str();
  m.every = std::clamp(std::atoi(text("midi.clickEvery", "4").c_str()), 1, 64);
  m.mute = std::clamp(std::atoi(text("midi.clickMute", "0").c_str()), 0, 64);
  return m;
}

// ---- the clicks of a song
std::string clickLine(double endBeat, double gain, const song::TempoMap* tempo, const song::SigMap* sigs, const Metro* mp) {
  static const Metro usualOne;
  static const song::SigMap flat;
  static const song::TempoMap even;
  const Metro& M = mp ? *mp : usualOne;
  const song::SigMap& G = sigs ? *sigs : flat;
  const int n = std::max(4, (int)std::ceil(std::max(0.0, endBeat)));
  const bool plain = !((tempo && tempo->on()) || (sigs && !sigs->flat()));  // 4/4 at one tempo: whole beats are written short
  const double per = M.perQuarter();
  std::string at;
  at.reserve((size_t)n * (per > 0 ? 24 : 8));
  char b[40];
  int k = 0;
  bool soft = false, mid = false;
  std::vector<std::pair<double, int>> c;
  for (int bar = 0; k < 200000 && G.barStart(bar) < n; ++bar) {
    if (M.silent(bar)) continue;
    const song::SigMap::Pos p = G.pos(G.barStart(bar) + 1e-6);
    const int N = p.sig->n;
    const double step = 4.0 / p.sig->d;
    const std::string lv = M.levels(N, p.sig->d);
    c.clear();
    for (int i = 0; i < N; ++i) if (lv[(size_t)i] != '0') c.push_back({i * step, lv[(size_t)i] - '0'});
    if (per > 0)
      for (int j = 1; j / per < N * step - 1e-9; ++j) {  // between the beats: where no beat is
        const double x = j / per, r = x / step;
        if (std::fabs(r - std::round(r)) > 1e-6) c.push_back({x, 4});
      }
    std::sort(c.begin(), c.end());
    for (const auto& q : c) {
      const double x = p.start + q.first, w = (tempo ? *tempo : even).line(x);
      if (plain && std::fabs(w - std::round(w)) < 1e-9) std::snprintf(b, sizeof b, "%s%d:%d", k ? "," : "", (int)std::lround(w), q.second);
      else std::snprintf(b, sizeof b, "%s%.6f:%d", k ? "," : "", w, q.second);
      at += b;
      soft = soft || q.second == 3;
      mid = mid || q.second == 4;
      if (++k >= 200000) break;
    }
  }
  char g[32];
  std::snprintf(g, sizeof g, "%.3f", gain);
  std::string line = std::string("{\"cmd\":\"click\",\"on\":true,\"hi\":\"") + b64(M.click(2)) + "\",\"lo\":\"" + b64(M.click(1)) + "\"";
  if (soft) line += ",\"s3\":\"" + b64(M.click(3)) + "\"";
  if (mid) line += ",\"s4\":\"" + b64(M.click(4)) + "\"";
  return line + ",\"at\":\"" + at + "\",\"gain\":" + g + "}";
}

// ---- the count-in
CountIn countInLine(const Metro& M, int bars, int n, int d, double bpm, bool clicks) {
  CountIn r;
  bars = std::clamp(bars, 1, 8);
  n = std::clamp(n, 1, 64);
  const double spb = 60.0 / std::max(20.0, bpm) * 4 / std::max(1, d), total = bars * n * spb;
  r.ms = total * 1000;
  if (!clicks) return r;
  const std::string lv = M.levels(n, d);
  std::string before;
  char b[40];
  bool soft = false;
  for (int i = 0; i < bars * n; ++i) {
    const char l = lv[(size_t)(i % n)];
    if (l == '0') continue;
    std::snprintf(b, sizeof b, "%s%.6f:%d", before.empty() ? "" : ",", total - i * spb, l - '0');
    before += b;
    soft = soft || l == '3';
  }
  if (before.empty()) return r;
  char g[32];
  std::snprintf(g, sizeof g, "%.3f", M.gain());
  r.line = std::string("{\"cmd\":\"cin\",\"hi\":\"") + b64(M.click(2)) + "\",\"lo\":\"" + b64(M.click(1)) + "\"";
  if (soft) r.line += ",\"s3\":\"" + b64(M.click(3)) + "\"";
  r.line += ",\"before\":\"" + before + "\",\"gain\":" + g + "}";
  return r;
}

// ---- tap tempo
double TapTempo::tap(double t, bool whole) {
  if (!at.empty() && t - at.back() > kPause) at.clear();
  if (at.size() >= 3) {  // a tap far off the others: another tempo is meant
    const double avg = (at.back() - at.front()) / (double)(at.size() - 1), d = t - at.back();
    if (d > avg * 1.8) at.clear();  // late: that was a break, not a beat, so the new tempo starts with this tap
    else if (d < avg * 0.55) { const double last = at.back(); at.assign(1, last); }  // early: it starts from the tap before
  }
  at.push_back(t);
  if (at.size() > 8) at.erase(at.begin());
  if (at.size() < 2) return 0;
  const double per = (at.back() - at.front()) / (double)(at.size() - 1);
  const double bpm = std::clamp(60.0 / std::max(1e-3, per), 20.0, 300.0);
  return whole ? std::round(bpm) : std::round(bpm * 10) / 10;
}

}  // namespace fn::cmds
