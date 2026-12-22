// Fortuan Native (task NUI stage 11): the clip launcher's playing logic (see launcher.h).
#include "song/launcher.h"

#include <algorithm>
#include <cmath>
#include <random>

namespace fn::song {
using fm::Value;

namespace {
constexpr double kEver = 1e9;
constexpr double kLead = 0.06;      // seconds: a launch this close to its point would reach the engine late, so it takes the next one
constexpr double kChunk = 256;      // loops are laid out up to the second next multiple of this many beats

double num(const Value& v, double d = 0) { return v.isNum() ? v.num() : d; }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, fm::key(k), std::move(v)); }

// the part of a clip between lo and hi, as a launcher copy
void addCut(std::vector<Value>& out, Value c, double lo, double hi, const TempoMap& tempo) {
  const double s = num(c.get("start")), e = s + num(c.get("len"), 4);
  if (e <= lo + 1e-6 || s >= hi - 1e-6) return;
  Value a, b;
  if (s < lo - 1e-6) {
    const Value id = c.get("id");
    cutClipBy(c, lo - s, a, b, tempo);
    c = with(with(b, "id", id), "cutF", Value::num(tempo.line(lo) - tempo.line(s)));
  }
  if (e > hi + 1e-6) { cutClipBy(c, hi - std::max(s, lo), a, b, tempo); c = a; }
  out.push_back(c);
}
}  // namespace

void Launcher::reset() {
  fSt.clear();
  fBefore.clear();
  fGateTrack.clear();
  fOnly = false;
  if (fS) { fS->playClips.clear(); fS->playOnly = false; }
}

double Launcher::quantise(double now) const { return next(now, fS ? fS->ses.q : 1).at; }

Launcher::Point Launcher::map(double at, double now) const {
  if (!looping(now) || at < fS->loopB - 1e-6) return {at, fPass};
  const double a = fS->loopA, L = fS->loopB - a, n = std::floor((at - a) / L + 1e-9);
  return {a + std::max(0.0, at - a - n * L), fPass + (int)n};
}

Launcher::Point Launcher::next(double now, double q) const {
  if (!transport) return {std::max(0.0, now), fPass};
  const double soon = now + kLead * (fS ? fS->bpm : 120) / 60;
  if (q == 0) return map(soon, now);
  if (q < 0) return map(std::ceil(soon - 1e-6), now);
  if (!fS || fS->sigs.flat()) return map(std::ceil(soon / (4 * q) - 1e-6) * 4 * q, now);
  const SigMap::Pos p = fS->sigs.pos(soon);  // a bar line of the song, counted in twos or fours from bar 1
  const int step = std::max(1, (int)std::lround(q)), bar = p.bar + (p.in > 1e-6 ? 1 : 0);
  return map(fS->sigs.barStart((bar + step - 1) / step * step), now);
}

// ---------------------------------------------------------------------------------------------------- what a track plays

std::vector<Value> Launcher::plan(const std::string& track, LaunchState& s, double now) const {
  const bool loop = looping(now);
  s.from = std::max(0.0, (std::floor(now / kChunk) - 1) * kChunk);
  if (loop) s.from = std::min(s.from, fS->loopA);
  s.to = (std::floor(std::max(now, loop ? fS->loopB : 0.0) / kChunk) + 2) * kChunk;
  std::vector<Value> out;
  int copies = 0;
  auto slot = [&](const std::string& scene, double since, double lo, double hi) {
    const SlotClip* k = fS->ses.slot(track, scene);
    const int t = fS->trackIndex(track);
    if (!k || k->mute || !fS->fits(t, *k)) return;
    const Value c = fS->slotValue(track, scene);
    const double L = std::max(1 / 64.0, k->len), a = std::max(s.from, lo), e = std::min(s.to, hi);
    for (double n = std::floor((a - since) / L + 1e-9); since + n * L < e - 1e-9; ++n)
      addCut(out, bakeLoopEnv(with(with(c, "start", Value::num(since + n * L)), "id", Value::str(k->id + "~" + std::to_string(copies++))), n * L), a, hi, fS->tempo);
  };
  auto song = [&](double lo, double hi) { for (const Value& c : fS->songClips(track)) addCut(out, c, lo, hi, fS->tempo); };
  auto heard = [&](double lo, double hi) { if (!s.playing.empty()) slot(s.playing, s.since, lo, hi); else if (!s.silent) song(lo, hi); };
  auto wanted = [&](double lo, double hi) { if (!s.queued.empty()) slot(s.queued, s.sinceQ, lo, hi); else if (s.backQ) song(lo, hi); };
  if (!s.waiting()) heard(-kEver, kEver);
  else if (s.pass <= fPass) { heard(-kEver, s.at); wanted(s.at, kEver); }
  else {  // after the loop's wrap: the launch point lies behind the playhead now, so the change can stand there already
    const double mid = s.at + std::max(0.0, now - s.at) / 2;
    heard(-kEver, s.at);
    wanted(s.at, mid);
    heard(mid, kEver);
  }
  return out;
}

bool Launcher::push(const std::string& track, double now, bool send) {
  auto it = fSt.find(track);
  if (!fS || it == fSt.end()) return false;
  std::vector<Value> clips = plan(track, it->second, now);
  std::string node = fS->playNodeJson(track, clips);
  fS->playClips[track] = std::move(clips);
  if (node.empty() || node == it->second.node) return !node.empty();
  it->second.node = node;
  if (onState) onState();
  return !send || sendNode(track, node, it->second.waiting() ? it->second.at : now);
}

void Launcher::refresh(bool send) {
  if (!fS) return;
  for (auto it = fSt.begin(); it != fSt.end();) {
    if (fS->trackIndex(it->first) < 0) { fS->playClips.erase(it->first); it = fSt.erase(it); }
    else ++it;
  }
  for (auto& [id, s] : fSt) push(id, fBeat, send);
}

void Launcher::resend() {
  if (!fS || !fE) return;
  for (auto& [id, s] : fSt) s.node.clear();
  refresh(true);
}

// ---------------------------------------------------------------------------------------------------- launching

void Launcher::setSlot(const std::string& track, const std::string& scene, Point p, double since, double now) {
  LaunchState& s = fSt[track];
  s.stopQ = s.backQ = false;
  if (!transport) {
    s.playing = scene; s.queued.clear(); s.silent = false; s.since = since; s.at = p.at;
    if (onChange) onChange(track, scene, p.at);
    follow(track, s, now);
  } else { s.queued = scene; s.at = p.at; s.pass = p.pass; s.sinceQ = since; }
}

void Launcher::setEnd(const std::string& track, bool back, Point p, double) {
  LaunchState& s = fSt[track];
  s.queued.clear();
  s.stopQ = !back; s.backQ = back; s.at = p.at; s.pass = p.pass;
}

bool Launcher::launch(const std::string& track, const std::string& scene, double now) {
  const SlotClip* c = fS ? fS->ses.slot(track, scene) : nullptr;
  if (!c || c->mute || !fS->fits(fS->trackIndex(track), *c)) return false;
  fBeat = now;
  const Point p = next(now, c->q == SlotClip::kGlobalQ ? fS->ses.q : c->q);
  double since = p.at;
  if (c->takeOver == "sync") since = 0;
  else if (c->takeOver != "start" && transport) {  // Continue: the place in the loop of the clip it replaces
    const LaunchState* r = nullptr;
    std::string rt = track;
    if (auto i = fSt.find(track); i != fSt.end() && !i->second.playing.empty() && i->second.playing != scene) r = &i->second;
    else if (fOnly && (i == fSt.end() || i->second.playing.empty()))
      for (auto& [id, o] : fSt) if (id != track && !o.playing.empty() && !o.stopQ && !o.backQ) { r = &o; rt = id; break; }
    const Clip* k = r ? fS->ses.slot(rt, r->playing) : nullptr;
    if (k) {
      const double L = std::max(1 / 64.0, k->len);
      double ph = std::fmod(p.at - r->since, L);
      if (ph < 0) ph += L;
      since = p.at - std::fmod(ph, std::max(1 / 64.0, c->len));
    }
  }
  const bool start = !transport;
  setSlot(track, scene, p, since, now);
  if (!push(track, now)) return false;
  if (start && needTransport) needTransport();
  return true;
}

bool Launcher::launchAt(const std::string& track, const std::string& scene, double now, double pos) {
  const SlotClip* c = fS ? fS->ses.slot(track, scene) : nullptr;
  if (!c || !transport || !fS->fits(fS->trackIndex(track), *c)) return false;
  fBeat = now;
  const Point p = next(now, 0);
  const double wait = p.at - now + (p.pass - fPass) * (fS->loopB - fS->loopA);
  setSlot(track, scene, p, p.at - std::fmod(std::max(0.0, pos + wait), std::max(1 / 64.0, c->len)), now);
  return push(track, now);
}

int Launcher::launchScene(const std::string& scene, double now) {
  if (!fS) return 0;
  bool keep = false;
  for (const SesScene& s : fS->ses.scenes) if (s.id == scene) keep = s.keep;
  const Point p = next(now, fS->ses.q);
  const bool start = !transport;
  fBeat = now;
  int n = 0;
  for (size_t t = 0; t < fS->tracks.size(); ++t) {
    const std::string id = fS->tracks[t].id;
    const SlotClip* c = fS->ses.slot(id, scene);
    if (c && !c->mute && fS->fits((int)t, *c)) { setSlot(id, scene, p, p.at, now); push(id, now); ++n; }
  }
  if (!n) return 0;
  if (!keep)
    for (const Track& t : fS->tracks)
      if (!fS->ses.slot(t.id, scene) && fSt.count(t.id)) stop(t.id, now);
  if (start && needTransport) needTransport();
  return n;
}

bool Launcher::press(const std::string& track, const std::string& scene, double now) {
  const std::string m = fS ? fS->ses.pressOf(track, scene) : "";
  const LaunchState* s = state(track);
  if (m == "tog" && s && (s->queued == scene || (s->playing == scene && !s->waiting()))) return stop(track, now);
  if (m == "hold") { fGateTrack = track; fGateScene = scene; }
  return launch(track, scene, now);
}

void Launcher::release(double now) {
  if (fGateTrack.empty()) return;
  const std::string t = fGateTrack;
  fGateTrack.clear();
  const LaunchState* s = state(t);
  if (s && (s->playing == fGateScene || s->queued == fGateScene)) stop(t, now);
}

bool Launcher::stop(const std::string& track, double now) {
  auto it = fSt.find(track);
  if (!fS || it == fSt.end()) return false;
  fBeat = now;
  setEnd(track, false, next(now, fS->ses.q), now);
  if (!transport) promote(track, it->second);
  return push(track, now);
}

void Launcher::stopAll(double now) {
  std::vector<std::string> ids;
  for (auto& [k, v] : fSt) if (!v.playing.empty() || !v.queued.empty()) ids.push_back(k);
  for (const std::string& id : ids) stop(id, now);
}

bool Launcher::back(const std::string& track, double now) {
  auto it = fSt.find(track);
  if (!fS || it == fSt.end()) return false;
  fBeat = now;
  // stopped, or nothing of the launcher was heard yet: the track is off the launcher at once
  if (!transport || (it->second.playing.empty() && !it->second.silent)) { off(track, now); return true; }
  setEnd(track, true, next(now, fS->ses.q), now);
  return push(track, now);
}

void Launcher::off(const std::string& track, double now) {
  fSt.erase(track);
  fS->playClips.erase(track);
  sendNode(track, fOnly ? fS->playNodeJson(track, {}) : fS->trackClipsJson(track), now);  // also for a jump back: every song clip
  if (onState) onState();
}

bool Launcher::sendNode(const std::string& track, const std::string& node, double at) {
  if (!fE || node.empty()) return false;
  ++sent;
  if (fE->launch(track, node, at)) return true;
  ++refused;
  return false;
}

void Launcher::backAll(double now) {
  std::vector<std::string> ids;
  for (auto& [k, v] : fSt) ids.push_back(k);
  for (const std::string& id : ids) back(id, now);
}

// ---------------------------------------------------------------------------------------------------- clip-only play

void Launcher::pushSilence(bool on) {
  if (!fS || !fE) return;
  for (const Track& t : fS->tracks) {
    if (t.bus || fSt.count(t.id) || (t.clips.empty())) continue;
    sendNode(t.id, on ? fS->playNodeJson(t.id, {}) : fS->trackClipsJson(t.id), fBeat);
  }
}

void Launcher::enterOnly() {
  if (fOnly || !fS) return;
  fOnly = fS->playOnly = true;
  for (auto& [k, v] : fSt) fBefore.push_back(k);
  pushSilence(true);
}

void Launcher::leaveOnly() {
  if (!fOnly || !fS) return;
  fOnly = fS->playOnly = false;
  for (auto it = fSt.begin(); it != fSt.end();) {
    if (std::find(fBefore.begin(), fBefore.end(), it->first) != fBefore.end()) { ++it; continue; }
    fS->playClips.erase(it->first);
    it = fSt.erase(it);
  }
  fBefore.clear();
  pushSilence(false);
  if (onState) onState();
}

// ---------------------------------------------------------------------------------------------------- while it plays

void Launcher::follow(const std::string& track, LaunchState& s, double now) {
  const SlotClip* c = fS->ses.slot(track, s.playing);
  if (!c || (c->then.empty() && c->orThen.empty())) return;
  auto rnd = [&] {
    if (random) return std::clamp(random(), 0.0, 1 - 1e-9);
    static std::mt19937 g{std::random_device{}()};
    return std::uniform_real_distribution<double>(0, 1)(g);
  };
  const std::string a = c->chance >= 100 || rnd() * 100 < c->chance ? c->then : c->orThen;
  if (a.empty()) return;
  // whole loops counted from where the loop is anchored, never before the switch
  const double L = std::max(1 / 64.0, c->len), at = s.since + std::ceil((s.at - s.since) / L - 1e-9) * L + c->loops * L;
  const Point p = map(at, now);
  if (a == "stop") { s.stopQ = true; s.at = p.at; s.pass = p.pass; return; }
  std::vector<std::string> full;
  size_t i = 0;
  for (int r : fS->ses.order()) if (const SesScene& x = fS->ses.scenes[r]; fS->ses.slot(track, x.id)) { if (x.id == s.playing) i = full.size(); full.push_back(x.id); }
  if (full.empty()) return;
  std::string to = s.playing;
  if (a == "next") to = full[(i + 1) % full.size()];
  else if (a == "prev") to = full[(i + full.size() - 1) % full.size()];
  else if (a == "rand") to = full[(size_t)(rnd() * full.size())];
  else if (a == "other" && full.size() > 1) { full.erase(full.begin() + (long)i); to = full[(size_t)(rnd() * full.size())]; }
  s.queued = to; s.at = p.at; s.pass = p.pass; s.sinceQ = p.at;
}

bool Launcher::promote(const std::string& track, LaunchState& s) {
  const bool was = !s.playing.empty();
  if (s.backQ) { if (was && onChange) onChange(track, "", s.at); return true; }
  if (s.stopQ) { s.playing.clear(); s.stopQ = false; s.silent = true; if (was && onChange) onChange(track, "", s.at); return false; }
  s.playing = s.queued; s.queued.clear(); s.since = s.sinceQ; s.silent = false;
  if (onChange) onChange(track, s.playing, s.at);
  return false;
}

void Launcher::update(double beat) {
  if (!fS || fSt.empty()) { fBeat = beat; return; }
  if (transport && beat < fBeat - 0.02) ++fPass;  // the song loop wrapped
  fBeat = beat;
  std::vector<std::string> gone, again;
  bool ended = false;
  for (auto& [id, s] : fSt) {
    const bool due = s.waiting() && (fPass > s.pass || (fPass == s.pass && beat >= s.at - 1e-6));
    if (due) {
      const bool slot = !s.queued.empty();
      if (promote(id, s)) { gone.push_back(id); continue; }
      if (slot) follow(id, s, beat); else ended = true;
      again.push_back(id);
    } else if (transport && (beat > s.to - 32 || beat < s.from - 1e-6)) again.push_back(id);
  }
  for (const std::string& id : again) push(id, beat);
  for (const std::string& id : gone) off(id, beat);
  if (ended && fOnly && transport && !anyPlaying() && allStopped) allStopped();
}

void Launcher::stopped(double beat) {
  if (!fS) return;
  transport = false;
  fBeat = beat;
  fGateTrack.clear();
  std::vector<std::string> gone;
  for (auto& [id, s] : fSt) {
    if (!s.playing.empty() && onChange) onChange(id, "", beat);
    if (s.backQ) { gone.push_back(id); continue; }
    s.playing.clear(); s.queued.clear(); s.stopQ = false; s.silent = true;
  }
  for (const std::string& id : gone) off(id, beat);
  for (auto& [id, s] : fSt) push(id, beat);
  leaveOnly();
}

void Launcher::jumped(double beat) {
  fBeat = beat;
  if (!fS) return;
  for (auto& [id, s] : fSt) {
    if (s.waiting()) {
      const Point p = next(beat, fS->ses.q);
      s.sinceQ += p.at - s.at;
      s.at = p.at; s.pass = p.pass;
    }
    push(id, beat);
  }
}

}  // namespace fn::song
