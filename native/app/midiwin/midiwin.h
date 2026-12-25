// Fortuan Native (task NGP, worker midiwin): Capture and Chord Match in the app: the hub that holds their state, the
// windows, and the commands (one install() call from app_core.cpp). docs/native-ui/capture-chordmatch.md.
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <string>

#include "core/ui/widgets.h"
#include "midiwin/capture.h"
#include "midiwin/chordmatch.h"
#include "midiwin/sinks.h"
#include "midiwin/sound.h"

namespace fn::frame { class AppFrame; class Prefs; class Registry; }
namespace fn::ui { class ArrangeScreen; }

namespace fn::midiwin {
class Hub;
void addChordSetsPage(Hub* h);  // chord_sets_page.cpp: the sets under the rows of Settings > Chord sets

class Hub {
 public:
  Hub();
  ~Hub();
  CaptureRing ring;
  ChordMatch cm;
  SoundBuffer sound;                      // the last seconds you heard (files/sound_keep.cpp wires it)
  NoteSink* sink = nullptr;               // where captures go (SongSink in the app, a test sink in tests)
  std::function<double()> clock;          // seconds (steady clock by default)
  // Chord Match's notes: half 0 = chords (top track), 1 = notes (bottom track); track = its id ("" = the selected track).
  // install() points this at the engine's live notes (task NGP2); tests set their own.
  std::function<void(int half, const std::string& track, int pitch, float vel, bool on)> noteOut;
  PadSink* push = nullptr;                // the Push profile (controllers stage) when one is connected
  // the presets on the Push's pads (as holding Note), without holding: set while a Push 1 is on, else empty
  std::function<bool()> presetsOnPads;
  std::function<void(bool)> showPresetsOnPads;

  // ---- note source: call these for every note played and controller moved on a track
  // age = how many seconds ago the key moved (a MIDI message's own time)
  void noteOn(const std::string& track, int p, float v, double age = 0);
  void noteOff(const std::string& track, int p, double age = 0);
  // task RECB: every note also goes here with the song beat it was heard at (NaN = stopped) and the loop's pass (Record)
  std::function<void(const std::string& track, int p, float v, bool on, double beat, int pass)> onNote;
  void control(const std::string& track, const std::string& label, int cc, double value);
  double now() const { return clock ? clock() : 0; }
  PlayedChord played;                     // for "Use what I just played"
  bool cmbMore = false;                   // the window shows its More settings
  int padSel = 0;                         // the chord pad the window edits (the one pressed last)
  uint64_t version = 0;                   // grows with every change the windows show
  std::function<void()> onChanged;        // and is told to the Capture button
  void changed() { ++version; if (onChanged) onChanged(); }

  // ---- Capture actions; each returns the message the app shows
  std::string captureNow();                                        // the last phrase of the played track
  std::string place(const std::vector<uint64_t>& ids, bool atPlayhead, const std::string& playedOn);
  // task CPH: chosen notes dragged out of the Capture window, dropped on track index `track` at song beat `beat` (one undo step)
  std::string placeAt(const std::vector<uint64_t>& ids, int track, double beat, const std::string& playedOn);
  // where a drop at a window point lands on the arrangement (set by install(); null = drop at the playhead on the selected track)
  struct DropSpot { bool ok = false; int track = -1; double beat = 0; SkRect row = SkRect::MakeEmpty(); float ppb = 12; };
  std::function<DropSpot(SkPoint win)> dropAt;
  std::string currentTrack() const;       // the track the capture follows (the selected one's id)
  int waiting() const;                    // notes of the last phrase not placed yet
  void forgetNotes(const std::vector<uint64_t>& ids);  // they leave the ring ("Forget this phrase")

  // ---- task CPT (Ilja, 24 Dec 2026: "improve Capture as much as possible"): the tempo of free playing. Notes played with
  // the song stopped have no song beats. With Find my tempo on, the beat is looked for in the playing (pulse.h):
  //  - a song without clips takes the tempo that was played (a whole number), in the same undo step as the clip;
  //  - a song with clips keeps its tempo: the beat is looked for near it and the phrase is laid onto the song's beats.
  // No steady beat found: the notes keep their seconds at the song's tempo, as before.
  enum class Beat { Auto, Half, Double, AsPlayed };  // per phrase: the beat as found, counted at half or twice the tempo, or not used
  struct Tempo {
    bool free = false;      // played with the song stopped, and Find my tempo is on
    bool blank = false;     // the song has no clips: it takes the tempo
    bool found = false;     // a steady beat was found in the playing
    double bpm = 0;         // the tempo found, counted as `pick` says
    double song = 120;      // the song's tempo
    Beat pick = Beat::Auto;
    Pulse pulse;            // as it is used (found = false with AsPlayed)
  };
  Tempo tempoOf(const std::vector<uint64_t>& ids) const;
  void pickTempo(const std::vector<uint64_t>& ids, Beat b);  // remembered for these notes (by the oldest of them)
  int tempoPicks = 0;  // grows with every pick
  // the notes as a clip: on the beat found in them where there is one; setBpm is filled in for a song without clips
  CapturedClip clipOf(const std::vector<uint64_t>& ids, bool atPlayhead);

  // ---- Listen (Ilja, 24 Dec 2026: redesign): captured notes play again on their track's instrument, as they were played
  // (a silence over 1.5 s is cut to that). They are not captured again. One at a time; listen() of new notes starts over.
  void listen(const std::vector<uint64_t>& ids);
  void stopListen();
  bool listening() const { return !fListen.ev.empty(); }
  const std::vector<uint64_t>& listenIds() const { return fListen.ids; }
  double listenAt() const;                // the moment sounding now, seconds on the steady clock of when it was played (NaN = silent)
  void listenTick();                      // sends the notes that are due and asks for the next wake
  std::function<void(const std::string& track, int pitch, float vel, bool on)> listenOut;  // install(): the engine's live notes
  std::function<void(double inSec)> listenWake;  // one call of listenTick() after this time
  std::function<void()> keepInput;        // the armed audio tracks' last seconds become clips (files/early.cpp)
  std::function<void()> onListen;         // it started or stopped (the open window's button)

  // ---- Chord Match: pad press/release from the window or the Push, notes to noteOut, lights to the Push
  void padDown(int x, int y, float vel);
  void padUp(int x, int y);
  void turnZone(int dial, int d);          // three zones: spice, width, strum, bass
  void chordBar(int64_t bar);              // a progression that plays by itself: the bar that runs now
  std::vector<int> strumNotes() const { return cm.strings(); }
  void strum(int string);                  // the touch strip crosses a string (0..11)
  void strumEnd();
  void zonesChanged();                     // kept in the settings, shown
  void strumTick();                       // plays the strummed notes that are due and asks for the next wake
  std::function<void(double inSec)> wakeIn;  // one call of strumTick() after this time (set by install(): the window's frame clock)
  void repaintPush();
  std::map<int, std::function<void()>> cmbWatch;  // task VMN: Settings > Chord sets follows the set in use and the pins
  std::function<void()> onCmbChange;     // the open Chord Match window repaints (set and cleared by it)
  void cmbChanged();

  // settings (Record and MIDI > Capture rows) and Chord Match state through the app's Prefs
  void bind(frame::Prefs& p);
  frame::Prefs* prefs = nullptr;
  void saveCmb();

 private:
  struct Out;
  std::unique_ptr<Out> fOut;
  std::map<uint64_t, Beat> fBeat;  // task CPT: the picks, by a phrase's oldest note
  struct Seen { uint64_t version = 0, last = 0; size_t n = 0; double song = 0; bool blank = false, on = false; Tempo t; };
  mutable std::map<uint64_t, Seen> fSeen;  // tempoOf's answers while nothing changed (the pointer rests on a phrase)
  struct Listen {
    struct Ev { double t; double was; std::string track; int p; float v; bool on; };  // t from the start; was = when it was played
    std::vector<Ev> ev;
    std::vector<uint64_t> ids;
    std::vector<std::pair<std::string, int>> sounding;  // track and pitch of the notes down now
    size_t i = 0;
    double t0 = 0;
  } fListen;
};
Hub& hub();  // the app's one hub

// ---- windows (layers of the window; each returns the layer)
ui::View* openCapture(ui::Window& w, Hub& h);            // what was played and heard as clips: drag one onto a track (capture_window.cpp)
ui::View* openCaptureHistory(ui::Window& w, Hub& h);     // the phrases, newest first; Place at the playhead / where played
ui::View* captureMenu(ui::Window& w, Hub& h, SkPoint at);  // the web's ck() menu
std::vector<ui::MenuItem> captureItems(ui::Window& w, Hub& h);     // its entries (the Capture window's gear shows them)
std::vector<ui::MenuItem> chordMatchItems(ui::Window& w, Hub& h);  // and those of chordMatchMenu
ui::View* openChordMatch(ui::Window& w, Hub& h);         // chord rows on top, notes below, top/bottom track
ui::View* openChordPicker(ui::Window& w, Hub& h, SkPoint at = {60, 60});  // the grouped preset picker
std::unique_ptr<ui::View> makeChordPicker(Hub& h);       // stage 9b: the same picker as a page (devices dock drawer)
ui::View* chordMatchMenu(ui::Window& w, Hub& h, SkPoint at);  // the web's cmbMenu()
ui::View* chordPadMenu(ui::Window& w, Hub& h, int pad, SkPoint at);  // the web's cmbPadMenu(): a pad's colour, effect, brightness

// registers the commands (transport.capture, view.chordMemory, browser.chords, capture.*, chordMatch.*) and wires the
// song adapter to the arrangement screen
void install(frame::AppFrame& f, ui::Window& w, ui::ArrangeScreen* arr, Hub& h = hub());
void registerCommands(frame::Registry& r, ui::Window& w, Hub& h);

}  // namespace fn::midiwin
