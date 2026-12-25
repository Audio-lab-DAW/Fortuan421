// Fortuan Native: Launchpad and APC (see grid.h). Bytes: Novation's Launchpad Mini [MK3] programmer's reference and Akai's APC40 Mk2
// communications protocol; the APC mini's numbers as the open-source scripts use them. To be confirmed on real devices.
#include "ctl/grid.h"

#include <algorithm>
#include <cmath>
#include <regex>

#include "ctl/push1.h"  // the same 128-colour palette

namespace fn::ctl {

struct GridModel {
  const char *id, *name, *match;
  bool launchpad;
  int sysex;                                             // Launchpad: its id in SysEx
  int rows;
  int up, down, left, right, session, keys, drums;       // Launchpad: top row (CC), 0 = not there
  int shift, scene, track, fader;                        // APC: notes, faders' first CC; Launchpad Pro: shift (CC)
  int solid, pulse;                                      // APC: the channels of a steady and a pulsing pad
  bool rgb;
};

namespace {
constexpr GridModel kModels[] = {
    {"lpm3", "Launchpad Mini MK3", "lpminimk3|launchpad\\s*mini\\s*mk\\s*3", true, 0x0D, 8, 91, 92, 93, 94, 95, 97, 96, 0, 0, 0, 0, 0, 0, true},
    {"lpx", "Launchpad X", "\\blpx\\b|launchpad\\s*x\\b", true, 0x0C, 8, 91, 92, 93, 94, 95, 96, 0, 0, 0, 0, 0, 0, 0, true},
    {"lpp3", "Launchpad Pro MK3", "lpprom?k3|launchpad\\s*pro\\s*mk\\s*3", true, 0x0E, 8, 0, 0, 91, 92, 93, 94, 0, 90, 0, 0, 0, 0, 0, true},
    {"apc40", "APC40 MK2", "apc\\s*40\\s*mk\\s*(ii|2)", false, 0, 5, 94, 95, 97, 96, 0, 0, 0, 98, 82, 0, 0, 0, 9, true},
    {"apcm2", "APC mini mk2", "apc\\s*mini\\s*mk\\s*(ii|2)", false, 0, 8, 0, 0, 0, 0, 0, 0, 0, 122, 112, 100, 48, 6, 9, true},
    {"apcm", "APC mini", "apc\\s*mini(?!\\s*mk\\s*(ii|2))", false, 0, 8, 0, 0, 0, 0, 0, 0, 0, 98, 82, 64, 48, 0, 0, false},
};
constexpr int kApcPlay = 91, kApcStop = 92, kApcRec = 93, kApcClick = 90, kApcStopAll = 81;
constexpr int kGreen = p1::kPadGreen, kWhite = p1::kWhite;
const GridModel* modelOf(const std::string& id) {
  for (auto& m : kModels)
    if (id == m.id) return &m;
  return &kModels[0];
}
}  // namespace

std::string Grid::byName(const std::string& n) {
  static const std::regex other("\\bDAW\\b|\\bDIN\\b|notes|apc\\s*key", std::regex::icase);  // the other ports of the same box
  if (std::regex_search(n, other)) return {};
  for (auto& m : kModels)
    if (std::regex_search(n, std::regex(m.match, std::regex::icase))) return m.id;
  return {};
}
std::vector<std::pair<std::string, std::string>> Grid::kinds() {
  std::vector<std::pair<std::string, std::string>> r;
  for (auto& m : kModels) r.push_back({m.id, m.name});
  return r;
}

Grid::Grid(Hub& hub, const std::string& kind, Send send) : fHub(hub), fM(hub.model()), fSend(std::move(send)), fG(modelOf(kind)) {}

void Grid::attach() {
  fOn = true;
  if (fG->launchpad) {  // programmer mode: every pad and button is ours
    const uint8_t b[] = {0xF0, 0, 0x20, 0x29, 2, (uint8_t)fG->sysex, 0x0E, 1, 0xF7};
    fSend(b, sizeof b);
  } else if (std::string(fG->id) == "apc40") {  // Ableton mode: the host lights everything
    const uint8_t b[] = {0xF0, 0x47, 0x7F, 0x29, 0x60, 0, 4, 0x41, 0, 0, 0, 0xF7};
    fSend(b, sizeof b);
  }
  paint();
}

void Grid::detach() {
  if (!fOn) return;
  releaseAll();
  fOn = false;
  for (auto& [k, b] : fOut) {
    const uint8_t off[3] = {(uint8_t)(fG->launchpad ? b[0] & 0xF0 : b[0]), b[1], 0};
    fSend(off, 3);
  }
  fOut.clear();
  if (fG->launchpad) {
    const uint8_t b[] = {0xF0, 0, 0x20, 0x29, 2, (uint8_t)fG->sysex, 0x0E, 0, 0xF7};
    fSend(b, sizeof b);
  }
}

void Grid::releaseAll() {
  for (auto& [n, h] : fHeld) fM.note(h.first, false, h.second, 0);
  fHeld.clear();
}

// ---------------------------------------------------------------- lights
int Grid::track(int x) const {
  const int n = (int)fM.tracks().size(), a = std::clamp(fHub.desk.grid, 0, std::max(0, n - 8));
  return a + x < n ? a + x : -1;
}
int Grid::noteOf(int x, int r) const { return fG->launchpad ? 11 + (7 - r) * 10 + x : (fG->rows - 1 - r) * 8 + x; }
bool Grid::cellOf(int n, int* x, int* r) const {
  if (fG->launchpad) {
    const int y = n / 10 - 1;
    *x = n % 10 - 1;
    *r = 7 - y;
    return *x >= 0 && *x < 8 && y >= 0 && y < 8;
  }
  *x = n % 8;
  *r = fG->rows - 1 - n / 8;
  return n < fG->rows * 8;
}

void Grid::light(int key, std::vector<uint8_t> b) {
  auto it = fOut.find(key);
  if (it != fOut.end() && it->second == b) return;
  fSend(b.data(), b.size());
  fOut[key] = std::move(b);
  fChanged = true;
}
void Grid::pad(int n, int c, bool pulse, bool cc) {
  pulse = pulse && c;
  const int key = (cc ? 0x100 : 0) | n;
  if (fG->launchpad) { light(key, {(uint8_t)((cc ? 0xB0 : 0x90) | (pulse ? 2 : 0)), (uint8_t)n, (uint8_t)c}); return; }
  if (fG->rgb) { light(key, {(uint8_t)(0x90 | (pulse ? fG->pulse : fG->solid)), (uint8_t)n, (uint8_t)c}); return; }
  // the first APC mini knows green, red and yellow (1, 3, 5; one more blinks)
  const int v = !c ? 0 : c == kGreen ? 1 : c == p1::kPadRed ? 3 : 5;
  light(key, {0x90, (uint8_t)n, (uint8_t)(v && pulse ? v + 1 : v)});
}
void Grid::button(int n, int v, int ch) { light(0x200 | ch << 12 | n, {(uint8_t)(0x90 | ch), (uint8_t)n, (uint8_t)v}); }

bool Grid::launchpad() const { return fG->launchpad; }
const char* Grid::name() const { return fG->name; }
int Grid::rows() const { return fG->rows; }
uint8_t Grid::lightAt(int x, int r) const {
  const auto it = fOut.find(x == 8 ? 0x100 | (89 - r * 10) : noteOf(x, r));
  return it == fOut.end() ? 0 : it->second[2];
}
std::set<int> Grid::heldNotes() const {
  std::set<int> s;
  for (auto& [n, h] : fHeld) s.insert(h.second);
  return s;
}
void Grid::click(int x, int r, bool down) {
  const uint8_t b[3] = {(uint8_t)(x == 8 ? 0xB0 : 0x90), (uint8_t)(x == 8 ? 89 - r * 10 : noteOf(x, r)), (uint8_t)(down ? 100 : 0)};
  message(b, 3);
  fHub.rewake();
}

void Grid::soon() {
  if (!fOn) return;
  const double t = std::max(fHub.now(), fPainted + 0.033);
  if (fPaintAt < 0 || t < fPaintAt) fPaintAt = t;  // sooner than the slow look while playing
}
void Grid::tick(double t) {
  if (fPaintAt >= 0 && fPaintAt <= t + .002) paint();
}
void Grid::paint() {
  fPainted = fHub.now();
  // a queued clip starts without a change in the song: look 4 times a second while it plays
  fPaintAt = fM.playing() ? fPainted + 0.25 : -1;
  if (fMode == Mode::Session) paintSession(); else paintNotes();
  paintSide();
  if (fChanged) { fChanged = false; fHub.paintPush(); }
}

void Grid::paintSession() {
  const auto ts = fM.tracks();
  const int scenes = fM.scenes();
  for (int r = 0; r < fG->rows; ++r) {
    const int sc = fScene + r;
    bool playing = false, queued = false;
    for (int x = 0; x < 8; ++x) {
      const int t = track(x);
      int c = 0;
      bool pulse = false;
      if (t >= 0 && sc < scenes) {
        const Slot s = fM.slot(t, sc);
        const uint32_t rgb = fM.slotColor(t, sc);
        c = s == Slot::Empty ? 0 : s == Slot::Playing ? kGreen : s == Slot::Queued ? kWhite : s == Slot::Recording ? (int)p1::kPadRed : (int)p1::colorOf(rgb ? rgb : ts[t].rgb);
        pulse = s == Slot::Queued;
        playing |= s == Slot::Playing;
        queued |= s == Slot::Queued;
      }
      pad(noteOf(x, r), c, pulse);
    }
    if (fG->launchpad) pad(89 - r * 10, sc >= scenes ? 0 : queued ? kWhite : playing ? kGreen : 1, queued, true);
    else button(fG->scene + r, sc >= scenes ? 0 : queued ? 2 : playing ? 1 : 0);
  }
}

int Grid::pitch(int x, int y) const {  // in key, rows a fourth apart: the Push's own layout
  if (fMode == Mode::Drums) return x < 4 && y < 4 ? 36 + y * 4 + x : -1;
  auto sc = fM.scale();
  if (sc.empty()) sc = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
  const int dg = y * 3 + x, m = 36 + fM.keyRoot() + dg / (int)sc.size() * 12 + sc[dg % sc.size()];
  return m < 128 ? m : -1;
}

void Grid::paintNotes() {
  const auto ts = fM.tracks();
  const int sel = fM.selectedTrack();
  const int tc = sel >= 0 && sel < (int)ts.size() ? p1::colorOf(ts[sel].rgb) : 1;
  std::vector<int> held;
  for (auto& [n, h] : fHeld) held.push_back(h.second);
  for (int r = 0; r < 8; ++r) {
    for (int x = 0; x < 8; ++x) {
      const int m = pitch(x, 7 - r);
      const bool on = std::find(held.begin(), held.end(), m) != held.end();
      const int rest = fMode == Mode::Drums ? tc : (m - fM.keyRoot()) % 12 == 0 ? tc : 1;
      pad(noteOf(x, r), m < 0 ? 0 : on ? (tc == kGreen ? kWhite : kGreen) : rest, false);
    }
    pad(89 - r * 10, 0, false, true);
  }
}

void Grid::paintSide() {
  const auto ts = fM.tracks();
  const int sel = fM.selectedTrack(), n = (int)ts.size();
  if (fG->launchpad) {
    const bool s = fMode == Mode::Session;
    auto arrow = [&](int cc, bool can) { if (cc) pad(cc, !s ? 0 : can ? kWhite : 1, false, true); };
    arrow(fG->up, fScene > 0);
    arrow(fG->down, fScene + fG->rows < fM.scenes());
    arrow(fG->left, fHub.desk.grid > 0);
    arrow(fG->right, fHub.desk.grid < n - 8);
    if (fG->session) pad(fG->session, s ? kGreen : 1, false, true);
    if (fG->keys) pad(fG->keys, fMode == Mode::Keys ? kGreen : 1, false, true);
    if (fG->drums) pad(fG->drums, fMode == Mode::Drums ? kGreen : 1, false, true);
    return;
  }
  if (fG->track)
    for (int i = 0; i < 8; ++i) {
      const bool faders = (i == 4 && fFaders == 'v') || (i == 5 && fFaders == 'p') || (i == 7 && fFaders == 'd');
      button(fG->track + i, fShift ? i < 4 || faders : track(i) >= 0 && track(i) == sel);
    }
  if (std::string(fG->id) != "apc40") return;
  const auto dev = fHub.follow().device();
  for (int i = 0; i < 8; ++i) {
    const int t = track(i);
    button(0x30, t >= 0 && ts[t].arm, i);
    button(0x31, t >= 0 && ts[t].solo, i);
    button(0x32, t >= 0 && !ts[t].mute, i);
    button(0x33, t >= 0 && t == sel, i);
    auto ring = [&](int type, int value, const std::string& id, int style) {
      const CParam p = id.empty() ? CParam() : fM.param(id);
      light(0x400 | (type + i), {0xB0, (uint8_t)(type + i), (uint8_t)(p.valid() ? style : 0)});
      light(0x400 | (value + i), {0xB0, (uint8_t)(value + i), (uint8_t)(p.valid() ? std::lround(std::clamp(p.norm, 0.0, 1.0) * 127) : 0)});
    };
    ring(0x18, 0x10, i < (int)dev.ids.size() ? dev.ids[i] : "", 1);
    ring(0x38, 0x30, t >= 0 ? "hp:" + ts[t].id : "", 3);
  }
  button(kApcPlay, fM.playing());
  button(kApcRec, fM.recording());
  button(kApcClick, fM.metronome());
}

// ---------------------------------------------------------------- what the hand does
void Grid::launchPad(int x, int r) {
  const int t = track(x), sc = fScene + r;
  if (t < 0) return;
  if (t != fM.selectedTrack()) fM.selectTrack(t);
  if (sc >= fM.scenes()) return;
  if (fM.slot(t, sc) == Slot::Empty) fM.stopTrack(t);
  else fM.launch(t, sc);
}
void Grid::move(int dx, int dy, bool big) {
  if (dy) fScene = std::clamp(fScene + dy * (big ? fG->rows : 1), 0, std::max(0, fM.scenes() - fG->rows));
  if (dx) {
    const int n = (int)fM.tracks().size();
    fHub.desk.grid = std::clamp(fHub.desk.grid + dx * (big ? 8 : 1), 0, std::max(0, n - 8));
    if (fHub.say) fHub.say("Grid: tracks " + std::to_string(fHub.desk.grid + 1) + " to " + std::to_string(std::min(n, fHub.desk.grid + 8)) + ".");
    fHub.appChangedSoon();  // another grid shows the same tracks
  }
}
void Grid::setMode(Mode m) {
  if (fMode == m) m = Mode::Session;
  releaseAll();
  fMode = m;
  const auto ts = fM.tracks();
  const int s = fM.selectedTrack();
  if (m != Mode::Session && (s < 0 || s >= (int)ts.size() || !ts[s].inst) && fHub.say) fHub.say("Select an instrument track to play the pads.");
}
void Grid::play(int x, int r, int vel) {
  const int n = noteOf(x, r);
  auto h = fHeld.find(n);
  if (h != fHeld.end()) { fM.note(h->second.first, false, h->second.second, 0); fHeld.erase(h); }
  if (!vel) return;
  const int m = pitch(x, 7 - r), t = fM.selectedTrack();
  const auto ts = fM.tracks();
  if (m < 0 || t < 0 || t >= (int)ts.size() || !ts[t].inst) return;
  fHeld[n] = {t, m};
  fM.note(t, true, m, vel / 127.f);
}

std::string Grid::faderId(int i) {
  if (i == 8) return "ms";
  if (fFaders == 'd') {
    const auto d = fHub.follow().device();
    return i < (int)d.ids.size() ? d.ids[i] : "";
  }
  const int t = track(i);
  return t < 0 ? "" : (fFaders == 'p' ? "hp:" : "hd:") + fM.tracks()[t].id;
}
void Grid::fader(int slot, const std::string& id, double v) {  // no motors: New links' takeover decides when it catches the value
  if (id.empty()) return;
  auto& [was, c] = fCaught[slot];
  if (was != id) { was = id; c = Caught(); }
  double n;
  if (!takeOver(fHub.maps().newTake(), v, fM.param(id).norm, 0, 1, c, &n)) return;
  n = std::clamp(n, 0.0, 1.0);
  fM.setParam(id, n);
  c.set = n;
}
void Grid::trackButton(char what, int i) {
  const int t = track(i);
  if (t < 0) return;
  const CTrack c = fM.tracks()[t];
  if (what == 's') fM.selectTrack(t);
  else if (what == 'a') { if (!c.group) fM.pressArm(t, false); }
  else if (what == 'm') fM.setMute(t, !c.mute);
  else fM.pressSolo(t, false);
}

bool Grid::message(const uint8_t* b, size_t len) {
  if (len < 3 || b[0] >= 0xF0) return false;
  const int c = b[0] & 0xF0, ch = b[0] & 15, n = b[1], v = b[2];
  const bool note = c == 0x90 || c == 0x80, on = (c == 0x90 || c == 0xB0) && v > 0;
  soon();
  if (fG->shift && n == fG->shift && (fG->launchpad ? c == 0xB0 : note)) { fShift = on; return true; }
  int x, r;
  if (fG->launchpad) {
    if (note) {
      if (!cellOf(n, &x, &r)) return true;
      if (fMode != Mode::Session) play(x, r, on ? v : 0);
      else if (on) launchPad(x, r);
    } else if (c == 0xB0 && on) {
      if (n % 10 == 9 && n >= 19 && n <= 89) {
        const int sc = fScene + (89 - n) / 10;
        if (fMode == Mode::Session && sc < fM.scenes()) fM.launchScene(sc);
      } else if (n == fG->session) {
        if (fMode != Mode::Session) setMode(fMode);
      } else if (n == fG->keys) {
        setMode(Mode::Keys);
      } else if (n == fG->drums) {
        setMode(Mode::Drums);
      } else if (fMode == Mode::Session) {
        if (n == fG->up || n == fG->down) move(0, n == fG->up ? -1 : 1, fShift);
        else if (n == fG->left || n == fG->right) move(n == fG->left ? -1 : 1, 0, fShift);
      }
    }
    return true;
  }
  const bool forty = std::string(fG->id) == "apc40";
  if (c == 0xB0) {
    const double k = v / 127.0;
    if (fG->fader && n >= fG->fader && n <= fG->fader + 8) fader(n - fG->fader, faderId(n - fG->fader), k);
    if (!forty) return true;
    if (n == 7 && ch < 8) fader(ch, faderId(ch), k);
    else if (n == 14) fader(8, "ms", k);
    else if (n >= 0x10 && n < 0x18) {
      const auto d = fHub.follow().device();
      fader(16 + n - 0x10, n - 0x10 < (int)d.ids.size() ? d.ids[n - 0x10] : "", k);
    } else if (n >= 0x30 && n < 0x38) {
      const int t = track(n - 0x30);
      fader(32 + n - 0x30, t < 0 ? "" : "hp:" + fM.tracks()[t].id, k);
    } else if (n == 13 && v) {
      fM.setBpm(std::round((fM.bpm() + (v < 64 ? 1 : -1) * (fShift ? .1 : 1)) * 10) / 10);
    }
    return true;
  }
  if (!note || !on) return true;
  if (n < fG->rows * 8 && !(forty && ch)) {
    cellOf(n, &x, &r);
    launchPad(x, r);
  } else if (n >= fG->scene && n < fG->scene + fG->rows) {
    if (fScene + n - fG->scene < fM.scenes()) fM.launchScene(fScene + n - fG->scene);
  } else if (fG->track && n >= fG->track && n < fG->track + 8) {
    const int i = n - fG->track;
    if (!fShift) trackButton('s', i);
    else if (i < 4) move(i == 2 ? -1 : i == 3 ? 1 : 0, i == 0 ? -1 : i == 1 ? 1 : 0, false);
    else if (i == 4 || i == 5 || i == 7) {
      fFaders = i == 4 ? 'v' : i == 5 ? 'p' : 'd';
      fCaught.clear();
      if (fHub.say) fHub.say(i == 4 ? "Faders: volume." : i == 5 ? "Faders: pan." : "Faders: the selected device.");
    }
  } else if (forty) {
    if (n >= 0x30 && n <= 0x33) trackButton("aoms"[n - 0x30], ch);  // arm, solo, mute, select
    else if (n == kApcPlay) fHub.follow().command("play");
    else if (n == kApcStop || n == kApcStopAll) fHub.follow().command("stop");
    else if (n == kApcRec) fM.record();
    else if (n == kApcClick) fHub.follow().command("click");
    else if (n == fG->up || n == fG->down) move(0, n == fG->up ? -1 : 1, fShift);
    else if (n == fG->left || n == fG->right) move(n == fG->left ? -1 : 1, 0, fShift);
  }
  return true;
}

}  // namespace fn::ctl
