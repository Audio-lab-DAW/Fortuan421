// Fortuan Native (task NUI stage 3): the platform-independent app of the skeleton. The platform layer feeds it input and
// asks it to draw one frame into the window's single surface when needsFrame() says something changed.
// Stage 4 replaces the test content with the retained view tree; the contract with the platform stays.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "core/hud.h"
#include "core/test_scene.h"
#include "core/text.h"
#include "platform/platform.h"

namespace skia::textlayout { class Paragraph; }

namespace fn {

class AppCore {
 public:
  explicit AppCore(Host& host, int shapes = 2000);
  ~AppCore();

  static std::vector<Menu> menus();  // the native menu bar, same on every platform

  // Frame contract: draw only when needsFrame(now) is true. Everything is in points; scale = pixels per point.
  bool needsFrame(double now) const;
  void draw(SkCanvas* c, int widthPx, int heightPx, float scale, double now);
  void frameDone(const FrameTiming& t) { fStats.add(t); }
  const FrameStats& stats() const { return fStats; }

  // Input (all in points, UI thread).
  void pointer(const PointerEvent& e);
  void scroll(const ScrollEvent& e);
  void pinch(const PinchEvent& e);
  void key(const KeyEvent& e);
  void text(const TextEvent& e);
  void filesDropped(const std::vector<std::string>& paths, float x, float y);
  void command(Command c);
  void resized() { dirty(); }

  // Test and HUD state.
  bool animating() const { return fAnimating; }
  bool hudVisible() const { return fHud; }
  const std::string& typed() const { return fTyped; }
  const std::vector<std::string>& files() const { return fFiles; }
  int shapeCount() const { return fScene.count(); }
  float zoom() const { return fZoom; }
  float panX() const { return fPanX; }
  float panY() const { return fPanY; }

 private:
  void dirty() { fDirty = true; fHost.requestFrame(); }
  std::string infoText() const;

  Host& fHost;
  TextKit fText;
  TestScene fScene;
  FrameStats fStats;
  bool fDirty = true, fAnimating = true, fHud = true;
  double fAnimT = 0, fLastNow = -1;
  float fPanX = 0, fPanY = 0, fZoom = 1;
  float fPtrX = -1, fPtrY = -1;
  bool fPtrDown = false;
  std::string fTyped, fComposing, fNote;
  std::vector<std::string> fFiles;
  struct Ripple { float x, y; double t0; };
  std::vector<Ripple> fRipples;
  std::string fInfoKey;
  std::unique_ptr<skia::textlayout::Paragraph> fInfo, fTitle;
  float fInfoW = 0;
};

}  // namespace fn
