// Fortuan Native (task NUI stage 12): the live arpeggiator (see arp.h).
#include "ctl/arp.h"

#include <algorithm>
#include <cmath>

#include "ctl/model.h"

namespace fn::ctl {

const char* Arp::styleName(int s) {
  static const char* n[] = {"Up", "Down", "UpDown", "Random", "Played", "Chord"};
  return s >= 0 && s < kStyles ? n[s] : "Up";
}
const char* Arp::rateName(int r) {
  static const char* n[] = {"1/4", "1/4t", "1/8", "1/8t", "1/16", "1/16t", "1/32", "1/32t"};
  return n[std::clamp(r, 0, 7)];
}
double Arp::rateBeats(int r) {
  static const double b[] = {1, 2.0 / 3, 0.5, 1.0 / 3, 0.25, 1.0 / 6, 0.125, 1.0 / 12};
  return b[std::clamp(r, 0, 7)];
}

void Arp::setOn(bool o, double now) {
  if (o == on) return;
  on = o;
  if (!on) {
    allOff();
    fHeld.clear();
    fLatched = false;
  } else {
    fStep = -1;
    fT0 = now;
    fB0 = 0;
  }
}

void Arp::press(int track, int pitch, float vel, double now) {
  if (fLatched && fPressed == 0) {  // hold: a new chord replaces the kept one
    fHeld.clear();
    fLatched = false;
  }
  fPressed++;
  if (fHeld.empty() && !fM.playing()) {  // free clock starts at the first key, so the first note is instant
    fT0 = now;
    fB0 = 0;
    fStep = -1;
  }
  for (auto& h : fHeld)
    if (h.pitch == pitch && h.track == track) return;
  fHeld.push_back({track, pitch, vel});
  if (fNextAt < 0) fNextAt = now;  // the first step is due now
}

void Arp::release(int track, int pitch) {
  fPressed = std::max(0, fPressed - 1);
  if (set.hold) {
    if (fPressed == 0) fLatched = true;
    return;
  }
  fHeld.erase(std::remove_if(fHeld.begin(), fHeld.end(), [&](const Held& h) { return h.pitch == pitch && h.track == track; }),
              fHeld.end());
  if (fHeld.empty()) allOff();
}

void Arp::allOff() {
  if (fNow >= 0) fM.note(fNowTrack, false, fNow, 0);
  for (int p : fChord) fM.note(fNowTrack, false, p, 0);
  fChord.clear();
  fNow = -1;
  fOffAt = -1;
  fNextAt = -1;
}

double Arp::beatAt(double now) const {
  if (fM.playing()) return fM.beat();
  return fB0 + (now - fT0) * std::max(20.0, fM.tempoNow()) / 60.0;
}
double Arp::stepStart(long n) const { return (n + ((n & 1) ? set.swing : 0.f)) * rateBeats(set.rate); }

std::vector<int> Arp::order() const {
  std::vector<int> base;
  for (auto& h : fHeld) base.push_back(h.pitch);
  if (set.style != Played) std::sort(base.begin(), base.end());
  std::vector<int> all;
  for (int o = 0; o < std::max(1, set.octaves); o++)
    for (int p : base)
      if (p + 12 * o <= 127) all.push_back(p + 12 * o);
  if (set.style == Down) std::reverse(all.begin(), all.end());
  if (set.style == UpDown && all.size() > 2)
    for (int i = (int)all.size() - 2; i > 0; i--) all.push_back(all[i]);
  return all;
}

void Arp::step(double now) {
  if (!on) return;
  const double bpm = std::max(20.0, fM.tempoNow()), b = beatAt(now), r = rateBeats(set.rate);
  if (fHeld.empty()) {
    allOff();
    return;
  }
  long k = (long)std::floor(b / r);
  if ((k & 1) && b < stepStart(k)) k--;
  if (k != fStep) {
    if (fNow >= 0 || !fChord.empty()) allOff();
    const auto ord = order();
    const Held& h0 = fHeld.front();
    const float v = set.vel > 0 ? set.vel / 127.f : h0.vel;
    fNowTrack = h0.track;
    if (set.style == Chord) {
      for (int p : ord) fM.note(fNowTrack, true, p, v);
      fChord = ord;
      fNow = -1;
    } else if (!ord.empty()) {
      const long idx = fStep < 0 ? 0 : k;
      int p;
      if (set.style == Random) {
        fRand = fRand * 1103515245u + 12345u;
        p = ord[(fRand >> 16) % ord.size()];
      } else {
        p = ord[(size_t)(((idx % (long)ord.size()) + (long)ord.size()) % (long)ord.size())];
      }
      fNow = p;
      fM.note(fNowTrack, true, p, v);
    }
    fStep = k;
    fOffAt = stepStart(k) + set.gate * r;
    if (fOffAt <= b) fOffAt = b + 0.02 * r;
  }
  if (fOffAt >= 0 && b >= fOffAt) {
    if (fNow >= 0) fM.note(fNowTrack, false, fNow, 0);
    for (int p : fChord) fM.note(fNowTrack, false, p, 0);
    fChord.clear();
    fNow = -1;
    fOffAt = -1;
  }
  double next = stepStart(fStep + 1);
  if (fOffAt >= 0) next = std::min(next, fOffAt);
  fNextAt = now + std::max(0.001, (next - b) * 60.0 / bpm);
}

double Arp::due() const { return on && (!fHeld.empty() || fNow >= 0) ? fNextAt : -1; }

}  // namespace fn::ctl
