// Fortuan Native (task NUI stage 6): the open song as the arrangement screen reads it.
// The song itself stays the stage 2 model's immutable value (fm::Value, native/model/); this file keeps a small typed
// copy of what the arrangement draws (tracks, clips, notes, sections, peaks), rebuilt from that value after each change.
// Changes stage 6 makes (mute, solo, tempo, loop) go into the value, so the engine's scene and a later save see them.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "include/core/SkColor.h"
#include "pf421.h"
#include "song/tempo.h"
#include "store.h"
#include "value.h"

namespace fn::song {

struct Note {
  float s = 0, l = 0, v = 1;  // beats from the clip's start (after its offset), length in beats, velocity 0..1
  uint8_t p = 60;
};

// an automation / envelope point: beat (song beats for lanes, clip beats for clip envelopes), value 0..1, bend
struct Pt {
  double b = 0, v = 0, c = 0;
  fm::Value raw;  // the point as read (its other keys travel through edits)
  std::string s;  // segment shape (song/shape.h): "" = bent by c; h sc st sn pu
  bool edge = false;  // worked out where a clip envelope is cut (song/env_layers.h), not a dot of the song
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
};

struct Clip {
  std::string id, name, buf;  // buf = the audio clip's buffer id ("" for MIDI)
  double start = 0, len = 4, off = 0, dur = 0, gain = 0;
  double fi = 0, fo = 0;       // fade in / out, beats (audio clips)
  double fic = 0, foc = 0;     // fade curves (-1..1, exponent 4^-v) and S shapes (task NGP clipfx: played by the engine)
  bool fis = false, fos = false;
  std::string rg;              // repeat chain id (corner-notch / Logic-edge repeats: one clip made of repeats)
  double rgL = 0;              // the chain's repeat length
  std::string link;            // linked copies share this id (c.link); the arrangement shows a chain mark
  bool mute = false, midi = false;
  std::vector<Note> notes;
  int lo = 127, hi = 0;  // the notes' pitch range
  std::unordered_map<std::string, std::vector<Pt>> env;  // clip envelopes by key (vol pan cut res, e:<param>): visible dots
  std::unordered_map<std::string, std::vector<EnvLayer>> envL;  // their layers, what the song keeps (song/env_layers.h)
  std::unordered_map<std::string, bool> envOff;          // bypassed envelopes
  bool warpOn = false;
  std::string warpMode;
  std::vector<WarpPt> warp;
  bool pitchEdit = false;  // has a Pitch Editor (c.cd.pe)
};

// one automation lane under a track: a clip-envelope key (vol, pan, cut, res) or a parameter lane "p:<id>"
struct Lane {
  std::string key, label;
  bool param = false, off = false;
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

struct Track {
  std::string id, name, kind, grp;
  std::string out;                                      // "" = its group or the master, "master", or a track id
  std::string mxv;                                      // the Mixer picture of its own (t.mxv, the old app's names: wave, meter, spec, sgram, stereo, fun; field), "" = the Mixer's
  std::string vca;                                      // the VCA it belongs to (t.vca), "" = none
  std::vector<std::pair<std::string, double>> sends;    // return id -> level 0..1 (t.sends)
  std::vector<std::string> sendPre;                     // returns whose send is taken before the fader (t.sendPre)
  std::vector<Fx> fx;
  float mxw = 0;                                        // the Mixer strip's own width (t.mxw), 0 = the Mixer's width
  SkColor color = 0xff7a8bff;
  int depth = 0;  // how many groups it sits in
  bool mute = false, solo = false, bus = false, group = false, fold = false;
  bool hidden = false;  // inside a folded group
  std::vector<Lane> lanes;
  bool read = true;                                     // off: the track's lanes and envelopes are kept, not played
  bool clipWrite = false;                               // volume and pan moves go into the playing clip's envelopes
  bool autoArm = false;                                 // the header's pencil: moves are written on this track while playing
  double vol = 0.8, pan = 0;
  std::vector<Clip> clips;
  std::unordered_map<std::string, std::vector<EnvPiece>> envP;  // the clip envelope lanes' visible pieces, by key, in time order
};

struct Section {
  std::string name;
  double start = 0, len = 4;
  SkColor color = 0xff4cc9f0;
};

// a waveform overview: N min/max pairs over the whole buffer (the .421's peaks/<id>.pk, or made from decoded audio)
struct Peaks {
  std::vector<int16_t> mm;  // 2N: min, max (value = sample * 32767)
  double frames = 0, sr = 48000;
  int n() const { return (int)mm.size() / 2; }
};

// Audio a song file carries (a .421's audio/ parts), decoded to float on demand.
struct Audio {
  std::string id, part, enc;
  double sr = 48000;
  int ch = 1;
  int64_t len = 0;
};

// The clip launcher (S.ses, task FT-F8): scenes down, tracks across, slots hold normal clips (start 0, len = loop length).
// Scenes named "Dock N" are the loop dock's loops (one per track and scene).
struct SesScene { std::string id, name; };
struct Session {
  std::vector<SesScene> scenes;
  std::unordered_map<std::string, std::unordered_map<std::string, Clip>> slots;  // track id -> scene id -> clip
  double q = 1;  // launch quantise: 0 now, -1 one beat, 1 / 2 / 4 bars
  const Clip* slot(const std::string& track, const std::string& scene) const {
    auto a = slots.find(track);
    if (a == slots.end()) return nullptr;
    auto b = a->second.find(scene);
    return b == a->second.end() ? nullptr : &b->second;
  }
  static bool isDock(const SesScene& s) { return s.name.rfind("Dock ", 0) == 0; }
  bool anyDock() const { for (auto& s : scenes) if (isDock(s)) return true; return false; }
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
  uint64_t versionSeq = ~0ull;  // the state the Time Machine kept last (core/song_versions.cpp), ~0 = none since the song opened
  bool versionsRead = false;    // the versions in the song's file are in the Time Machine's list
  void setUnsaved() { fSavedSeq = ~(uint64_t)0; }  // it holds work no file has yet (a kept or imported song), until it is saved
  double bpm = 120, endBeat = 64;
  bool loopOn = false;
  double loopA = 0, loopB = 16;
  // task RST-A: tempo changes, time signatures, the part playback jumps over (none: skipB <= skipA)
  TempoMap tempo;
  SigMap sigs;
  double skipA = 0, skipB = 0;
  bool setTempoMap(const std::vector<TempoPt>& L, bool live, const char* label = "Tempo change");  // [0] = the first tempo
  bool setSigMap(const std::vector<SigPt>& L, bool live, const char* label = "Time signature");
  bool addSig(double beat, int n, int d);  // from the bar line nearest to the beat
  bool setSkip(double a, double b);        // b <= a: nothing is skipped
  std::vector<Track> tracks;
  std::vector<Section> sections;
  std::string masterMxv;  // S.mxvM: the Master's picture, "" = none
  double masterDb = 0;   // S.master, -60 (off) .. +6
  std::vector<Fx> masterFx;  // S.mfx
  std::unordered_map<std::string, Peaks> peaks;  // by buffer id
  std::unordered_map<std::string, Audio> audio;  // by buffer id
  std::unordered_map<std::string, std::vector<Pt>> pauto;  // parameter lanes by id ("t:<track>:vol", ...)
  std::unordered_map<std::string, std::string> pautoL;     // their labels
  std::vector<ArchEntry> arch;
  Session ses;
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
  bool dirty() const { return fStore.seq() != fSavedSeq; }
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
  // tracks (sceneJsonOnly); held, heldV: the knob in the hand while its lane is written; pids: which knobs are in the list
  struct AutoArgs { std::vector<std::string> only; std::string held; double heldV = 0; std::vector<std::string>* pids = nullptr; };
  std::string autoListJson() const { return autoListJson(AutoArgs()); }
  std::string autoListJson(const AutoArgs& a) const;
  double liveGain(int track) const;
  // sends at 0 that a lane or a modulator opens: they need their connection in the engine's scene
  std::vector<std::string> sendLinks() const;
  // ---- arrangement edits (stage 7). Each is one undo step; live = part of a drag (one step from press to release,
  // the caller passes absolute values computed from the press and calls endGesture() on release)
  struct ClipMove { std::string id; double start = 0; int track = -1; };
  bool moveClips(const std::vector<ClipMove>& m, bool copy, bool live, std::vector<std::string>* newIds = nullptr);
  bool setClipEdges(const std::string& id, double start, double len, bool live);  // resize; the left edge moves the offset
  bool repeatClip(const std::string& id, double end, bool live);                  // the chain of repeats reaches `end`
  bool setFades(const std::string& id, double fi, double fo, bool live);
  // moves the clips to a new track of the first one's kind at `row` (an instrument track copies the instrument); its name, "" = nothing done
  std::string clipsToNewTrack(const std::vector<std::string>& ids, int row, bool live);
  bool setFadeCurve(const std::string& id, bool in, double curve, bool live);  // -1..1, 0 = straight; takes the S shape off
  int splitClips(const std::vector<std::string>& ids, double at);
  bool glueClips(const std::vector<std::string>& ids);
  // task NGP3: 0 insert a gap of (b - a) at a, 1 delete [a, b) and close the gap, 2 duplicate [a, b) after itself; one undo step
  bool editTime(int op, double a, double b);
  bool deleteClips(const std::vector<std::string>& ids);
  std::vector<std::string> duplicateClips(const std::vector<std::string>& ids);
  bool muteClips(const std::vector<std::string>& ids);
  bool unchainClips(const std::vector<std::string>& ids);  // repeats become separate clips
  std::vector<fm::Value> copyClips(const std::vector<std::string>& ids, double& firstBeat, int& firstTrack) const;
  std::vector<std::string> pasteClips(const std::vector<fm::Value>& clips, const std::vector<int>& trackOffsets, double at, int track);
  bool cropClips(const std::vector<std::string>& ids, double a, double b);
  bool splitAtHits(const std::string& id, double minGap);  // audio: cuts at the loud starts the peaks show
  bool setFold(int track, bool fold);
  // stage 9: a track's "inst", "fx" or "mods" value from the devices dock (live = one undo step while a dial drags)
  bool setTrackDevices(int track, const char* key, fm::Value v, bool live);
  // any knob of song/knobs.h by its id, v = the real value; live = part of one turn (endGesture() ends the undo step)
  bool setKnob(const std::string& pid, double v, bool live);
  bool moveTrack(int from, int to, const std::string& grp);  // `to` = the index it goes before (in the list without it)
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
  bool removeLane(int track, const std::string& key, bool archive);
  bool setWarp(const std::string& clipId, bool on, const std::vector<WarpPt>* pts, bool live);
  // ---- the clip launcher (stage 11), each one undo step
  std::string addScene(const std::string& name);
  bool renameScene(const std::string& id, const std::string& name);
  bool deleteScene(const std::string& id);
  bool moveScene(const std::string& id, int dir);
  std::string duplicateScene(const std::string& id);
  int scenesFromSections();                                   // one scene per section; returns how many were added
  bool newSlotClip(const std::string& track, const std::string& scene, double len);  // an empty MIDI loop
  bool slotFromClip(const std::string& clipId, const std::string& scene, bool move);  // arrangement clip -> its track's slot
  bool clearSlot(const std::string& track, const std::string& scene);
  bool setSlotLen(const std::string& track, const std::string& scene, double len);
  bool setQuant(double q);
  bool moveSlot(const std::string& track, const std::string& from, const std::string& to, bool copy);  // drag a slot to another scene row
  bool setSlotName(const std::string& track, const std::string& scene, const std::string& name);
  std::string dockClip(const std::string& clipId);            // a copy of the clip becomes a loop in the dock; returns the scene id
  bool placeScene(const std::string& scene, double at);       // the scene's clips become song clips at `at`
  // the engine's node text {"clips":[...]} for a track playing the song's own clips, or one slot clip looped from `at` for `span` beats
  std::string trackClipsJson(const std::string& track) const;
  std::string slotClipsJson(const std::string& track, const std::string& scene, double at, double span) const;
  void endGesture() { fStore.closeStep(); fLive = false; }
  // a track's knob (stage 7b: "pan" -1..1, "vol" 0..1 fader position) as one undo step, or part of a drag (live)
  bool setTrackValue(int track, const char* key, double v, bool live);
  const std::vector<Pt>* lanePoints(int track, const std::string& key, const std::string& clipId) const;

  // ---- notes (stage 10): a MIDI clip's notes as the piano roll edits them. s = clip beats as stored (before the clip's
  // offset), m = muted, qo/ql = how far quantize moved the start / length (Back to played timing adds them back)
  struct ENote {
    double s = 0, l = 0.25, v = 0.8;
    int p = 60;
    bool m = false;
    double qo = 0, ql = 0;
    fm::Value raw;  // the note as read: its other keys (glide nex, chance ch, ratchet rt, condition cd) travel along
  };
  std::vector<ENote> clipNotes(const std::string& clipId) const;
  // writes the whole list (sorted by start); the clip grows to whole bars when notes end past it (the page's fitClip)
  bool setClipNotes(const std::string& clipId, std::vector<ENote> ns, bool live, const char* label = "Edit notes");
  std::string addMidiClip(int track, double start, double len);
  // ---- the chord lane (stage 10): S.chords [{b,l,r,q}] in song beats, r = root pitch class, q = maj min dim aug sus2
  // sus4 maj7 min7 dom7 (the page's FTC.Q ids). One transaction per write.
  struct LaneChord { double b = 0, l = 4; int r = 0; std::string q = "maj"; };
  std::vector<LaneChord> chords() const;
  bool setChords(std::vector<LaneChord> cs, const char* label = "Edit the chord lane");
  // stage 10b: generic edits of one track / clip value (one undo step; f returns false = nothing changed). Keys the typed
  // copy does not know (steps, chf, tk, clnG ...) live only in the value and travel through every edit and save.
  bool editTrack(int track, const char* label, const std::function<bool(fm::Value&)>& f);
  void setTop(const char* key, fm::Value v, const char* label);  // a key of the song itself; null = taken out. One undo step
  bool editClip(const std::string& clipId, const char* label, const std::function<bool(fm::Value&)>& f);
  fm::Value clipValue(const std::string& clipId) const;
  // task NGP7: linked copies: each pair (a[i], b[i]) shares one link id (a's, or a new one); notes edits reach every copy.
  // unlinkClips: the clips are unique again. One undo step each; false = nothing changed.
  bool linkClips(const std::vector<std::string>& a, const std::vector<std::string>& b);
  int unlinkClips(const std::vector<std::string>& ids);
  fm::Value trackValue(int track) const;
  static fm::Value notesValue(const std::vector<ENote>& ns, double* end = nullptr);  // sorted, rounded, as setClipNotes writes  // an empty MIDI clip; "" when the track is not an instrument

  // finds a clip by id: track and clip index, false when gone
  bool findClip(const std::string& id, int& track, int& clip) const;
  int trackIndex(const std::string& id) const;

  // ---- changes (into the song value, then the typed copy is rebuilt)
  void setTrackFlag(int track, const char* key, bool on);  // "mute" | "solo"
  void setBpm(double bpm);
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
  void setSongKey(const char* key, fm::Value v);                // any top-level key (S.snaps, S.hg...)
  void setMixValue(int track, const char* key, fm::Value v);  // any track key (snapshot recall)
  void recallMix(const fm::Value& tracksById, const fm::Value& master, bool lv, bool pn, bool ms, bool sd, bool fx);

  // ---- undo names: label() names the next Mixer step, amendNext() merges it into the newest
  void label(const std::string& l) { fLabel = l; }
  void amendNext() { fAmend = true; }
  // task NGP5 (macros): the undo steps made since there were `steps` become one step named `label`
  bool squashSince(size_t steps, const std::string& label);  // the next change merges into the newest undo step (a slider drag)
  const fm::Store& history() const { return fStore; }
  double vcaGain(const Track& t) const;  // the track's VCA level (1 = none)
  struct Vca { std::string id, name; double db = 0; bool mute = false; };
  std::vector<Vca> vcas;

  // The engine's scene (fm::scene, the C++ nbScene) as JSON text. audioDir: where the WAV files of the audio clips are
  // (written by writeAudio); "" = audio tracks go without clips.
  std::string sceneJson(double sampleRate, const std::string& audioDir) const;
  // the same with only these tracks audible (a stem export: every other track is muted, group and return buses stay)
  std::string sceneJsonOnly(double sampleRate, const std::string& audioDir, const std::vector<std::string>& trackIds) const;

  // ---- new audio (stage 16: recordings, imported files). The audio is written into the song file at the next save (FLAC
  // part), and as a WAV into the audio folder now so the engine plays it. Returns the buffer id ("" = failed).
  std::string addAudio(const std::vector<float>& L, const std::vector<float>& R, double sr, std::string& err);
  // the same with the caller's buffer id (Bounce / Commit name theirs); "" when the id is taken or not [A-Za-z0-9_-]
  std::string addAudioAs(const std::string& id, const std::vector<float>& L, const std::vector<float>& R, double sr, std::string& err);
  // one undo step: an audio clip of buffer `buf` (len in beats from its frames) on `track` at `beat`; track < 0 = a new
  // audio track named `name` at the end. Returns the clip id ("" = failed); *trackOut = the track it went on.
  std::string addAudioClip(int track, const std::string& buf, double beat, const std::string& name, int* trackOut = nullptr);
  const std::string& audioDir() const { return fAudioDir; }
  // the pictures saved at the front of every .421 (preview/icon.png 512x512, preview/wide.png 1280x720, read by the
  // Finder / Explorer thumbnail extensions), as {name, png}; set by the app's file services (empty = none)
  static std::function<std::vector<std::pair<std::string, std::string>>(const Song&)> previews;
  bool hasNewAudio() const { return !fNewParts.empty(); }
  // Decodes the song's audio parts (FLAC, f32z) into WAV files in dir (once per buffer); returns how many are there.
  int writeAudio(const std::string& dir, std::string& err);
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
  // ---- warp (stage 7b): a warped audio clip plays from a render 421Thalamus makes (its 'ajob' warp / cx kinds).
  // warpJob: the job line for a clip (kind, mode, pts as seconds in the recording -> seconds of song time from the clip's
  // audio start), with key = what the render depends on; "" when the clip has nothing to render.
  std::string warpJob(const Clip& c, const std::string& audioDir, const std::string& outRaw, std::string& key) const;
  // the render's raw parts (O0 [O1], float) as a WAV; false when the file is not a whole render
  static bool warpRawToWav(const std::string& raw, const std::string& wav, double seconds, int sr);
  std::unordered_map<std::string, std::string> warpWav;  // clip id -> its rendered WAV (absolute path), used by sceneJson
  bool setWarpMode(const std::string& clipId, const std::string& mode);
  bool setClipGain(const std::string& clipId, double dB, bool live = false);

 private:
  void rebuild();
  void readTempo();
  void commitRoot(const fm::Value& R, const char* label);
  bool fAmend = false;
  std::string fLabel;
  void readSes();
  void setTrackKey(int track, const char* key, fm::Value v);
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
  bool fLive = false;
  fm::Tx tx(const char* label, bool live);
  bool done(fm::Tx& t, bool live);
  std::unordered_map<std::string, std::string> fWav;  // buffer id -> wav file name in the audio dir (or an absolute path)
  std::string fAudioDir;
  mutable std::unordered_map<std::string, std::string> fCovers;  // cover pictures seen in this session (SHA-256 -> JPEG or PNG bytes)
  void addCover(std::vector<fm::pf::SaveInfo::Part>& parts) const;
  std::vector<fm::pf::SaveInfo::Part> fNewParts;      // audio added since the file was read (written at the next save)
  std::string sceneFrom(const fm::Value& song, double sr, const std::string& audioDir) const;
};

SkColor parseColor(std::string_view css, SkColor fallback);

// task NUI13 (ARA, as the page's nbAraFx): when set, the first plug-in on an audio track that the filter says offers ARA
// (by its bundle path and uid) gets "ara":true in the scene and plays the track's clips. Null = off (the default).
void setAraFilter(std::function<bool(const std::string& path, const std::string& uid)> ok);

}  // namespace fn::song
