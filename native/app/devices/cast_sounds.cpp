// Fortuan Native: the casts that come with the app (devices/casts.json, made by tools/native-lab/ballistic_sounds.cpp out of
// Fortuan's own instruments). They have numbers under 0, are never copied into a song and never change: a song or a preset
// only holds the number. docs/native-ui/devices.md, "Casts".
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

}  // namespace fn::dev::cast
