// Fortuan Native: the two main dials of every device (see main_dials.h).
#include "devices/main_dials.h"

#include <algorithm>
#include <map>

namespace fn::dev {

const MainDials& mainDials(const DeviceDef& d) {
  static const std::map<std::pair<bool, std::string>, MainDials> all = [] {
    std::map<std::pair<bool, std::string>, MainDials> m;
    auto inst = [&](const char* type, const char* a, const char* b, const char* slide) { m[{true, type}] = {a, b, slide}; };
    auto fx = [&](const char* type, const char* a, const char* b) { m[{false, type}] = {a, b, ""}; };
#include "devices/main_dials.inc"
    return m;
  }();
  static const MainDials none;
  const auto i = all.find({d.inst, d.type});
  return i == all.end() ? none : i->second;
}

std::string glideDial(const DeviceDef& d) {
  static const std::map<std::string, const char*> all = {{"acen", "glide"}, {"acid", "slide"}, {"bfly", "glide"}, {"fila", "glide"}, {"rmat", "glide"}, {"mlth", "glide"}, {"topo", "glide"},
                                                         {"thrt", "glide"}, {"quasar", "glide"}, {"vxsyn", "glide"}, {"cortex", "glide"}, {"sbass", "gl"}, {"venom", "gl"}};
  const auto i = all.find(d.type);
  return d.inst && i != all.end() ? i->second : "";
}

std::string mainNote(const DeviceDef& d, const std::string& key) {
  const MainDials& m = mainDials(d);
  if (key.empty() || (key != m.a && key != m.b)) return "";
  return std::string(" \xC2\xB7 One of the two dials that change ") + (d.inst ? "this instrument" : "this effect") + " the most: " + (key == m.a ? "first" : "second") + " on a Push and other controllers";
}

std::vector<const ParamDef*> dialOrder(const DeviceDef& d) {
  std::vector<const ParamDef*> o;
  const MainDials& m = mainDials(d);
  for (const std::string& k : {m.a, m.b}) if (const ParamDef* q = k.empty() ? nullptr : d.param(k)) o.push_back(q);
  for (const ParamDef& q : d.params) if (std::find(o.begin(), o.end(), &q) == o.end()) o.push_back(&q);
  return o;
}

}  // namespace fn::dev
