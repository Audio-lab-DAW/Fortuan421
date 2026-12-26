// Fortuan Native: the mice of Settings > Shortcuts > Mouse tools, drawn to look like the real ones (Ilja, 25 Dec 2026: "Model them
// all and make it look like the actual mouse. And then you can put those tools on there"). mice_data.cpp holds them; it is written
// by tools/native-app/mice/make.py. A model is layers of shapes; the light, the shade and the roundness are added here for all alike.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "include/core/SkCanvas.h"
#include "include/core/SkPath.h"
#include "platform/platform.h"

namespace fn::mice {

struct Layer {
  char role;         // B body, P panel or big button, S small button, W wheel, T dark trim, G rubber, O ball, A light or logo, L a line, H only a place to click, X the outline of everything (the last one)
  int8_t button;     // the picture's button it belongs to, -1 = none
  const char* path;  // SVG path data
};
struct Button {
  int code;    // PointerEvent::button it sends unless the user taught it another: 0 left, 1 right, 2 middle, 3 back, 4 forward, ui::kKeyButton + a key; -1 = has to be taught
  const char* name;
};
struct Model {
  const char *id, *brand, *name;
  const char* groups;                    // the groups it is shown in, a letter each: see groups() below
  const char* look;                      // body, panel, small buttons, light: "26272b 33343a 3c3d43 8a8d94"
  int w, h;                              // the box of its shapes
  std::vector<Button> buttons;
  std::vector<uint32_t> ids;             // vendor << 16 | product
  std::vector<const char*> names;        // words the computer's name for it holds, all of one entry: "mx master 3s"
  int shape;                             // index into shapes(): many models share one
};
const std::vector<Model>& models();                 // each brand together: the big ones, then A to Z, the ones without a brand last
const std::vector<std::vector<Layer>>& shapes();
struct Known {
  uint32_t id;       // vendor << 16 | product
  const char* name;  // "Logitech RX 250 Optical Mouse"
  int model;         // the drawing that comes closest, an index into models()
};
const std::vector<Known>& knownMice();              // sorted by id

struct Group { char letter; const char* name; };
const std::vector<Group>& groups();                 // the groups to choose from over the list
const Model* model(const std::string& id);          // nullptr = none
const Model* modelOf(const MouseDevice& d);         // the drawing for a mouse that is plugged in; nullptr = none fits
std::string nameOf(const Model& m);                 // "Logitech MX Master 3 and 3S"
std::string nameOf(const MouseDevice& d);           // the best name there is for it
// a mouse nobody knows, from the buttons it has: the plain drawing that fits, and which of its buttons sends which code
const Model& modelFor(const std::vector<int>& codes, std::vector<int>* sends);

// The picture, in a box: it is centred there and keeps its shape
class Picture {
 public:
  explicit Picture(const Model& m);
  const Model& model() const { return fM; }
  SkMatrix fit(const SkRect& box) const;
  void draw(SkCanvas* c, const SkRect& box, bool lightPage) const;
  // over the picture: one button lit
  void light(SkCanvas* c, const SkRect& box, int button, SkColor col, float alpha) const;
  SkRect area(const SkRect& box, int button) const;  // what light() covers of that button
  int at(const SkRect& box, SkPoint p) const;       // the button there, -1 = none
  SkPoint spot(const SkRect& box, int button) const;  // a point in the middle of a button: where its line starts

 private:
  struct Part { char role; int button; SkPath path; };
  const Model& fM;
  std::vector<Part> fParts;
  SkPath fAll;      // the outline of everything
  SkColor fLook[4];
};

}  // namespace fn::mice
