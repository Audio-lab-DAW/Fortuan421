// Fortuan Native: the pictures a button of the bars can have, each with its own movement (Ilja, 25 Dec 2026: "options to
// change the different icons with different animations"). The first of a list is the one the button came with; the button
// draws that one itself. The choice is the setting ui.picture.<control id>, a picture's id.
#pragma once
#include <string>
#include <vector>

#include "include/core/SkColor.h"
#include "include/core/SkRect.h"

class SkCanvas;

namespace fn::ui {

struct BarPicture {
  const char* id;
  const char* name;
  float width;                                                  // on a field 24 high
  void (*draw)(SkCanvas* c, SkColor ink, float t);  // t = seconds it has moved, 0 = at rest
};
const std::vector<BarPicture>& barPictures(const std::string& control);  // empty = this control has one look
const BarPicture* barPicture(const std::string& control, const std::string& id);
void drawBarPicture(SkCanvas* c, const BarPicture& p, const SkRect& box, SkColor ink, float t);  // as large as fits

}  // namespace fn::ui
