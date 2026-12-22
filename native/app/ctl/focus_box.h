// Fortuan Native: the blue box that shows where the Push works: the header of the selected track, the device on the knobs, and
// with the Mixer open the strips of the bank (volumes, pans) or of the selected track. The marks sit on the views themselves,
// so they scroll, fold and go under windows with them, and nothing is measured.
#pragma once
#include <string>

namespace fn::ui { class ArrangeScreen; }
namespace fn::dev { class DevicesDock; }

namespace fn::ctl {

// kind "" = no Push: no marks. device: index into the model's devices(), 0 = the track's own knobs, -1 = none.
void markFocus(ui::ArrangeScreen& arr, dev::DevicesDock& dock, const std::string& kind, int first, int count, int device);

}  // namespace fn::ctl
