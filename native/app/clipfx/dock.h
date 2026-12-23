// Fortuan Native: the selected audio clip's own devices in the devices dock, as in the old web app (task CDV and friends):
// Audio Clip, Pitch Editor, the repair devices, Clip FX with its effects, Gain Line, Slice & Rearrange and Clip out, in one
// row that scrolls sideways. The dock's Clip | Track switch shows this row instead of the track's devices.
// Everything here edits the clip through ClipFx's model, so undo, the render cache and the floating window stay in step.
// Pictures are painted when something changed, never by a timer; audio is read and measured off the UI thread.
#pragma once
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "clipfx/audio.h"
#include "clipfx/panel.h"
#include "clipfx/settings.h"
#include "core/ui/widgets.h"
#include "devices/panel.h"
#include "frame/json.h"

namespace al::aj { struct CpeCurve; }

namespace fn::clipfx {

// what the row needs from the rest of the app
struct ClipDockHooks {
  std::function<void(std::function<std::function<void()>()>)> work;  // runs off the UI thread, what it returns runs on it
  std::function<void(const std::vector<std::string>& ids)> normalize;
  std::function<void(const std::string& id)> warp;      // on / off
  std::function<void(const std::string& id, const std::string& mode)> warpMode;
  std::function<void(const std::string& id)> warpTool;  // the warp view inside the clip
  std::function<void(const std::string& id, double grid, double strength)> quantize;
  std::function<void(const std::string& id)> pitchTool;
  std::function<void(const std::string& id)> spectral;
  std::function<void(const std::string& id)> slicer;    // the Slice window
  std::function<void(const Buf& b)> hear;
  std::function<double(double beat, bool free)> snap;   // a song beat on the grid
  std::function<void(int& root, std::string& scale)> key;  // the note editor's
  std::function<void()> track;                          // Clip out: on to the track's devices
  std::function<int(const std::string& id)> trackFx;    // how many effects the clip's track has
  std::function<void(const std::string& json)> save;    // open tabs and the user's own presets
};

// the loudest and quietest sample of each of kCols equal parts of the clip
struct WaveCols {
  static constexpr int kCols = 1200;
  std::vector<float> lo, hi;
  void range(double a, double b, float& l, float& h) const;  // over the parts a..b (0..1 of the clip)
};
struct ClipSound {               // the clip's part of its recording (warped when warp is on)
  std::shared_ptr<const Buf> used;
  WaveCols cols;
  std::vector<size_t> hitCuts;   // Slice & Rearrange's cuts at the hits
  std::vector<double> hits;      // seconds of the recording (warp on only)
};
struct ClipMeasure {             // for the repair devices' pictures
  static constexpr int kT = 240, kB = 64;
  std::vector<float> level;      // kT x kB, dB
  std::vector<float> freq, mean, floor, low;  // band frequencies, prints (dB), 0..1000 Hz (dB)
  double lowHz = 1, hum = 50, seconds = 0, sr = 48000;
};

class ClipDock : public ui::View {
 public:
  ClipDock(std::shared_ptr<ClipFx> fx, ClipDockHooks h);
  ~ClipDock() override;
  void show(const std::string& clipId);  // "" = nothing
  const std::string& clipId() const { return fId; }
  void changed();                        // the song or a render changed
  void setKept(const std::string& json); // what save() got last time
  void pickTab(const std::string& device, const std::string& tab);  // clip, pitch, gain, slice
  std::string tab(const std::string& device) const;
  uint64_t builds = 0;

  // ---- for the cards and pictures (dock.cpp, dock_pics.cpp)
  ClipFx& fx() { return *fFx; }
  ClipModel& M() { return fFx->model(); }
  ClipDockHooks& hooks() { return fH; }
  const ClipJob& job() const { return fJob; }
  fm::Value val() const { return fJob.clip; }
  const ClipSound* sound() const { return fSound.get(); }
  const Buf* after() const { return fAfter.get(); }       // the finished render, null = it plays the recording
  const WaveCols* wave() const;                           // as it sounds now
  const ClipMeasure* measure() const { return fMeasure.get(); }
  const std::vector<std::pair<int64_t, int64_t>>* clicks() const { return fClicksKey.empty() ? nullptr : &fClicks; }
  SkColor color() const { return fCol; }
  bool rendering() const { return fFx->cache().rendering(fId); }
  void set(const KeyEdits& keys, const char* label, bool live = false);
  void cd(const KeyEdits& keys, const char* label, bool live = false);
  void end();                                             // a drag ends: one undo step
  std::vector<size_t> cuts() const;
  std::vector<std::string> audioSelection() const;
  int slot = 0;                                           // the picked pad
  std::set<int> notes;                                    // the picked notes of the Pitch Editor
  // the part of the clip both pitch pictures show: from second t0 of the recording for sec seconds, from pitch lo for span
  struct PitchView { std::string clip; double lo = 0, span = 0, t0 = 0, sec = 0, of0 = 0, ofSec = 0; } pitchView;
  const al::aj::CpeCurve* curve() const { return fCurveKey.empty() ? nullptr : fCurve.get(); }  // the sung pitch, null = not read yet
  void pitchWindow(bool on);                              // the Pitch Editor's picture in a large window
  bool pitchWindowOpen() const { return fPitchWin && ui::View::alive(fPitchWin); }
  void pictures();                                        // paint every picture again
  bool tick(double now) override;
  bool hitSelf(SkPoint) const override { return false; }  // between the devices: the arrangement
  void wake(double now) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  std::string describe() const override { return "clip devices"; }

 private:
  friend class Builder;
  std::string shape() const;  // what decides which views there are
  void build();
  void listen();              // reads what the pictures need, one job at a time, the newest wish wins
  void keep();
  void endFx();
  dev::DeviceHost fFxHost;  // the Clip FX devices' panels
  std::string fFxOwn;       // the one that is changing the song right now
  double fFxEnd = -1;
  std::shared_ptr<ClipFx> fFx;
  ClipDockHooks fH;
  std::string fId, fShape;
  ClipJob fJob;
  SkColor fCol = 0xff7a8bff;
  bool fRebuild = false, fBusy = false;
  std::shared_ptr<ClipSound> fSound;
  std::shared_ptr<const Buf> fAfter;
  WaveCols fAfterCols;
  std::shared_ptr<ClipMeasure> fMeasure;
  std::vector<std::pair<int64_t, int64_t>> fClicks;
  std::string fSoundKey, fAfterKey, fMeasureKey, fClicksKey, fCurveKey;
  std::shared_ptr<al::aj::CpeCurve> fCurve;
  ui::View *fPitchWin = nullptr, *fPitchBig = nullptr;
  std::shared_ptr<bool> fAlive = std::make_shared<bool>(true);
  frame::Json fKept = frame::Json::object();
  ui::View* fRow = nullptr;
  std::vector<std::function<void()>> fSyncs;
  std::vector<ui::View*> fPics;
};

// the pictures (dock_pics.cpp)
std::unique_ptr<ui::View> clipPicture(ClipDock& d);
std::unique_ptr<ui::View> pitchPicture(ClipDock& d, bool big = false);
std::unique_ptr<ui::View> repairPicture(ClipDock& d, const std::string& key);  // click hum noise verb ess spec
std::unique_ptr<ui::View> gainPicture(ClipDock& d);
std::unique_ptr<ui::View> slicePicture(ClipDock& d);
// off the UI thread
std::shared_ptr<ClipMeasure> measureClip(const Buf& b);
WaveCols waveCols(const Buf& b, size_t frames);
// the slices in play order for the clip's cuts
std::vector<SlicePad> pads(const ClipDock& d);

}  // namespace fn::clipfx
