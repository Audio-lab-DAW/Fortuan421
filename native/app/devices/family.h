// Fortuan Native (task W2-A): devices that do nearly the same job are one device with a mode switch.
// The song keeps the type each mode always had ("side", "duck", "ftvs"...), so old songs, their sound, presets, racks and
// controller pages stay as they are; the switch puts another type in the same place and carries over what both have.
#pragma once
#include <string>
#include <vector>

#include "devices/catalog.h"
#include "value.h"

namespace fn::dev {

struct FamilyMode {
  std::string type, label, tip;
  std::string key, value;  // two modes of one type: the choice that tells them apart (Hall: mode = plate)
};
struct DeviceFamily {
  std::string name;
  bool inst = false;
  std::vector<FamilyMode> modes;
};

const std::vector<DeviceFamily>& families();
const DeviceFamily* familyOfType(const std::string& type, bool inst);  // null: a device of its own
int modeOf(const DeviceFamily& f, const DeviceState& s);

// a knob that has a counterpart in the other mode
struct KnobMove {
  std::string from, to;                       // parameter keys
  const ParamDef *a = nullptr, *b = nullptr;
  double mul = 1;                             // the other knob counts in another unit: seconds here, milliseconds there
  double norm(double n) const;                // where its travel (0..1) lies on the other knob: the same real value
};
std::vector<KnobMove> knobMoves(const std::string& from, const std::string& to, bool inst);

DeviceState stateOf(const fm::Value& device, bool inst);  // one entry of t.fx, or t.inst
// the device's value in another mode. An effect keeps its place, id, on / off, level and side input, and every knob both
// modes have; an instrument starts as its mode does. was: how that mode was left here before (null = never): it comes back
fm::Value inMode(const fm::Value& old, const DeviceFamily& f, int mode, const fm::Value& was);

}  // namespace fn::dev
