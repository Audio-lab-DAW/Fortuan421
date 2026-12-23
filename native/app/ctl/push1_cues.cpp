// Fortuan Native: what moves on the Push 1's pads besides the notes, brought back from the old app (tasks P1W, P1O, PPV, PBR):
// waves when the octave, Accent, Scales, Repeat, the device page or the Mixer change, the new number or note name flashing over
// them, the arpeggiator's lights on the held pads, and the waves of the browser's lists. All of it is an overlay on the wanted
// pads (Push1::Want), stepped on the frame clock only while it runs; nothing goes dark under it. Always full shade.
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "ctl/push1.h"

namespace fn::ctl {
using namespace p1;

namespace {
constexpr double kFlashSec = .35;     // Ilja, 11 Dec 2026: 50 ms shorter than the first 0.4 s
constexpr double kListRow = .022, kListKnock = .06;

// 3 x 5 digits and letters, top row first, 3 bits a row
struct Glyph { char c; uint8_t row[5]; };
constexpr Glyph kGlyphs[] = {
    {'0', {7, 5, 5, 5, 7}}, {'1', {2, 6, 2, 2, 7}}, {'2', {7, 1, 7, 4, 7}}, {'3', {7, 1, 7, 1, 7}}, {'4', {5, 5, 7, 1, 1}},
    {'5', {7, 4, 7, 1, 7}}, {'6', {7, 4, 7, 5, 7}}, {'7', {7, 1, 2, 2, 2}}, {'8', {7, 5, 7, 5, 7}}, {'9', {7, 5, 7, 1, 7}},
    {'-', {0, 0, 7, 0, 0}}, {'A', {2, 5, 7, 5, 5}}, {'B', {6, 5, 6, 5, 6}}, {'C', {3, 4, 4, 4, 3}}, {'D', {6, 5, 5, 5, 6}},
    {'E', {7, 4, 6, 4, 7}}, {'F', {7, 4, 6, 4, 4}}, {'G', {3, 4, 5, 5, 3}}, {'#', {5, 7, 5, 7, 5}}, {'>', {4, 2, 1, 2, 4}},
    {'S', {3, 4, 2, 1, 6}}};

uint64_t bit(int x, int y) { return uint64_t(1) << (y * 8 + x); }

// one or two characters in the middle of the pads
uint64_t textMask(const std::string& s) {
  std::vector<const Glyph*> g;
  for (char c : s)
    for (auto& k : kGlyphs)
      if (k.c == c && g.size() < 2) g.push_back(&k);
  uint64_t m = 0;
  const int x0 = (8 - (int)g.size() * 4 + 1) / 2;
  for (int k = 0; k < (int)g.size(); k++)
    for (int r = 0; r < 5; r++)
      for (int i = 0; i < 3; i++)
        if (g[k]->row[r] & (4 >> i)) m |= bit(x0 + k * 4 + i, 6 - r);
  return m;
}

// notes as one octave of a piano from C: white keys on two rows, black keys on the two above. rest = notes, root = the root's keys
void pianoMask(const std::vector<int>& pcs, int root, uint64_t* rest, uint64_t* rootKeys) {
  static constexpr int keys[12][2] = {{0, 2}, {1, 4}, {1, 2}, {3, 4}, {2, 2}, {3, 2}, {4, 4}, {4, 2}, {5, 4}, {5, 2}, {6, 4}, {6, 2}};
  *rest = *rootKeys = 0;
  for (int p : pcs) {
    p = (p % 12 + 12) % 12;
    (p == (root % 12 + 12) % 12 ? *rootKeys : *rest) |= bit(keys[p][0], keys[p][1]) | bit(keys[p][0], keys[p][1] + 1);
  }
}

float hueOf(uint32_t rgb) {  // -1 = grey
  const float r = ((rgb >> 16) & 255) / 255.f, g = ((rgb >> 8) & 255) / 255.f, b = (rgb & 255) / 255.f;
  const float mx = std::max({r, g, b}), mn = std::min({r, g, b}), dl = mx - mn;
  if (dl < .15f) return -1;
  const float h = mx == r ? std::fmod((g - b) / dl, 6.f) : mx == g ? (b - r) / dl + 2 : (r - g) / dl + 4;
  return std::fmod(h * 60 + 360, 360.f);
}

float band(float d, float in, float out) { return d < in ? 1 : d < out ? .4f : 0; }
}  // namespace

double Push1::cueSec(Cue k) {
  switch (k) {
    case Cue::AccentOn: case Cue::RepeatOn: return .2;
    case Cue::AccentOff: case Cue::RepeatOff: case Cue::ScalesOff: return .22;
    case Cue::ScalesOn: case Cue::Ripple: return .26;
    case Cue::MixerOn: return .3;
    case Cue::MixerOff: return .28;
    case Cue::OctUp: case Cue::OctDn: return .25;
    default: return 0;
  }
}

// how strong a wave is on a pad (x, y from the bottom left), t = 0..1 through it
float Push1::cueAt(Cue k, int x, int y, float t) {
  auto swell = [](float u) { return u <= 0 || u >= 1 ? 0.f : u < .35f ? u / .35f : (1 - u) / .65f; };
  switch (k) {
    case Cue::OctUp: return band(std::fabs(x + y - (-1.5f + 17 * t)), .5f, 1.5f);           // bottom left to top right
    case Cue::OctDn: return band(std::fabs(14 - x - y - (-1.5f + 17 * t)), .5f, 1.5f);      // and back
    case Cue::MixerOn: return band(std::fabs(x + 7 - y - (-1.5f + 17 * t)), .5f, 1.5f);     // top left to bottom right
    case Cue::MixerOff: return band(std::fabs(std::max(std::fabs(x - 3.5f), std::fabs(y - 3.5f)) - (4.5f - 5 * t)), .5f, 1.1f);  // closing in
    case Cue::AccentOn: case Cue::RepeatOn: return swell(t);                                // every pad, softly
    case Cue::AccentOff: case Cue::RepeatOff: case Cue::ScalesOff: return band(std::fabs(y - (8.5f - 10 * t)), .5f, 1.5f);  // top to bottom
    case Cue::Ripple: return band(std::fabs(std::hypot(x - 3.5f, y - 3.5f) - (-.5f + 6 * t)), .45f, 1.1f);  // rings from the middle
    case Cue::ScalesOn: return y % 2 ? 0 : swell((t * 260 - (y / 2) * 28) / (260 - 84));    // every other row, like stairs
    default: return 0;
  }
}

void Push1::cue(Cue k) {
  if (!fAttached) return;
  fCue = k;
  fCueMask = fCueRoot = 0;
  fCueLen = cueSec(k);
  fCueT = -1;  // the first frame that comes starts it: opening the Mixer may hold the app a moment
  fCueAt = fHub.now();
}

// a number, a name or a little piano over the pads' own lights and over a wave
void Push1::flashText(const std::string& s, Cue wave) { flashKeys(textMask(s), 0, wave); }
void Push1::flashKeys(uint64_t mask, uint64_t root, Cue wave) {
  if (!fAttached) return;
  cue(wave);
  fCueMask = mask;
  fCueRoot = root;
  fCueLen = std::max(cueSec(fCue), kFlashSec);
}

void Push1::endCue() {
  fCue = Cue::None;
  fCueMask = fCueRoot = 0;
  fCueLen = 0;
  fCueT = -1;
}

// a pad colour of the opposite hue, so the number never drowns in the track's colour; turn = 90: the second colour
uint8_t Push1::oppositeColor(uint32_t rgb, int turn) {
  static constexpr int hue[14] = {0, 30, 55, 85, 120, 145, 165, 185, 205, 225, 250, 275, 300, 330};
  const float h = hueOf(rgb);
  if (h < 0) return turn ? 41 : kPadYellow;
  const float o = std::fmod(h + 180 + turn, 360.f);
  int best = 0;
  float bd = 999;
  for (int i = 0; i < 14; i++) {
    float d = std::fabs(o - hue[i]);
    d = std::min(d, 360 - d);
    if (d < bd) { bd = d; best = i; }
  }
  return (uint8_t)(5 + 4 * best);
}

void Push1::wantCue(Want& w) const {
  if (fCueLen <= 0 || setsOpen() || (fBrKind >= 0 && fBrKind != 2)) return;
  const auto ts = fM.tracks();
  const int sel = fM.selectedTrack();
  const uint32_t rgb = sel >= 0 && sel < (int)ts.size() ? ts[sel].rgb : 0xffffff;
  uint8_t c = colorOf(rgb);
  if (c < 4 || c >= 60) c = kPadCyan;  // a grey wave over white pads could not be seen
  const double t = fCueT < 0 ? 0 : fHub.now() - fCueT, len = cueSec(fCue);
  const bool text = t < kFlashSec;
  for (int i = 0; i < 64; i++) {
    const float a = len > 0 && t < len ? cueAt(fCue, i % 8, i / 8, (float)(t / len)) : 0;
    const uint64_t m = uint64_t(1) << i;
    if (text && (fCueMask & m)) w.pad[i] = oppositeColor(rgb, 0);
    else if (text && (fCueRoot & m)) w.pad[i] = oppositeColor(rgb, 90);
    else if (a > .12f) w.pad[i] = shade(c, a > .5f ? 0 : 1);
    else continue;
    w.padRaw[i] = true;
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
  auto on = [&](int i, uint8_t c) { w.pad[i] = c; w.padRaw[i] = true; };
  for (int i : lit)
    if (!w.padRaw[i]) on(i, shade(kPadGreen, 2));  // without the arpeggiator the held notes are lit already
  if (!fArp.on || fNoteFlashEnd < 0) return;
  for (int n : fNoteFlash) {
    int at = -1;
    for (int i : lit)
      if (padPitch(i % 8, i / 8) == n) { at = i; break; }
    if (at < 0) at = nearestPad(n, hand);
    if (at >= 0) on(at, kPadGreen);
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
  fCueAt = fWave.t0;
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
