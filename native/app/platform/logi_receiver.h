// Fortuan Native: which mouse belongs to a Logitech receiver (Bolt, Unifying, Lightspeed). The receiver calls itself "USB
// Receiver" whatever is paired with it, but it answers when it is asked: Logitech's HID++ protocol, as Solaar speaks it
// (https://github.com/pwr-Solaar/Solaar). Only questions are sent, nothing on the receiver or the mouse is changed.
// The platform carries the questions (input_devices_mac.cpp, input_devices_win.cpp); what to ask and what it means is here.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <vector>

#include "platform/platform.h"

namespace fn::platform {

bool logiReceiver(uint16_t vendor, uint16_t product);
using HidQuestion = std::array<uint8_t, 7>;                            // a short report with its number in front
using HidAnswer = std::vector<uint8_t>;                                // the report that answers it, its number in front; empty = none came
bool answers(const HidQuestion& q, const uint8_t* r, size_t n);        // is this report the answer to that question?
// the mice of the receiver, the ones that are switched on first. Their product is Logitech's number for the wireless mouse
std::vector<MouseDevice> pairedMice(const std::function<HidAnswer(const HidQuestion&)>& ask);

// the mice of a receiver that is plugged in, as known by now: the first call asks on a thread of its own and says so with `done` = false
std::vector<MouseDevice> miceOfReceiver(uint16_t product, bool* done);
// the platform's part, on that thread: carries the questions to the receiver with this number and hands over what comes back
void withReceiver(uint16_t product, const std::function<void(const std::function<HidAnswer(const HidQuestion&)>&)>& talk);

}  // namespace fn::platform
