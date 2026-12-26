// Fortuan Native: the slide on the pads (MPE, controller 74). How high on its pad a finger stands, 0 (low) .. 1 (high), moves one
// dial of the track's instrument for that one note: the middle leaves the dial where it stands, up goes one way, down the other.
// The path is kept in the note ("nex": {"pt": [[part of the note, 0..1], ...]}); which dial it moves and how far is the track's
// "slide": {"k": dial, "a": -1..1}. Without it the instrument's own suggestion counts (devices/main_dials.inc) at half the way;
// "k": "-" is off. The engine reads both from the scene (engine/mix/bus_graph.h, BusNode::Slide).
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "devices/catalog.h"
#include "json.h"

namespace fn::song {

struct PadSlide {
  const dev::ParamDef* dial = nullptr;  // null: it moves nothing (off, a plug-in, a drum kit)
  double amount = 0.5;                  // how much of its way the dial goes from the pad's middle to its edge; below 0: turned over
};
PadSlide padSlide(const fm::Value& track);
std::vector<const dev::ParamDef*> padSlideDials(const fm::Value& track);  // the dials it can move, the main ones first; none: no slide here
fm::Value padSlideValue(const std::string& dial, double amount);          // the track's "slide" ("-": off)

// the scene with the slide of every track that needs it: one with a slide in a played note, or (live) played by fingers now
fm::Value withPadSlides(fm::Value scene, const fm::Value& tracks);

// the entry of a menu, with the choice of dial and how far; set gets the track's new "slide". Empty label: nothing to choose
ui::MenuItem padSlideItem(const fm::Value& track, std::function<void(const fm::Value&)> set);

}  // namespace fn::song
