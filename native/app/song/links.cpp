// Fortuan Native (task W1-C): linked clips, as in the web app. Clips with the same c.link share their content: MIDI clips the
// notes, controllers and bend range, audio clips the gain and the warp, both their envelopes. Envelopes are shared in content
// time (clip time + offset), so a copy that starts later in the content keeps them in step. Where a clip sits, its length,
// offset, fades, name, mute and bypassed envelopes stay its own. Song::done calls this for every edit, live drags too: the
// clip that differs from the song before the edit is the edited one, and its copies change in the same undo step.
#include <cmath>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "song/song.h"

namespace fn::song {
namespace {
using fm::Seg;
using fm::Value;

double num(const Value& v) { return v.tag() == Value::Num ? v.num() : 0; }
std::string text(const Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }
bool midi(const Value& c) { return c.get("notes").isArr(); }
Value put(const Value& c, const char* k, const Value& v) {
  if (v.tag() == Value::Null) return c.find(k) ? fm::objWithout(c, fm::key(k)) : c;
  return fm::objWith(c, fm::key(k), v);
}
const std::vector<const char*>& fields(bool isMidi) {
  static const std::vector<const char*> M = {"notes", "groove", "cc", "pbr", "ver", "vers"}, A = {"gain", "warp"};
  return isMidi ? M : A;
}

Value shifted(const Value& o, const char* k, double d) { return o.find(k) ? put(o, k, Value::num(std::round((num(o.get(k)) + d) * 1e6) / 1e6)) : o; }
Value shiftPts(const Value& pts, double d) {
  if (!pts.isArr() || std::fabs(d) < 1e-9) return pts;
  std::vector<Value> r;
  for (size_t i = 0; i < pts.size(); ++i) r.push_back(shifted(pts.at(i), "b", d));
  return fm::makeArr(std::move(r));
}

// src's envelopes in dst's clip time; a key src does not have is emptied
Value envelopes(const Value& src, Value dst) {
  const double d = num(src.get("off")) - num(dst.get("off"));
  for (const char* f : {"env", "envL"}) {
    const Value S = src.get(f), D = dst.get(f);
    if (!S.isObj() && !D.isObj()) continue;
    fm::ObjBuilder o;
    if (D.isObj() && std::string(f) == "env")
      for (uint32_t i = 0; i < D.obj()->size(); ++i) if (!S.isObj() || !S.find(fm::keyText(D.obj()->keyAt(i)))) o.set(D.obj()->keyAt(i), fm::makeArr({}));
    if (S.isObj())
      for (uint32_t i = 0; i < S.obj()->size(); ++i) {
        Value v = S.obj()->valAt(i);
        if (std::string(f) == "env") v = shiftPts(v, d);
        else if (v.isArr()) {
          std::vector<Value> L;
          for (size_t q = 0; q < v.size(); ++q) L.push_back(shifted(shifted(put(v.at(q), "pts", shiftPts(v.at(q).get("pts"), d)), "s", d), "e", d));
          v = fm::makeArr(std::move(L));
        }
        o.set(S.obj()->keyAt(i), v);
      }
    dst = put(dst, f, o.build());
  }
  return dst;
}
}  // namespace

void Song::shareLinked(fm::Tx& t) {
  const Value before = value().get("tracks"), T = t.root().get("tracks");
  if (before.sameNode(T)) return;
  struct At { size_t t, c; };
  std::vector<At> edited;
  std::unordered_map<std::string, Value> old;  // the linked clips before the edit, on the tracks that changed
  bool have = false;
  for (size_t i = 0; i < T.size(); ++i) {
    if (i < before.size() && before.at(i).sameNode(T.at(i))) continue;
    const Value C = T.at(i).get("clips");
    if (i < before.size() && before.at(i).get("clips").sameNode(C)) continue;
    for (size_t j = 0; j < C.size(); ++j) if (!text(C.at(j).get("link")).empty()) edited.push_back({i, j});
  }
  if (edited.empty()) return;
  for (size_t i = 0; i < before.size(); ++i) {
    const Value C = before.at(i).get("clips");
    for (size_t j = 0; j < C.size(); ++j) if (!text(C.at(j).get("link")).empty()) { old[text(C.at(j).get("id"))] = C.at(j); have = true; }
  }
  if (!have) return;
  std::map<std::string, bool> did;  // one edited clip per link and change speaks for the others
  for (const At& e : edited) {
    const Value c = T.at(e.t).get("clips").at(e.c);
    const std::string L = text(c.get("link"));
    auto it = old.find(text(c.get("id")));
    if (it == old.end() || it->second.sameNode(c) || text(it->second.get("link")) != L || did[L]) continue;
    const Value& o = it->second;
    const bool m = midi(c);
    if (m != midi(o)) continue;
    bool content = false, env = false;
    for (const char* k : fields(m)) content = content || !fm::equal(c.get(k), o.get(k));
    if (num(c.get("off")) == num(o.get("off")) && num(c.get("len")) == num(o.get("len")))  // a move, resize or split is no edit to share
      env = !fm::equal(c.get("env"), o.get("env")) || !fm::equal(c.get("envL"), o.get("envL"));
    if (!content && !env) continue;
    did[L] = true;
    for (size_t i = 0; i < T.size(); ++i) {
      const Value C = T.at(i).get("clips");
      for (size_t j = 0; j < C.size(); ++j) {
        Value d = C.at(j);
        if ((i == e.t && j == e.c) || text(d.get("link")) != L || midi(d) != m) continue;
        if (content) for (const char* k : fields(m)) d = put(d, k, c.get(k));
        if (env) d = envelopes(c, d);
        t.set({Seg::key(fm::key("tracks")), Seg::idx((uint32_t)i), Seg::key(fm::key("clips")), Seg::idx((uint32_t)j)}, d);
      }
    }
  }
}

}  // namespace fn::song
