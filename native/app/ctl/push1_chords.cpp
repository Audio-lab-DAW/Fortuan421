// Fortuan Native: chords inside Scales on the Push 1 (task PCH) and the notes the pads hold. With a chord type picked every pad
// plays the chord of its own note in the song's scale; the note you hit always stays, an inversion moves the others under it.
#include <algorithm>
#include <cstdlib>

#include "ctl/push1.h"
#include "keyboard/key_piano.h"

namespace fn::ctl {

namespace {
constexpr const char* kIds[] = {"", "triad", "seventh", "ninth", "sixth", "add9", "sus2", "sus4", "power", "octave"};
const ui::kp::ChordDef* def(int type) {
  if (type > 0 && type < Push1::kChordTypes)
    for (auto& d : ui::kp::chords())
      if (std::string(d.id) == kIds[type]) return &d;
  return nullptr;
}
}  // namespace

const char* Push1::chordTypeName(int type) {
  const auto* d = def(type);
  return d ? d->name : "Off";
}
const char* Push1::inversionName(int inv) {
  static const char* n[] = {"Root", "1st", "2nd", "3rd", "Auto"};
  return n[std::clamp(inv, 0, (int)kAutoInv)];
}

std::vector<int> Push1::padChord(int pitch, int type, int inv) const {
  const auto* d = def(type);
  if (!d) return {pitch};
  std::vector<int> sc = fM.scale();
  if (sc.empty()) sc = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
  const int root = fM.keyRoot();
  auto in = [&](int p) { return std::find(sc.begin(), sc.end(), ((p - root) % 12 + 12) % 12) != sc.end(); };
  std::vector<int> a;
  if (!d->degrees.empty() && in(pitch)) {
    std::vector<int> up;  // the scale from the pad's note on
    for (int p = pitch; p <= pitch + 48; p++) if (in(p)) up.push_back(p);
    for (int k : d->degrees) if (k < (int)up.size()) a.push_back(up[k]);
  } else {
    for (int k : d->fixed) a.push_back(pitch + k);
  }
  std::sort(a.begin(), a.end());
  const int n = (int)a.size();
  inv = std::min(inv, n - 1);
  if (inv > 0) for (int k = inv; k < n; k++) a[k] -= 12;  // the top notes come down an octave
  std::vector<int> r = {pitch};
  std::sort(a.begin(), a.end());
  for (int p : a) if (p >= 0 && p <= 127 && std::find(r.begin(), r.end(), p) == r.end()) r.push_back(p);
  return r;
}

// Auto: of every inversion the one whose notes lie closest to the chord before (voice leading)
std::vector<int> Push1::nextChord(int pitch, int type) {
  std::vector<int> best = padChord(pitch, type, fO.inversion == kAutoInv ? 0 : fO.inversion);
  if (fO.inversion == kAutoInv && !fLastChord.empty()) {
    int cost = 1 << 20;
    for (int inv = 0; inv < 4; inv++) {
      const auto c = padChord(pitch, type, inv);
      int sum = 0;
      for (int p : c) {
        int d = 1000;
        for (int q : fLastChord) d = std::min(d, std::abs(p - q));
        sum += d;
      }
      if (sum < cost) { cost = sum; best = c; }
    }
  }
  fLastChord = best;
  return best;
}

// two pads may hold the same note (chords share them): it is struck again, and ends with the last pad that holds it
void Push1::noteOn(int track, int pitch, float v) {
  int& n = fSounding[{track, pitch}];
  if (n++ > 0) fM.note(track, false, pitch, 0);
  fM.note(track, true, pitch, v);
}
void Push1::noteOff(int track, int pitch) {
  auto it = fSounding.find({track, pitch});
  if (it == fSounding.end() || --it->second > 0) return;
  fSounding.erase(it);
  fM.note(track, false, pitch, 0);
}

void Push1::pressPad(int note, int pitch, float v, const std::vector<int>& tracks, bool chords) {
  const double now = fHub.now();
  releasePad(note);
  const bool strum = fArp.on && fArp.set.mode == Arp::Strum && chords;
  std::vector<int> notes = {pitch};
  if (chords && (fO.chord > 0 || strum)) notes = nextChord(pitch, fO.chord > 0 ? fO.chord : 1);  // Strum without a chord: a triad
  Held& h = fPlayed[note];
  h = {tracks, notes, {}, fArp.on && !strum};
  if (chords) {
    bool down = false;
    for (auto& l : fLamps) down |= l.down;
    if (!down) fLamps.clear();  // notes kept by Hold: a new hand replaces them
    fLamps.push_back({note - 36, notes, true});
  }
  if (h.arp) {
    for (int p : notes) fArp.press(tracks[0], p, v, now);
    return;
  }
  h.on = std::vector<bool>(notes.size(), !strum);
  if (!strum) {
    for (int p : notes) for (int t : tracks) noteOn(t, p, v);
    return;
  }
  std::vector<int> order(notes.size());
  for (size_t i = 0; i < order.size(); i++) order[i] = (int)i;
  std::sort(order.begin(), order.end(), [&](int a, int b) { return fArp.set.style == Arp::Down ? notes[a] > notes[b] : notes[a] < notes[b]; });
  for (size_t j = 0; j < order.size(); j++) fStrum.push_back({now + (double)j * fArp.set.strum / 1000.0, note, order[j], v});
  stepStrum(now);
}

void Push1::stepStrum(double now) {
  for (size_t i = 0; i < fStrum.size();) {
    if (fStrum[i].at > now + 1e-6) { i++; continue; }
    const StrumNote s = fStrum[i];
    fStrum.erase(fStrum.begin() + (long)i);
    auto it = fPlayed.find(s.pad);
    if (it == fPlayed.end() || s.i >= (int)it->second.notes.size()) continue;
    it->second.on[s.i] = true;
    for (int t : it->second.tracks) noteOn(t, it->second.notes[s.i], s.v);
    flashNotes({it->second.notes[s.i]}, std::clamp(fArp.set.strum * .0009, .04, .4));
  }
}

void Push1::releasePad(int note) {
  auto it = fPlayed.find(note);
  if (it == fPlayed.end()) return;
  const Held h = it->second;
  fPlayed.erase(it);
  fStrum.erase(std::remove_if(fStrum.begin(), fStrum.end(), [&](const StrumNote& s) { return s.pad == note; }), fStrum.end());
  for (size_t i = 0; i < h.notes.size(); i++) {
    if (h.arp) fArp.release(h.tracks[0], h.notes[i]);
    else if (h.on[i]) for (int t : h.tracks) noteOff(t, h.notes[i]);
  }
  for (size_t i = 0; i < fLamps.size(); i++) {
    if (fLamps[i].pad != note - 36 || !fLamps[i].down) continue;
    if (h.arp && fArp.on && fArp.set.hold) fLamps[i].down = false;
    else fLamps.erase(fLamps.begin() + (long)i);
    break;
  }
}

void Push1::releasePads() {
  while (!fPlayed.empty()) releasePad(fPlayed.begin()->first);
}
}  // namespace fn::ctl
