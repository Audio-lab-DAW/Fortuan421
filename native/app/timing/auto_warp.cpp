// Fortuan Native: see auto_warp.h.
#include "timing/auto_warp.h"

#include <algorithm>
#include <cmath>

#include "../../engine/jobs/aj_listen.h"
#include "edits.h"
#include "samples/library.h"
#include "timing/beats.h"

namespace fn::timing {
namespace {
constexpr double kLoop = 40;  // seconds: up to here a file is a loop that begins on its first beat

// half or double as fast when that is closer to the song's tempo
double octave(double bpm, double songBpm) {
  double m = 1;
  for (double k : {0.5, 2.0}) if (std::fabs(std::log2(bpm * k / songBpm)) < std::fabs(std::log2(bpm * m / songBpm)) - 0.05) m = k;
  return bpm * m;
}

// One tempo through a longer recording: a straight line through its beats. False when the beats leave that line, so a
// recording that was played freely is not bent.
bool steady(const float* L, const float* R, size_t n, double sr, double songBpm, double& bpm, double& first) {
  const std::vector<Press> hits = pressesIn(L, R, n, sr);
  const Beats b = findBeats(hits);
  const size_t m = b.at.size();
  if (!b.found || m < 16) return false;
  double sk = 0, st = 0, skk = 0, skt = 0;
  for (size_t k = 0; k < m; ++k) { sk += (double)k; st += b.at[k]; skk += (double)k * (double)k; skt += (double)k * b.at[k]; }
  const double beat = (m * skt - sk * st) / (m * skk - sk * sk), at = (st - beat * sk) / (double)m;
  double off = 0;
  for (size_t k = 0; k < m; ++k) off += std::pow(b.at[k] - at - beat * (double)k, 2);
  if (!(beat > 0.2 && beat < 2) || std::sqrt(off / (double)m) > 0.06 * beat) return false;
  bpm = 60 / beat;
  // almost every song was made at a whole tempo: that one when it is less than a tenth of a beat away at the end
  if (const double whole = std::round(bpm); std::fabs(whole - bpm) / 60 * ((double)n / sr) < 0.1) bpm = whole;
  const double mid = at + beat * (double)((m - 1) / 2), found = 60 / bpm;  // the line turns around a beat in its middle
  bpm = octave(bpm, songBpm);
  const double P = 60 / bpm;
  // at half the tempo every second beat counts: the ones with the strong and low hits
  double best = -1;
  for (int k = 0; k < std::max(1, (int)std::lround(P / found)); ++k) {
    const double from = mid + k * found, f = from - std::floor(from / P) * P;
    double sum = 0;
    for (const Press& h : hits) if (std::fabs(h.t - f - std::round((h.t - f) / P) * P) < 0.04) sum += h.w + 2 * h.low;
    if (sum > best) { best = sum; first = f; }
  }
  if (P - first < 0.012) first = 0;  // a hair before a beat
  return true;
}
}  // namespace

NewWarp fitToTempo(const float* L, const float* R, size_t n, double sr, const std::string& name, double songBpm) {
  NewWarp w;
  if (!L || !n || !(sr > 0) || !(songBpm > 0)) return w;
  if (!R) R = L;
  const double secs = (double)n / sr;
  double bpm = 0, first = 0;
  if (secs <= kLoop) {
    smp::Pcm a;
    a.sr = sr;
    a.ch = 2;
    a.frames = (int64_t)n;
    a.L.assign(L, L + n);
    a.R.assign(R, R + n);
    bpm = smp::analyse(a, name).bpm;
    if (bpm > 0) {
      const double beats = secs * bpm / 60, whole = std::round(beats);
      if (whole < 1) return w;  // one hit out of a kit with its tempo in the name
      if (std::fabs(beats / whole - 1) <= 0.02) bpm = whole * 60 / secs;  // cut to whole beats: exactly that many
    }
  }
  if (!(bpm > 0) && (secs < 12 || !steady(L, R, n, sr, songBpm, bpm, first))) return w;
  w.bpm = octave(bpm, songBpm);
  const double beats = secs * w.bpm / 60, f = first * w.bpm / 60;
  w.off = f - std::floor(f + 1e-6);
  if (w.off < 1e-6) w.off = 0;
  w.pts = {{0, 0}, {secs, beats}};
  w.len = beats - w.off;
  const std::vector<double> hits = al::aj::onsets(L, R, n, sr);
  w.drums = hits.size() >= 4 && al::aj::drum(L, R, n, sr, hits) >= 6;
  return w;
}

bool warpNewClip(song::Song& s, const std::string& clipId, const float* L, const float* R, size_t n, double sr, const std::string& name, size_t steps) {
  int t, c;
  if (!s.findClip(clipId, t, c)) return false;
  const double start = s.tracks[(size_t)t].clips[(size_t)c].start;
  const NewWarp w = fitToTempo(L, R, n, sr, name, s.tempo.bpmAt(start));
  if (!(w.bpm > 0)) return false;
  if (!s.setWarp(clipId, true, &w.pts, false)) return false;
  s.editClip(clipId, "Warp", [&](fm::Value& v) {
    using fm::Value;
    fm::Value q = fm::objWith(v.get("warp"), fm::key("mode"), Value::str(w.drums ? "beats" : "cx"));
    v = fm::objWith(v, fm::key("warp"), fm::objWith(q, fm::key("au"), Value::num(1)));  // au: the mode was picked by listening
    v = fm::objWith(fm::objWith(v, fm::key("off"), Value::num(w.off)), fm::key("len"), Value::num(std::max(0.0625, w.len)));
    return true;
  });
  s.squashSince(steps, "Add audio");
  return true;
}

}  // namespace fn::timing
