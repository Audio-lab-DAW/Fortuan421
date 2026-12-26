// Fortuan Native (task NUI stage 6): the open song as the arrangement screen reads it.
// The song itself stays the stage 2 model's immutable value (fm::Value, native/model/); this file keeps a small typed
// copy of what the arrangement draws (tracks, clips, notes, sections, peaks), rebuilt from that value after each change.
// Changes stage 6 makes (mute, solo, tempo, loop) go into the value, so the engine's scene and a later save see them.
#pragma once
#include <limits>
#include <cmath>
#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <memory>
#include <algorithm>
#include <string>
#include <unordered_map>
#include <vector>

#include "../../dsp/al_peaks.h"
#include "include/core/SkColor.h"
#include "pf421.h"
#include "song/groove.h"
#include "song/part_macros.h"
#include "song/tempo.h"
#include "../../model/store.h"  // by its place: on Windows a file of frame/ would find frame/store.h
#include "value.h"

namespace al { struct RandPt; }
namespace fn::song {
struct RoomTest;  // song/engine.h

struct Note {
  float s = 0, l = 0, v = 1;  // beats from the clip's start (after its offset), length in beats, velocity 0..1
  uint8_t p = 60;
  float g = 0;  // how far the clip's groove moved it, beats
};

// an automation / envelope point: beat (song beats for lanes, clip beats for clip envelopes), value 0..1, bend
struct Pt {
  double b = 0, v = 0, c = 0;
  fm::Value raw;  // the point as read (its other keys travel through edits)
  std::string s;  // segment shape (song/shape.h): "" = bent by c; h sc st sn pu
  bool edge = false;  // worked out where a clip envelope is cut (song/env_layers.h), not a dot of the song
  double r = 0;       // its random range: every pass of the song picks a value between v - r and v + r (song/auto_random.h)
  bool tie = false;   // worked out: it stands for the dot before it and shares its pick
};

// a lane's trim: one amount for the whole line and dots that bend it (song/auto_trim.h)
struct AutoTrim {
  double level = 0;       // the fader in the lane's header
  std::vector<Pt> dots;   // v = the amount on top of the fader; between two dots the way is round
  std::vector<Pt> base;   // the lane without its trim
  bool none() const { return level == 0 && dots.empty(); }
  double at(double beat) const;   // the fader and the dots together
};

// one layer of a clip envelope, and one visible piece of an envelope lane (song/env_layers.h)
struct EnvLayer {
  std::string id;
  double z = 1;
  bool win = false;    // its own window s..e (clip beats); false = the whole clip
  double s = 0, e = 0;
  std::vector<Pt> pts;  // all its dots, hidden ones too (clip beats)
};
struct EnvPiece {
  int clip = -1;       // the track's clip it belongs to
  std::string layer;
  double as = 0, ae = 0;  // song beats
  bool whole = false;  // it shows the layer's whole window
  std::vector<Pt> pts;    // clip beats, with edge dots at cuts
};

// a warp marker: s = seconds into the audio, b = beats from the clip's audio start
struct WarpPt {
  double s = 0, b = 0;
  double o = std::numeric_limits<double>::quiet_NaN();  // where it was before Quantize moved it (NaN = Quantize did not)
  bool hit = false;                                      // made by Find Hit Markers: Sensitivity takes it away again
  double base() const { return std::isnan(o) ? b : o; }
};

struct Clip {
  std::string id, name, buf;  // buf = the audio clip's buffer id ("" for MIDI)
  std::string note;           // a note to oneself (c.note): the clip's own, not shared with its linked copies
  double start = 0, len = 4, off = 0, dur = 0, gain = 0;
  double fi = 0, fo = 0;       // fade in / out, beats (audio clips)
  int ef = 0;                  // short fades where it cuts into its recording (c.ef): 1, and 2 = at the recording's own ends too
  double fic = 0, foc = 0;     // fade curves (-1..1, exponent 4^-v) and S shapes (task NGP clipfx: played by the engine)
  bool fis = false, fos = false;
  std::string rg;              // repeat chain id (corner-notch / Logic-edge repeats: one clip made of repeats)
  double rgL = 0;              // the chain's repeat length
  int chain = -1, repI = 0, repN = 0;  // repeats of one rg that touch end to start: which chain of the song (-1 = none), the place in it, how many
  std::string link;            // linked copies share this id (c.link); the arrangement shows a chain mark
  bool mute = false, midi = false;
  std::vector<Note> notes;
  int lo = 127, hi = 0;  // the notes' pitch range
  std::unordered_map<std::string, std::vector<Pt>> env;  // clip envelopes by key (vol pan cut res, e:<param>): visible dots
  std::unordered_map<std::string, std::vector<EnvLayer>> envL;  // their layers, what the song keeps (song/env_layers.h)
  std::unordered_map<std::string, bool> envOff;          // bypassed envelopes
  std::unordered_map<std::string, double> envLoop;       // docked loops: an envelope's own length in beats (song/env_loop.cpp)
  bool warpOn = false;
  std::string warpMode, warpQ;  // warpQ: Complex quality, "l" light, "" normal, "h" high
  std::vector<WarpPt> warp;
  double warpSens = -1;    // the Sensitivity its hit markers were found with
  double warpGrid = 0, warpAmount = 1;  // the warp view's Quantize: its grid in beats (0 = off) and how far it pulls
  std::shared_ptr<const Groove> groove;           // its groove (song/groove.h), null = none
  GrooveSet grooveSet;     // how far it goes
  std::string wg;          // warped together with the clips of the same id (song/warp_group.cpp)
  double wgO = 0;          // the second of its recording that lies on the group's second 0
  bool wgRef = false;      // the reference: only its hits count
  bool linked = false;     // shares its content with another clip (c.link)
  bool rev = false;        // plays backwards (c.cd.rev)
  bool pitchEdit = false;  // has a Pitch Editor (c.cd.pe)
  double early = 0;        // recorded with sound from before Record: this many seconds at its recording's start (c.early, files/early.cpp)
  std::string tie;         // tied with the clips of the same id (c.tie): picked, moved, copied and deleted together (song/clip_hold.cpp)
  bool tied = false;       // there are others with this tie in the song
  bool lock = false;       // locked by the user (c.lock)
  bool held = false;       // locked, or tied to a clip that is: nothing moves, trims, cuts or deletes it
  double cut = 0;          // launcher copies only: beats cut off the front (a render of the clip starts that much later)
};

// one automation lane under a track: a clip-envelope key (vol, pan, cut, res) or a parameter lane "p:<id>"
struct Lane {
  std::string key, label;
  bool param = false, off = false;
  bool liveOnly = false;  // "p:live|<id>": Live automation, the parts' own lines (song/part_macros.h)
  int take = -1;  // >= 0: a take lane ("tk:<k>", task RECB), not automation
};

// an archived track (or a group with its members) or automation, in S.arch
struct ArchEntry {
  std::string id, kind, label;  // kind "tracks" | "auto"
  int count = 0;
};

struct Fx {  // one effect slot (the page's t.fx[i]: {id, type, on, p})
  std::string id, type;
  bool on = true;
};

// How a pan carries a place along: to the right it closes the gap to the right speaker, to the left the one to the left
// (the engine's law, dsp/al_mix.h panSide). panBack: the pan that carries `at` to `to`; sideBack: the place that `pan`
// carries to `to`, `was` when the pan stands at an end and every place lands there.
inline double panSide(double at, double pan) { return pan > 0 ? at + pan * (1 - at) : at + pan * (1 + at); }
inline double panBack(double at, double to) {
  const double room = to > at ? 1 - at : 1 + at;
  return room < 1e-6 ? 0 : std::clamp((to - at) / room, -1.0, 1.0);
}
inline double sideBack(double to, double pan, double was) {
  const double k = pan > 0 ? 1 - pan : 1 + pan;
  return k < 1e-3 ? was : std::clamp((to - pan) / k, -1.0, 1.0);
}

struct Track {
  std::string id, name, kind, grp;
  std::string out;                                      // "" = its group or the master, "master", or a track id
  std::string mxv;                                      // the Mixer picture of its own (t.mxv, the old app's names: wave, meter, spec, sgram, stereo, fun; field), "" = the Mixer's
  std::string vca;                                      // the VCA it belongs to (t.vca), "" = none
  std::string note;                                     // a note on its Mixer channel (t.note), "" = none
  std::vector<std::pair<std::string, double>> sends;    // return id -> level 0..1 (t.sends)
  std::vector<std::string> sendPre;                     // returns whose send is taken before the fader (t.sendPre)
  std::vector<Fx> fx;
  float mxw = 0;                                        // the Mixer strip's own width (t.mxw), 0 = the Mixer's width
  SkColor color = 0xff7a8bff;
  int depth = 0;  // how many groups it sits in
  bool mute = false, solo = false, bus = false, group = false, fold = false;
  bool hidden = false;  // inside a folded group
  bool frozen = false;  // task RST-A: plays its recording (t.frz keeps the clips and effects it was made from)
  fm::Value hczd;       // task RST-A: this track's own moves in the header layout (arrange/hdr_layout.h), null = none
  std::vector<Lane> lanes;
  std::vector<std::string> versions;                    // t.tv: the versions' own names ("" = none), empty = the track has just one
  int version = 0;                                      // the one that plays (song/track_versions.cpp)
  bool read = true;                                     // off: the track's lanes and envelopes are kept, not played
  bool clipWrite = false;                               // volume and pan moves go into the playing clip's envelopes
  bool autoArm = false;                                 // the header's pencil: moves are written on this track while playing
  double vol = 0.8, pan = 0;
  bool split = false;                                   // split stereo pan: the left and the right channel have a place each,
  double panL = -1, panR = 1;                           // -1 left .. 1 right, and pan moves both (song/split_pan.cpp)
  double panMid() const { return split ? panSide((panL + panR) / 2, pan) : pan; }  // where the sound sits as a whole
  double panFor(double mid) const { return split ? panBack((panL + panR) / 2, mid) : mid; }  // the pan that puts it there
  std::vector<Clip> clips;
  std::unordered_map<std::string, std::vector<EnvPiece>> envP;  // the clip envelope lanes' visible pieces, by key, in time order
};

// "Make the tempo follow this clip": the beats in it, in seconds of the song as it is now
struct FollowAsk {
  std::vector<std::string> stay;  // the clips that keep sounding as they do (the clip itself, recordings made with it)
  std::vector<double> beats;
  int one = 0;        // which of them is beat 1 of a bar
  double unit = 1;    // how long one is, in quarter notes (1.5 in 6/8)
  bool bars = false;  // the tempo changes on bar lines only
};
struct FollowPlan {
  bool ok = false;
  std::vector<TempoPt> tempo;  // [0] = the first tempo
  double first = 0, one = 0;   // the song beats of the first beat and of beat 1
  double shift = 0;            // how much later the staying clips are, in seconds
  double slow = 0, fast = 0, average = 0;
};

struct Section {
  std::string name, mix;  // mix: the snapshot it plays with (song/section_mix.h), "" = the song's own mix
  double start = 0, len = 4;
  SkColor color = 0xff4cc9f0;
  // Live plays the sections as parts (song/parts.cpp, song/live_play.h; docs/native-ui/live-engine.md)
  std::string id;
  bool side = false;      // it stands beside the song, behind its end: only Live plays it, no export has it
  int times = 0;          // Live plays it this often and goes on to the next part; 0 = round and round until another takes over
  bool thenStop = false;  // after `times`: stop instead of the next part
  double glide = 0;       // beats over which the values it brings along move there when it takes over
};

// Cut and Copy time: the parts of sections and chords, and the markers, of that time (beats from its start)
struct TimeMarks {
  double len = 0;
  std::vector<fm::Value> sections, chords, markers, loops;
};

// a named place in the song (S.markers, task W1-C)
struct Marker {
  std::string id, name;
  double b = 0;
  SkColor color = 0xfffacc15;
};
// a loop kept by name (S.loops, song/kept_loops.cpp): a place to come back to, whatever sections lie under it
struct KeptLoop {
  std::string id, name;
  double a = 0, b = 0;
};
const std::vector<SkColor>& sectionColors();  // the colours offered for sections and markers
struct TimeSeg;                               // song/arrange_time.h
struct RangeSel;                              // song/arrange_range.h
struct RangeData;
struct MixPlan;                               // song/section_mix.h
struct Knob;                                  // song/knobs.h
struct RangeStretch;
struct RangeShape;
struct RangeHold;
struct RangeWork;

// a waveform overview: N min/max pairs over the whole buffer (the .421's peaks/<id>.pk, or made from decoded audio)
struct Peaks {
  std::vector<int16_t> mm;  // 2N: min, max (value = sample * 32767)
  double frames = 0, sr = 48000;
  std::vector<uint8_t> tone;  // one per bin: 0 = all low .. 255 = all high (measured after opening, not saved; empty = not yet)
  int n() const { return (int)mm.size() / 2; }
  // the same waveform at every zoom, made from the decoded audio (not in the file); empty when the audio could not be read
  std::shared_ptr<const al::dsp::PeakLevels> levels;
};
// levels, and the overview of n pairs unless p already has one from the file
void peaksFrom(const std::vector<float>& L, const std::vector<float>& R, double sr, Peaks& p, int n = 2000);
// where the sound of each of n bins sits between low (under 250 Hz), mid and high (over 2.5 kHz)
std::vector<uint8_t> toneOf(const std::vector<float>& L, const std::vector<float>& R, double sr, int n, const std::atomic<bool>* stop = nullptr);

// Audio a song file carries (a .421's audio/ parts), decoded to float on demand.
struct Audio {
  std::string id, part, enc;
  double sr = 48000;
  int ch = 1;
  int64_t len = 0;
};

// The clip launcher (S.ses, task FT-F8): scenes down, tracks across, slots hold normal clips (start 0, len = loop length).
// One set of slots for the Clips view, the Push and the launch pads: each of them shows every scene. A scene made
// by docking a clip is a "dock" scene (sc.dock, or named "Dock N" in older songs): its clips start and stop with a click.
struct SesScene {
  std::string id, name;
  bool keep = false;  // sc.keep: launching the scene lets tracks without a clip in it play on
  bool dock = false;
};
// a slot clip with its launch options (the page's CLV keys c.pm, c.lg, c.q, c.fa)
struct SlotClip : Clip {
  std::string press;            // "re" Trigger, "tog" Toggle, "hold" Gate; "" = Trigger in the grid, Toggle for a docked loop
  std::string takeOver;         // "" Continue (keeps the place in the loop it replaces), "start" From start, "sync" Synced
  double q = kGlobalQ;          // its own launch quantise
  std::string then, orThen;     // follow action (next prev rand other again stop) and the one taken when the chance misses
  int loops = 1;                // played this often before the follow action
  double chance = 100;          // of the first action, percent
  static constexpr double kGlobalQ = -99;
};
struct Session {
  std::vector<SesScene> scenes;
  std::unordered_map<std::string, std::unordered_map<std::string, SlotClip>> slots;  // track id -> scene id -> clip
  double q = 1;  // launch quantise: 0 now, -1 one beat, 1 / 2 / 4 bars
  const SlotClip* slot(const std::string& track, const std::string& scene) const {
    auto a = slots.find(track);
    if (a == slots.end()) return nullptr;
    auto b = a->second.find(scene);
    return b == a->second.end() ? nullptr : &b->second;
  }
  static bool isDock(const SesScene& s) { return s.dock; }
  std::vector<int> order() const {  // the rows everyone shows: the scenes, then the docked loops
    std::vector<int> r;
    for (int d = 0; d < 2; ++d) for (size_t i = 0; i < scenes.size(); ++i) if (scenes[i].dock == (d == 1)) r.push_back((int)i);
    return r;
  }
  int row(const std::string& scene) const { const auto o = order(); for (size_t i = 0; i < o.size(); ++i) if (scenes[o[i]].id == scene) return (int)i; return -1; }
  bool any() const { return !slots.empty(); }
  bool dockScene(const std::string& id) const { for (auto& s : scenes) if (s.id == id) return isDock(s); return false; }
  std::string pressOf(const std::string& track, const std::string& scene) const {  // what a click on the slot does
    const SlotClip* c = slot(track, scene);
    return c && !c->press.empty() ? c->press : dockScene(scene) ? "tog" : "re";
  }
  bool anyDock() const { for (auto& s : scenes) if (isDock(s)) return true; return false; }
};

// one Live page: a looping mini arrangement with its own clips
struct LivePage {
  std::string id, name;
  int bars = 8;
  std::string title() const { return name.empty() ? id : name; }
};

// one stashed clip: kept out of the song, never played with it (the Browser's Stash tab)
struct Parked {
  std::string id, track;        // track = where it came from (its colour, and what plays it when you listen)
  double at = 0;                // the beat it stood at
  bool home = false;            // `at` is known (clips parked by older versions have none)
  Clip clip;                    // with repeats: one whole repeat
  double span = 0, times = 1;   // its length in the song with its repeats, and how many repeats that is
};

class Song {
 public:
  Song();
  bool open(const std::string& path, std::string& err);
  bool openValue(const fm::Value& song, const std::string& name);  // a song value (tests, templates)
  bool empty() const { return tracks.empty(); }

  std::string path, name;
  std::string keepId;  // this open song's file in the autosave folder (core/song_keep.cpp), "" = none yet
  uint64_t keepSeq = 0;  // the state that file holds
  uint64_t otherEdits = 0;  // changes that are no step of the store (a new name, a view value): they are kept too
  uint64_t versionSeq = ~0ull;  // the state the Time Machine kept last (core/song_versions.cpp), ~0 = none since the song opened
  bool versionsRead = false;    // the versions in the song's file are in the Time Machine's list
  void setUnsaved() { fSavedSeq = ~(uint64_t)0; fSavedRoot = fm::Value(); ++otherEdits; }  // it holds work no file has yet (a kept or imported song), until it is saved
  double bpm = 120, endBeat = 64;
  double allEnd = 64;         // endBeat, or the end of the last part beside the song
  double sideFrom = kNoSide;  // where the parts beside the song begin (kNoSide: there are none)
  static constexpr double kNoSide = 1e12;
  bool playSides = false;     // Live is on: the engine gets the parts beside the song too (never an export)
  bool loopOn = false;
  double loopA = 0, loopB = 16;
  // task RST-A: tempo changes, time signatures, the part playback jumps over (none: skipB <= skipA)
  TempoMap tempo;
  SigMap sigs;
  double barBeats(double beat = 0) const { return sigs.at(beat).barLen(); }  // how long a bar is there
  double skipA = 0, skipB = 0;
  bool setTempoMap(const std::vector<TempoPt>& L, bool live, const char* label = "Tempo change");  // [0] = the first tempo
  // ---- song/tempo_follow.cpp: the tempo follows a recording, a second voice goes onto the lead (docs/native-ui/tempo-lineup.md)
  FollowPlan followPlan(const FollowAsk& q) const;  // what followClip would write
  bool followClip(const FollowAsk& q);              // one undo step: the tempo map, and the clips that keep their seconds
  // ties = (second of the song where a word is, where the lead has it), rising; amount 0..1; `was` = the clip before any of it
  fm::Value linedUp(const fm::Value& was, const std::vector<std::pair<double, double>>& ties, double amount) const;
  struct LineUp { std::string id; fm::Value was; std::vector<std::pair<double, double>> ties; };
  bool lineUpClips(const std::vector<LineUp>& list, double amount);  // one undo step (after amendNext() part of the newest)
  std::vector<std::pair<double, double>> recordingLine(const std::string& id) const;  // (second of its recording, second of the song)
  double recordingLength(const Clip& c) const;      // seconds, 0 = not known
  bool setSigMap(const std::vector<SigPt>& L, bool live, const char* label = "Time signature");
  bool addSig(double beat, int n, int d);  // from the bar line nearest to the beat
  bool setSkip(double a, double b);        // b <= a: nothing is skipped
  std::vector<Track> tracks;
  std::vector<Section> sections;  // same order as S.sections
  std::vector<Marker> markers;
  std::vector<KeptLoop> loops;    // by their start
  std::string masterMxv;  // S.mxvM: the Master's picture, "" = none
  double masterDb = 0;   // S.master, -60 (off) .. +6
  std::vector<Fx> masterFx;  // S.mfx
  std::unordered_map<std::string, Peaks> peaks;  // by buffer id
  std::unordered_map<std::string, Audio> audio;  // by buffer id
  uint32_t pass = 0;  // which pass of the song plays now (Engine::pass), 0 while it stands: what random dots picked
  std::unordered_map<std::string, std::vector<Pt>> pauto;  // parameter lanes by id ("t:<track>:vol", ...)
  std::unordered_map<std::string, AutoTrim> trims;               // S.pautoT: the lanes that have a trim, as kept (song/auto_trim.h)
  std::unordered_map<std::string, std::string> pautoL;     // their labels
  std::vector<ArchEntry> arch;
  Session ses;
  std::vector<LivePage> livePages{{"A", "", 8}};  // the Live pages (S.live), never empty
  int liveCur = 0;
  std::unordered_map<std::string, std::vector<Clip>> livePageClips;  // the current page's clips by track, while it is not shown
  bool liveOn = false;                           // the tracks hold the Live page's clips, the song's wait
  std::vector<Parked> shelf;                     // the Stash (S.shelf)
  uint64_t version = 0;                          // grows with every change (screens compare it)
  const std::string& fileBytes() const { return fFile.bytes; }

  // ---- the edit history (stage 7): every change is one undo step in the stage 2 store
  fm::Store& store() { return fStore; }
  bool undo() { return fStore.undo(); }
  bool redo() { return fStore.redo(); }
  bool canUndo() const { return fStore.canUndo(); }
  bool canRedo() const { return fStore.canRedo(); }
  std::string undoLabel() const { return fStore.canUndo() ? fStore.undoSteps().back().label : ""; }
  std::string redoLabel() const { return fStore.canRedo() ? fStore.redoSteps().back().label : ""; }
  // undone (or redone) back to the saved state counts as saved: the store gives back the very same root
  bool dirty() const { return fViewDirty || (fStore.seq() != fSavedSeq && !(fSavedRoot.isObj() && fSavedRoot.sameNode(fStore.root()))); }
  // things the song keeps that are no edit (the devices floating over the arrangement): saved with it, never in the undo history
  long plugsOpened() const { return (long)fOpenNo; }  // another number for every opened song
  fm::Value viewValue(const char* key) const { return fFile.view.get(key); }
  void setViewValue(const char* key, fm::Value v, bool unsaved = true);  // unsaved false: goes along with the next save, asks for none
  // ---- the settings of the song's VST3 plug-ins (song/plugs.cpp), by the plug-in's key; they are no undo steps
  std::string plugState(const std::string& key) const;                  // base64, "" = as the plug-in starts
  bool setPlugState(const std::string& key, const std::string& state, bool byItself = false);  // false = it is that already
  // (byItself: the plug-in changed it while it loaded; the song takes it and stays saved if it was)
  fm::Value plugBases(const std::string& key) const { return fFile.view.get("plugs").get(key).get("b"); }  // {"p7": 0.5}: where the knobs stand that a modulator moves
  void setPlugBases(const std::string& key, const std::map<std::string, double>& b);
  double plugZoom(const std::string& key) const;           // the size of its window, 0 = never changed
  bool plugShut(const std::string& key) const;             // its window was closed by hand: it does not open by itself
  void setPlugShut(const std::string& key, bool shut);
  int plugOn(const std::string& key) const;                // the device of that plug-in: 1 on, 0 off, -1 not on a track
  void setPlugOn(const std::string& key, bool on);         // (its window's on/off switch)
  void setPlugZoom(const std::string& key, double z);
  bool knowsPlug(const std::string& key) const { return fPlugKeys.count(key) > 0; }  // a plug-in of this song, or of its undo steps
  fm::Value withPlugStates(const fm::Value& v) const;                    // a song value or a device that leaves this song
  uint64_t plugEdits = 0;                                               // grows when settings changed
  uint64_t keepMark() const { return fStore.seq() + plugEdits + otherEdits; }  // another number = something to keep (autosave)
  static std::function<void(const std::string& key)> plugCopied;         // a plug-in was duplicated: its settings are wanted now
  static std::function<void(const Song&)> beforeWrite;                  // a file of this song is about to be made
  // writes the song as a .421 (an .audiolab is saved as a .421 beside it); path "" = where it came from
  bool save(const std::string& path, std::string& err);
  static bool undoInFile;  // Settings > Project: the undo history goes into the song file, this many steps of it
  static int undoKeep;
  bool saveCopy(const std::string& path, std::string& err, bool history = true) const;  // the same file, but the song stays where and as it is (autosave)
  bool saveCopyOf(const fm::Value& song, const std::string& path, std::string& err, bool history = false) const;  // another state of this song, with its sounds
  void restore(const fm::Value& song, const std::string& label) { commitRoot(song, label.c_str()); }  // one undo step
  static std::function<void(const std::string& path)> beforeSave;  // the file is about to be written over (backups)
  static std::function<void(const Song&)> afterSave;
  // The Time Machine's versions in the song file: the app puts them into `h` (saving = the song's own file, not a copy).
  // True = some came from outside this song's memory, so the file is read again afterwards.
  static std::function<bool(const Song&, bool saving, fm::pf::History& h)> versionsForFile;
  std::vector<fm::pf::History::Version> fileVersions() const;            // the ones in the file as it was read
  bool versionInFile(const std::string& id) const;
  bool versionSong(const std::string& id, fm::Value& song) const;           // from memory, else from the file
  void holdVersion(const std::string& id, const fm::Value& song) { fVersions[id] = song; }  // until it is in the file
  bool holdsVersion(const std::string& id) const { return fVersions.count(id) > 0; }
  // the engine's automation list as JSON text: the lanes and the modulators of every knob (song/knobs.h). only: a stem export's
  // tracks (sceneJsonOnly); held, heldV: the knob in the hand while its lane is written, along: the others of the same pull; pids: which knobs are in the list;
  // live: with the fair matches, for what plays
  // silent: the volume knobs left out because their track is not heard (a lane must not open a muted track)
  struct AutoArgs { std::vector<std::string> only; std::string held; double heldV = 0; std::map<std::string, double> along; std::vector<std::string>* pids = nullptr; bool live = false; std::vector<std::string>* silent = nullptr; bool sections = true; const PartsAuto* parts = nullptr; };  // sections false: without the sections' mixes; parts: Live is on, what its parts bring lies over the lanes
  std::string autoListJson() const { return autoListJson(AutoArgs()); }
  std::string autoListJson(const AutoArgs& a) const;
  double liveGain(int track) const;
  bool audible(int track, bool anySolo) const;  // heard with these Mute / Solo buttons (the scene's law; anySolo: a track is soloed)
  std::vector<char> heard() const;              // audible() of every track
  // every track's level as the engine plays it (the scene's "vol": its fader times its VCA and fair match, 0 while it is silent)
  std::vector<double> liveVols() const;
  // Mute / Solo changed: the levels that differ from `was` (liveVols before), as a list for Engine::params; "" = none
  std::string levelParams(const std::vector<double>& was) const;
  // sends at 0 that a lane or a modulator opens: they need their connection in the engine's scene
  std::vector<std::string> sendLinks() const;  // (and the tracks' own Gains and Widths that have a device in the scene)
  // ---- arrangement edits (stage 7). Each is one undo step; live = part of a drag (one step from press to release,
  // the caller passes absolute values computed from the press and calls endGesture() on release)
  struct ClipMove { std::string id; double start = 0; int track = -1; };
  bool moveClips(const std::vector<ClipMove>& m, bool copy, bool live, std::vector<std::string>* newIds = nullptr);
  bool setClipEdges(const std::string& id, double start, double len, bool live);  // resize; the left edge moves the offset
  fm::Value edged(fm::Value c, double start, double len, bool keepEnd = false) const;  // the same for a clip value; keepEnd: a left edge that stops at the recording's start
  struct Repeats {
    int track = -1;
    double a = 0, b = 0;          // where the chain is now
    double p = 0, l = 4, o = 0;   // one repeat's start, its length, its content offset
    double fi = 0, fo = 0;
    fm::Value tmpl;
    std::string rg, link;
    std::vector<std::string> ids; // in time order; reused, so a repeat keeps its id
    int n = 1;
  };
  // ---- one amount for several clips (song/clip_group.cpp): `was` = the clips as they were when the drag began, each stops at its
  // own limit. A repeated clip counts as one: its first repeat fades in, its last one out, all get the gain and the new length
  struct Group {
    std::vector<std::pair<std::string, fm::Value>> was, reps;  // the clips without repeats · every repeat of the others
    struct Chain { Repeats from, now; };
    std::vector<Chain> chains;
    std::set<std::string> in, out, bodies;               // who fades in, who fades out, who gets the gain
    size_t size() const { return was.size() + chains.size(); }
  };
  bool openGroup(const std::vector<std::string>& ids, const std::string& pressed, Group& g) const;  // locked ones stay out; false = fewer than two
  bool groupEdges(Group& g, double d, bool left, bool live);
  bool groupFades(const Group& g, double d, bool in, bool live);   // d beats longer
  bool groupCurve(const Group& g, double d, bool in, bool live);
  bool groupGain(const Group& g, double d, bool live);             // d dB louder
  bool eachWas(const Group& g, const std::set<std::string>* who, const char* label, bool live, const std::function<fm::Value(const fm::Value&)>& f);
  // ---- a crossfade over the border of two audio clips (song/blend.cpp): a ends where b begins, or they overlap by it already
  struct Blend {
    std::string a, b;
    fm::Value was[2];
    double at = 0, w = 0;                 // the middle, and how many beats they overlap
    double lo = 0, hi = 0, before = 0, after = 0;  // how far b can start and a can end · where a's own fade in ends, b's fade out begins
  };
  static bool blends(const Clip& a, const Clip& b);                    // b follows a on one track: they touch, or share a crossfade
  bool openBlend(const std::string& a, const std::string& b, Blend& x) const;  // false: they don't touch, or one is locked or MIDI
  bool setBlend(const Blend& x, double at, double left, double right, bool live);  // from at - left to at + right; 0 and 0 = none
  bool blendCurve(const Blend& x, double curve, bool live);
  // repeats, as the page's crpStart / crpLay: openRepeats reads a clip (or the chain it is in), layRepeats fills a..b with whole
  // and cut repeats, in step with where they were; what was opened stays the template for the whole drag
  bool openRepeats(const std::string& id, Repeats& r) const;
  bool layRepeats(Repeats& r, double a, double b, bool live, const char* name = "Repeat clip");
  // every repeat of the chain gets `len` beats, their number stays; from = the chain when the drag began, r = the same, for its
  // clips' ids. left: the end stays where it is and the content starts later or earlier
  bool resizeRepeats(const Repeats& from, Repeats& r, double len, bool left, bool live);
  // ---- the clips longer or shorter with what is in them (song/stretch.cpp): `was` = as they were, `from` = the same, ready to
  // be stretched (audio with its warp on), from beat a to b. fresh = the audio clips that had no warp mode yet
  struct Stretch {
    std::vector<std::pair<std::string, fm::Value>> was, from;
    std::vector<std::string> fresh;
    double a = 0, b = 0, least = 1 / 64.0, most = 64;
  };
  bool openStretch(const std::vector<std::string>& ids, Stretch& s, bool chains = true) const;  // with all repeats of each; false = nothing to stretch
  double stretchBy(const Stretch& s, double k, bool left) const;            // k within what these clips allow
  std::map<std::string, fm::Value> stretchedClips(const Stretch& s, double k, bool left) const;  // by id, k as stretchBy gave it
  bool stretchClips(const Stretch& s, double k, bool left, bool live);      // k times as long as in `was`; left: their end stays
  // ---- what is in the clips moves, the clips stay (Shift+Alt-drag, as in Live). from = the clips that have room for it, least
  // and most = how far (beats, + = later): audio stays within its recording, notes go as far as you like
  struct Slip {
    std::vector<std::pair<std::string, fm::Value>> from, was;
    double least = -1e9, most = 1e9;
  };
  bool openSlip(const std::vector<std::string>& ids, Slip& s, bool chains = true) const;  // chains: with all repeats of each; false = nothing has room
  bool slipClips(const Slip& s, double d, bool live);                                    // d beats from where it was in `was`
  // ---- rotate (song/rotate.cpp): what leaves a clip on one side comes back on the other. `was` = the clips at the press, with all
  // repeats of each. Notes turn in the song while the hand moves; a recording is put together anew when it lets go (turnSound)
  struct Turn {
    struct Part { std::string id; fm::Value was; double a = 0, len = 0; bool midi = false; };  // a, len: the beats that go round, in the clip's content
    std::vector<Part> parts;
    std::string why;  // a clip that can't: the reason
  };
  bool openTurn(const std::vector<std::string>& ids, Turn& t) const;
  bool turnNotes(const Turn& t, double d, bool live);
  // read = a recording's samples; false = nothing to do, or it can't be read (err)
  using ReadSound = std::function<bool(const std::string& buf, std::vector<float>& L, std::vector<float>& R, double& sr)>;
  bool turnSound(const Turn& t, double d, const ReadSound& read, std::string& err);
  // ---- tied and locked clips (song/clip_hold.cpp)
  bool tieClips(const std::vector<std::string>& ids);    // two or more clips: one group; false = they are one already
  bool untieClips(const std::vector<std::string>& ids);
  std::vector<std::string> tiedTo(const std::string& id) const;  // the clip with all it is tied to, and their repeats
  bool lockClips(const std::vector<std::string>& ids, bool on);
  bool held(const std::string& id) const;
  std::vector<std::string> freeOf(const std::vector<std::string>& ids) const;  // without the locked ones; tells the user when there were some
  static std::function<void()> onHeld;  // an edit wanted to change a locked clip
  // ---- automation under the clips (song/lane_carry.cpp): it goes along when a clip is moved, copied, cut or pasted, unless
  // it is locked to the song (S.autoStay, saved with it)
  bool autoStays() const { return fAutoStays; }
  bool setAutoStays(bool on);
  int lanesLeft() const { return fCarryLeft; }  // lanes of devices that stayed behind when the last clips changed their track
  bool showCarried();                           // the lanes that came onto other tracks with a drag are shown (at its end)
  bool cutOut(const std::vector<std::string>& ids);  // Cut: the clips go, and the automation under them
  // ---- song/pieces.cpp: from how the clips were when the key or the mouse went down
  struct Chop {
    struct One { fm::Value clip; std::vector<std::string> now; };  // the clip as it was, and the pieces that stand for it now
    std::vector<One> was;
  };
  bool openChop(const std::vector<std::string>& ids, Chop& c) const;
  int chopMost(const Chop& c) const;                // the most pieces these clips can be cut into
  bool chopClips(Chop& c, int n, bool live);        // each clip in n equal pieces (1 = whole again)
  struct Copies { std::vector<fm::Value> was; int track = 0, n = 0; double a = 0, b = 0; std::vector<std::string> ids; };
  bool openCopies(const std::string& id, Copies& c) const;  // the clip with its repeats, from a to b
  bool layCopies(Copies& c, int n, bool live);      // n copies behind it, one after another (less than 0: in front of it); false = as before
  bool spanClip(const std::string& id, double start, double len, bool live);  // an empty clip that is being drawn
  std::string hearClip;                             // the Listen tool holds this clip: the live scene has only it (never saved, never exported)
  std::set<std::string> mpeTracks;   // tracks an MPE controller plays now (never saved): their instrument gets a voice for each finger
  fm::Value sceneOfClip(const std::string& id, double sampleRate, const std::string& audioDir) const;
  std::vector<std::string> chainOf(const std::string& id) const;  // the repeats in time order; a lone clip = itself
  bool unlockRepeat(const std::string& id);  // this repeat becomes a clip of its own, no longer linked
  bool repeatClip(const std::string& id, double end, bool live);                  // the chain of repeats reaches `end`
  // what the dropped clips do to the clips they land on: 1 No overlap (cut away what is under them), 2 X-fade (audio
  // crossfades, notes cut), 3 Shuffle (against the clip before, later clips move along). Part of the drag's own undo step.
  bool dropClips(const std::vector<std::string>& ids, int mode);
  bool setFades(const std::string& id, double fi, double fo, bool live);
  // moves the clips to a new track of the first one's kind at `row` (an instrument track copies the instrument); its name, "" = nothing done
  std::string clipsToNewTrack(const std::vector<std::string>& ids, int row, bool live);
  bool clearOutput(int track, bool live);  // a track that changes its group plays through that group again
  bool setFadeCurve(const std::string& id, bool in, double curve, bool live);  // -1..1, 0 = straight; takes the S shape off
  int splitClips(const std::vector<std::string>& ids, double at);
  // one clip as written in the song cut at song beat `at` (fades, envelopes, offset); false = `at` is not inside it
  static Clip clipFrom(const fm::Value& clip);  // a clip as written in the song, read
  // the song's tempo changes: an unwarped recording runs at its own speed, so its offset counts first-tempo beats
  static bool cutClip(const fm::Value& clip, double at, fm::Value& left, fm::Value& right, const TempoMap& tempo);
  // the clip with only these parts, in beats from its start and in order: one clip value for each, the first with the clip's
  // id. Every part keeps its envelopes, the outer ends their fades
  static std::vector<fm::Value> partsOf(const fm::Value& clip, const std::vector<std::pair<double, double>>& parts, const TempoMap& tempo);
  // ---- song/try_clips.cpp: clips that a window lays into the song while it is open (Remove silence). What it tries is one undo
  // step that is made again with every change; whatever else is edited meanwhile stays, as steps of its own
  struct Try {
    struct Clip { std::string from; std::vector<fm::Value> now; };  // the clip it was, and the ones that stand for it now
    fm::Value before;                                  // the song without it (not an object: nothing laid yet)
    std::vector<Clip> clips;
    std::map<std::string, std::vector<Pt>> lanes;      // the automation that moved with them
  };
  struct TryMove { std::string track; double a = 0, b = 0, at = 0; };  // the beats a..b of a track start at `at` now
  // false = it is not there any more (undone). cleared: beats of a track that are empty now
  bool tryClips(Try& t, std::vector<Try::Clip> with, const std::vector<TryMove>& moved, const std::vector<TryMove>& cleared, const char* label);
  bool tryThere(const Try& t) const;                   // not undone
  bool tryStands(const Try& t) const;                  // every clip it laid is as it laid it
  bool dropTry(Try& t);                                // as if it had never been
  // Join clips (song/join.cpp): two or more clips of a track become one, the empty space between them part of it. joinPlan says
  // what takes part (clips that lie between the picked ones come along), whether there are gaps, and which audio cannot stay
  // the recording it is and has to be rendered. glueClips joins the rest: notes, and audio cut from one recording end to end
  struct JoinPlan { std::vector<std::string> ids, render; int tracks = 0; bool gaps = false; };
  JoinPlan joinPlan(const std::vector<std::string>& ids) const;
  bool glueClips(const std::vector<std::string>& ids);
  // task NGP3: 0 insert a gap of (b - a) at a, 1 delete [a, b) and close the gap, 2 duplicate [a, b) after itself; one undo step
  bool editTime(int op, double a, double b);
  TimeMarks copyMarks(double a, double b) const;
  bool pasteMarks(const TimeMarks& m, double at);  // into the gap that editTime(0, ...) made
  // ---- song time, sections, markers (task W1-C, song/arrange_time.cpp), each one undo step. Clips, sections, chords,
  // markers, bar notes and every automation lane go where the pieces of time go.
  bool relayTime(const std::vector<TimeSeg>& segs, const char* label);
  bool moveBlock(double a, double b, double to, bool copy);  // the beats [a, b) go before what is at beat `to` now
  // a time range over some tracks' clips and some lanes (task W1-C, song/arrange_range.cpp). Clips at the edges count with
  // the part inside; outside the range nothing moves
  RangeData copyRange(const RangeSel& r) const;
  bool clearRange(const RangeSel& r, const char* label = "Delete range");
  bool pasteRange(const RangeData& d, double at, int dTracks, const char* label = "Paste range");  // over what is there
  bool moveRange(const RangeSel& r, double at, int dTracks, bool copy);  // dTracks = visible tracks down
  bool rippleRange(const RangeSel& r, double at);  // its rows close up behind it and open where it lands
  bool cutAcross(const std::vector<int>& tracks, double at);
  bool splitRange(const RangeSel& r);
  bool muteRange(const RangeSel& r);                         // the clips' parts inside: muted, or all heard again when all were
  // the same for several ranges in one step (rangesApart)
  std::vector<RangeData> copyRanges(const std::vector<RangeSel>& r) const;
  bool clearRanges(const std::vector<RangeSel>& r, const char* label = "Delete range");
  bool pasteRanges(const std::vector<RangeData>& d, double at, int dTracks, const char* label = "Paste range");
  bool moveRanges(const std::vector<RangeSel>& r, double by, int dTracks, bool copy);
  bool splitRanges(const std::vector<RangeSel>& r);
  bool muteRanges(const std::vector<RangeSel>& r);
  // ---- versions of a whole track (song/track_versions.cpp): clips, takes and automation, each one undo step
  const char* noVersions(int track) const;          // why this track's versions cannot be changed now, null = they can
  bool addVersion(int track, bool copy, const std::string& name = "");  // a new one, empty or as the one that plays, and it plays
  bool useVersion(int track, int i);
  bool renameVersion(int track, int i, const std::string& name);
  bool deleteVersion(int track, int i);
  static void readVersions(const fm::Value& track, Track& k);
  void readKeptLoops();
  // a range stretched with its clips, notes and automation: split it first, then live from what openRangeStretch kept
  bool openRangeStretch(const RangeSel& r, RangeStretch& s) const;
  bool stretchRange(const RangeStretch& s, double k, bool left, bool live);
  // a range in the shape its handles give it (song/range_shape.h): split it first, then live from what openRangeShape kept
  bool openRangeShape(const RangeSel& r, RangeHold& h) const;
  double shapeLeast(const RangeHold& h) const;               // how much shorter and longer what is in it can be, 1 = as it was
  double shapeMost(const RangeHold& h) const;
  bool shapeRange(const RangeHold& h, const RangeShape& f, const char* label, bool live);
  bool shapePick(const RangeHold& h, const RangeShape& f, const char* label, bool live);  // the same for what the Lasso took
  bool dropPick(const RangeHold& h, const char* label);                                   // it is deleted
  bool rangeFits(const RangeData& d, int dTracks) const;     // every clip lands on a track of its kind
  int sectionAt(double beat) const;                          // -1 = none
  int addSection(const std::string& name, double start, double len, SkColor color = 0);  // returns its index
  struct SectionEdit { int i = -1; double start = -1, len = 0; std::string name; SkColor color = 0; };  // unset = stays
  bool setSections(const std::vector<SectionEdit>& ed, const char* label, bool live = false);
  bool removeSection(int i);                                 // the label only, the music stays
  std::string addMarker(const std::string& name, double beat, SkColor color = 0);
  bool setMarker(const std::string& id, double beat, const std::string& name, SkColor color, bool live = false);  // beat < 0, "", 0 = stays
  bool removeMarker(const std::string& id);
  // ---- loops kept by name (song/kept_loops.cpp), each one undo step
  std::string addLoop(const std::string& name, double a, double b);  // its id; "" = nothing to keep
  bool setKeptLoop(const std::string& id, const std::string& name, double a = -1, double b = -1);  // "", b <= a = stays
  bool removeLoop(const std::string& id);
  int loopKept(double a, double b) const;                    // the kept loop with exactly this range, -1 = none
  int loopById(const std::string& id) const;
  std::string nextLoopName() const;                          // "Loop 1", "Loop 2", ...
  int sectionFromLoop(const std::string& id);                // a section of its range and name; the ones under it give way. Its index
  // ---- Live's parts (song/parts.cpp). The parts are the sections; one with `side` stands beside the song: 2 bars behind its end,
  // 1 bar between two of them. When the song grows into them they move on by whole bars, in the same undo step. Clips that start
  // at sideFrom or later belong to them.
  int partById(const std::string& id) const;                  // its place in `sections`, -1 = none
  std::vector<int> partOrder() const;                         // the sections by their start: the song's parts, then those beside it
  int addSidePart(const std::string& name, double len, SkColor color = 0);  // an empty one; returns its index
  int copyBeside(int i, const std::string& name = "");        // a copy of the part, clips, automation and rule too, beside the song
  bool sideIntoSong(int i, double at);                        // it goes into the song at that beat, what follows moves back
  bool removePart(int i);                                     // beside the song: with its clips; in the song: the section only
  bool setPartRule(int i, int times, bool thenStop);
  // its length in beats. In the song the next part gives way or takes over (the music stays where it is); beside the song the parts
  // after it move on when it needs their room
  bool setPartLength(int i, double beats);
  bool setPartGlide(int i, double beats);
  // What a part keeps for Live and the engine does not know of. Keys in use: "macros" (8 of {n, v, to:[{id, a, b}]}), "snap"
  // ({control id: value}), "lanes" ({control id: dots, beats from the part's start}). Null takes a key off.
  fm::Value partValue(int i, const char* key) const;
  bool setPartValue(int i, const char* key, fm::Value v, const char* label, bool live = false);
  // a part's macros, its XY pad and the song's Fill (song/part_macros.h). m: 0..7 a macro, kPadX, kPadY
  std::vector<PartMacro> partMacros(int i) const;             // all ten
  bool setPartMacro(int i, int m, const PartMacro& x, const char* label, bool live = false);
  std::vector<FillTo> liveFill() const;
  bool setLiveFill(const std::vector<FillTo>& f, const char* label, bool live = false);
  const PartMix& partMix(int i) const;                        // all the part brings but its lanes
  const std::map<std::string, double>& partBrings(int i) const { return partMix(i).brings; }  // knob id -> where the part puts it (0..1), empty for no part
  // where the part has a knob at a beat of it, in a round of it (pass: al::partPass, 0 = the song stands). false = it leaves it alone
  bool partValueAt(int i, const std::string& pid, double beat, uint32_t pass, double& v) const;
  // its snapshot: these knobs (0..1; partMutePid: 0 or 1) go in, those come out
  bool setPartSnap(int i, const std::map<std::string, double>& put, const std::vector<std::string>& take, const char* label, bool live = false);
  static std::string partMutePid(const std::string& track) { return "t:" + track + ":mute"; }
  std::map<std::string, double> mixNow(const std::function<bool(const std::string&, double&)>& now) const;  // every level, pan, send and Mute
  bool heardInPart(int i, int track) const;                   // with the part's own Mutes (-1: the song's)
  bool partsMute() const;                                     // some part has Mutes of its own
  // Live: these parts are in your ears ("" = Live is off). The typed tracks' Mutes are theirs from here on, and a Mute goes into them
  void hearParts(const std::string& part, const std::map<std::string, std::string>& held);
  int heardPart(const std::string& track) const;              // the part a track is heard in, -1 = Live is off
  // Live automation: all parts' lanes of a knob are pauto["live|<knob>"], in beats of the song (part_macros.h)
  int partOfBeat(double beat) const;                          // whose lane a dot there belongs to, -1 = no part's
  std::vector<Pt> partLane(int i, const std::string& pid) const;  // the part's dots, beats from its start
  bool partLaneAt(int i, const std::string& pid, double beat, double& v) const;
  std::vector<double> partSpans(const std::string& track) const;  // the parts for modulators that go by them, 5 numbers each
  std::vector<std::string> livePids() const;                  // every knob some part or the Fill moves
  void nameParts();                                           // sections of older songs get ids (no undo step)
  // once per song: every scene, Live page and docked loop becomes a part beside the song with its clips on the same tracks (no undo
  // step; what they were made from stays in the song). Returns how many
  int partsFromOld();
  static fm::Value withoutSides(const fm::Value& root);       // the song as normal Play and an export have it
  std::string liveWhen() const;                               // when a part takes over: "bar", "beat", "end", "now" (kept with the song)
  void setLiveWhen(const std::string& when);
  // every scene of the Clips view one after another behind the song (each at least `bars` long, its loops repeated), a
  // section for each; returns how many, *from = the beat the first one starts at
  int layOutScenes(double bars, double* from = nullptr);
  bool deleteClips(const std::vector<std::string>& ids);
  std::vector<std::string> duplicateClips(const std::vector<std::string>& ids);
  bool muteClips(const std::vector<std::string>& ids);
  bool unchainClips(const std::vector<std::string>& ids);  // repeats become separate clips
  std::vector<fm::Value> copyClips(const std::vector<std::string>& ids, double& firstBeat, int& firstTrack) const;
  std::vector<std::string> pasteClips(const std::vector<fm::Value>& clips, const std::vector<int>& trackOffsets, double at, int track);
  bool cropClips(const std::vector<std::string>& ids, double a, double b);
  std::string doubleClip(const std::string& id);         // twice as long, its content written again (song/double_clip.cpp); "" = done, else why not
  double roomAfter(const std::string& id) const;         // beats up to the next clip on its track, from the end of its last repeat
  bool splitAtHits(const std::string& id, double minGap);  // audio: cuts at the loud starts the peaks show
  bool setFold(int track, bool fold);
  bool renameTrack(int track, const std::string& name);                // its automation lanes' labels follow (task W1-C)
  bool setTrackColor(int track, SkColor color, bool members = false);  // members = a group with everything inside it
  // stage 9: a track's "inst", "fx" or "mods" value from the devices dock (live = one undo step while a dial drags)
  bool setTrackDevices(int track, const char* key, fm::Value v, bool live);  // track -1 = the master (key "fx" only)
  bool setEffects(const std::vector<std::pair<int, fm::Value>>& perTrack, const char* label);  // the "fx" of several tracks, one undo step
  // device `id` ("inst" or an effect's) becomes `v`, which may be of another type. Its lanes, clip envelopes, modulator and
  // macro links of a knob in `moves` go to the new one; those of a knob the new device lacks wait for it. One undo step
  struct KnobGoes { std::string from, to, device, label; std::function<double(double)> norm; };  // keys, the new names, 0..1 -> 0..1
  bool swapDevice(int track, const std::string& id, fm::Value v, const std::vector<KnobGoes>& moves, const char* label);
  // any knob of song/knobs.h by its id, v = the real value; live = part of one turn (endGesture() ends the undo step)
  bool setKnob(const std::string& pid, double v, bool live);
  bool moveTrack(int from, int to, const std::string& grp, bool live = false);  // `to` = the index it goes before (in the list without it)
  bool archiveTrack(int track);
  bool restoreArchive(const std::string& id);
  bool dropArchive(const std::string& id);
  bool deleteTrack(int track);
  bool showLane(int track, const std::string& key, bool on);
  // the header's lanes button (the page's lanesToggle): open lanes close and are remembered; closed ones come back, else
  // every lane with a line drawn, else the volume lane
  bool toggleLanes(int track);
  bool setLanes(int track, const std::vector<std::string>& keys);
  bool setAllLanes(const std::map<std::string, std::vector<std::string>>& byId);  // one step; tracks not named keep theirs
  std::vector<std::string> drawnLanes(int track) const;  // the keys of the track's lanes that hold points
  bool fxAB(int track, char act);                         // two versions of the track's devices (t.fxAB): 'a' / 'b' switch, 'c' copy to the other
  bool clearAutomation(int track);                        // every line drawn on the track, in its clips and its knobs
  // a lane's points: param lanes ("p:<id>") in song beats; clip envelopes (vol pan cut res) per clip, clip beats
  bool setPoints(int track, const std::string& key, const std::string& clipId, std::vector<Pt> pts, bool live, const char* label = "Edit automation");
  // clip envelopes by layer: the whole list of layers of each clip for one key (an empty list = none). One undo step.
  struct EnvEdit { std::string clip, key; std::vector<EnvLayer> layers; };
  bool setEnvLayers(const std::vector<EnvEdit>& e, const char* label);
  bool setEnvOff(const std::vector<std::pair<std::string, std::string>>& clipKeys, bool off);  // bypass: (clip, key)
  bool setLaneOff(int track, const std::string& key, bool off);
  bool laneOff(const std::string& pid) const;  // the knob's automation is switched off (true, or 1 in songs of the old app)
  int lanesOff() const;  // how many parameter lanes with a line on them are off (by their switch, or a knob moved by hand)
  bool lanesOn();        // every one on again, one undo step
  bool removeLane(int track, const std::string& key, bool archive);
  // a lane's trim (song/auto_trim.h), with the line as it is without it
  AutoTrim trimOf(const std::string& pid) const;
  bool setTrim(int track, const std::string& pid, const AutoTrim& t, const char* label);
  bool keepTrim(const std::string& pid);  // the line stays as it sounds, its trim is 0 again
  bool setWarp(const std::string& clipId, bool on, const std::vector<WarpPt>* pts, bool live);
  // ---- the warp bar (song/warp_group.cpp)
  bool setWarpQuantize(const std::string& id, double grid, double amount, bool live);  // a setting of the clip; grid 0 = off, the markers go back
  // the markers of Find Hit Markers are these seconds now (rising); the ones moved by hand stay. fresh = pressed anew. How many, -1 = no edit
  int setWarpHits(const std::string& id, const std::vector<double>& secs, double sens, bool fresh, bool live);
  double gridLine(double beat, double grid) const;          // the closest line of a grid that starts at every bar
  std::vector<std::string> warpGroup(const std::string& id) const;  // the clips warped together with it, from the top (alone = itself)
  double beatOfSecond(const Clip& c, double sec) const;    // a second of the clip's recording, as a beat of the song
  double secondOfBeat(const Clip& c, double beat) const;   // and back
  double warpShift(const Clip& from, const Clip& to) const; // a second of `from`'s recording + this = the same moment in `to`'s
  bool linkWarps(const std::string& lead, const std::vector<std::string>& ids);  // `lead`'s markers count
  bool unlinkWarps(const std::vector<std::string>& ids);
  bool starWarp(const std::string& id);                     // makes it the reference, or no longer
  bool setWarpValues(const std::vector<std::pair<std::string, fm::Value>>& v, const char* label);  // each clip's own c.warp
  void shareWarp(fm::Tx& t) const;                          // an edit's warp goes to its group and its repeats, before the commit
  std::vector<WarpPt> warpMarks(const Clip& c) const;       // its markers; none yet: the plain ones
  static std::vector<WarpPt> warpPts(const fm::Value& warp);
  static fm::Value warpPtsValue(std::vector<WarpPt> w);
  static std::vector<Pt> pointsFrom(const fm::Value& list);  // a lane's or an envelope's dots, in order
  // ---- the clip launcher (stage 11), each one undo step
  std::string addScene(const std::string& name);
  bool renameScene(const std::string& id, const std::string& name);
  bool deleteScene(const std::string& id);
  bool moveScene(const std::string& id, int dir);
  std::string duplicateScene(const std::string& id);
  int scenesFromSections();                                   // one scene per section with its clips; returns how many
  // a take played into a slot (clips/slot_rec.h): the empty clip, then its notes; all one undo step
  bool recordSlot(const std::string& track, const std::string& scene, const std::string& name, double len);
  bool setSlotTake(const std::string& track, const std::string& scene, const std::vector<Note>& notes, double len, bool done);
  // sound recorded into a slot: a clip of `len` beats that plays the file `buf` from its start
  bool setSlotSound(const std::string& track, const std::string& scene, const std::string& buf, const std::string& name, double len);
  bool addSlotNote(const std::string& track, const std::string& scene, const Note& n);  // overdub; notes in a row are one step
  bool newSlotClip(const std::string& track, const std::string& scene, double len);  // an empty MIDI loop
  // arrangement clip -> its track's slot, or another track's it fits on (toTrack)
  bool slotFromClip(const std::string& clipId, const std::string& scene, bool move, const std::string& toTrack = "");
  bool clearSlot(const std::string& track, const std::string& scene);
  bool setSlotLen(const std::string& track, const std::string& scene, double len);
  bool setQuant(double q);
  // drags a slot to another scene row, or to another track it fits on (toTrack "" = the same)
  bool moveSlot(const std::string& track, const std::string& from, const std::string& to, bool copy, const std::string& toTrack = "");
  bool setSlotPress(const std::string& track, const std::string& scene, const std::string& mode);  // "re" "tog" "hold"
  bool setSlotName(const std::string& track, const std::string& scene, const std::string& name);
  // a clip becomes a loop in the dock (a copy, or move = it leaves the song); toTrack "" = its own track; returns the scene id
  std::string dockClip(const std::string& clipId, const std::string& toTrack = "", bool move = false);
  bool dockMove(const std::string& track, const std::string& scene, const std::string& toTrack);  // a loop to another track's dock
  bool emptyDock();                                           // every loop out of the dock
  bool loopToSong(const std::string& track, const std::string& scene, const std::string& toTrack, double at);  // a copy, on top
  // the Live pages (song/live.cpp). Showing, leaving and switching pages are no undo steps, the rest are
  double liveBeats() const { return livePages[liveCur].bars * barBeats(); }
  struct LivePads { double beats = 4; int count = 8; };
  LivePads livePads() const;                // the page as at most 8 pads a track; 3 bars = 6 pads of half a bar
  // a pad of the shown page (Push): with something in it it is emptied; empty it gets `clip`, repeated to fill the pad, or
  // running on up to the next clip or the page end when it is longer
  bool tapLivePad(int track, int pad, const fm::Value& clip);
  void showLive(bool on);
  void setLivePage(int i);
  bool addLivePage();                       // and goes to it
  bool removeLivePage();                    // the shown one
  void renameLivePage(const std::string& name);
  bool setLiveBars(int bars);               // 1..64
  bool doubleLivePage();                    // twice as long, the clips copied into the new half
  // the page's clips while the song is shown (the page beside the song, which the loop dock showed until 25 Dec 2026)
  bool moveOnLivePage(const std::string& clipId, const std::string& toTrack, double start);
  // clips of the launcher onto the Live page, each repeated from where its track's clips end up to the page end
  // (track "" = the whole scene); returns how many tracks got one. One undo step
  int slotsToLive(const std::string& track, const std::string& scene);
  bool copyOntoLivePage(const fm::Value& clip, const std::string& toTrack, double start);  // a clip from anywhere
  bool songClipToLivePage(const std::string& clipId, double start);  // taken off the song, onto the page (a dropped file)
  bool removeFromLivePage(const std::string& clipId);
  bool livePageToSong(const std::string& clipId, const std::string& toTrack, double at);   // a copy
  int copyToLive(const std::vector<std::string>& clipIds, bool* past = nullptr);  // copies of song clips; past = some run over the page end
  // the Stash (the song's key "shelf"): clips kept out of the song, shown in the Browser's Stash tab; never played with the song
  std::vector<std::string> stashClips(const std::vector<std::string>& clipIds, bool copy);  // out of the song (or copies); one undo step; their ids there
  bool removeStashed(const std::string& id);                  // "" = all of them
  bool renameStashed(const std::string& id, const std::string& name);
  std::string unstash(const std::string& id, const std::string& track, double at, bool keep);  // into the song (keep = a copy stays); the new clip's id
  bool stashHome(const std::string& id, std::string* track = nullptr, double* at = nullptr) const;  // where it stood, if that is known and still there
  bool placeScene(const std::string& scene, double at);       // the scene's clips become song clips at `at`
  // the engine's node text {"clips":[...]} for a track playing the song's own clips, or one slot clip looped from `at` for `span` beats
  // sets (null erases) one key of a slot clip: "pm", "lg", "q"
  bool setSlotKey(const std::string& track, const std::string& scene, const char* key, fm::Value v);
  bool setSlotFollow(const std::string& track, const std::string& scene, const std::string& then, const std::string& orThen, double chance, int loops);
  bool setSceneKeep(const std::string& scene, bool keep);
  bool fits(int track, const Clip& c) const;                  // MIDI clips on instrument tracks, audio clips on audio tracks
  // an envelope of a slot clip with its own length L (0 or the loop's = with the loop); no dots = away
  bool setSlotEnv(const std::string& track, const std::string& scene, const std::string& key, const std::vector<Pt>& pts, double L, bool off, const char* label, bool live = false);
  bool putSlot(const std::string& track, const std::string& scene, const fm::Value& clip, const char* label, bool live = false);
  bool layLoop(const std::string& track, const std::string& scene, double a, double b);  // its loop repeated from a to b
  bool placeSlot(const std::string& track, const std::string& scene, double at);  // one slot clip into the song at `at`
  std::string duplicateSlotNext(const std::string& track, const std::string& scene);  // into the next scene (made if missing)
  // a new scene from the song between a and b (MIDI pieces merge into one loop); only: these track ids, empty = every track
  std::string captureScene(double a, double b, const std::vector<std::string>& only, const std::string& name, int* clips = nullptr);
  // What launched tracks play instead of their song clips (kept by the Launcher); in the live scene only, never in an export.
  using PlayClips = std::unordered_map<std::string, std::vector<fm::Value>>;
  PlayClips playClips;
  bool playOnly = false;                                      // clip-only play: tracks that are not launched play nothing
  bool findSlot(const std::string& clipId, std::string& track, std::string& scene) const;  // the slot that holds this clip
  static fm::Path slotPath(const std::string& track, const std::string& scene);
  // a song clip or a slot clip by its id (null = none); *track = the index of its track
  const Clip* anyClip(const std::string& id, int* track = nullptr) const {
    int t, c;
    if (findClip(id, t, c)) { if (track) *track = t; return &tracks[t].clips[c]; }
    std::string st, ss;
    if (!findSlot(id, st, ss)) return nullptr;
    if (track) *track = trackIndex(st);
    return ses.slot(st, ss);
  }
  fm::Value slotValue(const std::string& track, const std::string& scene) const;  // a slot clip as stored (null = none)
  std::vector<fm::Value> songClips(const std::string& track) const;               // a track's song clips as stored
  // the engine's node text {"clips":[...]} / {"aclips":[...]} for a track playing these clips; its own song clips
  std::string playNodeJson(const std::string& track, const std::vector<fm::Value>& clips) const;
  std::string trackClipsJson(const std::string& track) const { return playNodeJson(track, heardClips(track)); }
  std::vector<fm::Value> heardClips(const std::string& track) const;             // those the engine has: without the parts beside the song while Live is off
  bool dragging() const { return fLive; }  // between the first step of a drag and its end
  void endGesture() { if (fLive && sideFrom < kNoSide) { fLive = false; settleNow(); } fStore.closeStep(); fLive = false; fCarryRoot = {}; }
  void endLive() { if (fLive && sideFrom < kNoSide) { fLive = false; settleNow(); } fLive = false; fCarryRoot = {}; }  // the same, but amendNext() can still join the next edit to this step
  // a track's knob (stage 7b: "pan" -1..1, "vol" 0..1 fader position) as one undo step, or part of a drag (live)
  bool setTrackValue(int track, const char* key, double v, bool live);  // "vol" | "pan" | "panl" | "panr" (the split's two sides)
  // the same for several tracks at once (a selection moves together); lanesOff: these knobs' automation goes off with it
  bool setTrackValues(const std::vector<std::pair<int, double>>& v, const char* key, const std::vector<std::string>& lanesOff, bool live);
  bool setTrackFlags(const std::vector<std::pair<int, bool>>& v, const char* key, const char* label, bool live);  // "mute" | "solo"
  // split stereo pan (song/split_pan.cpp). Switching it on or off never changes what is heard: the two sides start where
  // the pan has put them, and the pan that is left stands in their middle.
  struct SplitAt { int track; bool on; double l, r, pan; };
  SplitAt splitTurned(int track, bool on) const;                                // what switching it on or off makes of the track
  bool setSplit(const std::vector<SplitAt>& to, const char* label, bool live = false);  // one undo step
  bool panRuled(int track) const;  // a lane, a clip envelope or a modulator moves the pan
  const std::vector<Pt>* lanePoints(int track, const std::string& key, const std::string& clipId) const;

  // ---- notes (stage 10): a MIDI clip's notes as the piano roll edits them. s = clip beats as stored (before the clip's
  // offset), m = muted, qo/ql = how far quantize moved the start / length (Back to played timing adds them back)
  struct ENote {
    double s = 0, l = 0.25, v = 0.8;
    int p = 60;
    bool m = false;
    double qo = 0, ql = 0;
    fm::Value raw;  // the note as read: its other keys (glide nex, chance ch, ratchet rt, condition cd) travel along
    int part = 0;   // the note editor with several clips open: which of them it is in (never saved)
  };
  std::vector<ENote> clipNotes(const std::string& clipId) const;
  static std::vector<ENote> notesFrom(const fm::Value& list);  // the reverse of notesValue
  // writes the whole list (sorted by start); the clip grows to whole bars when notes end past it (the page's fitClip)
  // ---- grooves (song/groove.h): a setting of the clip, g = null takes it off. Several clips are one undo step. An audio clip
  // needs its hit markers first (rest/groove_window.h finds them). Returns how many clips have it (or had it) now
  struct GrooveWork { int moved = 0, left = 0; };  // notes and hits that moved, and those between the 1/16 that stay
  int setGroove(const std::vector<std::string>& ids, const Groove* g, GrooveSet set, bool live, const char* label = "Groove", GrooveWork* work = nullptr);
  std::vector<Groove> ownGrooves() const;          // S.grooves, by place; an empty one could not be read
  // notes that are new in a clip with a groove follow it too; the ones that were there stay as they were put (the note editor)
  void grooveNew(const std::string& clipId, std::vector<ENote>& ns) const;
  static double ownStart(const ENote& n);          // where a note is without the groove (clip beats), and its velocity then
  static double ownVel(const ENote& n);
  static void readGroove(const fm::Value& c, Clip& x);
  bool setClipNotes(const std::string& clipId, std::vector<ENote> ns, bool live, const char* label = "Edit notes");
  std::string addMidiClip(int track, double start, double len, const char* label = "Add MIDI clip");
  // ---- the chord lane (stage 10): S.chords [{b,l,r,q}] in song beats, r = root pitch class, q = maj min dim aug sus2
  // sus4 maj7 min7 dom7 (the page's FTC.Q ids). One transaction per write.
  struct LaneChord { double b = 0, l = 4; int r = 0; std::string q = "maj"; };
  std::vector<LaneChord> chords() const;
  bool setChords(std::vector<LaneChord> cs, const char* label = "Edit the chord lane");
  // stage 10b: generic edits of one track / clip value (one undo step; f returns false = nothing changed). Keys the typed
  // copy does not know (steps, chf, tk, clnG ...) live only in the value and travel through every edit and save.
  bool editTrack(int track, const char* label, const std::function<bool(fm::Value&)>& f);
  void setTop(const char* key, fm::Value v, const char* label);  // a key of the song itself; null = taken out. One undo step
  bool editClip(const std::string& clipId, const char* label, const std::function<bool(fm::Value&)>& f, bool live = false);
  // versions of a MIDI clip (song/clip_versions.cpp): their letters in order; the clip plays `now`, the others are kept in it
  std::vector<std::string> clipVersions(const std::string& clipId, std::string* now = nullptr) const;
  std::string newClipVersion(const std::string& clipId);  // a copy of the one that plays, which is used from now on; its letter
  bool useClipVersion(const std::string& clipId, const std::string& name);
  bool dropClipVersion(const std::string& clipId, const std::string& name);
  // the song's own wavetables (S.wtu) and what the instruments make of the change, as one undo step. inst: the new value of a
  // track's instrument, or null to leave it
  // a Cortex model of the song's own (S.crxModels: {name, g, b64, p64}), and the Cortex of track `ti` plays it as its model
  // `key` ("ma".."md"); -1 = no track. One undo step
  bool setCortexModel(int ti, const std::string& key, const std::string& id, fm::Value model, const char* label);
  void setTables(fm::Value wtu, const char* label, const std::function<fm::Value(const fm::Value& inst)>& inst) { setSounds("wtu", std::move(wtu), label, inst); }
  void setCasts(fm::Value casts, const char* label, const std::function<fm::Value(const fm::Value& inst)>& inst) { setSounds("casts", std::move(casts), label, inst); }  // the same for Ballistic's casts (S.casts, devices/cast.h); a null list: it stays as it is
  void setSounds(const char* key, fm::Value list, const char* label, const std::function<fm::Value(const fm::Value& inst)>& inst);
  fm::Value clipValue(const std::string& clipId) const;
  // ---- task RST-A: whole tracks (song/track_ops.cpp), the web app's track menu. One undo step each; tracks by index
  std::vector<int> trackBlock(int track) const;                       // the track and, for a group, everything in it
  bool editTracks(const std::vector<int>& ts, const char* label, const std::function<void(fm::Value&)>& f);
  std::vector<std::string> duplicateTracks(const std::vector<int>& ts);  // each copy right after its track; the new ids
  // The whole song to another key (song/song_key.h): `to` = where these tracks' count of half steps goes, `total` = the song's;
  // other tracks stay. live = a step of a drag. apart, at its end: the tracks that moved away from the others, whose linked
  // copies on tracks that stayed become a family of their own.
  bool moveKey(const std::map<std::string, int>& to, int total, bool live, const std::set<std::string>* apart = nullptr);
  // One track per voice of the picked MIDI clips (song/voice_split.h), below their tracks; the new clips' ids
  std::vector<std::string> splitVoices(const std::vector<std::string>& ids, const struct VoiceSplit& how);
  bool groupTracks(const std::vector<int>& ts, std::string* id = nullptr);
  bool ungroup(int track);                                           // the group goes, its tracks stay
  bool leaveGroup(int track);
  std::string addReturn(const fm::Value& fx, int from);              // a return with this effect (null = none); from >= 0 sends to it
  bool hasContent(int track) const;                                  // clips, effects or automation
  // freeze: the track (its instrument or clips, and with `post` its effects up to the first one that listens to another
  // track) is played from a recording. trackRenderScene = the scene that records it alone, before its fader; `mixer` keeps
  // the track's own gain, width and phase in it (Bounce). A group is recorded with its members.
  enum class Render { Post, Pre };
  // upto >= 0 (Post): only the effects up to and with this one, the later ones stay live ("Freeze up to here")
  std::string trackRenderScene(int track, Render mode, bool mixer, double sampleRate, int upto = -1) const;
  double trackEnd(int track) const;                                  // the last sounding clip's end (0 = nothing)
  double trackTail(int track, Render mode) const;                    // seconds to let it ring out
  int liveFxFrom(int track, Render mode, int upto = -1) const;                      // Post: the first effect that stays live
  bool freezeTrack(int track, Render mode, const std::string& buf, double gainDb, int upto = -1);
  bool unfreezeTrack(int track);
  bool placeBounce(int track, const std::string& buf, double gainDb, std::string* id = nullptr);  // the original is muted

  // ---- the Stage's room ("Space" on the Mixer's Stage; docs/stage-space.md). The song keeps the room in S.space and each
  // track's place in t.sp (native/model/scene.h); the engine hears every change at once, and each is one undo step
  // (live: a drag, one step for all of it). A track's place is also three knobs for lanes: t:<track>:sx, sy, sz.
  fm::Value space() const;                    // {on, room, wall, out, amt, tail} with what is not set filled in
  bool setSpace(const char* key, fm::Value v, bool live = false);
  struct Spot { bool on = false; double x = 0, y = 2, z = 0, w = 1, amt = 0; };   // metres from the listener's ears: right, front, up
  Spot place(int track) const;
  bool placed(int track) const;               // heard from its place now: the room is on, it is in it, and no group above it is
  bool setPlace(int track, const char* key, fm::Value v, bool live = false);  // one of on, x, y, z, w, amt
  bool movePlace(int track, double x, double y, double z, bool live);         // a drag in the room; puts the track into the room
  struct PlaceAt { int track = -1; bool on = true; double x = 0, y = 2, z = 0; };
  bool placeTracks(const std::vector<PlaceAt>& list, const char* label = "Place sounds");  // a ready-made placement: one step
  // the Stage's test sound (Engine::roomTest, song/engine.h) in this song's room: its room, walls, tail length, amount and
  // speakers or headphones as Space has them (whether Space is on or not), the sound at x, y, z or going round from there
  RoomTest roomTest(int sound, double x, double y, double z, bool round = false) const;
  // where an audio clip's recording lies in the song (a recording that is not warped plays at its own speed)
  double recStart(const Clip& c) const;                             // the song beat its first sample would play at
  std::vector<WarpPt> plainWarp(const Clip& c) const;               // warp markers that change nothing: the recording on the song's beats
  double offSec(const Clip& c) const;                               // seconds of it (warped: of its warped sound) before the clip
  // warp was switched on or off by an edit: the offset counts in the other beats from there (see edit.cpp)
  static fm::Value warpSwitched(const fm::Value& before, fm::Value after, const TempoMap& tempo);
  double beatsFor(double beat, double seconds) const;                // how many beats `seconds` from `beat` on take
  // task NGP7: linked copies: each pair (a[i], b[i]) shares one link id (a's, or a new one); edits reach every copy (links.cpp).
  // unlinkClips: the clips are unique again. One undo step each; false = nothing changed.
  bool linkClips(const std::vector<std::string>& a, const std::vector<std::string>& b);
  int unlinkClips(const std::vector<std::string>& ids);
  std::vector<WarpPt> quantizedWarp(const Clip& c, std::vector<WarpPt> w, double grid, double amount, const Groove* g = nullptr) const;  // g: onto the groove, not onto the straight lines
  void followWarp(fm::Tx& t, const std::string& lead) const;
  bool fWarpEach = false;
  void shareLinked(fm::Tx& t);  // what an edit changed in a linked clip goes into its copies (song/links.cpp)
  fm::Value trackValue(int track) const;
  static fm::Value notesValue(const std::vector<ENote>& ns, double* end = nullptr);  // sorted, rounded, as setClipNotes writes  // an empty MIDI clip; "" when the track is not an instrument

  // finds a clip by id: track and clip index, false when gone
  bool findClip(const std::string& id, int& track, int& clip) const;
  int trackIndex(const std::string& id) const;

  // ---- changes (into the song value, then the typed copy is rebuilt)
  void setTrackFlag(int track, const char* key, bool on);  // "mute" | "solo"
  bool anySolo() const;
  bool clearSolos();  // every solo off, one undo step; false = nothing was soloed
  void setBpm(double bpm, bool live = false);  // live = part of one drag (endGesture() ends the undo step)
  void setLoop(bool on, double a, double b, bool live = false);
  // ---- the Mixer (stage 8). track = -1 means the master where it makes sense (fx). Each change rebuilds the typed copy.
  void setTrackNum(int track, const char* key, double v);       // "vol" | "pan"
  void setSend(int track, const std::string& ret, double level);
  void setSendPre(int track, const std::string& ret, bool pre);
  // the Mixer's Throw: sends of several tracks, and what it wrote on their lanes (empty = nothing); one undo step
  struct Throw { int track; std::string ret; double level; std::vector<Pt> pts; };
  bool throwSends(const std::vector<Throw>& list, const std::string& label, bool amend);
  void setOut(int track, const std::string& out);               // "" = default (group or master)
  void setMixerWidth(int track, float w);                       // <= 0 = back to the Mixer's width
  void setMasterDb(double db);
  void setPicture(int track, const std::string& view);  // a channel's own Mixer picture (track -1 = the Master), "" = the Mixer's
  int ownPictures() const;     // how many channels have their own
  void clearPictures();        // every channel follows the Mixer again
  void setFxOn(int track, int slot, bool on);
  void addFx(int track, const std::string& type, const std::vector<std::pair<std::string, double>>& defaults, int at = -1);
  void addFx(int track, const fm::Value& fx, int at = -1);  // a whole effect as dev::newFx makes it: its choices, curve and steps too
  void removeFx(int track, int slot);
  void moveFx(int track, int from, int to);
  fm::Value fxValue(int track, int slot) const;                 // an effect with all its settings (null = none there)
  void insertFx(int track, const fm::Value& fx, int at = -1);   // a copy of it, with ids of its own
  void moveFxTo(int track, int slot, int toTrack, int at, bool copy);  // onto another track, or a copy: one undo step
  void removeSend(int track, const std::string& ret);
  // a new return track at the end with one effect; `from` (>= 0) sends to it at 50%. Returns its index.
  int addReturn(const std::string& fxType, const std::vector<std::pair<std::string, double>>& defaults, int from);
  bool outLoops(int track, const std::string& out) const;       // `out` already plays into this track
  bool groupTrack(int track);                                   // puts one track (a group with its tracks) into a new group
  void setVcas(fm::Value list);                                 // S.vca = [{id,n,db,mute}]
  void setTrackVca(int track, const std::string& vca);          // "" = none
  void setSongKey(const char* key, fm::Value v, const char* label = "Mixer");                // any top-level key (S.snaps, S.hg...)
  long long exportSeed() const;                                // for a render: the song's seed, or -1 with Settings > Export > Fixed seed off
  void setMixValue(int track, const char* key, fm::Value v);  // any track key (snapshot recall)
  // alsoKey: a top-level key that changes in the same undo step (the two mixes to compare: S.mxab)
  void recallMix(const fm::Value& tracksById, const fm::Value& master, bool lv, bool pn, bool ms, bool sd, bool fx,
                 const char* alsoKey = nullptr, fm::Value alsoV = {});
  void setNote(int track, const std::string& note);          // a channel's note in the Mixer, "" = none

  // ---- undo names: label() names the next Mixer step, amendNext() merges it into the newest
  void label(const std::string& l) { fLabel = l; }
  void amendNext(bool on = true) { fAmend = on; }
  // task NGP5 (macros): the undo steps made since there were `steps` become one step named `label`
  bool squashSince(size_t steps, const std::string& label);  // the next change merges into the newest undo step (a slider drag)
  const fm::Store& history() const { return fStore; }
  double vcaGain(const Track& t) const;  // what the track's volume is multiplied by live: its VCA level and its fair match (1 = none)
  // Fair compare: a device switched off with its level matched lifts or lowers its track by what it was adding. Only what
  // you hear: not in the file, not in exports, not in undo, and gone as soon as the device is on again (from anywhere).
  struct Fair { std::string fx; double gain = 1; };
  std::unordered_map<std::string, Fair> fair;  // by track id
  // The channel panel's "=": the versions A and B of a track's devices as loud as the track without them, so Dry, A and B
  // are judged by their sound. Only what you hear, like a fair compare. db: what each version is turned by, measured while it
  // plays (AppCore::evenStep); b, dry: which one is on, as the song has it.
  struct Even { double db[2] = {0, 0}; bool b = false, dry = false; };
  std::unordered_map<std::string, Even> even;  // by track id
  void setEven(const std::string& trackId, bool on);
  double fairGain(const std::string& trackId) const;
  struct Vca { std::string id, name; double db = 0; bool mute = false; };
  std::vector<Vca> vcas;

  // The engine's scene (fm::scene, the C++ nbScene) as JSON text. audioDir: where the WAV files of the audio clips are
  // (written by writeAudio); "" = audio tracks go without clips.
  // live: with the launcher's clips on the launched tracks (what is heard); exports leave it off.
  std::string sceneJson(double sampleRate, const std::string& audioDir, bool live = false) const;
  fm::Value sceneLive(double sampleRate, const std::string& audioDir) const;  // the same, without making text of it
  std::string sceneJsonLive(double sampleRate, const std::string& audioDir) const;  // what plays: with the fair matches
  // the same with only these tracks audible (a stem export: every other track is muted, group and return buses stay)
  // one MIDI clip alone, as its instrument plays it: no other tracks, faders or effects (only what changes the notes);
  // "" when there is nothing to hear, *plugin = its instrument is a plug-in (which can't play twice at once)
  std::string clipScene(int track, int clip, double sampleRate, const std::string& audioDir, bool* plugin = nullptr) const;
  std::string sceneJsonOnly(double sampleRate, const std::string& audioDir, const std::vector<std::string>& trackIds) const;
  // the same for a changed copy of this song (the assistant hears a change before it makes it); no ids = all tracks
  std::string sceneJsonOf(const fm::Value& song, double sampleRate, const std::string& audioDir, const std::vector<std::string>& trackIds = {}) const;

  // a part of the song alone, for a bounce that comes back as audio: the master chain, its level and headroom are left out (the
  // audio passes them again when it plays). clips: only these (heard even when muted); empty = all of the tracks' clips.
  // group: a group's own devices and level count, its tracks play as they do in the song. fx off (single tracks only): the raw
  // clips or instrument, without the track's effects, level, pan, sends and automation (MIDI devices stay: they make notes).
  // level off (single tracks only): the effects count, the track's own level, pan and sends do not. upTo >= 0: only the
  // first upTo effects.
  struct BouncePart { std::vector<std::string> tracks, clips; std::string group; bool fx = true, level = true; int upTo = -1; };
  std::string sceneJsonPart(double sampleRate, const std::string& audioDir, const BouncePart& part) const;

  // ---- new audio (stage 16: recordings, imported files). The audio is written into the song file at the next save (FLAC
  // part), and as a WAV into the audio folder now so the engine plays it. Returns the buffer id ("" = failed).
  std::string addAudio(const std::vector<float>& L, const std::vector<float>& R, double sr, std::string& err, std::string flac = {});
  // The same for a new recording: kept at recordBits (Settings > Audio: 16 with dither, 24, or 32 = floating point, bit for bit
  // what came in). A clip made of it gets its short fades at the recording's own ends too (edgeFades)
  std::string addRecording(const std::vector<float>& L, const std::vector<float>& R, double sr, std::string& err);
  static inline int recordBits = 24;
  // Short fades at the edges against clicks (Settings > Arrange): new audio clips are marked with it (c.ef), so songs made
  // before sound as they did. The clip menu turns it on and off for the selected clips
  static inline bool edgeFades = false;
  bool setEdgeFades(const std::vector<std::string>& clips, bool on);
  // (flac: the same audio already encoded, 24 bit, when the caller did it off the UI thread)
  // the same with the caller's buffer id (Bounce / Commit name theirs); "" when the id is taken or not [A-Za-z0-9_-]
  std::string addAudioAs(const std::string& id, const std::vector<float>& L, const std::vector<float>& R, double sr, std::string& err, std::string flac = {});
  // one undo step: an audio clip of buffer `buf` (len in beats from its frames) on `track` at `beat`; track < 0 = a new
  // audio track named `name` at the end. Returns the clip id ("" = failed); *trackOut = the track it went on.
  std::string addAudioClip(int track, const std::string& buf, double beat, const std::string& name, int* trackOut = nullptr);
  // one undo step: a new audio track after track `after` (past a group's members, in its group; -1 = at the end) with one clip
  std::string addAudioTrack(int after, const std::string& trackName, const std::string& buf, double beat, const std::string& clipName, const char* label, int* trackOut = nullptr);
  // one undo step: split stems as audio tracks, one per stem (its buffer from addAudio). clip = the clip they were split
  // from: they come under its track in its place (a repeated clip with all its repeats), with its length, warp, fades and
  // envelopes and the track's level, pan, sends and output, and the clip goes; its track goes too when nothing else is on
  // it. clip "" = new tracks at the end, from beat 0. false = no such clip, or its track is frozen
  struct Stem { std::string name, buf; SkColor color = 0xff4cc9f0; };
  bool onlyClips(int track) const;  // an audio track with nothing else on it, and nothing that listens to it
  bool addStems(const std::string& clip, const std::vector<Stem>& stems, int* firstTrack = nullptr);
  const std::string& audioDir() const { return fAudioDir; }
  // the pictures saved at the front of every .421 (preview/icon.png 512x512, preview/wide.png 1280x720, read by the
  // Finder / Explorer thumbnail extensions), as {name, png}; set by the app's file services (empty = none)
  static std::function<std::vector<std::pair<std::string, std::string>>(const Song&)> previews;
  bool hasNewAudio() const { return !fNewParts.empty(); }
  // Decodes the song's audio parts (FLAC, f32z) into WAV files in dir (once per buffer); returns how many are there.
  // want: only these sounds (the tracks taken out of another song need no more), none given = all
  int writeAudio(const std::string& dir, std::string& err, const std::function<bool(const std::string& id)>& want = {});
  // task NGP clipfx: a buffer's WAV file ("" = none); setWav adds one made in the app (absolute path; not saved in the .421)
  // the cover picture: kept under its SHA-256, which the song's info.coverId names; saved as cover/cover.jpg or .png
  std::string keepCover(std::string bytes);
  std::string cover(const std::string& id) const;  // "" = not here
  std::string wavPath(const std::string& buf) const;
  void setWav(const std::string& buf, const std::string& absPath) { fWav[buf] = absPath; }
  // task NGP clipfx: clip id -> a WAV file (absolute) the engine plays instead of the clip's buffer, from the clip's start
  // (the clip devices' cached render of the clip's used audio). Read by sceneJson.
  std::unordered_map<std::string, std::string> playAs;
  const fm::Value& value() const { return fStore.root(); }

  // ---- a mix of its own for a section (song/section_mix.h). The typed copy above (tracks' volume, pan, sends, Mute, Solo,
  // effects on or off, masterDb) is the mix that shows: the one of the section the playhead is in, else the song's own.
  const fm::Value& shown() const;                        // the song value with that mix over it (never saved)
  const std::string& shownMix() const { return fMixId; }  // its snapshot, "" = the song's own
  bool showMixAt(double beat);                           // the playhead is here; true = another mix shows now
  std::string sectionMix(int section) const;             // the snapshot it plays with, "" = none (or it was deleted)
  std::string mixName(const std::string& id) const;
  bool setSectionMix(const std::vector<int>& sections, const std::string& snapshot);  // "" = the song's own again
  std::string newSectionMix(int section);                // keeps the mix that shows as a snapshot named after the section and uses it there
  double mixFade() const;                                // bars, 0..1
  bool setMixFade(double bars);
  const MixPlan& mixPlan() const;                        // all of it, worked out (empty: no section has a mix)
  bool sectionRuled(const std::string& pid) const;       // the sections move this knob ("ms" = the Master's level) and no lane does
  bool sectionValue(const std::string& pid, double beat, double& real) const;  // where it stands there, with the fade
  std::string sectionParams() const;                     // those knobs as the shown mix has them, for the engine while the song stands
  fm::Value captureMix(bool settings = true) const;      // the mix that shows, as a snapshot holds it
  bool addSnap(fm::Value snapshot);
  double masterGainNow(double db, bool live) const;      // the Master's gain at this level, with the headroom guard
  bool mixesOn() const;                                  // some section has a mix (and the song plays with them)
  unsigned mixWrites = 0;                                // counts the moves that went into a section's mix
  std::string keepMix(const std::string& name);          // a new snapshot of it; its id
  double guardLive = std::numeric_limits<double>::quiet_NaN();  // the headroom guard's turn-down now (dB), not a number = as saved
  // ---- warp (stage 7b): a warped audio clip plays from a render 421Thalamus makes (its 'ajob' warp / cx kinds).
  // warpJob: the job line for a clip (kind, mode, pts as seconds in the recording -> seconds of song time from the clip's
  // audio start), with key = what the render depends on; "" when the clip has nothing to render.
  std::string warpJob(const Clip& c, const std::string& audioDir, const std::string& outRaw, std::string& key) const;
  // the render's raw parts (O0 [O1], float) as a WAV; false when the file is not a whole render
  static std::string warpName(const std::string& key);  // the name of its files, without the ending
  static bool warpRawToWav(const std::string& raw, const std::string& wav, double seconds, int sr);
  std::unordered_map<std::string, std::string> warpWav;  // clip id -> its rendered WAV (absolute path), used by sceneJson
  bool setWarpMode(const std::string& clipId, const std::string& mode);
  bool setClipGain(const std::string& clipId, double dB, bool live = false);

 private:
  void rebuild();
  bool onlyFlags(const std::vector<fm::Op>& ops);  // a change of Mute / Solo flags alone: taken over without rebuild()
  void readTempo();
  void settleParts(fm::Tx& t, bool all = false) const;
  void settleNow();
  std::vector<fm::Value> cutAtSides(const fm::Value& clip) const;  // a recording of everything: a piece for the song and one for each part beside it
  bool fPartsRest = false;                                    // several edits in a row: the parts are looked after once, at the end
  double sidePlace(const fm::Value& root) const;              // where the next part beside the song goes
  std::vector<Pt> partSteps(const std::string& id, std::vector<Pt> pts, double base, const PartsAuto& how, bool level, std::vector<al::RandPt>& rnd) const;
  bool setPartLanes(const std::string& pid, const std::vector<Pt>& pts, const char* label, bool live);
  static void dropPartLanes(fm::Tx& t, const std::string& pid);
  void readPartLanes();
  void mutesOver();
  std::vector<Pt> partEdges(const std::vector<Pt>& pts, std::vector<al::RandPt>& rnd, double base) const;
  void readLive();
  void restate(const fm::Value& root);
  static fm::Value songView(const fm::Value& root);      // the song's clips on the tracks, whatever was shown
  static fm::Value cutAtPageEnd(const fm::Value& root);  // what plays of a shown Live page
  void commitRoot(const fm::Value& R, const char* label);
  bool fAmend = false;
  std::string fLabel;
  void readSes();
  void readShelf();
  void setTrackKey(int track, const char* key, fm::Value v);
  // section mixes (song/section_mix.cpp)
  void putMix(fm::Tx& x, int track, const char* key, fm::Value v);
  void markSwitched(fm::Tx& x) const;
  std::string mixUnder(double beat) const;
  fm::Value mixedSong(const fm::Value& root, const std::string& id) const;
  void takeMix();
  bool audibleWith(int track, bool anySolo, const std::vector<char>& mute, const std::vector<char>& solo) const;
  std::vector<char> heardIn(int track, const std::vector<std::string>& only) const;  // per mix
  std::vector<Pt> sectionSteps(const std::string& pid, const Knob& k) const;
  std::vector<Pt> mutedLane(const std::vector<Pt>& lane, const std::vector<char>& heard) const;
  void sectionList(const AutoArgs& a, const std::vector<std::string>& listed, std::string& out) const;
  static Knob gateKnob(const fm::Value& tracks, const std::string& pid);
  std::string fMixId;
  double fMixBeat = 0;
  mutable fm::Value fPlanOf, fShownOf, fShown;
  mutable std::string fShownId;
  mutable std::shared_ptr<const MixPlan> fPlan;
  mutable fm::Value fPartMixOf;                      // the sections fPartMix was worked out from
  mutable std::vector<PartMix> fPartMix;
  std::string fHeardPart;                            // Live: the part in your ears
  std::map<std::string, std::string> fHeardHeld;     // and those of the held tracks
  bool fMutesOver = false;                           // some typed Mute is a part's, not the song's
  void mixSet(const char* label, int track, const char* key, fm::Value v);  // track -1: a top-level key; null v erases
  void editFx(const char* label, int track, const std::function<void(std::vector<fm::Value>&)>& f);
  fm::Store fStore;
  void putHistory(const fm::pf::History& h);
  fm::pf::History history4File() const;
  mutable fm::pf::PieceCache fPieces;  // the pieces of the last save: what did not change since is not written out again
  std::map<std::string, fm::Value> fVersions;      // versions made since the file was read (they share all that did not change)
  mutable std::set<std::string> fFileIds;          // the versions in fFile
  mutable bool fFileIdsKnown = false;
  fm::pf::Song fFile;  // the file as read (raw copies of audio and unchanged pieces on save)
  uint64_t fSavedSeq = 0;
  fm::Value fSavedRoot;  // the song as it was at fSavedSeq
  bool fViewDirty = false;
  void openPlugs(bool tidy);
  void settlePlugs(fm::Tx& tx);
  fm::Value plugsInScene(const fm::Value& scene) const;
  uint64_t fOpenNo = 0;
  std::set<std::string> fPlugKeys;
  std::map<std::string, std::string> fPlugFrom;  // a copy -> the key it was made from, until its settings are known
  bool fLive = false;
  bool fAutoStays = false;
  fm::Value fCarryRoot;                         // the song before the clips in the hand moved
  std::map<std::string, std::string> fCarryOf;  // a copy made since -> the clip it is a copy of
  int fCarryLeft = 0;
  std::set<std::string> fCarryShow;             // lanes that got something on another track
  std::map<std::string, std::vector<Pt>> lanesAfter(const fm::Value& song, const std::vector<TryMove>& moved, const std::vector<TryMove>& cleared) const;
  void carryFrom(bool live);
  void carryLanes(fm::Tx& t, bool live);
  fm::Value withLanes(const fm::Value& clip, const std::string& track) const;  // a copied clip with the automation over it
  struct PastedLanes { fm::Value lanes; std::string track; double at = 0, len = 0; };
  void pasteLanes(fm::Tx& t, const std::vector<PastedLanes>& in);
  void holdFlags();
  std::string named(const char* own) { return fLabel.empty() ? std::string(own) : std::exchange(fLabel, {}); }  // label()'s name for the next step, else its own
  fm::Tx tx(const char* label, bool live);
  bool done(fm::Tx& t, bool live);
  std::unordered_map<std::string, std::string> fWav;  // buffer id -> wav file name in the audio dir (or an absolute path)
  std::string fAudioDir;
  mutable std::unordered_map<std::string, std::string> fCovers;  // cover pictures seen in this session (SHA-256 -> JPEG or PNG bytes)
  void addCover(std::vector<fm::pf::SaveInfo::Part>& parts) const;
  void readEven();
  std::set<std::string> fRecorded;                    // the buffers addRecording made (this run)
  std::vector<fm::pf::SaveInfo::Part> fNewParts;      // audio added since the file was read (written at the next save)
  fm::Value sceneFrom(const fm::Value& song, double sr, const std::string& audioDir, const PlayClips* over = nullptr, const BouncePart* part = nullptr) const;
};

// a stored clip cut `loc` beats after its start: both pieces, envelopes and fades included
const std::vector<std::string>& loopEnvKeys();                      // vol, pan, cut, res
double envLoopLen(const Clip& c, const std::string& key);           // the envelope's own length, or the clip's
std::vector<Pt> loopEnvWindow(const std::vector<Pt>& pts, double L, double ph, double len);  // ph..ph+len of dots that repeat every L beats, from 0
fm::Value bakeLoopEnv(const fm::Value& clip, double from);          // own-length envelopes written out over the clip; from = beats since the launch point
std::vector<Pt> loopEnvShape(const std::string& key, const std::string& shape, double L);  // up down tri sine gate flat
fm::Value ptsValue(const std::vector<Pt>& pts);
// cut `loc` beats after its start, where it stands in the song (the tempo changes: see cutClip)
void cutClipBy(const fm::Value& c, double loc, fm::Value& a, fm::Value& b, const TempoMap& tempo);
SkColor parseColor(std::string_view css, SkColor fallback);

// the file of a Cortex's model: `id` as in inst.ma, `model` = the song's own one ({name, g, b64, p64}) or nothing; "" = none
void setCortexFiles(std::function<std::string(const std::string& id, const fm::Value& model)> file);
// task ARA: when set, the first effect on an audio track that the filter says offers ARA (by its bundle path and uid)
// gets "ara":true in the scene and plays the track's clips itself (what stands before it in the chain is not heard).
// Null = off.
void setAraFilter(std::function<bool(const std::string& path, const std::string& uid)> ok);
// Settings > Audio > Internal headroom and Bit-perfect: how much quieter than its fader the master runs (-6 dB as it comes).
// The scene (playing and exports) and every live move of the master level read it here.
void setHeadroomDb(double db);
double headroomDb();
inline bool fixedSeed = true;   // Settings > Export > Fixed seed
double masterGainAt(double db);  // the master fader's dB as the engine's gain (-60 = off)

}  // namespace fn::song
