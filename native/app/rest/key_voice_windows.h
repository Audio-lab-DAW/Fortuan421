// Fortuan Native: the windows Song key and Split into tracks, made from an arrangement screen alone, so that they also open where
// there is no app around it (the Tips stage). What reaches further comes in as functions, each of which may be empty.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "arrange/arrange.h"
#include "rest/rest_util.h"

namespace fn::rest {

class SongKeyWindow : public Sheet {
 public:
  using Sheet::Sheet;
  virtual void changed() = 0;  // the song changed (from ArrangeScreen::onSongChanged): Undo, a new track
};
// hold: the hand is on the number (true), it let go (false). The screen has a song.
std::unique_ptr<SongKeyWindow> songKeyWindow(ui::ArrangeScreen* a, std::function<void(bool)> hold = {});

struct VoiceHooks {
  bool remove = false;                                  // the choice for the first clip as it was left
  std::function<void(bool remove)> remember;
  std::function<void(const std::string& text)> say;     // the line at the end
};
// ids: MIDI clips of the screen's song, not frozen
std::unique_ptr<Sheet> voiceWindow(ui::ArrangeScreen* a, std::vector<std::string> ids, VoiceHooks h = {});

}  // namespace fn::rest
