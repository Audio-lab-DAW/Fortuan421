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
constexpr double kTail = 0.25;     // seconds the recorder runs on, so the last sound is in the take
constexpr double kEdge = 0.002;    // seconds of fade at both ends of a recorded loop: no click
constexpr double kOver = 0.2;      // a click this far (of a bar) behind a bar line still means that line
}  // namespace

void SlotRec::press(const std::string& track, const std::string& scene) {
  song::Song* S = fH->hSong();
  if (!S) return;
  if (on(track, scene)) { finish(); return; }
  if (active()) finish();
  const int t = S->trackIndex(track);
  if (t < 0) return;
  fBar = S->barBeats(fH->hBeat());
  if (S->tracks[t].kind == "audio") {
    if (S->tracks[t].bus || S->tracks[t].group || S->ses.row(scene) < 0) return;
    fTrack = track;
    fScene = scene;
    fSound = true;
    fLen = bars * fBar;
    pressSound();
    return;
  }
  fSound = false;
  const int row = S->ses.row(scene) + 1;
  if (!S->recordSlot(track, scene, S->tracks[t].name + " " + std::to_string(row), (bars ? bars : kOpenBars) * fBar)) {
    fH->hNotify("Notes are recorded on instrument tracks. Sound goes on audio tracks.", 0);
    return;
  }
  fTrack = track;
  fScene = scene;
  fLen = bars * fBar;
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
  if (fSound) { updateSound(beat); return; }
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
  if (active() && !fSound && track == fTrack) {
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
  const double len = fLen ? fLen : std::max(1.0, std::ceil(fPos / fBar - 1e-6)) * fBar;
  S->setSlotTake(fTrack, fScene, notes(true), len, done);
  fH->hEdited(false);
}

void SlotRec::finish() {
  if (!active()) return;
  if (fSound) {
    if (fPhase == Starting || fPhase == Waiting) {  // nothing of it was played yet
      if (fPhase == Waiting) fH->hSoundStop([](SlotSound&&) {});
      drop();
    } else if (fPhase == Going && !fLen) fLen = std::max(1.0, std::ceil(fPos / fBar - kOver)) * fBar;  // it ends at that line
    return;
  }
  song::Song* S = fH->hSong();
  if (S && S->ses.slot(fTrack, fScene)) {
    write(true);
    const song::SlotClip* c = S->ses.slot(fTrack, fScene);
    const size_t n = c ? c->notes.size() : 0;
    fH->hNotify("Recorded " + std::to_string(n) + (n == 1 ? " note" : " notes") + " into " + (c ? c->name : "the slot"), 0);
  }
  drop();
}

void SlotRec::stopped() {
  fDub.clear();
  if (active() && fSound && fPhase == Going) {
    if (!fLen) fLen = std::max(1.0, std::ceil(fPos / fBar - kOver)) * fBar;
    fPhase = Saving;
    fH->hSoundStop([this, k = fToken](SlotSound&& t) { if (k == fToken) take(std::move(t)); });
  } else if (!fSound || fPhase == Waiting) finish();
}
void SlotRec::drop() {
  if (active() && fSound && (fPhase == Waiting || fPhase == Going)) fH->hSoundStop([](SlotSound&&) {});
  ++fToken;
  fTrack.clear(); fScene.clear(); fHeld.clear(); fNotes.clear();
  fSound = false;
}

// ---------------------------------------------------------------------------------------------------- sound

void SlotRec::pressSound() {
  fPhase = Starting;
  fPos = -1e9;
  const int k = ++fToken;
  if (!fH->hSoundStart(fTrack, [this, k](bool ok) { if (k == fToken) started(ok); else if (ok) fH->hSoundStop([](SlotSound&&) {}); })) drop();
}

void SlotRec::started(bool ok) {
  song::Song* S = fH->hSong();
  if (!ok || !S) { fPhase = Starting; drop(); return; }
  song::Launcher& L = fH->hLauncher();
  if (!fH->hPlaying()) {
    fH->hPlayClips();
    fAt = fFrom = fLast = fH->hBeat();
    fWraps = 0;
  } else {
    fFrom = fLast = fH->hBeat();
    const song::Launcher::Point p = L.point(fLast, S->ses.q > 0 ? S->ses.q : 1);
    fAt = p.at;
    fWraps = p.pass - L.pass();
    if (const song::LaunchState* st = L.state(fTrack); st && !st->playing.empty()) L.stop(fTrack, fLast);  // the clip there makes room
  }
  fPos = fLast - fAt - fWraps * (S->loopB - S->loopA);
  fPhase = Waiting;
}

void SlotRec::updateSound(double beat) {
  song::Song* S = fH->hSong();
  if (!S || S->trackIndex(fTrack) < 0 || S->ses.row(fScene) < 0) { drop(); return; }
  if (fPhase == Starting) return;
  fPos = posAt(beat);
  fLast = beat;
  if (fPhase == Waiting && fPos >= 0) fPhase = Going;
  if (fPhase != Going || !fLen || fPos < fLen + kTail * S->bpm / 60) return;
  fPhase = Saving;
  fH->hSoundStop([this, k = fToken](SlotSound&& t) { if (k == fToken) take(std::move(t)); });
}

void SlotRec::take(SlotSound&& t) {
  song::Song* S = fH->hSong();
  const std::string track = fTrack, scene = fScene;
  const double len = fLen;
  const int ti = S ? S->trackIndex(track) : -1;
  auto lost = [&](const std::string& why) { drop(); fH->hNotify("Nothing was recorded. " + why, 2); };
  if (ti < 0) { drop(); return; }
  if (t.L.empty() || t.sr <= 0) { lost(t.err); return; }
  // the part from the launch point on
  int wraps = fWraps;
  if (wraps > 0 && t.beat < fFrom - 1e-3) --wraps;  // the recorder itself began after the wrap
  const song::TempoMap& T = S->tempo;
  const double lead = wraps > 0 ? T.span(t.beat, S->loopB) + (wraps - 1) * T.span(S->loopA, S->loopB) + T.span(S->loopA, fAt) : T.span(t.beat, fAt);
  const long from = std::lround(lead * t.sr), n = std::lround(T.span(fAt, fAt + len) * t.sr), have = (long)t.L.size();
  if (from >= have) { lost("The input stopped before the clip began."); return; }
  auto cut = [&](const std::vector<float>& in) {
    std::vector<float> o((size_t)std::max(1L, std::min(n, have - from)), 0.f);
    for (long i = 0; i < (long)o.size(); ++i)
      if (const long k = from + i; k >= 0 && k < (long)in.size()) o[(size_t)i] = in[(size_t)k];
    const size_t f = std::min(o.size() / 2, (size_t)(kEdge * t.sr));
    for (size_t i = 0; i < f; ++i) { o[i] *= (float)i / f; o[o.size() - 1 - i] *= (float)i / f; }
    return o;
  };
  const std::vector<float> l = cut(t.L), r = t.R.empty() ? std::vector<float>() : cut(t.R);
  auto loud = [](const std::vector<float>& v) { return std::any_of(v.begin(), v.end(), [](float x) { return x != 0; }); };
  const bool silent = !loud(l) && !loud(r);
  const std::string name = S->tracks[ti].name + " " + std::to_string(S->ses.row(scene) + 1);
  std::string err;
  const std::string buf = S->addAudio(l, r, t.sr, err);
  if (buf.empty() || !S->setSlotSound(track, scene, buf, name, len)) { lost(err); return; }
  const double pos = posAt(fH->hBeat());
  drop();
  fH->hEdited(true);  // the engine loads the new file
  if (fH->hPlaying()) fH->hLauncher().launchAt(track, scene, fH->hBeat(), pos);
  fH->hNotify(silent ? "Recorded into " + name + ", but the input was silent. Check it in Settings > Audio." : "Recorded into " + name, silent ? 2 : 0);
}

std::string SlotRec::look() const {
  if (fSound && fPhase == Saving) return "saving…";
  if (!running()) return "waiting…";
  if (fLen) return std::to_string(std::min((int)fLen, (int)fPos + 1)) + " / " + std::to_string((int)fLen) + " beats";
  const int b = (int)(fPos / fBar) + 1;
  return std::to_string(b) + (b == 1 ? " bar" : " bars");
}

}  // namespace fn::ui
