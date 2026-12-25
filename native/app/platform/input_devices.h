// Fortuan Native: the mice that are connected and the keyboard in use, asked of the system (Settings > Shortcuts > Mouse tools).
// Names and ids are read; only a Logitech receiver is opened, on its own channel (logi_receiver.h). The Mac asks for no permission. UI thread.
#pragma once
#include <vector>

#include "platform/platform.h"

namespace fn::platform {
std::vector<MouseDevice> connectedMice();
KeyboardInfo connectedKeyboard();
}  // namespace fn::platform
