// Fortuan Native: the modes of an audio clip opened in place: Clip, Warp, Pitch, Slices, Spectral. A small round bar under the open
// clip's own bar switches between them; the view stays on the clip and goes back when the last one is left. Clip is the
// double-click bar (arrange/audio_bar), Warp the warp view (arrange/warp_bar), Pitch the Pitch tool (rest/pitch_bar); Slices and
// Spectral live here.
#pragma once
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "arrange/arrange.h"
#include "core/ui/widgets.h"
#include "rest/slice_cuts.h"

namespace fn { class AppCore; }
namespace fn::ui { class PicPill; }
namespace fn::spectral { class SpectralEditor; }

namespace fn::rest {

// a round bar under an open clip whose track is tall: what Slices and Spectral share
class InClipBar : public ui::View, public ui::InClipEdit {
 public:
  InClipBar(AppCore& app, ui::ArrangeScreen* s);
  virtual bool open(const std::string& clipId);
  void close() override;
  ui::View* bar() override { return this; }
  const std::string& clipId() const override { return fId; }
  int track() const override { return fId.empty() ? -1 : fTrack; }
  float rowH() const override;
  float fScale0 = 1;  // the tracks' height when it opened: the clip's track keeps its share while the view zooms
  void place() override;
  void sync() override;
  bool escape() override { if (fId.empty()) return false; close(); return true; }
  bool wheel(SkPoint, float) override { return false; }
  void paint(SkCanvas* c, const ui::Ctx& x) override;

 protected:
  virtual bool opened() = 0;       // the clip is there: read it; false = it cannot be opened
  virtual void changed() {}        // the song changed
  virtual void closed() {}
  virtual void placed(const SkRect& body) {}  // the clip's body moved (in the timeline's points)
  const song::Clip* clip(int* track = nullptr) const;
  bool body(SkRect& r) const;
  ui::PicPill* pill(const char* text, bool drop, const char* tip, std::function<void()> run);
  void sep();
  float extra = 0;                 // the width of what is not a pill or a separator
  AppCore& fApp;
  ui::ArrangeScreen* fS;
  std::string fId;
  int fTrack = -1;

 private:
  std::vector<ui::PicPill*> fPills;
  int fSeps = 0;
};

class SliceBar : public InClipBar {
 public:
  SliceBar(AppCore& app, ui::ArrangeScreen* s);
  void paintClip(SkCanvas* c, const ui::Ctx& x) override;
  bool press(int phase, SkPoint p, uint32_t mods, int clicks) override;
  const SliceCuts& cuts() const { return fK; }

 protected:
  bool opened() override;
  void changed() override;
  void closed() override;

 private:
  void find();
  void show();
  float xOf(double sec) const;
  double secAt(float x) const;
  int cutAt(float x) const;
  SliceCuts fK;
  int fSel = -1, fDrag = -1, fJob = 0;
  bool fBusy = false, fClipToo = true;
  ui::PicPill *fBy, *fEvery, *fPlay;
  ui::Label* fCount;
};

class SpectralBar : public InClipBar {
 public:
  SpectralBar(AppCore& app, ui::ArrangeScreen* s);
  void paintClip(SkCanvas*, const ui::Ctx&) override {}
  bool press(int, SkPoint, uint32_t, int) override { return true; }

 protected:
  bool opened() override;
  void closed() override;
  void placed(const SkRect& body) override;
  void wake(double t) override;

 private:
  void sel();
  spectral::SpectralEditor* fE = nullptr;
  std::vector<ui::View*> fOld;  // closed pictures: taken out at the next frame, never from inside their own key or click
  std::vector<std::pair<std::string, ui::PicPill*>> fTools;
};

class PitchBar;

class ModeBar : public ui::View {
 public:
  enum Mode { None = -1, Clip, Warp, Pitch, Slices, Spectral };
  ModeBar(ui::ArrangeScreen* s, PitchBar* pitch, SliceBar* slices, SpectralBar* spectral);
  Mode mode() const;
  std::string clipId() const;
  bool open(Mode m, const std::string& clipId);
  void sync();  // an editor opened, closed or moved
  void paint(SkCanvas* c, const ui::Ctx& x) override;

 private:
  ui::View* bar() const;
  ui::ArrangeScreen* fS;
  PitchBar* fPitch;
  SliceBar* fSlices;
  SpectralBar* fSpectral;
  std::vector<ui::PicPill*> fPills;
  std::string fShown;                // clip and mode the pills show
  std::optional<ui::ArrView> fHome;  // the view to go back to after Pitch, Slices or Spectral
  int fWarpSteps = -1;               // Warp turned the clip's warp on: how many undo steps there were
  bool fBusy = false;
};

ModeBar* clipModes();  // the installed one
SliceBar* sliceBar();
void installClipModes(AppCore& app, PitchBar* pitch);

}  // namespace fn::rest
