// Fortuan Native: the instrument emblems. In the browser every instrument shows a logo of its own, instead of a small
// copy of its device picture (Ilja, 23 Dec 2026: the small pictures looked alike; "like real VSTs", as Quasar looks):
// a nearly black tile with a glow in the instrument's colour, and on it a fine mark in light of that colour.
// The marks are made by tools/native-app/make_emblems.py (emblems.inc); a mark is a few paths, parsed once and then
// only drawn, so a browser full of them costs next to nothing. Devices without a mark keep their small picture.
#pragma once
#include <string>

#include "include/core/SkRect.h"

class SkCanvas;

namespace fn::dev {

bool hasEmblem(const std::string& type);
// fills r (rounded by `round`) with the type's tile and draws its mark in the middle; false = no mark, nothing drawn
bool drawEmblem(SkCanvas* c, const SkRect& r, const std::string& type, float round = 6);

}  // namespace fn::dev
