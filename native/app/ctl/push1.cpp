// Fortuan Native (task NUI stage 12): Ableton Push 1 (see push1.h).
#include "ctl/push1.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "frame/store.h"
#include "midiwin/midiwin.h"

namespace fn::ctl {

// ================================================================ palette, glyphs, cells
namespace p1 {
// hue of each full colour of the palette (index 5, 9, 13 ... 57), as the page's P1.HUE
static const int kHue[14][2] = {{0, 5},    {28, 9},   {52, 13},  {78, 17},  {118, 21}, {140, 25}, {162, 29},
                                {182, 33}, {196, 37}, {212, 41}, {234, 45}, {264, 49}, {298, 53}, {330, 57}};

uint8_t colorOf(uint32_t rgb) {
  const float r = ((rgb >> 16) & 255) / 255.f, g = ((rgb >> 8) & 255) / 255.f, b = (rgb & 255) / 255.f;
  const float mx = std::max({r, g, b}), mn = std::min({r, g, b}), dl = mx - mn;
  if (mx < .12f) return 1;
  if (dl < .15f * mx || dl < .08f) return kWhite;
  float h = mx == r ? std::fmod((g - b) / dl, 6.f) : mx == g ? (b - r) / dl + 2 : (r - g) / dl + 4;
  h = std::fmod(h * 60 + 360, 360.f);
  int best = 5;
  float bd = 999;
  for (auto& e : kHue) {
    float x = std::fabs(h - e[0]);
    x = std::min(x, 360 - x);
    if (x < bd) { bd = x; best = e[1]; }
  }
  return (uint8_t)best;
}

static uint32_t hsv(float h, float s, float v) {
  h = std::fmod(h + 360, 360.f) / 60;
  const int i = (int)h;
  const float f = h - i, p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
  float r, g, b;
  switch (i) {
    case 0: r = v, g = t, b = p; break;
    case 1: r = q, g = v, b = p; break;
    case 2: r = p, g = v, b = t; break;
    case 3: r = p, g = q, b = v; break;
    case 4: r = t, g = p, b = v; break;
    default: r = v, g = p, b = q;
  }
  return (uint32_t(r * 255) << 16) | (uint32_t(g * 255) << 8) | uint32_t(b * 255);
}

uint32_t rgbOf(uint8_t i) {
  if (i == 0) return 0x000000;
  if (i == 1) return 0x2a2a2a;
  if (i == 2) return 0x8a8a8a;
  if (i == 3) return 0xffffff;
  if (i >= 4 && i < 60) {
    const int k = (i - 4) / 4, o = (i - 4) % 4;
    const float h = (float)kHue[k][0];
    static const float sat[4] = {.35f, 1.f, 1.f, 1.f}, val[4] = {1.f, 1.f, .55f, .25f};
    return hsv(h, sat[o], val[o]);
  }
  return 0x606060;
}

uint8_t shade(uint8_t full, int s) {
  if (full < 4 || full >= 60) {
    if (full == kWhite) return s >= 2 ? 1 : s == 1 ? 2 : kWhite;
    return full;
  }
  const int g = full - ((full - 4) % 4);
  return (uint8_t)(g + std::clamp(s + 1, 0, 3));
}

std::vector<std::pair<int, int>> selSpans(const std::string& line, bool wide) {
  std::vector<std::pair<int, int>> r;
  const int w = wide ? 16 : 8;
  for (int i = 0; i < (int)line.size(); i++)
    if (line[i] == kSelGlyph) { r.push_back({i, std::min(w, (int)line.size() - i)}); i += w - 1; }
  return r;
}
std::string selBar(std::string line, bool wide) {
  for (auto [at, w] : selSpans(line, wide)) {
    line[at] = kFullGlyph;
    for (int k = at + 1; k < at + w; k++)
      if (line[k] == ' ' || k == at + w - 1) line[k] = kFullGlyph;  // a name that fills its cell gives its last letter: the bar shows at both ends
  }
  return line;
}

std::string bar(double n, bool bi) {
  if (!std::isfinite(n)) return "";
  n = std::clamp(n, 0.0, 1.0);
  std::string s(8, kEmptyGlyph);
  if (!bi) {
    const int h = (int)std::lround(n * 16), f = h >> 1;
    for (int i = 0; i < f; i++) s[i] = kFullGlyph;
    if ((h & 1) && f < 8) s[f] = kHalfGlyph;
    return s;
  }
  const int k = (int)std::lround(std::fabs(n - .5) * 8);
  if (!k) { s[3] = kHalfGlyph; s[4] = kHalfGlyph; return s; }
  for (int j = 0; j < k && j < 4; j++) s[n > .5 ? 4 + j : 3 - j] = kFullGlyph;
  return s;
}

static std::string ascii(const std::string& in) {  // the display has ASCII and its own glyph codes only
  std::string o;
  for (size_t i = 0; i < in.size(); i++) {
    unsigned char c = (unsigned char)in[i];
    if (c < 128) { o += (char)c; continue; }
    if (c == 0xE2 && i + 2 < in.size() && (unsigned char)in[i + 1] == 0x88 && (unsigned char)in[i + 2] == 0x9E) { o += "inf"; i += 2; continue; }
    if (c == 0xE2 && i + 2 < in.size() && (unsigned char)in[i + 1] == 0x88 && (unsigned char)in[i + 2] == 0x92) { o += '-'; i += 2; continue; }  // the minus sign
    if ((c & 0xE0) == 0xC0) i += 1;
    else if ((c & 0xF0) == 0xE0) i += 2;
    else if ((c & 0xF8) == 0xF0) i += 3;
    o += '?';
  }
  return o;
}

std::string shortName(const std::string& x, size_t w) {
  std::string t = ascii(x);
  while (!t.empty() && t.back() == ' ') t.pop_back();
  while (!t.empty() && t.front() == ' ') t.erase(t.begin());
  if (t.size() <= w) return t;
  std::string c;  // camelCase the words
  for (size_t i = 0; i < t.size(); i++) {
    if (t[i] == ' ' && i + 1 < t.size()) { c += (char)std::toupper((unsigned char)t[++i]); continue; }
    c += t[i];
  }
  if (c.size() <= w) return c;
  auto vowel = [](char ch) { return std::strchr("aeiou", ch) != nullptr; };
  for (int j = (int)c.size() - 1; j > 0 && c.size() > w; j--)
    if (vowel(c[j]) && std::isalpha((unsigned char)c[j - 1])) c.erase(c.begin() + j);
  return c.size() <= w ? c : t.substr(0, w);
}

static std::string pad(std::string s, size_t w) {
  s = s.substr(0, std::min(s.size(), w));
  s.resize(w, ' ');
  return s;
}

std::string cells8(const std::vector<std::string>& a) {
  std::string o;
  for (int i = 0; i < 8; i++) {
    if (i % 2) o += ' ';
    o += pad(i < (int)a.size() ? a[i] : "", 8);
  }
  return o;
}

std::string cells4(const std::vector<std::string>& a) {
  std::string o;
  for (int i = 0; i < 4; i++) o += pad(pad(i < (int)a.size() ? a[i] : "", 16), 17);
  return o;
}
}  // namespace p1

using namespace p1;

static const char* kNN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char* kRows[3] = {"Fourths", "Thirds", "In a row"};
static const char* kVel[4] = {"Linear", "Soft", "Hard", "Fixed"};
static const char* kPress[3] = {"Off", "Per pad", "Grid"};
static const char* kStripName[2] = {"Pitch", "Mod"};
static const float kMeterDb[7] = {-48, -36, -24, -15, -9, -4.5f, -1.5f};

// ================================================================ life
// a wake may come a moment early: the step it came for is taken then
constexpr double kGlowLead = 0.002;
constexpr double kCueStep = 0.014;  // a wave moves every frame
constexpr double kSaySec = 1.8;  // how long a line about what just happened stays on the screen

Push1::Push1(Hub& hub, Send send) : fHub(hub), fM(hub.model()), fSend(std::move(send)), fArp(hub.model()) { loadOpts(); }
// Chord Match tells the Push when its pads change (a preset picked in the window, a pad played there)
struct Push1::CmSink : midiwin::PadSink {
  Push1& p;
  explicit CmSink(Push1& push) : p(push) {}
  void pads(const std::array<midiwin::PadLook, 64>&) override { p.paint(); }
  void note(int, int, float, bool) override {}
};

Push1::~Push1() {
  if (auto* cm = fM.chordMatch()) {
    if (fCmSink && cm->push == fCmSink.get()) cm->push = nullptr;
    if (fAttached) cm->presetsOnPads = nullptr, cm->showPresetsOnPads = nullptr;
  }
}

void Push1::setChordMatch(bool on) {
  auto* cm = fM.chordMatch();
  if (on && !cm) return;
  releasePads();
  if (on) {
    if (!fCmSink) fCmSink = std::make_unique<CmSink>(*this);
    cm->push = fCmSink.get();
    fMode = Mode::Chord;
  } else {
    if (cm && cm->push == fCmSink.get()) cm->push = nullptr;
    if (fMode == Mode::Chord) fMode = Mode::Note;
  }
  paint();
}

void Push1::loadOpts() {
  frame::Prefs* p = fHub.prefs();
  if (!p) return;
  frame::Json j = p->get("midi.push");
  if (j.type != frame::Json::Obj) return;
  fO.inKey = j.find("inKey") ? j.find("inKey")->boolean(true) : true;
  fO.rows = (int)j.getNum("rows", 0);
  fO.vel = (int)j.getNum("vel", 0);
  fO.pressure = (int)j.getNum("pressure", 1);
  fO.strip = (int)j.getNum("strip", 0);
  fO.chord = std::clamp((int)j.getNum("chord", 0), 0, kChordTypes - 1);
  fO.inversion = std::clamp((int)j.getNum("inv", 0), 0, (int)kAutoInv);
  fOct = (int)j.getNum("oct", 2);
  if (auto* a = j.find("arp")) {
    fArp.set.style = (int)a->getNum("style", 0);
    fArp.set.rate = (int)a->getNum("rate", 4);
    fArp.set.octaves = (int)a->getNum("oct", 1);
    fArp.set.gate = (float)a->getNum("gate", .5);
    fArp.set.swing = (float)a->getNum("swing", 0);
    fArp.set.hold = a->find("hold") && a->find("hold")->boolean();
    fArp.set.vel = (int)a->getNum("vel", 0);
    fArp.set.strum = std::clamp((int)a->getNum("strum", 0), 0, 250);
    fArp.set.mode = fArp.set.strum > 0 ? std::clamp((int)a->getNum("mode", 0), 0, Arp::kModes - 1) : 0;
    fArp.set.lastStrum = std::clamp((int)a->getNum("last", Arp::NotesStrum), 1, Arp::kModes - 1);
  }
  const std::string br = p->text("midi.padBrightness");
  fO.bright = br == "low" ? 0 : br == "medium" ? 1 : 2;
  const int h = std::atoi(p->text("midi.pushHold").c_str());
  if (h >= 50) fO.holdMs = h;
}

void Push1::saveOpts() {
  frame::Prefs* p = fHub.prefs();
  if (!p) return;
  frame::Json a = frame::Json::object();
  a.set("style", fArp.set.style).set("rate", fArp.set.rate).set("oct", fArp.set.octaves).set("gate", (double)fArp.set.gate)
      .set("swing", (double)fArp.set.swing).set("hold", fArp.set.hold).set("vel", fArp.set.vel)
      .set("strum", fArp.set.strum).set("mode", fArp.set.mode).set("last", fArp.set.lastStrum);
  frame::Json j = frame::Json::object();
  j.set("inKey", fO.inKey).set("rows", fO.rows).set("vel", fO.vel).set("pressure", fO.pressure).set("strip", fO.strip)
      .set("chord", fO.chord).set("inv", fO.inversion).set("oct", fOct).set("arp", a);
  p->set("midi.push", j);
}

void Push1::setOpts(const Opts& o) {
  const bool modes = o.pressure != fO.pressure || o.strip != fO.strip;
  const auto was = flashState();
  fO = o;
  saveOpts();
  if (modes && fAttached) hello();
  flashChange(was);
  paint();
}

void Push1::send(std::initializer_list<uint8_t> b) {
  std::vector<uint8_t> v(b);
  fSend(v.data(), v.size());
}

void Push1::hello() {
  send({SX[0], SX[1], SX[2], SX[3], kLiveMode, 0, 1, 0, 0xF7});
  send({SX[0], SX[1], SX[2], SX[3], kPressure, 0, 1, (uint8_t)(fO.pressure == 2 ? 1 : 0), 0xF7});
  send({SX[0], SX[1], SX[2], SX[3], kStrip, 0, 1, (uint8_t)(fO.strip == 1 ? 10 : 6), 0xF7});
}

void Push1::attach() {
  fAttached = true;
  if (auto* cm = fM.chordMatch()) {
    cm->presetsOnPads = [this] { return setsOpen(); };
    cm->showPresetsOnPads = [this](bool on) { showSets(on); };
  }
  sayAgain();
}

void Push1::sayAgain() {
  hello();
  for (auto& l : fSentLine) l = std::string(68, '\x01');  // nothing known: everything goes out once
  fSentPad.fill(255);
  fSentBtn.fill(255);
  paint();
}

void Push1::detach() {
  fArp.setOn(false, fHub.now());
  if (auto* cm = fM.chordMatch(); cm && fAttached) {
    if (setsOpen()) setsEnd();
    fSetsStay = false;
    cm->presetsOnPads = nullptr;
    cm->showPresetsOnPads = nullptr;
  }
  releasePads();
  fLamps.clear();
  fHeld.clear();
  endCue();
  fWave = {};
  fNoteFlashEnd = -1;
  for (int i = 0; i < 4; i++) send({SX[0], SX[1], SX[2], SX[3], (uint8_t)(kClear + i), 0, 0, 0xF7});
  for (int i = 0; i < 64; i++) send({0x90, (uint8_t)(36 + i), 0});
  for (int cc = 0; cc < 128; cc++)
    if (fSentBtn[cc] && fSentBtn[cc] != 255) send({0xB0, (uint8_t)cc, 0});
  for (auto& l : fSentLine) l.assign(68, ' ');
  fSentPad.fill(0);
  fSentBtn.fill(0);
  fAttached = false;
  fM.focus("", 0, 0, -1);
}

// ================================================================ what the knobs and pads work on
std::vector<int> Push1::playTracks() const {
  auto ts = fM.tracks();
  std::vector<int> r;
  for (int i = 0; i < (int)ts.size(); i++)
    if (ts[i].arm && ts[i].inst) r.push_back(i);
  if (r.empty()) {
    const int s = fM.selectedTrack();
    if (s >= 0 && s < (int)ts.size() && ts[s].inst) r.push_back(s);
  }
  return r;
}

std::vector<int> Push1::bankTracks() const {
  const int n = (int)fM.tracks().size();
  std::vector<int> r;
  for (int i = fTrackBank; i < std::min(n, fTrackBank + 8); i++) r.push_back(i);
  return r;
}

bool Push1::drumTrack() const {
  auto ts = fM.tracks();
  const int s = fM.selectedTrack();
  return s >= 0 && s < (int)ts.size() && ts[s].drum;
}

Push1::Mode Push1::mode() const {
  if (fMode == Mode::Chord) return fM.chordMatch() ? Mode::Chord : Mode::Note;
  if (fMode == Mode::Note && drumTrack()) return Mode::Drum;
  return fMode;
}

Push1::Page Push1::page() const {
  if (setsOpen()) return Page::Sets;
  if (fHoldOpen) return Page::Hold;
  if (fBrKind >= 0) return Page::Browser;
  if (fScales) return Page::Scales;
  if (fRepeatPage) return Page::Repeat;
  return fPage;
}

int Push1::padPitch(int x, int y) const {
  std::vector<int> sc = fM.scale();
  if (sc.empty()) sc = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
  static const int R[3][2] = {{3, 5}, {2, 4}, {8, 8}};
  const int root = fM.keyRoot(), base = 12 * (fOct + 1) + root, rr = std::clamp(fO.rows, 0, 2);
  int m;
  if (fO.inKey) {
    const int n = (int)sc.size(), dg = y * R[rr][0] + x;
    m = base + (dg / n) * 12 + sc[dg % n];
  } else {
    m = base + y * R[rr][1] + x;
  }
  return m < 0 || m > 127 ? -1 : m;
}

int Push1::drumIndex(int padNote) const {
  const int i = padNote - 36, x = i % 8, y = i / 8;
  return x < 4 && y < 4 ? y * 4 + x : -1;
}

// the param ids the 8 knobs move on the device page (names for the screen)
std::vector<std::string> Push1::knobParams(std::vector<std::string>* names) {
  std::vector<std::string> ids;
  const Page pg = fPage;
  if (pg == Page::Volume || pg == Page::Pan) {
    auto ts = fM.tracks();
    for (int i : bankTracks()) {
      ids.push_back(pg == Page::Volume ? "hd:" + ts[i].id : fRet.empty() ? "hp:" + ts[i].id : "t:" + ts[i].id + ":sd-" + fRet);
      if (names) names->push_back(ts[i].name);
    }
    return ids;
  }
  if (pg == Page::Clip) return ids;  // its knobs are no parameters
  if (pg == Page::Master) {
    const auto all = fM.masterParams();
    fMasterBank = std::clamp(fMasterBank, 0, std::max(0, ((int)all.size() - 1) / 8));
    for (size_t i = (size_t)fMasterBank * 8; i < std::min(all.size(), (size_t)fMasterBank * 8 + 8); i++) ids.push_back(all[i]);
    return ids;
  }
  const int s = fM.selectedTrack();
  if (s < 0) return ids;
  auto devs = fM.devices(s);
  if (devs.empty()) return ids;
  int di = fDevice;
  if (di < 0 || di >= (int)devs.size()) {
    di = 0;
    for (int i = 0; i < (int)devs.size(); i++)
      if (!devs[i].track) { di = i; break; }
  }
  const auto& d = devs[di];
  const std::string key = fM.tracks()[s].id + "#" + std::to_string(di);
  const int nb = std::max(1, (int)(d.params.size() + 7) / 8), bank = std::clamp(fBank[key], 0, nb - 1);
  for (int i = bank * 8; i < std::min((int)d.params.size(), bank * 8 + 8); i++) ids.push_back(d.params[i]);
  if (names) {
    names->push_back(d.name);
    names->push_back(std::to_string(di + 1) + "/" + std::to_string(devs.size()));
    names->push_back(std::to_string(bank + 1) + "/" + std::to_string(nb));
  }
  return ids;
}

std::string Push1::knobParam(int i) {
  auto ids = knobParams();
  return i >= 0 && i < (int)ids.size() ? ids[i] : std::string();
}

void Push1::nudge(const std::string& id, double dn) {
  if (id.empty()) return;
  CParam p = fM.param(id);
  if (!p.valid()) return;
  double r = fAcc.count(id) ? fAcc[id] : p.norm;
  if (std::fabs(r - p.norm) > .02) r = p.norm;
  r = std::clamp(r + dn, 0.0, 1.0);
  fAcc[id] = r;
  fM.setParam(id, r);
}

void Push1::setFocus() {
  const Page pg = page();
  if (pg == Page::Browser) fM.focus("browser", fM.selectedTrack(), 1, fBrKind == 2 ? fBrSel[1] + 1 : -1);
  else if (fMode == Mode::Session || fMode == Mode::Mixer || pg == Page::Volume || pg == Page::Pan)
    fM.focus(fMode == Mode::Mixer ? "mixer" : "tracks", fTrackBank, 8, -1);
  else if (pg == Page::Device) fM.focus("device", fM.selectedTrack(), 1, fDevice < 0 ? 1 : fDevice);  // 0 = the track's own knobs
  else if (pg == Page::Master) fM.focus("", 0, 0, -1);
  else fM.focus("track", fM.selectedTrack(), 1, -1);
}

// ================================================================ input
bool Push1::message(const uint8_t* b, size_t n) {
  if (n < 2 || b[0] >= 0xF0) return false;
  const int c = b[0] & 0xF0, d1 = b[1], d2 = n > 2 ? b[2] : 0;
  if ((c == 0x90 || c == 0x80) && d1 >= 36 && d1 <= 99) {
    padMsg(d1, d2, c == 0x90 && d2 > 0);
  } else if (c == 0x90 || c == 0x80) {
    touch(d1, c == 0x90 && d2 > 0);
  } else if (c == 0xA0 || c == 0xD0) {
    if (fO.pressure == 0 || !fHub.pressure()) return true;
    const float v = (c == 0xA0 ? d2 : d1) / 127.f;
    if (c == 0xA0) {
      if (auto it = fPlayed.find(d1); it != fPlayed.end())
        for (int t : it->second.tracks) for (int p : it->second.notes) fM.pressure(t, p, v);
    } else {
      for (int t : playTracks()) fM.pressure(t, -1, v);
    }
    return true;
  } else if (c == 0xE0) {
    const float v = (((d2 << 7) | d1) - 8192) / 8192.f;
    for (int t : playTracks()) {
      if (fO.strip == 1) fM.cc(t, 1, (v + 1) / 2);
      else fM.bend(t, v);
    }
    return true;
  } else if (c == 0xB0) {
    const auto was = flashState();
    if ((d1 >= Enc0 && d1 <= MasterEnc) || d1 == Tempo || d1 == Swing) encoder(d1, d2);
    else button(d1, d2 > 0);
    flashChange(was);
  } else {
    return false;
  }
  paint();
  return true;
}

std::set<int> Push1::heldNotes() const {
  std::set<int> r;
  for (auto& [n, h] : fPlayed) r.insert(h.notes.begin(), h.notes.end());
  return r;
}

void Push1::mirrorPad(int i, bool down, int vel) {
  if (i < 0 || i > 63) return;
  padMsg(36 + i, vel, down);
  paint();
  fHub.rewake();
}

void Push1::mirrorButton(int cc, bool down) {
  const auto was = flashState();
  button(cc, down);
  flashChange(was);
  paint();
  fHub.rewake();
}

void Push1::mirrorTouch(int knob, bool on) {
  if (knob < 0 || knob > 8) return;
  const uint8_t m[3] = {0x90, (uint8_t)knob, (uint8_t)(on ? 127 : 0)};
  message(m, 3);
  fHub.rewake();
}

void Push1::mirrorTurn(int knob, int clicks) {
  if (knob < 0 || knob > 8 || !clicks) return;
  const uint8_t m[3] = {0xB0, (uint8_t)(Enc0 + knob), (uint8_t)(std::clamp(clicks, -63, 63) & 127)};
  message(m, 3);
  fHub.rewake();
}

int Push1::tab() const {
  const Page pg = page();
  if (pg == Page::Repeat) return (int)Tab::Arp;
  if (pg == Page::Scales) return (int)(fChordTab ? Tab::Chords : Tab::Scales);
  return pg != Page::Browser && mode() == Mode::Chord ? (int)Tab::Match : -1;
}

void Push1::showTab(Tab t) {
  const bool same = tab() == (int)t;
  closeBrowser();
  if (t != Tab::Match || !same) fScales = fRepeatPage = false;
  if (!same) {
    if (t == Tab::Match) setChordMatch(true);
    else if (t == Tab::Arp) fRepeatPage = true;
    else {
      if (fMode != Mode::Note) { if (fMode == Mode::Chord) setChordMatch(false); fMode = Mode::Note; }
      fScales = fScalesOn = true;
      fChordTab = t == Tab::Chords;
    }
  }
  paint();
  fHub.rewake();
}

bool Push1::tabOn(Tab t) const {
  switch (t) {
    case Tab::Arp: return fArp.on;
    case Tab::Scales: return fO.inKey;
    case Tab::Chords: return fO.chord > 0;
    case Tab::Match: return mode() == Mode::Chord;
  }
  return false;
}

void Push1::switchTab(Tab t) {
  const auto was = flashState();
  if (t == Tab::Arp) {
    fArp.setOn(!fArp.on, fHub.now());
    cue(fArp.on ? Cue::RepeatOn : Cue::RepeatOff);
  } else if (t == Tab::Scales) {
    fO.inKey = !fO.inKey;
  } else if (t == Tab::Chords) {
    if (fO.chord) fLastType = fO.chord;
    fO.chord = fO.chord ? 0 : fLastType;
    if (fO.chord && fMode == Mode::Chord) setChordMatch(false);
  } else {
    setChordMatch(mode() != Mode::Chord);
  }
  saveOpts();
  flashChange(was);
  paint();
  fHub.rewake();
}

void Push1::padMsg(int note, int vel, bool on) {
  const int i = note - 36, x = i % 8, y = i / 8;
  const Mode md = mode();
  if (on) fHeld.insert(note); else fHeld.erase(note);
  if (setsOpen()) { setsPad(i, on, vel); return; }
  if (fBrKind >= 0 && fBrKind != 2) { if (on) browserPad(x, 7 - y); return; }  // the pads show the lists; with Browse they go on playing
  if (md == Mode::Session && liveShown()) {
    if (on) livePad(x, 7 - y);
    return;
  }
  if (md == Mode::Session) {
    if (!on) return;
    const int t = fTrackBank + x, sc = fScene + (7 - y);
    if (t >= (int)fM.tracks().size()) return;
    if (fM.slot(t, sc) == Slot::Empty) fM.stopTrack(t);
    else fM.launch(t, sc);
    return;
  }
  if (md == Mode::Mixer) {
    if (on && fTrackBank + x < (int)fM.tracks().size()) fM.selectTrack(fTrackBank + x);
    return;
  }
  if (md == Mode::Chord) {
    auto* cm = fM.chordMatch();
    if (on) cm->padDown(x, y, fAccent ? 1.f : std::clamp(vel / 127.f, 0.05f, 1.f));
    else cm->padUp(x, y);
    return;
  }
  if (md == Mode::Drum && y >= 4) {  // the step lane: 32 steps of 1/16 of the selected pad, top row first
    if (!on) return;
    const int sel = fM.selectedTrack(), pitch = 36 + fDrumSel;
    stepPages();
    const int first = fStepPage * kSteps, step = (7 - y) * 8 + x;
    int ps;
    auto st = fM.steps(sel, pitch, kSteps, 0.25, &ps, first);
    const bool was = step < (int)st.size() && st[step];
    fM.setStep(sel, pitch, first + step, 0.25, !was, fAccent ? 1.f : std::clamp(vel / 127.f, 0.3f, 1.f));
    return;
  }
  if (!on) { releasePad(note); return; }
  int pitch;
  if (md == Mode::Drum) {
    const int d = drumIndex(note);
    if (d < 0) return;
    fDrumSel = d;
    pitch = 36 + d;
  } else {
    pitch = padPitch(x, y);
    if (pitch < 0) return;
  }
  float v = vel / 127.f;
  if (fAccent) v = 1;
  else if (fO.vel == 1) v = std::pow(v, .6f);
  else if (fO.vel == 2) v = std::pow(v, 1.6f);
  else if (fO.vel == 3) v = 100 / 127.f;
  auto ts = playTracks();
  if (!ts.empty()) pressPad(note, pitch, v, ts, md == Mode::Note);
}

void Push1::touch(int note, bool on) {
  if (note == 12) return;  // the touch strip's touch
  const bool dial = page() == Page::Device || page() == Page::Volume || page() == Page::Pan || page() == Page::Master;
  if (on) {
    fTouched = note;
    if (note <= 7 && dial) {
      const std::string id = knobParam(note);
      if (!id.empty()) { fM.gestureBegin(id); fTouchId[note] = id; }
    }
    return;
  }
  if (fTouched == note) fTouched = -1;
  if (fClipTurned) { fClipTurned = false; fM.clipDone(); }
  if (note <= 7) {  // a turn ended: one undo step
    std::string id = dial ? knobParam(note) : "";
    if (fTouchId.count(note)) { id = fTouchId[note]; fTouchId.erase(note); }  // the page may have changed under the hand
    if (!id.empty()) { fM.gestureEnd(id); fAcc.erase(id); }
  }
}

void Push1::encoder(int cc, int raw) {
  const int dl = raw < 64 ? raw : raw - 128;
  const Page pg = page();
  auto stepOf = [&](int k, int need) {  // menu knobs: a step per `need` clicks
    int& a = fEncAcc[k];
    a += dl;
    if (std::abs(a) < need) return 0;
    const int s = a > 0 ? 1 : -1;
    a = 0;
    return s;
  };
  if (setsOpen()) {  // knobs 1 and 2 pick the group and the preset, the others rest
    if (cc == Enc0 || cc == Enc0 + 1) setsKnob(cc - Enc0, stepOf(500 + cc, 2));
    return;
  }
  if (cc == Tempo) {  // song position, 1 beat a click; Shift: tempo
    if (fShift) fM.setBpm(std::clamp(fM.bpm() + dl, 20.0, 999.0));
    else fM.setBeat(std::max(0.0, std::floor(fM.beat() + 1e-6) + dl));
    return;
  }
  if (cc == Swing) {  // the selected track's volume; Shift: master
    auto ts = fM.tracks();
    const int s = fM.selectedTrack();
    if (fShift || s < 0) nudge("ms", dl / 127.0);
    else nudge("hd:" + ts[s].id, dl / 127.0);
    return;
  }
  const int k = cc - Enc0;  // 0..7, 8 = the master knob (9th)
  if (pg == Page::Browser) {
    if (k < 6) browserTurn(k, stepOf(100 + k, k % 2 ? 1 : 4));
    return;
  }
  if (pg == Page::Scales || (pg == Page::Hold && fHoldBtn == Scales)) {
    const int s = stepOf(200 + k, 3);
    if (!s) return;
    auto names = fM.scaleNames();
    switch (k) {
      case 0: fM.setKey((fM.keyRoot() + s + 12) % 12, fM.scaleName()); break;
      case 1: {
        if (names.empty()) break;
        int j = (int)(std::find(names.begin(), names.end(), fM.scaleName()) - names.begin());
        j = (j + s + (int)names.size()) % (int)names.size();
        fM.setKey(fM.keyRoot(), names[j]);
        break;
      }
      case 2: fO.inKey = !fO.inKey; break;
      case 3: fO.rows = (fO.rows + s + 3) % 3; break;
      case 4: fO.vel = (fO.vel + s + 4) % 4; break;
      case 5: fO.pressure = (fO.pressure + s + 3) % 3; hello(); break;
      case 6: fO.strip = (fO.strip + 1) % 2; hello(); break;
      case 7: {
        const int o = fOct;
        fOct += s;
        if (padPitch(0, 0) < 0 && padPitch(7, 7) < 0) fOct = o;
        if (fOct != o) flashText(std::to_string(shownOct()), s > 0 ? Cue::OctUp : Cue::OctDn);
        break;
      }
      case 8:  // chords on the pads; with Shift their inversion
        if (!fShift) fO.chord = std::clamp(fO.chord + s, 0, kChordTypes - 1);
        else if (fO.chord) fO.inversion = std::clamp(fO.inversion + s, 0, (int)kAutoInv);
        break;
    }
    saveOpts();
    return;
  }
  if (pg == Page::Repeat || (pg == Page::Hold && fHoldBtn == Repeat)) {
    const int s = stepOf(300 + k, k == 7 ? 2 : 3);
    if (!s) return;
    auto& a = fArp.set;
    switch (k) {
      case 0: a.style = (a.style + s + Arp::kStyles) % Arp::kStyles; break;
      case 1: a.rate = std::clamp(a.rate + s, 0, 7); break;
      case 2: a.octaves = std::clamp(a.octaves + s, 1, 4); break;
      case 3: a.gate = std::clamp(a.gate + .05f * s, .05f, 1.f); break;
      case 4: a.swing = std::clamp(a.swing + .05f * s, 0.f, .5f); break;
      case 5: fArp.setHold(!a.hold); break;
      case 6: a.vel = std::clamp(a.vel + 16 * s, 0, 127); break;
      case 7: fArp.turnStrum(s); break;
      case 8: fArp.setMode(a.mode + s); break;
    }
    saveOpts();
    return;
  }
  if (pg == Page::Hold && fHoldBtn == FixedLen) {
    const int s = stepOf(600 + k, 3);
    if (k == 0 && s) {
      bool on;
      const int n = fM.fixedBars(&on);
      fM.setFixedBars(std::clamp(s > 0 ? n * 2 : n / 2, 1, 32), on);
    }
    return;
  }
  if (pg == Page::Clip) {
    static constexpr Model::ClipPart kPart[3] = {Model::ClipPart::Start, Model::ClipPart::Length, Model::ClipPart::Repeats};
    if (k > 2) return;
    const int s = k == 2 ? stepOf(700, 4) : stepOf(701 + k, 2);
    if (!s) return;
    fM.turnClip(fM.selectedTrack(), kPart[k], s, fShift ? .25 : 1);
    fClipTurned = true;
    return;
  }
  if (pg == Page::Hold && fHoldBtn == Quantize) {
    const int s = stepOf(400 + k, 3);
    if (k == 0 && s) fQuantGrid = std::clamp(s > 0 ? fQuantGrid * 2 : fQuantGrid / 2, 1, 8);
    if (k == 1 && s) fQuantAmt = std::clamp(fQuantAmt + 10 * s, 0, 100);
    return;
  }
  const double dn = dl / 127.0 * (fShift ? .1 : 1);
  if (pg == Page::Master && k == 8) {
    const auto all = fM.masterParams();
    if (const size_t j = (size_t)(fMasterBank + 1) * 8; j < all.size()) nudge(all[j], dn);
    return;
  }
  if (k == 8) {  // the 9th parameter: next bank's first (device), 9th track (volume / pan)
    if (fPage == Page::Volume || fPage == Page::Pan) {
      auto ts = fM.tracks();
      const int t = fTrackBank + 8;
      if (t < (int)ts.size()) nudge(fPage == Page::Volume ? "hd:" + ts[t].id : fRet.empty() ? "hp:" + ts[t].id : "t:" + ts[t].id + ":sd-" + fRet, dn);
    } else {
      const int s = fM.selectedTrack();
      if (s < 0) return;
      auto devs = fM.devices(s);
      std::vector<std::string> nm;
      knobParams(&nm);
      int di = fDevice < 0 || fDevice >= (int)devs.size() ? 0 : fDevice;
      if (fDevice < 0) for (int i = 0; i < (int)devs.size(); i++) if (!devs[i].track) { di = i; break; }
      if (di < (int)devs.size()) {
        const int bank = fBank[fM.tracks()[s].id + "#" + std::to_string(di)];
        const size_t j = (size_t)(bank + 1) * 8;
        if (j < devs[di].params.size()) nudge(devs[di].params[j], dn);
      }
    }
    return;
  }
  nudge(knobParam(k), dn);
}

void Push1::flash() { fFlashT = fHub.now(); endCue(); }

void Push1::closeBrowser() {
  if (fBrKind < 0) return;
  fBrKind = -1;
  fWave = {};
  fM.browseCancel();
}

void Push1::openBrowser(int kind) {
  if (fBrKind == kind) { closeBrowser(); return; }
  closeBrowser();
  fBrKind = kind;
  std::vector<int> st = fM.browseStart(kind, fDevice);
  st.resize(3);
  fBrSel = {st[0], st[1], st[2]};
  fBrLevel = kind == 2 ? 2 : 1;
  fBrTop = {};
  fScales = false;
  fRepeatPage = false;
}

void Push1::browserTurn(int knob, int dir) {
  if (!dir) return;
  const int level = knob / 2;
  auto size = [&](int lv) { return (int)fM.browse(fBrKind, lv, {fBrSel[0], fBrSel[1], fBrSel[2]}).items.size(); };
  const int n = size(level);
  if (!n) return;
  fBrLevel = level;
  int at = fBrSel[level] + dir * (knob % 2 ? std::max(1, n / 8) : 1);
  // past the end of a group the list goes on in the next one (devices; in Browse: presets)
  const bool inGroup = fBrKind == 2 ? level == 2 : level == 1;
  if (inGroup && (at < 0 || at >= n)) {
    const int g = fBrSel[0] + (at < 0 ? -1 : 1);
    if (g < 0 || g >= size(0)) at = std::clamp(at, 0, n - 1);
    else {
      fBrSel[0] = g;
      at = at < 0 ? std::max(0, size(level) - 1) : 0;
    }
  }
  browserSet(level, at);
}

// the cursor of one list onto a row; the lists that hang on it follow
void Push1::browserSet(int level, int at) {
  const int n = (int)fM.browse(fBrKind, level, {fBrSel[0], fBrSel[1], fBrSel[2]}).items.size();
  fBrLevel = level;
  fBrSel[level] = std::clamp(at, 0, std::max(0, n - 1));
  if (fBrKind == 2) {
    if (level == 1) {  // another device: its own presets, from the one it has now
      fM.browseCancel();
      std::vector<int> st = fM.browseStart(2, -1, fBrSel[1]);
      st.resize(3);
      fBrSel = {st[0], st[1], st[2]};
    } else {
      if (level == 0) fBrSel[2] = 0;
      fM.browsePreview(2, {fBrSel[0], fBrSel[1], fBrSel[2]});
    }
    return;
  }
  for (int l = level + 1; l < 3; l++) fBrSel[l] = 0;
}

// Add a device / effect / track: three lists of 8 rows on the pads, two pads wide. The bottom or top pad of a list that goes on
// also scrolls it by one, so pressing it again keeps going.
void Push1::browserPad(int x, int row) {
  const int lv = x / 3;
  if (x % 3 == 2) return;
  const int n = (int)fM.browse(fBrKind, lv, {fBrSel[0], fBrSel[1], fBrSel[2]}).items.size(), k = fBrTop[lv] + row;
  if (k >= n) return;
  browserSet(lv, k);
  if (row == 7 && fBrTop[lv] + 8 < n) fBrTop[lv]++, listWave(lv, 1, -1);
  else if (row == 0 && fBrTop[lv] > 0) fBrTop[lv]--, listWave(lv, -1, -1);
  else if (n > 1 && (k == n - 1 || k == 0)) listWave(lv, k ? 1 : -1, row);  // nothing further
}

void Push1::wantListPads(Want& w) {
  const std::vector<int> path(fBrSel.begin(), fBrSel.end());
  const CList groups = fM.browse(fBrKind, 0, path);
  const uint32_t group = fBrSel[0] < (int)groups.colors.size() ? groups.colors[fBrSel[0]] : 0xffffff;
  for (int lv = 0; lv < 3; lv++) {
    const CList l = lv ? fM.browse(fBrKind, lv, path) : groups;
    const int n = (int)l.items.size();
    int& top = fBrTop[lv];
    top = std::clamp(top, std::max(0, fBrSel[lv] - 7), std::max(0, fBrSel[lv]));  // the cursor stays in view
    top = std::clamp(top, 0, std::max(0, n - 8));
    for (int row = 0; row < 8 && top + row < n; row++) {
      const int k = top + row, i = (7 - row) * 8 + lv * 3;
      const uint8_t c = colorOf(k < (int)l.colors.size() ? l.colors[k] : group);
      const bool act = lv == fBrLevel;
      w.pad[i] = w.pad[i + 1] = k == fBrSel[lv] ? (act ? kWhite : shade(c, 0)) : shade(c, act ? 1 : 2);
      if (const int v = listWaveAt(lv, row)) w.pad[i] = w.pad[i + 1] = v < 0 ? kOff : v == 3 ? kWhite : shade(c, 2 - v);
      w.padRaw[i] = w.padRaw[i + 1] = true;
    }
  }
}

void Push1::listPick(int level, int row) {
  if (fBrKind < 0 || level < 0 || level > 2) return;
  browserSet(level, row);
  paint();
}
void Push1::listUse() {
  if (fBrKind < 0) return;
  browserSelect();
  paint();
  fHub.rewake();
}
void Push1::listLeave() {
  closeBrowser();
  paint();
}

void Push1::browserSelect() {
  const int kind = fBrKind;
  fBrKind = -1;
  fDevice = kind == 2 ? fDevice : -1;
  if (kind != 2) fTrackKnobs = false;
  fM.browseAdd(kind, {fBrSel[0], fBrSel[1], fBrSel[2]});
  flash();
}

void Push1::playPress() {
  const double now = fHub.now();
  if (now - fPlayT > .45) fPlayN = 0;
  fPlayT = now;
  fPlayN++;
  if (fPlayN == 1) {
    if (fM.playing()) fM.stop();
    else { fPlayFrom = fM.beat(); fM.play(); }
  } else if (fPlayN == 2) {  // double press: stop and go back to where the first press started
    fM.stop();
    fM.setBeat(fPlayFrom);
  } else {
    fM.stop();
    fM.setBeat(0);
  }
}

// the layers that hold now, the most special first
std::vector<std::string> Push1::layers() const {
  const Mode md = mode();
  const std::string pads = md == Mode::Session ? "p:session|" : md == Mode::Drum ? "p:drum|" : "p:note|";
  const std::string knobs = fScales ? "k:scales|" : fPage == Page::Volume ? "k:vol|" : fPage == Page::Pan ? "k:pan|" : "k:device|";
  const std::string mod = fShift ? "shift" : fHeldMod;
  std::vector<std::string> r;
  if (!mod.empty()) r = {pads + mod, knobs + mod, "all|" + mod};
  r.insert(r.end(), {pads, knobs, "all|"});
  return r;
}

void Push1::button(int cc, bool down) {
  const PushControl* c = pushButton(cc);
  if (cc == Shift || !c) { press(cc, down); return; }  // Shift always is Shift
  if (cc == Select || cc == Delete) fHeldMod = down ? c->id : fHeldMod == c->id ? "" : fHeldMod;
  if (!down) {
    auto it = fPressed.find(cc);
    if (it == fPressed.end()) return;
    const std::string a = it->second;
    fPressed.erase(it);
    act(*c, a, false);
    return;
  }
  // while a list is open its own buttons work the list
  const bool list = (fBrKind >= 0 && (cc == Select || cc == Left || cc == Right || cc == Up || cc == Down || cc == PgL || cc == PgR)) ||
                    (setsOpen() && (cc == OctUp || cc == OctDn || cc == Note));
  std::string a = "=";
  if (!list) {
    a = fHub.pushMap().get(c->id, layers()).action;
    if (a.empty()) a = "none";
  }
  fPressed[cc] = a;
  act(*c, a, true);
}

void Push1::act(const PushControl& c, const std::string& action, bool down) {
  if (action == "none") return;
  if (action == "=") { press(c.num, down); return; }
  if (action.rfind("cmd:", 0) == 0) { if (down) fM.runCommand(action.substr(4)); return; }
  const PushAction* a = pushAction(action);
  if (!a) return;
  if (a->cc >= 0) {
    const bool was = fShift;
    if (a->cc != Shift && c.num != a->cc) fShift = a->shift;  // on another button Shift only chose the layer
    press(a->cc, down);
    if (a->cc != Shift) fShift = was;
    return;
  }
  if (!down) return;
  if (a->cmd) { fM.runCommand(a->cmd); return; }
  if (action == "tarm" && partButtons() && c.num >= Row1 && c.num < Row1 + 8) { livePart(c.column); return; }
  const auto ts = fM.tracks();
  const int t = fTrackBank + std::max(0, c.column);
  const bool there = t < (int)ts.size();
  if (action == "tsel" && there) {
    fM.selectTrack(t);
    fDevice = fTrackKnobs ? 0 : -1;
    if (fPage == Page::Master) setPage(Page::Device);
  }
  else if (action == "tarm" && there) {  // Mute and Solo turn the arm buttons into mute or solo buttons
    if (fRow == 1) fM.setMute(t, !ts[t].mute);
    else if (fRow == 2) fM.pressSolo(t, fShift);
    else fM.pressArm(t, fShift);
  } else if (action == "tmute" && there) fM.setMute(t, !ts[t].mute);
  else if (action == "tsolo" && there) fM.pressSolo(t, fShift);
  else if (action == "tstop" && there) fM.stopTrack(t);
  else if (action == "tempoUp" || action == "tempoDn") fM.setBpm(std::clamp(fM.bpm() + (action == "tempoUp" ? 1 : -1), 20.0, 999.0));
  else if (action == "stopall") {
    for (int i = 0; i < (int)ts.size(); i++) fM.stopTrack(i);
    fM.stop();
  } else if (action == "bankL" || action == "bankR") {
    fTrackBank = std::clamp(fTrackBank + (action == "bankR" ? 8 : -8), 0, std::max(0, ((int)ts.size() - 1) / 8 * 8));
  } else if (action == "seclaunch" && c.num >= RateLo && c.num <= RateHi) {
    if (liveShown()) { if (const int r = fTrackBank + RateHi - c.num; r < (int)ts.size()) fM.liveHold(r); }
    else if (fScene + (RateHi - c.num) < fM.scenes()) fM.launchScene(fScene + (RateHi - c.num));
  } else if (action == "rate" && c.num >= RateLo && c.num <= RateHi) {
    fArp.set.rate = RateHi - c.num;
    if (!fArp.on) fArp.setOn(true, fHub.now());
    saveOpts();
  }
}

void Push1::press(int cc, bool down) {
  const double now = fHub.now();
  if (cc == Shift) { fShift = down; return; }
  if (cc == Select) { fSelectHeld = down; if (down && fBrKind >= 0) browserSelect(); return; }
  if (down) { fSay.clear(); fSayT = -1; }  // the next press is about something else
  if (down && fClipTurned) { fClipTurned = false; fM.clipDone(); }
  if (cc == Repeat || cc == Scales || cc == Quantize || cc == FixedLen) {
    if (!down) { releaseHold(cc); return; }
    if (fShift && cc != FixedLen) {
      if (cc == Quantize) fM.quantize(fQuantGrid, fQuantAmt / 100.0);
      return;
    }
    // tap acts at once (feels instant); still down at the hold time = the hold page, and the tap is taken back
    fHoldBtn = cc;
    fHoldT = now;
    fHoldOpen = false;
    fSnapScales = fScales;
    fSnapScalesOn = fScalesOn;
    fSnapRepeat = fRepeatPage;
    fSnapArp = fArp.on;
    if (cc == Quantize) { fM.quantize(fQuantGrid, fQuantAmt / 100.0); return; }
    if (cc == FixedLen) {
      const int n = fM.fixedBars(&fSnapFixed);
      fM.setFixedBars(n, !fSnapFixed);
      sayLine(fSnapFixed ? "Fixed length off: a recording goes on until you stop it" : "Fixed length: a recording ends after " + std::to_string(n) + (n == 1 ? " bar" : " bars"));
      return;
    }
    if (cc == Scales) {
      closeBrowser();
      fScales = fScalesOn = !fScales;
      fChordTab = false;
      if (fScales) fRepeatPage = false;
    } else {
      closeBrowser();
      if (!fArp.on) { fArp.setOn(true, now); fRepeatPage = true; fScales = false; }
      else if (fRepeatPage) { fArp.setOn(false, now); fRepeatPage = false; }
      else { fRepeatPage = true; fScales = false; }
    }
    return;
  }
  if (!down) {
    if (cc == Note) releaseHold(cc);
    return;
  }
  if (setsOpen() && (cc == OctUp || cc == OctDn)) { setsScroll(cc == OctDn ? 1 : -1); return; }
  auto ts = fM.tracks();
  const int nT = (int)ts.size(), sel = fM.selectedTrack();
  auto closeOverlays = [&] { closeBrowser(); fScales = false; fRepeatPage = false; };
  switch (cc) {
    case Play: playPress(); break;
    case Rec: fM.record(); break;
    case Stop:
      if (fMode == Mode::Session && !liveShown() && sel >= 0) fM.stopTrack(sel);
      else fM.stop();
      break;
    case Metro: fM.setMetronome(!fM.metronome()); break;
    case Tap: {
      if (!fTaps.empty() && now - fTaps.back() > 2) fTaps.clear();
      fTaps.push_back(now);
      if (fTaps.size() > 4) fTaps.erase(fTaps.begin());
      if (fTaps.size() >= 2) fM.setBpm(std::clamp(60.0 * (fTaps.size() - 1) / (fTaps.back() - fTaps.front()), 20.0, 999.0));
      break;
    }
    case Undo: if (fShift) fM.redo(); else fM.undo(); break;
    case New: fM.newTrack(); break;
    case Dup: fM.duplicate(); break;
    case Delete: fM.deleteSel(); break;
    case Accent:
      fAccent = !fAccent;
      cue(fAccent ? Cue::AccentOn : Cue::AccentOff);
      break;
    case OctUp:
    case OctDn: {
      if (mode() == Mode::Drum) { turnPage(cc == OctUp ? 1 : -1); break; }
      const int o = fOct;
      fOct += cc == OctUp ? 1 : -1;
      if (fOct < -2 || fOct > 9 || (padPitch(0, 0) < 0 && padPitch(7, 7) < 0)) fOct = o;
      if (fOct != o) flashText(std::to_string(shownOct()), fOct > o ? Cue::OctUp : Cue::OctDn);
      saveOpts();
      break;
    }
    case Note:
      if (fSetsStay) { showSets(false); break; }
      if (!fShift && fM.chordMatch()) {  // still down later: Chord Match's presets on the pads, and the tap is taken back
        fHoldBtn = cc;
        fHoldT = now;
        fHoldOpen = false;
        fSnapMode = fMode;
        fSnapScales = fScales;
        fSnapScalesOn = fScalesOn;
        fSnapRepeat = fRepeatPage;
        fSnapArp = fArp.on;
      }
      closeOverlays();
      if (fShift && fM.chordMatch()) { setChordMatch(fMode != Mode::Chord); break; }
      if (fMode == Mode::Chord) setChordMatch(false);
      fMode = Mode::Note;
      break;
    case Session:
      if (fShift && liveShown() && !fLive.song.empty()) { fM.nextSong(); break; }
      if (fLive.can) { livePress(); break; }
      closeOverlays();
      if (fMode == Mode::Chord) setChordMatch(false);
      fMode = fMode == Mode::Session ? Mode::Note : Mode::Session;
      break;
    case p1::Device:
      if (fBrKind == 0) { closeBrowser(); break; }
      if (fPage == Page::Device && fTrackKnobs && !fScales && !fRepeatPage && fBrKind < 0) {  // from the track's own controls: the device
        fTrackKnobs = false;
        fDevice = -1;
        if (fMode == Mode::Mixer) fMode = Mode::Note;
        cue(Cue::Ripple);
        break;
      }
      if (fPage == Page::Device && !fScales && !fRepeatPage && fBrKind < 0) { openBrowser(0); break; }
      closeOverlays();
      if (fMode == Mode::Mixer) fMode = Mode::Note;
      setPage(Page::Device);
      cue(Cue::Ripple);
      break;
    case Track: {  // the track's own controls, and back
      const bool was = fPage == Page::Device && fTrackKnobs && !fScales && !fRepeatPage && fBrKind < 0;
      closeOverlays();
      if (fMode == Mode::Mixer) fMode = Mode::Note;
      setPage(Page::Device);
      fTrackKnobs = !was;
      fDevice = was ? -1 : 0;
      break;
    }
    case p1::Clip:
    case p1::Master: {
      const Page p = cc == p1::Clip ? Page::Clip : Page::Master;
      const bool was = page() == p;
      closeOverlays();
      setPage(was ? fMode == Mode::Mixer ? Page::Volume : Page::Device : p);
      if (!was && p == Page::Master) { fMasterBank = 0; fM.showMaster(true); }
      break;
    }
    case Double: sayLine(sel < 0 ? "No track" : fM.doubleClip(sel)); break;
    case Automation: sayLine("Automation: " + fM.nextAutoMode()); break;
    case Browse: openBrowser(2); break;
    case AddFx: openBrowser(1); break;
    case AddTrack: openBrowser(3); break;
    case Volume:
      closeOverlays();
      if (fMode == Mode::Mixer && fPage != Page::Volume) {  // from the pans or sends: the volumes again
        setPage(Page::Volume);
      } else if (fMode == Mode::Mixer) {  // Volume again: the Mixer closes, back to the device
        fMode = Mode::Note;
        setPage(Page::Device);
        fM.openMixer(false);
        cue(Cue::MixerOff);
      } else {
        setPage(Page::Volume);
        fMode = Mode::Mixer;
        fM.openMixer(true);
        cue(Cue::MixerOn);
      }
      break;
    case Pan: {
      closeOverlays();
      std::string next;
      if (fMode == Mode::Mixer && fPage == Page::Pan) {  // again: the sends, one return after the other, then the pans
        const auto R = fM.returns();
        size_t i = 0;
        while (i < R.size() && R[i].first != fRet) i++;
        if (fRet.empty()) i = 0; else i++;
        if (i < R.size()) next = R[i].first;
      }
      fRet = next;
      setPage(Page::Pan);
      break;
    }
    case Mute: fRow = fRow == 1 ? 0 : 1; break;
    case Solo: fRow = fRow == 2 ? 0 : 2; break;
    case Left:
    case Right: {
      const int d = cc == Right ? 1 : -1;
      if (fBrKind >= 0) { browserTurn(0, d); break; }
      if (liveShown()) { fPartBank = std::clamp(fPartBank + 4 * d, 0, std::max(0, (int)fLive.parts.size() - 7)); break; }
      if (fPage == Page::Device && fMode != Mode::Session && fMode != Mode::Mixer && sel >= 0) {
        auto devs = fM.devices(sel);
        int di = fDevice < 0 ? 0 : fDevice;
        if (fDevice < 0) for (int i = 0; i < (int)devs.size(); i++) if (!devs[i].track) { di = i; break; }
        fTrackKnobs = false;
        fDevice = std::clamp(di + d, 0, std::max(0, (int)devs.size() - 1));
      } else {
        fTrackBank = std::clamp(fTrackBank + d * (fMode == Mode::Mixer ? 1 : 8), 0, std::max(0, nT - 1));
      }
      break;
    }
    case Up:
    case Down: {
      const int d = cc == Down ? 1 : -1;
      if (fBrKind >= 0) { browserTurn(2 * fBrLevel, d); break; }
      if (liveShown()) { fTrackBank = std::clamp(fTrackBank + d, 0, std::max(0, nT - 8)); break; }
      if (fMode == Mode::Session) { fScene = std::clamp(fScene + d, 0, std::max(0, fM.scenes() - 1)); break; }
      if (nT == 0) break;
      const int t = std::clamp(sel + d, 0, nT - 1);
      fM.selectTrack(t);
      fDevice = fTrackKnobs ? 0 : -1;
      if (fPage == Page::Master) setPage(Page::Device);
      if (t < fTrackBank) fTrackBank = t;
      if (t >= fTrackBank + 8) fTrackBank = t - 7;
      break;
    }
    case PgL:
    case PgR: {
      const int d = cc == PgR ? 1 : -1;
      if (fBrKind >= 0) { browserTurn(4, d); break; }
      if (fPage == Page::Master) { fMasterBank = std::clamp(fMasterBank + d, 0, std::max(0, ((int)fM.masterParams().size() - 1) / 8)); break; }
      if (sel < 0) break;
      auto devs = fM.devices(sel);
      int di = fDevice < 0 ? 0 : fDevice;
      if (fDevice < 0) for (int i = 0; i < (int)devs.size(); i++) if (!devs[i].track) { di = i; break; }
      if (di >= (int)devs.size()) break;
      const int nb = std::max(1, (int)(devs[di].params.size() + 7) / 8);
      int& b = fBank[ts[sel].id + "#" + std::to_string(di)];
      b = std::clamp(b + d, 0, nb - 1);
      break;
    }
    default: break;
  }
}

void Push1::setPage(Page p) {
  if (p == fPage) return;
  if (fClipTurned) { fClipTurned = false; fM.clipDone(); }
  const Page was = fPage;
  fPage = p;
  if (was == Page::Master) fM.showMaster(false);
}

void Push1::sayLine(const std::string& t) {
  if (t.empty()) return;
  fSay = t;
  fSayT = fHub.now();
}

// the step lane shows 32 steps of the clip: another track or a shorter clip brings it back into the clip
int Push1::stepPages() {
  const int sel = fM.selectedTrack();
  if (sel != fStepTrack) { fStepTrack = sel; fStepPage = 0; }
  const int n = std::max(1, (int)std::ceil(fM.stepBeats(sel) / (kSteps * .25) - 1e-6));
  fStepPage = std::clamp(fStepPage, 0, n - 1);
  return n;
}

void Push1::turnPage(int d) {
  const int n = stepPages();
  const int p = std::clamp(fStepPage + d, 0, n - 1);
  if (p == fStepPage) { sayLine(n == 1 ? "32 steps: Double makes the clip longer" : d > 0 ? "The last steps of the clip" : "The first steps of the clip"); return; }
  fStepPage = p;
  sayLine("Steps " + std::to_string(p * kSteps + 1) + "-" + std::to_string((p + 1) * kSteps) + ", page " + std::to_string(p + 1) + " of " + std::to_string(n));
}

void Push1::releaseHold(int cc) {
  if (fHoldBtn != cc) return;
  if (cc == Note && fHoldOpen) setsEnd();
  if (!fHoldOpen && (cc == Scales || cc == Repeat)) {  // a tap: only now it is sure that it switches something
    if (fArp.on != fSnapArp) cue(fArp.on ? Cue::RepeatOn : Cue::RepeatOff);
    else if (cc == Scales && fScales != fSnapScales) cue(fScales ? Cue::ScalesOn : Cue::ScalesOff);
  }
  fHoldBtn = -1;
  fHoldOpen = false;
}

// ================================================================ time
// how often the lights must be stepped now (0 = nothing moves): pad meters 25/s, flash, pulses / metronome / playing state
// Chord Match: chords one step dimmer than full, notes two (Ilja's rule), the last played chord full, held pads white,
// the next-chord hints breathe between medium and full (stepped here: the Push 1 gets no MIDI clock for its own pulses).
// Every pad is raw: the Pads brightness setting must not squeeze these shades together.
void Push1::wantChordPads(Want& w) {
  auto* cm = fM.chordMatch();
  const auto look = cm->cm.look();
  const bool up = std::fmod(fHub.now(), 1.2) < 0.6;
  for (int i = 0; i < 64; i++) {
    const midiwin::PadLook& L = look[i];
    w.padRaw[i] = true;
    if (!L.color) { w.pad[i] = 0; continue; }
    const uint8_t c = colorOf(L.color & 0xffffff);
    if (L.held) { w.pad[i] = kWhite; continue; }
    if (L.fx) {  // the pad's own effect, stepped here
      const double t = fHub.now();
      if (L.fx == 1) {
        const double h = std::fmod(t / 4 + i * .03, 1.0) * 14;  // round the palette's fourteen hues
        w.pad[i] = shade((uint8_t)(5 + 4 * std::min(13, (int)h)), L.shade);
      } else if (L.fx <= 4) {
        const double per = L.fx == 2 ? 2 : L.fx == 3 ? 1 : .5, ph = (1 - std::cos(2 * 3.14159265358979 * t / per)) / 2;
        w.pad[i] = shade(c, std::max(L.shade, 2 - std::min(2, (int)(ph * 3))));
      } else {
        const double per = L.fx == 5 ? 1 : L.fx == 6 ? .5 : .25;
        w.pad[i] = std::fmod(t / per, 1.0) < .5 ? shade(c, L.shade) : 0;
      }
      continue;
    }
    if (L.chord) {
      const int x = i % 8, y = i / 8;
      const bool last = cm->cm.chordIndex(x, y) == cm->cm.cur();
      w.pad[i] = last ? c : L.hint >= 0 && cm->cm.hintsOn ? (up ? c : shade(c, 1)) : shade(c, L.shade);
    } else {
      w.pad[i] = shade(c, L.shade);
    }
  }
}

double Push1::period() const {
  double p = 0;
  auto take = [&](double v) { if (p == 0 || v < p) p = v; };
  if (fMode == Mode::Mixer) take(0.04);
  if (fFlashT >= 0) take(0.05);
  if (fM.metronome() || fM.playing() || fArp.on) take(0.1);
  if (liveShown()) { if (fLive.wait >= 0) take(0.15); }  // what waits blinks
  else if (fMode == Mode::Session) take(0.15);
  if (fMode == Mode::Chord && !setsOpen()) {
    take(0.2);  // hint breathing
    for (auto& [pad, st] : fM.chordMatch()->cm.current().pads)
      if (st.fx) { take(0.1); break; }
  }
  return p;
}

double Push1::holdSec() const {  // Note a little longer: a quick tap must stay a tap
  return (fHoldBtn == Note ? std::max(250, fO.holdMs) : fO.holdMs) / 1000.0;
}

double Push1::nextDue() const {
  double best = fArp.due();
  auto take = [&](double t) { if (t >= 0 && (best < 0 || t < best)) best = t; };
  if (fHoldBtn >= 0 && !fHoldOpen) take(fHoldT + holdSec());
  if (period() > 0) take(fPeriodAt >= 0 ? fPeriodAt : fHub.now());
  take(fGlowAt);
  if (fCueLen > 0 || fWave.level >= 0) take(fCueAt);
  if (fNoteFlashEnd >= 0) take(fNoteFlashEnd);
  for (auto& s : fStrum) take(s.at);
  if (fSayT >= 0) take(fSayT + kSaySec);
  return best;
}

void Push1::tick(double now) {
  // only a glow is due: just that light
  const bool hold = fHoldBtn >= 0 && !fHoldOpen, rest = hold || fArp.on || fMode == Mode::Mixer || fFlashT >= 0 || fCueLen > 0 || fWave.level >= 0 ||
             (fNoteFlashEnd >= 0 && now >= fNoteFlashEnd - 0.001) || !fStrum.empty() || (fSayT >= 0 && now >= fSayT + kSaySec - 0.001) || period() > 0;
  if (!rest && fPeriodAt < 0 && fGlowAt >= 0) {
    if (now >= fGlowAt - 0.001) stepGlows(now);
    return;
  }
  if (fHoldBtn >= 0 && !fHoldOpen && now >= fHoldT + holdSec() - 0.001) {
    // a hold: the tap is taken back (holding never switches anything), the settings page shows while held
    if (fHoldBtn == Note) {
      if (fSnapMode == Mode::Chord) setChordMatch(true);
      else fMode = fSnapMode;
      setsBegin();
    }
    fHoldOpen = true;
    fScales = fSnapScales;
    fScalesOn = fSnapScalesOn;
    fRepeatPage = fSnapRepeat;
    if (fArp.on != fSnapArp) fArp.setOn(fSnapArp, now);
    if (fHoldBtn == FixedLen) fM.setFixedBars(fM.fixedBars(), fSnapFixed), fSay.clear(), fSayT = -1;
  }
  if (fArp.on) fArp.step(now);
  if (fArp.count() != fArpCount) {
    fArpCount = fArp.count();
    flashNotes(fArp.last(), fArp.flashSec());
  } else if (fNoteFlashEnd >= 0 && now >= fNoteFlashEnd - 0.001) {
    fNoteFlashEnd = -1;
  }
  stepStrum(now);
  if (fCueLen > 0) {
    if (fCueT < 0) fCueT = now;
    else if (now - fCueT >= fCueLen) endCue();
  }
  if (fWave.level >= 0 && listWaveOver()) fWave = {};
  if (now >= fCueAt - 0.001) fCueAt = now + kCueStep;
  if (fMode == Mode::Mixer) {
    auto ts = fM.tracks();
    for (int x = 0; x < 8; x++) {
      const int t = fTrackBank + x;
      const float db = t < (int)ts.size() ? fM.levelDb(t) : -120.f;
      fMeter[x] = std::max(db, fMeter[x] - 1.2f);
    }
    const float m = fM.masterDb();
    fMasterMeter = std::max(m, fMasterMeter - 1.2f);
    if (m >= -0.01f) fMasterClip = now;
  }
  if (fFlashT >= 0 && now - fFlashT > 0.9) fFlashT = -1;
  if (fSayT >= 0 && now >= fSayT + kSaySec - 0.001) fSayT = -1;
  const double per = period();
  if (per > 0 && (fPeriodAt < 0 || now >= fPeriodAt - 0.001)) fPeriodAt = now + per;
  if (per == 0) fPeriodAt = -1;
  paint();
}

// ================================================================ output
void Push1::paint() {
  if (!fAttached) return;
  if (fMode == Mode::Mixer && !fM.mixerOpen()) {  // it was closed in the app
    fMode = Mode::Note;
    if (fPage == Page::Volume || fPage == Page::Pan) setPage(Page::Device);
  }
  if (!fArp.active() || !fArp.set.hold)  // the arpeggiator let its kept notes go
    fLamps.erase(std::remove_if(fLamps.begin(), fLamps.end(), [](const Lamp& l) { return !l.down; }), fLamps.end());
  Want w;
  want(w);
  bool changed = false;
  if (w.wide != fWide) {  // the same letters may be a bar of another width now
    fWide = w.wide;
    for (int i = 0; i < 4; i++)
      if (w.line[i].find(kSelGlyph) != std::string::npos) fSentLine[i] = std::string(68, '\x01');
  }
  for (int i = 0; i < 4; i++)
    if (w.line[i] != fSentLine[i]) { sendLine(i, w.line[i]); changed = true; }
  for (int i = 0; i < 64; i++) {
    uint8_t c = w.pad[i];
    if (!w.padRaw[i] && fO.bright < 2 && c >= 3) {  // Pads brightness: ordinary colours one or two shades down
      const int k = 2 - fO.bright;
      if (c == kWhite) c = shade(c, k);
      else if (c >= 4 && c < 60) {
        const int o = (c - 4) % 4;  // 0 pale 1 full 2 medium 3 dim
        if (o >= 1) c = (uint8_t)(c - o + std::min(3, o + k));
      }
    }
    if (c != fSentPad[i]) { send({0x90, (uint8_t)(36 + i), c}); fSentPad[i] = c; changed = true; }
  }
  for (int cc = 0; cc < 128; cc++) {
    if (w.btn[cc] == 255) continue;  // not a button we light
    if (w.btn[cc] != fSentBtn[cc]) { send({0xB0, (uint8_t)cc, w.btn[cc]}); fSentBtn[cc] = w.btn[cc]; changed = true; }
  }
  fGlow = std::move(w.glow);
  fGlowAt = -1;
  for (auto& [cc, g] : fGlow) {
    const double t = g.next(fHub.now() + kGlowLead);
    if (t > 0 && (fGlowAt < 0 || t < fGlowAt)) fGlowAt = t;
  }
  setFocus();  // cheap: only what changed is marked again (the app may have made its strips or devices anew)
  if (changed || fFirst) {
    fFirst = false;
    fHub.paintPush();
  }
  const std::array<int, 5> now = {fBrKind, fBrLevel, fBrSel[0], fBrSel[1], fBrSel[2]};
  if (now != fBrTold) {
    const bool was = fBrTold[0] >= 0;
    fBrTold = now;
    if ((was || fBrKind >= 0) && fHub.onPushList) fHub.onPushList();
  }
}

void Push1::sendLine(int i, const std::string& s) {
  fSentLine[i] = s;
  bool blank = true;
  for (char c : s) blank &= c == ' ';
  if (blank) { send({SX[0], SX[1], SX[2], SX[3], (uint8_t)(kClear + i), 0, 0, 0xF7}); return; }
  std::vector<uint8_t> m = {SX[0], SX[1], SX[2], SX[3], (uint8_t)(kLine + i), 0, 69, 0};
  for (char c : selBar(s, fWide)) m.push_back((uint8_t)c & 127);
  m.push_back(0xF7);
  fSend(m.data(), m.size());
}

void Push1::want(Want& w) {
  w.btn.fill(255);
  fLive = fM.live();
  wantPads(w);
  if (fFlashT < 0) wantCue(w);
  wantButtons(w);
  wantScreen(w);
  if (fSayT >= 0) w.line[3] = fSay;
  for (auto& l : w.line) { l.resize(68, ' '); for (auto& c : l) if ((unsigned char)c > 127) c = '?'; }
}

void Push1::wantPads(Want& w) {
  const double now = fHub.now();
  const int ph = (int)std::floor(now / 0.15);  // the pulse / blink step (no MIDI clock on Push 1: we step it)
  auto pulse = [&](uint8_t c) { static const int s[4] = {0, 1, 2, 1}; return shade(c, s[ph & 3]); };
  auto blink = [&](uint8_t c) { return (ph / 2) & 1 ? c : (uint8_t)0; };
  if (setsOpen()) { wantSetPads(w); return; }
  if (fFlashT >= 0) {  // confirm: every pad white, then fading
    const double t = now - fFlashT;
    const uint8_t c = t < 0.06 ? kWhite : t < 0.3 ? kWhite : t < 0.55 ? 2 : t < 0.8 ? 1 : 0;
    if (c) { w.pad.fill(c); w.padRaw.fill(true); return; }
  }
  if (fBrKind >= 0 && fBrKind != 2) { wantListPads(w); return; }
  auto ts = fM.tracks();
  const int sel = fM.selectedTrack();
  const Mode md = mode();
  if (liveShown()) { wantLivePads(w); return; }
  if (md == Mode::Session) {
    for (int x = 0; x < 8; x++)
      for (int y = 0; y < 8; y++) {
        const int t = fTrackBank + x, sc = fScene + (7 - y), i = y * 8 + x;
        if (t >= (int)ts.size() || sc >= fM.scenes()) continue;
        const Slot s = fM.slot(t, sc);
        const uint8_t c = colorOf(fM.slotColor(t, sc) ? fM.slotColor(t, sc) : ts[t].rgb);
        w.pad[i] = s == Slot::Empty ? 0 : s == Slot::Playing ? pulse(c) : s == Slot::Queued ? blink(c)
                 : s == Slot::Recording ? pulse(kPadRed) : c;
        w.padRaw[i] = s == Slot::Playing || s == Slot::Recording;
      }
    return;
  }
  if (md == Mode::Mixer) {
    static const uint8_t col[7] = {kPadGreen, kPadGreen, kPadGreen, kPadGreen, kPadYellow, kPadOrange, kPadRed};
    for (int x = 0; x < 8; x++) {
      const int t = fTrackBank + x;
      if (t >= (int)ts.size()) continue;
      w.pad[x] = colorOf(ts[t].rgb);
      for (int y = 1; y < 8; y++) w.pad[y * 8 + x] = fMeter[x] >= kMeterDb[y - 1] ? col[y - 1] : 0;
      for (int y = 1; y < 8; y++) w.padRaw[y * 8 + x] = true;
    }
    return;
  }
  if (md == Mode::Drum) {
    auto pads = fM.drumPads(sel);
    for (int d = 0; d < 16; d++) {
      const int i = (d / 4) * 8 + d % 4;
      if (d >= (int)pads.size() || pads[d].empty) { w.pad[i] = 0; continue; }
      const uint8_t c = colorOf(pads[d].rgb);
      const bool held = fHeld.count(36 + i);
      w.pad[i] = held ? kWhite : pads[d].mute ? 1 : d == fDrumSel ? shade(c, -1) : c;
      w.padRaw[i] = held;
    }
    // the step lane: on steps in the selected pad's colour, the playing step white, beats marked dim
    const uint8_t sc = fDrumSel < (int)pads.size() && !pads[fDrumSel].empty ? colorOf(pads[fDrumSel].rgb) : kPadGreen;
    int ps = -1;
    stepPages();
    auto st = fM.steps(sel, 36 + fDrumSel, kSteps, 0.25, &ps, fStepPage * kSteps);
    for (int k = 0; k < kSteps; k++) {
      const int i = (7 - k / 8) * 8 + k % 8;
      const bool on = k < (int)st.size() && st[k];
      w.pad[i] = k == ps && fM.playing() ? kWhite : on ? sc : k % 4 == 0 ? 2 : 1;
      w.padRaw[i] = true;
    }
    return;
  }
  if (md == Mode::Chord) { wantChordPads(w); return; }
  // Note mode: root pads in the track colour, notes of the key white, held pads green (with the arpeggiator: lightHeld)
  const uint8_t tc = sel >= 0 && sel < (int)ts.size() ? colorOf(ts[sel].rgb) : kWhite;
  std::vector<int> sc = fM.scale();
  const int root = fM.keyRoot();
  std::set<int> heldPitch;
  if (!fArp.on) for (auto& [n, h] : fPlayed) heldPitch.insert(h.notes[0]);
  for (int y = 0; y < 8; y++)
    for (int x = 0; x < 8; x++) {
      const int i = y * 8 + x, m = padPitch(x, y);
      if (m < 0) continue;
      const int s = ((m - root) % 12 + 12) % 12;
      const bool inKey = fO.inKey || std::find(sc.begin(), sc.end(), s) != sc.end();
      if (!fArp.on && (fHeld.count(36 + i) || heldPitch.count(m))) {
        w.pad[i] = tc == kPadGreen ? kWhite : kPadGreen;
        w.padRaw[i] = true;  // played pads keep full brightness
      } else {
        w.pad[i] = s == 0 ? tc : inKey ? kWhite : 0;
      }
    }
  lightHeld(w);
}

void Push1::wantButtons(Want& w) {
  const double now = fHub.now();
  auto& b = w.btn;
  const Page pg = page();
  const bool playing = fM.playing();
  const int sel = fM.selectedTrack();
  auto ts = fM.tracks();
  // steady single-colour buttons
  for (int cc : {Tap, Undo, New, Dup, Delete, Double, AddFx, AddTrack, Left, Right, Up, Down, Track, Clip, Automation,
                 FixedLen, User, Master, Stop})
    b[cc] = kDim;
  b[Shift] = fShift ? kLit : kDim;
  b[Select] = fBrKind >= 0 ? kLit : kDim;
  b[Play] = playing ? kLit : kDim;
  b[Rec] = fM.recording() ? kLit : kDim;
  // metronome: dim off; on = a glow on every beat (stepped here: no MIDI clock)
  if (fM.metronome()) {
    const double beat = playing ? fM.beat() : now * fM.bpm() / 60.0, f = beat - std::floor(beat);
    b[Metro] = f < .15 ? kFull : f < .35 ? kLit : kDim;
    w.own[Metro] = true;
  } else {
    b[Metro] = kDim;
  }
  // here only "usable" (dim) and "on" (lit): how that looks is wantLights' and the Push editor's
  auto lit = [](bool on) { return on ? kLit : kDim; };
  b[Note] = lit(fMode == Mode::Note || setsOpen());
  b[Session] = lit(fLive.can ? fLive.on : fMode == Mode::Session);
  b[p1::Device] = lit(fPage == Page::Device && fMode != Mode::Mixer);
  b[Track] = lit(fPage == Page::Device && fTrackKnobs && fMode != Mode::Mixer);
  b[p1::Clip] = lit(fPage == Page::Clip);
  b[p1::Master] = lit(fPage == Page::Master);
  b[Automation] = lit(fM.autoRecording());
  {
    bool on;
    fM.fixedBars(&on);
    b[FixedLen] = lit(on);
  }
  b[Browse] = lit(fBrKind == 2);
  b[AddFx] = lit(fBrKind == 1);
  b[AddTrack] = lit(fBrKind == 3);
  b[Volume] = lit(fPage == Page::Volume);
  b[Pan] = lit(fPage == Page::Pan);
  b[Mute] = lit(fRow == 1);
  b[Solo] = lit(fRow == 2);
  b[Accent] = lit(fAccent);
  b[Scales] = lit(fScalesOn);
  b[Repeat] = lit(fArp.on);
  b[Quantize] = lit(fHoldOpen && fHoldBtn == Quantize);
  b[OctUp] = b[OctDn] = setsOpen() || (fMode == Mode::Note && !drumTrack()) ? kDim : kOff;
  if (!setsOpen() && mode() == Mode::Drum) {  // the pages of the step lane
    const int n = stepPages();
    b[OctUp] = fStepPage + 1 < n ? kDim : kOff;
    b[OctDn] = fStepPage > 0 ? kDim : kOff;
  }
  {
    std::vector<std::string> nm;
    const bool dev = fPage == Page::Device && sel >= 0;
    int nb = 1;
    if (dev) {
      auto devs = fM.devices(sel);
      if (!devs.empty()) {
        int di = fDevice < 0 ? 0 : std::min(fDevice, (int)devs.size() - 1);
        nb = std::max(1, (int)(devs[di].params.size() + 7) / 8);
      }
    }
    if (fPage == Page::Master) nb = std::max(1, (int)(fM.masterParams().size() + 7) / 8);
    b[PgL] = b[PgR] = nb > 1 || fBrKind >= 0 ? kDim : kOff;
  }
  // upper row: arm, mute or solo of the bank's tracks; lower row: the tracks in their colours, the selected one glows
  for (int x = 0; x < 8; x++) {
    const int t = fTrackBank + x;
    b[Row1 + x] = b[Row2 + x] = kOff;
    if (t >= (int)ts.size()) continue;
    b[Row1 + x] = fRow == 1 ? (ts[t].mute ? kYellow : kAmberDim) : fRow == 2 ? (ts[t].solo ? kGreen : kAmberDim) : ts[t].arm ? kRed : kOff;
    b[Row2 + x] = colorOf(ts[t].rgb);
  }
  // the rate column: arp rates, master meter in Mixer mode, scenes in Session
  for (int cc = RateLo; cc <= RateHi; cc++) b[cc] = kOff;
  if (fMode == Mode::Mixer) {
    static const uint8_t col[8] = {kGreen, kGreen, kGreen, kGreen, kYellow, kYellow, kAmber, kRed};
    static const float th[8] = {-48, -36, -24, -15, -9, -4.5f, -1.5f, -0.5f};
    for (int i = 0; i < 8; i++) b[RateLo + i] = fMasterMeter >= th[i] ? col[i] : kOff;
    b[Stop] = fMasterClip >= 0 && now - fMasterClip < 1.5 ? kFull : kOff;
    b[Master] = fMasterMeter >= -0.5f ? kFull : kOff;
    w.own[Stop] = w.own[Master] = true;
    for (int i = 0; i < 8; i++) w.own[RateLo + i] = true;
  } else if (fMode == Mode::Session) {
    if (liveShown()) wantLiveButtons(w);
    else for (int i = 0; i < 8; i++) b[RateHi - i] = fScene + i < fM.scenes() ? kAmberDim : kOff;
  } else if (fArp.on) {
    for (int r = 0; r < 8; r++) b[RateHi - r] = r == fArp.set.rate ? kGreen : kAmberDim;
  }
  (void)pg;
  (void)sel;
  wantLights(w);
}

// is what a button does switched on now?
bool Push1::actionOn(const PushControl& c, const std::string& action, const Want& w) const {
  if (action.rfind("cmd:", 0) == 0) return fM.commandOn(action.substr(4));
  const PushAction* a = pushAction(action);
  if (!a) return false;
  if (a->cc >= 0) return !a->shift && w.btn[a->cc] != kOff && (w.btn[a->cc] != kDim || w.own[a->cc]);
  if (a->cmd) return fM.commandOn(a->cmd);
  const auto ts = fM.tracks();
  const int t = fTrackBank + c.column;
  if (c.column >= 0 && t < (int)ts.size()) {
    if (action == "tsel") return t == fM.selectedTrack();
    if (action == "tarm") return fRow == 1 ? ts[t].mute : fRow == 2 ? ts[t].solo : ts[t].arm;
    if (action == "tmute") return ts[t].mute;
    if (action == "tsolo") return ts[t].solo;
  }
  if (action == "seclaunch") return liveShown() && fM.liveRow(fTrackBank + RateHi - c.num).held;
  if (action == "rate") return fArp.on && fArp.set.rate == RateHi - c.num;
  return false;
}

// how the buttons look: Ilja's rule (usable = full brightness, on = a quick wave, dark = nothing there), or the user's own
// lights from the Push editor. Meters, the metronome's beat and what cannot be used now stay as they are.
void Push1::wantLights(Want& w) {
  auto& b = w.btn;
  const auto state = b;
  const auto ts = fM.tracks();
  const auto L = layers();
  Want st;
  st.btn = state;
  st.own = w.own;
  for (const PushControl& c : pushControls()) {
    if (c.kind != PushControl::Button) continue;
    const int cc = c.num;
    if (w.own[cc]) continue;
    const bool list = setsOpen() && (cc == OctUp || cc == OctDn);
    bool mine = false;
    const PushEntry e = fHub.pushMap().get(c.id, L, &mine);
    if (e.action == "none" || e.action.empty()) { b[cc] = kOff; continue; }
    if (e.action == "tarm" && partButtons() && cc >= Row1 && cc < Row1 + 8) continue;  // parts, as set above
    const int t = fTrackBank + c.column;
    if (c.column >= 0 && t >= (int)ts.size()) { b[cc] = kOff; continue; }
    const PushAction* a = pushAction(e.action);
    const bool on = list ? false : actionOn(c, e.action, st);
    if (a && a->cc >= 0 && state[a->cc] == kOff) { b[cc] = kOff; continue; }  // nothing to do with it now
    if (!mine || !e.lights) {
      if (c.id.rfind("up", 0) == 0 && e.action == "tarm") continue;                // red, yellow or green, as set above
      if (cc >= RateLo && cc <= RateHi && (e.action == "rate" || e.action == "seclaunch")) continue;
    }
    const PushLight l = mine && e.lights ? (on ? e.on : e.off) : PushMap::builtInLight(c, on);
    PushGlow g = pushGlow(c.led, l, c.column >= 0 ? colorOf(ts[t].rgb) : kWhite);
    b[cc] = g.at(fHub.now() + kGlowLead);
    if (g.levels.size() > 1) w.glow[cc] = std::move(g);
  }
  if (fBrKind >= 0 && fBrKind != 2) {  // an add list: only what works the list stays lit
    const int opener = fBrKind == 1 ? AddFx : fBrKind == 3 ? AddTrack : p1::Device;
    for (int cc = 0; cc < 128; cc++) {
      if (b[cc] == 255 || cc == opener || cc == Select || cc == Left || cc == Right || cc == Up || cc == Down || cc == PgL || cc == PgR) continue;
      b[cc] = kOff;
      w.glow.erase(cc);
    }
  }
}

// the lights that move by themselves, stepped without working out the rest of the Push
void Push1::stepGlows(double now) {
  bool changed = false;
  for (auto& [cc, g] : fGlow) {
    const uint8_t v = g.at(now + kGlowLead);
    if (v == fSentBtn[cc]) continue;
    send({0xB0, (uint8_t)cc, v});
    fSentBtn[cc] = v;
    changed = true;
  }
  fGlowAt = -1;
  for (auto& [cc, g] : fGlow) {
    const double t = g.next(now + kGlowLead);
    if (t > 0 && (fGlowAt < 0 || t < fGlowAt)) fGlowAt = t;
  }
  if (changed) fHub.paintPush();
}

void Push1::wantScreen(Want& w) {
  auto& L = w.line;
  auto ts = fM.tracks();
  const int sel = fM.selectedTrack();
  const std::string tname = sel >= 0 && sel < (int)ts.size() ? ts[sel].name : "No track";
  const std::string key = std::string(kNN[(fM.keyRoot() % 12 + 12) % 12]) + " " + fM.scaleName();
  const Page pg = page();
  const auto upper = [](std::string s) { for (auto& c : s) c = (char)std::toupper((unsigned char)c); return s; };
  // the 9th knob's setting: bottom right, with a line up the edge of the display to an arrow under the knob
  auto ninth = [&](const std::string& t) {
    for (int i = 0; i < 3; i++) {
      L[i].resize(68, ' ');
      L[i][67] = i ? '|' : '^';
    }
    std::string s = t + " ";
    s.resize(15, '-');
    L[3] = L[3].substr(0, 51) + s + "-+";
  };
  auto nameCell = [&](int i, const std::string& n) { return fTouched == i ? upper(shortName(n, 8)) : shortName(n, 8); };

  if (pg == Page::Sets) { wantSetScreen(w); return; }
  if (pg == Page::Browser) {
    static const char* what[4] = {"Device", "Effect", "Device", "Instrument"};
    std::vector<std::string> title, r1, r2, r3;
    const std::vector<int> path(fBrSel.begin(), fBrSel.end());
    for (int lv = 0; lv < 3; lv++) {
      CList l = fM.browse(fBrKind, lv, path);
      const int s = std::clamp(fBrSel[lv], 0, std::max(0, (int)l.items.size() - 1));
      std::string t = l.title.empty() ? (lv == 0 ? "Groups" : lv == 1 ? what[fBrKind] : "Presets") : l.title;
      if (lv == fBrLevel) t += std::string(" ") + char(31);
      title.push_back(t);
      auto row = [&](int k) { const int j = s + k; return j < (int)l.items.size() ? (k == 0 ? std::string(1, kSelGlyph) : " ") + shortName(l.items[j], 15) : std::string(); };
      r1.push_back(row(0));
      r2.push_back(row(1));
      r3.push_back(row(2));
    }
    const bool newTrack = fBrKind == 3 || fM.browse(fBrKind, 1, path).newTrack;
    title.push_back(fBrKind != 2 ? "Select: add" : fM.browse(2, 2, path).items.empty() ? "No presets" : "Select: use");
    r1.push_back(newTrack ? "As a new track" : "On " + shortName(tname, 13));
    r2.push_back("");
    r3.push_back("Same button: back");
    L = {cells4(title), cells4(r1), cells4(r2), cells4(r3)};
    w.wide = true;
    return;
  }
  if (pg == Page::Scales || (pg == Page::Hold && fHoldBtn == Scales)) {
    std::string sn = fM.scaleName();
    if (sn.rfind("harmonic ", 0) == 0) sn = "harm " + sn.substr(9);
    L[0] = cells8({"Root", "Scale", "Layout", "Rows", "Velocity", "Pressure", "Strip", "Octave"});
    L[1] = cells8({kNN[(fM.keyRoot() % 12 + 12) % 12], shortName(sn, 8), fO.inKey ? "In key" : "Chromatc", kRows[fO.rows],
                   kVel[fO.vel], kPress[fO.pressure], kStripName[fO.strip], std::to_string(shownOct())});
    const bool inv = fO.chord && fShift && fTouched == 8;
    L[2] = !fO.chord ? "" : std::string(51, ' ') + (inv ? "INVERSION: " : "Inversion: ") + inversionName(fO.inversion);
    L[3] = cells4({"Turn to change", fO.chord ? "Shift: inversion" : "", fHoldOpen ? "Let go: back" : "Scales: back", ""});
    ninth((fTouched == 8 && !inv ? "CHORDS: " : "Chords: ") + std::string(chordTypeName(fO.chord)));
    return;
  }
  if (pg == Page::Repeat || (pg == Page::Hold && fHoldBtn == Repeat)) {
    const auto& a = fArp.set;
    char g[16], s[16];
    std::snprintf(g, sizeof g, "%d%%", (int)std::lround(a.gate * 100));
    std::snprintf(s, sizeof s, "%d%%", (int)std::lround(a.swing * 100));
    L[0] = cells8({"Style", "Rate", "Octaves", "Gate", "Swing", "Hold", "Velocity", "Strum"});
    L[1] = cells8({Arp::styleName(a.style), Arp::rateName(a.rate), std::to_string(a.octaves), g, s, a.hold ? "On" : "Off",
                   a.vel ? std::to_string(a.vel) : "Played", a.mode ? std::to_string(a.strum) + " ms" : "Off"});
    L[2] = cells8({"", "", "", bar(a.gate, false), bar(a.swing * 2, false), "", a.vel ? bar(a.vel / 127.0, false) : "", bar(a.mode ? a.strum / 250.0 : 0, false)});
    L[3] = cells4({fArp.on ? "Repeat on" : "Repeat off", "Rate: right side", fHoldOpen ? "Let go: back" : "Repeat: back", ""});
    ninth((fTouched == 8 ? "MODE: " : "Mode: ") + std::string(Arp::modeName(a.mode)));
    return;
  }
  if (pg == Page::Hold && fHoldBtn == Quantize) {
    const char* grid = fQuantGrid == 1 ? "1/4" : fQuantGrid == 2 ? "1/8" : fQuantGrid == 4 ? "1/16" : "1/32";
    L[0] = cells8({"Grid", "Amount"});
    L[1] = cells8({grid, std::to_string(fQuantAmt) + "%"});
    L[2] = cells8({"", bar(fQuantAmt / 100.0, false)});
    L[3] = cells4({"Quantize", "", "", "Let go: back"});
    return;
  }
  if (pg == Page::Hold && fHoldBtn == FixedLen) {
    bool on;
    const int n = fM.fixedBars(&on);
    L[0] = cells8({"Length", "Fixed"});
    L[1] = cells8({std::to_string(n) + (n == 1 ? " bar" : " bars"), on ? "On" : "Off"});
    L[2] = cells8({bar(std::log2((double)n) / 5, false)});
    L[3] = cells4({"Fixed length", "Record ends", "by itself", "Let go: back"});
    return;
  }
  if (fHub.maps().learnOn()) {
    const std::string pick = fHub.maps().picked();
    L[0] = cells4({"MIDI learn", "", "", "User: done"});
    L[1] = pick.empty() ? cells4({"Click a knob on", "the screen, then", "move a knob or", "press a button"})
                        : cells4({shortName(fHub.maps().label(pick), 16), "Now move a knob", "or press a", "button"});
    L[2] = "";
    L[3] = cells4({std::to_string(fHub.maps().all().size()) + " linked", "", "", ""});
    return;
  }
  if (pg == Page::Clip) {
    const CClip c = sel < 0 ? CClip() : fM.clip(sel);
    if (c.id.empty()) {
      L[0] = cells4({"Clip", tname, "", ""});
      L[1] = cells4({"No clip on this", "track yet", "", ""});
      L[3] = cells4({"", "", "", "Shift+Clip: back"});
      return;
    }
    L[0] = cells8({c.slot ? "" : nameCell(0, "Start"), nameCell(1, "Length"), c.slot ? "" : nameCell(2, "Repeats")});
    L[1] = cells8({c.slot ? "" : shortName(c.startText, 8), shortName(c.lenText, 8), c.slot ? "" : std::to_string(c.repeats)});
    L[2] = cells4({"", "", "", fShift ? "Steps of 1/16" : "Shift: finer"});
    L[3] = cells4({shortName(tname, 16), shortName(c.name.empty() ? "Clip" : c.name, 16), c.slot ? "Launched loop" : "", "Shift+Clip: back"});
    return;
  }
  if (pg == Page::Master) {
    std::vector<std::string> n, v, br;
    const auto ids = knobParams();
    for (int i = 0; i < (int)ids.size(); i++) {
      const CParam p = fM.param(ids[i]);
      n.push_back(nameCell(i, p.name));
      v.push_back(shortName(p.text, 8));
      br.push_back(bar(p.norm, p.bipolar));
    }
    L[0] = cells8(n);
    L[1] = cells8(v);
    L[2] = cells8(br);
    const int nb = std::max(1, (int)(fM.masterParams().size() + 7) / 8);
    L[3] = cells4({"Master", "", "Bank " + std::to_string(fMasterBank + 1) + "/" + std::to_string(nb), "Sh+Master: back"});
    return;
  }
  if (liveShown()) { wantLiveScreen(w); return; }
  if (fMode == Mode::Session) {
    std::vector<std::string> n;
    for (int t : bankTracks()) n.push_back(t == sel ? std::string(1, kSelGlyph) + shortName(ts[t].name, 7) : shortName(ts[t].name, 8));
    L[0] = cells8(n);
    L[1] = "";
    L[2] = "";
    L[3] = cells4({"Session", "Scenes " + std::to_string(fScene + 1) + "-" + std::to_string(fScene + 8), "Pads launch clips", "Note: back"});
    return;
  }
  if (fPage == Page::Volume || fPage == Page::Pan || fMode == Mode::Mixer) {
    std::vector<std::string> n, v, br;
    int i = 0;
    for (int t : bankTracks()) {
      const CParam p = fM.param(fPage != Page::Pan ? "hd:" + ts[t].id : fRet.empty() ? "hp:" + ts[t].id : "t:" + ts[t].id + ":sd-" + fRet);
      std::string nm = fTouched == i ? upper(shortName(ts[t].name, 8)) : shortName(ts[t].name, 8);
      if (t == sel && fTouched != i) nm = std::string(1, kSelGlyph) + shortName(ts[t].name, 7);
      n.push_back(nm);
      v.push_back(shortName(p.text, 8));
      br.push_back(p.valid() ? bar(p.norm, p.bipolar) : "");
      i++;
    }
    L[0] = cells8(n);
    L[1] = cells8(v);
    L[2] = cells8(br);
    static const char* upperRow[3] = {"Upper: Arm", "Upper: Mute", "Upper: Solo"};
    std::string send;
    for (auto& [id, name] : fM.returns()) if (id == fRet) send = "Send " + shortName(name, 11);
    const int a = fTrackBank + 1, b = std::min((int)ts.size(), fTrackBank + 8);
    L[3] = cells4({fPage == Page::Pan ? (fRet.empty() ? "Pan" : send) : fMode == Mode::Mixer ? "Mixer" : "Volume",
                   "Tracks " + std::to_string(a) + "-" + std::to_string(b), upperRow[fRow], "Device: back"});
    return;
  }
  // device page
  std::vector<std::string> info;
  auto ids = knobParams(&info);
  if (mode() == Mode::Chord) {
    auto& cm = fM.chordMatch()->cm;
    const auto& set = cm.current();
    const midiwin::Chord* h = cm.harm();
    L[0] = cells4({"Chord Match", shortName(set.name, 16), "Rows " + std::to_string(cm.rows()), "Shift+Note: back"});
    L[1] = cells4({"Key " + midiwin::keyText(set.cfg), h ? "Chord " + midiwin::chordName(*h, set.cfg) : "Play a chord", "", ""});
    L[2] = cells4({"Top: chords", "Below: notes", "that fit", cm.hintsOn ? "Hints breathe" : "Hints off"});
    L[3] = "";
    return;
  }
  if (mode() == Mode::Drum && ids.empty()) {
    auto pads = fM.drumPads(sel);
    const std::string pn = fDrumSel < (int)pads.size() ? pads[fDrumSel].name : "Pad " + std::to_string(fDrumSel + 1);
    L[0] = cells4({"Fortuan", tname, "", "Drum mode"});
    L[1] = cells4({"Pad " + shortName(pn, 12), "Steps 1/16", "Top 4 rows:", "32 steps"});
    L[2] = cells4({"Tap a step to", "add or remove", "Bottom left:", "play the pads"});
    L[3] = "";
    return;
  }
  if (ids.empty()) {
    L[0] = cells4({"Fortuan", tname, "", mode() == Mode::Drum ? "Drum mode" : "Note mode"});
    L[1] = cells4({"Key " + key, std::string(fO.inKey ? "In key" : "Chromatic") + ", " + kRows[fO.rows],
                   "Octave " + std::to_string(shownOct()), std::string("Vel ") + kVel[fO.vel]});
    L[2] = playTracks().empty() ? cells4({"Select or arm an", "instrument track", "to play the pads", ""}) : "";
    L[3] = cells4({"Scales: key and", "layout", "Octave up/down", ""});
    return;
  }
  std::vector<std::string> n, v, br;
  for (int i = 0; i < (int)ids.size(); i++) {
    const CParam p = fM.param(ids[i]);
    n.push_back(nameCell(i, p.name));
    v.push_back(shortName(p.text, 8));
    br.push_back(bar(p.norm, p.bipolar));
  }
  L[0] = cells8(n);
  L[1] = cells8(v);
  L[2] = cells8(br);
  const std::string dev = info.size() > 0 ? info[0] : "", pos = info.size() > 1 ? info[1] : "", bank = info.size() > 2 ? info[2] : "";
  L[3] = cells4({shortName(tname, 16), shortName(dev, 11) + " " + pos, "Bank " + bank,
                 mode() == Mode::Drum && stepPages() > 1 ? "Steps " + std::to_string(fStepPage * kSteps + 1) + "-" + std::to_string((fStepPage + 1) * kSteps) : key});
}

}  // namespace fn::ctl
