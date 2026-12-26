// Fortuan Native: the two dials that change a device's sound the most. They are the first two on the Push, on every other
// controller and in Remote Controls; for an instrument one dial is named too that a finger moves by sliding along its pad
// (song/pad_slide.h). The table (main_dials.inc) was made by measuring every dial: tools/native-lab/main_dials.py.
#pragma once
#include <string>
#include <vector>

#include "devices/catalog.h"

namespace fn::dev {

struct MainDials {
  std::string a, b;    // "" = the device has no such dial
  std::string slide;   // an instrument: what the slide on the pads moves ("" = none)
};
const MainDials& mainDials(const DeviceDef& d);

// the dial that glides from note to note, for the instruments whose glide can land on the notes of the key on its way (the
// instrument's setting "gkey", inst::KeyGlide in native/instruments/instrument.h); "" = no such dial
std::string glideDial(const DeviceDef& d);

// what the tip of a main dial adds ("" for the others)
std::string mainNote(const DeviceDef& d, const std::string& key);

// the device's dials in the order controllers show them: the two main ones, then as they stand in the device
std::vector<const ParamDef*> dialOrder(const DeviceDef& d);

}  // namespace fn::dev
