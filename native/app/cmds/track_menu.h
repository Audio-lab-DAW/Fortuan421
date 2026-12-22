// Fortuan Native (task RST-A): the track menus of the web app (right-click a track header, an empty part of its row, or the
// space under the tracks), entry by entry as in /mnt/project-files/restore/old-right-click-menus.md, and what they do.
#pragma once
#include <string>
#include <vector>

#include "song/song.h"

namespace fn {
class AppCore;
namespace cmds {

// gives the arrangement its track menu and the menu under the tracks; adds the commands track.freeze, track.bounce,
// track.duplicate, track.exportMidi and view.spectrumOverlay
void installTrackMenu(AppCore& app);

// records the tracks one after the other and plays the recordings instead; asks "with or without effects" first when a track
// has effects (freezeAsk). A group stands for the tracks in it. false = nothing to do (said in a notification)
bool freezeAsk(AppCore& app, const std::vector<int>& tracks);
bool freezeTracks(AppCore& app, const std::vector<int>& tracks, song::Song::Render mode);
// "Freeze up to here": the track and its effects up to and with fx (its id) are recorded, the later effects stay live
bool freezeUpTo(AppCore& app, int track, const std::string& fx);
bool unfreezeTracks(AppCore& app, const std::vector<int>& tracks);
bool bounceTrack(AppCore& app, int track);  // to a new audio track under it; the original is muted
// a track's automation for a recording of it: its fader, pan and sends stay with the live track; fxToo false = its effects too
std::string recordingAuto(const song::Song& S, int track, bool fxToo);
bool freezing();                            // a recording for one of these is being made
// the track's notes as a MIDI file; "" = a file dialog asks where
bool exportTrackMidi(AppCore& app, int track, const std::string& path = "");

}  // namespace cmds
}  // namespace fn
