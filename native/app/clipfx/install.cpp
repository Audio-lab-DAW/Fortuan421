// Fortuan Native (task NGP clipfx): see install.h.
#include "clipfx/install.h"

#include <filesystem>

#include "arrange/arrange.h"
#include "clipfx/panel.h"
#include "clipfx/pipeline.h"
#include "frame/commands.h"
#include "yoga/Yoga.h"

namespace fn::clipfx {

namespace {
std::weak_ptr<ClipFx> gLast;
// a 0x0 view on the window's root that runs the render cache on display frames while anything is pending
class Pump : public ui::View {
 public:
  explicit Pump(std::shared_ptr<ClipFx> fx) : fx(std::move(fx)) {
    YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
    width(0).height(0);
  }
  bool hitSelf(SkPoint) const override { return false; }
  bool tick(double now) override { return fx->tick(now); }
  std::shared_ptr<ClipFx> fx;
};
}  // namespace

std::weak_ptr<ClipFx> lastInstalled() { return gLast; }

std::shared_ptr<ClipFx> install(frame::Registry& cmds, ui::Window& w, ui::ArrangeScreen& arr, std::string dir) {
  if (dir.empty()) {
    std::error_code ec;
    dir = (std::filesystem::temp_directory_path(ec) / "fortuan-clipfx").string();
  }
  ui::ArrangeScreen* A = &arr;
  SongHooks h;
  h.song = [A] { return A->song(); };
  h.selection = [A] { return A->selected(); };
  h.edited = [A](bool reload) {
    if (reload) { A->edited(true); return; }
    A->liveEdited();  // a drag step: the timeline, and the clip devices see it too (the render waits for the drag to pause)
    if (A->onClipsChanged) A->onClipsChanged();
  };
  h.notify = [A](const std::string& t, int k) { if (A->window()) A->window()->notify(t, k); };
  registerSpectralStages();  // repair 50 + spectral 55 (native/app/spectral)
  auto fx = std::make_shared<ClipFx>(w, makeSongModel(h), dir);
  Pump* pump = w.root()->add<Pump>(fx);
  fx->wake = [pump] { pump->animate(); };
  ClipFx* F = fx.get();
  F->arr = A;
  gLast = fx;
  // the arrangement's hooks
  auto lastSong = std::make_shared<const void*>(nullptr);
  A->onClipsChanged = [F, A, lastSong, pump] {
    if (A->song() != *lastSong) { *lastSong = A->song(); F->newSong(); }
    F->songChanged();
    pump->animate();
  };
  A->clipMenuExtra = [F](const std::string& id, std::vector<ui::MenuItem>& items) { F->menuItems(id, items); };
  A->clipDecor = [F](SkCanvas* c, const ui::Ctx& x, const std::string& id, const SkRect& body, float x0, float ppb) { F->drawOnClip(c, x, id, body, x0, ppb); };
  A->clipDraw = [F](int phase, const std::string& id, SkPoint p, const SkRect& body, uint32_t mods, int clicks) { return F->gainGesture(phase, id, p, body, mods, clicks); };
  A->clipDrawEnd = [F] { const bool on = F->drawing(); F->setDrawing(false); return on; };
  F->isHot = [A](const std::string& id) { return A->sel.count(id) > 0 || A->timeline()->hoverClip() == id; };
  F->repaintClip = [A](const std::string& id) {
    int t, i;
    ui::ArrTimeline* L = A->timeline();
    if (A->song() && A->song()->findClip(id, t, i)) L->invalidate(L->clipRect(t, i)); else L->invalidate();
  };
  // commands
  auto audioSel = [F] { return !F->firstAudioSelected().empty(); };
  auto add = [&](const char* id, const char* title, const char* kw, std::function<void()> run) {
    frame::CommandDef d;
    d.id = id; d.title = title; d.group = "Clip"; d.keywords = kw;
    d.run = std::move(run);
    d.enabled = audioSel;
    cmds.add(d);
  };
  add("clip.device", "Audio Clip device", "clip devices transpose pitch formant reverse gain line fades warp slices clip fx", [F] { F->openPanel(F->firstAudioSelected()); });
  add("clip.stripSilence", "Remove silence…", "strip detect silence gate split pauses breaths trim quiet", [F] { F->openStrip(F->firstAudioSelected()); });
  add("clip.bounce", "Bounce in place…", "render freeze bake audio clip devices", [F] { F->openBounce(F->model().selection(), false); });
  add("clip.consolidate", "Consolidate…", "join glue render one clip", [F] { F->openBounce(F->model().selection(), true); });
  add("clip.toDrumPads", "Slice to drum pads", "slice rearrange drums pads kit sampler", [F] { F->toDrumPads(F->firstAudioSelected()); });
  return fx;
}

}  // namespace fn::clipfx
