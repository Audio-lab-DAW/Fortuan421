// Fortuan Native: every knob a lane or a modulator can move, by its id (feature audit step 1, 22 Dec 2026).
//   t:<track>:vol | t:<track>:pan | t:<track>:sd-<return>      the track's volume, pan and sends
//   t:<track>:panl | t:<track>:panr                            split stereo pan: where its left and right channel sit (while it is on)
//   i:<track>:<key>                                            its instrument's knobs
//   f:<track>:<effect id>:<key>                                an effect's knobs
//   t:<track>:gain | t:<track>:width                           its own Gain (dB) and Width (%), from the channel panel
//   t:<track>:sx | t:<track>:sy | t:<track>:sz                 its place in the Stage's room: left/right, front/back, height
//   m:<track>:<modulator>:<key>                                a dial of one of its modulators (song/mod_dials.h)
// A lane's points and a modulator's depth work on 0..1 (the knob's travel); norm()/real() go between that and the value the
// device takes, map() is the same as a table for the engine. All of it reads the song value's "tracks", so the devices dock
// and the arrangement use the same functions.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "value.h"
#include "../engine/core/lfo_shop.h"

namespace fn::dev { struct ParamDef; }

namespace fn::song {

// the volume fader's travel (the page's TAPER): 0..1 -> dB (-60 = off, +6 at the top) and back
double taperDb(double n);
double taperPos(double db);
double gainPos(double gain);  // a track's volume number (a gain) -> the fader's travel

struct Knob {
  enum Kind { None, Vol, Pan, Send, Inst, Fx, Stage, Mod, Own } kind = None;
  std::string pid, track, key;  // key: vol, pan, the return's id, or the parameter's key (Stage: x, y, z; Own: gain, width)
  int ti = -1;                  // the track's place
  int fx = -1;                  // Fx: its index in the engine's scene, -1 = switched off (not in the scene)
                                // Own: 0 = its device is in the scene, -1 = it is not (at rest, and nothing moves it)
                                // Stage: the index of the track's place device there, -1 = the track is not in the room
  std::string label, device;    // "Threshold", "Compressor" ("" = the track itself)
  double value = 0;             // the song's value (real)
  const dev::ParamDef* def = nullptr;
  bool known = true;            // false: a plug-in that is not read yet, so nobody knows where it stands
  std::string plug;             // a plug-in's parameter: the plug-in's key (devices/plug_face.h); its value is not in the song
  std::string mod;              // Mod: the modulator's type
  bool front = false;           // Own: the Gain sits before the track's devices
  explicit operator bool() const { return kind != None; }
  double norm(double v) const;  // real value -> 0..1
  double real(double n) const;  // 0..1 -> real value
  double base() const { return norm(value); }
  std::string text(double n) const;  // the value as the knob shows it
  std::string name() const { return device.empty() ? label : device + " \xC2\xB7 " + label; }
};

// where a knob is looked up: the song's tracks, for a Master effect's ("f:@master:<effect id>:<key>") with the Master behind them
fm::Value knobTracks(const fm::Value& song, const std::string& pid);
Knob findKnob(const fm::Value& tracks, const std::string& pid);  // kind None: no such knob (a removed device)
std::string pressureKnob(const fm::Value& tracks, int track);    // the instrument's knob a pad's pressure moves by itself; empty: none
std::vector<Knob> knobsOf(const fm::Value& tracks, int track, bool mainFirst = false);   // volume, pan, sends, instrument, effects in chain order, modulators (mainFirst: a device begins with its two main dials, as controllers show it)
bool playsAsKit(const std::string& preset, const std::string& name);  // an instrument with 16 pads: a kit of Fortuan's, or a plug-in named like one
std::string splitLabel(const std::string& pid);  // the name of a lane whose split pan is switched off (else the id itself)
std::string pidTrack(const std::string& pid);                    // the track's id in a knob id
bool pidUses(const std::string& pid, const std::string& trackId);  // the knob sits on this track, or sends to it

// a modulator that moves a knob: how far it can push it (in knob travel, around the base), and where it stands now
struct ModReach {
  bool any = false;
  double lo = 0, hi = 0;
  bool live = false;   // now is known here: song-synced LFO, Random and Steps, a Vector Map the engine plays
  double now = 0;
  // for the picture in a dial (Ilja, 22 Dec 2026: always show it moving): `shown` = now can be drawn, exactly (live) or
  // as near as the app can tell (an LFO in Hz, one that notes restart). `wave` = w holds the sum of the LFOs, Randoms
  // and Steps over one cycle of the slowest around now (w[kWave / 2] is now), in knob travel like `now`.
  static constexpr int kWave = 25;
  bool shown = false, wave = false;
  float w[kWave] = {};
};
// one LFO, Random or Steps: its value (-1..1, one-sided 0..1, without its amount) after x cycles, as 421Thalamus runs it
double modAt(const fm::Value& mod, double x);
// the same for a picture that asks for many places: read from the song once. plain: before its two tools
struct ModWave {
  explicit ModWave(const fm::Value& mod, bool plain = false);
  double at(double x);

 private:
  enum { None, Lfo, Rnd, Steps, Pass } fType = None;
  int fSh = 0, fN = 16;
  double fSd = 0, fPh = 0, fGl = 0, fSa = 0, fFast = 1, fLater = 0;
  bool fUni = false, fUp = false;
  double fSt[16] = {};
  al::shop::Par fPar;
  al::shop::Shop fShop;
  double wave(double x) const;
};
// what a copy of a modulator does differently (song/mod_dials.h), as the engine is told
struct ModTwist { double fast = 1, later = 0, most = 1; bool up = false; };  // later: 0..1 of most
ModTwist modTwist(const fm::Value& mod);
double keySpan(const Knob& k);                        // a knob that moves a pitch: its range in semitones, else 0 (a fine tuning in cents never gets to the next note)
int modKeyed(const fm::Value& mod);                   // In key: 0 off, 1 the song's key, 2 the chords of the chord lane
// where a round of the part that is heard begins, how long it is, which round it is; len 0 = there is none (docs/native-ui/live-part-mix.md)
struct PartAt { double a = 0, len = 0; int round = 1; };
double modCycles(const fm::Value& mod, double beat, const PartAt* part = nullptr);  // the cycles at a beat; -1 = only the engine knows (Hz, notes, sound)
bool modByPart(const fm::Value& mod);                // it goes by the part: starts again with it, or counts its rounds
bool modOff(const fm::Value& mod);                    // switched off: it moves nothing
// sec: the song's seconds at that beat (a Vector Map runs by them), -1 = not known
// bps: beats a second there (an LFO in Hz is drawn by it), 0 = not known
ModReach modReach(const fm::Value& track, const std::string& pid, double beat, double sec = -1, double bps = 0, const PartAt* part = nullptr);
// the engine's "mods" list for a knob ("" = nothing moves it). tracks: to check a Sidechain's source
// secs, beats: how long the song is (a Vector Map's movement, and that of a modulator whose speed is moved, are worked out so far
// ahead). lane: what a knob's lane says to the engine, "\"pts\":[beat,value,curve, ...]", or "\"b\":value" in the hand, "" = no lane
using LaneText = std::function<std::string(const std::string& pid)>;
std::string modsJson(const fm::Value& tracks, int track, const std::string& pid, double secs = 240, double beats = 1024, const LaneText& lane = nullptr);
// every knob id some modulator of the song moves
// the choices that a track's Morph pads switch, as entries of the engine's list ("" = none; song/morph.h)
std::string morphChoices(const fm::Value& tracks, int track, double secs = 240, double beats = 1024, const LaneText& lane = nullptr);
std::vector<std::string> modulatedPids(const fm::Value& tracks);
// what follows {"n":.. in the engine's 'auto' entry and its live 'autobase' line: "\"n\":..,\"k\":..[,\"i\":..,\"key\":..][,\"from\":..]"
std::string knobAddress(const Knob& k);
// a live 'params' entry that sets the knob to n (0..1). gain: a volume's factor (its VCA; 0 while muted)
std::string knobParam(const Knob& k, double n, double gain = 1);

}  // namespace fn::song
