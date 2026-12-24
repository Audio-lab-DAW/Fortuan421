// Fortuan Native: the effect cards. In the Browser every effect shows a small picture of what it does to a sound and a
// logo of its own (Ilja, 24 Dec 2026: "a functional representation of what each effect does", "simple and flat", "a
// logo per effect, as if it's a company"). The picture is the engineer's curve (level, frequency, decay), or, where
// that says more, the sound going in (grey) and coming out (the effect's colour); white is the first hit, a threshold
// or a ceiling. Both are made by tools/native-app/make_fx_cards.py (fx_cards.inc): a few paths, parsed once and then
// only drawn, with no gradient and no blur, so a Browser full of them costs next to nothing.
#pragma once
#include <string>

#include "include/core/SkColor.h"
#include "include/core/SkRect.h"

class SkCanvas;

namespace fn::dev {

bool hasFxCard(const std::string& type);
// the picture on the ground that is already there, fitted into r; false = this effect has none, nothing drawn
bool drawFxPicture(SkCanvas* c, const SkRect& r, const std::string& type, SkColor col);
// the logo on its plate, filling the square r; false = none
bool drawFxLogo(SkCanvas* c, const SkRect& r, const std::string& type, SkColor col);

}  // namespace fn::dev
