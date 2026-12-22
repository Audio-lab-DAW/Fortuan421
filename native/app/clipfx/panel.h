// Fortuan Native (task NGP clipfx): the clip devices in the app: ClipFx (one per window: the model, the render cache, the
// windows) and its windows: the Audio Clip device panel (Clip / Fades / Warp / Slices / Clip FX tabs, picture left),
// Strip silence (#cdmWin). The gain line is drawn on the clips in the arrangement
// (drawOnClip) and edited in the panel's picture.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "clipfx/model.h"
#include "clipfx/render.h"
#include "core/ui/widgets.h"

class SkCanvas;

namespace fn::clipfx {

class ClipPanel;

class ClipFx : public std::enable_shared_from_this<ClipFx> {
 public:
  ClipFx(ui::Window& w, std::unique_ptr<ClipModel> m, std::string dir);
  ~ClipFx();
  ClipModel& model() { return *fM; }
  RenderCache& cache() { return *fCache; }
  const std::string& dir() const { return fDir; }
  ui::Window& window() { return fW; }
  void songChanged();     // after every change of the song (and when a new song opened: newSong first)
  void newSong();
  bool tick(double now);  // display frames while renders are pending; true = keep ticking
  std::function<void()> wake;  // asks for display frames (set by install)

  ui::View* openPanel(const std::string& clipId, SkPoint at = {40, 70});
  ui::View* openStrip(const std::string& clipId);
  ClipPanel* panel() const { return fPanel; }
  void selectTab(int i);  // the open panel's tab (0 Clip, 1 Fades, 2 Warp, 3 Slices, 4 Clip FX)
  void panelClosed(ClipPanel* p) { if (fPanel == p) fPanel = nullptr; }
  std::function<void(std::vector<std::string> ids, bool consolidate)> onBounce;  // opens the Bounce window (rest/bounce.cpp)
  std::function<void(const std::string& id)> onSampler;                            // the slices on a Sampler track
  void menuItems(const std::string& clipId, std::vector<ui::MenuItem>& items);
  void drawOnClip(SkCanvas* c, const std::string& clipId, const SkRect& body, float x0, float ppb);
  bool toDrumPads(const std::string& clipId);
  std::string firstAudioSelected() const;

 private:
  ui::Window& fW;
  std::unique_ptr<ClipModel> fM;
  std::string fDir;
  std::unique_ptr<RenderCache> fCache;
  ClipPanel* fPanel = nullptr;
};

// the controller install() made last (tests)
std::weak_ptr<ClipFx> lastInstalled();

}  // namespace fn::clipfx
