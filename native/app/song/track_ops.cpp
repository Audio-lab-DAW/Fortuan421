// Fortuan Native (task RST-A): what the web app's track menu does to whole tracks: duplicate, group, returns, freeze and
// bounce (see song.h). The data are the page's: a frozen track keeps its clips and effects in t.frz = {clips, fx, mode, at}
// and holds one audio clip, its recording; t.fx then has only the effects that stay live.
#include <algorithm>
#include <cmath>
#include <cstring>
#include <ctime>
#include <map>
#include <set>

#include "devices/catalog.h"
#include "edits.h"
#include "json.h"
#include "scene.h"
#include "song/auto_colours.h"
#include "song/engine.h"
#include "song/knobs.h"
#include "song/song.h"

namespace fn::song {
using fm::Seg;
using fm::Value;

namespace {
fm::KeyId K(const char* k) { return fm::key(k); }
Value N(double d) { return Value::num(d); }
Value Str(std::string_view s) { return Value::str(s); }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, K(k), std::move(v)); }
Value without(const Value& o, const char* k) { return fm::objWithout(o, K(k)); }
bool truthy(const Value& v) { return fm::scene::truthy(v); }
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
std::string rid() { return fm::edits::newId(); }

using IdMap = std::map<std::string, std::string>;
// "t:<track>:..." and "p:t:<track>:..." ids of automation lanes and what a modulator moves: every part that is a copied id becomes the copy's
std::string mapParam(const std::string& s, const IdMap& m) {
  if (s.size() < 3 || s[1] != ':' || !std::strchr("tpifm", s[0])) return s;
  std::string out, part;
  auto flush = [&] { auto it = m.find(part); out += it == m.end() ? part : it->second; part.clear(); };
  for (char ch : s) {
    if (ch == ':' || ch == '-' || ch == '.' || ch == '@') { flush(); out += ch; }
    else part += ch;
  }
  flush();
  return out;
}
Value mapIds(const Value& v, const IdMap& m) {
  if (v.isStr()) {
    const std::string s(v.str());
    auto it = m.find(s);
    if (it != m.end()) return Str(it->second);
    const std::string p = mapParam(s, m);
    return p == s ? v : Str(p);
  }
  if (v.isArr()) {
    std::vector<Value> r;
    for (size_t i = 0; i < v.size(); ++i) r.push_back(mapIds(v.at(i), m));
    return fm::makeArr(std::move(r));
  }
  if (const fm::ObjRep* o = v.obj()) {
    fm::ObjBuilder b;
    for (uint32_t i = 0; i < o->size(); ++i) {
      const std::string k = fm::Keys::get().text(o->keyAt(i));
      auto it = m.find(k);
      const std::string k2 = it != m.end() ? it->second : mapParam(k, m);
      const bool words = k == "name" || k == "label" || k == "buf" || k == "notes";  // the user's words; audio stays shared
      b.set(fm::key(k2), words ? o->valAt(i) : mapIds(o->valAt(i), m));
    }
    return b.build();
  }
  return v;
}
bool isMidiFx(const Value& f) {
  const dev::DeviceDef* d = dev::Catalog::get().fx(text(f.get("type")));
  return d && d->midi;
}
bool fxOn(const Value& f) { Value on = f.get("on"); return !(on.isBool() && !on.boolean()); }
Value recordingClip(const std::string& name, const std::string& buf, double lenB, double secs, double gainDb) {
  fm::ObjBuilder c;
  c.set(K("id"), Str(rid()));
  c.set(K("name"), Str(name));
  c.set(K("start"), N(0));
  c.set(K("len"), N(lenB));
  c.set(K("off"), N(0));
  c.set(K("buf"), Str(buf));
  c.set(K("dur"), N(secs));
  if (gainDb > 1e-6) c.set(K("gain"), N(gainDb));
  return c.build();
}
}  // namespace

double Song::beatsFor(double beat, double seconds) const {
  return tempo.on() ? tempo.beatOf(tempo.secOf(beat) + seconds) - beat : seconds * bpm / 60.0;
}

std::vector<int> Song::trackBlock(int ti) const {
  std::vector<int> out;
  if (ti < 0 || ti >= (int)tracks.size()) return out;
  std::set<std::string> ids{tracks[ti].id};
  std::set<int> in{ti};
  for (bool grew = true; grew;) {
    grew = false;
    for (size_t i = 0; i < tracks.size(); ++i)
      if (!in.count((int)i) && ids.count(tracks[i].grp)) { in.insert((int)i); ids.insert(tracks[i].id); grew = true; }
  }
  out.assign(in.begin(), in.end());
  return out;
}

bool Song::editTracks(const std::vector<int>& ts, const char* label, const std::function<void(Value&)>& f) {
  fm::Tx t = fStore.begin(label);
  Value T = t.root().get("tracks");
  bool any = false;
  for (int i : ts) {
    if (i < 0 || i >= (int)T.size()) continue;
    Value v = T.at(i);
    f(v);
    if (v.sameNode(T.at(i))) continue;
    t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)i)}, v);
    any = true;
  }
  return any && t.commit();
}

std::vector<std::string> Song::duplicateTracks(const std::vector<int>& ts) {
  // a group brings its members; a track inside a group that is copied too is copied once
  std::set<int> todo;
  std::vector<int> tops;
  for (int i : std::set<int>(ts.begin(), ts.end())) {
    if (i < 0 || i >= (int)tracks.size() || todo.count(i)) continue;
    tops.push_back(i);
    for (int b : trackBlock(i)) todo.insert(b);
  }
  std::vector<std::string> made;
  if (tops.empty()) return made;
  fm::Tx t = fStore.begin(tops.size() == 1 ? "Duplicate track" : "Duplicate tracks");
  const Value R = t.root(), T = R.get("tracks");
  std::map<int, std::vector<Value>> after;
  Value PA = R.get("pauto"), PL = R.get("pautoL"), PO = R.get("pautoOff"), AC = R.get("acol");
  const AutoColours cols = autoColours(R);
  for (int top : tops) {
    const std::vector<int> B = trackBlock(top);
    IdMap m;
    for (int i : B) {
      const Value tr = T.at(i);
      m[text(tr.get("id"))] = "t" + rid();
      auto clipIds = [&](const Value& C) {
        for (size_t c = 0; c < C.size(); ++c) {
          m[text(C.at(c).get("id"))] = rid();
          const std::string rg = text(C.at(c).get("rg"));  // the copy's repeats are a chain of their own
          if (!rg.empty() && !m.count(rg)) m[rg] = "rg" + rid();
          const std::string tie = text(C.at(c).get("tie"));  // and its tied clips a group of their own
          if (!tie.empty() && !m.count(tie)) m[tie] = "tie" + rid();
        }
      };
      auto fxIds = [&](const Value& F) { for (size_t f = 0; f < F.size(); ++f) { const std::string id = text(F.at(f).get("id")); if (!id.empty() && !m.count(id)) m[id] = "fx" + rid(); } };
      clipIds(tr.get("clips"));
      fxIds(tr.get("fx"));
      clipIds(tr.get("frz").get("clips"));
      fxIds(tr.get("frz").get("fx"));
      for (size_t v = 0; v < tr.get("tv").get("list").size(); ++v) clipIds(tr.get("tv").get("list").at(v).get("clips"));  // versions that wait
    }
    m.erase("");
    std::vector<Value> copies;
    for (int i : B) {
      Value c = mapIds(T.at(i), m);
      if (i == top) c = with(c, "name", Str(text(T.at(i).get("name")) + " copy"));
      copies.push_back(c);
    }
    made.push_back(text(copies[0].get("id")));
    after[B.back()] = std::move(copies);
    for (const auto& [id, c] : cols)  // the copy's automation has the colours of the first one's
      if (const std::string to = mapParam(id, m); to != id) {
        char h[8];
        std::snprintf(h, sizeof h, "#%06x", c & 0xffffffu);
        AC = fm::objWith(AC.isObj() ? AC : fm::emptyObj(), fm::key("p:" + to), Str(h));
      }
    for (Value* P : {&PA, &PL, &PO}) {
      if (!P->isObj()) continue;
      const Value src = *P;
      const fm::ObjRep* o = src.obj();
      for (uint32_t i = 0; i < o->size(); ++i) {
        const std::string k = fm::Keys::get().text(o->keyAt(i));
        bool ours = false;
        for (int b : B) ours |= pidTrack(k) == text(T.at(b).get("id"));  // its devices' and modulators' lanes too
        if (ours) *P = fm::objWith(*P, fm::key(mapParam(k, m)), o->valAt(i));
      }
    }
  }
  std::vector<Value> out;
  for (size_t i = 0; i < T.size(); ++i) {
    out.push_back(T.at(i));
    auto it = after.find((int)i);
    if (it != after.end()) for (Value& c : it->second) out.push_back(std::move(c));
  }
  t.set(tracksP(), fm::makeArr(std::move(out)));
  if (PA.isObj()) t.set({Seg::key(K("pauto"))}, PA);
  if (PL.isObj()) t.set({Seg::key(K("pautoL"))}, PL);
  if (PO.isObj()) t.set({Seg::key(K("pautoOff"))}, PO);
  if (AC.isObj()) t.set({Seg::key(K("acol"))}, AC);
  if (!t.commit()) made.clear();
  return made;
}

bool Song::groupTracks(const std::vector<int>& in, std::string* idOut) {
  std::vector<int> ts;
  for (int i : std::set<int>(in.begin(), in.end()))
    if (i >= 0 && i < (int)tracks.size() && tracks[i].kind != "return") ts.push_back(i);
  if (ts.empty()) return false;
  std::set<int> moving;
  std::vector<int> order;  // each track followed by what is in it
  for (int i : ts) {
    if (moving.count(i)) continue;
    for (int b : trackBlock(i)) if (moving.insert(b).second) order.push_back(b);
  }
  int n = 1;
  for (const Track& t : tracks) n += t.group;
  const std::string gid = "t" + rid(), parent = tracks[ts[0]].grp;
  bool same = !parent.empty();
  for (int i : ts) same &= tracks[i].grp == parent;
  fm::Tx t = fStore.begin("Group tracks");
  const Value T = t.root().get("tracks");
  fm::ObjBuilder g;
  g.set(K("id"), Str(gid));
  g.set(K("kind"), Str("group"));
  g.set(K("name"), Str("Group " + std::to_string(n)));
  g.set(K("color"), T.at(ts[0]).get("color"));
  g.set(K("vol"), N(1));
  g.set(K("rel"), N(1));
  g.set(K("pan"), N(0));
  g.set(K("mute"), Value::boolean(false));
  g.set(K("solo"), Value::boolean(false));
  g.set(K("fx"), fm::emptyArr());
  g.set(K("clips"), fm::emptyArr());
  g.set(K("fold"), Value::boolean(false));
  if (same) g.set(K("grp"), Str(parent));
  std::vector<Value> out;
  for (size_t i = 0; i < T.size(); ++i) {
    if ((int)i == ts[0]) {
      out.push_back(g.build());
      for (int b : order) {
        // a chosen track that is not inside another chosen one goes straight into the group
        const bool top = std::count(ts.begin(), ts.end(), b) && !std::any_of(ts.begin(), ts.end(), [&](int o) {
          if (o == b) return false;
          const std::vector<int> B = trackBlock(o);
          return std::count(B.begin(), B.end(), b) > 0;
        });
        out.push_back(top ? with(T.at(b), "grp", Str(gid)) : T.at(b));
      }
    }
    if (!moving.count((int)i)) out.push_back(T.at(i));
  }
  t.set(tracksP(), fm::makeArr(std::move(out)));
  if (idOut) *idOut = gid;
  return t.commit();
}

bool Song::ungroup(int ti) {
  if (ti < 0 || ti >= (int)tracks.size() || !tracks[ti].group) return false;
  const std::string gid = tracks[ti].id, up = tracks[ti].grp;
  fm::Tx t = fStore.begin("Ungroup");
  const Value T = t.root().get("tracks");
  std::vector<Value> out;
  for (size_t i = 0; i < T.size(); ++i) {
    if ((int)i == ti) continue;
    Value x = T.at(i);
    if (text(x.get("grp")) == gid) x = up.empty() ? without(x, "grp") : with(x, "grp", Str(up));
    if (text(x.get("out")) == gid) x = without(x, "out");
    out.push_back(x);
  }
  t.set(tracksP(), fm::makeArr(std::move(out)));
  return t.commit();
}

bool Song::leaveGroup(int ti) {
  if (ti < 0 || ti >= (int)tracks.size() || tracks[ti].grp.empty()) return false;
  const int gi = trackIndex(tracks[ti].grp);
  const std::string up = gi >= 0 ? tracks[gi].grp : "";
  // right after everything that is in the group
  const std::vector<int> B = trackBlock(gi);
  return moveTrack(ti, (B.empty() ? ti : B.back()) + 1, up);
}

std::string Song::addReturn(const Value& fx, int from) {
  static const char* const cols[] = {"#7fd0ff", "#c39bff", "#ffb36b", "#9be38a"};
  int n = 0;
  for (const Track& t : tracks) n += t.kind == "return";
  const std::string id = "t" + rid();
  fm::ObjBuilder r;
  r.set(K("id"), Str(id));
  r.set(K("kind"), Str("return"));
  r.set(K("name"), Str(std::string("Return ") + char('A' + n % 26)));
  r.set(K("color"), Str(cols[n % 4]));
  r.set(K("vol"), N(0.8));
  r.set(K("pan"), N(0));
  r.set(K("mute"), Value::boolean(false));
  r.set(K("solo"), Value::boolean(false));
  r.set(K("fx"), fx.isObj() ? fm::makeArr({fx}) : fm::emptyArr());
  r.set(K("clips"), fm::emptyArr());
  fm::Tx t = fStore.begin("Add a return");
  std::vector<Value> T = items(t.root().get("tracks"));
  if (from >= 0 && from < (int)T.size()) {
    Value s = T[from].get("sends");
    T[from] = with(T[from], "sends", fm::objWith(s.isObj() ? s : fm::emptyObj(), fm::key(id), N(0.5)));
  }
  T.push_back(r.build());
  t.set(tracksP(), fm::makeArr(std::move(T)));
  return t.commit() ? id : "";
}

bool Song::hasContent(int ti) const {
  if (ti < 0 || ti >= (int)tracks.size()) return false;
  const Track& t = tracks[ti];
  if (!t.clips.empty() || !t.fx.empty()) return true;
  for (auto& [k, p] : pauto) if (!p.empty() && k.rfind("t:" + t.id + ":", 0) == 0) return true;
  return trackValue(ti).get("mods").size() > 0;
}

// ---------------------------------------------------------------------------------------------------- freeze and bounce

double Song::trackEnd(int ti) const {
  double e = 0;
  for (int b : trackBlock(ti)) for (const Clip& c : tracks[b].clips) if (!c.mute) e = std::max(e, c.start + c.len);
  return e;
}

int Song::liveFxFrom(int ti, Render mode, int upto) const {
  const Value F = trackValue(ti).get("fx");
  if (mode == Render::Pre) return 0;
  const int end = upto < 0 ? (int)F.size() : std::min((int)F.size(), upto + 1);
  for (int i = 0; i < end; ++i) {
    const Value f = F.at((size_t)i);
    if (!fxOn(f)) continue;
    // an effect that listens to another track cannot be recorded from this track alone: from it on, the chain stays live
    const std::string src = text(f.get("p").get("src"));
    if (text(f.get("type")) == "side" || (!src.empty() && trackIndex(src) >= 0)) return i;
  }
  return end;
}

double Song::trackTail(int ti, Render mode) const {
  double tail = 1;
  static const char* const wet[] = {"reverb", "hall", "delay", "conv", "blur", "vocoder", "comb", "clouds", "tide"};
  static const std::set<std::string> exact = {"saw", "square", "sub", "bass", "reese", "pad", "strings", "pluck", "keys", "plant"};
  for (int b : trackBlock(ti)) {
    const Value t = trackValue(b), I = t.get("inst");
    double x = 1;
    if (truthy(I) && !truthy(t.get("frz"))) {
      double r = 0;
      for (const char* k : {"r", "rel", "release"}) if (I.get(k).isNum()) { r = I.get(k).num(); break; }
      x = exact.count(text(I.get("preset"))) ? std::clamp(0.35 + r * 3, 0.35, 30.0) : std::clamp(3 + r * 3, 3.0, 30.0);
    }
    bool w = false;
    if (mode == Render::Post)
      for (size_t i = 0; i < t.get("fx").size(); ++i) {
        const Value f = t.get("fx").at(i);
        const std::string ty = text(f.get("type"));
        for (const char* q : wet) w |= fxOn(f) && ty.find(q) != std::string::npos;
      }
    tail = std::max(tail, x + (w ? 10 : 1));
  }
  return std::clamp(tail, 4.0, 30.0);
}

std::string Song::trackRenderScene(int ti, Render mode, bool mixer, double sr, int upto) const {
  if (ti < 0 || ti >= (int)tracks.size()) return "";
  const Value S = value(), T = S.get("tracks");
  std::vector<Value> out;
  for (int b : trackBlock(ti)) {
    Value t = T.at(b);
    t = without(t, "sends");
    t = without(t, "ltNg");
    if (b == ti) {
      t = with(with(t, "vol", N(1)), "pan", N(0));
      for (const char* k : {"split", "grp", "out", "vca", "mute", "solo"}) t = without(t, k);
      if (!mixer) for (const char* k : {"width", "phase"}) t = without(t, k);
      if (!mixer && (mode == Render::Pre || !fm::scene::Builder::gainFront(t))) t = without(t, "trim");  // (before the effects it is a part of their sound)
      const Value F = t.get("fx");
      const int cut = mode == Render::Post && !tracks[ti].group ? liveFxFrom(ti, mode, upto) : (int)F.size();
      std::vector<Value> keep;
      for (size_t i = 0; i < F.size(); ++i)
        if (mode == Render::Pre ? isMidiFx(F.at(i)) : (int)i < cut || isMidiFx(F.at(i))) keep.push_back(F.at(i));
      t = with(t, "fx", fm::makeArr(std::move(keep)));
    }
    out.push_back(t);
  }
  Value one = fm::objWith(S, K("tracks"), fm::makeArr(std::move(out)));
  one = fm::objWith(fm::objWithout(one, K("hg")), K("mfx"), fm::emptyArr());
  one = fm::objWithout(one, K("space"));  // without the Stage's room: the recording is placed in it when it plays in the song
  const Value sc = sceneFrom(one, sr, fAudioDir);
  return fm::json::toText(fm::objWith(sc, K("master"), N(1)));  // exactly the track: no headroom, no master
}

bool Song::freezeTrack(int ti, Render mode, const std::string& buf, double gainDb, int upto) {
  auto a = audio.find(buf);
  if (ti < 0 || ti >= (int)tracks.size() || tracks[ti].frozen || a == audio.end() || a->second.sr <= 0) return false;
  const double secs = (double)a->second.len / a->second.sr;
  const int cut = liveFxFrom(ti, mode, upto);
  return editTracks({ti}, "Freeze track", [&](Value& t) {
    fm::ObjBuilder z;
    z.set(K("clips"), t.get("clips"));
    z.set(K("fx"), t.get("fx"));
    z.set(K("mode"), Str(mode == Render::Pre ? "pre" : "post"));
    z.set(K("cut"), N(cut));
    z.set(K("at"), N((double)std::time(nullptr) * 1000));
    std::vector<Value> live;
    const Value F = t.get("fx");
    for (size_t i = 0; i < F.size(); ++i) if ((int)i >= cut && !isMidiFx(F.at(i))) live.push_back(F.at(i));
    t = with(t, "frz", z.build());
    t = with(t, "clips", fm::makeArr(cutAtSides(recordingClip(text(t.get("name")) + " (frozen)", buf, beatsFor(0, secs), secs, gainDb))));
    t = with(t, "fx", fm::makeArr(std::move(live)));
  });
}

bool Song::unfreezeTrack(int ti) {
  if (ti < 0 || ti >= (int)tracks.size() || !tracks[ti].frozen) return false;
  return editTracks({ti}, "Unfreeze track", [&](Value& t) {
    const Value z = t.get("frz"), F = z.get("fx"), L = t.get("fx");
    if (F.isArr()) {  // what was done to the live effects while it was frozen stays: knobs, new ones, deleted ones
      auto at = [](const std::vector<Value>& v, const std::string& id) { for (size_t k = 0; k < v.size(); ++k) if (text(v[k].get("id")) == id) return (int)k; return -1; };
      const int cut = z.get("cut").isNum() ? (int)z.get("cut").num() : (int)F.size();
      std::vector<Value> fx, live;
      for (size_t k = 0; k < L.size(); ++k) live.push_back(L.at(k));
      for (size_t i = 0; i < F.size(); ++i) {
        const int k = at(live, text(F.at(i).get("id")));
        if (k >= 0) fx.push_back(live[(size_t)k]);
        else if ((int)i < cut || isMidiFx(F.at(i))) fx.push_back(F.at(i));
      }
      for (size_t k = 0; k < live.size(); ++k)
        if (at(fx, text(live[k].get("id"))) < 0) {  // a new one: after the live effect it follows, the first one before the others
          int to = k ? at(fx, text(live[k - 1].get("id"))) + 1 : 0;
          if (!k) { to = (int)fx.size(); for (size_t q = 1; q < live.size() && to == (int)fx.size(); ++q) if (int p = at(fx, text(live[q].get("id"))); p >= 0) to = p; }
          fx.insert(fx.begin() + to, live[k]);
        }
      t = with(t, "fx", fm::makeArr(std::move(fx)));
    }
    t = with(t, "clips", z.get("clips").isArr() ? z.get("clips") : fm::emptyArr());
    t = without(t, "frz");
  });
}

bool Song::placeBounce(int ti, const std::string& buf, double gainDb, std::string* idOut) {
  auto a = audio.find(buf);
  if (ti < 0 || ti >= (int)tracks.size() || a == audio.end() || a->second.sr <= 0) return false;
  const double secs = (double)a->second.len / a->second.sr;
  fm::Tx t = fStore.begin("Bounce to a new audio track");
  const Value T = t.root().get("tracks"), o = T.at(ti);
  const std::string id = "t" + rid(), name = text(o.get("name"));
  fm::ObjBuilder n;
  n.set(K("id"), Str(id));
  n.set(K("kind"), Str("audio"));
  n.set(K("name"), Str(name + " (bounced)"));
  n.set(K("color"), o.get("color"));
  n.set(K("vol"), o.get("vol"));
  n.set(K("pan"), o.get("pan").isNum() ? o.get("pan") : N(0));
  n.set(K("mute"), Value::boolean(false));
  n.set(K("solo"), Value::boolean(false));
  n.set(K("fx"), fm::emptyArr());
  for (const char* k : {"split", "grp", "out", "ltNg"}) if (o.find(k)) n.set(K(k), o.get(k));  // it sits and plays where the original does
  n.set(K("clips"), fm::makeArr(cutAtSides(recordingClip(name + " bounce", buf, beatsFor(0, secs), secs, gainDb))));
  const int last = trackBlock(ti).back();
  std::vector<Value> out;
  for (size_t i = 0; i < T.size(); ++i) {
    out.push_back((int)i == ti ? with(o, "mute", Value::boolean(true)) : T.at(i));
    if ((int)i == last) out.push_back(n.build());
  }
  t.set(tracksP(), fm::makeArr(std::move(out)));
  if (idOut) *idOut = id;
  return t.commit();
}

// ---------------------------------------------------------------------------------------------------- the Stage's room

namespace {
double r4(double v) { return std::round(v * 1e4) / 1e4; }
double numOr(const Value& o, const char* k, double d) { const Value v = o.get(k); return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
}  // namespace

Value Song::space() const {
  const Value s = value().get("space");
  int nr = 0, nw = 0;
  const al::stage::RoomDef* R = al::stage::rooms(nr);
  const al::stage::Material* M = al::stage::wallMaterials(nw);
  fm::ObjBuilder o;
  o.set(K("on"), Value::boolean(truthy(s.get("on"))));
  o.set(K("room"), Str(R[al::stage::roomIndex(text(s.get("room")).c_str())].id));
  o.set(K("wall"), Str(M[al::stage::wallIndex(text(s.get("wall")).c_str())].id));
  o.set(K("out"), Str(text(s.get("out")) == "headphones" ? "headphones" : "speakers"));
  o.set(K("amt"), N(std::clamp(numOr(s, "amt", 0), -24.0, 12.0)));
  o.set(K("tail"), N(std::clamp(numOr(s, "tail", 100), 50.0, 200.0)));
  return o.build();
}

RoomTest Song::roomTest(int sound, double x, double y, double z, bool round) const {
  const Value s = space();
  RoomTest t;
  t.on = true;
  t.sound = sound;
  t.x = x; t.y = y; t.z = z;
  t.round = round;
  t.room = al::stage::roomIndex(text(s.get("room")).c_str());
  t.wall = al::stage::wallIndex(text(s.get("wall")).c_str());
  t.tail = numOr(s, "tail", 100);
  t.amt = numOr(s, "amt", 0);
  t.headphones = text(s.get("out")) == "headphones";
  return t;
}

bool Song::setSpace(const char* key, Value v, bool live) {
  fm::Tx t = tx(named("Stage").c_str(), live);
  Value s = t.root().get("space");
  if (!s.isObj()) s = fm::emptyObj();
  if (v.isNum()) v = N(r4(v.num()));
  t.set({Seg::key(K("space"))}, with(s, key, std::move(v)));
  return done(t, live);
}

Song::Spot Song::place(int ti) const {
  Spot p;
  const Value T = value().get("tracks");
  if (ti < 0 || (size_t)ti >= T.size()) return p;
  const Value s = T.at((size_t)ti).get("sp");
  p.on = truthy(s.get("on"));
  p.x = numOr(s, "x", fm::scene::kStageX); p.y = numOr(s, "y", fm::scene::kStageY); p.z = numOr(s, "z", fm::scene::kStageZ);
  p.w = std::clamp(numOr(s, "w", 1), 0.0, 1.0);
  p.amt = std::clamp(numOr(s, "amt", 0), -24.0, 12.0);
  return p;
}

bool Song::placed(int ti) const {
  const Value S = value(), T = S.get("tracks");
  if (ti < 0 || (size_t)ti >= T.size() || !fm::scene::spaceOn(S)) return false;
  return fm::scene::Builder(S).staged(T.at((size_t)ti));
}

bool Song::setPlace(int ti, const char* key, Value v, bool live) {
  if (ti < 0 || ti >= (int)tracks.size()) return false;
  const std::string w = key;
  fm::Tx t = tx(named(w == "w" ? "Width in the room" : w == "amt" ? "Share of the room" : w == "x" || w == "y" || w == "z" ? "Move in the room" : "Stage").c_str(), live);
  Value s = t.root().get("tracks").at((size_t)ti).get("sp");
  if (!s.isObj()) s = fm::emptyObj();
  if (v.isNum()) v = N(r4(v.num()));
  t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("sp"))}, with(s, key, std::move(v)));
  return done(t, live);
}

bool Song::movePlace(int ti, double x, double y, double z, bool live) {
  if (ti < 0 || ti >= (int)tracks.size() || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) return false;
  fm::Tx t = tx(named("Move in the room").c_str(), live);
  Value s = t.root().get("tracks").at((size_t)ti).get("sp");
  if (!s.isObj()) s = fm::emptyObj();
  s = with(with(with(with(s, "on", Value::boolean(true)), "x", N(r4(x))), "y", N(r4(y))), "z", N(r4(z)));
  t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("sp"))}, s);
  return done(t, live);
}

bool Song::placeTracks(const std::vector<PlaceAt>& list, const char* label) {
  if (list.empty()) return false;
  fm::Tx t = tx(named(label).c_str(), false);
  const Value T = t.root().get("tracks");
  std::vector<Value> out = items(T);
  bool any = false;
  for (const PlaceAt& a : list) {
    if (a.track < 0 || (size_t)a.track >= out.size() || !std::isfinite(a.x) || !std::isfinite(a.y) || !std::isfinite(a.z)) continue;
    Value s = out[(size_t)a.track].get("sp");
    if (!s.isObj()) s = fm::emptyObj();
    s = with(with(with(with(s, "on", Value::boolean(a.on)), "x", N(r4(a.x))), "y", N(r4(a.y))), "z", N(r4(a.z)));
    out[(size_t)a.track] = with(out[(size_t)a.track], "sp", s);
    any = true;
  }
  if (!any) return false;
  t.set(tracksP(), fm::makeArr(std::move(out)));
  return done(t, false);
}

}  // namespace fn::song
