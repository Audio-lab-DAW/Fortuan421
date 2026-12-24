// Fortuan Native: Ballistic's casts in the song (devices/cast.h): a recorded sound is listened to off the frame, becomes a
// cast of the song and is played by an oscillator, all as one undo step. docs/native-ui/devices.md, "Casts".
#pragma once
#include <functional>
#include <string>

#include "devices/cast.h"
#include "files/audio.h"

namespace fn {
class AppCore;
}
namespace fn::rest {

// where the sound comes from: the song's audio by its id, a file, or samples at hand (the first that is there)
struct CastSource {
  std::string audio, file;
  files::Pcm pcm;
  std::string name;
};
struct CastMade {
  dev::cast::Listened heard;
  dev::cast::Cast cast;  // with its name and the song's audio it was made from; no number yet
};
// listens in the background; done runs on the UI thread and only when it worked (else the user was told why)
void listenToSound(AppCore& app, CastSource from, dev::cast::Settings how, std::function<void(CastMade)> done, std::function<void()> failed = {});
// one undo step: the cast is the song's under a new number and oscillator osc of the track plays it. Its number, 0 = no such track
long long playCast(AppCore& app, const std::string& track, int osc, CastMade made, const char* label);
// an instrument whose oscillator plays cast n from the start, the whole sound; back: round and round, there and back, for a
// sound that does not die away by itself. An oscillator that is down is brought up, so that it is heard
fm::Value playedFresh(const fm::Value& inst, long long n, int osc, bool back, double loopStart = .45, double loopSize = .3);
// the same for one of the app's own (cast::builtIns): only its number goes into the song. false: no such track or sound
bool playBuiltIn(AppCore& app, const std::string& track, int osc, long long number);
// both, with "Listening..." in the picture meanwhile
void castFromSound(AppCore& app, const std::string& track, int osc, CastSource from);
void castOnNewTrack(AppCore& app, CastSource from);  // a new Ballistic track that plays it, one undo step
bool listening(const std::string& track, int osc);
void editCast(AppCore& app, const std::string& track, int osc);    // cast_windows.cpp: the window that edits what it plays
void blendCasts(AppCore& app, const std::string& track, int osc);  // and the one that blends two
void installCasts(AppCore& app);

}  // namespace fn::rest
