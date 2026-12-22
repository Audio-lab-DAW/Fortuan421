// Fortuan Native (task NUI stage 11): the clip launcher's playing logic (see launcher.h).
#include "song/launcher.h"

#include <algorithm>
#include <cmath>

namespace fn::song {

static const char* kSilence = "{\"clips\":[{\"s\":0,\"l\":0.25,\"off\":0,\"notes\":[]}]}";

double Launcher::quantise(double now) const {
  double q = fS ? fS->ses.q : 1;
  if (!transport || q == 0) return std::max(0.0, now);
  if (q < 0) return std::ceil(now - 1e-6);
  double step = 4 * q;  // 4/4
  return std::ceil(now / step - 1e-6) * step;
}

bool Launcher::send(const std::string& track, const std::string& node, double at) {
  if (!fE || node.empty()) return false;
  ++sent;
  if (!fE->launch(track, node, at)) { ++refused; return false; }
  return true;
}

bool Launcher::launch(const std::string& track, const std::string& scene, double now) {
  const Clip* c = fS ? fS->ses.slot(track, scene) : nullptr;
  if (!c || !c->midi || c->mute) return false;
  if (!transport && needTransport) needTransport();
  double at = quantise(now);
  if (!send(track, fS->slotClipsJson(track, scene, at, kSpan), at)) return false;
  LaunchState& s = fSt[track];
  s.queued = scene; s.stopQ = s.backQ = false; s.at = at; s.since = at; s.horizon = at + std::ceil(kSpan / c->len) * c->len; s.silent = false;
  if (at <= now + 1e-6 && !transport) { s.playing = scene; s.queued.clear(); }
  return true;
}

int Launcher::launchScene(const std::string& scene, double now) {
  int n = 0;
  if (!fS) return 0;
  for (const Track& t : fS->tracks) if (!t.bus && launch(t.id, scene, now)) ++n;
  return n;
}

bool Launcher::stop(const std::string& track, double now) {
  if (!fSt.count(track) && !(fS && fS->trackIndex(track) >= 0)) return false;
  double at = quantise(now);
  if (!send(track, kSilence, at)) return false;
  LaunchState& s = fSt[track];
  s.stopQ = true; s.queued.clear(); s.backQ = false; s.at = at;
  if (at <= now + 1e-6 && !transport) { s.playing.clear(); s.stopQ = false; s.silent = true; }
  return true;
}

void Launcher::stopAll(double now) {
  if (!fS) return;
  std::vector<std::string> ids;
  for (auto& [k, v] : fSt) if (!v.playing.empty() || !v.queued.empty()) ids.push_back(k);
  for (const std::string& id : ids) stop(id, now);
}

void Launcher::silenceOthers(double now) {
  if (!fS) return;
  for (const Track& t : fS->tracks) {
    if (t.bus || t.kind == "audio" || fSt.count(t.id)) continue;
    bool tr = transport;
    transport = false;  // at once
    stop(t.id, now);
    transport = tr;
  }
}

bool Launcher::back(const std::string& track, double now) {
  if (!fSt.count(track) || !fS) return false;
  double at = quantise(now);
  std::string node = fS->trackClipsJson(track);
  if (node.empty()) node = kSilence;
  if (!send(track, node, at)) return false;
  LaunchState& s = fSt[track];
  s.backQ = true; s.queued.clear(); s.stopQ = false; s.at = at;
  if (at <= now + 1e-6 && !transport) fSt.erase(track);
  return true;
}

void Launcher::backAll(double now) {
  std::vector<std::string> ids;
  for (auto& [k, v] : fSt) ids.push_back(k);
  for (const std::string& id : ids) back(id, now);
}

void Launcher::update(double beat) {
  std::vector<std::string> gone;
  for (auto& [id, s] : fSt) {
    const bool due = beat >= s.at - 1e-6;
    if (due && !s.queued.empty()) { s.playing = s.queued; s.queued.clear(); s.since = s.at; if (onChange) onChange(id, s.playing, s.at); }
    else if (due && s.stopQ) { s.playing.clear(); s.stopQ = false; s.silent = true; if (onChange) onChange(id, "", s.at); }
    else if (due && s.backQ) { if (onChange) onChange(id, "", s.at); gone.push_back(id); continue; }
    // a long loop is fed in pieces: the next one starts where the last ended
    // (not while a launch, stop or hand-back waits: the engine keeps one waiting list per track, so the piece would replace it)
    const bool waits = (!s.queued.empty() || s.stopQ || s.backQ) && s.at <= s.horizon;
    if (!s.playing.empty() && !waits && transport && beat > s.horizon - 32 && fS) {
      const Clip* c = fS->ses.slot(id, s.playing);
      if (!c) continue;
      double at = s.horizon;
      if (send(id, fS->slotClipsJson(id, s.playing, at, kSpan), at)) s.horizon = at + std::ceil(kSpan / c->len) * c->len;
    }
  }
  for (const std::string& id : gone) fSt.erase(id);
}

}  // namespace fn::song
