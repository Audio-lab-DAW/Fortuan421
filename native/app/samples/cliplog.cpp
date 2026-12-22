// Fortuan Native (task NGP samples): the clip log (see cliplog.h).
#include "samples/cliplog.h"

#include <algorithm>
#include <cmath>

namespace fn::smp {

void ClipLog::feed(const std::string& track, float peak, double beat) {
  if (!(beat >= 0) || !std::isfinite(peak)) return;
  if (track == "@master") {
    size_t q = (size_t)beat;
    if (q < 100000) {
      if (fWave.size() <= q) fWave.resize(q + 1, 0);
      uint8_t v = (uint8_t)std::min(255.f, std::max(0.f, peak * 200.f));
      if (v > fWave[q]) { fWave[q] = v; ++fVer; }
    }
  }
  if (peak <= kOver) return;
  const int bar = (int)std::floor(beat / beatsPerBar) + 1;
  auto it = std::find_if(fP.begin(), fP.end(), [&](const ClipPlace& p) { return p.track == track && p.bar == bar; });
  if (it == fP.end()) {
    if (fP.size() >= kMax) {  // the oldest place goes
      auto old = std::min_element(fP.begin(), fP.end(), [](const ClipPlace& a, const ClipPlace& b) { return a.seq < b.seq; });
      fP.erase(old);
    }
    ClipPlace p;
    p.track = track;
    p.bar = bar;
    p.firstBeat = beat;
    fP.push_back(p);
    it = fP.end() - 1;
  }
  it->hits++;
  it->peak = std::max(it->peak, peak);
  it->seq = ++fSeq;
  ++fVer;
}

std::vector<ClipPlace> ClipLog::newestFirst() const {
  std::vector<ClipPlace> v = fP;
  std::sort(v.begin(), v.end(), [](const ClipPlace& a, const ClipPlace& b) { return a.seq > b.seq; });
  return v;
}

int ClipLog::hits(const std::string& track) const {
  int n = 0;
  for (auto& p : fP) if (p.track == track) n += p.hits;
  return n;
}

int ClipLog::total() const {
  int n = 0;
  for (auto& p : fP) n += p.hits;
  return n;
}

void ClipLog::clear() {
  fP.clear();
  fWave.clear();
  ++fVer;
  if (onClear) onClear();
}

}  // namespace fn::smp
