// Fortuan Native: the measuring devices' numbers (gauge.h).
#include "devices/gauge.h"

#include <algorithm>
#include <cmath>

namespace fn::dev {
namespace {
double num(const DeviceDef& d, const DeviceState& s, const char* k, double dflt) {
  auto it = s.v.find(k);
  if (it != s.v.end()) return it->second;
  const ParamDef* p = d.param(k);
  return p ? p->def : dflt;
}
std::string word(const DeviceState& s, const char* k, const char* dflt) {
  auto it = s.s.find(k);
  return it == s.s.end() || it->second.empty() ? dflt : it->second;
}
float power(float db) { return db <= -89 ? 0 : std::pow(10.f, db / 10); }
}  // namespace

GaugeTarget gaugeTarget(const DeviceDef& d, const DeviceState& s) {
  if (d.type == "loud") return {"custom", "Target", num(d, s, "target", -14), num(d, s, "tpmax", -1), 1, false};
  // the services' own numbers; the club and psytrance ones are what records there are made to
  static const GaugeTarget T[] = {{"club", "Club and DJ", -9, -.3, 1, false},  {"psy", "Psytrance master", -7, -1, 1, false},
                                  {"spot", "Spotify", -14, -1, 1, true},       {"apple", "Apple Music", -16, -1, 1, true},
                                  {"yt", "YouTube", -14, -1, 1, true},         {"tidal", "Tidal", -14, -1, 1, true},
                                  {"sc", "SoundCloud", -14, -1, 1, true},      {"ebu", "Broadcast EBU R128", -23, -1, .5, false}};
  const std::string k = word(s, "tgt", "club");
  if (k == "custom") return {"custom", "Own target", num(d, s, "tlufs", -9), num(d, s, "ttp", -1), 1, false};
  for (auto& t : T) if (k == t.key) return t;
  return T[0];
}

GaugeMotion gaugeMotion(const DeviceDef& d, const DeviceState& s) {
  return {std::clamp(num(d, s, "smooth", 55) / 100, 0., .97), std::max(0., num(d, s, "decay", .35)) * 60};
}

song::MeasureAsk gaugeAsk(const DeviceDef& d, const DeviceState& s) {
  song::MeasureAsk a;
  if (!measures(d.type)) return a;
  a.id = s.id;
  a.lo = std::clamp(num(d, s, "lo", 20), 10., 20000.);
  a.hi = std::clamp(num(d, s, "hi", 20000), a.lo * 1.5, 22000.);
  a.points = 380;
  if (d.type == "tuner") a.pitch = true;
  if (d.type == "spec") a.fft = std::clamp(std::atoi(word(s, "fft", "8192").c_str()), 2048, song::SoundReader::kLongest);
  if (d.type == "measure") {
    const std::string v = word(s, "view", "over");
    if (v == "over" || v == "spec" || v == "sgram") a.fft = 8192;
    if (v == "low") a.fft = 16384;                    // finer in the bass
    if (v != "spec") a.lo = 20, a.hi = v == "low" ? 200 : 20000;  // only the spectrum follows the two range dials
    a.bands = v == "over" || v == "st" || v == "low";
    a.dots = v == "over" || v == "st";
  }
  return a;
}

// ------------------------------------------------------------------------------------------------- a report
void Gauge::put(const song::DeviceMeasure& m, double now) {
  for (const song::LoudReading& r : m.readings) loud(r, now);
  if (!m.sound) return;
  fAt = fSoundAt = now;
  ++sounded;
  if (!m.db.empty()) {
    if (m.db.size() != fTo.size() || m.lo != lo || m.hi != hi) {  // another range or another view
      lo = m.lo; hi = m.hi;
      db.assign(m.db.size(), kNone);
      held.assign(m.db.size(), kNone);
    }
    fTo = m.db;
    fTops = m.tops;
    if (fGramOn) {
      uint8_t* q = &fGram[size_t(cols % kCols) * kRows];
      const int n = (int)m.db.size();
      for (int i = 0; i < kRows; ++i) {
        const int a = i * n / kRows, b = std::max(a + 1, (i + 1) * n / kRows);
        const float top = *std::max_element(m.db.begin() + a, m.db.begin() + std::min(b, n));
        const double hz = lo * std::pow(hi / lo, (i + .5) / kRows);
        const double z = std::clamp((top + 3 * std::log2(hz / 1000) + 100) / 80, 0., 1.);
        q[i] = (uint8_t)std::lround(255 * z * z);
      }
      ++cols;
    }
  }
  std::copy(m.mid, m.mid + 4, fMidTo);
  std::copy(m.side, m.side + 4, fSideTo);
  if (!m.dots.empty()) { points(m.dots, now); fDotFine = now; }
  if (m.hz > 0 || notes > 0) {  // the Tuner's: a gap in the line where there is no note
    fHz[(size_t)fHzAt] = m.hz;
    fHzAt = (fHzAt + 1) % kNotes;
    notes = std::min(notes + 1, kNotes);
  }
  // a pitch counts when two reports agree on it: the start of a note reads anything for a moment
  fClear = m.hz > 0 && hz > 0 && std::fabs(std::log2(m.hz / hz)) < .04 ? fClear + 1 : 0;
  hz = m.hz;
  if (fClear > 0) {
    fHzTo = m.hz;
    if (heldHz <= 0 || std::fabs(std::log2(fHzTo / heldHz)) > 1 / 24.) heldHz = fHzTo;  // another note: at once
  }
}

void Gauge::points(const std::vector<float>& lr, double now) {
  fDotAt = (fDotAt + 1) % kTrail;
  fDots[fDotAt] = lr;
  fDotT = now;
}

void Gauge::loud(const song::LoudReading& r, double now) {
  const float pk = std::max(r.pkL, r.pkR);
  fQuiet = pk > -100 ? 0 : fQuiet + 1;
  if (fQuiet > 5 && !(r.M > -80)) {  // nothing sounds: the numbers stay as they are
    if (fQuiet == 6) { last.M = last.S = -90; last.corr = 0; ++readings; }
    return;
  }
  fAt = now;
  ++readings;
  last = r;
  if (fM.empty()) { fM.assign(kHistory, -90); fS.assign(kHistory, -90); }
  fM[(size_t)fAtH] = r.M;
  fS[(size_t)fAtH] = r.S;
  fAtH = (fAtH + 1) % kHistory;
  history = std::min(history + 1, kHistory);
  maxM = std::max(maxM, r.M);
  maxS = std::max(maxS, r.S);
  maxPeak = std::max(maxPeak, pk);
  fTp3[fAt3] = std::max(r.btL, r.btR);
  fPk3[fAt3] = pk;
  fMs3[fAt3] = (r.msL + r.msR) / 2;
  fAt3 = (fAt3 + 1) % 30;
  fN3 = std::min(fN3 + 1, 30);
  float tp = -180, p3 = -180, ms = 0;
  for (int i = 0; i < fN3; ++i) { tp = std::max(tp, fTp3[i]); p3 = std::max(p3, fPk3[i]); ms += fMs3[i] / fN3; }
  psr = r.S > -69 && tp > -89 ? tp - r.S : 0;
  crest = ms > 1e-10f && p3 > -89 ? p3 - 10 * std::log10(ms) : 0;
  if (r.corr < corrLow || now - fLowT > 3) { corrLow = r.corr; fLowT = now; }
  const float pks[2] = {r.pkL, r.pkR}, mss[2] = {r.msL, r.msR};
  for (int c = 0; c < 2; ++c) {
    fPeakTo[c] = pks[c];
    fRmsTo[c] = 10 * std::log10(mss[c] + 1e-12f);
    if (pks[c] >= hold[c]) { hold[c] = pks[c]; fHoldT[c] = now; }
  }
  if (!r.dots.empty() && now - fDotFine > .3) points(r.dots, now);  // the Meter gets finer ones with its sound
  if (!r.wave.empty()) {
    if (fWave.empty()) fWave.assign(2 * kWave, 0);
    for (size_t i = 0; i + 1 < r.wave.size(); i += 2) {
      fWave[(size_t)fWaveAt * 2] = r.wave[i];
      fWave[(size_t)fWaveAt * 2 + 1] = r.wave[i + 1];
      fWaveAt = (fWaveAt + 1) % kWave;
      waves = std::min(waves + 1, kWave);
    }
  }
}

// ------------------------------------------------------------------------------------------------- what is shown
bool Gauge::step(const GaugeMotion& how, double now) {
  const double dt = fStepAt < 0 ? 0 : std::clamp(now - fStepAt, 0., .2);
  fStepAt = now;
  bool moves = false;
  const bool heard = now - fSoundAt < .25, loudOn = now - fAt < .4;
  live = heard || loudOn;
  const float a = (float)std::pow(how.smooth, dt * 60), drop = (float)(how.fall * dt), away = (float)std::pow(.86, dt * 60);
  for (size_t i = 0; i < db.size(); ++i) {
    if (heard) db[i] = db[i] <= kNone ? fTo[i] : db[i] * a + fTo[i] * (1 - a);
    else if (db[i] > kNone) { db[i] -= (float)(90 * dt); if (db[i] < -150) db[i] = kNone; else moves = true; }
    held[i] = std::max(db[i], held[i] - drop);
    if (!heard && how.fall > 0 && held[i] > -150) moves = true;
  }
  follow(dt, heard);
  for (int b = 0; b < 4; ++b) {
    const float k = heard ? 1 - (float)std::pow(.8, dt * 60) : 1 - away;
    mid[b] += ((heard ? fMidTo[b] : 0) - mid[b]) * k;
    side[b] += ((heard ? fSideTo[b] : 0) - side[b]) * k;
  }
  for (int c = 0; c < 2; ++c) {
    const float p = loudOn ? fPeakTo[c] : -90, q = loudOn ? fRmsTo[c] : -90;
    peak[c] = std::max(-90.f, std::max(p, peak[c] - (float)(45 * dt)));  // up at once, down like a meter
    rms[c] = std::max(-90.f, rms[c] + (q - rms[c]) * (1 - (float)std::pow(.8, dt * 60)));
    if (now - fHoldT[c] > 1.5) hold[c] = std::max(-90.f, hold[c] - (float)(24 * dt));
    if (peak[c] > -89 || hold[c] > -89) moves = true;
  }
  const float to = loudOn ? last.corr : 0;
  corr += (to - corr) * (1 - (float)std::pow(.8, dt * 60));
  if (!loudOn && std::fabs(corr) < .004f) corr = 0;
  if (std::fabs(to - corr) > .004f) moves = true;
  waveSlid = (float)std::clamp((now - fAt) * 100, 0., 10.);
  if (hz > 0 && heldHz > 0) heldHz *= std::pow(fHzTo / heldHz, 1 - std::pow(.8, dt * 60));
  if (now - fDotT > .35 && (!fDots[0].empty() || !fDots[1].empty() || !fDots[2].empty())) { for (auto& q : fDots) q.clear(); moves = true; }
  if (!heard && hz > 0) { hz = 0; fClear = 0; moves = true; }
  return moves || live;
}

void Gauge::follow(double dt, bool heard) {
  auto noteAt = [](double hz) { return (int)std::lround(69 + 12 * std::log2(hz / 440)); };
  for (Top& t : tops) t.gone += (float)dt;
  if (heard)
    for (const song::Partial& f : fTops) {
      auto it = std::find_if(tops.begin(), tops.end(), [&](const Top& t) { return std::fabs(12 * std::log2(f.hz / t.hz)) < .8; });
      if (it == tops.end()) { tops.push_back({noteAt(f.hz), f.hz, f.db, 0, 0}); continue; }
      it->db = f.db;
      it->gone = 0;
      if (std::fabs(12 * std::log2(f.hz / it->hz)) > .35) {  // it glides (a kick, a sweep): no name until it stands
        it->hz = f.hz;
        it->note = noteAt(f.hz);
        it->age = 0;
        continue;
      }
      it->hz *= std::pow(f.hz / it->hz, 1 - std::pow(.8, dt * 60));
      it->age += (float)dt;
      if (std::fabs(69 + 12 * std::log2(it->hz / 440) - it->note) > .6) it->note = noteAt(it->hz);  // between two notes it keeps its name
    }
  tops.erase(std::remove_if(tops.begin(), tops.end(), [&](const Top& t) { return t.gone > .35f || (t.gone > 0 && t.age < .15f); }), tops.end());
}

void Gauge::reset() {
  last = {};
  history = 0;
  fAtH = 0;
  maxM = maxS = -90;
  maxPeak = -180;
  crest = psr = 0;
  corrLow = 1;
  fN3 = fAt3 = 0;
  hold[0] = hold[1] = -90;
  waves = 0;
  held = db;
  ++readings;
}

void Gauge::keep() {
  if (loudest() < 0) return;
  kept = db;
  keptLo = lo;
  keptHi = hi;
}

double Gauge::hzAt(int i) const { return db.size() < 2 ? lo : lo * std::pow(hi / lo, i / (double)(db.size() - 1)); }

int Gauge::loudest() const {
  if (db.empty()) return -1;
  const int i = (int)(std::max_element(db.begin(), db.end()) - db.begin());
  return db[(size_t)i] > -90 ? i : -1;
}

double Gauge::loudestHz() const {
  const int i = loudest(), n = (int)db.size();
  if (i < 0) return 0;
  double off = 0;
  if (i > 0 && i < n - 1) {
    const double a = db[(size_t)i - 1], b = db[(size_t)i], c = db[(size_t)i + 1], w = a - 2 * b + c;
    if (w < -1e-6) off = std::clamp(.5 * (a - c) / w, -.5, .5);
  }
  return lo * std::pow(hi / lo, (i + off) / (n - 1));
}

float Gauge::bandCorr(int b, float* sidePart) const {
  const float m = mid[b], s = side[b], all = m + s;
  if (all < 1e-9f) { if (sidePart) *sidePart = 0; return 2; }
  if (sidePart) *sidePart = s / all;
  return (m - s) / all;
}

std::pair<float, float> Gauge::wave(int back) const {
  if (back >= waves) return {0, 0};
  const size_t i = (size_t)((fWaveAt + kWave - 1 - back) % kWave);
  return {fWave[i * 2], fWave[i * 2 + 1]};
}

Gauge* Gauges::find(const std::string& id) {
  auto it = fAll.find(id);
  return it == fAll.end() ? nullptr : &it->second;
}
void Gauges::reset(const std::string& id) {
  of(id).reset();
  if (onReset) onReset(id);
}
Gauges& gauges() {
  static Gauges g;
  return g;
}

// ------------------------------------------------------------------------------------------------- the Tuner's strings
const std::vector<int>& tuningStrings(const std::string& mode) {
  static const std::map<std::string, std::vector<int>> T = {
      {"guitar", {40, 45, 50, 55, 59, 64}}, {"dropd", {38, 45, 50, 55, 59, 64}}, {"dadgad", {38, 45, 50, 55, 57, 62}},
      {"bass", {28, 33, 38, 43}},           {"uke", {67, 60, 64, 69}},           {"violin", {55, 62, 69, 76}},
      {"cello", {36, 43, 50, 57}},          {"banjo", {67, 50, 55, 59, 62}}};
  static const std::vector<int> none;
  auto it = T.find(mode);
  return it == T.end() ? none : it->second;
}

TunedNote tuned(double hz, double ref, int transpose, const std::string& mode) {
  TunedNote t;
  if (!(hz > 0) || !(ref > 0)) return t;
  const double at = 69 + 12 * std::log2(hz / ref);
  const auto& s = tuningStrings(mode);
  int to = (int)std::lround(at);
  if (!s.empty()) {  // Transpose tunes the whole instrument higher or lower (-1: guitar in E flat, 2: a capo on the second fret)
    t.string = 0;
    auto off = [&](int i) { return std::fabs(at - s[(size_t)i] - transpose); };
    for (int i = 1; i < (int)s.size(); ++i) if (off(i) < off(t.string)) t.string = i;
    to = s[(size_t)t.string] + transpose;
  }
  t.note = to;
  t.cents = (at - to) * 100;
  return t;
}

}  // namespace fn::dev
