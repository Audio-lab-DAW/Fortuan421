// One hand, many tracks (Ilja, 24 Dec 2026): Mute, Solo and record held and moved on over other tracks, Alt-click on Solo, and
// the volume or pan of several selected tracks at once. The headers and the Mixer both use this. docs/native-ui/arrangement.md,
// "Many tracks at once".
#include <algorithm>
#include <cmath>
#include <utility>

#include "arrange/arrange.h"
#include "mixer/mixer.h"
#include "song/knobs.h"
#include "song/song.h"

namespace fn::ui {

// ============================================================================================ Mute, Solo, record

bool ArrangeScreen::flagOf(Flag what, int t) const {
  if (!fSong || t < 0 || t >= (int)fSong->tracks.size()) return false;
  const song::Track& k = fSong->tracks[(size_t)t];
  return what == Flag::Mute ? k.mute : what == Flag::Solo ? k.solo : armed(k.id);
}

void ArrangeScreen::flagsChanged(const std::vector<double>& was, const std::vector<char>& wasHeard, const std::vector<int>& tracks, bool mute) {
  // only what shows it is redrawn: the track's own header, and for Mute its clips and the thin bars it has in the rows of
  // the groups around it (Solo changes nothing in the clips). Before, every click drew the whole arrangement again.
  for (int t : tracks) {
    rowLookChanged(t, mute);
    for (int g = fSong->trackIndex(fSong->tracks[t].grp), n = 0; mute && g >= 0 && g != t && n < 12; g = fSong->trackIndex(fSong->tracks[g].grp), ++n) rowLookChanged(g, true);
  }
  refreshButtons();
  if (!fMixer->hidden()) fMixer->valuesChanged();
  sendLevels(was, wasHeard);
  if (onMix) onMix();
}

void ArrangeScreen::setFlags(Flag what, const std::vector<std::pair<int, bool>>& to, const char* label) {
  if (what == Flag::Arm) {
    std::vector<std::pair<std::string, bool>> ids;
    for (const auto& [i, on] : to) ids.push_back({fSong->tracks[(size_t)i].id, on});
    for (const auto& [id, on] : ids) arm(id, on);
    if (!fMixer->hidden()) fMixer->valuesChanged();
    return;
  }
  const bool mute = what == Flag::Mute;
  const std::vector<double> was = fSong->liveVols();
  const std::vector<char> wasHeard = fSong->heard();
  if (!fSong->setTrackFlags(to, mute ? "mute" : "solo", label, true)) return;
  std::vector<int> ts;
  for (const auto& [i, on] : to) ts.push_back(i);
  flagsChanged(was, wasHeard, ts, mute);
}

void ArrangeScreen::pressFlag(Flag what, const std::vector<int>& tracks, bool other, bool held) {
  if (!fSong) return;
  std::vector<int> ts;
  for (int i : tracks)
    if (i >= 0 && i < (int)fSong->tracks.size() && !(what == Flag::Arm && (fSong->tracks[(size_t)i].group || fSong->tracks[(size_t)i].bus))) ts.push_back(i);
  if (ts.empty()) return;
  bool on = !flagOf(what, ts.front());
  if (what != Flag::Mute && (what == Flag::Solo ? soloOne : armOne) != other) {
    std::vector<std::pair<int, bool>> to;
    for (int i = 0; i < (int)fSong->tracks.size(); ++i)
      if (flagOf(what, i) && std::find(ts.begin(), ts.end(), i) == ts.end()) to.push_back({i, false});
    on = on || !to.empty();  // one of several that are on: it stays and the others go
    // all in one go, the new ones first: nothing else is heard in between, and the input stays open
    for (int i : ts) if (on && !flagOf(what, i)) to.insert(to.begin(), {i, true});
    if (!to.empty()) setFlags(what, to, ts.size() > 1 ? "Solo tracks" : "Solo");
  }
  swipeStart(what, ts, on);
  if (!held) swipeEnd();
}

void ArrangeScreen::swipeStart(Flag what, const std::vector<int>& first, bool on) {
  if (!fSong || first.empty()) return;
  fSwipe = Swipe{what, on, first, {}};
  for (int i = 0; i < (int)fSong->tracks.size(); ++i) fSwipe.was.push_back(flagOf(what, i));
  swipeOver({});
}

void ArrangeScreen::swipeOver(const std::vector<int>& tracks) {
  if (!fSong || fSwipe.first.empty() || fSwipe.was.size() != fSong->tracks.size()) return;
  std::vector<char> want = fSwipe.was;
  auto take = [&](const std::vector<int>& v) { for (int i : v) if (i >= 0 && i < (int)want.size()) want[(size_t)i] = fSwipe.on; };
  take(fSwipe.first);
  take(tracks);
  std::vector<std::pair<int, bool>> to;
  for (int i = 0; i < (int)want.size(); ++i) {
    const song::Track& t = fSong->tracks[(size_t)i];
    if (fSwipe.what == Flag::Arm && (t.group || t.bus)) continue;  // nothing to record there
    if (flagOf(fSwipe.what, i) != (bool)want[(size_t)i]) to.push_back({i, (bool)want[(size_t)i]});
  }
  const bool many = fSwipe.first.size() > 1;
  if (!to.empty()) setFlags(fSwipe.what, to, fSwipe.what == Flag::Mute ? many ? "Mute tracks" : "Mute" : many ? "Solo tracks" : "Solo");
}

void ArrangeScreen::swipeEnd() {
  fSwipe = Swipe{};
  if (fSong) fSong->endGesture();
}

bool ArrangeScreen::soloOnly(const std::vector<int>& tracks, bool held) {
  if (!fSong || tracks.empty()) return false;
  std::set<std::string> now, want;
  for (const song::Track& t : fSong->tracks) if (t.solo) now.insert(t.id);
  for (int i : tracks) if (i >= 0 && i < (int)fSong->tracks.size()) want.insert(fSong->tracks[(size_t)i].id);
  const bool back = now == want;
  if (back) want = fSoloed == now ? fSoloWas : std::set<std::string>{};
  else {
    if (now.empty() || fSoloed != now) fSoloWas = now;  // from one Alt-click on to the next the first solos stay the ones to go back to
    fSoloed = want;
  }
  std::vector<std::pair<int, bool>> to;
  for (int i = 0; i < (int)fSong->tracks.size(); ++i)
    if (const song::Track& t = fSong->tracks[(size_t)i]; t.solo != (want.count(t.id) > 0)) to.push_back({i, !t.solo});
  if (!to.empty()) setFlags(Flag::Solo, to, back ? "Solos as before" : "Solo only this");
  if (!held) fSong->endGesture();
  return !back;
}

// ============================================================================================ volume and pan of a selection

double ArrangeScreen::moveWith(bool volume, double was, double from, double to) {
  if (!volume) return std::clamp(was + to - from, 0.0, 1.0);
  const double g = std::clamp(std::max(was, 0.001) * std::max(to, 0.001) / std::max(from, 0.001), 0.0, 2.0);  // -60 dB stands for silence, so a fader can come back from it
  return g < 0.0011 ? 0 : g;
}

bool ArrangeScreen::writing(const std::string& pid) const { return (fRec.active && fRec.id == pid) || std::any_of(fRecAlong.begin(), fRecAlong.end(), [&](const Rec& r) { return r.id == pid; }) || !fClipW.key.empty(); }

bool ArrangeScreen::laneRuns(const std::string& pid) const {
  if (!fSong) return false;
  const auto it = fSong->pauto.find(pid);
  return it != fSong->pauto.end() && !it->second.empty() && !fSong->laneOff(pid);
}

void ArrangeScreen::withStart(int track, const std::string& key, double from, bool all) {
  fWith = With{};
  if (!fSong || track < 0 || track >= (int)fSong->tracks.size()) return;
  fWith.id = "t:" + fSong->tracks[(size_t)track].id + ":" + key;
  fWith.key = key;
  fWith.from = from;
  fWith.all = all;
  const bool side = key == "panl" || key == "panr";
  for (int i : severalTracks(track)) {
    const song::Track& t = fSong->tracks[(size_t)i];
    if (i == track || (side && !t.split)) continue;  // one side of a split pan: only the other split ones have it
    const SplitPan::Sides s = side ? sidesNow(t) : SplitPan::Sides{};
    fWith.rest.push_back({i, key == "vol" ? t.vol : ((key == "panl" ? s.l : key == "panr" ? s.r : t.pan) + 1) / 2});
  }
}

void ArrangeScreen::withMove(double to) {
  if (!fSong || fWith.rest.empty()) return;
  // while the held one is written as automation, or into its clip, the others wait: only one knob can be written at a time
  if (writing(fWith.id)) return;
  const bool vol = fWith.key == "vol", left = fWith.key == "panl", side = left || fWith.key == "panr";
  auto pid = [&](int i, const std::string& k) { return "t:" + fSong->tracks[(size_t)i].id + ":" + k; };
  std::erase_if(fWith.rest, [&](const auto& r) { return r.first >= (int)fSong->tracks.size(); });
  std::vector<std::string> off;
  if (!std::exchange(fWith.begun, true)) {
    std::vector<song::Song::SplitAt> own;
    for (const auto& [i, was] : fWith.rest) {
      if (laneRuns(pid(i, fWith.key))) off.push_back(pid(i, fWith.key));  // as for the held one: its automation goes off
      const song::Track& t = fSong->tracks[(size_t)i];  // and both sides get their own places, as moveSide does it
      if (side && t.pan != 0 && !fSong->panRuled(i) && !knobOwned(pid(i, "panl")) && !knobOwned(pid(i, "panr"))) {
        const SplitPan::Sides s = sidesNow(t);
        own.push_back({i, true, s.l, s.r, 0});
      }
    }
    if (fSong->setSplit(own, "Pan", true)) for (const auto& a : own) sendPan(a.track);
  }
  std::vector<std::pair<int, double>> v;
  for (const auto& [i, was] : fWith.rest) {
    fMixer->alongBegin(i);  // a sound in the Stage's room goes along
    const song::Track& t = fSong->tracks[(size_t)i];
    const double n = fWith.all ? to : moveWith(vol, was, fWith.from, to);
    v.push_back({i, vol ? n : side ? song::sideBack(n * 2 - 1, panNow(t), left ? t.panL : t.panR) : n * 2 - 1});
  }
  fSong->setTrackValues(v, fWith.key.c_str(), off, true);
  if (!off.empty()) { edited(false); autoChanged(); }
  else for (const auto& [i, x] : v) if (fSong->sectionRuled(pid(i, fWith.key))) { laneHeld(); break; }  // the sections' steps bring them along
  const fm::Value T = fSong->shown().get("tracks");
  for (const auto& [i, x] : v) {
    fMixer->along(i, vol ? x : -9, vol ? -9 : fSong->tracks[(size_t)i].panMid(), 1);
    sendKnob(song::findKnob(T, pid(i, fWith.key)), vol ? song::gainPos(x) : (x + 1) / 2);
    if (!fMixer->hidden() && i < (int)fMixer->strips().size()) fMixer->strips()[(size_t)i]->invalidate();
  }
  fHeaders->invalidate();
}

void ArrangeScreen::withEnd() {
  for (const auto& [i, was] : fWith.rest) fMixer->alongEnd(i);
  if (fWith.begun && fSong) fSong->endGesture();
  fWith = With{};
}

// ============================================================================================ the headers' side

// The tracks whose button the pointer has reached, counted from the one it was pressed on. A track counts from the edge of its
// button on, so a hand that shakes on a small row does not take the next one along.
void ArrHeaders::swipeAt(SkPoint p) {
  const song::Song* S = fS->fSong.get();
  fSwipeP = p;
  const float h = bounds().height(), y = std::clamp(p.y(), 0.f, h);
  std::vector<int> over;
  for (int i = 0; S && i < (int)S->tracks.size() && i + 1 < (int)fS->fRowY.size(); ++i) {
    if (i == fSwipeTrack || S->tracks[(size_t)i].hidden) continue;
    const SkRect r = buttonRect(i, fSwipeBtn);
    const bool there = r.left() >= 0 && r.right() <= bounds().width();  // a row that does not show the button counts from its middle
    const float mid = fS->fRowY[(size_t)i] - fS->fV.y0 + fS->rowHeight(i) / 2;
    if (i > fSwipeTrack ? y >= (there ? r.top() : mid) : y <= (there ? r.bottom() : mid)) over.push_back(i);
  }
  fS->swipeOver(over);
  if (edgeSpeed(p.y()) != 0) animate();
}

}  // namespace fn::ui
