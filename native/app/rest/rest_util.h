// Fortuan Native (task NGP7): what the rest/ files share (not part of the app's API).
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "core/app_core.h"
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

void installA(AppCore& app, Reg& C);
void installClips(AppCore& app, Reg& C);
void installB(AppCore& app, Reg& C);      // listen.cpp: references, album, Fit to headroom
void installViews(AppCore& app, Reg& C);  // song_views.cpp: phrases, build, energy arc, maps, tour
void installC(AppCore& app, Reg& C);      // files_c.cpp: DAWproject, bundle, signing, OSC, device import, zones, warp tool
void installRacks(AppCore& app, Reg& C);
void installPitch(AppCore& app, Reg& C);
// the Pitch tool's picked note (pitch_tool.cpp), for the bar of the clip editor
struct PitchPick { std::string clip; int note = -1; };
const PitchPick& pitchPick();
std::function<void()>& onPitchPick();                    // another note picked, or its values changed
void pitchNeedNotes(AppCore& app, const std::string& clipId);  // finds the clip's notes when it has none yet
bool pitchField(AppCore& app, const char* key, double v);  // sets the picked note's g | fm | vb (one undo step per value change)
bool pitchSplit(AppCore& app, double sec);               // the picked note; sec < 0 = at the playhead when it is in the note, else in the middle
bool pitchJoin(AppCore& app);
void installClipEdit(AppCore& app);                      // clip_edit.cpp: audio clips edited in place
bool openClipEdit(AppCore& app, const std::string& clipId, const std::string& mode);  // clip | warp | pitch | slices | spectral
std::string clipEditMode();                              // "" = closed
void closeClipEdit();
// a new Sampler track below srcTrack: buffers on keys (sampler.cpp part of clip_edit.cpp); clips = its clips or null
struct Zone { std::string name, buf; int lo = 0, hi = 127, root = 60; };
bool newSampler(AppCore& app, const std::vector<Zone>& zones, int srcTrack, const std::string& name, const fm::Value& clips);
bool slicesToSampler(AppCore& app, const std::string& clipId);
void installSync(AppCore& app, Reg& C);
void installRecComputer(AppCore& app, Reg& C);   // rec_computer.cpp (task NGP8)   // midi_sync.cpp: MIDI clock and time code (task NGP8)  // pitch_tool.cpp: the Pitch tool and its render stage (task NGP8)  // racks.cpp: Rack chains, macros, saved racks (task NGP8)
bool saveBundle(AppCore& app, const std::string& out, std::string& err);
bool exportAlbum(AppCore& app, const std::string& outWav, std::function<void(bool, std::string)> done);
void openCpuPer(AppCore& app);
bool renderTestNote(AppCore& app, int track, const std::string& name);

// ---- Bounce (bounce.cpp): the one command that turns something of the song into audio
struct BouncePlan {
  std::vector<std::string> clips;  // these clips, or
  std::string track;               // all of a track, or of a group with everything in it (its id)
  bool one = false;                // one clip per track, first start to last end; else a clip each
  bool newTrack = false;           // beside the original, which is muted; else in its place (audio clips only)
  bool level = true;               // audio in place: gain and fades are baked in too
  bool fx = false;                 // with the track's effects, level and pan (always on a new track)
  // Paste as audio, MIDI dropped on an audio track: put the result on this track (id, "" = as above) at this beat
  bool place = false;
  std::string dst;
  double at = 0;
};
// false = nothing to bounce (said to the user). Audio clips in place are done at once, the rest renders in the background
// and lands as one undo step.
bool runBounce(AppCore& app, BouncePlan p);
void openBounce(AppCore& app, std::vector<std::string> clips, const std::string& track, bool one = false);
void installBounce(AppCore& app, Reg& C);

}  // namespace fn::rest
