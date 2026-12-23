// Fortuan Native: favourites and colour tags of the Browser (see tags.h).
#include "devices/tags.h"

#include <algorithm>

#include "devices/own_presets.h"
#include "json.h"
#include "value.h"

namespace fn::dev {
using fm::Value;

const uint32_t kTagColors[kTags] = {0xffe5484d, 0xfff76b15, 0xffffc53d, 0xff46a758, 0xff12a594, 0xff3e63dd, 0xff8e4ec6, 0xffd6409f};
const char* const kTagColorNames[kTags] = {"Red", "Orange", "Yellow", "Green", "Teal", "Blue", "Purple", "Pink"};

int tagOfColor(uint32_t argb) {
  for (int i = 0; i < kTags; ++i) if (kTagColors[i] == argb) return i + 1;
  return 0;
}

int tagsIn(unsigned bits) {
  int n = 0;
  for (int t = 1; t <= kTags; ++t) n += (bits & tagBit(t)) != 0;
  return n;
}
int firstTag(unsigned bits) {
  for (int t = 1; t <= kTags; ++t) if (bits & tagBit(t)) return t;
  return 0;
}

void Tags::fromText(const std::string& json) {
  *this = Tags();
  Value v;
  std::string err;
  if (json.empty() || !fm::json::read(json, v, err) || !v.isObj()) return;
  const Value N = v.get("names"), F = v.get("favs"), I = v.get("items");
  for (size_t i = 0; N.isArr() && i < N.size() && i < fNames.size(); ++i) if (N.at(i).isStr()) fNames[i] = OwnPresets::clean(std::string(N.at(i).str()));
  for (size_t i = 0; F.isArr() && i < F.size(); ++i) if (F.at(i).isStr()) setFav(std::string(F.at(i).str()), true);
  for (size_t i = 0; I.isArr() && i < I.size(); ++i){  // [key, tag, more tags]
    const Value it = I.at(i);
    if (!it.isArr() || it.size() < 2 || !it.at(0).isStr()) continue;
    unsigned bits = 0;
    for (size_t k = 1; k < it.size(); ++k) if (it.at(k).isNum()) bits |= tagBit((int)it.at(k).num());
    set(std::string(it.at(0).str()), bits);
  }
}

std::string Tags::toText() const {
  std::vector<Value> n, f, it;
  for (auto& s : fNames) n.push_back(Value::str(s));
  for (auto& s : fFavs) f.push_back(Value::str(s));
  for (auto& [k, bits] : fItems) {
    std::vector<Value> one{Value::str(k)};
    for (int t = 1; t <= kTags; ++t) if (bits & tagBit(t)) one.push_back(Value::num(t));
    it.push_back(fm::makeArr(std::move(one)));
  }
  fm::ObjBuilder o;
  o.set(fm::key("names"), fm::makeArr(std::move(n)));
  o.set(fm::key("favs"), fm::makeArr(std::move(f)));
  o.set(fm::key("items"), fm::makeArr(std::move(it)));
  return fm::json::toText(o.build());
}

unsigned Tags::of(const std::string& key) const {
  auto it = fItems.find(key);
  return it == fItems.end() ? 0 : it->second;
}
void Tags::set(const std::string& key, unsigned bits) {
  bits &= kAllTags;
  if (!bits) fItems.erase(key);
  else fItems[key] = bits;
}
bool Tags::fav(const std::string& key) const { return std::find(fFavs.begin(), fFavs.end(), key) != fFavs.end(); }
void Tags::setFav(const std::string& key, bool on) {
  if (fav(key) == on) return;
  if (on) fFavs.push_back(key);
  else fFavs.erase(std::find(fFavs.begin(), fFavs.end(), key));
}
std::string Tags::name(int tag) const {
  if (tag < 1 || tag > kTags) return "";
  return named(tag) ? fNames[(size_t)tag - 1] : kTagColorNames[tag - 1];
}
void Tags::rename(int tag, const std::string& name) {
  if (tag < 1 || tag > kTags) return;
  const std::string n = OwnPresets::clean(name);
  fNames[(size_t)tag - 1] = n == kTagColorNames[tag - 1] ? "" : n;
}
int Tags::count(int tag) const {
  int n = 0;
  for (auto& [k, bits] : fItems) n += (bits & tagBit(tag)) != 0;
  return n;
}
void Tags::clear(int tag) {
  if (tag < 1 || tag > kTags) return;
  for (auto it = fItems.begin(); it != fItems.end();) {
    it->second &= ~tagBit(tag);
    it = it->second ? std::next(it) : fItems.erase(it);
  }
}
void Tags::moved(const std::string& from, const std::string& to) {
  const unsigned t = of(from);
  const bool f = fav(from);
  set(from, 0);
  setFav(from, false);
  if (to.empty()) return;
  if (t) set(to, t);
  if (f) setFav(to, true);
}

}  // namespace fn::dev
