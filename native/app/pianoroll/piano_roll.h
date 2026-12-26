// Fortuan Native (task NUI stage 10): the piano roll. Inside the clip, or in a floating window over the arrangement
// (window_host.cpp): double-click a MIDI clip, its menu's "Open in piano roll", or P with a MIDI clip selected. One owner
// for MIDI editing:
//   PianoRoll   state (the open clip, its notes as a working copy, selection, tool, snap, scale, quantize settings) and
//               the top bar (tools with their own right-click menus, Snap, Quantize, Key/scale, velocity lane, note sound,
//               keyboard piano with scale lock and chords).
//   PrCanvas    keys, ruler, grid, flat notes, velocity lane, the quantize preview ghosts; every pointer gesture.
//   QuantizeWindow (quantize_window.cpp) the Quantize panel: a picture of what happens, strength, grid, timing, feel, length.
// Drawing follows docs/perf/cpu-rules.md: no timer; the canvas redraws on edits, only a thin playhead strip while playing.
// A drag edits the working copy; the song gets one undo step on release (Song::setClipNotes).
#pragma once
#include <array>
#include <future>
#include <set>
#include <string>
#include <vector>

#include "arrange/float_glass.h"
#include "arrange/loop_hand.h"
#include "core/ui/widgets.h"
#include "pianoroll/chord_lane.h"
#include "pianoroll/extras.h"
#include "pianoroll/feel.h"
#include "pianoroll/drum_rows.h"
#include "pianoroll/glide.h"
#include "pianoroll/moves_edit.h"
#include "pianoroll/note_ops.h"
#include "pianoroll/pick_notes.h"
#include "pianoroll/quant_edit.h"
#include "pianoroll/sing.h"

namespace fn::ui {
class WinTab;

class ArrangeScreen;
class PrCanvas;
class NoteBar;
class NoteBoxes;
class NoteField;
class SelectBar;
class StepGrid;

class ClipTabs;

class PianoRoll : public View {
 public:
  explicit PianoRoll(ArrangeScreen* s);
  // ---- host
  bool openClip(const std::string& clipId) { return openClips({clipId}); }  // false: not a MIDI clip
  bool openClips(const std::vector<std::string>& ids);  // the first one and, edited together with it, the others
  void close();
  bool isOpen() const { return !clipId.empty() && !hidden(); }
  void songChanged();                        // the song changed elsewhere (undo, arrangement edits): reload the notes
  void playheadTo(double songBeat);
  ArrangeScreen* screen() const { return fS; }

  void setKey(int root, int scale);          // scale: index into pr::scales(), 0 = no key (also from the Push)

  // ---- what is open
  std::string clipId, trackId;
  int track = -1;
  double clipStart = 0, clipLen = 4, clipOff = 0;
  SkColor color = 0xff7a8bff;
  std::vector<pr::Note> notes;   // working copy (clip beats as stored)
  std::vector<char> sel;         // parallel to notes
  std::vector<pr::Note> ghost;   // the quantize preview (dashed), empty = none
  std::vector<int> selected() const;
  int selCount() const;
  void selectAll(bool on = true);
  void selectIdx(const std::vector<int>& ix, bool add);
  // writes the working copy into the song (one undo step), keeps the selection
  void commit(const char* label);
  void loadNotes();  // from the song (keeps the selection when the count is the same)

  // ---- several clips edited together (several_clips.cpp). `notes` holds the notes of all of them, each with its clip in
  // Note::part, in the beats of the first one, so every tool works over them; write() gives each clip its own back, one undo
  // step for all. In the window one canvas shows them all; in the arrangement each clip has a canvas of its own
  struct Part {
    std::string clipId, trackId, name;
    int track = -1;
    SkColor color = 0xff7a8bff;
    double start = 0, len = 4, off = 0;  // in the song, and its own first beat
    double shift = 0;                    // its own beats + shift = the beats of `notes`
    double from() const { return off + shift; }
  };
  std::vector<Part> parts;               // [0] = the open clip; never empty while one is open
  static constexpr int kMostParts = 8;
  bool several() const { return parts.size() > 1; }
  const Part& partAt(int i) const;       // the first one for a number that is none
  bool edits(const std::string& id) const;
  bool canTab(const std::string& id) const;   // a MIDI clip of the song that could be open beside this one
  bool canJoin(const std::string& id) const { return inClip && canTab(id); }
  void joinClip(const std::string& id);  // edited too, or no longer
  void onlyClip(const std::string& id);  // the others stay as ghosts (the window) or close
  void addTab(const std::string& id);    // Shift-click beside the window: a tab with its notes as a ghost; again takes it away
  void dropTab(const std::string& id);
  struct Tab { std::string clipId, name; SkColor color; bool edited; };
  std::vector<Tab> tabs() const;         // the window's: the edited clips and the ghosts, as they stand in the arrangement
  ClipTabs* tabRow() const { return fTabs; }
  int into = 0;                          // the clip that takes new and pasted notes: the one clicked last
  std::vector<PrCanvas*> canvases() const;    // the ones in use, canvas() first
  PrCanvas* canvasOf(const std::string& clipId) const;
  bool dragging() const;                 // a gesture is on in one of them
  void drawAll();                        // several canvases: all of them again
  void shareRows(const PrCanvas* from);  // clips on one track: the same keys and rows
  std::pair<double, double> span() const;     // all of them, in the beats of `notes`
  const Part& selPart() const;           // the clip all selected notes are in, else the first
  std::string partsText() const;         // "2 clips · 5 notes selected"
  bool anyGhosts() const { return !behind.empty() || (!inClip && !ghostTracks.empty()); }

  // ---- tools and settings
  enum class Tool { Select, Draw, Paint, Velocity, Erase, Slice, Mute, Hand, Zoom, Listen, Slide };
  static constexpr int kTools = 11;
  Tool tool = Tool::Select;
  // a tool of the user's own mouse tools (arrange/mouse_tools.h): in the hand for one press, or called by its keys (-1 = none)
  int addedDown = -1, addedHeld = -1;
  int shownAdded() const { return addedDown >= 0 ? addedDown : addedHeld; }
  Tool toolNow() const { return addedDown >= 0 ? (Tool)addedDown : tool; }
  Tool toolShown() const { return shownAdded() >= 0 ? (Tool)shownAdded() : tool; }
  void setTool(Tool t);
  static const char* toolName(Tool t);
  static const char* toolTip(Tool t);
  double snap = 0.25;            // beats; 0 = off
  double drawLen = 0;            // new note length; 0 = the last note's length or the grid
  double lastLen = 0.25;
  int root = 0;                  // key: C
  int scale = 0;                 // index in pr::scales() (0 = chromatic: no marks)
  bool velLane = true, noteSound = true, keysOn = false, chords = false, scaleLock = false;
  // the lane under the notes: 0 bars as long as the notes, 1 lines, 2 stems, 3 heat, 4 flags, 5 ribbon, 6 dots
  static constexpr int kFlags = 4;
  int velView = kFlags;
  int noteView = 0;              // velocity on the notes: 0 plain, 1 brightness, 2 level line, 3 heat colour
  int waveMode = 0;              // the wave ghost: 0 off, 1 behind the notes, 2 behind each note, 3 inside the notes
  double waveAlpha = 0.13;
  int octave = 5;                // keyboard piano: the Z/X octave (C5 = 60)
  double lastVel = 0.8;          // new notes: the velocity of the last note clicked or drawn
  // what each tool's right-click menu sets (the page's UI.prtm, tools.cpp)
  struct ToolOpts {
    bool sliceGrid = false;      // Slice: cut to the grid (off = exactly where the line crosses the note)
    double sliceStep = 0;        // the grid for cuts, 0 = Snap
    bool sliceUpright = false;   // the line stays vertical
    int sliceSel = 0;            // select afterwards: 0 nothing new, 1 the right-hand pieces, 2 both
    bool velFixed = false;       // Draw: always velocity `vel`
    double vel = 0.8;
    bool humanize = false;       // every new note's velocity +-10 %
    bool hear = true;            // hear notes while drawing and painting
    double paintStep = 0;        // Paint: beats per step, 0 = Snap
    bool paintFollow = false, paintReplace = false;
    int erase = 0;               // 0 any note, 1 only the row it started on, 2 only selected, 3 only muted
    int mute = 0;                // 0 switch, 1 mute only, 2 unmute only
    bool muteChord = false;
    bool selectInside = false, selectTall = false;
    int hand = 0;                // 0 free, 1 sideways only, 2 up and down only
    double zoom = 1.6;           // one click
    bool zoomTimeOnly = false;   // a zoom box leaves the row height
    int listen = 0;              // 0 every note under the pointer, 1 only its row, 2 only selected notes
    bool listenVel = false;
    int nudgeFine = 1;           // the fine nudge: 1, 5, 10 ms, 1/64, 1/128
    bool slideSoft = true;       // Slide: a new glide eases in and out (off = a straight line)
    double slideLen = 0;         // two notes that join: how long the slide takes, beats (0 = by the grid)
    int stamp = 0;               // the chord Draw and Paint write (pr::stampNames)
  } opts;
  pr::QOpts q;
  std::array<std::string, 4> qSlots;        // the Quantize panel's own settings A to D (JSON, empty = free)
  static std::string quantJson(const pr::QOpts& o, const pr::QLen& l);
  static void quantFrom(const std::string& json, pr::QOpts& o, pr::QLen& l);
  // Smart snap (note_snap.cpp): the step follows the zoom, and notes hold to each other. `snap` stays the note value for
  // quantize, nudging and lengths
  bool smart = true;
  void setSmart(bool on);
  double gridNow() const;        // the step in use at this zoom; 0 = off
  double snapStep() const { return snap > 0 ? snap : 1 / 16.0; }
  double snapB(double b, bool free, bool fixed = false) const;  // fixed: to `snap`, whatever the zoom

  // ---- commands (menus, keys, tests)
  void quantize(bool preview = false);      // preview only fills `ghost`
  void backToPlayed();
  void deleteSel();
  void duplicateSel();
  void copySel(bool cut);
  void paste();
  void transposeSel(int semis);
  void nudgeSel(double beats);
  void arrowSel(int dir, bool length, bool line, bool fine);
  void velocity(pr::Vel how, double v = 0.8);
  void length(pr::Len how);
  void muteSel();
  void nudgeToGrid(int dir) { nudgeNotes(pr::Nudge::Line, dir, false); }    // to the next / previous grid line
  void lengthStep(int dir, bool fine = false) { nudgeNotes(pr::Nudge::Length, dir, fine); }
  void nudgeFine(int dir) { nudgeNotes(pr::Nudge::Move, dir, true); }
  void nudgeNotes(pr::Nudge how, int dir, bool fine);
  double fineStep() const;              // beats
  void noteFx(pr::Fx how, bool say = true);  // the Shape menu, the notes menu, the bar over the selection box (says nothing: it is seen)
  void quantizeTo(int g, char mod);     // right away to this grid, the window's grid stays
  void quantizeEnds() { noteFx(pr::Fx::Ends); }
  void selectSamePitch();
  void pickNotes(pr::PickBy by, double v = -1);  // select_box.cpp: a new selection by a rule
  std::vector<MenuItem> pickItems();
  void setSnap(double beats);
  // ---- the quieter tools (quiet_tools.cpp)
  std::string snapTrack() const;                 // notes snap to this track's hits; empty = to the grid
  void setSnapTrack(const std::string& trackId);
  const std::vector<double>& snapHits() const;   // its hits in the beats of `notes`, sorted; empty = the grid
  double nearestHit(double b) const;
  MenuItem hitsItem();
  bool stepIn() const { return fStepIn; }        // step input: played notes go in where the playhead stands
  void setStepIn(bool on);
  double stepBeat() const;                       // where the next one goes
  double stepLen() const;
  std::string versionNow() const;                // the clip's version that plays: "A"
  std::vector<MenuItem> versionItems();
  // sounds `ps` until the next hear() or hearOff(); silent when "note sound" is off, unless `always`
  void hear(const std::vector<int>& ps, float vel, bool always = false);
  void hearOff() { hear({}, 0); }
  std::vector<MenuItem> snapItems();
  std::vector<MenuItem> stampItems();
  std::vector<MenuItem> nudgeItems();
  void openQuantize();                       // the Quantize window; again closes it
  void openQuantSheet(const SkRect& by);     // its short version under an arrow (`by`, window points); again closes it
  // ---- bottom left (wave_ghost.cpp): how velocity is shown, and the sound of the clip drawn with the notes
  std::vector<MenuItem> viewItems();
  std::vector<MenuItem> waveItems();
  void viewMenu(SkPoint at);
  void waveMenu(SkPoint at);
  void setWave(int mode);
  int waveNow() const { return inClip ? 0 : waveMode; }  // the window's only: in the clip a Shift-click brings a sound behind the notes
  bool waveReady() const { return !fWave.pk.empty() && fWave.clip == clipId; }
  int waveRuns() const { return fWave.runs; }
  float wavePeak(double b0, double b1, bool linear) const;  // the loudest between two clip beats, 0..1
  bool tick(double now) override;
  void wake(double now) override;
  // ---- the old bar's second half: menus and windows for the notes (task NTE)
  std::vector<MenuItem> shapeItems();
  std::vector<MenuItem> moveItems();         // the moves with a window of their own
  void openFeel(int tab);                    // 0 Groove pool, 1 Humanize, 2 Chords; again closes it
  void openChance();
  void openSlide();
  void openSing();                           // Sing to notes (sing_window.cpp); again closes it
  void closeSing();
  pr::Sing* sing() const;                    // the open window's ear (tests), null when closed
  pr::SingOpts singOpts;
  std::function<std::string()> micInput;     // the input device picked in the settings
  enum Win { WFeel, WChance, WSlide, WSing, WMoves, kWins };
  // Arpeggiate, Shuffle, Speed up / slow down, Flam (moves_window.cpp): one window at a time; again closes it, or shuffles
  // again. what: MoveEdit::What
  void openMoves(MoveEdit::Kind kind, int what = 0);
  MoveEdit& moves() { return fMoves; }
  void openTypeVelocity();                   // the small box that takes a number for the selected notes
  View* toolWindow(Win w) const { return fWin[w]; }
  void toolWindowClosed(Win w) { fWin[w] = nullptr; fWinRefresh[w] = nullptr; refreshBar(); }
  std::function<void()> fWinRefresh[kWins];  // the notes or the selection changed
  void notesChanged();
  std::function<void(QuantEdit::Found)> fQRefresh;  // the same for the Quantize panel
  QuantEdit& quant() { return fQuant; }
  void quantShown();                         // a quantize control was used: the others show it
  // a slider's edit: heard while it moves (written at most every 0.15 s), one undo step; done = the slider was let go
  void commitLive(const char* label, bool done);
  // Strength of the Quantize panel: the open clip's notes sit this far (0..100 %) from played to the grid; kept in the clip (c.lq)
  int liveQuant = 0;
  void setLiveQuant(int percent, bool done);
  // the Quantize panel's edit: `notes` and `sel` hold the result; amount = the new strength of the whole clip, -1 = leave it.
  // Heard while a slider moves, one undo step until `done`
  void commitQuant(const char* label, int amount, bool done);
  void runCommand(const char* id);           // Generate, Sing: commands of the app
  // the lane under the notes: velocity (vel), chance (ch), slide (ps), pressure (pp), pitch bend (pb) or a controller
  std::string laneKey = "vel";
  bool noteLane() const;                     // it shows something of the notes, no controller
  double laneVal(const pr::Note& n) const;   // 0..1
  double laneRest() const;
  void setLaneVal(pr::Note& n, double v, bool fine) const;
  std::string laneText(double v) const;
  const char* laneLabel() const;
  pr::CcPts ccPts;                           // the shown controller's points (clip beats)
  int bendRange = 2;
  void setLane(const std::string& key);
  void laneMenu(SkPoint at);
  void commitLane();                         // writes ccPts into the clip
  // ---- the window host (window_host.cpp): a floating window over the arrangement with the same round bars at its top,
  // the pill every window has in its upper right corner (name, In clip, menu, X). Its bars, pill and empty places move
  // it, the right and bottom edge and the corner between them resize it; a double-click on its top fills the arrangement
  // or goes back. Where it stands is kept in the settings.
  SkRect win = SkRect::MakeEmpty();          // its place in the arrangement screen (empty = where a new one opens)
  void setWin(SkRect r, bool save);
  SkRect winFit(SkRect r) const;             // inside the arrangement, never smaller than its bars need
  float winMinW() const;
  WinTab* winTab() const { return fWinTab; }
  bool winFilled() const { return fFilled; }
  void fillWindow(bool on);
  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOver(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;
  void covers(std::vector<SkRRect>& out) const override;
  void notesMenu(SkPoint at);
  void toolMenu(Tool t, SkPoint at);
  void keyMenu(SkPoint at);
  void preview(int pitch, float vel, bool on);  // the note sound (keys at the left always sound)
  int quantizeStrums = 0;
  // ghost notes: other tracks' notes drawn faintly behind (picked in the Ghosts menu, track ids)
  std::set<std::string> ghostTracks;
  void ghostMenu(SkPoint at);
  // in the clip there is no Ghosts button: Shift-click on other clips of the arrangement (notes or sound, as many as you like)
  // shows them behind the notes, again takes them away (in_clip.cpp); forgotten when the editor closes or goes to the window
  std::set<std::string> behind;                            // clip ids
  bool canPick(const std::string& id) const;               // a Shift-click on this clip belongs to the open editor
  void pickBehind(const std::string& id);
  bool isBehind(const std::string& id) const { return behind.count(id) > 0; }
  bool ghosted(const std::string& trackId, const song::Clip& c) const;  // its notes are drawn behind the open clip's
  // slide (glide) and pressure: the page's n.nex {ps:[[t,semitones]], pp:[[t,0..1]]}; t = 0..1 along the note
  void setSlide(const std::vector<int>& which, double semis);
  void clearExpr(const std::vector<int>& which);
  double slideLen(const pr::Note& a) const;    // how long the slide out of this note takes when it joins the next (glide.h)
  int joinSel();                               // every selected note slides on to the next; how many joined
  std::string glideMute() const;               // why this clip's glides would not sound ("" = they do)
  void glideSay();
  // Link: the piano roll's time follows the arrangement's zoom and scroll (notes line up with the clips above)
  bool link = false;
  void syncFromArrange();   // the arrangement moved
  void pushToArrange(const PrCanvas* from = nullptr);     // the piano roll zoomed / scrolled in time
  // Capture (the page's Capture button, capture-button.md): every note played on the keyboard piano (and, from stage
  // 12, a MIDI controller) is remembered; Capture turns the last phrase into a new MIDI clip on this track.
  void keyPlayed(int pitch, bool on);              // the keyboard piano: sound, Capture, Record
  void notePlayed(int pitch, float vel, bool on);  // feed for any live note source
  struct Played { double t = 0, beat = -1, len = 0; int p = 60; float v = 0.8f; bool open = true; };
  std::vector<Played> played;
  double capGap = 4;            // a phrase ends after this many seconds of silence
  int capQuant = 0;             // 0 = keep my timing, else 1/capQuant notes
  bool capWherePlayed = true;   // where I played it (when the song was running) or at the playhead
  std::string capture();        // the new clip's id ("" = nothing played)
  void captureMenu(SkPoint at);
  // Export MIDI: the clip ("" = the whole song) as a .mid beside the song; returns the path ("" = nothing written)
  std::string exportMidi(bool wholeSong);
  // the keyboard piano (QWERTY): which pitches each held key sounds
  bool key(const KeyEvent& e) override;
  std::function<bool(const KeyEvent&)> areaKey;  // task EASE: the registry's keys of the note editor (ease/keys.cpp)
  bool keyUp(const KeyEvent& e) override;
  bool canFocus() const override { return true; }
  std::vector<int> heldPitches() const;
  std::vector<int> shaped(const std::vector<int>& played) const;  // the transport bar's keyboard piano through this editor's scale lock and chords
  // the chord lane (S.chords, song beats) shown above the notes, and Chord Match on the keyboard piano
  std::vector<song::Song::LaneChord> lane;
  void chordMenu(SkPoint at, double songBeat);  // on a chord: what it can be; beside one: the lane's menu
  void chordPick(SkPoint at, int i);
  std::vector<MenuItem> laneItems(SkPoint at, double songBeat);
  // editing it by hand (chord_window.cpp); each call is one undo step
  int chordSel = -1;                    // the picked chord (chord row, Chords window)
  pr::Key7 laneKey7() const;
  std::string keyName() const;          // "A Minor"
  void writeLane(pr::Lane l, const char* label, double selectAt = -1);
  void setLaneChord(int i, const pr::LaneChord& c, const char* label);
  void deleteChord(int i);
  void splitChord(int i);
  void duplicateChord(int i);
  int addChord(double songBeat);        // fills the bar; returns its index
  void fillRange(double songBeat, double& a, double& e) const;
  void fillProgression(double a, double e, const pr::Lane& pattern, const std::string& name);
  void showChordRow(bool on);
  struct ChordOpts { int prog = 0, bars = 4, voicing = 0, octave = 4; bool sevenths = false; } chordOpts;
  void openChords();                    // the Chords window; again closes it
  void openFollow(int track);           // how a track plays the lane by itself
  // null once it is gone, also when "Close all floating windows" closed it
  View* chordsWindow() const { return fChordsWin && fChordsWin->window() ? fChordsWin : nullptr; }
  View* followWindow() const { return fFollowWin && fFollowWin->window() ? fFollowWin : nullptr; }
  void chordsClosed() { fChordsWin = nullptr; }
  void followClosed() { fFollowWin = nullptr; }
  void laneWindowGone(View* w) { if (fChordsWin == w) fChordsWin = nullptr; if (fFollowWin == w) fFollowWin = nullptr; }
  void refreshChords();
  void setFollow(int track, const pr::Follow& f, const char* label);
  void followMode(int track, const std::string& mode);  // "" = off
  void leaveFollow(int track, const char* label);       // fitted clips get their own notes back, a written clip stays as a normal one
  void newFollower(const std::string& mode, const char* instrument, const char* name);
  // a new instrument track, `more` completes it before it goes into the song (one undo step); returns its index (app_core.cpp)
  std::function<int(const char* type, const char* name, const char* label, const std::function<void(fm::Value&)>& more)> newInstrument;
  std::function<pr::Lane(std::string& name)> chordSetNow;  // the first chords of the Chord Match set in use
  int chordsFromClip();                 // fills the lane under this clip from its notes; returns how many chords
  int fitToLane();                      // selected notes (all when none) onto the lane's chord tones
  bool chordMatch = false;              // A S D F G H J K play the set's chords, W E T Y U O P easy notes over the last one
  int chordSet = 0, cmLast = 0;
  double songOff() const { return clipStart - clipOff; }

  // ---- stage 10b
  // Quantize to another track's hits: the tracks that have notes (id, name), and q.base / q.hits filled before quantizing
  std::vector<std::pair<std::string, std::string>> hitTracks() const;
  void prepareQuantize();
  // pressure curves (n.nex pp): the Velocity tool's Alt-drag across a note draws them; v per 1/32 of the note
  void setPressure(int idx, const std::vector<double>& v);
  std::vector<double> pressureOf(int idx) const;  // 33 samples (t = i/32), 1 where none
  // editing inside the zoomed clip (the page's PIC design A): the same piano roll floats over the clip, keys just left of
  // it, its time locked to the arrangement so the notes line up with the other clips; Window / In clip switch hosts
  bool inClip = false;
  bool fold = false;        // show only the rows that hold notes (the page's Fold button over the keys)
  void setFold(bool on);
  void setHost(bool clip);
  bool slotClip = false;               // the open clip is a launcher slot's loop (slotTrack, slotScene), not a song clip
  std::string slotTrack, slotScene;
  // in clip the overlay is transparent where it paints nothing (the round bars' sides)
  bool hitSelf(SkPoint) const override { return !inClip; }
  void coverClip(std::vector<SkRRect>& out) const;  // in clip the arrangement's playhead runs over the notes, under keys and buttons
  const std::string& clipName() const { return fClipName; }
  Button* windowPill() const;
  Button* shutPill() const;
  void rowFollow();         // in clip: the open clip's track row grows tall (ArrangeScreen::pianoRow)
  void clipMoved();         // a drag moved the open clip's ends
  void place();             // in clip: follow the clip's box (the arrangement scrolled, zoomed or the clip moved)
  SkRect clipBox() const;   // the open clip's box in the arrangement screen's space (empty when not visible)
  // step sequencer clips (c.steps): the open clip shows the step grid instead of the notes
  bool stepClip = false;
  pr::Steps steps;
  void stepsChanged(const char* label);    // writes the pattern and its notes as one undo step
  void stepsToNormal();                    // keeps the notes, drops the pattern
  StepGrid* stepGrid() const { return fSteps; }
  // the chord lane changed (here, in the arrangement's chord row): follow tracks rebuild
  void chordLaneChanged();
  int followAll(bool force = false);       // rebuilds every follow track's clip; returns how many were written
  // the piano roll's settings (Prefs "pianoroll.state"): tools, snap, key, quantize, capture, host...
  std::string settingsJson() const;
  void applySettings(const std::string& json);
  std::function<void(const std::string&)> onSettings;
  // the song's key (its root 0..11 and the scale's name in lower case, "chromatic" = none): picked here, kept in the song
  std::function<void(int root, const std::string& scale)> onKey;
  std::string scaleKey() const;
  void setKey(int root, const std::string& scale);  // from the song; tells nobody
  void keyPicked() { if (onKey) onKey(root, scaleKey()); }
  void settingsChanged() { if (onSettings) onSettings(settingsJson()); }
  // the arrangement's track / clip menu entries this stage adds (step clips, follow, takes)
  void trackMenuMore(int track, std::vector<MenuItem>& items, double beat = -1);  // beat: where new clips go (-1 = the play position)
  void clipMenuMore(const std::string& clipId, std::vector<MenuItem>& items);

  PrCanvas* canvas() const { return fCanvas; }
  Button* toolButton(Tool t) const;
  Button* quantizeButton() const;
  View* quantizeWindow() const { return fQWin; }
  void quantizeWindowClosed();
  void roomChanged(float w);                 // after a layout: the arrangement changed its size
  void refreshBar();
  struct Stats { int commits = 0, loads = 0, previews = 0; } stats;

  // ---- the keys and the boxes (note_bars.h: note_bars.cpp, note_boxes.cpp)
  static constexpr float kClipBar = 34;      // the bar that is the open clip's foot
  int glassPictures = 0;                     // pictures taken of what is behind the window (tests)
  NoteBar* bar() const { return fBar; }
  SelectBar* selectBar() const { return fSelBar; }  // over the selection box (select_box.h)
  NoteBoxes* boxes() const;                  // the window's column, or the ones inside the track
  ScrollView* side() const { return fSide; }
  NoteBoxes* numbers() const { return fNumbers; }  // the SELECTED box on its own (More), null or a closed layer's
  SkRect body() const { return SkRect::MakeLTRB(0, fHeadH, bounds().width(), bounds().height()); }  // the window under its keys
  // Fold: 1 = the rows of the key and every row that holds a note, 2 = only rows with notes. Inside a clip the editor
  // always opens folded (Ilja, 24 Dec 2026); the window remembers how it was left
  int foldKind = 1;
  void setFoldMode(int mode);                // 0 = every row
  bool packed() const { return !drums() && fold && (foldKind == 2 || scale <= 0); }  // the rows fill the height
  // ---- drum mode (canvas_drums.cpp): on a drum kit the rows are its pads, in groups
  std::vector<pr::DrumPad> pads;             // empty = the track plays no kit
  bool drums() const { return !pads.empty(); }
  bool padsHide = false;                     // only pads with notes; Fold does this on a kit
  std::set<int> kitClosed;                   // pr::KitGroup: folded into one row
  bool foldOn() const { return drums() ? padsHide : fold; }  // what the Fold keys show
  void loadPads();
  const pr::DrumPad* padAt(int pitch) const;
  std::string pitchName(int pitch) const;    // the pad's name, else the note's
  void closeKitGroup(int group, bool on);
  std::vector<MenuItem> kitItems();
  unsigned keyMask() const { return drums() || scale <= 0 ? 0xFFF : pr::scales()[(size_t)scale].mask; }  // the key the rows show
  std::vector<MenuItem> foldItems(), chordItems(), keyItems(), pianoItems(), lengthItems(), moreItems(), gridItems();
  std::string snapName() const, keyShort() const, toolHint() const;
  bool isTriplet() const;
  void setTriplet(bool on);
  static std::vector<std::string> hintWords(const std::string& hint);  // its parts, with this computer's key names
  std::string selText() const;               // "3 notes · C4 … F4 · 3.1.1"
  bool hiddenOn() const;                     // something in More is on
  void openFx(int win);                      // opens or closes a window of Note tools; -1 = Generate
  static const char* winName(int win);
  static const char* winTip(int win);
  void openNumbers();
  void barChanged();
  void refreshBoxes(bool all);
  // the typed numbers: the selected notes together, one undo step each
  void typePitch(int semis);
  void typeStart(double beats);
  void typeLength(double beats, bool add);
  void typeVelocity(double v127, bool add);
  void renameClip(const std::string& name);
  double clipBars() const;
  void setClipLen(double beats);
  bool clipLoops() const;                    // the loop goes around this clip
  void loopClip();
  void loopChanged();                        // the loop as shown is another one: rulers and the Loop key
  void followLoop(bool round);
  bool loopRound() const;                    // it stands around what is open, on or off

 private:
  std::vector<double> hitsOf(const std::string& trackId) const;
  void stepNote(int p, float v, bool on);
  bool stepKey(const KeyEvent& e);
  void stepTo(double b);
  struct Hits { uint64_t version = ~0ull; std::string track; double off = 0; std::vector<double> at; };
  mutable Hits fHits;
  bool fStepIn = false;
  std::set<int> fStepDown;                              // the keys of this step that are still held
  double fStepAt = 0;
  void loadParts(const std::vector<std::string>& ids);  // the clips and their notes
  std::vector<std::string> partIds() const;
  bool fits(const std::string& id) const;               // a MIDI clip of the song, no step clip
  std::vector<std::string> joinable(const std::vector<std::string>& ids, bool say) const;  // without repeats and linked copies of each other
  bool writeParts(const char* label, bool live);
  void followGroove();
  void setParts(const std::vector<std::string>& ids);   // while open; keeps the selected notes
  void placeSeveral();
  void useCanvases();
  void restack();
  SkRect partBox(const Part& p) const;
  std::vector<PrCanvas*> fMore;                         // one for each further clip in the arrangement
  ClipTabs* fTabs = nullptr;
  double fFrame = 0;                                    // how far the first clip's beats were moved to make room for an earlier one
  std::array<std::string, 128> fSound;                  // the track each sounding key plays on
  bool fInClipAfter = false;           // back to "in clip" once the slot clip is closed
  ArrangeScreen* fS;
  PrCanvas* fCanvas = nullptr;
  std::string fClipName, fGlideTold;
  void buildWindow();
  void placeWindow();
  void windowRoom();                    // the app window or the arrangement changed its size
  void rehome();                        // the window stands in the root, over the devices; the editor in a clip in the arrangement
  SkRect clearRoom() const;
  float topFree() const;
  void glassFor();
  void clipLine(SkCanvas* c) const;
  SoftPicture fGlass;
  sk_sp<SkImage> fGlassPic;
  SkRect fGlassAt = SkRect::MakeEmpty(), fClear = SkRect::MakeEmpty();  // window points; parent's points
  bool fWinOut = false;                 // a part of it was left past the app window's edge
  void hostLook();                      // what differs between the two hosts: the pill, the column, shadow room
  void nameWindow(const std::string& track);
  WinTab* fWinTab = nullptr;
  Button* fInClipBtn = nullptr;
  std::vector<MenuItem> winMenu();
  enum class Grab { None, Move, Right, Bottom, Corner } fGrab = Grab::None;
  Grab grabAt(SkPoint p) const;
  SkPoint fGrabAt{0, 0};
  SkRect fGrab0 = SkRect::MakeEmpty(), fBefore = SkRect::MakeEmpty();  // at the press; before it filled the arrangement
  bool fFilled = false, fDragged = false;
  SkSize fRoom{0, 0};
  float fHeadH = 0;
  View* fQWin = nullptr;       // the Quantize window or its short version
  bool fQShort = false;
  View *fChordsWin = nullptr, *fFollowWin = nullptr;
  void buildBar();
  void startFold();
  void placeTrackBoxes(float keysLeft);
  NoteBar* fBar = nullptr;
  SelectBar* fSelBar = nullptr;
  ScrollView* fSide = nullptr;               // the window's column of boxes
  NoteBoxes *fBoxes = nullptr, *fTrackBoxes = nullptr, *fNumbers = nullptr;
  bool fBarBusy = false;
  int fWinFold = 0;
  float fPicCut = 0, fPicZoom = 0, fPicRow = 0, fPicRowRaw = 0;  // in clip: how much of the track is above the view, the zoom and key height last set
  float fRoomW = 0, fRoomH = 0;  // the timeline's size at the last place() (roomChanged)
  float fPlacedH = 0;  // the clip's height at the last place() (task WLP5c)
  StepGrid* fSteps = nullptr;
  void write(const char* label, bool live);
  struct WavePeaks {
    std::vector<float> pk, lin;  // 192 a beat from clip beat `off`; lin = straight, pk = with a gentle curve
    std::string key, clip;
    double off = 0;
  };
  struct WaveGhost : WavePeaks {
    bool want = false, busy = false, plugin = false;
    double due = 0;
    int runs = 0, fails = 0;
    std::future<WavePeaks> done;
  } fWave;
  void waveTouch();
  void waveRun();
  void loadLane();
  void refreshQuant();
  View* fxAnchor(int win) const;             // where a window of Note tools opens: its key, or More while that is folded
  QuantEdit fQuant{this};
  MoveEdit fMoves{this};
  View* fWin[kWins] = {};
  std::string fLiveLabel;
  uint64_t fLiveSeq = 0;
  double fLiveAt = 0;
  bool fCommitting = false;
  std::vector<pr::Note> fClip;   // clipboard
  std::vector<std::pair<Key, std::vector<int>>> fHeld;
  std::vector<int> fHear;
};

SkColor velHeat(double v);  // a velocity as a colour, blue (soft) to red (loud)

// notes, ghosts, lane marks: any number of soft-edged boxes in one draw. Rows stand on whole device pixels, ends in time
// cover their first and last pixel by as much as they fill of it
struct NoteMesh {
  explicit NoteMesh(SkCanvas* c);
  std::vector<SkPoint> p;
  std::vector<SkColor> k;
  float kx = 1, ky = 1, ty = 0, h = 0.5f;
  float y(float v) const { return (std::round(v * ky + ty) - ty) / ky; }  // the nearest whole pixel
  void quad(float x0, float x1, float y0, float y1, SkColor tl, SkColor tr, SkColor bl, SkColor br);
  void rect(float l, float t, float r, float b, SkColor left, SkColor right);
  void draw(SkCanvas* c);
};

class PrCanvas : public View {
 public:
  int chopN = 0;  // Cmd/Ctrl+E is held: the pieces of each selected note, shown beside them (ease/holds.cpp)
  explicit PrCanvas(PianoRoll* r) : fR(r) { grow(); clips = true; scrolls = 7; outset = 0; }
  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOver(SkCanvas* c, const Ctx& x) override;
  void paintOverlay(SkCanvas* c, const Ctx& x) override;  // the playhead (task SPB)
  bool tick(double now) override;   // the loop's ends light up
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;  // ease/cursors.cpp
  std::string hintAt(SkPoint p) const override;              // ease/hints.cpp
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool sideButtons() const override { return true; }
  bool keyIsButton(Key k, uint32_t mods, SkPoint p) const override { PianoRoll::Tool t; return !busy() && moreAt(p, mods, kKeyButton + (int)k, t) >= 0; }
  void keysChanged(SkPoint p, uint32_t mods) override { if (!busy()) moreHover(p, mods); }
  void hoverChanged() override;
  bool pinches() const override { return true; }
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  bool canFocus() const override { return true; }
  void fit();                       // the whole clip in view, notes centred
  void fitNotes(bool onlySel);      // the notes (or the selected ones) fill the view
  void zoomBy(float f, SkPoint at, bool time = true, bool rows = true);
  std::vector<pr::Cut> cutsOf(SkPoint a, SkPoint b, bool flip) const;  // where the Slice line cuts each note
  void playheadTo(double clipBeat);
  int playPx() const { return fPlay.px; }  // the device pixel the playhead was moved to last (tests)

  // geometry (local points)
  // with several clips in the arrangement: the one this canvas shows; -1 = all there are
  int part = -1;
  bool mine(const pr::Note& n) const { return part < 0 || n.part == part; }
  bool rowMine(const pr::Note& n) const { return part < 0 || fR->partAt(n.part).track == fR->partAt(part).track; }  // on its track: the same rows
  const PianoRoll::Part& own() const { return fR->partAt(std::max(0, part)); }
  std::pair<double, double> shown() const;  // from and to: its clip, or all the open ones
  bool busy() const { return fG != G::None; }
  bool moving() const { return busy() && fMoved; }
  float placedH = 0, placedZoom = 0;        // PianoRoll::placeSeveral
  static constexpr float KEYS = 54, PADS = 90;  // the key column; on a drum kit it holds the pads' names
  float KEYW = KEYS;
  // 0..RUL0 the overview (in a clip its name strip), RUL0..RUL the ruler: the loop's row to LOOPB, under it the chords and
  // the clip as a line
  static constexpr float RUL0 = 18, LOOPB = 33, RUL = 48;
  float rowH = 12, velH = 88;
  double x0 = 0, ppb = 40;          // clip beat at the grid's left edge, points per beat
  float y0 = 0;                     // vertical scroll (points from pitch 127's top)
  float xOf(double b) const { return KEYW + float((b - x0) * ppb); }
  double beatAt(float x) const { return x0 + (x - KEYW) / ppb; }
  // Fold: only the pitches that hold notes get a row, highest first, stretched over the whole height
  bool folded() const { return (fR->fold || fR->drums()) && !fFoldP.empty(); }
  int rows() const { return folded() ? (int)fFoldP.size() : 128; }
  float yOf(int p) const { return RUL + (folded() ? (float)fFoldRow[std::clamp(p, 0, 127)] : float(127 - p)) * rowH - y0; }
  int pitchAt(float y) const {
    int i = (int)std::floor((y - RUL + y0) / rowH);
    return folded() ? fFoldP[std::clamp(i, 0, (int)fFoldP.size() - 1)] : std::clamp(127 - i, 0, 127);
  }
  void fitRows();                   // the rows only: the notes in sight, the time stays
  static constexpr float kFewRowMost = 44;  // the most a row grows to when only one or two pitches are shown
  void stretch();
  void foldCalc();                  // the folded rows from the notes (kept while a drag is on)
  // ---- a drum kit's rows
  float padFoot() const { return fR->drums() && !fR->velLane ? 24.f : 0; }  // the closed lane's name stands under the kick, not on it
  int rowOf(float y) const;
  int rowStep(int pitch, int down) const;   // the pad this many rows further down
  bool sameRow(int pitchA, int pitchB) const;
  bool stepSel(int down);
  SkColor padColor(int pitch) const;
  int kitGroupAt(SkPoint p) const;          // the pointer is on a group's bar or its folded row
  std::string padHint(SkPoint p) const;
  const std::vector<pr::DrumRow>& padRows() const { return fPadRows; }
  bool bent(const pr::Note& n) const { return !fR->drums() && pr::hasGlide(n); }  // drawn as a glide
  // the lane keeps its height, but always leaves 60 points of notes
  float laneH() const { return std::clamp(velH, 32.f, std::max(32.f, bounds().height() - RUL - 60)); }
  float gridBottom() const { return bounds().height() - (fR->velLane ? laneH() : 0); }
  static constexpr float kNoteH = 26;  // in the clip rows can be very tall (few pitches): the notes stay bars in their middle
  float foot = 0;                   // in the clip: how much of the notes' bottom the round bars float over; the lowest rows scroll clear of it
  float maxRow() const { return fR->inClip ? 200.f : 40.f; }
  SkRect noteRect(const pr::Note& n) const;
  // ---- the box around two or more selected notes (select_box.cpp)
  enum Hand { HLeft = 1, HRight = 2, HTop = 4, HBottom = 8 };
  SkRect boxRect() const;           // empty = no box
  SkRect barAnchor() const;         // the part of it in sight, for its bar; empty while something is dragged
  std::vector<std::pair<int, SkPoint>> handles() const;  // the sides a handle moves, its middle
  int handleAt(SkPoint p) const;    // 0 = none
  bool scrollView(const ScrollEvent& e, SkPoint p);      // the wheel as everywhere: scroll and zoom
  void endNudge();                  // the wheel's nudge becomes its undo step now
  void dropNudge() { fNudging = false; }
  void written(const char* label);
  void wake(double now) override;
  void oldSelection() { fFresh = false; }
  int noteAt(SkPoint p) const { return noteIn(fR->notes, p); }  // topmost note under p, -1 = none
  int noteIn(const std::vector<pr::Note>& ns, SkPoint p) const;
  // ---- notes that glide (canvas_glide.cpp): one body at the real pitch, points to drag
  float pitchY(double pitch) const;               // the middle of its row; between two rows for a pitch between them
  double pitchAtY(float y) const;
  struct Part { SkRect r; double v; bool flat; }; // where it rests on a pitch, and its slides in short pieces
  std::vector<Part> partsOf(const pr::Note& n) const;
  SkRect noteBox(const pr::Note& n) const;        // all of it, the glide too
  SkPoint glideDot(const pr::Note& n, int k) const;
  int glideDotAt(SkPoint p, int* note) const;     // the point of a shown glide under p, -1 = none
  bool dotsShown(int note) const;
  int pressedKey = -1;
  bool needFit = false;             // fit on the next paint (the size is known only after layout)
  std::string emptyHint;  // the line an editor without notes shows now
  int notesDrawn = 0, namesDrawn = 0, keyNames = 0, ghostsDrawn = 0, wavesBehind = 0, chordsDrawn = 0, paints = 0, waveDrawn = 0;
  // ---- the lane (canvas_lane.cpp): its names stand in the key column. A click on another name shows that lane, on the lit
  // one closes it; its arrow or a right-click = how it is shown; "" = More, the list of every lane
  struct LaneName { std::string key; SkRect r; };
  std::vector<LaneName> laneNames() const;
  SkRect laneNameRect(const std::string& key) const;
  SkRect velBtn() const;            // the closed lane's name, right of the keys (Ilja, 16 Dec: not over them)
  SkRect viewBtn() const;           // the arrow in the lit name (empty = the lane is closed)
  float laneY(double v) const;
  double laneV(float y) const;
  SkPoint linePoint(int k) const;   // the line pulled across the lane: its start, end and bend
  bool lineOn() const { return fLine.on; }
  // ---- the overview strip and the ruler (canvas_look.cpp)
  SkRect overRect() const;          // empty in a clip
  SkRect overFrame() const;         // the part in view
  SkRect chordRect(int i) const { return i >= 0 && i < (int)fPills.size() ? fPills[(size_t)i] : SkRect::MakeEmpty(); }
  std::pair<double, double> brace() const;  // the clip's part of the notes, clip beats
  SkRect foldCorner() const;
  void showBehind();                // the picked clips' notes come into view
  void drawPickedWaves(SkCanvas* c, const Ctx& x, float gb);
  SkRect waveBtn() const;           // the wave ghost's button (empty in the clip)

  int hitsDrawn = 0;                // hits of the track notes snap to (tests)
  // ---- the moves of the notes (moves_canvas.cpp)
  // the added mouse tools over the notes (mouse_tools.cpp of the arrangement has the rest)
  int moreAt(SkPoint p, uint32_t mods, int button, PianoRoll::Tool& t) const;  // which one a press here has, -1 = none, and its tool here
  void moreHover(SkPoint p, uint32_t mods);
  bool pressAll(const PointerEvent& e, SkPoint p);
  std::string plainHint(SkPoint p) const;
  uint32_t fMoreMods = 0;
  bool fBoxHand = false;            // the Marquee or the Lasso came by a key or a button: the press draws the box, also from on a note
  bool boxShown() const;            // and it would do so now
  bool velocityAt(int hit, uint32_t mods) const;  // these keys on this note = its velocity
  SkRect curveRect() const;         // the speed curve over the notes; empty while its window is closed
  SkPoint curveDot() const;
  bool onCurveDot(SkPoint p) const;

 private:
  void drawBox(SkCanvas* c, const Ctx& x, bool bright);
  void velocityTo(float dy);
  void velocityUp();
  void drawVelocity(SkCanvas* c, const Ctx& x);
  void curveTo(SkPoint p, bool done);
  void drawCurve(SkCanvas* c, const Ctx& x, bool dark);
  bool fOnNote = false;             // G::Vel started on the note with keys, not with the Velocity tool
  void stretchTo(SkPoint p, bool free);
  void stretchUp();
  bool wheelNudge(const ScrollEvent& e, SkPoint p);
  int fHand = 0;
  bool fFresh = false;              // the selected notes were just drawn: no box around a new chord
  bool fNudging = false;
  double fNudgeAt = 0, fScrolledAt = 0;
  SkPoint fNudgePt{0, 0};
  float fNudgeRest = 0;
  void drawHits(SkCanvas* c, float y0, float y1);
  void drawStep(SkCanvas* c, float y0, float y1);
  double gridDrag(double from, double by) const;  // how far a drag by `by` moves what stood at `from`
  double smartDrag(double from, double by, double other);  // Smart: the same with the notes that are not in the hand; other = the held note's other end
  void drawSnapGuide(SkCanvas* c, const Ctx& x);
 public:
  double step() const;            // the grid's step on this canvas, 0 = off
  struct Guide { double at = 0; int a = -1, b = -1; bool on = false; };  // a line at a beat, between two pitches
  Guide guide;
 private:
  bool press(const PointerEvent& e, SkPoint p);
  void drawKeys(SkCanvas* c, const Ctx& x, float gb, class Lit& lit);
  struct NoteInk { SkColor body, edge, lamp, text, onLamp, mute, soft, loud, flag; };  // soft, loud: the fill at velocity 0 and 1
  SkColor fGround = 0xff1e2138;                         // what the notes stand on (set by paint)
  NoteInk noteInk(const Theme& th, bool bright, int of = -1) const;  // of: the clip whose colour; bright: a clip body that reads as light
  NoteInk calmInk(const Theme& th, SkColor color, bool bright) const;  // any colour on this canvas's ground
  struct Lamps {                                        // the selected notes, by where they stand
    std::vector<std::vector<SkRect>> cols;
    bool any = false;
    void add(const SkRect& r);
    int nearest(const SkRect& r, SkRect* out) const;
  };
  void drawNotes(SkCanvas* c, const Ctx& x, float gb, bool bright);
  void meshNote(NoteMesh& m, const SkRect& r, SkColor fill, SkColor edge, SkColor lamp, const SkRect* lamps, int lampsN) const;
  void meshMuted(NoteMesh& m, const SkRect& r, SkColor col) const;
  void meshHatch(NoteMesh& m, const SkRect& r, SkColor col) const;
  void meshGlide(NoteMesh& m, const pr::Note& n, SkColor fill, SkColor edge, SkColor lamp, const SkRect* lamps, int lampsN) const;
  void drawGlideRows(SkCanvas* c, const Ctx& x);        // the rows a glide in hand lands on
  void drawGlideDots(SkCanvas* c, const Ctx& x);
  bool overNote(const pr::Note& n, SkPoint p) const;
  int glidePitch(float y, bool free, double* v) const;  // the row (or, free, the exact pitch) a glide goes to
  bool glideDown(const PointerEvent& e, SkPoint p, int hit);
  void dotTo(SkPoint p, uint32_t mods);
  void bendTo(SkPoint p, uint32_t mods);
  bool joinAt(SkPoint p, double slide);                 // the note in hand is over the next one: they become one
  void glideUp();
  int fDot = -1, fInto = -1, fJoin = -1;
  bool fDotTime = false, fDotGone = false, fDotNew = false, fBent = false, fWasPlaced = false;
  void drawGrid(SkCanvas* c, float y0, float y1, SkColor ink, bool lane);
  void drawRuler(SkCanvas* c, const Ctx& x);
  void drawOverview(SkCanvas* c, const Ctx& x);
  char overAt(SkPoint p) const;
  double overBeat(float px) const;
  void overTo(SkPoint p);
  double fOverGrab = 0;
  char braceAt(SkPoint p) const;
  // the loop, as on the arrangement's ruler (arrange/loop_hand.h)
  LoopSpan loopSpanHere() const;
  int loopHotAt(SkPoint p) const;   // 1 / 2 = its start / end
  LoopHand fLoop;
  LoopGlow fGlow;
  double fGlowT = -1;
  void glowAt(int at);
  void loopOverlay(SkCanvas* c, const Ctx& x);
  void loopMove(SkPoint p, uint32_t mods);
  void loopUp(uint32_t mods);
  void drawLoopEnds(SkCanvas* c, float top, float bottom);  // behind the notes
  void braceDown();
  void braceTo(SkPoint p, bool free);
  void braceUp();
  song::Song::Repeats fRep, fRep0;
  bool fChained = false;
  double fBraceA = 0, fBraceB = 0, fSlotLen = 0;
  bool fBraceLoop = false;                              // the loop stood around the clip when its end was taken
  std::vector<SkRect> fPills;                           // the chord names
  void drawVel(SkCanvas* c, const Ctx& x, bool bright);
  void drawVelBars(SkCanvas* c, const Ctx& x, bool bright);
  void drawLaneNames(SkCanvas* c, const Ctx& x, class Lit& lit);
  bool laneNameDown(const PointerEvent& e, SkPoint p);
  void laneDown(const PointerEvent& e, SkPoint p);
  void laneTo(SkPoint p, bool fine);
  float fLaneX = 0;
  double fLaneV = 0;
  int fLaneAt = -1;                                     // the note that says its value during a drag
  std::vector<int> fRibbon;
  std::vector<int> ribbonHits(SkPoint p) const;
  struct Line {
    bool on = false;
    double b0 = 0, v0 = 0, b1 = 0, v1 = 0, bend = 0;    // bend: how far its middle is off the straight line
    std::string key;
    std::vector<pr::Note> notes;                        // the lane before the line
    pr::CcPts cc;
    std::vector<double> after;                          // and what the line made of it
    double at(double b) const {
      const double t = b1 == b0 ? 0 : (b - b0) / (b1 - b0);
      return v0 + (v1 - v0) * t + 4 * t * (1 - t) * bend;
    }
  } fLine;
  int fLineEnd = -1;                                    // the dot in hand; -1 = a new line
  int lineAt(SkPoint p) const;
  void lineTo(SkPoint p, bool fine);
  void lineUp();
  void dropLine();
  void drawLine(SkCanvas* c, bool light);
  std::vector<double> laneState() const;
  void drawWaveBehind(SkCanvas* c, float gb);
  void drawWaveIn(SkCanvas* c, const SkRect& r, SkColor ink);
  void drawLevelLine(SkCanvas* c, const SkRect& r, double v);
  std::vector<int> velHits(float px) const;
  bool drawClipBack(SkCanvas* c, const Ctx& x);  // in clip: the clip's own body; true = a light one
  void drawClipTop(SkCanvas* c, const Ctx& x);   // in clip: the clip's name strip
  std::vector<int> fChordHeld;
  std::vector<int> fFoldP;
  std::vector<pr::DrumRow> fPadRows;
  bool fPadFit = true;              // the pads fill the height; false = zoomed by hand
  void padCalc();
  void padStretch();
  void drawPadRows(SkCanvas* c, float gb, SkColor line);
  void drawPads(SkCanvas* c, const Ctx& x, float gb, SkColor ink);
  std::array<int, 128> fFoldRow{};
  PianoRoll* fR;
  enum class G { None, LaneH, DockH, Cc, Press, Slide, Move, ResizeR, ResizeL, Box, Paint, Erase, Vel, VelLane, Pan, Key, KeyZoom, Slice, Zoom, Listen, Mute, Over, OverL, OverR, BraceL, BraceR, Loop, Line, Ribbon, Stretch, Dot, Bend, Speed } fG = G::None;
  SkPoint fP0{0, 0};
  double fB0 = 0;
  int fPitch0 = 0, fIdx = -1, fLastPitch = -1;
  bool fMoved = false, fCopy = false, fRight = false;
  std::vector<pr::Note> fBase;
  std::vector<char> fSel0;
  SkRect fBox = SkRect::MakeEmpty();
  LinePos fPlay;
  double fPlayB = 0;                // the playhead's clip beat
  bool fPlayOn = false;             // it has moved since the roll opened
  void stampAt(double beat, int pitch, bool paint);
  void eraseAt(SkPoint p);
  void muteAt(SkPoint p);
  void listenAt(SkPoint p);
  void drawToolMarks(SkCanvas* c, const Ctx& x);  // the Slice line with its cuts, the Listen line
  float maxY() const { return std::max(0.f, float(rows()) * rowH - (gridBottom() - foot - padFoot() - RUL)); }
  SkPoint fP1{0, 0};            // the Slice line's end; KeyZoom: the last point
  bool fFlip = false;           // Slice: Alt is held; Zoom: Alt = out
  bool fToggled = false, fWasSel = false, fPlaced = false;
  bool fBoxSel = false;         // the box was started by the Select tool (its options apply)
  int fMuteTo = -1;
  float fH0 = 0;                // LaneH, DockH: the height at the press
  std::pair<double, double> fCcLast;
  void drawCc(SkCanvas* c, const Ctx& x);
  void drawMarks(SkCanvas* c, const pr::Note& n, const SkRect& r, SkColor ink);
  float fListenX = -1;
  double fPaintEnd = -1;
  std::vector<double> fPress;  // the pressure being drawn (33 samples)
  float fPressT = -1, fPressV = 0;
};

// the step grid of a step sequencer clip (the page's FTSQ editor): rows x steps, click to set / clear, drag a step up or
// down for its level, right-click a step for accent, slide, chance and ratchet
class StepGrid : public View {
 public:
  explicit StepGrid(PianoRoll* r);
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void sync();
  static constexpr float LW = 112, RH = 22, TOP = 34;
  SkRect cellRect(int row, int step) const;
  bool cellAt(SkPoint p, int& row, int& step) const;
  int playStep = -1;

 private:
  PianoRoll* fR;
  int fRow = -1, fStep = -1;
  float fY0 = 0;
  double fLv0 = 0;
  bool fMoved = false, fAdded = false;
  std::vector<Button*> fN, fRes;
};

// the arrangement's chord lane row (S.chords, under the ruler): chord names on the song's time; right-click to add,
// change or remove chords; a click plays the chord on the selected track
class ArrChordRow : public View {
 public:
  explicit ArrChordRow(ArrangeScreen* s) : fS(s) { cursor = Cursor::Point; height(22); clips = true; scrolls = 1; outset = 0; }
  void paint(SkCanvas* c, const Ctx& x) override;
  // drag a chord to move it, its edges to resize it, empty space to draw one; double-click = pick or add, right-click = menu.
  // Alt or Shift = no snap. With the row in focus: Delete, left / right to the next chord, 1 to 7 = that chord of the key.
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool key(const KeyEvent& e) override;
  bool canFocus() const override { return true; }
  int chordsDrawn = 0;

 private:
  ArrangeScreen* fS;
  char part(const pr::Lane& l, float x, int& i) const;  // 'l' 'r' edge, 'c' chord, 0 beside
  void sound(bool on);
  std::vector<int> fHeld;
  std::string fHeldTrack;
  char fMode = 0;             // 'n' draw a new one, 'c' move, 'l' 'r' resize
  bool fMoved = false;
  int fIdx = -1;
  float fX0 = 0;
  double fA = 0, fGrab = 0;
  pr::Lane fBase, fShow;      // the lane at the press, and as it looks during the drag (written on release)
  pr::LaneChord fNew;
};

// the Quantize panel (a non-modal layer); returns the layer
View* openQuantizeWindow(PianoRoll* r, const SkRect& by);
View* openQuantizeSheet(PianoRoll* r, const SkRect& by);  // the short version, under `by`

}  // namespace fn::ui
