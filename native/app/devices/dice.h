// Fortuan Native: the dice of an instrument. A roll moves its dials and choices to somewhere else; How far says whether the sound
// stays a cousin of what it was (a few dials, a little) or becomes a stranger (all of them, anywhere). A group of dials can be
// locked and stays as it is. Levels, tuning and mixes are never rolled, and neither is what decides whether the instrument sounds
// at all (its mode, its voices, a sound it was given).
#pragma once
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "devices/catalog.h"

namespace fn::dev {

struct DiceGroup {
  std::string name;  // "Filter"; with its page in front where two groups are named alike
  std::vector<std::string> dials, choices;
};
std::vector<DiceGroup> diceGroups(const DeviceDef& d);  // only what may roll; empty = this instrument has no dice

// inst: the instrument as the song keeps it. far01: 0..1. locked: names of groups. The same seed rolls the same sound
fm::Value rollInst(const DeviceDef& d, const fm::Value& inst, double far01, const std::set<std::string>& locked, uint32_t seed);

}  // namespace fn::dev
