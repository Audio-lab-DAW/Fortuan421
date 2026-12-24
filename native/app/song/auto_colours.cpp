#include "song/auto_colours.h"

#include <algorithm>
#include <cstdio>
#include <vector>

#include "scene.h"
#include "song/song.h"

namespace fn::song {
namespace {
using fm::Value;
constexpr uint32_t kPal[] = {0xffffe08a, 0xff8fe3ff, 0xffb583ff, 0xffff9a8a, 0xff7fd0ff, 0xff8df0a6, 0xffff8fd0, 0xffffb454, 0xffa3b8ff, 0xffd6f06a};
constexpr size_t kPals = 10, kFirst = 4;  // the first four are the clip envelopes' own (volume, pan, cutoff, resonance)

std::string trackOf(const std::string& id) {  // "<kind>:<track>:<key>"
  const size_t a = id.find(':'), b = a == std::string::npos ? a : id.find(':', a + 1);
  return b == std::string::npos ? std::string() : id.substr(a + 1, b - a - 1);
}
template <class F> void eachAuto(const Value& root, F f) {  // the lanes with dots
  const Value P = root.get("pauto");
  if (const fm::ObjRep* o = P.obj())
    for (uint32_t i = 0; i < o->size(); ++i) if (o->valAt(i).size()) f(fm::keyText(o->keyAt(i)));
}
std::string hex(uint32_t c) { char t[8]; std::snprintf(t, sizeof t, "#%06x", c & 0xffffffu); return t; }
}  // namespace

AutoColours autoColours(const Value& root) {
  const Value saved = root.get("acol"), off = root.get("pautoOff");
  std::map<std::string, std::vector<std::pair<bool, std::string>>> of;
  eachAuto(root, [&](const std::string& id) { of[trackOf(id)].push_back({fm::scene::truthy(off.get(id)), id}); });
  AutoColours out;
  for (auto& [track, ids] : of) {
    std::sort(ids.begin(), ids.end());
    for (size_t n = 0; n < ids.size(); ++n) out[ids[n].second] = parseColor(saved.get("p:" + ids[n].second).str(), kPal[(kFirst + n) % kPals]);
  }
  return out;
}

uint32_t nextAutoColour(const AutoColours& c, const std::string& track) {
  size_t used[kPals] = {};
  for (const auto& [id, col] : c)
    if (trackOf(id) == track) for (size_t i = 0; i < kPals; ++i) if (kPal[i] == col) ++used[i];
  size_t best = kFirst;
  for (size_t n = 1; n < kPals; ++n) if (const size_t i = (kFirst + n) % kPals; used[i] < used[best]) best = i;
  return kPal[best];
}

void keepAutoColours(fm::Tx& tx, const Value& before) {
  const Value now = tx.root();
  if (now.get("pauto").sameNode(before.get("pauto")) && now.get("pautoOff").sameNode(before.get("pautoOff"))) return;
  Value A = now.get("acol");
  std::vector<std::string> bare;  // no saved colour yet
  eachAuto(now, [&](const std::string& id) { if (!A.isObj() || !A.find("p:" + id)) bare.push_back(id); });
  if (bare.empty()) return;
  std::sort(bare.begin(), bare.end());
  if (!A.isObj()) A = fm::emptyObj();
  const AutoColours was = autoColours(before);
  if (was.empty()) {  // a song without automation gets a set of them at once: as they would be drawn
    for (const auto& [id, c] : autoColours(now)) if (!A.find("p:" + id)) A = fm::objWith(A, fm::key("p:" + id), Value::str(hex(c)));
    tx.set({fm::Seg::key(fm::key("acol"))}, A);
    return;
  }
  AutoColours have;
  eachAuto(now, [&](const std::string& id) {
    if (const Value* s = A.find("p:" + id)) have[id] = parseColor(s->str(), kPal[kFirst]);
    else if (auto w = was.find(id); w != was.end()) have[id] = w->second;
  });
  for (const std::string& id : bare) {
    if (!have.count(id)) have[id] = nextAutoColour(have, trackOf(id));
    A = fm::objWith(A, fm::key("p:" + id), Value::str(hex(have[id])));
  }
  tx.set({fm::Seg::key(fm::key("acol"))}, A);
}
}  // namespace fn::song
