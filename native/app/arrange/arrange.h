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
#include <atomic>
#include <memory>
#include <thread>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/ui/materials.h"
#include "arrange/frame_bars.h"
#include "arrange/loop_dock.h"
#include "clips/clips.h"
#include "core/ui/widgets.h"
#include "include/core/SkPicture.h"
#include "song/engine.h"
#include "song/knobs.h"
#include "song/song.h"

namespace fn::ui {

class ArrangeScreen;

// where the view is: shared by the ruler, timeline, headers and overview
struct ArrView {
  double x0 = 0;      // beat at the timeline's left edge
  double ppb = 12;    // points per beat
  float y0 = 0;       // vertical scroll (points)
  float rowH = 74, groupH = 74, laneH = 40;  // task WLP2: the web app's track rows (74 pt, groups the same)
  float masterH = 94;  // task WLP2: the add-track row (30) and the Master row (64) under the tracks
};

// what the pointer is over in the timeline (stage 7)
struct ArrHit {
  enum Zone { None, Body, Repeat, ResizeR, ResizeL, FadeIn, FadeOut, WarpMarker, Lane } zone = None;
  int track = -1, clip = -1, lane = -1, marker = -1;
  std::string clipId;
};

class ArrangeScreen;
class WarpBar;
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
  ArrangeScreen* fS;
  Label* fName = nullptr;
  std::string fId, fModeNow;
  bool fSync = false;
};

class ArrTimeline;
class ArrHeaders;
class ArrRuler;
class ArrOverview;
class ArrClock;
class MixerPanel;
class AutoEditor;
class PianoRoll;

class ArrangeScreen : public View, public ClipsHost {
 public:
  explicit ArrangeScreen(std::unique_ptr<song::Engine> engine);
  ~ArrangeScreen() override;

  // opens a song file; false + err when it cannot be read (the screen keeps what it had)
  bool open(const std::string& path, std::string& err);
  bool openSong(std::unique_ptr<song::Song> s);  // a song already read (tests)
  song::Song* song() const { return fSong.get(); }
  song::Engine& engine() { return *fEngine; }

  // transport
  void togglePlay();
  void play(double beat);
  void stop();
  void toggleLoop();
  void locate(double beat);   // the play position (plays from there when playing)
  bool playing() const { return fEngine->playing(); }
  double beatNow() const { return fBeat; }
  double cursor() const { return fCursor; }
  void setBpm(double b);
  void toggleTrack(int track, const char* key);  // "mute" | "solo"
  // stage 8: the Mixer floats over the arrangement (X or the top bar's Mixer button)
  MixerPanel* mixer() const { return fMixer; }
  std::function<double()> countIn;  // task NGP6: before a play from stopped: the head start in ms (it arms the clicks), 0 = none
  View* userBar = nullptr;  // task NGP5: My toolbar (workshop/workshop.cpp fills it; hidden when empty)
  void toggleMixer();
  // ---- task WLP (stream 1): the web app's frame. The transport bar and the Map go under the devices dock: AppCore
  // takes them with takeBottom() and puts them last in the window's root (they stay with the screen when nobody does).
  std::unique_ptr<View> takeBottom() { return std::move(fBottomOwn); }
  View* bottom() const { return fBottom; }
  ArrMapPanel* mapPanel() const { return fMap; }
  void toggleMap();
  CpuMeter* cpuMeter() const { return fCpu; }
  void frameStateChanged();  // on/off looks of the bars follow (commands' checked states, loop, tool, follow)
  std::function<void(const std::string&)> runCmd;        // set by AppCore: runs a command of the app's registry
  std::function<bool(const std::string&)> cmdOn;         // a command's checked state
  std::function<void()> onSamples;                       // the Samples drawer of the devices dock
  void soundChanged(bool reload);
  bool undoRedo(bool redo);        // one step of the song's undo history; the screen and the engine follow  // the Mixer changed the song: headers redraw, a new scene when reload

  // ---- editing (stage 7)
  enum class Tool { Pointer, Scissors, Warp, Pitch };  // Warp (task NGP7, W): drag an audio clip's hits; Pitch (task NGP8): retune notes
  Tool tool = Tool::Pointer;
  void setTool(Tool t);
  std::string warpClip;               // task WLP: the audio clip the warp tool last worked on (its warp view and round bar)
  std::set<std::string> sel;          // selected clip ids
  int selTrack = 0;                   // the track paste and new things go to
  void select(const std::vector<std::string>& ids, bool add);
  std::vector<std::string> selected() const { return {sel.begin(), sel.end()}; }
  void edited(bool reload = true);    // the song changed: rows, drawing, engine
  void liveEdited();                  // a drag step changed the song: the timeline only
  void autoChanged();                 // only automation changed: drawing + the engine's lanes
  bool undo();
  bool redo();
  bool save(std::string* err = nullptr);
  void deleteSelection();
  void duplicateSelection();
  void splitAtPlayhead();
  void glueSelection();
  void copySelection(bool cut);
  void paste();
  void selectAll();
  void archiveMenu(SkPoint at);
  void trackMenu(int track, SkPoint at);
  void clipMenu(const std::string& id, SkPoint at);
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
  void shapeMenu(int track, int lane, const std::string& clipId, int seg, SkPoint at);  // a line's shape (right-click)
  void openAutoEditor(int track, int lane, const std::string& clipId);                 // the Automation editor window
  void laneRemoveAsk(int track, int lane, SkPoint at);
  AutoEditor* autoEd = nullptr;
  // ---- automation recording (stage 7b, the page's Touch / Latch, task TLA). Off: moving an automated knob turns its
  // lane off (the page's override). Touch: while playing, a held knob writes its lane; on release the line glides back
  // to the old one. Latch: writing goes on after release, with the last value, until the transport stops.
  enum class AutoRec { Off, Touch, Latch };
  AutoRec autoRec = AutoRec::Off;
  double autoGlideMs = 250;
  void setAutoRec(AutoRec m);
  // a track's own knob: key "vol" (v = its volume number, a gain) | "pan" (v = 0..1), phase 0 press, 1 move, 2 release
  void touchParam(int track, const std::string& key, double v, int phase);
  // any knob (song/knobs.h ids), n = 0..1 of its travel. phase 3 = one step without a press (wheel, keys, a preset picture).
  // Free: nothing special, the caller sets the song and the engine. Moved: a modulated knob, the engine has its new middle
  // already. Written: Touch / Latch write the lane, the song's own value stays.
  enum class Touched { Free, Moved, Written };
  Touched touchKnob(const std::string& pid, double n, int phase);
  void noteKnob(const std::string& pid) { fLastKnob = pid; }  // the last knob touched (command auto.lastKnob)
  const std::string& lastKnob() const { return fLastKnob; }
  bool knobOwned(const std::string& pid) const;               // a lane, a modulator or the recording has a say
  bool showKnobLane(const std::string& pid);                  // its lane shown, its track selected, scrolled into view
  bool showLastKnob();
  void knobLaneOff(const std::string& pid, bool off);
  struct KnobLook { bool lane = false, on = false; double v = 0; song::ModReach mod; };
  KnobLook knobLook(const std::string& pid) const;            // what a dial draws, at the playhead
  std::vector<MenuItem> laneItems(int track);                 // every knob of the track with a tick on the shown lanes
  double laneRest(const song::Lane& L) const;                 // where a lane without dots stands: the knob's own value
  void modsEdited(int track, fm::Value v, bool done);         // the Modulators tab: heard at once, one undo step when done
  bool recording() const { return fRec.active; }  // the open Automation editor (null when closed)
  double snapBeat(double b, bool free) const;   // to the Snap grid (free = Shift: no snap)
  double snapStep() const;
  // rows: a track's main row, then its lanes; hidden tracks (in a folded group) take no room
  float laneTop(int track, int lane) const;
  int trackAtY(float yContent, int* lane = nullptr) const;  // -1 = below the last
  // the parameter lanes' values at the playhead (the live value line), by "track|key"
  std::unordered_map<std::string, double> liveValues;

  // view
  ArrView& view() { return fV; }
  void scrollBy(double beats, float dy);
  void zoomAt(double factor, float xInTimeline);
  // Settings > Arrange > Zoom and scroll. The keys are modifier sets (kCtrl also means Cmd); 0 = no key does it
  struct WheelKeys { uint32_t zoom = kCtrl, height = kAlt, side = kShift; double speed = 1; bool invert = false, pinch = true; };
  WheelKeys wheel;
  double wheelZoom(float dy) const;     // the zoom factor of one wheel step
  void setTrackScale(float k);          // all tracks taller, 1 (the usual height) .. 3
  float trackScale() const { return fTrackScale; }
  void viewChanged();          // x0/ppb/y0 moved: redraw the areas that depend on them
  float rowTop(int track) const { return fRowY[track]; }
  float rowHeight(int track) const;
  float fTrackScale = 1;
  float contentHeight() const { return (fRowY.empty() ? 0 : fRowY.back()) + (fSong ? fV.masterH : 0); }
  float masterTop() const { return fRowY.empty() ? 0 : fRowY.back(); }  // task WLP2: where the Master row starts
  // task WLP2: the Master lane's loudness map, one cell per beat (0..255 = the master's peak, 255 = 0 dBFS and over), filled while the
  // song plays (the web's "play the song to draw its map"); masterLv = the master meter now
  std::vector<uint8_t> masterMap;
  void drawMapNow();          // task WLP: renders the song once (421Thalamus, offline) and fills the whole Master map
  bool mapRendering = false;
  float masterLv = 0;
  float timelineWidth() const;
  bool follow = true;          // the view follows the playhead (page by page)
  std::string snap = "1/16";
  std::function<void()> onOpenFile, onTimeMachine;  // set by AppCore (the app frame's commands)
  std::function<void()> onSongChanged;              // stage 9: the devices dock reads the song again
  std::function<void(int track)> onSelTrack;        // stage 9b: the selected track changed (header / clip click)
  std::function<void(int track)> onEditTrack;       // task WLP2: the header's e button (AppCore shows the devices dock)
  // task RECB: the armed tracks (the headers' record buttons, the Push and MIDI keyboards share this one list): Record goes
  // to all of them, MIDI keyboards play the armed instruments. Not part of the song.
  const std::set<std::string>& armedTracks() const { return fArmed; }
  bool armed(const std::string& id) const { return fArmed.count(id) > 0; }
  void arm(const std::string& id, bool on);
  void disarmAll();
  std::function<void()> onArmed;                            // the list changed (input monitoring follows)
  std::function<void(int track, SkPoint at)> onArmMenu;     // right-click on a record button
  std::function<void(SkCanvas*, const SkRect& area)> recordOver;  // the running take, over the timeline
  // a note was played (MIDI keyboard, Push, keyboard piano), `age` seconds ago: Capture and Record hear it
  void played(const std::string& track, int p, float v, bool on, double age);
  std::function<void(const std::string& track, int p, float v, bool on, double age)> onPlayed;
  // each played note at the song beat it was heard (latency taken off; not finite while stopped), before Record gets it;
  // true = taken (a clip slot records it), then it stays out of the arrangement
  std::function<bool(const std::string& track, int p, float v, bool on, double beat, int pass)> noteTap;
  std::function<void(const std::string& id)> onCommand;  // task WLP2: runs an app command (the + Audio / + Instrument buttons)
  bool collapsed = false;                           // task WLP2: every row thin (the corner's collapse button)
  void setCollapsed(bool on);
  // task WLP: what the track headers show (the corner's Controls menu; prefs arrange.hdr.*)
  enum Hdr { HdrPicture, HdrVolume, HdrPan, HdrButtons, HdrCount };
  bool hdrShow[HdrCount] = {true, true, true, true};
  void setHdr(int part, bool on);
  void selectTrack(int t);                          // sets selTrack and tells onSelTrack when it changed
  // task SPB: tells the engine which tracks must answer at once: the selected one, the armed one, the open piano roll's
  // and the controllers' (moreLive adds those). Runs with the meters and when playback starts.
  void syncLiveTracks();
  std::function<void(std::vector<std::string>& ids)> moreLive;
  // task NGP7: a MIDI clip dragged onto an audio track goes back and is bounced to audio there (the page's akbounce)
  std::function<void(const std::string& clipId, int dstTrack, double beat)> onMidiOnAudio;
  bool autoZoom = false;                            // task NGP7: the selected track opens tall (view.autozoom)
  void setAutoZoom(bool on);
  // task NGP clipfx (native/app/clipfx/install.cpp): after every song change (and drag steps); extra clip right-click entries;
  // drawn on a clip
  std::function<void()> onClipsChanged;
  std::function<void(const std::string& clipId, std::vector<MenuItem>& items)> clipMenuExtra;
  std::function<void(SkCanvas*, const std::string& clipId, const SkRect& body, float x0, float ppb)> clipDecor;
  // task NGP7: drawn over the clips, under the playhead (phrase lines, the energy arc); x = (beat - x0) * ppb
  std::function<void(SkCanvas*, const SkRect& area, double x0, double ppb)> timelineOver;
  // task NGP8: a tool whose gestures live outside the arrangement (the Pitch tool): phase 0 press, 1 drag, 2 up, on an audio
  // clip (its rectangle in the timeline); false on the press = the arrangement handles it as the pointer would
  std::function<bool(int phase, const std::string& clipId, SkPoint p, const SkRect& clip, uint32_t mods, int clicks)> toolGesture;

  // the meters as last read (track index order), for the headers
  const std::vector<song::Meter>& meters() const { return fMeters; }
  // task NGP samples: every meter step (30 a second while the screen ticks): beat, playing, the engine's new meters (or null)
  std::function<void(double, bool, const std::vector<std::pair<std::string, song::Meter>>*)> onMeters;
  // stats for tests and the PR: frames ticked, playhead strips invalidated
  struct Stats { uint64_t ticks = 0, playheadMoves = 0, meterUpdates = 0, follows = 0, loads = 0; std::string lastLoad; bool loadOk = false; } stats;

  bool tick(double now) override;
  bool key(const KeyEvent& e) override;
  bool canFocus() const override { return true; }

  // ---- the piano roll (stage 10), docked under the tracks
  bool openPianoRoll(const std::string& clipId);
  // stage 10b: the arrangement's chord lane row under the ruler (shown when the song has chords or when asked)
  View* chordRow = nullptr;
  bool chordRowOn = false;
  void updateChordRow();
  PianoRoll* pianoRoll() const { return fPiano; }
  ArrTimeline* timeline() const { return fTimeline; }
  ArrHeaders* headers() const { return fHeaders; }
  ArrRuler* ruler() const { return fRuler; }
  ArrOverview* overview() const { return fOverview; }
  Button* playButton() const { return fPlayBtn; }
  Button* loopButton() const { return fLoopBtn; }
  NumberField* tempoField() const { return fTempo; }
  Button* archiveButton() const { return fArchBtn; }
  ClipBar* clipBar() const { return fClipBar; }
  WarpBar* warpBar() const { return fWarpBar; }
  SkPoint recordMenuAt() const { const SkRect r = fRecordB ? fRecordB->winRect() : SkRect::MakeEmpty(); return {r.left(), r.top() - 4}; }
  Button* recButton() const { return fRecBtn; }

  // ---- stage 11: Clips view, loop dock, Live view, Latency
  enum class Mode { Arrangement, Clips, Live };
  void setMode(Mode m);
  Mode mode() const { return fMode; }
  void setDock(bool on);
  bool dockShown() const { return fDockOn; }   // the space left of the song start is in view
  void setGridStyle(bool dock, const std::string& id);  // the grid in the loop dock / after the song end
  std::function<void(const char* key, const std::string& value)> onPref;  // set by AppCore: writes a setting
  void toSlot(const std::string& clipId);   // copy a song clip into the Clips view (first free scene of its track)
  void toLive(const std::string& clipId);   // copy it (or the selected clips) onto the Live page
  void toDock(const std::string& clipId);   // park a copy in the loop dock
  song::Launcher& launcher() { return fLaunch; }
  ClipsView* clipsView() const { return fClipsV; }
  LoopDock* dock() const;
  LiveView* live() const { return fLive; }
  int latency = 0;                          // 0 off, 1 auto, 2 on
  bool latencyActive() const { return latency == 2 || (latency == 1 && (fMode != Mode::Arrangement || fLaunch.anyPlaying())); }
  void setLatency(int m);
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
  void hScrollY(float dy) override { scrollBy(0, -dy); }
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
  void hPref(const char* key, const std::string& value) override { if (onPref) onPref(key, value); }
  void hRestoreLoop() override { if (fSong) fEngine->setLoop(fSong->loopOn && !fLaunch.only(), fSong->loopA, fSong->loopB); }  // clip-only play never jumps
  void playButton();                                   // Play while only the dock's loops play: the song, from where it was
  void hPlayFrom(double beat) override { play(beat); }
  Window* hWindow() override { return window(); }

 private:
  void songChanged(bool reloadEngine);
  void reloadEngine();
  void updateRows();
  void wake();
  std::unique_ptr<song::Engine> fEngine;
  std::unique_ptr<song::Song> fSong;
  ArrView fV;
  std::vector<float> fRowY;
  std::vector<song::Meter> fMeters;
  std::unordered_map<std::string, int> fTrackIndex;
  double fBeat = 0, fCursor = 0, fLastMeterT = -1;
  bool fWasPlaying = false, fReloadAgain = false, fMixerTail = false;
  std::string fWorkDir;
  ArrTimeline* fTimeline = nullptr;
  ArrHeaders* fHeaders = nullptr;
  ArrRuler* fRuler = nullptr;
  ArrOverview* fOverview = nullptr;
  ArrClock* fClock = nullptr;
  ClipBar* fClipBar = nullptr;
  WarpBar* fWarpBar = nullptr;
  PianoRoll* fPiano = nullptr;
  Button *fPlayBtn = nullptr, *fLoopBtn = nullptr, *fSnapBtn = nullptr, *fFollowBtn = nullptr;
  Button *fArchBtn = nullptr, *fToolBtn = nullptr, *fUndoBtn = nullptr, *fRedoBtn = nullptr;
  song::Launcher fLaunch;
  int fSentAtLoad = 0;                                 // launches sent when the last scene load began
  bool fOnlyTold = false;
  void clipOnly();
  Mode fMode = Mode::Arrangement;
  bool fDockOn = false;
  View *fLeftV = nullptr, *fLineV = nullptr, *fRightV = nullptr, *fChordSpacer = nullptr;
  ClipsView* fClipsV = nullptr;
  LiveView* fLive = nullptr;
  SlotRec fSlotRec{this};
  Button *fModeBtn[3] = {nullptr, nullptr, nullptr}, *fDockBtn = nullptr, *fLatBtn = nullptr;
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
  std::set<std::pair<int, int>> fLiveDirty;                  // lanes (track, lane) whose shown number is old
  std::set<std::string> fArmed;
  struct TakeCache { fm::Value tk, clips; std::vector<TakeRow> rows; };
  std::unordered_map<std::string, TakeCache> fTakeRows;          // by track id, while the lanes are shown
  struct Rec {
    bool active = false, held = false;
    int track = -1;
    std::string id;           // pauto id "t:<tid>:<key>"
    double b0 = 0, last = 0, letGo = 0;  // letGo: a knob moved without a press is let go at this time
    std::vector<song::Pt> old, pts;
  } fRec;
  void recStep(double beat, bool force = false);
  void recFinish(double beat);
  void pushAuto(bool fresh = false);       // the engine's lanes and modulators, when they changed (fresh: a scene just loaded)
  void sendKnob(const song::Knob& k, double n);
  std::vector<std::string> fAutoPids;      // the knobs in the engine's list
  std::string fAutoText, fLastKnob, fHeldKnob;
  std::set<std::string> fLinks;            // the sends at 0 the loaded scene has a connection for
  Button* fRecBtn = nullptr;
  // warp renders (stage 7b): one worker per render, joined when the screen goes
  void prepareWarps();
  std::vector<std::thread> fWarpThreads;
  std::set<std::string> fWarpTried;
  std::shared_ptr<std::atomic<int>> fWarpDone = std::make_shared<std::atomic<int>>(0), fWarpPending = std::make_shared<std::atomic<int>>(0);
 public:
  int warpPending() const { return *fWarpPending; }
 private:
  void refreshButtons();
  NumberField* fTempo = nullptr;
  MixerPanel* fMixer = nullptr;
  Button* fMixerBtn = nullptr;
  Label *fName = nullptr, *fStatus = nullptr;
  // task WLP: the frame bars (frame_bars.cpp)
  void buildTopBar();
  void buildBottom();
  View *fTopBar = nullptr, *fBottom = nullptr, *fTransport = nullptr;
  std::unique_ptr<View> fBottomOwn;
  ArrMapPanel* fMap = nullptr;
  CpuMeter* fCpu = nullptr;
  Button *fToolR = nullptr, *fAutoBtn = nullptr, *fHomeBtn = nullptr, *fStopBtn = nullptr, *fRecordB = nullptr;
  LocatorLcd *fLocL = nullptr, *fLocR = nullptr;
  friend class LocatorLcd;
  friend class ArrMapPanel;
  friend class ArrTimeline;
  friend class ArrHeaders;
  friend class ArrRuler;
  friend class ArrOverview;
  friend class WarpBar;
};

// the clips area
class ArrTimeline : public View {
 public:
  explicit ArrTimeline(ArrangeScreen* s) : dock(s, this), fS(s) { grow(); clips = true; outset = 0; }
  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOver(SkCanvas* c, const Ctx& x) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void paintOverlay(SkCanvas* c, const Ctx& x) override;  // the playhead and the live value dots (task SPB)
  void playheadTo(double beat);   // moves the overlay by whole device pixels; paints nothing
  void dropPictures() { fPics.clear(); }
  ArrHit hitAt(SkPoint p) const;
  SkRect clipRect(int track, int clip) const;
  float xOf(double beat) const { return float((beat - fS->fV.x0) * fS->fV.ppb); }
  double beatAt(float x) const { return fS->fV.x0 + x / fS->fV.ppb; }
  int picturesBuilt = 0, clipsDrawn = 0;
  void paintPads(SkCanvas* c, const Ctx& x, const std::function<float(double beat)>& at);  // a Live page's pad slots
  LoopDock dock;                  // the space outside the song (loop_dock.h)
  // a clip's notes or waveform in clip beats x 0..1, recorded once
  sk_sp<SkPicture> clipPicture(const song::Clip& c, SkColor color, const Theme& th, bool mute = false);

 private:
  void drawClip(SkCanvas* c, const Ctx& x, int ti, int ci, float y, float h);
  void drawWarp(SkCanvas* c, const Ctx& x, const song::Clip& k, const SkRect& r, const SkRect& top);  // warp_bar_draw.cpp
  struct Pads { double beats; int count; };                 // one Live pad, and how many the page has
  Pads livePads() const;
  bool padsShown() const;
  void paintLiveUnder(SkCanvas* c, const Ctx& x);           // live_page.cpp
  void paintLiveEnd(SkCanvas* c, const Ctx& x);
  void paintLivePlaying(SkCanvas* c, const Ctx& x);
  void drawLane(SkCanvas* c, const Ctx& x, int ti, int li, float y, float h, double b0, double b1);
  bool lanePointer(const PointerEvent& e, SkPoint p, const ArrHit& h);
  void drawTakeLane(SkCanvas* c, const Ctx& x, int ti, int li, float y, float h);
  bool takePointer(const PointerEvent& e, SkPoint p, int ti, int li);  // press on a take lane
  void takeDrag(const PointerEvent& e, SkPoint p);
  float laneY(double v, float top, float h) const { return top + 4 + float(1 - v) * (h - 8); }
  double laneV(float y, float top, float h) const { return std::clamp(1.0 - (y - top - 4) / std::max(1.f, h - 8), 0.0, 1.0); }
  ArrangeScreen* fS;
  std::unordered_map<std::string, sk_sp<SkPicture>> fPics;
  LinePos fPlay;
  bool fDrag = false;
  SkPoint fLast{0, 0};
  // the gesture in progress
  struct Orig { std::string id; double start, len, fi, fo; int track; };
  enum class G { None, Pan, Move, ResizeR, ResizeL, Repeat, FadeIn, FadeOut, Marquee, RightPress, Warp, Dot, Pencil, Trim, Bend, Hook, Take } fG = G::None;
  int fSegIdx = -1;
  int fTakeK = -1;                          // the take swiped across, from fB0 to fTakeB
  double fTakeB = 0;
  SkPoint fP0{0, 0};
  double fB0 = 0;
  int fRow0 = 0, fLaneTrack = -1, fLaneIdx = -1, fDotIdx = -1;
  bool fMoved = false, fCopy = false, fCopied = false;
  bool fLink = false;                       // task NGP7: Alt+Shift-drag = linked copies
  std::string fShiftOff;                    // Shift on a selected clip: deselected on release when it did not move
  std::vector<std::string> fCopyIds, fCopySrc;
  size_t fSteps0 = 0;
  std::vector<Orig> fOrig;
  std::string fClipId;
  std::vector<song::Pt> fPts0;
  std::vector<song::WarpPt> fWarp0;
  SkRect fBox = SkRect::MakeEmpty();
  ArrHit fHover;
};

inline LoopDock* ArrangeScreen::dock() const { return &fTimeline->dock; }

class ArrHeaders : public View {
 public:
  explicit ArrHeaders(ArrangeScreen* s) : fS(s) { clips = true; outset = 0; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  void metersChanged(const std::vector<song::Meter>& old);
  SkRect meterRect(int track) const;
  SkRect buttonRect(int track, int which) const;  // 0 mute, 1 solo, 2 record, 3 e (devices), 4 R (read), 5 automation, 6 lanes
  SkRect volRect(int track) const;                 // the volume box (drag sideways)
  SkRect iconRect(int track) const;                // the instrument picture box
  SkRect masterRect(int which) const;              // task WLP2: the Master row: 0 row, 1 gain box, 2 FX, 3 Mixer, 4 Map,
                                                   // 5 the add-track row, 6 + Audio, 7 + Instrument
  void placeMeters();  // one MeterView per track (the window's one meter pass draws them), kept beside its row
  const std::vector<MeterView*>& meterViews() const { return fMeters; }
  SkRect foldRect(int track) const;
  SkRect panRect(int track) const;  // the pan arc (a knob: drag it)
  SkRect laneButton(int track, int lane, int which) const;  // 0 on/off, 1 ✕
  void liveChanged(int track, int lane) { invalidate(SkRect::MakeLTRB(0, laneTopV(track, lane) + 18, bounds().width() - 48, laneTopV(track, lane) + 34)); }
  int dropIndex = -1;  // where a dragged track would land (drawn as a line), -1 = none
  std::string dropGroup;

 private:
  float laneTopV(int track, int lane) const;
  ArrangeScreen* fS;
  std::vector<MeterView*> fMeters;
  int fDragTrack = -1, fPanTrack = -1, fVolTrack = -1;
  bool fMasterDrag = false;
  double fMasterDb0 = 0;
  double fPanV0 = 0.5, fVolV0 = 0.8;
  float contentX(int track) const;  // where a row's picture box starts (after the group indent and colour column)
  SkPoint fP0{0, 0};
  bool fMoved = false;
};

// task WLP2: the corner over the headers (the web's .cap): auto track zoom and collapse-all buttons
class ArrCorner : public View {
 public:
  explicit ArrCorner(ArrangeScreen* s) : fS(s) { height(30); }  // = ArrRuler::kH (the ruler row beside it)
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  SkRect button(int which) const { return SkRect::MakeXYWH(8 + which * 30.f, 5.5f, 26, 19); }  // 0 auto zoom, 1 collapse
  SkRect controls() const { return SkRect::MakeXYWH(bounds().width() - 82, 5.5f, 74, 19); }  // which parts the headers show

 private:
  ArrangeScreen* fS;
};

class ArrRuler : public View {
 public:
  // task WLP: the page's ruler: bar numbers (top row), the time and the loop strip (middle row), the sections' lines
  static constexpr float kH = 30, kRowA = 13, kRowB = 26;
  explicit ArrRuler(ArrangeScreen* s) : fS(s) { height(kH); clips = true; outset = 0; }
  bool drawingLoop() const { return fLoopDraw; }
  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOverlay(SkCanvas* c, const Ctx& x) override;  // the playhead's pin (task SPB)
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  void playheadTo(double beat);

 private:
  ArrangeScreen* fS;
  LinePos fPlay;
  bool fLoopDraw = false;
  double fLoopB0 = 0;
  float fX0 = 0;
};

class ArrOverview : public View {
 public:
  explicit ArrOverview(ArrangeScreen* s) : fS(s) { grow(); clips = true; outset = 0; }
  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOverlay(SkCanvas* c, const Ctx& x) override;  // the playhead (task SPB)
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void drop() { fPic.reset(); }
  void playheadTo(double beat);

 private:
  double beatAt(float x) const;
  float xOf(double b) const;
  ArrangeScreen* fS;
  sk_sp<SkPicture> fPic;
  float fPicW = 0, fPicH = 0;
  LinePos fPlay;
  bool fDrag = false, fHide = false;
  SkRect hideRect() const { return SkRect::MakeXYWH(bounds().width() - 48, 3, 44, 16); }
};


}  // namespace fn::ui
