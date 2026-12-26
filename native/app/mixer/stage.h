// Fortuan Native: the Mixer's Stage view (Mixer redesign part 7; docs/native-ui/mixer.md, "The Stage view"). A room with
// the listener in it, and every channel as a ball where it is heard from. The picked channel stands beside the room as a
// whole strip, with a panel for its place, its move through the song and the room itself.
//
// StagePane is the room: it paints itself, the bars over it and the three lanes under it. What does not change while the
// song plays (floor, walls) is one kept picture; a level redraws only the circle around its ball, the playhead is the
// window's overlay, and nothing here owns a timer: levels and moves follow the Mixer's meter step (ui::MixerRate). It asks
// for frames itself only while a room or a placement glides and while the test sound goes round (docs/perf/cpu-rules.md).
//
// What a sound's place means and how it is heard: docs/stage-space.md. The song's side is in stage_song.h.
#pragma once
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "include/core/SkPath.h"
#include "include/core/SkPicture.h"
#include "mixer/room_cam.h"
#include "mixer/stage_song.h"
#include "song/engine.h"
#include "song/knobs.h"

namespace fn::ui {
class MixerPanel;

class StagePane : public View {
 public:
  static constexpr float kLeast = 340;  // narrower than this and the strip beside it goes, then the panel
  explicit StagePane(MixerPanel* p);
  ~StagePane() override;
  std::string describe() const override { return "Stage"; }
  void place(float w, float h);
  void sync();                // the song, the selection or a value changed
  bool step();                // the Mixer's meter step: levels, moves, the playhead; true = a level still falls
  void stopped();             // the song stands: every sound where its lanes are now
  void close();               // the view or the Mixer closes: a drag ends, the test sound stops
  void playheadMoved();
  void moved(int track);      // a fader or a pan moves this one

  int picked() const { return fPicked; }  // the channel beside the room, -1 = none

  // what the panel shows and does
  struct Facts { bool in = false; double metres = 0, turn = 0, share = 0, height = 0; };  // turn: degrees, right positive
  Facts facts(int track) const;
  bool spaceOn() const { return fSpace; }
  const al::stage::Room& room() const { return fRoom; }
  std::string roomWords() const;         // "warm, tail 0.8 s"
  void space(bool on);
  void takeRoom(const std::string& id);
  void takeWall(const std::string& id);
  void takePlace(int p);                 // a ready-made placement
  void putIn(int track, bool in);        // into the room, or dry in front of the listener again
  void setFollow(int track, bool on);    // "Fader moves it"
  void setOut(bool headphones);
  void roomChanged();                    // amount, tail, walls or size: the engine and the test sound take it
  bool drawing() const { return fDraw; }
  bool recording() const { return fRecord; }
  void setDrawing(bool on);
  void setRecording(bool on);
  bool taking() const { return fDrag.kind == Drag::Take; }
  void clear();                          // the picked sound's move
  int pathBars() const;
  bool pathRepeats() const;
  void setPathBars(int n);
  void setPathRepeats(bool on);
  void range(double& a, double& b) const;  // the stretch the lanes under the room show: the loop, or a page of bars
  // the test sound
  bool testing() const { return fTest; }
  void setTest(bool on);
  void setTestSound(int i);
  int testSound() const { return fTestSound; }
  bool testRound() const { return fTestRound; }
  void setTestRound(bool on);
  void putTest(double x, double y, double z);  // metres from the ears

  void setCam(int view);                 // RoomCam::View
  void zoom(float by);
  void resetCam();
  bool holding(int track) const { return fDrag.track == track && (fDrag.kind == Drag::Sound || fDrag.kind == Drag::Take); }

  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOverlay(SkCanvas* c, const Ctx& x) override;
  SkRect overlayArea() const override { return fLanes; }
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool pinches() const override { return true; }
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  bool tick(double now) override;
  void stilled() override;
  void hoverChanged() override;
  Cursor cursorAt(SkPoint p, uint32_t) const override;
  std::string hintAt(SkPoint p) const override;
  std::string helpAt(SkPoint p, SkRect* area) const override;
  void themeChanged() override;

  // the parts one can press. i: which one of its row (a room, a wall, ...), a ball's place in the list, a lane
  enum What { Nothing = 0, SpaceSw, RoomB, CamB, ZoomB, WallB, PlaceB, EchoSw, TestB, TestPick, RoundSw, Lane, Ball, TestBall, Ground };
  struct Hit { What what = Nothing; int i = -1; bool operator==(const Hit& o) const { return what == o.what && i == o.i; } };
  Hit hit(SkPoint p) const;

  // tests (local rectangles, empty = not shown; i -1 = the drop-down that stands for the whole row)
  SkRect partRect(What w, int i = -1) const;
  SkRect viewRect() const { return fView; }
  SkRect lanesRect() const { return fLanes; }
  struct Seen { int track = -1; bool in = false, moves = false; SkPoint at{0, 0}; float r = 0, level = 0; SkRect label = SkRect::MakeEmpty(); };
  Seen seen(int track) const;            // track -1 = there is no such ball
  int sounds() const { return (int)fBalls.size(); }
  SkPoint youAt() const { SkPoint q{0, 0}; fCam.at(world(0, 0, 0), q); return q; }  // the listener
  const RoomCam& cam() const { return fCam; }
  SkPoint testAt() const { return fTestQ; }
  bool gliding() const { return fGlide; }
  int backs = 0, lanePics = 0;           // how often the room and the lanes were drawn into their pictures

 private:
  // one channel in the picture
  struct Item {
    int track = -1;
    std::string id, name;
    SkColor col = 0;
    bool in = false, moves = false, mute = false, dim = false, arm = false;
    float wide = 1;
    V3 at, from;                         // where it is drawn, and where a glide began
    std::vector<V3> path;                // its way over the stretch the lanes show, on the floor
    float lv = 0, shown = 0;             // its level, and as it was drawn last
    // on the screen
    bool seen = false;
    SkPoint q{0, 0}, foot{0, 0};
    bool footSeen = false;
    float rad = 0, depth = 0;
    SkRect box = SkRect::MakeEmpty(), disc = SkRect::MakeEmpty(), label = SkRect::MakeEmpty();
    float textW = 0;
    fm::Value of;                        // the track these were read from
    bool mods = false;                   // a modulator moves its place
  };
  struct Part { What what; int i; SkRect r; std::string text; enum Kind { Block, Tick, Chip, Word } kind = Block; };
  struct Drag {
    enum Kind { None, Sound, Take, Path, Turn, Test } kind = None;
    int track = -1;
    std::string id;
    SkPoint down{0, 0};
    float yaw = 0, pitch = 0;
    double x = 0, y = 0, z = 0;          // where it was, metres from the ears
    double gain = 1, pan = 0;
    bool in = false, moved = false;
    std::vector<std::string> pids;       // the knobs this hand holds
    bool light = false;                  // the engine alone hears it on the way, the song is written when the hand lets go
    std::vector<double> to;              // then: where each of the knobs is meanwhile
    double hx = 0, hy = 0, hz = 0;       // where the hand has it now
  };

  void gather();                         // the channels that have a ball, from the song
  void aim(bool glide);                  // where each of them stands now
  V3 standAt(const Item& b) const;
  double axis(int track, int a) const;   // metres, with its lane and its modulators
  V3 world(double x, double y, double z) const;  // metres from the ears -> the picture's room
  void startGlide();
  void look();                           // the camera for this size and room
  void project();                        // the balls on the screen, their labels, and what of it has to be drawn again
  void layBars();
  void moveAll();                        // everything in the picture moves: the camera turned, the room changed
  void drop(const Hit& h);               // the menu of a drop-down
  void press(const Hit& h);
  void hot(const Hit& h);
  void dragTo(SkPoint p, uint32_t mods);
  void letGo();
  void turn(const std::string& pid, double n);
  void heardPlace(int track, double x, double y, double z);  // the engine alone, while a take runs
  void takeStep();
  void takeEnd(bool last);
  void sendTest(bool again = false);
  void testMoved();
  void drawBack(SkCanvas* c) const;      // the floor, its grid and the walls
  void drawBall(SkCanvas* c, const Ctx& x, const Item& b) const;
  void drawHead(SkCanvas* c, const Ctx& x) const;
  void echoes(SkRect& dirty);            // where the picked sound's first echoes are on the screen
  void drawEchoes(SkCanvas* c) const;
  void drawRadar(SkCanvas* c, const Ctx& x) const;
  SkRect radar() const;                  // the small map of the Inside view, empty = not shown
  void drawLanes(SkCanvas* c, const Ctx& x);
  bool chosen(const Part& p) const;      // a button of the bars that is on
  void drawBars(SkCanvas* c, const Ctx& x, class Lit& lit) const;
  std::string hintText() const;
  float k() const;                       // how large the things in the picture are, by the room's size
  int itemOf(int track) const;

  MixerPanel* fP;
  float fW = 0, fH = 0;
  // ---- the song's side
  bool fSpace = false, fPhones = false;
  al::stage::Room fRoom;
  int fPicked = -1, fPlaceNow = -1;
  std::string fPickedId;
  fm::Value fSpaceOf, fTracksOf;         // what the last sync read
  std::vector<Item> fBalls;
  std::vector<int> fOrder;               // far ones first
  std::vector<int> fOfTrack;             // a track's place in fBalls
  // ---- the picture
  RoomCam fCam;
  float fDimW = 8, fDimD = 9, fDimH = 3.2f, fFromW = 8, fFromD = 9, fFromH = 3.2f;  // the room as drawn: it glides to another size
  bool fGlide = false, fWantGlide = false;
  double fGlideT = 0;
  float fInYaw = -0.35f, fInPitch = 0.1f;  // where one looks, standing inside
  sk_sp<SkPicture> fBack, fLanePic;
  double fLaneA = 0, fLaneB = 0;
  SkRect fView = SkRect::MakeEmpty(), fLanes = SkRect::MakeEmpty(), fBox = SkRect::MakeEmpty(), fYou = SkRect::MakeEmpty();
  float fTop = 0;                        // under the bars
  struct Echo { SkPath way; SkPoint at{0, 0}; bool seen = false, flat = false; };  // flat: by the floor or the ceiling
  std::vector<Echo> fEcho;               // the first echoes of the picked sound, on the screen
  SkRect fEchoBox = SkRect::MakeEmpty();
  std::vector<Part> fParts;
  Hit fHot;
  LinePos fPlay;
  // ---- the hand
  Drag fDrag;
  bool fDraw = false, fRecord = false;
  std::vector<stage::Spot2> fLine;       // the path being drawn, metres from the ears
  std::vector<stage::Move> fTake;        // the move being recorded
  bool fTook = false;                    // a pass of this take is in the song
  // ---- the test sound
  bool fTest = false, fTestRound = false;
  int fTestSound = 0;
  double fTestX = 0, fTestY = 2, fTestZ = 0, fTestT = -1;
  V3 fTestNow;
  SkPoint fTestQ{0, 0};
  SkRect fTestBox = SkRect::MakeEmpty();
};

// The panel beside the picked channel: its place in numbers and sliders, its move through the song, and the room.
class StagePanel : public View {
 public:
  static constexpr float kWide = 204;
  StagePanel(MixerPanel* p, StagePane* s);
  std::string describe() const override { return "Stage panel"; }
  void place(float w, float h);
  void sync();
  void step();  // while the song plays: the numbers of a sound that moves, a few times a second

  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void hoverChanged() override;
  Cursor cursorAt(SkPoint p, uint32_t) const override;
  std::string hintAt(SkPoint p) const override;
  std::string helpAt(SkPoint p, SkRect* area) const override;
  void knobSpots(std::vector<KnobSpot>& out) const override;

  enum What { Nothing = 0, SpaceOn, In, Follow, DrawB, RecB, ClearB, BarsB, RepeatSw, Phones, Speakers };
  SkRect partRect(What w) const { return fR[w]; }  // tests: empty = not shown
  Slider* heightSlider() const { return fHeight; }
  Slider* widthSlider() const { return fWidth; }
  Slider* trimSlider() const { return fTrim; }
  Slider* amountSlider() const { return fAmount; }
  Slider* tailSlider() const { return fTail; }
  const std::string& factText(int i) const { return fFact[i]; }  // distance, direction, room sound

 private:
  static constexpr int kWhats = Speakers + 1;
  void layout();
  bool readFacts();
  What hit(SkPoint p) const;
  void live(const char* key, double v);  // a placed sound's width or trim, heard at once
  MixerPanel* fP;
  StagePane* fS;
  float fW = 0, fH = 0;
  int fTrack = -2;
  bool fIn = false, fCan = false, fSpace = false, fMove = false, fSyncing = false;
  SkRect fR[kWhats] = {};
  float fFactsY = 0, fMoveY = 0, fTextY = 0, fRoomY = 0;  // 0 = not shown
  std::string fFact[3];
  std::vector<std::string> fSay;  // what stands there instead of the controls
  Slider *fHeight = nullptr, *fWidth = nullptr, *fTrim = nullptr, *fAmount = nullptr, *fTail = nullptr;
  What fHotW = Nothing;
  double fStepT = -1;
};

}  // namespace fn::ui
