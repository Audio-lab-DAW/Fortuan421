// Fortuan Native: the Ducker's live picture and its sidechain window (the web app's abxPaint / agBuild).
//   - Stopped: the shape of one duck after a hit (look-ahead, attack, hold, release, curve). Playing: the trigger filled in its
//     track's colour, how far this track ducks as a line in its own colour, the trigger level dashed; the last 4 seconds.
//   - The numbers are 421Thalamus' own display reports of this device ("dr", one per 512 frames), read only while a picture shows.
//   - No timer (docs/perf/cpu-rules.md): a picture is redrawn when a report came, at most 30 times a second, and rests after Stop.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "devices/panel.h"

namespace fn::dev {

struct TrackLook {
  std::string name;
  SkColor color = 0xff888888;
};

class DuckGraph {
 public:
  TrackLook src, own;       // the trigger's track (name "" = none chosen) and the one that ducks
  // a report: count = how many it stands for, k = the trigger's peak (linear), g = the lowest gain
  void put(int count, float k, float g, double now);
  bool live(double now) const { return now - fAt < 0.4; }
  bool step(double now);    // true while it is live (one more picture after that shows the shape again)
  float duckDb() const;     // how far it ducks now, dB (0 = not)
  float mostDb() const;     // the most in the last 4 s
  void draw(SkCanvas* c, const SkRect& r, const PicArgs& a, float rightInset);
  void lines(SkCanvas* c, const SkRect& r) const;  // the last 4 seconds alone: the trigger filled, how far it ducks as a line; 0 dB at the top, -60 at the foot
  static double gainAfter(const DeviceState& s, const DeviceDef& d, double ms);  // the shape: gain `ms` after a hit

 private:
  static constexpr int N = 376;  // 4 s of reports at 48 kHz
  float fK[N] = {}, fG[N] = {};
  int fAtI = 0, fHave = 0;
  double fAt = -1e9;
  bool fLive = false;
};

// "Kick ducks Bass": every setting of one Ducker, over the arrangement or the Mixer. It stays while other tracks are picked.
class DuckWindow : public ui::View {
 public:
  DuckWindow(const DeviceDef& d, DeviceState s, DeviceHost* host);
  void setState(const DeviceState& s);
  void setTracks(const TrackLook& src, const TrackLook& own);
  const DeviceState& state() const { return fS; }
  DuckGraph& graph() { return fGraph; }
  void put(int count, float k, float g);
  ui::Dial* dial(const std::string& k) const;
  std::function<void()> onClose, onSwap, onShow;
  std::function<void(SkPoint at)> onPick;  // the trigger's name: choose another track
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  void paintOver(SkCanvas* c, const ui::Ctx& x) override;
  std::string describe() const override { return "ducker window"; }
  float cornerRadius() const override { return 12; }

 private:
  class Picture;
  void sync();
  void set(const std::string& k, const std::string& v);
  void addDials(View* to, std::initializer_list<const char*> keys);
  const DeviceDef& fD;
  DeviceState fS;
  DeviceHost* fHost;
  DuckGraph fGraph;
  Picture* fPic = nullptr;
  ui::Button *fSrc = nullptr, *fHear = nullptr, *fBand = nullptr, *fPreset = nullptr;
  ui::Label *fOwn = nullptr, *fSays = nullptr, *fListen = nullptr;
  IconButton* fPower = nullptr;
  View* fFocus = nullptr;
  std::vector<std::pair<std::string, ui::Button*>> fParts;  // Listen to
  std::vector<std::pair<std::string, ui::Dial*>> fDials;
  bool fSyncing = false;
};

}  // namespace fn::dev
