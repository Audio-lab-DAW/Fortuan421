// Fortuan Native: similar sounds, the sounds the app makes itself: an instrument as a song keeps it (a preset, or what
// the dials stand at) and one pad of the Drum kit. Each has a key that depends only on its settings (prints.h), and says
// what has to be played to hear it once. Also the lists a swap chooses from: the Drum kit's pad sounds and an instrument's
// presets.
#pragma once
#include <string>
#include <vector>

#include "devices/catalog.h"
#include "devices/own_presets.h"
#include "value.h"

namespace fn::sim {

// what is played to hear a sound once
struct Sound {
  std::string key;
  fm::Value inst;      // an instrument as the song keeps it ...
  fm::Value pad;       // ... or one pad of the Drum kit (then inst is null)
  int pitch = 60;
  double hold = 1;     // seconds the key is held
  bool kit = false;    // a whole kit: a few of its pads one after the other
};
constexpr double kListenSecs = 2;  // how much of every sound is listened to

std::string instKey(const fm::Value& inst);  // "i:<type>:<hash>"; "" = no instrument, or one the app cannot play by itself
std::string padKey(const fm::Value& pad);    // "p:<hash>"; "" = an empty pad or a slice of a recording
Sound soundOfInst(const fm::Value& inst);    // key "" = cannot be heard this way
Sound soundOfPad(const fm::Value& pad);
// the part of a pad that is its sound (type, tune, dec, tone, kp, k); level, pan, mute, choke, name and lock are the pad's
fm::Value padSoundOf(const fm::Value& pad);
// the pad with another sound: it keeps its level, pan, mute, choke and lock
fm::Value padWith(const fm::Value& pad, const fm::Value& sound, const std::string& name);

// ---- what a swap chooses from
struct PadChoice {
  std::string key, name, from;  // from: "Deep house, soft" (the kit), "Kick", "Kick designer"
  fm::Value sound;              // padSoundOf of it
};
// every sound a pad can make without a recording: the pads of the built-in kits, the kick pads' own kicks and the Kick
// designer's presets; each sound once. Made at the first call.
const std::vector<PadChoice>& padChoices();

struct PresetChoice {
  std::string key, id, name;    // id as DeviceState::preset has it (own presets: "my:" + name)
  fm::Value inst;
};
// the presets of an instrument that the app can play by itself (not the ones that wait for a sample of the user)
std::vector<PresetChoice> presetChoices(const dev::DeviceDef& d, const dev::OwnPresets* own);
// instruments whose sound is a recording: the swap changes the recording, not the preset
bool playsSample(const std::string& type);
// instruments the app cannot hear by itself (a microphone, a plug-in, a model that is downloaded)
bool canListen(const dev::DeviceDef& d);

}  // namespace fn::sim
