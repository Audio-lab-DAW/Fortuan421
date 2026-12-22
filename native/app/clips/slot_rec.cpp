// Fortuan Native: see slot_rec.h.
#include "clips/slot_rec.h"

#include <algorithm>
#include <cmath>

#include "clips/clips.h"

namespace fn::ui {
namespace {
constexpr double kEarly = 0.125;   // a key pressed this many beats before the start belongs to the first beat
constexpr double kLead = 0.15;     // the notes go in this many seconds before the end, so the next pass starts with them
constexpr double kOpenBars = 64;
}  // namespace

void SlotRec::press(const std::string& track, const std::string& scene) {
  song::Song* S = fH->hSong();
  if (!S) return;
  if (on(track, scene)) { finish(); return; }
  if (active()) finish();
  const int t = S->trackIndex(track);
  if (t < 0) return;
  int row = 0;
  for (const song::SesScene& s : S->ses.scenes) { if (!song::Session::isDock(s)) ++row; if (s.id == scene) break; }
  if (!S->recordSlot(track, scene, S->tracks[t].name + " " + std::to_string(row), (bars ? bars : kOpenBars) * 4.0)) {
    fH->hNotify("Notes are recorded on instrument tracks. For sound, use Record on an audio track.", 0);
    return;
  }
  fTrack = track;
  fScene = scene;
  fLen = bars * 4.0;
  fNotes.clear();
  fHeld.clear();
  fGoing = fEarly = false;
  fLast = fH->hBeat();
  fPos = -1e9;
  fH->hEdited(false);
  if (!fH->hPress(track, scene)) { drop(); return; }
  update(fH->hBeat());
}

double SlotRec::posAt(double beat) const {
  const song::Song* S = fH->hSong();
  double d = beat - fLast;
  if (S && S->loopOn && S->loopB > S->loopA) {  // across the wrap of the song's loop
    const double L = S->loopB - S->loopA;
    if (d < -L / 2) d += L; else if (d > L / 2) d -= L;
  }
  return fPos + d;
}

void SlotRec::update(double beat) {
  if (!active()) return;
  song::Song* S = fH->hSong();
  const song::LaunchState* st = S ? fH->hLauncher().state(fTrack) : nullptr;
  if (!S || !S->ses.slot(fTrack, fScene) || !st) { drop(); return; }
  if (fGoing) fPos = posAt(beat);
  else if (st->playing == fScene) { fGoing = true; fPos = std::max(0.0, beat - st->since); }
  else if (st->queued == fScene) {
    fPos = beat - st->at;
    if (fPos > 0) fPos -= S->loopB - S->loopA;  // it starts after the wrap
  } else { finish(); return; }                  // stopped, or another clip launched on the track
  fLast = beat;
  if (!fLen || !fGoing) return;
  if (!fEarly && fPos >= fLen - kLead * S->bpm / 60) { fEarly = true; if (!fNotes.empty() || !fHeld.empty()) write(false); }
  if (fPos >= fLen) finish();
}

bool SlotRec::note(const std::string& track, int p, float v, bool down, double beat) {
  song::Song* S = fH->hSong();
  if (!S || !std::isfinite(beat) || !fH->hPlaying()) return false;
  if (active() && track == fTrack) {
    const double at = posAt(beat);
    if (auto h = fHeld.find(p); h != fHeld.end()) {
      fNotes.push_back({(float)h->second.s, (float)std::max(1 / 16.0, at - h->second.s), (float)h->second.v, (uint8_t)p});
      fHeld.erase(h);
    }
    if (down && at > -kEarly && (!fLen || at < fLen)) fHeld[p] = {std::max(0.0, at), v};
    return true;
  }
  const std::string key = track + "|" + std::to_string(p);
  if (!down) {
    auto d = fDub.find(key);
    if (d == fDub.end()) return false;
    const Dub n = d->second;
    fDub.erase(d);
    const song::SlotClip* c = S->ses.slot(track, n.scene);
    if (!c) return true;
    double l = beat - n.beat;
    if (l < 0) l += std::max(0.0, S->loopB - S->loopA);
    if (S->addSlotNote(track, n.scene, {(float)n.s, (float)std::clamp(l, 1 / 16.0, c->len), (float)n.v, (uint8_t)p})) fH->hEdited(false);
    return true;
  }
  if (!overdub || !fH->hArmed(track)) return false;
  const song::LaunchState* st = fH->hLauncher().state(track);
  const song::SlotClip* c = st && !st->playing.empty() ? S->ses.slot(track, st->playing) : nullptr;
  if (!c || !c->midi) return false;
  double s = std::fmod(beat - st->since, c->len);
  if (s < 0) s += c->len;
  fDub[key] = {st->playing, s, v, beat};
  return true;
}

std::vector<song::Note> SlotRec::notes(bool all) const {
  std::vector<song::Note> r = fNotes;
  if (all) for (auto& [p, h] : fHeld) r.push_back({(float)h.s, (float)std::max(1 / 16.0, (fLen ? fLen : fPos) - h.s), (float)h.v, (uint8_t)p});
  std::sort(r.begin(), r.end(), [](const song::Note& a, const song::Note& b) { return a.s < b.s; });
  return r;
}

void SlotRec::write(bool done) {
  song::Song* S = fH->hSong();
  if (!S) return;
  const double len = fLen ? fLen : std::max(1.0, std::ceil(fPos / 4 - 1e-6)) * 4;
  S->setSlotTake(fTrack, fScene, notes(true), len, done);
  fH->hEdited(false);
}

void SlotRec::finish() {
  if (!active()) return;
  song::Song* S = fH->hSong();
  if (S && S->ses.slot(fTrack, fScene)) {
    write(true);
    const song::SlotClip* c = S->ses.slot(fTrack, fScene);
    const size_t n = c ? c->notes.size() : 0;
    fH->hNotify("Recorded " + std::to_string(n) + (n == 1 ? " note" : " notes") + " into " + (c ? c->name : "the slot"), 0);
  }
  drop();
}

void SlotRec::stopped() { fDub.clear(); finish(); }
void SlotRec::drop() { fTrack.clear(); fScene.clear(); fHeld.clear(); fNotes.clear(); }

std::string SlotRec::look() const {
  if (!running()) return "waiting…";
  if (fLen) return std::to_string(std::min((int)fLen, (int)fPos + 1)) + " / " + std::to_string((int)fLen) + " beats";
  const int b = (int)(fPos / 4) + 1;
  return std::to_string(b) + (b == 1 ? " bar" : " bars");
}

}  // namespace fn::ui
