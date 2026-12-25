// Fortuan Native: the mice that are connected and the keyboard in use, asked of the system (Settings > Arrange > Mouse tools).
// Only names and ids are read: no device is opened, so the Mac asks for no permission. UI thread.
#pragma once
#include <vector>

#include "platform/platform.h"

namespace fn::platform {
std::vector<MouseDevice> connectedMice();
KeyboardInfo connectedKeyboard();
}  // namespace fn::platform
