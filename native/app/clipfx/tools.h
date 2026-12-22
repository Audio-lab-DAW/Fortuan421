// Fortuan Native (task NGP clipfx): clip edit commands over ClipModel: Strip silence (the page's #cdmWin), Bounce in place
// and Consolidate (#bncWin), Commit / Uncommit of the clip devices (c.cdu), copy / paste of a Clip FX chain.
#pragma once
#include <string>
#include <utility>
#include <vector>

#include "clipfx/audio.h"
#include "clipfx/model.h"
#include "clipfx/settings.h"

namespace fn::clipfx {

struct StripOpts { double thrDb = -45, minSilence = 0.2, pad = 0.01, padAfter = 0.03, minSound = 0.002; };  // seconds; pad = before a part
// the parts of a with sound: [start, end) in seconds
std::vector<std::pair<double, double>> soundRegions(const Buf& a, const StripOpts& o);
// how many clips Strip silence would leave (0 = nothing to strip / no audio)
int stripPreview(ClipModel& m, const std::string& clipId, const StripOpts& o);
bool stripSilence(ClipModel& m, const std::string& clipId, const StripOpts& o);
// the same in two steps for the window: the clips' loudness is read once, the settings only look at it again
struct StripClip { std::string id; std::vector<float> peak; double seconds = 0, block = .001; };  // the loudest sample of every block
std::vector<StripClip> stripRead(ClipModel& m, const std::vector<std::string>& ids);
std::vector<std::pair<double, double>> stripKeep(const StripClip& c, const StripOpts& o);  // the parts that stay, seconds
struct StripResult { int cut = 0; double seconds = 0; bool allSilent = false; };
StripResult stripApply(ClipModel& m, const std::vector<StripClip>& clips, const StripOpts& o);  // one undo step

// a clip's audio as it sounds: its render (or recording) of the used part, with gain and fades when `withLevel`
Buf clipSound(ClipModel& m, const std::string& clipId, bool withLevel);
// the page's cdsF: fade shape (u 0..1, curve -1..1, S-shape)
double fadeShape(double u, double curve, bool s);

struct BounceOpts { bool consolidate = false; bool withLevel = true; };
// Bounce in place: each clip becomes new audio (devices, gain, fades baked); Consolidate: the clips of one track become
// one clip from the first start to the last end. Returns how many clips were made.
int bounce(ClipModel& m, const std::vector<std::string>& ids, const std::string& dir, const BounceOpts& o);
// Commit bakes the clip devices into new audio and keeps the old settings in c.cdu; Uncommit brings them back
bool commit(ClipModel& m, const std::string& clipId, const std::string& dir);
bool uncommit(ClipModel& m, const std::string& clipId);

// the Clip FX chain clipboard (Copy chain / Paste)
void copyChain(ClipModel& m, const std::string& clipId);
bool pasteChain(ClipModel& m, const std::vector<std::string>& ids);
bool hasChain();

// set keys of c.cd (merged into what is there; a null value removes the key)
bool setCd(ClipModel& m, const std::string& clipId, const KeyEdits& keys, const char* label, bool live = false);

}  // namespace fn::clipfx
