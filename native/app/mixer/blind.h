// Fortuan Native: the Mixer's Blind test (mixer/compare.cpp, MixerPanel::setBlind). While it runs, nothing in the window
// may show which of the two mixes is on. The two mixes differ in volume, pan, mute, solo and the Master's level, so every
// place that shows those asks here: the Mixer covers its channels, the track headers and the track strip beside the devices
// cover themselves, and the arrangement draws a muted track's clips like the others. One flag, set by the Mixer.
#pragma once

namespace fn::ui {
inline bool& mixHiddenFlag() { static bool on = false; return on; }
inline bool mixHidden() { return mixHiddenFlag(); }
}  // namespace fn::ui
