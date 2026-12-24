// Fortuan Native: the rows of a drum kit (see drum_rows.h).
#include "pianoroll/drum_rows.h"

#include <algorithm>
#include <cctype>

#include "devices/drum_pads.h"

namespace fn::pr {
using fm::Value;

const char* kitGroupName(KitGroup g) {
  static const char* n[] = {"Drums", "Slices", "Percussion", "Cymbals", "Other notes"};
  return n[(int)g];
}
SkColor kitGroupColor(KitGroup g) {
  static const SkColor c[] = {0xffb79cf5, 0xff8aa0ff, 0xffff8fcb, 0xffb8cc6a, 0xff8b91a0};
  return c[(int)g];
}

namespace {
struct Kind { KitGroup group; int order; };
// by the pad's type, a recording by what it is called
Kind kindOf(const std::string& type, std::string name) {
  for (char& c : name) c = (char)std::tolower((unsigned char)c);
  auto is = [&](std::initializer_list<const char*> t) { return std::any_of(t.begin(), t.end(), [&](const char* k) { return type == k; }); };
  auto says = [&](std::initializer_list<const char*> t) { return type == "smp" && std::any_of(t.begin(), t.end(), [&](const char* k) { return name.find(k) != std::string::npos; }); };
  if (is({"kick", "kd"}) || says({"kick"})) return {KitGroup::Drums, 0};
  if (is({"snare"}) || says({"snare"})) return {KitGroup::Drums, 1};
  if (is({"rim"}) || says({"rimshot"})) return {KitGroup::Drums, 2};
  if (is({"clap"}) || says({"clap"})) return {KitGroup::Drums, 3};
  if (is({"tom"}) || says({" tom", "tom "})) return {KitGroup::Drums, 4};
  if (is({"chat"}) || says({"closed hat", "closed hi", "hihat", "hi-hat", "hi hat"})) return {KitGroup::Cymbals, 0};
  if (is({"ohat"}) || says({"open hat", "open hi"})) return {KitGroup::Cymbals, 1};
  if (is({"ride"}) || says({"ride"})) return {KitGroup::Cymbals, 2};
  if (is({"crash"}) || says({"crash", "cymbal"})) return {KitGroup::Cymbals, 3};
  if (is({"shaker", "perc", "cowbell"}) || says({"shaker", "conga", "bongo", "cowbell", "perc"})) return {KitGroup::Percussion, 0};
  if (type == "off") return {KitGroup::Drums, 9};
  return {KitGroup::Slices, 0};
}
}  // namespace

std::vector<DrumPad> padsOf(const Value& inst) {
  std::vector<DrumPad> out;
  if (!inst.isObj()) return out;
  auto is = [&](const char* id) {
    for (const char* k : {"type", "preset"}) if (const Value v = inst.get(k); v.isStr() && v.str() == id) return true;
    return false;
  };
  auto add = [&](int p, const std::string& type, const std::string& name, bool mute) {
    const Kind k = kindOf(type, name);
    out.push_back({p, name, dev::pads::typeOf(type).color, k.group, k.order, mute, type == "off"});
  };
  if (is("vxkit")) {  // the Mouth Kit's seven
    static const struct { int p; const char *type, *name; } K[] = {{36, "kick", "Kick"}, {38, "snare", "Snare"}, {42, "chat", "Closed hat"}, {46, "ohat", "Open hat"}, {39, "clap", "Clap"}, {37, "rim", "Rim"}, {45, "tom", "Tom"}};
    for (const auto& k : K) add(k.p, k.type, k.name, false);
  } else if (is("drums")) {
    dev::DeviceState d;
    if (const Value L = inst.get("pads"); L.isArr()) d.nest["pads"] = L;
    for (int i = 0; i < 16; ++i) {
      const Value t = dev::pads::at(d, i).get("type");
      add(36 + i, t.isStr() ? std::string(t.str()) : "off", dev::pads::name(d, i), dev::pads::muted(d, i));
    }
  }
  return out;
}

std::vector<DrumRow> drumRows(const std::vector<DrumPad>& pads, const std::array<bool, 128>& has, const std::set<int>& closed, bool hide) {
  std::vector<DrumPad> P;
  std::array<bool, 128> seen{};
  if (std::none_of(has.begin(), has.end(), [](bool b) { return b; })) hide = false;
  for (const DrumPad& d : pads) {
    const bool used = has[(size_t)d.p];
    seen[(size_t)d.p] = !d.empty;
    if (!d.empty && (used || !hide)) P.push_back(d);
  }
  for (int p = 0; p < 128; ++p)
    if (has[(size_t)p] && !seen[(size_t)p]) { DrumPad d; d.p = p; d.group = KitGroup::Other; P.push_back(d); }
  std::stable_sort(P.begin(), P.end(), [](const DrumPad& a, const DrumPad& b) {
    return a.group != b.group ? a.group > b.group : a.order != b.order ? a.order > b.order : a.p > b.p;
  });
  std::vector<DrumRow> out;
  for (const DrumPad& d : P) {
    const bool shut = closed.count((int)d.group) > 0;
    if (shut && !out.empty() && out.back().closed && out.back().group == d.group) {
      out.back().pitches.push_back(d.p);
      out.back().p = d.p;  // its lowest
    } else out.push_back({d.p, d.group, shut, {d.p}});
  }
  return out;
}

}  // namespace fn::pr
