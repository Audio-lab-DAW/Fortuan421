// Fortuan Native: what is known about well-known sound cards and converters (DACs), by the name they give themselves: the
// rates, bits and channels they have and what to watch for. The list is the old app's "Interface and DAC" page (DEVP).
#pragma once
#include <string>
#include <utility>
#include <vector>

namespace fn {

struct DeviceProfile {
  std::string id, name;            // "scarlett", "Focusrite Scarlett 2i2"
  bool dac = false;                // a converter to listen with; else an audio interface
  double maxRate = 48000;
  int bits = 24, ins = 0, outs = 2;
  std::vector<std::string> tips;
};
// the kinds a device can have; a profile makes it Dac or Interface
enum class DeviceKind { Dac, Interface, BuiltIn, Headphones, Bluetooth, Display, Usb, Virtual, Other };

std::vector<std::pair<std::string, std::string>> deviceProfiles();  // id, name: for the list to choose from
// the profile of a device by its name, or the one with this id; false = not a known model
bool deviceProfile(const std::string& deviceName, const std::string& id, DeviceProfile& out);
DeviceKind deviceKind(const std::string& name, const std::string& transport, int ins, int outs, const DeviceProfile* known);
const char* deviceKindName(DeviceKind k);  // "a USB DAC", to follow "this looks like"

}  // namespace fn
