// Fortuan Native: versions of a MIDI clip (task: the note editor, stage 6, 24 Dec 2026). The clip holds the version that
// plays, as always; `ver` is its letter and `vers` keeps the others: [{n: "A", notes, cc, pbr}]. A clip that never got a
// second version has neither key.
#include <algorithm>

#include "edits.h"
#include "song/song.h"

namespace fn::song {
using fm::Value;

namespace {
constexpr const char* kKept[] = {"notes", "groove", "cc", "pbr"};  // what a version is made of
std::string letter(const Value& v, const char* k) { const Value s = v.get(k); return s.isStr() ? std::string(s.str()) : std::string(); }
std::string current(const Value& c) { const std::string s = letter(c, "ver"); return s.empty() ? "A" : s; }

void put(Value& c, const std::string& now, std::vector<Value> others) {
  if (others.empty()) {
    c = fm::objWithout(fm::objWithout(c, fm::key("ver")), fm::key("vers"));
    return;
  }
  std::sort(others.begin(), others.end(), [](const Value& a, const Value& b) { return letter(a, "n") < letter(b, "n"); });
  c = fm::objWith(fm::objWith(c, fm::key("ver"), Value::str(now)), fm::key("vers"), fm::makeArr(std::move(others)));
}
Value taken(const Value& c) {  // the version that plays now, to be kept
  fm::ObjBuilder b;
  b.set(fm::key("n"), Value::str(current(c)));
  for (const char* k : kKept) if (c.find(k)) b.set(fm::key(k), c.get(k));
  return b.build();
}
std::vector<Value> others(const Value& c) {
  std::vector<Value> r;
  const Value a = c.get("vers");
  for (size_t i = 0; a.isArr() && i < a.size(); ++i) if (!letter(a.at(i), "n").empty()) r.push_back(a.at(i));
  return r;
}
bool swapTo(Value& c, const std::string& name) {
  std::vector<Value> o = others(c);
  const auto at = std::find_if(o.begin(), o.end(), [&](const Value& v) { return letter(v, "n") == name; });
  if (at == o.end()) return false;
  const Value to = *at;
  *at = taken(c);
  for (const char* k : kKept) c = to.find(k) ? fm::objWith(c, fm::key(k), to.get(k)) : c.find(k) ? fm::objWithout(c, fm::key(k)) : c;
  put(c, name, std::move(o));
  return true;
}
}  // namespace

std::vector<std::string> Song::clipVersions(const std::string& id, std::string* now) const {
  const Value c = clipValue(id);
  std::vector<std::string> r{current(c)};
  if (now) *now = r[0];
  for (const Value& v : others(c)) r.push_back(letter(v, "n"));
  std::sort(r.begin(), r.end());
  return r;
}

std::string Song::newClipVersion(const std::string& id) {
  const std::vector<std::string> have = clipVersions(id);
  std::string name;
  for (char ch = 'A'; ch <= 'Z' && name.empty(); ++ch) if (std::find(have.begin(), have.end(), std::string(1, ch)) == have.end()) name = std::string(1, ch);
  if (name.empty()) return {};
  const bool ok = editClip(id, "New clip version", [&](Value& c) {
    if (!c.get("notes").isArr()) return false;
    std::vector<Value> o = others(c);
    o.push_back(taken(c));
    put(c, name, std::move(o));  // it starts as a copy of the one it came from
    return true;
  });
  return ok ? name : std::string();
}

bool Song::useClipVersion(const std::string& id, const std::string& name) {
  return editClip(id, "Clip version", [&](Value& c) { return swapTo(c, name); });
}

bool Song::dropClipVersion(const std::string& id, const std::string& name) {
  return editClip(id, "Delete clip version", [&](Value& c) {
    std::vector<Value> o = others(c);
    if (o.empty()) return false;
    if (current(c) == name) {  // the one before it plays then, or the next
      std::string to = letter(o[0], "n");
      for (const Value& v : o) if (letter(v, "n") < name) to = letter(v, "n");
      swapTo(c, to);
      o = others(c);
    }
    const size_t n = o.size();
    o.erase(std::remove_if(o.begin(), o.end(), [&](const Value& v) { return letter(v, "n") == name; }), o.end());
    if (o.size() == n) return false;
    const std::string now = current(c);
    put(c, now, o);
    if (o.empty() && now != "A") c = fm::objWith(c, fm::key("ver"), Value::str(now));  // B stays B
    return true;
  });
}

}  // namespace fn::song
