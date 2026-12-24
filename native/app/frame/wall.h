// Fortuan Native: the hieroglyph wall of the start-up splash: "the cartouche wakes" (Ilja, 24 Dec 2026, his pick M1).
// The wall is kept as three pictures of the same stone, one per light: the torch at the left, the cartouche at its full
// glow, and the signs lit up by it (res/splash/wall-torch.jpg, wall-lamp.jpg, wall-signs.jpg). One small shader mixes them
// live, so any strength of each light can be shown at any moment, sharp on a retina screen. The pictures were tone mapped
// with 1 - exp(-light), so two lights add up by multiplying what each leaves dark: this is the same sum the clip was
// drawn with, not a cross-fade.
// Another wall: bake its three pictures (tools/native-app/splash-wall/README.md) and replace the files.
#pragma once
#include <thread>

#include "include/core/SkImage.h"
#include "include/core/SkRect.h"
#include "include/core/SkRefCnt.h"

class SkCanvas;

namespace fn::frame {

struct WallLight {
  float torch = 1;   // the torch's strength (it flickers a little round 1)
  float glow = 1;    // the cartouche: 0 dark, 1 full
  float reach = 1;   // how far its light runs through the signs: 0 only beside it, 1 the whole wall
  float time = 0;    // seconds, for the dust in the air
};

class Wall {
 public:
  static constexpr float kAspect = 1920.f / 1080.f;
  Wall();   // starts reading the pictures, beside the caller
  ~Wall();
  Wall(const Wall&) = delete;
  Wall& operator=(const Wall&) = delete;
  // fills dst (16:9). False when the pictures are missing: dst is plain dark stone then
  bool draw(SkCanvas* c, const SkRect& dst, const WallLight& l);

 private:
  void wait();
  std::thread fReader[3];   // one each, done when wait() has joined it
  sk_sp<SkImage> fPic[3];
};

}  // namespace fn::frame
