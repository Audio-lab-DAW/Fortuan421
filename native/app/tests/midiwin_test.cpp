// for: task NGP
// Fortuan Native (task NGP, worker midiwin): headless checks of Capture and Chord Match: the capture ring, phrase split,
// takes, quantize and placement on a real song; Chord Match's 80 presets, Melody fit, next-chord hints (the cases of
// tools/edits/cmh/cmh_test.js and duo/duo_test.js), pad shades, copy-on-edit, the chord lane; PNGs of every window.
//   fortuan_native_midiwin_test --out DIR      (exit code 0 = every check passed)
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>

#include "core/app_core.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "midiwin/midiwin.h"
#include "pf421.h"
#include "platform/fontmgr.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;
using namespace fn::midiwin;

namespace {
int gFails = 0, gChecks = 0;
void check(bool ok, const std::string& what) {
  ++gChecks;
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}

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

std::unique_ptr<song::Song> testSong() {
  fm::Value v;
  std::string err;
  fm::json::read(R"({"bpm":120,"tracks":[{"id":"keys","name":"Keys","kind":"inst","clips":[]},
    {"id":"bass","name":"Bass","kind":"inst","clips":[]},{"id":"vox","name":"Vocals","kind":"audio","clips":[]}]})", v, err, fm::pf::fileJson());
  auto s = std::make_unique<song::Song>();
  s->openValue(v, "Test");
  return s;
}

const char* NN[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

std::string hintNames(const ChordMatch& m) {
  auto H = m.hintMap();
  std::vector<std::pair<int, int>> v;
  for (auto& kv : H) v.push_back({kv.second, kv.first});
  std::sort(v.begin(), v.end());
  std::string r;
  for (auto& x : v) r += (r.empty() ? "" : " ") + chordName(m.current().ch[x.second], m.current().cfg);
  return r;
}

struct RecSink : PadSink {
  std::array<PadLook, 64> last{};
  std::vector<std::string> log;
  void pads(const std::array<PadLook, 64>& p) override { last = p; }
  void note(int half, int pitch, float, bool on) override { log.push_back(std::to_string(half) + (on ? "+" : "-") + std::to_string(pitch)); }
};

// ---------------------------------------------------------------- capture logic
void captureChecks() {
  CaptureRing r;
  r.set.gapSec = 10;
  // phrase 1: four notes 0..3 s; silence 17 s; phrase 2: three notes from 20 s (song stopped)
  for (int i = 0; i < 4; ++i) { r.noteOn("keys", 60 + i, 0.8f, i * 1.0); r.noteOff("keys", 60 + i, i * 1.0 + 0.5); }
  r.control("keys", "Cutoff", 74, 0.3, 1.2);
  r.control("keys", "Cutoff", 74, 0.35, 1.21);  // within 40 ms: merged
  for (int i = 0; i < 3; ++i) { r.noteOn("keys", 70 + i, 1, 20 + i * 0.5); r.noteOff("keys", 70 + i, 20 + i * 0.5 + 0.25); }
  r.noteOn("bass", 40, 1, 21); r.noteOff("bass", 40, 21.5);
  auto ph = r.phrase("keys", 23);
  check(ph.size() == 3 && r.note(ph[0])->p == 70, "phrase split at a 10 s silence: the last phrase has 3 notes");
  r.set.gapSec = 30;
  check(r.phrase("keys", 23).size() == 7, "a 30 s gap joins both phrases (7 notes)");
  r.set.gapSec = 4;
  check(r.phrase("", 23).size() == 4, "any track: the last phrase holds the bass note too");
  r.set.gapSec = 10;
  r.set.lookBackMin = 1;
  check(r.phrase("keys", 70).size() == 3 && r.phrase("keys", 81).size() == 1, "look back at most 1 minute");
  r.set.lookBackMin = 5;
  check(r.moves().size() == 1, "controller moves within 40 ms are one entry");
  auto T = r.takes("keys");
  check(T.size() == 2 && T[0].notes.size() == 3 && T[1].notes.size() == 4 && T[1].keys.size() == 1 && T[1].keys[0] == "Cutoff",
        "history: 2 takes, newest first, the older one lists Cutoff");
  // build: untimed, 120 bpm -> 2 beats a second
  auto C = r.build(ph, 120);
  check(!C.timed && std::isnan(C.at) && C.notes.size() == 3 && std::fabs(C.notes[1].s - 1) < 1e-9 && std::fabs(C.notes[2].l - 0.5) < 1e-9 && C.len == 4,
        "untimed capture: starts 0 / 1 / 2 beats, 0.5 beat long, one bar");
  // quantize
  CaptureRing q;
  q.noteOn("k", 60, 1, 10.0); q.noteOff("k", 60, 10.1);
  q.noteOn("k", 62, 1, 10.13); q.noteOff("k", 62, 10.2);   // 0.26 beats after the first
  q.noteOn("k", 64, 1, 10.62); q.noteOff("k", 64, 11.0);   // 1.24 beats
  auto qi = q.phrase("k", 12);
  q.set.quant = 0;
  auto Q0 = q.build(qi, 120);
  q.set.quant = 0.25;
  auto Q16 = q.build(qi, 120);
  q.set.quant = 1;
  auto Q4 = q.build(qi, 120);
  check(std::fabs(Q0.notes[1].s - 0.26) < 1e-6, "quantize Off keeps my timing (0.26 beats)");
  check(std::fabs(Q16.notes[1].s - 0.25) < 1e-9 && std::fabs(Q16.notes[2].s - 1.25) < 1e-9 && std::fabs(Q16.notes[0].l - 0.25) < 1e-9,
        "quantize 1/16: 0.26 -> 0.25, 1.24 -> 1.25, a 0.2-beat note becomes 1/16 long");
  check(Q4.notes[1].s == 0 && Q4.notes[2].s == 1 && Q4.notes[0].l == 1, "quantize 1/4: onto quarter notes, at least a quarter long");
  // timed: the song was running
  CaptureRing t;
  t.noteOn("k", 60, 1, 1, 17.3); t.noteOff("k", 60, 1.2, 17.8);
  t.noteOn("k", 64, 1, 1.5, 18.1); t.noteOff("k", 64, 2, 19.0);
  auto ti = t.phrase("k", 3);
  auto Ct = t.build(ti, 120);
  check(Ct.timed && Ct.at == 16 && std::fabs(Ct.notes[0].s - 1.3) < 1e-9 && Ct.len == 4, "where I played it: bar 5 (beat 16), first note 1.3 beats in");
  t.set.atPlayhead = true;
  check(!t.build(ti, 120).timed, "Place it = at the playhead ignores the song beats");
  t.set.atPlayhead = false;
  t.set.quant = 0.25;
  check(std::fabs(t.build(ti, 120).notes[0].s - 1.25) < 1e-9, "a timed capture is quantised too");
  // used notes leave the phrase; the one before becomes the last
  r.markUsed(ph);
  auto ph2 = r.phrase("keys", 23);
  check(ph2.size() == 4 && r.note(ph2[0])->p == 60, "placed notes are used: Capture now takes the phrase before");
  check(r.takes("keys")[0].used, "the history marks the placed take");
  // the ring keeps only so long
  r.set.lengthSec = 30;
  r.set.lookBackMin = 0.5;
  r.prune(45);
  check(r.notes().size() == 4 && r.notes()[0].p == 70, "the ring forgets notes older than 30 s");
  check(clampLength(10) == 30 && clampLength(600) == 300, "length 30 s .. 5 min");
  r.noteOn("keys", 80, 1, 46);
  check(r.held("keys") == 1 && r.openNotes(47).size() == 1, "a held note shows until now");
}

void songChecks() {
  auto s = testSong();
  song::Song* S = s.get();
  SongSink sink;
  sink.song = [S] { return S; };
  sink.beat = [] { return 9.5; };
  sink.selected = [] { return 1; };
  Hub h;
  double now = 100;
  h.clock = [&now] { return now; };
  h.sink = &sink;
  check(h.captureNow().rfind("Nothing played", 0) == 0, "Capture now with nothing played says so");
  for (int i = 0; i < 5; ++i) { h.noteOn("keys", 60 + i, 0.9f); now += 0.25; h.noteOff("keys", 60 + i); now += 0.25; }
  check(h.waiting() == 5, "5 notes waiting");
  std::string msg = h.captureNow();
  check(S->tracks[0].clips.size() == 1 && S->tracks[0].clips[0].notes.size() == 5 && S->tracks[0].clips[0].start == 8 && S->tracks[0].clips[0].midi,
        "Capture MIDI now: a MIDI clip with 5 notes on Keys (played there) at bar 3 (the playhead's bar): " + msg);
  check(S->undoLabel() == "Capture MIDI", "one undo step 'Capture MIDI'");
  check(h.waiting() == 0, "nothing waits after the capture");
  S->undo();
  check(S->tracks[0].clips.empty(), "undo takes the clip away");
  // played on the audio track: it goes to the selected instrument track
  h.noteOn("vox", 50, 1); now += 1; h.noteOff("vox", 50);
  h.captureNow();
  check(S->tracks[1].clips.size() == 1, "notes played on an audio track go to the selected instrument track (Bass)");
  // chord lane: write, read back, chordAt
  check(writeChordLane(*S, {{4, 4, 7, "maj"}, {0, 4, 0, "maj"}, {8, 4, 9, "min"}}), "chord lane written");
  auto L = readChordLane(*S);
  check(L.size() == 3 && L[0].r == 0 && L[1].r == 7 && L[2].q == "min" && chordAt(L, 9)->r == 9 && !chordAt(L, 13), "chord lane reads back sorted; chordAt(9) = Am");
  check(S->undoLabel() == "Edit the chord lane", "the chord lane edit is one undo step");
}

// ---------------------------------------------------------------- chord match logic
void chordChecks() {
  check(libCount() == 80 && libGroupCount() == 10, "80 presets in 10 groups");
  int bad = 0;
  for (int k = 0; k < libCount(); ++k) {
    const ChordSet& s = libSet(k);
    for (int i = 0; i < 16; ++i) if (!s.has[i]) ++bad;
    if (s.group != k / 8) ++bad;
  }
  check(bad == 0, "every preset reads 16 chords in rows 1 and 2 (no token failed)");
  check(chordName(libSet(2).ch[0], libSet(2).cfg) == "Eb" && chordName(libSet(2).ch[5], libSet(2).cfg) == "Cm", "Ballad: flat names (Eb, Cm)");
  check(chordName(libSet(7).ch[2], libSet(7).cfg) == "C#m", "Anthem: sharp names (C#m)");
  check(libSet(5).ch[0].o == 3 && libSet(5).ch[0].q == "5" && libSet(5).ch[0].inv == 0, "Rock power: E5@3 in root position");
  check(libSet(27).ch[8].inv == 0 && libSet(27).ch[8].q == "m7", "UK garage row 2: Cm7^0");
  ChordSet d = defaultSet();
  check(d.name == "Pop in C" && chordName(d.ch[16], d.cfg) == "Fm6", "Pop in C, row 3 starts with the borrowed Fm6 (duo_test rowKeyC)");
  // next steps: every case of tools/edits/cmh/cmh_test.js
  ScaleKey C{0, "major"}, Am{9, "minor"};
  struct W { int r; const char* q; ScaleKey K; const char* want; };
  const W want[] = {{0, "maj", C, "F G A"}, {2, "min", C, "G F"}, {4, "min", C, "A F"}, {5, "maj", C, "C G"}, {7, "maj", C, "C A"},
                    {7, "7", C, "C A"}, {9, "min", C, "F D G"}, {11, "dim", C, "C"}, {4, "7", C, "A"}, {9, "7", C, "D"}, {2, "7", C, "G"},
                    {0, "7", C, "F"}, {10, "maj", C, "F C"}, {8, "maj", C, "A# C"}, {5, "min", C, "C"}, {7, "sus4", C, "=C A"},
                    {3, "dim7", C, "E"}, {1, "maj", C, "C"}, {9, "min", Am, "F G D"}, {11, "dim", Am, "E"}, {0, "maj", Am, "F G"},
                    {2, "min", Am, "E A"}, {4, "min", Am, "A F"}, {4, "7", Am, "A F"}, {5, "maj", Am, "G C"}, {7, "maj", Am, "C A"},
                    {7, "7", Am, "C"}, {8, "dim", Am, "A"}};
  std::string bads;
  for (const W& w : want) {
    NextSteps X = nextSteps(makeChord(w.r, w.q), w.K);
    std::string got = X.same ? "=" : "";
    for (size_t i = 0; i < X.pcs.size(); ++i) got += std::string(i ? " " : "") + NN[X.pcs[i]];
    if (got != w.want) bads += std::string(" ") + NN[w.r] + w.q + "->" + got;
  }
  check(bads.empty(), "next-chord rules: 28 cases of cmh_test.js" + bads);
  // the marks on Pop in C, played in the order of cmh_test.js (pads 92 93 94 98 85 99)
  ChordMatch m;
  RecSink rs;
  auto tap = [&](int x, int y) { m.press(x, y, 0.8f, &rs); m.release(x, y, &rs); };
  tap(0, 7); std::string aC = hintNames(m);
  tap(1, 7); std::string aG = hintNames(m);
  tap(2, 7); std::string aAm = hintNames(m);
  tap(6, 7); std::string aGs = hintNames(m);
  tap(1, 6); std::string aG7 = hintNames(m);
  tap(7, 7); std::string aB = hintNames(m);
  check(aC == "F G Am" && aG == "C Am" && aAm == "F Dm G" && aGs == "G C Am" && aG7 == "Cmaj7 Am7" && aB == "C",
        "hints after C G Am Gsus4 G7 Bdim: " + aC + " | " + aG + " | " + aAm + " | " + aGs + " | " + aG7 + " | " + aB);
  m.hintsOn = false;
  check(m.hintMap().empty(), "Hint the next chords off: no marks");
  m.hintsOn = true;
  // Melody fit
  auto e = easyNotes(makeChord(0, "maj"), C);
  check(e == std::vector<int>({0, 2, 4, 7, 9, 11}), "Melody over C in C major: C D E G A B (no F)");
  check(easyNotes(makeChord(9, "min"), C) == std::vector<int>({0, 2, 3, 5, 7, 10}), "Melody over Am in C: A B C D E G (no F)");
  tap(0, 7);  // C
  std::string pat;
  for (int x = 0; x < 8; ++x) pat += std::to_string(melodyPad(m.current(), *m.harm(), x, 0).m) + " ";
  check(pat == "48 50 52 55 57 59 60 62 ", "one step per pad right, root bottom left (C3): " + pat);
  check(melodyPad(m.current(), *m.harm(), 0, 1).m == 52, "a third per row up (E above C)");
  tap(2, 7);  // Am
  check(melodyPad(m.current(), *m.harm(), 0, 0).m == 45 && melodyPad(m.current(), *m.harm(), 0, 0).root, "over Am home is A2: within a fourth of the key note");
  ChordSet& ed = m.editable();
  ed.cfg.fit = "tones";
  check(melodyPad(m.current(), *m.harm(), 3, 0).m == 57 && melodyPad(m.current(), *m.harm(), 0, 1).m == 52, "Chord notes fit: A C E A..., a row up = 2 chord notes");
  ed.cfg.fit = "safe";
  tap(0, 7);
  check(melodyPad(m.current(), *m.harm(), 3, 0).m == 52, "Safe scale: the F over C plays E");
  ed.cfg.fit = "chord";
  // pad shades: last chord full, chords one step down, notes two steps, colour of the followed chord
  m.paint(rs);
  const auto& L = rs.last;
  check(L[56].shade == 0 && L[57].shade == 1 && L[0].shade == 2 && L[0].color == chordColor(m.current(), 0), "shades: last chord full, chords c+1, notes c+2 in its colour");
  check(L[0].level == 0 && L[2].level == 1 && L[1].level == 2, "note pad levels: root / chord note / in between");
  tap(2, 7);
  m.paint(rs);
  check(rs.last[0].color == chordColor(m.current(), 2) && rs.last[0].color != chordColor(m.current(), 0), "the note pads take Am's colour after Am");
  // notes out: chord pad -> half 0, note pad -> half 1, released on let go
  rs.log.clear();
  m.press(0, 7, 1, &rs);
  m.release(0, 7, &rs);
  m.press(0, 0, 1, &rs);
  m.release(0, 0, &rs);
  check(rs.log.size() == 8 && rs.log[0].rfind("0+", 0) == 0 && rs.log[3].rfind("0-", 0) == 0 && rs.log[6] == "1+48" && rs.log[7] == "1-48",
        "chord pad plays 3 notes on the top half, a note pad one on the bottom half, both released");
  // voicing
  check(chordNotes(makeChord(0, "maj"), "close", {}) == std::vector<int>({60, 64, 67}), "C close: 60 64 67");
  check(chordNotes(makeChord(7, "maj", 3), "close", {60, 64, 67}) == std::vector<int>({59, 62, 67}), "G after C: voice leading 59 62 67");
  check(chordNotes(makeChord(0, "maj"), "drop2", {}) == std::vector<int>({52, 60, 67}), "drop 2: 52 60 67");
  // copy-on-edit, rows, picker
  ChordMatch m2;
  int canon = -1;
  for (int i = 0; i < m2.count(); ++i) if (m2.set(i).name == "Canon") canon = i;
  m2.load(canon);
  m2.setRows(4);
  check(m2.current().name == "My Canon" && !m2.current().builtin && libSet(canon - 1).cfg.rows == 2 && m2.rows() == 4, "first edit of a built-in makes 'My Canon'; the built-in stays");
  auto G = pickGroups(m2);
  check(G.size() == 13 && G[3].heading == "Styles" && G[9].name == "Moods" && G[12].name == "Easy start", "picker: Yours (3) + 10 library groups");
  auto Gs = pickGroups(m2, "canon");
  bool found = false;
  for (auto& g : Gs) for (int i : g.items) if (m2.set(i).name == "Canon") found = true;
  check(found, "search 'canon' finds Canon");
  // prefs round trip
  std::string dir = (fs::temp_directory_path() / "fn-midiwin-prefs").string();
  fs::remove_all(dir);
  fs::create_directories(dir);
  frame::Prefs P(dir);
  Hub h1;
  h1.bind(P);
  h1.cm = m2;
  h1.cm.setPin(canon + 1, true);
  h1.saveCmb();
  Hub h2;
  h2.bind(P);
  check(h2.cm.own.size() == 2 && h2.cm.current().name == "My Canon" && h2.cm.rows() == 4 && h2.cm.current().ch[0] == m2.current().ch[0] &&
        chordName(h2.cm.current().ch[16], h2.cm.current().cfg) == chordName(m2.current().ch[16], m2.current().cfg),
        "your own sets, pins and the set in use come back from the settings");
}

// ---------------------------------------------------------------- windows, commands, PNGs
struct Rig {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf;
  std::string out;
  double now = 0;
  int W = 1280, H = 800;
  Rig(const std::string& dir, const std::string& o) : out(o) {
    fs::create_directories(dir);
    host.dir = dir;
    app = std::make_unique<AppCore>(host, 200, false);
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  }
  ui::Window& win() { return app->ui(); }
  void frame(double dt = 1 / 60.0) {
    now += dt;
    if (!app->needsFrame(now)) return;
    app->draw(surf->getCanvas(), W, H, 1, now);
  }
  void settle(double s = 0.3) { for (double t = 0; t < s; t += 1 / 60.0) frame(); }
  double shot(const std::string& name) {
    settle(0.3);
    auto t0 = std::chrono::steady_clock::now();
    const int N = 5;
    for (int i = 0; i < N; ++i) app->draw(surf->getCanvas(), W, H, 1, now, true);
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / N;
    SkPixmap pm;
    surf->peekPixels(&pm);
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
    return ms;
  }
  void click(SkPoint p) {
    app->pointer({PointerEvent::Move, p.x(), p.y(), 0, 1, 0});
    app->pointer({PointerEvent::Down, p.x(), p.y(), 0, 1, 0});
    app->pointer({PointerEvent::Up, p.x(), p.y(), 0, 1, 0});
  }
};

ui::View* findText(ui::View* v, const std::string& t) {
  if (v->describe() == t) return v;
  for (auto& k : v->children()) if (auto* f = findText(k.get(), t)) return f;
  return nullptr;
}

void windowChecks(const std::string& out) {
  Rig rig((fs::temp_directory_path() / "fn-midiwin-app").string(), out);
  Hub& h = hub();
  double clk = 1000;
  h.clock = [&clk] { return clk; };
  h.ring.forget();
  rig.app->arrangement()->openSong(testSong());
  rig.app->arrangement()->selTrack = 0;
  rig.settle();
  auto& R = rig.app->frame().cmds;
  check(R.find("transport.capture") && R.find("view.chordMemory") && R.find("browser.chords") && R.find("capture.window") && R.find("capture.history") &&
        R.find("chordMatch.hints"), "commands registered in the frame Registry");
  check(R.conflicts().empty(), "no shortcut conflicts (transport.capture = Shift+Primary+C)");
  check(R.find("transport.capture")->key == Key::C, "transport.capture has its shortcut");
  // something played over the last minute: two phrases on Keys, a bass line, filter moves
  clk = 940;
  for (int i = 0; i < 12; ++i) { h.noteOn("keys", 60 + (i * 5) % 12, 0.8f); clk += 0.3; h.noteOff("keys", 60 + (i * 5) % 12); clk += 0.2; h.control("keys", "Cutoff", 74, i / 12.0); }
  clk = 975;
  for (int i = 0; i < 16; ++i) { h.noteOn("keys", 64 + (i % 4) * 3, 0.8f); h.noteOn("bass", 36 + (i % 4) * 5, 1); clk += 0.4; h.noteOff("keys", 64 + (i % 4) * 3); h.noteOff("bass", 36 + (i % 4) * 5); clk += 0.1; }
  clk = 990;
  check(h.waiting() == 16, "16 notes of the last Keys phrase wait");
  ui::View* cw = openCapture(rig.win(), h);
  double msCap = rig.shot("capture-window");
  // drag across the Keys lane from ~45 s ago to ~5 s ago, then Keep this
  SkRect r = cw->winRect();
  float lx0 = r.left() + 14 + 96, lw = r.width() - 28 - 96;
  float y = r.top() + 14 + 40 + 20;
  auto xAgo = [&](double s) { return lx0 + lw - (float)(s / 60.0) * lw; };
  rig.app->pointer({PointerEvent::Move, xAgo(46.2), y, 0, 1, 0});
  rig.app->pointer({PointerEvent::Down, xAgo(46.2), y, 0, 1, 0});
  rig.app->pointer({PointerEvent::Move, xAgo(20), y, 0, 1, 0});
  rig.app->pointer({PointerEvent::Move, xAgo(5), y, 0, 1, 0});
  rig.app->pointer({PointerEvent::Up, xAgo(5), y, 0, 1, 0});
  double msSel = rig.shot("capture-window-selection");
  ui::View* keep = findText(cw, "Keep this");
  check(keep && keep->enabled(), "a drag across the Keys lane chooses notes (Keep this lights)");
  song::Song* S = rig.app->arrangement()->song();
  if (keep) rig.click({keep->winRect().centerX(), keep->winRect().centerY()});
  check(S->tracks[0].clips.size() == 1 && S->tracks[0].clips[0].notes.size() == 20,
        "Keep this places the 20 Keys notes played 46 to 5 s ago as a clip (got " + std::to_string(S->tracks[0].clips.empty() ? 0 : S->tracks[0].clips[0].notes.size()) + ")");
  rig.win().closeLayer(cw);
  rig.settle();
  ui::View* hw = openCaptureHistory(rig.win(), h);
  double msHist = rig.shot("capture-history");
  rig.win().closeLayer(hw);
  rig.settle();
  captureMenu(rig.win(), h, {300, 120});
  double msMenu = rig.shot("capture-menu");
  rig.win().closeLayersAbove(nullptr);
  rig.settle();
  // Chord Match window, a chord pressed with the mouse
  h.cm = ChordMatch();
  h.cm.topTrack = "keys";
  h.cm.bottomTrack = "bass";
  std::vector<std::string> outs;
  h.noteOut = [&outs](int half, const std::string& t, int p, float, bool on) { outs.push_back(std::to_string(half) + t + (on ? "+" : "-") + std::to_string(p)); };
  ui::View* cmw = openChordMatch(rig.win(), h);
  rig.settle();
  ui::View* pads = nullptr;
  std::function<void(ui::View*)> walk = [&](ui::View* v) { if (v->frame().width() > 470 && v->frame().width() < 480 && v->frame().height() > 470) pads = v; for (auto& k : v->children()) walk(k.get()); };
  walk(cmw);
  check(pads != nullptr, "the 8 x 8 pads are in the window");
  if (pads) {
    SkRect pr = pads->winRect();
    auto padAt = [&](int x, int y) { return SkPoint{pr.left() + x * 60 + 27, pr.top() + (7 - y) * 60 + 27}; };
    rig.app->pointer({PointerEvent::Move, padAt(2, 7).x(), padAt(2, 7).y(), 0, 1, 0});
    rig.app->pointer({PointerEvent::Down, padAt(2, 7).x(), padAt(2, 7).y(), 0, 1, 0});
    rig.app->pointer({PointerEvent::Up, padAt(2, 7).x(), padAt(2, 7).y(), 0, 1, 0});
    rig.click(padAt(1, 1));
  }
  check(h.cm.cur() == 2 && !outs.empty() && outs[0].rfind("0keys+", 0) == 0 && outs.back().rfind("1bass-", 0) == 0,
        "mouse on the pads: Am on the top track (Keys), a note on the bottom track (Bass)");
  check(h.ring.phrase("bass", h.now()).size() >= 1, "what Chord Match plays goes into the capture ring");
  double msCmb = rig.shot("chord-match");
  ui::View* pick = openChordPicker(rig.win(), h, {120, 90});
  double msPick = rig.shot("chord-match-picker");
  ui::View* canon = findText(pick, "Canon");
  if (!canon) {  // Canon is in Famous progressions: open that group
    ui::View* g = findText(pick, "Famous progressions");
    if (g) rig.click({g->winRect().centerX(), g->winRect().centerY()});
    rig.settle();
    canon = rig.win().hasLayer(pick) ? findText(pick, "Canon") : nullptr;
  }
  if (canon) rig.click({canon->winRect().centerX(), canon->winRect().centerY()});
  rig.settle();
  check(h.cm.current().name == "Canon", "picker: Famous progressions > Canon loads it");
  double msCmb2 = rig.shot("chord-match-canon");
  chordMatchMenu(rig.win(), h, {700, 120});
  rig.shot("chord-match-menu");
  rig.win().closeLayersAbove(nullptr);
  rig.win().closeLayer(cmw);
  rig.settle();
  check(!h.onCmbChange, "closing the window lets go of the hub");
  std::printf("ui ms per full frame: capture %.2f, capture+selection %.2f, history %.2f, menu %.2f, chord match %.2f / %.2f, picker %.2f\n",
              msCap, msSel, msHist, msMenu, msCmb, msCmb2, msPick);
  h.noteOut = nullptr;
}
}  // namespace

int main(int argc, char** argv) {
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  std::string out = "midiwin-out";
  for (int i = 1; i + 1 < argc; ++i) if (std::string(argv[i]) == "--out") out = argv[i + 1];
  fs::create_directories(out);
  auto t0 = std::chrono::steady_clock::now();
  captureChecks();
  songChecks();
  chordChecks();
  windowChecks(out);
  double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  std::printf("%d checks, %d failed, %.1f s\n", gChecks, gFails, s);
  return gFails ? 1 : 0;
}
