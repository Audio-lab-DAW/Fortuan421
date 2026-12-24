// Fortuan Native: the clip's right-click menu as the old web app had it (clip_menu.cpp) and the windows it opens
// (clip_windows.cpp): Bounce to audio, Convert to MIDI, Slice.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "files/audio.h"
#include "song/song.h"

namespace fn {
class AppCore;
}
namespace fn::rest {

// ---- commands of the menu (one undo step each; false = nothing changed)
void warpReset(AppCore& app, const std::string& id);
bool warpAuto(AppCore& app, const std::string& id);                     // Beats for drums, Complex for everything else
void warpFit(AppCore& app, const std::vector<std::string>& ids);         // the same mode for clips that just got their warp, without a word
int warpToHits(AppCore& app, const std::string& id);                    // a warp marker on every hit; how many were new
int quantizeAudio(AppCore& app, const std::string& id, double grid, double strength);  // one hit per grid line moves onto it
bool warpToBeats(AppCore& app, const std::string& id, bool markers);    // markers on every beat, or only the tempo
bool reverseClips(AppCore& app, const std::vector<std::string>& ids);
bool cropAudio(AppCore& app, const std::string& id);                    // new audio with only the used part
bool normalizeClips(AppCore& app, const std::vector<std::string>& ids, double db);
bool crossfade(AppCore& app, const std::string& id, bool linear);       // with the next clip, or between the selected ones
bool chordsToLane(AppCore& app, const std::string& id);
std::vector<std::string> sameClips(const song::Song& s, const std::string& id);  // the clip's copies that are not linked to it

// ---- bounces: a part of the song alone as audio, then a clip of it
struct Placed { std::string name, src, dst, trackName; double at = 0, len = 0; bool keepLevel = false; std::vector<std::string> mute, remove; };
void renderPart(AppCore& app, const song::Song::BouncePart& part, double from, double to, double tail,
                std::function<void(files::Pcm)> done, std::function<void()> failed = {});  // tail in seconds
// one undo step: the audio as a clip on track `dst`, or on a new track right below `src` ("" = the end); clips muted / removed
bool placeAudio(AppCore& app, const files::Pcm& a, const Placed& p, const char* label);
// (bounce.cpp) what is picked on several tracks is rendered one track after the other and lands as one undo step
bool bounceInPlace(AppCore& app, const std::vector<std::string>& ids);   // through the track's devices, onto a new track below
bool consolidateClips(AppCore& app, const std::vector<std::string>& ids);  // one clip per track without the devices, in their place
bool pasteAsAudio(AppCore& app);  // the copied clips at the playhead, with their tracks' instruments and effects
bool bounceSelected(AppCore& app);  // the one Bounce command: the picked clips, else the selected track or group

// ---- windows
void openMidiBounce(AppCore& app, const std::string& clipId);
void openAudioToMidi(AppCore& app, const std::string& clipId);
// asks what to do with each file (add, stems, notes, tempo), then places them one after the other; track -1 = a new one
void addAudioFiles(AppCore& app, std::vector<std::string> paths, int track, double beat);
void openSlicer(AppCore& app, const std::string& clipId);
bool sampleToSampler(AppCore& app, const std::string& name, const std::string& buf);  // a sound of the song on every key of a new Sampler track

void openWarp(AppCore& app, const std::string& id);  // warp on when it was off, and the warp view inside the clip
void installClipMenu(AppCore& app);
// the pictures of a menu's icon row, for other menus with the same entries
enum class MenuIcon { Duplicate, Mute, Delete };
std::function<void(SkCanvas*, SkPoint, SkColor)> menuIcon(MenuIcon k);

}  // namespace fn::rest
