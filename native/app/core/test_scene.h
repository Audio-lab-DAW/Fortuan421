// Fortuan Native (task NUI stage 3): the test scene of the skeleton: N animated shapes (2,000 by default: rounded
// rectangles, circles, rings and short lines in 16 colours) plus animated number labels. It stands in for a busy DAW screen
// (meters, clips, dials) to prove the one-surface Skia path holds display rate. Pure function of time and view state.
#pragma once
#include <vector>

#include "include/core/SkColor.h"

class SkCanvas;

namespace fn {
class TextKit;

class TestScene {
 public:
  explicit TestScene(int shapes = 2000) { setCount(shapes); }
  void setCount(int n);
  int count() const { return (int)fShapes.size(); }
  // Draws into a w x h point area at time t (seconds). panX/panY and zoom come from scroll and pinch.
  void draw(SkCanvas* c, const TextKit& text, float w, float h, double t, float panX, float panY, float zoom) const;

 private:
  struct Shape {
    float u, v;        // home position, 0..1 of the area
    float ax, ay;      // swing, points
    float fx, fy, ph;  // speed (Hz) and phase
    float size;
    uint8_t kind;   // 0 rrect, 1 circle, 2 ring, 3 line
    uint8_t color;  // palette index
  };
  std::vector<Shape> fShapes;
};

}  // namespace fn
