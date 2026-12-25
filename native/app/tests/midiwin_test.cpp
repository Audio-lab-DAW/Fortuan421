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
#include <thread>

#include "core/app_core.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "midiwin/midiwin.h"
#include "files/audio.h"
#include "midiwin/silence_gate.h"
#include "../../engine/mix/np_retro.h"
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
  r.set.autoPhrases = false;  // a set silence ends a phrase (the phrases found from the playing: phraseChecks)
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
        "history: 2 phrases, newest first, the older one lists Cutoff");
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
  size_t before = r.notes().size();
  r.prune(45);
  check(r.notes().size() == before && r.moves().empty(), "task CPH: notes stay however old (8), knob moves older than 30 s go");
  check(clampLength(10) == 30 && clampLength(600) == 300, "length 30 s .. 5 min");
  r.noteOn("keys", 80, 1, 46);
  check(r.held("keys") == 1 && r.openNotes(47).size() == 1, "a held note shows until now");
}

// ---------------------------------------------------------------- phrases: what belongs together (Ilja, 24 Dec 2026)
void phraseChecks() {
  auto play = [](CaptureRing& r, double at, int n, double every, double len, int p0 = 60) {
    for (int i = 0; i < n; ++i) { r.noteOn("keys", p0 + i % 12, 0.8f, at + i * every); r.noteOff("keys", p0 + i % 12, at + i * every + len); }
    return at + (n - 1) * every + len;  // its last release
  };
  {  // 120 bpm: a bar lasts 2 s, a phrase ends after 2.5 s of nothing
    CaptureRing r;
    check(std::fabs(r.pause(0) - 2.5) < 1e-9 && std::fabs(r.pause(0.125) - 2.5) < 1e-9 && std::fabs(r.pause(1) - 4) < 1e-9 && r.pause(5) == 8,
          "the pause that ends a phrase: a bar and a quarter, or four times the notes' spacing, 8 s at most");
    r.barSec = 0.8;
    check(r.pause(0.1) == 1.5, "never under 1.5 s (a fast song)");
    r.barSec = 2;
    double e = play(r, 10, 8, 0.25, 0.2);        // an idea
    e = play(r, e + 1.6, 8, 0.25, 0.2, 64);      // on after a rest of 1.6 s: the same phrase
    const double second = e + 3.2;               // a stop of 3.2 s: the next phrase
    e = play(r, second, 6, 0.25, 0.2, 67);
    auto P = r.phrases("keys");
    check(P.size() == 2 && P[0].notes.size() == 16 && P[1].notes.size() == 6 && std::fabs(P[1].a - second) < 1e-9 && P[1].unused == 6,
          "a rest of 1.6 s stays in the phrase, a stop of 3.2 s starts the next one (16 + 6 notes)");
    check(r.phrase("keys", e + 1).size() == 6, "Capture now takes the last phrase (6 notes)");
    // by hand: split inside the first, join again, join the two
    const PlayedNote* ninth = r.note(P[0].notes[8]);
    check(r.cutAt("keys", ninth->c0 - 0.01) && r.phrases("keys").size() == 3 && r.phrases("keys")[1].notes.size() == 8, "Split here: 8 + 8 + 6");
    check(!r.cutAt("keys", ninth->c0 - 0.01), "a split where a phrase starts already changes nothing");
    check(r.joinBefore(ninth->id) && r.phrases("keys").size() == 2, "Join with the phrase before: 16 + 6 again");
    check(r.joinBefore(P[1].id()) && r.phrases("keys").size() == 1 && r.phrases("keys")[0].notes.size() == 22, "the two joined by hand: one phrase of 22");
    r.forgetNotes(P[0].notes);
    check(r.notes().size() == 6 && r.phrases("keys").size() == 1, "Forget this phrase: its 16 notes leave the ring");
  }
  {  // slow playing: a short chord every 2.6 s is one phrase (the pause grows with the spacing); a held note bridges
    CaptureRing r;
    double e = play(r, 0, 6, 2.6, 0.3);
    check(r.phrases("keys").size() == 1, "slow playing, a note every 2.6 s: one phrase");
    r.noteOn("keys", 40, 1, e + 0.5);            // a bass note held for 12 s
    play(r, e + 9, 4, 0.5, 0.3, 72);             // a melody over it, 8.5 s later
    r.noteOff("keys", 40, e + 12.5);
    check(r.phrases("keys").size() == 1 && r.phrases("keys")[0].notes.size() == 11, "notes over a held note belong to its phrase");
    play(r, e + 30, 3, 0.5, 0.3);
    check(r.phrases("keys").size() == 2, "after a long stop: the next phrase");
  }
  {  // the set silence, as before
    CaptureRing r;
    r.set.autoPhrases = false;
    r.set.gapSec = 4;
    double e = play(r, 0, 4, 0.5, 0.3);
    play(r, e + 3.5, 4, 0.5, 0.3);
    check(r.phrases("keys").size() == 1, "a set silence of 4 s: 3.5 s of nothing stays in the phrase");
    r.set.autoPhrases = true;
    check(r.phrases("keys").size() == 2, "found from the playing, the same notes are two phrases");
  }
  {  // the sound lane's stretches: 10 s of sound, 2 s of nothing, 5 s of sound
    SoundBuffer B;
    B.send = [](const std::string& l, std::function<void(const std::string&)> done) {
      const frame::Json j = frame::Json::parse(l);
      std::string a = "{\"re\":\"retro\",\"ok\":true,\"rate\":48000,\"gen\":1,\"live\":false,\"w\":" + std::to_string(17 * 48000);
      if (j.find("since")) {
        const long long per = (long long)j.getNum("per"), last = 17LL * 48000 / 128 / per;
        a += ",\"first\":0,\"p\":[";
        for (long long i = 0; i < last; ++i) { const double t = (double)i * per * 128 / 48000; a += std::string(i ? "," : "") + (t < 10 || t >= 12 ? "0.5" : "0.0001"); }
        a += "]";
      }
      if (done) done(a + "}");
    };
    B.start(SoundBuffer::Mix);
    B.poll();
    auto P = B.parts();
    check(P.size() == 2 && P[0].a == 0 && std::fabs(P[0].b - 10) < 0.2 && std::fabs(P[1].a - 12) < 0.2 && std::fabs(P[1].b - 17) < 0.01,
          "sound: two stretches, 0..10 s and 12..17 s (a second of quiet divides them): " + std::to_string(P.size()));
    check(B.fresh() == 0, "what the buffer held already is no new sound");
    check(B.fresh() == 0.5f, "what came since then is");
  }
}

// ---------------------------------------------------------------- task CPH: play clock, 1,000 notes, sound gate
// ---------------------------------------------------------------- task CPT: the tempo of free playing
void pulseChecks() {
  // made-up playing: beats (in quarter notes) at a tempo, every press a little off, the tempo drifting by `drift` to the end
  uint32_t seed = 12345;
  auto rnd = [&seed] { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.0; };  // 0..1
  auto off = [&](double ms) { return (rnd() + rnd() + rnd() - 1.5) * ms / 1000 * 1.4; };          // about ms off, bell-shaped
  auto play = [&](const std::vector<double>& beats, double bpm, double ms, double drift = 0) {
    std::vector<double> t;
    const double L = beats.back() + 1;
    for (double b : beats) t.push_back(5 + b * 60 / bpm * (1 + drift * b / L / 2) + off(ms));
    std::sort(t.begin(), t.end());
    return t;
  };
  auto onPlace = [](const Pulse& p, const std::vector<double>& beats, double f = 1) {
    double worst = 0;
    for (size_t i = 0; i < beats.size(); ++i) worst = std::max(worst, std::fabs(p.at[i] - (beats[i] - std::floor(beats[0])) * f));
    return worst;
  };
  {  // quarter notes at 96
    std::vector<double> b;
    for (int i = 0; i < 12; ++i) b.push_back(i);
    Pulse p = findPulse(play(b, 96, 12));
    check(p.found && std::fabs(p.bpm - 96) < 1.5 && p.per == 4 && onPlace(p, b) < 0.1,
          "quarter notes at 96, each about 12 ms off: found 96, every note on its beat: " + std::to_string(p.bpm));
    Pulse h = p.scaled(0.5);
    check(std::fabs(h.bpm - p.bpm / 2) < 1e-9 && std::fabs(h.at[4] - p.at[4] / 2) < 1e-9, "the same counted at half the tempo: half the beats");
  }
  {  // a tune of quarters and eighths at 133 that slows down by 6 %
    std::vector<double> b = {0, 1, 1.5, 2, 3, 3.5, 4, 4.5, 5, 6, 7, 7.5, 8, 9, 9.5, 10, 11, 12, 12.5, 13, 14, 14.5, 15, 16, 17, 17.5, 18, 19, 20, 20.5, 21, 22, 23, 23.5, 24, 25, 26, 27, 27.5, 28, 29, 30, 30.5, 31};
    Pulse p = findPulse(play(b, 133, 10, 0.06));
    check(p.found && std::fabs(p.bpm - 133 / 1.03) < 3 && onPlace(p, b) < 0.15,
          "a tune at 133 that slows down by 6 %: the beat follows it, every note within a sixth of a beat of its place: " + std::to_string(onPlace(p, b)));
  }
  {  // triplets
    std::vector<double> b;
    for (int i = 0; i < 8; ++i) { b.push_back(i); if (i % 2 == 0) { b.push_back(i + 1 / 3.0); b.push_back(i + 2 / 3.0); } }
    Pulse p = findPulse(play(b, 104, 8));
    check(p.found && p.per == 3 && std::fabs(p.bpm - 104) < 2 && onPlace(p, b) < 0.1, "triplets at 104: a grid of three steps a beat: " + std::to_string(p.bpm));
  }
  {  // sixteenth notes at 100 while the song runs at 104: only a beat near the song's counts (133 as triplets does not)
    std::vector<double> b;
    for (int i = 0; i < 32; ++i) b.push_back(i * 0.25);
    Pulse p = findPulse(play(b, 100, 6), {104 * 0.87, 104 * 1.15, 104, 0.3});
    check(p.found && std::fabs(p.bpm - 100) < 1.5 && onPlace(p, b) < 0.08, "sixteenth notes at 100 beside a song at 104: found 100: " + std::to_string(p.bpm));
  }
  {  // a chord pressed within 20 ms is one event
    std::vector<double> t;
    for (int i = 0; i < 8; ++i) for (int k = 0; k < 3; ++k) t.push_back(2 + i * 0.5 + k * 0.01);
    Pulse p = findPulse(t);
    check(p.found && std::fabs(p.bpm - 120) < 1 && std::fabs(p.at[3] - 1) < 0.02 && p.at[5] - p.at[3] > 0.03 && p.at[5] - p.at[3] < 0.05,
          "chords at 120, their notes 10 ms apart: one beat each, and the notes keep their spread");
  }
  {  // no beat: notes at any moment
    int taken = 0;
    for (int n = 0; n < 40; ++n) {
      std::vector<double> t;
      for (int i = 0; i < 14; ++i) t.push_back(rnd() * 9);
      std::sort(t.begin(), t.end());
      taken += findPulse(t).found;
    }
    check(taken <= 4, "playing without a beat is left alone (of 40 tries taken for a beat: " + std::to_string(taken) + ")");
    check(!findPulse({1, 1.5, 2, 2.5}).found && !findPulse({}).found, "four notes are too few to tell");
  }
}

void tempoChecks() {
  auto s = testSong();
  song::Song* S = s.get();
  SongSink sink;
  sink.song = [S] { return S; };
  sink.beat = [] { return 0.0; };
  sink.selected = [] { return 0; };
  Hub h;
  double now = 100;
  h.clock = [&now] { return now; };
  h.sink = &sink;
  auto play = [&](int n, double every) {  // n notes, the song stands
    now += 20;
    for (int i = 0; i < n; ++i) { h.noteOn("keys", 60 + i % 5, 0.9f); now += every * 0.6; h.noteOff("keys", 60 + i % 5); now += every * 0.4; }
    return h.ring.phrase("keys", now);
  };
  auto starts = [&](const song::Clip& c) {
    std::vector<double> v;
    for (auto& n : c.notes) v.push_back(n.s);
    std::sort(v.begin(), v.end());
    return v;
  };
  auto whole = [](const std::vector<double>& v, double step) {
    double worst = 0;
    for (size_t i = 0; i < v.size(); ++i) worst = std::max(worst, std::fabs(v[i] - i * step));
    return worst;
  };
  // ---- a song without clips takes the tempo that was played
  check(sink.blank(), "the test song has no clips: it can take a tempo");
  auto ids = play(12, 0.625);  // 96 bpm
  Hub::Tempo T = h.tempoOf(ids);
  check(T.free && T.blank && T.found && std::fabs(T.bpm - 96) < 0.5, "12 notes played at 96 with the song stopped: the tempo is found: " + std::to_string(T.bpm));
  std::string msg = h.captureNow();
  check(S->bpm == 96 && S->tracks[0].clips.size() == 1 && whole(starts(S->tracks[0].clips[0]), 1) < 0.02 && S->tracks[0].clips[0].len == 12,
        "Capture: the empty song now runs at 96 and the notes stand on its beats, three bars: " + msg);
  check(msg.find("The song now runs at 96 bpm") != std::string::npos, "and the message says so");
  check(S->undoLabel() == "Capture MIDI", "the tempo and the clip are one undo step");
  S->undo();
  check(S->bpm == 120 && S->tracks[0].clips.empty(), "undo: the clip is gone and the song runs at 120 again");
  // ---- counted at half the tempo: the same notes are eighth notes at 48
  ids = play(12, 0.625);
  h.pickTempo(ids, Hub::Beat::Half);
  CapturedClip C = h.clipOf(ids, true);
  check(C.onBeat && C.setBpm == 48 && std::fabs(C.notes[2].s - 1) < 0.02, "Half: the song would take 48, the third note stands on beat 2");
  h.pickTempo(ids, Hub::Beat::AsPlayed);
  C = h.clipOf(ids, true);
  check(!C.onBeat && std::isnan(C.setBpm) && std::fabs(C.notes[1].s - 1.25) < 1e-6, "Not used: the notes keep their seconds at the song's 120 (1.25 beats apart)");
  h.pickTempo(ids, Hub::Beat::Auto);
  h.captureNow();
  check(S->bpm == 96, "back to the tempo as found: the song takes 96");
  // ---- a song with clips keeps its tempo: the phrase is laid onto its beats
  check(!sink.blank(), "with a clip the song keeps its tempo");
  ids = play(16, 0.59);  // about 101.7 bpm beside the song's 96
  T = h.tempoOf(ids);
  check(T.free && !T.blank && T.found && std::fabs(T.bpm - 60 / 0.59) < 1, "played at 102 beside the song's 96: found near the song's tempo: " + std::to_string(T.bpm));
  msg = h.placeAt(ids, 1, 8, "keys");
  check(S->bpm == 96 && S->tracks[1].clips.size() == 1 && whole(starts(S->tracks[1].clips[0]), 1) < 0.03,
        "dropped on Bass: the song stays at 96 and the 16 notes stand on its beats: " + msg);
  check(msg.find("laid onto the song's beat") != std::string::npos, "and the message says so");
  // far from the song's tempo: nothing is bent
  ids = play(12, 0.4);  // 150 bpm
  T = h.tempoOf(ids);
  C = h.clipOf(ids, true);
  check(!T.found && !C.onBeat && std::fabs(C.notes[1].s - 0.4 * 96 / 60) < 1e-6, "played at 150 beside a song at 96: left as played");
  // ---- switched off
  h.ring.set.findTempo = false;
  ids = play(16, 0.59);
  C = h.clipOf(ids, true);
  check(!h.tempoOf(ids).free && !C.onBeat && std::fabs(C.notes[1].s - 0.59 * 96 / 60) < 1e-6, "Keep the song's tempo: the notes keep their seconds");
  h.ring.set.findTempo = true;
  // ---- played while the song ran: the song's beats are the truth, nothing is looked for
  CaptureRing r;
  for (int i = 0; i < 8; ++i) { r.noteOn("k", 60, 1, i * 0.5, i * 1.0); r.noteOff("k", 60, i * 0.5 + 0.2, i * 1.0 + 0.4); }
  std::vector<uint64_t> all;
  for (auto& n : r.notes()) all.push_back(n.id);
  check(!r.playedFree(all), "notes played while the song ran have their beats: no tempo is looked for");
}

void holdChecks() {
  CaptureRing r;
  r.noteOn("keys", 60, 1, 0);
  check(std::fabs(r.clockPeek("keys", 0.8) - 0.8) < 1e-9, "play clock: runs while a note is held (0.8 s)");
  r.noteOff("keys", 60, 1);
  check(std::fabs(r.clockPeek("keys", 2) - 2) < 1e-9 && std::fabs(r.clockPeek("keys", 2.5) - 2.5) < 1e-9,
        "play clock: runs on for 1.5 s after the last note");
  check(std::fabs(r.clockPeek("keys", 100) - 2.5) < 1e-9 && std::fabs(r.clock("keys", 600) - 2.5) < 1e-9,
        "play clock: holds still during a pause (2.5 s at 100 s and at 600 s)");
  r.noteOn("keys", 62, 1, 700);
  r.noteOff("keys", 62, 704);
  const PlayedNote& n2 = r.notes().back();
  check(std::fabs(n2.c0 - 2.5) < 1e-9 && std::fabs(n2.c1 - 6.5) < 1e-9, "a note after the pause starts where the clock stood (2.5 .. 6.5)");
  check(std::fabs(r.clockPeek("keys", 800) - 8) < 1e-9, "after it: +1.5 s, then still (8 s)");
  r.control("keys", "Cutoff", 74, 0.5, 900);
  check(std::fabs(r.clockPeek("keys", 901) - 9) < 1e-9 && std::fabs(r.clockPeek("keys", 950) - 9.5) < 1e-9, "a knob move runs the clock 1.5 s too");
  check(r.clockPeek("bass", 950) == 0, "each track has its own clock (bass never played: 0)");
  // the last 1,000 notes per track, no time limit
  CaptureRing k;
  for (int i = 0; i < 1200; ++i) { k.noteOn("keys", 40 + i % 40, 1, i * 60.0); k.noteOff("keys", 40 + i % 40, i * 60.0 + 0.5); }
  for (int i = 0; i < 5; ++i) { k.noteOn("bass", 30, 1, 10 + i); k.noteOff("bass", 30, 10.5 + i); }
  k.prune(1200 * 60.0);
  size_t nk = 0;
  for (auto& q : k.notes()) nk += q.track == "keys";
  check(nk == 1000 && k.notes().size() == 1005, "1,200 notes over 20 hours: the last 1,000 of Keys stay, Bass keeps its 5");
  const PlayedNote* first = nullptr;
  for (auto& q : k.notes()) if (q.track == "keys") { first = &q; break; }
  check(first && std::fabs(first->t0 - 200 * 60.0) < 1e-6, "the oldest kept Keys note is note 200");
  // scroll back: to the oldest note with 90 % of a 60 s window shown; the notes there are found by play clock
  double now = 1200 * 60.0, vt = k.clockPeek("keys", now), back = k.backLimit("keys", now, 60);
  check(std::fabs(vt - 1200 * 2.0) < 1e-6 && std::fabs(back - (vt - first->c0 - 54)) < 1e-6, "Keys clock 2400 s (2 s per note); scroll back to the oldest note");
  check(k.betweenClock("keys", first->c0 - 0.1, first->c0 + 6.1).size() == 4, "notes chosen by play clock far back (4 notes in 6 s)");
  // sound lane: silence gate in front of the engine's capture ring (np_retro.h)
  al::np::Retro R;
  R.set(10, 48000);
  SilenceGate g;
  g.rate = 48000;
  std::vector<float> tone(480), quiet(480, 1e-5f);
  for (int i = 0; i < 480; ++i) tone[i] = 0.3f * std::sin(i * 0.05f);
  int blocks = 0;
  for (int i = 0; i < 100; ++i) gatedPush(R, g, tone.data(), tone.data(), 480), ++blocks;   // 1 s of sound
  bool stillAt1 = false;
  for (int i = 0; i < 300; ++i) { gatedPush(R, g, quiet.data(), quiet.data(), 480); if (i == 140) stillAt1 = g.active(); }  // 3 s below -74 dBFS
  uint64_t afterQuiet = g.written;
  for (int i = 0; i < 100; ++i) gatedPush(R, g, tone.data(), tone.data(), 480);  // sound again
  check(stillAt1 && afterQuiet == 48000 + 150 * 480, "sound gate: writes 1.5 s of silence, then stops (written " + std::to_string(afterQuiet) + ")");
  check(g.written == 2 * 48000 + 150 * 480 && R.cur.load()->w.load() == g.written && g.active(),
        "sound gate: positions count written samples; the ring got exactly those (" + std::to_string(g.written) + ")");
  (void)blocks;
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
  check(h1.cm.zones && h1.cm.rows() == 2, "three zones are how the pads lie from the start: two rows of chords");
  P.set("cmb.zones", frame::Json(false));  // the pads as they were before: as many rows as the set has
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
  rig.app->showArrangement(true);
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
  check(std::fabs(h.ring.clockPeek("keys", 990) - 16.9) < 1e-6 && std::fabs(h.ring.clockPeek("keys", 2000) - 16.9) < 1e-6,
        "the Keys lane's clock stands at 16.9 s during the pause (it ran only while playing): " + std::to_string(h.ring.clockPeek("keys", 990)));
  ui::View* cw = openCapture(rig.win(), h);
  double msCap = rig.shot("capture-window");
  // a shelf and its clips, as its describe() tells: track, left edge, width
  auto shelfOf = [&](ui::View* win, const char* what) {
    ui::View* r = nullptr;
    std::function<void(ui::View*)> w = [&](ui::View* v) { if (v->describe().rfind(what, 0) == 0) r = v; for (auto& k : v->children()) w(k.get()); };
    w(win);
    return r;
  };
  struct Clip { std::string track; SkRect r; };  // window points
  auto clipsOf = [&](ui::View* shelf) {
    std::vector<Clip> out;
    const std::string d = shelf->describe();
    const SkRect r = shelf->winRect();
    for (size_t p = d.find('['); p != std::string::npos; p = d.find('[', p + 1)) {
      const size_t q = d.find(':', p);
      float x = 0, w = 0;
      std::sscanf(d.c_str() + q, ":%f:%f", &x, &w);
      out.push_back({d.substr(p + 1, q - p - 1), SkRect::MakeXYWH(r.left() + x, r.top(), w, 96)});
    }
    return out;
  };
  ui::View* shelf = shelfOf(cw, "capture notes");
  auto clips = [&] { return clipsOf(shelf); };
  auto keysClip = [&](int n) { SkRect r = SkRect::MakeEmpty(); for (auto& c : clips()) if (c.track == "keys" && n-- == 0) r = c.r; return r; };
  auto body = [](SkRect r, float share = 0.5f) { return SkPoint{r.left() + 7 + share * (r.width() - 14), r.top() + 60}; };
  auto playOf = [](SkRect r) { return SkPoint{r.left() + 12, r.top() + 9}; };
  auto mouseAt = [&](PointerEvent::Kind k, SkPoint p, int clicks = 1, uint32_t mods = 0, int button = 0) { rig.app->pointer({k, p.x(), p.y(), button, clicks, mods}); };
  auto clickAt = [&](SkPoint p, uint32_t mods = 0) { mouseAt(PointerEvent::Move, p, 1, mods); mouseAt(PointerEvent::Down, p, 1, mods); mouseAt(PointerEvent::Up, p, 1, mods); };
  auto pull = [&](SkPoint a, SkPoint b, uint32_t mods = 0) {
    mouseAt(PointerEvent::Move, a, 1, mods);
    mouseAt(PointerEvent::Down, a, 1, mods);
    mouseAt(PointerEvent::Move, {(a.x() + b.x()) / 2, (a.y() + b.y()) / 2}, 1, mods);
    mouseAt(PointerEvent::Move, b, 1, mods);
    mouseAt(PointerEvent::Up, b, 1, mods);
  };
  ui::ArrangeScreen* A = rig.app->arrangement();
  song::Song* S = A->song();
  SkRect tr = A->timeline()->winRect();
  auto& V = A->view();
  const SkPoint drop{tr.left() + (float)((8.05 - V.x0) * V.ppb), tr.top() + A->rowTop(1) - V.y0 + A->rowHeight(1) / 2};
  auto phrasesOf = [&](const char* t) { return h.ring.phrases(t); };
  const SkPoint away{cw->winRect().left() + 100, cw->winRect().bottom() + 160};
  check(shelf && clips().size() == 3 && phrasesOf("keys").size() == 2 && phrasesOf("bass").size() == 1, "one shelf with three clips: two phrases on Keys, one on Bass");
  check(clips()[0].track == "keys" && clips()[0].r.left() == shelf->winRect().left() && clips()[2].r.right() < shelf->winRect().right(), "the oldest is on the left, all are seen");
  {  // Ilja, 25 Dec 2026: the window did not grow with a lane for a newly chosen track, so its rows lay on each other
    auto apart = [&] {
      std::vector<SkRect> r;
      for (auto& k : cw->children()) if (!k->hidden() && k->winRect().height() > 0 && !k->asWinTab()) r.push_back(k->winRect());
      for (size_t i = 1; i < r.size(); ++i) if (r[i].top() < r[i - 1].bottom() - 0.5f) return false;
      return r.size() >= 4 && r.back().bottom() <= cw->winRect().bottom();
    };
    const float high = cw->winRect().height();
    const int was = A->selTrack;
    bool ok = apart();
    for (int t : {2, 1, 0}) { A->selectTrack(t); for (int i = 0; i < 3; ++i) rig.settle(); ok = ok && apart() && cw->winRect().height() == high; }
    A->selectTrack(was);
    rig.settle();
    check(ok, "another track chosen: no row of the window lies on another, its height stays");
  }
  // ---- the pointer on a clip says what it is
  mouseAt(PointerEvent::Move, body(keysClip(1)));
  check(findText(cw, "Keys · 16 notes · about 120 bpm") != nullptr, "the pointer on the second Keys clip: Keys · 16 notes · about 120 bpm (the tempo found in it)");
  check(rig.win().cursorNow() == Cursor::Grab, "the pointer is a hand over a clip");
  double msHover = rig.shot("capture-phrase-hover");
  // ---- grab it and drag it onto a track, nothing chosen first (Ilja, 24 Dec 2026)
  {
    const size_t bass0 = S->tracks[1].clips.size();
    const int undo0 = (int)S->store().undoSteps().size();
    const size_t layers0 = rig.win().layers().size();
    const SkPoint from = body(keysClip(0));
    mouseAt(PointerEvent::Move, from);
    mouseAt(PointerEvent::Down, from);
    mouseAt(PointerEvent::Move, {from.x() + 12, from.y() + 12});
    mouseAt(PointerEvent::Move, drop);
    const bool ghost = rig.win().layers().size() == layers0 + 1 && cw->alpha < 0.5f;
    rig.shot("capture-phrase-drag");
    mouseAt(PointerEvent::Up, drop);
    rig.settle();
    check(ghost, "a press on a clip and a drag: its ghost follows, the window fades");
    check(S->tracks[1].clips.size() == bass0 + 1 && S->tracks[1].clips.back().notes.size() == 12 && std::fabs(S->tracks[1].clips.back().start - 8) < 1e-9,
          "the drop places the whole first phrase (12 notes) on Bass at beat 8, with nothing chosen before");
    check((int)S->store().undoSteps().size() == undo0 + 1 && S->undoLabel() == "Capture MIDI", "one undo step");
    check(rig.win().hasLayer(cw) && cw->alpha == 1, "the window stays open after the drop");
    check(phrasesOf("keys")[0].unused == 0 && phrasesOf("keys")[1].unused == 16, "the dropped phrase is marked as placed");
    rig.shot("capture-phrase-placed");
    S->undo();
    // a click chooses, Shift chooses up to there, a double-click keeps
    check(findText(cw, "Keep the latest") && findText(cw, "Keep the latest")->enabled(), "nothing chosen: Keep the latest");
    clickAt(body(keysClip(1)));
    check(findText(cw, "Keep this") && findText(cw, "Keep this")->enabled(), "a click on a clip chooses it (Keep this)");
    rig.shot("capture-clip-chosen");
    const std::string theme = rig.win().theme().id;
    rig.win().setTheme("light");
    rig.shot("capture-light-theme");
    rig.win().setTheme(theme);
    clickAt(body(keysClip(0)), kShift);
    mouseAt(PointerEvent::Move, away);
    check(findText(cw, "2 phrases · Keys · 28 notes · about 120 bpm") || findText(cw, "2 phrases · Keys · 28 notes"), "Shift-click: both phrases of Keys, 28 notes");
    check(findText(cw, "Keep these 2") != nullptr, "the button says so: Keep these 2");
    rig.shot("capture-phrases-chosen");
    clickAt(body(keysClip(1)));
    clickAt(body(keysClip(1)));
    check(findText(cw, "Keep the latest") != nullptr, "a click on the only chosen clip lets go of it");
    const size_t keys0 = S->tracks[0].clips.size();
    clickAt(body(keysClip(1)));
    mouseAt(PointerEvent::Down, body(keysClip(1)), 2);
    mouseAt(PointerEvent::Up, body(keysClip(1)), 2);
    check(S->tracks[0].clips.size() == keys0 + 1 && S->tracks[0].clips.back().notes.size() == 16, "a double-click on a clip keeps it (16 notes on Keys)");
    S->undo();
    h.ring.forget();  // the same playing again, nothing placed
    clk = 940;
    for (int i = 0; i < 12; ++i) { h.noteOn("keys", 60 + (i * 5) % 12, 0.8f); clk += 0.3; h.noteOff("keys", 60 + (i * 5) % 12); clk += 0.2; h.control("keys", "Cutoff", 74, i / 12.0); }
    clk = 975;
    for (int i = 0; i < 16; ++i) { h.noteOn("keys", 64 + (i % 4) * 3, 0.8f); h.noteOn("bass", 36 + (i % 4) * 5, 1); clk += 0.4; h.noteOff("keys", 64 + (i % 4) * 3); h.noteOff("bass", 36 + (i % 4) * 5); clk += 0.1; }
    clk = 990;
    for (int i = 0; i < 4; ++i) rig.settle();
    // Listen: the clip's play button; it is not captured again
    std::vector<std::string> heard;
    const auto keepOut = h.listenOut;
    h.listenOut = [&heard](const std::string& t, int p, float, bool on) { heard.push_back(t + (on ? "+" : "-") + std::to_string(p)); };
    const size_t ring0 = h.ring.notes().size();
    clickAt(playOf(keysClip(1)));
    check(h.listening() && heard.size() == 1 && heard[0] == "keys+64", "the play button of the second Keys clip starts it with its first note");
    check(findText(cw, "Keep the latest") != nullptr, "and chooses nothing");
    for (int i = 0; i < 30; ++i) { clk += 0.1; rig.frame(0.1); }
    rig.shot("capture-listen");
    check(heard.size() >= 10 && heard.size() < 16 && h.listening(), "after 3 s it is in the middle (" + std::to_string(heard.size()) + " note messages)");
    for (int i = 0; i < 60; ++i) { clk += 0.1; rig.frame(0.1); }
    int ons = 0, offs = 0;
    for (auto& e : heard) (e.find('+') != std::string::npos ? ons : offs)++;
    check(!h.listening() && ons == 16 && offs == 16, "it plays its 16 notes to the end and stops by itself");
    check(h.ring.notes().size() == ring0, "what Listen plays is not captured again");
    heard.clear();
    clickAt(playOf(keysClip(1)));
    clk += 0.2;
    rig.frame(0.2);
    clickAt(playOf(keysClip(1)));
    ons = offs = 0;
    for (auto& e : heard) (e.find('+') != std::string::npos ? ons : offs)++;
    check(!h.listening() && ons == offs && ons >= 1, "a second click stops it and lets go of what sounds (" + std::to_string(ons) + " on, " + std::to_string(offs) + " off)");
    h.listenOut = keepOut;
    // right-click: Split here, then join again by the ring. 3 s into the first phrase, which runs 5.8 s
    const SkPoint cut = body(keysClip(0), 2.95f / 5.8f);
    mouseAt(PointerEvent::Move, cut);
    mouseAt(PointerEvent::Down, cut, 1, 0, 1);
    mouseAt(PointerEvent::Up, cut, 1, 0, 1);
    rig.settle();
    ui::View* menu = rig.win().topLayer();
    ui::View* split = menu ? findText(menu, "Split here") : nullptr;
    check(split && findText(menu, "Listen") && findText(menu, "Join with the phrase before") && findText(menu, "Forget this phrase"), "right-click on a clip: Listen, Keep, Join, Split here, Forget");
    check(menu && findText(menu, "About 120 bpm") && findText(menu, "Not used: as played, at the song's 120 bpm"), "and the tempo found in it: About 120 bpm, or not used");
    rig.shot("capture-phrase-menu");
    if (split) rig.click({split->winRect().centerX(), split->winRect().centerY()});
    for (int i = 0; i < 4; ++i) rig.settle();
    check(phrasesOf("keys").size() == 3 && phrasesOf("keys")[0].notes.size() == 6 && clips().size() == 4, "Split here at 3 s: the first phrase ends before it (6 + 6 + 16), one clip more");
    check(h.ring.joinBefore(phrasesOf("keys")[1].id()) && phrasesOf("keys").size() == 2, "joined again");
    h.changed();
    for (int i = 0; i < 4; ++i) rig.settle();
    clk = 990;
  }
  // ---- a part: the chosen clip has handles. The right one pulled to the middle of 7.9 s leaves the first 8 of 16 notes
  SkRect k1 = keysClip(1);
  clickAt(body(k1));
  mouseAt(PointerEvent::Move, {k1.right() - 3, k1.top() + 60});
  check(rig.win().cursorNow() == Cursor::SizeH, "the ends of a chosen clip can be pulled");
  pull({k1.right() - 3, k1.top() + 60}, body(k1, 3.8f / 7.9f));
  mouseAt(PointerEvent::Move, away);
  double msSel = rig.shot("capture-window-selection");
  check(findText(cw, "A part of it · Keys · 8 notes") || findText(cw, "A part of it · Keys · 8 notes · about 120 bpm"), "the right handle pulled to the middle: 8 of the 16 notes");
  ui::View* keep = findText(cw, "Keep this part");
  check(keep && keep->enabled(), "the button says Keep this part");
  if (keep) rig.click({keep->winRect().centerX(), keep->winRect().centerY()});
  check(S->tracks[0].clips.size() == 1 && S->tracks[0].clips[0].notes.size() == 8,
        "it places those 8 notes as a clip (got " + std::to_string(S->tracks[0].clips.empty() ? 0 : S->tracks[0].clips[0].notes.size()) + ")");
  // Alt draws a part in one go, on a clip that was not chosen; a long pause changes nothing on the shelf
  clk = 1500;
  for (int i = 0; i < 4; ++i) rig.settle();
  check(clips().size() == 3 && keysClip(1).width() == k1.width(), "after a long pause the clips lie where they were");
  pull(body(k1, 1.9f / 7.9f), body(k1, 5.8f / 7.9f), kAlt);
  int chosen = 0;
  mouseAt(PointerEvent::Move, away);
  for (int n = 1; n <= 16; ++n) for (const char* t : {"", " · about 120 bpm"}) if (findText(cw, "A part of it · Keys · " + std::to_string(n) + " notes" + t)) chosen = n;
  check(chosen == 8, "Alt and a drag choose a part in one go (" + std::to_string(chosen) + " notes)");
  // that part dragged out onto Bass at beat 8
  const size_t layersBefore = rig.win().layers().size();
  const SkPoint inPart = body(k1, 0.5f);
  mouseAt(PointerEvent::Move, inPart);
  mouseAt(PointerEvent::Down, inPart);
  mouseAt(PointerEvent::Move, {inPart.x() + 20, inPart.y() + 20});
  mouseAt(PointerEvent::Move, drop);
  bool ghost = rig.win().layers().size() == layersBefore + 1 && cw->alpha < 0.5f;
  double msGhost = rig.shot("capture-drag-ghost");
  check(ghost, "dragging the part shows a ghost and fades the window");
  int undoBefore = (int)S->store().undoSteps().size();
  size_t bassBefore = S->tracks[1].clips.size();
  mouseAt(PointerEvent::Up, drop);
  rig.settle();
  check(S->tracks[1].clips.size() == bassBefore + 1 && std::fabs(S->tracks[1].clips.back().start - 8) < 1e-9 && (int)S->tracks[1].clips.back().notes.size() == chosen,
        "the drop places the chosen notes on Bass at beat 8 (the track and snapped beat under the pointer)");
  check((int)S->store().undoSteps().size() == undoBefore + 1 && S->undoLabel() == "Capture MIDI", "the drop is one undo step");
  check(rig.win().hasLayer(cw), "the window stays open after the drop");
  S->undo();
  check(S->tracks[1].clips.size() == bassBefore, "one undo takes the dropped clip away");
  // more phrases than the window is wide: the newest are seen, the wheel goes back to the oldest, a double-click beside returns
  for (int i = 0; i < 12; ++i) { for (int n = 0; n < 5; ++n) { h.noteOn("keys", 48 + n * 2, 1); clk += 0.4; h.noteOff("keys", 48 + n * 2); } clk += 30; }
  for (int i = 0; i < 4; ++i) rig.settle();
  check(clips().size() == 15 && std::fabs(clips().back().r.right() - shelf->winRect().right()) < 1, "15 clips: the newest at the right edge");
  ScrollEvent se;
  se.x = shelf->winRect().centerX(); se.y = shelf->winRect().centerY(); se.dy = -100;
  rig.app->scroll(se);
  const float x1 = clips()[0].r.left();
  for (int i = 0; i < 40; ++i) rig.app->scroll(se);
  check(x1 < shelf->winRect().left() && std::fabs(clips()[0].r.left() - shelf->winRect().left()) < 1, "the wheel scrolls back to the oldest");
  double msScroll = rig.shot("capture-window-scrolled");
  const SkPoint gap{clips()[0].r.right() + 4, shelf->winRect().top() + 50};
  mouseAt(PointerEvent::Move, gap);
  mouseAt(PointerEvent::Down, gap, 2);
  mouseAt(PointerEvent::Up, gap, 2);
  check(std::fabs(clips().back().r.right() - shelf->winRect().right()) < 1, "a double-click beside the clips goes back to the newest");
  // a held key: its clip grows while it is held
  h.noteOn("bass", 40, 1);
  clk += 1;
  for (int i = 0; i < 10; ++i) rig.frame(0.1);
  const float w1 = clips().back().r.width();
  clk += 6;
  for (int i = 0; i < 10; ++i) rig.frame(0.1);
  check(clips().size() == 16 && clips().back().track == "bass" && clips().back().r.width() > w1, "a held key: a clip on Bass that grows");
  rig.shot("capture-playing-now");
  h.noteOff("bass", 40);
  for (int i = 0; i < 6; ++i) rig.settle();
  // nothing moves: nothing is drawn
  {
    clk += 120;
    for (int i = 0; i < 6; ++i) rig.settle();
    const uint64_t d0 = rig.win().stats().framesDrawn;
    for (int i = 0; i < 20; ++i) rig.frame(0.1);
    check(rig.win().stats().framesDrawn == d0, "with nothing played the open window draws nothing (" + std::to_string(rig.win().stats().framesDrawn - d0) + " frames in 2 s)");
  }
  rig.win().closeLayer(cw);
  rig.settle();

  // ---- the history: a take dragged onto the arrangement (it alone, or with the chosen ones)
  ui::View* hw = openCaptureHistory(rig.win(), h);
  double msHist = rig.shot("capture-history");
  auto mouse = [&](PointerEvent::Kind k, SkPoint at, int clicks = 1) { rig.app->pointer({k, at.x(), at.y(), 0, clicks, 0}); };
  std::vector<ui::View*> rows;
  { std::function<void(ui::View*)> f = [&](ui::View* v) { if (v->describe().find(" note") != std::string::npos && v->canFocus()) rows.push_back(v); for (auto& k : v->children()) f(k.get()); }; f(hw); }
  check(rows.size() >= 3, "the history lists the takes (" + std::to_string(rows.size()) + ")");
  if (rows.size() >= 3) {
    const SkRect rr = rows[1]->winRect();
    const SkPoint from{rr.left() + 60, rr.centerY()};
    bassBefore = S->tracks[1].clips.size();
    const int undo0 = (int)S->store().undoSteps().size();
    mouse(PointerEvent::Move, from);
    mouse(PointerEvent::Down, from);
    mouse(PointerEvent::Move, {from.x() + 20, from.y() + 10});
    mouse(PointerEvent::Move, drop);
    rig.shot("capture-history-drag");
    check(hw->alpha < 0.5f, "dragging a take fades the history and shows a ghost");
    mouse(PointerEvent::Up, drop);
    rig.settle();
    check(S->tracks[1].clips.size() == bassBefore + 1 && std::fabs(S->tracks[1].clips.back().start - 8) < 1e-9 && !S->tracks[1].clips.back().notes.empty() &&
              (int)S->store().undoSteps().size() == undo0 + 1 && !rig.win().hasLayer(hw),
          "the take lands on Bass at beat 8, one undo step, and the history closes");
    S->undo();
    hw = openCaptureHistory(rig.win(), h);
    rig.settle();
  }
  rig.win().closeLayer(hw);
  rig.settle();

  // ---- the sound lane, with a made-up engine: 40 s of sound, then silence
  {
    auto& B = h.sound;
    const auto keepSend = B.send;
    const auto keepMic = B.microphone;
    { std::string err; S->writeAudio((std::filesystem::temp_directory_path() / "fn-midiwin-song" / "audio").string(), err); }
    std::vector<std::string> lines;
    double wsec = 40;
    bool live = true;
    int src = -1, sec = 0;
    B.send = [&](const std::string& l, std::function<void(const std::string&)> done) {
      lines.push_back(l);
      const frame::Json j = frame::Json::parse(l);
      if (j.find("src")) src = j.get("src") == "input";
      if (j.find("sec")) sec = (int)j.getNum("sec");
      std::string a = "{\"re\":\"retro\",\"ok\":true,\"rate\":48000,\"gen\":" + std::to_string(src + 5) + ",\"live\":" + (live ? "true" : "false") + ",\"w\":" + std::to_string((long long)(wsec * 48000));
      if (j.find("since")) {
        const long long first = (long long)j.getNum("since"), per = (long long)j.getNum("per"), last = (long long)(wsec * 48000 / 128 / per);
        a += ",\"first\":" + std::to_string(first) + ",\"p\":[";
        for (long long i = first; i < last; ++i) { char t[16]; std::snprintf(t, sizeof t, "%s%.3f", i > first ? "," : "", 0.5 + 0.4 * std::sin(i * 0.05)); a += t; }
        a += "]";
      }
      if (j.find("out")) {
        files::Pcm p;
        p.L.assign((size_t)j.getNum("n"), 0.25f);
        std::string err;
        files::WriteOpts wo;
        wo.bits = 32;
        files::writeAudio(j.get("out"), p, wo, err);
        a += ",\"frames\":" + std::to_string(p.L.size()) + ",\"fileRate\":48000";
      }
      if (done) done(a + "}");
    };
    B.microphone = [](bool) { return 1; };
    B.listen(SoundBuffer::Off);
    ui::View* sw = openCapture(rig.win(), h);
    rig.shot("capture-sound-off");
    auto button = [&](const char* t) { ui::View* r = nullptr; std::function<void(ui::View*)> f = [&](ui::View* v) { if (v->canFocus() && v->describe() == t) r = v; for (auto& k : v->children()) f(k.get()); }; f(sw); return r; };
    auto press = [&](ui::View* v) { if (v) rig.click({v->winRect().centerX(), v->winRect().centerY()}); };
    ui::View* lane = shelfOf(sw, "capture sound");
    check(lane && lane->hidden(), "sound off: no shelf for it, only the choice");
    press(button("Mix"));
    for (int i = 0; i < 4; ++i) rig.settle();
    check(src == 0 && sec == 60 && B.source() == SoundBuffer::Mix && rig.app->frame().prefs.text("capture.sound") == "mix", "Mix turns the buffer on and is remembered");
    auto one = [&] { const auto c = clipsOf(lane); return c.empty() ? SkRect::MakeEmpty() : c[0].r; };
    // the 40 s of sound are one stretch, as wide as the shelf: a click chooses it, a drag takes it onto a track with nothing chosen first
    check(!lane->hidden() && B.parts().size() == 1 && std::fabs(B.parts()[0].b - B.parts()[0].a - 40) < 0.2, "the sound shelf holds one stretch of 40 s");
    check(clipsOf(lane).size() == 1 && std::fabs(one().width() - lane->winRect().width()) < 1, "it fills the shelf");
    auto at = [&](double s) { return body(one(), (float)(s / 40)); };
    mouse(PointerEvent::Move, at(20));
    check(rig.win().cursorNow() == Cursor::Grab && findText(sw, "0:40 of sound"), "a hand over the stretch of sound: 0:40 of sound");
    rig.shot("capture-sound");
    clickAt(at(20));
    check(button("Keep this") != nullptr, "a click on it chooses it");
    clickAt(at(20));
    check(button("Keep this") == nullptr, "another click lets go");
    const SkPoint onVox{tr.left() + (float)((8.05 - V.x0) * V.ppb), tr.top() + A->rowTop(2) - V.y0 + A->rowHeight(2) / 2};
    {
      const size_t vox0 = S->tracks[2].clips.size();
      mouse(PointerEvent::Move, at(20));
      mouse(PointerEvent::Down, at(20));
      mouse(PointerEvent::Move, {at(20).x() + 10, at(20).y() + 10});
      mouse(PointerEvent::Move, onVox);
      rig.shot("capture-sound-grab");
      mouse(PointerEvent::Up, onVox);
      rig.settle();
      check(S->tracks[2].clips.size() == vox0 + 1 && std::fabs(S->tracks[2].clips.back().start - 8) < 1e-6 && std::fabs(S->tracks[2].clips.back().len * 60 / S->bpm - 40) < 0.3 &&
                rig.win().hasLayer(sw),
            "the stretch grabbed and dropped on Vocals lies there at beat 8, 40 s long; the window stays open");
      S->undo();
    }
    // Listen to sound: the part is heard once, a line runs through it, nothing comes into the song
    {
      const int plays = A->engine().previewsPlayed, undo0 = (int)S->store().undoSteps().size();
      clickAt(playOf(one()));
      check(B.hearing() && A->engine().previewsPlayed == plays + 1, "the play button of a sound clip plays it");
      clk += 5;
      rig.frame(0.1);
      rig.shot("capture-sound-listen");
      clickAt(playOf(one()));
      check(!B.hearing(), "a second click stops it");
      clickAt(playOf(one()));
      clk += 41;
      for (int i = 0; i < 4; ++i) rig.frame(0.1);
      check(!B.hearing() && (int)S->store().undoSteps().size() == undo0, "it ends by itself after 40 s, the song is as it was");
    }
    // a part of 12 s with both handles, then Keep
    clickAt(at(20));
    pull({one().right() - 3, one().top() + 60}, at(30));
    pull({one().left() + 3, one().top() + 60}, at(18));
    mouse(PointerEvent::Move, away);
    check(button("Keep this part") && findText(sw, "A part of it · 0:12 of sound"), "both handles pulled: a part of 12 seconds");
    rig.shot("capture-sound-part");
    live = false;
    for (int i = 0; i < 4; ++i) rig.settle();
    A->locate(4);
    A->selectTrack(0);
    size_t tracks = S->tracks.size();
    int undo0 = (int)S->store().undoSteps().size();
    press(button("Keep this part"));
    rig.settle();
    check(S->tracks.size() == tracks + 1 && S->tracks[1].name == "Captured mix" && S->tracks[1].clips.size() == 1 && S->tracks[1].clips[0].name == "Mix · 0:12" &&
              std::fabs(S->tracks[1].clips[0].start - 4) < 1e-6 && std::fabs(S->tracks[1].clips[0].len * 60 / S->bpm - 12) < 0.15 && A->selTrack == 1,
          "Keep: a clip on a new track under the selected one, at the cursor while the song stands");
    check((int)S->store().undoSteps().size() == undo0 + 1 && S->undoLabel() == "Capture sound", "one undo step");
    // a part drawn with Alt, dragged onto that audio track
    pull(at(30), at(34), kAlt);
    SkPoint onAudio{tr.left() + (float)((8.05 - V.x0) * V.ppb), tr.top() + A->rowTop(1) - V.y0 + A->rowHeight(1) / 2};
    mouse(PointerEvent::Move, at(32));
    mouse(PointerEvent::Down, at(32));
    mouse(PointerEvent::Move, {at(32).x() + 10, at(32).y() + 10});
    mouse(PointerEvent::Move, onAudio);
    rig.shot("capture-sound-drag");
    mouse(PointerEvent::Up, onAudio);
    rig.settle();
    check(S->tracks.size() == tracks + 1 && S->tracks[1].clips.size() == 2 && std::fabs(S->tracks[1].clips[1].start - 8) < 1e-6 && std::fabs(S->tracks[1].clips[1].len * 60 / S->bpm - 4) < 0.2 && rig.win().hasLayer(sw),
          "a part of 4 s dropped on the audio track lies there at beat 8");
    rig.win().closeLayer(sw);
    rig.settle();
    S->undo();
    S->undo();
    check(S->tracks.size() == tracks, "undo takes both away");
    // closed: nobody asks for peaks
    lines.clear();
    for (int i = 0; i < 6; ++i) rig.settle();
    check(lines.empty(), "with the window closed nothing asks the engine");
    // the input: a refused microphone says so and changes nothing
    B.microphone = [](bool) { return -1; };
    B.listen(SoundBuffer::Input);
    check(B.source() == SoundBuffer::Mix && lines.empty(), "a refused microphone: the source stays");
    B.microphone = [](bool) { return 1; };
    B.listen(SoundBuffer::Input);
    check(src == 1 && lines.back().find("\"c1\":1") != std::string::npos && B.source() == SoundBuffer::Input, "Input listens to input 1+2");
    B.listen(SoundBuffer::Off);
    check(sec == 0, "Off frees the buffer");
    B.send = keepSend;
    B.microphone = keepMic;
    A->edited(true);
    rig.settle();
  }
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
  {  // the pad pressed last, by hand; the chord just played on any keyboard goes onto it
    midiwin::Chord d;
    check(detectChord({52, 55, 60}, &d) && d.r == 0 && d.q == "maj" && d.inv == 2 && d.o == 4, "E G C is C major on its second inversion");
    check(detectChord({57, 60, 64, 67}, &d) && d.r == 9 && d.q == "m7" && d.inv == 0 && d.o == 3, "A C E G is Am7");
    check(!detectChord({60}, &d), "one note is no chord");
    auto press = [&](const char* n) { ui::View* v = findText(cmw, n); if (!v) { check(false, std::string("Chord Match has ") + n); return; } rig.click({v->winRect().centerX(), v->winRect().centerY()}); rig.settle(); };
    h.padDown(2, 7, 0.8f);
    h.padUp(2, 7);
    check(h.padSel == 2, "a pressed chord pad is the one to edit");
    for (int p : {62, 65, 69}) h.noteOn("", p, 0.8f);
    for (int p : {62, 65, 69}) h.noteOff("", p);
    press("Use what I just played");
    check(h.cm.current().has[2] && h.cm.current().ch[2].r == 2 && h.cm.current().ch[2].q == "min" && h.cm.current().name == "My Canon", "Use what I just played: D minor, in your own copy of the preset (" + h.cm.current().name + ")");
    press("Dreamy");
    check(h.cm.current().ch[2].q == "maj7", "a mood sets the kind");
    press("Higher");
    check(h.cm.current().ch[2].o == 5, "an octave higher");
    press("→");
    check(h.padSel == 3 && h.cm.current().ch[3].q == "maj7", "the pad moves to the right");
    rig.shot("chord-match-pad");
    press("Clear this pad");
    check(!h.cm.current().has[3], "and can be cleared");
    // the whole preset: name, favourite, spread, strum with its timing, octave, key
    press("More settings");
    press("Drop 2");
    check(h.cm.current().cfg.vo == "drop2", "Spread: Drop 2");
    press("+1");
    check(h.cm.current().cfg.mo == 1, "note pads an octave higher");
    const int r0 = h.cm.current().ch[0].r;
    press("All higher");
    check(h.cm.current().ch[0].r == (r0 + 1) % 12, "the whole set a step higher");
    press("All lower");
    press("★");
    check(h.cm.pinned(h.cm.selected()), "favourite");
    ui::View* nm = findText(cmw, "Preset name");
    check(nm != nullptr, "the name can be edited");
    if (nm) {
      rig.click({nm->winRect().centerX(), nm->winRect().centerY()}); rig.settle();
      rig.app->key({true, false, Key::A, kPrimary});
      rig.app->text({"Sunset", false}); rig.settle();
      check(h.cm.current().name == "Sunset", "renamed (" + h.cm.current().name + ")");
      rig.app->key({true, false, Key::Enter, 0}); rig.settle();
    }
    rig.shot("chord-match-more");
    double clk2 = 100;
    auto oldClock = h.clock;
    h.clock = [&clk2] { return clk2; };
    auto on = [&] { int n = 0; for (auto& o : outs) n += o.find('+') != std::string::npos; return n; };
    auto off = [&] { int n = 0; for (auto& o : outs) n += o.find('-') != std::string::npos; return n; };
    h.cm.editable().cfg.cs = 50;
    outs.clear();
    h.padDown(0, 7, 0.8f);
    check(on() == 1, "Strum: the first note at once");
    clk2 += 0.03; h.strumTick(); check(on() == 1, "the second not before its time");
    clk2 += 0.03; h.strumTick(); check(on() == 2, "the second after 50 ms");
    h.padUp(0, 7);
    clk2 += 1; h.strumTick();
    check(on() == 2 && off() == 2 && h.cm.nextDue() < 0, "letting go drops the rest and ends what sounds");
    h.cm.editable().cfg.cs = 0;
    h.cm.editable().cfg.fit = "strum";
    h.cm.editable().cfg.ms = 20;
    h.cmbChanged(); rig.settle();
    rig.shot("chord-match-more-strum");
    outs.clear();
    h.padDown(0, 0, 0.8f);
    clk2 += 1; h.strumTick();
    const int all = on();
    h.padUp(0, 0);
    check(all >= 3 && off() == all, "Strum pad: the whole chord, one after the other (" + std::to_string(all) + ")");
    h.clock = [] { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
    // through the window's own clock, no test ticks
    h.cm.editable().cfg.fit = "chord";
    h.cm.editable().cfg.cs = 5;
    outs.clear();
    h.padDown(0, 7, 0.8f);
    for (int i = 0; i < 12; ++i) { std::this_thread::sleep_for(std::chrono::milliseconds(5)); rig.settle(); }
    check(on() >= 3, "the app's frame clock plays the strummed notes (" + std::to_string(on()) + ")");
    h.padUp(0, 7);
    h.clock = oldClock;
    h.cm.pushKey = [] { return PadKey{2, {0, 2, 4, 5, 7, 9, 11}}; };
    ChordSet& e = h.cm.editable();
    e.cfg.ks = ""; e.cfg.fit = "scale"; e.cfg.mo = 0;
    outs.clear();
    h.padDown(0, 0, 0.8f); h.padUp(0, 0);
    check(!outs.empty() && outs[0] == "1bass+50", "Key: Same as the Push starts on the Push's own key note (" + (outs.empty() ? "" : outs[0]) + ")");
  }
  chordMatchMenu(rig.win(), h, {700, 120});
  rig.shot("chord-match-menu");
  rig.win().closeLayersAbove(nullptr);
  rig.win().closeLayer(cmw);
  rig.settle();
  check(!h.onCmbChange, "closing the window lets go of the hub");
  std::printf("ui ms per full frame: capture scrolled %.2f, drag ghost %.2f\n", msScroll, msGhost);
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
  phraseChecks();
  pulseChecks();
  tempoChecks();
  holdChecks();
  songChecks();
  chordChecks();
  windowChecks(out);
  double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  std::printf("%d checks, %d failed, %.1f s\n", gChecks, gFails, s);
  return gFails ? 1 : 0;
}
