#include "song/live_play.h"

#include <algorithm>
#include <cmath>

#include "../../engine/core/rand_range.h"

namespace fn::song {

void LivePlay::bind(Song* s, Engine* e) {
  if (fOn && fE) fE->setParts({});
  fS = s;
  fE = e;
  fOn = fRest = fStopNext = false;
  fMade = fHeard = fNext = {};
  fWait.clear();
  fGiven.clear();
  fHold.clear();
  fSent = {};
  fNow = {};
  fSongNo = fSongGiven = 0;
  fSongWait = fDue = fThrough = fMore = false;
  if (fS) fS->playSides = false;
}

// ------------------------------------------------------------------------------------------------ places

LivePlay::Place LivePlay::placeAt(double beat) const {
  Place p;
  if (const int i = fS->sectionAt(beat); i >= 0) {
    const Section& s = fS->sections[(size_t)i];
    return {s.id, s.start, s.start + s.len, 0};
  }
  p.b = fS->sigs.barEnd(std::max(fS->endBeat, beat + 1e-3));  // between two parts: from the end of the last to the start of the next
  for (const Section& s : fS->sections) {
    if (s.start > beat) p.b = std::min(p.b, s.start);
    if (s.start + s.len <= beat + 1e-9) p.a = std::max(p.a, s.start + s.len);
  }
  return p;
}

bool LivePlay::find(Place& p) const {
  if (p.part.empty()) return p.b > p.a;
  const int i = fS->partById(p.part);
  if (i < 0) return false;
  p.a = fS->sections[(size_t)i].start;
  p.b = p.a + fS->sections[(size_t)i].len;
  return true;
}

std::string LivePlay::after(const std::string& part) const {  // the row goes round
  const std::vector<int> o = fS->partOrder();
  for (size_t k = 0; k < o.size(); ++k) if (fS->sections[(size_t)o[k]].id == part) return fS->sections[(size_t)o[(k + 1) % o.size()]].id;
  return "";
}

std::vector<double> LivePlay::points(const Place& p) const {
  std::vector<double> r;
  const std::string w = when();
  if (w != "bar" && w != "beat") return r;
  // from a little before the playhead (it may be in the round before) to the part's end; its end itself always counts
  for (double b = fS->sigs.barAt(p.a + 1e-6); b < p.b - 1e-6 && r.size() < 4000;) {
    if (b > p.a + 1e-6) r.push_back(b);
    const SigMap::Pos q = fS->sigs.pos(b + 1e-6);
    b = w == "bar" ? q.start + q.len : std::min(q.start + q.len, b + (q.sig ? 4.0 / q.sig->d : 1.0));
  }
  if (constexpr size_t kMost = 1000; r.size() > kMost) {  // the engine takes 1,024: the ones ahead
    const auto from = std::lower_bound(r.begin(), r.end(), fBeat - 4);
    r = std::vector<double>(from, std::min(r.end(), from + (long)kMost));
  }
  return r;
}

void LivePlay::members(const std::string& track, std::vector<std::string>& out) const {
  if (std::count(out.begin(), out.end(), track)) return;
  out.push_back(track);
  for (const Track& t : fS->tracks) if (t.grp == track) members(t.id, out);
}

// ------------------------------------------------------------------------------------------------ the set list

LivePlay::Place LivePlay::firstOf(const Song& s, const std::string& part) {
  int i = s.partById(part);
  if (i < 0)
    if (const std::vector<int> o = s.partOrder(); !o.empty()) i = o[0];
  if (i >= 0) return {s.sections[(size_t)i].id, s.sections[(size_t)i].start, s.sections[(size_t)i].start + s.sections[(size_t)i].len, 0};
  return {"", 0, s.sigs.barEnd(std::max(s.endBeat, 1e-3)), 0};  // a song without parts is one part
}

LiveSet LivePlay::startOf(Song& s, const std::string& part, uint32_t number) {
  const Place p = firstOf(s, part);
  LiveSet r;
  r.on = true;
  r.id = number;
  r.a = p.a;
  r.b = p.b;
  return r;
}

bool LivePlay::lastPart(const Place& p) const {
  if (const int i = fS->partById(p.part); i >= 0 && fS->sections[(size_t)i].side) return false;
  for (const Section& s : fS->sections) if (!s.side && s.start >= p.b - 1e-6) return false;
  return true;
}

void LivePlay::songNext(uint32_t number) {
  if (number == fSongNo) return;
  fSongNo = number;
  if (!number) fSongWait = false;
  if (fOn && fS) { plan(); send(); }
}

void LivePlay::setThrough(bool through, bool more) {
  if (through == fThrough && more == fMore) return;
  fThrough = through;
  fMore = more;
  if (fOn && fS) { plan(); send(); changed(); }
}

bool LivePlay::launchSong(uint32_t number) {
  if (!fOn || !fS || !transport || !number) return false;
  fSongNo = number;
  fSongWait = true;
  fWait.clear();
  plan();
  send();
  changed();
  return true;
}

void LivePlay::adopt(Song* s, const std::string& part, uint32_t number) {
  const Place p = firstOf(*s, part);
  if (fS) fS->playSides = false;
  fS = s;
  fS->playSides = true;
  fMade = p;
  fMade.no = number;
  fHeard = fMade;
  fGiven = {fMade};
  fNext = {};
  fWait.clear();
  fHold.clear();
  fNo = number;
  fSongs = 0;
  fSongNo = fSongGiven = 0;
  fOn = true;
  fRest = fStopNext = fSongWait = fDue = fThrough = fMore = false;
  fSeen = false;
  fNow = {true, false, number, number, 1, p.a, 0};
  fBeat = p.a;
  fSent = startOf(*s, part, number);
}

// ------------------------------------------------------------------------------------------------ what comes next

void LivePlay::plan() {
  Place next;
  bool stopNext = false;
  if (!fWait.empty()) {
    next.part = fWait;
    if (!find(next)) { fWait.clear(); next = {}; }
  }
  const auto song = [&] { next = {"", 0, 0, fSongNo}; stopNext = true; };
  if (next.part.empty() && fSongWait && fSongNo) song();
  if (next.part.empty() && !stopNext && fThrough && lastPart(fMade)) {
    if (fSongNo) song();
    else if (!fMore) stopNext = true;
  } else if (next.part.empty() && !stopNext)
    if (const int i = fS->partById(fMade.part); i >= 0 && (fThrough || fS->sections[(size_t)i].times > 0)) {
      if (fS->sections[(size_t)i].times > 0 && fS->sections[(size_t)i].thenStop) stopNext = true;
      else { next.part = after(fMade.part); if (next.part == fMade.part || !find(next)) next = {}; }  // the only part goes round
    }
  if (next.part.empty() && !stopNext) { fNext = {}; fStopNext = false; return; }
  if (next.no) fSongGiven = next.no;
  else if (fNext.no && fNext.no != fSongGiven && fNext.part == next.part && fStopNext == stopNext) next.no = fNext.no;  // the same one still waits
  else { next.no = ++fNo; fGiven.push_back(next); }
  fNext = next;
  fStopNext = stopNext;
}

void LivePlay::send(bool again) {
  if (!fE || !fS) return;
  LiveSet s;
  s.on = true;
  s.id = fMade.no;
  s.a = fMade.a;
  s.b = fMade.b;
  if (fNext.no) {
    s.next.id = fNext.no;
    s.next.a = fNext.a;
    s.next.b = fNext.b;
    s.next.stop = fStopNext;
    if (fWait.empty() && !fSongWait) { const int i = fS->partById(fMade.part); s.next.pass = i >= 0 ? std::max(1, fS->sections[(size_t)i].times) : 1; }
    else if (when() == "now") s.next.now = true;
    else s.next.at = points(fMade);
    if (const int i = fS->partById(fNext.part); i >= 0) s.next.glide = fS->sections[(size_t)i].glide;
  }
  for (const auto& [t, p] : fHold) s.hold.push_back({t, p.a, p.b});
  if (!again && s == fSent) return;
  fSent = s;
  fE->setParts(s);
}

void LivePlay::restart(const Place& p) {
  fMade = p;
  fMade.no = ++fNo;
  fHeard = fMade;
  fGiven = {fMade};
  fNext = {};
  fWait.clear();
  fRest = fStopNext = fSongWait = fDue = false;
  fNow = {true, false, fMade.no, fMade.no, 1, p.a, fNow.tick};
  fSeen = false;
  plan();
  send(true);
}

void LivePlay::seen(uint32_t no, Place& into) {
  if (no <= into.no) return;
  for (const Place& p : fGiven) if (p.no == no) { into = p; find(into); return; }
}

// ------------------------------------------------------------------------------------------------ what you do

void LivePlay::setOn(bool on, double beat) {
  if (!fS || on == fOn) return;
  fBeat = beat;
  if (on) {
    fOn = true;
    fS->nameParts();
    const bool more = fS->sideFrom < Song::kNoSide;
    fS->playSides = true;
    if (more && reload) reload();
    restart(placeAt(std::max(0.0, beat)));
    fNow.beat = beat;
  } else {
    const bool side = beat >= fS->sideFrom - 1e-6;
    fOn = false;
    fS->playSides = false;
    fMade = fHeard = fNext = {};
    fWait.clear();
    fHold.clear();
    fSongWait = fDue = false;
    fNow = {};
    LiveSet s;
    if (side) s.to = 0;
    fSent = s;
    fE->setParts(s);
    if (side && !transport && locate) locate(0);
    if (fS->sideFrom < Song::kNoSide && reload) reload();
  }
  changed();
}

bool LivePlay::launch(const std::string& id, double beat) {
  if (!fS) return false;
  if (!fOn) fS->nameParts();
  Place p;
  p.part = id;
  if (id.empty() || !find(p)) return false;
  if (!fOn) {
    setOn(true, transport ? beat : p.a);
    if (transport && fHeard.part == id) return true;  // it plays already: it goes round from now on
  }
  if (!transport) {
    restart(p);
    if (start) start(p.a);
    changed();
    return true;
  }
  fWait = id == fWait || id == fMade.part ? "" : id;
  fSongWait = false;
  plan();
  send();
  changed();
  return true;
}

bool LivePlay::step(int dir, double beat) {
  if (!fS || fS->sections.empty()) return false;
  if (!fOn) fS->nameParts();
  const std::vector<int> o = fS->partOrder();
  const std::string from = !fWait.empty() ? fWait : fOn ? fMade.part : placeAt(beat).part;
  int at = -1;
  const double b = fOn ? fMade.a : beat;
  for (size_t k = 0; k < o.size(); ++k) if (fS->sections[(size_t)o[k]].id == from) at = (int)k;
  const int n = (int)o.size();
  if (at < 0) {  // between two parts: the closest one on that side
    int before = -1;
    for (int k = 0; k < n; ++k) if (fS->sections[(size_t)o[(size_t)k]].start <= b) before = k;
    at = dir > 0 ? before : before + 1;
  }
  return launch(fS->sections[(size_t)o[(size_t)(((at + dir) % n + n) % n)]].id, beat);
}

void LivePlay::cancel() {
  if (!fOn || (fWait.empty() && !fSongWait)) return;
  fWait.clear();
  fSongWait = false;
  plan();
  send();
  changed();
}

void LivePlay::setWhen(const std::string& w) {
  if (!fS || w == when()) return;
  fS->setLiveWhen(w);
  if (fOn) send();
  changed();
}

bool LivePlay::hold(const std::string& track, bool on) {
  if (!fOn || !fS || fS->trackIndex(track) < 0) return false;
  std::vector<std::string> all;
  members(track, all);
  for (const std::string& t : all) {
    if (!on) fHold.erase(t);
    else if (!fHold.count(t)) fHold[t] = fHeard;
  }
  send();
  changed();
  return true;
}

std::vector<LivePlay::HeldPart> LivePlay::holds() const {
  std::vector<HeldPart> r;
  for (const auto& [t, p] : fHold) r.push_back({t, p.part, p.a, p.b});
  return r;
}

void LivePlay::releaseAll() {
  if (fHold.empty()) return;
  fHold.clear();
  send();
  changed();
}

uint32_t LivePlay::roundOf(const std::string& track) const {
  if (!fOn || !transport || !fSeen || fNow.rest) return 0;
  uint32_t no = fNow.id;
  int round = std::max(1, fNow.pass);
  heldRound(track, no, round);
  return al::partPass(no, (uint32_t)round);
}

double LivePlay::left() const {
  if (!fOn || !fNext.no) return -1;
  double at = fHeard.b;
  if (!fSent.next.at.empty())
    if (const auto it = std::lower_bound(fSent.next.at.begin(), fSent.next.at.end(), fNow.beat - 1e-6); it != fSent.next.at.end()) at = std::min(at, *it);
  return std::max(0.0, at - fNow.beat) + std::max(0, fSent.next.pass - std::max(1, fNow.pass)) * (fHeard.b - fHeard.a);
}

// ------------------------------------------------------------------------------------------------ the transport

double LivePlay::playFrom(double beat) {
  if (!fOn || !fS) return beat;
  Place p = placeAt(beat);
  if (find(fHeard) && beat >= fHeard.a - 1e-6 && beat < fHeard.b - 1e-6) p = fHeard;  // (a short part may lie inside a long one)
  else if (p.part.empty() && !fHeard.part.empty() && find(fHeard)) { p = fHeard; beat = p.a; }  // beside every part: the one that is on, from its start
  restart(p);
  fNow.beat = fBeat = beat;
  changed();
  return beat;
}

void LivePlay::update() {
  if (!fOn || !fE || !fS) return;
  const LiveNow n = fE->liveNow();
  if (n.on && n.rest && fSongGiven && n.id == fSongGiven) {  // the next song's turn: whoever holds the set goes on from here
    if (!fDue) { fDue = true; if (songDue) songDue(); else if (stop) stop(); }
    return;
  }
  if (!n.on || n.id < fGiven.front().no) return;  // the engine has not come to the last set yet
  if (n.made > fMade.no) {
    const bool stops = n.made == fNext.no && fStopNext;
    seen(n.made, fMade);
    if (!stops) {
      if (fMade.part == fWait) fWait.clear();
      fNext = {};
      plan();
      send();
    }
  }
  const bool other = n.id > fHeard.no, round = other || n.pass != fNow.pass;
  if (other && !n.rest) {
    seen(n.id, fHeard);
    fGiven.erase(fGiven.begin(), std::find_if(fGiven.begin(), fGiven.end(), [&](const Place& p) { return p.no >= n.id; }));  // the ones before are over
    if (fGiven.empty()) fGiven = {fHeard};
  }
  fNow = n;
  fSeen = true;
  fBeat = n.beat;
  if (n.rest) {
    if (!fRest) { fRest = true; if (stop) stop(); }
    return;
  }
  if (round && onRound) onRound(fHeard.part, n.pass, n.tick);
  if (other) changed();
}

void LivePlay::stopped() {
  if (!fOn) return;
  Place p = fHeard;
  if (!find(p)) p = placeAt(fBeat);
  restart(p);
  changed();
}

void LivePlay::refresh(bool again) {
  if (!fOn || !fS) return;
  const auto still = [&](Place& p) {
    if (find(p)) return;
    const uint32_t no = p.no;  // its part is gone: the stretch it stood on goes round
    p.part.clear();
    p.no = no;
  };
  still(fMade);
  still(fHeard);
  for (auto it = fHold.begin(); it != fHold.end();) {
    if (fS->trackIndex(it->first) < 0) { it = fHold.erase(it); continue; }
    still(it->second);
    ++it;
  }
  plan();
  send(again);
}

}  // namespace fn::song
