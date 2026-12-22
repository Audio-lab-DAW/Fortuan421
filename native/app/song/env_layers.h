// Fortuan Native: clip envelopes as layers (the page's task TLA model, PR 395; rules in the old docs/envelope-layers.md).
//   clip.envL[k] = [{id, z, pts, s?, e?}]: pts = every dot of the layer in clip beats, s..e = its window when it was moved or
//   resized by hand (none = the whole clip, following its length). A lane (one track, one parameter) shows and plays, at every
//   moment, the layer with the highest z whose window is there. Covering, shrinking and cutting never delete a dot: the hidden
//   part returns when the cover or the edge moves away.
// Everything else is derived from the layers by deriveEnv(): the visible pieces of a lane, and each clip's visible dots
// (Clip::env, with an edge dot where a hidden dot continues past a cut).
#pragma once
#include <string>
#include <vector>

#include "song/song.h"

namespace fn::song {

constexpr double kEnvEps = 1e-6;

double envRest(const std::string& key);  // what a clip plays where no envelope lies: vol 0.75, pan 0.5, cut 1, res 0

struct EnvWin { double s = 0, e = 0; };
inline EnvWin envWin(const Clip& c, const EnvLayer& l) { return l.win ? EnvWin{l.s, l.e} : EnvWin{0, c.len}; }
void setEnvWin(const Clip& c, EnvLayer& l, double s, double e);  // the whole clip = no window of its own
double envTopZ(const Song& s);                                   // a z over every layer of the song
std::string newLayerId();

// works out one lane: t.envP[key] and the visible dots of every clip (c.env[key])
void deriveEnv(Track& t, const std::string& key);
void deriveEnv(Track& t);  // every key its clips have

// what a clip plays of one parameter: the pieces over it (a neighbour's block that reaches over it included), and the rest value
// where none lies. Empty = the clip has no envelope there.
std::vector<Pt> envPlay(const Track& t, int clip, const std::string& key);

// a clip's visible dots were edited as one list (menus, the Automation editor): puts the list back into the layers. Dots go to
// the piece they lie in (or the nearest one, whose window grows); hidden dots stay. A clip without layers gets one.
std::vector<EnvLayer> layersFromDots(const Track& t, int clip, const std::string& key, const std::vector<Pt>& dots);

// one piece as absolute dots between a and b (song beats), with a dot on both ends; for Merge
std::vector<Pt> pieceDots(const Track& t, const EnvPiece& p, double a, double b, double rest);

}  // namespace fn::song
