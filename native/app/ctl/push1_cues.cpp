// Fortuan Native: what moves on the Push 1's pads and buttons besides the notes (Ilja's picks of 25 Dec 2026; docs/native-ui/push.md):
// the picture of every function that goes on or off, running out from its button and back into it; a page's picture as it opens;
// numbers that roll; the ripple around a pressed button and the sweep over the usable ones; the arpeggiator's lights on the held
// pads and the waves of the browser's lists. All of it is an overlay on what is wanted (Push1::Want), stepped on the frame clock
// only while it runs.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <map>

#include "ctl/push1.h"

namespace fn::ctl {
using namespace p1;

namespace {
constexpr double kPictureSec = .3, kDoorSec = .7, kTextSec = .6, kRollSec = .62;  // Ilja's picks of 25 Dec 2026: quick
constexpr double kListRow = .022, kListKnock = .06;

uint64_t bit(int x, int y) { return uint64_t(1) << (y * 8 + x); }

// notes as one octave of a piano from C: white keys on two rows, black keys on the two above. rest = notes, root = the root's keys
void pianoMask(const std::vector<int>& pcs, int root, uint64_t* rest, uint64_t* rootKeys) {
  static constexpr int keys[12][2] = {{0, 2}, {1, 4}, {1, 2}, {3, 4}, {2, 2}, {3, 2}, {4, 4}, {4, 2}, {5, 4}, {5, 2}, {6, 4}, {6, 2}};
  *rest = *rootKeys = 0;
  for (int p : pcs) {
    p = (p % 12 + 12) % 12;
    (p == (root % 12 + 12) % 12 ? *rootKeys : *rest) |= bit(keys[p][0], keys[p][1]) | bit(keys[p][0], keys[p][1] + 1);
  }
}

// how far a pad's middle is from a button's, 0 = the nearest pad, 1 = the farthest
float reach(int cc, int x, int y) {
  static std::map<int, std::array<float, 64>> all;
  auto it = all.find(cc);
  if (it == all.end()) {
    std::array<float, 64> a{};
    const PushControl* b = pushButton(cc);
    const float bx = b ? b->x + b->w / 2 : 185, by = b ? b->y + b->h / 2 : 185;
    float lo = 1e9f, hi = 0;
    for (const PushControl& c : pushControls())
      if (c.kind == PushControl::Pad) {
        const float d = std::hypot(c.x + c.w / 2 - bx, c.y + c.h / 2 - by);
        a[(size_t)(c.num - 36)] = d;
        lo = std::min(lo, d);
        hi = std::max(hi, d);
      }
    for (float& d : a) d = (d - lo) / std::max(1.f, hi - lo);
    it = all.emplace(cc, a).first;
  }
  return it->second[(size_t)(y * 8 + x)];
}
}  // namespace

// ================================================================ the lights
void Push1::lit(Want& w, int i, uint32_t rgb, int step, bool raw) {
  if (i < 0 || i > 63) return;
  w.px[(size_t)i] = {rgb, (int8_t)std::clamp(step, 0, 12)};
  const uint8_t c = colorOf(rgb);
  w.pad[(size_t)i] = step <= 0 ? 0 : c < 4 ? (uint8_t)(step >= 7 ? 3 : step >= 4 ? 2 : 1) : shade(c, step >= 7 ? 0 : step >= 5 ? 1 : 2);
  w.padRaw[(size_t)i] = raw;
}

// what a pad stands at: the exact light, or the palette's colour at the level its shade means
PadLight Push1::lightOf(const Want& w, int i) const {
  const PadLight& p = w.px[(size_t)i];
  if (p.step >= 0) return p;
  const uint8_t c = w.pad[(size_t)i];
  if (!c) return {0, 0};
  if (c == 1) return {0xffffff, 1};
  if (c == 2) return {0xffffff, 4};
  if (c == 3) return {0xffffff, (int8_t)(w.padRaw[(size_t)i] ? fLv.flash : fLv.rest)};
  if (c >= 60) return {rgbOf(c), (int8_t)fLv.mark};
  const int o = (c - 4) % 4;  // pale, full, medium, dim
  return {rgbOf(o ? (uint8_t)(c - o + 1) : c), (int8_t)(o == 0 ? fLv.info : o == 1 ? fLv.mark : o == 2 ? 5 : fLv.rest)};
}

void Push1::dim(Want& w, float k) const {
  for (int i = 0; i < 64; i++) {
    const PadLight p = lightOf(w, i);
    if (p.step > 0) lit(w, i, p.rgb, (int)std::lround(p.step * k), w.padRaw[(size_t)i]);
  }
}

// ================================================================ pictures, numbers, doors
void Push1::startMotion(Motion m) {
  fPictured = true;
  if (!fAttached || still) return;
  if (m.cc < 0) m.cc = fCc;
  m.t = -1;  // the first frame that comes starts it: opening the Mixer may hold the app a moment
  fMotion = std::move(m);
  fMotionAt = fHub.now();
}
void Push1::picture(pic::Id p, bool on) {
  Motion m;
  m.kind = Motion::Picture;
  m.what = p;
  m.on = on;
  m.len = kPictureSec;
  startMotion(std::move(m));
}
void Push1::door(pic::Id p) {
  Motion m;
  m.kind = Motion::Door;
  m.what = p;
  m.len = kDoorSec;
  startMotion(std::move(m));
}
void Push1::flashText(const std::string& s) {
  Motion m;
  m.kind = Motion::Text;
  m.text = s;
  m.len = kTextSec;
  startMotion(std::move(m));
}
void Push1::flashKeys(uint64_t mask, uint64_t root) {
  Motion m;
  m.kind = Motion::Keys;
  m.mask = mask;
  m.root = root;
  m.len = kTextSec;
  startMotion(std::move(m));
}
// a number that rolls up or down to its new value, and a ladder beside it that says how high that is
void Push1::rollNumber(int from, int to, int step, int dir) {
  Motion m;
  m.kind = Motion::Roll;
  m.was = std::to_string(from);
  m.text = std::to_string(to);
  m.step = step;
  m.dir = dir;
  m.len = kRollSec;
  startMotion(std::move(m));
}
void Push1::endMotion() { fMotion = {}; }

void Push1::wantMotion(Want& w) const {
  const Motion& M = fMotion;
  if (M.kind == Motion::None || setsOpen() || (fBrKind >= 0 && fBrKind != 2)) return;
  const double now = fHub.now(), t = M.t < 0 ? 0 : now - M.t;
  const float p = (float)std::clamp(t / M.len, 0.0, 1.0);
  auto put = [&](int x, int y, float l, uint32_t rgb) {  // rows from the top
    const int s = (int)std::lround(l * fLv.info);
    if (x >= 0 && x < 8 && y >= 0 && y < 8 && s > 0) lit(w, (7 - y) * 8 + x, rgb, s);
  };
  auto exact = [&](int x, int y, int step, uint32_t rgb) { lit(w, (7 - y) * 8 + x, rgb, step); };
  switch (M.kind) {
    case Motion::Picture:
    case Motion::Door: {
      const uint32_t c = pic::info(M.what).rgb;
      const float q = M.kind == Motion::Door ? (float)(t / kPictureSec) : p;  // a door stands a while after it has opened
      const float f = M.on ? (M.kind == Motion::Door ? (float)(t / .1) : p * 3) : 1.1f - (p - .35f) * 1.9f;
      const float left = (float)(M.len - t), out = M.on ? std::clamp(left / .05f, 0.f, 1.f) : 1;
      if (out < .5f) return;  // its last moment: the pads' own lights again
      std::array<PadLight, 64> keep;
      for (int i = 0; i < 64; i++) keep[(size_t)i] = lightOf(w, i);
      dim(w, M.kind == Motion::Door ? 0 : .12f);
      pic::draw(M.what, M.on ? std::min(1.f, q * 1.7f) : 1, now, put);
      for (int i = 0; i < 64; i++) {
        const float d = reach(M.cc, i % 8, i / 8);
        if (std::fabs(d - f) < .11f) lit(w, i, c, fLv.flash);
        else if (d > f) lit(w, i, keep[(size_t)i].rgb, keep[(size_t)i].step);
      }
      return;
    }
    case Motion::Text: {
      dim(w, .12f);
      if (M.text.size() == 1 && pic::hasFigure(M.text[0])) pic::figure(M.text[0], 1, 0, 1, pic::hue::Cyan, put);
      else {
        const int n = std::min(2, (int)M.text.size()), x0 = n == 1 ? 2 : 0;
        for (int k = 0; k < n; k++) pic::small(M.text[(size_t)k], x0 + k * 4, 1, 1, k && n > 1 ? pic::hue::White : pic::hue::Cyan, put);
      }
      return;
    }
    case Motion::Roll: {
      dim(w, .12f);
      const float k = pic::ease((float)(t / (kRollSec * .5)));
      const int o = (int)std::lround(k * 8);
      auto num = [&](const std::string& s, int y, float l) {
        auto in = [&](int x, int yy, float q, uint32_t rgb) { if (x < 7) put(x, yy, q * l, rgb); };
        if (s.size() == 1) pic::figure(s[0], 0, y, 1, pic::hue::Cyan, in);
        else for (size_t i = 0; i < std::min<size_t>(2, s.size()); i++) pic::small(s[i], (int)i * 4 - (i ? 0 : 0), y + 1, 1, pic::hue::Cyan, in);
      };
      num(M.was, M.dir * -o, .5f);
      num(M.text, M.dir * (8 - o), 1);
      const float v = M.step - M.dir * (1 - k);
      for (int y = 0; y < 8; y++) {
        const bool here = std::fabs(7 - y - v) < .6f;
        exact(7, y, here ? fLv.flash : 2, here ? pic::hue::White : pic::hue::Cyan);
      }
      return;
    }
    case Motion::Keys:
      dim(w, .12f);
      for (int i = 0; i < 64; i++) {
        const uint64_t b = uint64_t(1) << i;
        if (M.root & b) lit(w, i, pic::hue::Orange, fLv.flash);
        else if (M.mask & b) lit(w, i, pic::hue::Cyan, fLv.info);
      }
      return;
    case Motion::Sign: {  // the cartouche: a solid pill with a wave cut out, then its end line
      const float q = std::min(1.f, p * 1.7f);
      dim(w, 0);
      static constexpr const char* kPill[7] = {".XXXXXX", "XXXXXXX", "XXXXXXX", "XXXXXXX", "XXXXXXX", "XXXXXXX", ".XXXXXX"};
      const int run = (int)std::floor(t * 7);
      for (int y = 0; y < 7; y++) {
        for (int x = 0; x < 7 && x / 7.f <= q; x++)
          if (kPill[y][x] == 'X' && y != 3 + (int)std::lround(std::sin((x + run) * 1.05) * 1.2)) exact(x, y, fLv.mark, pic::hue::Blue);
        if (q >= 1) exact(7, y, fLv.info, pic::hue::White);
      }
      return;
    }
    default: return;
  }
}

// ================================================================ which picture a press gets
pic::Id Push1::picOf(Mode m, Page p, bool pageFirst) {
  if (pageFirst || m == Mode::Note || m == Mode::Drum) switch (p) {
    case Page::Volume: case Page::Master: return pic::Vol;
    case Page::Pan: return pic::Pan;
    case Page::Scales: return pic::Scales;
    case Page::Repeat: return pic::Repeat;
    case Page::Browser: return pic::Browse;
    case Page::Clip: return pic::Clip;
    case Page::Sets: return pic::Chord;
    case Page::Device: if (pageFirst) return pic::Device; break;
    default: break;
  }
  switch (m) {
    case Mode::Drum: return pic::Drum;
    case Mode::Session: return pic::Session;
    case Mode::Mixer: return pic::Vol;
    case Mode::Chord: return pic::Chord;
    default: return pic::Note;
  }
}

Push1::Now Push1::now() const {
  Now n{};
  n.md = mode();
  n.pg = page();
  n.view = fView;
  n.repeat = fArp.on;
  n.accent = fAccent;
  n.scales = fScalesOn;
  n.metro = fM.metronome();
  n.muteRow = fRow == 1;
  n.soloRow = fRow == 2;
  fM.fixedBars(&n.fixed);
  n.automation = fM.autoRecording();
  n.loop = fM.loop();
  n.learn = fM.commandOn("ctl.learn");
  n.countIn = fM.commandOn("transport.countIn");
  n.track = fTrackKnobs;
  const auto ts = fM.tracks();
  for (size_t i = 0; i < std::min<size_t>(64, ts.size()); i++) {
    const uint64_t b = uint64_t(1) << i;
    if (ts[i].mute) n.mute |= b;
    if (ts[i].solo) n.solo |= b;
    if (ts[i].arm) n.arm |= b;
  }
  return n;
}

void Push1::showChange(const Now& a) {
  if (fPictured) return;
  const Now b = now();
  const struct { bool was, is; pic::Id p; } sw[] = {
      {a.repeat, b.repeat, pic::Repeat}, {a.accent, b.accent, pic::Accent}, {a.metro, b.metro, pic::Metro}, {a.muteRow, b.muteRow, pic::Mute},
      {a.soloRow, b.soloRow, pic::Solo}, {a.fixed, b.fixed, pic::Fixed}, {a.automation, b.automation, pic::Auto}, {a.loop, b.loop, pic::Loop},
      {a.learn, b.learn, pic::User}, {a.countIn, b.countIn, pic::Metro}};
  for (auto& s : sw) if (s.is && !s.was) { picture(s.p, true); return; }  // what went on tells more than what it switched off
  for (auto& s : sw) if (s.was && !s.is) { picture(s.p, false); return; }
  if (a.mute != b.mute) { picture(pic::Mute, (b.mute & ~a.mute) != 0); return; }
  if (a.solo != b.solo) { picture(pic::Solo, (b.solo & ~a.solo) != 0); return; }
  if (a.arm != b.arm) { picture(pic::Rec, (b.arm & ~a.arm) != 0); return; }
  if (a.md != b.md) { door(picOf(b.md, b.pg, false)); fSweep = fHub.now(); return; }
  if (a.pg != b.pg && b.pg != Page::Hold && a.pg != Page::Hold) {
    fSweep = fHub.now();
    const bool closed = a.pg == Page::Scales || a.pg == Page::Repeat || a.pg == Page::Browser;
    if (closed && b.pg != Page::Browser && b.pg != Page::Scales && b.pg != Page::Repeat) picture(picOf(a.md, a.pg, true), false);
    else door(picOf(b.md, b.pg, true));
    return;
  }
  if (a.track != b.track && b.pg == Page::Device) door(pic::Device);
}

// ================================================================ the ripple and the sweep over the buttons
namespace {
constexpr double kRing = .09, kRingMm = 19, kSweepMm = 600, kSweepDark = .1;
}
bool Push1::buttonsMove() const {
  if (still) return false;
  const double t = fHub.now();
  return (fRipple.t >= 0 && t - fRipple.t < 5.8 * kRing) || (fSweep >= 0 && t - fSweep < 175 / kSweepMm + kSweepDark);
}
void Push1::wantButtonMotion(Want& w) const {
  if (!buttonsMove()) return;
  const double now = fHub.now();
  const PushControl* from = pushButton(fRipple.cc);
  for (const PushControl& c : pushControls()) {
    if (c.kind != PushControl::Button || w.btn[(size_t)c.num] == 255) continue;
    bool dark = false;
    if (from && fRipple.t >= 0) {  // a dark ring runs outward from the pressed button
      const double d = std::hypot(c.x + c.w / 2 - from->x - from->w / 2, c.y + c.h / 2 - from->y - from->h / 2) / kRingMm;
      dark = d <= 5 && std::fabs((now - fRipple.t) / kRing - d) < .8;
    }
    if (fSweep >= 0) {  // a new page: what can be used here comes on from the middle outward
      const double u = now - fSweep - std::fabs(c.x + c.w / 2 - 185) / kSweepMm;
      dark |= u >= 0 && u < kSweepDark;
    }
    if (dark) { w.btn[(size_t)c.num] = kOff; w.glow.erase(c.num); }
  }
}

// ================================================================ what a setting changed to
std::array<int, 11> Push1::flashState() const {
  const auto& a = fArp.set;
  int sc = 0;  // the scale by its notes
  for (int s : fM.scale()) sc |= 1 << ((s % 12 + 12) % 12);
  return {(fM.keyRoot() % 12 + 12) % 12, sc, fO.rows, a.octaves, a.rate, (int)std::lround(a.gate * 100), (int)std::lround(a.swing * 100),
          a.mode, a.strum, fO.chord, fO.inversion};
}

void Push1::flashChange(const std::array<int, 11>& was) {
  const auto now = flashState();
  if (was == now) return;
  static const char* names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  static const char* rates[8] = {"4", "4", "8", "8", "16", "16", "32", "32"};
  uint64_t m = 0, r = 0;
  auto num = [&](int v) { flashText(std::to_string(std::clamp(v, 0, 99))); };
  if (now[0] != was[0]) flashText(names[now[0]]);
  else if (now[1] != was[1]) {
    pianoMask([&] { std::vector<int> v; for (int s : fM.scale()) v.push_back(now[0] + s); return v; }(), now[0], &m, &r);
    flashKeys(m, r);
  } else if (now[2] != was[2]) flashText(now[2] == 0 ? "4" : now[2] == 1 ? "3" : "->");
  else if (now[3] != was[3]) num(now[3]);
  else if (now[4] != was[4]) flashText(rates[std::clamp(now[4], 0, 7)]);
  else if (now[5] != was[5]) num(now[5]);
  else if (now[6] != was[6]) num(now[6]);
  else if (now[7] != was[7]) flashText(now[7] == Arp::Notes ? "A" : now[7] == Arp::NotesStrum ? "AS" : "S");
  else if (now[8] != was[8]) num(now[8] >= 100 ? (int)std::lround(now[8] / 100.0) : now[8]);  // ms, from 100 on tenths of a second
  else if (now[9] != was[9]) {
    if (!now[9]) flashText("-");
    else {
      pianoMask(padChord(60 + now[0], fO.chord, 0), now[0], &m, &r);
      flashKeys(m, r);
    }
  } else flashText(now[10] == kAutoInv ? "A" : std::to_string(now[10]));
}

// ================================================================ the arpeggiator on the pads
// Green = the pads you hold, and for a chord the pad of each of its notes nearest to yours. Every note the arpeggiator or a strum
// plays flashes one pad: its own green one, else the one of that note nearest to the hand, so the pattern walks over the pads.
int Push1::nearestPad(int pitch, const std::vector<int>& around) const {
  int best = -1, bd = 1 << 20;
  for (int i = 0; i < 64; i++) {
    if (padPitch(i % 8, i / 8) != pitch) continue;
    if (around.empty()) return i;
    for (int h : around) {
      const int d = std::abs(i / 8 - h / 8) * 3 + std::abs(i % 8 - h % 8);
      if (d < bd) { bd = d; best = i; }
    }
  }
  return best;
}

void Push1::lightHeld(Want& w) const {
  std::vector<int> hand, lit;
  for (auto& l : fLamps) hand.push_back(l.pad);
  if (fArp.on) lit = hand;
  for (auto& l : fLamps)
    for (size_t i = 1; i < l.notes.size(); i++)
      if (const int p = nearestPad(l.notes[i], {l.pad}); p >= 0) lit.push_back(p);
  auto on = [&](int i, int step) { Push1::lit(w, i, pic::hue::Green, step); };
  for (int i : lit)
    if (!w.padRaw[i]) on(i, fLv.rest);  // without the arpeggiator the held notes are lit already
  if (!fArp.on || fNoteFlashEnd < 0) return;
  for (int n : fNoteFlash) {
    int at = -1;
    for (int i : lit)
      if (padPitch(i % 8, i / 8) == n) { at = i; break; }
    if (at < 0) at = nearestPad(n, hand);
    if (at >= 0) on(at, fLv.info);
  }
}

void Push1::flashNotes(std::vector<int> notes, double sec) {
  fNoteFlash = std::move(notes);
  fNoteFlashEnd = fHub.now() + sec;
}

// ================================================================ the browser's lists
// A press on the last pad of a list that scrolls: a wave over the column, the way it moved. At the end of the list nothing can move:
// the wave stops at the last row and knocks there.
void Push1::listWave(int level, int dir, int endRow) {
  fWave = {level, dir, endRow, fHub.now()};
  fMotionAt = fWave.t0;
}

int Push1::listWaveAt(int level, int row) const {  // 3 white, 2 full, 1 medium, -1 dark, 0 as it is; row from the top
  if (fWave.level != level) return 0;
  const double t = fHub.now() - fWave.t0, p = t / kListRow;
  const bool down = fWave.dir > 0;
  const int e = fWave.end >= 0 ? fWave.end : down ? 7 : 0, len = down ? e : 7 - e, j = down ? row : 7 - row;
  if (fWave.end >= 0 && p >= len) {
    const int b = (int)((t - len * kListRow) / kListKnock);
    return row == e && b < 5 ? (b % 2 ? -1 : 3) : 0;
  }
  const double d = p - j;
  return j <= len && d >= 0 && d < 3 ? 3 - (int)d : 0;
}

bool Push1::listWaveOver() const {
  const double t = fHub.now() - fWave.t0;
  const int len = fWave.end < 0 ? 7 : fWave.dir > 0 ? fWave.end : 7 - fWave.end;
  return fWave.end >= 0 ? t >= len * kListRow + 5 * kListKnock : t > (len + 3) * kListRow;
}
}  // namespace fn::ctl
