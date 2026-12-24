// Fortuan Native: grooves in the arrangement (24 Dec 2026, song/groove.h). Right-click a clip to read its groove, put it on
// any other clip, and see in the Groove window what that did: every 1/16 with how early or late it is, and the clip under it
// before and after. The groove is a setting of the clip, so there is nothing to commit and it comes off again at any time.
#pragma once
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "song/groove.h"

namespace fn {
class AppCore;
}
namespace fn::rest {

std::vector<song::Groove> readyGrooves();  // the built-in ones
// the clip's groove, as it plays now; "" = read, else why not
std::string readGroove(AppCore& app, const std::string& clipId, song::Groove& out);
bool extractGroove(AppCore& app, const std::string& clipId);  // reads it, keeps it in the song and shows it
// puts it on the clips as one undo step (audio clips get their hit markers first); how many have it now
int putGroove(AppCore& app, const std::vector<std::string>& ids, const song::Groove& g);
bool takeGrooveOff(AppCore& app, const std::vector<std::string>& ids);
bool grooveOnOff(AppCore& app, const std::vector<std::string>& ids);  // on the clip, but as it was before
std::vector<ui::MenuItem> grooveMenu(AppCore* app, const std::string& clipId, const std::vector<std::string>& sel);  // the clip menu's Groove
void openGroove(AppCore& app);
void installGroove(AppCore& app);

}  // namespace fn::rest
