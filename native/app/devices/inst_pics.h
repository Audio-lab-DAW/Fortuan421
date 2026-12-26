// Fortuan Native: the instruments' own pictures and their grab points, as in the web app (its task IVT touch engine).
// Each picture says how wide it is, how it is drawn and where its handles sit. PictureView (panel.cpp) does the rest for
// all of them: a handle lights up under the mouse with its number, a drag moves the same values as the dials. Both are pure
// functions of the device's values: no timers, nothing is drawn while nothing changes.
#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "devices/heard.h"
#include "devices/pictures.h"
#include "devices/wave_stack.h"
#include "include/core/SkPath.h"
#include "include/core/SkPoint.h"
#include "include/core/SkSize.h"

namespace fn::dev {
// two and a half turns of one of Rosetta's sounds ("swarm"; engine/core/macro_osc.h), its two dials 0 to 1, as loud as 1
std::vector<float> soundWave(const std::string& sound, double x, double y);
// two pools at x0 and x1 on the height y that run into each other where they come close: one outline (Rosetta, Electrum)
SkPath poolOutline(float x0, float r0, float x1, float r1, float y);


// one thing you can grab. set() gets the pointer and the way it went since the press; the geometry stays as it was at the
// press, so a picture that rescales while it changes does not run away from the hand.
struct PicHandle {
  // Line: a vertical hairline (from y down to y1). Box: the whole of `box`. Throw: from the press to where it is let go; set() runs once, then
  // Thumb: the upright grip of a slider bar
  enum Look { Dot, Line, Ring, Bright, Box, Throw, Thumb };
  std::string id;
  float x = 0, y = 0;
  SkColor c = SK_ColorWHITE;
  std::string tag;                 // what shows beside it: "Cutoff 2.4 kHz"
  std::vector<std::string> keys;   // the values it moves; "c:key" = a choice
  std::function<void(DeviceState&, SkPoint p, SkPoint d)> set;
  Look look = Dot;
  float reach = 13, y1 = 0;
  std::string part;                // set() changes this part of the instrument instead of numbers (an FX curve); told on release
  SkRect box = SkRect::MakeEmpty();
  bool hear = false;               // letting go plays the instrument
  bool now = false;                // press() found it: the press itself already moves it to the pointer
  bool view = false;               // it only changes how the picture is looked at: the song and the sound hear nothing of it
  bool button = false;             // it works while it is held: set() with p = (1, 0) on the press, p = (0, 0) when it is let go
  bool click = false;              // let go without a pull, it is a click on the picture there (InstPic::tap)
  std::function<void(DeviceState&)> letGo;  // it is there only while it is held: what its values are again when the mouse lets go
};

// what the picture's own buttons and the pen keep between two paints (not in the song)
struct PicUi {
  bool amp = false;                    // Kick designer: the level curve instead of the pitch curve
  bool draw = false;                   // the Draw button is on
  float tools = 0;                     // how wide the picture's own buttons stand at its top left (Draw, Reset; rule MT2), 0 = none
  int hover = -1;                      // Drum kit: the pad under the mouse
  double span = 0;                     // Kick designer: the time axis is held during a drag (seconds, 0 = free)
  std::vector<SkPoint> pts;            // the pen's stroke; a throw: from, to
  std::vector<float> cols;             // Kick designer: the curve under the pen, one height per point
  std::string base;                    // Fractal: the drawing before this stroke
  bool busy[2] = {false, false};       // Ballistic: a sound is being listened to for oscillator A, B
  bool mic = false;                    // Sing: it listens, so the picture shows the voice in place of its example
  SkPoint at{-1, -1};                  // a measuring device: the pointer over it, for the reading under it (-1 = not there)
};

struct PicClock {
  double beat = 0;    // the song's place
  double since = -1;  // beats since the last note that starts the device's curve (Volume Shaper), -1 = none yet
};

// a button that changes what the picture shows in one go (pic_tools.h): its id says which sign it has
struct PicTool { const char *id, *name, *tip; };
struct InstPic {
  float width = 196;
  void (*paint)(SkCanvas*, SkSize, const PicArgs&, const PicUi&) = nullptr;
  void (*handles)(const DeviceDef&, const DeviceState&, SkSize, const PicUi&, std::vector<PicHandle>&) = nullptr;
  bool pen = false;      // has Draw and Reset buttons, on the picture (rule MT1)
  bool modes = false;    // has Pitch and Amp buttons, on the picture
  bool hear = false;     // a click beside the handles plays the instrument
  int hearPitch = 36;
  bool pads = false;     // the Drum kit: 16 pads to click (drum_pads.h)
  bool after = false;    // letting go of a grab point plays the instrument
  bool during = false;   // the instrument plays while a grab point is held
  // a press beside the grab points takes the nearest one: it comes to the pointer (Across: only left / right) or moves with it
  enum Jump { No, There, Across, Near } jump = No;
  // the wheel and a double-click over the picture; true: the state changed, keys: what
  bool (*wheel)(const DeviceDef&, DeviceState&, SkSize, SkPoint, float dy, std::vector<std::string>& keys) = nullptr;
  bool (*twice)(const DeviceDef&, DeviceState&, SkSize, SkPoint, std::vector<std::string>& keys) = nullptr;
  bool (*right)(const DeviceDef&, DeviceState&, SkSize, SkPoint, std::vector<std::string>& keys) = nullptr;  // the right button
  bool (*press)(const DeviceDef&, const DeviceState&, SkSize, SkPoint, PicHandle& held) = nullptr;  // a press beside the grab points that takes hold of something
  bool (*tap)(const DeviceDef&, DeviceState&, SkSize, SkPoint, std::vector<std::string>& keys) = nullptr;  // a click beside the grab points; true: it changed something. The key "menu:k" opens choice k's list there
  bool (*paper)(SkSize, SkPoint) = nullptr;  // a press there beside the grab points paints (sheetStroke)
  bool tapFirst = false;  // with jump: a press beside the grab points is that click where there is something to click, and takes the nearest one along elsewhere
  const char* (*turns)(const DeviceState&, SkSize, SkPoint) = nullptr;  // a drag there turns the picture (the pointer is an open hand): what to say about it; null: it does not
  const char* (*slides)(const DeviceState&, SkSize, SkPoint) = nullptr;  // a drag there slides a value: what to say about it; asked before turns
  int (*pitchAt)(const DeviceState&, SkSize, SkPoint) = nullptr;  // the note a click there plays (a key, a pad), -1 = none; unset: hearPitch
  // what moves while it plays, drawn over the still picture (a.heard is set). Keep it cheap: up to 30 times a second. Null: nothing moves
  void (*move)(SkCanvas*, SkSize, const PicArgs&, const PicUi&) = nullptr;
  bool song = false;     // an effect's: it moves while the song plays, whatever the notes are (a.heard->rep(0) = the song's place in beats)
  // an effect that tells of its own state while sound passes (its display report, a.heard->report): whether this report has
  // something to show. While it has, move() draws it; for nobody else does the engine send reports
  bool (*told)(const std::vector<float>& report) = nullptr;
  double (*waits)(const DeviceDef&, const DeviceState&) = nullptr;  // seconds of silence it goes on through: a delay's next echo may still come
  // a measuring device (gauge.h): what changes while sound passes, drawn over the still picture; paint() draws it too unless a.under
  void (*live)(SkCanvas*, SkSize, const PicArgs&, const PicUi&) = nullptr;
  // the Ducker: what its reports change, drawn over the still picture while they come (a.duck); paint() is what stands still
  void (*over)(SkCanvas*, SkSize, const PicArgs&, const PicUi&) = nullptr;
  // where the song is in what the picture shows (a curve's cycle, a row of steps), drawn over the still picture while the song
  // moves: place = that spot, 0..1, or -1 for none; head = draws it and gives the box it takes (null canvas: only the box)
  double (*place)(const DeviceDef&, const DeviceState&, const PicClock&) = nullptr;
  SkRect (*head)(SkCanvas*, SkSize, const PicArgs&, double place) = nullptr;
  // the buttons beside it ("c:@tools" in its design line) and its right-click menu; tool does one: true: the state changed, keys: what
  const std::vector<PicTool>* tools = nullptr;
  bool (*tool)(const DeviceDef&, DeviceState&, const std::string& id, std::vector<std::string>& keys) = nullptr;
  // its tools "copy" and "paste": what it shows as a short text, and back (false: the text is none of its)
  std::string (*code)(const DeviceState&) = nullptr;
  bool (*fromCode)(DeviceState&, const std::string& text, std::vector<std::string>& keys) = nullptr;
  double (*tail)(const DeviceDef&, const DeviceState&) = nullptr;  // seconds it goes on moving after a note's end; null: its release
};
void addPics2(std::map<std::string, InstPic>& o);  // FX, Percussion, Plant, Sampler, Wavetable, Bounce (inst_pics2.cpp)
void addPics3(std::map<std::string, InstPic>& o);  // Emit, Vector Grain, Vector FM, Orbit (inst_pics3.cpp)
void addPics4(std::map<std::string, InstPic>& o);  // Resonant Matter, Filament, Monolith, Lattice, Topograph, Piano (inst_pics4.cpp)
void addPics5(std::map<std::string, InstPic>& o);  // Quasar, Cortex, Proxima Centauri, Sing Synth, Mouth Kit (inst_pics5.cpp)
void addPics6(std::map<std::string, InstPic>& o);  // Ballistic (inst_pics6.cpp)
void addPics7(std::map<std::string, InstPic>& o);  // the creative instruments of group G5: Starlings, Butterfly, Throat (inst_pics7.cpp)
void addPics8(std::map<std::string, InstPic>& o);  // and Canvas (inst_pics8.cpp)
// a stroke on Canvas's sheet: 0 the press, 1 on, 2 let go; wipe = Shift. true: the engine hears of it now (keys: what)
bool sheetStroke(DeviceState& s, SkSize z, SkPoint p, int phase, bool wipe, std::vector<std::string>& keys);
bool sheetHeld();  // a stroke is under way: the song gets it as one step, however long the hand rests in it
sk_sp<SkImage> soundPicture(const std::string& id);  // a sound left to right, 40 Hz to 16 kHz bottom to top (Emit's; inst_pics3.cpp); null: no such sound
void addPics9(std::map<std::string, InstPic>& o);  // Carousel (inst_pics9.cpp)
void addPicsMeldo(std::map<std::string, InstPic>& o);  // the two-part synth (inst_pics_meldo.cpp)
void addPicsEtrum(std::map<std::string, InstPic>& o);  // Electrum (inst_pics_etrum.cpp)
// the tab of the parameters a device shows (by the device's id): a picture that follows the tabs draws that part
void setPicTab(const std::string& deviceId, int tab);
int picTab(const std::string& deviceId);
int wavetableOf(const std::string& key);  // Ballistic: which wavetable (0 A, 1 B) a setting its picture moves belongs to, -1 = neither
// how Ballistic's stack of waves is looked at (by the device's id): kept while the app runs, not in the song, no undo
StackView picView(const std::string& deviceId);
void setPicView(const std::string& deviceId, const StackView& v);
// Psy Bass: a ready-made roll or another division was picked ("c:ppk", "c:pdv"): its steps go into the state. true: they changed
bool psyRollPicked(DeviceState& s, const std::string& key);
// Pitch Correction: Own notes was switched on ("c:cus") with nothing picked yet: it starts from the notes of Key and Scale. true: they changed
bool ownNotesPicked(const DeviceDef& d, DeviceState& s, const std::string& key);
constexpr int kBallisticSources = 22, kBallisticTargets = 26;  // with none at 0; the numbers are the engine's (instruments/venom.cpp)
const char* ballisticSource(int i);  // the names in Ballistic's matrix
const char* ballisticTarget(int i);
const InstPic* instPic(const std::string& type);  // null: the device has its family's picture
const InstPic* fxPic(const std::string& type);    // an effect with a picture of its own (fx_pics.cpp); null: its family's
inline const InstPic* ownPic(const std::string& type, bool inst) { return inst ? instPic(type) : fxPic(type); }

void paintHandles(SkCanvas* c, SkSize s, const PicArgs& a, const std::vector<PicHandle>& hs, const std::string& hot, bool drag);
int handleAt(const std::vector<PicHandle>& hs, SkPoint p);  // the handle under the pointer, -1 = none

// the pen (Kick designer, Fractal): a press, its moves and its end. true: the state changed. keys: what it moved.
bool penDown(const DeviceDef& d, DeviceState& s, PicUi& u, SkSize z, SkPoint p, std::vector<std::string>& keys);
bool penMove(const DeviceDef& d, DeviceState& s, PicUi& u, SkSize z, SkPoint p, std::vector<std::string>& keys);
bool penUp(const DeviceDef& d, DeviceState& s, PicUi& u, std::vector<std::string>& keys);
bool penReset(const DeviceDef& d, DeviceState& s, const PicUi& u, std::vector<std::string>& keys);

// the song's tempo, for pictures drawn in note lengths (Psy Bass, Fractal) and dials held to one (note_lengths.h); moves: the
// song has tempo changes, and this is its first tempo
void setPicTempo(double bpm, bool moves = false);
double picTempo();
bool picTempoMoves();
// the song's key (-1 = none), for the Sing Synth's picture
void setPicKey(int root, const std::string& scale);
int picKeyRoot();                 // the song's key as pictures see it: -1 = the song has none
const std::string& picKeyScale();
// Cortex: the name of a model made on its Train page
void setPicModel(std::function<std::string(const std::string& id)> name);
std::string builtInTableName(bool venom, const std::string& id);  // Wavetable's by key ("basic"), Ballistic's by number ("3", "-2")
// the song's own audio as low / high pairs (the Sampler's picture); null: no such audio
void setPicSample(std::function<const std::vector<int16_t>*(const std::string& id)> f);
// the same audio itself, one channel; empty: no such audio
double picSeconds(const std::string& id);  // how long a sample is, 0 = unknown
void setPicAudio(std::function<std::vector<float>(const std::string& id, double& sr)> f);

}  // namespace fn::dev
