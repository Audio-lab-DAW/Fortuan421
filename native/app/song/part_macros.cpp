// Fortuan Native: the macros, the XY pad and the Fill of Live's parts (part_macros.h).
#include "song/part_macros.h"

#include <algorithm>
#include <cmath>
#include <set>

#include "../../engine/core/rand_range.h"
#include "edits.h"
#include "json.h"
#include "song/arrange_time.h"
#include "scene.h"
#include "song/auto_random.h"
#include "song/knobs.h"
#include "song/section_mix.h"
#include "song/shape.h"
#include "song/song.h"

namespace fn::song {
using fm::Value;

namespace {
fm::KeyId K(const char* k) { return fm::key(k); }
double num(const Value& v, double d) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
double unit(const Value& v, double d) { return std::clamp(num(v, d), 0.0, 1.0); }
double r4(double v) { return std::round(std::clamp(v, 0.0, 1.0) * 1e4) / 1e4; }
std::string text(const Value& v) { return v.isStr() ? std::string(v.str()) : ""; }
}  // namespace

double MacroTo::back(double x) const { return fixed() ? 0 : std::clamp((x - a) / (b - a), 0.0, 1.0); }

std::vector<PartMacro> readPartMacros(const Value& s) {
  std::vector<PartMacro> r((size_t)kPartHands);
  const Value M = s.get("macros"), P = s.get("xy");
  for (int i = 0; i < kPartHands; ++i) {
    const Value m = i < kPartMacros ? M.at((size_t)i) : P.at((size_t)(i - kPartMacros));
    PartMacro& o = r[(size_t)i];
    o.name = text(m.get("n"));
    o.v = unit(m.get("v"), i < kPartMacros ? 0 : 0.5);
    o.r = i < kPartMacros ? unit(m.get("r"), 0) : 0;
    const Value T = m.get("to");
    for (size_t k = 0; k < T.size(); ++k) {
      const std::string id = text(T.at(k).get("id"));
      if (!id.empty() && !o.find(id)) o.to.push_back({id, unit(T.at(k).get("a"), 0), unit(T.at(k).get("b"), 1)});
    }
  }
  return r;
}

Value partMacroValue(const PartMacro& m) {
  std::vector<Value> to;
  for (const MacroTo& t : m.to) {
    fm::ObjBuilder o;
    o.set(K("id"), Value::str(t.id));
    o.set(K("a"), Value::num(r4(t.a)));
    o.set(K("b"), Value::num(r4(t.b)));
    to.push_back(o.build());
  }
  fm::ObjBuilder o;
  if (!m.name.empty()) o.set(K("n"), Value::str(m.name));
  o.set(K("v"), Value::num(r4(m.v)));
  if (r4(m.r) > 0) o.set(K("r"), Value::num(r4(m.r)));
  o.set(K("to"), fm::makeArr(std::move(to)));
  return o.build();
}

uint32_t chanceSalt(const std::string& part, int which) {
  uint32_t h = 2166136261u;
  for (unsigned char c : part) h = (h ^ c) * 16777619u;
  return (h ^ (uint32_t)(which + 1)) * 16777619u;
}
double macroAt(const PartMacro& m, const std::string& part, int which, uint32_t pass) {
  return pass && m.r > 0 ? m.low() + (m.high() - m.low()) * al::randPick(pass, 0, chanceSalt(part, which)) : m.v;
}

void linkMacro(PartMacro& m, const std::string& id, double now) {
  if (m.find(id)) return;
  now = std::clamp(now, 0.0, 1.0);
  MacroTo t{id, 0, 1};
  if (m.to.empty()) m.v = now;
  else if (now <= m.v) t.b = m.v > 1e-6 ? std::min(1.0, now / m.v) : 1;
  else { t.b = 1; t.a = std::max(0.0, (now - m.v) / (1 - m.v)); }
  m.to.push_back(t);
}

// ------------------------------------------------------------------------------------------------ in the song

std::vector<PartMacro> Song::partMacros(int i) const {
  return readPartMacros(i >= 0 && i < (int)sections.size() ? value().get("sections").at((size_t)i) : Value());
}

bool Song::setPartMacro(int i, int m, const PartMacro& x, const char* label, bool live) {
  if (i < 0 || i >= (int)sections.size() || m < 0 || m >= kPartHands) return false;
  const bool pad = m >= kPartMacros;
  const char* key = pad ? "xy" : "macros";
  const size_t n = pad ? 2 : kPartMacros, at = (size_t)(pad ? m - kPartMacros : m);
  const Value was = partValue(i, key);
  std::vector<Value> L;
  bool any = false;
  for (size_t k = 0; k < n; ++k) {
    L.push_back(k == at ? partMacroValue(x) : was.at(k).isObj() ? was.at(k) : partMacroValue(PartMacro{"", pad ? 0.5 : 0, {}}));
    any = any || L.back().get("to").size() > 0 || !text(L.back().get("n")).empty();
  }
  return setPartValue(i, key, any ? fm::makeArr(std::move(L)) : Value(), label, live);
}

std::vector<FillTo> Song::liveFill() const {
  std::vector<FillTo> r;
  const Value F = value().get("liveFill");
  for (size_t i = 0; i < F.size(); ++i) if (const std::string id = text(F.at(i).get("id")); !id.empty()) r.push_back({id, unit(F.at(i).get("v"), 1)});
  return r;
}
bool Song::setLiveFill(const std::vector<FillTo>& f, const char* label, bool live) {
  std::vector<Value> L;
  for (const FillTo& t : f) {
    fm::ObjBuilder o;
    o.set(K("id"), Value::str(t.id));
    o.set(K("v"), Value::num(r4(t.v)));
    L.push_back(o.build());
  }
  fm::Tx t = tx(label, live);
  if (L.empty()) t.erase({}, K("liveFill"));
  else t.set({fm::Seg::key(K("liveFill"))}, fm::makeArr(std::move(L)));
  return done(t, live);
}

const PartMix& Song::partMix(int i) const {
  static const PartMix none;
  if (i < 0 || i >= (int)sections.size()) return none;
  const Value S = value().get("sections");
  if (!fPartMixOf.sameNode(S)) {  // worked out once for a state of the parts: every dial on the screen asks for it
    fPartMixOf = S;
    fPartMix.assign(S.size(), {});
    for (size_t k = 0; k < S.size(); ++k) {
      const Value s = S.at(k), N = s.get("snap");
      PartMix& P = fPartMix[k];
      if (const fm::ObjRep* o = N.obj())
        for (uint32_t q = 0; q < o->size(); ++q) {
          const std::string id = fm::keyText(o->keyAt(q));
          if (!o->valAt(q).isNum()) continue;
          if (isPartMute(id)) P.mutes[pidTrack(id)] = o->valAt(q).num() > 0.5;
          else P.brings[id] = P.snap[id] = unit(o->valAt(q), 0);
        }
      if (s.get("macros").isNull() && s.get("xy").isNull()) continue;
      const std::vector<PartMacro> M = readPartMacros(s);
      for (int m = 0; m < kPartHands; ++m)
        for (const MacroTo& t : M[(size_t)m].to) {
          const PartMacro& x = M[(size_t)m];
          P.brings[t.id] = t.at(x.v);
          P.macro[t.id] = m;
          if (x.r > 0) P.picks[t.id] = {t.at(x.low()), t.at(x.high()), chanceSalt(text(s.get("id")), m)}; else P.picks.erase(t.id);
        }
    }
  }
  return (size_t)i < fPartMix.size() ? fPartMix[(size_t)i] : none;
}

bool Song::partValueAt(int i, const std::string& id, double beat, uint32_t pass, double& v) const {
  if (partLaneAt(i, id, beat, v)) return true;
  const PartMix& P = partMix(i);
  if (const auto k = P.picks.find(id); pass && k != P.picks.end()) { v = k->second.lo + (k->second.hi - k->second.lo) * al::randPick(pass, 0, k->second.n); return true; }
  const auto k = P.brings.find(id);
  if (k == P.brings.end()) return false;
  v = k->second;
  return true;
}

// every knob a part or the Fill moves
std::vector<std::string> Song::livePids() const {
  std::set<std::string> r;
  for (int i = 0; i < (int)sections.size(); ++i) for (const auto& [id, v] : partMix(i).brings) r.insert(id);
  for (const auto& [id, p] : pauto) if (isLiveLane(id) && !p.empty() && !laneOff(id)) r.insert(laneKnob(id));
  for (const FillTo& f : liveFill()) r.insert(f.id);
  if (partsMute())
    for (int t = 0; t < (int)tracks.size(); ++t) {  // a Mute that is not the same everywhere: the level goes along
      const bool own = heardInPart(-1, t);
      for (int i = 0; i < (int)sections.size(); ++i) if (!partMix(i).mutes.empty() && heardInPart(i, t) != own) { r.insert("t:" + tracks[(size_t)t].id + ":vol"); break; }
    }
  return {r.begin(), r.end()};
}

// ------------------------------------------------------------------------------------------------ the snapshot of a part

bool Song::partsMute() const {
  for (int i = 0; i < (int)sections.size(); ++i) if (!partMix(i).mutes.empty()) return true;
  return false;
}

// Is a track heard in a part (-1: in the song), with the part's own Mutes, else those of its section's mix, else the song's
bool Song::heardInPart(int i, int track) const {
  const Value T = value().get("tracks");
  std::vector<char> m(tracks.size()), s(tracks.size());
  const MixPlan& P = mixPlan();
  const int mix = P && i >= 0 ? P.mixAt(sections[(size_t)i].start + 1e-6) : 0;
  bool solo = false;
  for (size_t t = 0; t < tracks.size(); ++t) {
    m[t] = P ? P.mute[(size_t)mix][t] : fm::scene::truthy(T.at(t).get("mute"));
    s[t] = P ? P.solo[(size_t)mix][t] : fm::scene::truthy(T.at(t).get("solo"));
    solo = solo || s[t];
  }
  if (i >= 0) for (const auto& [id, on] : partMix(i).mutes) if (const int t = trackIndex(id); t >= 0) m[(size_t)t] = on;
  return audibleWith(track, solo, m, s);
}

bool Song::setPartSnap(int i, const std::map<std::string, double>& put, const std::vector<std::string>& take, const char* label, bool live) {
  Value N = partValue(i, "snap");
  if (!N.isObj()) N = fm::emptyObj();
  const Value was = N;
  for (const auto& [id, v] : put) if (const Value* q = N.find(id); !q || !q->isNum() || q->num() != r4(v)) N = fm::objWith(N, fm::key(id), Value::num(r4(v)));
  for (const std::string& id : take) if (N.find(id)) N = fm::objWithout(N, fm::key(id));
  if (N.sameNode(was)) return false;
  return setPartValue(i, "snap", N.obj()->size() ? N : Value(), label, live);
}

// the levels, pans, open sends and Mutes as they stand now (`now` gives a knob's place while Live moves it)
std::map<std::string, double> Song::mixNow(const std::function<bool(const std::string&, double&)>& now) const {
  std::map<std::string, double> r;
  const Value T = shown().get("tracks");
  for (int t = 0; t < (int)tracks.size(); ++t) {
    for (const Knob& k : knobsOf(T, t)) {
      if (k.kind != Knob::Vol && k.kind != Knob::Pan && k.kind != Knob::Send) continue;
      double v = k.base();
      const bool moved = now && now(k.pid, v);
      if (k.kind == Knob::Send && !moved && v < 1e-6) continue;  // a send nobody opened
      r[k.pid] = v;
    }
    r[partMutePid(tracks[(size_t)t].id)] = tracks[(size_t)t].mute ? 1 : 0;
  }
  return r;
}

void Song::hearParts(const std::string& part, const std::map<std::string, std::string>& held) {
  if (part == fHeardPart && held == fHeardHeld) return;
  fHeardPart = part;
  fHeardHeld = held;
  if (!partsMute() && !fMutesOver) return;
  takeMix();
}
int Song::heardPart(const std::string& track) const {
  if (fHeardPart.empty()) return -1;
  const auto h = fHeardHeld.find(track);
  return partById(h == fHeardHeld.end() ? fHeardPart : h->second);
}
// the typed tracks have the Mutes of the parts that are heard
void Song::mutesOver() {
  fMutesOver = false;
  if (fHeardPart.empty()) return;
  for (Track& t : tracks) {
    const auto& M = partMix(heardPart(t.id)).mutes;
    if (const auto m = M.find(t.id); m != M.end()) { fMutesOver = fMutesOver || t.mute != m->second; t.mute = m->second; }
  }
}

// ------------------------------------------------------------------------------------------------ Live automation

// the part a beat belongs to: the one that starts last; the end of a part counts when no other part begins there
int Song::partOfBeat(double b) const {
  int r = -1;
  for (int pass = 0; pass < 2 && r < 0; ++pass)
    for (int i = 0; i < (int)sections.size(); ++i) {
      const Section& s = sections[(size_t)i];
      const double e = s.start + s.len;
      if (b >= s.start - 1e-6 && (pass ? b <= e + 1e-6 : b < e - 1e-6) && (r < 0 || s.start > sections[(size_t)r].start)) r = i;
    }
  return r;
}
void Song::readPartLanes() {
  for (const Section& s : sections) {
    const Value L = value().get("sections").at((size_t)(&s - sections.data())).get("lanes");
    const fm::ObjRep* o = L.obj();
    if (!o) continue;
    const bool next = std::any_of(sections.begin(), sections.end(), [&](const Section& q) { return std::fabs(q.start - s.start - s.len) < 1e-6; });
    for (uint32_t i = 0; i < o->size(); ++i) {
      std::vector<Pt>& to = pauto[kLiveLane + fm::keyText(o->keyAt(i))];
      for (Pt p : pointsFrom(o->valAt(i))) {
        if (p.b > s.len + 1e-6) break;
        p.b = s.start + (next ? std::min(p.b, s.len - 1e-3) : p.b);  // a dot on the seam is this part's, not the next one's
        p.r = 0;
        to.push_back(p);
      }
    }
  }
  for (auto& [id, p] : pauto) if (isLiveLane(id)) std::stable_sort(p.begin(), p.end(), [](const Pt& a, const Pt& b) { return a.b < b.b; });
}
bool Song::setPartLanes(const std::string& id, const std::vector<Pt>& pts, const char* label, bool live) {
  std::vector<std::vector<Pt>> by(sections.size());
  for (Pt p : pts) {
    const int i = partOfBeat(p.b);
    if (i < 0) continue;  // between two parts nothing plays it
    p.b = std::max(0.0, p.b - sections[(size_t)i].start);
    p.r = 0;
    by[(size_t)i].push_back(p);
  }
  fm::Tx t = tx(label, live);
  const Value S = t.root().get("sections");
  std::vector<Value> L;
  for (size_t i = 0; i < S.size(); ++i) {
    Value s = S.at(i), N = s.get("lanes").isObj() ? s.get("lanes") : fm::emptyObj();
    if (i < by.size() && !by[i].empty()) N = fm::objWith(N, fm::key(id), pointsValue(by[i]));
    else if (N.find(id)) N = fm::objWithout(N, fm::key(id));
    s = N.obj()->size() ? fm::objWith(s, K("lanes"), N) : s.find("lanes") ? fm::objWithout(s, K("lanes")) : s;
    L.push_back(s);
  }
  if (!L.empty()) t.set({fm::Seg::key(K("sections"))}, fm::makeArr(std::move(L)));
  return done(t, live);
}
void Song::dropPartLanes(fm::Tx& t, const std::string& id) {
  const Value S = t.root().get("sections");
  std::vector<Value> L;
  bool any = false;
  for (size_t i = 0; i < S.size(); ++i) {
    Value s = S.at(i);
    if (const Value N = s.get("lanes"); N.find(id)) {
      const Value M = fm::objWithout(N, fm::key(id));
      s = M.obj()->size() ? fm::objWith(s, K("lanes"), M) : fm::objWithout(s, K("lanes"));
      any = true;
    }
    L.push_back(s);
  }
  if (any) t.set({fm::Seg::key(K("sections"))}, fm::makeArr(std::move(L)));
}
// the dots of a lane inside a part, from its start; empty = the part has none
std::vector<Pt> Song::partLane(int i, const std::string& id) const {
  std::vector<Pt> r;
  const auto L = pauto.find(kLiveLane + id);
  if (i < 0 || i >= (int)sections.size() || L == pauto.end() || laneOff(L->first)) return r;
  const Section& s = sections[(size_t)i];
  for (Pt p : L->second) if (p.b >= s.start - 1e-6 && p.b <= s.start + s.len + 1e-6 && partOfBeat(p.b) == i) { p.b = std::max(0.0, p.b - s.start); r.push_back(p); }
  return r;
}
bool Song::partLaneAt(int i, const std::string& id, double beat, double& v) const {
  if (pauto.empty()) return false;
  const std::vector<Pt> L = partLane(i, id);
  if (L.empty()) return false;
  v = ptsAt(L, beat - sections[(size_t)i].start, 0);
  return true;
}

// ------------------------------------------------------------------------------------------------ for the engine

// a knob's line with what the parts bring laid over it: each holds its value from its start to its end; the Fill lies on top of
// the stretch that is heard now, so it ends exactly where the next part takes over. A knob that picks a value each round has the
// dots of its range: their places come back in `rnd` (the engine picks by al::partPass)
std::vector<Pt> Song::partSteps(const std::string& id, std::vector<Pt> pts, double base, const PartsAuto& how, bool level, std::vector<al::RandPt>& rnd) const {
  constexpr double kCode = 10;  // while the line is put together such a dot's height names its pick: no other dot is up there
  if (pts.empty()) { Pt p; p.v = base; pts.push_back(p); }
  std::vector<double> seams;
  std::vector<PartPick> picks;
  auto lay = [&](double a, double b, std::vector<Pt> q) {
    if (b - a < 1e-6 || q.empty()) return;
    seams.push_back(a);
    seams.push_back(b);
    Pt x = q.front(), y = q.back();
    if (x.b > 1e-9) { x.b = 0; x.c = 0; x.s.clear(); q.insert(q.begin(), x); }
    if (y.b < b - a - 1e-9) { q.back().c = 0; q.back().s.clear(); y.b = b - a; y.c = 0; y.s.clear(); q.push_back(y); }
    pts = layPoints(pts, q, a, b - a, base);
  };
  auto flat = [](double v) { Pt x; x.v = v; return std::vector<Pt>{x}; };
  const std::vector<int> order = partOrder();
  for (int i : order) {
    const Section& s = sections[(size_t)i];
    if (std::vector<Pt> L = partLane(i, id); !L.empty()) { lay(s.start, s.start + s.len, bake(L)); continue; }
    const PartMix& P = partMix(i);
    if (const auto k = P.picks.find(id); k != P.picks.end()) { picks.push_back(k->second); lay(s.start, s.start + s.len, flat(kCode + (double)picks.size())); continue; }
    if (const auto k = P.brings.find(id); k != P.brings.end()) lay(s.start, s.start + s.len, flat(k->second));
  }
  if (how.fill && how.span)
    for (const FillTo& f : liveFill())
      if (double a, b; f.id == id && how.span(trackIndex(pidTrack(id)), a, b)) lay(a, b, flat(f.v));
  // a level: where the track is muted it is 0. The parts with Mutes of their own count apart from the song and its sections' mixes
  if (const int t = level ? trackIndex(pidTrack(id)) : -1; t >= 0) {
    const std::vector<Pt> open = pts;
    if (const MixPlan& P = mixPlan(); P) pts = mutedLane(pts, heardIn(t, {}));
    else if (!heardInPart(-1, t)) pts = flat(0);
    for (int i : order) {
      if (partMix(i).mutes.empty()) continue;
      const Section& s = sections[(size_t)i];
      lay(s.start, s.start + s.len, heardInPart(i, t) ? relayPoints(open, {{s.start, s.start + s.len, 0}}) : flat(0));
    }
  }
  // the dots before a seam stand on it: at the end of its last moment a part still has its own value, so nothing bends towards
  // the next part's and a glide starts from where the sound is
  for (Pt& p : pts) for (double e : seams) if (p.b < e && p.b > e - 2e-3) p.b = e;
  rnd.clear();
  if (!picks.empty()) {
    rnd.resize(pts.size());
    for (size_t k = 0; k < pts.size(); ++k)
      if (pts[k].v > kCode / 2) {
        const PartPick& q = picks[(size_t)std::clamp((int)std::lround(pts[k].v - kCode) - 1, 0, (int)picks.size() - 1)];
        pts[k].v = q.lo;
        rnd[k].add(q.n, q.hi - q.lo);
      }
  }
  return pts;
}

// The song's parts for the modulators that go by them while Live is off, for a track: [from, to, where a round begins, its length,
// which round, ...]. Between two parts that stretch counts as one. A song made of what Live played says in its sections' "laps"
// which rounds they are: {"": [[at, into the round, its length, which round], ...], "<a track that was held>": ...}
std::vector<double> Song::partSpans(const std::string& track) const {
  std::vector<double> r;
  std::set<double> cuts{0};
  for (const Section& s : sections) { cuts.insert(std::max(0.0, s.start)); cuts.insert(std::max(0.0, s.start + s.len)); }
  auto put = [&](double a, double b, double o, double len, double n) { if (b - a > 1e-6 && len > 1e-6) r.insert(r.end(), {a, b, o, len, n}); };
  for (auto c = cuts.begin(); c != cuts.end(); ++c) {
    const auto z = std::next(c);
    const double a = *c, b = z == cuts.end() ? std::max(sigs.barEnd(std::max(endBeat, a + 1e-3)), a + 1) : *z;
    const int i = sectionAt(a + 1e-6);
    if (i < 0) { put(a, z == cuts.end() ? 1e6 : b, a, b - a, 1); continue; }
    const Section& s = sections[(size_t)i];
    const Value all = value().get("sections").at((size_t)i).get("laps"), L = all.get(track).isArr() ? all.get(track) : all.get("");
    if (!L.size()) { put(a, b, s.start, s.len, 1); continue; }
    for (size_t k = 0; k < L.size(); ++k) {
      const double at = s.start + num(L.at(k).at(0), 0), to = k + 1 < L.size() ? s.start + num(L.at(k + 1).at(0), 0) : s.start + s.len;
      put(std::max(a, at), std::min(b, to), at - num(L.at(k).at(1), 0), num(L.at(k).at(2), s.len), num(L.at(k).at(3), 1));
    }
  }
  return r;
}

}  // namespace fn::song
