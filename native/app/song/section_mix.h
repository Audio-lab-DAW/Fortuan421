// Fortuan Native: a mix of its own for every section of the song (number 48 of the picks, 24 Dec 2026).
//
// A section names a mix snapshot (S.sections[i].mix = S.snaps[k].id). While the song is inside it, volume, pan, sends, Mute, Solo,
// the Master's level and the effects' switches and dials stand as that snapshot has them; outside every such section the song's own
// values count. Several sections may share one mix.
//
//   the engine   gets it as steps in its automation list (Song::autoListJson), so what plays, exports and stems are the same
//   the fade     S.mixFade, in bars (0 to 1), begins where the section begins
//   lanes win    a knob with an automation lane that rules follows its lane; only a Mute of the section still silences the track
//   the screen   shows Song::shown(): the song with the mix of the section the playhead is in laid over it
//   the hand     writes into that mix (Song::putMix); outside, into the song
//
// Not part of a section's mix: what a snapshot does not hold (instruments, routing, the Master's effects), settings that are names
// or lists (a filter's type, an EQ's bands), plug-ins' dials, where a send is taken (before or after the fader), the switches of
// devices that change notes or time. Tracks and effects added after the snapshot was taken stand as in the song.
#pragma once
#include <string>
#include <vector>

#include "value.h"

namespace fn::song {

struct MixPlan {
  struct Seg { double b = 0; int m = 0; double fade = 0; };  // from this beat on mix m (0 = the song's own), faded in over `fade` beats
  // one knob that is not the same in every mix: its real value in each
  struct Var {
    enum Kind { Vol, Pan, Send, Fx, Gate, Master } kind = Vol;
    std::string pid;        // as in knobs.h; "ms" = the Master's level, "f:<track>:<effect>:@on" = an effect's switch
    int ti = -1;            // the track's place, -1 = the Master
    std::vector<double> v;  // one per mix; Vol: the fader, without Mute and Solo; Master: dB
  };
  std::vector<std::string> ids;               // the snapshots, [0] = "" (the song's own)
  std::vector<fm::Value> d;                   // what they hold ({tracks, master}), [0] = null
  std::vector<Seg> segs;                      // in time order, the first from the song's start
  std::vector<Var> vars;
  std::vector<std::vector<char>> mute, solo;  // [mix][track]
  explicit operator bool() const { return ids.size() > 1; }
  const Var* var(const std::string& pid) const;
  int mixAt(double beat) const;
  double at(const std::vector<double>& v, double beat) const;  // a value per mix, at a beat, with the fade
};

// a track as a mix has it. mix: what the snapshot holds of the tracks, {id: {vol, pan, mute, solo, sends, fx}}
fm::Value mixedTrack(const fm::Value& track, const fm::Value& mix);
bool mixSwitches(const std::string& fxType);  // a section can switch this effect on and off

}  // namespace fn::song
