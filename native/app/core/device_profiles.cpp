#include "core/device_profiles.h"

#include <cstdlib>
#include <regex>

namespace fn {
namespace {
struct Model {
  const char* pattern;
  const char* name;
  double maxRate = 0;  // 0 and -1 = as the family
  int bits = 0, ins = -1, outs = -1;
  std::vector<const char*> tips = {};
};
struct Family {
  const char* id;
  const char* name;
  bool dac;
  const char* pattern;
  double maxRate;
  int bits, ins, outs;
  std::vector<Model> models;
  std::vector<const char*> tips;
};

const std::vector<Family>& families() {
  static const std::vector<Family> f = {
      {"gryphon", "iFi xDSD Gryphon", true, R"(gryphon|griffin|ifi \(by amr\)|\bifi\b|amr hd usb)", 768000, 32, 0, 2, {},
       {"Pick the digital filter Bit-Perfect for the most neutral sound.", "Switch XBass II and XSpace off while mixing.",
        "Set loudness with its own knob and leave the computer at 100 %.", "Other iFi DACs use the same name; the limits shown are the Gryphon's."}},
      {"chord", "Chord DAC", true, "chord|mojo|hugo|qutest|poly", 768000, 32, 0, 2,
       {{"mojo ?2", "Chord Mojo 2", 0, 0, -1, -1, {"Switch its tone controls and crossfeed off while mixing."}},
        {"mojo", "Chord Mojo"},
        {"hugo ?2", "Chord Hugo 2", 0, 0, -1, -1, {"The white filter (incisive neutral) is the reference setting.", "Line level mode switches off when it is powered off and on again."}},
        {"qutest", "Chord Qutest", 0, 0, -1, -1, {"It has no volume control and always plays at full level: set loudness on your amplifier or speakers."}}},
       {"Volume is set on the DAC itself. Leave the computer at 100 %.", "It needs no driver on a Mac; Windows needs Chord's driver."}},
      {"topping", "Topping DAC", true, R"(topping|\b(e30|e50|e70|d10s?|d30|d50|d70|d90|dx3|dx5|dx7)\b)", 768000, 32, 0, 2,
       {{"d10", "Topping D10s", 384000}},
       {"Most models go up to 768 kHz over USB, the D10s to 384 kHz.", "In DAC mode the volume is set on your amplifier, in preamp mode on the DAC."}},
      {"fiio", "FiiO DAC", true, R"(fiio|\b(k5 ?pro|k7|k9|ka3|ka5|btr5|btr7|q3|q5)\b)", 384000, 32, 0, 2,
       {{"k5", "FiiO K5 Pro", 768000}, {"k9", "FiiO K9 Pro"}, {"k7", "FiiO K7"}},
       {"Every listed FiiO model reaches 384 kHz.", "Desktop models set loudness with their own knob. Leave the computer at 100 %."}},
      {"adi2", "RME ADI-2", true, "adi-?2", 768000, 32, 2, 2, {},
       {"The filter SD Sharp is the default; NOS has no filtering at all.", "Set loudness with its own knob and leave the computer at 100 %."}},
      {"scarlett", "Focusrite Scarlett", false, R"(scarlett|focusrite|clarett|\(1235:)", 192000, 24, 2, 2, {},
       {"Solo and 2i2 have a Direct Monitor switch: you hear yourself without delay, so leave Hear yourself off.",
        "On the bigger models, routing and loopback are set in Focusrite Control."}},
      {"ams", "Zoom AMS", false, R"(\bams-?(22|24|44)\b|zoom ams)", 96000, 24, 2, 4,
       {{"22", "Zoom AMS-22", 0, 0, 2, 2}, {"24", "Zoom AMS-24", 0, 0, 2, 4, {"It has two stereo outputs, A and B."}}, {"44", "Zoom AMS-44", 0, 0, 4, 4}},
       {"Set the switch on the unit to Music: each input then has its own channel. Streaming mixes everything to stereo.",
        "Direct Monitor on the unit lets you hear yourself without delay, so leave Hear yourself off.",
        "Leave Loopback off when recording, or the computer's sound is recorded too."}},
      {"maudio", "M-Audio interface", false, R"(m-?audio|m-?track|air 192|\(0763:)", 192000, 24, 2, 2,
       {{"m-?track (solo|duo)", "M-Audio M-Track", 48000, 16, -1, -1, {"M-Track Solo and Duo work at 44.1 or 48 kHz and 16 bit only."}}, {"air 192", "M-Audio AIR 192"}},
       {"Turn the USB/Direct knob towards Direct to hear yourself without delay."}},
      {"volt", "Universal Audio Volt", false, R"(\bvolt ?(1|2|4|176|276|476)\b|universal audio|\(2b5a:)", 192000, 24, 2, 2,
       {{"476|volt ?4", "Universal Audio Volt 4", 0, 0, 4, 4}},
       {"The Vintage button and the 76 compressor work before the computer: what they do is recorded and can't be undone.", "The Direct button lets you hear yourself without delay."}},
      {"motu", "MOTU M series", false, R"(motu|^(default - )?m[246]( |$|\()|\(07fd:)", 192000, 24, 2, 2,
       {{"m4", "MOTU M4", 0, 0, 4, 4}, {"m6", "MOTU M6", 0, 0, 6, 4}, {"m2", "MOTU M2"}},
       {"The MON button on each input lets you hear yourself without delay.", "Loopback inputs and the lowest delays need MOTU's own driver on a Mac."}},
      {"audient", "Audient interface", false, R"(audient|\bid(4|14|22|24|44)\b|\bevo ?(4|8|16)\b|\(2708:)", 96000, 24, 2, 2,
       {{"id14", "Audient iD14", 0, 0, 10, 6}, {"evo ?8", "Audient EVO 8", 0, 0, 4, 4}},
       {"The iD4 has a monitor mix knob for hearing yourself without delay; on the others this is in Audient's mixer app.", "EVO: Smartgain sets the input level for you."}},
      {"rme", "RME interface", false, R"(babyface|fireface|\brme\b|madiface|\(2a39:)", 192000, 24, 2, 2,
       {{"babyface", "RME Babyface Pro", 0, 0, 12, 12}, {"ucx", "RME Fireface UCX II", 0, 0, 20, 20}},
       {"Monitor through TotalMix FX to hear yourself almost without delay.", "Rate and buffer can also be set in RME's own settings; Fortuan follows them."}},
      {"presonus", "PreSonus interface", false, R"(presonus|audiobox|studio ?(24|26|68|1810|1824)c?|\(194f:)", 192000, 24, 2, 2,
       {{"audiobox.*96|usb 96", "PreSonus AudioBox USB 96", 96000}}, {"The Mixer knob blends your input with the computer's sound, so you hear yourself without delay."}},
      {"behringer", "Behringer U-PHORIA", false, R"(behringer|u-?phoria|\bumc ?\d+|\(1397:)", 192000, 24, 2, 2,
       {{R"(umc ?22\b)", "Behringer UMC22", 48000, 16}, {"204", "Behringer UMC204HD", 0, 0, 2, 4}, {"404", "Behringer UMC404HD", 0, 0, 4, 4}},
       {"The Mix knob or Direct Monitor button lets you hear yourself without delay.", "It needs no driver on a Mac; on Windows install Behringer's driver."}}};
  return f;
}
bool fits(const std::string& text, const char* pattern, std::smatch* m = nullptr) {
  const std::regex re(pattern, std::regex::ECMAScript | std::regex::icase);
  return m ? std::regex_search(text, *m, re) : std::regex_search(text, re);
}
}  // namespace

std::vector<std::pair<std::string, std::string>> deviceProfiles() {
  std::vector<std::pair<std::string, std::string>> v;
  for (auto& f : families()) v.push_back({f.id, f.name});
  return v;
}

bool deviceProfile(const std::string& device, const std::string& id, DeviceProfile& o) {
  const Family* f = nullptr;
  for (auto& x : families()) if (id == x.id) { f = &x; break; }
  if (!f) for (auto& x : families()) if (fits(device, x.pattern)) { f = &x; break; }
  if (!f) return false;
  o = {f->id, f->name, f->dac, f->maxRate, f->bits, f->ins, f->outs, {}};
  for (auto& m : f->models) if (fits(device, m.pattern)) {
    o.name = m.name;
    if (m.maxRate > 0) o.maxRate = m.maxRate;
    if (m.bits > 0) o.bits = m.bits;
    if (m.ins >= 0) o.ins = m.ins;
    if (m.outs >= 0) o.outs = m.outs;
    o.tips.assign(m.tips.begin(), m.tips.end());
    break;
  }
  if (o.id == "scarlett") {  // "Scarlett 18i20 USB": the name holds its inputs and outputs
    std::smatch m;
    if (fits(device, R"((\d+)i(\d+))", &m)) {
      o.ins = std::atoi(m[1].str().c_str()); o.outs = std::atoi(m[2].str().c_str());
      o.name = "Focusrite Scarlett " + m[1].str() + "i" + m[2].str();
    } else if (fits(device, "solo")) o.name = "Focusrite Scarlett Solo";
  }
  o.tips.insert(o.tips.end(), f->tips.begin(), f->tips.end());
  return true;
}

DeviceKind deviceKind(const std::string& n, const std::string& transport, int ins, int outs, const DeviceProfile* known) {
  using K = DeviceKind;
  if (known) return known->dac ? K::Dac : K::Interface;
  auto by = [&](const char* p) { return fits(transport, p); };
  if (by("bluetooth") || fits(n, R"(airpods|bluetooth|\bbuds\b|beats |wh-1000|wf-1000|\bbose\b|jabra|hands-free)")) return K::Bluetooth;
  if (by("hdmi|displayport") || fits(n, R"(hdmi|displayport|display audio|studio display|\bmonitor\b|\btv\b)")) return K::Display;
  if (by("virtual|aggregate") || fits(n, "blackhole|loopback audio|soundflower|aggregate|multi-output|virtual|vb-audio|voicemeeter|zoomaudio|teams audio")) return K::Virtual;
  if (fits(n, "headphone|headset|earphone")) return K::Headphones;
  if (by("built-?in") || fits(n, "built-in|macbook|imac|internal|realtek|mac mini|mac studio")) return K::BuiltIn;
  if (fits(n, R"(\bdac\b|hi-?fi|\bamp\b)")) return K::Dac;
  if (by("usb|thunderbolt|firewire") || fits(n, R"(usb|\([0-9a-f]{4}:[0-9a-f]{4}\))")) return ins > 0 && outs > 0 ? K::Interface : K::Usb;
  return K::Other;
}

const char* deviceKindName(DeviceKind k) {
  switch (k) {
    case DeviceKind::Dac: return "a USB DAC";
    case DeviceKind::Interface: return "an audio interface";
    case DeviceKind::BuiltIn: return "built-in speakers";
    case DeviceKind::Headphones: return "headphones";
    case DeviceKind::Bluetooth: return "a Bluetooth device";
    case DeviceKind::Display: return "a display's sound";
    case DeviceKind::Usb: return "a USB sound device";
    case DeviceKind::Virtual: return "a virtual device";
    default: return "a sound device";
  }
}

}  // namespace fn
