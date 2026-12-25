// Fortuan Native (task NUI stage 12): what a controller can see and do in the app. The controllers (Push 1, generic
// MIDI with MIDI learn) talk only to this interface; the app's screens (song, engine, devices, browser, Mixer, clip
// launcher) implement it. Tests use a made-up model. Everything is called on the UI thread.
#pragma once
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace fn::midiwin { class Hub; }

namespace fn::ctl {

struct CTrack {
  std::string id, name;
  uint32_t rgb = 0x7a8bff;  // the track colour (0xRRGGBB)
  bool inst = false;        // plays notes (instrument track)
  bool drum = false;        // a drum kit: the Push shows its 16 pads
  bool arm = false, mute = false, solo = false;
  bool group = false;
};

struct CParam {
  std::string id;      // the value engine's id: "hd:<track>" volume, "hp:<track>" pan, "fx:<track>:<dev>:<key>", "ms" master
  std::string name;    // "Cutoff"
  std::string text;    // "1.20 kHz"
  double norm = 0;     // 0..1
  bool bipolar = false;
  bool valid() const { return !id.empty(); }
};

struct CDevice {
  std::string name;
  bool track = false;  // the track's own controls (volume, pan, sends), not a device
  std::vector<std::string> params;  // ids in panel order
};

// One list of the browser on the Push display (groups, devices, presets)
struct CList {
  std::string title;
  std::vector<std::string> items;
  std::vector<uint32_t> colors;  // optional per item (group colours for the pad picture)
  int sel = 0;
  bool newTrack = false;  // Select makes a new track of it (an instrument), not a device on the selected one
};

// the clip Double and the Push's clip page work on: the launched loop of the track, else a selected clip of it, else the one
// at the playhead (else its first)
struct CClip {
  std::string id, name;        // id "" = no clip on this track
  bool slot = false;           // a loop of the clip launcher: it has no place in the song and no repeats
  double start = 0, len = 0;   // beats; len = all repeats together
  int repeats = 1;
  std::string startText, lenText;  // "5.1", "2 bars"
};

// Live (song/live_play.h): the song's parts in the order of the row on the screen. Session mode is its page on a controller
struct CPart {
  std::string name;
  uint32_t rgb = 0x7a8bff;
};
struct CLive {
  bool can = false;           // there is Live here; else Session mode is the clip launcher
  bool on = false;
  std::vector<CPart> parts;
  int part = -1;              // in your ears (-1: a stretch between two parts)
  int wait = -1, next = -1;   // chosen, takes over at its moment; what comes next by the part's rule
  bool stops = false;         // the rule of this part ends the song's playing
  int round = 1, times = 0;   // which time it plays, of how many (0 = until another is chosen)
  double left = -1;           // beats until the next one takes over, -1 = none does
  std::string when = "bar";   // "bar", "beat", "end", "now"
  std::string song, songSays; // the next song of the set list and how it stands ("" = there is none)
  bool songWaits = false;     // it takes over at its moment
};
struct CLiveRow {             // a track against the parts
  enum Clip : uint8_t { None, Muted, Sounds };
  std::vector<Clip> clips;    // one for each part
  bool held = false;
  int heldPart = -1;          // it stays in this one while the others go on
};

// ---- what the Push's pads draw like a small screen
struct CSection {             // a part of the song where it stands (beats)
  std::string name;
  uint32_t rgb = 0x7a8bff;
  double start = 0, len = 4;
};
struct CNote { int pitch = 60; double start = 0, len = 1; float vel = .8f; };  // from the clip's start
struct CStep {                // a drum step with how it is played
  bool on = false;
  float vel = .8f;
  double len = 1, shift = 0;  // in steps; shift -.25 .. .25
};

enum class Slot : uint8_t { Empty, Stopped, Playing, Queued, Recording };

struct CDrumPad {
  std::string name;
  uint32_t rgb = 0x555555;  // the pad type's colour (kick red, snare orange, ...); empty pads grey
  bool empty = true, mute = false;
};

class Model {
 public:
  virtual ~Model() = default;

  // ---- tracks
  virtual std::vector<CTrack> tracks() = 0;
  virtual int selectedTrack() = 0;   // index into tracks(), -1 none
  virtual void selectTrack(int i) = 0;
  virtual void setArm(int i, bool on) = 0;
  virtual void setMute(int i, bool on) = 0;
  virtual void setSolo(int i, bool on) = 0;
  // a Solo or record button pressed: one track at a time, as the settings say. other = with Shift, the other way round
  virtual void pressSolo(int i, bool /*other*/) { setSolo(i, !tracks()[(size_t)i].solo); }
  virtual void pressArm(int i, bool /*other*/) { setArm(i, !tracks()[(size_t)i].arm); }
  virtual void newTrack() {}                 // New: an instrument track after the selected one (inside its group)

  // ---- parameters (one id space with MIDI learn and automation)
  virtual CParam param(const std::string& id) = 0;
  virtual void setParam(const std::string& id, double norm) = 0;
  virtual void gestureBegin(const std::string& id) {}  // a hand is on a touch-sensitive knob
  virtual void gestureEnd(const std::string& id) {}   // a turn ended: one undo step per gesture
  virtual std::vector<CDevice> devices(int track) = 0;

  virtual std::string paramLabel(const std::string& id) { return param(id).name; }  // "Bass, Compressor: Threshold" ("" = not here)

  virtual double paramDefault(const std::string& id) { return id.rfind("hp:", 0) == 0 ? .5 : param(id).norm; }  // 0..1
  virtual std::string paramText(const std::string& id, double norm) { return {}; }  // what the knob would show at 0..1

  // ---- the app's commands (the Push editor's actions), and the return tracks (id, name) for the send knobs
  virtual void runCommand(const std::string& id) {}
  virtual bool commandOn(const std::string& id) { return false; }  // a switch that is on
  virtual std::vector<std::pair<std::string, std::string>> returns() { return {}; }

  // ---- the song's own controller mappings (ctl/maps.h), as the text of its "ctl" value
  virtual std::string songMaps() { return {}; }
  virtual void setSongMaps(const std::string& json) {}  // "" = none; one undo step

  // ---- notes played live (the engine's live queue; recorded when recording)
  virtual void note(int track, bool on, int pitch, float vel) = 0;
  virtual void pressure(int track, int pitch, float v) {}   // pitch -1 = the whole channel
  virtual void bend(int track, float v) {}                  // -1..1
  virtual void cc(int track, int num, float v) {}           // 0..1 (mod wheel = 1)
  virtual void allNotesOff() {}
  // MPE: a finger (channel 0..15) with its own bend ("bend", semitones) and pressure ("press", 0..1); "on" and "off" are its note
  virtual void mpe(int track, const char* kind, int channel, int pitch, float v) {}
  virtual void mpeTracks(const std::vector<int>& tracks) {}  // the tracks the fingers play from now on ({} = MPE is off)

  // ---- key of the song (pads in key)
  virtual int keyRoot() = 0;                       // 0 = C
  virtual std::string scaleName() = 0;             // "major"
  virtual std::vector<int> scale() = 0;            // semitones from the root
  virtual std::vector<std::string> scaleNames() = 0;
  virtual void setKey(int root, const std::string& scale) = 0;

  // ---- transport
  virtual bool playing() = 0;
  virtual bool recording() { return false; }
  virtual void play() = 0;
  virtual void stop() = 0;
  virtual void record() {}
  virtual double beat() = 0;            // the song position heard now
  virtual void setBeat(double b) {}     // move the song position
  virtual double bpm() = 0;             // the song's first tempo, what the tempo knobs turn
  virtual double tempoNow() { return bpm(); }  // the tempo at the song position
  struct BarPos { int bar = 0; double start = 0, len = 4, beat = 1; };  // 0-based; the bar's first beat and length, one count of it
  virtual BarPos barAt(double b) { const int k = (int)std::floor(b / 4 + 1e-9); return {k, k * 4.0, 4, 1}; }
  virtual void setBpm(double b) = 0;
  virtual bool metronome() { return false; }
  virtual void setMetronome(bool on) {}
  virtual bool loop() { return false; }
  virtual void setLoop(bool on) {}
  virtual void undo() {}
  virtual void redo() {}
  virtual void save() {}
  virtual void duplicate() {}
  virtual void deleteSel() {}
  virtual void quantize(int perBeat, double amount) {}  // grid = perBeat steps a beat (4 = 1/16), amount 0..1

  // ---- levels (Mixer mode on the pads, master meter); dB, -inf = silence
  virtual float levelDb(int track) { return -120; }
  virtual float masterDb() { return -120; }
  virtual bool mixerOpen() { return false; }
  virtual void openMixer(bool open) {}

  // ---- the clip of a track (Double, the clip page), the Master, recording and automation modes
  virtual CClip clip(int track) { return {}; }
  virtual std::string doubleClip(int track) { return {}; }   // a line that says what happened
  enum class ClipPart { Start, Length, Repeats };
  virtual void turnClip(int track, ClipPart part, int steps, double stepBeats) {}  // a knob; one undo step up to clipDone()
  virtual void clipDone() {}
  virtual std::vector<std::string> masterParams() { return {"ms"}; }  // the Master's volume, then its effects' knobs in chain order
  virtual void showMaster(bool on) {}                        // the Master is the one selected in the app
  virtual std::string nextAutoMode() { return {}; }          // Read, Write, Touch, Latch: the next one, by name
  virtual bool autoRecording() { return false; }             // one of the three that write is on
  virtual int fixedBars(bool* on = nullptr) { if (on) *on = false; return 4; }  // recordings end by themselves after so many bars
  virtual void setFixedBars(int bars, bool on) {}

  // ---- drum kits
  virtual std::vector<CDrumPad> drumPads(int track) { return {}; }
  // the step lane (Push drum mode): `count` steps from step `first` on, each `stepBeats` long, of one pitch in the track's MIDI clip under the playhead
  // (else its first). playStep = which of them the playhead is in (-1 none). setStep makes a clip when none.
  virtual std::vector<bool> steps(int track, int pitch, int count, double stepBeats, int* playStep, int first = 0) { if (playStep) *playStep = -1; return {}; }
  virtual double stepBeats(int track) { return 0; }  // how long the clip of the step lane is (0 = none yet)
  virtual void setStep(int track, int pitch, int step, double stepBeats, bool on, float vel) {}

  virtual CStep step(int track, int pitch, int step, double stepBeats) {
    const auto v = steps(track, pitch, 1, stepBeats, nullptr, step);
    CStep r;
    r.on = !v.empty() && v[0];
    return r;
  }
  virtual void shapeStep(int track, int pitch, int step, double stepBeats, const CStep& to) {}  // its strength, length, place; one undo step
  virtual bool clearPitch(int track, int pitch) { return false; }   // every note of a drum pad in that clip

  // ---- the song as a picture, its history, what is about to start
  virtual std::vector<CSection> sections() { return {}; }           // in the order they are played
  virtual double songBeats() { return 0; }                          // where the song ends
  // the clip under the playhead (else its first); at = how far the playhead is in it, -1 = it is not
  virtual std::vector<CNote> clipNotes(int track, double* len, double* at) { if (len) *len = 0; if (at) *at = -1; return {}; }
  virtual int undoSteps(std::string* last = nullptr) { return -1; } // how many can be taken back, and what the last was; -1 = not known
  virtual int redoSteps() { return -1; }
  virtual int countIn(double* part = nullptr) { return 0; }         // beats until it starts, now; part = how far through this one
  virtual double metroLevel() { return .7; }                        // 0..1
  virtual void setMetroLevel(double v) {}
  virtual bool loopRange(double* a, double* b) { return false; }
  virtual void setLoopRange(double a, double b) {}                  // and the loop is on
  virtual bool deleteTrack(int track) { return false; }

  // ---- Chord Match (midiwin): chords on the top pad rows, matching notes below. null = not in this app (tests, start screen)
  virtual midiwin::Hub* chordMatch() { return nullptr; }

  // ---- clip launcher (Session mode): track column x scene row
  virtual int scenes() { return 0; }
  virtual Slot slot(int track, int scene) { return Slot::Empty; }
  virtual uint32_t slotColor(int track, int scene) { return 0; }
  virtual void launch(int track, int scene) {}
  virtual void launchScene(int scene) {}
  virtual void stopTrack(int track) {}
  // ---- Live. livePart = a click on that part in the app's row; the number of parts = a new empty one, `copy` = a copy of the
  // playing one. The answer is a line for the display ("" = nothing to say)
  virtual CLive live() { return {}; }
  virtual CLiveRow liveRow(int track) { return {}; }
  virtual void setLive(bool on) {}
  virtual std::string livePart(int part, bool copy = false) { return {}; }
  virtual void liveHold(int track) {}  // hold it in its part, or let it go
  virtual void nextSong() {}           // the next song of the set list takes over; again = it does not

  // ---- browser on the Push display: kind 0 instruments and effects, 1 effects, 2 presets of the track's devices, 3 new track
  // three lists side by side: level 0 groups, 1 devices, 2 presets. path = the cursor of all three lists.
  virtual CList browse(int kind, int level, const std::vector<int>& path) { return {}; }
  virtual std::vector<int> browseStart(int kind, int device, int row = -1) { return {0, 0, 0}; }
  // ^ where the cursors start: device = the one on the knobs (index into devices()), row = a row of list 1 (presets)
  virtual void browseAdd(int kind, const std::vector<int>& path) {}   // Select: add / apply
  virtual void browsePreview(int kind, const std::vector<int>& path) {}  // presets: heard on the device while choosing
  virtual void browseCancel() {}                                         // left without Select: the device as it was

  // ---- where the Push works (the blue focus box): kind "track", "device", "tracks" (a bank of 8), "browser", "mixer"
  virtual void focus(const std::string& kind, int first, int count, int device) {}
};

// No song open (the start screen, the gallery): controllers light up and show the app, pads stay quiet.
class EmptyModel : public Model {
 public:
  std::vector<CTrack> tracks() override { return {}; }
  int selectedTrack() override { return -1; }
  void selectTrack(int) override {}
  void setArm(int, bool) override {}
  void setMute(int, bool) override {}
  void setSolo(int, bool) override {}
  CParam param(const std::string&) override { return {}; }
  void setParam(const std::string&, double) override {}
  std::vector<CDevice> devices(int) override { return {}; }
  void note(int, bool, int, float) override {}
  int keyRoot() override { return 0; }
  std::string scaleName() override { return "major"; }
  std::vector<int> scale() override { return {0, 2, 4, 5, 7, 9, 11}; }
  std::vector<std::string> scaleNames() override { return {"major"}; }
  void setKey(int, const std::string&) override {}
  bool playing() override { return false; }
  void play() override {}
  void stop() override {}
  double beat() override { return 0; }
  double bpm() override { return 120; }
  void setBpm(double) override {}
};

}  // namespace fn::ctl
