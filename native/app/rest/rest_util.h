// Fortuan Native (task NGP7): what the rest/ files share (not part of the app's API).
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "core/app_core.h"
#include "core/ui/live_sign.h"
#include "core/ui/widgets.h"
#include "song/song.h"

namespace fn::rest {

using ui::Ctx;
using ui::View;

// registers one command (skipped when another part registered the id first: its own version wins)
struct Reg {
  std::function<void(const char*, const char*, const char*, const char*, std::function<void()>, std::function<bool()>)> add;
  void operator()(const char* id, const char* title, const char* group, const char* kw, std::function<void()> run,
                  std::function<bool()> checked = nullptr) const {
    add(id, title, group, kw, std::move(run), std::move(checked));
  }
};

inline song::Song* songOf(AppCore& app) {
  ui::ArrangeScreen* a = app.arrangement();
  return a && a->song() && !a->song()->empty() ? a->song() : nullptr;
}
inline void needSong(AppCore& app) { app.ui().notify("Open a song first", 0); }

// a floating window with a title row and a close button; Escape closes it
class Sheet : public ui::Box {
 public:
  Sheet(const std::string& title, float w);
  ~Sheet() override;  // leaves the list of open sheets (a window that closes takes its sheets along)
  bool key(const KeyEvent& e) override;
  ui::View* body = nullptr;  // add rows here
  ui::Label* note = nullptr; // one line under the body
  ui::SignView* sign = nullptr;  // before it: hidden until sign->work(...)
  void close();
};
// opens a sheet (one per id: an open one with the same id is closed first) at the top right of the window
Sheet* openSheet(AppCore& app, const std::string& id, std::unique_ptr<Sheet> s);
Sheet* findSheet(const std::string& id);

// a view that paints itself through a function (graphs, maps)
class Paint : public ui::View {
 public:
  using Fn = std::function<void(SkCanvas*, const SkRect&, const Ctx&)>;
  explicit Paint(Fn f, float h) : fF(std::move(f)) { height(h); }
  void paint(SkCanvas* c, const Ctx& x) override { if (fF) fF(c, bounds(), x); }
  Fn fF;
};
void drawText(SkCanvas* c, const Ctx& x, const std::string& s, float px, float py, float size, SkColor col, bool right = false);

// a whole song beat range [a, b): the loop when it is on, else the selected clips, else the whole song
bool workRange(AppCore& app, double& a, double& b, std::string* from = nullptr);

// a bounce in flight: the engine is polled on display frames until it answers (the arrangement only ticks while it plays)
void bouncePending(AppCore& app, int delta);
int pendingBounces();

void installA(AppCore& app, Reg& C);
void installClips(AppCore& app, Reg& C);
void installB(AppCore& app, Reg& C);      // listen.cpp: references, album, Fit to headroom
void installViews(AppCore& app, Reg& C);  // song_views.cpp: phrases, build, energy arc, maps, tour
void installC(AppCore& app, Reg& C);      // files_c.cpp: DAWproject, bundle, signing, OSC, device import, zones, warp tool
void installRefs(AppCore& app, Reg& C);   // references.cpp: reference tracks
void refsPlaced(AppCore& app);            // the playhead was moved, started or stopped
void installFair(AppCore& app, Reg& C);   // fair.cpp: a bypass with the level matched
void installMix(AppCore& app, Reg& C);    // mixcheck.cpp: the Mix check window (task W1-E)
void installInstWindows(AppCore& app);    // inst_windows.cpp
void installCasts(AppCore& app);          // casts.cpp
void installRacks(AppCore& app, Reg& C);
void openSerpent(AppCore& app, const std::string& track, const std::string& fx);  // serpent.cpp: the effects inside its loop
void installBounce(AppCore& app, Reg& C);  // bounce.cpp
void installPitch(AppCore& app, Reg& C);
void installSongKey(AppCore& app, Reg& C);  // song_key_window.cpp: the whole song to another key
void installVoices(AppCore& app, Reg& C);   // voice_window.cpp: one track per voice of the selected clips
void installSync(AppCore& app, Reg& C);
void installRecComputer(AppCore& app, Reg& C);   // rec_computer.cpp (task NGP8)   // midi_sync.cpp: MIDI clock and time code (task NGP8)  // pitch_tool.cpp: the Pitch tool and its render stage (task NGP8)  // racks.cpp: Rack chains, macros, saved racks (task NGP8)
bool saveBundle(AppCore& app, const std::string& out, std::string& err);
bool exportAlbum(AppCore& app, const std::string& outWav, std::function<void(bool, std::string)> done);
void openCpuPer(AppCore& app);
bool renderTestNote(AppCore& app, int track, const std::string& name);
// a MIDI clip rendered by its own instrument (only that clip sounds) onto an audio track (-1 = a new one) at its start
bool bounceClipToAudio(AppCore& app, const std::string& clipId, int dstTrack, double at = -1);

}  // namespace fn::rest
