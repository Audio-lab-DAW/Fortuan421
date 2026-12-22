// Fortuan Native (task RST-A): the web app's spectrum overlay (spo*): see-through windows with the live spectrum of one or
// more tracks, or the master, drawn over each other. 421Thalamus measures (Engine::showSpectra); a window is fed by the
// arrangement's meter steps and draws only when a new curve is there. No own timers.
#pragma once
#include <string>
#include <vector>

#include "core/ui/view.h"

namespace fn {
class AppCore;
namespace rest {

class SpectrumOverlay : public ui::View {
 public:
  SpectrumOverlay(AppCore& app, std::vector<std::string> src);
  ~SpectrumOverlay() override;
  std::vector<std::string> src;       // track ids, "@master"
  bool pinned = false, hold = true;
  SkPoint at{20, 90};
  enum Part { None, Add, Peak, Pin, Close, Name, Size, Move };
  SkRect part(Part p, int name = 0) const;  // local (tests click them)
  void feed();                        // a meter step: takes the newest curves
  void songChanged();                 // names, colours; tracks that are gone leave
  bool bare() const;                  // pinned or small: only the curve, and two buttons in the corner
  float topDb() const { return fTop; }
  float level(size_t source, double hz) const;  // the shown curve, dB
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool tick(double now) override;
  bool canFocus() const override { return true; }
  bool key(const KeyEvent& e) override;
  std::string describe() const override { return "Spectrum overlay"; }

 private:
  struct Curve { std::vector<float> db, peak; uint64_t seq = 0; };
  std::string nameOf(const std::string& id) const;
  SkColor colorOf(const std::string& id) const;
  void close();
  AppCore& fApp;
  std::vector<Curve> fC;
  std::vector<float> fNameW;
  float fTop = -10, fW = 460, fH = 210;
  Part fDrag = None;
  SkPoint fP0, fAt0;
  SkSize fSize0;
  double fFed = 0, fLast = 0;
  friend void installSpectrum(AppCore& app);
  friend void saveSpectra(AppCore& app);
};

SpectrumOverlay* openSpectrum(AppCore& app, const std::string& track);  // "@master" = the master
std::vector<SpectrumOverlay*> openSpectra();
void installSpectrum(AppCore& app);  // the feed, and the pinned windows of last time once a song is open

}  // namespace rest
}  // namespace fn
