#include "devices/vol_shape.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace fn::dev::vshape {

namespace {
std::string text(const DeviceState& s, const char* k, const char* none = "") {
  const auto it = s.s.find(k);
  return it == s.s.end() ? none : it->second;
}
double number(const DeviceState& s, const char* k, double none) {
  const auto it = s.v.find(k);
  return it == s.v.end() || !std::isfinite(it->second) || it->second == 0 ? none : it->second;
}
bool ticked(const DeviceState& s, const char* k) { const std::string v = text(s, k, "0"); return !(v.empty() || v == "0" || v == "false" || v == "off"); }
}  // namespace

Start start(const DeviceState& s) {
  const std::string t = text(s, "trig");
  return t == "note" ? Start::Notes : t == "audio" ? Start::Hits : Start::Bars;
}

int bands(const DeviceState& s) { return std::clamp(std::atoi(text(s, "bnd", "1").c_str()), 1, 3); }

std::array<double, 2> splits(const DeviceState& s) { return {number(s, "x1", 150), number(s, "x2", 2500)}; }

std::array<bool, 3> follow(const DeviceState& s) {
  const int n = bands(s);
  if (n == 1) return {true, true, true};
  const std::string b = text(s, "bs", "100");
  auto on = [&](size_t i) { return i < b.size() && b[i] == '1'; };
  if (n == 2) return {on(0), false, on(1) || on(2)};
  return {on(0), on(1), on(2)};
}

void setFollow(DeviceState& s, std::array<bool, 3> on) {
  const bool two = bands(s) == 2;
  if (two) on[1] = false;
  if (!on[0] && !on[1] && !on[2]) on = {true, !two, true};
  if (two && on[0] && on[2]) on[1] = true;  // both of two is "All"
  s.s["bs"] = {on[0] ? '1' : '0', on[1] ? '1' : '0', on[2] ? '1' : '0'};
}

double cycle(const DeviceState& s) {
  static const struct { const char* k; double b; } kLen[] = {{"1/16", .25}, {"1/8", .5}, {"1/4", 1}, {"1/2", 2}, {"1", 4}, {"2", 8}, {"4", 16}};
  const std::string c = text(s, "cyc", "1/4");
  for (auto& q : kLen) if (c == q.k) return q.b;
  return 1;
}

bool idle(const std::string& type, const DeviceState& s, const std::string& key) {
  if (type == "ftvs") {
    if (key == "nf") return start(s) != Start::Notes;
    if (key == "thr") return start(s) != Start::Hits;
    if (key == "bs" || key == "x1") return bands(s) < 2;
    if (key == "x2") return bands(s) < 3;
    return false;
  }
  // a note value sets the time, the dial waits until it is Milliseconds (or Free) again
  if (key == "time" && (type == "delay" || type == "tdelay")) { const std::string v = text(s, "sync", "free"); return !v.empty() && v != "free"; }
  if (key == "time" && (type == "bdelay" || type == "vdelay")) return text(s, "sync", "1/4") != "free";
  if (key == "predelay" && type == "reverb") { const std::string v = text(s, "psync", "free"); return !v.empty() && v != "free"; }
  if (type == "util") return (key == "bmf" || key == "width") && ticked(s, "mono");          // nothing is left at the sides
  if (type == "duck" && key == "bq") return !ticked(s, "bd") || text(s, "fo", "all") == "spec";
  if (type == "tstop") {  // two of its settings belong to one effect each
    if (key == "stop") return text(s, "fx", "tape") != "tape";
    if (key == "slen") return text(s, "fx", "tape") != "stutter";
  }
  if (type == "bnotes") {
    const std::string sync = text(s, "sync", "off"), mode = text(s, "bmode", "free");
    const bool tied = !sync.empty() && sync != "off", own = tied && (mode == "steady" || mode == "half" || mode == "third"), rain = ticked(s, "auto");
    if (key == "grav") return tied;
    if (key == "bmode") return !tied;
    if (key == "fric") return own;
    if (key == "ivl") return !rain;
    if (key == "r2" || key == "r3" || key == "r4") return !rain || !tied;
    if (key == "range" || key == "seed") return number(s, "rdir", 0) <= 0 && (key == "range" || number(s, "rlen", 0) <= 0);
    if (key == "prate") {
      for (int i = 0; i < 8; ++i) if (!text(s, ("pg" + std::to_string(i)).c_str(), "").empty()) return false;
      return true;
    }
  }
  if (type == "etape") {  // each way of working has its own settings
    const std::string m = text(s, "mode", "One");
    std::string sync = text(s, "sync", "note");
    if (!sync.empty()) sync[0] = (char)std::tolower((unsigned char)sync[0]);
    const bool two = m == "Two" || m == "Bounce", pat = m == "Pattern", free = sync == "free";
    if (key == "time") return pat || !free;
    if (key == "note") return pat || free;
    if (key == "sync" || key == "lean") return pat;
    if (key == "timeR") return !two || !free;
    if (key == "noteR") return !two || free;
    if (key == "offset") return m != "One";
    if (key == "xfeed" || key == "xbias") return m != "Two";
    if (key == "patshape" || key == "patpan" || key == "patlen") return !pat;
    return false;
  }
  if (type == "sing") {  // in Drums mode hits have no pitch and no length
    if (text(s, "mode", "melody") == "drums") return key != "mode" && key != "resp" && key != "gate" && key != "vel";
    return key == "hlev" && text(s, "harm", "off") == "off";
  }
  if (type == "shaper") {
    if (key == "rate") { const std::string v = text(s, "rsync", "free"); return !v.empty() && v != "free"; }
    if (key == "fbase") return text(s, "tgt", "vol") != "filter";
  }
  return false;
}

}  // namespace fn::dev::vshape
