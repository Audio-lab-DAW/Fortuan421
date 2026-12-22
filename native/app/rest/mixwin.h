// Fortuan Native (task W1-E): the mix windows of the old app, each under its own name: Gain staging, Mono loss, High-pass hints,
// Level journey, Kick and bass lab, Frequency map, Why is this clipping?
#pragma once
#include <string>
#include <vector>

#include "rest/mixcalc.h"

namespace fn {
class AppCore;
namespace song { struct Track; }
}

namespace fn::rest {

void mixPlaced(AppCore& app);  // another track is selected, or the playhead was moved, started or stopped
void openGainStaging(AppCore& app);
void openMonoLoss(AppCore& app);
void openHighPass(AppCore& app);
void openJourney(AppCore& app, const std::string& track = "");  // "" = follows the selected track
void openKickBass(AppCore& app);
void openFreqMap(AppCore& app);
void openClipWhy(AppCore& app, const std::string& track = "");  // the newest place that clipped, of this track or "@master" or any
std::vector<Step> stepsOf(AppCore& app, const al::mm::Track& m, const song::Track& t);  // the level after each device of a track

}  // namespace fn::rest
