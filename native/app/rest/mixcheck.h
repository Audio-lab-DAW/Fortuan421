// Fortuan Native (task W1-E): Check my mix (the sorted list of findings) and the changes it offers.
#pragma once
#include <string>
#include <vector>

#include "rest/mixfind.h"

namespace fn {
class AppCore;
}

namespace fn::rest {

void openMixCheck(AppCore& app, const std::string& kind = "");  // Check my mix, or the window of one kind of finding
void lowCut(AppCore& app, const std::string& track, double hz);  // a gentle high-pass on its Pro EQ (one undo step)
std::vector<Finding> mixFindings(AppCore& app);              // of the newest measurements (empty when there are none)
bool applyFix(AppCore& app, const Finding& f);               // one undo step
void showFinding(AppCore& app, const Finding& f);            // selects its track and goes to the place
std::string mixAnswer(AppCore& app, const std::string& kind);  // the assistant's words (starts a pass when there is none)

}  // namespace fn::rest
