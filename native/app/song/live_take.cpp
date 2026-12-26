#include "song/live_take.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <set>

#include "../../engine/core/rand_range.h"
#include "edits.h"
#include "json.h"
#include "scene.h"
#include "song/arrange_time.h"
#include "song/knobs.h"
#include "song/part_macros.h"
#include "song/shape.h"

namespace fn::song {
using fm::Value;

namespace {
fm::KeyId K(const char* k) { return fm::key(k); }
Value N(double d) { return Value::num(d); }
Value Str(std::string_view s) { return Value::str(s); }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, K(k), std::move(v)); }
Value without(const Value& o, const char* k) { return o.find(k) ? fm::objWithout(o, K(k)) : o; }
double num(const Value& v, double d = 0) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
std::string text(const Value& v) {
  if (v.isStr()) return std::string(v.str());
  if (v.isNum()) { std::string o; fm::json::writeNumber(o, v.num()); return o; }
  return "";
}
std::vector<Value> items(const Value& a) {
  std::vector<Value> r;
  for (size_t i = 0; i < a.size(); ++i) r.push_back(a.at(i));
  return r;
}
using fm::scene::truthy;
std::string rid() { return fm::edits::newId(); }
double r6(double v) { return std::round(v * 1e6) / 1e6; }
double firstBpm(const Value& S) { return std::clamp(num(S.get("bpm"), 120), 20.0, 999.0); }
// a place that is a hair off the grid (the clock counts whole samples) is on it
double tidy(double b) { const double g = std::round(b * 96) / 96; return std::fabs(g - b) < 4e-3 ? g : b; }

// one look at the song: what the pieces that were heard with it need to know
struct State {
  double t = 0;
  Value root;
  TempoMap tempo;
  SigMap sigs;
  std::vector<double> cuts;                 // where the parts beside the song begin
  std::map<std::string, Value> parts, tracks;
  std::map<std::string, bool> heard;        // Mute and Solo
};

// part: its Mutes count more than the song's
std::map<std::string, bool> heardOf(const std::map<std::string, Value>& T, const Value& part = Value()) {
  auto up = [&](const Value& t) { auto i = T.find(text(t.get("grp"))); return i != T.end() && text(i->second.get("kind")) == "group" ? &i->second : nullptr; };
  auto any = [&](const Value& t, const char* k) {
    const Value* x = &t;
    const bool mute = std::string(k) == "mute";
    for (int n = 0; x && n < 13; ++n, x = up(*x)) {
      const Value own = mute ? part.get("snap").get("t:" + text(x->get("id")) + ":mute") : Value();
      if (own.isNum() ? own.num() > 0.5 : truthy(x->get(k))) return true;
    }
    return false;
  };
  bool solo = false;
  for (auto& [id, t] : T) solo = solo || truthy(t.get("solo"));
  std::map<std::string, bool> r;
  for (auto& [id, t] : T) r[id] = !any(t, "mute") && (!solo || text(t.get("kind")) == "return" || any(t, "solo"));
  return r;
}

State stateOf(double t, const Value& root) {
  State s;
  s.t = t;
  s.root = root;
  s.tempo = tempoOf(root, firstBpm(root));
  s.sigs = sigsOf(root);
  for (const Value& q : items(root.get("sections"))) {
    s.parts[text(q.get("id"))] = q;
    if (truthy(q.get("side"))) s.cuts.push_back(num(q.get("start")));
  }
  for (const Value& q : items(root.get("tracks"))) s.tracks[text(q.get("id"))] = q;
  s.heard = heardOf(s.tracks);
  return s;
}

using Piece = LiveTake::Piece;
// pieces whose song runs on from one to the next are one piece
std::vector<Piece> joined(const std::vector<Piece>& in, bool parts) {
  std::vector<Piece> r;
  for (const Piece& p : in) {
    if (p.b - p.a < 1e-6) continue;
    if (!r.empty() && r.back().state == p.state && std::fabs(r.back().b - p.a) < 1e-6 && std::fabs(r.back().to + r.back().b - r.back().a - p.to) < 1e-6 &&
        (!parts || r.back().stretch == p.stretch)) { r.back().b = p.b; continue; }
    r.push_back(p);
  }
  return r;
}
std::vector<TimeSeg> segsOf(const std::vector<Piece>& p) {
  std::vector<TimeSeg> r;
  for (const Piece& x : p) r.push_back({x.a, x.b, x.to});
  return r;
}
}  // namespace

double LiveTake::beatOf(double tick) const {
  if (pieces.empty()) return 0;
  size_t i = pieces.size() - 1;
  while (i > 0 && pieces[i].t > tick + 1e-9) --i;
  const Piece& p = pieces[i];
  const TempoMap& m = tempo[(size_t)p.state];
  return std::max(0.0, p.to + m.unline(p.la + tick - p.t) - p.a);
}

LiveTake makeTake(const LiveLog& log, double t0, double t1) {
  LiveTake out;
  if (log.empty()) return out;
  t0 = std::max(t0, log.begin());
  t1 = std::min(t1, log.end);
  // ---- the song as it was, by the time it changed
  std::vector<State> st;
  std::vector<std::pair<std::string, size_t>> layers;  // a track, and the state that holds its layer
  {
    size_t base = 0;
    std::vector<const LiveLog::State*> L;
    for (auto& s : log.states) if (s.track.empty()) L.push_back(&s);
    for (size_t i = 0; i < L.size(); ++i) if (L[i]->t <= t0 + 1e-6) base = i;
    if (L.empty()) return out;
    for (size_t i = base; i < L.size() && (i == base || L[i]->t < t1 - 1e-6); ++i) st.push_back(stateOf(std::max(t0, L[i]->t), L[i]->root));
  }
  const size_t plain = st.size();
  for (auto& s : log.states) if (!s.track.empty() && s.t < t1 - 1e-6) { layers.push_back({s.track, st.size()}); st.push_back(stateOf(s.t, s.root)); }
  auto stateAt = [&](double t) { size_t i = plain - 1; while (i > 0 && st[i].t > t + 1e-6) --i; return i; };

  // ---- where it begins: a bar line of the part that played there
  int i0 = 0;
  double round = 0;
  {
    const double at = log.placeAt(t0, &round, &i0);
    const LiveLog::Stretch& s = log.main[(size_t)i0];
    const State& z = st[stateAt(t0)];
    const SigMap::Pos bar = z.sigs.pos(std::max(s.a, at) + 1e-6);
    const double beat = bar.sig ? 4.0 / bar.sig->d : 1, next = std::min(bar.start + bar.len, s.b);
    auto tick = [&](double b) { return round + z.tempo.line(b) - s.la; };
    const double last = std::max(bar.start, s.a), T = next - at < beat * 0.999 && at - last > beat * 0.5 && tick(next) < t1 ? tick(next) : tick(last);
    t0 = std::max(log.begin(), T);
    st[0].t = std::min(st[0].t, t0);
  }
  if (!(t1 > t0 + 1e-6)) return out;

  // ---- the pieces: every round of what plays, cut where the song changed
  // from t to z round the part a..b, a round of which began at tick `begun`
  auto rounds = [&](std::vector<Piece>& to, double t, double z, double a, double b, double la, double lb, double begun, int stretch) {
    const double n = lb - la;
    if (!(n > 1e-6)) return;
    double k = begun + std::floor((t - begun) / n + 1e-6) * n;
    for (; k < z - 1e-6 && to.size() < 100000; k += n) {
      const double from = std::max(k, t), till = std::min(k + n, z);
      if (till - from < 1e-6) continue;
      const TempoMap& m = st[stateAt(from)].tempo;
      Piece p;
      p.t = from;
      p.a = from - k < 1e-4 ? a : std::clamp(tidy(m.unline(la + from - k)), a, b);
      p.b = k + n - till < 1e-4 ? b : std::clamp(tidy(m.unline(la + till - k)), a, b);
      p.la = m.line(p.a);
      p.stretch = stretch;
      if (p.b - p.a > 1e-6) to.push_back(p);
    }
  };
  std::vector<Piece> main;
  for (size_t i = 0; i < log.main.size(); ++i) {
    const LiveLog::Stretch& s = log.main[i];
    const double from = std::max(t0, s.t), till = std::min(t1, i + 1 < log.main.size() ? log.main[i + 1].t : t1);
    if (till - from > 1e-6) rounds(main, from, till, s.a, s.b, s.la, s.lb, s.t - (s.lf - s.la), (int)i);
  }
  if (main.empty()) return out;
  double at = main[0].a - st[0].sigs.barAt(main[0].a + 1e-6);  // it began inside a bar: so does the take
  if (main[0].stretch >= 0 && std::fabs(main[0].a - log.main[(size_t)main[0].stretch].a) < 1e-6) at = 0;
  for (Piece& p : main) { p.to = at; at += p.b - p.a; }
  // a bit after the last bar line
  {
    const Piece& l = main.back();
    const State& z = st[stateAt(l.t)];
    const SigMap::Pos q = z.sigs.pos(l.b - 1e-6);
    const double over = std::min(l.b - q.start, l.b - l.a);
    if (over < 0.5 && at - over > 0.5) {
      const double cut = l.b - over;
      if (cut - l.a < 1e-6) main.pop_back(); else main.back().b = cut;
      at -= over;
      const Piece& e = main.back();
      t1 = e.t + st[stateAt(e.t)].tempo.line(e.b) - e.la;
    }
  }
  for (Piece& p : main) p.state = (int)stateAt(p.t);
  out.pieces = main;
  for (const State& s : st) out.tempo.push_back(s.tempo);
  out.beats = at;

  // a list of pieces, cut again where `edge` says the song changed for it
  auto cutAt = [&](const std::vector<Piece>& in, const std::vector<std::pair<double, int>>& change) {
    std::vector<Piece> r;
    for (const Piece& p : in) {
      const TempoMap& m = st[(size_t)p.state].tempo;
      Piece q = p;
      size_t c = 0;
      while (c + 1 < change.size() && change[c + 1].first <= p.t + 1e-6) ++c;
      q.state = change[c].second;
      for (++c; c < change.size(); ++c) {
        const double b = tidy(m.unline(p.la + change[c].first - p.t));
        if (b >= p.b - 1e-6) break;
        if (b > q.a + 1e-6) {
          Piece h = q;
          h.b = b;
          r.push_back(h);
          q.to += b - q.a;
          q.t = change[c].first;
          q.a = b;
          q.la = m.line(b);
        }
        q.state = change[c].second;
      }
      r.push_back(q);
    }
    return r;
  };
  // your finger, on the closest sixteenth of what plays: clips are cut there
  auto sixteenth = [&](double x) {
    const double g = std::round(out.beatOf(x) * 4) / 4;
    for (const Piece& p : main) if (g >= p.to - 1e-9 && g < p.to + p.b - p.a) return p.t + st[(size_t)p.state].tempo.line(p.a + g - p.to) - p.la;
    return x;
  };
  // Where the tempo changes, a held part keeps the tempo it had while the bars of the take follow the part that plays: its beats are
  // not the take's. where = a song beat of the piece in the take
  auto where = [&](const Piece& p, double b) { return out.beatOf(p.t + st[(size_t)p.state].tempo.line(b) - p.la); };
  auto elastic = [&](const Piece& p) {
    if (p.stretch >= 0) return false;
    const double z = where(p, p.a);
    for (int k = 1; k <= 16; ++k) { const double b = (p.b - p.a) * k / 16 * 0.999; if (std::fabs(where(p, p.a + b) - z - b) > 2e-3) return true; }
    return false;
  };
  // such a piece for what cannot be stretched: no longer than the time it has
  auto fitted = [&](std::vector<Piece> v) {
    for (size_t k = 0; k < v.size(); ++k) if (elastic(v[k])) {
      v[k].to = where(v[k], v[k].a);
      v[k].b = std::min(v[k].b, v[k].a + std::max(0.0, (k + 1 < v.size() ? v[k + 1].to : out.beats) - v[k].to));
    }
    return v;
  };
  // what one track played: the main line, and its own part while it was held
  auto line = [&](const std::string& id) {
    std::vector<const LiveLog::Held*> H;
    for (auto& h : log.held) if (h.track == id && h.t0 < t1 && (h.t1 < 0 || h.t1 > t0)) H.push_back(&h);
    if (H.empty()) return main;
    std::vector<Piece> r;
    double t = t0;
    auto open = [&](double from, double till) {  // the main line there
      for (const Piece& p : main) {
        const TempoMap& m = st[(size_t)p.state].tempo;
        const double pe = p.t + m.line(p.b) - p.la, a = std::max(from, p.t), b = std::min(till, pe);
        if (b - a < 1e-6) continue;
        Piece q = p;
        q.a = a - p.t < 1e-6 ? p.a : tidy(m.unline(p.la + a - p.t));
        q.b = pe - b < 1e-6 ? p.b : tidy(m.unline(p.la + b - p.t));
        q.t = a;
        q.la = m.line(q.a);
        q.to = p.to + q.a - p.a;
        r.push_back(q);
      }
    };
    for (const LiveLog::Held* h : H) {
      const double from = std::max(t, h->t0 <= t0 ? t0 : sixteenth(h->t0)), till = h->t1 < 0 || h->t1 >= t1 ? t1 : std::min(t1, sixteenth(h->t1));
      if (till - from < 1e-6) continue;
      open(t, from);
      const size_t first = r.size();
      rounds(r, from, till, h->a, h->b, h->la, h->lb, h->base, -1 - (int)(h - log.held.data()));  // below 0: a held part
      for (size_t k = first; k < r.size(); ++k) {
        r[k].to = tidy(out.beatOf(r[k].t));
        r[k].state = (int)stateAt(r[k].t);
      }
      t = till;
    }
    open(t, t1);
    return r;
  };

  auto section = [&](const Piece& p) -> Value {  // the part a piece belongs to
    const std::string& id = p.stretch >= 0 ? log.main[(size_t)p.stretch].part : log.held[(size_t)(-1 - p.stretch)].part;
    auto i = st[(size_t)p.state].parts.find(id);
    return i == st[(size_t)p.state].parts.end() ? Value() : i->second;
  };
  // which round of its part a piece is, and as al::partPass names it
  auto roundOf = [&](const Piece& p) { return p.stretch >= 0 ? log.roundAt(log.main[(size_t)p.stretch], p.t) : log.roundAt(log.held[(size_t)(-1 - p.stretch)], p.t); };
  auto passOf = [&](const Piece& p) { return al::partPass(p.stretch >= 0 ? log.main[(size_t)p.stretch].no : log.held[(size_t)(-1 - p.stretch)].no, (uint32_t)roundOf(p)); };
  // some part has Mutes of its own: a track may be silent in one and heard in another
  bool partMutes = false;
  for (size_t k = 0; k < plain; ++k) for (auto& [pid, q] : st[k].parts) {
    const Value N = q.get("snap");
    if (const fm::ObjRep* o = N.obj()) for (uint32_t i = 0; i < o->size(); ++i) { const std::string& w = fm::keyText(o->keyAt(i)); partMutes = partMutes || (w.size() > 5 && w.compare(w.size() - 5, 5, ":mute") == 0); }
  }
  std::map<std::pair<int, std::string>, std::map<std::string, bool>> heardIn;  // a state and a part
  auto heardAt = [&](const Piece& p, const std::string& id) {
    const Value q = partMutes ? section(p) : Value();
    if (!q.isObj()) { auto i = st[(size_t)p.state].heard.find(id); return i == st[(size_t)p.state].heard.end() || i->second; }
    auto [i, neu] = heardIn.insert({{p.state, text(q.get("id"))}, {}});
    if (neu) i->second = heardOf(st[(size_t)p.state].tracks, q);
    const auto h = i->second.find(id);
    return h == i->second.end() || h->second;
  };
  // for every look at the song: in which parts each track is heard ("" = this never differs)
  std::vector<std::map<std::string, std::string>> mutesAt(partMutes ? plain : 0);
  for (size_t k = 0; k < mutesAt.size(); ++k) {
    auto same = [&] {
      if (!k || !st[k].root.get("tracks").sameNode(st[k - 1].root.get("tracks")) || st[k].parts.size() != st[k - 1].parts.size()) return false;
      for (auto a = st[k].parts.begin(), b = st[k - 1].parts.begin(); a != st[k].parts.end(); ++a, ++b)
        if (a->first != b->first || !(a->second.get("snap").sameNode(b->second.get("snap")))) return false;
      return true;
    };
    if (same()) { mutesAt[k] = mutesAt[k - 1]; continue; }
    for (auto& [id, on] : st[k].heard) mutesAt[k][id] = on ? "1" : "0";
    for (auto& [pid, q] : st[k].parts) if (q.get("snap").isObj()) for (auto& [id, on] : heardOf(st[k].tracks, q)) mutesAt[k][id] += pid + (on ? "1" : "0");
  }

  // ---- the tracks
  Value R = st[plain - 1].root;
  const double bpm0 = [&] { const Piece& p = main.front(); const State& s = st[(size_t)p.state]; return s.tempo.on() ? s.tempo.bpmAt(p.a) : s.tempo.first(); }();
  std::vector<Value> tracks;
  std::map<std::string, bool> ever, always;  // heard at some time, all the time
  for (const Piece& p : main) for (auto& [id, on] : st[(size_t)p.state].heard) {
    ever[id] = ever[id] || on;
    if (auto [i, neu] = always.insert({id, on}); !neu) i->second = i->second && on;
  }
  std::map<std::string, std::vector<Piece>> lines;
  for (const Value& t0v : items(R.get("tracks"))) {
    Value t = t0v;
    const std::string id = text(t.get("id"));
    const std::vector<Piece>& own = lines[id] = line(id);
    if (partMutes) {
      ever[id] = false;
      always[id] = true;
      for (const Piece& p : own) (heardAt(p, id) ? ever[id] : always[id]) = heardAt(p, id);
    }
    const bool cutMutes = ever[id] && !always[id];
    // where its clips changed, or whether it was heard
    auto lay = [&](const char* frz) {
      auto clipsOf = [&](size_t k) { auto i = st[k].tracks.find(id); return i == st[k].tracks.end() ? Value() : frz ? i->second.get("frz").get("clips") : i->second.get("clips"); };
      auto mute = [&](size_t k) { auto i = st[k].heard.find(id); return cutMutes && !partMutes && i != st[k].heard.end() && !i->second; };
      struct C { double t; int k; bool off; std::string in; };
      std::vector<C> c;
      for (size_t k = 0; k < plain; ++k) {
        const bool off = mute(k);
        const double t = k ? sixteenth(st[k].t) : st[0].t;
        const std::string in = partMutes && cutMutes ? mutesAt[k][id] : "";
        if (!c.empty() && c.back().off == off && c.back().in == in && clipsOf((size_t)c.back().k).sameNode(clipsOf(k))) continue;
        c.push_back({t, (int)k, off, in});
      }
      for (auto& [tr, k] : layers) if (tr == id) {  // a layer counts from the round it was played in
        const Value was = clipsOf(k);
        size_t i = 0;
        while (i < c.size() && c[i].t <= st[k].t + 1e-6) ++i;
        const bool off = i ? c[i - 1].off : false;
        // the states between its round and its writing do not know it yet
        while (i < c.size() && !clipsOf((size_t)c[i].k).sameNode(was)) c.erase(c.begin() + (long)i);
        c.insert(c.begin() + (long)i, {std::max(st[k].t, st[0].t), (int)k, off, i ? c[i - 1].in : ""});
      }
      std::vector<std::pair<double, int>> change;
      for (size_t i = 0; i < c.size(); ++i) change.push_back({c[i].t, (int)i});
      std::vector<Value> r;
      std::set<std::string> used, chains;
      // the clips of one look at the song along these pieces
      auto put = [&](int i, const std::vector<TimeSeg>& segs, int kind, const std::function<Value(Value)>& bend) {  // kind: 0 all, 1 notes, 2 sounds
        const State& s = st[(size_t)c[(size_t)i].k];
        std::vector<Value> in;
        double lo = 1e18, hi = 0;
        for (const TimeSeg& g : segs) { lo = std::min(lo, g.a); hi = std::max(hi, g.b); }
        for (Value v : items(clipsOf((size_t)c[(size_t)i].k))) {
          const double a = num(v.get("start"));
          if (a >= hi || a + num(v.get("len"), 4) <= lo || (kind && v.get("notes").isArr() != (kind == 1))) continue;
          for (const char* k : {"ltTk", "ltPass", "ltD", "early"}) v = without(v, k);
          in.push_back(v);
        }
        std::map<std::string, std::string> chain;
        for (Value v : relayClips(in, segs, &s.tempo)) {
          if (bend) v = bend(v);
          if (const std::string cid = text(v.get("id")); !used.insert(cid).second) { const std::string n = rid(); used.insert(n); v = with(v, "id", Str(n)); }
          if (const std::string g = text(v.get("rg")); !g.empty()) {
            if (!chain.count(g)) chain[g] = chains.insert(g).second ? g : rid();
            v = with(v, "rg", Str(chain[g]));
          }
          // a recording that runs freely counts its start in beats of the first tempo
          if (std::fabs(bpm0 - s.tempo.first()) > 1e-9 && clipRunsFree(v)) v = with(v, "off", N(num(v.get("off")) * bpm0 / s.tempo.first()));
          r.push_back(std::move(v));
        }
      };
      std::vector<Piece> cut = cutAt(own, change);
      if (partMutes && cutMutes)  // where the part silences the track there are no clips
        std::erase_if(cut, [&](const Piece& p) { Piece q = p; q.state = std::min(c[(size_t)p.state].k, (int)plain - 1); return !heardAt(q, id); });
      std::vector<Piece> whole = cut, plainOnes;
      for (Piece& p : whole) p.state = c[(size_t)p.state].k;
      const std::vector<Piece> fit = fitted(whole);
      std::map<int, std::vector<Piece>> by, bent;
      for (size_t k = 0; k < cut.size(); ++k) {
        const int i = cut[k].state;
        if (!elastic(whole[k])) { plainOnes.push_back(cut[k]); continue; }
        if (c[(size_t)i].off) continue;
        bent[i].push_back(fit[k]);
        const Piece& p = whole[k];  // its notes one by one, where they were heard
        put(i, {{p.a, p.b, 0}}, 1, [&](Value v) {
          const double a = num(v.get("start")), len = num(v.get("len"), 4), off = num(v.get("off")), at = where(p, p.a + a);
          auto to = [&](double b) { return r6(where(p, p.a + b) - at); };
          std::vector<Value> n;
          for (const Value& q : items(v.get("notes"))) {
            const double b = a + num(q.get("s")) - off;
            if (b < a - 1e-6 || b >= a + len - 1e-6) continue;
            n.push_back(with(with(q, "s", N(to(b))), "l", N(r6(to(b + num(q.get("l"), 0.25)) - to(b)))));
          }
          for (const char* k : {"rg", "rgL", "rgO"}) v = without(v, k);
          v = clipEnvMoved(v, [&](double b) { return to(a + b); });
          if (Value cc = v.get("cc"); cc.isObj()) {  // the wheel, the pedal, controllers
            const Value was = cc;
            for (uint32_t k = 0; k < was.obj()->size(); ++k) {
              std::vector<Value> dots;
              for (const Value& q : items(was.obj()->valAt(k))) if (const double b = num(q.get("b")) - off; b >= 0 && b <= len) dots.push_back(with(q, "b", N(to(a + b))));
              cc = fm::objWith(cc, was.obj()->keyAt(k), fm::makeArr(std::move(dots)));
            }
            v = with(v, "cc", cc);
          }
          return with(with(with(with(v, "start", N(r6(at))), "len", N(to(a + len))), "off", N(0)), "notes", fm::makeArr(std::move(n)));
        });
      }
      for (auto& [i, ps] : bent) put(i, segsOf(ps), 2, nullptr);  // a sound keeps its speed and is cut to the time it had
      for (const Piece& p : joined(plainOnes, false)) if (!c[(size_t)p.state].off) by[p.state].push_back(p);
      for (auto& [i, ps] : by) put(i, segsOf(ps), 0, nullptr);
      std::stable_sort(r.begin(), r.end(), [](const Value& x, const Value& y) { return num(x.get("start")) < num(y.get("start")); });
      return fm::makeArr(std::move(r));
    };
    if (t.get("clips").isArr()) t = with(t, "clips", lay(nullptr));
    if (const Value z = t.get("frz"); z.isObj() && z.get("clips").isArr()) t = with(t, "frz", with(z, "clips", lay("frz")));
    t = without(without(t, "tk"), "tv");
    if (t.get("lanes").isArr()) {
      std::vector<Value> L;
      for (const Value& l : items(t.get("lanes"))) if (text(l).rfind("tk:", 0) != 0) L.push_back(l);
      t = with(t, "lanes", fm::makeArr(std::move(L)));
    }
    t = with(t, "solo", Value::boolean(false));
    if (ever[id]) t = with(t, "mute", Value::boolean(false));
    else if (partMutes || !heardOf(st[plain - 1].tracks)[id]) t = with(t, "mute", Value::boolean(true));
    tracks.push_back(std::move(t));
  }
  R = with(R, "tracks", fm::makeArr(std::move(tracks)));

  // ---- the parts, the chords, the first markers
  const std::vector<Piece> byPart = joined(main, true);
  std::vector<Value> secs, chords, marks;
  Value kept = fm::makeArr({});
  std::set<std::string> marked;
  // modulators that go by the part (a ramp over it, the pass count) are told which round of what is where (Song::partSpans)
  struct Lap { double to, off, len; int round; };
  std::map<std::string, std::vector<Lap>> laps;
  {
    auto put = [&](const std::string& track, const std::vector<Piece>& ps) {
      std::vector<Lap>& L = laps[track];
      const Piece* was = nullptr;
      for (const Piece& p : ps) {
        const bool m = p.stretch >= 0;
        const double a = m ? log.main[(size_t)p.stretch].a : log.held[(size_t)(-1 - p.stretch)].a, b = m ? log.main[(size_t)p.stretch].b : log.held[(size_t)(-1 - p.stretch)].b;
        const Lap x{p.to, p.a - a, b - a, roundOf(p)};
        if (was && was->stretch == p.stretch && !L.empty())
          if (const Lap& l = L.back(); std::fabs(l.round * l.len + l.off + x.to - l.to - x.round * x.len - x.off) < 2e-3) { was = &p; continue; }  // it just goes on
        L.push_back(x);
        was = &p;
      }
    };
    auto goes = [&](const Value& t) {
      for (const Value& m : items(t.get("mods"))) if (text(m.get("type")) == "pass" || num(m.get("p").get("rt")) == 3) return true;
      return false;
    };
    bool any = false;
    for (const auto& [id, t] : st[plain - 1].tracks) if (goes(t)) {
      any = true;
      if (std::any_of(lines[id].begin(), lines[id].end(), [](const Piece& p) { return p.stretch < 0; })) put(id, lines[id]);
    }
    if (any) put("", main);
  }
  auto lapsOf = [&](double from, double till) {
    Value o;
    for (const auto& [id, L] : laps) {
      std::vector<Value> r;
      for (size_t k = 0; k < L.size(); ++k) {
        const Lap& l = L[k];
        if (l.to >= till - 1e-6 || (k + 1 < L.size() && L[k + 1].to <= from + 1e-6)) continue;
        const double at = std::max(from, l.to), in = l.off + at - l.to, n = std::floor(in / l.len + 1e-6);
        r.push_back(fm::makeArr({N(r6(at - from)), N(r6(in - n * l.len)), N(r6(l.len)), N(l.round + n)}));
      }
      if (!r.empty()) o = fm::objWith(o.isObj() ? o : fm::emptyObj(), fm::key(id), fm::makeArr(std::move(r)));
    }
    return o;
  };
  for (size_t i = 0; i < main.size();) {
    size_t j = i;
    while (j < main.size() && main[j].stretch == main[i].stretch) ++j;
    const LiveLog::Stretch& s = log.main[(size_t)main[i].stretch];
    const Piece& e = main[j - 1];
    double len = e.to + e.b - e.a - main[i].to;
    ++out.parts;
    const auto& P = st[(size_t)main[i].state].parts;
    if (auto q = P.find(s.part); !s.part.empty() && q != P.end()) {
      Value v = without(q->second, "laps");
      for (const char* k : {"side", "play", "glide", "macros", "xy", "snap", "lanes"}) v = without(v, k);
      if (j == main.size()) {  // the last one goes on to the bar's end
        const SigMap& g = st[(size_t)e.state].sigs;
        len += g.barEnd(e.b - 1e-6) - e.b;
      }
      if (const Value L = lapsOf(main[i].to, main[i].to + len); L.isObj()) v = with(v, "laps", L);
      secs.push_back(with(with(with(v, "id", Str(rid())), "start", N(r6(main[i].to))), "len", N(r6(len))));
    }
    i = j;
  }
  for (const Piece& p : byPart) {
    const Value& S = st[(size_t)p.state].root;
    for (const Value& c : items(S.get("chords"))) {
      const double b = num(c.get("b")), lo = std::max(b, p.a), hi = std::min(b + num(c.get("l"), 4), p.b);
      if (hi - lo <= 0.01) continue;
      const Value v = with(with(c, "b", N(r6(p.to + lo - p.a))), "l", N(r6(hi - lo)));
      chords.push_back(v.find("id") ? with(v, "id", Str(rid())) : v);
    }
    for (const Value& m : items(S.get("markers")))
      if (const double b = num(m.get("b")); b >= p.a - 1e-6 && b < p.b - 1e-6 && marked.insert(text(m.get("id"))).second) marks.push_back(with(m, "b", N(r6(p.to + b - p.a))));
    for (const Value& l : keptIn(S.get("loops"), p.a, p.b))
      if (marked.insert(text(l.get("id"))).second) kept = withKept(kept, {l}, p.to);
  }
  R = with(R, "sections", fm::makeArr(std::move(secs)));
  if (R.find("chords")) R = with(R, "chords", fm::makeArr(std::move(chords)));
  if (R.find("markers")) R = with(R, "markers", fm::makeArr(std::move(marks)));
  if (R.find("loops")) R = with(R, "loops", kept);

  // ---- tempo and time signatures along the main line
  const std::vector<Piece> run = joined(main, false);
  {
    std::vector<TempoPt> all;
    for (const Piece& p : run) {
      std::vector<TempoPt> one = relayTempo(st[(size_t)p.state].tempo, {{p.a, p.b, p.to}});
      if (!one.empty()) one[0].b = all.empty() ? 0 : r6(p.to);  // (relayTempo begins every song at beat 0)
      for (const TempoPt& q : one) if (all.empty() || all.back().ramp || q.ramp || std::fabs(all.back().bpm - q.bpm) > 1e-9) all.push_back(q);
    }
    std::vector<Value> L;
    for (size_t i = 1; i < all.size(); ++i) L.push_back(with(with(with(fm::emptyObj(), "b", N(all[i].b)), "bpm", N(r6(all[i].bpm))), "ramp", Value::boolean(all[i].ramp)));
    if (!all.empty()) R = with(with(with(R, "bpm", N(r6(all[0].bpm))), "tempoRamp0", Value::boolean(all[0].ramp)), "tempo", fm::makeArr(std::move(L)));
  }
  {
    std::vector<SigPt> L;
    auto put = [&](double b, const SigPt& q) {
      if (!L.empty() && b <= L.back().b + 1e-6) L.pop_back();
      if (L.empty() || L.back().n != q.n || L.back().d != q.d) L.push_back({r6(L.empty() ? 0 : b), q.n, q.d, 0});
    };
    for (const Piece& p : run) {
      const SigMap& g = st[(size_t)p.state].sigs;
      if (!L.empty()) {
        const double bar = L.back().barLen(), over = std::fmod(p.to - L.back().b + 1e-6, bar) - 1e-6;
        const bool onBar = g.pos(p.a + 1e-6).in < 1e-3;
        if (over > 1e-3 && onBar) {  // the part before was left inside a bar: that bar is a short one
          int n = 0, d = L.back().d;
          for (; d <= 32; d *= 2) if (const double k = over * d / 4; std::fabs(k - std::round(k)) < 1e-3 && k >= 1) { n = (int)std::round(k); break; }
          if (!n) continue;  // left in between two notes: the bars go on as they are
          put(p.to - over, {0, n, d, 0});
          L.push_back({r6(p.to), g.at(p.a + 1e-6).n, g.at(p.a + 1e-6).d, 0});
        } else if (onBar) put(p.to, g.at(p.a + 1e-6));
      } else put(p.to, g.at(p.a + 1e-6));
      for (const SigPt& q : g.list) if (q.b > p.a + 1e-3 && q.b < p.b - 1e-3) put(p.to + q.b - p.a, q);
    }
    std::vector<Value> V;
    for (size_t i = 1; i < L.size(); ++i) V.push_back(with(with(with(fm::emptyObj(), "b", N(L[i].b)), "n", N(L[i].n)), "d", N(L[i].d)));
    if (!L.empty()) R = with(with(with(R, "sigN", N(L[0].n)), "sigD", N(L[0].d)), "sigs", fm::makeArr(std::move(V)));
  }

  // ---- the controls: lanes as they ran, what the parts bring along, what was turned by hand
  std::set<std::string> pids;
  std::map<std::string, std::vector<const LiveLog::Turn*>> turns;
  std::map<std::string, LiveLog::Turn> before;  // in the hand already when the take begins
  for (const auto& q : log.turns) {
    if (q.t > t1) break;
    if (q.t < t0 - 1e-6) { before[q.pid] = q; continue; }
    pids.insert(q.pid);
    auto& L = turns[q.pid];
    if (auto b = before.find(q.pid); L.empty() && b != before.end() && b->second.run == q.run) { b->second.t = t0; L.push_back(&b->second); }
    L.push_back(&q);
  }
  for (size_t k = 0; k < plain; ++k) {
    const Value PA = st[k].root.get("pauto");
    if (const fm::ObjRep* o = PA.obj()) for (uint32_t i = 0; i < o->size(); ++i) if (o->valAt(i).size()) pids.insert(std::string(fm::Keys::get().text(o->keyAt(i))));
    if (k && !(st[k].root.get("tracks").sameNode(st[k - 1].root.get("tracks")) && st[k].root.get("mfx").sameNode(st[k - 1].root.get("mfx")) && num(st[k].root.get("master")) == num(st[k - 1].root.get("master")))) {
      const Value A = knobTracks(st[k - 1].root, "f:@master:"), B = knobTracks(st[k].root, "f:@master:");
      for (size_t i = 0; i < B.size(); ++i) {
        size_t j = 0;
        while (j < A.size() && text(A.at(j).get("id")) != text(B.at(i).get("id"))) ++j;
        if (j == A.size() || A.at(j).sameNode(B.at(i))) continue;
        std::map<std::string, double> was;
        for (const Knob& q : knobsOf(A, (int)j)) was[q.pid] = q.base();
        for (const Knob& q : knobsOf(B, (int)i)) if (auto w = was.find(q.pid); w != was.end() && std::fabs(w->second - q.base()) > 1e-6) pids.insert(q.pid);
      }
    }
  }
  // what a part brings for a control: dots from its start, empty = nothing
  // how: 1 a value that stays, 2 one it picked for this round (pass), 3 a line of its own
  auto brings = [&](const Piece& p, const Value& s, const std::string& pid, int* how = nullptr) {
    std::vector<Pt> r;
    if (how) *how = 0;
    if (!s.isObj()) return r;
    if (!truthy(st[(size_t)p.state].root.get("pautoOff").get(kLiveLane + pid)))
      if (r = pointsOf(s.get("lanes").get(pid.c_str())); !r.empty()) { for (Pt& x : r) x.r = 0; if (how) *how = 3; return r; }
    double v = NAN;
    if (const Value x = s.get("snap").get(pid.c_str()); x.isNum()) v = x.num();
    const std::vector<PartMacro> M = readPartMacros(s);
    for (int m = 0; m < kPartHands; ++m)
      if (const MacroTo* t = M[(size_t)m].find(pid)) { v = t->at(macroAt(M[(size_t)m], text(s.get("id")), m, passOf(p))); if (how) *how = M[(size_t)m].r > 0 ? 2 : 1; }
    if (how && !*how && std::isfinite(v)) *how = 1;
    if (std::isfinite(v)) { Pt x; x.v = std::clamp(v, 0.0, 1.0); r.push_back(x); }
    return r;
  };
  std::vector<Piece> heard = main;
  for (const auto& [id, l] : lines) for (const Piece& p : l) if (p.stretch < 0) heard.push_back(p);
  for (const Piece& p : heard)
    if (const Value s = section(p); s.isObj()) {
      for (const char* k : {"snap", "lanes"}) { const Value O = s.get(k); if (const fm::ObjRep* o = O.obj()) for (uint32_t i = 0; i < o->size(); ++i) pids.insert(std::string(fm::Keys::get().text(o->keyAt(i)))); }
      for (const char* k : {"macros", "xy"}) for (const Value& m : items(s.get(k))) for (const Value& q : items(m.get("to"))) pids.insert(text(q.get("id")));
    }
  for (const auto& h : log.held)  // the part of a held track
    for (const State& z : st) if (auto q = z.parts.find(h.part); q != z.parts.end()) {
      for (const char* k : {"snap", "lanes"}) { const Value O = q->second.get(k); if (const fm::ObjRep* o = O.obj()) for (uint32_t i = 0; i < o->size(); ++i) pids.insert(fm::keyText(o->keyAt(i))); }
      for (const char* k : {"macros", "xy"}) for (const Value& m : items(q->second.get(k))) for (const Value& w : items(m.get("to"))) pids.insert(text(w.get("id")));
    }

  const Value last = st[plain - 1].root, lastT = knobTracks(last, "f:@master:");
  Value PA = fm::emptyObj(), PL = last.get("pautoL").isObj() ? last.get("pautoL") : fm::emptyObj();
  std::vector<Value> T0;
  for (const State& s : st) T0.push_back(knobTracks(s.root, "f:@master:"));
  for (const std::string& pid : pids) {
    const Knob knob = findKnob(lastT, pid);
    if (!knob && !last.get("pauto").get(pid.c_str()).size()) continue;  // its device is gone
    struct Src { double t; size_t k; double base; };
    std::vector<Src> src;
    std::vector<std::pair<double, int>> change;
    for (size_t k = 0; k < plain; ++k) {
      const Knob q = findKnob(T0[k], pid);
      const double base = q ? q.base() : src.empty() ? (knob ? knob.base() : 0) : src.back().base;
      if (!src.empty()) {
        const Value &A = st[src.back().k].root, &B = st[k].root;
        if (std::fabs(src.back().base - base) < 1e-9 && A.get("pauto").get(pid.c_str()).sameNode(B.get("pauto").get(pid.c_str())) && A.get("sections").sameNode(B.get("sections")) &&
            truthy(A.get("pautoOff").get(pid.c_str())) == truthy(B.get("pautoOff").get(pid.c_str()))) continue;
      }
      change.push_back({st[k].t, (int)src.size()});
      src.push_back({st[k].t, k, base});
    }
    const auto L = lines.find(pidTrack(pid));
    std::vector<Piece> ps = cutAt(L == lines.end() ? main : fitted(L->second), change);
    // every source is a time line of its own, one behind the other; the pieces are taken from them
    constexpr double kApart = 1e6;
    constexpr int kMost = 4000;
    std::map<std::pair<int, std::string>, int> place;
    std::vector<Pt> all;
    std::vector<TimeSeg> segs;
    bool brought = false;
    for (Piece& p : ps) {
      const Src& s = src[(size_t)p.state];
      Piece q = p;
      q.state = (int)s.k;
      const Value sec = section(q);
      int how = 0;
      std::vector<Pt> own = brings(q, sec, pid, &how);
      brought = brought || !own.empty();
      const std::string part = own.empty() ? "" : text(sec.get("id")) + (how == 2 ? "#" + std::to_string(passOf(q)) : "");
      auto [at, neu] = place.insert({{p.state, part}, (int)place.size()});
      const double off = std::min(at->second, kMost) * kApart;
      if (neu && at->second <= kMost) {
        if (!own.empty()) for (Pt& x : own) x.b += num(sec.get("start"));
        else {
          const Value& S = st[s.k].root;
          own = truthy(S.get("pautoOff").get(pid.c_str())) ? std::vector<Pt>{} : pointsOf(S.get("pauto").get(pid.c_str()));
          std::vector<al::RandPt> rnd;
          if (!st[s.k].cuts.empty()) own = partEdgesAt(own, rnd, s.base, st[s.k].cuts);
        }
        if (own.empty()) { Pt x; x.v = s.base; own.push_back(x); }
        Pt x = own.front();
        x.c = 0; x.s.clear(); x.raw = Value(); x.r = 0;
        if (own.front().b > 1e-6) { x.b = 0; own.insert(own.begin(), x); }
        x = own.back();
        x.c = 0; x.s.clear(); x.raw = Value(); x.r = 0;
        x.b = std::max(own.back().b, kApart / 2);
        own.push_back(x);
        for (Pt& y : own) { y.b += off; all.push_back(y); }
      }
      if (!segs.empty() && std::fabs(segs.back().b - off - p.a) < 1e-6 && std::fabs(segs.back().to + segs.back().b - segs.back().a - p.to) < 1e-6) segs.back().b = off + p.b;
      else segs.push_back({off + p.a, off + p.b, p.to});
    }
    std::vector<Pt> lane = segs.empty() ? std::vector<Pt>{} : relayPoints(all, segs);
    if (lane.empty()) continue;
    // a part that glides: from the value before to the one it brings
    if (brought)
      for (size_t i = 1; i < ps.size(); ++i) {
        if (ps[i].stretch == ps[i - 1].stretch) continue;
        Piece q = ps[i];
        q.state = (int)src[(size_t)q.state].k;
        const double g = std::min(num(section(q).get("glide")), out.beats - q.to);
        if (!(g > 1e-3)) continue;
        Pt a, b;
        a.v = ptsAt(lane, std::max(0.0, q.to - 2e-3), 0);
        b.b = g;
        b.v = ptsAt(lane, q.to + g - 1e-3, 0);
        if (std::fabs(a.v - b.v) > 1e-5) lane = layPoints(lane, {a, b}, q.to, g);
      }
    // your hand goes over all of it
    const auto& H = turns[pid];
    for (size_t i = 0; i < H.size();) {
      size_t j = i;
      std::vector<Pt> run;
      while (j < H.size() && H[j]->run == H[i]->run) {
        Pt x;
        double t = H[j]->t;
        if (H[j]->back) for (const auto& s : log.main) if (std::fabs(s.t - t) < 0.1 && s.t > H[i]->t) t = s.t;  // another part took over: exactly there
        x.b = out.beatOf(t);
        x.v = H[j]->v;
        if (!run.empty() && x.b - run.back().b > 0.3) { Pt y = run.back(); y.b = x.b - 2e-3; run.push_back(y); }  // it stood still meanwhile
        if (!run.empty() && x.b < run.back().b + 1e-4) { x.b = run.back().b; run.back() = x; } else run.push_back(x);
        ++j;
      }
      // it stays where you left it until the song knows it, or, in a part that brings a value of its own, until the part ends
      double till = H[j - 1]->t;
      const bool back = H[j - 1]->back;
      if (!back) for (const State& s : st) if (&s < &st[0] + plain && s.t >= till - 1e-6 && s.t < till + 2) { till = s.t; break; }
      if (!back) for (const Piece& p : ps) {
        Piece q = p;
        q.state = (int)src[(size_t)p.state].k;
        if (int how = 0; p.t <= H[j - 1]->t + 1e-6 && !brings(q, section(q), pid, &how).empty() && how == 1) { const double e = out.beatOf(H[j - 1]->t); if (e < p.to + p.b - p.a) till = std::max(till, p.t + p.b - p.a); }
      }
      if (j < H.size()) till = std::min(till, H[j]->t);
      const double a = run.front().b, z = std::min(out.beats, back ? run.back().b : std::max(run.back().b + 0.02, out.beatOf(std::min(till, t1))));
      Pt x = run.back();
      if (z > x.b + 1e-4) { x.b = z; run.push_back(x); }
      for (Pt& y : run) y.b -= a;
      if (z - a > 1e-3) lane = layPoints(lane, fitPts(run, 0, z - a, 0.004), a, z - a);
      i = j;
    }
    double lo = 2, hi = -1;
    bool rnd = false;
    for (const Pt& x : lane) { lo = std::min(lo, x.v); hi = std::max(hi, x.v); rnd = rnd || x.r > 0; }
    if (!rnd && hi - lo < 1e-5 && knob && std::fabs(knob.base() - lo) < 1e-5) continue;  // it never moved
    std::vector<Value> dots = items(pointsValue(lane));  // it keeps four digits; a filter that stood still would be a hair beside its place
    if (dots.size() == lane.size()) for (size_t i = 0; i < dots.size(); ++i) dots[i] = with(dots[i], "v", N(std::round(std::clamp(lane[i].v, 0.0, 1.0) * 1e9) / 1e9));
    PA = fm::objWith(PA, K(pid.c_str()), fm::makeArr(std::move(dots)));
    if (knob && !PL.find(K(pid.c_str()))) {
      const std::string own = text(lastT.at((size_t)knob.ti).get("name"));
      PL = with(PL, pid.c_str(), Str(own + " \xC2\xB7 " + knob.name()));
    }
  }
  R = with(with(with(R, "pauto", PA), "pautoL", PL), "pautoOff", fm::emptyObj());

  // ---- a song like any other
  R = with(R, "loop", Value::boolean(false));
  for (const char* k : {"lv", "ses", "live", "shelf", "skipR", "barNotes", "eArc", "liveFill"}) R = without(R, k);
  out.root = R;
  return out;
}

}  // namespace fn::song
