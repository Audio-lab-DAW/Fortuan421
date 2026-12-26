// Fortuan Native (task NUI stage 10): headless checks of the piano roll with the test clock (no sound).
//   fortuan_native_pianoroll_test --out DIR [--song FILE]   (exit code 0 = every check passed; PNGs + summary.json in DIR)
// First the note operations on their own (quantize, Back to played, velocity, length, slice, scales), then the piano roll
// on Fractals with real pointer and key events: open from a double-click, draw, move, copy, resize, box select, erase,
// slice, mute, velocity lane, notes menu, Quantize window with preview, keyboard piano, undo, save and reopen.
#include <set>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

#include "arrange/arrange.h"
#include "arrange/bar_parts.h"
#include "arrange/warp_bar.h"
#include "core/app_core.h"
#include "core/ui/anim.h"
#include "keyboard/genie.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "pianoroll/midi_file.h"
#include "core/ui/win_tab.h"
#include "pianoroll/note_bars.h"
#include "pianoroll/note_calm.h"
#include "tests/note_bars_checks.h"
#include "pianoroll/glide.h"
#include "core/ui/glass_windows.h"
#include "pianoroll/piano_roll.h"
#include "platform/fontmgr.h"
#include "yoga/Yoga.h"

namespace fs = std::filesystem;
using namespace fn;

namespace {
int gFails = 0;
void check(bool ok, const std::string& what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
bool approx(double a, double b, double e = 1e-6) { return std::fabs(a - b) < e; }
struct TestHost : Host {
  std::string dir;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};
pr::Note mk(double s, double l, int p, double v = 0.8) { pr::Note n; n.s = s; n.l = l; n.p = p; n.v = v; return n; }

void opsChecks() {
  pr::QOpts o;
  o.g = 16;
  // straight 1/16, full strength
  std::vector<pr::Note> ns = {mk(0.27, 0.2, 60), mk(1.12, 0.5, 62)};
  auto q = pr::quantize(ns, {}, o, 0.25);
  check(approx(q[0].s, 0.25) && approx(q[1].s, 1.0), "quantize 1/16 pulls starts onto the grid");
  check(approx(q[0].l, 0.2) && approx(q[0].qo, 0.02), "lengths stay, the played offset is remembered (qo)");
  auto back = pr::played(q, {});
  check(approx(back[0].s, 0.27) && approx(back[1].s, 1.12) && back[0].qo == 0, "Back to played timing restores the starts");
  // strength 50 %
  o.str = 50;
  q = pr::quantize(ns, {}, o, 0.25);
  check(approx(q[0].s, 0.26), "strength 50 % goes half way");
  o.str = 100;
  // only the chosen notes
  q = pr::quantize(ns, {1}, o, 0.25);
  check(approx(q[0].s, 0.27) && approx(q[1].s, 1.0), "only the selected notes move");
  // swing 75 % on 1/8: the off step sits half a step late
  pr::QOpts s8; s8.g = 8; s8.sw = 75;
  q = pr::quantize({mk(0.7, 0.2, 60), mk(1.05, 0.2, 60)}, {}, s8, 0.25);
  check(approx(q[0].s, 0.75) && approx(q[1].s, 1.0), "swing 75 % puts the off-beat eighth at 0.75");
  // triplets
  pr::QOpts t8; t8.g = 8; t8.mod = 't';
  q = pr::quantize({mk(0.3, 0.2, 60)}, {}, t8, 0.25);
  check(approx(q[0].s, 1 / 3.0), "1/8 triplets: 0.3 goes to 1/3");
  check(pr::gridName(t8, 0.25) == "1/8T" && pr::gridName(pr::QOpts{}, 0.25) == "1/16", "grid names");
  // Auto: straight or triplet, beat by beat
  pr::QOpts au; au.g = 8; au.mod = 'a';
  q = pr::quantize({mk(0.02, 0.2, 60), mk(0.52, 0.2, 60), mk(1.01, 0.2, 60), mk(1.35, 0.2, 60), mk(1.64, 0.2, 60)}, {}, au, 0.25);
  check(approx(q[1].s, 0.5) && approx(q[3].s, 1 + 1 / 3.0) && approx(q[4].s, 1 + 2 / 3.0), "Auto: the first beat is straight eighths, the second triplets");
  {
    auto g = pr::gridPoints({}, {}, s8, 0.25, 0, 2);
    check(g.size() == 5 && approx(g[1], 0.75) && approx(g[3], 1.75), "the picture's grid lies where the notes go (swing 75 %)");
    // the panel: timing from the played starts, lengths, loudness, more or fewer notes
    std::vector<char> sl;
    pr::QLen none;
    pr::QOpts half = o; half.str = 50;
    auto a = pr::quantizePanel(ns, sl, half, none, true, 0.25);
    std::vector<char> s2;
    auto b = pr::quantizePanel(a, s2, o, none, true, 0.25);
    check(approx(a[0].s, 0.26) && approx(b[0].s, 0.25) && approx(b[0].qo, 0.02), "the panel always starts from the played timing: 50 %, then 100 %");
    pr::QOpts zero = o; zero.str = 0; zero.hum = 30; zero.push = 20;
    s2.clear();
    b = pr::quantizePanel(b, s2, zero, none, true, 0.25);
    check(approx(b[0].s, 0.27) && approx(b[1].s, 1.12) && approx(b[0].qo, 0), "strength 0 %: as played, whatever else is set");
    pr::QOpts late = o; late.push = 10; late.bpm = 120;
    s2.clear();
    check(approx(pr::quantizePanel(ns, s2, late, none, true, 0.25)[0].s, 0.27), "Later 10 ms at 120 BPM = 0.02 beats behind the grid");
    pr::QLen L2; L2.mode = pr::QLen::Legato; L2.gap = 10;
    s2.clear();
    auto lg = pr::quantizePanel({mk(0, 0.2, 60), mk(1, 0.2, 62), mk(1.02, 0.2, 65), mk(2, 0.5, 64)}, s2, late, L2, false, 0.25);
    check(approx(lg[0].l, 0.98) && approx(lg[1].l, 0.98) && approx(lg[3].l, 0.5) && approx(lg[0].l + lg[0].ql, 0.2), "Legato with a gap; a chord counts as one start; the played length is remembered");
    L2 = {}; L2.mode = pr::QLen::Steps; L2.scale = 50;
    s2.clear();
    check(approx(pr::quantizePanel({mk(0.1, 0.6, 60)}, s2, o, L2, false, 0.25)[0].l, 0.25), "whole steps, then 50 % of it; the start stays");
    L2 = {}; L2.chop = true;
    s2 = {1, 0};
    lg = pr::quantizePanel({mk(0, 1, 60), mk(0, 1, 64)}, s2, o, L2, false, 0.25);
    check(lg.size() == 5 && s2.size() == 5 && std::count(s2.begin(), s2.end(), 1) == 4, "Chop cuts only the chosen note, its pieces stay chosen");
    L2 = {}; L2.glue = true;
    s2.clear();
    check(pr::quantizePanel({mk(0, 1, 60), mk(1, 1, 60), mk(1, 1, 62)}, s2, o, L2, false, 0.25).size() == 2, "Glue joins touching notes of one pitch");
    pr::QOpts back; pr::QLen bl;
    L2 = {}; L2.mode = pr::QLen::Legato; L2.gap = -12; au.sw = 61;
    ui::PianoRoll::quantFrom(ui::PianoRoll::quantJson(au, L2), back, bl);
    check(back.mod == 'a' && back.g == 8 && back.sw == 61 && bl.mode == pr::QLen::Legato && bl.gap == -12, "settings A to D keep everything");
  }
  // strums stay together
  int strums = 0;
  q = pr::quantize({mk(1.06, 1, 60), mk(1.08, 1, 64), mk(1.1, 1, 67)}, {}, o, 0.25, &strums);
  check(strums == 1 && approx(q[0].s, 1.0) && approx(q[1].s, 1.02) && approx(q[2].s, 1.04), "a strum moves as one and keeps its spread");
  // non-quantize range
  pr::QOpts r = o; r.rg = 50;
  q = pr::quantize({mk(0.29, 0.2, 60), mk(0.6, 0.2, 60)}, {}, r, 0.25);
  check(approx(q[0].s, 0.29) && approx(q[1].s, 0.5), "non-quantize 50 %: close notes stay, far ones are fixed");
  // ends and lengths
  pr::QOpts e = o; e.en = true;
  q = pr::quantize({mk(0.27, 0.3, 60)}, {}, e, 0.25);
  check(approx(q[0].s, 0.25) && approx(q[0].s + q[0].l, 0.5), "Ends: the end goes to the grid too");
  pr::QOpts L = o; L.ln = true;
  q = pr::quantize({mk(0, 0.6, 60)}, {}, L, 0.25);
  check(approx(q[0].l, 0.5), "Lengths: rounded to whole grid steps");
  // stats
  pr::QStat st = pr::quantizeStat({mk(0.27, 0.2, 60), mk(1, 0.2, 60)}, {}, o, 0.25, 120);
  check(st.off == 1 && approx(st.furthestMs, 10, 0.01), "the read-out: 1 note off, 10 ms at 120 BPM");
  // velocity, length, transpose, slice
  std::vector<pr::Note> v = {mk(0, 1, 60, 0.5), mk(1, 1, 62, 0.9), mk(2, 1, 64, 0.2)};
  pr::velocity(v, {}, pr::Vel::Set, 0.6);
  check(approx(v[0].v, 0.6) && approx(v[2].v, 0.6), "velocity: set to");
  pr::velocity(v, {}, pr::Vel::FadeIn);
  check(v[0].v < v[1].v && v[1].v < v[2].v && approx(v[2].v, 1), "velocity: fade in");
  pr::length(v, {0, 1}, pr::Len::Half, 0.25);
  check(approx(v[0].l, 0.5) && approx(v[2].l, 1), "length: half (selected only)");
  pr::length(v, {}, pr::Len::Legato, 0.25);
  check(approx(v[0].l, 1) && approx(v[1].l, 1), "length: legato reaches the next note");
  pr::transpose(v, {0}, 100);
  check(v[0].p == 127, "transpose stays inside 0..127");
  int cut = pr::slice(v, {1, 2}, 2.5);
  check(cut == 1 && v.size() == 4 && approx(v[2].l, 0.5) && approx(v[3].s, 2.5), "slice cuts the notes that cross the line");
  // scales
  const unsigned major = pr::scales()[1].mask;
  check(pr::inScale(64, 0, major) && !pr::inScale(61, 0, major) && pr::inScale(61, 1, major), "C major has E, not C#; C# major has C#");
  check(pr::snapToScale(61, 0, major) == 60, "a note outside the key snaps to the nearest one");
  auto ch = pr::chordOf(60, 0, major, 3);
  check(ch.size() == 3 && ch[0] == 60 && ch[1] == 64 && ch[2] == 67, "a chord of C major from C: C E G");
  ch = pr::chordOf(62, 0, major, 3);
  check(ch.size() == 3 && ch[1] == 65 && ch[2] == 69, "from D: D F A (minor, in the key)");
  check(pr::noteName(60) == "C3" && pr::noteName(0) == "C-2" && pr::noteName(127) == "G8" && noteOctave(-1) == -3, "note 60 is C3, as in Ableton Live");
  {
    bool ok = true;
    for (int n = 0; n < 128; ++n) ok = ok && readNote(noteName(n)) == n;
    size_t used = 0;
    check(ok && readNote("Bb2 soft", kSampleMiddleC, &used) == 46 && used == 3 && readNote("C3", kEngineMiddleC) == 60 && !readNote("H3") && !readNote("C") && !readNote(""),
          "each name reads back as its note, sample packs count one octave higher");
    gMiddleC = 4;  // Settings, Look, Middle C is called C4
    ok = pr::noteName(60) == "C4" && pr::noteName(0) == "C-1" && readNote("C3", kEngineMiddleC) == 60 && readNote("C4", kSampleMiddleC) == 60;
    for (int n = 0; n < 128; ++n) ok = ok && readNote(noteName(n)) == n;
    gMiddleC = kMiddleC;
    check(ok, "called C4: every name moves, the files and the engine keep theirs");
  }
  {  // the chord lane: chords heard, notes fitted, Chord Match's easy notes
    auto mk = [](double s, double l, int p) { pr::Note n; n.s = s; n.l = l; n.p = p; n.v = 0.8; return n; };
    std::vector<pr::Note> v = {mk(0, 4, 48), mk(0, 4, 64), mk(0, 4, 67), mk(4, 4, 57), mk(4, 4, 60), mk(4, 4, 64),
                               mk(8, 4, 55), mk(8, 4, 59), mk(8, 4, 62), mk(8, 4, 65)};
    auto cs = pr::detectChords(v, 0, 0, 12, 4);
    check(cs.size() == 3 && pr::chordName(cs[0].r, cs[0].q) == "C" && pr::chordName(cs[1].r, cs[1].q) == "Am" &&
              pr::chordName(cs[2].r, cs[2].q) == "G7",
          "chords heard per bar: C, Am, G7 (" + (cs.empty() ? std::string("none") : pr::chordName(cs[0].r, cs[0].q)) + ")");
    std::vector<pr::Note> f = {mk(1, 1, 61), mk(5, 1, 62), mk(13, 1, 61)};
    int moved = pr::fitToChords(f, {}, cs, 0);
    check(moved == 2 && f[0].p == 60 && f[1].p == 60 && f[2].p == 61, "fit to the chord lane: C# -> C over C, D -> C over Am, none past the lane");
    auto e = pr::easyNotes(0, "maj", 0, major);
    check(e == std::vector<int>({0, 2, 4, 7, 9}), "Chord Match easy notes over C in C major: C D E G A");
    check(pr::chordPitches(7, "maj", 48) == std::vector<int>({55, 59, 62}), "chord pitches: G from C2 up");
  }
}
// stage 10b: grooves, track hits, step clips, follow tracks, takes (pure)
void opsChecks10b() {
  pr::QOpts g; g.g = 16; g.src = 1; g.gv = 1;  // Swing 8 · 58 %
  auto q = pr::quantize({mk(0.52, 0.2, 60), mk(1.03, 0.2, 60)}, {}, g, 0.25);
  check(approx(q[0].s, 0.58) && approx(q[1].s, 1.0), "Quantize to a groove: the off-beat eighth goes late by the swing (" + std::to_string(q[0].s) + ")");
  pr::QOpts t; t.g = 16; t.src = 2; t.hits = {0.3, 1.1};
  q = pr::quantize({mk(0.27, 0.2, 60), mk(0.7, 0.2, 60)}, {}, t, 0.25);
  check(approx(q[0].s, 0.3) && approx(q[1].s, 0.75), "Quantize to a track: near a hit goes to the hit, else to the grid");
  pr::Steps st = pr::newSteps(false, 9, pr::scales()[2].mask);
  check(st.rows.size() == 8 && st.n == 16, "a new step pattern: 8 key rows x 16 steps");
  pr::Step a; st.set(7, 0, &a); st.set(7, 4, &a);
  pr::Step r; r.rt = 2; r.ac = true; st.set(0, 8, &r);
  check(pr::stepsNotes(st, 4).size() == 4 && pr::stepsNotes(st, 8).size() == 8, "a step pattern writes its notes (ratchet = 2 hits), repeated over the clip");
  pr::Steps back = pr::stepsFrom(pr::stepsValue(st));
  check(back.at(7, 4) && back.at(0, 8) && back.at(0, 8)->rt == 2 && back.at(0, 8)->ac && !back.at(1, 1), "the step pattern survives writing and reading (c.steps)");
  std::vector<pr::LaneChord> lane = {{0, 4, 0, "maj"}, {4, 4, 9, "min"}};
  pr::Follow f;
  check(pr::followNotes(lane, f, 0).size() == 6, "follow: chords mode holds each chord's three notes");
  f.m = "bass"; f.r = 1;
  auto bass = pr::followNotes(lane, f, 0);
  check(bass.size() == 8 && bass[0].p % 12 == 0 && bass[4].p % 12 == 9, "follow: bass plays the roots on the beats");
  f.m = "arp"; f.r = 0;
  check(pr::followNotes(lane, f, 0).size() == 16, "follow: arpeggio in eighths");
  pr::Takes T;
  T.P = pr::loopPasses(17, 4, 1);
  T.comp = {{0, 4, 3}};
  check(T.P.size() == 5 && T.P[0].x0 == 3 && T.P[4].x1 == 4, "a loop recording cut into 5 passes, the first one starts late");
  check(pr::takesUse(T, 1, 0, 2) && T.comp.size() == 2 && T.comp[0].k == 1 && approx(T.comp[1].x0, 2), "comping: the first half from take 1, the rest stays");
}

}  // namespace

// ---- Sing to notes (task NTE): made-up voices and beatbox, no sound card
struct Voice {  // a sung line: pitches one after another, a little sharp, with vibrato, breath between
  double sr = 48000, ph = 0;
  uint32_t rnd = 1;
  std::vector<float> x;
  void sing(double midi, double sec, double pause, double sharp = .15) {
    const int n = (int)(sec * sr);
    for (int i = 0; i < n; ++i) {
      const double t = i / sr, f = 440 * std::pow(2, (midi + sharp + .25 * std::sin(6.2832 * 5.5 * t) - 69) / 12);
      ph += 6.283185307 * f / sr;
      const double e = std::min({1.0, t / .02, (sec - t) / .03});
      x.push_back(float(.2 * e * (std::sin(ph) + .5 * std::sin(2 * ph) + .3 * std::sin(3 * ph)) + noise(.0005)));
    }
    rest(pause);
  }
  void rest(double sec) { for (int i = 0; i < (int)(sec * sr); ++i) x.push_back(float(noise(.0005))); }
  void kick() { for (int i = 0; i < 12000; ++i) { const double t = i / sr; x.push_back(float(.7 * std::exp(-t * 40) * std::sin(6.2832 * 70 * t) + noise(.0005))); } }
  void hat() { double l = 0; for (int i = 0; i < 12000; ++i) { const double w = noise(1); x.push_back(float(.3 * std::exp(-i / sr * 40) * (w - l) + noise(.0005))); l = w; } }
  double noise(double a) { rnd = rnd * 1664525u + 1013904223u; return a * (((rnd >> 8) & 0xffff) / 32768.0 - 1); }
};
// the chord lane's rules (pianoroll/chord_lane.*) and the patterns of a track that follows it
void laneChecks() {
  auto ch = [](double b, double l, int r, const char* q) { pr::LaneChord c; c.b = b; c.l = l; c.r = r; c.q = q; return c; };
  auto names = [](const pr::Lane& l) { std::string s; for (auto& c : l) s += pr::chordName(c.r, c.q) + "@" + std::to_string((int)std::lround(c.b * 4)) + "+" + std::to_string((int)std::lround(c.l * 4)) + " "; return s; };
  pr::Lane l = {ch(0, 8, 0, "maj"), ch(8, 4, 7, "maj")};
  check(names(pr::lanePlace(l, ch(2, 2, 9, "min"))) == "C@0+8 Am@8+8 C@16+16 G@32+16 ", "a chord put into a longer one splits it: " + names(pr::lanePlace(l, ch(2, 2, 9, "min"))));
  pr::Lane s = l;
  check(pr::splitChord(s, 0) && names(s) == "C@0+16 C@16+16 G@32+16 ", "split in half: " + names(s));
  s = l;
  check(pr::repeatChord(s, 1) == 2 && names(s) == "C@0+32 G@32+16 G@48+16 ", "duplicate after it: " + names(s));
  int minor = 0, major = 0;
  for (size_t i = 0; i < pr::scales().size(); ++i) { std::string n = pr::scales()[i].name; for (char& c : n) c = (char)std::tolower(c); if (n == "minor" || n == "natural minor") minor = (int)i; if (n == "major") major = (int)i; }
  const pr::Key7 C = pr::key7(0, major), Am = pr::key7(9, minor);
  std::string d;
  for (int i = 1; i <= 7; ++i) { auto c = pr::degree(C, i); d += pr::chordName(c.r, c.q) + " " + pr::roman(C, c) + " "; }
  check(d == "C I Dm ii Em iii F IV G V Am vi Bdim vii\u00b0 ", "the chords of C major: " + d);
  d.clear();
  for (int i = 1; i <= 7; ++i) { auto c = pr::degree(Am, i, true); d += pr::chordName(c.r, c.q) + " "; }
  check(d == "Am7 Bdim Cmaj7 Dm7 Em7 Fmaj7 G7 ", "the sevenths of A minor: " + d);
  pr::Lane pat;
  for (int i : pr::progressions()[0].deg) pat.push_back(pr::degree(C, i));
  check(names(pr::fillBars(pat, 4, 22)) == "C@16+16 G@32+16 Am@48+16 F@64+16 C@80+8 ", "a progression, one chord per bar: " + names(pr::fillBars(pat, 4, 22)));
  check(names(pr::replaceRange(l, 4, 8, {ch(4, 4, 5, "maj")})) == "C@0+16 F@16+16 G@32+16 ", "filling a range leaves the chords around it");
  // following
  pr::Follow f;
  f.rh = "qtr"; f.o = 4;
  const pr::Lane two = {ch(0, 4, 0, "maj"), ch(4, 4, 7, "maj")};
  auto ns = pr::followNotes(two, f, 0);
  int moved = 0;
  for (int i = 0; i < 3 && ns.size() == 24; ++i) moved += std::abs(ns[(size_t)i].p - ns[(size_t)(12 + i)].p);
  check(ns.size() == 24 && moved <= 6, "quarter pulse: 4 hits a bar, the next chord in its nearest inversion (" + std::to_string(ns.size()) + " notes, " + std::to_string(moved) + " semitones moved)");
  f.m = "bass"; f.b = "walk"; f.o = 2;
  ns = pr::followNotes(two, f, 0);
  check(ns.size() == 8 && ns[0].p == 36 && ns[1].p == 40 && ns[2].p == 43 && ns[3].p == 30, "walking bass: root, third, fifth, a step to the next root");
  f.m = "arp"; f.ad = "ud"; f.ar = 0.5; f.o = 4;
  ns = pr::followNotes(two, f, 0);
  check(ns.size() == 16 && ns[1].p == ns[3].p && ns[0].p == ns[4].p && ns[2].p > ns[1].p, "arpeggio up and down in eighths");
  const pr::Follow g = pr::followFrom(pr::followValue(f));
  check(g.rh == "qtr" && g.ad == "ud" && g.ar == 0.5 && g.b == "walk" && g.vl, "the follow settings are saved with the track");
  check(pr::fitNote(61, 0, 1, "tones", two, 0, 0) == 60 + 0 && pr::fitNote(62, 0.5, 0.25, "key", two, 0, pr::scales()[(size_t)major].mask) == 62 &&
            pr::fitNote(60, 4, 1, "shift", two, 0, 0) == 55, "notes fit onto the chord: nearest tone, key notes stay between the beats, shift moves with the root");
}

void singChecks() {
  auto run = [](pr::Sing& s, const std::vector<float>& x, double beat0, double sr = 48000) {
    for (size_t i = 0; i < x.size(); i += 512) s.feed(&x[i], (int)std::min<size_t>(512, x.size() - i), beat0 + i / sr * s.bpm / 60);
  };
  auto text = [](const std::vector<pr::Note>& v) { std::string t; for (auto& n : v) { char b[48]; std::snprintf(b, sizeof b, "%d@%.2f+%.2f ", n.p, n.s, n.l); t += b; } return t; };
  Voice v;
  for (int p : {57, 60, 64, 62}) v.sing(p, .42, .08);
  for (double sr : {48000.0, 44100.0}) {
    v = Voice(); v.sr = sr;
    for (int p : {57, 60, 64, 62}) v.sing(p, .42, .08);
    pr::Sing s;
    s.clipLen = 8;
    int on = 0, off = 0;
    s.onSound = [&](int, float, bool o) { ++(o ? on : off); };
    s.start(sr);
    s.beginTake();
    run(s, v.x, 0, sr);
    const auto live = s.notes;
    const auto n = s.endTake();
    bool ok = n.size() == 4 && live.size() == 4;
    const int want[] = {57, 60, 64, 62};
    for (int i = 0; ok && i < 4; ++i) ok = n[i].p == want[i] && approx(n[i].s, i) && approx(n[i].l, .75) && live[i].p == want[i] && approx(live[i].s, i);
    check(ok && on == 4 && off == 4, "Sing: four sung notes at " + std::to_string((int)sr) + " Hz: " + text(n));
  }
  auto once = [&](pr::SingOpts o, unsigned mask, int root) {
    pr::Sing s;
    s.o = o; s.clipLen = 8; s.keyMask = mask; s.keyRoot = root;
    s.start(48000);
    s.beginTake();
    Voice w;
    w.sing(61, .5, .3, 0.2);
    run(s, w.x, 0);
    return s.endTake();
  };
  pr::SingOpts o;
  o.key = 1;
  auto n = once(o, 0xAB5, 0);
  check(n.size() == 1 && n[0].p == 62, "Sing: the project's key pulls a C# to a note of C major: " + text(n));
  o.key = 0; o.mode = 1; o.chord = 2; o.bass = true; o.oct = 1;
  n = once(o, 0, 0);
  check(n.size() == 4 && n[0].p == 61 && n[1].p == 73 && n[2].p == 76 && n[3].p == 80, "Sing: a minor chord with its bass, an octave up: " + text(n));
  o = {}; o.minMs = 250;
  { pr::Sing s; s.o = o; s.clipLen = 8; s.start(48000); s.beginTake(); Voice w; w.sing(60, .15, .35); w.sing(64, .5, .3); run(s, w.x, 0); n = s.endTake(); }
  check(n.size() == 1 && n[0].p == 64, "Sing: Min length throws the short blip away: " + text(n));
  o = {}; o.gate = -10;
  check(once(o, 0, 0).empty(), "Sing: under the gate nothing is written");
  {  // the loop comes round: a new part, notes from both rounds
    pr::Sing s; s.clipLen = 4; s.start(48000); s.beginTake();
    Voice a, b; a.sing(60, .8, 1.2); b.rest(1); b.sing(67, .8, .2);
    run(s, a.x, 0); const bool w0 = s.wrapped(); run(s, b.x, 0); const bool w1 = s.wrapped();
    n = s.endTake();
    check(!w0 && w1 && n.size() == 2 && n[0].p == 60 && approx(n[0].s, 0) && n[1].p == 67 && approx(n[1].s, 2), "Sing: the song loops back, both rounds are kept: " + text(n));
  }
  {  // beatbox, Teach, Measure
    pr::Sing s; s.o.mode = 2; s.clipLen = 8; s.start(48000);
    Voice w; w.rest(.1); for (int i = 0; i < 4; ++i) { w.kick(); w.hat(); }
    s.beginTake();
    run(s, w.x, -.2);
    n = s.endTake();
    bool ok = n.size() == 8;
    for (size_t i = 0; ok && i < 8; ++i) ok = n[i].p == (i % 2 ? 42 : 36) && approx(n[i].s, i * .5);
    check(ok, "Sing: beatbox kicks and hats go to their pads: " + text(n));
    int learned = -1;
    s.onTaught = [&](int k) { learned = k; };
    s.teach(1);
    Voice h; h.rest(.1); for (int i = 0; i < 4; ++i) h.hat();
    run(s, h.x, NAN);
    check(learned == 1 && s.o.taught[1] && s.teaching() < 0, "Sing: Teach learns a sound from four hits");
    s.beginTake(); run(s, h.x, -.2); n = s.endTake();
    check(n.size() == 4 && n[0].p == 38, "Sing: the taught sound now plays the snare pad: " + text(n));
    s.measure();
    Voice q; q.rest(1.5);  // about -76 dB below 8 kHz
    run(s, q.x, NAN);
    check(!s.measuring() && s.o.gate >= -66 && s.o.gate <= -58, "Sing: Measure sets the gate just above the room's noise (" + std::to_string(s.o.gate) + " dB)");
  }
}

#include "note_canvas_checks.h"
#include "note_select_checks.h"
#include "note_moves_checks.h"
#include "glide_checks.h"
#include "drum_checks.h"
#include "several_clips_checks.h"
#include "quiet_tools_checks.h"

int main(int argc, char** argv) {
  std::string only, out = "pianoroll-out", songPath = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
  for (int i = 1; i + 1 < argc; i += 2) {
    std::string a = argv[i];
    if (a == "--out") out = argv[i + 1];
    else if (a == "--song") songPath = argv[i + 1];
    else if (a == "--only") only = argv[i + 1];  // canvas, select, glides, drums, several: just the checks of that file (note_canvas_checks.h ...)
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::create_directories(out + "/state");
  for (auto& e : fs::directory_iterator(out + "/state")) fs::remove_all(e.path());
  opsChecks();
  opsChecks10b();
  singChecks();
  laneChecks();

  TestHost host;
  host.dir = out + "/state";
  const int W = 1440, H = 900;
  AppCore app(host, 0, false);
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  double now = 0;
  using clk = std::chrono::steady_clock;
  auto frame = [&](double dt = 1 / 60.0) {
    now += dt;
    if (!app.needsFrame(now)) return false;
    app.draw(surf->getCanvas(), W, H, 1, now);
    return true;
  };
  auto settle = [&](double s = 0.4) { for (double t = 0; t < s; t += 1 / 60.0) frame(); };
  auto shot = [&](const std::string& name) {
    app.draw(surf->getCanvas(), W, H, 1, now, true);
    SkPixmap pm;
    surf->peekPixels(&pm);
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
  };
  // task WLP5c: retina pictures of each step for the side-by-side with the old page
  auto shot2 = [&](const std::string& name) {
    auto s2 = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W * 2, H * 2, SkColorSpace::MakeSRGB()));
    app.draw(s2->getCanvas(), W * 2, H * 2, 2, now, true);
    SkPixmap pm;
    s2->peekPixels(&pm);
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
    app.draw(surf->getCanvas(), W, H, 1, now, true);
  };
  auto press = [&](float x, float y, int button = 0, uint32_t mods = 0, int clicks = 1) {
    app.pointer({PointerEvent::Move, x, y, 0, 1, mods});
    app.pointer({PointerEvent::Down, x, y, button, clicks, mods});
  };
  auto release = [&](float x, float y, int button = 0, uint32_t mods = 0) { app.pointer({PointerEvent::Up, x, y, button, 1, mods}); frame(); };
  auto click = [&](float x, float y, int button = 0, uint32_t mods = 0, int clicks = 1) { press(x, y, button, mods, clicks); release(x, y, button, mods); };
  auto drag = [&](float x0, float y0, float x1, float y1, int button = 0, uint32_t mods = 0) {
    press(x0, y0, button, mods);
    for (int i = 1; i <= 8; ++i) { app.pointer({PointerEvent::Move, x0 + (x1 - x0) * i / 8, y0 + (y1 - y0) * i / 8, button, 1, mods}); frame(); }
    release(x1, y1, button, mods);
  };
  auto key = [&](Key k, uint32_t mods = 0) { app.key({true, false, k, mods}); frame(); };

  settle(0.3);
  check(app.openSong(songPath), "Fractals opens");
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* S = A->song();
  settle(0.5);
  ui::PianoRoll* R = A->pianoRoll();
  check(R && !R->isOpen(), "the piano roll starts closed");
  if (only == "canvas" || only == "select" || only == "glides" || only == "drums") {  // those of note_canvas_checks.h, note_select_checks.h, glide_checks.h, drum_checks.h
    for (const song::Track& t : S->tracks) if (t.name == "Pad") {
      const Rig rig{app, A, S, R, t.clips[0].id, check, frame, settle, shot2, press, release, click, drag, key};
#ifdef GLIDE_BEFORE  // compiled against an earlier version: its pictures
      A->openPianoRoll(rig.id); settle(0.4); glidePictures(rig);
      return 0;
#endif
      if (only == "canvas") noteCanvasChecks(rig); else if (only == "select") noteSelectChecks(rig); else if (only == "drums") drumChecks(rig); else noteGlideChecks(rig);
      break;
    }
    std::printf("%d failed\n", gFails);
    return gFails ? 1 : 0;
  }
  if (only == "quiet") {
    quietToolsChecks(Rig{app, A, S, R, {}, check, frame, settle, shot2, press, release, click, drag, key});
    std::printf("%d failed\n", gFails);
    return gFails ? 1 : 0;
  }
  if (only == "moves") {  // note_moves_checks.h
    for (const song::Track& t : S->tracks) if (t.name == "Pad") { noteMovesChecks(Rig{app, A, S, R, t.clips[0].id, check, frame, settle, shot2, press, release, click, drag, key}); break; }
    std::printf("%d failed\n", gFails);
    return gFails ? 1 : 0;
  }
  if (only == "several") {  // several_clips_checks.h
    severalClipsChecks(Rig{app, A, S, R, {}, check, frame, settle, shot2, press, release, click, drag, key});
    std::printf("%d failed\n", gFails);
    return gFails ? 1 : 0;
  }
  // ---- task WLP5d: the clips at a middle zoom, for the side-by-side with the old page (V.ppb 6, V.x 96, V.y 0)
  {
    ui::ArrView& v = A->view();
    const ui::ArrView keep = v;
    v.ppb = 6; v.x0 = 96; v.y0 = 0;
    A->viewChanged();
    settle(0.3);
    shot2("clips-mid-zoom");
    v.ppb = 24; v.x0 = 128; v.y0 = 0;
    A->viewChanged();
    settle(0.3);
    shot2("clips-close-zoom");
    v = keep;
    A->viewChanged();
    settle(0.2);
  }
  // ---- task WLP5c: the old page's way of opening the note editor inside a clip (picEnter/picFit/picLeave), on a short
  // clip in the middle of the whole song (zoomed out as the song opens)
  {
    int mt = -1, mc = -1;
    double best = 1e9;
    for (int t = 0; t < (int)S->tracks.size(); ++t)
      for (int c = 0; c < (int)S->tracks[t].clips.size(); ++c) {
        const song::Clip& k = S->tracks[t].clips[c];
        if (!k.midi || k.notes.empty() || k.len > 32) continue;
        double d = std::fabs(k.start + k.len / 2 - (A->view().x0 + A->timelineWidth() / 2 / A->view().ppb));
        if (d < best) { best = d; mt = t; mc = c; }
      }
    check(mt >= 0, "the song has a short MIDI clip in the middle of the view");
    if (mt >= 0) {
      A->view().y0 = std::max(0.f, A->rowTop(mt) - 80);
      A->viewChanged();
      settle(0.2);
      const ui::ArrView v0 = A->view();
      const float rowH0 = A->rowHeight(mt);
      const std::string id = S->tracks[mt].clips[mc].id;
      SkRect r = A->timeline()->clipRect(mt, mc), w = A->timeline()->winRect();
      shot2("pic-0-before");
      float x = w.left() + r.centerX(), y = w.top() + r.centerY();
      std::printf("  short clip %s on track %d at %.1f..%.1f, x %.0f y %.0f\n", S->tracks[mt].clips[mc].name.c_str(), mt,
                  S->tracks[mt].clips[mc].start, S->tracks[mt].clips[mc].len, x, y);
      check(!R->inClip, "the window is the standard way to open the notes");
      R->setHost(true);  // used last in the clip: it opens there
      click(x, y);
      click(x, y, 0, 0, 2);
      {  // it zooms there: the clip's rectangle only grows, evenly, and a press lands it at once
        const float w0 = r.width();
        float last = w0, most = 0;
        int frames = 0;
        double worst = 0, sum = 0;
        while (A->picMoving() && frames < 60) {
          const auto t0 = clk::now();
          frame();
          const double ms = std::chrono::duration<double, std::milli>(clk::now() - t0).count();
          worst = std::max(worst, ms); sum += ms;
          if (getenv("TMPMS")) std::printf(" %.0f", ms);
          const SkRect q = A->timeline()->clipRect(mt, mc);
          if (q.width() < last - 1) most = 1e9f;
          most = std::max(most, q.width() - last);
          last = q.width();
          if (++frames == 5 || frames == 9 || frames == 13) shot("pic-move-" + std::to_string(frames));
        }
        std::printf("  zoom into the clip: %d frames, %.0f to %.0f pt, largest step %.0f; %.1f ms a frame, worst %.1f (CPU renderer)\n", frames, w0, last, most, sum / std::max(1, frames), worst);
        check(frames >= 12 && frames <= 20 && most < (last - w0) * 0.4f, "opening zooms to the clip in about a quarter of a second, without a jump");
        check(R->alpha == 1, "then the editor stands there");
      }
      settle(0.3);
      check(R->isOpen() && R->clipId == id && R->inClip, "double-click opens the short clip's notes inside it");
      const song::Clip& k = S->tracks[mt].clips[mc];
      const float cw = float(k.len * A->view().ppb), tw = A->timelineWidth();
      check(cw > tw * 0.88f && cw < tw, "the arrangement zooms so the clip fills the width beside the keys (" + std::to_string(cw / tw) + ")");
      check(A->rowHeight(mt) > rowH0 * 2, "the clip's track grows tall");
      {
        bool lo = false; double la = 0, lb = 0;
        A->loopNow(lo, la, lb);
        check(lo && la == k.start && lb == k.start + k.len, "the loop follows the clip while it is open (picLoop)");
      }
      check(R->fold, "in a clip the notes open folded");
      shot2("pic-0-folded");
      R->setFold(false);
      R->canvas()->fit();
      settle(0.1);
      const SkRect cb = R->clipBox(), aw = A->winRect();
      SkRect cv = R->canvas()->winRect();
      check(cv.bottom() - aw.top() <= cb.bottom() + 1, "the editor stays inside the clip's track (no overlap of the next track)");
      bool vis = true;
      for (const auto& n : R->notes) {
        float ny = R->canvas()->yOf(n.p);
        if (ny < ui::PrCanvas::RUL - 1 || ny + R->canvas()->rowH > R->canvas()->gridBottom() + 1) vis = false;
      }
      check(vis, "every note of the clip is in view");
      check(cv.height() > A->timeline()->bounds().height() * 0.6f, "the editor takes most of the height (" + std::to_string(cv.height() / A->timeline()->bounds().height()) + ")");
      auto inPlace = [&](const song::Clip& k) {  // the notes stand where the clip on its track shows them, in time and in height
        const ui::PrCanvas* C = R->canvas();
        const float gh = C->gridBottom() - ui::PrCanvas::RUL, left = C->winRect().left() - A->timeline()->winRect().left();
        const auto rows = ui::ArrTimeline::noteRows(k.lo, k.hi, 58, 5);  // the clip on a track of the usual height
        float dx = 0, dy = 0;
        for (const auto& n : R->notes) {
          if (n.s < k.off || n.s >= k.off + k.len) continue;
          const SkRect q = C->noteRect(n);
          dx = std::max(dx, std::fabs(left + q.left() - A->timeline()->xOf(k.start + n.s - k.off)));
          dy = std::max(dy, std::fabs((q.centerY() - ui::PrCanvas::RUL) / gh - (rows.top(n.p) + rows.noteH / 2) / 58));
        }
        std::printf("  notes %d..%d, rows of %.1f pt: off by %.2f pt in time, %.3f of the height\n", k.lo, k.hi, C->rowH, dx, dy);
        check(dx < 0.6f && dy < 0.03f, "every note keeps its place in the clip");
      };
      inPlace(k);
      shot2("pic-1-opened");
      {  // Ctrl + wheel over the notes: the arrangement zooms like a picture, the keys and the track with it
        ui::PrCanvas* C = R->canvas();
        const float tall = A->rowHeight(mt), key = C->rowH, px = 300, py = cv.height() * 0.5f;
        const double ppb = A->view().ppb, beat = C->beatAt(px);
        const float pitch = (C->y0 + py - ui::PrCanvas::RUL) / key;
        ScrollEvent e;
        e.x = cv.left() + px; e.y = cv.top() + py; e.dy = 40; e.mods = kPrimary;  // Cmd on the Mac: there Control alone is the key of the other zoom style (ArrangeScreen::zoomBy)
        app.scroll(e);
        settle(0.4);
        const float k = float(A->view().ppb / ppb);
        const SkRect n = C->winRect();
        const float at = (C->y0 + e.y - n.top() - ui::PrCanvas::RUL) / C->rowH;
        check(k > 1.3f && std::fabs(A->rowHeight(mt) / tall / k - 1) < 0.01f && std::fabs(C->rowH / key / k - 1) < 0.01f, "Ctrl + wheel over the notes in a clip: time, track and keys grow together (" + std::to_string(k) + ", " + std::to_string(C->rowH / key) + ")");
        check(std::fabs(C->beatAt(e.x - n.left()) - beat) < 0.05 && std::fabs(at - pitch) < 1.2f, "the note under the pointer stays (" + std::to_string(at - pitch) + " keys)");
        shot2("pic-1b-zoomed");
        e.dy = -40;
        app.scroll(e);
        settle(0.4);
        check(std::fabs(A->view().ppb - ppb) < 0.01 && std::fabs(A->rowHeight(mt) - tall) < 1.5f && std::fabs(C->rowH - key) < 0.05f, "and back out");
        {  // the arrangement's playhead runs through the open editor, stopped too: over the notes, under keys and buttons
          const double was = A->beatNow();
          const SkRect t = A->timeline()->winRect(), q = C->winRect(), bar = R->bar()->winRect();
          auto column = [&](double beat, float x) {  // the pixels around x from the timeline's top to the lower bar's foot
            A->locate(beat); settle(0.1);
            app.draw(surf->getCanvas(), W, H, 1, now, true);
            SkPixmap pm; surf->peekPixels(&pm);
            std::vector<SkColor> o;
            for (int y = (int)t.top() + 1; y < (int)bar.bottom(); ++y) for (int d = -1; d <= 1; ++d) o.push_back(pm.getColor((int)x + d, y));
            return o;
          };
          const float x = std::floor(bar.centerX()) + 7;
          const double at = A->view().x0 + (x - t.left()) / A->view().ppb;
          const int paints = C->paints;
          const std::vector<SkColor> on = column(at, x), off = column(0, x);
          int gaps = 0, over = 0, rows = 0;
          for (size_t i = 0; i + 2 < on.size(); i += 3) {
            const float y = t.top() + 1 + i / 3;
            const bool line = on[i] != off[i] || on[i + 1] != off[i + 1] || on[i + 2] != off[i + 2];
            if (y > bar.top() + 1 && y < bar.bottom() - 1) over += line; else if (y > q.top() && y < q.bottom() && y < bar.top() - 1) { ++rows; gaps += !line; }
          }
          check(rows > 100 && gaps == 0, "stopped, the playhead runs unbroken over the notes (" + std::to_string(gaps) + " gaps in " + std::to_string(rows) + ")");
          check(over == 0, "and under the bar (" + std::to_string(over) + ")");
          A->locate(at); settle(0.1);
          shot2("pic-1a-playhead");
          A->locate(was); settle(0.1);
          std::printf("  %d notes paintings for it\n", C->paints - paints);
        }
        {  // a small window: the X stays in view
          const int w = 820;
          auto s3 = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(w, H, SkColorSpace::MakeSRGB()));
          for (int i = 0; i < 4; ++i) { now += 1 / 60.0; app.draw(s3->getCanvas(), w, H, 1, now, true); }
          const SkRect xp = R->shutPill()->winRect();
          check(R->isOpen() && xp.left() >= A->timeline()->winRect().left() && xp.right() <= w, "in a window " + std::to_string(w) + " points wide the X is in view (" + std::to_string(xp.right()) + ")");
          SkPixmap pm; s3->peekPixels(&pm);
          SkFILEWStream f((out + "/pic-1a-small-window.png").c_str());
          SkPngEncoder::Encode(&f, pm, {});
          for (int i = 0; i < 4; ++i) { now += 1 / 60.0; app.draw(surf->getCanvas(), W, H, 1, now, true); }
        }
        {  // scrolled away, the open editor goes with its clip as one piece, on every side, and comes back as it was
          const ui::ArrView kv = A->view();
          const float ky = C->y0;
          const SkRect t = A->timeline()->winRect(), c0 = C->winRect();
          struct Part { const char* name; ui::View* v; };
          const std::vector<Part> parts{{"notes", C}, {"bar", R->bar()}, {"Window button", R->windowPill()}, {"X", R->shutPill()}};
          auto seen = [&](ui::View* v) { SkRect q = v->winRect(); return q.intersect(R->winArea()); };
          auto lined = [&] { return std::fabs((C->winRect().left() + C->xOf(R->clipOff)) - (t.left() + A->timeline()->xOf(R->clipStart))) < 1.1f; };
          const double wide = t.width() / kv.ppb;
          struct Way { const char* name; double dx; float dy; };
          for (const Way& way : {Way{"left", 1, 0}, Way{"right", -1, 0}, Way{"up", 0, 1}, Way{"down", 0, -1}}) {
            if ((way.dx < 0 && kv.x0 < wide * 2.5) || (way.dy < 0 && kv.y0 < t.height() * 1.2f)) { std::printf("  no room to scroll it out %s\n", way.name); continue; }
            std::vector<SkRect> was;
            bool one = true, line = true, inside = true, moving = false;
            for (int i = 1; i <= 50; ++i) {
              A->view().x0 = kv.x0 + way.dx * wide * 2.5 * i / 50;
              A->view().y0 = std::max(0.f, kv.y0 + way.dy * t.height() * 2 * i / 50);
              A->viewChanged(); frame();
              line = line && lined();
              std::vector<SkRect> now;
              for (auto& p : parts) now.push_back(p.v->winRect());
              if (moving) for (size_t k = 1; k < now.size(); ++k)
                one = one && std::fabs((now[k].left() - was[k].left()) - (now[0].left() - was[0].left())) < 1.1f && std::fabs((now[k].top() - was[k].top()) - (now[0].top() - was[0].top())) < 1.1f;
              if (R->clips) {
                moving = true;
                const SkRect a = R->winArea();
                inside = inside && (a.isEmpty() || (a.left() >= t.left() - R->canvas()->KEYW - 1 && a.right() <= t.right() + 1 && a.top() >= t.top() - 1));
              }
              was = now;
              if (moving && way.dy == 0 && R->winArea().width() > 60 && R->winArea().width() < 500 && i % 4 == 0) shot2(std::string("pic-1a-leaves-") + way.name);
            }
            check(moving && one, std::string("scrolled out ") + way.name + ": keys, notes, the bar, Window and the X move as one piece");
            check(line, std::string("scrolled out ") + way.name + ": the notes stay on the clip");
            check(inside, std::string("scrolled out ") + way.name + ": nothing over the tracks or the ruler");
            for (auto& p : parts) check(!seen(p.v), std::string("scrolled out ") + way.name + ": " + p.name + " gone");
            ui::View* hit = app.ui().viewAt({t.left() + 20, t.centerY()});
            check(hit && hit != C && hit->parent() != R, "the arrangement takes the pointer there");
            shot2(std::string("pic-1a-out-") + way.name);
            A->view() = kv; A->viewChanged(); settle(0.1);
            const SkRect c1 = C->winRect();
            check(!R->clips && R->isOpen() && std::fabs(c1.left() - c0.left()) < 0.6f && std::fabs(c1.top() - c0.top()) < 0.6f && std::fabs(c1.width() - c0.width()) < 0.6f && std::fabs(c1.height() - c0.height()) < 0.6f && std::fabs(C->y0 - ky) < 0.6f,
                  "scrolled back, the editor is as it was (" + std::to_string(C->y0 - ky) + ")");
          }
        }
        {  // zoomed in further: the editor fills its clip down to the devices, the round bars float over it, the X stays in view
          const ui::ArrView kv = A->view();
          const float ky = C->y0, kr = C->rowH;
          e.dy = 40;
          for (int i = 0; i < 6; ++i) {
            app.scroll(e); settle(0.1);
            const SkRect t = A->timeline()->winRect(), q = C->winRect(), cb = R->clipBox().makeOffset(A->winRect().left(), A->winRect().top());
            const SkRect b1 = R->bar()->winRect(), wp = R->shutPill()->winRect();
            check(std::fabs(b1.bottom() - std::min(t.bottom(), cb.bottom())) < 1.1f, "zoomed in, the editor reaches the clip's foot or the devices (" + std::to_string(q.bottom()) + ", " + std::to_string(t.bottom()) + ")");
            check(b1.bottom() <= t.bottom() + 1 && std::fabs(b1.top() - q.bottom()) < 0.6f, "the bar is in view, right under the notes (" + std::to_string(b1.top()) + ".." + std::to_string(b1.bottom()) + ")");
            check(b1.contains(wp) && wp.left() >= t.left() && b1.right() <= t.right() + 1, "the X is in view at the right end of the bar (" + std::to_string(wp.left()) + ", " + std::to_string(wp.top()) + ")");
            ui::View* hit = app.ui().viewAt({b1.left() + 30, b1.centerY()});
            check(hit && hit != C && hit != A->timeline(), "the bar takes the pointer");
            if (i == 2) shot2("pic-1b-zoomed-more");
          }
          {  // the lowest key scrolls out from under the bars
            ScrollEvent d = e; d.mods = 0; d.dy = -100000; 
            C->scroll(d, {300, 200}); frame();
            const float low = C->winRect().top() + C->yOf(0) + C->rowH;
            check(low <= R->bar()->winRect().top() + 1, "the lowest row scrolls clear of the bar (" + std::to_string(low) + ")");
          }
          A->view() = kv; A->viewChanged(); settle(0.2);
          C->y0 = ky; C->rowH = kr; C->invalidate(); settle(0.1);
        }
        {  // small zoom steps, as a trackpad makes, at several interface sizes: no text of the round bars leaves its button
          const ui::ArrView kv = A->view();
          const float kr = C->rowH, ky = C->y0;
          std::string bad;
          auto look = [&] {
            for (auto& bar : R->children()) {
              if (bar->hidden() || bar.get() != R->bar()) continue;
              for (auto& pl : bar->children())
                for (auto& l : pl->children()) {
                  if (pl->hidden() || l->hidden() || l->frame().isEmpty() || !YGNodeHasMeasureFunc(l->node())) continue;  // empty: a name that comes back is laid out with the next frame, and not drawn before
                  const SkRect f = l->frame();
                  const float lo = YGNodeLayoutGetPadding(pl->node(), YGEdgeLeft), hi = pl->bounds().width() - YGNodeLayoutGetPadding(pl->node(), YGEdgeRight);
                  if (f.left() < lo - 2.5f || f.right() > hi + 2.5f) bad += pl->tip.substr(0, 14) + " " + std::to_string(f.left()) + ".." + std::to_string(f.right()) + " of " + std::to_string(pl->bounds().width()) + "; ";
                }
            }
          };
          for (float z : {0.9f, 1.1f, 1.25f, 1.f}) {
            app.ui().setZoom(z);
            for (int i = 0; i < 40 && bad.empty(); ++i) {
              e.dy = i % 20 < 10 ? -7.f : 6.f;
              app.scroll(e);
              frame();
              look();
              if (!bad.empty()) { std::printf("  interface %.2f, step %d: %s\n", z, i, bad.c_str()); shot2("pic-1b-labels"); }
            }
          }
          app.ui().setZoom(1);
          check(bad.empty(), "every text of the round bars stays in its button while zooming, at every interface size");
          A->view() = kv; A->viewChanged(); settle(0.2);
          C->rowH = kr; C->y0 = ky; e.dy = 40;
        }
      }
      {  // Shift-click on other clips, notes and sound: they are drawn behind the notes, where they play
        ui::PrCanvas* C = R->canvas();
        const ui::ArrView keepV = A->view();
        const double ks = k.start, ke = k.start + k.len;
        auto find = [&](bool midi, bool meets, int skip) {
          for (int t = 0; t < (int)S->tracks.size(); ++t)
            for (int c = 0; c < (int)S->tracks[t].clips.size() && t != mt && !S->tracks[t].hidden; ++c) {
              const song::Clip& o = S->tracks[t].clips[c];
              if (o.midi != midi || (midi ? o.notes.empty() : !S->peaks.count(o.buf)) || (o.start < ke - 0.5 && o.start + o.len > ks + 0.5) != meets || o.len < 1) continue;
              if (midi && meets && std::none_of(o.notes.begin(), o.notes.end(), [&](const song::Note& n) { return o.start + n.s < ke && o.start + n.s + n.l > ks; })) continue;
              if (skip-- == 0) return std::pair{t, c};
            }
          return std::pair{-1, -1};
        };
        // scrolls the clip's row into view and gives a free point on it (window), away from the editor and the playhead
        auto spot = [&](int t, int c) {
          for (float up : {280.f, 340.f, 20.f, 200.f}) {
            A->view().y0 = std::max(0.f, A->rowTop(t) - up);
            const song::Clip& o = S->tracks[t].clips[c];
            if (o.start > ke - 0.5 || o.start + o.len < ks + 0.5) A->view().x0 = o.start - 2;
            A->viewChanged();
            settle(0.1);
            const SkRect r = A->timeline()->clipRect(t, c), tw2 = A->timeline()->winRect();
            const float y = tw2.top() + r.centerY() + 4;
            for (float x = std::max(tw2.left() + 80, tw2.left() + r.left() + 25); x < std::min(tw2.right() - 20, tw2.left() + r.right() - 25); x += 40) {
              ui::View* v = app.ui().viewAt({x, y});
              if (v == A->timeline() && std::fabs(x - tw2.left() - A->timeline()->xOf(A->beatNow())) > 12) return SkPoint{x, y};
            }
          }
          return SkPoint{-1, -1};
        };
        // two recordings beside the clip: beats that fade, and a swell that starts before it
        const int steps00 = (int)S->history().undoSteps().size();
        for (int q = 0; q < 2; ++q) {
          std::vector<float> L(48000 * 6);
          for (size_t i = 0; i < L.size(); ++i) {
            const double sec = i / 48000.0, env = q ? 0.5 + 0.5 * std::sin(sec * 2) : std::exp(-6 * std::fmod(sec, 0.8276));
            L[i] = float(0.9 * env * std::sin(sec * 6.28318 * (q ? 220 : 90)));
          }
          std::string err;
          const std::string buf = S->addAudio(L, L, 48000, err);
          S->addAudioTrack((int)S->tracks.size() - 1, q ? "Swell" : "Loop", buf, ks + (q ? -2 : 4), q ? "Swell" : "Loop", "Add audio");
        }
        A->edited(true);
        settle(0.2);
        A->view() = keepV; A->viewChanged();
        C->invalidate(); frame();
        check(C->ghostsDrawn == 0 && C->wavesBehind == 0 && R->behind.empty(), "in the clip nothing is behind the notes at first");
        const std::set<std::string> sel0 = A->sel;
        const int steps0 = (int)S->history().undoSteps().size(), selT = A->selTrack;
        std::string m1, m2, a1, a2;
        auto pick = [&](std::pair<int, int> tc, int clicks = 1) {  // Alt+Shift: behind the notes; on a sound Shift is enough
          if (tc.first < 0) return std::string();
          const std::string pid = S->tracks[tc.first].clips[tc.second].id;
          const SkPoint p = spot(tc.first, tc.second);
          if (p.x() < 0) { std::printf("  no free point on %s\n", pid.c_str()); return std::string(); }
          click(p.x(), p.y(), 0, S->tracks[tc.first].clips[tc.second].midi ? kShift | kAlt : kShift, clicks);
          settle(0.1);
          return pid;
        };
        // the first two with a free point: the bars may cover the rows next to the editor
        std::vector<std::pair<int, int>> open;
        for (int i = 0; open.size() < 2; ++i) {
          const auto tc = find(true, true, i);
          if (tc.first < 0) break;
          if (spot(tc.first, tc.second).x() >= 0) open.push_back(tc);
        }
        open.resize(2, {-1, -1});
        m1 = pick(open[0]);
        check(!m1.empty() && R->isBehind(m1) && C->ghostsDrawn > 0, "Alt+Shift-click on a MIDI clip: its notes are behind these (" + std::to_string(C->ghostsDrawn) + ")");
        check(R->isOpen() && R->clipId == id, "the editor stays on its clip");
        check(A->sel == sel0 && A->selTrack == selT && (int)S->history().undoSteps().size() == steps0, "the selection, the track and the undo list stay as they were");
        const int g1 = C->ghostsDrawn;
        const auto M2 = open[1];
        m2 = pick(M2);
        check(!m2.empty() && R->isBehind(m1) && R->isBehind(m2) && C->ghostsDrawn > g1, "a second one comes along (" + std::to_string(C->ghostsDrawn) + ")");
        a1 = pick(find(false, true, 0));
        A->view() = keepV; A->viewChanged(); settle(0.1);  // the editor was scrolled out of view with its clip
        check(!a1.empty() && R->isBehind(a1) && C->wavesBehind == 1, "Shift-click on an audio clip: its wave is behind the notes");
        a2 = pick(find(false, true, 1), 2);
        shot2("pic-1c-scrolled");
        A->view() = keepV; A->viewChanged(); settle(0.1);
        check(!a2.empty() && R->isBehind(a2) && C->wavesBehind == 2 && R->isOpen() && R->clipId == id, "a second audio clip too, also when the clicks come fast");
        shot2("pic-1c-behind");
        const float gt = C->winRect().left() + C->xOf(R->clipOff), at = A->timeline()->winRect().left() + A->timeline()->xOf(R->clipStart);
        check(std::fabs(gt - at) < 1, "and everything stays lined up with the arrangement");
        const SkPoint hp = spot(M2.first, M2.second);
        const SkRect tw3 = A->timeline()->winRect();
        check(A->timeline()->hintAt({hp.x() - tw3.left(), hp.y() - tw3.top()}).rfind("Shift-click", 0) == 0, "the hint line says what Shift-click does");
        shot2("pic-1d-picked-clip");
        pick(M2);
        check(!R->isBehind(m2) && R->isBehind(m1), "Alt+Shift-click again takes that one away");
        const auto away = find(true, false, 0);
        if (away.first >= 0) {
          const size_t n = R->behind.size();
          pick(away);
          check(R->behind.size() == n, "a clip that plays at another time is not taken (a line says why)");
        }
        A->view() = keepV; A->viewChanged(); settle(0.1);
        // Shift-drag still copies the clip
        {
          const SkPoint p = spot(M2.first, M2.second);
          const size_t n = S->tracks[M2.first].clips.size();
          drag(p.x(), p.y(), p.x() + 120, p.y(), 0, kShift);
          settle(0.1);
          check(S->tracks[M2.first].clips.size() > n && !R->isBehind(m2), "Shift-drag still makes a copy");
          while ((int)S->history().undoSteps().size() > steps0) A->undo();
          settle(0.1);
          check(S->tracks[M2.first].clips.size() == n && R->isOpen() && R->clipId == id, "undo takes it back, the editor stays");
        }
        A->select({sel0.begin(), sel0.end()}, false);
        A->view() = keepV; A->viewChanged();
        R->setFold(true);
        settle(0.1);
        check(C->ghostsDrawn > 0, "Fold keeps the rows of the notes behind");
        R->setFold(false);
        while ((int)S->history().undoSteps().size() > steps00) A->undo();
        settle(0.1);
        // the window: a MIDI clip that was behind the notes gets a ghost tab, the sounds are forgotten (it has its own buttons)
        R->setHost(false);
        settle(0.1);
        check(R->behind == std::set<std::string>{m1} && C->ghostsDrawn > 0 && C->wavesBehind == 0 && !C->waveBtn().isEmpty(), "Window: the clip behind the notes is a ghost tab, the sounds are gone, its own buttons are there");
        R->addTab(m1);
        settle(0.1);
        check(R->behind.empty() && C->ghostsDrawn == 0, "and taken away nothing is behind the notes");
        R->setHost(true);
        settle(0.1);
        check(C->waveBtn().isEmpty(), "back in the clip: no wave button");
        R->close();
        A->openPianoRoll(id);
        settle(0.4);
        A->view() = keepV; A->viewChanged();
        settle(0.2);
      }
      // a click on another MIDI clip edits that one (another short MIDI clip in view)
      std::string other;
      const float yv = A->view().y0;
      for (float d : {0.f, 150.f, -150.f, 300.f, 450.f}) {  // the bars may cover the rows next to the editor
        if (!other.empty()) break;
        A->view().y0 = std::max(0.f, yv + d);
        A->viewChanged();
        settle(0.1);
        cv = R->canvas()->winRect();
        for (int t = 0; t < (int)S->tracks.size() && other.empty(); ++t) {
          for (int c = 0; c < (int)S->tracks[t].clips.size(); ++c) {
            const song::Clip& o = S->tracks[t].clips[c];
            if (o.id == id) continue;
            SkRect orr = A->timeline()->clipRect(t, c);
            if (!o.midi || o.notes.empty() || orr.right() < 80 || orr.left() > tw - 60 || orr.top() < 10 ||
                orr.bottom() > A->timeline()->frame().height() - 10)
              continue;
            float ox = w.left() + std::max(10.f, orr.left()) + 50, oy = w.top() + orr.bottom() - 20;
            auto taken = [&] { return cv.contains(ox, oy) || R->bar()->winRect().contains(ox, oy); };
            for (; taken() && ox < w.left() + std::min(orr.right(), tw) - 34; ox += 20) {}
            if (taken()) continue;
            click(ox, oy);
            other = o.id;
            break;
          }
        }
      }
      settle(0.3);
      check(!other.empty(), "another MIDI clip is in view beside the editor and its bars");
      if (!other.empty()) {
        check(R->isOpen() && R->clipId == other, "a click on another MIDI clip switches the editor to it");
        shot2("pic-2-switched");
      }
      R->close();
      check(A->picMoving(), "closing zooms back out");
      { int n = 0; while (A->picMoving() && n < 60) { frame(); ++n; } check(n >= 12 && n <= 20, "in about a quarter of a second (" + std::to_string(n) + " frames)"); }
      settle(0.1);
      const ui::ArrView& v1 = A->view();
      check(std::fabs(v1.ppb - v0.ppb) < 1e-6 && std::fabs(v1.x0 - v0.x0) < 1e-6 && std::fabs(v1.y0 - v0.y0) < 0.5f,
            "closing puts the arrangement view back as it was (picLeave)");
      check(std::fabs(A->rowHeight(mt) - rowH0) < 0.5f, "closing gives the track its height back");
      {
        bool lo = false; double la = 0, lb = 0;
        A->loopNow(lo, la, lb);
        check(lo == S->loopOn && la == S->loopA, "closing gives the song its own loop back");
      }
      shot2("pic-3-closed");
      {  // what a frame of an ordinary zoom costs in the same place, to compare
        double ms = 0;
        for (int i = 0; i < 16; ++i) {
          ScrollEvent e;
          e.x = x; e.y = y; e.dy = 12; e.mods = kCtrl;
          const auto t0 = clk::now();
          app.scroll(e);
          frame();
          ms += std::chrono::duration<double, std::milli>(clk::now() - t0).count() / 16;
        }
        std::printf("  an ordinary zoom there: %.1f ms a frame\n", ms);
        A->view() = v0; A->viewChanged(); settle(0.1);
      }
      {  // clips with several pitches, narrow and wide: the notes line up too; a press during the zoom ends it at once
        int seen = 0;
        for (auto& t : S->tracks)
          for (auto& c : t.clips) {
            const int span = c.hi - c.lo;
            if (seen > 1 || !c.midi || c.notes.empty() || c.len > 40 || (seen == 0 ? span < 2 || span > 7 : span < 10)) continue;
            const std::string cid = c.id;
            A->openPianoRoll(cid);
            if (seen == 0) { frame(); check(A->picMoving(), "it zooms there"); A->picLand(); check(!A->picMoving() && R->alpha == 1, "a press or a scroll ends the zoom at once"); }
            settle(0.4);
            R->setFold(false); R->canvas()->fit(); settle(0.1);
            int ti, ci;
            if (S->findClip(cid, ti, ci)) inPlace(S->tracks[ti].clips[ci]);
            shot2(seen == 0 ? "pic-4-narrow" : "pic-4-wide");
            if (const ui::ArrView kv = A->view(); kv.y0 > A->timeline()->frame().height() * 1.3f) {  // the other way out: down, behind the devices
              const SkRect t = A->timeline()->winRect(), c0 = R->canvas()->winRect();
              bool one = true, moving = false;
              SkPoint was{0, 0};
              for (int i = 1; i <= 40; ++i) {
                A->view().y0 = kv.y0 - t.height() * 1.3f * i / 40; A->viewChanged(); frame();
                const SkPoint d{R->shutPill()->winRect().left() - R->canvas()->winRect().left(), R->shutPill()->winRect().top() - R->canvas()->winRect().top()};
                if (moving) one = one && SkPoint::Distance(d, was) < 1.1f;
                was = d;
                moving = R->clips;
              }
              check(moving && one && R->canvas()->winRect().top() > t.bottom(), "scrolled out down: the editor and its X go as one piece");
              A->view() = kv; A->viewChanged(); settle(0.1);
              check(!R->clips && std::fabs(R->canvas()->winRect().top() - c0.top()) < 0.6f, "scrolled back up, the editor is where it was");
            } else std::printf("  no room to scroll this one out down\n");
            R->close(); settle(0.4);
            shot2(seen == 0 ? "pic-4-narrow-closed" : "pic-4-wide-closed");
            ++seen;
          }
        check(seen == 2, "the song has clips with few and with many pitches");
      }
    }
  }
  // the Pad's first MIDI clip, double-clicked in the arrangement
  const int pad = S->trackIndex("ubtuq6r6");
  check(pad >= 0 && !S->tracks[pad].clips.empty() && S->tracks[pad].clips[0].midi, "the Pad has a MIDI clip");
  std::string cid = S->tracks[pad].clips[0].id;
  A->view().ppb = 8; A->view().x0 = 0; A->view().y0 = A->rowTop(pad) - 60;
  A->viewChanged();
  settle(0.2);
  // ---- the keyboard piano: plays the selected track with no clip open, in its own window
  {
    using namespace ui::kp;
    Cfg k;
    auto m = keyMap(k, true);
    check(m[37] == 0 && m[27] == 1 && m[14] == 12 && m[25] == 31 && m[26] == kNone, "keyboard: Z = C, S = C#, Q = the C above, A plays nothing");
    k.lock = true; k.root = 9; k.scale = 1;
    m = keyMap(k, true);
    check(m[37] == 9 && m[27] == 11 && m[26] == 7, "scale lock in A minor: Z = A, S = B, A = G");
    m = keyMap(k, false);
    check(m[37] == 9 && m[26] == 14 && m[14] == 19, "QWERTY rows a 4th apart: Z = A, A = D, Q = G");
    k.chord = 0;
    check(chordNotes(k, 60) == std::vector<int>({60, 64, 67}) && chordNotes(k, 62) == std::vector<int>({62, 65, 69}), "chords stay in the key: C E G, D F A");
    k.inversion = 1;
    check(chordNotes(k, 60) == std::vector<int>({64, 67, 72}), "1st inversion");
    k.inversion = 0; k.voicing = 1;
    check(chordNotes(k, 60) == std::vector<int>({52, 60, 67}), "drop 2");

    ui::KeyPiano* K = app.keyPiano();
    A->selectTrack(pad);
    auto keyUp = [&](Key kk, uint8_t pos = 0) { app.key({false, false, kk, 0, pos}); frame(); };
    auto& eng = A->engine();
    check(!K->active() && K->hidden(), "the keyboard piano starts off");
    app.pointer({PointerEvent::Move, 5, 5, 0, 1, 0}); frame();
    // the button: "Second appears" (Ilja, 26 Dec 2026), with real clicks
    {
      ui::KeysPart* P = A->keysPart();
      const SkRect main = P->play->winRect(), room = P->winRect();
      const float px = main.centerX(), y = main.centerY();
      auto shows = [&] { return !P->win->parent()->hidden() && P->win->winRect().width() > 20; };
      check(!main.isEmpty() && !shows() && !P->isOpen() && P->face().width() < main.width() + 3, "at rest there is one button");
      check(A->keysButton() == main, "and it is where the window would go");
      shot2("button-off");
      click(px, y);
      check(K->active() && K->hidden(), "a click: the keys play, no window comes");
      float mid = 0;
      for (int i = 0; i < 5; ++i) { frame(); if (P->out() > 0 && P->out() < 1) mid = P->out(); if (i == 1) shot2("button-slides"); }
      check(mid > 0, "the second button slides out");
      settle(0.3);
      check(shows() && P->out() == 1 && P->win->winRect().left() >= main.right() - 0.5f && P->win->winRect().width() < main.width() && P->win->winRect().right() <= room.right() + 0.5f,
            "the smaller second button stands at its right");
      check(P->play->winRect() == main && P->winRect() == room, "the main button has not moved, nor the room on the bar");
      check(P->play->onFn() && !P->win->onFn(), "the main one is on, the second one off");
      app.pointer({PointerEvent::Move, 5, 5, 0, 1, 0}); settle(6);
      const uint64_t drawn = app.ui().stats().framesDrawn;
      settle(1);
      check(app.ui().stats().framesDrawn - drawn <= 1, "standing there it draws nothing");
      shot2("button-playing");
      const SkRect win = A->keysButton(), wb = P->win->winRect();
      check(approx(win.left(), wb.left(), 1) && approx(win.right(), wb.right(), 1), "the window goes to the second button now");
      click(win.centerX(), win.centerY());
      check(K->active() && !K->hidden() && K->genie()->running() && P->win->onFn(), "the second button: the window comes out of it, with no clip open, and the button is on");
      settle(1);
      check(K->frame().width() > 600, "the window has its size");
      app.pointer({PointerEvent::Move, 5, 5, 0, 1, 0}); settle(0.2);
      shot2("button-window"); shot("button-window-all");
      click(win.centerX(), win.centerY()); settle(1);
      check(K->active() && K->hidden() && shows() && !P->win->onFn(), "again: the window goes, the keys go on playing");
      click(win.centerX(), win.centerY()); settle(1);
      // the window's own Hide
      SkRect hideB = SkRect::MakeEmpty();
      { const SkRect b = K->body()->winRect(); app.pointer({PointerEvent::Move, b.centerX(), b.centerY(), 0, 1, 0}); settle(0.4); }
      for (auto& v : K->head()->children()) if (v->tip.rfind("Hide the window", 0) == 0) hideB = v->winRect();
      click(hideB.centerX(), hideB.centerY()); settle(1);
      check(!hideB.isEmpty() && K->active() && K->hidden() && shows() && !P->win->onFn(), "the window's own close: only the window goes, the second button stays");
      click(win.centerX(), win.centerY()); settle(1);
      click(px, y);
      check(!K->active() && K->hidden() && K->genie()->running() && A->keysButton() == main, "the main button off: the window goes too, into it");
      settle(1);
      check(!shows() && P->out() == 0 && P->face().width() < main.width() + 3, "and the second button is gone");
      // the other ways
      key(Key::M); settle(0.3);
      check(K->active() && shows(), "M: the keys play, the second button is there");
      app.frame().cmds.run("view.keyboard"); settle(0.3);
      check(K->active() && !K->hidden(), "the menu's Keyboard Piano shows the window");
      key(Key::M, kShift); keyUp(Key::M); settle(1);  // M is a note while the keys play (1.862): with Shift it switches them off
      check(!K->active() && K->hidden() && !shows(), "Shift+M: all of it off");
      app.frame().cmds.run("view.keyboard"); settle(0.3);
      check(K->active() && K->play && !K->hidden() && shows(), "Keyboard Piano while the keys do not play: both on");
      app.frame().cmds.run("keyboard.play"); settle(1);
      check(!K->active() && K->hidden() && !shows(), "the command turns both off");
      ui::Tween::instant = true;
      app.frame().cmds.run("keyboard.play"); frame(); frame();
      check(shows() && P->out() == 1, "Fewer animations: the second button is just there");
      app.frame().cmds.run("keyboard.play"); frame(); frame();
      check(!shows() && P->out() == 0, "and just gone");
      ui::Tween::instant = false;
      app.frame().cmds.run("view.keyboard");
      check(K->active() && !K->hidden() && K->genie()->running(), "on again, the window comes");
      app.pointer({PointerEvent::Move, 5, 5, 0, 1, 0});
      settle(0.8);
    }
    check(K->shown01() == 1, "just opened, its buttons show for a moment");
    shot("keys-piano");
    // the row with the buttons comes when the pointer is near, and goes when it leaves; the keys stand still
    {
      auto to = [&](float x, float y) { app.pointer({PointerEvent::Move, x, y, 0, 1, 0}); frame(); };
      auto under = [&](float x, float y) { const ui::View* v = app.ui().viewAt({x, y}); while (v && v != K) v = v->parent(); return v == K; };
      settle(2.5);
      const SkRect k0 = K->body()->winRect(), w = K->winRect();
      check(K->shown01() == 0 && K->head()->hidden(), "the pointer elsewhere: only the keys");
      shot("keys-rest");
      check(!under(w.centerX(), w.top() + 8), "a press where the row was goes to what is behind");
      to(k0.centerX(), k0.top() - 40);
      check(K->shown01() == 0, "not near yet: it stays away");
      to(k0.centerX(), k0.bottom() - 10);
      settle(0.07);
      const float mid = K->shown01();
      check(mid > 0 && mid < 1 && K->body()->winRect() == k0, "it slides, and the keys do not move");
      shot("keys-sliding");
      settle(0.3);
      check(K->shown01() == 1 && !K->head()->hidden() && K->body()->winRect() == k0, "on the keys: the buttons are out, the keys where they were");
      check(under(w.centerX(), w.top() + 8), "and take the pointer");
      check(K->head()->winRect().height() <= 20.5f, "the buttons are 20 points high");
      for (auto& v : K->head()->children()) if (!v->hidden()) check(v->frame().height() <= 20.5f && v->frame().top() >= -.5f, "head: " + v->describe() + " fits its row");
      settle(6);  // the message in the corner has gone
      const uint64_t drawn = app.ui().stats().framesDrawn;
      settle(1);
      check(app.ui().stats().framesDrawn - drawn <= 1, "standing there it draws nothing");
      // a menu keeps it out
      for (auto& v : K->head()->children()) if (v->tip == "Scale settings") { const SkRect b = v->winRect(); click(b.centerX(), b.centerY()); }
      settle(0.2);
      check(app.ui().menuOpen(K), "the scale menu opens");
      to(5, 5); settle(1.2);
      check(K->shown01() == 1, "its menu is open: the buttons stay");
      app.ui().closeLayersAbove(nullptr);
      settle(1);
      check(K->shown01() == 0, "the menu closed: they go");
      // dragging the window
      to(k0.centerX(), k0.bottom() - 10); settle(0.3);
      SkRect g = SkRect::MakeEmpty();
      for (auto& v : K->head()->children()) if (v->tip.rfind("Drag to move", 0) == 0) g = v->winRect();
      press(g.centerX(), g.centerY());
      to(g.centerX() + 3, 3); settle(1);
      check(K->shown01() == 1, "while it is dragged they stay, wherever the pointer is");
      release(g.centerX() + 3, 3);
      K->moveTo(w.left(), w.top(), false);
      to(5, 5); settle(1);
      check(K->shown01() == 0 && K->body()->winRect() == k0, "and go after it");
      const uint64_t idle = app.ui().stats().framesDrawn;
      settle(1);
      check(app.ui().stats().framesDrawn - idle <= 1, "away it draws nothing");
      // the app's window left with the pointer on the keys
      to(k0.centerX(), k0.bottom() - 10); settle(0.3);
      app.pointer({PointerEvent::Leave, 0, 0, 0, 1, 0}); settle(1);
      check(K->shown01() == 0, "the pointer left the app: they go");
      ui::Tween::instant = true;
      to(k0.centerX(), k0.bottom() - 10);
      check(K->shown01() == 1, "Fewer animations: they are just there");
      ui::Tween::instant = false;
    }
    int n0 = eng.notesOn, f0 = eng.notesOff;
    key(Key::Z);
    check(eng.notesOn == n0 + 1 && K->lit() == std::vector<int>({36}), "Z plays C1 on the selected track");
    keyUp(Key::Z);
    check(eng.notesOff == f0 + 1 && K->lit().empty(), "letting go ends it");
    app.key({true, false, Key::A, 0, 14}); frame();  // a French keyboard: the key at Q's place types A
    check(K->lit() == std::vector<int>({48}) && K->keyName(14) == "A", "keys go by their place, the label follows the layout");
    app.key({false, false, Key::A, 0, 14}); frame();
    K->refresh();
    key(Key::Up);
    check(K->octave == 4, "arrow up: an octave higher");
    key(Key::Down);
    n0 = eng.notesOn;
    key(Key::S, kPrimary);
    check(eng.notesOn == n0, "Cmd/Ctrl + a letter stays a shortcut");
    // the mouse
    SkRect b = K->body()->winRect();
    click(b.left() + 5, b.bottom() - 6);
    check(eng.notesOn == n0 + 1 && K->lit().empty(), "a click on a key plays it");
    press(b.left() + 5, b.bottom() - 6);
    for (int i = 1; i <= 6; ++i) { app.pointer({PointerEvent::Move, b.left() + 5 + i * 20.f, b.bottom() - 6, 0, 1, 0}); frame(); }
    release(b.left() + 125, b.bottom() - 6);
    check(eng.notesOn == n0 + 5, "sliding over the keys plays each (" + std::to_string(eng.notesOn - n0) + ")");
    // Caps Lock switches it on too
    app.frame().cmds.run("keyboard.play"); settle(0.1);
    n0 = eng.notesOn;
    key(Key::J); keyUp(Key::J);  // J: a note key that is no shortcut (Z zooms to the selection)
    check(K->hidden() && eng.notesOn == n0, "off: the keys play nothing");
    app.capsLock(true); settle(0.1);
    check(!K->hidden() && K->active() && !K->play, "Caps Lock shows the keyboard piano");
    key(Key::Z);
    check(eng.notesOn == n0 + 1, "and the keys play");
    app.capsLock(false); settle(0.1);
    check(K->hidden() && K->lit().empty(), "Caps Lock off: away again, no note stays");
    app.capsLock(true); K->toggleWindow(); K->toggleWindow(); app.capsLock(false); settle(0.1);
    check(K->hidden() && !K->active(), "also when it was hidden and shown again meanwhile: no window is left that does not play");
    app.frame().cmds.run("view.keyboard"); settle(0.2);
    // move, scale, modes
    { const SkRect b = K->body()->winRect(); app.pointer({PointerEvent::Move, b.centerX(), b.centerY(), 0, 1, 0}); settle(0.4); }
    const SkRect w0 = K->winRect();
    float gx = 0, gy = w0.top() + 15;
    for (auto& v : K->children()[0]->children()) if (v->tip.rfind("Drag to move", 0) == 0) gx = v->winRect().centerX();
    drag(gx, gy, gx - 100, gy - 150);
    check(approx(K->winRect().left(), w0.left() - 100, 1) && approx(K->winRect().top(), w0.top() - 150, 1), "the dots move the window");
    const SkRect w1 = K->winRect();
    drag(w1.right() - 5, w1.bottom() - 5, w1.right() + 95, w1.bottom() + 5);
    check(K->winRect().width() > w1.width() + 60, "the corner makes it bigger");
    K->rows = 3; K->refresh(); settle(0.1); shot("keys-piano-3-rows");
    K->rows = 2; K->cfg.lock = true; K->cfg.root = 9; K->cfg.scale = 1; K->refresh(); settle(0.1); shot("keys-piano-2-rows-scale");
    K->rows = 1; K->mode = 1; K->refresh(); settle(0.1); shot("keys-qwerty");
    K->cfg.lock = false; K->mode = 2; K->refresh(); settle(0.1); shot("keys-pads");
    key(Key::X);
    check(K->lit() == std::vector<int>({37}), "Pads: X plays the second drum pad");
    keyUp(Key::X);
{  // nothing sticks out of the head, whatever the size, the keys and the names of scale and chord
      const ui::kp::Cfg was = K->cfg;
      bool in = true;
      for (int m = 0; m < 3; ++m) for (float u : {22.f, 30.f, 34.f, 40.f}) for (int sc : {-1, 1, 17}) {
        K->mode = m; K->rows = 1;
        K->setUnit(m == 0 ? u : m == 1 ? u * 19 : u * 10);
        K->cfg.lock = sc >= 0; K->cfg.scale = std::max(0, sc); K->cfg.inKey = sc != 17; K->cfg.chord = sc == 17 ? 1 : -1;
        K->refresh(); frame();
        for (auto& v : K->head()->children()) if (!v->hidden() && v->winRect().right() > K->winRect().right() - 4) {
          if (in) std::printf("  mode %d size %.0f scale %d: %s ends at %.0f of %.0f\n", m, u, sc, v->describe().c_str(), v->winRect().right() - K->winRect().left(), K->winRect().width());
          in = false;
        }
      }
      check(in, "the buttons fit into the window at every size");
      K->cfg = was; K->mode = 0; K->setUnit(38); K->mode = 1; K->setUnit(720); K->mode = 2; K->setUnit(330); K->mode = 0;
    }
    // compact: the keys alone, smaller; the same row of buttons when the pointer is near
    auto nearIt = [&] { const SkRect b = K->body()->winRect(); app.pointer({PointerEvent::Move, b.centerX(), b.centerY(), 0, 1, 0}); settle(0.4); };
    auto away = [&] { app.pointer({PointerEvent::Move, 5, 5, 0, 1, 0}); settle(0.9); };
    for (int m = 0; m < 3; ++m) {
      K->mode = m; K->rows = 3; K->compact = true; K->refresh(); settle(0.1);
      const std::string name = m == 0 ? "piano" : m == 1 ? "qwerty" : "pads";
      away();
      shot("keys-compact-" + name);
      const SkRect k = K->body()->frame(), p = K->panel();
      check(approx(p.left(), k.left(), 1) && approx(p.right(), k.right(), 1) && approx(p.top(), k.top(), 1) && approx(p.bottom(), k.bottom(), 1), "compact " + name + ": nothing around the keys");
      nearIt();
      shot("keys-compact-" + name + "-near");
      bool in = K->shown01() == 1;
      int n = 0;
      for (auto& v : K->head()->children()) if (!v->hidden()) { ++n; in &= v->winRect().right() <= K->winRect().right() - 4 && v->winRect().bottom() <= K->body()->winRect().top(); }
      check(in && n >= 8, "compact " + name + ": near it all its buttons are there, above the keys");
    }
    K->mode = 0;
    { const float three = K->body()->winRect().height(); K->rows = 1; K->refresh(); settle(0.1); check(three > K->body()->winRect().height() * 2, "compact keeps the rows"); }
    K->compact = false; K->refresh(); nearIt();
    check(K->settings().find("\"pin\"") == std::string::npos, "there is no pin any more");
    settle(0.1);
    // hidden: it is sucked into its button, and comes out of it again
    {
      const SkRect from = SkRect::MakeXYWH(100, 100, 600, 200), to = SkRect::MakeXYWH(800, 700, 32, 26), up = SkRect::MakeXYWH(800, 10, 32, 20);
      bool same = true, in = true;
      for (float u : {0.f, .5f, 1.f}) for (float v : {0.f, .5f, 1.f}) {
        const SkPoint a = ui::Genie::at(from, to, u, v, 0);
        same &= approx(a.x(), 100 + 600 * u, .5f) && approx(a.y(), 100 + 200 * v, .5f);
        for (const SkRect& b : {to, up}) { const SkPoint z = ui::Genie::at(from, b, u, v, 1); in &= approx(z.x(), b.centerX(), 1) && approx(z.y(), b.centerY(), 1); }
      }
      check(same && in, "the animation starts as the window and ends inside its button, above or below");
      const SkRect kb = A->keysButton();
      check(!kb.isEmpty(), "the transport's keyboard button is found");
      K->hide();
      check(K->hidden() && K->genie() && K->genie()->running(), "hiding starts the animation");
      frame();
      for (int i = 0; i < 5; ++i) { settle(0.09); shot("keys-genie-" + std::to_string(i)); }
      settle(0.6);
      check(!K->genie()->running(), "it ends");
      K->toggleWindow();
      check(!K->hidden() && K->genie()->running() && K->alpha == 0, "showing: it comes out of the button");
      settle(0.2); shot("keys-genie-out");
      settle(0.6);
      check(!K->genie()->running() && K->alpha == 1, "and stands there");
      K->hide(); settle(0.1); K->toggleWindow(); settle(0.1); K->hide(); settle(1);
      check(K->hidden() && !K->genie()->running() && K->alpha == 1, "quick changes of mind leave nothing behind");
      K->toggleWindow(); settle(0.8);
      ui::Tween::instant = true;
      K->hide();
      check(K->hidden() && !K->genie()->running(), "Fewer animations: it is just gone");
      ui::Tween::instant = false;
      K->toggleWindow(); settle(0.8);
    }
    // kept, hidden, off
    K->octave = 5;
    const std::string kept = K->settings();
    K->octave = 3;
    K->apply(kept);
    check(K->octave == 5, "its settings come back");
    K->octave = 3;
    K->hide();
    n0 = eng.notesOn;
    key(Key::Z); keyUp(Key::Z);
    check(K->hidden() && eng.notesOn == n0 + 1, "hidden: the keys keep playing");
    app.frame().cmds.run("view.keyboard");
    check(K->active() && !K->hidden(), "the button shows it again");
    K->setPlay(false);
    key(Key::J); keyUp(Key::J);
    check(eng.notesOn == n0 + 1 && K->hidden(), "switched off: keys are shortcuts again, the window goes");
    K->apply("{\"play\":false,\"window\":true}");
    check(!K->active() && K->hidden(), "kept as a window that does not play: it comes up as not shown");
    K->apply("{\"play\":true,\"window\":true}");
    check(K->active() && !K->hidden(), "kept as both: both");
    K->apply("{\"on\":true,\"power\":true,\"shown\":false,\"pin\":true}");
    check(K->active() && K->hidden(), "settings from before 1.837: on and hidden = it plays, no window");
    K->apply("{\"on\":false,\"power\":true,\"shown\":true}");
    check(!K->active() && K->hidden(), "and off = neither");
    settle(0.2);
  }
  R->setHost(true);
  {
    SkRect r = A->timeline()->clipRect(pad, 0), w = A->timeline()->winRect();
    float x = w.left() + r.left() + 20, y = w.top() + r.centerY();
    click(x, y);
    click(x, y, 0, 0, 2);
  }
  settle(0.3);
  check(R->isOpen() && R->clipId == cid, "double-clicking a MIDI clip opens it in the piano roll");
  // Ilja, 24 Dec 2026: the window is the standard, the editor in the clip comes back when it was used last
  {
    const SkRect cb = R->clipBox(), cwin = R->canvas()->winRect(), aw = A->winRect();
    check(R->inClip && !R->bar()->hidden() && std::fabs(cwin.top() - aw.top() - cb.top()) < 1, "used last in the clip, the note editor opens inside the clip");
    // task WLP5e: the page's Live quantize slider: 100% pulls a note that is off the grid onto it, 0 gives the played timing back,
    // a drag is one undo step
    if (!R->notes.empty()) {
      const double s0 = R->notes[0].s;
      R->notes[0].s = s0 + 0.07;
      R->commit("Nudge for the test");
      const double played0 = R->notes[0].s;
      const size_t u0 = S->history().undoSteps().size();
      R->setLiveQuant(40, false);
      R->setLiveQuant(100, false);
      R->setLiveQuant(100, true);
      const double st = R->snapStep();
      int i0 = -1;
      for (size_t i = 0; i < R->notes.size(); ++i) if (std::fabs(R->notes[i].s - std::round(played0 / st) * st) < 1e-6 && R->notes[i].p == R->notes[0].p) i0 = (int)i;
      check(R->liveQuant == 100 && i0 >= 0, "Live quantize 100%: the nudged note is on the grid");
      check(S->history().undoSteps().size() == u0 + 1, "a Live quantize drag is one undo step");
      R->setLiveQuant(0, true);
      bool back = false;
      for (auto& n : R->notes) if (std::fabs(n.s - played0) < 1e-6) back = true;
      check(R->liveQuant == 0 && back, "Live quantize off: the played timing comes back");
      S->undo(); S->undo(); S->undo();
      R->songChanged();
      settle(0.1);
    }
    shot("pianoroll-opened-in-clip");
    check(R->settingsJson().find("\"opens\":\"clip\"") != std::string::npos, "In clip is remembered");
    const std::string inClip = R->settingsJson();
    R->setHost(false);
    R->applySettings("{\"host\":\"clip\",\"velLane\":false,\"link\":true}");
    check(!R->inClip && R->velLane && !R->link, "settings from before the window became the standard open the window, with its own look");
    R->applySettings(inClip);
    check(R->inClip, "the remembered editor in the clip comes back");
    R->setHost(false);
    check(R->settingsJson().find("\"opens\":\"window\"") != std::string::npos, "Window is remembered");
    R->applySettings(R->settingsJson());
    check(!R->inClip, "the remembered Window host comes back");
    R->link = false; R->velLane = true; R->refreshBar();  // the window host's own defaults for the checks below (In clip turned Link on)
    R->canvas()->fit();
  }
  settle(0.2);
  const size_t n0 = S->clipNotes(cid).size();
  check(n0 > 0 && R->notes.size() == n0, "the piano roll shows the clip's notes (" + std::to_string(n0) + ")");
  ui::PrCanvas* C = R->canvas();
  check(C->notesDrawn > 0, "notes are drawn (" + std::to_string(C->notesDrawn) + ")");
  shot("pianoroll-open");
  auto cw = [&]() { return C->winRect(); };
  auto at = [&](double beat, int pitch) { SkRect w = cw(); return SkPoint{w.left() + C->xOf(beat) + 3, w.top() + C->yOf(pitch) + C->rowH / 2}; };
  // a clean place to edit: two octaves above the clip's notes, in view
  int top = 0;
  for (auto& n : R->notes) top = std::max(top, n.p);
  const int P = std::min(120, top + 12);
  C->y0 = std::max(0.f, (127 - P) * C->rowH - 60);
  C->x0 = R->clipOff - 0.25;
  C->ppb = 40;
  C->invalidate();
  frame();
  const uint64_t seq0 = S->store().seq();

  // ---- Draw tool: click adds a note of the last length on the grid
  R->setTool(ui::PianoRoll::Tool::Draw);
  SkPoint p1 = at(R->clipOff + 1.1, P);
  click(p1.x(), p1.y());
  auto ns = S->clipNotes(cid);
  auto findP = [&](int pitch) { std::vector<pr::Note> r; for (auto& n : S->clipNotes(cid)) if (n.p == pitch) r.push_back(n); return r; };
  auto added = findP(P);
  check(ns.size() == n0 + 1 && added.size() == 1 && approx(added[0].s, R->clipOff + 1.0) && approx(added[0].l, 0.25), "Draw: a click adds a 1/16 note on the grid");
  check(A->engine().notesOn > 0 && A->engine().notesOff > 0, "drawing plays the note (note sound)");
  // the new note follows the pointer until it is released (the old app's Draw)
  SkPoint p2 = at(R->clipOff + 1, P - 2);
  drag(p2.x(), p2.y(), p2.x() + 40, p2.y() - C->rowH);
  auto d2 = findP(P - 1);
  check(d2.size() == 1 && approx(d2[0].s, R->clipOff + 2) && findP(P - 2).empty(), "Draw: dragging moves the note just placed");
  // ---- Select tool: move one beat right and a semitone up
  R->setTool(ui::PianoRoll::Tool::Select);
  SkPoint m0 = at(R->clipOff + 1.0, P);
  drag(m0.x() + 2, m0.y(), m0.x() + 2 + 40, m0.y() - C->rowH);
  auto mv = findP(P + 1);
  check(mv.size() == 1 && approx(mv[0].s, R->clipOff + 2.0) && findP(P).empty(), "Select: dragging moves the note a beat later and a semitone up");
  // Alt-drag copies
  SkPoint m1 = at(R->clipOff + 2.0, P + 1);
  drag(m1.x() + 2, m1.y(), m1.x() + 2 + 80, m1.y(), 0, kAlt);
  check(findP(P + 1).size() == 2, "Alt-drag copies");
  // resize the right edge (a note needs more than 14 points for its edges)
  C->ppb = 80;
  auto lst = findP(P + 1);
  SkRect wr = cw();
  float ex = wr.left() + C->xOf(lst[1].s + lst[1].l) - 2, ey = wr.top() + C->yOf(P + 1) + C->rowH / 2;
  drag(ex, ey, ex + 80, ey);
  C->ppb = 40;
  lst = findP(P + 1);
  check(lst.size() == 2 && approx(lst[1].l, 1.25), "dragging a note's right edge makes it longer (" + std::to_string(lst.size() == 2 ? lst[1].l : 0) + ")");
  // box select (drag on empty space) then Delete
  SkPoint b0 = at(R->clipOff + 0.5, P + 3), b1 = at(R->clipOff + 6, P - 3);
  drag(b0.x(), b0.y(), b1.x(), b1.y());
  check(R->selCount() == 3, "a box selects the three new notes (" + std::to_string(R->selCount()) + ")");
  shot("pianoroll-edited");
  // Cmd+C, Delete, Cmd+V
  key(Key::C, kPrimary);
  key(Key::Delete);
  check(S->clipNotes(cid).size() == n0, "Delete removes the selected notes");
  A->locate(R->clipStart + 4);
  key(Key::V, kPrimary);
  check(S->clipNotes(cid).size() == n0 + 3 && R->selCount() == 3, "Cmd+V pastes them at the playhead, selected");
  key(Key::Up);
  check(findP(P + 2).size() == 2, "Up transposes the selection a semitone");
  key(Key::D, kPrimary);
  check(S->clipNotes(cid).size() == n0 + 6, "Cmd+D duplicates the selection after itself");
  key(Key::Escape);
  check(R->selCount() == 0 && R->isOpen(), "Esc clears the selection first");
  // ---- Erase tool
  R->setTool(ui::PianoRoll::Tool::Erase);
  auto e0 = findP(P + 2);
  SkPoint ep = at(e0[0].s + 0.05, P + 2);
  click(ep.x(), ep.y());
  check(findP(P + 2).size() == e0.size() - 1, "Erase: a click removes the note");
  // ---- Slice tool
  R->setTool(ui::PianoRoll::Tool::Slice);
  {
    auto all = S->clipNotes(cid);
    for (auto& n : all) if (n.p == P) n.l = 1.75;
    S->setClipNotes(cid, all, false, "test notes");
    R->songChanged();
  }
  auto sl = findP(P);
  size_t sl0 = sl.size();
  SkPoint sp = at(sl[0].s + 1.0, P);
  R->opts.sliceGrid = true;
  click(sp.x() - 3, sp.y());
  sl = findP(P);
  check(sl.size() == sl0 + 1 && approx(sl[0].l, 1.0), "Slice to the grid: a click cuts the note at the grid");
  R->opts.sliceGrid = false;
  // ---- Mute tool
  R->setTool(ui::PianoRoll::Tool::Mute);
  SkPoint mp = at(sl[0].s + 0.1, P);
  click(mp.x(), mp.y());
  check(findP(P)[0].m, "Mute: a click mutes the note");
  // ---- velocity lane
  R->setTool(ui::PianoRoll::Tool::Select);
  R->selectAll(false);
  {
    auto vn = findP(P)[1];
    SkRect w = cw();
    float vx = w.left() + C->xOf(vn.s) + 0.5f, vy = w.top() + C->gridBottom() + 5 + (C->velH - 10) * 0.75f;
    click(vx, vy);
    check(approx(findP(P)[1].v, 0.25, 0.03), "the velocity lane sets a note's velocity (" + std::to_string(findP(P)[1].v) + ")");
  }
  // ---- right-click: the notes menu
  {
    size_t layers = app.ui().layers().size();
    SkPoint rp = at(R->clipOff + 7, P);
    click(rp.x(), rp.y(), 1);
    check(app.ui().layers().size() == layers + 1, "right-click opens the notes menu");
    key(Key::Escape);
  }
  // ---- the restored tools (task NTE), on a clean set of notes that is put back afterwards
  {
    using T = ui::PianoRoll::Tool;
    const auto keep = S->clipNotes(cid);
    const auto o0 = R->opts;
    const double z = R->clipOff, ppb0 = C->ppb, x00 = C->x0, snap0 = R->snap;
    const float y00 = C->y0, row0 = C->rowH;
    auto put = [&](std::vector<pr::Note> v) { S->setClipNotes(cid, v, false, "test notes"); R->songChanged(); C->ppb = 80; C->x0 = z - 0.25; C->y0 = y00; C->rowH = row0; R->selectAll(false); frame(); };
    auto now2 = [&] { auto v = S->clipNotes(cid); std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.s != b.s ? a.s < b.s : a.p < b.p; }); return v; };
    auto popups = [&] { return app.ui().layers().size(); };
    R->setSnap(0.25);
    // right-click a note: gone; right-click in a selection of several: the menu
    put({mk(z + 1, 1, P), mk(z + 3, 1, P)});
    R->setTool(T::Select);
    SkPoint a = at(z + 1.2, P);
    size_t l0 = popups();
    click(a.x(), a.y(), 1);
    check(now2().size() == 1 && popups() == l0, "right-click on a note deletes it, no menu");
    put({mk(z + 1, 1, P), mk(z + 3, 1, P)});
    R->selectAll();
    click(a.x(), a.y(), 1);
    check(now2().size() == 2 && popups() == l0 + 1, "right-click in a selection of several opens the notes menu");
    shot("notes-menu");
    key(Key::Escape);
    put({mk(z + 1, 1, P), mk(z + 3, 1, P)});
    SkPoint r0 = at(z + 0.5, P + 2), r1 = at(z + 2.5, P - 2);
    drag(r0.x(), r0.y(), r1.x(), r1.y(), 1);
    check(R->selCount() == 1 && now2().size() == 2, "a right-drag selects with a box");
    // Slice: a slanted line cuts each note where it crosses
    put({mk(z + 1, 2, P + 1), mk(z + 1, 2, P - 1), mk(z + 4, 1, P)});
    R->setTool(T::Slice);
    SkPoint s0 = at(z + 1.5, P + 1), s1 = at(z + 2.5, P - 1);
    press(s0.x(), s0.y() - C->rowH);
    for (int i = 1; i <= 4; ++i) app.pointer({PointerEvent::Move, s0.x() + (s1.x() - s0.x()) * i / 4, s0.y() - C->rowH + (s1.y() + 2 * C->rowH - s0.y()) * i / 4, 0, 1, 0});
    shot("slice-line");
    release(s1.x(), s1.y() + C->rowH);
    {
      auto v = findP(P + 1), w = findP(P - 1);
      check(v.size() == 2 && w.size() == 2 && now2().size() == 5 && v[0].l < w[0].l - 0.2, "Slice: a slanted line cuts each note where it crosses");
    }
    // Shift-drag copies too; Shift-click adds to the selection
    put({mk(z + 1, 1, P), mk(z + 3, 1, P)});
    R->setTool(T::Select);
    a = at(z + 1.2, P);
    drag(a.x(), a.y(), a.x() + 40, a.y(), 0, kShift);
    check(now2().size() == 3, "Shift-drag copies");
    put({mk(z + 1, 1, P), mk(z + 3, 1, P)});
    click(a.x(), a.y());
    SkPoint b = at(z + 3.2, P);
    click(b.x(), b.y(), 0, kShift);
    const int two = R->selCount();
    click(b.x(), b.y(), 0, kShift);
    check(two == 2 && R->selCount() == 1, "Shift-click adds a note to the selection and takes it out again");
    // a note off the grid keeps its offset; Alt moves freely
    put({mk(z + 1.1, 1, P)});
    a = at(z + 1.4, P);
    drag(a.x(), a.y(), a.x() + 40, a.y());
    check(approx(now2()[0].s, z + 1.6), "moving goes in grid steps from where the note was");
    // Smart snap: the step follows the zoom, notes hold to each other
    {
      const auto stepAt = [&](double ppb) { C->ppb = ppb; return R->gridNow(); };
      R->setSmart(true);
      check(R->snapName() == "Smart" && approx(stepAt(80), 0.25) && approx(stepAt(30), 0.5) && approx(stepAt(240), 0.125) && approx(stepAt(480), 1 / 16.0) && approx(stepAt(12), 1), "Smart: the step follows the zoom");
      R->setTriplet(true);
      check(R->smart && R->snapName() == "Smart T" && approx(stepAt(80), 1 / 6.0), "Smart keeps to the zoom in triplets too");
      R->setTriplet(false);
      check(R->smart && approx(R->snap, 0.25), "and back; the note value for quantize stays 1/16");
      put({mk(z + 1, 0.6, P + 2), mk(z + 3, 1, P)});
      a = at(z + 3.3, P);
      const float way = float((1.62 - 3) * 80);
      press(a.x(), a.y());
      app.pointer({PointerEvent::Move, a.x() - 5, a.y(), 0, 1, 0});
      app.pointer({PointerEvent::Move, a.x() + way, a.y(), 0, 1, 0});
      check(C->guide.on && approx(C->guide.at, z + 1.6), "a line shows the note it holds to");
      frame();
      shot("smart-note");
      release(a.x() + way, a.y());
      check(approx(now2()[1].s, z + 1.6) && !C->guide.on, "Smart: a note goes to the end of another one (" + std::to_string(now2()[1].s - z) + ")");
      put({mk(z + 1.1, 1, P)});
      a = at(z + 1.4, P);
      drag(a.x(), a.y(), a.x() + 40, a.y());
      check(approx(now2()[0].s, z + 1.6), "a note beside the grid is offered its own timing");
      put({mk(z + 1.1, 1, P)});
      drag(a.x(), a.y(), a.x() + 32, a.y());
      check(approx(now2()[0].s, z + 1.5), "and the line, whichever is nearer (" + std::to_string(now2()[0].s - z) + ")");
      put({mk(z + 1.1, 1, P)});
      drag(a.x(), a.y(), a.x() + 1, a.y() - 2 * C->rowH);
      check(approx(now2()[0].s, z + 1.1) && now2()[0].p == P + 2, "straight up it keeps its place");
      const std::string kept = R->settingsJson();
      R->setSnap(0.5);
      check(!R->smart && R->snapName() == "1/8", "a note value picked: no longer Smart");
      R->applySettings(kept);
      check(R->smart && R->snapName() == "Smart", "Smart is kept with the settings");
      R->applySettings("{\"snap\":0.5}");
      check(!R->smart && approx(R->snap, 0.5), "a grid picked before Smart was there stays");
      R->setSnap(0.25);
      C->ppb = 80;
    }
    // Erase only selected / Mute only
    put({mk(z + 1, 1, P), mk(z + 3, 1, P)});
    R->setTool(T::Erase);
    R->opts.erase = 2;
    a = at(z + 1.2, P);
    click(a.x(), a.y());
    check(now2().size() == 2, "Erase, only selected notes: an unselected note stays");
    R->selectIdx({0}, false);
    click(a.x(), a.y());
    check(now2().size() == 1, "Erase, only selected notes: a selected note goes");
    put({mk(z + 1, 1, P), mk(z + 1, 1, P + 4), mk(z + 3, 1, P)});
    R->setTool(T::Mute);
    R->opts.muteChord = true;
    click(a.x(), a.y());
    { auto v = now2(); check(v[0].m && v[1].m && !v[2].m, "Mute, whole chord: both notes of the chord"); }
    // Paint with its own step, Draw with a stamp and a fixed velocity
    put({});
    R->setTool(T::Paint);
    R->opts.paintStep = 0.5;
    a = at(z + 1, P); b = at(z + 2.9, P);
    drag(a.x(), a.y(), b.x() - 6, b.y());
    { auto v = now2(); check(v.size() == 4 && approx(v[1].s - v[0].s, 0.5), "Paint: one note per 1/8 (" + std::to_string(v.size()) + ")"); }
    put({});
    R->setTool(T::Draw);
    R->opts.stamp = 1;
    R->opts.velFixed = true;
    R->opts.vel = 0.5;
    click(a.x(), a.y());
    { auto v = now2(); check(v.size() == 3 && v[1].p - v[0].p == 4 && v[2].p - v[0].p == 7 && approx(v[0].v, 0.5), "Draw with the major chord stamp and a fixed velocity"); }
    R->opts = o0;
    // Zoom: a click zooms around the pointer, Alt out again; a box fills the view
    put({mk(z + 1, 1, P), mk(z + 3, 1, P)});
    R->setTool(T::Zoom);
    const double bx = C->beatAt(a.x() - cw().left());
    click(a.x(), a.y());
    check(approx(C->ppb, 80 * R->opts.zoom, 0.5) && approx(C->beatAt(a.x() - cw().left()), bx, 0.02), "Zoom: a click zooms in around the pointer");
    click(a.x(), a.y(), 0, kAlt);
    check(approx(C->ppb, 80, 0.5), "Zoom: Alt-click zooms out");
    a = at(z + 1, P + 3); b = at(z + 3, P - 3);
    drag(a.x(), a.y(), b.x(), b.y());
    check(C->ppb > 200 && approx(C->beatAt(R->canvas()->KEYW), z + 1, 0.1), "Zoom: a box fills the view (" + std::to_string(C->ppb) + ")");
    // Listen: sounds the notes under the pointer, changes nothing
    put({mk(z + 1, 1, P), mk(z + 1, 1, P + 4)});
    R->setTool(T::Listen);
    const auto on0 = A->engine().notesOn, off0 = A->engine().notesOff;
    a = at(z + 1.3, P);
    press(a.x(), a.y());
    const auto on1 = A->engine().notesOn;
    shot("listen");
    release(a.x(), a.y());
    check(on1 == on0 + 2 && A->engine().notesOff >= off0 + 2 && now2().size() == 2, "Listen: hears both notes under the pointer, then stops them");
    // nudge
    put({mk(z + 1.1, 1, P), mk(z + 2.1, 1, P)});
    R->selectAll();
    R->nudgeToGrid(1);
    check(approx(now2()[0].s, z + 1.25) && approx(now2()[1].s, z + 2.25), "to the next grid line: the first note lands on it, the rest keep their distance");
    R->opts.nudgeFine = 3;
    R->nudgeFine(-1);
    check(approx(now2()[0].s, z + 1.25 - 1 / 16.0), "fine nudge: a 1/64 note");
    R->selectIdx({0}, false);
    R->selectSamePitch();
    check(R->selCount() == 2, "Same pitch selects every note of that pitch");
    // ---- the second row: Feel, Chance, Slide, Live quantize, controller lane, heights
    {
      auto btn = [&](const std::string& name) -> ui::View* {  // a button of the open windows or the bar by its text
        ui::View* hit = nullptr;
        std::function<void(ui::View*)> walk = [&](ui::View* v) {
          if (v->hidden() || hit) return;
          if (v->describe() == name && v->winRect().width() > 0 && v->canFocus()) { hit = v; return; }
          for (auto& k : v->children()) walk(k.get());
        };
        for (auto& l : app.ui().layers()) walk(l);
        walk(R);
        return hit;
      };
      auto press1 = [&](const std::string& name) { ui::View* v = btn(name); if (!v) { check(false, "button " + name); return; } R->boxes()->bring(v); frame(); SkRect r = v->winRect(); click(r.centerX(), r.centerY()); frame(); };
      const pr::QOpts q0 = R->q;
      std::vector<pr::Note> steps;
      for (int i = 0; i < 16; ++i) steps.push_back(mk(z + i * 0.25, 0.2, P));
      put(steps);
      press1("Feel");
      check(R->toolWindow(ui::PianoRoll::WFeel) != nullptr, "Feel opens");
      frame();
      const uint64_t undo0 = S->store().seq();
      press1("Swing 8 · 66%");
      double moved = 0;
      { auto v = now2(); for (size_t i = 0; i < v.size(); ++i) moved = std::max(moved, std::fabs(v[i].s - steps[i].s)); }
      check(moved > 0.1 && S->store().seq() > undo0, "a groove moves the off-beat notes (" + std::to_string(moved) + ")");
      shot("feel-groove");
      press1("Revert");
      { auto v = now2(); double d = 0; for (size_t i = 0; i < v.size(); ++i) d = std::max(d, std::fabs(v[i].s - steps[i].s)); check(d < 1e-6, "Revert puts the notes back"); }
      press1("Humanize");
      press1("New variation");
      shot("feel-humanize");
      { auto v = now2(); double d = 0; for (size_t i = 0; i < v.size(); ++i) d = std::max(d, std::fabs(v[i].v - steps[i].v)); check(d > 0.02, "Humanize spreads the velocities"); }
      const int sc0 = R->scale, rt0 = R->root;
      R->root = 9; R->scale = 1;
      for (int i = 0; i < (int)pr::scales().size(); ++i) if (std::string(pr::scales()[i].name) == "Minor" || std::string(pr::scales()[i].name) == "minor") R->scale = i;
      press1("Chords");
      shot("feel-chords");
      put({});
      press1("i  Am");
      { auto v = now2(); check(v.size() == 3 && v[0].p % 12 == 9 && v[1].p - v[0].p == 3 && v[2].p - v[0].p == 7, "Chords: Am goes in at the playhead (" + std::to_string(v.size()) + ")"); }
      R->scale = sc0; R->root = rt0;
      press1("Feel");
      check(!R->toolWindow(ui::PianoRoll::WFeel), "Feel closes");
      // Chance and Slide write the keys the engine reads
      put({mk(z + 1, 1, P)});
      press1("Chance");
      R->selectAll();
      press1("4x");
      { auto v = now2(); check(pr::ratchetOf(v[0]) == 4, "Chance: ratchet 4x is on the note"); }
      { SkRect sl; std::function<void(ui::View*)> walk = [&](ui::View* v) { if (v->describe() == "Slider") sl = v->winRect(); for (auto& k : v->children()) walk(k.get()); }; walk(R->toolWindow(ui::PianoRoll::WChance));
        drag(sl.right() - 8, sl.centerY(), sl.centerX(), sl.centerY());
        check(approx(pr::chanceOf(now2()[0]), 0.5, 0.06), "Chance: the slider sets it (" + std::to_string(pr::chanceOf(now2()[0])) + ")"); }
      shot("chance");
      key(Key::Escape);
      R->openChance();
      if (R->toolWindow(ui::PianoRoll::WChance)) R->openChance();
      R->openSlide();
      frame();
      shot("slide");
      R->openSlide();
      frame();
      // Live quantize: halfway, and back to the played timing at 0
      put({mk(z + 1.1, 1, P), mk(z + 2.06, 1, P + 2)});
      const uint64_t before = S->store().seq();
      R->setLiveQuant(30, false);
      R->setLiveQuant(50, true);
      check(approx(now2()[0].s, z + 1.05, 1e-6) && S->clipValue(cid).get("lq").num() == 50, "Live quantize 50%: halfway to the grid, kept in the clip");
      A->undo();
      frame();
      check(approx(now2()[0].s, z + 1.1, 1e-6) && !S->clipValue(cid).get("lq").isNum() && S->store().seq() != before, "one undo takes the whole slide back");
      R->setLiveQuant(80, true);
      R->setLiveQuant(0, true);
      check(approx(now2()[0].s, z + 1.1, 1e-6), "Live quantize 0%: the played timing");
      // Sing: the window, Listen, Record from a made-up voice, one undo step
      {
        const pr::SingOpts so = R->singOpts;
        const bool loop0 = S->loopOn;
        if (loop0) A->toggleLoop();
        put({mk(z + .5, .25, 40)});
        press1("Sing");
        ui::View* sw = R->toolWindow(ui::PianoRoll::WSing);
        check(sw && R->sing(), "Sing opens its window");
        settle(0.1);
        shot("sing-closed-mic");
        auto& eng = A->engine();
        press1("Listen");
        check(app.ui().layers().size() > 1 && !btn("Listening"), "without a microphone Listen says so and stays off");
        eng.heard.rate = 48000;
        press1("Listen");
        check(btn("Listening") != nullptr, "Listen: the microphone is on");
        auto hearFor = [&](const std::vector<float>& x) {
          for (size_t i = 0; i < x.size(); i += 800) {
            const int k = (int)std::min<size_t>(800, x.size() - i);
            eng.heard.x.insert(eng.heard.x.end(), x.begin() + (long)i, x.begin() + (long)i + k);
            eng.heard.blocks.push_back({k, A->playing() ? A->beatNow() : NAN});
            frame();
          }
        };
        Voice w;
        w.sing(60, .6, 0);
        const int on0 = eng.notesOn, off0 = eng.notesOff;
        const auto before = now2();
        hearFor(w.x);
        shot("sing-listening");
        check(eng.notesOn == on0 + 1 && now2().size() == before.size(), "the track's instrument follows the voice, nothing is written");
        w.x.clear(); w.rest(.3); hearFor(w.x);
        check(eng.notesOff == off0 + 1, "and stops with it");
        const auto undoN = S->history().undoSteps().size();
        press1("● Record");
        check(A->playing() && R->sing()->taking(), "Record starts the song from the clip");
        const double spb = 60 / S->bpm;
        w.x.clear(); w.rest(spb); w.sing(64, spb * .9, spb * .1); w.sing(67, spb * .9, spb * .6);
        hearFor(w.x);
        shot("sing-recording");
        check(R->notes.size() == before.size() + 2 && now2().size() == before.size(), "the notes show in the clip while you sing");
        press1("■ Stop");
        auto v = now2();
        std::string got;
        for (auto& k : v) got += std::to_string(k.p) + "@" + std::to_string(k.s) + " ";
        check(!A->playing() && v.size() == 3 && v[1].p == 64 && approx(v[1].s, z + 1, .26) && v[2].p == 67 && approx(v[2].s - v[1].s, 1, .26), "Stop: the take is in the clip beside the old note: " + got);
        check(S->history().undoSteps().size() == undoN + 1, "the take is one undo step");
        A->undo(); frame();
        check(now2().size() == before.size(), "undo takes the whole take out");
        // Replace, the end of the clip stops it, closing the window mid-take keeps the take
        R->sing()->o.replace = true;
        press1("● Record");
        w.x.clear(); w.rest(spb); w.sing(62, spb * .9, spb * .6);
        hearFor(w.x);
        key(Key::Escape);
        if (R->toolWindow(ui::PianoRoll::WSing)) R->openSing();
        v = now2();
        check(!R->sing() && v.size() == 1 && v[0].p == 62, "Replace clears the clip's notes; closing the window keeps the take (" + std::to_string(v.size()) + ")");
        if (A->playing()) A->stop();
        press1("Sing");
        R->sing()->o.replace = false;
        press1("Drums");
        settle(0.1);
        shot("sing-drums");
        check(R->singOpts.mode == 2 && R->settingsJson().find("\"sing\"") != std::string::npos, "the window's settings are kept");
        press1("Chords");
        shot("sing-chords");
        press1("Listen");
        press1("● Record");
        w.x.clear(); w.rest((R->clipLen + 1) * spb);
        if (w.x.size() < 48000 * 60) { hearFor(w.x); check(!A->playing() && !R->sing()->taking(), "Record stops at the end of the clip"); }
        R->openSing();
        check(!R->sing(), "Sing closes");
        eng.heard = {};
        if (A->playing()) A->stop();
        if (loop0) A->toggleLoop();
        R->singOpts = so;
        R->settingsChanged();
      }
      // the controller lane
      R->setLane("pb");
      frame();
      SkRect w = cw();
      const float ly = w.top() + C->gridBottom() + C->laneH() / 2;
      drag(w.left() + C->xOf(z + 1), ly, w.left() + C->xOf(z + 3), ly - C->laneH() / 2 + 6);
      { auto pts = S->clipValue(cid).get("cc").get("pb"); check(pts.size() > 30 && approx(pts.at(0).get("v").num(), 0.5, 0.05) && approx(pts.at(pts.size() - 1).get("v").num(), 1, 0.05), "the pitch bend lane is drawn into the clip (" + std::to_string(pts.size()) + ")"); }
      shot("lane-pitch-bend");
      drag(w.left() + C->xOf(z + 0.9), ly, w.left() + C->xOf(z + 3.1), ly, 1);
      check(!S->clipValue(cid).get("cc").isObj(), "a right-drag erases the points");
      size_t l1 = popups();
      const SkRect lb = C->viewBtn();
      click(w.left() + lb.centerX(), w.top() + lb.centerY());
      check(popups() == l1 + 1, "the arrow in the lane's name opens the list of controllers");
      shot("lane-menu");
      key(Key::Escape);
      R->setLane("vel");
      // heights
      const float h0 = C->velH;
      drag(w.centerX(), w.top() + C->gridBottom(), w.centerX(), w.top() + C->gridBottom() - 40);
      check(approx(C->velH, h0 + 40, 1.5), "dragging the lane's top edge makes it taller (" + std::to_string(C->velH) + ")");
      C->velH = h0;
      {  // the floating window: its top moves it, its right and bottom edge resize it, a double-click on the top fills the arrangement
        const SkRect w0 = R->winRect(), aw = A->winRect();
        const SkRect pb = R->bar()->winRect(), pill = R->winTab()->winRect();
        check(!R->winTab()->hidden() && pill.right() <= w0.right() && pill.top() >= w0.top() && pb.top() >= w0.top() && pb.bottom() <= C->winRect().top() + 0.5f,
              "the window has its pill in the upper right corner and the islands over the notes");
        check(w0.left() >= aw.left() && w0.right() <= aw.right() && w0.top() >= aw.top() && w0.bottom() <= aw.bottom() && w0.width() < aw.width() - 40,
              "it floats inside the arrangement (" + std::to_string(w0.width()) + " x " + std::to_string(w0.height()) + ")");
        const float gx = w0.left() + 60, gy = w0.top() + 7;  // an empty place of its top: beside an island's name
        drag(gx, gy, gx - 50, gy - 15);
        const SkRect w1 = R->winRect();
        check(approx(w1.left(), w0.left() - 50, 2) && approx(w1.top(), w0.top() - 15, 2) && approx(w1.width(), w0.width(), 1), "dragging its top moves the window (" + std::to_string(w1.left() - w0.left()) + ", " + std::to_string(w1.top() - w0.top()) + ")");
        drag(w1.right() - 2, w1.centerY(), w1.right() - 62, w1.centerY());
        check(approx(R->winRect().width(), w1.width() - 60, 2) && approx(R->winRect().left(), w1.left(), 1), "dragging its right edge makes it narrower");
        drag(w1.centerX(), w1.bottom() - 3, w1.centerX(), w1.bottom() - 43);
        check(approx(R->winRect().height(), w1.height() - 40, 2), "dragging its bottom edge makes it lower");
        const SkRect w2 = R->winRect();
        drag(w2.right() - 4, w2.bottom() - 4, w2.right() + 26, w2.bottom() + 16);
        check(approx(R->winRect().width(), w2.width() + 30, 2) && approx(R->winRect().height(), w2.height() + 20, 2), "the corner resizes both ways");
        check(R->settingsJson().find("\"winW\"") != std::string::npos, "its place is kept in the settings");
        drag(gx - 50, R->winRect().top() + 7, gx - 50, R->winRect().top() - 900);
        check(R->winRect().top() >= A->topRow()->winRect().bottom(), "it cannot go over the song tabs, which hold the app window's buttons");
        {  // anywhere else: over the devices and the Map, and past the edges as far as it can still be taken
          const SkRect all = app.ui().root()->winRect(), a0 = R->winRect();
          drag(a0.left() + 60, a0.top() + 7, a0.left() + 60, a0.top() + 7 + all.bottom() - a0.bottom() - 10);
          const SkRect low = R->winRect();
          check(low.bottom() > A->foot()->winRect().bottom() - 40 && approx(low.height(), a0.height(), 1), "it stands over the devices, the transport bar and the Map");
          const SkPoint over{low.centerX(), low.bottom() - 60};
          const ui::View* hit = app.ui().viewAt(over);
          bool mine = false;
          for (const ui::View* v = hit; v; v = v->parent()) mine |= v == R;
          check(mine, "there the pointer is the window's");
          shot("window-over-devices");
          drag(low.left() + 60, low.top() + 7, low.left() + 60 + all.width(), low.top() + 7);
          check(R->winRect().right() > all.right() + 100 && R->winRect().left() < all.right() - 100, "past the right edge a part of it stays in sight");
          const std::string js = R->settingsJson();
          const SkRect out0 = R->winRect();
          R->applySettings(js);
          settle(0.1);
          check(R->winRect() == out0, "and it comes back there");
          R->setWin(SkRect::MakeXYWH(a0.left(), a0.top(), a0.width(), a0.height()), true);
          settle(0.1);
        }
        {  // the glass: a change behind it takes a new picture, a change in it none
          const bool tex = ui::texturesOn;
          ui::texturesOn = true;
          app.ui().invalidateAll(); settle(0.4);
          const int n0 = R->glassPictures;
          C->invalidate(); settle(0.3);
          check(R->glassPictures == n0, "painting its notes takes no new picture of what is behind");
          A->scrollBy(8, 0); settle(0.3);
          check(R->glassPictures > n0, "the arrangement scrolls behind it: the glass follows");
          const int n1 = R->glassPictures;
          settle(1);
          check(R->glassPictures == n1, "and nothing is painted while nothing changes");
          {  // solid under the notes, glass in the frame; Settings > Look > Theme > Glass windows: the note editor: glass all over
            auto& prefs = app.frame().prefs;
            app.ui().invalidateAll(); settle(0.3);
            shot("window-glass-frame");
            prefs.set("look.theme", frame::Json(std::string("light")));
            settle(0.3);
            shot("window-glass-frame-light");
            prefs.reset("look.theme");
            settle(0.3);
            prefs.set("glass.notes", frame::Json(true));
            check(ui::fullGlass("notes"), "Settings > Look > Theme > Glass windows: the note editor");
            settle(0.3);
            shot("window-glass-full");
            prefs.reset("glass.notes");
            check(!ui::fullGlass("notes"), "off is the standard");
            settle(0.1);
          }
          A->scrollBy(-8, 0); settle(0.3);
          ui::texturesOn = tex;
          app.ui().invalidateAll(); settle(0.1);
        }
        shot("window-moved");
        {  // far out: bars thin out and beats go, never a wall of lines
          const double ppb0 = C->ppb, x00 = C->x0;
          C->ppb = 4.5; C->x0 = -2; C->invalidate(); settle(0.1);
          shot("window-zoomed-out");
          C->ppb = ppb0; C->x0 = x00; C->invalidate(); settle(0.1);
        }
        const SkRect w3 = R->winRect();
        const float fx = w3.left() + 60, fy = w3.top() + 7;
        click(fx, fy);
        click(fx, fy, 0, 0, 2);
        settle(0.1);
        check(R->winFilled() && R->winRect().width() > aw.width() - 20 && R->winRect().bottom() > aw.bottom() - 20 && R->winRect().top() < A->topRow()->winRect().bottom() + 10, "a double-click on its top fills the arrangement");
        shot("window-filled");
        const float fx2 = R->winRect().left() + 60, fy2 = R->winRect().top() + 7;
        click(fx2, fy2);
        click(fx2, fy2, 0, 0, 2);
        settle(0.1);
        check(!R->winFilled() && approx(R->winRect().width(), w3.width(), 1) && approx(R->winRect().top(), w3.top(), 1), "again brings its size and place back");
        R->setWin(SkRect::MakeEmpty(), true);
        settle(0.1);
        check(approx(R->winRect().left(), w0.left(), 1) && approx(R->winRect().width(), w0.width(), 1), "Back to its first place");
      }
      frame();
      // velocity lane: double-click = the default velocity
      put({mk(z + 1, 1, P)});
      { auto v = S->clipNotes(cid); v[0].v = 0.3; S->setClipNotes(cid, v, false, "t"); R->songChanged(); frame(); }
      w = cw();
      const float vx = w.left() + C->xOf(z + 1), vy = w.top() + C->gridBottom() + C->laneH() - 12;
      click(vx, vy);
      click(vx, vy, 0, 0, 2);
      check(approx(now2()[0].v, 0.8), "a double-click in the velocity lane gives the default velocity");
      R->q = q0;
    }
    // the settings come back
    R->opts.erase = 3; R->opts.sliceSel = 2; R->opts.zoom = 2; R->opts.listenVel = !o0.listenVel;
    const std::string js = R->settingsJson();
    R->opts = {};
    R->applySettings(js);
    check(R->opts.erase == 3 && R->opts.sliceSel == 2 && approx(R->opts.zoom, 2) && R->opts.listenVel == !o0.listenVel, "tool settings are remembered");
    // every tool has its own menu
    int menus = 0;
    for (int i = 0; i < ui::PianoRoll::kTools; ++i) { size_t n = popups(); R->toolMenu((T)i, {600, 300}); frame(); menus += popups() == n + 1; if (i == 8) shot("zoom-menu"); key(Key::Escape); }
    check(menus == ui::PianoRoll::kTools, "every tool's settings menu opens");
    R->opts = o0;
    S->setClipNotes(cid, keep, false, "test notes");
    R->songChanged();
    R->setSnap(snap0);
    C->ppb = ppb0; C->x0 = x00; C->y0 = y00; C->rowH = row0;
    R->setTool(T::Select);
    R->selectAll(false);
    frame();
  }
  // ---- quantize: notes off the grid, Q, then Back to played
  {
    auto all = S->clipNotes(cid);
    all.push_back(mk(R->clipOff + 0.27, 0.2, P + 5));
    all.push_back(mk(R->clipOff + 1.53, 0.2, P + 5));
    S->setClipNotes(cid, all, false, "test notes");
    A->edited();
    frame();
    R->selectAll(false);
    std::vector<int> ix;
    for (size_t i = 0; i < R->notes.size(); ++i) if (R->notes[i].p == P + 5) ix.push_back((int)i);
    R->selectIdx(ix, false);
    C->focus();
    key(Key::Q);
    auto qn = findP(P + 5);
    check(qn.size() == 2 && approx(qn[0].s, R->clipOff + 0.25) && approx(qn[1].s, R->clipOff + 1.5), "Q quantizes the selected notes to 1/16" + (qn.size() == 2 ? " (" + std::to_string(qn[0].s - R->clipOff) + ", " + std::to_string(qn[1].s - R->clipOff) + ")" : " n=" + std::to_string(qn.size())));
    {  // the quantize controls in the second row: always there, live, the same thing as the panel
      auto bit = [&](ui::View* bar, const std::string& name) -> ui::View* {
        for (auto& v : bar->children()) if (!v->hidden() && (v->describe() == name || (v->describe() == "Slider" && static_cast<ui::Slider*>(v.get())->name() == name))) return v.get();
        return nullptr;
      };
      ui::View* row = R->bar();
      for (const char* n : {"Quantize", "1/16", "3", "Strength", "Swing", "Advanced"}) check(bit(row, n), std::string("the bar has ") + n);
      for (const char* n : {"Shape", "Feel", "Chance", "Slide", "Generate", "Sing"}) check(bit(R->boxes(), n), std::string("the boxes have ") + n);
      auto* st = static_cast<ui::Slider*>(bit(row, "Strength"));
      auto* sw = static_cast<ui::Slider*>(bit(row, "Swing"));
      if (st && sw) {
        check(approx(st->value(), 1), "Q shows as Strength 100 %");
        const size_t u = S->history().undoSteps().size();
        const SkRect r = st->winRect();
        drag(r.right() - 4, r.centerY(), r.centerX(), r.centerY());
        qn = findP(P + 5);
        check(approx(qn[0].s, R->clipOff + 0.26) && approx(qn[1].s, R->clipOff + 1.515), "the Strength slider in the row: halfway from the played place");
        check(S->history().undoSteps().size() == u + 1, "one drag is one undo step");
        const auto sw0 = R->q.sw;
        sw->setValue(10 / 25.f, true);
        sw->onDone();
        st->setValue(1, true);
        st->onDone();
        check(R->q.sw == 60 && approx(findP(P + 5)[0].s, R->clipOff + 0.3), "Swing 60 % (" + std::to_string(findP(P + 5)[0].s - R->clipOff) + ")");
        sw->setValue((sw0 - 50) / 25.f, true);
        sw->onDone();
        // an edit in between stays: muted notes are not brought back by the next move of a control
        for (auto& n : R->notes) if (n.p == P + 5) n.m = true;
        R->commit("Mute");
        st->setValue(0.5f, true);
        st->onDone();
        check(findP(P + 5)[0].m && approx(findP(P + 5)[0].s, R->clipOff + 0.26), "an edit made in between is kept");
        for (auto& n : R->notes) if (n.p == P + 5) n.m = false;
        R->commit("Mute");
        // Advanced opens the panel with what is set here, and both follow each other
        const SkRect a = bit(row, "Advanced")->winRect();
        click(a.centerX(), a.centerY());
        frame();
        check(R->quantizeWindow(), "Advanced opens the panel");
        R->quant().setStrength(100, true);
        check(approx(st->value(), 1), "the row follows the panel");
        const SkRect a2 = bit(row, "Advanced")->winRect();
        click(a2.centerX(), a2.centerY());
        frame();
        check(!R->quantizeWindow(), "Advanced again closes it");
        qn = findP(P + 5);
        check(approx(qn[0].s, R->clipOff + 0.25) && approx(qn[1].s, R->clipOff + 1.5), "and the notes are on the grid");
      }
      shot2("quantize-row-docked");
      // narrow: the smaller windows go into More, the quantize controls stay
      ui::View* pic = R->bar();
      R->setHost(true);
      settle(0.5);
      const int full = R->bar()->fold();
      shot2("quantize-row-in-clip");
      // (with the strip of the sections over the tracks the clip is lower: Feel then stands in the bar's More)
      check(full <= 1 && bit(pic, "Swing") && bit(pic, "Capture") && (bit(R->boxes(), "Feel") || bit(pic, "More")), "everything fits at 1440 (fold " + std::to_string(full) + ")");
      for (int w : {1000, 800, 640}) {
        auto narrow = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(w, H, SkColorSpace::MakeSRGB()));
        for (int i = 0; i < 24; ++i) app.draw(narrow->getCanvas(), w, H, 1, now += 1 / 60.0, true);
        const SkRect b = pic->winRect();
        bool in = true;
        for (auto& v : pic->children()) if (!v->hidden()) in &= v->winRect().left() >= b.left() && v->winRect().right() <= b.right() + 0.5f;
        check(b.left() >= -0.5f && b.right() <= w + 0.5f && in, std::to_string(w) + " wide: the bar fits (" + std::to_string(b.left()) + " to " + std::to_string(b.right()) + ", fold " + std::to_string(R->bar()->fold()) + ")");
        check(bit(pic, "Quantize") && bit(pic, "Strength") && bit(pic, "Advanced") && bit(pic, "More"), "the quantize controls stay, the rest is in More");
        if (w == 1000) {
          SkPixmap pm;
          narrow->peekPixels(&pm);
          SkFILEWStream f((out + "/quantize-row-narrow.png").c_str());
          SkPngEncoder::Encode(&f, pm, {});
        }
      }
      for (int i = 0; i < 24; ++i) app.draw(surf->getCanvas(), W, H, 1, now += 1 / 60.0, true);
      check(R->bar()->fold() == full, "wide again: all back");
      R->setHost(false);
      settle(0.3);
      R->link = false;
      R->canvas()->fit();
      R->selectIdx(ix, false);
      C->focus();
    }
    // Shift+Q: the Quantize panel, live
    size_t layers = app.ui().layers().size();
    key(Key::Q, kShift);
    check(R->quantizeWindow() && app.ui().layers().size() == layers + 1, "Shift+Q opens the Quantize panel");
    shot("pianoroll-quantize-window");
    auto find = [&](const std::string& name) -> ui::View* {
      ui::View* hit = nullptr;
      std::function<void(ui::View*)> walk = [&](ui::View* v) {
        if (hit || v->hidden()) return;
        if (v->canFocus() && (v->describe() == name || (v->describe() == "Slider" && static_cast<ui::Slider*>(v)->name() == name))) { hit = v; return; }
        for (auto& k : v->children()) walk(k.get());
      };
      if (R->quantizeWindow()) walk(R->quantizeWindow());
      return hit;
    };
    auto slide = [&](const char* name, float v, bool done = true) {
      auto* sl = static_cast<ui::Slider*>(find(name));
      if (!sl) { check(false, std::string("slider ") + name); return; }
      sl->setValue(v, true);
      if (done && sl->onDone) sl->onDone();
      frame();
    };
    auto tap = [&](const char* name) { ui::View* v = find(name); if (!v) { check(false, std::string("button ") + name); return; } const SkRect r = v->winRect(); click(r.centerX(), r.centerY()); frame(); };
    auto starts = [&] { auto v = findP(P + 5); return v.size() == 2 ? std::pair(v[0].s - R->clipOff, v[1].s - R->clipOff) : std::pair(-1.0, -1.0); };
    const size_t u0 = S->history().undoSteps().size();
    slide("Strength", 0.2f, false);
    slide("Strength", 0.5f);
    check(approx(starts().first, 0.26) && approx(starts().second, 1.515), "Strength 50 %: halfway from the played place, heard at once");
    check(S->history().undoSteps().size() == u0 + 1, "one move of a slider is one undo step");
    slide("Strength", 0);
    check(approx(starts().first, 0.27) && approx(starts().second, 1.53), "Strength 0 %: as played");
    tap("1/4");
    check(approx(starts().first, 0.135) || approx(starts().first, 0), "a grid button turns the strength on (" + std::to_string(starts().first) + ")");
    slide("Strength", 1);
    check(approx(starts().first, 0) && approx(starts().second, 2), "1/4 at 100 %");
    slide("Length", (50 - 10) / 190.f);
    check(approx(findP(P + 5)[0].l, 0.1, 1e-3), "Length 50 % halves the notes");
    shot("quantize-panel-used");
    tap("Revert");
    check(approx(starts().first, 0.25) && approx(starts().second, 1.5) && approx(findP(P + 5)[0].l, 0.2, 1e-3), "Revert: as it was when the panel opened");
    {
      std::vector<int> k;
      for (size_t i = 0; i < R->notes.size(); ++i) if (R->notes[i].p == P + 5) k.push_back((int)i);
      const auto keep = R->notes;
      R->selectIdx({k[0]}, false);
      frame();
      check(ui::View::alive(R->quantizeWindow()) && keep.size() == R->notes.size() && approx(starts().second, 1.5), "another selection changes no note by itself");
      tap("A");
      check(!R->qSlots[0].empty() && R->settingsJson().find("quantSlots") != std::string::npos, "A keeps the settings");
      R->qSlots[0].clear();
      R->selectIdx(k, false);
    }
    {  // the pictures: a played bass line, 60 % of the way to a swung grid; in the clip and docked
      const auto song0 = S->clipNotes(cid);
      std::vector<pr::Note> ns;
      const int ps[] = {48, 48, 55, 51, 48, 58, 55, 51, 48, 48, 60, 55, 53, 51, 48, 46};
      const double off[] = {.03, -.05, .07, .02, -.06, .05, .08, -.03, .02, .06, -.07, .04, .05, -.04, .06, .03};
      for (int i = 0; i < 16; ++i) ns.push_back(mk(R->clipOff + std::max(0.0, i * 0.25 + off[i]), 0.13 + 0.05 * (i % 3), ps[i], 0.5 + 0.06 * ((i * 5) % 8)));
      S->setClipNotes(cid, ns, false, "test notes");
      A->edited();
      R->songChanged();
      R->selectAll(false);
      const auto q0 = R->q;
      tap("1/16");
      slide("Swing", 10 / 25.f);
      slide("Strength", 0.6f);
      slide("Leave close notes", 20 / 90.f);
      settle(0.3);
      shot("quantize-panel-docked");
      const size_t closed = app.ui().layers().size();
      R->openQuantize();
      check(app.ui().layers().size() == closed - 1, "its button closes it again");
      R->setHost(true);
      settle(0.5);
      R->openQuantize();
      settle(0.3);
      shot2("quantize-panel-in-clip");
      R->openQuantize();
      R->setHost(false);
      settle(0.3);
      R->link = false;
      R->q = q0;
      S->setClipNotes(cid, song0, false, "test notes");
      A->edited();
      R->songChanged();
      R->canvas()->fit();
      std::vector<int> k;
      for (size_t i = 0; i < R->notes.size(); ++i) if (R->notes[i].p == P + 5) k.push_back((int)i);
      R->selectIdx(k, false);
      R->openQuantize();
      frame();
    }
    R->q.g = 0;
    R->backToPlayed();
    qn = findP(P + 5);
    check(approx(qn[0].s, R->clipOff + 0.27) && approx(qn[1].s, R->clipOff + 1.53), "Back to played timing puts them back");
    app.ui().closeLayer(R->quantizeWindow());
    R->quantizeWindowClosed();
    frame();
  }
  // ---- keyboard piano: A plays C, scale lock + chords play a chord of the key
  {
    R->keysOn = true;
    R->refreshBar();
    C->focus();
    int on0 = A->engine().notesOn, off0 = A->engine().notesOff;
    app.key({true, false, Key::A, 0});
    check(A->engine().notesOn == on0 + 1 && R->heldPitches().size() == 1 && R->heldPitches()[0] == 60, "Keys: A plays C3 on the track");
    app.key({false, false, Key::A, 0});
    check(A->engine().notesOff == off0 + 1 && R->heldPitches().empty(), "releasing the key stops it");
    R->root = 0; R->scale = 1; R->scaleLock = true; R->chords = true;
    app.key({true, false, Key::W, 0});  // C#: locked to the key -> C, as a chord C E G
    std::vector<int> h = R->heldPitches();
    check(h.size() == 3 && h[0] == 60 && h[1] == 64 && h[2] == 67, "scale lock + chords: W plays the C major chord");
    shot("pianoroll-keys-scale");
    app.key({false, false, Key::W, 0});
    R->keysOn = false; R->chords = false; R->scaleLock = false;
    R->refreshBar();
  }
  // ---- the chord lane: chords from this clip, drawn, right-click menu, fit; Chord Match on the keyboard piano
  {
    int found = R->chordsFromClip();
    frame();
    check(found > 0 && !S->chords().empty() && R->lane.size() == S->chords().size(), "Chords from this clip fills the chord lane (" + std::to_string(found) + ")");
    check(C->chordsDrawn > 0, "the chord lane draws its chords (" + std::to_string(C->chordsDrawn) + ")");
    shot("pianoroll-chord-lane");
    size_t layers = app.ui().layers().size();
    SkRect cr = C->winRect();
    float cy = cr.top() + (ui::PrCanvas::LOOPB + ui::PrCanvas::RUL) / 2;
    click(cr.left() + R->canvas()->KEYW + 30, cy, 1);
    check(app.ui().layers().size() == layers + 1, "right-click on the chord lane opens its menu");
    key(Key::Escape);
    int on0 = A->engine().notesOn;
    int shown = 0;
    while (shown + 1 < (int)R->lane.size() && C->chordRect(shown).isEmpty()) ++shown;
    click(cr.left() + C->chordRect(shown).centerX(), cy);
    check(A->engine().notesOn >= on0 + 3, "clicking a chord in the lane plays it");
    R->selectAll(false);
    R->fitToLane();
    bool allFit = true;
    for (const auto& n : R->notes) {
      const auto* k = pr::chordAt(R->lane, n.s + R->songOff());
      if (!k) continue;
      int pc = ((n.p - k->r) % 12 + 12) % 12;
      const auto& iv = pr::chordQ(k->q).iv;
      if (std::find(iv.begin(), iv.end(), pc) == iv.end()) allFit = false;
    }
    check(allFit, "Fit to the chord lane: every note under a chord is a chord tone");
    A->undo();  // the notes as they were for the checks below
    frame();
    R->keysOn = true; R->chordMatch = true; R->chordSet = 0; R->root = 0; R->scale = 1; R->octave = 5;
    R->refreshBar();
    C->focus();
    app.key({true, false, Key::A, 0});
    check(R->heldPitches() == std::vector<int>({48, 52, 55}), "Chord Match: A plays the set's first chord (C)");
    app.key({false, false, Key::A, 0});
    app.key({true, false, Key::S, 0});
    check(R->heldPitches() == std::vector<int>({55, 59, 62}), "Chord Match: S plays the second (G)");
    app.key({false, false, Key::S, 0});
    app.key({true, false, Key::E, 0});
    check(R->heldPitches() == std::vector<int>({69}), "Chord Match: E plays the second easy note over G (A)");
    app.key({false, false, Key::E, 0});
    check(R->heldPitches().empty(), "Chord Match: releasing stops the notes");
    R->keysOn = false; R->chordMatch = false; R->scale = 0;
    R->refreshBar();
  }
  // ---- slide and pressure, ghost notes, Export MIDI
  {
    R->selectAll(false);
    std::vector<int> ix;
    for (size_t i = 0; i < R->notes.size(); ++i) if (R->notes[i].p == P + 5) ix.push_back((int)i);
    R->selectIdx(ix, false);
    R->setSlide(R->selected(), 2);
    R->commit("Note slide");
    auto sn = findP(P + 5);
    check(sn.size() == 2 && sn[0].raw.get("nex").get("ps").size() == 3, "a slide is stored in the page's n.nex.ps");
    // Shift-drag with the Velocity tool draws a slide
    R->setTool(ui::PianoRoll::Tool::Velocity);
    // the note is in the top row, half under the ruler when the window is a point or two lower (the transport bar's height
    // goes with what it holds): four rows of room above it for a drag of three
    C->y0 = std::max(0.f, C->y0 - C->rowH * 4);
    C->invalidate();
    frame();
    SkPoint sp0 = at(sn[1].s + 0.05, P + 5);
    drag(sp0.x(), sp0.y(), sp0.x(), sp0.y() - C->rowH * 3, 0, kShift);
    auto sn2 = findP(P + 5);
    double last = sn2[1].raw.get("nex").get("ps").at(2).at(1).num();
    check(approx(last, 3, 0.26), "Shift-drag with the Velocity tool draws a slide of 3 semitones (" + std::to_string(last) + ")");
    R->clearExpr(R->selected());
    R->commit("Clear slide and pressure");
    check(!findP(P + 5)[0].raw.get("nex").isObj(), "Clear slide and pressure");
    R->setTool(ui::PianoRoll::Tool::Select);
    // ghost notes: the Bass track behind the Pad
    for (auto& t : S->tracks)
      if (t.id != R->trackId && R->ghostTracks.empty())
        for (auto& gc : t.clips) if (gc.midi && !gc.notes.empty() && gc.start < R->clipStart + R->clipLen && gc.start + gc.len > R->clipStart) { R->ghostTracks.insert(t.id); break; }
    C->fit();
    C->invalidate();
    frame();
    check(C->ghostsDrawn > 0, "ghost notes of another track are drawn (" + (R->ghostTracks.empty() ? std::string("none found") : *R->ghostTracks.begin()) + ", " + std::to_string(C->ghostsDrawn) + ")");
    shot("pianoroll-ghosts");
    R->ghostTracks.clear();
    // Export MIDI: the song, read back
    std::string mid = pr::midiFile(*S, {});
    double bpm = 0;
    auto rn = pr::readMidi(mid, &bpm);
    size_t want = 0;
    for (auto& t : S->tracks) for (auto& c : t.clips) if (c.midi && !c.mute) for (auto& n : S->clipNotes(c.id)) if (!n.m && std::min(n.s + n.l, c.off + c.len) > std::max(n.s, c.off)) ++want;
    check(!mid.empty() && rn.size() == want && approx(bpm, S->bpm, 0.01), "Export MIDI: every note comes back from the file (" + std::to_string(rn.size()) + " of " + std::to_string(want) + ")");
    auto one = pr::readMidi(pr::midiFile(*S, {cid}));
    auto cn = S->clipNotes(cid);
    size_t w1 = 0;
    double first = 1e9;
    for (auto& n : cn) if (!n.m && n.s < R->clipOff + R->clipLen && n.s + n.l > R->clipOff) { ++w1; first = std::min(first, R->clipStart + std::max(n.s, R->clipOff) - R->clipOff); }
    double got = 1e9;
    for (auto& n : one) got = std::min(got, n.beat);
    check(one.size() == w1 && approx(got, first, 1e-3), "Export MIDI of one clip: its notes at song beats (" + std::to_string(one.size()) + " of " + std::to_string(w1) + ")");
  }
  // ---- a tool button's right-click opens its menu
  {
    size_t layers = app.ui().layers().size();
    SkRect tb = R->toolButton(ui::PianoRoll::Tool::Slice)->winRect();
    click(tb.centerX(), tb.centerY(), 1);
    check(app.ui().layers().size() == layers + 1, "right-click on the Slice button opens its menu");
    key(Key::Escape);
  }
  // ---- Link: the piano roll's time follows the arrangement (a song beat sits at the same x in both)
  {
    R->link = true;
    R->syncFromArrange();
    frame();
    double sb = R->clipStart + 2;  // a song beat inside the clip
    float xa = A->timeline()->winRect().left() + A->timeline()->xOf(sb);
    float xp = C->winRect().left() + C->xOf(sb - R->clipStart + R->clipOff);
    check(std::fabs(xa - xp) < 0.5f, "Link: a beat is at the same x in the arrangement and the piano roll");
    ScrollEvent z;
    SkRect w = cw();
    z.x = w.centerX(); z.y = w.centerY(); z.dy = 40; z.mods = kPrimary;
    double ppbA = A->view().ppb;
    app.scroll(z);
    frame();
    check(A->view().ppb > ppbA * 1.2 && std::fabs(A->view().ppb - C->ppb) < 1e-9, "Link: zooming the piano roll zooms the arrangement too");
    R->link = false;
    R->refreshBar();
  }
  // ---- Capture: play on the keyboard piano, then Capture makes a new clip with those notes
  {
    R->keysOn = true;
    R->played.clear();
    C->focus();
    for (Key k : {Key::A, Key::D, Key::G}) {
      app.key({true, false, k, 0});
      for (int i = 0; i < 12; ++i) frame();
      app.key({false, false, k, 0});
      for (int i = 0; i < 6; ++i) frame();
    }
    R->keysOn = false;
    check(R->played.size() == 3, "the keyboard piano's notes are remembered for Capture (" + std::to_string(R->played.size()) + ")");
    size_t clips0 = S->tracks[pad].clips.size();
    std::string capId = R->capture();
    frame();
    auto cn = capId.empty() ? std::vector<pr::Note>() : S->clipNotes(capId);
    check(!capId.empty() && S->tracks[pad].clips.size() == clips0 + 1 && cn.size() == 3 && cn[0].p == 60 && cn[1].p == 64 && cn[2].p == 67,
          "Capture: a new clip with the three played notes (C E G)");
    check(cn.size() == 3 && approx(cn[1].s - cn[0].s, 0.3 * S->bpm / 60, 0.05), "Capture keeps the played timing (0.3 s apart)");
    check(R->isOpen() && R->clipId == capId, "the captured clip opens in the piano roll");
    A->openPianoRoll(cid);
    frame();
  }
  // ---- undo all of it: the clip as opened
  int steps = 0;
  while (S->store().seq() > seq0 && S->canUndo() && steps < 200) { A->undo(); ++steps; }
  frame();
  check(S->clipNotes(cid).size() == n0 && R->notes.size() == n0, "undoing every step (" + std::to_string(steps) + ") gives the clip as opened");
  // ---- a new MIDI clip from the track menu's command, drawn into, saved and reopened
  std::string nid = S->addMidiClip(pad, 200, 4);
  A->edited();
  check(!nid.empty() && A->openPianoRoll(nid) && R->notes.empty(), "a new empty MIDI clip opens in the piano roll");
  frame();
  R->setTool(ui::PianoRoll::Tool::Draw);
  C->fit();
  C->invalidate();
  frame();
  SkPoint np = at(0.5, 60);
  if (C->yOf(60) < ui::PrCanvas::RUL || C->yOf(60) > C->gridBottom()) { C->y0 = (127 - 60) * C->rowH - 80; frame(); np = at(0.5, 60); }
  click(np.x(), np.y());
  check(S->clipNotes(nid).size() == 1, "drawing into the new clip");
  std::string saved = out + "/state/pr-test.421", err;
  check(S->save(saved, err), "the song saves (" + err + ")");
  {
    song::Song s2;
    std::string e2;
    check(s2.open(saved, e2), "the saved song reopens");
    auto a = S->clipNotes(cid), b = s2.clipNotes(cid);
    bool same = a.size() == b.size();
    for (size_t i = 0; same && i < a.size(); ++i) same = approx(a[i].s, b[i].s) && approx(a[i].l, b[i].l) && a[i].p == b[i].p && approx(a[i].v, b[i].v, 1e-3);
    check(same && s2.clipNotes(nid).size() == 1, "the notes come back the same after save and open");
  }
  // ---- cost: a full redraw with the piano roll open, and a playing frame
  A->openPianoRoll(cid);
  C->fit();
  settle(0.2);
  double best = 1e9;
  for (int i = 0; i < 5; ++i) {
    auto t0 = clk::now();
    app.draw(surf->getCanvas(), W, H, 1, now, true);
    best = std::min(best, std::chrono::duration<double, std::milli>(clk::now() - t0).count());
  }
  app.key({true, false, Key::Space, 0});
  int paints0 = C->paints, px0 = C->playPx(), moves = 0;
  std::vector<double> share, ms;
  for (int i = 0; i < 120; ++i) {
    auto t0 = clk::now();
    bool drawn = frame();
    if (C->playPx() != px0) { px0 = C->playPx(); ++moves; }
    if (drawn) { ms.push_back(std::chrono::duration<double, std::milli>(clk::now() - t0).count()); share.push_back(app.ui().stats().dirtyShare); }
  }
  app.key({true, false, Key::Space, 0});
  std::sort(share.begin(), share.end());
  std::sort(ms.begin(), ms.end());
  double shareMed = share.empty() ? 1 : share[share.size() / 2], msMed = ms.empty() ? 0 : ms[ms.size() / 2];
  check(shareMed < 0.06, "playing with the piano roll open redraws a small share of the window (median " + std::to_string(shareMed) + ")");
  // task SPB: the playhead is an overlay: it moves, and the notes under it are not painted again
  check(moves > 10 && C->paints - paints0 <= 2, "the piano roll's playhead moves (" + std::to_string(moves) + " times) and repaints no notes (" +
        std::to_string(C->paints - paints0) + " paints)");
  shot("pianoroll-playing");
  key(Key::Escape);
  key(Key::Escape);
  check(!R->isOpen(), "Esc closes the piano roll");

  // ================================================================ stage 10b
  {
    auto runItem = [&](std::vector<ui::MenuItem>& items, const std::string& label, const std::string& kid = "") {
      for (auto& m : items)
        if (m.label.rfind(label, 0) == 0) {
          if (kid.empty()) { if (m.run) { m.run(); return true; } return false; }
          for (auto& k : m.kids) if (k.label.rfind(kid, 0) == 0 && k.run) { k.run(); return true; }
        }
      return false;
    };
    // ---- pressure: Velocity tool, Alt-drag across a note
    A->view().ppb = 8; A->view().x0 = 0; A->view().y0 = A->rowTop(pad) - 60; A->viewChanged();
    check(A->openPianoRoll(cid), "the Pad clip opens again");
    settle(0.2);
    int li = 0;
    for (size_t i = 0; i < R->notes.size(); ++i) if (R->notes[i].l > R->notes[li].l) li = (int)i;
    const pr::Note ln = R->notes[li];
    C->ppb = 40; C->x0 = ln.s - 0.5; C->y0 = std::max(0.f, (127 - ln.p) * C->rowH - 80); C->invalidate(); frame();
    R->setTool(ui::PianoRoll::Tool::Velocity);
    {
      SkRect nr = C->noteRect(ln), w = C->winRect();
      float y = w.top() + nr.centerY();
      press(w.left() + nr.left() + 2, y, 0, kAlt);
      for (int i = 1; i <= 10; ++i) { app.pointer({PointerEvent::Move, w.left() + nr.left() + 2 + (nr.width() - 4) * i / 10, y + 25 - 5.f * i, 0, 1, kAlt}); frame(); }
      release(w.left() + nr.right() - 2, y - 25, 0, kAlt);
    }
    bool hasPP = false;
    for (auto& n : S->clipNotes(cid)) if (n.p == ln.p && approx(n.s, ln.s) && n.raw.get("nex").get("pp").size() >= 2) hasPP = true;
    check(hasPP, "Alt-drag with the Velocity tool draws the note's pressure curve (nex.pp)");
    shot("pianoroll-pressure");
    R->setTool(ui::PianoRoll::Tool::Select);
    // ---- Quantize to a track: the other track's hits are read
    auto ht = R->hitTracks();
    if (!ht.empty()) { R->q.src = 2; R->q.tk = ht[0].first; R->prepareQuantize(); check(!R->q.hits.empty(), "Quantize to a track reads " + ht[0].second + "'s hits (" + std::to_string(R->q.hits.size()) + ")"); }
    R->q.src = 0;
    // ---- the large note window has Fold too (Ilja, 16 Dec: the rows fill the space from top to bottom)
    {
      if (R->inClip) R->setHost(false);
      settle(0.2);
      const double ppb = C->ppb, x0 = C->x0;
      const SkRect w = R->bar()->foldKey->winRect();
      click(w.centerX(), w.centerY());
      settle(0.1);
      std::set<int> ps;
      for (auto& n : R->notes) ps.insert(n.p);
      auto fills = [&] { return std::fabs(C->rows() * C->rowH - (C->gridBottom() - ui::PrCanvas::RUL)) < 0.5f && C->y0 == 0; };
      check(R->fold && C->rows() == (int)ps.size() && fills(), "Note window: a click on Fold shows only the rows that hold notes, from top to bottom");
      check(C->ppb == ppb && C->x0 == x0, "Note window: Fold leaves the time where it is");
      shot("pianoroll-window-fold");
      R->velLane = !R->velLane; C->invalidate(); settle(0.1);
      check(fills(), "Note window: with the velocity lane opened or closed the folded rows still fill it");
      R->velLane = !R->velLane;
      const SkRect wr = R->frame();
      R->setWin(SkRect::MakeXYWH(wr.left(), wr.top() - 70, wr.width(), wr.height() + 70), false); settle(0.1);
      check(fills(), "Note window: resized, the folded rows stretch with it");
      R->setWin(wr, false); settle(0.1);
      click(w.centerX(), w.centerY());
      settle(0.1);
      check(!R->fold && C->rows() == 128, "Note window: a second click shows every row again");
    }
    // ---- in clip: the piano roll floats over the clip, notes lined up with the arrangement
    R->setHost(true);
    settle(0.4);  // the zoom into the clip has ended
    auto aligned = [&]() {
      float px = C->winRect().left() + C->xOf(R->clipOff + 1);
      float ax = A->timeline()->winRect().left() + A->timeline()->xOf(R->clipStart + 1);
      return std::fabs(px - ax) < 1.0f;
    };
    SkRect cb = R->clipBox();
    const SkRect cw = C->winRect(), aw = A->winRect();
    check(R->isOpen() && R->inClip && !cb.isEmpty() && std::fabs(cw.top() - aw.top() - cb.top()) < 1 && aligned(), "In clip: the piano roll sits on the clip, a beat at the same x as in the arrangement (" + std::to_string(cw.top() - aw.top()) + " " + std::to_string(cb.top()) + " " + std::to_string(aligned()) + ")");
    // the web look (task WLP): the round bar floats under the clip, Window and the X at its right end
    {
      const SkRect pb = R->bar()->winRect(), wp = R->windowPill()->winRect(), xp = R->shutPill()->winRect();
      check(!R->bar()->hidden() && std::fabs(pb.top() - cw.bottom()) < 0.6f && std::fabs(pb.bottom() - aw.top() - cb.bottom()) < 1.1f && pb.width() > 400, "In clip: the bar is the clip's own foot (" + std::to_string(pb.bottom() - aw.top()) + ", " + std::to_string(cb.bottom()) + ")");
      check(pb.contains(wp) && pb.contains(xp) && wp.right() < xp.left() && pb.right() - xp.right() < 10, "In clip: Window and the X stand at the right end of the bar");
      check(R->winRect().top() >= cw.top() - 1, "In clip: nothing of the editor stands above the clip");
      R->setFold(false);
      settle(0.1);
      const int before = C->rows();
      R->setFold(true);
      settle(0.1);
      std::set<int> ps;
      for (auto& n : R->notes) ps.insert(n.p);
      check(C->rows() == (int)ps.size() && C->rows() < before, "In clip: Fold shows only the rows that hold notes (" + std::to_string(C->rows()) + ")");
      check(std::fabs(C->rows() * C->rowH - (C->gridBottom() - ui::PrCanvas::RUL)) < 0.5f, "In clip: the folded rows fill the clip from top to bottom");
      shot("pianoroll-in-clip-fold");
      R->setFold(false);
      settle(0.1);
    }
    A->scrollBy(1.5, 0);
    settle(0.1);
    check(aligned(), "In clip: scrolling the arrangement keeps the notes lined up");
    A->zoomAt(1.5, 100);
    settle(0.1);
    check(aligned() && approx(C->ppb, A->view().ppb), "In clip: zooming the arrangement zooms the notes with it");
    shot("pianoroll-in-clip");
    {  // the zoom keys over the notes: Shift with the zoom key = only wider, Alt = only the rows
      const SkRect w = C->winRect();
      ScrollEvent e;
      e.x = w.left() + 200; e.y = w.top() + 120; e.dy = 30;
      const double p0 = A->view().ppb;
      const float s0 = A->trackScale(), h0 = C->rowH;
      e.mods = A->wheel.otherControl ? kCtrl : kCtrl | kShift; app.scroll(e); settle(0.4);
      check(A->view().ppb > p0 * 1.2 && A->trackScale() == s0 && aligned(), "In clip: the other style's key over the notes: only wider");
      e.dy = -30; app.scroll(e); settle(0.4);
      check(approx(A->view().ppb, p0), "In clip: and thinner again");
      e.mods = kAlt; e.dy = 30; app.scroll(e); settle(0.4);
      check(approx(A->view().ppb, p0) && C->rowH > h0, "In clip: Alt + wheel makes only the rows taller");
      e.dy = -30; app.scroll(e); settle(0.4);
    }
    {  // over the keys only the rows zoom, around the key under the mouse; a drag there does it too
      const SkRect w = C->winRect();
      const float kx = w.left() + 20, ky = w.top() + 110;
      const ui::ArrView v = A->view();
      const float s0 = A->trackScale();
      auto same = [&] { return A->view().ppb == v.ppb && A->view().x0 == v.x0 && A->view().y0 == v.y0 && A->trackScale() == s0; };
      auto rowAt = [&] { return (ky - w.top() - ui::PrCanvas::RUL + C->y0) / C->rowH; };
      C->rowH = 12; C->y0 = 60 * 12; C->invalidate(); frame();
      ScrollEvent e;
      e.x = kx; e.y = ky; e.dy = 30; e.mods = kCtrl;
      const float at = rowAt();
      app.scroll(e); settle(0.4);
      check(C->rowH > 13 && same() && std::fabs(rowAt() - at) < 0.05f, "over the keys the wheel with the zoom key makes only the rows taller, the key under the mouse stays (" + std::to_string(C->rowH) + ")");
      e.mods = 0; e.pinch = true; e.dy = -20; app.scroll(e); settle(0.4);
      check(C->rowH < 13 && same() && std::fabs(rowAt() - at) < 0.05f, "a pinch too, and back (" + std::to_string(C->rowH) + ")");
      const float r1 = C->rowH;
      int prev = R->stats.previews;
      click(kx, ky);
      check(R->stats.previews == prev + 2 && C->rowH == r1, "a click plays the key and zooms nothing");
      drag(kx, ky, kx + 60, ky);
      check(C->rowH > r1 * 1.3f && same() && std::fabs(rowAt() - at) < 0.1f, "dragging the keys to the right zooms in on the rows (" + std::to_string(C->rowH) + ")");
      const float r2 = C->rowH, y2 = C->y0;
      drag(kx, ky, kx, ky - 40);
      check(C->rowH == r2 && C->y0 > y2 + 25 && same(), "dragging them up scrolls the rows");
      check(C->pressedKey < 0, "and no key stays down");
      C->fit(); frame();
    }
    {
      R->setTool(ui::PianoRoll::Tool::Draw);
      const size_t before = S->clipNotes(cid).size();
      SkRect w = C->winRect();
      C->y0 = std::max(0.f, (127 - 100) * C->rowH - 60); C->invalidate(); frame();
      click(w.left() + R->canvas()->KEYW + 40, w.top() + C->yOf(100) + C->rowH / 2);
      check(S->clipNotes(cid).size() == before + 1, "In clip: drawing a note works inside the clip");
      R->setTool(ui::PianoRoll::Tool::Select);
    }
    R->setHost(false);
    settle(0.2);
    check(!R->inClip && !R->winTab()->hidden() && R->frame().width() > 700, "Window: back in its floating window");
    // ---- warping inside an audio clip with the web look (task WLP): the warp view's band, markers and round bar
    {
      std::string vid;
      int vt = -1;
      for (size_t t = 0; t < S->tracks.size() && vid.empty(); ++t)
        for (auto& c : S->tracks[t].clips) if (!c.midi && !c.buf.empty() && S->peaks.count(c.buf)) { vid = c.id; vt = (int)t; break; }
      if (vid.empty()) std::printf("note the song has no audio clip with peaks: the warp view checks are skipped\n");
      if (!vid.empty()) {
        R->close();
        A->view().ppb = 9; A->view().x0 = 0; A->view().y0 = std::max(0.f, A->rowTop(vt) - 200); A->viewChanged();
        settle(0.1);
        A->select({vid}, false);
        const ui::ArrView wv0 = A->view();
        shot2("wz-0-before");
        A->openWarpView(vid);  // what the clip menu's "Open the warp view" and the audio clip view's Warp button do
        settle(0.15);
        size_t nOpen = 0;
        { int a1, b1; if (S->findClip(vid, a1, b1)) nOpen = S->tracks[a1].clips[b1].warp.size(); }
        {  // task WLP5c: the page's wzEnter: no zoom, the clip scrolled into view, its row and bar in view, the loop on it
          int a0, b0;
          S->findClip(vid, a0, b0);
          const song::Clip& wc = S->tracks[a0].clips[b0];
          const ui::ArrView& v = A->view();
          const double vw = A->timelineWidth() / v.ppb;
          check(std::fabs(wc.len * v.ppb - A->timelineWidth() * 0.92) < 1, "the warp view zooms so the clip fills 92% of the width (Ilja 15 Dec 20:53)");
          check(wc.start >= v.x0 - 1e-6 && wc.start + wc.len <= v.x0 + vw + 1e-6, "the warp view scrolls the whole clip into view");
          const float top = A->rowTop(a0) - v.y0;
          check(top >= 0 && top + A->rowHeight(a0) + 44 <= A->timeline()->frame().height(), "the grown track and its bar are in view");
          bool lo = false; double la = 0, lb = 0;
          A->loopNow(lo, la, lb);
          check(lo && la == wc.start && lb == wc.start + wc.len, "the loop follows the warp view's clip (wzLoop)");
          check(wc.warpOn, "opening the warp view warps the clip");
          shot2("wz-1-opened");
          {
            const float tall = A->rowHeight(a0);
            const double fit = v.ppb;
            A->zoomView(1.5, 200, 150);
            settle(0.1);
            check(std::fabs(v.ppb / fit - 1.5) < 0.001 && std::fabs(A->rowHeight(a0) / tall - 1.5) < 0.01, "the warp view zooms like a picture, its track grows too");
            shot2("wz-1b-zoomed");
            A->zoomView(1 / 1.5, 200, 150);
            settle(0.1);
          }
        }
        check(A->tool == ui::ArrangeScreen::Tool::Warp && A->warpClip == vid, "Open the warp view puts the clip's warp view inside it");
        ui::WarpBar* wb = A->warpBar();
        const SkRect wr = wb->winRect(), tw = A->timeline()->winRect();
        const float clipBottom = tw.top() + A->rowTop(vt) - A->view().y0 + A->rowHeight(vt);
        check(wb->clipId() == vid && !wb->hidden() && (std::fabs(wr.top() - clipBottom - 5) < 8 || wr.bottom() <= clipBottom - A->rowHeight(vt)), "Warp tool on an audio clip: the round warp bar floats under it (or over it at the bottom)");
        check(A->clipBar()->hidden(), "the warp view's bar replaces the audio clip edit bar");
        check(wb->findHits(), "Find hits puts warp markers on the clip's loud starts");
        int ti, ci;
        S->findClip(vid, ti, ci);
        const size_t nm = S->tracks[ti].clips[ci].warp.size();
        check(S->tracks[ti].clips[ci].warpOn && nm > 2, "the clip is warped with " + std::to_string(nm) + " markers");
        wb->quantize(0.25);
        S->findClip(vid, ti, ci);
        bool onGrid = true;
        {
          const auto& c = S->tracks[ti].clips[ci];
          std::vector<song::WarpPt> w = c.warp;
          std::sort(w.begin(), w.end(), [](auto& a, auto& b) { return a.s < b.s; });
          for (size_t i = 1; i + 1 < w.size(); ++i) {
            double sb = c.start - c.off + w[i].b, q = std::round(sb / 0.25) * 0.25;
            if (std::fabs(sb - q) > 1e-3 && std::fabs(w[i].b - w[i - 1].b) > 0.01 && std::fabs(w[i + 1].b - w[i].b) > 0.01) onGrid = false;
          }
        }
        check(onGrid, "Quantize pulls the warp markers onto 1/16");
        // task WLP5e: Reset = the warp as it was when the view opened; Snap 1/16 and Cmd = free while dragging a marker
        check(wb->reset(), "Reset puts the clip's warp back as it was when the warp view opened");
        S->findClip(vid, ti, ci);
        check(S->tracks[ti].clips[ci].warp.size() == nOpen, "after Reset the clip has its markers from before (" + std::to_string(nOpen) + ")");
        check(!wb->reset(), "Reset again: nothing to reset");
        wb->findHits();
        wb->quantize(0.25);
        settle(0.1);
        shot("warp-in-clip");
        check(wb->clearAll(), "Clear all keeps only the first and last marker");
        S->findClip(vid, ti, ci);
        check(S->tracks[ti].clips[ci].warp.size() == 2, "two markers left");
        A->wzSnap = "0.25"; A->wzSnapHits = false;
        check(std::fabs(A->wzSnapBeat(10.13, false, vid) - 10.25) < 1e-9 && std::fabs(A->wzSnapBeat(10.13, true, vid) - 10.13) < 1e-9,
              "warp Snap 1/16 rounds a dragged marker; Cmd/Alt drags free");
        A->wzSnap = "t16";
        check(std::fabs(A->wzSnapBeat(10.1, false, vid) - 61 / 6.0) < 1e-9, "warp Snap 1/16 triplets");
        A->wzSnap = "song"; A->wzSnapHits = true;
        A->setTool(ui::ArrangeScreen::Tool::Pointer);
        settle(0.05);
        check(wb->hidden() && wb->clipId().empty(), "back to the pointer: the warp bar goes");
        {
          const ui::ArrView& v = A->view();
          bool lo = false; double la = 0, lb = 0;
          A->loopNow(lo, la, lb);
          const float maxY = std::max(0.f, A->contentHeight() - A->timeline()->frame().height() + 40);
          check(std::fabs(v.x0 - wv0.x0) < 1e-6 && std::fabs(v.ppb - wv0.ppb) < 1e-9 && (std::fabs(v.y0 - wv0.y0) < 0.5f || std::fabs(v.y0 - std::min(wv0.y0, maxY)) < 0.5f) && lo == S->loopOn,
                "leaving the warp view puts the view and the loop back (wzLeave)");
          shot2("wz-2-closed");
        }
        A->select({}, false);
      }
    }
    // ---- step sequencer clip from the track menu
    {
      std::vector<ui::MenuItem> items;
      R->trackMenuMore(pad, items);
      check(runItem(items, "Add step sequencer clip"), "the track menu has Add step sequencer clip");
      settle(0.2);
      check(R->isOpen() && R->stepClip && !R->stepGrid()->hidden() && R->canvas()->hidden(), "a step clip opens with its step grid");
      ui::StepGrid* G = R->stepGrid();
      std::string sid = R->clipId;
      auto cellAt = [&](int r, int i) { SkRect c = G->cellRect(r, i), w = G->winRect(); return SkPoint{w.left() + c.centerX(), w.top() + c.centerY()}; };
      SkPoint c0 = cellAt(7, 0), c4 = cellAt(7, 4);
      click(c0.x(), c0.y());
      check(S->clipNotes(sid).size() == 1, "clicking a step adds it: the clip has its note");
      click(c4.x(), c4.y());
      check(S->clipNotes(sid).size() == 2, "a second step: two notes");
      drag(c4.x(), c4.y(), c4.x(), c4.y() + 30);
      double lv = R->steps.at(7, 4) ? R->steps.at(7, 4)->lv : 1;
      check(lv < 0.6, "dragging a step down lowers its level (" + std::to_string(lv) + ")");
      size_t layers = app.ui().layers().size();
      click(c4.x(), c4.y(), 1);
      check(app.ui().layers().size() == layers + 1, "right-click on a step opens its options");
      key(Key::Escape);
      pr::Step r; r.rt = 3; R->steps.set(0, 2, &r); R->stepsChanged("Edit step");
      check(S->clipNotes(sid).size() == 5, "a ratchet of 3 adds three hits");
      shot("pianoroll-steps");
      A->undo(); frame();
      check(S->clipNotes(sid).size() == 2 && R->steps.at(0, 2) == nullptr, "undo takes the ratchet step back (pattern and notes together)");
      click(c0.x(), c0.y());
      check(S->clipNotes(sid).size() == 1, "clicking a set step clears it");
      std::vector<ui::MenuItem> cm;
      R->clipMenuMore(sid, cm);
      check(runItem(cm, "Make a normal clip") && !R->stepClip && !S->clipValue(sid).get("steps").isObj() && S->clipNotes(sid).size() == 1, "Make a normal clip keeps the notes and drops the pattern");
      R->close();
    }
    // ---- the chord lane row in the arrangement + a follow track
    {
      S->setChords({{0, 4, 0, "maj"}, {4, 4, 9, "min"}, {8, 4, 5, "maj"}, {12, 4, 7, "maj"}});
      A->edited(false);
      R->chordLaneChanged();
      A->view().x0 = 0; A->viewChanged();
      settle(0.2);
      auto* row = static_cast<ui::ArrChordRow*>(A->chordRow);
      check(!row->hidden() && row->chordsDrawn == 4, "the arrangement shows the chord lane row (" + std::to_string(row->chordsDrawn) + " chords)");
      check(std::fabs(A->headers()->winRect().top() - A->timeline()->winRect().top()) < 0.5f, "track headers stay level with the tracks under the chord row");
      shot("arrangement-chord-row");
      std::vector<ui::MenuItem> items;
      R->trackMenuMore(pad, items);
      check(runItem(items, "Follow the chord lane", "Chords"), "track menu: Follow the chord lane > Chords");
      settle(0.1);
      std::string fid = std::string(S->trackValue(pad).get("chf").get("cid").str());
      check(!fid.empty() && S->clipNotes(fid).size() == 12 && S->clipValue(fid).get("clnG").boolean(), "the follow track gets a clip with the lane's chords (12 notes)");
      auto lane = S->chords();
      lane[1].q = "maj";
      S->setChords(lane);
      R->chordLaneChanged();
      bool major = false;
      for (auto& n : S->clipNotes(fid)) if (approx(n.s, 4) && n.p % 12 == 1) major = true;
      check(major, "changing a lane chord rewrites the follow clip (A minor to A major)");
      auto ns2 = S->clipNotes(fid);
      ns2.pop_back();
      S->setClipNotes(fid, ns2, false);
      lane[2].r = 2;
      S->setChords(lane);
      R->chordLaneChanged();
      check(S->trackValue(pad).get("chf").get("p").boolean() && S->clipNotes(fid).size() == 11, "a hand-edited follow clip pauses following");
      items.clear();
      R->trackMenuMore(pad, items);
      check(runItem(items, "Follow the chord lane", "Rebuild") && S->clipNotes(fid).size() == 12, "Rebuild writes it again");
      items.clear();
      R->trackMenuMore(pad, items);
      check(runItem(items, "Follow the chord lane", "Off") && !S->trackValue(pad).get("chf").isObj(), "Follow off");
      // right-click on the chord row opens the chord menu
      size_t layers = app.ui().layers().size();
      SkRect rw = row->winRect();
      click(rw.left() + 30, rw.centerY(), 1);
      check(app.ui().layers().size() == layers + 1, "right-click on the arrangement's chord row opens the chord menu");
      key(Key::Escape);
    }
    // ---- the chord lane by hand, the Chords window and the Follow window (the old app's)
    {
      auto* row = static_cast<ui::ArrChordRow*>(A->chordRow);
      auto within = [&](ui::View* top, const std::string& name) {
        std::function<ui::View*(ui::View*)> f = [&](ui::View* v) -> ui::View* {
          if (v->hidden()) return nullptr;
          if (v->describe() == name) return v;
          for (auto& k : v->children()) if (ui::View* r = f(k.get())) return r;
          return nullptr;
        };
        return top ? f(top) : nullptr;
      };
      auto hit = [&](ui::View* top, const std::string& name) { ui::View* v = within(top, name); if (!v) { check(false, "button " + name); return; } const SkRect r = v->winRect(); click(r.centerX(), r.centerY()); frame(); };
      auto str = [&] { std::string t; for (auto& c : S->chords()) t += pr::chordName(c.r, c.q) + "@" + std::to_string((int)std::lround(c.b)) + "+" + std::to_string((int)std::lround(c.l)) + " "; return t; };
      const int key0 = R->root, scale0 = R->scale;
      R->root = 0;
      R->scale = 0;
      A->snap = "1 beat";
      S->setChords({{0, 4, 0, "maj"}, {4, 4, 9, "min"}});
      A->edited(false);
      R->chordLaneChanged();
      A->view().x0 = 0; A->view().ppb = 40; A->viewChanged();
      settle(0.2);
      const SkRect rw = row->winRect();
      auto X = [&](double b) { return rw.left() + float(b * A->view().ppb); };
      const float y = rw.centerY();
      drag(X(1), y, X(9), y);
      check(str() == "Am@4+4 C@8+4 ", "a chord drags to another place: " + str());
      drag(X(12) - 2, y, X(14), y);
      check(str() == "Am@4+4 C@8+6 ", "its right edge drags the length: " + str());
      S->undo(); A->edited(true); R->chordLaneChanged();
      check(str() == "Am@4+4 C@8+4 ", "one undo step per drag: " + str());
      key(Key::Left); key(Key::Left);
      key(Key::Num5);
      check(str() == "G@4+4 C@8+4 ", "the number keys pick a chord of the key: " + str());
      key(Key::Delete);
      check(str() == "C@8+4 ", "Delete removes the picked chord, not a clip: " + str());
      size_t layers = app.ui().layers().size();
      click(X(1), y, 0, 0, 2);
      check(str() == "C@0+4 C@8+4 " && app.ui().layers().size() == layers + 1, "double-click adds a chord for the bar and opens its menu: " + str());
      shot("chord-menu");
      key(Key::Escape);
      drag(X(5), y, X(7), y);
      check(str() == "C@0+4 C@5+2 C@8+4 " && app.ui().layers().size() == layers + 1, "dragging on empty space draws a chord: " + str());
      key(Key::Escape);
      S->loopOn = false;
      std::vector<ui::MenuItem> li = R->laneItems({200, 200}, 16);
      check(runItem(li, "Fill a progression", "Pop: I V vi IV"), "the lane's menu fills a progression");
      check(S->chords().size() == 11 && str().find("C@16+4 G@20+4 Am@24+4 F@28+4 C@32+4") != std::string::npos, "8 bars of it from the clicked bar: " + str());
      shot("chord-lane-progression");

      R->openChords();
      settle(0.2);
      auto* W = R->chordsWindow();
      check(W != nullptr, "the Chords window opens without a clip");
      R->chordSel = 0;
      R->refreshChords();
      frame();
      hit(W, "Split");
      check(str().rfind("C@0+2 C@2+2 C@5+2", 0) == 0, "Split cuts the chord in half: " + str());
      hit(W, "Clear");
      hit(W, "7ths");
      hit(W, "Fill");
      check(str() == "Cmaj7@0+4 G7@4+4 Am7@8+4 Fmaj7@12+4 ", "Fill writes sevenths over 4 bars from bar 1: " + str());
      shot("chords-window");
      const size_t nt = S->tracks.size();
      hit(W, "New chord track");
      check(S->tracks.size() == nt + 1 && A->selTrack >= 0 && S->tracks[(size_t)A->selTrack].name == "Chords" && S->clipNotes(S->tracks[(size_t)A->selTrack].clips[0].id).size() == 16, "New chord track: 4 chords of 4 notes");
      S->undo(); A->edited(true); R->chordLaneChanged();
      check(S->tracks.size() == nt, "one undo step takes the whole track away");
      // a clip of the song gets the chords
      R->openChords();
      check(R->chordsWindow() == nullptr, "opening it again closes it");
      R->chordOpts.sevenths = false;

      // Follow: a new track plays the lane; then its own notes fitted
      std::vector<ui::MenuItem> l2 = R->laneItems({200, 200}, 0);
      check(runItem(l2, "New track that follows", "Bass"), "New track that follows > Bass");
      settle(0.2);
      const int ft = A->selTrack;
      check(S->tracks.size() == nt + 1 && S->tracks[(size_t)ft].name == "Bass" && S->tracks[(size_t)ft].clips.size() == 1 && S->clipNotes(S->tracks[(size_t)ft].clips[0].id).size() == 4, "it plays the four roots");
      check(R->followWindow() != nullptr, "and its Follow window is open");
      shot("follow-window-bass");
      hit(R->followWindow(), "Chords");
      check(S->clipNotes(S->tracks[(size_t)ft].clips.back().id).size() == 64, "Chords: a quarter pulse of four-note chords (" + std::to_string(S->clipNotes(S->tracks[(size_t)ft].clips.back().id).size()) + ")");
      shot("follow-window-chords");
      hit(R->followWindow(), "Off");
      check(!S->trackValue(ft).get("chf").isObj() && !S->tracks[(size_t)ft].clips.empty(), "Off: the clip stays as a normal clip");
      const std::string own = S->addMidiClip(ft, 32, 4);
      pr::Note n;
      n.s = 0; n.l = 1; n.p = 61;
      S->setClipNotes(own, {n}, false);
      S->setChords({{32, 4, 0, "maj"}});
      A->edited(true);
      hit(R->followWindow(), "Fit notes");
      check(S->clipNotes(own).size() == 1 && S->clipNotes(own)[0].p == 60, "Fit notes moves the clip's note onto the chord");
      S->setChords({{32, 4, 2, "maj"}});
      R->chordLaneChanged();
      check(S->clipNotes(own)[0].p == 62, "another chord: fitted again from the note as written (" + std::to_string(S->clipNotes(own)[0].p) + ")");
      hit(R->followWindow(), "Off");
      check(S->clipNotes(own)[0].p == 61 && !S->clipValue(own).get("clnS").isArr(), "Off brings the written note back");
      hit(R->followWindow(), "Close");  // the X of its pill
      check(R->followWindow() == nullptr, "the Follow window closes");
      R->showChordRow(false);
      frame();
      check(row->hidden(), "Hide the chord lane hides it although the song has chords");
      R->showChordRow(true);
      frame();
      check(!row->hidden(), "and it comes back");
      R->root = key0;
      R->scale = scale0;
    }
    // ---- loop-record takes on an audio clip
    {
      int ati = -1, aci = -1;
      for (size_t t = 0; t < S->tracks.size() && ati < 0; ++t)
        for (size_t c = 0; c < S->tracks[t].clips.size(); ++c) if (!S->tracks[t].clips[c].midi && !S->tracks[t].clips[c].buf.empty()) { ati = (int)t; aci = (int)c; break; }
      if (ati < 0) {  // the old .audiolab test song has no audio: a stand-in recording on the last track
        const int lt = (int)S->tracks.size() - 1;
        S->editTrack(lt, "test recording", [&](fm::Value& t) {
          std::vector<fm::Value> cs;
          for (size_t i = 0; i < t.get("clips").size(); ++i) cs.push_back(t.get("clips").at(i));
          fm::Value c = fm::emptyObj();
          c = fm::objWith(c, fm::key("id"), fm::Value::str("tkrec1"));
          c = fm::objWith(c, fm::key("name"), fm::Value::str("Take test"));
          c = fm::objWith(c, fm::key("start"), fm::Value::num(96));
          c = fm::objWith(c, fm::key("len"), fm::Value::num(16));
          c = fm::objWith(c, fm::key("off"), fm::Value::num(0));
          c = fm::objWith(c, fm::key("buf"), fm::Value::str("tkbuf1"));
          c = fm::objWith(c, fm::key("dur"), fm::Value::num(16 * 60 / S->bpm));
          cs.push_back(c);
          t = fm::objWith(t, fm::key("clips"), fm::makeArr(std::move(cs)));
          return true;
        });
        int a, b;
        if (S->findClip("tkrec1", a, b)) { ati = a; aci = b; }
      }
      check(ati >= 0, "an audio clip to record takes on");
      if (ati >= 0) {
        const song::Clip ac = S->tracks[ati].clips[aci];
        // the old .audiolab test song carries no audio length: take the clip's own length then
        const double dur = ac.dur > 0 ? ac.dur : std::max(4.0, ac.len) * 60 / S->bpm;
        const double tot = dur * S->bpm / 60, L = tot / 3.2;
        S->editClip(ac.id, "loop", [&](fm::Value& c) {
          c = fm::objWith(c, fm::key("dur"), fm::Value::num(dur));
          fm::Value lp = fm::emptyObj();
          lp = fm::objWith(lp, fm::key("a"), fm::Value::num(ac.start));
          lp = fm::objWith(lp, fm::key("L"), fm::Value::num(L));
          lp = fm::objWith(lp, fm::key("o"), fm::Value::num(0));
          lp = fm::objWith(lp, fm::key("n"), fm::Value::num(2));
          c = fm::objWith(c, fm::key("ltLoop"), lp);
          return true;
        });
        std::vector<ui::MenuItem> cm;
        R->clipMenuMore(ac.id, cm);
        check(runItem(cm, "Cut the loop recording into takes"), "clip menu: Cut the loop recording into takes");
        pr::Takes T = pr::takesFrom(S->trackValue(ati).get("tk"));
        int comp = 0;
        for (auto& c : S->tracks[ati].clips) if (S->clipValue(c.id).get("ltTk").str() == T.id) ++comp;
        check(T.P.size() >= 3 && comp == 1, "the track has its takes (" + std::to_string(T.P.size()) + ") and plays one comp clip");
        std::vector<ui::MenuItem> tm;
        R->trackMenuMore(ati, tm);
        check(runItem(tm, "Takes", "Use take 2"), "track menu: Takes > Use take 2");
        T = pr::takesFrom(S->trackValue(ati).get("tk"));
        bool off = false;
        for (auto& c : S->tracks[ati].clips) if (S->clipValue(c.id).get("ltTk").str() == T.id) off = approx(c.off, T.L, 1e-3);
        check(T.comp.size() == 1 && T.comp[0].k == T.P[1].k && off, "the comp clip now plays take 2's audio");
        tm.clear();
        R->trackMenuMore(ati, tm);
        check(runItem(tm, "Takes", "Keep the comp") && !S->trackValue(ati).get("tk").isObj(), "Keep the comp, drop the takes");
        settle(0.2);
      }
    }
    noteCanvasChecks(Rig{app, A, S, R, cid, check, frame, settle, shot2, press, release, click, drag, key});
    noteSelectChecks(Rig{app, A, S, R, cid, check, frame, settle, shot2, press, release, click, drag, key});
#ifndef GLIDE_BEFORE
    noteGlideChecks(Rig{app, A, S, R, cid, check, frame, settle, shot2, press, release, click, drag, key});
    drumChecks(Rig{app, A, S, R, cid, check, frame, settle, shot2, press, release, click, drag, key});
#endif
    noteMovesChecks(Rig{app, A, S, R, cid, check, frame, settle, shot2, press, release, click, drag, key});
    // ---- how velocity is shown, and the wave ghost (part 7)
    {
      auto popups = [&] { return app.ui().layers().size(); };
      int cti, cci;
      const std::string id = cid;
      A->openPianoRoll(id);
      settle(0.4);
      check(S->findClip(id, cti, cci) && R->isOpen(), "a clip is open for the velocity views");
      const std::vector<pr::Note> was = S->clipNotes(id);
      const double z = S->tracks[cti].clips[cci].off;
      R->laneKey = "vel"; R->velLane = true; C->velH = 90; R->refreshBar();
      S->setClipNotes(id, {mk(z, 0.9, 60, 0.9), mk(z + 1, 1.8, 62, 0.35), mk(z + 3, 0.4, 64, 0.6)}, false, "t");
      R->songChanged();
      C->fitNotes(false);
      frame();
      auto canvas = [&] { return C->winRect(); };
      check(R->velView == ui::PianoRoll::kFlags && R->noteView == 0 && R->waveMode == 0, "velocity starts as flags, plain notes, no wave");
      const SkRect vb = C->viewBtn(), wb = C->waveBtn();
      check(!vb.isEmpty() && !SkRect::Intersects(vb, wb) && vb.right() <= R->canvas()->KEYW, "the lane's arrow and the wave button sit in the key column");
      // a flag is as long as its note: a press in its middle takes it, and selects it
      R->selectIdx({0}, false);
      const float mx = canvas().left() + C->xOf(z + 2.2), my = canvas().top() + C->gridBottom() + 6 + (C->laneH() - 12) * 0.5f;
      click(mx, my);
      auto now3 = S->clipNotes(id);
      check(approx(now3[1].v, 0.5, 0.03) && approx(now3[0].v, 0.9, 1e-3), "a press anywhere on a flag sets that note's velocity");
      check(R->selCount() == 1 && R->sel[1], "and selects the note");
      const size_t p0 = popups();
      click(canvas().left() + vb.centerX(), canvas().top() + vb.centerY());
      check(popups() == p0 + 1, "the view button opens its menu");
      shot("velocity-view-menu");
      key(Key::Escape);
      for (int v = 0; v < 7; ++v) { R->viewItems()[1].kids[v].run(); R->viewItems()[3].kids[std::min(v, 3)].run(); frame(); shot("velocity-view-" + std::to_string(v)); }
      check(R->velView == 3 && R->noteView == 3, "the views follow the menu");
      R->velView = 2;
      click(mx, my + 10);
      check(approx(S->clipNotes(id)[1].v, 0.5, 0.03), "stems: only the note's start takes a press");
      R->velView = ui::PianoRoll::kFlags;
      R->noteView = 0;
      // the wave ghost: one render after half a second of quiet, none when nothing changed
      A->engine().stop();
      frame();
      click(canvas().left() + wb.centerX(), canvas().top() + wb.centerY());
      check(popups() == p0 + 1, "the wave button opens its menu");
      shot("wave-menu");
      key(Key::Escape);
      const int r0 = R->waveRuns();
      auto waitWave = [&](int runs) { for (int i = 0; i < 400 && (R->waveRuns() < runs || !R->waveReady()); ++i) { frame(); std::this_thread::sleep_for(std::chrono::milliseconds(2)); } };
      R->waveItems()[2].run();
      frame();
      check(R->waveRuns() == r0, "the render waits for a quiet moment");
      waitWave(r0 + 1);
      check(R->waveReady() && R->waveRuns() == r0 + 1, "the clip's sound is rendered once (" + std::to_string(R->waveRuns() - r0) + ")");
      for (int m = 1; m < 4; ++m) {
        R->waveItems()[1 + m].run();
        frame();
        check(C->waveDrawn > 0, "wave ghost " + std::to_string(m) + " is drawn");
        shot("wave-" + std::to_string(m));
      }
      settle(1.2);
      check(R->waveRuns() == r0 + 1, "another look or a rest renders nothing again");
      const int paints = C->paints;
      settle(1);
      check(C->paints == paints, "at rest the wave paints nothing");
      R->selectAll();
      C->invalidate(); frame();  // the window's clock stands while nothing is drawn
      R->velocity(pr::Vel::Softer);
      settle(0.3);
      check(R->waveRuns() == r0 + 1, "an edit does not render at once");
      for (int i = 0; i < 400 && R->waveRuns() < r0 + 2; ++i) frame();
      check(R->waveRuns() == r0 + 2, "but once it is quiet");
      waitWave(r0 + 2);
      settle(0.1);
      const std::string js7 = R->settingsJson();
      R->setWave(0);
      R->waveAlpha = 0.3;
      R->applySettings(js7);
      check(R->waveMode == 3 && approx(R->waveAlpha, 0.13), "the wave's settings are remembered");
      R->setWave(0);
      R->velLane = false; R->refreshBar(); C->invalidate(); frame();
      check(C->viewBtn().isEmpty() && C->waveBtn().bottom() <= ui::PrCanvas::RUL, "with the lane hidden the wave button stays over the keys");
      shot("lane-hidden");
      R->velLane = true; R->refreshBar();
      // the notes menu: rows of small choices, as in the old app
      R->selectIdx({0}, false);
      R->notesMenu({600, 200});
      frame();
      shot("notes-menu-chips");
      {
        std::function<ui::View*(ui::View*, const std::string&)> tipped = [&](ui::View* v, const std::string& t) -> ui::View* {
          if (v->tip == t) return v;
          for (auto& k : v->children()) if (ui::View* r = tipped(k.get(), t)) return r;
          return nullptr;
        };
        const size_t n = R->notes.size();
        ui::View* du = tipped(app.ui().topLayer(), "Duplicate");
        ui::View* de = tipped(app.ui().topLayer(), "Delete (⌫)");
        check(du && de && approx(du->winRect().top(), de->winRect().top(), 1), "notes menu: Duplicate, Mute and Delete stand side by side");
        if (du) { click(du->winRect().centerX(), du->winRect().centerY()); settle(0.1); }
        check(R->notes.size() == n + 1, "the Duplicate icon copies the note");
        A->undo(); settle(0.1);
        R->selectIdx({0}, false);
        R->notesMenu({600, 200}); frame();
        de = tipped(app.ui().topLayer(), "Delete (⌫)");
        if (de) { click(de->winRect().centerX(), de->winRect().centerY()); settle(0.1); }
        check(R->notes.size() == n - 1, "the Delete icon deletes it");
        A->undo(); settle(0.1);
        check(R->notes.size() == n, "undo brings it back");
      }
      const bool host = R->inClip;
      R->setHost(true);
      settle(0.5);
      R->velLane = true; R->setWave(3); R->refreshBar();
      settle(0.2);
      check(C->waveBtn().isEmpty() && C->waveDrawn == 0, "in the clip the wave button stays in the window");
      {
        const float KW = R->canvas()->KEYW;
        const SkRect o = C->laneNameRect("vel"), vb2 = C->viewBtn(), cw2 = C->winRect();
        check(C->velBtn().isEmpty() && o.contains(vb2) && o.right() <= KW && o.top() > C->gridBottom() + 5, "in the clip the lane's name sits in the key column, over no note");
        shot2("in-clip-velocity-open");
        click(cw2.left() + o.left() + 10, cw2.top() + o.centerY());
        const SkRect h = C->velBtn();
        check(!R->velLane && C->viewBtn().isEmpty() && h.left() >= KW && h.bottom() <= C->gridBottom(), "a click hides the lane, Velocity stays right of the keys");
        shot2("in-clip-velocity-hidden");
        const size_t n = R->notes.size();
        const float ky = C->winRect().top() + C->gridBottom() - 6;
        press(C->winRect().left() + 20, ky);
        check(C->pressedKey >= 0 && !R->velLane, "the lowest key can be played, nothing lies over it");
        release(C->winRect().left() + 20, ky);
        click(C->winRect().left() + h.centerX(), C->winRect().top() + h.centerY());
        check(R->velLane && R->notes.size() == n, "and a click on Velocity shows the lane again");
        settle(0.1);
      }
      shot("in-clip-velocity-wave");
      R->setWave(0);
      R->setHost(host);
      settle(0.3);
      S->setClipNotes(id, was, false, "t");
      R->songChanged();
      frame();
    }
    // ---- the piano roll's settings are kept (Prefs pianoroll.state)
    {
      R->snap = 0.5; R->q.sw = 62; R->root = 2;
      R->refreshBar();
      std::string kept = app.frame().prefs.text("pianoroll.state");
      check(kept.find("\"snap\":0.5") != std::string::npos, "the piano roll's settings go to Prefs");
      R->snap = 0.25; R->q.sw = 50; R->root = 0;
      R->applySettings(kept);
      check(approx(R->snap, 0.5) && R->q.sw == 62 && R->root == 2, "and come back from them (snap, swing, key)");
      R->snap = 0.25; R->q.sw = 50; R->root = 0; R->refreshBar();
    }
  }

  noteBarsChecks({app, R, A, S, out, now, key, click, frame, settle, shot2, [](bool ok, const std::string& what) { check(ok, what); }});
  severalClipsChecks(Rig{app, A, S, R, {}, check, frame, settle, shot2, press, release, click, drag, key});
  quietToolsChecks(Rig{app, A, S, R, {}, check, frame, settle, shot2, press, release, click, drag, key});

  char js[512];
  std::snprintf(js, sizeof js, "{\"fails\":%d,\"window\":\"%dx%d@1x\",\"fullRedrawMs\":%.2f,\"playFrameMsMedian\":%.3f,\"playDirtyShareMedian\":%.4f,\"backend\":\"CPU raster\"}\n",
                gFails, W, H, best, msMed, shareMed);
  std::ofstream(out + "/summary.json") << js;
  std::printf("%s", js);
  std::printf("%s: %d failed\n", gFails ? "FAIL" : "ok", gFails);
  return gFails ? 1 : 0;
}
