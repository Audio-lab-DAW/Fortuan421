// Fortuan Native (task NUI stage 7): arrangement edits on the song (see song.h). Every edit is a transaction on the stage 2
// store, so undo / redo are exact (a root swap) and the engine's scene, the drawing copy and a save all read the same value.
// The edits keep the page's data shapes: clips in t.clips with start/len/off, repeats as clips that share c.rg (+ rgL),
// fades c.fi/c.fo in beats, clip envelopes c.env[k] (+ c.envL layers), parameter lanes S.pauto[id] listed in t.lanes as
// "p:<id>", archive entries in S.arch, warp in c.warp {mode,on,pts:[{s,b}]}.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <random>
#include <set>

#include "edits.h"
#include "json.h"
#include "scene.h"
#include "song/arrange_time.h"
#include "devices/catalog.h"
#include "song/knobs.h"
#include "song/section_mix.h"
#include "song/song.h"
#include "song/env_layers.h"
#include "song/auto_random.h"
#include "song/shape.h"
#include "song/tide_mod.h"

namespace fn::song {
using fm::Seg;
using fm::Value;

namespace {
fm::KeyId K(const char* k) { return fm::key(k); }
Value N(double d) { return Value::num(d); }
Value Str(std::string_view s) { return Value::str(s); }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, K(k), std::move(v)); }
Value without(const Value& o, const char* k) { return fm::objWithout(o, K(k)); }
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
fm::Path tracksP() { return {Seg::key(K("tracks"))}; }
fm::Path trackP(int t) { return {Seg::key(K("tracks")), Seg::idx((uint32_t)t)}; }
fm::Path clipsP(int t) { return {Seg::key(K("tracks")), Seg::idx((uint32_t)t), Seg::key(K("clips"))}; }
fm::Path rootKey(const char* k) { return {Seg::key(K(k))}; }

}  // namespace

Value ptsValue(const std::vector<Pt>& pts) {
  std::vector<Value> r;
  for (const Pt& p : pts) {
    Value q = p.raw.isObj() ? p.raw : fm::emptyObj();
    q = with(q, "b", N(std::round(p.b * 1e6) / 1e6));
    q = with(q, "v", N(std::round(std::clamp(p.v, 0.0, 1.0) * 1e4) / 1e4));
    if (p.c != 0 || q.find("c")) q = with(q, "c", N(p.c));
    if (!p.s.empty()) q = with(q, "s", fm::Value::str(p.s));
    else if (q.find("s")) q = fm::objWithout(q, K("s"));
    if (p.r > 0) q = with(q, "r", N(std::round(std::min(p.r, 1.0) * 1e4) / 1e4));
    else if (q.find("r")) q = fm::objWithout(q, K("r"));
    r.push_back(q);
  }
  return fm::makeArr(std::move(r));
}

namespace {
// a clip envelope's layers as the song keeps them
Value layersValue(const std::vector<EnvLayer>& L) {
  std::vector<Value> r;
  for (const EnvLayer& l : L) {
    fm::ObjBuilder x;
    x.set(K("id"), Str(l.id));
    x.set(K("z"), N(l.z));
    if (l.win) { x.set(K("s"), N(std::round(l.s * 1e6) / 1e6)); x.set(K("e"), N(std::round(l.e * 1e6) / 1e6)); }
    x.set(K("pts"), ptsValue(l.pts));
    r.push_back(x.build());
  }
  return fm::makeArr(std::move(r));
}
// one key's layers into a clip value; c.env keeps the top layer's dots for readers that know no layers
Value withLayers(Value c, const std::string& key, const std::vector<EnvLayer>& L) {
  for (const char* f : {"envL", "env"}) {
    Value O = c.get(f).isObj() ? c.get(f) : fm::emptyObj();
    if (L.empty()) { if (O.find(key)) c = with(c, f, fm::objWithout(O, K(key.c_str()))); continue; }
    const EnvLayer* top = &L[0];
    for (const EnvLayer& l : L) if (l.z >= top->z) top = &l;
    c = with(c, f, fm::objWith(O, K(key.c_str()), f[3] ? layersValue(L) : ptsValue(top->pts)));
  }
  return c;
}
Value unchained(Value c) { return without(without(without(std::move(c), "rg"), "rgL"), "rgO"); }  // a clip of its own, no repeat
// every dot and window of a clip value's envelopes f(beat) (a left edge that moves, a piece cut off)
Value mapEnv(Value c, const std::function<double(double)>& f) {
  auto mapPts = [&](const Value& a) {
    std::vector<Value> r;
    for (const Value& q : items(a)) r.push_back(with(q, "b", N(std::round(f(num(q.get("b"))) * 1e6) / 1e6)));
    return fm::makeArr(std::move(r));
  };
  for (const char* f0 : {"envL", "env"}) {
    const Value O = c.get(f0);
    const fm::ObjRep* o = O.obj();
    if (!o) continue;
    fm::ObjBuilder nb;
    for (uint32_t i = 0; i < o->size(); ++i) {
      if (!f0[3]) { nb.set(o->keyAt(i), mapPts(o->valAt(i))); continue; }
      std::vector<Value> ls;
      for (Value l : items(o->valAt(i))) {
        l = with(l, "pts", mapPts(l.get("pts")));
        for (const char* w : {"s", "e"}) if (l.get(w).isNum()) l = with(l, w, N(std::round(f(num(l.get(w))) * 1e6) / 1e6));
        ls.push_back(l);
      }
      nb.set(o->keyAt(i), fm::makeArr(std::move(ls)));
    }
    c = with(c, f0, nb.build());
  }
  return c;
}

double envAt(const std::vector<Pt>& p, double b, double def) { return ptsAt(p, b, def); }
const char* const kEnvK[] = {"vol", "pan", "cut", "res"};
double envDef(const std::string& k) { return k == "vol" ? 0.75 : k == "pan" ? 0.5 : k == "cut" ? 1 : 0; }

// a clip's envelopes cut at clip beat `at`: [0,at) stays in a, [at,len) moves to b (shifted to 0)
void splitEnv(Value& a, Value& b, double at) {
  Value E = a.get("env");
  if (const fm::ObjRep* o = E.obj()) {
    fm::ObjBuilder ea, eb;
    for (uint32_t i = 0; i < o->size(); ++i) {
      std::string k = fm::Keys::get().text(o->keyAt(i));
      std::vector<Pt> p;
      Value arr = o->valAt(i);
      for (size_t j = 0; j < arr.size(); ++j) p.push_back({num(arr.at(j).get("b")), num(arr.at(j).get("v")), num(arr.at(j).get("c")), arr.at(j)}), p.back().s = std::string(arr.at(j).get("s").str()), p.back().r = std::clamp(num(arr.at(j).get("r")), 0.0, 1.0);
      if (p.empty()) { ea.set(o->keyAt(i), arr); eb.set(o->keyAt(i), arr); continue; }
      double v = envAt(p, at, envDef(k));
      std::vector<Pt> pa, pb;
      for (const Pt& q : p) if (q.b < at) pa.push_back(q);
      pa.push_back({at, v, 0, Value()});
      pb.push_back({0, v, 0, Value()});
      for (const Pt& q : p) if (q.b > at) { Pt r = q; r.b -= at; pb.push_back(r); }
      ea.set(o->keyAt(i), ptsValue(pa));
      eb.set(o->keyAt(i), ptsValue(pb));
    }
    a = with(a, "env", ea.build());
    b = with(b, "env", eb.build());
  }
  // layers (the page's tlSplit): each piece keeps every dot, with a window that ends or starts at the cut
  if (const Value L = a.get("envL"); L.isObj()) {
    const double full = at + num(b.get("len"), 4);
    fm::ObjBuilder la, lb;
    const fm::ObjRep* o = L.obj();
    for (uint32_t i = 0; i < o->size(); ++i) {
      std::vector<Value> pa, pb;
      for (const Value& l : items(o->valAt(i))) {
        const bool win = l.get("s").isNum() && l.get("e").isNum();
        const double s = win ? num(l.get("s")) : 0, e = win ? num(l.get("e")) : full;
        if (s < at - 1e-6) pa.push_back(win ? with(l, "e", N(std::min(e, at))) : l);
        if (e > at + 1e-6) {
          std::vector<Value> ps;
          for (const Value& q : items(l.get("pts"))) ps.push_back(with(q, "b", N(num(q.get("b")) - at)));
          Value n = with(with(l, "id", Str("L" + fm::edits::newId())), "pts", fm::makeArr(std::move(ps)));
          if (win) n = with(with(n, "s", N(std::max(s, at) - at)), "e", N(e - at));
          pb.push_back(n);
        }
      }
      if (!pa.empty()) la.set(o->keyAt(i), fm::makeArr(std::move(pa)));
      if (!pb.empty()) lb.set(o->keyAt(i), fm::makeArr(std::move(pb)));
    }
    a = with(a, "envL", la.build());
    b = with(b, "envL", lb.build());
  }
}

// a copy of a clip is open, and tied to the other copies, not to where they came from
Value copied(Value c, std::map<std::string, std::string>& ties) {
  c = without(c, "lock");
  if (const std::string q = text(c.get("tie")); !q.empty()) {
    std::string& n = ties[q];
    if (n.empty()) n = "tie" + fm::edits::newId();
    c = with(c, "tie", Str(n));
  }
  return c;
}

// a clip's notes moved by d beats in clip time (off changes keep notes where they sound)
bool isMidi(const Value& c) { return c.get("notes").isArr(); }

std::string rid() { return fm::edits::newId(); }
}  // namespace

Value pointsValue(const std::vector<Pt>& pts) { return ptsValue(pts); }
void cutClipValue(const Value& c, double loc, Value& a, Value& b) {
  const double len = num(c.get("len"), 4);
  a = unchained(c);
  b = a;
  b = with(b, "id", Str(rid()));
  b = with(b, "start", N(num(c.get("start")) + loc));
  b = with(b, "len", N(len - loc));
  b = with(b, "off", N(num(c.get("off")) + loc));
  a = with(a, "len", N(loc));
  if (!isMidi(c)) {
    a = with(with(a, "fo", N(0)), "fi", N(std::min(num(c.get("fi")), loc)));
    b = with(with(b, "fi", N(0)), "fo", N(std::min(num(c.get("fo")), len - loc)));
  }
  splitEnv(a, b, loc);
}

fm::Tx Song::tx(const char* label, bool live) {
  if (fAmend) { fAmend = false; return fStore.amend(); }  // amendNext(): one undo step over several edits (stems as tracks)
  if (live && fLive) return fStore.amend();
  return fStore.begin(label);
}
bool Song::done(fm::Tx& t, bool live) {
  shareWarp(t);    // clips warped together, repeats (song/warp_group.cpp)
  shareLinked(t);  // linked clips follow (song/links.cpp)
  bool ok = t.commit();
  if (live) fLive = true;
  return ok;
}

bool Song::setTrackValue(int track, const char* key, double v, bool live) {
  if (track < 0 || track >= (int)tracks.size()) return false;
  return setTrackValues({{track, v}}, key, {}, live);
}

bool Song::setTrackValues(const std::vector<std::pair<int, double>>& v, const char* key, const std::vector<std::string>& lanesOff, bool live) {
  const std::string k = key;
  fm::Tx t = tx(k == "vol" ? "Volume" : "Pan", live);
  for (const auto& [i, x] : v) {
    if (i < 0 || i >= (int)tracks.size()) continue;
    const Value n = N(std::round(x * 1e4) / 1e4);
    if (k == "panl" || k == "panr") {
      const Value s = shown().get("tracks").at((size_t)i).get("split");
      putMix(t, i, "split", with(s.isObj() ? s : fm::emptyObj(), k == "panl" ? "l" : "r", n));
    } else putMix(t, i, key, n);
  }
  if (!lanesOff.empty()) {
    Value O = t.root().get("pautoOff").isObj() ? t.root().get("pautoOff") : fm::emptyObj();
    for (const std::string& id : lanesOff) O = fm::objWith(O, K(id.c_str()), Value::boolean(true));
    t.set(rootKey("pautoOff"), O);
  }
  return done(t, live);
}

bool Song::setTrackFlags(const std::vector<std::pair<int, bool>>& v, const char* key, const char* label, bool live) {
  fm::Tx t = tx(label, live);
  for (const auto& [i, on] : v)
    if (i >= 0 && i < (int)tracks.size()) putMix(t, i, key, Value::boolean(on));
  return done(t, live);
}

int Song::trackIndex(const std::string& id) const {
  for (size_t i = 0; i < tracks.size(); ++i) if (tracks[i].id == id) return (int)i;
  return -1;
}
bool Song::findClip(const std::string& id, int& t, int& c) const {
  for (size_t i = 0; i < tracks.size(); ++i)
    for (size_t j = 0; j < tracks[i].clips.size(); ++j)
      if (tracks[i].clips[j].id == id) { t = (int)i; c = (int)j; return true; }
  return false;
}

// ---------------------------------------------------------------------------------------------------- clips

bool Song::moveClips(const std::vector<ClipMove>& m, bool copy, bool live, std::vector<std::string>* newIds) {
  if (m.empty()) return false;
  if (!copy && std::all_of(m.begin(), m.end(), [&](const ClipMove& q) { return held(q.id); })) { if (!live && onHeld) onHeld(); return false; }
  carryFrom(live);
  bool some = false;  // a locked clip among them stays
  std::map<std::string, std::string> ties;
  fm::Tx t = tx(copy ? "Copy clips" : "Move clips", live);
  const Value& R = t.root();
  Value T = R.get("tracks");
  std::vector<std::vector<Value>> cl(T.size());
  for (size_t i = 0; i < T.size(); ++i) cl[i] = items(T.at(i).get("clips"));
  std::vector<bool> touched(T.size(), false);
  for (const ClipMove& mv : m) {
    int ti = -1, ci = -1;
    for (size_t i = 0; i < cl.size() && ti < 0; ++i)
      for (size_t j = 0; j < cl[i].size(); ++j)
        if (text(cl[i][j].get("id")) == mv.id) { ti = (int)i; ci = (int)j; break; }
    if (ti < 0) continue;
    if (!copy && held(mv.id)) { some = true; continue; }
    int to = mv.track >= 0 && mv.track < (int)cl.size() ? mv.track : ti;
    Value c = with(cl[ti][ci], "start", N(std::max(0.0, mv.start)));
    if (copy) {
      std::string nid = rid();
      c = copied(with(c, "id", Str(nid)), ties);
      fCarryOf[nid] = mv.id;
      if (newIds) newIds->push_back(nid);
    } else {
      cl[ti].erase(cl[ti].begin() + ci);
      touched[ti] = true;
    }
    cl[to].push_back(c);
    touched[to] = true;
  }
  for (size_t i = 0; i < cl.size(); ++i)
    if (touched[i]) t.set(clipsP((int)i), fm::makeArr(std::vector<Value>(cl[i])));
  carryLanes(t, live);
  if (some && !live && onHeld) onHeld();
  return done(t, live);
}

bool Song::dropClips(const std::vector<std::string>& ids, int mode) {
  if (mode < 1 || mode > 3 || ids.empty()) return false;
  constexpr double kE = 1e-6;
  auto start = [](const Value& c) { return num(c.get("start")); };
  auto len = [](const Value& c) { return num(c.get("len"), 4); };
  auto end = [&](const Value& c) { return start(c) + len(c); };
  auto byStart = [&](const Value& a, const Value& b) { return start(a) < start(b); };
  carryFrom(true);
  fm::Tx t = tx("Move clips", true);
  const Value T = t.root().get("tracks");
  bool any = false;
  for (size_t i = 0; i < T.size(); ++i) {
    std::vector<Value> mine, rest, locked;
    for (Value c : items(T.at(i).get("clips"))) (std::find(ids.begin(), ids.end(), text(c.get("id"))) != ids.end() ? mine : held(text(c.get("id"))) ? locked : rest).push_back(c);
    if (mine.empty() || rest.empty()) continue;
    std::sort(mine.begin(), mine.end(), byStart);
    bool ch = false;
    if (mode == 3) {
      std::sort(rest.begin(), rest.end(), byStart);
      for (Value& c : mine) {
        double e = -1;  // the end of the last clip before this one
        for (const Value& k : rest) if (start(k) < start(c) - kE) e = std::max(e, end(k));
        if (e >= 0 && std::fabs(e - start(c)) > kE) { c = with(c, "start", N(e)); ch = true; }
        double cur = end(c);
        for (Value& k : rest) {
          if (start(k) < start(c) - kE) continue;
          if (start(k) < cur - kE) { k = with(k, "start", N(cur)); ch = true; }
          cur = std::max(cur, end(k));
        }
      }
    } else {
      for (Value& c : mine) {
        const double a = start(c), e = end(c);
        std::vector<Value> out;
        for (Value k : rest) {
          const double ks = start(k), ke = end(k);
          if (ke <= a + kE || ks >= e - kE) { out.push_back(k); continue; }
          ch = true;
          if (mode == 2 && !isMidi(c) && !isMidi(k)) {
            if (ks < a && ke <= e + kE) {
              k = with(with(k, "fo", N(ke - a)), "foc", N(0.5));
              c = with(with(c, "fi", N(ke - a)), "fic", N(0.5));
              out.push_back(k);
              continue;
            }
            if (ks > a && ke >= e - kE) {
              k = with(with(k, "fi", N(e - ks)), "fic", N(0.5));
              c = with(with(c, "fo", N(e - ks)), "foc", N(0.5));
              out.push_back(k);
              continue;
            }
          }
          // what sticks out before and after the dropped clip stays
          const Value whole = unchained(k);
          const double fi = num(k.get("fi")), fo = num(k.get("fo"));
          const bool left = ks < a - 0.01, right = ke > e + 0.01;
          Value l = whole, r = with(with(with(whole, "start", N(e)), "len", N(ke - e)), "off", N(num(k.get("off")) + e - ks));
          if (left) {
            Value gone = whole;
            splitEnv(l, gone, a - ks);
            l = with(l, "len", N(a - ks));
            if (!isMidi(k)) l = with(with(l, "fo", N(0)), "fi", N(std::min(fi, a - ks)));
            out.push_back(l);
          }
          if (right) {
            Value gone = whole;
            splitEnv(gone, r, e - ks);
            if (left) r = with(r, "id", Str(rid()));
            if (!isMidi(k)) r = with(with(r, "fi", N(0)), "fo", N(std::min(fo, ke - e)));
            out.push_back(r);
          }
        }
        rest = std::move(out);
      }
    }
    if (!ch) continue;
    rest.insert(rest.end(), locked.begin(), locked.end());  // under a dropped clip they stay whole
    rest.insert(rest.end(), mine.begin(), mine.end());
    t.set(clipsP((int)i), fm::makeArr(std::move(rest)));
    any = true;
  }
  if (!any) return false;
  carryLanes(t, true);
  return done(t, true);
}
// a recording without warp plays at its own speed, whatever the tempo does
// where the recording ends, in beats of the clip's content: a warped one ends on its last marker
static double contentEnd(const Value& c, double bpm) {
  if (fm::scene::truthy(c.get("warp").get("on")))
    if (const std::vector<WarpPt> w = Song::warpPts(c.get("warp")); w.size() > 1) return w.back().b;
  return num(c.get("dur")) * bpm / 60;
}
static bool runsFree(const Value& c) { return !isMidi(c) && !fm::scene::truthy(c.get("warp").get("on")); }
fm::Value clipEnvMoved(fm::Value clip, const std::function<double(double)>& f) { return mapEnv(std::move(clip), f); }
bool clipRunsFree(const Value& c) { return runsFree(c); }

// Without warp the offset counts beats of the first tempo, with warp the song's: the clip keeps its place in the recording.
Value Song::warpSwitched(const Value& a, Value b, const TempoMap& tempo) {
  if (!tempo.on() || isMidi(a) || isMidi(b) || runsFree(a) == runsFree(b)) return b;
  const double off = num(b.get("off")), s = num(b.get("start"));
  if (std::fabs(off - num(a.get("off"))) > 1e-9 || off <= 0) return b;  // the edit placed it itself
  return with(b, "off", N(runsFree(a) ? s - tempo.unline(tempo.line(s) - off) : tempo.line(s) - tempo.line(s - off)));
}
double Song::recStart(const Clip& c) const {
  return tempo.on() && !c.midi && !c.warpOn ? tempo.unline(tempo.line(c.start) - c.off) : c.start - c.off;
}
double Song::offSec(const Clip& c) const { return tempo.on() && c.warpOn ? tempo.span(c.start - c.off, c.start) : c.off * 60 / bpm; }
std::vector<WarpPt> Song::plainWarp(const Clip& c) const {
  if (!tempo.on()) return {{0, 0}, {c.dur, c.dur * bpm / 60}};
  const double og = recStart(c), s0 = tempo.secOf(og), end = tempo.beatOf(s0 + c.dur);
  std::vector<WarpPt> w{{0, 0}};
  auto put = [&](double b) { if (b > og + w.back().b + 0.01 && b < end - 0.01) w.push_back({tempo.secOf(b) - s0, b - og}); };
  for (size_t i = 0; i < tempo.pts.size(); ++i) {  // a marker on every change, and on every beat of a glide
    put(tempo.pts[i].b);
    if (tempo.pts[i].ramp && i + 1 < tempo.pts.size())
      for (double b = std::floor(std::max(tempo.pts[i].b, og)) + 1; b < std::min(end, tempo.pts[i + 1].b); ++b) put(b);
  }
  w.push_back({c.dur, end - og});
  return w;
}

// a clip value with its edges somewhere else: audio stays inside its recording
Value Song::edged(Value c, double start, double len, bool keepEnd) const {
  const double s0 = num(c.get("start")), off = num(c.get("off")), end = start + len;
  start = std::max(0.0, start);
  const bool own = runsFree(c);  // tempo changes: its offset and length count beats of the first tempo
  double noff = off + (own ? tempo.line(start) - tempo.line(s0) : start - s0);
  if (!isMidi(c) && noff < 0) {  // audio cannot start before its recording
    noff = 0;
    start = own && tempo.on() ? tempo.unline(tempo.line(s0) - off) : s0 - off;
  }
  if (keepEnd) len = end - start;
  len = std::max(1 / 16.0, len);
  if (!isMidi(c)) {  // nor end after it
    const double full = contentEnd(c, bpm);
    if (full > 0) len = std::min(len, own && tempo.on() ? tempo.unline(tempo.line(start) + full - noff) - start : full - noff);
  }
  if (const double d = start - s0; std::fabs(d) > 1e-9) c = mapEnv(c, [d](double b) { return b - d; });  // the envelopes stay where they are in the song
  return with(with(with(c, "start", N(start)), "len", N(len)), "off", N(noff));
}
bool Song::setClipEdges(const std::string& id, double start, double len, bool live) {
  int ti, ci;
  if (!findClip(id, ti, ci)) return false;
  if (tracks[(size_t)ti].clips[(size_t)ci].held) { if (!live && onHeld) onHeld(); return false; }
  fm::Tx t = tx("Resize clip", live);
  Value c = edged(t.root().get("tracks").at(ti).get("clips").at(ci), start, len);
  if (c.find("rg") && !live) c = unchained(c);  // a resized repeat leaves its chain
  t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("clips")), Seg::idx((uint32_t)ci)}, c);
  return done(t, live);
}

bool Song::openSlip(const std::vector<std::string>& ids, Slip& s, bool chains) const {
  s = Slip();
  std::set<std::string> in;
  for (const std::string& id : freeOf(ids))
    for (const std::string& q : chains ? chainOf(id) : std::vector<std::string>{id}) in.insert(q);
  struct Room { double lo = -1e9, hi = 1e9; int n = 0, all = 0; };
  std::map<std::string, Room> room;  // the repeats of a clip have one
  auto keyOf = [](const Value& c) { const std::string g = text(c.get("rg")); return g.empty() ? "c" + text(c.get("id")) : "r" + g; };
  std::vector<std::pair<std::string, Value>> L;
  for (const Track& t : tracks)
    for (const Clip& k : t.clips) {
      const Value c = clipValue(k.id);
      Room& r = room[keyOf(c)];
      ++r.all;
      if (!in.count(k.id)) continue;
      ++r.n;
      L.push_back({k.id, c});
      if (isMidi(c)) continue;
      double full = contentEnd(c, bpm);
      if (full <= 0)
        if (const auto p = peaks.find(k.buf); p != peaks.end() && p->second.sr > 0) full = (double)p->second.frames / p->second.sr * bpm / 60;
      const double off = num(c.get("off")), len = num(c.get("len"), 4), at = num(c.get("start"));
      double hi = off, lo = full > 0 ? off + len - full : -1e9;
      if (tempo.on() && runsFree(c)) {  // its offset counts beats of the first tempo
        const double p = tempo.unline(tempo.line(at) - off);
        hi = at - p;
        if (full > 0) lo = tempo.unline(tempo.line(at + len) - full) - p;
      }
      r.lo = std::max(r.lo, std::min(0.0, lo));
      r.hi = std::min(r.hi, std::max(0.0, hi));
    }
  std::map<std::string, std::string> own;  // repeats that move without the rest of their chain are a chain of their own
  for (const auto& [id, v] : L) {
    const std::string key = keyOf(v);
    const Room& r = room[key];
    if (r.hi - r.lo < 1e-6) continue;  // it plays its whole recording
    s.least = std::max(s.least, r.lo);
    s.most = std::min(s.most, r.hi);
    Value c = v;
    if (r.n < r.all) {
      if (r.n < 2) c = unchained(c);
      else {
        std::string& g = own[key];
        if (g.empty()) g = "rg" + rid();
        c = with(c, "rg", Str(g));
      }
    }
    s.was.push_back({id, v});
    s.from.push_back({id, c});
  }
  return !s.from.empty();
}

bool Song::slipClips(const Slip& s, double d, bool live) {
  d = std::clamp(d, s.least, s.most);
  const bool same = std::fabs(d) < 1e-9;
  fm::Tx t = tx("Slip clips", live);
  bool any = false;
  for (const auto& [id, v] : same ? s.was : s.from) {
    int ti, ci;
    if (!findClip(id, ti, ci)) continue;
    Value c = v;
    if (!same) {
      const double off = num(c.get("off")), at = num(c.get("start"));
      double to = off - d;
      if (tempo.on() && runsFree(c)) to = tempo.line(at) - tempo.line(tempo.unline(tempo.line(at) - off) + d);
      if (!isMidi(c)) to = std::max(0.0, to);
      c = with(mapEnv(c, [d](double b) { return b + d; }), "off", N(std::round(to * 1e6) / 1e6));  // its envelopes move with what they shape
      if (c.get("rgO").isNum()) c = with(c, "rgO", N(std::round((num(c.get("rgO")) + to - off) * 1e6) / 1e6));
    }
    t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("clips")), Seg::idx((uint32_t)ci)}, c);
    any = true;
  }
  return any && done(t, live);
}

std::vector<std::string> Song::chainOf(const std::string& id) const {
  int ti, ci;
  if (!findClip(id, ti, ci)) return {};
  const Clip& c = tracks[(size_t)ti].clips[(size_t)ci];
  if (c.chain < 0) return {id};
  std::vector<std::string> o((size_t)c.repN);
  for (const Clip& k : tracks[(size_t)ti].clips) if (k.chain == c.chain) o[(size_t)k.repI] = k.id;
  return o;
}

bool Song::openRepeats(const std::string& id, Repeats& r) const {
  int ti, ci;
  if (!findClip(id, ti, ci)) return false;
  if (held(id)) { if (onHeld) onHeld(); return false; }
  r = Repeats();
  r.track = ti;
  r.ids = chainOf(id);
  r.n = (int)r.ids.size();
  const Value c = clipValue(id);
  const double off = num(c.get("off"));
  const bool chained = r.n > 1 && num(c.get("rgL")) > 0;
  r.l = std::max(1 / 16.0, chained ? num(c.get("rgL")) : num(c.get("len"), 4));
  // the content offset of a whole repeat; songs from before rgO: any whole repeat has it
  r.o = off;
  if (chained) {
    if (c.get("rgO").isNum()) r.o = num(c.get("rgO"));
    else for (const std::string& q : r.ids) if (const Value v = clipValue(q); std::fabs(num(v.get("len")) - r.l) < 1e-6) { r.o = num(v.get("off")); break; }
  }
  r.p = num(c.get("start")) - (off - r.o);
  // the template: a whole repeat, or the longest one
  double best = -1;
  for (const std::string& q : r.ids) {
    const Value v = clipValue(q);
    const double len = num(v.get("len"), 4) + (std::fabs(num(v.get("off")) - r.o) < 1e-6 ? 1e-3 : 0);
    if (len > best + 1e-9) { best = len; r.tmpl = v; }
    if (r.link.empty()) r.link = text(v.get("link"));
  }
  if (const double d = num(r.tmpl.get("off")) - r.o; std::fabs(d) > 1e-9) r.tmpl = mapEnv(r.tmpl, [d](double b) { return b + d; });
  const Value first = clipValue(r.ids.front()), last = clipValue(r.ids.back());
  r.a = num(first.get("start"));
  r.b = num(last.get("start")) + num(last.get("len"), 4);
  r.fi = num(first.get("fi"));
  r.fo = num(last.get("fo"));
  r.rg = chained ? text(c.get("rg")) : "rg" + rid();
  return true;
}

bool Song::layRepeats(Repeats& r, double a, double b, bool live, const char* name) {
  if (r.track < 0 || r.track >= (int)tracks.size()) return false;
  a = std::max(0.0, a);
  b = std::max(b, a + .25);
  struct Seg { double s, e, u; };
  std::vector<Seg> segs;
  for (double k = std::floor((a - r.p) / r.l + 1e-9); segs.size() < 512; ++k) {
    const double u = r.p + k * r.l, s = std::max(a, u), e = std::min(b, u + r.l);
    if (u >= b - 1e-9) break;
    if (e - s > 1e-6) segs.push_back({s, e, u});
  }
  if (segs.empty()) return false;
  if (r.link.empty()) r.link = "lk" + rid();
  fm::Tx t = tx(name, live);
  std::vector<Value> cl;
  for (const Value& c : items(t.root().get("tracks").at(r.track).get("clips")))
    if (std::find(r.ids.begin(), r.ids.end(), text(c.get("id"))) == r.ids.end()) cl.push_back(c);
  while (r.ids.size() < segs.size()) r.ids.push_back(rid());
  auto round6 = [](double v) { return N(std::round(v * 1e6) / 1e6); };
  const bool many = segs.size() > 1;
  for (size_t i = 0; i < segs.size(); ++i) {
    const Seg& g = segs[i];
    const double sh = g.s - g.u, len = g.e - g.s;
    Value c = sh > 1e-9 ? mapEnv(r.tmpl, [sh](double x) { return x - sh; }) : r.tmpl;
    c = with(with(with(with(c, "id", Str(r.ids[i])), "start", round6(g.s)), "len", round6(len)), "off", round6(r.o + sh));
    if (!isMidi(c) || c.find("fi") || c.find("fo")) c = with(with(c, "fi", N(i ? 0 : std::min(r.fi, len))), "fo", N(i + 1 < segs.size() ? 0 : std::min(r.fo, len)));
    // every repeat shares its content with the others (c.link), so an edit in one shows in all
    if (many) c = with(with(with(with(c, "rg", Str(r.rg)), "rgL", N(r.l)), "rgO", N(r.o)), "link", Str(r.link));
    else {
      c = unchained(c);
      if (!r.tmpl.find("rg") && !r.tmpl.find("link")) c = without(c, "link");
    }
    cl.push_back(c);
  }
  r.n = (int)segs.size();
  t.set(clipsP(r.track), fm::makeArr(std::move(cl)));
  return done(t, live);
}

bool Song::resizeRepeats(const Repeats& from, Repeats& r, double len, bool left, bool live) {
  const double n = (from.b - from.a) / from.l;
  if (!(n > 0)) return false;
  len = std::max(1 / 16.0, len);
  if (left) len = std::min(len, from.b / n);  // not past the song start
  double o = from.o + (left ? from.l - len : 0);
  if (!isMidi(from.tmpl)) {  // audio neither starts before its recording nor ends after it
    if (o < 0) { len = from.l + from.o; o = 0; }
    const double full = contentEnd(from.tmpl, bpm);
    if (full > 0) len = std::min(len, (runsFree(from.tmpl) && tempo.on() ? tempo.unline(tempo.line(from.a) + full - o) - from.a : full - o));
    if (len < 1 / 16.0) return false;
  }
  const double cut = (from.a - from.p) * len / from.l;  // a cut first repeat keeps its share
  const double a = left ? from.b - n * len : from.a, b = left ? from.b : from.a + n * len, d = o - from.o;
  r.l = len;
  r.o = o;
  r.p = a - cut;
  r.tmpl = std::fabs(d) > 1e-9 ? mapEnv(from.tmpl, [d](double x) { return x - d; }) : from.tmpl;
  return layRepeats(r, a, b, live, "Resize clip");
}

bool Song::repeatClip(const std::string& id, double end, bool live) {
  Repeats r;
  return openRepeats(id, r) && layRepeats(r, r.a, end, live);
}

bool Song::unlockRepeat(const std::string& id) {
  if (chainOf(id).size() < 2) return false;
  return editClip(id, "Make this repeat a single clip", [](Value& v) {
    for (const char* k : {"rg", "rgL", "rgO", "link"}) v = without(v, k);
    return true;
  });
}

bool Song::setFades(const std::string& id, double fi, double fo, bool live) {
  int ti, ci;
  if (!findClip(id, ti, ci)) return false;
  if (tracks[(size_t)ti].clips[(size_t)ci].held) { if (!live && onHeld) onHeld(); return false; }
  fm::Tx t = tx("Fade", live);
  Value c = t.root().get("tracks").at(ti).get("clips").at(ci);
  double len = num(c.get("len"), 4);
  fi = std::clamp(fi, 0.0, len);
  fo = std::clamp(fo, 0.0, len - fi);
  c = with(with(c, "fi", N(fi)), "fo", N(fo));
  t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("clips")), Seg::idx((uint32_t)ci)}, c);
  return done(t, live);
}

void cutClipBy(const Value& c, double loc, Value& a, Value& b, const TempoMap& tempo) {
  const double len = num(c.get("len"), 4);
  a = unchained(c);
  b = with(with(with(with(a, "id", Str(rid())), "start", N(num(c.get("start")) + loc)), "len", N(len - loc)), "off", N(num(c.get("off")) + loc));
  a = with(a, "len", N(loc));
  if (!isMidi(c)) {
    a = with(with(a, "fo", N(0)), "fi", N(std::min(num(c.get("fi")), loc)));
    b = with(with(b, "fi", N(0)), "fo", N(std::min(num(c.get("fo")), len - loc)));
  }
  if (tempo.on() && runsFree(c)) {
    const double s = num(c.get("start"));
    b = with(b, "off", N(num(c.get("off")) + tempo.line(s + loc) - tempo.line(s)));
  }
  splitEnv(a, b, loc);
}
bool Song::cutClip(const Value& c, double at, Value& a, Value& b, const TempoMap& tempo) {
  const double loc = at - num(c.get("start"));
  if (loc <= 0.01 || loc >= num(c.get("len"), 4) - 0.01) return false;
  cutClipBy(c, loc, a, b, tempo);
  return true;
}

std::string Song::clipsToNewTrack(const std::vector<std::string>& ids, int row, bool live) {
  int src, ci;
  if (ids.empty() || !findClip(ids[0], src, ci)) return "";
  carryFrom(live);
  const bool midi = tracks[src].clips[ci].midi;
  fm::Tx t = tx("New track", live);
  Value T = t.root().get("tracks");
  const Value S0 = T.at(src);
  const std::set<std::string> want(ids.begin(), ids.end());
  std::vector<Value> out = items(T), moved;
  for (Value& tr : out) {
    std::vector<Value> keep;
    bool hit = false;
    for (const Value& c : items(tr.get("clips"))) {
      if (want.count(text(c.get("id")))) { moved.push_back(c); hit = true; }
      else keep.push_back(c);
    }
    if (hit) tr = with(tr, "clips", fm::makeArr(std::move(keep)));
  }
  int audio = 1;
  for (const Track& tr : tracks) audio += tr.kind == "audio";
  const std::string name = midi ? tracks[src].name + " 2" : "Audio " + std::to_string(audio);
  fm::ObjBuilder b;
  b.set(K("id"), Str("t" + rid()));
  b.set(K("kind"), Str(midi ? "inst" : "audio"));
  b.set(K("name"), Str(name));
  b.set(K("color"), S0.get("color"));
  b.set(K("vol"), N(0.8));
  b.set(K("pan"), N(0));
  b.set(K("mute"), Value::boolean(false));
  b.set(K("solo"), Value::boolean(false));
  b.set(K("fx"), fm::makeArr({}));
  if (midi && S0.get("inst").isObj()) b.set(K("inst"), S0.get("inst"));
  row = std::clamp(row, 0, (int)out.size());
  if (row > 0 && row < (int)out.size()) {  // between tracks it joins the group it lands in; at the end it stands alone
    const Value& prev = out[row - 1];
    const std::string g = text(prev.get("kind")) == "group" ? text(prev.get("id")) : text(prev.get("grp"));
    if (!g.empty()) b.set(K("grp"), Str(g));
  }
  b.set(K("clips"), fm::makeArr(std::move(moved)));
  out.insert(out.begin() + row, b.build());
  t.set({Seg::key(K("tracks"))}, fm::makeArr(std::move(out)));
  carryLanes(t, live);
  return done(t, live) ? name : "";
}

bool Song::setFadeCurve(const std::string& id, bool in, double curve, bool live) {
  int ti, ci;
  if (!findClip(id, ti, ci)) return false;
  if (tracks[(size_t)ti].clips[(size_t)ci].held) { if (!live && onHeld) onHeld(); return false; }
  fm::Tx t = tx("Fade curve", live);
  Value c = t.root().get("tracks").at(ti).get("clips").at(ci);
  c = with(without(c, in ? "fis" : "fos"), in ? "fic" : "foc", N(std::round(std::clamp(curve, -1.0, 1.0) * 100) / 100));
  t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("clips")), Seg::idx((uint32_t)ci)}, c);
  return done(t, live);
}

std::vector<Value> Song::partsOf(const Value& c, const std::vector<std::pair<double, double>>& parts, const TempoMap& tempo) {
  const double s = num(c.get("start")), off = num(c.get("off")), len = num(c.get("len"), 4), fi = num(c.get("fi")), fo = num(c.get("fo"));
  std::vector<Value> out;
  Value rest = unchained(c);
  double done = 0;  // how much of the clip was cut off the front of rest
  for (const auto& [from, to] : parts) {
    const double a = std::clamp(from, done, len), b = std::clamp(to, a, len);
    if (b - a < 1e-4) continue;
    auto cut = [&](double at) { Value x = with(rest, "len", N(at - done)); rest = with(rest, "len", N(len - at)); splitEnv(x, rest, at - done); return x; };
    if (a > done + 1e-9) { cut(a); done = a; }
    Value k = b < len - 1e-9 ? cut(b) : rest;
    done = b;
    k = with(with(k, "id", Str(out.empty() ? text(c.get("id")) : rid())), "start", N(s + a));
    k = with(with(k, "off", N(off + (runsFree(c) ? tempo.line(s + a) - tempo.line(s) : a))), "len", N(b - a));
    k = with(with(k, "fi", N(a <= 1e-9 ? std::min(fi, b - a) : 0)), "fo", N(b >= len - 1e-9 ? std::min(fo, b - a) : 0));
    out.push_back(k);
  }
  return out;
}

int Song::splitClips(const std::vector<std::string>& all, double at) {
  std::vector<std::string> under;  // only what the cut goes through: a locked clip elsewhere is nothing to tell
  for (const std::string& id : all) if (int a, b; findClip(id, a, b) && at > tracks[(size_t)a].clips[(size_t)b].start + 0.01 && at < tracks[(size_t)a].clips[(size_t)b].start + tracks[(size_t)a].clips[(size_t)b].len - 0.01) under.push_back(id);
  const std::vector<std::string> ids = freeOf(under);
  if (ids.empty()) return 0;
  fm::Tx t = fStore.begin("Split");
  Value T = t.root().get("tracks");
  int n = 0;
  for (size_t i = 0; i < T.size(); ++i) {
    std::vector<Value> cl = items(T.at(i).get("clips")), out;
    bool any = false;
    for (Value c : cl) {
      const bool pick = std::find(ids.begin(), ids.end(), text(c.get("id"))) != ids.end();
      Value a, b;
      if (!pick || !cutClip(c, at, a, b, tempo)) { out.push_back(c); continue; }
      out.push_back(a);
      out.push_back(b);
      any = true;
      ++n;
    }
    if (any) t.set(clipsP((int)i), fm::makeArr(std::move(out)));
  }
  if (!n) return 0;
  t.commit();
  return n;
}

bool Song::deleteClips(const std::vector<std::string>& all) {
  const std::vector<std::string> ids = freeOf(all);
  if (ids.empty()) return false;
  std::set<std::string> del;
  for (const std::string& id : ids) for (const std::string& q : chainOf(id)) del.insert(q);  // a repeated clip goes as one
  fm::Tx t = fStore.begin(ids.size() > 1 ? "Delete clips" : "Delete clip");
  Value T = t.root().get("tracks");
  bool any = false;
  for (size_t i = 0; i < T.size(); ++i) {
    std::vector<Value> cl = items(T.at(i).get("clips")), out;
    for (Value c : cl) {
      if (!del.count(text(c.get("id")))) out.push_back(c);
    }
    if (out.size() != cl.size()) { t.set(clipsP((int)i), fm::makeArr(std::move(out))); any = true; }
  }
  return any && t.commit();
}

std::vector<std::string> Song::duplicateClips(const std::vector<std::string>& ids) {
  std::vector<std::string> out;
  double a = 1e300, b = -1e300;
  for (const Track& tr : tracks)
    for (const Clip& c : tr.clips)
      if (std::find(ids.begin(), ids.end(), c.id) != ids.end()) { a = std::min(a, c.start); b = std::max(b, c.start + c.len); }
  if (a > b) return out;
  std::vector<ClipMove> m;
  for (const Track& tr : tracks)
    for (const Clip& c : tr.clips)
      if (std::find(ids.begin(), ids.end(), c.id) != ids.end()) m.push_back({c.id, c.start + (b - a), -1});
  // keep repeat chains apart from the originals: the copies get their own chain id
  moveClips(m, true, false, &out);
  fm::Tx t = fStore.amend();
  Value T = t.root().get("tracks");
  std::unordered_map<std::string, std::string> newRg;
  for (size_t i = 0; i < T.size(); ++i) {
    std::vector<Value> cl = items(T.at(i).get("clips"));
    bool ch = false;
    for (Value& c : cl)
      if (std::find(out.begin(), out.end(), text(c.get("id"))) != out.end() && c.find("rg")) {
        std::string& r = newRg[text(c.get("rg"))];
        if (r.empty()) r = "rg" + rid();
        c = with(c, "rg", Str(r));
        ch = true;
      }
    if (ch) t.set(clipsP((int)i), fm::makeArr(std::move(cl)));
  }
  t.commit();
  fStore.closeStep();
  return out;
}

bool Song::muteClips(const std::vector<std::string>& ids) {
  fm::Tx t = fStore.begin("Mute clips");
  Value T = t.root().get("tracks");
  bool any = false;
  for (size_t i = 0; i < T.size(); ++i) {
    std::vector<Value> cl = items(T.at(i).get("clips"));
    bool ch = false;
    for (Value& c : cl)
      if (std::find(ids.begin(), ids.end(), text(c.get("id"))) != ids.end()) { c = with(c, "mute", Value::boolean(!fm::scene::truthy(c.get("mute")))); ch = true; }
    if (ch) { t.set(clipsP((int)i), fm::makeArr(std::move(cl))); any = true; }
  }
  return any && t.commit();
}

bool Song::unchainClips(const std::vector<std::string>& ids) {
  fm::Tx t = fStore.begin("Make repeats separate clips");
  Value T = t.root().get("tracks");
  std::set<std::string> all;
  for (const std::string& id : ids) for (const std::string& q : chainOf(id)) all.insert(q);
  bool any = false;
  for (size_t i = 0; i < T.size(); ++i) {
    std::vector<Value> cl = items(T.at(i).get("clips"));
    bool ch = false;
    for (Value& c : cl)
      if (c.find("rg") && all.count(text(c.get("id")))) { c = unchained(c); ch = true; }
    if (ch) { t.set(clipsP((int)i), fm::makeArr(std::move(cl))); any = true; }
  }
  return any && t.commit();
}

std::vector<Value> Song::copyClips(const std::vector<std::string>& ids, double& first, int& firstTrack) const {
  std::vector<Value> out;
  first = 1e300;
  firstTrack = 1 << 30;
  Value T = value().get("tracks");
  for (size_t i = 0; i < T.size(); ++i) {
    Value cl = T.at(i).get("clips");
    for (size_t j = 0; j < cl.size(); ++j)
      if (std::find(ids.begin(), ids.end(), text(cl.at(j).get("id"))) != ids.end()) {
        out.push_back(with(withLanes(cl.at(j), tracks[i].id), "_t", N((double)i)));
        first = std::min(first, num(cl.at(j).get("start")));
        firstTrack = std::min(firstTrack, (int)i);
      }
  }
  return out;
}

std::vector<std::string> Song::pasteClips(const std::vector<Value>& clips, const std::vector<int>& dt, double at, int track) {
  std::vector<std::string> ids;
  if (clips.empty() || tracks.empty()) return ids;
  double first = 1e300;
  for (const Value& c : clips) first = std::min(first, num(c.get("start")));
  fm::Tx t = fStore.begin("Paste");
  Value T = t.root().get("tracks");
  std::vector<std::vector<Value>> cl(T.size());
  std::vector<bool> ch(T.size(), false);
  std::vector<PastedLanes> lanes;
  std::map<std::string, std::string> ties;
  std::unordered_map<std::string, std::string> newRg;
  for (size_t k = 0; k < clips.size(); ++k) {
    int ti = std::clamp(track + (k < dt.size() ? dt[k] : 0), 0, (int)T.size() - 1);
    if (!ch[ti]) { cl[ti] = items(T.at(ti).get("clips")); ch[ti] = true; }
    Value c = copied(without(without(clips[k], "_t"), "_a"), ties);
    if (clips[k].find("_a")) lanes.push_back({clips[k].get("_a"), text(T.at(ti).get("id")), at + num(c.get("start")) - first, num(c.get("len"), 4)});
    std::string id = rid();
    c = with(with(c, "id", Str(id)), "start", N(at + num(c.get("start")) - first));
    if (c.find("rg")) { std::string& r = newRg[text(c.get("rg"))]; if (r.empty()) r = "rg" + rid(); c = with(c, "rg", Str(r)); }
    cl[ti].push_back(c);
    ids.push_back(id);
  }
  for (size_t i = 0; i < cl.size(); ++i) if (ch[i]) t.set(clipsP((int)i), fm::makeArr(std::move(cl[i])));
  pasteLanes(t, lanes);
  t.commit();
  return ids;
}

bool Song::cropClips(const std::vector<std::string>& all, double a, double b) {
  if (!(b > a)) return false;
  const std::vector<std::string> ids = freeOf(all);
  fm::Tx t = fStore.begin("Crop");
  Value T = t.root().get("tracks");
  bool any = false;
  for (size_t i = 0; i < T.size(); ++i) {
    std::vector<Value> cl = items(T.at(i).get("clips")), out;
    bool ch = false;
    for (Value c : cl) {
      if (std::find(ids.begin(), ids.end(), text(c.get("id"))) == ids.end()) { out.push_back(c); continue; }
      double s = num(c.get("start")), e = s + num(c.get("len"), 4), ns = std::max(s, a), ne = std::min(e, b);
      ch = true;
      if (ne - ns < 1 / 64.0) continue;  // nothing of it inside the range
      c = with(with(with(c, "start", N(ns)), "len", N(ne - ns)), "off", N(num(c.get("off")) + ns - s));
      out.push_back(unchained(c));
    }
    if (ch) { t.set(clipsP((int)i), fm::makeArr(std::move(out))); any = true; }
  }
  return any && t.commit();
}

bool Song::splitAtHits(const std::string& id, double minGap) {
  int ti, ci;
  if (!findClip(id, ti, ci)) return false;
  const Clip& c = tracks[ti].clips[ci];
  auto pk = peaks.find(c.buf);
  if (c.midi || pk == peaks.end() || pk->second.n() < 4) return false;
  const Peaks& P = pk->second;
  const double bpb = (P.frames / P.sr / P.n()) * bpm / 60.0;  // beats per peak bin
  std::vector<double> cuts;
  double last = -1e9, env = 0;
  for (int i = (int)std::floor(c.off / bpb); i < P.n(); ++i) {
    double b = i * bpb - c.off;  // clip beat
    if (b >= c.len) break;
    double a = std::max(std::abs((double)P.mm[2 * i]), std::abs((double)P.mm[2 * i + 1])) / 32767.0;
    if (a > 0.12 && a > env * 2.2 && b - last >= minGap && b > 0.05) { cuts.push_back(c.start + b); last = b; }
    env = std::max(a, env * 0.85);
  }
  if (cuts.empty()) return false;
  std::string cur = id;
  for (double at : cuts) {
    splitClips({cur}, at);
    // the piece after the cut is the one to cut again: the clip on this track that starts at `at`
    for (const Clip& k : tracks[ti].clips) if (std::fabs(k.start - at) < 1e-6) cur = k.id;
  }
  return true;
}

// ---------------------------------------------------------------------------------------------------- tracks

namespace {
// a track and everything inside it (a group's members, nested), in list order
std::vector<int> block(const Value& T, int t) {
  std::vector<int> out{t};
  std::set<std::string> ids{text(T.at(t).get("id"))};
  for (bool grew = true; grew;) {
    grew = false;
    for (size_t i = 0; i < T.size(); ++i)
      if (!std::count(out.begin(), out.end(), (int)i) && ids.count(text(T.at(i).get("grp")))) { out.push_back((int)i); ids.insert(text(T.at(i).get("id"))); grew = true; }
  }
  std::sort(out.begin(), out.end());
  return out;
}
}  // namespace

bool Song::setFold(int track, bool fold) {
  if (track < 0 || track >= (int)tracks.size()) return false;
  fm::Tx t = fStore.begin(fold ? "Fold group" : "Unfold group");
  t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)track), Seg::key(K("fold"))}, Value::boolean(fold));
  return t.commit();
}

bool Song::moveTrack(int from, int to, const std::string& grp, bool live) {
  fm::Tx t = tx("Move track", live);
  Value T = t.root().get("tracks");
  if (from < 0 || from >= (int)T.size()) return false;
  std::vector<int> b = block(T, from);
  std::vector<Value> all = items(T), moving, rest;
  for (size_t i = 0; i < all.size(); ++i) (std::count(b.begin(), b.end(), (int)i) ? moving : rest).push_back(all[i]);
  // a group cannot go inside itself
  for (const Value& m : moving) if (!grp.empty() && text(m.get("id")) == grp) return false;
  // `to` counts in the full list; make it count in the rest
  int before = 0;
  for (int i = 0; i < to && i < (int)all.size(); ++i) if (!std::count(b.begin(), b.end(), i)) ++before;
  moving[0] = grp.empty() ? without(moving[0], "grp") : with(moving[0], "grp", Str(grp));
  rest.insert(rest.begin() + std::clamp(before, 0, (int)rest.size()), moving.begin(), moving.end());
  t.set(tracksP(), fm::makeArr(std::move(rest)));
  return done(t, live);
}

bool Song::clearOutput(int track, bool live) {
  if (track < 0 || track >= (int)tracks.size() || !trackValue(track).find("out")) return false;
  fm::Tx t = tx("Move track", live);
  t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)track)}, without(t.root().get("tracks").at(track), "out"));
  return done(t, live);
}

bool Song::archiveTrack(int track) {
  fm::Tx t = fStore.begin("Archive track");
  const Value& R = t.root();
  Value T = R.get("tracks");
  if (track < 0 || track >= (int)T.size()) return false;
  std::vector<int> b = block(T, track);
  std::set<std::string> ids;
  std::vector<Value> moved, rest;
  for (size_t i = 0; i < T.size(); ++i) {
    if (std::count(b.begin(), b.end(), (int)i)) { moved.push_back(T.at(i)); ids.insert(text(T.at(i).get("id"))); }
    else rest.push_back(T.at(i));
  }
  fm::ObjBuilder pa, pl, sends;
  Value PA = R.get("pauto"), PL = R.get("pautoL");
  Value newPA = PA, newPL = PL;
  const Value PT = R.get("pautoT");
  Value newPT = PT;
  fm::ObjBuilder pt;
  if (const fm::ObjRep* o = PA.obj())
    for (uint32_t i = 0; i < o->size(); ++i) {
      std::string k = fm::Keys::get().text(o->keyAt(i));
      for (const std::string& id : ids)
        if (k.rfind("t:" + id + ":", 0) == 0 || k.find(":" + id + ":") != std::string::npos) {
          pa.set(o->keyAt(i), o->valAt(i));
          newPA = fm::objWithout(newPA, o->keyAt(i));
          if (const Value* l = PT.find(o->keyAt(i))) { pt.set(o->keyAt(i), *l); newPT = fm::objWithout(newPT, o->keyAt(i)); }
          if (const Value* l = PL.find(o->keyAt(i))) { pl.set(o->keyAt(i), *l); newPL = fm::objWithout(newPL, o->keyAt(i)); }
          break;
        }
    }
  for (Value& m : rest) {  // sends into the archived tracks go with them
    Value S = m.get("sends");
    if (!S.isObj()) continue;
    fm::ObjBuilder kept;
    bool any = false;
    for (const std::string& id : ids)
      if (const Value* v = S.find(id)) { kept.set(K(id.c_str()), *v); S = fm::objWithout(S, K(id.c_str())); any = true; }
    if (any) { sends.set(K(text(m.get("id")).c_str()), kept.build()); m = with(m, "sends", S); }
  }
  fm::ObjBuilder e;
  e.set(K("id"), Str("arv" + rid()));
  e.set(K("at"), N((double)std::time(nullptr) * 1000));
  e.set(K("idx"), N(b[0]));
  e.set(K("tracks"), fm::makeArr(std::move(moved)));
  e.set(K("pauto"), pa.build());
  e.set(K("pautoL"), pl.build());
  e.set(K("pautoT"), pt.build());
  e.set(K("ses"), fm::emptyObj());
  e.set(K("sends"), sends.build());
  std::vector<Value> A = items(R.get("arch"));
  A.push_back(e.build());
  t.set(tracksP(), fm::makeArr(std::move(rest)));
  if (PA.isObj()) t.set(rootKey("pauto"), newPA);
  if (PL.isObj()) t.set(rootKey("pautoL"), newPL);
  t.set(rootKey("arch"), fm::makeArr(std::move(A)));
  if (PT.isObj() && !newPT.sameNode(PT)) t.set(rootKey("pautoT"), newPT);
  return t.commit();
}

bool Song::restoreArchive(const std::string& id) {
  fm::Tx t = fStore.begin("Bring back from the archive");
  const Value& R = t.root();
  std::vector<Value> A = items(R.get("arch"));
  auto it = std::find_if(A.begin(), A.end(), [&](const Value& e) { return text(e.get("id")) == id; });
  if (it == A.end()) return false;
  Value e = *it;
  A.erase(it);
  if (text(e.get("kind")) == "auto") {
    // automation: back on its track and lane (param lanes: points + label; clip lanes: per clip envelopes)
    std::string tid = text(e.get("tid")), k = text(e.get("k"));
    Value T = R.get("tracks");
    int ti = -1;
    for (size_t i = 0; i < T.size(); ++i) if (text(T.at(i).get("id")) == tid) ti = (int)i;
    if (ti < 0) return false;
    Value tr = T.at(ti);
    std::vector<Value> lanes = items(tr.get("lanes"));
    bool has = false;
    for (const Value& l : lanes) if (text(l) == k) has = true;
    if (!has) lanes.push_back(Str(k));
    tr = with(tr, "lanes", fm::makeArr(std::move(lanes)));
    if (k.rfind("p:", 0) == 0) {
      std::string pid = k.substr(2);
      Value PA = R.get("pauto").isObj() ? R.get("pauto") : fm::emptyObj();
      t.set(rootKey("pauto"), fm::objWith(PA, K(pid.c_str()), e.get("pts")));
      if (e.get("trim").isObj()) t.set(rootKey("pautoT"), fm::objWith(R.get("pautoT").isObj() ? R.get("pautoT") : fm::emptyObj(), K(pid.c_str()), e.get("trim")));
      if (e.get("lab").isStr()) { Value PL = R.get("pautoL").isObj() ? R.get("pautoL") : fm::emptyObj(); t.set(rootKey("pautoL"), fm::objWith(PL, K(pid.c_str()), e.get("lab"))); }
    } else {
      std::vector<Value> cl = items(tr.get("clips"));
      Value CL = e.get("cl");
      for (size_t q = 0; q < CL.size(); ++q)
        for (Value& c : cl)
          if (text(c.get("id")) == text(CL.at(q).get("cid"))) {
            for (const char* f : {"env", "envL"}) {
              Value v = CL.at(q).get(f);
              if (v.isNull()) continue;
              Value cur = c.get(f).isObj() ? c.get(f) : fm::emptyObj();
              c = with(c, f, fm::objWith(cur, K(k.c_str()), v));
            }
          }
      tr = with(tr, "clips", fm::makeArr(std::move(cl)));
    }
    t.set(trackP(ti), tr);
  } else {
    std::vector<Value> T = items(R.get("tracks")), back = items(e.get("tracks"));
    int at = std::clamp((int)num(e.get("idx")), 0, (int)T.size());
    T.insert(T.begin() + at, back.begin(), back.end());
    Value S = e.get("sends");
    for (Value& m : T)
      if (const Value* s = S.find(text(m.get("id")))) {
        Value cur = m.get("sends").isObj() ? m.get("sends") : fm::emptyObj();
        if (const fm::ObjRep* o = s->obj())
          for (uint32_t i = 0; i < o->size(); ++i) cur = fm::objWith(cur, o->keyAt(i), o->valAt(i));
        m = with(m, "sends", cur);
      }
    t.set(tracksP(), fm::makeArr(std::move(T)));
    for (const char* f : {"pauto", "pautoL", "pautoT"}) {
      if (!e.get(f).size() && std::string(f) == "pautoT") continue;
      Value cur = R.get(f).isObj() ? R.get(f) : fm::emptyObj();
      if (const fm::ObjRep* o = e.get(f).obj())
        for (uint32_t i = 0; i < o->size(); ++i) cur = fm::objWith(cur, o->keyAt(i), o->valAt(i));
      t.set(rootKey(f), cur);
    }
  }
  t.set(rootKey("arch"), fm::makeArr(std::move(A)));
  return t.commit();
}

bool Song::dropArchive(const std::string& id) {
  fm::Tx t = fStore.begin("Delete from the archive");
  std::vector<Value> A = items(t.root().get("arch"));
  size_t n = A.size();
  A.erase(std::remove_if(A.begin(), A.end(), [&](const Value& e) { return text(e.get("id")) == id; }), A.end());
  if (A.size() == n) return false;
  t.set(rootKey("arch"), fm::makeArr(std::move(A)));
  return t.commit();
}

bool Song::deleteTrack(int track) {
  fm::Tx t = fStore.begin("Delete track");
  const Value& R = t.root();
  Value T = R.get("tracks");
  if (track < 0 || track >= (int)T.size()) return false;
  std::vector<int> b = block(T, track);
  std::set<std::string> ids;
  std::vector<Value> rest;
  for (size_t i = 0; i < T.size(); ++i) {
    if (std::count(b.begin(), b.end(), (int)i)) ids.insert(text(T.at(i).get("id")));
    else rest.push_back(T.at(i));
  }
  for (Value& m : rest)
    if (m.get("sends").isObj())
      for (const std::string& id : ids) if (m.get("sends").find(id)) m = with(m, "sends", fm::objWithout(m.get("sends"), K(id.c_str())));
  for (const char* f : {"pauto", "pautoT"}) {
    const Value PA = R.get(f);
    const fm::ObjRep* o = PA.obj();
    if (!o) continue;
    Value np = PA;
    for (uint32_t i = 0; i < o->size(); ++i) {
      std::string k = fm::Keys::get().text(o->keyAt(i));
      for (const std::string& id : ids) if (pidUses(k, id)) { np = fm::objWithout(np, o->keyAt(i)); break; }
    }
    t.set(rootKey(f), np);
  }
  t.set(tracksP(), fm::makeArr(std::move(rest)));
  return t.commit();
}

// ---------------------------------------------------------------------------------------------------- lanes

bool Song::showLane(int track, const std::string& key, bool on) {
  if (track < 0 || track >= (int)tracks.size()) return false;
  fm::Tx t = tx(on ? "Show lane" : "Hide lane", false);
  Value tr = t.root().get("tracks").at(track);
  std::vector<Value> L = items(tr.get("lanes")), out;
  bool has = false;
  for (const Value& l : L) { if (text(l) == key) { has = true; if (on) out.push_back(l); } else out.push_back(l); }
  if (on && !has) out.push_back(Str(key));
  if (on == has) return false;
  t.set(trackP(track), with(tr, "lanes", fm::makeArr(std::move(out))));
  return t.commit();
}

std::vector<std::string> Song::drawnLanes(int track) const {
  std::vector<std::string> out;
  if (track < 0 || track >= (int)tracks.size()) return out;
  const Track& T = tracks[track];
  for (const Knob& k : knobsOf(value().get("tracks"), track)) {
    auto it = pauto.find(k.pid);
    if (it != pauto.end() && !it->second.empty()) out.push_back("p:" + k.pid);
    it = pauto.find(kLiveLane + k.pid);
    if (it != pauto.end() && !it->second.empty()) out.push_back("p:" + kLiveLane + k.pid);
  }
  for (const char* k : {"vol", "pan", "cut", "res"})
    for (const Clip& c : T.clips) {
      auto e = c.env.find(k);
      if (e != c.env.end() && !e->second.empty()) { out.push_back(k); break; }
    }
  return out;
}

bool Song::setLanes(int track, const std::vector<std::string>& keys) {
  if (track < 0 || track >= (int)tracks.size()) return false;
  fm::Tx t = fStore.begin(keys.empty() ? "Hide lanes" : "Show lanes");
  Value tr = t.root().get("tracks").at(track);
  std::vector<Value> L;
  for (const std::string& k : keys) L.push_back(Str(k));
  if (tr.get("lanes").size()) tr = with(tr, "lanesPrev", tr.get("lanes"));
  t.set(trackP(track), with(tr, "lanes", fm::makeArr(std::move(L))));
  return t.commit();
}

bool Song::setAllLanes(const std::map<std::string, std::vector<std::string>>& byId) {
  fm::Tx t = fStore.begin("Automation lanes");
  for (size_t i = 0; i < tracks.size(); ++i) {
    auto it = byId.find(tracks[i].id);
    if (it == byId.end()) continue;
    std::vector<Value> L;
    for (const std::string& k : it->second) L.push_back(Str(k));
    t.set(trackP((int)i), with(t.root().get("tracks").at(i), "lanes", fm::makeArr(std::move(L))));
  }
  return t.commit();
}

bool Song::toggleLanes(int track) {
  if (track < 0 || track >= (int)tracks.size()) return false;
  if (!tracks[track].lanes.empty()) return setLanes(track, {});
  std::vector<std::string> keys;
  const Value T = value().get("tracks");
  for (const Value& l : items(T.at(track).get("lanesPrev"))) {
    const std::string k = text(l);
    if (k == "vol" || k == "pan" || k == "cut" || k == "res" || k.rfind("tk:", 0) == 0 || (k.rfind("p:", 0) == 0 && findKnob(T, laneKnob(k.substr(2))))) keys.push_back(k);
  }
  if (keys.empty()) keys = drawnLanes(track);
  if (keys.empty()) keys.push_back("p:t:" + tracks[track].id + ":vol");
  return setLanes(track, keys);
}

bool Song::fxAB(int track, char act) {
  if (track < 0 || track >= (int)tracks.size()) return false;
  const Value now = value().get("tracks").at(track);
  Value AB = now.get("fxAB").isObj() ? now.get("fxAB") : fm::emptyObj();
  const std::string cur = text(AB.get("cur")) == "b" ? "b" : "a", other = cur == "a" ? "b" : "a";
  if (act != 'c' && cur[0] == act) return false;
  if (act == 'o' && AB.get(other).isNull()) return false;  // the other version is still the same as this one
  fm::Tx t = fStore.begin(act == 'c' ? "Copy devices to the other version" : act == 'o' ? "Take the devices of the other version" : act == 'a' ? "Devices A" : "Devices B");
  Value tr = now;
  if (act == 'c') {
    AB = fm::objWith(AB, K(other.c_str()), tr.get("fx"));
    AB = fm::objWith(AB, K("cur"), Str(cur));
  } else if (act == 'o') {
    tr = with(tr, "fx", AB.get(other));
  } else {
    AB = fm::objWith(AB, K(cur.c_str()), tr.get("fx"));
    if (!AB.get(other).isNull()) tr = with(tr, "fx", AB.get(other));  // else: starts as a copy of this one
    AB = fm::objWith(AB, K("cur"), Str(other));
  }
  t.set(trackP(track), with(tr, "fxAB", AB));
  return t.commit();
}

bool Song::clearAutomation(int track) {
  const std::vector<std::string> keys = drawnLanes(track);
  if (keys.empty()) return false;
  fm::Tx t = fStore.begin("Clear automation");
  const Value& R = t.root();
  std::vector<Value> cl = items(R.get("tracks").at(track).get("clips"));
  for (Value& c : cl)
    for (const char* f : {"env", "envL", "envOff"})  // the dots, their layers, their Bypass
      if (c.get(f).isObj()) c = with(c, f, fm::emptyObj());
  t.set(clipsP(track), fm::makeArr(std::move(cl)));
  for (const char* f : {"pauto", "pautoOff", "pautoT"}) {
    Value PA = R.get(f);
    if (!PA.isObj()) continue;
    for (const std::string& k : keys)
      if (k.rfind("p:", 0) == 0) PA = fm::objWithout(PA, K(k.c_str() + 2));
    t.set(rootKey(f), PA);
  }
  for (const std::string& k : keys) if (k.rfind("p:" + kLiveLane, 0) == 0) dropPartLanes(t, laneKnob(k.substr(2)));
  return t.commit();
}

const std::vector<Pt>* Song::lanePoints(int track, const std::string& key, const std::string& clipId) const {
  if (key.rfind("p:", 0) == 0) { auto it = pauto.find(key.substr(2)); return it == pauto.end() ? nullptr : &it->second; }
  int ti, ci;
  if (!findClip(clipId, ti, ci)) return nullptr;
  auto it = tracks[ti].clips[ci].env.find(key);
  return it == tracks[ti].clips[ci].env.end() ? nullptr : &it->second;
}

bool Song::setPoints(int track, const std::string& key, const std::string& clipId, std::vector<Pt> pts, bool live, const char* label) {
  std::stable_sort(pts.begin(), pts.end(), [](const Pt& a, const Pt& b) { return a.b < b.b; });
  if (key.rfind("p:" + kLiveLane, 0) == 0) return setPartLanes(laneKnob(key.substr(2)), pts, label, live);
  fm::Tx t = tx(label, live);
  const Value& R = t.root();
  if (key.rfind("p:", 0) == 0) {
    std::string id = key.substr(2);
    Value PA = R.get("pauto").isObj() ? R.get("pauto") : fm::emptyObj();
    if (R.get("pauto").isObj()) t.set({Seg::key(K("pauto")), Seg::key(K(id.c_str()))}, ptsValue(pts));  // only this lane in the history
    else t.set(rootKey("pauto"), fm::objWith(PA, K(id.c_str()), ptsValue(pts)));
    if (const Value PT = R.get("pautoT"); pts.empty() && PT.isObj() && PT.find(id)) t.set(rootKey("pautoT"), fm::objWithout(PT, K(id.c_str())));
    if (track >= 0 && track < (int)tracks.size()) {
      Value PL = R.get("pautoL").isObj() ? R.get("pautoL") : fm::emptyObj();
      if (!PL.find(id)) {
        const Knob kn = findKnob(R.get("tracks"), id);
        std::string lab = tracks[track].name + " · " + (kn ? kn.name() : id);
        t.set(rootKey("pautoL"), fm::objWith(PL, K(id.c_str()), Str(lab)));
      }
    }
    return done(t, live);
  }
  int ti, ci;
  if (!findClip(clipId, ti, ci)) return false;
  Value c = R.get("tracks").at(ti).get("clips").at(ci);
  c = withLayers(c, key, layersFromDots(tracks[ti], ci, key, pts));
  t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("clips")), Seg::idx((uint32_t)ci)}, c);
  return done(t, live);
}

bool Song::throwSends(const std::vector<Throw>& list, const std::string& label, bool amend) {
  fm::Tx t = amend ? fStore.amend() : fStore.begin(label);
  for (const Throw& w : list) {
    if (w.track < 0 || w.track >= (int)tracks.size()) continue;
    Value tr = t.root().get("tracks").at(w.track), s = shown().get("tracks").at(w.track).get("sends");
    if (!s.isObj()) s = fm::emptyObj();
    s = w.level > 0 ? fm::objWith(s, K(w.ret.c_str()), Value::num(std::min(1.0, w.level))) : fm::objWithout(s, K(w.ret.c_str()));
    if (!s.sameNode(shown().get("tracks").at(w.track).get("sends"))) putMix(t, w.track, "sends", s);
    tr = t.root().get("tracks").at(w.track);
    if (!w.pts.empty()) {
      const std::string id = "t:" + tracks[w.track].id + ":sd-" + w.ret;
      const Value PA = t.root().get("pauto"), PL = t.root().get("pautoL");
      t.set(rootKey("pauto"), fm::objWith(PA.isObj() ? PA : fm::emptyObj(), K(id.c_str()), ptsValue(w.pts)));
      const int r = trackIndex(w.ret);
      if (!PL.isObj() || !PL.find(id)) t.set(rootKey("pautoL"), fm::objWith(PL.isObj() ? PL : fm::emptyObj(), K(id.c_str()), Str(tracks[w.track].name + " \u00b7 Send to " + (r >= 0 ? tracks[r].name : "return"))));
      std::vector<Value> L = items(tr.get("lanes"));
      if (std::none_of(L.begin(), L.end(), [&](const Value& l) { return text(l) == "p:" + id; })) L.push_back(Str("p:" + id));
      tr = with(tr, "lanes", fm::makeArr(std::move(L)));
    }
    t.set(trackP(w.track), tr);
  }
  return done(t, false);
}

bool Song::setEnvLayers(const std::vector<EnvEdit>& edits, const char* label) {
  fm::Tx t = tx(label, false);
  bool any = false;
  for (const EnvEdit& e : edits) {
    int ti, ci;
    if (!findClip(e.clip, ti, ci)) continue;
    const fm::Path p = {Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("clips")), Seg::idx((uint32_t)ci)};
    t.set(p, withLayers(t.root().get("tracks").at(ti).get("clips").at(ci), e.key, e.layers));
    any = true;
  }
  return any && done(t, false);
}

bool Song::setEnvOff(const std::vector<std::pair<std::string, std::string>>& ck, bool off) {
  fm::Tx t = tx(off ? "Bypass envelope" : "Envelope on", false);
  bool any = false;
  for (const auto& [clip, key] : ck) {
    int ti, ci;
    if (!findClip(clip, ti, ci)) continue;
    Value c = t.root().get("tracks").at(ti).get("clips").at(ci);
    Value O = c.get("envOff").isObj() ? c.get("envOff") : fm::emptyObj();
    c = with(c, "envOff", off ? fm::objWith(O, K(key.c_str()), Value::boolean(true)) : fm::objWithout(O, K(key.c_str())));
    t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("clips")), Seg::idx((uint32_t)ci)}, c);
    any = true;
  }
  return any && done(t, false);
}

bool Song::setLaneOff(int track, const std::string& key, bool off) {
  fm::Tx t = tx(off ? "Automation off" : "Automation on", false);
  const Value& R = t.root();
  if (key.rfind("p:", 0) == 0) {
    Value O = R.get("pautoOff").isObj() ? R.get("pautoOff") : fm::emptyObj();
    std::string id = key.substr(2);
    t.set(rootKey("pautoOff"), off ? fm::objWith(O, K(id.c_str()), Value::boolean(true)) : fm::objWithout(O, K(id.c_str())));
    return t.commit();
  }
  if (track < 0 || track >= (int)tracks.size()) return false;
  std::vector<Value> cl = items(R.get("tracks").at(track).get("clips"));
  for (Value& c : cl) {
    Value O = c.get("envOff").isObj() ? c.get("envOff") : fm::emptyObj();
    c = with(c, "envOff", off ? fm::objWith(O, K(key.c_str()), Value::boolean(true)) : fm::objWithout(O, K(key.c_str())));
  }
  t.set(clipsP(track), fm::makeArr(std::move(cl)));
  return t.commit();
}

bool Song::laneOff(const std::string& pid) const { return fm::scene::truthy(value().get("pautoOff").get(pid)); }

int Song::lanesOff() const {
  const Value T = value().get("tracks"), PO = value().get("pautoOff");
  if (!PO.isObj()) return 0;
  int n = 0;
  for (const auto& [id, pts] : pauto) n += !pts.empty() && fm::scene::truthy(PO.get(id)) && findKnob(T, id);
  return n;
}

bool Song::lanesOn() {
  if (!lanesOff()) return false;
  fm::Tx t = fStore.begin("Back to automation");
  t.set(rootKey("pautoOff"), fm::emptyObj());
  return t.commit();
}

bool Song::removeLane(int track, const std::string& key, bool archive) {
  if (track < 0 || track >= (int)tracks.size()) return false;
  fm::Tx t = tx(archive ? "Archive automation" : "Remove automation", false);
  const Value& R = t.root();
  Value tr = R.get("tracks").at(track);
  std::vector<Value> L = items(tr.get("lanes")), keep;
  for (const Value& l : L) if (text(l) != key) keep.push_back(l);
  tr = with(tr, "lanes", fm::makeArr(std::move(keep)));
  fm::ObjBuilder e;
  e.set(K("id"), Str("arx" + rid()));
  e.set(K("kind"), Str("auto"));
  e.set(K("at"), N((double)std::time(nullptr) * 1000));
  e.set(K("tid"), tr.get("id"));
  e.set(K("tname"), tr.get("name"));
  e.set(K("k"), Str(key));
  bool any = false;
  if (key.rfind("p:", 0) == 0) {
    std::string id = key.substr(2);
    Value PA = R.get("pauto"), PL = R.get("pautoL");
    std::string name = PL.get(id).isStr() ? text(PL.get(id)) : id;
    size_t dot = name.find(" · ");
    e.set(K("name"), Str(dot == std::string::npos ? name : name.substr(dot + std::string(" · ").size())));
    e.set(K("pts"), PA.get(id));
    e.set(K("lab"), PL.get(id));
    any = PA.get(id).size() > 0;
    if (PA.isObj() && PA.find(id)) t.set(rootKey("pauto"), fm::objWithout(PA, K(id.c_str())));
    if (PL.isObj() && PL.find(id)) t.set(rootKey("pautoL"), fm::objWithout(PL, K(id.c_str())));
    Value PO = R.get("pautoOff");
    if (PO.isObj() && PO.find(id)) t.set(rootKey("pautoOff"), fm::objWithout(PO, K(id.c_str())));
    if (const Value PT = R.get("pautoT"); PT.isObj() && PT.find(id)) { e.set(K("trim"), PT.get(id)); t.set(rootKey("pautoT"), fm::objWithout(PT, K(id.c_str()))); }
    if (isLiveLane(id)) dropPartLanes(t, laneKnob(id));  // (not archived: it belongs to its parts)
  } else {
    static const std::unordered_map<std::string, std::string> names = {{"vol", "Volume"}, {"pan", "Pan"}, {"cut", "Filter cutoff"}, {"res", "Resonance"}};
    e.set(K("name"), Str(names.count(key) ? names.at(key) : key));
    std::vector<Value> cl = items(tr.get("clips")), arc;
    for (Value& c : cl) {
      bool has = false;
      fm::ObjBuilder x;
      x.set(K("tid"), tr.get("id"));
      x.set(K("cid"), c.get("id"));
      for (const char* f : {"env", "envL", "envOff", "envLoop"}) {
        Value m = c.get(f);
        if (!m.isObj() || !m.find(key)) continue;
        x.set(K(f), m.get(key));
        c = with(c, f, fm::objWithout(m, K(key.c_str())));
        has = true;
      }
      if (has) { arc.push_back(x.build()); any = true; }
    }
    e.set(K("cl"), fm::makeArr(std::move(arc)));
    tr = with(tr, "clips", fm::makeArr(std::move(cl)));
  }
  t.set(trackP(track), tr);
  if (archive && any) {
    std::vector<Value> A = items(R.get("arch"));
    A.push_back(e.build());
    t.set(rootKey("arch"), fm::makeArr(std::move(A)));
  }
  return t.commit();
}

bool Song::setWarp(const std::string& clipId, bool on, const std::vector<WarpPt>* pts, bool live) {
  int ti, ci;
  if (!findClip(clipId, ti, ci)) return false;
  fm::Tx t = tx(on ? "Warp" : "Warp off", live);
  Value c = t.root().get("tracks").at(ti).get("clips").at(ci);
  Value W = c.get("warp").isObj() ? c.get("warp") : fm::emptyObj();
  W = with(W, "on", Value::boolean(on));
  if (!W.get("mode").isStr()) W = with(W, "mode", Str("beats"));
  std::vector<WarpPt> p;
  if (pts) p = *pts;
  else if (!W.get("pts").isArr() || !W.get("pts").size()) {  // the page's warpDefault: the whole recording at the song tempo
    p = plainWarp(tracks[(size_t)ti].clips[(size_t)ci]);
  }
  if (pts || !W.get("pts").isArr() || !W.get("pts").size()) {
    W = with(W, "pts", warpPtsValue(std::move(p)));
  }
  c = warpSwitched(c, with(c, "warp", W), tempo);
  t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("clips")), Seg::idx((uint32_t)ci)}, c);
  return done(t, live);
}

bool Song::setClipGain(const std::string& clipId, double dB, bool live) {
  int ti, ci;
  if (!findClip(clipId, ti, ci)) return false;
  if (tracks[(size_t)ti].clips[(size_t)ci].held) { if (!live && onHeld) onHeld(); return false; }
  fm::Tx t = tx("Clip gain", live);
  t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("clips")), Seg::idx((uint32_t)ci), Seg::key(K("gain"))}, N(std::round(dB * 100) / 100));
  return done(t, live);
}

bool Song::setWarpMode(const std::string& clipId, const std::string& mode) {
  int ti, ci;
  if (!findClip(clipId, ti, ci)) return false;
  fm::Tx t = fStore.begin("Warp mode");
  Value c = t.root().get("tracks").at(ti).get("clips").at(ci);
  Value W = c.get("warp").isObj() ? c.get("warp") : fm::emptyObj();
  W = with(W, "mode", Str(mode.c_str()));
  W = with(W, "mp", Str(mode.c_str()));  // picked by hand: an automatic pick never overrides it
  c = with(c, "warp", W);
  t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("clips")), Seg::idx((uint32_t)ci)}, c);
  if (!done(t, false)) return false;
  if (!tracks[ti].clips[ci].warpOn) return setWarp(clipId, true, nullptr, false);
  return true;
}

// ---------------------------------------------------------------------------------------------------- engine lanes

// Every lane of a knob the engine has (volume, pan, sends, instrument and effect knobs) and every modulator on one. A modulated
// knob without a lane that rules goes with "b", its own value: the engine moves it around that, also for live keys while the
// song stands. held: a knob in the hand while its lane is written (Touch / Latch): it follows the hand, not the lane.
std::string Song::autoListJson(const AutoArgs& a) const {
  const Value T = value().get("tracks"), PO = value().get("pautoOff");
  const bool room = fm::scene::spaceOn(value());  // the Stage's room
  auto kept = [&](int ti) { return a.only.empty() || std::count(a.only.begin(), a.only.end(), tracks[ti].id) > 0; };
  bool solo = false;
  if (a.only.empty()) for (const Track& t : tracks) solo = solo || t.solo;
  const bool mixes = bool(mixPlan());  // sections with a mix of their own (song/section_mix.h)
  auto sig7 = [](double v) { char b[32]; std::snprintf(b, sizeof b, "%.7g", v); return std::string(b); };  // short numbers: the list is long
  std::vector<std::string> ids;
  for (const auto& [id, pts] : pauto) if (!pts.empty() && !isLiveLane(id) && !fm::scene::truthy(PO.get(id))) ids.push_back(id);
  std::sort(ids.begin(), ids.end());  // the same song, the same text
  const std::vector<std::string> mod = modulatedPids(T);
  tmSetScale(value().get("prKey"));  // a Tide modulator that goes in the song's scale
  for (const std::string& id : mod) if (!std::count(ids.begin(), ids.end(), id)) ids.push_back(id);
  const std::vector<std::string> brought = a.parts ? livePids() : std::vector<std::string>();  // Live: what its parts bring (song/part_macros.h)
  for (const std::string& id : brought) if (!std::count(ids.begin(), ids.end(), id)) ids.push_back(id);
  auto inHand = [&a](const std::string& id) -> const double* {
    if (a.parts)
      if (const auto m = a.parts->hand.find(id); m != a.parts->hand.end()) return &m->second;  // moved by a macro in the hand
    if (!a.held.empty() && a.held == id) return &a.heldV;
    const auto it = a.along.find(id);
    return it == a.along.end() ? nullptr : &it->second;
  };
  // a modulator's own dials go with it (modsJson): the lane of one, or where the hand holds it
  const LaneText dialLane = [&](const std::string& id) -> std::string {
    std::string x;
    if (const double* v = inHand(id)) { x = "\"b\":"; fm::json::writeNumber(x, *v); return x; }
    const bool part = std::binary_search(brought.begin(), brought.end(), id);  // a part of Live moves it: at once, a range at its middle
    if (part) if (const auto h = a.parts->hand.find(id); h != a.parts->hand.end()) { x = "\"b\":"; fm::json::writeNumber(x, h->second); return x; }
    auto it = pauto.find(id);
    const int ti = trackIndex(pidTrack(id));
    std::vector<Pt> L;
    if (it != pauto.end() && !fm::scene::truthy(PO.get(id)) && ti >= 0 && tracks[(size_t)ti].read) L = bake(it->second);
    if (part) if (const Knob k = findKnob(T, id)) {
      std::vector<al::RandPt> rnd;
      L = partSteps(id, std::move(L), k.base(), *a.parts, false, rnd);
      for (size_t i = 0; i < rnd.size(); ++i) L[i].v += rnd[i].w[0] / 2;
    }
    if (L.empty()) return "";
    x = "\"pts\":[";
    for (const Pt& p : L) for (double v : {p.b, p.v, p.c}) { if (x.back() != '[') x += ','; fm::json::writeNumber(x, v); }  // (random dots: their middle)
    return x + "]";
  };
  std::vector<std::string> listed;
  std::string keys[2];  // the notes for the knobs that go in key: the song's key, or the chord lane's chords
  auto keyNotes = [&](bool chords) -> const std::string& {
    std::string& x = keys[chords];
    if (x.empty()) x = fm::json::toText(fm::scene::Builder(value()).knobNotes(chords));
    return x;
  };
  std::string o = "[";
  for (const std::string& id : ids) {
    const bool part = std::binary_search(brought.begin(), brought.end(), id);
    const Knob k = findKnob(part ? knobTracks(value(), id) : T, id);
    const bool master = part && k && k.ti >= (int)tracks.size();  // an effect of the Master: only the parts move it
    if (!k || k.kind == Knob::Mod || (k.ti >= (int)tracks.size() && !master) || (k.kind == Knob::Fx && k.fx < 0)) continue;  // its device is gone or switched off
    if (k.kind == Knob::Stage && (k.fx < 0 || !room)) continue;  // the Stage's room is off, or this track is not in it
    static const Track none;
    const Track& t = master ? none : tracks[k.ti];
    std::vector<char> heard;  // per mix
    if (k.kind == Knob::Vol && mixes) { heard = heardIn(k.ti, a.only); if (!a.sections) heard.assign(1, heard[0]); }
    const bool level = part && k.kind == Knob::Vol;
    const bool never = level ? heard.empty() && !heardInPart(-1, k.ti) && !partsMute() : heard.empty() ? !audible(k.ti, solo) : std::count(heard.begin(), heard.end(), 1) == 0;
    if (k.kind == Knob::Vol && (never || (!kept(k.ti) && !t.bus))) { if (a.silent) a.silent->push_back(id); continue; }  // a lane must not open a muted track
    std::string mods = std::count(mod.begin(), mod.end(), id) ? modsJson(T, k.ti, id, tempo.secOf(endBeat), endBeat, dialLane) : "";
    const double* held = inHand(id);
    if (part && !held) if (const auto h = a.parts->hand.find(id); h != a.parts->hand.end()) held = &h->second;  // a macro of the part
    auto pa = pauto.find(id);
    std::vector<Pt> pts;
    std::vector<al::RandPt> rnd;
    if (!held && t.read && pa != pauto.end() && !fm::scene::truthy(PO.get(id))) pts = bakeRandom(pa->second, rnd);
    if (mixes && a.sections && !held) {
      if (pts.empty() && (!mods.empty() || part)) pts = sectionSteps(id, k);  // (a knob nothing else moves: sectionList below)
      if (!part && !heard.empty() && std::count(heard.begin(), heard.end(), 0) > 0) {  // muted in some section
        if (pts.empty()) { Pt p; p.v = k.base(); pts.push_back(p); }
        else if (!rnd.empty()) { pts = bake(pa->second); rnd.clear(); }  // (random dots stand in their middle there)
        pts = mutedLane(pts, heard);
        mods.clear();  // a modulator would open it there
      }
    }
    if (sideFrom < kNoSide) pts = partEdges(pts, rnd, k.base());  // no line runs from the song into a part beside it
    if (part && !held) {
      if (!rnd.empty()) { pts = bake(pa->second); rnd.clear(); }
      pts = partSteps(id, std::move(pts), k.base(), *a.parts, level, rnd);
      if (level) {  // a modulator would open it where it is muted
        bool shut = heard.empty() ? !heardInPart(-1, k.ti) : std::count(heard.begin(), heard.end(), 0) > 0;
        for (int i = 0; i < (int)sections.size() && !shut; ++i) shut = !heardInPart(i, k.ti);
        if (shut) mods.clear();
      }
    }
    if (pts.empty() && (mods.empty() || (!k.known && !held))) continue;  // a modulator on a plug-in waits until it is known what it moves around
    if (o.size() > 1) o += ',';
    o += "{" + knobAddress(k) + ",\"pts\":[";
    auto num = [&](double v) { std::string x; fm::json::writeNumber(x, v); o += x; };
    for (size_t i = 0; i < pts.size(); ++i) {
      if (i) o += ',';
      num(pts[i].b); o += ','; num(pts[i].v); o += ','; num(pts[i].c);
    }
    o += "]";
    if (!rnd.empty()) {  // random ranges: [dot, which random dot, weight, ...]
      o += ",\"rs\":" + std::to_string(part ? 0u : rndSalt(id)) + ",\"rnd\":[";
      bool first = true;
      for (size_t i = 0; i < rnd.size(); ++i)
        for (int j = 0; j < 2; ++j)
          if (rnd[i].w[j] != 0) { o += (first ? "" : ",") + std::to_string(i) + "," + std::to_string(rnd[i].n[j]) + "," + sig7(rnd[i].w[j]); first = false; }
      o += "]";
    }
    if (pts.empty()) { o += ",\"b\":"; num(held ? *held : k.base()); }
    if (part) o += ",\"part\":1";
    if (!mods.empty()) o += ",\"mods\":[" + mods + "]" + (a.live ? ",\"w\":" + fm::json::toText(Value::str(id)) : "");
    const bool keyed = k.def && mods.find("\"key\":") != std::string::npos;
    if (keyed) {  // In key (engine/core/mod_graph.h InKey)
      const bool hz = k.def->unit == "Hz";
      const std::string notes = keyNotes(mods.find("\"key\":2") != std::string::npos);
      o += ",\"ky\":{\"abs\":" + std::string(hz ? "1" : "0") + ",\"lo\":";
      num(hz ? 69 + 12 * std::log2(k.def->lo / 440) : k.def->lo);
      o += ",\"span\":";
      num(keySpan(k));
      if (k.def->unit == "st" || k.def->unit == "semi") o += ",\"whole\":1";
      o += "," + notes.substr(1);
    }
    if (mods.find("\"rt\":3") != std::string::npos || mods.find("\"pass\"") != std::string::npos) {  // they go by the song's parts
      o += ",\"sp\":[";
      const std::vector<double> sp = partSpans(pidTrack(id));
      for (size_t i = 0; i < sp.size(); ++i) { if (i) o += ','; num(sp[i]); }
      o += "]";
    }
    if (k.kind != Knob::Send) {  // a send is 0..1 as it is
      const double g = k.kind == Knob::Vol ? vcaGain(t) / (a.live ? 1 : fairGain(t.id)) : 1;
      o += ",\"map\":[";
      const bool line = keyed && k.def->unit != "Hz";  // a note has to be met exactly: whole semitones have no table of rounded ones between them
      const int last = line ? 1 : keyed ? 256 : 64;
      for (int j = 0; j <= last; ++j) {
        if (j) o += ',';
        const double v = (line ? (j ? k.def->hi : k.def->lo) : k.real(j / double(last))) * g;
        o += sig7(v);
      }
      o += "]";
    }
    o += "}";
    if (a.pids) a.pids->push_back(id);
    listed.push_back(id);
  }
  for (size_t i = 0; i < tracks.size(); ++i)
    if (kept((int)i))
      if (const std::string c = morphChoices(T, (int)i, tempo.secOf(endBeat), endBeat, dialLane); !c.empty()) o += (o.size() > 1 ? "," : "") + c;
  sectionList(a, listed, o);
  return o + "]";
}

// Is this track heard? The same law as the scene's (native/model/scene.h, audible): muted itself or inside a muted group = no;
// while any track is soloed: only the soloed tracks, tracks inside a soloed group, groups with a soloed track in them, and returns
bool Song::audible(int track, bool solo) const {
  std::vector<char> m(tracks.size()), s(tracks.size());
  for (size_t i = 0; i < tracks.size(); ++i) { m[i] = tracks[i].mute; s[i] = tracks[i].solo; }
  return audibleWith(track, solo, m, s);
}
bool Song::audibleWith(int track, bool solo, const std::vector<char>& mute, const std::vector<char>& soloed) const {
  if (track < 0 || track >= (int)tracks.size()) return false;
  auto groups = [this](int ti, int* out) {  // the groups it sits in, the nearest first
    int n = 0;
    while (n < 12 && !tracks[ti].grp.empty()) {
      const int g = trackIndex(tracks[ti].grp);
      if (g < 0 || g == ti || tracks[g].kind != "group") break;
      out[n++] = ti = g;
    }
    return n;
  };
  const Track& t = tracks[track];
  int anc[12];
  const int n = groups(track, anc);
  if (mute[track]) return false;
  for (int i = 0; i < n; ++i) if (mute[anc[i]]) return false;
  if (!solo || t.kind == "return" || soloed[track]) return true;
  for (int i = 0; i < n; ++i) if (soloed[anc[i]]) return true;
  if (t.kind == "group")
    for (size_t m = 0; m < tracks.size(); ++m) {
      if (!soloed[m] || mute[m]) continue;
      int up[12];
      const int k = groups((int)m, up);
      if (std::find(up, up + k, track) != up + k) return true;
    }
  return false;
}

double Song::liveGain(int track) const {  // what a track's volume is multiplied with while it plays: its VCA, 0 while it is silent
  if (track < 0 || track >= (int)tracks.size()) return 0;
  bool solo = false;
  for (const Track& x : tracks) solo = solo || x.solo;
  return audible(track, solo) ? vcaGain(tracks[track]) : 0;
}

std::vector<char> Song::heard() const {
  bool solo = false;
  for (const Track& x : tracks) solo = solo || x.solo;
  std::vector<char> o(tracks.size());
  for (size_t i = 0; i < tracks.size(); ++i) o[i] = audible((int)i, solo);
  return o;
}

std::vector<double> Song::liveVols() const {
  bool solo = false;
  for (const Track& x : tracks) solo = solo || x.solo;
  std::vector<double> o(tracks.size());
  for (size_t i = 0; i < tracks.size(); ++i) o[i] = audible((int)i, solo) ? tracks[i].vol * vcaGain(tracks[i]) : 0;
  return o;
}

std::string Song::levelParams(const std::vector<double>& was) const {
  const std::vector<double> now = liveVols();
  std::string l;
  for (size_t i = 0; i < now.size(); ++i) {
    if (i < was.size() && now[i] == was[i]) continue;
    l += l.empty() ? "[" : ",";
    l += "{\"n\":" + fm::json::toText(Value::str(tracks[i].id)) + ",\"k\":\"vol\",\"v\":";
    fm::json::writeNumber(l, std::isfinite(now[i]) ? std::round(now[i] * 1e9) / 1e9 : 0);  // as knobParam writes a fader in the hand
    l += "}";
  }
  return l.empty() ? l : l + "]";
}

std::vector<std::string> Song::sendLinks() const {
  std::vector<std::string> o;
  const Value T = value().get("tracks");
  auto add = [&](const std::string& id) {
    if (id.rfind("t:", 0) != 0) return;
    const Knob k = findKnob(T, id);
    if (k.kind == Knob::Own) { if (!std::count(o.begin(), o.end(), id)) o.push_back(id); }
    else if (k.kind == Knob::Send && k.value <= 0 && !std::count(o.begin(), o.end(), id)) o.push_back(id);
  };
  for (const auto& [id, pts] : pauto) if (!pts.empty()) add(id);
  for (const std::string& id : modulatedPids(T)) add(id);
  if (playSides) for (const std::string& id : livePids()) add(id);  // Live is on
  for (const Track& t : tracks)
    for (const char* key : {":gain", ":width"})
      if (const std::string id = "t:" + t.id + key; !std::count(o.begin(), o.end(), id) && findKnob(T, id).fx >= 0) o.push_back(id);
  for (const MixPlan::Var& q : mixPlan().vars) if (q.kind == MixPlan::Var::Send && !std::count(o.begin(), o.end(), q.pid)) o.push_back(q.pid);
  return o;
}

}  // namespace fn::song

// ---------------------------------------------------------------------------------------------------- new audio (stage 16)
namespace fn::song {
namespace {
Value audioTrack(const std::string& name) {
  fm::ObjBuilder n;
  n.set(K("id"), Str("t" + rid()));
  n.set(K("name"), Str(name));
  n.set(K("kind"), Str("audio"));
  n.set(K("color"), Str("#4cc9f0"));
  n.set(K("vol"), N(0.8));
  n.set(K("pan"), N(0));
  n.set(K("fx"), fm::emptyArr());
  n.set(K("clips"), fm::emptyArr());
  return n.build();
}
Value audioClip(const std::string& id, const std::string& name, double beat, double lenB, const std::string& buf, double secs, bool recorded = false) {
  fm::ObjBuilder c;
  c.set(K("id"), Str(id));
  c.set(K("name"), Str(name.empty() ? "Audio" : name));
  c.set(K("start"), N(std::max(0.0, beat)));
  c.set(K("len"), N(lenB));
  c.set(K("off"), N(0));
  c.set(K("buf"), Str(buf));
  c.set(K("dur"), N(secs));
  if (Song::edgeFades) c.set(K("ef"), N(recorded ? 2 : 1));
  return c.build();
}
}  // namespace

bool Song::setEdgeFades(const std::vector<std::string>& clips, bool on) {
  fm::Tx t = tx(on ? "Short fades at the edges" : "No short fades at the edges", false);
  bool some = false;
  for (const std::string& id : clips) {
    int ti, ci;
    if (!findClip(id, ti, ci)) continue;
    const Clip& c = tracks[(size_t)ti].clips[(size_t)ci];
    if (c.midi || (c.ef > 0) == on) continue;
    const Value v = t.root().get("tracks").at(ti).get("clips").at(ci);
    t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("clips")), Seg::idx((uint32_t)ci)},
          on ? with(v, "ef", N(fRecorded.count(c.buf) ? 2 : 1)) : fm::objWithout(v, K("ef")));
    some = true;
  }
  return some && done(t, false);
}

std::string Song::addAudioClip(int track, const std::string& buf, double beat, const std::string& name, int* trackOut) {
  auto a = audio.find(buf);
  if (a == audio.end() || a->second.sr <= 0) return "";
  const double secs = (double)a->second.len / a->second.sr, lenB = std::max(0.0625, beatsFor(std::max(0.0, beat), secs));
  fm::Tx t = tx(track < 0 ? "Add an audio track" : "Add audio", false);
  std::vector<Value> T = items(t.root().get("tracks"));
  int ti = track;
  const bool midi = ti >= 0 && ti < (int)T.size() && (fm::scene::truthy(T[ti].get("inst")) || text(T[ti].get("kind")) == "group" ||
                                                       text(T[ti].get("kind")) == "return");
  if (ti < 0 || ti >= (int)T.size() || midi) {
    T.push_back(audioTrack(name.empty() ? "Audio" : name));
    ti = (int)T.size() - 1;
    t.set(tracksP(), fm::makeArr(std::vector<Value>(T)));
  }
  std::vector<Value> cl = items(T[ti].get("clips"));
  std::string id = rid();
  cl.push_back(audioClip(id, name, beat, lenB, buf, secs, fRecorded.count(buf) > 0));
  t.set(clipsP(ti), fm::makeArr(std::move(cl)));
  if (!done(t, false)) return "";
  if (trackOut) *trackOut = ti;
  return id;
}

std::string Song::addAudioTrack(int after, const std::string& trackName, const std::string& buf, double beat, const std::string& clipName,
                                const char* label, int* trackOut) {
  auto a = audio.find(buf);
  if (a == audio.end() || a->second.sr <= 0) return "";
  const double secs = (double)a->second.len / a->second.sr, lenB = std::max(0.0625, beatsFor(std::max(0.0, beat), secs));
  fm::Tx t = tx(label, false);
  std::vector<Value> T = items(t.root().get("tracks"));
  size_t at = T.size();
  std::string group;
  if (after >= 0 && after < (int)T.size()) {
    const Value& prev = T[(size_t)after];
    at = (size_t)after + 1;
    if (text(prev.get("kind")) == "group") {
      group = text(prev.get("id"));
      while (at < T.size() && text(T[at].get("grp")) == group) ++at;
    } else {
      group = text(prev.get("grp"));
    }
  }
  const std::string id = rid();
  Value n = fm::objWith(audioTrack(trackName), K("clips"), fm::makeArr({audioClip(id, clipName, beat, lenB, buf, secs, fRecorded.count(buf) > 0)}));
  if (!group.empty()) n = fm::objWith(n, K("grp"), Str(group));
  T.insert(T.begin() + (long)at, n);
  t.set(tracksP(), fm::makeArr(std::move(T)));
  if (!done(t, false)) return "";
  if (trackOut) *trackOut = (int)at;
  return id;
}

bool Song::addStems(const std::string& clip, const std::vector<Stem>& stems, int* firstTrack) {
  std::vector<Value> made;
  const size_t before = fStore.undoSteps().size();
  int ti = -1, ci = -1;
  if (!clip.empty() && (!findClip(clip, ti, ci) || tracks[(size_t)ti].frozen)) return false;
  std::set<std::string> gone;
  if (ti >= 0) for (const std::string& id : chainOf(clip)) gone.insert(id);
  fm::Tx t = tx("Split into stems", false);
  std::vector<Value> T = items(t.root().get("tracks")), stay, orig;
  if (ti >= 0) for (const Value& c : items(T[(size_t)ti].get("clips"))) (gone.count(text(c.get("id"))) ? orig : stay).push_back(c);
  for (const Stem& st : stems) {
    auto a = audio.find(st.buf);
    if (a == audio.end() || a->second.sr <= 0) continue;
    const double secs = (double)a->second.len / a->second.sr;
    char col[8];
    std::snprintf(col, sizeof col, "#%06x", (unsigned)(st.color & 0xffffff));
    Value n = with(audioTrack(st.name), "color", Str(col));
    std::vector<Value> cl;
    if (ti < 0) {
      cl.push_back(audioClip(rid(), st.name, 0, std::max(0.0625, beatsFor(0, secs)), st.buf, secs));
    } else {
      const std::string rg = "rg" + rid();
      for (Value c : orig) {
        c = with(with(with(with(c, "id", Str(rid())), "name", Str(st.name)), "buf", Str(st.buf)), "dur", N(secs));
        c = without(without(without(c, "link"), "cdu"), "mute");  // a clip of its own; its devices can't be taken back to the unsplit audio
        if (c.find("rg")) c = with(c, "rg", Str(rg));
        cl.push_back(c);
      }
      for (const char* k : {"vol", "pan", "split", "sends", "sendPre", "out", "grp"})
        if (const Value v = T[(size_t)ti].get(k); v.tag() != Value::Null) n = with(n, k, v);
    }
    made.push_back(with(n, "clips", fm::makeArr(std::move(cl))));
  }
  if (made.empty()) return false;
  size_t at = T.size();
  if (ti >= 0) { T[(size_t)ti] = with(T[(size_t)ti], "clips", fm::makeArr(std::vector<Value>(stay))); at = (size_t)ti + 1; }
  T.insert(T.begin() + (long)at, made.begin(), made.end());
  t.set(tracksP(), fm::makeArr(std::move(T)));
  if (!done(t, false)) return false;
  if (firstTrack) *firstTrack = (int)at;
  if (ti < 0 || !stay.empty() || !onlyClips(ti)) return true;
  if (deleteTrack(ti)) {
    squashSince(before, "Split into stems");
    if (firstTrack) *firstTrack = ti;
  }
  return true;
}

// an audio track with nothing of its own: no effects, automation, takes or loops, and no device of another track listens to it
bool Song::onlyClips(int track) const {
  const Value T = value().get("tracks"), t = T.at((size_t)track);
  const std::string id = text(t.get("id"));
  if (text(t.get("kind")) != "audio" || t.get("fx").size() || t.find("tk") || t.find("tv")) return false;
  if (const fm::ObjRep* o = value().get("pauto").obj())
    for (uint32_t i = 0; i < o->size(); ++i) if (pidUses(fm::Keys::get().text(o->keyAt(i)), id)) return false;
  if (const Value sl = value().get("ses").get("sl").get(id.c_str()); sl.isObj() && sl.obj()->size()) return false;
  for (size_t i = 0; i < T.size(); ++i)
    if ((int)i != track && fm::json::toText(T.at(i).get("fx")).find("\"" + id + "\"") != std::string::npos) return false;
  return true;
}

bool Song::squashSince(size_t steps, const std::string& label) {
  const size_t n = fStore.undoSteps().size();
  if (n <= steps + 1) return false;  // none or one step: nothing to join
  Value after = fStore.root();
  for (size_t i = steps; i < n; ++i) fStore.undo();
  fAmend = false;
  fLabel.clear();
  commitRoot(after, label.c_str());
  return true;
}
}  // namespace fn::song
