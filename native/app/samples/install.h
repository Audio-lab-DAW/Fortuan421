// Fortuan Native (task NGP samples): wires the sample library and the clip log into the app with one call from AppCore.
//   commands: smp.panel (Sample browser…), smp.addFolder, smp.rescan, mix.whereClipped (Where it clipped…), mix.clearClips
//   the listening thread runs only while the transport is stopped (fed by ArrangeScreen::onMeters)
//   the clip log is fed by the same hook (track meters; "@master" once the engine reports the master)
#pragma once
#include "arrange/arrange.h"
#include "frame/frame.h"
#include "samples/cliplog.h"
#include "samples/library.h"
#include "samples/sound_search.h"
#include "samples/views.h"

namespace fn::smp {

class SamplesFeature;
constexpr const char* kSoundSearchPref = "samples.soundSearch";  // typed search by sound: off until the user asks for its download
// Adds a hidden holder view to the window's root (it lives as long as the window) and registers the commands.
SamplesFeature* installSamples(frame::AppFrame& f, ui::Window& w, ui::ArrangeScreen* arr);

// the adapters over today's arrangement + song (also used by the tests)
class ArrangeSampleHost : public SampleHost {
 public:
  ArrangeSampleHost(Host& host, ui::ArrangeScreen* arr) : fHost(host), fArr(arr) {}
  SongInfo song() override;
  bool preview(const Sample& s, double rate, std::string* why) override;
  bool insert(const Sample& s, std::string* why) override;
  void stopPreview() override;
  int sounding() override { return fArr ? fArr->engine().soundingPreview() : -1; }
  bool toSampler(const Sample& s, std::string* why) override;
  void pickFolder(std::function<void(const std::string&)> done) override;

 private:
  std::string intoSong(const Sample& s, std::string* why, Pcm* sound = nullptr);  // sound: what was read
  Host& fHost;
  ui::ArrangeScreen* fArr;
};

class ArrangeClipHost : public ClipLogHost {
 public:
  ArrangeClipHost(ui::ArrangeScreen* arr, ClipLog& log) : fArr(arr), fLog(log) {}
  std::vector<ClipTrackInfo> tracks() override;
  double songBeats() override;
  std::vector<ClipWaveCell> wave() override;
  std::string clock(double beat) override;
  void locate(double beat) override;
  void go(const ClipPlace& p) override;
  SkRect shown(const ClipPlace& p) override;
  void why(const ClipPlace& p) override;

 private:
  ui::ArrangeScreen* fArr;
  ClipLog& fLog;
};

class SamplesFeature : public ui::View {
 public:
  SamplesFeature(frame::AppFrame& f, ui::Window& w, ui::ArrangeScreen* arr);
  ~SamplesFeature() override;
  Library lib;
  SoundSearch sound;  // after lib, which it feeds
  ClipLog clipLog;
  const void* fBarsOf = nullptr;  // the song and version clipLog's bars are from
  uint64_t fBarsAt = 0;
  ArrangeSampleHost sampleHost;
  ArrangeClipHost clipHost;
  // the transport as the meter hook last saw it (read by the listening thread)
  std::atomic<bool> playing{false};
  std::atomic<double> lastTick{0};
  void meters(double beat, bool playing, const std::vector<std::pair<std::string, song::Meter>>* m);
  ui::View* openBrowser(SampleBrowser** out = nullptr);
  std::function<void(const std::string& dir, bool open)> onFolder;  // a folder joined the library: the Browser shows it; open: its Samples tab comes up
  void marks();
  ui::View* openClips();

 private:
  uint64_t fMarksAt = 1;
  ui::View* fClips = nullptr;  // the open Where it clipped window
  int fLogOf = 0;  // ArrangeScreen::songsOpened() of the song the log is about
  ui::Window& fWin;
  ui::ArrangeScreen* fArr;
};

}  // namespace fn::smp
