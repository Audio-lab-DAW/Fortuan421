// Fortuan Native on Linux: where the settings are, $XDG_CONFIG_HOME/Fortuan Native (~/.config; inside a Flatpak or a Snap the
// folder those give the app).
#pragma once
#include <string>

namespace fn::platform {
std::string settingsFolder();  // made when it is not there
}
