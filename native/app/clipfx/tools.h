// Fortuan Native (task NGP clipfx): clip edit commands over ClipModel: Strip silence (the page's #cdmWin), Bounce
// (audio clips in place; the window and every other bounce: rest/bounce.cpp), copy / paste of a Clip FX chain.
#pragma once
#include <string>
#include <utility>
#include <vector>

#include "clipfx/audio.h"
#include "clipfx/model.h"
#include "clipfx/settings.h"

namespace fn::clipfx {

struct StripOpts { double thrDb = -40, minSilence = 0.25, pad = 0.02, minSound = 0.05; };  // seconds
// the parts of a with sound: [start, end) in seconds
std::vector<std::pair<double, double>> soundRegions(const Buf& a, const StripOpts& o);
// how many clips Strip silence would leave (0 = nothing to strip / no audio)
int stripPreview(ClipModel& m, const std::string& clipId, const StripOpts& o);
bool stripSilence(ClipModel& m, const std::string& clipId, const StripOpts& o);

// a clip's audio as it sounds: its render (or recording) of the used part, with gain and fades when `withLevel`
Buf clipSound(ClipModel& m, const std::string& clipId, bool withLevel);
// the page's cdsF: fade shape (u 0..1, curve -1..1, S-shape)
double fadeShape(double u, double curve, bool s);

struct BounceOpts { bool one = false; bool level = true; };  // level: gain and fades are baked in too (one: always)
// Bounce audio clips in place: each becomes new audio with its devices, warp, gain and fades baked in (what it was stays in
// c.cdu), or (one) the clips of one track become one clip from the first start to the last end. Returns the clips made.
int bounce(ClipModel& m, const std::vector<std::string>& ids, const std::string& dir, const BounceOpts& o);
// a bounced clip (c.cdu; older songs: a committed one) plays its original again, with its old settings
bool unbounce(ClipModel& m, const std::string& clipId);
// Commit on the Clip FX tab: a bounce that leaves gain and fades on the clip; false when there is nothing to bake
bool commit(ClipModel& m, const std::string& clipId, const std::string& dir);

// the Clip FX chain clipboard (Copy chain / Paste)
void copyChain(ClipModel& m, const std::string& clipId);
bool pasteChain(ClipModel& m, const std::vector<std::string>& ids);
bool hasChain();

// set keys of c.cd (merged into what is there; a null value removes the key)
bool setCd(ClipModel& m, const std::string& clipId, const KeyEdits& keys, const char* label, bool live = false);

}  // namespace fn::clipfx
