// Fortuan Native: one click on an instrument's preset in the Browser plays it. A short phrase that suits the sound is
// rendered in the background, with none of the song's tracks, effects or Master, and played by the engine's preview voice.
// The song stays as it is. Only while it stands: during playback the engine renders nothing on the side.
#pragma once
#include <string>

#include "devices/catalog.h"
#include "value.h"

namespace fn {
class AppCore;
}
namespace fn::rest {

void hearPreset(AppCore& app, const dev::DeviceDef& d, const fm::Value& inst);  // null inst: its own sample would have to come into the song first
void hushPreset(AppCore& app);  // stops it, also one that is still being rendered
float presetPeak();             // tests: how loud the last one was rendered (linear), -1 = none yet

}  // namespace fn::rest
