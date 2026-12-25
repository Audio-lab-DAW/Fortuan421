// Fortuan Native: grooves in the arrangement (24 Dec 2026, song/groove.h). Right-click a clip to read its groove, put it on
// any other clip, and see in the Groove window what that did: every 1/16 with how early or late it is, and the clip under it
// before and after. The groove is a setting of the clip, so there is nothing to commit and it comes off again at any time.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "arrange/arrange.h"
#include "core/ui/widgets.h"
#include "rest/rest_util.h"
#include "song/groove.h"

namespace fn::rest {

// Everything works from an arrangement screen alone, so that the window also opens where there is no app (the Tips stage).
struct GrooveHost {
  ui::ArrangeScreen* screen = nullptr;                // has a song
  std::function<void(const std::string& why)> say;    // why something could not be done; may be empty
  std::function<void(const song::Groove& g)> show;    // a groove was extracted: open the window on it; may be empty
};
class GrooveSheet : public Sheet {
 public:
  using Sheet::Sheet;
  virtual void refresh() = 0;                         // the song or the selection changed (ArrangeScreen::onSongChanged, onSelection)
  virtual void look(const song::Groove& g) = 0;       // shows a groove that no selected clip has
};
std::unique_ptr<GrooveSheet> grooveWindow(GrooveHost h);
std::string readGroove(const GrooveHost& h, const std::string& clipId, song::Groove& out);
bool extractGroove(const GrooveHost& h, const std::string& clipId);
int putGroove(const GrooveHost& h, const std::vector<std::string>& ids, const song::Groove& g);
bool takeGrooveOff(const GrooveHost& h, const std::vector<std::string>& ids);
bool grooveOnOff(const GrooveHost& h, const std::vector<std::string>& ids);

// the same in the app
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
