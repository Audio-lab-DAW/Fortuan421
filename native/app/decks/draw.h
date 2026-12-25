// Fortuan Native: pictures of the macro devices (decks/models.h), and what stands on their keys. The same drawing goes on the page in
// Settings and to the device's own screens.
#pragma once
#include "core/ui/view.h"
#include "decks/actions.h"
#include "decks/models.h"
#include "decks/proto.h"

namespace fn::decks {

// the device without anything on it, `scale` points to one of the model's units. light: it lies on a light page
void drawBody(SkCanvas* c, const Model& m, bool light);
// one control with what it does, in the model's units. pressed 0..1
void drawControl(SkCanvas* c, const ui::Ctx& x, const Model& m, int control, const Face& f, bool pressed);
// what a screen of the device shows
void drawScreen(SkCanvas* c, const ui::Ctx& x, const SkRect& r, const Face& f, Part part, bool round);
Image screenOf(const ui::Ctx& x, const Control& c, const Face& f, Part look);
uint32_t lightOf(const Face& f, bool page);  // the colour of a button's own light, 0 = off; the high byte is 0xff while it is on

}  // namespace fn::decks
