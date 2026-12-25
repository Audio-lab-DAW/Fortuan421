// Fortuan Native: note lengths for every dial that counts ms, seconds or Hz (its right-click menu > Note length). The
// length is worked out at the song's tempo, a rate as one turn a note. The song keeps the choice beside the number, on the
// device: noteLen = {"time": 0.5} in beats (a modulator: on the modulator). The number stays what the engine plays; the song
// writes it anew when its tempo changes (followTempo, in every edit that changes the tempo). It holds only while the number
// is that length: a value that came from elsewhere (a turn, a preset, a controller) lets it go.
// docs/native-ui/controls.md, "Note lengths".
#pragma once
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "core/ui/widgets.h"
#include "devices/catalog.h"
#include "store.h"

namespace fn::dev {

bool timeDial(const ParamDef& q);                             // it counts ms, seconds or Hz
double noteValue(const ParamDef& q, double beats, double bpm);  // the length in the dial's own unit, wherever its travel ends
bool noteFits(const ParamDef& q, double beats, double bpm);
bool holdsNote(const ParamDef& q, double v, double beats, double bpm);  // v is that length (or the end of the travel, when it lies outside)
std::string noteShort(double beats);                          // "1/8", "1/8D" (dotted), "1/8T" (triplet), "2 bars"; "" = none of the list
// what the dial shows at place t when the device holds it to a length: "1/8", else ""
std::string noteText(const DeviceState& s, const ParamDef& q, float t);

// a device with a rhythm list of its own (Time in, Rate sync): the list and its entry that hands the time to the dial; {} = none
std::pair<std::string, std::string> freeChoice(const std::string& type, const std::string& key);

// "Note length" with every length the dial can reach, straight, dotted and triplet. held = the one it is held to (0 = none);
// stop = let it go, the number stays (null: this dial takes the number once and does not follow the tempo). No label = nothing fits.
ui::MenuItem noteMenu(const ParamDef& q, double held, std::function<void(double beats)> pick, std::function<void()> stop);

// the modulators' own times: attack, decay, release, rate; null = another control
const ParamDef* modTime(std::string_view type, const std::string& key);

// before an edit is written: when it changes the tempo, the devices and modulators held to a note length get their new number
void followTempo(fm::Tx& tx, const fm::Value& before);

}  // namespace fn::dev
