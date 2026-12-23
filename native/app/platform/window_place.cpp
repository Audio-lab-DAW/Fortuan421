#include "platform/window_place.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>

#include "frame/json.h"

namespace fn {
namespace {
constexpr double kFirst = 0.85;

double shared(const Box& a, const Box& b) {
  const double w = std::min(a.x + a.w, b.x + b.w) - std::max(a.x, b.x), h = std::min(a.y + a.h, b.y + b.h) - std::max(a.y, b.y);
  return w > 0 && h > 0 ? w * h : 0;
}
std::filesystem::path fileIn(const std::string& dir) { return std::filesystem::u8path(dir + "/window-place.json"); }
}  // namespace

WindowPlace placeFrom(const std::string& kept, const std::vector<Display>& displays, double minW, double minH) {
  WindowPlace p;
  bool ok = false;
  const frame::Json j = frame::Json::parse(kept, &ok);
  const double w = ok ? j.getNum("w") : 0, h = ok ? j.getNum("h") : 0;
  if (w >= 1 && h >= 1 && std::isfinite(w) && std::isfinite(h)) {
    for (size_t i = 0; i < displays.size(); ++i) {
      if (displays[i].id != j.get("display")) continue;
      // all of it on the screen, also when the screen or its Dock has another size now
      const Box &a = displays[i].all, &f = displays[i].free;
      p.display = i;
      p.box.w = std::clamp(w, std::min(minW, f.w), f.w);
      p.box.h = std::clamp(h, std::min(minH, f.h), f.h);
      p.box.x = std::clamp(a.x + j.getNum("x"), f.x, f.x + f.w - p.box.w);
      p.box.y = std::clamp(a.y + j.getNum("y"), f.y, f.y + f.h - p.box.h);
      if (const auto* v = j.find("full")) p.full = v->boolean();
      if (const auto* v = j.find("max")) p.max = v->boolean();
      return p;
    }
  }
  const Box& f = displays[0].free;
  p.first = true;
  p.box.w = std::round(std::min(f.w, std::max(minW, f.w * kFirst)));
  p.box.h = std::round(std::min(f.h, std::max(minH, f.h * kFirst)));
  p.box.x = std::round(f.x + (f.w - p.box.w) / 2);
  p.box.y = std::round(f.y + (f.h - p.box.h) / 2);
  return p;
}

std::string placeText(const WindowPlace& p, const std::vector<Display>& displays) {
  size_t at = 0;
  for (size_t i = 1; i < displays.size(); ++i) if (shared(p.box, displays[i].all) > shared(p.box, displays[at].all)) at = i;
  const Display& d = displays[at];
  frame::Json j = frame::Json::object();
  j.set("display", d.id).set("x", p.box.x - d.all.x).set("y", p.box.y - d.all.y).set("w", p.box.w).set("h", p.box.h);
  j.set("full", p.full).set("max", p.max);
  return j.dump();
}

std::string readPlace(const std::string& dir) {
  std::ifstream f(fileIn(dir), std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

void writePlace(const std::string& dir, const std::string& text) {
  if (text == readPlace(dir)) return;
  std::ofstream(fileIn(dir), std::ios::binary) << text;
}

}  // namespace fn
