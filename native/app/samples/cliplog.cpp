// Fortuan Native (task NGP samples): the clip log (see cliplog.h).
#include "samples/cliplog.h"

#include <algorithm>
#include <cmath>

namespace fn::smp {

void ClipLog::feed(const std::string& track, float peak, double beat) {
  if (!(beat >= 0) || !std::isfinite(peak)) return;
  if (peak <= kOver) return;
  const int bar = bars.pos(beat).bar + 1;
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
  if (peak > it->peak) { it->peak = peak; it->beat = beat; }
  it->seq = ++fSeq;
  ++fVer;
}

std::vector<ClipPlace> ClipLog::newestFirst() const {
  std::vector<ClipPlace> v = fP;
  std::sort(v.begin(), v.end(), [](const ClipPlace& a, const ClipPlace& b) { return a.seq > b.seq; });
  return v;
}

const ClipPlace* ClipLog::chosen() const {
  for (auto& p : fP) if (p.bar == fPickBar && p.track == fPickTrack) return &p;
  return nullptr;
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
  choose("", 0);
  ++fVer;
  if (onClear) onClear();
}

}  // namespace fn::smp
