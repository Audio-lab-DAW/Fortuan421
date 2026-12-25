#include "song/song_key.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

#include "ai/studio.h"
#include "core/note_name.h"
#include "edits.h"
#include "pianoroll/drum_rows.h"
#include "pianoroll/extras.h"
#include "scene.h"
#include "song/song.h"

namespace fn::song {
using fm::Seg;
using fm::Value;

namespace {
std::string text(const Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }
double num(const Value& v, double d = 0) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, fm::key(k), std::move(v)); }
int pc(int p) { return ((p % 12) + 12) % 12; }

// a name such as "C#3" of this note; the octave does not count: songs from before 1.854 have another middle C in it
bool namesNote(const std::string& name, int note) {
  size_t used = 0;
  const auto n = readNote(name, middleC(), &used);
  return n && used == name.size() && pc(*n) == pc(note);
}

struct Span {
  int lo = 127, hi = 0;      // the notes
  double al = 24, ah = -24;  // the audio clips' Transpose
  bool notes = false, audio = false;
};

Value each(const Value& a, const std::function<Value(const Value&)>& f) {
  std::vector<Value> r;
  bool any = false;
  for (size_t i = 0; i < a.size(); ++i) {
    r.push_back(f(a.at(i)));
    any |= !r.back().sameNode(a.at(i));
  }
  return any ? fm::makeArr(std::move(r)) : a;
}

Value moveNotes(const Value& list, int d, Span* sp) {
  return each(list, [&](const Value& n) {
    const Value p = n.get("p");
    if (!p.isNum()) return n;
    const int v = (int)std::lround(p.num());
    if (sp) { sp->lo = std::min(sp->lo, v); sp->hi = std::max(sp->hi, v); sp->notes = true; }
    if (!d) return n;
    Value o = with(n, "p", Value::num(std::clamp(v + d, 0, 127)));
    if (const Value nm = n.get("nm"); nm.isStr() && namesNote(text(nm), v)) o = with(o, "nm", Value::str(noteName(v + d)));  // a step clip's row
    return o;
  });
}

// a clip, a set of takes, a list of either; d = 0 only measures
Value moveClip(const Value& v, int d, bool audio, Span* sp) {
  if (v.isArr()) return each(v, [&](const Value& x) { return moveClip(x, d, audio, sp); });
  if (!v.isObj()) return v;
  Value o = v;
  auto put = [&](const char* k, const Value& was, Value now) { if (!now.sameNode(was)) o = with(o, k, std::move(now)); };
  for (const char* k : {"notes", "clnS", "n"}) if (const Value a = v.get(k); a.isArr()) put(k, a, moveNotes(a, d, sp));
  for (const char* k : {"vers", "P", "cl"}) if (const Value a = v.get(k); a.isArr()) put(k, a, moveClip(a, d, audio, sp));
  if (const Value s = v.get("steps"), rows = s.get("rows"); rows.isArr())
    if (Value now = moveNotes(rows, d, sp); !now.sameNode(rows)) o = with(o, "steps", with(s, "rows", now));
  // a clip the chord lane writes knows its notes by a sum of them: without the new one it would count as edited by hand
  if (d && v.get("clnH").isStr() && text(v.get("clnH")) == pr::notesHash(Song::notesFrom(v.get("notes"))))
    o = with(o, "clnH", Value::str(pr::notesHash(Song::notesFrom(o.get("notes")))));
  if (audio && !text(v.get("buf")).empty() && v.get("len").isNum()) {
    const Value cd = v.get("cd");
    const double st = num(cd.get("st"));
    if (sp) { sp->al = std::min(sp->al, st); sp->ah = std::max(sp->ah, st); sp->audio = true; }
    if (d) {
      const double to = std::clamp(st + d, -24.0, 24.0);
      Value c = cd.isObj() ? cd : fm::emptyObj();
      c = std::fabs(to) < 1e-9 ? fm::objWithout(c, fm::key("st")) : with(c, "st", Value::num(to));
      o = c.obj() && c.obj()->size() ? with(o, "cd", c) : fm::objWithout(o, fm::key("cd"));
    }
  }
  return o;
}

// ---- devices with a key of their own (those set to the song's key follow it by themselves)
Value stepKey(const Value& v, int d) {
  if (v.isStr()) {
    const std::string s = text(v);
    if (s.empty() || s.find_first_not_of("0123456789") != std::string::npos) return v;
    return Value::str(std::to_string(pc(std::atoi(s.c_str()) + d)));
  }
  return Value::num(pc((int)std::lround(num(v)) + d));  // not set yet = C
}
Value moveDevices(const Value& list, int d, bool onlyKeystone) {
  return each(list, [&](const Value& f) {
    const std::string ty = text(f.get("type"));
    const Value p = f.get("p");
    if (!p.isObj()) return f;
    auto root = [&](const char* k) { return with(f, "p", with(p, k, stepKey(p.get(k), d))); };
    const std::string scale = text(p.get("scale"));
    if (ty == "ftrack" || ty == "serp") {  // the effects in its chains, and Serpent's own key
      const Value ch = p.get("ch");
      const Value now = each(ch, [&](const Value& c) { const Value x = c.get("fx"), y = moveDevices(x, d, onlyKeystone); return y.sameNode(x) ? c : with(c, "fx", y); });
      Value q = now.sameNode(ch) ? p : with(p, "ch", now);
      if (ty == "serp" && text(p.get("src")) == "scale") q = with(q, "root", stepKey(q.get("root"), d));
      return q.sameNode(p) ? f : with(f, "p", q);
    }
    if (ty == "kstone" || fm::scene::songNotesFx(ty)) return text(p.get("src")) == "scale" ? root("root") : f;
    if (onlyKeystone) return f;
    if (ty == "mutil" || ty == "nrand" || ty == "nseq") return scale.empty() || scale == "off" || scale == "project" ? f : root("root");
    if (ty == "bnotes") return scale.empty() || scale == "chromatic" ? f : root("tonic");
    if (ty == "pcorr" || ty == "voice") {
      const Value mask = p.get("mask");
      if (fm::scene::truthy(p.get("cus")) && mask.size() == 12) {
        std::vector<Value> m;
        for (int i = 0; i < 12; ++i) m.push_back(mask.at((size_t)pc(i - d)));
        return with(f, "p", with(p, "mask", fm::makeArr(std::move(m))));
      }
      const std::string sc = text(p.get("scaleN"));
      return sc.empty() || sc == "chrom" ? f : root("key");
    }
    return f;
  });
}

// the versions of a whole track that wait: t.tv.list[], each with clips and takes of its own
Value moveVersions(const Value& t, int d, bool audio, Span* sp) {
  const Value tv = t.get("tv"), L = tv.get("list");
  if (!L.isArr()) return t;
  const Value now = each(L, [&](const Value& v) {
    Value o = v;
    for (const char* k : {"clips", "tk"}) if (const Value c = v.get(k); !c.isNull()) if (Value n = moveClip(c, d, audio, sp); !n.sameNode(c)) o = with(o, k, n);
    return o;
  });
  return now.sameNode(L) ? t : with(t, "tv", with(tv, "list", now));
}

Value keyedTrack(Value t, int d) {
  const bool audio = text(t.get("kind")) == "audio";
  for (const char* k : {"clips", "tk"}) if (const Value c = t.get(k); !c.isNull()) if (Value now = moveClip(c, d, audio, nullptr); !now.sameNode(c)) t = with(t, k, now);
  if (const Value now = moveVersions(t, d, audio, nullptr); !now.sameNode(t)) t = now;
  if (const Value fx = t.get("fx"); fx.isArr()) if (Value now = moveDevices(fx, d, false); !now.sameNode(fx)) t = with(t, "fx", now);
  if (const Value I = t.get("inst"); text(I.get("preset")) == "vxsyn")
    if (const Value k = I.get("key"); k.isStr()) if (Value now = stepKey(k, d); !fm::equal(now, k)) t = with(t, "inst", with(I, "key", now));
  return with(t, "kmv", Value::num(keyMoved(t) + d));
}

// the mix snapshots, and with them the mixes of the sections, hold the effects' dials too: {track id: {fx: {effect id: {on, t, p}}}}
Value moveMixes(const Value& snaps, const std::map<std::string, std::pair<int, bool>>& by) {
  return each(snaps, [&](const Value& s) {
    const Value d = s.get("d"), was = d.get("tracks");
    Value rows = was;
    for (auto& [id, how] : by) {
      const Value row = was.get(id.c_str()), F = row.get("fx");
      if (!F.isObj()) continue;
      Value now = F;
      for (uint32_t i = 0; i < F.obj()->size(); ++i) {
        const Value q = F.obj()->valAt(i);
        if (!q.get("p").isObj()) continue;
        const Value p = moveDevices(fm::makeArr({with(q, "type", q.get("t"))}), how.first, false).at(0).get("p");
        if (!p.sameNode(q.get("p"))) now = fm::objWith(now, F.obj()->keyAt(i), with(q, "p", p));
      }
      if (!now.sameNode(F)) rows = with(rows, id.c_str(), with(row, "fx", now));
    }
    return rows.sameNode(was) ? s : with(s, "d", with(d, "tracks", rows));
  });
}

// the same tracks' clips kept elsewhere: {track id: clips} (Live pages, the song behind them) or {track id: {scene id: clip}}
Value moveMap(const Value& m, const std::map<std::string, std::pair<int, bool>>& by, Span* sp = nullptr) {
  if (!m.isObj()) return m;
  Value o = m;
  for (auto& [id, d] : by) {
    const Value c = m.get(id.c_str());
    if (c.isArr()) { if (Value now = moveClip(c, d.first, d.second, sp); !now.sameNode(c)) o = with(o, id.c_str(), now); continue; }
    if (!c.isObj()) continue;
    Value row = c;
    for (uint32_t i = 0; i < c.obj()->size(); ++i) {
      const Value x = c.obj()->valAt(i);
      if (Value now = moveClip(x, d.first, d.second, sp); !now.sameNode(x)) row = fm::objWith(row, c.obj()->keyAt(i), now);
    }
    if (!row.sameNode(c)) o = with(o, id.c_str(), row);
  }
  return o;
}
// everything of these tracks that is not in S.tracks
Value moveAway(Value R, const std::map<std::string, std::pair<int, bool>>& by, Span* sp = nullptr) {
  if (const Value s = R.get("ses"), sl = s.get("sl"); sl.isObj()) if (Value now = moveMap(sl, by, sp); !now.sameNode(sl)) R = with(R, "ses", with(s, "sl", now));
  if (const Value L = R.get("live"); L.isObj()) {
    Value to = L;
    if (const Value g = L.get("song"); g.isObj()) if (Value now = moveMap(g, by, sp); !now.sameNode(g)) to = with(to, "song", now);
    const Value pg = L.get("pg");
    if (Value now = each(pg, [&](const Value& p) { const Value t = p.get("t"), n = moveMap(t, by, sp); return n.sameNode(t) ? p : with(p, "t", n); }); !now.sameNode(pg)) to = with(to, "pg", now);
    if (!to.sameNode(L)) R = with(R, "live", to);
  }
  const Value S = R.get("shelf");
  if (S.isArr())
    if (Value now = each(S, [&](const Value& q) {
          const auto it = by.find(text(q.get("tk")));
          if (it == by.end()) return q;
          const Value c = q.get("c"), n = moveClip(c, it->second.first, it->second.second, sp);
          return n.sameNode(c) ? q : with(q, "c", n);
        }); !now.sameNode(S)) R = with(R, "shelf", now);
  return R;
}

bool sliced(const Value& inst) {  // the Slice window's sampler: each slice its own sound on one key
  const Value z = inst.get("zones");
  size_t n = 0;
  for (size_t i = 0; i < z.size(); ++i)
    n += text(z.at(i).get("name")).rfind("Slice ", 0) == 0 && z.at(i).get("lo").isNum() && z.at(i).get("lo").num() == num(z.at(i).get("hi"), -1);
  return n > 1 && n * 2 > z.size();
}
}  // namespace

int keyMoved(const Value& v) { return (int)std::lround(num(v.get("kmv"))); }

bool keyTrack(const Value& t) {
  const std::string kind = text(t.get("kind"));
  if (kind == "group" || kind == "return" || kind == "bus") return false;
  return kind != "audio" || t.get("clips").size() || t.get("tk").size();
}

KeyStay keyStay(const Value& t) {
  if (t.get("frz").isObj()) return {"frozen, unfreeze it first", false};
  if (text(t.get("kind")) == "audio") return {"audio", true};
  const Value I = t.get("inst");
  if (!pr::padsOf(I).empty()) return {"drum kit", true};
  if (text(I.get("preset")) == "venom" && (num(I.get("acn")) != 0 || num(I.get("bcn")) != 0)) return {"cast", true};
  if (sliced(I)) return {"slices", true};
  if (ai::isDrumRole(ai::roleOf(t))) return {"drums", true};
  return {};
}

KeyRoom keyRoom(const Song& s, const std::set<std::string>& ids) {
  KeyRoom r;
  const Value R = s.value(), T = R.get("tracks");
  for (size_t i = 0; i < T.size(); ++i) {
    const Value t = T.at(i);
    const std::string id = text(t.get("id"));
    if (!ids.count(id)) continue;
    const bool audio = text(t.get("kind")) == "audio";
    Span sp;
    moveClip(t.get("clips"), 0, audio, &sp);
    moveClip(t.get("tk"), 0, audio, &sp);
    moveVersions(t, 0, audio, &sp);
    moveAway(R, {{id, {0, audio}}}, &sp);
    int lo = -127, hi = 127;
    if (sp.notes) { lo = -std::max(0, sp.lo); hi = 127 - std::min(127, sp.hi); }
    if (sp.audio) { lo = std::max(lo, (int)std::ceil(-24 - sp.al)); hi = std::min(hi, (int)std::floor(24 - sp.ah)); }
    if (lo > r.lo) { r.lo = lo; r.low = text(t.get("name")); }
    if (hi < r.hi) { r.hi = hi; r.high = text(t.get("name")); }
  }
  return r;
}

bool Song::moveKey(const std::map<std::string, int>& to, int total, bool live, const std::set<std::string>* apart) {
  const int all = total - keyMoved(value());
  std::map<std::string, std::pair<int, bool>> by;  // track id -> how far now, audio
  {
    const Value T = value().get("tracks");
    for (size_t i = 0; i < T.size(); ++i) {
      const auto it = to.find(text(T.at(i).get("id")));
      if (it == to.end()) continue;
      if (const int d = it->second - keyMoved(T.at(i))) by[it->first] = {d, text(T.at(i).get("kind")) == "audio"};
    }
  }
  if (!all && by.empty() && !apart) return false;
  fm::Tx t = tx("Song key", live);
  Value R = t.root();
  const Value was = R;
  std::vector<Value> T;
  for (size_t i = 0; i < R.get("tracks").size(); ++i) {
    Value v = R.get("tracks").at(i);
    if (const auto it = by.find(text(v.get("id"))); it != by.end()) v = keyedTrack(v, it->second.first);
    else if (all && !keyTrack(v))  // a Keystone reverb on a group or a return rings in the song's key
      if (const Value fx = v.get("fx"), now = moveDevices(fx, all, true); !now.sameNode(fx)) v = with(v, "fx", now);
    T.push_back(v);
  }
  R = moveAway(R, by);
  if (const Value S = R.get("snaps"); S.isArr()) if (Value now = moveMixes(S, by); !now.sameNode(S)) R = with(R, "snaps", now);
  if (apart) {  // linked copies share their notes: where one moved and another stayed, those that stayed go on as a family of their own
    std::set<std::string> moved, stay;
    std::map<std::string, std::string> own;
    auto went = [&](const Value& v) { return apart->count(text(v.get("id"))) > 0; };
    for (const Value& v : T) for (size_t c = 0; c < v.get("clips").size(); ++c) if (const std::string L = text(v.get("clips").at(c).get("link")); !L.empty()) (went(v) ? moved : stay).insert(L);
    for (const std::string& L : stay) if (moved.count(L)) own[L] = "lk" + fm::edits::newId();
    if (!own.empty())
      for (Value& v : T) {
        if (went(v)) continue;
        const Value C = v.get("clips");
        const Value now = each(C, [&](const Value& c) { const auto it = own.find(text(c.get("link"))); return it == own.end() ? c : with(c, "link", Value::str(it->second)); });
        if (!now.sameNode(C)) v = with(v, "clips", now);
      }
  }
  R = with(R, "tracks", fm::makeArr(std::move(T)));
  if (all) {
    if (const Value C = R.get("chords"); C.isArr()) R = with(R, "chords", each(C, [&](const Value& c) { return with(c, "r", Value::num(pc((int)std::lround(num(c.get("r"))) + all))); }));
    if (const Value k = R.get("prKey"); k.isObj()) R = with(R, "prKey", with(k, "root", Value::num(pc((int)std::lround(num(k.get("root"))) + all))));
    if (const Value fx = R.get("mfx"); fx.isArr()) R = with(R, "mfx", moveDevices(fx, all, true));
    if (const Value A = R.get("arch"); A.isArr())  // brought back later, they fit the song
      R = with(R, "arch", each(A, [&](const Value& a) {
                 const Value L = a.get("tracks");
                 if (!L.isArr()) return a;
                 const Value now = each(L, [&](const Value& x) { return keyTrack(x) && keyStay(x).why.empty() ? keyedTrack(x, all) : x; });
                 return now.sameNode(L) ? a : with(a, "tracks", now);
               }));
    R = with(R, "kmv", Value::num(total));
  }
  bool any = false;
  for (const char* k : {"tracks", "ses", "live", "shelf", "chords", "prKey", "mfx", "arch", "snaps", "kmv"})
    if (const Value v = R.get(k); !v.isNull() && !v.sameNode(was.get(k))) { t.set({Seg::key(fm::key(k))}, v); any = true; }
  // (not through done(): linked copies on tracks that stay would follow the ones that move)
  const bool ok = any && t.commit();
  if (live && ok) fLive = true;
  return ok;
}

}  // namespace fn::song
