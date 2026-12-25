// Fortuan Native: Mackie Control and HUI (see mackie.h). Bytes: the Mackie Control part of the Logic Pro Control Surfaces guide and the
// HUI protocol notes the old app used; to be confirmed on real surfaces.
#include "ctl/mackie.h"

#include <algorithm>
#include <cmath>
#include <regex>

namespace fn::ctl {

namespace {
// Mackie button notes
const std::map<int, std::pair<std::string, int>>& notes() {
  static const std::map<int, std::pair<std::string, int>> m = [] {
    std::map<int, std::pair<std::string, int>> r;
    for (int i = 0; i < 8; ++i) {
      r[i] = {"rec", i};
      r[8 + i] = {"solo", i};
      r[16 + i] = {"mute", i};
      r[24 + i] = {"sel", i};
      r[32 + i] = {"push", i};
    }
    for (int i = 0; i < 9; ++i) r[104 + i] = {"touch", i};
    const std::pair<int, const char*> one[] = {{42, "pan"}, {43, "plug"}, {46, "bankL"}, {47, "bankR"}, {48, "chL"}, {49, "chR"}, {70, "shift"},
                                               {80, "save"}, {81, "undo"}, {86, "cycle"}, {89, "click"}, {91, "rew"}, {92, "ff"}, {93, "stop"},
                                               {94, "play"}, {95, "record"}, {96, "up"}, {97, "down"}, {98, "left"}, {99, "right"}};
    for (auto& [n, k] : one) r[n] = {k, 0};
    return r;
  }();
  return m;
}
// HUI: zone and port of a button
std::string huiButton(int zone, int port) {
  static const char* strip[8] = {"touch", "sel", "mute", "solo", "", "", "", "rec"};
  static const std::map<int, std::vector<const char*>> zones = {{0x0A, {"chL", "bankL", "chR", "bankR"}},
                                                                {0x0E, {"", "rew", "ff", "stop", "play", "record"}},
                                                                {0x0F, {"", "", "", "cycle"}},
                                                                {0x0D, {"down", "left", "", "right", "up"}},
                                                                {0x08, {"", "shift", "", "undo", "", "", "", "save"}}};
  if (zone < 8) return port < 8 ? strip[port] : "";
  auto z = zones.find(zone);
  return z != zones.end() && port < (int)z->second.size() ? z->second[port] : "";
}
std::string ascii(const std::string& s) {  // the displays know plain letters only
  std::string r;
  for (size_t i = 0; i < s.size(); ++i) {
    const unsigned char c = (unsigned char)s[i];
    if (c < 0x80) r += c >= 0x20 && c < 0x7F ? (char)c : '?';
    else if (c >= 0xC0) r += '?';
  }
  return r;
}
std::string cell(const std::string& s, size_t w) {
  std::string r = ascii(s).substr(0, w);
  r.resize(w, ' ');
  return r;
}
int segment(char c, bool dot) { return ((c >= 0x40 ? c - 0x40 : c) & 0x3F) | (dot ? 0x40 : 0); }
std::string digits(int v, int n, char fill) {
  std::string s = std::to_string(v);
  if ((int)s.size() > n) s = s.substr(s.size() - n);
  return std::string(n - s.size(), fill) + s;
}
}  // namespace

std::string mackieByName(const std::string& n) {
  static const std::regex hui("\\bhui\\b", std::regex::icase),
      mcu("mackie\\s*control|\\bmcu\\b|x-?touch(?!\\s*mini)|qcon|platform\\s*[mx]", std::regex::icase);
  if (std::regex_search(n, hui)) return "hui";
  return std::regex_search(n, mcu) ? "mcu" : "";
}

Mackie::Mackie(Hub& hub, const std::string& name, bool hui, Send send)
    : fHub(hub), fM(hub.model()), fSend(std::move(send)), fHui(hui),
      fExt(std::regex_search(name, std::regex("\\b(ext|xt)\\b|extender", std::regex::icase))) {
  std::fill(std::begin(fFader), std::end(fFader), -1);
}

void Mackie::attach() {
  fOn = true;
  if (fHui) { out({0x90, 0, 0}); fPingAt = fHub.now() + 1; }
  paint();
}

void Mackie::detach() {
  if (!fOn) return;
  fOn = false;
  const std::string blank(56, ' ');
  if (fHui) {
    for (auto& [k, v] : fOut)
      if (k[0] == 'z' && v) { const int z = std::atoi(k.c_str() + 1), p = std::atoi(k.c_str() + k.find(':') + 1); out({0xB0, 0x0C, (uint8_t)z}); out({0xB0, 0x2C, (uint8_t)p}); }
      else if (k[0] == 'r') out({0xB0, (uint8_t)(0x10 + std::atoi(k.c_str() + 1)), 0});
    for (int i = 0; i < 8; ++i) text("s" + std::to_string(i), blank.substr(0, 4), {0xF0, 0, 0, 0x66, 5, 0, 0x10, (uint8_t)i});
    for (int i = 0; i < 8; ++i) text("m" + std::to_string(i), blank.substr(0, 10), {0xF0, 0, 0, 0x66, 5, 0, 0x12, (uint8_t)i});
  } else {
    for (int l = 0; l < 2; ++l) text("l" + std::to_string(l), blank, {0xF0, 0, 0, 0x66, (uint8_t)(fExt ? 0x15 : 0x14), 0x12, (uint8_t)(l * 56)});
    for (auto& [k, v] : fOut) {
      const int n = std::atoi(k.c_str() + 1);
      if (k[0] == 'n' && v) out({0x90, (uint8_t)n, 0});
      else if (k[0] == 'r') out({0xB0, (uint8_t)(0x30 + n), 0});
      else if (k[0] == 't') out({0xB0, (uint8_t)(0x40 + n), 0x20});
    }
  }
  fOut.clear();
  fText.clear();
}

// ---------------------------------------------------------------- what it shows
int Mackie::track(int strip) {
  const int n = (int)fM.tracks().size();
  fHub.desk.first = std::clamp(fHub.desk.first, 0, std::max(0, n - 1));
  const int i = fHub.desk.first + (fExt ? 8 : 0) + strip;
  return i < n ? i : -1;
}

std::string Mackie::knobId(int strip) {
  if (fHub.desk.plug && !fExt && !fHui) {
    const auto d = fHub.follow().device();
    return strip < (int)d.ids.size() ? d.ids[strip] : "";
  }
  const int t = track(strip);
  return t < 0 ? "" : "hp:" + fM.tracks()[t].id;
}

Mackie::Shown Mackie::shown() {
  Shown s;
  s.plug = fHub.desk.plug && !fExt && !fHui;
  const auto ts = fM.tracks();
  const int sel = fM.selectedTrack();
  const auto dev = s.plug ? fHub.follow().device() : Follow::Dev();
  for (int i = 0; i < 8; ++i) {
    const int t = track(i);
    const bool on = t >= 0;
    s.fader[i] = on ? fM.param("hd:" + ts[t].id).norm : 0;
    const std::string id = s.plug ? (i < (int)dev.ids.size() ? dev.ids[i] : "") : on ? "hp:" + ts[t].id : "";
    const CParam p = id.empty() ? CParam() : fM.param(id);
    s.knob[i] = p.valid() ? p.norm : -1;
    s.name[i] = s.plug ? p.name : on ? ts[t].name : "";
    s.value[i] = p.text;
    s.sel[i] = on && t == sel;
    s.mute[i] = on && ts[t].mute;
    s.solo[i] = on && ts[t].solo;
    s.rec[i] = on && ts[t].arm;
  }
  s.fader[8] = fM.param("ms").norm;
  return s;
}

std::string Mackie::clock() {
  const double b = std::max(0.0, fSeekAt >= 0 ? fSeekTo : fM.beat());
  const Model::BarPos p = fM.barAt(b + 1e-9);
  const int bar = p.bar;
  const double in = std::max(0.0, b - p.start) / p.beat;  // counts of the bar: eighths in 7/8
  const int beat = (int)std::floor(in + 1e-9), six = (int)std::floor((in - beat) * 4 + 1e-9);
  const int tick = std::min(240, (int)std::floor((in - beat - six * .25) * 960 + 1e-6) + 1);
  return digits(bar + 1, 3, fHui ? '0' : ' ') + digits(beat + 1, 2, fHui ? '0' : ' ') + digits(six + 1, 2, '0') + digits(tick, 3, '0');
}

void Mackie::soon() {
  if (!fOn) return;
  const double t = std::max(fHub.now(), fPainted + 0.033);
  if (fPaintAt < 0 || t < fPaintAt) fPaintAt = t;
}
double Mackie::nextDue() const {
  double d = -1;
  for (double t : {fPaintAt, fPingAt, fSeekAt})
    if (t >= 0 && (d < 0 || t < d)) d = t;
  return d;
}
void Mackie::tick(double t) {
  if (fPingAt >= 0 && fPingAt <= t + .002) { out({0x90, 0, 0}); fPingAt = t + 1; }  // a HUI wants a sign of life every second
  if (fSeekAt >= 0 && fSeekAt <= t + .002) { fSeekAt = -1; fM.setBeat(fSeekTo); soon(); }
  if (fPaintAt >= 0 && fPaintAt <= t + .002) paint();
}

void Mackie::paint() {
  fPainted = fHub.now();
  fPaintAt = fM.playing() ? fPainted + 0.066 : -1;
  const Shown s = shown();
  if (fHui) paintHui(s); else paintMackie(s);
}

void Mackie::light(const std::string& key, int v, const std::vector<uint8_t>& b) {
  auto [it, fresh] = fOut.try_emplace(key, v);
  if (!fresh && it->second == v) return;
  it->second = v;
  out(b);
}
void Mackie::led(int note, bool on) { light("n" + std::to_string(note), on, {0x90, (uint8_t)note, (uint8_t)(on ? 127 : 0)}); }
void Mackie::zone(int z, int port, bool on) {
  const std::string k = "z" + std::to_string(z) + ":" + std::to_string(port);
  auto [it, fresh] = fOut.try_emplace(k, on);
  if (!fresh && it->second == (int)on) return;
  it->second = on;
  out({0xB0, 0x0C, (uint8_t)z});
  out({0xB0, 0x2C, (uint8_t)(port | (on ? 0x40 : 0))});
}
void Mackie::text(const std::string& key, const std::string& s, std::vector<uint8_t> head) {
  auto it = fText.find(key);
  if (it != fText.end() && it->second == s) return;
  fText[key] = s;
  head.insert(head.end(), s.begin(), s.end());
  head.push_back(0xF7);
  out(head);
}

void Mackie::paintMackie(const Shown& s) {
  for (int i = 0; i < (fExt ? 8 : 9); ++i) {
    const int v = (int)std::lround(std::clamp(s.fader[i], 0.0, 1.0) * 16383);
    if (fTouch.count(i) || fFader[i] == v) continue;  // never against the hand
    fFader[i] = v;
    out({(uint8_t)(0xE0 | i), (uint8_t)(v & 127), (uint8_t)(v >> 7)});
  }
  for (int i = 0; i < 8; ++i) {
    const int ring = s.knob[i] < 0 ? 0 : (s.plug ? 0x20 : 0x10) | (1 + (int)std::lround(std::clamp(s.knob[i], 0.0, 1.0) * 10));
    light("r" + std::to_string(i), ring, {0xB0, (uint8_t)(0x30 + i), (uint8_t)ring});
    led(i, s.rec[i]);
    led(8 + i, s.solo[i]);
    led(16 + i, s.mute[i]);
    led(24 + i, s.sel[i]);
  }
  fLcd[0].clear();
  fLcd[1].clear();
  for (int i = 0; i < 8; ++i) { fLcd[0] += cell(s.name[i], 6) + " "; fLcd[1] += cell(s.value[i], 6) + " "; }
  for (int l = 0; l < 2; ++l) text("l" + std::to_string(l), fLcd[l], {0xF0, 0, 0, 0x66, (uint8_t)(fExt ? 0x15 : 0x14), 0x12, (uint8_t)(l * 56)});
  if (fExt) return;
  led(42, !s.plug);
  led(43, s.plug);
  led(94, fM.playing());
  led(95, fM.recording());
  led(86, fM.loop());
  led(89, fM.metronome());
  const std::string c = clock();
  for (int k = 0; k < 10; ++k) {
    const int v = segment(c[k], k == 2 || k == 4 || k == 6);
    light("t" + std::to_string(9 - k), v, {0xB0, (uint8_t)(0x40 + 9 - k), (uint8_t)v});
  }
  const char* as = s.plug ? "PL" : "PN";
  light("t11", segment(as[0], false), {0xB0, 0x4B, (uint8_t)segment(as[0], false)});
  light("t10", segment(as[1], false), {0xB0, 0x4A, (uint8_t)segment(as[1], false)});
}

void Mackie::paintHui(const Shown& s) {
  std::string values;
  for (int i = 0; i < 8; ++i) {
    const int v = (int)std::lround(std::clamp(s.fader[i], 0.0, 1.0) * 16383);
    if (!fTouch.count(i) && fFader[i] != v) {
      fFader[i] = v;
      out({0xB0, (uint8_t)i, (uint8_t)(v >> 7)});
      out({0xB0, (uint8_t)(0x20 + i), (uint8_t)(v & 127)});
    }
    const int ring = s.knob[i] < 0 ? 0 : 0x11 + (int)std::lround(std::clamp(s.knob[i], 0.0, 1.0) * 10);
    light("r" + std::to_string(i), ring, {0xB0, (uint8_t)(0x10 + i), (uint8_t)ring});
    zone(i, 1, s.sel[i]);
    zone(i, 2, s.mute[i]);
    zone(i, 3, s.solo[i]);
    zone(i, 7, s.rec[i]);
    text("s" + std::to_string(i), cell(s.name[i], 4), {0xF0, 0, 0, 0x66, 5, 0, 0x10, (uint8_t)i});
    values += cell(s.value[i], 4) + " ";
  }
  zone(0x0E, 4, fM.playing());
  zone(0x0E, 5, fM.recording());
  zone(0x0F, 3, fM.loop());
  const auto ts = fM.tracks();
  const int sel = fM.selectedTrack(), a = fHub.desk.first + (fExt ? 8 : 0);
  const std::string all = cell("Fortuan", 10) + cell("Tracks " + std::to_string(a + 1) + "-" + std::to_string(std::min((int)ts.size(), a + 8)), 15) +
                          cell(sel >= 0 && sel < (int)ts.size() ? ts[sel].name : "", 15) + values;
  for (int z = 0; z < 8; ++z) text("m" + std::to_string(z), all.substr(z * 10, 10), {0xF0, 0, 0, 0x66, 5, 0, 0x12, (uint8_t)z});
  const std::string c = clock();
  std::string d;
  for (int k = 6; k >= 0; --k) d += (char)(c[k] - '0' + (k == 2 || k == 4 ? 0x10 : 0));
  text("tc", d, {0xF0, 0, 0, 0x66, 5, 0, 0x11});
}

// ---------------------------------------------------------------- what the hand does
void Mackie::fader(int i, double v) {
  const int t = i == 8 ? -1 : track(i);
  if (i < 8 && t < 0) return;
  const std::string id = i == 8 ? "ms" : "hd:" + fM.tracks()[t].id;
  fM.setParam(id, std::clamp(v, 0.0, 1.0));
  fFader[i] = (int)std::lround(v * 16383);  // it stands there already
}
void Mackie::nudge(const std::string& id, double d) {
  if (id.empty()) return;
  const double cur = fM.param(id).norm;
  auto it = fAcc.find(id);
  double r = it == fAcc.end() || std::fabs(it->second - cur) > .02 ? cur : it->second;  // a choice with few steps still turns
  r = std::clamp(r + d, 0.0, 1.0);
  fAcc[id] = r;
  fM.setParam(id, r);
}
void Mackie::moveBank(int by) {
  const int n = (int)fM.tracks().size(), was = fHub.desk.first;
  fHub.desk.first = std::clamp(fHub.desk.first + by, 0, std::max(0, n - 1));
  if (fHub.desk.first == was) return;
  if (fHub.say) fHub.say("Faders: tracks " + std::to_string(fHub.desk.first + 1) + " to " + std::to_string(std::min(n, fHub.desk.first + 8)) + ".");
  fHub.appChangedSoon();  // an extender moves along
}
void Mackie::seek(double b) {
  b = std::max(0.0, b);
  if (!fM.playing()) { fM.setBeat(b); return; }
  fSeekTo = b;  // while playing: one jump when the wheel rests, not a stutter
  fSeekAt = fHub.now() + 0.18;
}
void Mackie::jog(int steps) {
  double b = fSeekAt >= 0 ? fSeekTo : fM.beat();
  if (fShift) {
    for (int i = 0; i < steps; ++i) { const Model::BarPos p = fM.barAt(b + 1e-6); b = p.start + p.len; }
    for (int i = 0; i > steps && b > 0; --i) b = fM.barAt(std::max(0.0, b - 1e-3)).start;
  }
  else b = std::round((b + steps * .25) * 4) / 4;
  seek(b);
}

void Mackie::button(const std::string& k, bool on, int i) {
  if (k == "shift") { fShift = on; return; }
  if (k == "touch") {
    const int t = i == 8 ? -1 : track(i);
    const std::string id = i == 8 ? "ms" : t < 0 ? "" : "hd:" + fM.tracks()[t].id;
    if (on) fTouch.insert(i); else { fTouch.erase(i); fFader[i] = -1; }  // let go: the motor takes its place again
    if (!id.empty()) { if (on) fM.gestureBegin(id); else fM.gestureEnd(id); }
    return;
  }
  if (!on || k.empty()) return;
  Follow& f = fHub.follow();
  const int bank = 8 * (fHub.surfaces("mcu") + fHub.surfaces("hui"));
  if (k == "rec" || k == "solo" || k == "mute" || k == "sel") {
    const int t = track(i);
    if (t < 0) return;
    const CTrack c = fM.tracks()[t];
    if (k == "sel") fM.selectTrack(t);
    else if (k == "rec") { if (!c.group) fM.pressArm(t, fShift); }
    else if (k == "mute") fM.setMute(t, !c.mute);
    else fM.pressSolo(t, fShift);
  } else if (k == "push") {  // a knob pressed: back to its default
    const std::string id = knobId(i);
    if (!id.empty()) fM.setParam(id, fM.paramDefault(id));
  } else if (k == "pan" || k == "plug") {
    fHub.desk.plug = k == "plug";
    const std::string dev = f.device().name();
    if (fHub.say) fHub.say(fHub.desk.plug ? "Knobs: the selected device (" + (dev.empty() ? "none" : dev) + ")." : "Knobs: pan.");
  } else if (k == "bankL" || k == "bankR") {
    moveBank(k == "bankR" ? bank : -bank);
  } else if (k == "chL" || k == "chR") {
    moveBank(k == "chR" ? 1 : -1);
  } else if (k == "play") {
    if (!fM.playing()) fM.play();
  } else if (k == "stop") {
    f.command("stop");
  } else if (k == "record") {
    fM.record();
  } else if (k == "cycle") {
    f.command("loop");
  } else if (k == "click") {
    f.command("click");
  } else if (k == "rew" || k == "ff") {
    const double b = fSeekAt >= 0 ? fSeekTo : fM.beat(), bar = fM.barAt(b + 1e-6).start;
    seek(k == "ff" ? bar + fM.barAt(b + 1e-6).len : b - bar > .1 ? bar : fM.barAt(std::max(0.0, bar - 1e-3)).start);
  } else if (k == "undo") {
    if (fShift) fM.redo(); else fM.undo();
  } else if (k == "save") {
    fM.save();
  } else if (k == "up" || k == "down") {
    f.command(k == "up" ? "trkPrev" : "trkNext");
  } else if (k == "left" || k == "right") {
    f.command(k == "left" ? "devPrev" : "devNext");
  }
}

bool Mackie::message(const uint8_t* b, size_t n) {
  if (n < 2 || b[0] >= 0xF0) return false;
  const int c = b[0] & 0xF0, ch = b[0] & 15, d1 = b[1], d2 = n > 2 ? b[2] : 0;
  if (fHui) {
    if (c != 0xB0) return true;  // the answer to the sign of life
    if (d1 == 0x0F) { fZone = d2; return true; }
    if (d1 == 0x2F) button(huiButton(fZone, d2 & 15), d2 & 0x40, fZone < 8 ? fZone : 0);
    else if (d1 < 8) { fHigh[d1] = d2; return true; }
    else if (d1 >= 0x20 && d1 < 0x28) fader(d1 - 0x20, (fHigh[d1 - 0x20] << 7 | d2) / 16383.0);
    else {
      const int dl = d2 > 0x40 ? d2 - 0x40 : -d2;
      if (d1 >= 0x40 && d1 < 0x48) nudge(knobId(d1 - 0x40), dl / (fShift ? 1000. : 100.));
      else if (d1 == 0x0D) jog(dl);
    }
  } else if (c == 0xE0) {
    if (ch <= 8) fader(ch, (d2 << 7 | d1) / 16383.0);
  } else if (c == 0x90 || c == 0x80) {
    auto it = notes().find(d1);
    if (it != notes().end()) button(it->second.first, c == 0x90 && d2 > 0, it->second.second);
  } else if (c == 0xB0) {
    const int dl = d2 & 0x40 ? -(d2 & 0x3F) : d2 & 0x3F;
    if (d1 >= 16 && d1 < 24) nudge(knobId(d1 - 16), dl / (fShift ? 1000. : 100.));
    else if (d1 == 60) jog(dl);
  }
  soon();
  return true;
}

}  // namespace fn::ctl
