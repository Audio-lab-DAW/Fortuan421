// Fortuan Native (task NGP, worker midiwin): Capture and Chord Match in the app: the hub that holds their state, the
// windows, and the commands (one install() call from app_core.cpp). docs/native-ui/capture-chordmatch.md.
#pragma once
#include <functional>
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
  struct DropSpot { bool ok = false; int track = -1; double beat = 0; SkRect row = SkRect::MakeEmpty(); float ppb = 12;
    double page = -1; };  // page >= 0: over the Live page beside the song, at this beat of it (dropped files go there)
  std::function<DropSpot(SkPoint win)> dropAt;
  std::string currentTrack() const;       // the track the capture follows (the selected one's id)
  int waiting() const;                    // notes of the last phrase not placed yet

  // ---- Chord Match: pad press/release from the window or the Push, notes to noteOut, lights to the Push
  void padDown(int x, int y, float vel);
  void padUp(int x, int y);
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
};
Hub& hub();  // the app's one hub

// ---- windows (layers of the window; each returns the layer)
ui::View* openCapture(ui::Window& w, Hub& h);            // lanes on one scrolling timeline, drag = selection, Keep this
ui::View* openCaptureHistory(ui::Window& w, Hub& h);     // the takes, newest first; Place at the playhead / where played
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
