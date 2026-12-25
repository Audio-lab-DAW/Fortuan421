// Fortuan Native (task NGP clipfx): the clip devices in the app: ClipFx (one per window: the model, the render cache, the
// windows) and its windows: the Audio Clip device panel (Clip / Fades / Warp / Slices / Clip FX tabs, picture left),
// Remove silence (silence_win.cpp) and Bounce / Consolidate (#bncWin). The gain line is drawn on the clips in the arrangement
// (drawOnClip), edited there with "Draw on clips", or in the panel's picture.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "clipfx/gain_edit.h"
#include "clipfx/model.h"
#include "clipfx/render.h"
#include "core/ui/widgets.h"

class SkCanvas;

namespace fn::ui { class ArrangeScreen; }

namespace fn::clipfx {

class ClipPanel;
class ClipFx;

// Remove silence while its window is open (silence_win.cpp)
class SilenceWork {
 public:
  virtual ~SilenceWork() = default;
  virtual void songEdited() = 0;  // after every change of the song
  virtual void songGone() = 0;    // another song is open
  virtual void songEnds() = 0;    // as its X: the clips go back to what they were
};
ui::View* openSilence(ClipFx& fx, ui::ArrangeScreen& arr, const std::vector<std::string>& ids);

// what goes onto a clip: the best known effects first, then every other one by group
std::vector<ui::MenuItem> clipFxMenu(std::function<void(const std::string& type)> add);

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
  std::function<void()> onChanged;  // the clip devices in the dock (dock.h): the song or a render changed
  std::function<void()> wake;  // asks for display frames (set by install)

  ui::View* openPanel(const std::string& clipId, SkPoint at = {40, 70});
  ui::View* openStrip(const std::string& clipId);  // Remove silence, for the selected clips when this one is among them
  ui::ArrangeScreen* arr = nullptr;                // where the clips are (set by install)
  SilenceWork* silence = nullptr;                  // its open window
  ui::View* openBounce(std::vector<std::string> ids, bool consolidate);
  ClipPanel* panel() const { return fPanel; }
  void selectTab(int i);  // the open panel's tab (0 Clip, 1 Fades, 2 Warp, 3 Slices, 4 Clip FX)
  void panelClosed(ClipPanel* p) { if (fPanel == p) fPanel = nullptr; }
  void menuItems(const std::string& clipId, std::vector<ui::MenuItem>& items);
  void drawOnClip(SkCanvas* c, const ui::Ctx& x, const std::string& clipId, const SkRect& body, float x0, float ppb);
  // "Draw on clips": the gain line is edited right on the clips in the arrangement until it is switched off (Esc)
  bool drawing() const { return fDrawing; }
  void setDrawing(bool on);
  bool gainGesture(int phase, const std::string& clipId, SkPoint p, const SkRect& body, uint32_t mods, int clicks);  // 0 press, 1 drag, 2 up
  std::function<bool(const std::string& clipId)> isHot;  // the clip is selected or under the pointer
  std::function<void(const std::string& clipId)> repaintClip;  // "" = all
  bool toDrumPads(const std::string& clipId);
  std::string firstAudioSelected() const;

 private:
  ui::Window& fW;
  std::unique_ptr<ClipModel> fM;
  std::string fDir;
  std::unique_ptr<RenderCache> fCache;
  ClipPanel* fPanel = nullptr;
  bool fDrawing = false;
  GainEdit fGain;
  std::string fGainClip;
};

// the controller install() made last (tests)
std::weak_ptr<ClipFx> lastInstalled();

}  // namespace fn::clipfx
