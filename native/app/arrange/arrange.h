// Fortuan Native (task NUI stage 6): the arrangement screen, first usable milestone. Open a .421 (or an old .audiolab),
// see the tracks, sections and clips, play it through 421Thalamus, scroll and zoom at display rate. Read-only editing for
// now, except what playing needs: mute, solo, tempo, loop, the play position.
//
// Layout: top bar (open, transport, tempo, clock, Snap, Time Machine) / overview map / [track headers | ruler + timeline].
// One view per area. Drawing rules (docs/perf/cpu-rules.md carried over): nothing owns a timer or loop; the screen ticks on
// the window's frame clock only while playing or loading; the playhead is an overlay that repaints nothing, meters only
// their own small boxes (30 a second), a scroll or zoom redraws the timeline once. Each clip's notes or waveform are
// recorded once into an SkPicture in beat units and replayed with a matrix, so zooming never rebuilds them.
#pragma once
#include <chrono>
#include <atomic>
#include <map>
#include <memory>
#include <thread>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "arrange/split_pan.h"
#include "arrange/note_art.h"
#include "arrange/playhead.h"
#include "core/ui/anim.h"
#include "core/ui/materials.h"
#include "arrange/bar_extras.h"
#include "arrange/frame_bars.h"
#include "arrange/kept_loops.h"
#include "arrange/loop_hand.h"
#include "arrange/song_edge.h"
#include "arrange/analyser.h"
#include "arrange/loudness.h"
#include "arrange/map_side.h"
#include "arrange/visualizer.h"
#include "arrange/tempo_orbit.h"
#include "clips/clips.h"
#include "core/ui/widgets.h"
#include "include/core/SkPicture.h"
#include "arrange/snap.h"
#include "song/live_log.h"
#include "song/live_play.h"
#include "song/arrange_range.h"
#include "song/engine.h"
#include "song/knobs.h"
#include "arrange/hdr_layout.h"
#include "arrange/master_map.h"
#include "song/song.h"

namespace fn::ui {

struct HearOne;
struct ScrubSound;
class ArrangeScreen;
class FloatHolder;
class NoteMarks;

// where the view is: shared by the ruler, timeline, headers and overview
struct ArrView {
  double x0 = 0;      // beat at the timeline's left edge
  double ppb = 12;    // points per beat
  float y0 = 0;       // vertical scroll (points)
  float rowH = 74, groupH = 74, laneH = 40;  // task WLP2: the web app's track rows (74 pt, groups the same)
  float scale = 1;    // every track's height times this (part of the view: an editor inside a clip puts it back with the rest)
  float masterH = 110;  // the add-track row (kAddH = 46) and the Master row (64) under the tracks
};

// what the pointer is over in the timeline (stage 7)
struct ArrHit {
  enum Zone { None, Body, Repeat, RepeatL, ResizeR, ResizeL, FadeIn, FadeOut, WarpMarker, Lane, FadeInCurve, FadeOutCurve, Gain, Blend, BlendL, BlendR, BlendMid, BlendCurve } zone = None;
  int track = -1, clip = -1, lane = -1, marker = -1;
  std::string clipId;
  std::string blend[2];  // Blend...: the two clips at the border
};

class ArrangeScreen;
class ArrCorner;
class ArrTempoRow;
class ArrTempoHead;
class WarpBar;
class ArrSectionRow;
struct Place;
class ArrCorner;
class AudioBar;
// the audio clip edit bar (stage 7b): shown while one audio clip is selected
class ClipBar : public Box {
 public:
  explicit ClipBar(ArrangeScreen* s);
  void sync();  // the selection or the clip changed
  const std::string& clipId() const { return fId; }
  NumberField *fGain = nullptr, *fFi = nullptr, *fFo = nullptr;
  Button *fWarp = nullptr, *fMode = nullptr, *fMute = nullptr;

 private:
  void fade(double fi, double fo);
  void setWarp(bool on);
  ArrangeScreen* fS;
  Label* fName = nullptr;
  std::string fId, fModeNow;
  bool fSync = false;
};

class LiveRow;
class LiveCell;
class HoldCol;
class ArrTimeline;
class LaneHand;
class RangeBox;
class ArrHeaders;
class ArrRuler;
// How a hit shows in the faint part of a sound wave, at the hardest hit: the share of white mixed in, and how solid it gets (0.45
// where nothing hits). Ilja, 24 Dec: "a mix between soft and strong", so halfway between 0.20 / 0.78 (soft) and 0.88 / 1.0 (strong)
struct WaveLook { float white = 0.54f, solid = 0.89f; };
extern WaveLook waveLook;
extern bool clipFull;   // clips are filled with their track's full colour (look.clipFill), else only their name strip is
extern float clipTint;  // the strength of a clip's body colour, 1 = the usual (look.clipAlpha)
class ArrOverview;
class SongOverview;
class ArrClock;
class MidiLights;
class HintLine;
class SettingsMark;
class BarShelf;
class ShelfGrip;
class MapHandle;
class MetroButton;
class LoopButton;
class PlayStop;
class RecordButton;
class MixerPanel;
class CaptureButton;
class ShelfButton;
class HistoryButton;
class BellButton;
class MagnetButton;
class KeysButton;
class KeysPart;
class CurveButton;
class BoltButton;
class AskButton;
class AutoEditor;
class MinuteWaker;
class PianoRoll;
class MasterPop;

// one control of the top or the bottom bar that can be hidden and renamed (the ids are the old app's)
struct BarLook;
struct BarControl {
  std::string id, name, tip, text;
  View* view = nullptr;
  Button* button = nullptr;
  View* group = nullptr;  // the button group it sits in
  View* home = nullptr;   // the group it was built in (another one, or none, while it stands by itself: bar_plan.cpp)
  float width = 0;      // its share of its button group
  bool keep = false;    // Fortuan always shows it
  bool rename = true;   // its text is a name (not a state such as "Read")
  bool gone = false;    // not there at all now: the button of a tool that was not added
  bool named = false;   // it shows a name of the user's
  bool off = false;     // not on the bar until the user puts it there (ui.hide.<id> = 0)
};

// an editor inside an audio clip that comes from outside the arrangement: its track grows, it draws on the clip and gets the
// presses there first
struct InClipEdit {
  virtual ~InClipEdit() = default;
  virtual const std::string& clipId() const = 0;  // "" = closed
  virtual int track() const = 0;                  // -1 = closed
  virtual float rowH() const = 0;
  virtual void place() = 0;                       // the view moved
  virtual void sync() = 0;                        // the song changed
  virtual bool escape() = 0;                      // false = nothing open
  virtual bool wheel(SkPoint p, float dy) = 0;    // false = not over it
  virtual void paintClip(SkCanvas* c, const Ctx& x) = 0;
  virtual bool press(int phase, SkPoint p, uint32_t mods, int clicks) = 0;
  virtual void close() = 0;
  virtual View* bar() = 0;                        // its round bar
};

// a window that shows its work on the audio clips while it is open (Remove silence): it draws in place of their waves and
// over the tracks, and gets the presses there first
struct ClipWork {
  virtual ~ClipWork() = default;
  virtual bool draws(const std::string& clipId) const = 0;
  virtual void drawClip(SkCanvas* c, const Ctx& x, const std::string& clipId, const SkRect& body, float x0, float ppb) = 0;
  virtual void drawOver(SkCanvas* c, const Ctx& x) = 0;
  virtual bool pointer(const PointerEvent& e, SkPoint p) = 0;  // false = the arrangement's own
  virtual bool cursor(SkPoint p, Cursor& c) const = 0;         // false = the arrangement's own
  virtual void escape() = 0;
};

class ArrangeScreen : public View, public ClipsHost {
 public:
  explicit ArrangeScreen(std::unique_ptr<song::Engine> engine);
  ~ArrangeScreen() override;

  // opens a song file; false + err when it cannot be read (the screen keeps what it had)
  // before: runs on the read song before it is shown (a kept song gets its own name and file back)
  bool open(const std::string& path, std::string& err, const std::function<void(song::Song&)>& before = nullptr);
  // open() in two parts, for the start-up splash: read() touches nothing of the app (the file, the song's own audio files),
  // so it may run on another thread while the window goes on drawing; openRead() shows what it read, on the UI thread
  std::unique_ptr<song::Song> read(const std::string& path, std::string& err, std::string& audioErr) const;
  bool openRead(std::unique_ptr<song::Song> s, const std::string& audioErr, const std::function<void(song::Song&)>& before = nullptr);
  // A song of the set list that the engine plays already (Engine::nextSong: Taken): shown as it plays, without a load or a stop.
  // The automation list is the one the engine was given with it
  const std::string& workDir() const { return fWorkDir; }
  struct Adopted { std::string part, autoText; std::vector<std::string> autoPids; uint32_t number = 0; };
  bool openSong(std::unique_ptr<song::Song> s, const Adopted* now = nullptr);  // a song already read
  std::function<void()> onSongDue;             // Live came to rest for the next song of the set list
  std::function<void(std::unique_ptr<song::Song>)> onPark;  // openSong hands over the song that was shown (else it is gone)
  // the song tabs of the top bar (core/song_tabs.cpp owns the songs)
  struct TabInfo { std::string name; bool dirty = false; };
  enum class TabAct { Pick, Close, Rename, Menu, Move };
  void setTabs(const std::vector<TabInfo>& tabs, int shown);
  double tabSignTurned() const;  // seconds the cartouche in the open song's tab has run (tests)
  SkRect tabSignBox() const;     // where it stands, window points; empty = the tab is too narrow for it
  std::string tabText() const;  // what the shown song's tab says
  std::function<void(int tab, TabAct act, SkPoint at, int to)> onTab;
  song::Song* song() const { return fSong.get(); }
  std::vector<song::Meter>& metersForTest() { return fMeters; }  // tests: the levels of the tracks
  song::Engine& engine() { return *fEngine; }

  // transport
  void togglePlay();
  void play(double beat);
  void stop();
  void home();       // Go to start: the playhead and the view
  void stopPress();  // the Stop button and its key: stops; stopped already, twice quickly: back to the start
  void toggleLoop();
  void loopTo(bool on, double a, double b);  // the loop around these beats, in one go
  // what both rulers' loop does: the loop as shown (loopNow) goes there, part of a drag until loopDone(). b <= a: no loop.
  // While a clip is open its own loop moves (no undo step, the song's loop stays as it is and comes back on close)
  void setLoopNow(bool on, double a, double b);
  void loopDone();
  void locate(double beat);   // the play position (plays from there when playing)
  // the playhead held by the mouse (ruler, Map; as in the web app): the song pauses while it is held and plays on from
  // where it is let go; it snaps to the grid (free = Alt or Shift: no snap)
  void grabPlayhead(double beat, bool free);
  void dragPlayhead(double beat, bool free);
  void dropPlayhead();
  bool holdingPlayhead() const { return fPhHeld; }
  // the bars' own windows (master_pop.cpp, tutorial.cpp)
  bool goToBar(const std::string& text);        // "33" or "33.2" = bar and beat; false = not a bar
  void askBar();                                // asks for it (a click on the BAR box)
  void toggleMasterPop();                       // the Mixer button's right-click: the master's fader and meters
  // The metronome's menu (metro_pop.cpp; Ilja, 24 Dec 2026): a right-click on the metronome. Everyday settings first,
  // "Advanced" opens the rest beside them. Its settings and sounds are cmds/metronome.h, which fills these in.
  void toggleMetroPop();
  View* metroPop() const { return *fMetroPop; }
  void metroSync();                             // a setting of the metronome changed somewhere: the open menu shows it
  void metroTapped(double bpm);                 // a tap set this tempo (0 = the first tap): the open menu's pad shows it
  bool metroAdvanced() const;
  View* metroPart(const std::string& what) const;  // tests: "easy", "more", "advanced" (the button), "tap", "beats", "count", "volume"
  void setMetroAdvanced(bool on);
  struct MetroHooks {
    std::function<double(const std::string& id)> num, numDefault;
    std::function<void(const std::string& id, double)> setNum;
    std::function<bool(const std::string& id)> flag;
    std::function<void(const std::string& id, bool)> setFlag;
    std::function<void(int level)> hear;        // that click once (2 accent, 1 beat, 3 soft, 4 between), while the song stands
    std::function<std::string(int n, int d)> levels;                       // the level of each beat of a bar of n/d
    std::function<void(int n, int d, const std::string& lv)> setLevels;    // "" = the usual ones
    std::function<int()> taps;                  // taps that still count (0 after a pause)
    std::function<void()> reset;                // every setting of the metronome back to its default
  } metro;
  MasterPop* masterPop() const { return *fMasterPop; }
  void setMaster(double db, bool commit);       // heard at once; commit = one undo step
  void nudgeMaster(float dy);                   // the wheel on the Mixer button
  void settleMaster();
  float masterPeak = 0;                         // the highest master level since the last Reset (1 = 0 dB)
  void toggleTutorial();                        // Point at things: a card at the pointer explains what is under it
  std::function<void()> onHelp;                 // the ? button: its menu (lessons/help_menu.cpp)
  View* tutorial() const { return *fTutorial; }
  Button* helpButton() const { return fHelpBtn; }
  bool playing() const { return fEngine->playing(); }
  double beatNow() const { return fBeat; }
  double cursor() const { return fCursor; }
  bool autoWarp = false;   // Settings: files that come in are warped to the song's tempo (timing/auto_warp.h)
  bool stopStays = false;  // Settings: after Stop the next Play goes on from there; else it starts where the last one did
  void pressStop();        // Stop as a person presses it (stop() is for the app's own reasons and leaves the start alone)
  double playBeat() const { return fBeat; }  // where the playhead is
  void setBpm(double b);
  void toggleTrack(int track, const char* key);  // "mute" | "solo"
  // ---- many_tracks.cpp: one hand, many tracks (Ilja, 24 Dec 2026)
  // Mute, Solo or record pressed and held: the pointer goes on over other tracks, and they get the same state. swipeOver
  // names the tracks it has passed by now; one it has left again is as it was. From the press to the release one undo step
  enum class Flag { Mute, Solo, Arm };
  bool flagOf(Flag what, int track) const;
  // One track at a time (Settings > Record and MIDI): a solo or an arm takes the others off, as in Ableton Live. The other way
  // round with Cmd / Ctrl (`other`): it adds then, and with the setting off it takes the others off
  bool soloOne = true, armOne = true;
  // A click on Mute, Solo or record of these tracks. held: swipeOver and swipeEnd follow, which ends its undo step
  void pressFlag(Flag what, const std::vector<int>& tracks, bool other = false, bool held = false);
  void swipeStart(Flag what, const std::vector<int>& first, bool on);
  void swipeOver(const std::vector<int>& tracks);
  void swipeEnd();
  bool swiping() const { return !fSwipe.first.empty(); }
  // Alt-click on Solo: only these tracks are soloed; again: the solos from before. True = they are the only ones now
  // held: swipeEnd ends its undo step
  bool soloOnly(const std::vector<int>& tracks, bool held = false);
  // The volume or pan of one of several selected tracks moves all of them: a volume by the same dB, a pan by the same way.
  // withStart: `from` = where the held one stood (a gain, or 0..1); withMove: it stands at `to` now (before the touchParam that
  // ends its undo step); withEnd after the last. all: every one goes to the same place (a double-click on a pan)
  static double moveWith(bool volume, double was, double from, double to);
  void withStart(int track, const std::string& key, double from, bool all = false);
  void withMove(double to);
  bool writing(const std::string& pid) const;   // this knob is written as automation now, or a clip gets its moves
  bool laneRuns(const std::string& pid) const;  // it has automation, and that is on
  void withEnd();
  // stage 8: the Mixer floats over the arrangement (X or the top bar's Mixer button)
  MixerPanel* mixer() const { return fMixer; }
  std::function<double()> countIn;  // task NGP6: before a play from stopped: the head start in ms (it arms the clicks), 0 = none
  View* userBar = nullptr;  // task NGP5: My toolbar (workshop/workshop.cpp fills it; hidden when empty)
  void toggleMixer();
  // the master's loudness (arrange/loudness.h): its button right of the Mixer button, its window
  LoudModel loud;
  LoudButton* loudButton() const { return fLoudBtn; }
  void toggleLoudness();
  // left of the song, from under the top bar down: the Browser stands there (devices/dock.h). The tracks move over for it.
  // w = how wide the room is, 0 = gone
  View* sideRoom() const { return fSideV; }
  void setSideRoom(float w);
  // the see-through analyser (arrange/analyser.h): its button left of the Mixer button, floating or docked around the arrangement
  Analysers analysers{loud};
  Visualizer viz{analysers};  // the master's pictures (Settings > Layout, right-click the Map)
  WebButton* spectrumButton() const { return fSpecBtn; }
  bool controlHidden(const BarControl& k) const;
  void toggleSpectrum();
  TempoOrbit* orbit() const { return fOrbit; }  // Settings > Look > Tempo orbit
  // ---- task WLP (stream 1): the web app's frame. The transport bar and the Map go under the devices dock: AppCore
  // takes them with takeBottom() and puts them last in the window's root (they stay with the screen when nobody does).
  std::unique_ptr<View> takeBottom() { return std::move(fBottomOwn); }
  View* bottom() const { return fBottom; }
  // the devices panel and the transport bar float over the foot of the tracks (float_glass.h); AppCore calls it after every layout
  FloatHolder* foot() const { return fFoot; }
  void placeFloats();
  // The Maps (map_docks.cpp). There is one, mapPanel(); others only while the user wants several at once.
  ArrMapPanel* mapPanel() const { return fMap; }
  const std::vector<ArrMapPanel*>& maps() const { return fMaps; }  // the first one is mapPanel()
  const MapDock& mapDock(int i = 0) const { return *fDocks[(size_t)i]; }
  MapDock* dockOf(const ArrMapPanel* m) const;
  MapHandle* tabOf(const ArrMapPanel* m) const { const MapDock* d = dockOf(m); return d ? d->tab : nullptr; }
  void placeMap(MapSide s);                       // mapPanel() stands there from now on, shown or not (its row among the bars: AppCore)
  void moveMap(ArrMapPanel* m, MapSide s);        // by hand; one that stands there already takes the place this one leaves
  bool severalMaps() const { return fSeveral; }
  void setSeveralMaps(bool on);                   // off: the others go, and are kept for the next time
  bool addMap(MapSide s);
  void removeMap(ArrMapPanel* m);
  void toggleMap(ArrMapPanel* m, bool slide);
  bool mapShown(const ArrMapPanel* m) const;
  ArrMapPanel* mapAt(MapSide s) const;            // the one that stands there, shown or not
  std::string otherMaps() const;                  // the added ones as text, kept with the app's settings
  void setOtherMaps(const std::string& text);
  void placeOthers();                             // the added ones stand after the bars again (the bars were put in another order)
  std::vector<View*> mapTabs() const;
  void otherAside(bool on);                       // the Browser needs the foot of the window: an added Map there steps aside
  void mapPlaceItems(std::vector<MenuItem>& v, ArrMapPanel* m);  // in every menu of a Map: where it sits, hide it
  std::function<void(MapSide)> onMapSide;         // mapPanel() was moved by hand
  std::function<void()> onOtherMaps;              // something about the added ones changed
  std::function<void(bool)> onSeveralMaps;        // switched in a menu
  // slide: shown out of hiding by hand, the Map comes in with a short slide (the tab, the commands)
  void toggleMap(bool slide = false);
  void showMap(bool on);
  bool mapShown() const;                 // in its place (not hidden, not only up while the pointer is there)
  // the hidden Map comes up at its edge (map_peek.cpp)
  bool mapPeeks = true;                  // Settings > Layout
  void mapPointer(const PointerEvent& e);  // every pointer event of the window
  bool mapUp() const { return !fDocks.empty() && fDocks[0]->home; }
  bool mapSliding() const { return !fDocks.empty() && fDocks[0]->slide; }  // shown by hand a moment ago: it slides into its place
  // the transport bar's parts that lie over it (bar_place.cpp): the second row with its grip, the Map's handle, the loop
  // dock's grip at the song start
  BarShelf* shelf() const { return fShelf; }
  ShelfGrip* shelfGrip() const { return fShelfGrip; }
  MapHandle* mapHandle() const { return fMapHandle; }
  View* topRow() const { return fTopRow; }  // the song tabs and the app window's own buttons
  View* overNotes = nullptr;                // what stands over the note window in the root (the keyboard piano)
  MetroButton* metronomeButton() const { return fMetro; }
  PlayStop* playStop() const { return fPlayStop; }     // the same button as playButton()
  RecordButton* recordLit() const { return fRecLit; }
  LoopButton* loopSign() const { return fLoopSign; }  // the same button as loopButton()
  void tabSignTo(double beat, double now, bool playing);
  void loopSignTo(double beat, bool looping);        // where the song is in the loop, for its picture
  void playBeatTo(double beat, bool playing);        // the beat of the bar, for the blocks under Play
  Button* autoModeButton() const { return fAutoMode; }
  void openShelf(bool on);
  void mapMenu(SkPoint at, ArrMapPanel* m);       // the right-click of a Map's tab and of the Spectrum's button in its corner
  std::vector<MenuItem> latencyItems();           // Low latency mode: on or off, and when
  std::vector<MenuItem> latencyMenu();            // the Low latency button's right-click: that, the buffer size and reduced latency when monitoring
  std::function<void(bool)> onMapShown;  // shown or hidden by hand (AppCore remembers it)
  // Settings > Layout: the rows of the window. topSlot() lies between the tab bar and the tracks; AppCore puts the
  // devices dock, the transport bar and the Map there or into bottom(), in the chosen order
  View* topSlot() const { return fTopSlot; }
  void showTopBar(bool on);  // Focus hides it
  // room for the window's own buttons at the two ends of the tabs' row, and its least height (points)
  void setWindowRoom(float left, float right, float minH);
  View* transportRow() const { return fTransportRow; }
  void setHeadersRight(bool on);
  bool headersRight() const { return fHdrRight; }
  CpuMeter* cpuMeter() const { return fCpu; }
  SettingsMark* settingsMark() const { return fMark; }
  void frameStateChanged();  // on/off looks of the bars follow (commands' checked states, loop, tool, follow)
  std::function<float()> devicesHeight;                 // set by AppCore: the devices panel's height, also while it is hidden
  std::function<void(const std::string&)> runCmd;        // set by AppCore: runs a command of the app's registry
  std::function<bool(const std::string&)> cmdOn;         // a command's checked state
  // ---- the bars' right-click menus (bar_menus.cpp): hooks set by AppCore
  std::function<bool(const std::string&)> hasCmd;        // the app has this command
  std::function<std::string(const std::string&)> pref;   // a setting as text ("" = its default)
  std::function<void(const std::string&, const std::string&)> setPref;  // "" = back to the default
  std::function<MenuItem(const std::string& id, const std::string& label)> prefItem;  // a setting as a menu row: a tick, or a list of its choices
  void cpuMenu();  // the arrow beside CPU: the heaviest tracks, the Mixer's performance impact and every setting that changes the load
  void addControlItems(std::vector<MenuItem>& items, const std::string& id);  // "Hide the ..." and "Customise the ..."
  void openBarMenu(View* at, std::vector<MenuItem> items);
  void hideControl(const std::string& id, bool hide);
  void renameControl(const std::string& id, const std::string& name);
  void customiseControl(const std::string& id);
  void barRightClick(View* at, const std::string& id);  // on a part without a menu of its own
  void askControlName(const std::string& id);
  // moving them and the Workshop's Controls page (controls.cpp); a key = a control's id, or "+" and the first id of a button group
  const std::vector<BarControl>& barControls() const { return fBarControls; }
  // ---- moving everything on the two bars by hand (bar_plan.cpp, bar_move.cpp). A plan names what stands on the top row and on
  // the transport bar from left to right, hidden parts too: a control's id; "|1" "|2" = the free room between the three parts of
  // the transport bar; "~..." = what is no control (the song tabs, the status line); "+id" = a group that stays together
  struct BarPlan {
    std::vector<std::string> top, bar;
    bool operator==(const BarPlan& o) const { return top == o.top && bar == o.bar; }
  };
  BarPlan barPlan() const;
  void setBarPlan(const BarPlan& p);
  bool fitsTopRow(const std::string& id) const;   // it is no higher than the top row
  int homeBar(const std::string& id) const;       // 0 the top row, 1 the transport bar, 2 another row
  std::string barState() const;                   // everything the user changed about the bars, as one text
  void setBarState(const std::string& s);
  std::vector<std::pair<std::string, std::string>> savedBars() const;  // name and state
  void saveBar(const std::string& name, const std::string& state);     // state "" = take it off the list
  void askLine(const std::string& title, const std::string& hint, const std::string& now, const std::string& holder, const std::string& ok, std::function<void(std::string)> done);
  void moveButtons(const std::string& grab = "");  // everything on the bars can be dragged now; grab = the part under a held pointer
  bool movingButtons() const;
  bool holdMoves(const View* v) const;             // a press that rests on v starts it: the buttons, not the boxes with numbers
  View* transportBar() const { return fTransport; }
  View* barPart(const std::string& key) const;     // what a room or a group of a plan is on the screen
  void choosePicture(const std::string& id, SkRect near_, std::function<void()> changed = {});  // the other pictures of a button (bar_pics.cpp)
  void applyPictures();                                    // the buttons wear what the settings say
  void wakePictures();                                     // once a frame: does one of them have a reason to move?
  View* topBar() const { return fTopBar; }
  const BarControl* findControl(const std::string& id) const;
  std::string controlAt(const View* v) const;             // the control a view belongs to ("" = none)
  void moveControl(const std::string& key, int dir);      // one place earlier (-1) or later (1)
  void resetControl(const std::string& key);
  // the transport bar's islands (0 left, 1 centre, 2 right): a part stands in one, and can be sent to the end of another
  int islandOf(const std::string& key) const;             // -1: no part of the transport bar
  void setIsland(const std::string& key, int island);
  void pickControl(std::function<void(const std::string&)> done);
  // the extra parts of the transport bar (bar_extras.cpp)
  ExtraState extraState;
  std::string addExtra(const std::string& kind);           // its id
  void removeExtra(const std::string& id);
  void buildExtras();                                     // the bar follows the setting ui.extras
  void acted(double now) { fActedAt = now; }              // a click, a key, a wheel turn: the work timer counts a minute from it
  std::function<uint64_t()> midiClockSent;                // how many clock and time code messages went out (rest/midi_sync.cpp)
  void stepExtras(double now);                            // once a frame: what they show, and the song's work timer
  void mixerLook(const std::string& id);                  // Settings > Layout > Mixer button
  // ---- the moving buttons (live_moves.cpp)
  ShelfButton* browserButton() const { return fShelfB; }
  HistoryButton* historyButton() const { return fHistB; }
  BellButton* bellButton() const { return fBell; }
  MagnetButton* magnetButton() const { return fMagnet; }
  KeysButton* pianoButton() const { return fKeysLit; }
  CurveButton* curveButton() const { return fCurve; }
  BoltButton* boltButton() const { return fBolt; }
  AskButton* askButton() const { return fAsk; }
  std::function<std::vector<int>()> heldNotes;             // the notes that are held now, from any keyboard (midiwin)
  void lowLatencyShows();                                  // the button and the logo's dot: does it act now?
  // the moves that come by themselves now and then: plays what is due at `clock` (seconds) and says in how many seconds
  // to ask again. may = the app is in front and somebody is there
  double nowAndThen(double clock, bool may);
  std::function<void()> onNowAndThen;                      // ask again now: Low latency mode went on
  int faderTrack(int slider) const;  // the track whose fader slider 0..2 of the Mixer button stands for, -1 = none
  class MiniMixer* miniMixer() const { return fMini; }
  void mixerFaderDone();   // the move is written into the song
  void mixerFadersSync();  // the Mixer button's sliders read the faders again
  void mixerFader(int track, float pos);                  // a fader moves (track < 0 = the master): the Mixer button shows it
  void captureChanged();                                  // a note came in, or was captured
  CaptureButton* captureButton() const { return fCapture; }
  void partsMenu(LocatorLcd* l, SkPoint at);
  void shrinkBar(bool on);                                // Settings > Layout > Shrink the transport bar
  void shelfTab(bool on);                                 // Settings > Layout > Bar's hover row
  void barIslands(bool on);                               // Settings > Layout > Bar as three islands
  void midiSeen(int note);                                // a note came in from a keyboard or controller
  void midiLight(bool out);                               // any MIDI message came in (or went out): its light in the transport bar
  void midiThere(bool on);                                // a MIDI device is on: the lights have a place in the bar
  MidiLights* midiLights() const { return fMidiLights; }
  std::function<void()> wakeApp;                          // any thread: AppCore looks again soon (Host::wakeFromThread)
  const std::vector<BarExtra*>& extras() const { return fExtras; }
  void controlsPage();                                    // the page's list and buttons
  void applyControls();                                  // the bars follow the settings (hidden and renamed controls)
  void setFlash(const std::string& how);                 // the Play button's flash: "beat", "kick" or "" (off)
  float playFlash() const { return fPlayFlash; }
  std::function<void()> onSamples;                       // the Browser button: the devices dock's browser
  void soundChanged(bool reload);
  // sections.cpp / section_mixes.cpp
  void useMixHere(int section);            // the mix as it is becomes this section's own
  void tieMix(int section, const std::string& snapshot);  // "" = no mix of its own
  std::vector<MenuItem> sectionMixItems(int section);
  bool ownMix(int section) const;
  void refreshMaster();                    // its window, when it is open
  void holdMaster(double gain, bool stay = false);  // the Master's fader is in the hand: the sections leave it alone
  bool guardMoved();                       // the headroom guard turned the Master down: true = the sections' steps take it along
  double mixValue(const std::string& pid, double stored) const;  // the knob where the sections have it now, fades too
  bool undoRedo(bool redo);        // one step of the song's undo history; the screen and the engine follow  // the Mixer changed the song: headers redraw, a new scene when reload

  // ---- editing (stage 7)
  enum class Tool { Pointer, Scissors, Warp, Pitch, Pencil, Glue, Eraser, Mute, Fade, Marquee, Menu, Listen, Lasso };  // Warp (task NGP7, W): drag an audio clip's hits; Pitch (task NGP8): retune notes
  Tool tool = Tool::Pointer;
  // ---- more mouse tools (arrange/mouse_tools.h): one on a key held with a click, or on another mouse button; none until the
  // user adds them. What has to be pressed: the keys, and the button (0 left, 1 right, 2 middle, 3 and up the side buttons)
  struct MouseTrigger {
    uint32_t mods = 0;
    int button = 0;
    bool operator==(const MouseTrigger&) const = default;
  };
  struct MouseTool {
    MouseTrigger on;
    Tool tool = Tool::Marquee;
    std::string note;  // the note editor's tool: "" = the one that does the same there, "-" = none, else its id
    bool operator==(const MouseTool&) const = default;
  };
  const std::vector<MouseTool>& moreTools() const { return fMore; }
  void setMoreTools(std::vector<MouseTool> t);        // and into the settings
  int moreFor(uint32_t mods, int button) const;       // the one on this press, -1 = none
  // Which tool is in the hand is said here and nowhere else. A press keeps the tool it began with until the button is let go;
  // without a press it is the one whose key is held (the key pressed last), else the one whose modifiers are held
  void moreDown(int i);                               // a press began: with this one, or (-1) with the button's own tool
  void moreUp();                                      // that press is over
  void moreHeld(int i);                               // its modifiers are held over the tracks or the notes
  bool holdDown(Key k);                               // a key went down: true = a tool is on it, and in the hand until holdUp
  bool holdUp(Key k);
  void holdsEnd();
  int holdAt(Key k) const;                            // the tool on this key, -1 = none
  bool holdOn(Key k) const { return holdAt(k) >= 0; }  // there is a tool on this key
  int holding() const;                                // the one whose key is held, -1 = none
  int moreLit() const { const int h = fMorePress ? -1 : holding(); return fMorePress ? fMoreDown : h >= 0 ? h : fMoreHeld; }  // the one in use now
  bool ownHand() const;                               // the one in use has a key or a button of its own: nothing else is meant by it
  std::vector<MouseTrigger> placesOf(Tool t) const;   // everything this tool is on, the left and the right button too
  void placeChips(MenuItem& m, Tool t, int main = 0) const;  // the same as small chips at the right end of a menu's row; main = the button whose tool is the main one of that menu
  int moreShown() const;                              // the one the fourth button shows: in use now, else used last
  Tool toolNow() const { return fMoreDown >= 0 ? fMore[(size_t)fMoreDown].tool : tool; }   // what the press in the hand does
  Tool toolShown() const { return moreLit() >= 0 ? fMore[(size_t)moreLit()].tool : tool; }  // what a press would do now
  void moreMenu(int button, View* at);                // the menu of the third (0) or the fourth (1) button
  std::vector<MenuItem> moreItems(int i);             // what can be changed about one of them
  // ---- quick moves that last as long as a key or the mouse is held (arrange/quick.cpp; the keys: ease/holds.cpp)
  bool hearClip(const std::string& id, double beat);  // only this clip, from there; false = not now
  void hearEnd();                                     // the song, its playhead and the transport as they were
  const HearOne& hearing() const { return *fHear; }
  void scrubStart(double beat);                       // the song's sound under the hand, and the playhead with it
  void scrubTo(double beat);
  void scrubEnd();
  const ScrubSound& scrubbing() const { return *fScrub; }
  bool zoomKey = false, zoomOnce = false;             // the next press draws a box to zoom to: the key is held, or once from the menu
  void zoomToBox(const SkRect& r);                    // in the timeline
  bool boxShown() const;                              // the view is still the one a box made
  bool zoomBoxBack();                                 // the view from before the box; false = there is none
  song::Song::Chop chop;                              // the clips that are being chopped, chopN = the number shown on them
  int chopN = 0;
  std::function<void(int)> chopDrag;                  // the chop key is held: a drag steps the number
  void setTool(Tool t);
  void openWarpView(const std::string& clipId);
  void refreshRows() { updateRows(); viewChanged(); }  // a row's height changed from outside (the note editor in a clip)
  // task WLP5c: the note editor inside a clip zooms the arrangement to the clip and grows its track (the page's picFit), loops
  // the clip, and puts the view back on close. clipId empty = leave.
  // several clips (all, the first is clipId): they are zoomed to together and stand above each other, each in its own track;
  // the tracks between them fold away meanwhile
  void picFollow(int track, const std::string& clipId, std::vector<std::string> all = {});
  bool picOn() const { return fPicSaved; }
  bool picHas(const std::string& id) const;  // the note editor is open in this clip
  bool rowGone(int t) const;                 // a track between the open clips
  bool rowShown(int t) const { return !fSong->tracks[(size_t)t].hidden && !(rowGone(t) && rowHeight(t) < 8); }
  size_t lanesShown(int t) const { return fSong->tracks[(size_t)t].hidden || rowGone(t) ? 0 : fSong->tracks[(size_t)t].lanes.size(); }
  // Ilja, 23 Dec 2026: opening the note editor zooms into the clip and closing it zooms back out: the clip's rectangle grows
  // from where it is to where it goes, fast at first with a soft landing. A press, a key or the wheel lands it at once.
  bool picMoving() const { return fPicMove.on; }
  bool picStep(double t);   // one frame of it; true = goes on
  void picLand();
  bool picRow(int t) const;  // its clips are drawn as tall as the editor
  float picShade() const;   // 0..1: how far the surroundings of the open clip are darkened now
  void wzFollow(const std::string& clipId);  // the warp view: same, without zoom (Ilja 15 Dec: it only scrolls the clip into view)
  bool fWzSaved = false;
  float wzH = 0;  // the warp view's track height (the page's wfxTallH)
  float wzHo = 0; // and that of the other clips warped together with it
  // task WLP5e: the warp bar's Snap (the page's UI.wzSnap / UI.wzHits): "song" (the top bar's snap), "1" "0.5" "0.25"
  // "0.125" (beats), "t16" (1/16 triplets), "hits" (only hits on other tracks), "free"; hits = also snap to other tracks' hits
  std::string wzSnap = "song";
  bool wzSnapHits = true;
  double wzAmount = 1;    // how far the warp bar's Quantize pulls a marker, 0..1
  double wzSens = 0.5;    // Find Hit Markers: 0 = only the loudest starts, 1 = quiet ones too
  std::function<void()> onWarpPrefs;  // the app keeps them in its settings
  // the markers picked in the warp view: the one last taken, or several (right-drag; Shift- or Cmd-click). Dragging one slides all,
  // Delete removes them. Kept in seconds of the clips' shared recording time (Clip::wgO), so one pick counts for all of them
  std::vector<double> warpPicks;
  bool warpPicked(const song::Clip& c, double s) const;
  void pickWarp(const song::Clip& c, double s, bool toggle);        // toggle = in or out, else only this one; an end of the clip picks none
  void pickWarpBetween(const song::Clip& c, double b0, double b1, const std::vector<double>& with);  // song beats
  bool deletePickedWarp();                                           // one undo step
  bool deleteWarpMarker(const std::string& clipId, double s);  // not the first and last: they hold the clip's ends
  double wzSnapStep() const;  // the bar's Snap as a grid in beats, 0 = none
  // the picked audio clips right above each other around `lead`, one a track, five at most; left = how many more are picked there
  std::vector<std::string> warpRun(const std::string& lead, int* left = nullptr) const;
  void warpToggle(const std::string& id);    // Cmd-click in the warp view: in or out of the clips warped together
  bool linkPicked(const std::string& lead);  // they warp together from now on
  double wzSnapBeat(double songBeat, bool free, const std::string& clipId) const;  // a dragged warp marker's song beat
  ArrView fWzView;
  double picFp = 0;   // the ppb of the fit: zoom stays within 0.45x..8x of it while the editor is in the clip (picZoomF)
  float picH = 0;     // the open track's height
  std::string picClip;
  std::vector<std::string> picAll;  // several open clips; empty = one
  std::vector<int> picRows;         // and their tracks, from the top
  bool fPicSaved = false;
  ArrView fPicView;
  struct PicMove {
    bool on = false, open = false;
    double t0 = -1;                 // < 0: it starts with the next frame
    float k = 0;                    // how far it is, eased
    int row = -1, row2 = -1;        // the clip's track, and the one that was open before it
    float h0 = 0, h1 = 0, h20 = 0, h21 = 0;
    double start = 0, len = 1;
    float l0 = 0, w0 = 1, y0 = 0;   // the clip's left edge, width and top in the timeline at the start
    float l1 = 0, w1 = 1, y1 = 0;   // and at the end
    ArrView from, end;
    // several clips at one of its ends: every track's height, from and to; fold = a track that goes away or comes back
    std::vector<float> hs0, hs1;
    std::vector<char> fold;
    std::vector<int> rows;              // the tracks of the open clips
    std::vector<std::string> clips;
    float aut0 = 0, aut1 = 0;           // the room for the Automation editor, from and to
    bool aut = false;                   // it is about that one, not about a clip
  } fPicMove;
  bool picSpan(int& row, double& start, double& len) const;  // the open clips together
  void picGo(int row, double start, double len, const PicMove& was, bool open);
  PicMove picWas(int row, double start, double len) const;
  int pianoRow = -1;  // task WLP5b: the track whose clip has the note editor open inside it: that row grows (the page's PIC)  // task WLP5b: the Warp tool on that clip (row grows, round bar under it)
  // the tools of the two mouse buttons and the drag modes (tools.cpp)
  Tool toolRight = Tool::Menu;        // the right button's: Menu = the right-click menu and right-drag selection
  void setToolRight(Tool t);
  int dragMode = 0;                   // a dropped clip on another: 0 Overlap, 1 No overlap, 2 X-fade, 3 Shuffle
  void setDragMode(int m);
  void loadTools();                   // right tool, added tools and drag mode from the settings
  void toolItems(std::vector<MenuItem>& items, bool right);
  void dragModeMenu(View* at);
  bool glueNext(int track, const std::string& id);
  bool glueIds(const std::vector<std::string>& ids);
  std::string warpClip;               // task WLP: the audio clip the warp tool last worked on (its warp view and round bar)
  std::set<std::string> sel;          // selected clip ids
  int selTrack = 0;                   // the track paste and new things go to
  void select(const std::vector<std::string>& ids, bool add);
  std::vector<std::string> selected() const { return {sel.begin(), sel.end()}; }
  void edited(bool reload = true);    // the song changed: rows, drawing, engine
  void sendAgain() { reloadEngine(); }  // the song did not change, but what the engine should make of it did
  void liveEdited();                  // a drag step changed the song: the timeline only
  void backToAutomation();            // every lane that is off plays again, one undo step
  void autoChanged();                 // only automation changed: drawing + the engine's lanes
  bool undo();
  bool redo();
  bool save(std::string* err = nullptr);
  void deleteSelection();
  // the question before tracks go: small, beside the track (its header, or its channel while the Mixer is open), with Archive
  // next to Delete. Tracks that hold nothing go at once.
  void deleteTracksAsk(std::vector<std::string> ids);
  SkRect trackSpot(int track) const;  // where the track is in sight, window points; empty = it is not
  void deletePress();  // the Delete key: the selected clips, or with none selected the selected track (asks when it holds something)
  void duplicateSelection();
  void splitAtPlayhead();
  void glueSelection();
  void copySelection(bool cut);
  void paste();
  void selectAll();
  void archiveMenu(SkPoint at);
  // a track's menu, as in the web app (cmds/track_menu.cpp fills it); `beat` = where in the song it was asked for (-1 = the
  // play position), `single` = this track alone although several are selected. emptyMenu: under the last track
  void trackMenu(int track, SkPoint at, double beat = -1, bool single = false);
  void emptyMenu(SkPoint at);
  struct TrackMenu { std::vector<MenuItem> top, end; bool several = false; };
  std::function<TrackMenu(int track, double beat, bool single, SkPoint at)> trackMenuFill;
  std::function<std::vector<MenuItem>()> emptyMenuFill;
  // several selected tracks (Cmd / Ctrl-click a header adds or takes one out, Shift-click selects up to there), by id
  std::set<std::string> trackSel;
  std::vector<int> severalTracks(int track) const;     // the selected ones when `track` is one of two or more, else empty
  void setTrackSel(std::set<std::string> ids);
  std::function<void(int track, SkPoint at)> onTrackPresets;  // the track menu's "Track presets…" (core/track_presets.cpp)
  std::function<void(int track, SkPoint at)> onChannelPresets;  // and "Channel presets…"
  void clipMenu(const std::string& id, SkPoint at, double marker = -1);  // marker: a warp marker under the pointer (its second)
  void renameTrack(int track);                       // a text field on its name (task W1-C, track_name.cpp)
  void endNameEdit();                                // keeps what was typed
  std::string instrumentOf(int track) const;  // the name of what it plays, "" = none
  std::string outputOf(int track) const;      // the name of where it goes: its group, a track or the Master
  std::function<std::string(const std::string& type)> instName;  // an instrument's name by its type (the devices' catalogue)
  void trackColor(int track, SkPoint at, bool members = false);  // the colour pop-up; members = a group and all in it
  View* nameField() const { return fNameField; }
  // Rename several (arrange/rename_many.cpp): the names the open window would give, by track or clip id. Shown in place of the
  // real ones while the user types; the song changes once, when the window is confirmed
  std::map<std::string, std::string> namePreview;
  const std::string& shownName(const std::string& id, const std::string& name) const {
    if (namePreview.empty()) return name;
    auto it = namePreview.find(id);
    return it == namePreview.end() ? name : it->second;
  }
  std::shared_ptr<NoteMarks> noteMarks;              // the marks of tracks and clips with a note (arrange/notes_mark.h)
  void laneMenu(int track, int lane, SkPoint at);
  // task RECB: take lanes (arrange/take_lanes.cpp; the song edits are in arrange/takes.h)
  struct TakeRow {  // one take of one set, as its lane draws it
    std::string set, name;
    int k = 0;
    double x0 = 0, x1 = 0;                                       // song beats
    std::vector<song::Clip> clips;
    std::vector<std::pair<double, double>> used;                 // the parts the track plays
    int lo = 60, hi = 60;                                        // the set's pitches
  };
  const std::vector<TakeRow>& takeRows(int track);
  void takeLaneMenu(int track, int k, double beat, SkPoint at);
  void takesMenu(int track, std::vector<MenuItem>& out);         // the track's and the comp clips' menu entries
  bool useTake(int track, int k, double beat, double a, double b);  // a..b from take k; the set is the one at `beat`
  std::function<void(std::vector<MenuItem>&)> takeMenuExtra;     // Record adds its switch
  std::vector<MenuItem> laneMenuItems(int track, int lane);   // the lane menu (a submenu of the shape and envelope menus)
  // automation by hand (arrange/lane_hand.h)
  void trimShown(const std::string& track, const std::string& key);  // a lane's trim moved: its header and its value at the playhead
  void laneHeld();                                            // a held line changed: the engine hears it, at most 20 times a second
  void plugMoved(bool based = false);  // a plug-in's own values changed: what its lanes and modulators start from
  void envelopesChanged(bool rows = false);                   // clip envelopes changed: drawing + the scene
  void dropClipSelection();                                   // dots or envelopes were selected: the clips are not any more
  void lanesMenu(int track, SkPoint at);                      // right-click on the header's pencil or lanes button
  bool writesAuto(int track) const;                           // moves are recorded: this track's pencil, or Touch / Latch when no pencil is on
  void openAutoEditor(int track, int lane, const std::string& clipId);                 // the Automation editor, on that lane
  void laneRemoveAsk(int track, int lane, SkPoint at);
  AutoEditor* autoEd = nullptr;
  void closeAutoEditor(AutoEditor* e);
  // room for it (auto_room.cpp): the arrangement zooms in on the lane and the range, and back out when it closes (track empty)
  void autoFollow(const std::string& track, const std::string& key, double a, double b);
  void autoSeen(double a, double b);                          // the range was set in numbers: it stays in view
  void autoPlace();                                           // the timeline may have another size
  void setAutoTall(float h);                                  // the open lane's height, dragged at its header
  bool autoLane(int t, int l) const { return t == fAutoT && l == fAutoL && t >= 0 && fAutoRoom.k > 0; }
  SkRect autoSlot() const;                                    // the lane with the controls, in the timeline's points; empty = none
  float autoShade() const { return fAutoRoom.k; }             // 0..1: how far what is around it is darkened
  // ---- automation recording (stage 7b, the page's Touch / Latch, task TLA). Off: moving an automated knob turns its
  // lane off (the page's override). Touch: while playing, a held knob writes its lane; on release the line glides back
  // to the old one. Latch: writing goes on after release, with the last value, until the transport stops.
  // Write: writes while the knob moves; held still for a moment, the old line plays again.
  enum class AutoRec { Off, Touch, Latch, Write };
  AutoRec autoRec = AutoRec::Off;                             // the Record automation button: Off, or on with autoMode
  AutoRec autoMode = AutoRec::Write;                          // how it writes (right-click), also for a track's pencil
  double autoGlideMs = 250;                                   // Touch: the way back to the old line, 0 = jump
  bool autoSimplify = true;                                   // fewer dots and bent lines after a recording
  std::function<void()> onAutoPrefs;                          // one of the three changed: the settings keep them
  void setAutoMode(AutoRec m);
  void setAutoGlide(double ms);
  std::vector<MenuItem> autoMenuItems();                      // the Record automation button's right-click (auto_menus.cpp)
  std::vector<MenuItem> lanesMenuItems(int track, SkPoint listAt);
  void setAutoRec(AutoRec m);
  // a track's own knob: key "vol" (v = its volume number, a gain) | "pan" (v = 0..1), phase 0 press, 1 move, 2 release
  void touchParam(int track, const std::string& key, double v, int phase);
  // split stereo pan (arrange/split_pan.cpp): one side to a place -1..1 as it is heard; on or off for the track, or for all
  // selected ones when it is one of them; the pan's right-click menu
  void moveSide(int track, bool right, double at, int phase);
  bool splitPan(int track, bool on);
  bool setSplit(const std::vector<song::Song::SplitAt>& to, const char* label);
  // How wide a track sounds, by hand: its left and right channel stand w (0..1) to both sides of mid. As wide as the place
  // allows = one plain pan again. phase 0 begins, 1 goes on, 2 ends it: one undo step
  void moveWidth(int track, double mid, double w, int phase);
  void panMenu(int track, SkPoint at);
  std::vector<MenuItem> panItems(int track);
  // any knob (song/knobs.h ids), n = 0..1 of its travel. phase 3 = one step without a press (wheel, keys, a preset picture).
  // Free: nothing special, the caller sets the song and the engine. Moved: a modulated knob, the engine has its new middle
  // already. Written: Touch / Latch write the lane, the song's own value stays.
  enum class Touched { Free, Moved, Written };
  Touched touchKnob(const std::string& pid, double n, int phase);
  // one pull of the hand moves several knobs (a point in a plane): said before the first touch, all their lanes are written together
  // Returns whether the song records them now
  bool pullKnobs(const std::vector<std::string>& pids);
  // the Mixer's Throw (arrange/throw.cpp): the selected track sends into a return for as long as it is held; while the
  // song plays the throw is written on the track's send lane. One undo step.
  bool throwDown(const std::string& ret);
  void throwUp();
  std::string throwing() const { return fThrow.ret; }  // the return thrown into, "" = none
  double throwLevel = 0.8;
  bool throwWrite = true;
  std::function<void()> onThrowOpts;  // kept by AppCore
  std::vector<MenuItem> throwMenu();
  // a knob turned from outside the window (a controller): the engine hears every step, the song and the views follow once a
  // frame, and the whole turn is one undo step. pid as in song/knobs.h, or "ms" = the master volume. n = 0..1.
  void turnKnob(const std::string& pid, double n);
  void holdKnob(const std::string& pid, bool on);  // a touch-sensitive knob in the hand: the turn ends on release, not by itself
  void hearKnob(const std::string& pid, double n);  // the engine alone hears it at 0..1: the song keeps its value (a move being recorded)
  // macros (devices/macros.h, macro_turn.cpp): a macro moves its knobs, a linked knob moves its macro back
  void turnMacro(int track, const std::string& item, double v, double v2, int phase);  // 0 press, 1 move, 2 let go
  void setMacro(int track, fm::Value macro, bool live);
  void learnMacro(int track, const std::string& item);  // the link button; the same one again (or "") stops
  bool macroLinked(const std::string& pid) const;       // this knob moves together with others: turn it with turnKnob
  std::function<void(const std::string& item)> onMacroLearn;
  double knobNow(const std::string& pid) const;    // 0..1, a turn in progress included; -1 = no such knob
  void noteKnob(const std::string& pid) { fLastKnob = pid; fMoved[pid] = std::chrono::steady_clock::now(); }  // the last knob touched (command auto.lastKnob)
  const std::string& lastKnob() const { return fLastKnob; }
  double knobMovedAgo(const std::string& pid) const;          // seconds since it was moved, -1 = not in this session
  std::string laneHistory;                                    // which controls got a lane, how often (lane_list.h; kept in the settings)
  std::function<void(const std::string&)> onLaneHistory;
  bool knobOwned(const std::string& pid) const;               // a lane, a modulator or the recording has a say
  bool showKnobLane(const std::string& pid, bool live = false);                  // its lane shown, its track selected, scrolled into view
  bool showLastKnob();
  void knobLaneOff(const std::string& pid, bool off);
  struct KnobLook { bool lane = false, on = false; double v = 0; song::ModReach mod; };
  KnobLook knobLook(const std::string& pid) const;            // what a dial draws, at the playhead
  std::vector<MenuItem> laneItems(int track);                 // every knob of the track with a tick on the shown lanes
  double laneRest(const song::Lane& L) const;                 // where a lane without dots stands: the knob's own value
  void modsEdited(int track, fm::Value v, bool done);         // the Modulators tab: heard at once, one undo step when done
  bool recording() const { return fRec.active; }  // the open Automation editor (null when closed)
  double snapBeat(double b, bool free) const;   // to the Snap grid, or a clip edge near it (free: no snap)
  double snapStep() const;
  double landBeat(double b);  // where something dragged in from outside lands
  double gridBeat(double b) const;               // the grid alone: bars follow the time signatures
  double barNear(double b) const { return fSong ? fSong->sigs.nearestBar(b) : std::round(std::max(0.0, b) / 4) * 4; }
  double snapMove(double start, double d, double len, bool free) const;  // where a moved clip starts (task W1-C, snap.cpp)
  void snapHold(bool on, bool loop = true);     // a drag begins / ends: the clip edges are listed once; loop = the loop's too
  bool snapSmart() const { return snapChoice(snap).beats == -1; }
  void snapHand(int track, double hit = -1) { fSnapRow = track; fSnapHit = hit; }  // whose row the hand is on; a moved recording's first hit, beats after its start
  double firstHitOf(const song::Clip& c) const;  // that hit, -1 = none
  struct SnapGuide { double at = 0; float y0 = 0, y1 = 0; std::string word; bool on = false; };
  const SnapGuide& snapGuide() const { return fGuide; }  // the line to what the thing in the hand holds to
  SnapOptions snapOpt;
  void setSnapOptions(const SnapOptions& o);
  void snapChanged();                           // the Grid button shows the choice
  void snapMenu(SkPoint at);
  std::function<void(const std::string& id, const std::string& v)> savePref;  // a setting changed in a menu
  // rows: a track's main row, then its lanes; hidden tracks (in a folded group) take no room
  float laneTop(int track, int lane) const;
  float laneHeight(int track, int lane) const;  // of its line: the same for all, but for the one the Automation editor is open on
  float laneSlot(int track, int lane) const;    // with the editor's controls
  float lanesHeight(int track) const;           // all of a track's lanes
  int laneAt(int track, float in) const;        // the lane so far under the track's own row
  int trackUnder(SkPoint win, SkRect& shown) const;  // the track whose header or row lies there (its header), -1 = the Master row, -2 = none
  int trackAtY(float yContent, int* lane = nullptr) const;  // -1 = below the last
  // the parameter lanes' values at the playhead (the live value line), by "track|key"
  std::unordered_map<std::string, double> liveValues;

  // view
  ArrView& view() { return fV; }
  const ArrView& view() const { return fV; }
  void scrollBy(double beats, float dy);
  void zoomAt(double factor, float xInTimeline);  // time alone
  // Settings > Arrange > Zoom style: like a picture (time, tracks and lanes together) or wider only, around that point
  void zoomView(double factor, float xInTimeline, float yInTimeline) { zoomView(factor, xInTimeline, yInTimeline, wheel.picture); }
  void zoomView(double factor, float xInTimeline, float yInTimeline, bool tall);
  void tallerAt(double factor, float yContent);  // tracks and lanes alone, the time stays; that place stays where it is
  // Settings > Arrange > Zoom and scroll. The keys are modifier sets (kCtrl also means Cmd); 0 = no key does it
  struct WheelKeys { uint32_t zoom = kCtrl, height = kAlt, side = kShift, other = kCtrl | kShift; double speed = 1; bool otherControl = false;  // other = the Mac's Control key alone, which then no longer stands for Cmd
    bool invert = false, pinch = true, pinchFlip = false, atPlayhead = false, picture = true; };
  WheelKeys wheel;
  // what the held keys make of a wheel turn or a pinch: the chosen style, the other style, the height alone, or no zoom
  enum class ZoomBy : uint8_t { None, Style, Other, Height };
  ZoomBy zoomBy(const ScrollEvent& e) const;
  bool zoomTall(ZoomBy z) const { return wheel.picture != (z == ZoomBy::Other); }  // do the tracks grow with the time?
  bool crosses = false;                 // the ` key is held: bar and track numbers at every crossing
  double wheelZoom(float dy) const;     // the zoom factor of one wheel step
  void setTrackScale(float k);          // all tracks taller or lower (1 = the usual height)
  float zoomX(float mouse) const;       // the point a zoom keeps still
  void setDensity(const std::string& id);  // "dense", "today", "roomy": how tall a track is by itself (look.density)
  float minTrackScale() const { return 24 / fV.rowH; }
  float maxTrackScale() const;          // one track fills the view
  static constexpr double kPpbMin = 0.5, kPpbMax = 400;
  void roam() { fRoam = true; }   // before viewChanged: moved by hand, the view may go into the empty space before the song
  void roamAll() { fRoam = fRoamY = true; }  // ... or above and under the tracks: a zoom has put it there
  void roamTop() { fRoamTop = true; }  // ... or above the tracks: a hand scrolls or drags it there
  float roomAbove() const;              // how far that goes, in points
  static constexpr float kAbove = 0.8f, kAboveEnd = 1.5f;  // of the view's height: the most there is, and the height of the tracks that leaves none
  static constexpr double kPastEnd = 40000;  // beats the view scrolls past the song's end (10,000 bars)
  // map_box.cpp: a place in the track list that stays put while the rows change height (under the tracks: points)
  struct RowPos { int track = 0; float in = 0; };
  RowPos rowAt(float yContent) const;
  float yAt(const RowPos& r) const;
  // around that place in the song, which stays at fx, fy of the view; tall = tracks and lanes too (while a height is at its
  // limit the time goes on alone, and coming back the height waits until the proportions are the old ones again)
  void zoomTo(double factor, double beat, float yContent, bool tall);
  // the song overview (song_overview.h): the whole song over the tracks; it opens past the far end of zooming out
  SongOverview* songOverview() const { return fSongOv; }
  bool canOverview() const;             // no editor is open in a clip and the tracks are shown
  void toggleSongOverview();            // Shift+O
  void overviewOpened();
  void overviewBack(const ArrView& v);  // the view as it was before it
  // the view it leaves to: this scale and row height, with the place in the song under that point of the window
  void overviewTo(double ppb, float rowPts, double beat, int track, float inRow, SkPoint win, bool lanes = false);  // lanes: inRow counts the open lanes too
  void playheadShown();
  bool zooming() const;                 // a wheel or pinch zoom still glides: clips stretch the note pictures they have
  struct ViewState { bool on = false; double x0 = 0, ppb = 1; float y0 = 0, scale = 1, lane = 40; };
  ViewState boxBack, boxView;  // before and after a zoom box
  ViewState viewState() const { return {false, fV.x0, fV.ppb, fV.y0, fV.scale, fV.laneH}; }
  void fitSongToggle(const ViewState* before = nullptr);      // the whole song in the view, and back
  float trackScale() const { return fV.scale; }
  void setLaneHeight(float h);  // every automation lane (hands.cpp)
  void showInMixer(int track);  // the Mixer, scrolled to this track's channel (-1 = Master)
  std::function<void(int track, SkPoint at)> quickInstrument;       // the small search for an instrument; track -1 = for a new track at the end
  std::function<void(int track, double beat)> importAudioAt;  // set by the file services: asks for files, places them there
  void viewChanged();          // x0/ppb/y0 moved: redraw the areas that depend on them
  float rowTop(int track) const { return fRowY[track]; }
  // while a track is dragged: how far each row is drawn from its place, and the dragged rows, which are drawn last
  std::vector<float> rowShift;
  int heldRow = -1, heldRows = 0;
  float shiftOf(int row) const { return rowShift.size() + 1 == fRowY.size() ? rowShift[row] : 0; }
  // while lanes open or close (track_drag.cpp): the rows below and the Master slide, the lanes show down to where they are
  bool laneSlide = false;
  float masterShift = 0;
  std::unordered_map<std::string, std::vector<song::Lane>> lanesLeaving;  // closed lanes, drawn until they are covered
  float rowEndShown(int row) const;  // the lower end of a row and its lanes as drawn now, in song points
  bool isHeld(int row) const { return heldRow >= 0 && row >= heldRow && row < heldRow + heldRows; }
  int drawRow(int i) const {
    const int n = (int)fRowY.size() - 1;
    return heldRow < 0 || i < heldRow ? i : i < n - heldRows ? i + heldRows : i - (n - heldRows) + heldRow;
  }
  const std::string& markedTrack() const { return fMarkTrack; }
  void markTrack(const std::string& id);  // the blue box round this track's header ("" = none)
  void showRow(int track);                // scrolls until the track is in view
  float rowHeight(int track) const;
  float contentHeight() const { return (fRowY.empty() ? 0 : fRowY.back()) + (fSong ? fV.masterH : 0); }
  static constexpr float kBand = 32;  // a row of floating buttons over the first track
  static constexpr float kHeadW = 214, kHeadEdge = 5, kHeadGap = 4;  // the track headers, and the arrangement beside them
  static constexpr float kAddH = 46;  // the row between the tracks and the Master: + Add track in its faint box, Write, Lanes; room above and below (Ilja, 26 Dec 2026)
  // the page's Lanes button: every automation lane on every track, again = as it was; right-click hides them all
  void allLanes(bool hide);
  bool allLanesOn() const { return fLanesFor == fSong.get() && !fLanesPrev.empty(); }
  float masterTop() const { return fRowY.empty() ? 0 : fRowY.back() + masterShift; }  // task WLP2: where the Master row starts
  // the Master lane (task WLP2; its four pictures: task RST-A); masterLv = the master meter now
  MasterMap master;
  void setMasterView(int view, bool beats);
  void setMasterScale(float s);             // the lane's height, 1 = half a track's height (at least 64 points)
  float masterScale() const { return fMasterScale; }
  std::function<void()> onMasterLook;       // the view, the lines or the height were changed by hand
  void masterMenu(SkPoint at);
  std::function<void(const std::vector<std::string>& paths)> onReference;  // audio files dropped there become reference songs
  bool takesReference(SkPoint win) const;   // over the Master row, the Map or the open Mixer
  std::function<bool()> refIsOn;            // a reference song plays instead of the mix (rest/listen.cpp)
  int masterEdge(float y) const;            // 1 the lane's upper edge, 2 its lower edge, 0 neither (y in the timeline)
  void masterDrag(int phase, int edge, float y);  // 0 press, 1 move, 2 release: the lane's height
  void drawMapNow();          // task WLP: renders the song once (421Thalamus, offline) and measures the whole Master lane
  bool mapRendering = false;
  float masterLv = 0;
  float timelineWidth() const;
  bool follow = true;          // the view follows the playhead
  // how it follows (the web app's playhead menu): "center" keep centred, "stay" stay where Play was pressed, "lead" a
  // quarter in, "page" page by page, "edge" pushed at the right edge. followResume: after you scroll while playing, the
  // view follows again 3 s later (off: it waits for the next Play)
  std::string followMode = "page";
  bool followResume = true;
  void setFollow(bool on, const std::string& mode = "");
  void followMenu(SkPoint winPt);  // right-click on the playhead (ruler marker, its line, the Follow button)
  void jumpToPlayhead();
  std::function<void()> onFollowChanged;
  // the playhead's look (Settings > Arrange > Playhead; arrange/playhead.h): the marker in the ruler, the line, what it
  // shows about the moment and what the mouse does with it
  ph::Look phLook;
  // the playhead's moment, shared by the ruler and the tracks (arrange/playhead_live.cpp). The eased numbers move in
  // ArrRuler::tick, only while one of them is on its way.
  struct PhFx {
    float play = 0, grab = 0, act = 0;  // playing; the pointer is on the marker; the quick actions' pill is out
    bool grabOn = false, actOpen = false;
    int actHot = -1;                    // the quick action under the pointer
    double skim = -1;                   // the beat a click in the ruler would go to (-1 = the pointer is not there)
    double jumpFrom = 0, jumpTo = 0, jumpT = -1;                      // a jump: from, to, when (the frame clock)
    double cinT = -1, cinLen = 0, cinBeat = 0.5;                      // the count-in: since, seconds, seconds a beat
    int cinBeats = 4, cinAt = -1;                                     // beats in its bar; the one that sounds now
    bool wide() const { return skim >= 0 || jumpT >= 0; }             // something is drawn away from the line
  } phFx;
  static constexpr double kPhStreak = 0.36;   // seconds a jump's streak lasts
  ph::Now phNow() const;                      // the moment, for the drawing
  std::string phFlagText(double beat) const;  // what the flag says there
  std::string phReadText(double beat) const;  // bar and time while dragging (without what the flag says already)
  bool phOnBar(double beat) const;
  double phRecFrom() const;                   // where the running take began, -1 = no take
  std::function<bool(double& from)> takeRunning;  // a take is being recorded, from that beat (files/record.cpp)
  void playheadMenu(SkPoint winPt);           // right-click on the playhead: quick actions, how the view follows, its look
  void phAction(int i);                       // a quick action (ph::actionName): split, song part, loop start, loop end
  void phKick();                              // a part of the playhead's look begins to move
  std::vector<MenuItem> followItems();        // how the view follows (the Follow button's menu, a part of the playhead's)
  std::function<void(const std::string& id, const std::string& value)> onPlayheadSet;  // the menu changes a setting: AppCore writes it
  uint32_t phEpoch = 0;                       // rows or clips changed: what the line crosses is looked up again
  std::function<void()> onPlayheadLook;
  void playheadLookChanged();  // the overlays draw the playhead again  // "Playhead look…": AppCore opens Settings there  // AppCore keeps the choice in the settings
  std::string snap = "auto";
  std::function<void(SkPoint at, int dir)> onHistory;  // right-click Undo (-1) or Redo (1): the list of steps
  std::function<void()> onOpenFile, onTimeMachine;  // set by AppCore (the app frame's commands)
  std::function<void()> onPlace;                    // task W1-E: another track is selected, or the playhead was moved, started or stopped
  std::function<void(int track, const std::string& fx, std::function<void(bool ok, double db)> done)> onAdded;  // how much louder an effect makes the sound (rest/fair.cpp)
  std::function<void(int track, const std::string& fx)> onFair;  // Alt + click on an effect's on/off (devices, Mixer)
  std::function<void()> onSettle;                   // Stop, an edit, a value, another selected or armed track: what waits for quiet starts to count again (rest/autofreeze.h)
  std::function<void()> onSound;                    // task W1-E: what the song sounds like changed (any edit, the Mixer, undo, the loop)
  std::function<void()> onAutoChanged;              // a line of automation was drawn or taken away: the devices' dials look at their lanes again
  std::function<void()> onSelection;                // other clips are selected (the Groove window follows)
  std::function<void()> onGroove;                   // opens the Groove window (rest/groove_window.cpp)
  std::function<void()> onSongChanged;              // stage 9: the devices dock reads the song again
  std::function<void(bool otherSong)> onBeforeLoad; // task ARA: the song's scene goes to the engine now (otherSong: not the song it plays)
  std::function<void()> onState;                    // play, loop, tool, Mixer... changed (the controllers' lights follow)
  std::function<void(int track)> onSelTrack;        // stage 9b: the selected track changed (header / clip click)
  std::function<void(int track)> onEditTrack;       // task WLP2: the header's e button (AppCore shows the devices dock)
  std::map<std::string, std::vector<std::string>> fLanesPrev, fLanesHid;  // track id -> its lanes before allLanes()
  const song::Song* fLanesFor = nullptr;
  // task RECB: the armed tracks (the headers' record buttons, the Push and MIDI keyboards share this one list): Record goes
  // to all of them, MIDI keyboards play the armed instruments. Not part of the song.
  const std::set<std::string>& armedTracks() const { return fArmed; }
  bool armed(const std::string& id) const { return fArmed.count(id) > 0; }
  void arm(const std::string& id, bool on);
  void disarmAll();
  std::function<void()> onArmed;                            // the list changed (input monitoring follows)
  // task RST-A: the headers' input monitor button. monitorOf: -1 = the track has none, 0 off, 1 auto, 2 in.
  std::function<bool(int track)> monitorHears;              // its input is heard right now: the button is lit
  std::function<void()> onHeard;                            // which inputs are heard changed
  std::string fHeard;                                       // the same, a letter per track, as last drawn
  std::function<void(int track, int mode)> onMonitorPick;   // straight to one of the three
  std::function<int(int track)> monitorOf;
  std::function<void(int track)> onMonitor;                 // a click: Off, Auto, In
  std::function<void(int track, SkPoint at)> onMonitorMenu;
  std::function<std::string(int track)> inputOf;            // what an audio track records: "1", "1+2"
  std::function<void(int track, SkPoint at)> onInputMenu;
  // the recorder for a slot of an audio track (files/slot_sound.cpp)
  std::function<void(const std::string& track, std::function<void(bool)> started)> soundStart;
  std::function<void(std::function<void(SlotSound&&)>)> soundStop;
  std::function<void(int track, SkPoint at)> onArmMenu;     // right-click on a record button
  std::function<void()> onSaved;  // the user saved the song
  std::function<void(SkCanvas*, const SkRect& area)> recordOver;  // the running take, over the timeline
  // a note was played (MIDI keyboard, Push, keyboard piano), `age` seconds ago: Capture and Record hear it
  void played(const std::string& track, int p, float v, bool on, double age);
  std::function<void(const std::string& track, int p, float v, bool on, double age)> onPlayed;
  // a finger bent (semitones) or pressed (0..1) the note p it holds on an MPE controller
  std::function<void(const std::string& track, int p, char kind, float v, double age)> onPlayedExpr;
  // each played note at the song beat it was heard (latency taken off; not finite while stopped), before Record gets it;
  // true = taken (a clip slot records it), then it stays out of the arrangement
  std::function<bool(const std::string& track, int p, float v, bool on, double beat, int pass)> noteTap;
  std::function<void(const std::string& id)> onCommand;  // task WLP2: runs an app command (the + Audio / + Instrument buttons)
  bool collapsed = false;                           // task WLP2: every row thin (the corner's collapse button)
  void setCollapsed(bool on);
  // task WLP: what the track headers show (the commands hdr.*; prefs arrange.hdr.*)
  enum Hdr { HdrPicture, HdrVolume, HdrPan, HdrButtons, HdrCount };
  bool hdrShow[HdrCount] = {true, true, true, true};
  void setHdr(int part, bool on);
  // task RST-A: the Track controls window (arrange/hdr_window.*) puts every part of a header on a grid (arrange/hdr_layout.h)
  HdrLayouts hdr;
  const HdrLayout* hdrGrid(int track) const;        // null = the starting look, drawn by the headers' own code
  bool hdrPerTrack = false;                         // the window changes the selected track only
  HdrLayout hdrEdited(bool compact) const;          // what the window shows
  void hdrChange(const HdrLayout& L, bool compact); // ... and changes: every track, or the selected one's own moves
  void hdrCopyToCompact();
  void hdrOwnClear();                               // the selected track is like all others again
  void hdrReset();
  void loadHdr(const frame::Json& j);               // the saved setting
  std::function<void()> onHdrLayout;                // the shared layouts changed: save them
  HdrState hdrState(int track, int part) const;
  double volNow(const song::Track& t) const;    // where the track's volume (a gain) and pan (-1..1) stand at the playhead: its
  SplitPan::Sides sidesNow(const song::Track& t) const;  // a split pan's two places as they are heard (arrange/split_pan.cpp)
  double panNow(const song::Track& t) const;    // automation's value, or its own when it has none or it is switched off
  std::function<void()> onMix;      // a fader, pan, Mute, Solo or another part of the mix was changed in the Mixer or a track header (once, on release)
  std::function<void()> onNumbers;  // the playhead moved or the song changed: volumes and pans may stand elsewhere
  std::function<void(int track, int part, SkPoint at)> onHdrPart;  // freeze, effects off, output, sends, colour, phase, mono
  void toggleHdrWindow();
  View* hdrWindow() const { return View::alive(fHdrWin) ? fHdrWin : nullptr; }
  void toggleArm(int t);                           // record arm of a track on or off ; selects it
  // the Master is the selected one (its effects show in the devices dock). selTrack stays the track to go back to; a new
  // selTrack takes the selection from the Master
  void selectMaster(bool on = true);
  bool masterSelected() const { return fSelMaster && fSelMasterOver == selTrack; }
  // No track shows as selected (Ilja, 23 Dec 2026: a click on the only selected channel of the Mixer deselects it). selTrack
  // stays the track new things go to, as with the Master; the next selectTrack, of the same track too, shows it again.
  void selectNoTrack();
  bool noTrackSelected() const { return fSelNone; }
  bool trackPicked(int t) const;  // selected: one of several, or the one that shows as selected
  bool trackShown(int t) const { return t == selTrack && !fSelNone && !masterSelected(); }  // drawn as the selected track
  std::function<void()> onSelMaster;
  const song::Meter& masterNow() const { return fMasterNow; }  // the master's meter
  void selectTrack(int t);                          // sets selTrack and tells onSelTrack when it changed
  // task SPB: tells the engine which tracks must answer at once: the selected one, the armed one, the open piano roll's
  // (the controllers play these same tracks). Runs with the meters and when playback starts.
  void syncLiveTracks();
  // task NGP7: a MIDI clip dragged onto an audio track goes back and is bounced to audio there (the page's akbounce)
  std::function<void(const std::string& clipId, int dstTrack, double beat)> onMidiOnAudio;
  // audio clips that got their warp by being stretched: the warp mode that suits their sound (rest/clip_menu.cpp)
  std::function<void(const std::vector<std::string>& ids)> onStretched;
  bool autoZoom = false;                            // task NGP7: the selected track opens tall (view.autozoom)
  void setAutoZoom(bool on);
  // task NGP clipfx (native/app/clipfx/install.cpp): after every song change (and drag steps); extra clip right-click entries;
  // drawn on a clip
  std::function<void()> onClipsChanged;
  std::function<void(const std::string& clipId, std::vector<MenuItem>& items)> clipMenuExtra;
  std::function<bool(const std::string& name, const std::string& buf)> sampleToSampler;  // a sound of the song on a new Sampler track
  // joins audio that is not one recording end to end by rendering it, and the rest of `all` in the same undo step (rest/bounce.cpp)
  std::function<bool(const std::vector<std::string>& render, const std::vector<std::string>& all)> glueAudio;
  // ---- clip_marks.cpp
  void tieSelection();             // ties the selected clips together, or takes the tie off
  void lockSelection();            // locks them, or unlocks them when all are locked
  void rotateSelection(int dir);   // what is in them goes round by a step of the grid
  bool turnClips(const song::Song::Turn& t, double d, size_t steps);
  void deselect(const std::string& id);  // with all it is tied to
  void heldNote();                 // a locked clip was to change: why it does not
  void lanesNote();                // automation that stayed behind on the old track
  const std::vector<fm::Value>& clipboard() const { return fClipboard; }
  std::function<std::vector<MenuItem>(const std::string& clipId, std::vector<MenuItem> own)> clipMenuBuild;  // the menu's final order (rest/clip_menu.cpp)
  std::function<void(SkCanvas*, const Ctx& x, const std::string& clipId, const SkRect& body, float x0, float ppb)> clipDecor;
  // the Gain Line device's "Draw on clips": a press on an audio clip's body goes there first (phase 0 press, 1 drag, 2 up;
  // false on the press = not drawing). clipDrawEnd: Esc, false when it was off
  std::function<bool(int phase, const std::string& clipId, SkPoint p, const SkRect& body, uint32_t mods, int clicks)> clipDraw;
  std::function<bool()> clipDrawEnd;
  // Where it clipped: beats per track id where the sound went over 0 dB, drawn as red ticks on the clips' top edge
  void setOvers(std::map<std::string, std::vector<double>> o);
  const std::map<std::string, std::vector<double>>& overs() const { return fOvers; }
  int songsOpened() const { return fSongsOpened; }  // counts up with every song that comes up
  void clearSolos();
  struct Swipe { Flag what = Flag::Mute; bool on = false; std::vector<int> first; std::vector<char> was; } fSwipe;
  std::set<std::string> fSoloed, fSoloWas;  // what Alt-click on Solo left soloed, and the solos before that
  struct With { std::string id, key; double from = 0; std::vector<std::pair<int, double>> rest; bool all = false, begun = false; } fWith;
  void setFlags(Flag what, const std::vector<std::pair<int, bool>>& to, const char* label);
  void flagsChanged(const std::vector<double>& was, const std::vector<char>& wasHeard, const std::vector<int>& tracks, bool mute);
  void rowLookChanged(int track, bool clipsToo);  // a track's header (and its row of clips) shows something else: redraw only that
  // after Mute / Solo: the tracks' levels go to the engine as live values (was, wasHeard = Song::liveVols and heard before)
  void sendLevels(const std::vector<double>& was, const std::vector<char>& wasHeard);
  void levelsNow(const std::vector<double>& was);  // the match of a compare changed: the levels that differ from `was` (Song::liveVols)
  // task NGP7: drawn over the clips, under the playhead (phrase lines, the energy arc); x = (beat - x0) * ppb
  std::function<void(SkCanvas*, const SkRect& area, double x0, double ppb)> timelineOver;
  // task NGP8: a tool whose gestures live outside the arrangement (the Pitch tool): phase 0 press, 1 drag, 2 up, on an audio
  // clip (its rectangle in the timeline); false on the press = the arrangement handles it as the pointer would
  std::function<bool(int phase, const std::string& clipId, SkPoint p, const SkRect& clip, uint32_t mods, int clicks)> toolGesture;
  std::function<void()> onInClip;  // an editor in a clip opened, closed or moved (the mode bar, rest/clip_modes.cpp)
  ClipWork* clipWork = nullptr;   // a window at work on the clips
  InClipEdit* inClip = nullptr;   // an editor that lives inside an audio clip (the Pitch tool, rest/pitch_bar.cpp)
  bool editingIn(const std::string& clipId) const { return inClip && !clipId.empty() && inClip->clipId() == clipId; }
  void rowsChanged() { updateRows(); viewChanged(); }
  struct AutoRoom { std::string track, key; float over = 0, curve = 0, under = 0, peek = 0, k = 0, w = 0, h = 0; } fAutoRoom;
  int fAutoT = -1, fAutoL = -1;            // its rows now
  bool fAutoSaved = false;
  ArrView fAutoView;                       // the view to go back to
  double fAutoA = 0, fAutoB = 1;           // what was zoomed in on
  float fAutoTall = 0;                     // the lane's height by hand, 0 = what fits
  View* fAutoHold = nullptr;
  std::unique_ptr<View> fAutoGone;
  void autoFind();
  void autoFit();
  void showView(const ArrView& v) { fV = v; roam(); rowsChanged(); }

  // the meters as last read (track index order), for the headers
  const std::vector<song::Meter>& meters() const { return fMeters; }
  // how far an effect turns its track down now, in dB (0 = not at all, or not an effect that does)
  float reduction(const std::string& fxId) const { auto it = fRed.find(fxId); return it == fRed.end() ? 0 : it->second; }
  // the Mixer's live signs (song::Sign): how much an effect does right now, 0..1; whether it shows a sign at all (it is on,
  // its kind has one, and a Pro EQ only with a band that reacts); how far a Pro EQ's bands move now (dB by band, null = not)
  float sign(const std::string& fxId) const { auto it = fSign.find(fxId); return it == fSign.end() ? 0 : it->second; }
  bool signed_(const std::string& fxId) { signWatch(); return fSigned.count(fxId) > 0; }
  song::Sign signKind(const std::string& fxId) { signWatch(); const auto i = fSigned.find(fxId); return i == fSigned.end() ? song::Sign::None : song::signOf(i->second); }
  const std::vector<float>* eqMoves(const std::string& fxId) const { auto it = fEqMoves.find(fxId); return it == fEqMoves.end() ? nullptr : &it->second; }
  // task NGP samples: every meter step (30 a second while the screen ticks): beat, playing, the engine's new meters (or null)
  std::function<void(double, bool, const std::vector<std::pair<std::string, song::Meter>>*)> onMeters;
  // stats for tests and the PR: frames ticked, playhead strips invalidated
  struct Stats { uint64_t ticks = 0, playheadMoves = 0, meterUpdates = 0, follows = 0, loads = 0, skips = 0, loadsLater = 0, levelsSent = 0; std::string lastLoad; bool loadOk = false; } stats;

  bool tick(double now) override;
  bool key(const KeyEvent& e) override;
  bool keyUp(const KeyEvent& e) override;
  std::function<bool(const KeyEvent&)> areaKey;  // task EASE: the registry's keys of the arrangement (ease/keys.cpp)
  std::function<bool(const KeyEvent&)> keyTaken;  // a command has this key (the measuring crosses leave ` alone then)
  bool canFocus() const override { return true; }
  bool ownsSpace() const override;  // while a marquee, a box or a lasso is drawn: Space held moves it (marquee_draw.cpp)

  // ---- the piano roll (stage 10): inside the clip or a floating window over the tracks
  bool openPianoRoll(const std::string& clipId);
  // stage 10b: the arrangement's chord lane row under the ruler (shown when the song has chords or when asked)
  // ---- task RST-A: tempo changes, time signatures, the skipped part (arrange/tempo_row.cpp)
  ArrTempoRow* tempoRow() const { return fTempoRow; }
  ArrTempoHead* tempoHead() const { return fTempoHead; }
  void showTempoLane(bool on);                       // as the user asks (kept as a setting)
  void setTempoLane(bool on);
  std::function<void(bool)> onTempoLane;
  void tempoLive();                                  // a drag step in the lane
  void addTempoChange(double beat);                  // with the tempo there now; shows the lane
  std::vector<MenuItem> tempoItems(double beat);     // menu rows for the lane, a tempo change, the time signature
  std::vector<MenuItem> skipItems();                 // menu rows for the skipped part
  void setSkip(double a, double b);                  // playback jumps over a..b (b <= a: nothing)
  // the tracks that record now, each with how loud it is (0..1): their headers show a microphone that fills
  void recLevels(std::map<std::string, float> now);
  float recLevel(const std::string& id) const { const auto it = fRecLevels.find(id); return it == fRecLevels.end() ? -1 : it->second; }
  // the track that is frozen or bounced now: its header shows the sign of it until making("")
  void making(const std::string& id, Sign sign = Sign::Press);
  TrackSign trackSign(const std::string& id) const;  // what a track does now: it records, or it is being made
  bool recordingAudio = false;                       // nothing is skipped while audio records
  void setClockFormat(const std::string& f);         // hms | ms | tc
  std::function<void(const std::string&)> onClockFormat;
  ArrClock* clock() const { return fClock; }
  View* chordRow = nullptr;
  bool chordRowOn = false, chordRowOff = false;  // shown by hand, hidden by hand; neither = shown when the song has chords
  View *arcRow = nullptr, *arcHead = nullptr;  // the energy arc's lane under the ruler and its label (rest/song_views.cpp fills them)
  void showArcRow(bool on);
  void updateChordRow();
  // task W1-C: the time range over tracks and lanes (arrange/range.cpp). top / bottom = "track id|lane key" ("" = the clips)
  struct Range { double a = 0, b = 0; std::string top, bottom; bool on() const { return b > a && !top.empty(); } };
  Range range;                                   // the one drawn or touched last
  // ---- marquee_draw.cpp: Option+Space hears only the marquee, Record keeps only it, its edges find the hits, a double-click takes a phrase
  void playRange();
  bool playsRange() const { return fPlayEnd >= 0; }
  void restLoop(bool on);                        // the loop waits while one piece is played or recorded
  bool recordPiece(double& a, double& b) const;  // what Record would replace: the marquee; false = there is none
  double hitNear(double beat, int t0, int t1, double reach) const;  // a hit in the audio of these tracks, -1 = none that near
  bool phraseAt(double beat, int track, int lane, double& a, double& b) const;  // from one silence to the next; one hump of a curve
  RangeBox* box() const { return fRangeBox; }    // its handles, its tooltip and its walking lines (range_box.h)
  std::vector<Range> more;                       // the ones drawn before it with Shift held; what is done, is done in all
  void setRange(const Range& r, bool keep = false);  // {} = none. keep: the others stay
  std::vector<Range> ranges() const;             // all, `range` last
  bool addRange();                               // the next one is drawn beside it. false = there is none yet
  void dropRange();                              // the newest goes, the one before it is the active one again
  bool timeRange(double& a, double& b) const;    // its beats; false = there is none
  struct RowRef { int track, lane; };            // lane -1 = the track's clips
  std::vector<RowRef> rangeRows() const { return rangeRows(range); }
  std::vector<RowRef> rangeRows(const Range& r) const;
  song::RangeSel rangeSel() const { return rangeSel(range); }
  song::RangeSel rangeSel(const Range& r) const;
  std::vector<song::RangeSel> rangeSels() const;
  std::vector<MenuItem> curveItems();            // scale, tilt or stretch the automation curve in the range (lane_box.cpp)
  bool rangeSpan(double& a, double& b) const;    // from the first one's start to the last one's end
  SkRect rangeRect() const { return rangeRect(range); }  // in the timeline
  SkRect rangeRect(const Range& r) const;
  bool rangeMute();
  bool rangeSplit();
  bool rangeStretch(double k);                   // k times as long, from its start; the frame goes with it
  void askRangeStretch();                        // by how many percent
  bool rangeNext();                              // one more range of the same length after this one (Shift by hand)
  // ---- versions of a track (arrange/track_versions.cpp); on one of several selected tracks: all of them
  void newVersion(int track, bool copy);
  void useVersion(int track, int i);
  void stepVersion(int track, int d);
  void askVersionName(int track, int i);
  void deleteVersion(int track, int i);
  void versionsMenu(int track, std::vector<MenuItem>& out);    // the entries of the track menu's list
  static std::string versionName(const song::Track& t, int i);
  bool stepTake(int d);                          // the take lane below (1) or above (-1) plays inside the ranges
  bool rangeNarrow() const;                      // a line, not a box: it cuts the clips it crosses
  bool rangeCut();
  bool rangeRipple(double at);
  bool rangeMove(double at, int dTracks, bool copy);
  bool rangeCopy(bool cut);
  bool rangePaste();
  bool pasteOrigin();                            // the copied range or clips where they were copied: the same time, the same tracks
  void keepTimeMarks(double a, double b);        // after rangeCopy: what Paste time brings along besides clips and automation
  bool pasteTimeMarks(double at);
  double rangeClipLen() const;                   // how long the copied range is, in beats (0 = no range was copied last)
  bool rangeDelete();
  bool rangeDuplicate();
  void rangeMenu(SkPoint at);
  // task W1-C: the sections and markers (arrange/sections.h), under the ruler: a row of their own, or a slim strip while it is closed
  ArrSectionRow* sectionRow = nullptr;
  bool sectionRowOn = false;                     // the row is open
  void setSectionRow(bool on);
  int selectedSection() const;                   // -1 = none
  void selectSection(int i);                     // a click on it; Enter renames it
  void goToSection(int dir);                     // the start of the next (1) or the last one (-1), and selects it
  float rowsAbove() const;                       // the height of the rows between the ruler and the tracks
  void addSectionAt(double beat, bool open = true);  // asks its name (open: a closed row opens); whole bars; inside a section it cuts that one in two
  void renameSection(int i, bool isNew = false);
  void sectionMenu(int i, double beat, SkPoint at);  // i < 0 = an empty place
  void addMarkerAt(double beat);
  void renameMarker(const std::string& id);
  void markerMenu(const std::string& id, SkPoint at);
  // loops kept by name (arrange/kept_loops.cpp) and the list of every named place (arrange/places.cpp)
  void nameLoop();                               // keeps the loop: a field at its start; kept already: renames it
  void renameKept(const std::string& id);
  void loopKept(const std::string& id);          // it is the loop now, looping on
  void keptMenu(const std::string& id, SkPoint at);
  void goPlace(const Place& p);                  // the playhead there, a kept loop goes round too
  void openPlaces();
  void askInsertBars(double beat);               // the Insert silence window at the bar line closest to the beat
  void askSilence();                             // ... at the range, else at the playhead (arrange/silence.cpp)
  void askSilence(double beat, const std::string& place);
  void timeOfSection(double a, double b, const char* command);  // Cut or Copy time for a..b instead of the drawn range
  void loopRange(double a, double b);
  void loopSection(int i);  // loops it, or ends that loop
  bool sectionLooped(int i) const;
  void layOutScenes(double bars);                // every scene of the Clips view as a song, then shows it
  double dropBeat = -1;                          // a section block in the hand: where it would go
  bool dropCopy = false;
  ArrCorner* corner() const { return fCorner; }
  PianoRoll* pianoRoll() const { return fPiano; }
  ArrTimeline* timeline() const { return fTimeline; }
  ArrHeaders* headers() const { return fHeaders; }
  HintLine* hintLine() const { return fStatus; }
  ArrRuler* ruler() const { return fRuler; }
  ArrOverview* overview() const { return fOverview; }
  Button* playButton() const { return fPlayBtn; }
  Button* backButton() const { return fBackBtn; }  // Back to automation
  Button* loopButton() const { return fLoopBtn; }
  NumberField* tempoField() const { return fTempo; }
  Button* archiveButton() const { return fArchBtn; }
  ClipBar* clipBar() const { return fClipBar; }
  WarpBar* warpBar() const { return fWarpBar; }
  // where the keyboard piano's window goes when it hides, in window points: its button, else (the keys do not play) the main
  // one; empty = not shown
  SkRect keysButton() const;
  KeysPart* keysPart() const { return fKeysPart; }
  SkPoint recordMenuAt() const { const SkRect r = fRecordB ? fRecordB->winRect() : SkRect::MakeEmpty(); return {r.left(), r.top() - 4}; }
  AudioBar* audioBar() const { return fAudioBar; }  // an audio clip opened in place (double-click)
  bool editingAudio() const;
  std::vector<MenuItem> clipItems(const std::string& clipId);  // the entries of a clip's right-click menu
  Button* recButton() const { return fRecBtn; }

  // ---- stage 11: Clips view, Live view, Latency
  enum class Mode { Arrangement, Clips, Live };
  void setMode(Mode m);
  std::function<void()> onMode;  // it changed: Arrangement, Clips, Live
  Mode mode() const { return fMode; }
  void setGridAfter(const std::string& id);     // the grid after the song's end
  std::function<void(const char* key, const std::string& value)> onPref;  // set by AppCore: writes a setting
  void toSlot(const std::string& clipId);   // copy a song clip into the Clips view (first free scene of its track)
  void toLive(const std::string& clipId);   // copy it (or the selected clips) onto the Live page
  // clips in the hand carried out of the tracks, to the Browser's Stash (core/app_stash.cpp): phase 1 they move, 2 let go, 3 given
  // up; win = the pointer in window points. true = what lies there takes them, so they wait at home (2: it has taken them)
  std::function<bool(const std::vector<std::string>& ids, int phase, SkPoint win, bool copy)> onCarryOut;
  song::Launcher& launcher() { return fLaunch; }
  song::LivePlay& livePlay() { return fPartPlay; }    // Live: the parts of the song (song/live_play.h)
  std::function<void()> onParts;                      // which part plays, waits or is held changed
  struct LiveNext {                                    // the next song of the set list, as the row of parts shows it
    std::string name, words;                           // name "" = there is none
    bool ready = false, waits = false;
    bool operator==(const LiveNext&) const = default;
  } liveNext;
  void setLiveNext(const LiveNext& n);
  void frames() { wake(); }                            // something it shows is about to change: draw again
  std::function<void()> onSongLeaves;                 // another song is about to take this one's place
  struct LiveRec { bool take = false, layers = false; double seconds = 0; int layerCount = 0; } liveRec;  // recording in Live (files/live_rec.cpp keeps it); onParts when it changes
  song::LiveLogger liveLog;                           // what Live plays, written down while it plays (song/live_log.h)
  // ---- Live on the screen (live_screen.cpp, live_row.h)
  LiveRow* liveRow() const { return fLiveRow; }
  LiveCell* liveCell() const { return fLiveCell; }
  HoldCol* holdCol() const { return fHoldCol; }
  Button* liveButton() const { return fLiveBtn; }
  void livePartsChanged();                            // what the row, the tracks and the ruler show of Live changed
  bool liveShown() const { return fLiveH > 0; }       // also while it slides in or out
  float liveRowH() const { return fLiveH; }           // the height the row of parts has now
  float rowsTop() const;                              // from the row's top to the first track
  bool liveSpan(double& a, double& b) const;          // what goes round in Live now, song beats; false = Live is off
  bool liveSpanOf(int track, double& a, double& b) const;  // the same for this track, which may be held in another part
  std::vector<MenuItem> liveItems();                  // when a part takes over, and what the screen does
  void liveMenu(SkPoint at);
  // ---- the macros, the XY pad and the Fill of Live's parts (part_hands.cpp, song/part_macros.h). m: 0..7 a macro, 8 and 9 the
  // pad's two sides, kFillKey the Fill. A controller reaches those of the part that plays as "lm:0".."lm:7", "lm:x", "lm:y", "lm:fill"
  static constexpr int kFillKey = song::kPartHands, kMixKey = kFillKey + 1;  // kMixKey: mapping() while knobs go into a part's own mix
  static int liveMacroOf(const std::string& pid);     // -1 = another knob
  static std::string liveMacroPid(int m);
  std::string liveMacroName(int m) const;             // "Macro 3", or the name it was given
  int handsPart() const;                              // whose macros the controllers move: the part that plays, else the one under the cursor; -1 = none
  song::PartMacro partHand(int part, int m) const;    // as it stands, a turn in progress included
  void turnPartHand(int part, int m, double v);       // heard at once, written once a frame, one turn = one undo step
  void holdPartHand(int part, int m, bool on);        // in the hand: the turn ends on release, not by itself
  bool editPartHand(int part, int m, const song::PartMacro& x, const char* label, bool live = false);  // its name or its knobs; live: a drag goes on, endPartEdit() ends it
  void endPartEdit();
  bool editFill(const std::vector<song::FillTo>& f, const char* label, bool live = false);
  // a part's own mix (docs/native-ui/live-part-mix.md): knobs and Mutes it holds while it plays in Live
  bool editPartMix(int part, const std::map<std::string, double>& put, const std::vector<std::string>& take, const char* label, bool live = false);
  bool storePartMix(int part);                        // every level, pan, send and Mute as they stand now
  bool storePartKnob(int part, const std::string& pid);  // one knob, as it stands now; stored already: it comes off
  std::vector<MenuItem> partMixItems(int part);       // the menu of it, for the part's menu and the Stage window
  void partKnobItems(const std::string& pid, std::vector<MenuItem>& out);  // the same for one knob's menu
  bool partAtNow(const std::string& track, song::PartAt& at) const;  // the round a track is in, for the modulators that go by it
  void setFill(bool on);                              // the Fill key; it lets go by itself when another part takes over
  bool fillOn() const { return fPartsAuto.fill; }
  bool liveKnob(const std::string& pid, double& v) const;  // the part that plays there, or the Fill, holds this knob at v (0..1)
  // a knob was moved by a macro, the pad or the Fill; phases as touchKnob. What records in Live writes it down
  std::function<void(const std::string& pid, double v, int phase)> onPartHand;
  class LiveStage* stageWin = nullptr;                // the Stage window while it is open (live_stage.h)
  std::map<const void*, std::function<void()>> liveWatch;  // others who show the parts and their dials (the Push window's Live setup)
  void tellHands();                                   // a macro, the pad, the Fill or the mapping changed: to all of them
  std::function<void()> onHands;                      // a macro, the pad, the Fill or the mapping changed: the Stage window redraws
  // mapping (part_map.cpp): click knobs anywhere, each one goes to the macro (again: it comes off)
  void mapPartHand(int part, int m);                  // the same one again, or -1: stop
  int mapping() const { return fMapping.m; }              // -1 = none
  const std::string& mappingPart() const { return fMapping.part; }
  bool mapKnob(const std::string& pid, bool only = false);  // only: never takes it off (a controller's knob sends many steps)
  std::string knobTitle(const std::string& pid) const;  // "Bass, Filter · Cutoff"; "" = it is gone
  void newPartMenu(SkPoint at);
  void partMenu(int section, SkPoint at);
  void playPart(int section);                         // Live from this part (the arrow on a part's name)
  bool liveZoom = false, liveLow = false;             // Settings: zoom to the playing part, Low latency while Live is on
  void setLiveOptions(bool zoom, bool low);
  ClipsView* clipsView() const { return fClipsV; }
  SongEdge* edge() const;
  // a launcher clip in the hand, in window points; false = the song does not lie free under the pointer
  bool carrySlot(int track, const std::string& scene, SkPoint win);
  bool dropSlot(SkPoint win);
  LiveView* live() const { return fLive; }
  int latency = 0;                          // 0 off, 1 auto, 2 on
  bool latencyActive() const { return latency == 2 || (liveLow && fPartPlay.on()) || (latency == 1 && (fMode != Mode::Arrangement || fLaunch.anyPlaying() || fPartPlay.on())); }
  void setLatency(int m);
  void latencyText();
  // ClipsHost
  song::Song* hSong() override { return fSong.get(); }
  song::Launcher& hLauncher() override { return fLaunch; }
  double hBeat() override { return fBeat; }
  bool hPlaying() override { return playing(); }
  void hEdited(bool reload) override { if (!reload) prepareWarps(); edited(reload); }  // a slot edit: its warped audio may need a render
  void hNotify(const std::string& t, int kind) override { if (window()) window()->notify(t, kind); }
  float hRowTop(int track) override { return track >= 0 && track < (int)fRowY.size() ? fRowY[track] : 0; }
  float hRowH(int track) override { return rowHeight(track); }
  float hY0() override { return fV.y0; }
  float hRowsAbove() override { return rowsAbove(); }
  void hLayOutScenes(double bars) override { layOutScenes(bars); }
  void hScrollY(float dy) override { scrollBy(0, -dy); }
  void hEngineLoop(bool on, double a, double b) { fEngine->setLoop(on, a, b); if (playing()) fEngine->play(std::clamp(fBeat, a, b - 0.001)); }
  // the loop as shown and played: the song's own, or the open in-clip note editor's clip (task WLP5c, the page's picLoop)
  bool loopNow(bool& on, double& a, double& b) const {
    if (!fSong) return false;
    if (clipLoop()) { on = picLoopOn; a = picLoopA; b = picLoopB; return true; }
    on = fSong->loopOn; a = fSong->loopA; b = fSong->loopB;
    return true;
  }
  // an open clip (notes, warp, audio) has a loop of its own, around it at first; it follows the clip until it is drawn by hand
  void loopShown();                       // the engine, the button and every ruler learn of it
  bool clipLoop() const { return picLoop && (picOn() || fWzSaved || editingAudio()); }
  void openClipLoop(double a, double b);
  void closeClipLoop();                   // the song's own comes back
  bool followClip(double a, double b);    // the clip's ends moved; true = its loop went along
  bool picLoop = false, picLoopOn = false, picLoopDrawn = false;
  double picLoopA = 0, picLoopB = 0;
  bool hPress(const std::string& track, const std::string& scene) override;
  int hScene(const std::string& scene) override;
  bool hEditSlot(const std::string& track, const std::string& scene) override;
  void hSelectTrack(int track) override { selectTrack(track); }
  int hSelTrack() override { return selTrack; }
  std::vector<std::string> hSelClips() override { return {sel.begin(), sel.end()}; }
  void hCommand(const std::string& id) override { if (runCmd) runCmd(id); }
  bool hCommandOn(const std::string& id) override { return cmdOn && cmdOn(id); }
  void hLiveChanged() override;
  bool hArmed(const std::string& track) override { return armed(track); }
  void hArm(const std::string& track, bool on) override { arm(track, on); }
  SlotRec& hSlotRec() override { return fSlotRec; }
  void hShowInClips(const std::string& track, const std::string& scene) override;
  bool hSoundStart(const std::string& track, std::function<void(bool)> started) override;
  void hSoundStop(std::function<void(SlotSound&&)> done) override;
  void hPlayClips() override { clipOnly(); play(fCursor); }
  void hPref(const char* key, const std::string& value) override { if (onPref) onPref(key, value); }
  void hRestoreLoop() override { bool on; double a, b; if (loopNow(on, a, b)) fEngine->setLoop(on && !fLaunch.only() && !fPartPlay.on() && fSong->hearClip.empty() && !fLoopRests, a, b); }  // clip-only play never jumps
  void pressPlay();                                   // Play while only the dock's loops play: the song, from where it was
  void hPlayFrom(double beat) override { play(beat); }
  Window* hWindow() override { return window(); }


 private:
  std::unique_ptr<HearOne> fHear;
  std::unique_ptr<ScrubSound> fScrub;
  void hearLoaded();
  double hearBeat(double b, bool playing);
  void placeHead(double b);
  void scrubFill();
  bool quickTick(double now);
  void songChanged(bool reloadEngine);
  void reloadEngine();
  void updateRows();
  void wake();
  void wake(double now) override;  // a wakeAt() came due: only the hidden Map waits for one
  std::unique_ptr<song::Engine> fEngine;
  std::unique_ptr<song::Song> fSong;
  ArrView fV;
  std::vector<float> fRowY;
  ViewState fFitBack;
  struct Tall { float shown = 0; double raw = 0; } fTallRow, fTallLane;  // picture zoom: the heights without their limits
  double fTallPpb = 0;
  void tallFrom(double ppb);             // a height that was changed another way since starts from what is on the screen
  void growRows(double factor, float yContent, float yInView);
  std::vector<song::Meter> fMeters;
  song::Meter fMasterNow;
  bool fSelMaster = false, fSelNone = false;
  int fSelMasterOver = -1;
  std::unordered_map<std::string, float> fRed;  // effect id -> dB it turns down now
  std::unordered_map<std::string, float> fSign;  // effect id -> its live sign, 0..1
  std::unordered_map<std::string, double> fSignAt;
  std::unordered_map<std::string, std::vector<float>> fEqMoves;  // a Pro EQ's bands: dB each moves now
  std::unordered_map<std::string, std::string> fSigned;          // the effects that show a sign: id -> type (the engine's watch list)
  void signWatch();  // the watch list for the song as it is now
  std::unordered_map<std::string, double> fRedAt;
  fm::Value fRedOf;  // the song the watch list was made for
  bool takeReductions(double now, bool playing, float k);  // k = what is left of a bar that falls
  std::unordered_map<std::string, int> fTrackIndex;
  std::chrono::steady_clock::time_point fStopAt{};  // the last press of Stop
  double fBeat = 0, fCursor = 0, fLastMeterT = -1, fHeardT = -10, fLinesT = -10;  // looked at the levels; something sounded; the engine sent levels
  double fUserScrollT = -1e9;  // when you last moved the view yourself (follow waits 3 s)
  float fStayX = -1;           // "stay": where the playhead was on screen when Play was pressed
  bool fFollowHeld = false;    // you scrolled while playing and follow waits for the next Play
  bool fFollowRests = false;   // following is on but waits because you moved the view: its button is dim, a click brings the view back
  bool followRests() const { return follow && playing() && (fFollowHeld || now() - fUserScrollT < 3.0); }
  bool fPhHeld = false, fPhWas = false;  // the playhead is held by the mouse; the song played when it was grabbed
  bool fFresh = false;        // just started: no place near fFreshBeat was heard yet
  double fFreshAt = -1, fFreshBeat = 0;
  bool fStarting = false;     // play() was sent and the engine's thread has not started yet: keep looking
  double fStartingAt = -1;    // when tick() first saw that
  float fMasterScale = 1;
  ArrCorner* fCorner = nullptr;             // the buttons over the headers
  View* fHdrWin = nullptr;                  // the Track controls window (hdrWindow() asks if it is still there)
  struct { int edge = 0; float y0 = 0, h0 = 0, v0 = 0; } fMasterSize;
  struct MapJob { std::atomic<bool> done{false}; std::vector<MasterMap::Cell> cells; std::string error; };
  std::shared_ptr<MapJob> fMapJob;          // the lane's measurement, worked out on a thread of its own
  bool fOtherSong = true;                              // the next scene is another song's: nothing of the one before plays on
  bool fWasPlaying = false, fReloadAgain = false, fMixerTail = false, fSpecTail = false;
  double fReloadAt = 0;  // the engine was busy rendering a file: load the song again then (0 = nothing waits, -1 = in a second)
  bool fSoundAsked = false;  // task MWV: keys or a preview sound while the song stands
  double fListenUntil = -1;
  struct {
    std::string ret, track;
    double old = 0, level = 0, b0 = 0;
    bool lane = false, write = false;  // the send has a lane that plays; write this throw
    std::vector<song::Pt> pts;
  } fThrow;
  std::string fWorkDir;
  ArrTimeline* fTimeline = nullptr;
  std::string fMarkTrack;
  ArrHeaders* fHeaders = nullptr;
  ArrRuler* fRuler = nullptr;
  ArrOverview* fOverview = nullptr;        // mapPanel()'s picture of the song
  std::vector<ArrOverview*> fOverviews;    // and those of the other Maps
  void redrawOverviews();
  void overviewsTo(double beat);           // their playheads
  SongOverview* fSongOv = nullptr;
  ArrClock* fClock = nullptr;
  ArrTempoRow* fTempoRow = nullptr;
  ArrTempoHead* fTempoHead = nullptr;
  bool fSkipArm = false;
  void skipStep(double beat);
  double tempoShown(double beat) const;  // the transport's BPM number
  ClipBar* fClipBar = nullptr;
  WarpBar* fWarpBar = nullptr;
  AudioBar* fAudioBar = nullptr;
  PianoRoll* fPiano = nullptr;
  Button *fDragBtn = nullptr, *fPlayBtn = nullptr, *fLoopBtn = nullptr, *fSnapBtn = nullptr, *fFollowBtn = nullptr;
  Button *fBackBtn = nullptr, *fArchBtn = nullptr, *fToolBtn = nullptr, *fUndoBtn = nullptr, *fRedoBtn = nullptr;
  int fLanesOff = -1;
  // the buttons whose picture moves (live_icons.h, live_moves.cpp)
  ShelfButton* fShelfB = nullptr;
  HistoryButton* fHistB = nullptr;
  BellButton* fBell = nullptr;
  MagnetButton* fMagnet = nullptr;
  KeysButton* fKeysLit = nullptr;
  CurveButton* fCurve = nullptr;
  BoltButton* fBolt = nullptr;
  AskButton* fAsk = nullptr;
  const void* fSeqOf = nullptr;  // the song and the state of its history the Time Machine's hands were last turned for
  uint64_t fSeqSeen = 0;
  std::string fCurvePid;         // the automation the Record automation button draws
  double fCurveLook = -1, fAxolotlDue = 0, fMarkDue = 0, fBoltDue = 0, fBellDue = 0;
  uint32_t fChance = 0x2f6fe6;
  void historySeen();
  void curveStep(double beat, double now);
  std::string curvePick(double beat) const;
  song::Launcher fLaunch;
  song::LivePlay fPartPlay;
  LiveRow* fLiveRow = nullptr;
  LiveCell* fLiveCell = nullptr;
  HoldCol* fHoldCol = nullptr;
  Button* fLiveBtn = nullptr;
  float fLiveH = 0;
  Glide fLiveSlide;
  struct { bool saved = false, on = false; double x0 = 0, ppb = 0, a0 = 0, b0 = 0, a1 = 0, b1 = 0, t0 = -1, seenA = -1, seenB = -1; bool back = false; } fLiveView;  // the view on its way to a part, and the one from before
  bool stepLiveScreen(double now);                     // the row slides, the view goes to a part; true = still moving
  void liveViewTo(double a, double b);
  void liveViewBack();
  double liveFollow(double beat, float width) const;   // where the view goes while a part plays and the song stays
  int fSentAtLoad = 0;                                 // launches sent when the last scene load began
  bool fOnlyTold = false;
  void clipOnly();
  Mode fMode = Mode::Arrangement;
  bool fRoam = false;      // the next viewChanged may go further left than the view was
  double fRoamX0 = 0;      // how far left it is by hand (0 = in the song)
  bool fRoamY = false;                  // the next viewChanged() leaves the tracks where a zoom has put them
  bool fRoamTop = false;                // the next viewChanged() may go into the empty space above the tracks
  float fRoamLo = 0, fRoamHi = 0;       // ... and how far that was
  View *fLeftV = nullptr, *fLineV = nullptr, *fRightV = nullptr, *fChordSpacer = nullptr, *fSectionSpacer = nullptr;
  void syncSectionRow();
  std::vector<song::RangeData> fRangeClip;  // the copied ranges; empty = clips were copied last
  int fRangeClipTop = 0;
  song::TimeMarks fTimeMarks;                    // Cut and Copy time: the sections, chords and markers that were in it
  double fRangeClipAt = 0;                       // the beat it was copied from
  void rangeShift(int dTracks);
  RangeBox* fRangeBox = nullptr;
  double fPlayEnd = -1;                          // Option+Space: it stops here
  bool fLoopRests = false;
  void rangeRedraw();
  void stretchMenu(std::vector<MenuItem>& out);
  bool takesInRanges() const;
  const SnapSpot* snapMagnet(double b, double most) const;  // the nearest place that pulls, within `most` beats
  std::vector<SnapSpot> snapSpots() const;
  double smartLine(double b) const;
  double smartMove(double start, double d, double len) const;
  double snapFound(double at, const SnapSpot* to, double line, const std::string& word = {}) const;
  void guideTo(SnapGuide g) const;
  mutable std::vector<SnapSpot> fSpots;
  mutable SnapGuide fGuide;
  bool fSnapHeld = false, fSnapLoop = true;
  int fSnapRow = -1;
  double fSnapHit = -1;
  void needSectionRow();
  std::string fSelSection;                       // its id
  void nameKept(const std::string& id, double a, double b);  // the field at the loop's start; no id = a new one is kept
  View* fNameField = nullptr;
  ClipsView* fClipsV = nullptr;
  LiveView* fLive = nullptr;
  SlotRec fSlotRec{this};
  Button *fModeBtn[3] = {nullptr, nullptr, nullptr}, *fLatBtn = nullptr;
  void layoutMode();
  // the Live page in the timeline (live_page.cpp)
  void syncLive();     // the tracks hold the page's clips exactly while Live is shown
  void liveFit();      // the page fills the width (until you zoom)
  void clampLive();
  bool fInLive = false, fLiveFit = false;
  struct { double x0 = 0, ppb = 12, cursor = 0; } fSongView;  // the song's view, back when Live closes
  std::vector<fm::Value> fClipboard;
  std::vector<int> fClipboardRows;
  void updateLiveValues(double beat, bool numbers = true);  // numbers: the headers show the new values now
  void updateHdrNumbers();                                  // the volume and pan boxes of the tracks whose automation moved them
  double autoNow(const song::Track& t, song::Knob::Kind kind, const char* key, double stored) const;
  std::unordered_map<std::string, std::pair<double, double>> fHdrDrawn;  // track -> the volume and pan its header shows (automated tracks only)
  std::set<std::pair<int, int>> fLiveDirty;                  // lanes (track, lane) whose shown number is old
  std::set<std::string> fArmed;
  std::map<std::string, float> fRecLevels;
  struct { std::string id; Sign sign = Sign::Press; float part = 0; SignRun run; } fMaking;
  struct TakeCache { fm::Value tk, clips; std::vector<TakeRow> rows; };
  std::unordered_map<std::string, TakeCache> fTakeRows;          // by track id, while the lanes are shown
  struct Rec {
    bool active = false, held = false;
    int track = -1;
    std::string id;           // pauto id "t:<tid>:<key>"
    double b0 = 0, last = 0, letGo = 0;  // letGo: a knob moved without a press is let go at this time
    std::vector<song::Pt> old, pts;
  } fRec;
  std::vector<Rec> fRecAlong;              // the other knobs of the same pull (pullKnobs), written at the same time
  std::set<std::string> fPull;
  bool fRecMany = false;
  bool recTo(const std::string& id);       // the one that is written as `id` becomes fRec
  void recEnd(double beat);                // all of them, one undo step
  void recStep(double beat, bool force = false);
  void recFinish(double beat);
  struct Turn { double n = 0, at = 0; bool dirty = false; };
  std::map<std::string, Turn> fTurns;      // knob_turn.cpp
  std::set<std::string> fHands;            // knobs held by a hand on the controller
  bool fMasterLive = false;
  struct Learn { std::string tid, item, pid; bool made = false; std::map<std::string, double> base; } fLearn;
  bool fMacroBusy = false;                 // a macro is moving its knobs: they do not move it back
  std::vector<std::string> fMacroHeld;     // the knobs that follow the one in the hand
  void macroTouched(const song::Knob& k, double n, int phase);
  void macroLearnTouch(const song::Knob& k, double n, int phase);
  void writeTurn(const std::string& pid, double n);
  void endTurn(const std::string& pid);
  bool stepTurns(double now);              // once a frame; true while a turn is open
  double fRecStill = -1;    // Write: the value at the last move
  double fRecMoved = 0;     // Write: the beat of the last move
  struct ClipW { std::string key, track, k, clip; double base = 0; std::vector<song::Pt> pts; } fClipW;  // Clip write in progress
  bool clipWrite(int track, const std::string& k, double v, int phase);
  void clipWritePut();
  void clipWriteEnd();
  // a mix of its own for a section (section_mixes.cpp): the screen, the faders and a standing engine follow the playhead
  void mixFollows();                       // the playhead or the song moved
  void mixGlide();                         // the faders between two mixes, while the song plays
  void sendSectionMix(bool again = false); // a standing song's lanes rest: its mix goes as plain values
  void holdMix(const std::string& pid, double v);  // a knob the sections move is in the hand: they leave it alone
  std::string fMixHeld, fMixSent, fMixTold;        // that knob; what the engine has; the mix a notice named already
  double fMixHeldV = 0, fMixHeldAt = 0;
  unsigned fMixWrites = 0;
  bool fMixPush = false, fMixGlides = false;
  // Live's macros (part_hands.cpp)
  struct PartTurn { std::string part; int m = 0; song::PartMacro x; double at = 0; bool dirty = false, held = false; };
  std::vector<PartTurn> fPartTurns;
  // a knob the part holds by its own mix or by a Live lane, in the hand: the mix takes the value, the lane goes on afterwards
  struct KnobTurn { std::string part, id; double v = 0, at = 0; bool dirty = false, held = false, lane = false; };
  std::vector<KnobTurn> fKnobTurns;
  uint64_t fRounds = 0;                            // which rounds are heard; a macro with chance stands elsewhere in the next
  void roundsMoved();
  void hearPartMutes(const std::string& part, const std::map<std::string, std::string>& held);
  song::PartsAuto fPartsAuto;
  std::string fFillPart, fHandsOf, fPartSent;      // the part the Fill was pressed in; what was heard last; what a standing engine has
  struct { std::string part; int m = -1; } fMapping;
  bool touchPartKnob(const std::string& pid, double v, int phase);  // a knob a macro holds is moved by hand: its macro goes along
  std::string partAt(const std::string& pid) const;  // the part this knob's track plays
  void takeHands(bool send);                       // which knobs follow the hand now
  bool stepPartTurns(double now);
  void endPartTurns(bool all);
  void partsHeard();                               // another part, or other holds, are in your ears
  void sendPartValues(bool again = false);         // a standing song's lanes rest: what the part brings goes as plain values
  void handsMoved();
  void pushAuto(bool fresh = false);       // the engine's lanes and modulators, when they changed (fresh: a scene just loaded)
  void sendKnob(const song::Knob& k, double n);
  void sendPan(int track);                          // its pan and both sides, as the song has them, to the engine
  std::vector<int> panTracks(int track) const;      // the tracks a pan menu works on
  std::vector<std::string> fAutoPids;      // the knobs in the engine's list
  std::vector<std::string> fAutoSilent;    // volume knobs with a lane or a modulator that are not in it because their track is not heard
  std::unordered_map<std::string, std::chrono::steady_clock::time_point> fMoved;  // when each knob last moved
  double fHeldSent = 0;                    // when laneHeld last told the engine
  std::string fAutoText, fLastKnob, fHeldKnob;
  std::set<std::string> fLinks;            // the sends at 0 the loaded scene has a connection for
  Button* fRecBtn = nullptr;
  // warp renders (stage 7b): one worker per render, joined when the screen goes
  void prepareWarps();
  std::vector<std::thread> fWarpThreads;
  // the waves' low / mid / high tint: measured once per audio file on one worker thread after opening
  struct ToneJob {
    struct Item { std::string buf, wav; int n; std::vector<uint8_t> tone; };
    std::vector<Item> items;
    const song::Song* song = nullptr;
    std::atomic<bool> stop{false}, done{false};
    std::thread th;
    ~ToneJob() { stop = true; if (th.joinable()) th.join(); }
  };
  std::unique_ptr<ToneJob> fTone;
  std::set<std::string> fToneTried;
  void measureTones();
  void takeTones();
  bool fTonesOn = true;
 public:
  void tonesChanged();  // Settings: Low, mid and high in waveforms
 private:
  std::set<std::string> fWarpTried;
  std::map<std::string, std::string> fWarpBuf;  // the recording each clip's last render was made from
  std::shared_ptr<std::atomic<int>> fWarpDone = std::make_shared<std::atomic<int>>(0), fWarpPending = std::make_shared<std::atomic<int>>(0);
 public:
  int warpPending() const { return *fWarpPending; }
 private:
  void refreshButtons();
  NumberField* fTempo = nullptr;
  double fTempoGrab = -1;  // the beat the playhead was at when the tempo number was grabbed, -1 = it is not held
  MixerPanel* fMixer = nullptr;
  Button* fMixerBtn = nullptr;
  View* fTabStrip = nullptr;
  Label* fName = nullptr;
  HintLine* fStatus = nullptr;  // the engine's state, or what is under the pointer (task EASE)
  // task WLP: the frame bars (frame_bars.cpp)
  void buildTopBar();
  void placeTopRow();
  bool fTopRoom = false;
  void buildBottom();
  void barControl(const std::string& id, const std::string& name, View* v, float w, bool keep = false, Button* b = nullptr, bool grouped = false);
  void addCmd(std::vector<MenuItem>& items, const char* label, const char* id, const char* key = "");
  void logoMenu(View* at);
  void playMenu(View* at);
  void recordMenu(View* at);
  void bellMenu(View* at);
  void masterMeter(float l, float r);
  std::shared_ptr<MasterPop*> fMasterPop = std::make_shared<MasterPop*>(nullptr);
  std::shared_ptr<View*> fMetroPop = std::make_shared<View*>(nullptr);
  std::shared_ptr<View*> fTutorial = std::make_shared<View*>(nullptr);
  Button *fHelpBtn = nullptr;
  std::map<int, float> fFaderLive;  // faders being moved (track, -1 = the master): not in the song yet
  std::string fFaderLast[3];        // the track last moved in each third
  std::vector<std::pair<std::string, double>> fFaderSeen;  // every track's volume at the last look: the one that changed was moved
  class MiniMixer* fMini = nullptr;    // the three faders over the Mixer button
  class Genie* fMixerGenie = nullptr;  // the Mixer flowing out of its button and back
  double fMasterFrom = 0, fMasterAt = 0;
  bool fMasterMoving = false;
  void flashStep(double beat, double bpm, bool playing);
  std::vector<BarControl> fBarControls;
  struct BarRow { View* row; std::vector<View*> built; std::vector<View*> guests; };  // guests: parts of other rows that stand here now
  // a control that stands by itself, out of its group or on another bar, in a small group of its own
  struct SoloPart { std::string id; View *box, *at, *from; bool stacked, showText; int ground; float height, marginTop; };
  std::vector<SoloPart> fSolo;
  void placeSolos();                               // the bars follow the "=id" entries of the two orders
  void soloHome(size_t i);
  std::vector<std::string> builtKeys(const BarRow& r) const;
  BarRow* rowOf(const View* row);
  const BarRow* rowOf(const View* row) const;
  BarLook* lookOf(const BarControl& k) const;
  bool pictureMoves(const BarControl& k) const;
  bool stepPictures(double now);
  View* fPictureClock = nullptr;
  bool fPictures = false;                          // a button wears another picture than its own
  double fPictureAt = -1;
  bool fBarsHeld = false;                          // several settings change at once: applyControls waits
  View *fTopSpace = nullptr, *fAutoGroup = nullptr;
  std::shared_ptr<View*> fMover = std::make_shared<View*>(nullptr);
  std::vector<BarRow> fRows;  // the bars and button groups whose order can change, as built
  std::string orderKey(const View* v) const;
  std::string orderPref(const View* row) const;
  std::vector<std::string> orderNow(const std::string& key, const View** row, bool hiddenToo) const;
  void orderControls();
  struct Bar { const View* view; const char *pref, *name; };
  std::vector<Bar> bars() const;  // where the buttons stand that can be moved, hidden and renamed
  std::vector<BarExtra*> fExtras;
  std::shared_ptr<MinuteWaker> fMinute;
  const song::Song* fWorkSong = nullptr;
  double fWorkAt = 0, fActedAt = -1e9;
  std::function<void()> fMixerPair;  // the width of the Mixer + loudness group: both change size and can be hidden
  int fFlash = 0, fKickTrack = -1;
  long long fKickLook = -1;
  float fPlayFlash = 0, fKickAvg = 0;
  double fKickBeat = -1;
  void buildTopSlot();
  void buildFloats();
  void modesScroll();                    // Arrange / Clips / Live go up with the tracks; in Clips and Live they stay
  View *fHeadTools = nullptr, *fTools = nullptr, *fModeTools = nullptr, *fLiveSpacer = nullptr;  // buildFloats()
  bool fHdrRight = false;
  View *fTopSlot = nullptr, *fTransportRow = nullptr;
  std::map<std::string, std::vector<double>> fOvers;
  int fSongsOpened = 0;
  CaptureButton* fCapture = nullptr;
  View *fTopRow = nullptr, *fTopLeft = nullptr, *fTopRight = nullptr;  // around the top bar: the window's buttons
  Label* fTopName = nullptr;  // the song's name while Focus hides the bar and the window's buttons stay
  View *fTopBar = nullptr, *fBottom = nullptr, *fTransport = nullptr;
  std::unique_ptr<View> fBottomOwn;
  FloatHolder* fFoot = nullptr;
  View* fSideV = nullptr;
  void setFoot(float h);
  void placeBarParts();                            // after a layout: the second row, its grip and the Map's handle
  void partsPointer(SkPoint p, bool inside, bool down);  // every move of the pointer: the second row and the dock's grip come and go
  void stepShelf(double t);
  std::unique_ptr<View> fShelfOwn;                  // until the window's root takes them (placeBarParts)
  BarShelf* fShelf = nullptr;
  ShelfGrip* fShelfGrip = nullptr;
  MapHandle* fMapHandle = nullptr;
  struct { SkRect grip = SkRect::MakeEmpty(); } fPlaced;  // the place last asked for
  MetroButton* fMetro = nullptr;
  LoopButton* fLoopSign = nullptr;
  PlayStop* fPlayStop = nullptr;     // fPlayBtn
  RecordButton* fRecLit = nullptr;   // fRecordB
  Button* fAutoMode = nullptr;
  std::function<void(bool)> fAutoSync;             // the automation pill shows the parts that are needed now
  std::vector<View*> fBarBuilt;                    // the transport bar's parts in the order they were built
  struct { bool wait = false, want = false, over = false; double since = -1; int layers = 0; } fShelfAt;
  bool fShelfTab = false;       // Settings: Spectrum and Low latency live in the second row, not on the bar
  bool fChipsFolded = false;    // a narrow window sent them there
  std::function<void()> fChips;  // puts them where they belong now
  ArrMapPanel* fMap = nullptr;
  std::vector<std::unique_ptr<MapDock>> fDocks;  // [0] = fMap; one that was taken away waits (used = false) for the next one
  std::vector<ArrMapPanel*> fMaps;       // those in use
  View* fMapSlot[2] = {};                // left and right of the tracks
  bool fSeveral = false, fOthersAside = false, fPressed = false;  // fPressed: a mouse button is down somewhere in the window
  float fFootH = 0;                      // how far the arrangement goes on under the floating bars
  MapDock& newDock(ArrMapPanel* m);
  void listMaps();
  View* holderOf(MapSide s) const;
  void putMap(MapDock& d, MapSide s);
  void showDock(MapDock& d, bool on);
  bool inUse(const MapDock& d) const { return &d == fDocks[0].get() || (d.used && fSeveral); }
  bool dockShown(const MapDock& d) const;
  bool atMapEdge(MapDock& d, SkPoint p) const;
  bool nearMapTab(const MapDock& d, SkPoint p) const;
  void mapPointer(MapDock& d, const PointerEvent& e, SkPoint p);
  void stepMapPeek(MapDock& d, double t);
  void slideMap(MapDock& d);
  void stepMapSlide(MapDock& d, double t);
  void mapCut(MapDock& d, float cut);
  void mapUnder(MapDock& d);
  void liftMap(MapDock& d);
  void dockMap(MapDock& d, bool show);
  void placeMapTab(MapDock& d, bool seen);
  CpuMeter* fCpu = nullptr;
  MidiLights* fMidiLights = nullptr;
  uint64_t fClockSent = 0;
  SettingsMark* fMark = nullptr;
  LoudButton* fLoudBtn = nullptr;
  std::vector<MouseTool> fMore;        // the added mouse tools (mouse_tools.cpp)
  int fMoreDown = -1, fMoreHeld = -1;  // in the hand; its modifiers are held
  bool fMorePress = false;             // a press is on: with fMoreDown, or with the button's own tool
  std::vector<Key> fHolds;             // the held keys that have a tool, the last one pressed at the end
  int fMoreLast = -1;                  // the one used last: the fourth button stays on it
  Button* fMoreBtn[2] = {nullptr, nullptr};
  void moreButtons();                  // the third and the fourth button: there or not, how wide
  void moreRedraw();
  void paintMore(SkCanvas* c, const Ctx& x, const SkRect& r, int k) const;
  Button *fToolR = nullptr, *fAutoBtn = nullptr, *fHomeBtn = nullptr, *fRecordB = nullptr;
  WebButton* fSpecBtn = nullptr;
  KeysPart* fKeysPart = nullptr;
  TempoOrbit* fOrbit = nullptr;
  LocatorLcd *fLocL = nullptr, *fLocR = nullptr;
  friend class LocatorLcd;
  friend class ArrMapPanel;
  friend class ArrTimeline;
  friend class ArrHeaders;
  friend class ArrRuler;
  friend class ArrOverview;
  friend class SongOverview;
  friend class WarpBar;
  friend class AudioBar;
};

// the arrangement's tools: name and what it does, in the order of the tool lists (tools.cpp)
void drawCount(SkCanvas* c, const Ctx& x, int n, float cx, float cy);  // the small number of a chop, around this point
struct ToolInfo { ArrangeScreen::Tool tool; const char *id, *name, *what; };
const std::vector<ToolInfo>& arrangeTools();
const ToolInfo& toolInfo(ArrangeScreen::Tool t);

inline bool waveHover = true;  // Settings > Look > Quiet waves grow under the mouse

// the clips area
class ArrTimeline : public View {
 public:
  explicit ArrTimeline(ArrangeScreen* s);
  ~ArrTimeline() override;
  void hoverChanged() override;
  float waveScaleOf(const std::string& id) const { return waveZoom(id); }  // tests
  SkRect clipWinRect(int track, int clip) const { return clipRect(track, clip).makeOffset(winRect().left(), winRect().top()); }
  // what is being picked with Select, for its walking line (range_box.cpp): a box or a loose shape. drawing(): a marquee grows
  SkRect pickRect() const;
  SkRect pickArea() const;
  const std::vector<SkPoint>& lassoPath() const { return fLasso; }
  bool drawing() const { return fG == G::Range || fRangeG; }
  bool sweeps() const { return fG == G::Range || fG == G::Marquee || fG == G::Lasso; }  // a box is being drawn: Space held moves it
  void hold(bool on) { fHold = on; }
  static constexpr float kStrip = 7;      // along the top: a drag there is a marquee over all tracks
  LaneHand& hand() const { return *fHand; }  // the automation lanes: drawing, gestures, their selection
  std::string helpAt(SkPoint p, SkRect* area) const override;  // tutorial.cpp
  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOver(SkCanvas* c, const Ctx& x) override;
  void rowGround(SkCanvas* c, const Theme& th, int track, float y, float h, const SkRect& clip);         // a row under its clips
  void groupBars(SkCanvas* c, const Theme& th, int track, float y, float h, double b0, double b1);        // a group's row: the clips of its tracks as thin bars
  bool pinches() const override { return true; }
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  void paintCrosses(SkCanvas* c, const Ctx& x);              // measure.cpp
  void paintSnapGuide(SkCanvas* c, const Ctx& x);            // snap.cpp
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;  // ease/cursors.cpp
  std::string hintAt(SkPoint p) const override;              // ease/hints.cpp
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void paintOverlay(SkCanvas* c, const Ctx& x) override;  // the playhead and the live value dots (task SPB; arrange/playhead_live.cpp)
  SkRect sectionLine(int end) const;  // the line at the start (1) or end (2) of the section under the pointer or in the hand; empty = none
  SkRect overlayArea() const override;  // the strip around the playhead, unless loops play too
  void playheadTo(double beat);   // moves the overlay by whole device pixels; paints nothing
  void heldTo();                  // Live: the held tracks' playheads moved
  // what the playhead's line crosses, row by row: looked up again only when the playhead leaves the stretch it holds for,
  // or rows and clips change (ArrangeScreen::phEpoch)
  struct PhRow { int track; float top, bottom; bool clip; };
  const std::vector<PhRow>& phRows() const;
  // Live (live_paint.cpp): what does not go round is a little darker; a held track's own thin playhead
  void paintRound(SkCanvas* c, const LoopSpan& loop, const SkRect& clip);
  void paintHeld(SkCanvas* c, const Ctx& x);
  bool heldAt(int track, float& x) const;
  std::map<std::string, LinePos> fHeldPos;
  void dropPictures() { fPics.clear(); fNotePics.clear(); fWavePics.clear(); }
  // ---- hands.cpp
  bool tick(double now) override;                      // the glide after a drag of empty space, and the wheel's
  void stopGlide() { fVel = {0, 0}; fWheel = {}; }
  // the wheel eases out (40 ms) instead of jumping a notch at a time; points, or the log of a zoom factor
  void wheelPan(float dx, float dy, bool precise);
  void wheelZoomBy(double f, float x, float y) { wheelZoomBy(f, x, y, fS->wheel.picture); }
  void wheelZoomBy(double f, float x, float y, bool tall);
  bool wheelZooms() const { return fWheel.zoom != 0 || fWheel.tall != 0; }
  void wheelHeightBy(double f, float y);
  bool quickCancel();
  bool holding() const { return fG == G::Hand || fG == G::Pan || fVel.x() != 0 || fVel.y() != 0; }
  bool cancelHand();
  static double (*handClock)();                        // seconds; the tests put their own clock here
  static float gainY(const SkRect& clip, double db);   // where an audio clip's gain line sits
  void themeChanged() override { dropPictures(); }
  ArrHit hitAt(SkPoint p) const;
  SkRect clipRect(int track, int clip) const;
  // How much of a clip's name strip there is: 1 on a clip of the usual height, 0 on a low one, where the notes, the wave and the
  // automation have the whole clip and the name floats over them, small (Ilja, 25 Dec 2026). In between it goes gradually.
  static float headShare(const SkRect& r) { const float k = std::clamp((r.height() - 30) / 24, 0.f, 1.f); return k * k * (3 - 2 * k); }
  static float bodyTop(const SkRect& r) { return r.top() + 1.5f + 14.5f * headShare(r); }
  static SkRect clipBody(const SkRect& r) { return SkRect::MakeLTRB(r.left(), bodyTop(r), r.right(), r.bottom() - 1.5f - 1.5f * headShare(r)); }  // under the name: the wave, the folded automation
  static SkRect noteBox(const SkRect& r) { return SkRect::MakeLTRB(r.left() + 2, bodyTop(r) + 1 + 2 * headShare(r), r.right() - 2, r.bottom() - 2 - headShare(r)); }  // its notes
  static float stripShare(const SkRect& r) { return std::clamp((headShare(r) - 0.35f) / 0.3f, 0.f, 1.f); }  // for clipFace: the strip comes and goes within a few points of height
  // A clip's name as it stands on a clip of this height: size, place, and on a low one the ground's colour around the letters.
  // The song overview draws it with this too. left / end: where it may begin and has to end; alpha: how much of the ink
  static float nameSize(const SkRect& r) { return 8.2f + 1.4f * headShare(r); }
  static void drawClipName(SkCanvas* c, const Ctx& x, const SkRect& r, const std::string& name, float left, float end, SkColor ink, SkColor ground, float alpha = 1);
  static float clipFill(const Theme& th, bool dim, bool seld);  // the share of its colour in a clip's body
  static SkColor clipFace(SkCanvas* c, const Theme& th, const SkRect& r, const song::Track& t, const song::Clip& k, bool seld, float strip = 1);  // body and name strip (strip: how much of it shows); the name's ink
  static void clipEdge(SkCanvas* c, const Theme& th, const SkRect& r, SkColor base, bool seld);  // the thin line around it, in a look that fills its clips
  static SkColor clipInk(SkColor color, const Theme& th, bool mute);  // the notes and waves in a clip
  static SkColor waveBright(SkColor ink, const Theme& th);            // where a wave's ink goes at a hit: white, or black in a look with dark ink
  static SkColor rowColor(const Theme& th, bool selected);            // a track's row behind its clips
  // Where the notes of a clip stand: its lowest note at the foot, its highest at the top. Fewer than 8 rows: those 8 rows around
  // them, so that two neighbouring notes stay neighbours. The note editor in the clip uses the same places.
  struct NoteRows { float hi, step, noteH; float top(int p) const { return (hi - p) * step; } };
  static NoteRows noteRows(int lo, int hi, float height, float noteH);
  const std::string& hoverClip() const { return fHover.clipId; }
  float xOf(double beat) const { return float((beat - fS->fV.x0) * fS->fV.ppb); }
  double beatAt(float x) const { return fS->fV.x0 + x / fS->fV.ppb; }
  std::string emptyHint;  // the line an empty song shows now
  int picturesBuilt = 0, clipsDrawn = 0, warpMarks = 0;  // counted for the checks
  void paintPads(SkCanvas* c, const Ctx& x, const std::function<float(double beat)>& at);  // a Live page's pad slots
  SongEdge edge;                  // the space outside the song (song_edge.h)
  // an audio clip's waveform in clip beats x 0..1, recorded once
  sk_sp<SkPicture> clipPicture(const song::Clip& c, SkColor color, const Theme& th, bool mute = false);
  // a clip's notes (note_art.h) from (x, y) on, ppb points a beat, h points tall; noteH: the tallest note, for the height the mesh is
  // made for. The mesh is kept and stretched until the zoom or the height is too far from the one it was made for. One a clip and place
  void drawNotes(SkCanvas* c, const song::Clip& k, SkColor color, const Theme& th, bool mute, float x, float y, double ppb, float h,
                 const std::function<float(float)>& noteH = {}, const char* place = "");
  void drawWaveIn(SkCanvas* c, const Theme& th, int track, int clip, const SkRect& r, float alpha);  // an audio clip's waveform over r (the note editor shows it behind the notes)

 private:
  bool warpView(const song::Clip& k) const;  // the Warp tool shows this clip's markers and grid
  sk_sp<SkPicture> wavePicture(int track, int clip, const Theme& th, float pxPerPoint);  // an audio clip on its track, for the zoom on screen
  void drawClip(SkCanvas* c, const Ctx& x, int ti, int ci, float y, float h);
  bool earlySpan(int ti, int ci, double& a, double& b) const;  // sound from before Record that shows left of a clip (early_sound.cpp)
  void drawEarly(SkCanvas* c, const Ctx& x, int ti, int ci, float y, float h);
  // Shift in the warp view (Ilja, 13 Dec): the piece between two markers lights up under the pointer and slides with both of them
  struct WarpPiece { std::string clipId; int k = -1; bool operator==(const WarpPiece&) const = default; } fPiece;  // k = its left marker
  WarpPiece warpPieceAt(SkPoint p, uint32_t mods) const;
  void hoverPiece(SkPoint p, uint32_t mods);
  void drawWarpPiece(SkCanvas* c, const Ctx& x, const song::Clip& k, float top, float bottom);
  void keysChanged(SkPoint p, uint32_t mods) override { if (fG == G::None) { hoverPiece(p, mods); moreHover(p, mods); } }
  bool sideButtons() const override { return true; }
  bool keyIsButton(Key k, uint32_t mods, SkPoint) const override { return fG == G::None && fS->song() && fS->moreFor(mods, kKeyButton + (int)k) >= 0; }
  bool press(const PointerEvent& e, SkPoint p);      // pointer() with an added tool's keys and button taken off it
  int moreAt(SkPoint p, uint32_t mods, int button) const;  // the added tool a press here has, -1 = none
  void moreHover(SkPoint p, uint32_t mods);
  std::string plainHint(SkPoint p) const;            // hintAt() before the added tools' keys are put in
 public:
  void moreChanged();                                // another tool is shown: the hands on the clip under the pointer come or go
 private:
  uint32_t fMoreMods = 0;                            // the keys that called the tool in the hand
  bool fOwnHand = false;                             // it came by a key or a button of its own: it works on lanes and in a range too
  void drawWarpGrid(SkCanvas* c, const song::Clip& k, const SkRect& r);
  float drawGroove(SkCanvas* c, const Ctx& x, const song::Clip& k, float at, const SkRect& r, SkColor ink);  // clip_groove.cpp
  void drawShifts(SkCanvas* c, const Ctx& x, const song::Clip& k, const SkRect& r);
  void warpLines(const song::Clip& k, const SkRect& r, double step, const std::function<void(float, int)>& f) const;
  // ---- clip_tabs.cpp: a clip's colours, and the repeat tabs and resize lines at the ends of the clip under the pointer
  static constexpr float kClipHead = 15;  // the name strip
  static SkColor clipBase(const Theme& th, const song::Track& t, const song::Clip& k);
  struct Ends { int first = -1, last = -1; SkRect l, r; float size = 0; };  // the end clips of a clip or a chain, and the size of its lit corners
  bool endsOf(int track, int clip, Ends& e) const;       // false: too small for lit corners
  SkRect wholeRect(int ti, int ci) const;                // a clip's box; of a repeated clip from its first to its last repeat
  float cornerSize(const SkRect& whole) const;           // of a clip or a whole chain; 0 = none
  static constexpr float kFadeDot = 20;                  // a fade's dot sits this far inside the fade's end, clear of the lit corner
  static float fadeDotY(const SkRect& clip) { return clip.top() + (clip.height() >= 44 ? bodyTop(clip) - clip.top() + 6 : 5); }
  static SkColor clipHead(const Theme& th, const song::Track& t, const song::Clip& k, bool seld, SkColor* ink);  // the name strip's colour, and the name's
  int fTabTrack = -1, fTabClip = -1;                     // whose lit corners this paint shows
  static float tabHeight(const SkRect& clip) { return std::min(kClipHead, clip.height() / 2); }
  bool tabAt(int track, SkPoint p, ArrHit* h) const;
  bool tabsFor(int& track, int& clip) const;             // whose tabs show now
  void drawTabs(SkCanvas* c, const Ctx& x, int track, int clip);
  void hoverBox(int track, int clip);                    // redraws what the pointer on a clip changes: the clip, or its whole chain with the tabs
  void drawWarp(SkCanvas* c, const Ctx& x, const song::Clip& k, const SkRect& r, const SkRect& top, SkColor ink);  // warp_bar_draw.cpp; ink = the wave's colour
  using Pads = song::Song::LivePads;                         // one Live pad, and how many the page has
  Pads livePads() const;
  bool padsShown() const;
  void paintLiveUnder(SkCanvas* c, const Ctx& x);           // live_page.cpp
  void paintLiveEnd(SkCanvas* c, const Ctx& x);
  void paintLivePlaying(SkCanvas* c, const Ctx& x);
  void drawTakeLane(SkCanvas* c, const Ctx& x, int ti, int li, float y, float h);
  bool takePointer(const PointerEvent& e, SkPoint p, int ti, int li);  // press on a take lane
  void takeDrag(const PointerEvent& e, SkPoint p);
  void drawRange(SkPoint p, uint32_t mods);  // task W1-C (range.cpp)
  int rangeZone(SkPoint p) const;            // 0 outside, 1 inside, bits 2 left, 4 right, 8 top, 16 bottom edge
  bool rangeDown(const PointerEvent& e, SkPoint p);
  bool rangeDrag(const PointerEvent& e, SkPoint p);
  SkRect ghostRect(const ArrangeScreen::Range& r) const;
  void ghostRedraw();
  int rangeOthers(SkPoint p);                // the pointer is on another range: that one is the active one now
  void paintRange(SkCanvas* c, const Ctx& x);
  int fRangeG = 0, fRangeDt = 0;
  double fRangeAt = 0;
  bool fRangeCopy = false, fRangeRip = false;
  std::string rowKey(float y, bool top) const;
  void rangeLine(double b);  // redraws one upright line
  std::vector<song::RangeData> fRangeData;
  ArrangeScreen::Range fRange0;               // as it was when its edge was taken
  bool fRangeAdd = false;                         // Shift: this one is drawn beside the others
  ArrangeScreen* fS;
  std::unique_ptr<LaneHand> fHand;
  std::unordered_map<std::string, sk_sp<SkPicture>> fPics;
  struct NotePic { std::string key; float h = 0; double px = 0; sk_sp<SkVertices> mesh; };
  std::unordered_map<std::string, NotePic> fNotePics;  // by clip id and place
  struct WavePic { std::string key; sk_sp<SkPicture> pic; };
  std::unordered_map<std::string, WavePic> fWavePics;  // by clip id: one picture each, for the zoom and the stretch on screen
  LinePos fPlay;
  mutable std::vector<PhRow> fPhRows;
  mutable double fPhLo = 1, fPhHi = 0;
  mutable uint32_t fPhEpoch = ~0u;
  bool fDrag = false;
  int fMasterEdge = 0;
  SkPoint fLast{0, 0};
  // the gesture in progress
  struct Orig { std::string id; double start, len, fi, fo; int track; };
  enum class G { None, Playhead, Pan, Move, ResizeR, ResizeL, Repeat, RepeatL, ChainR, ChainL, FadeIn, FadeOut, Marquee, Range, RightPress, Warp, Hook, Take, Hand, Cut, FadeCurve, Gain, Slide, Line, WarpPiece, StretchR, StretchL, Slip,
                 Turn, Held, Blend, Hear, Scrub, ZoomBox, Chop, PaintCopies, DrawClip, Lasso } fG = G::None;
  // ---- quick.cpp
  bool quickDown(const PointerEvent& e, SkPoint p);
  bool quickDrag(const PointerEvent& e, SkPoint p, bool free);
  void listenDown(SkPoint p);
  void pencilDown(const ArrHit& h, SkPoint p, bool free);
  void paintQuick(SkCanvas* c, const Ctx& x);
  song::Song::Copies fCopies;
  int fQuickN = 0;
  song::Song::Repeats fRep;  // the clip or chain whose end is pulled (G::Repeat, G::RepeatL, G::ChainR, G::ChainL)
  song::Song::Repeats fRep0; // the chain as it was when its resize began
  song::Song::Stretch fStretch;              // Shift on a clip's edge: the clips as they were when the drag began
  song::Song::Slip fSlip;                    // Shift+Alt-drag: what is in the clips moves, from how it was at the press
  bool fSlipRange = false, fSlipOpen = false;  // only the part in the time range (cut out when the drag begins) · fSlip is filled
  bool slipOpen();
  void slipDrop();
  // ---- clip_marks.cpp: Shift+Alt+Cmd-drag rotates what is in the clips; G::Held = a drag on a locked clip
  static bool turnKey(uint32_t mods) { return slipKey(mods) && (mods & kPrimary); }
  song::Song::Turn fTurn;
  double fTurnBy = 0;
  void turnTo(double d);
  void turnDrop();
  bool turning(const song::Clip& k, double* d = nullptr, double* a = nullptr, double* len = nullptr) const;
  std::vector<std::string> inRange(const song::RangeSel& r) const;
  void landed();
  void copiesOfHeld(std::vector<song::Song::ClipMove>& m);
  void drawMarks(SkCanvas* c, const song::Clip& k, const SkRect& r) const;
  // ---- clip_blend.cpp: one drag for all selected clips, and the crossfade at the border of two
  song::Song::Group fGroup;
  bool fGroupOn = false;                     // the edge, fade, bend or gain in the hand counts for all of fGroup
  double fGain0 = 0;
  bool groupOpen(const std::string& id);
  song::Song::Blend fBlend;
  ArrHit::Zone fBlendZone = ArrHit::None;
  bool fBlendTold = false;
  struct BlendPlace { float l = 0, r = 0, top = 0, bottom = 0; SkPoint dot{0, 0}; };  // l = r: a border without a crossfade
  BlendPlace blendPlace(int track, int a, int b) const;
  void eachBlend(int track, float x, const std::string& only, const std::function<void(int, int)>& f) const;
  bool blendAt(int track, SkPoint p, ArrHit* h) const;
  bool blendDown(const ArrHit& h);
  void blendDrag(SkPoint p, bool free);
  bool blendReset(const ArrHit& h);
  void drawBlends(SkCanvas* c, const Ctx& x, int track) const;
  double fEdge0 = 0;                         // where the pulled edge was
  bool fStretchSel = false;                  // the pressed clip was selected: all selected ones are stretched
  int fSegIdx = -1;
  int fTakeK = -1;                          // the take swiped across, from fB0 to fTakeB
  double fTakeB = 0;
  SkPoint fP0{0, 0};
  double fB0 = 0;
  bool fWarpBox = false;                   // a right-drag over a clip in the warp view: picks its markers (fPick0 = the ones it adds to)
  std::vector<double> fPick0;
  double fPickClick = -1;                  // Shift- or Cmd-click on a marker: in or out when it does not move
  bool fRight = false;                      // the drag began with the right button
  int fRow0 = 0, fDotIdx = -1;
  double fDotS = -1;  // the warp marker a right press was on
  double warpMarkerAt(const song::Clip& c, const ArrHit& h, float x) const;
  int fLaneTrack = -1, fLaneIdx = -1;      // the take lane under the press
  bool fMoved = false, fCopy = false, fCopied = false;
  bool carryOut(int phase, SkPoint p);  // see ArrangeScreen::onCarryOut
  bool fOut = false;                    // the clips in the hand are over a place that takes them
  bool fLink = false;                       // task NGP7: Shift+Cmd/Ctrl-drag = linked copies
  bool fPickBehind = false;                 // with Alt, or on a sound: shown behind the notes instead
  std::string fTabPick;                     // Shift on a clip beside the note window: its tab, on release
  std::set<std::string> fPickedAll;         // the clips that were selected when one of them was pressed: a double-click opens them all
  std::string fPick;                        // Shift on another clip while a note editor is open in a clip: a click edits it too
  std::set<std::string> fPickSel;           // the selection from before that press
  std::string fShiftOff;                    // Shift on a selected clip: deselected on release when it did not move
  std::vector<std::string> fCopyIds, fCopySrc;
  size_t fSteps0 = 0;
  std::vector<Orig> fOrig;
  struct Wheel { double x = 0, y = 0, zoom = 0, tall = 0; bool on() const { return x != 0 || y != 0 || zoom != 0 || tall != 0; } } fWheel;
  double fWheelT = 0;
  float fWheelX = 0, fWheelY = 0, fWheelZy = 0;
  bool fWheelTall = true;  // the tracks grow with the time in the zoom that glides
  bool wheelStep(double now);
  void wheelStart();
  int fGhost = -1;  // a clip held where it has no track: the row a new track goes to when it is let go
  int ghostRow(SkPoint p) const;
  int handTrack(SkPoint p) const;  // whose row a drag is on (snap.cpp)
  double fHandHit = -1;            // a moved recording's first hit, beats after its start
  void drawGhost(SkCanvas* c, const Ctx& x);
  void dropGhost();
  std::string fClipId;
  // the tools (tools.cpp)
  // Shift on a clip's edge stretches it (Cmd / Ctrl with it: off the grid, as in Live)
  static bool stretchKey(uint32_t mods) { return (mods & kShift) && !(mods & kAlt); }
  // Shift+Alt anywhere on a clip slips what is in it (Cmd / Ctrl with it: off the grid)
  static bool slipKey(uint32_t mods) { return (mods & kShift) && (mods & kAlt); }
  static bool edgeZone(ArrHit::Zone z) { return z == ArrHit::ResizeR || z == ArrHit::ResizeL || z == ArrHit::Repeat || z == ArrHit::RepeatL; }
  bool toolDown(const PointerEvent& e, SkPoint p, const ArrHit& h, bool free);
  void slideTo(SkPoint p);
  void slideEnd();
  void paintSlide(SkCanvas* c, const Ctx& x);
  void dropped();
  std::vector<std::string> fSlide;    // Glue: the clips the pointer has passed
  std::vector<song::WarpPt> fWarp0;
  double fWarpNew = 0;                    // a press away from every marker: the clip's beat where a drag sets a new one
  SkRect fBox = SkRect::MakeEmpty();
  std::vector<SkPoint> fLasso;            // the loose shape the Lasso draws
  bool fHold = false, fAllRows = false;   // Space is down; the marquee began in the strip along the top
  SkPoint fHoldP{0, 0};                   // where the pointer was last, while a box is drawn
  bool holdMove(SkPoint p);               // Space held: what is drawn goes along instead of growing
  void lassoEnd();
  std::vector<SkRect> noteRects(int track, int clip) const;  // where a clip's notes lie on the screen
  friend class RangeBox;
  friend class SongOverview;  // it draws the rows with drawClip
  double edgeBeat(double beat, bool free, const std::string& top, const std::string& bottom) const;  // the Snap grid, or a hit nearer than it
  void paintStrip(SkCanvas* c, const Ctx& x);
  // a quiet audio clip's wave is drawn taller while the pointer is on it (task LGF F of the old app): 120 ms, then nothing moves
  struct WaveZoom { std::string id; float z = 1, from = 1, to = 1; double t0 = 0; };
  std::vector<WaveZoom> fWaves;
  bool fHeld = false;  // a button is down: every wave at its real size
  float quietZoom(const song::Clip& k) const;
  float waveZoom(const std::string& id) const { for (auto& w : fWaves) if (w.id == id) return w.z; return 1; }
  // ---- clip_name.cpp: the floating name of a low clip steps back a little while the pointer is near it
  struct NameFade { std::string id; Glide k; };
  std::vector<NameFade> fNames;
  float nameLeft(int track, int clip, const SkRect& whole) const;  // where the name begins: right of a clip that lies over this one's start
  std::string nameNear(SkPoint p) const;       // the low clip whose name the pointer is at
  void nameAim(const std::string& clip);       // "" = none
  bool nameStep(double now);                   // true = still moving
  float nameBack(const std::string& id) const; // 0 = the name stands there in full, 1 = stepped back
  void waveTargets();              // after the pointer moved to another clip, or a drag began
  bool waveStep(double now);       // true = still moving
  ArrHit fHover;
  // ---- hands.cpp
  void handDown(SkPoint p);
  void handTrail(SkPoint p);
  void handDrag(SkPoint p);
  void handUp();
  void emptyDouble(SkPoint p);
  static double gainAt(const SkRect& clip, float y);
  bool handleAt(const song::Clip& c, const SkRect& r, SkPoint p, ArrHit::Zone* z) const;
  void drawHandles(SkCanvas* c, const Ctx& x, const song::Clip& k, const SkRect& r, bool hover) const;
  bool resetHandle(const ArrHit& h);
  void cutLine(SkPoint p, bool free);
  SkRect cutRect() const;
  void cutNow();
  ArrangeScreen::ViewState fView0;
  std::vector<std::pair<double, SkPoint>> fTrail;
  SkPoint fVel{0, 0};   // points per ms
  double fGlideT = 0, fCutBeat = 0, fCurve0 = 0;
  float fCutY1 = 0;
  bool fCurveIn = false;
};

inline SongEdge* ArrangeScreen::edge() const { return &fTimeline->edge; }

// a track's picture (folder, drum, wave, keys ...) as in the track list; also on the Mixer's channels. line = stroke width
void drawTrackIcon(SkCanvas* c, const song::Track& t, SkRect box, SkColor col, float line = 1.4f);

class ArrHeaders : public View {
 public:
  explicit ArrHeaders(ArrangeScreen* s) : fS(s) { clips = true; scrolls = 2; outset = 0; lightRoom = true; }
  // A track's card: its corner, and half the room between two of them. In the flat look the rows stand edge to edge with a thin
  // dark line between them, one panel. The Master row stands alone and keeps a panel's corner.
  static float cardR() { return flatLook() ? 0 : 6; }
  static float cardGap() { return flatLook() ? 0 : 1; }
  static float masterR() { return cardCorner(6); }
  static SkColor rowGround(const Theme& th, SkColor trackCol, bool group);  // a header's ground; trackCol as the theme shows it
  SkRect card(int track) const;  // a track with its lanes, as it is drawn now
  bool hitSelf(SkPoint p) const override;  // beside the cards: the arrangement
  void covers(std::vector<SkRRect>& out) const override;
  bool hides(const SkRect& win) const;     // nothing of the arrangement shows there
  std::string helpAt(SkPoint p, SkRect* area) const override;  // tutorial.cpp
  void paint(SkCanvas* c, const Ctx& x) override;
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;  // ease/cursors.cpp
  std::string hintAt(SkPoint p) const override;              // ease/hints.cpp
  int buttonAt(int track, SkPoint p) const;  // the small button here (as in buttonRect), -1 = none; each reaches out a few points
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  void knobSpots(std::vector<KnobSpot>& out) const override;
  void metersChanged();
  // the highest level of every track since Play, and the red mark of those that went over 0 dB
  void peaksIn();          // from the screen's levels
  void peaksAnew();        // Play was pressed
  void clearOver(int track);  // -1 = all
  int levelAt(SkPoint p) const;  // the track whose level is at that place, -1 = none
  std::string peakText(int track) const;  // "-3.2 dB", "" = nothing sounded yet
  SkRect peakBox(int track) const;        // where it stands while the pointer is over the level
  void hoverWithin(bool in) override;
  bool metersBehind = false;  // some row's level was not shown (the Mixer or the song overview covers it): it catches up
  void hoverChanged() override { fEdgeHover = 0; addHover(0, false); invalidate(); }
  bool addOpen() const { return fAddOpen == 1; }  // "+ Add track" shows its two halves
  SkRect meterRect(int track) const;
  SkRect buttonRect(int track, int which) const;  // 0 mute, 1 solo, 2 record, 3 e (devices), 4 R (read), 5 automation, 6 lanes
  SkRect volRect(int track) const;                 // the volume box (drag sideways)
  SkRect nameRect(int track) const;
  int noteAt(SkPoint p) const;
  bool fNotePress = false;
  float controlsFoot(int track) const;             // the lower end of the track's own controls (a tall row has room under them)
  float boxLeft(int track) const { return contentX(track) - 2; }
  SkRect iconRect(int track) const;                // the instrument picture box
  bool signInPicture(int t) const;  // a track that records or is being made shows its sign in the picture box; without one, before the name
  void signChanged(const std::string& id);   // draws the sign's place again
  SkRect gridRect(int track, int part) const;      // a part's square in the grid layout; empty = not shown
  SkRect addZone() const;                          // where the pointer opens "+ Add track": the row and a little of what is above and below it
  SkRect masterRect(int which) const;              // task WLP2: the Master row: 0 row, 1 gain box, 2 FX, 3 Mixer, 4 Map, (10 the faint box of + Add track)
                                                   // 5 the add-track row, 6 + Audio, 7 + Instrument, 8 Write, 9 Lanes
  void placeMeters();  // one MeterView per track (the window's one meter pass draws them), kept beside its row
  const std::vector<MeterView*>& meterViews() const { return fMeters; }
  SkRect foldRect(int track) const;
  // the versions' numbers (arrange/track_versions.cpp): in the row of the small buttons, where they do not fit one sign "2/5"
  struct Versions { std::vector<SkRect> chip; bool one = false; };
  Versions versionRects(int track) const;
  int versionAt(int track, SkPoint p) const;   // -1 = none; the one sign counts as 0
  void paintVersions(SkCanvas* c, const Ctx& x, int track, Lit& lit);
  float versionRoom(int track) const;          // what the sign takes off the name's right end in a thin row or a layout of one's own
  SkRect panRect(int track) const;  // the pan arc (a knob: drag it)
  SplitPan fSplit;                  // a split pan in the hand
  std::string laneName(int track, int lane) const;  // as its header shows it
  SkRect trimRect(int track, int lane) const;     // a lane's trim fader (empty: it has none), its number
  SkRect trimNumber(int track, int lane) const;
  void typeTrim(int track, int lane);
  void typeVolume(int track);
  SkRect laneButton(int track, int lane, int which) const;  // 0 on/off, 1 ✕; -1 = the + of a track's first lane
  void boxMoved(int track, bool pan) { invalidate((pan ? panRect(track) : volRect(track)).makeOutset(2, 2)); }
  void laneChanged(int track, int lane) { invalidate(SkRect::MakeXYWH(0, laneTopV(track, lane), bounds().width(), 42)); }
  void liveChanged(int track, int lane) { invalidate(SkRect::MakeLTRB(0, laneTopV(track, lane) + std::min(2.f, laneLine2(track, lane)), bounds().width(), laneTopV(track, lane) + 36)); }
  // ---- track_drag.cpp: a dragged track moves with the hand, the others make room
  bool tick(double now) override;
  bool cancelDrag();                 // Esc: everything back where it was
  bool dragging() const { return fDragTrack >= 0 && fMoved; }
  void fold(int track, bool on);     // the rows below slide over the tracks of the group, or off them
  void rowsLaid(const std::vector<float>& was);  // new rows; `was` = where each was drawn, the Master last. Lanes that opened or closed slide
  void viewMoved();                  // the view had to move with them (the list got shorter): the rows start from where they were
  float laneArrow(int track) const;  // the lanes button's arrow: 0 points right (closed), 1 down (open)

  void paintGridRow(SkCanvas* c, const Ctx& x, int track, const HdrLayout& L, class Lit& lit);
  // the starting look on a thin track: the controls used most stay, smaller: Mute, Solo, record, volume; with room for two
  // lines also pan, lanes, devices and the input monitor. An empty rectangle = not shown
  static constexpr float kTwoLines = 32;
  struct Thin { SkRect icon, name, vol, pan, btn[8]; };  // btn as in buttonRect
  bool isThin(int track) const { return !fS->hdrGrid(track) && fS->rowHeight(track) < (fS->hdrShow[ArrangeScreen::HdrButtons] ? 62 : 46); }
  Thin thin(int track) const;
  void paintThin(SkCanvas* c, const Ctx& x, int track, class Lit& lit);
  // ---- the flat look: tracks in full colour (arrange/track_look.h)
  void paintRow(SkCanvas* c, const Ctx& page, int track, class Lit& lit);  // the header without its lanes
  SkRect faceRect(int track) const;        // the coloured part of the row: right of the indent, clear of its neighbours
  SkRect stripRect(int track) const;       // the number strip: a click opens the track's colours
  float bandTop(int track) const;          // where the darker row of small signs begins (past the row: it has none)
  float signsTop(int track) const;         // the top of the small signs, from the row's top
  SkRect levelBox(int track) const;        // the well of the level and of the number over it
  SkRect numberRect(int track) const;      // the highest level since Play, in whole dB; empty on a thin row
  std::string peakShort(int track) const;  // "-3", "" = nothing sounded yet
  SkRect outRect(int track) const;         // where the track goes, at the end of the small signs; empty = no room
  struct Run { int first, last; SkRect r; };
  bool swelling() const { return fSwell.pend || fSwell.w.dur > 0; }
  void swell();                            // the selection changed: it lights up once
  std::vector<Run> selectedRuns() const;   // the selected tracks: neighbours are one run, with one frame
  std::string dragNumber(int track, bool volumeShown) const;  // what the hand moves now, for a row that shows no number for it

 private:
  void paintSelection(SkCanvas* c, const SkRect& clip);
  void paintPeakNumber(SkCanvas* c, const Ctx& x, int track);
  void numberChanged(int track);
  void paintOut(SkCanvas* c, const Ctx& x, int track, const SkRect& r);
  bool fStripPress = false;
  int fRowOver = -1;            // the pointer is over this header: a faint line around it
  void hoverRow(int track);
  ui::Glide fSwell;             // 1 .. 0 after the selection changed
  bool swellStep(double now);
  void showOver();
  void hoverLevel(int track);
  void paintPeak(SkCanvas* c, const Ctx& x);
  std::unordered_map<std::string, float> fTop;  // by track id
  std::set<std::string> fOver;
  int fPeakAt = -1;         // the pointer is over this track's level
  std::string fPeakShown;
  void eachCard(const std::function<void(const SkRect& r, float radius)>& f) const;  // on the screen: the tracks, the Master, the buttons between
  float laneTopV(int track, int lane) const;
  float laneLine2(int track, int lane) const;  // where a lane's buttons sit, from its top
  ArrangeScreen* fS;
  std::vector<MeterView*> fMeters;
  ui::View* fMeterBox = nullptr;  // holds them
  std::vector<SkRect> fMeterAt;  // where each was last placed (placeMeters touches only those that moved)
  struct Plan { int at = 0; std::string group; };
  struct Glide { float from; double t0; };  // t0 < 0: it starts with the next frame
  struct Turn { float from, to; double t0; };
  struct RowWas { std::string id; float h; std::vector<song::Lane> lanes; };
  void endSlide();
  Plan plan(float top, float dx) const;
  void dragStart(SkPoint p);
  void dragTo(SkPoint p);
  void dragEnd(bool keep);
  bool place(double now);            // the rows' offsets for this moment; true while something still moves
  std::unordered_map<std::string, Glide> fGlide;  // by track id; "" = the Master row
  std::unordered_map<std::string, Turn> fTurn;    // arrows on their way
  std::vector<RowWas> fWas;                       // the rows as last laid out
  double fGlideS = 0.2;                           // seconds
  float fSlideTop = -1e9f, fSlideY0 = 0;  // nothing above this place moves; the view when it began
  bool fSlideNew = false;
  std::vector<std::pair<std::string, std::string>> fOrder0;  // id and group of every track before the drag
  std::string fDragId, fSelId0;
  SkPoint fDragP{0, 0};
  float fGrab = 0, fPin = 0;
  int fDepth0 = 0;
  bool fStep = false;
  double fScrollT = 0;
  int fDragTrack = -1, fPanTrack = -1, fVolTrack = -1;
  bool fVolMoved = false, fVolTwice = false;
  int fTrimT = -1, fTrimL = -1;  // the trim fader in the hand
  double fTrimV0 = 0;
  bool fTrimMoved = false;
  bool trimPointer(const PointerEvent& e, SkPoint p);
  void paintTrim(SkCanvas* c, const Ctx& x, int track, int lane);
  int fSwipeTrack = -1, fSwipeBtn = 0;  // Mute, Solo or record held on this track (many_tracks.cpp)
  SkPoint fSwipeP{0, 0};
  void swipeAt(SkPoint p);
  float edgeSpeed(float y) const;  // how fast the list runs along while something is dragged to its top or bottom edge
  // the edges of a row change the height (hands.cpp): 1 bottom, -1 top, 0 none
  int edgeAt(SkPoint p, int* track = nullptr, int* lane = nullptr) const;
  bool sizeDown(SkPoint p);
  void sizeDrag(SkPoint p);
  int fSizeSide = 0, fSizeTrack = -1, fSizeLane = -1, fEdgeHover = 0;
  int fAddHover = 0;  // the button of the add-track row under the pointer, as in masterRect; 0 = none
  float fAddOpen = 0;                     // 0 = one button, 1 = Audio and Instrument
  ui::Glide fAddGlide;                        // moves it
  void addHover(int button, bool open);
  bool addStep(double t);
  float fSizeH0 = 0, fSizeMid = 0, fEdgeY = 0;
  int fMasterEdge = 0;
  bool fMasterDrag = false;
  double fMasterDb0 = 0;
  double fPanV0 = 0.5, fVolV0 = 0.8;
  friend class PianoRoll;
  float contentX(int track) const;  // where a row's picture box starts (after the group indent and colour column)
  SkPoint fP0{0, 0};
  bool fMoved = false;
};

// task WLP2: the corner over the headers (the web's .cap): auto track zoom and collapse-all buttons
class ArrCorner : public View {
 public:
  explicit ArrCorner(ArrangeScreen* s) : fS(s) { width(114); height(24); }
  bool hitSelf(SkPoint p) const override;  // beside the buttons: what is behind them
  void covers(std::vector<SkRRect>& out) const override;
  void paint(SkCanvas* c, const Ctx& x) override;
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;  // ease/cursors.cpp
  std::string hintAt(SkPoint p) const override;              // ease/hints.cpp
  bool pointer(const PointerEvent& e, SkPoint p) override;
  SkRect button(int which) const { return SkRect::MakeXYWH(which * 28.f, 2, 26, 20); }  // 0 auto zoom, 1 collapse, 2 sections, 3 list of places

 private:
  ArrangeScreen* fS;
};

class ArrRuler : public View {
 public:
  // task WLP: the page's ruler: bar numbers (top row), the time and the loop strip (middle row); the sections' strip or row comes right under it
  static constexpr float kH = 35, kRowA = 16, kRowB = 30;
  static constexpr SkColor kBarTop = 0xff2b2d32, kBarLow = 0xff24262a;  // its two halves, lighter than the tracks; the corner beside it is one piece with it
  static SkColor lowGround(const Theme& th) { return th.flat ? th.lkRuler : th.lk ? shade(th.lkRuler, -0.06f) : shaded(pageC(kBarLow)); }  // the lower half, and the sections' strip under it
  explicit ArrRuler(ArrangeScreen* s) : fS(s) { height(kH); clips = true; scrolls = 1; outset = 0; }
  const LoopGlow& loopGlow() const { return fGlow; }
  const std::string& keptHot() const { return fKept.hot; }  // the kept loop whose name shows
  bool drawingLoop() const { return fHand.d == LoopHand::D::NewLoop; }
  std::string helpAt(SkPoint p, SkRect* area) const override;  // tutorial.cpp
  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOverlay(SkCanvas* c, const Ctx& x) override;  // the playhead's marker and what it shows (arrange/playhead_live.cpp)
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;  // ease/cursors.cpp
  std::string hintAt(SkPoint p) const override;              // ease/hints.cpp
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool pinches() const override { return true; }
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  void playheadTo(double beat);
  void hoverChanged() override { View::hoverChanged(); if (!hovered()) phLeave(); }  // the pointer went on to another view
  bool tick(double now) override;   // the playhead's small motions: only while one runs
  void wake(double now) override;   // the pointer rested on the marker: the quick actions come out
  static constexpr ph::Rows kRows{kRowA, kRowB, kH};
  SkRect actionsRect() const;       // the quick actions' pill, local
  bool offscreen(bool* left = nullptr, std::string* text = nullptr) const;  // the playhead is out of sight: which side, how far
  SkRect offRect() const { return fOffR; }

 private:
  bool phPointer(const PointerEvent& e, SkPoint p);  // the marker's hover, the quick actions, the off-screen pointer; true = taken
  void phLeave();
  ArrangeScreen* fS;
  LinePos fPlay;
  std::string fFlagShown;        // the flag's text of the last frame: a new one presents a frame
  mutable SkRect fOffR = SkRect::MakeEmpty();  // where the off-screen pointer was drawn
  bool fOffHot = false;
  double fTickT = -1, fRestT = -1;
  bool fPhDrag = false;
  // what a press on the ruler became: undecided (a click locates), a new loop (sideways), a zoom (up or down), an
  // edge of the loop, the loop band (click = on/off, drag moves the loop)
  bool fScrubs = false;  // the Listen tool pulls the sound along (quick.cpp)
  LoopHand fHand;        // the loop's part of it, shared with the note editor (loop_hand.h)
  KeptHand fKept;        // the loops kept by name (kept_loops.h)
  bool fZoom = false;
  LoopGlow fGlow;        // the loop's ends and band under the pointer or in the hand
  void glowAt(int at);
  double fPpb0 = 0;
  float fY0 = 0;
};
void drawPlayheadLine(SkCanvas* c, const View* v, const ArrangeScreen* A, const Theme& th, float px, float top, float bottom);

class ArrOverview : public View {
 public:
  ArrMapPanel* map = nullptr;  // the Map it stands in
  explicit ArrOverview(ArrangeScreen* s) : fS(s) { screen = true; cursor = Cursor::Grab; grow(); clips = true; outset = 0; }
  std::string helpAt(SkPoint p, SkRect* area) const override;  // tutorial.cpp
  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOverlay(SkCanvas* c, const Ctx& x) override;  // the playhead (task SPB)
  bool pointer(const PointerEvent& e, SkPoint p) override;  // the view box and the mouse: map_box.cpp
  bool pinches() const override { return true; }
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  bool tick(double now) override;
  void hoverChanged() override;
  void drop() { fPic.reset(); fSoundPic.reset(); fNextBar = -1; }
  void themeChanged() override { drop(); }
  void playheadTo(double beat);
  // what the picture shows (map_song.cpp). Clips and sound stand one over the other; one of the two always stays
  bool clipsOn = true, soundOn = true, autoOn = true;
  bool partsOn = true, loopOn = true, loudOn = true, nextOn = true, selOn = true, minutesOn = true, recentOn = true, mono = false;
  void heard(int a, int b);         // playing measured these cells of the loudness map
  void editedAt(double beat);       // a change in the song: "where last worked" remembers the last three places
  void songOpened() { fRecent.clear(); fNext.clear(); drop(); }
  const std::vector<double>& recent() const { return fRecent; }
  const std::string& next() const { return fNext; }  // "Final in 8 bars"
  std::string hintAt(SkPoint p) const override;
  float rowRight = 0;               // where the row of switches ends: the words beside it begin after it
  // from top to bottom: the row of switches, the parts' names, the clips, the sound, the automation
  struct Geo { float row = 0, names = 0, clipsA = 0, clipsB = 0, soundA = 0, soundB = 0, end = 0; };
  Geo geo() const;
  SkRect viewBox() const;  // what the arrangement shows
  bool holding() const { return fGrab != Grab::None; }
  static constexpr float kFootPad = 4;   // the song begins and ends this far from the picture's sides
  // Where two grab zones meet (docs/native-ui/arrangement.md): which one takes the pointer, the box's right side or the line
  // between the pictures (MapSplit, which lies over this picture's right end and asks here), the box's side or the playhead
  static constexpr float kLineZone = 6;  // the outer points that belong to the line between the pictures
  static constexpr float kAltReach = 4;  // Alt gets that line this much further in
  enum class Held : uint8_t { None, Side, Split, Play };
  bool splitTakes(SkPoint p, uint32_t mods, bool* shared = nullptr) const;  // shared: both are within reach, Alt takes the other
  void holdAt(SkPoint p);                // the pointer is there: what has it keeps it for kHoldOn points past the border
  void holdNone() { fHeld = Held::None; }
  void keysChanged(SkPoint p, uint32_t mods) override;
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;
  char lit() const;                      // what is lit: l r t b = a side, p = the playhead, m = the box, o = beside it, 0 = nothing

 private:
  enum class Grab { None, Out, Move, Left, Right, Top, Bottom, Play };
  int partAt(SkPoint p) const;           // the part whose name is there, -1 = none
  int recentAt(SkPoint p) const;
  std::string nextText(double beat) const;
  void drawSong(SkCanvas* c, const Ctx& x, const Geo& g) const;
  void drawSound(SkCanvas* c, const Geo& g) const;
  float rowStep() const;                 // the height of one track's row
  float mapY(float yContent) const;
  float contentY(float mapY) const;
  Grab grabAt(SkPoint p) const;          // the box alone
  Grab pick(SkPoint p, uint32_t mods, bool* shared = nullptr) const;  // what a press there takes: the box or the playhead
  Held beside(SkPoint p) const;          // the box's right side or the line between the pictures; None = they do not meet there
  void hoverAt(SkPoint p, uint32_t mods);
  SkRect boxLines() const;               // viewBox() on whole device pixels, as it is drawn
  void drawMinutes(SkCanvas* c, const Ctx& x, const Geo& g, bool numbers) const;  // the faint lines, or their numbers
  Held fHeld = Held::None;
  void drawBox(SkCanvas* c, const Ctx& x) const;
  Grab fGrab = Grab::None, fHoverG = Grab::None;
  ArrangeScreen::ViewState fStart, fBefore;
  ArrangeScreen::RowPos fTopRow, fBotRow, fZoomRow;
  SkPoint fP0{0, 0};
  float fMapY0 = 0, fBotY = 0;
  double fZoomLeft = 0, fZoomBeat = 0, fZoomT = 0;
  bool fZoomTall = true;
 public:
  bool gliding() const { return fZoomLeft != 0; }
 private:
  double beatAt(float x) const;
  float xOf(double b) const;
  ArrangeScreen* fS;
  sk_sp<SkPicture> fPic, fSoundPic;
  float fPicW = 0, fPicH = 0;
  int fPicSel = -1;
  double fHeardAt = -1;
  std::vector<double> fRecent;           // beats, the newest last
  std::string fNext;
  int fNextBar = -1;
  LinePos fPlay;
  bool fPhDrag = false, fPart = false;
};


}  // namespace fn::ui
