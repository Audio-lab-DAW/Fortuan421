// Fortuan Native: the Visualizer (the web app's #vizp): the master's spectrogram and spectrum on one frequency axis, the
// scrolling waveform with bars and clipping, and the levels. A strip at the top, bottom, left or right, or its own window.
//   - Visualizer: what is chosen, the pictures' history, where the panel is. One per arrangement screen.
//   - VizPanel: the title row and one drawn body.
// Drawing rules (docs/perf/cpu-rules.md): it lives on the analyser's reports (30 a second), draws only then and rests 1.8 s
// after the sound ended. The scrolling pictures draw only new columns. Closed, it costs nothing.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "arrange/analyser.h"

namespace fn::ui {

struct VizState {
  bool on = false;
  std::string dock = "bottom";   // top, bottom, left, right, float
  std::string mode = "all";      // all, spec, fft, wave, lev
  std::string map = "viridis";   // viridis, magma, inferno, today
  std::string speed = "normal";  // slow, normal, fast
  int range = 90;                // dB
  float tilt = 4.5f;             // dB per octave
  bool hold = true;
  float h = 190, w = 300, fw = 560, fh = 300;  // docked height and width, the window's size
};

class VizPanel;

class Visualizer {
 public:
  static constexpr int P = song::LiveSpectrum::P, kCols = 2048;
  explicit Visualizer(Analysers& a) : ana(a) {}
  ~Visualizer();
  Analysers& ana;

  std::function<Window*()> window;
  std::function<void()> wakeUp;
  std::function<void()> onChange;       // the state changed: keep it
  std::function<MenuItem()> mapItem;    // the Map's own switch, first in the menu
  std::function<void(std::vector<MenuItem>&)> panelItems;  // more panels, after the Visualizer's own switch
  const VizState& state() const { return fS; }
  VizPanel* panel() const { return fPanel; }

  void show(bool on);
  void setDock(const std::string& where);  // also opens it
  void placeAt(const std::string& where);  // where it shows the next time, without showing it
  void setMode(const std::string& m);
  void set(const std::function<void(VizState&)>& change);  // one of the pictures' settings
  std::string save() const;
  void restore(const std::string& text);   // sizes and pictures; on and dock are settings of the app
  void songChanged();
  void settle() { if (fPlace) place(); }   // before the frame is drawn
  void step(double now);                   // after Analysers::step
  std::vector<MenuItem> menu();            // also the Map's right-click menu

  // the history
  std::vector<uint8_t> sg = std::vector<uint8_t>((size_t)P * kCols);  // 0 = nothing, else -0.6 dB steps; a column after the other
  uint64_t sgN = 0;
  std::vector<float> now = std::vector<float>((size_t)P, -240.f), top = now;  // smoothed with the tilt, and its highest
  float hold[2] = {-90, -90}, rms[2] = {0, 0};  // held peaks in dB; mean squares
  double colRate = 0;            // waveform columns a second, measured (0 = not yet)
  bool live = false;

 private:
  friend class VizPanel;
  void take(const song::LiveSpectrum& s, double now);
  void place();
  void forget();
  VizState fS;
  VizPanel* fPanel = nullptr;
  bool fPlace = false;
  double fAt = -1, fRateAt = -1;
  uint64_t fRateN = 0;
};

class VizPanel : public View {
 public:
  explicit VizPanel(Visualizer& v);
  ~VizPanel() override;
  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOver(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;
  std::string describe() const override { return "Visualizer"; }
  SkRect body() const;
  std::vector<std::pair<std::string, SkRect>> layout() const;  // the pictures shown and where
  void report() { invalidate(body()); }
  uint64_t frames = 0;

 private:
  friend class Visualizer;
  bool floating() const { return fV.fS.dock == "float"; }
  SkRect sizer() const;
  void sound(SkCanvas*, const Ctx&, float w, float h);     // spectrogram, axis, spectrum lying beside it
  void spectrum(SkCanvas*, const Ctx&, float w, float h);
  void wave(SkCanvas*, const Ctx&, float w, float h);
  void levels(SkCanvas*, const Ctx&, float w, float h);
  Visualizer& fV;
  bool fGone = false;
  void names();
  View* fHead = nullptr;
  std::vector<WebButton*> fModes;
  RingPicture fSg, fWave;
  bool fSizing = false;
  SkPoint fGrab{0, 0};
  SkSize fFrom{0, 0};
};

}  // namespace fn::ui
