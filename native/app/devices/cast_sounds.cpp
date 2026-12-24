// Fortuan Native: the casts that come with the app (devices/casts.json, made by tools/native-lab/ballistic_sounds.cpp out of
// Fortuan's own instruments). They have numbers under 0, are never copied into a song and never change: a song or a preset
// only holds the number. docs/native-ui/devices.md, "Casts".
#include <algorithm>
#include <string>

#include "core/ui/resources.h"
#include "devices/cast.h"
#include "json.h"

namespace fn::dev::cast {
using fm::Value;

const Value& builtIns() {
  static const Value all = [] {
    Value v;
    std::string err;
    if (const auto* b = res::find("devices/casts.json")) fm::json::read(std::string((const char*)b->data, b->size), v, err);
    return v;
  }();
  return all;
}

Value builtIn(long long n) {
  const Value& all = builtIns();
  for (size_t i = 0; n < 0 && i < all.size(); ++i)
    if ((long long)all.at(i).get("k").num() == n) return all.at(i);
  return Value();
}

const std::vector<Shelf>& shelves() {
  static const std::vector<Shelf> all = [] {
    std::vector<Shelf> v;
    for (size_t i = 0; i < builtIns().size(); ++i) {
      const Value r = builtIns().at(i);
      const std::string group(r.get("group").str());
      auto at = std::find_if(v.begin(), v.end(), [&](const Shelf& s) { return s.name == group; });
      if (at == v.end()) at = v.insert(v.end(), {group, {}});
      at->sounds.push_back({(long long)r.get("k").num(), std::string(r.get("name").str())});
    }
    return v;
  }();
  return all;
}

}  // namespace fn::dev::cast
