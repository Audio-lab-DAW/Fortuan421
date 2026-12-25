#include "song/live_log.h"

#include <algorithm>
#include <cmath>

namespace fn::song {
namespace {
constexpr double kTold = 0.06;    // beats: the clock's answers may differ by so much from frame to frame
constexpr size_t kMost = 200000;  // hand movements kept
double wrap(double x, double a, double b) {
  const double n = b - a;
  if (!(n > 1e-9)) return a;
  x = std::fmod(x - a, n);
  return a + (x < 0 ? x + n : x);
}
// The engine's answers are a hair off (whole samples, rounded numbers). A part that takes over on the grid of the one before begins
// exactly there: every later place is counted from it
double onGrid(const LiveLog::Stretch& l, double tick, const TempoMap& m) {
  const double w = wrap(l.lf + tick - l.t, l.la, l.lb), b = m.unline(w), g = std::round(b * 96) / 96;
  return std::fabs(g - b) < 4e-3 ? tick + m.line(g) - w : tick;
}
}  // namespace

double LiveLog::placeAt(double tick, double* start, int* at) const {
  if (main.empty()) return 0;
  size_t i = main.size() - 1;
  while (i > 0 && main[i].t > tick + 1e-9) --i;
  const Stretch& s = main[i];
  const double w = wrap(s.lf + tick - s.t, s.la, s.lb);
  if (start) *start = tick - (w - s.la);
  if (at) *at = (int)i;
  return s.b > s.a ? s.a + (s.b - s.a) * (w - s.la) / std::max(1e-9, s.lb - s.la) : s.a;
}

int LiveLog::roundAt(const Stretch& s, double tick) const { return 1 + std::max(0, (int)std::floor((tick - s.t + s.lf - s.la) / std::max(1e-6, s.lb - s.la) + 1e-3)); }
int LiveLog::roundAt(const Held& h, double tick) const { return std::max(1, h.round + (int)std::floor((tick - h.base) / std::max(1e-6, h.lb - h.la) + 1e-3)); }

double LiveLog::tickOf(double beat, double by) const {
  for (size_t i = main.size(); i-- > 0;) {
    const Stretch& s = main[i];
    if (s.t > by + 1e-9) continue;
    const double n = s.lb - s.la;
    if (n < 1e-9 || beat < s.a - 1e-6 || beat >= s.b + 1e-6) continue;
    const double to = i + 1 < main.size() ? std::min(by, main[i + 1].t) : by;
    const double w = s.la + (beat - s.a) * n / (s.b - s.a);
    double t = s.t + (w - s.lf);
    if (t < s.t - 1e-6) t += n;
    if (t > to + 1e-6) continue;
    return t + std::floor((to - t) / n + 1e-9) * n;
  }
  return -1;
}

void LiveLogger::clear() {
  log = {};
  fNew = true;
  fStart = fJump = -1;
  fHands.clear();
}

void LiveLogger::started(double beat) {
  fNew = true;
  fStart = beat;
  fJump = -1;
}

void LiveLogger::jumped(double beat) {
  if (!fNew) fJump = beat;
}

void LiveLogger::follow(const Song& s, const LivePlay& p, bool busy) {
  if (!p.on()) { fNew = true; fStart = -1; return; }  // switched on again: a new log
  if (!p.fresh()) return;
  const LiveNow& n = p.now();
  if (n.rest) return;
  const double a = p.partStart(), b = p.partEnd();
  if (!(b > a)) return;
  // counting in, or the first sound is still on its way to your ears: the place stands
  if (const double f = fNew ? fStart : fJump; f >= 0 && n.beat <= f + 1e-3 && n.beat > f - 1) return;
  LiveLog::Stretch x;
  x.part = p.part();
  x.no = n.id;
  x.a = a;
  x.b = b;
  x.la = s.tempo.line(a);
  x.lb = s.tempo.line(b);
  const double here = s.tempo.line(std::clamp(n.beat, a, b)), in = here - x.la;
  if (fNew) {
    const double was = fStart;
    clear();
    fNew = false;
    const double f = was >= a - 1e-6 && was < b && n.beat >= was - 1e-6 && n.beat - was < 1 ? was : n.beat;  // the first look comes a moment late
    x.from = f;
    x.lf = s.tempo.line(f);
    x.t = n.tick - (here - x.lf);
    log.main.push_back(x);
    log.states.push_back({x.t, s.value(), ""});
    log.end = n.tick;
  } else {
    LiveLog::Stretch& l = log.main.back();
    const double len = l.lb - l.la, w = wrap(l.lf + n.tick - l.t, l.la, l.lb);
    double off = std::fabs(w - here);
    off = std::min(off, std::fabs(len - off));
    const bool same = l.no == n.id && std::fabs(l.a - a) < 1e-6 && std::fabs(l.b - b) < 1e-6 && std::fabs(l.lb - x.lb) < 1e-6;
    if (!same || off > kTold) {
      const double seam = n.tick - in - std::max(0, n.pass - 1) * (x.lb - x.la);  // it came in by itself: from its beginning
      const bool jumped = fJump >= 0 || seam < log.end - kTold;
      x.from = jumped ? fJump >= a - 1e-6 && fJump < b && n.beat - fJump < 1 && n.beat >= fJump ? fJump : std::clamp(n.beat, a, b) : a;
      x.lf = jumped ? s.tempo.line(x.from) : x.la;
      x.t = std::max(l.t, jumped ? n.tick - (here - x.lf) : onGrid(l, seam, s.tempo));
      if (x.t - l.t < 1e-6) l = x; else log.main.push_back(x);
    }
  }
  fJump = -1;
  log.end = std::max(log.end, n.tick);
  // the held tracks
  const std::vector<LivePlay::HeldPart> H = p.holds();
  for (LiveLog::Held& h : log.held)
    if (h.t1 < 0 && std::none_of(H.begin(), H.end(), [&](const auto& q) { return q.track == h.track && std::fabs(q.a - h.a) < 1e-6 && std::fabs(q.b - h.b) < 1e-6; })) h.t1 = n.tick;
  for (const auto& q : H) {
    if (std::any_of(log.held.begin(), log.held.end(), [&](const auto& h) { return h.t1 < 0 && h.track == q.track; })) continue;
    LiveLog::Held h;
    h.track = q.track;
    h.part = q.part;
    h.t0 = n.tick;
    h.a = q.a;
    h.b = q.b;
    h.la = s.tempo.line(q.a);
    h.lb = s.tempo.line(q.b);
    double at = 0;
    int m = 0;
    log.placeAt(n.tick, &h.base, &m);  // it goes on where it was: in step with the part it was held in
    h.no = log.main[(size_t)m].no;
    h.round = log.roundAt(log.main[(size_t)m], h.base);
    if (p.heldBeat(q.track, at)) {
      const double told = n.tick - (s.tempo.line(at) - h.la), len = std::max(1e-6, h.lb - h.la), off = std::remainder(told - h.base, len);
      if (std::fabs(off) > 4e-3) h.base = told;
      if (int r = 1; p.heldRound(q.track, h.no, r)) h.round = std::max(1, r - (int)std::floor((n.tick - h.base) / len + 1e-3));
    }
    log.held.push_back(std::move(h));
  }
  // the song as it is now
  if (!busy && !log.states.empty() && !s.value().sameNode(log.states.back().root)) log.states.push_back({n.tick, s.value(), ""});
  fLast = n.tick;
}

void LiveLogger::turned(const std::string& pid, double v, int phase) {
  if (fNew || log.empty() || log.turns.size() >= kMost) return;
  auto h = fHands.find(pid);
  if (phase == 4) {
    if (h == fHands.end()) return;
    log.turns.push_back({pid, fLast, h->second.second, h->second.first, true});
  } else {
    if (phase == 0 || phase == 3 || h == fHands.end()) h = fHands.insert_or_assign(pid, std::pair<int, double>(++fRun, v)).first;
    h->second.second = v;
    log.turns.push_back({pid, fLast, v, h->second.first});
  }
  if (phase >= 2) fHands.erase(h);
}

void LiveLogger::layer(const fm::Value& root, const std::string& track, double from) {
  if (log.empty()) return;
  log.states.push_back({std::max(from, log.begin()), root, track});
}

}  // namespace fn::song
