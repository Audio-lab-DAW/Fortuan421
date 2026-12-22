// Fortuan Native (task W1-E): the Mix check window: what to fix, levels, the frequency map, kick and bass, where it clipped.
#pragma once
#include <string>
#include <vector>

#include "rest/mixfind.h"

namespace fn {
class AppCore;
}

namespace fn::rest {

void openMixCheck(AppCore& app, const std::string& tab = "fix", const std::string& kind = "");  // tab: fix levels map kick clips
std::vector<Finding> mixFindings(AppCore& app);              // of the newest measurements (empty when there are none)
bool applyFix(AppCore& app, const Finding& f);               // one undo step
void showFinding(AppCore& app, const Finding& f);            // selects its track and goes to the place
std::string mixAnswer(AppCore& app, const std::string& kind);  // the assistant's words (starts a pass when there is none)

}  // namespace fn::rest
