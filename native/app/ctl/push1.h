// Fortuan Native (task NUI stage 12): Ableton Push 1 (Live Port) as the app's controller, rebuilt once from the page's
// Push code (tasks FT-C2a/b, PSB, P1V, PBR, P1DC, PRP, PHM, PMX, PSS, PRZ, PFB). One state machine; every change ends
// in paint(): the wanted screen, pad and button lights are computed from the state and only what differs from what the
// Push already shows is sent. The Push 1 has no MIDI clock from us, so its own pulse/blink channels are never used:
// pulses and blinks are stepped here on the frame clock (wakes only while something moves). Pads brightness (Settings)
// dims ordinary pad colours one or two shades; "raw" lights (held pads, flashes, Chord Match shades) keep their shade.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "core/note_name.h"
#include "ctl/arp.h"
#include "ctl/hub.h"
#include "ctl/push_light.h"
#include "ctl/push_map.h"
#include "ctl/push_pics.h"

namespace fn::ctl {

namespace p1 {
// SysEx head of every Push 1 message, and the display / mode commands after it
constexpr uint8_t SX[4] = {0xF0, 0x47, 0x7F, 0x15};
constexpr uint8_t kLine = 0x18, kClear = 0x1C, kLiveMode = 0x62, kPressure = 0x5C, kStrip = 0x63;
// buttons (CC numbers on the Live Port)
enum Btn : uint8_t {
  Tap = 3, Metro = 9, Tempo = 14, Swing = 15, Row1 = 20, Master = 28, Stop = 29, RateLo = 36, RateHi = 43,
  Left = 44, Right = 45, Up = 46, Down = 47, Select = 48, Shift = 49, Note = 50, Session = 51, AddFx = 52, AddTrack = 53,
  OctDn = 54, OctUp = 55, Repeat = 56, Accent = 57, Scales = 58, User = 59, Mute = 60, Solo = 61, PgL = 62, PgR = 63,
  Enc0 = 71, MasterEnc = 79, Play = 85, Rec = 86, New = 87, Dup = 88, Automation = 89, FixedLen = 90, Row2 = 102,
  Device = 110, Browse = 111, Track = 112, Clip = 113, Volume = 114, Pan = 115, Double = 117, Quantize = 116, Delete = 118,
  Undo = 119
};
// single-colour button values; bi-colour (upper row, rate column) amber / green / red / yellow shades
constexpr uint8_t kOff = 0, kDim = 1, kLit = 4, kFull = 127;
constexpr uint8_t kAmberDim = 7, kAmber = 10, kYellow = 16, kGreenDim = 19, kGreen = 22, kRedDim = 1, kRed = 4;
// pad palette (Live's 128 colours): 0 off, 1 dark grey, 2 grey, 3 white; hue groups g..g+3 = pale, full, medium, dim
constexpr uint8_t kWhite = 3, kPadGreen = 21, kPadRed = 5, kPadYellow = 13, kPadOrange = 9, kPadCyan = 33, kPadBlue = 45;
uint8_t colorOf(uint32_t rgb);       // nearest full colour of the palette for a track colour
uint32_t rgbOf(uint8_t index);       // what a palette index looks like (the app's Push window)
uint8_t shade(uint8_t full, int s);  // s 0 full, 1 medium, 2 dim, -1 pale (greys and specials unchanged)
std::string bar(double norm, bool bipolar);  // 8 glyph cells: 5 full, 3 half, 6 empty
std::string shortName(const std::string& s, size_t w);
std::string cells8(const std::vector<std::string>& c);   // 8 cells of 8 chars at columns 0, 9, 17, 26, ...
std::string cells4(const std::vector<std::string>& c);   // 4 boxes of 17 chars
// what is chosen, as a lit bar with its name in it (the display has no inverse letters: full cells take the place of the arrow
// and of every space). `wide`: the line has four boxes of 16, else eight cells of 8
std::vector<std::pair<int, int>> selSpans(const std::string& line, bool wide);  // first column, width
std::string selBar(std::string line, bool wide);
constexpr char kSelGlyph = 127, kFullGlyph = 5, kHalfGlyph = 3, kEmptyGlyph = 6;
}  // namespace p1

class Push1 : public Surface {
 public:
  using Send = std::function<void(const uint8_t*, size_t)>;
  Push1(Hub& hub, Send send);
  ~Push1() override;

  const char* profile() const override { return "push1"; }
  void attach() override;
  bool saysAgain() const override { return true; }
  void sayAgain() override;
  void detach() override;
  bool message(const uint8_t* b, size_t n) override;
  void tick(double now) override;
  double nextDue() const override;
  void refresh() override { paint(); }

  // ---- what the Push shows now (the app's Push window mirrors it cell for cell)
  const std::array<std::string, 4>& lcd() const { return fSentLine; }
  bool wideLines() const { return fWide; }                                 // see p1::selSpans
  uint8_t pad(int i) const { return fSentPad[i]; }   // i 0..63, bottom-left first
  uint32_t padColor(int i) const { return padShown(fShown[(size_t)i]); }  // as the eye sees it, 0xRRGGBB
  PadLight padLight(int i) const { return fShown[(size_t)i]; }
  uint8_t strip(int i) const { return fSentStrip[(size_t)i]; }  // the 24 lights beside the strip: 0, 1, 3
  // the picture that runs over the pads now (pic::None = none), and whether it stands for on
  pic::Id picture(bool* on = nullptr) const { if (on) *on = fMotion.on; return fMotion.kind == Motion::Picture || fMotion.kind == Motion::Door ? fMotion.what : pic::None; }
  bool moving() const { return fMotion.kind != Motion::None || buttonsMove(); }  // a picture, the ripple or the sweep runs
  bool still = false;  // tests: nothing of that runs, so the lights say at once what they stand for
  // the list on the screen (presets, devices, effects, instruments), for the window that shows the same one
  int listKind() const { return fBrKind; }     // -1 = closed
  int listLevel() const { return fBrLevel; }
  const std::array<int, 3>& listAt() const { return fBrSel; }
  void listPick(int level, int row);
  void listUse();
  void listLeave();
  bool glows(int cc) const { return fGlow.count(cc) > 0; }  // the light moves by itself: what it stands for is on
  uint8_t button(int cc) const { return fSentBtn[cc & 127]; }
  enum class Mode : uint8_t { Note, Drum, Session, Mixer, Chord };  // Chord = Chord Match on the pads (Shift + Note)
  enum class Page : uint8_t { Device, Volume, Pan, Scales, Repeat, Browser, Hold, Sets, Clip, Master };  // Sets = Chord Match presets on the pads
  Mode mode() const;
  Page page() const;
  Arp& arp() { return fArp; }
  std::array<std::string, 64> padTexts() const;  // chord, note and preset names on the pads (the Push window)
  int octave() const { return fOct; }
  int shownOct() const { return noteOctave(12 * (fOct + 1)); }  // what the C at the bottom of the pads is called
  int firstTrack() const { return fTrackBank; }  // Session mode: what the top left pad stands for
  int firstScene() const { return fScene; }
  std::set<int> heldNotes() const;               // the notes the held pads play
  int padPitch(int x, int y) const;  // the note a pad plays in Note mode (-1 none)
  static constexpr int kChordTypes = 10, kAutoInv = 4;
  static const char* chordTypeName(int type);
  static const char* inversionName(int inv);
  // the pads as a second screen, over what they play (push1_second.cpp)
  enum class View : uint8_t { None, Pages, Song, Loop, Notes, Delete, History, Copies, Click, Help };
  View view() const { return fView; }
  void showView(View v);             // it stays until another page or the same again
  void goPage(pic::Id p);            // one of the sixteen pages of the map
  pic::Id pageNow() const;
  bool deviceDials() const { return page() == Page::Device && fView == View::None && !fHub.maps().learnOn() && mode() != Mode::Session; }  // the pads play, the dials turn the device           // where the Push is, as one of them
  std::string pageName() const;      // "Notes", "Mixer", ...
  std::vector<std::string> switchedOn() const;  // "Repeat", "Accent", ...
  int lastControl() const { return fLastCc; }   // the button pressed last, -1 none
  double lastControlAt() const { return fLastCcT; }
  bool shiftHeld() const { return fShift; }
  // the light check (push_light.h): two pads, press the brighter one
  void startLightCheck();
  void stopLightCheck();
  const LightCheck& lightCheck() const { return fCheck; }
  const LightEye& eye() const { return fEye; }
  // the tutorial (push_learn.h) lets one button or pad blink, and hears of what is done
  void setHint(const std::vector<int>& buttons, uint64_t pads, uint32_t rgb = 0xffffff);
  std::function<void(int cc, bool down)> onButton;
  std::function<void(int knob)> onTurn;
  std::function<void(int pad, bool down)> onPad;
  std::function<void()> onStrip;
  void teach(const std::string& line);          // what to do next, on the display's last line; "" = nothing
  void cheer() { picture(pic::Tick); fHub.rewake(); }
  std::string buttonText(int cc) const;         // what a button of the two rows or the right column does now, "" = its own label says it
  std::vector<int> padChord(int pitch, int type, int inv) const;  // the notes of a pad's chord, the pad's own first
  bool scalesOn() const { return fScalesOn; }
  void showSets(bool on);            // Chord Match's presets on the pads without holding Note
  bool setsOpen() const;
  void setChordMatch(bool on);       // Chord Match on the pads (also Shift + Note on the Push)
  int drumSelected() const { return fDrumSel; }
  static constexpr int kSteps = 32;  // drum mode: the top 4 rows are 32 steps of 1/16 of the selected pad
  int stepPage() const { return fStepPage; }  // which 32 of the clip (Octave Up / Down in drum mode)
  // the app's Push window: a click on a pad / button goes through the same path as the hardware
  void mirrorPad(int i, bool down, int vel = 100);
  void mirrorButton(int cc, bool down);
  void mirrorTouch(int knob, bool on);    // knob 0..8, the ones over the display
  void mirrorTurn(int knob, int clicks);
  void mirrorDial(int cc, int clicks);    // any of the eleven, also the two at the left
  void mirrorStrip(float v, bool on);     // -1 .. 1
  // the Push window's tabs: each shows its page on the Push, and has a switch
  enum class Tab : uint8_t { Arp, Scales, Chords, Match };
  int tab() const;          // the one on the display, -1 none
  void showTab(Tab t);      // the one that shows already: back to the page before
  bool tabOn(Tab t) const;  // Arp: it runs. Scales: the pads keep to the key. Chords: a pad plays one. Match: Chord Match is on the pads
  void switchTab(Tab t);

  // settings (Prefs ids midi.push.*): layout in key / chromatic, rows, velocity curve, pressure, strip, brightness
  struct Opts {
    bool inKey = true;
    int rows = 0;      // 0 fourths, 1 thirds, 2 in a row
    int vel = 0;       // 0 linear, 1 soft, 2 hard, 3 fixed
    int pressure = 1;  // 0 off, 1 per pad, 2 whole grid
    int strip = 0;     // 0 pitch bend, 1 modulation
    int bright = 2;    // pads brightness: 0 low, 1 medium, 2 high
    int holdMs = 180;  // tap vs hold of Repeat / Scales / Quantize
    int chord = 0;     // Scales: the chord a pad plays (chordTypeName; 0 = the note alone)
    int inversion = 0; // 0 root, 1 .. 3, kAutoInv = the one closest to the chord before
  };
  const Opts& opts() const { return fO; }
  void setOpts(const Opts& o);
  void reloadOpts() { loadOpts(); paint(); }  // Settings changed (brightness, hold time)

 private:
  struct Want {
    std::array<std::string, 4> line;
    bool wide = false;
    std::array<uint8_t, 64> pad{};
    std::array<bool, 64> padRaw{};
    std::array<PadLight, 64> px{};       // the exact light where one is said, else pad[] decides
    std::array<int32_t, 64> drive;       // the light check: the values themselves, -1 = none
    std::array<uint8_t, 24> strip{};
    std::array<uint8_t, 128> btn{};
    std::array<bool, 128> own{};         // this light is a meter or a beat: sent as it is
    std::map<int, PushGlow> glow;        // lights that move by themselves
    std::array<uint8_t, 64> padAnim{};   // 0 steady, 1 pulse, 2 blink
  };
  void paint();
  double period() const;
  void want(Want& w);
  void wantPads(Want& w);
  void wantButtons(Want& w);
  void wantScreen(Want& w);
  void send(std::initializer_list<uint8_t> b);
  void sendLine(int i, const std::string& s);
  void hello();
  void loadOpts();
  void saveOpts();

  void padMsg(int note, int vel, bool on);
  void encoder(int cc, int raw);
  void touch(int note, bool on);
  void button(int cc, bool down);     // what the Push editor says the button does
  void press(int cc, bool down);      // what a button does built in
  void act(const PushControl& c, const std::string& action, bool down);
  bool actionOn(const PushControl& c, const std::string& action, const Want& w) const;
  std::vector<std::string> layers() const;
  void wantLights(Want& w);
  void stepGlows(double now);
  void releaseHold(int cc);
  void openBrowser(int kind);
  void closeBrowser();
  void browserSet(int level, int at);
  void browserPad(int x, int row);
  void wantListPads(Want& w);
  void browserTurn(int knob, int dir);
  void browserSelect();
  void flash();
  void wantChordPads(Want& w);
  // the presets page (push1_sets.cpp)
  struct SetCell { enum Kind { None, Group, Set, Try } kind = None; int i = 0; };
  SetCell setsCell(int j) const;
  bool setsGrid() const;
  int setsRows() const;
  void setsBegin();
  void setsEnd();
  void setsLoad(int set);
  void setsScroll(int d);
  void setsPad(int i, bool on, int vel);
  void setsKnob(int k, int dir);
  void wantSetPads(Want& w);
  void wantSetScreen(Want& w) const;
  double holdSec() const;  // how long the pressed hold button must be down
  // ---- push1_cues.cpp: what moves over the pads: the picture of a function that goes on or off, numbers, the page's door
  struct Motion {
    enum Kind : uint8_t { None, Picture, Door, Text, Roll, Keys, Sign } kind = None;
    pic::Id what = pic::None;
    bool on = true;
    int cc = -1;                 // the button it comes from
    double t = -1, len = 0;      // t -1 = starts with the next frame
    std::string text, was;
    int dir = 0, step = 0;       // Roll: up or down, the step of the ladder it stands at now
    uint64_t mask = 0, root = 0;
  } fMotion;
  double fMotionAt = 0;                // its next step
  void startMotion(Motion m);
  void picture(pic::Id p, bool on = true);
  void door(pic::Id p);
  void flashText(const std::string& s);
  void flashKeys(uint64_t mask, uint64_t root);
  void rollNumber(int from, int to, int step, int dir);
  void endMotion();
  void wantMotion(Want& w) const;
  // the state before a button and after it: what changed gets its picture
  struct Now {
    Mode md; Page pg; View view;
    bool repeat, accent, scales, metro, muteRow, soloRow, fixed, automation, loop, learn, countIn, track;
    uint64_t mute, solo, arm;
  };
  Now now() const;
  void showChange(const Now& was);
  std::string fTeach;
  bool fPictured = false;              // this press has its picture already
  int fCc = -1;                        // the button pressed now, where the picture starts from
  Now fHoldNow{};                      // before a button that waits whether it is a tap
  static pic::Id picOf(Mode m, Page p, bool pageFirst);
  // the lights: exact steps
  static void lit(Want& w, int i, uint32_t rgb, int step, bool raw = true);
  PadLight lightOf(const Want& w, int i) const;
  void dim(Want& w, float k) const;
  LightEye fEye;
  PadLevels fLv;
  // the ripple around a pressed button, and the sweep over the usable ones when the page changes
  struct { int cc = -1; double t = -1; } fRipple;
  double fSweep = -1;
  void wantButtonMotion(Want& w) const;
  bool buttonsMove() const;
  // ---- push1_second.cpp: the second screen, quick access, the left dial, the strip
  View fView = View::None;
  bool fViewStay = false;
  double fViewT = 0;
  std::set<int> fViewPads;             // pads pressed in a view: their release plays nothing
  struct { int cc = -1; std::string action; double t = 0; bool used = false; } fWait;  // a button that acts when it is let go
  static View viewOf(const std::string& action);
  void openView(View v, bool stay);
  void closeView();
  void viewPad(int i, bool on, int vel);
  void wantViewPads(Want& w);
  void wantViewScreen(Want& w) const;
  void leftDial(int dl);
  double fDialT = -1;                  // the left dial moved the song position: the song shows for a moment
  int fCopies = 1;
  int fUndone = 0;                     // steps the dial has gone back so far
  int fLoopTop = 0, fLoopFrom = -1;    // the loop page: its first bar, the bar held
  std::string fHelpId;                 // the control explained last
  void explain(const std::string& id);
  void wantSong(Want& w, bool whole) const;
  // hold a page's button: let go and you are back
  struct Peek { int cc = -1; double t = 0; Mode md; Page pg; bool scales, repeat, track, mixer; int device; } fPeek;
  void startPeek(int cc);
  bool endPeek(int cc);
  // a knob draws what it does
  struct { std::string id; int k = -1; double t = -1; } fTurned;
  void wantTurned(Want& w);
  // recorded sound runs past
  std::array<float, 8> fRun{};
  double fRunAt = -1;
  bool soundRuns() const;
  // drums: sixteen strengths, the shape of a held step
  int fStrength = -1;                  // the pad of the sixteen pressed last
  struct { int pad = -1, step = -1; bool was = false, shaped = false; } fStep;
  void drumExtra(int x, int y, bool on);
  void wantDrumExtra(Want& w);
  // the Mixer: a level glides to where a pad was pressed
  struct Glide { std::string id; double from, to, t; };
  std::vector<Glide> fGlide;
  void stepGlides(double now);
  std::array<double, 64> fHitT{};      // when a pad was pressed: it flashes for a tenth of a second
  double fHitEnd = -1;                 // the last flash of a hit pad ends
  void stripMsg(float v);              // the finger is at v, -1 .. 1
  void stripLeft();
  double fSelectT = -1;                // Select went down
  double barStart(int bar) const;
  float fStripV = 0;
  bool fStripDown = false;
  int fStripAt = -1;                   // the strum's last string
  // Chord Match in three zones: its four dials, the new chord's colour that runs down, the chords that play by themselves
  bool zoneDials() const;
  bool zoneTurn(int knob, int step);
  void stepChords(double now);
  int fPourCur = -1;
  double fPourT = -1, fToolT = -1, fProgT0 = 0;
  void wantStrip(Want& w) const;
  LightCheck fCheck;
  std::vector<int> fHint;
  uint64_t fHintPads = 0;
  uint32_t fHintRgb = 0xffffff;
  double fSignAt = -100;
  int fLastCc = -1;
  double fLastCcT = -100;
  std::string header(const std::string& page, const std::string& mid) const;
  std::array<int, 11> flashState() const;
  void flashChange(const std::array<int, 11>& was);  // a setting changed: its new value flashes
  int nearestPad(int pitch, const std::vector<int>& around) const;
  void lightHeld(Want& w) const;
  void flashNotes(std::vector<int> notes, double sec);
  void listWave(int level, int dir, int endRow);
  int listWaveAt(int level, int row) const;
  bool listWaveOver() const;
  // ---- push1_chords.cpp: the notes the pads hold
  struct Held { std::vector<int> tracks, notes; std::vector<bool> on; bool arp = false; };  // on = which of them sound already (strum)
  struct Lamp { int pad; std::vector<int> notes; bool down; };
  struct StrumNote { double at; int pad, i; float v; };
  std::vector<int> nextChord(int pitch, int type);
  void noteOn(int track, int pitch, float v);
  void noteOff(int track, int pitch);
  void pressPad(int note, int pitch, float v, const std::vector<int>& tracks, bool chords);
  void releasePad(int note);
  void releasePads();
  void stepStrum(double now);

  void setPage(Page p);          // leaves the clip and Master pages tidily
  int stepPages();               // how many pages of 32 steps the clip has
  void turnPage(int d);
  void sayLine(const std::string& t);  // the last line of the screen for a moment
  void playPress();
  void nudge(const std::string& id, double dn);
  std::vector<int> playTracks() const;  // armed instrument tracks, else the selected one
  std::vector<int> bankTracks() const;
  std::vector<std::string> knobParams(std::vector<std::string>* names = nullptr);
  std::string knobParam(int i);
  void setFocus();
  int drumIndex(int padNote) const;
  bool drumTrack() const;

  Hub& fHub;
  Model& fM;
  Send fSend;
  Opts fO;
  Arp fArp;

  // shown on the hardware
  std::array<std::string, 4> fSentLine;
  std::array<uint8_t, 64> fSentPad{};
  std::array<PadLight, 64> fShown{};
  std::array<int32_t, 64> fSentDrive{};
  std::array<uint8_t, 24> fSentStrip{};
  std::array<uint8_t, 128> fSentBtn{};
  bool fWide = false;                   // the lines shown have four boxes, not eight cells
  bool fAttached = false, fFirst = true;

  // state
  Mode fMode = Mode::Note;  // Note also covers drum kits (Drum is derived)
  Page fPage = Page::Device;
  bool fScales = false;     // Scales page shown
  bool fRepeatPage = false; // arp settings shown
  bool fShift = false, fSelectHeld = false, fAccent = false;
  int fOct = 2;
  int fRow = 0;             // upper row: 0 arm, 1 mute, 2 solo
  std::string fRet;         // Pan & Send in the Mixer: the return on the knobs ("" = pans)
  std::string fHeldMod;     // Select or Delete held: a layer of the Push editor
  std::map<int, std::string> fPressed;  // remapped buttons held: what they started
  std::map<int, PushGlow> fGlow;
  double fGlowAt = -1;
  int fTrackBank = 0;       // first of the 8 tracks the knobs / upper row / Mixer pads show
  int fScene = 0;           // first scene row in Session mode
  // Live on the pads (push1_live.cpp): Session mode, where the app has Live. A row = a track, a column = a part of the song
  CLive fLive;              // as of the last paint
  int fPartBank = 0;        // the part of the first column
  bool liveShown() const { return fLive.can && fMode == Mode::Session; }
  bool partButtons() const { return liveShown() && fRow == 0; }  // the upper row picks parts; Mute or Solo takes it back
  void livePress();         // the Session button
  void livePad(int x, int row);
  void livePart(int column);
  void liveShowPart(int part);  // moves the columns until it is in sight
  void wantLivePads(Want& w);
  void wantLiveButtons(Want& w) const;
  void wantLiveScreen(Want& w) const;
  int fDevice = -1;         // device index on the selected track (-1 = first that is not the track's own)
  std::map<std::string, int> fBank;   // track id + device -> bank of 8 params
  std::map<int, std::string> fTouchId;  // knob touched -> the parameter it had then
  int fTouched = -1;        // knob touched (0..7, 8 master, 9 swing, 10 tempo)
  std::map<std::string, double> fAcc;  // smooth value per param during a turn
  std::map<int, int> fEncAcc;          // encoder clicks that did not make a step yet (menus)
  std::set<int> fHeld;                 // pad notes held (raw pad note 36..99)
  std::map<int, Held> fPlayed;         // pad note -> what it plays
  std::map<std::pair<int, int>, int> fSounding;  // (track, pitch) -> how many pads hold it
  std::vector<Lamp> fLamps;            // Note mode: the hand on the pads, also what the arpeggiator's Hold keeps
  std::vector<StrumNote> fStrum;       // a strum's notes still to come
  std::vector<int> fLastChord;         // voice leading starts from here
  unsigned fArpCount = 0;
  std::vector<int> fNoteFlash;
  double fNoteFlashEnd = -1;
  struct { int level = -1, dir = 0, end = -1; double t0 = 0; } fWave;
  bool fScalesOn = false;              // Scales stays on when another page takes the display; only its own button turns it off
  bool fChordTab = false;               // the Scales page was opened by the Push window's Chords tab
  int fLastType = 1;                    // the chord the Chords switch brings back
  bool fTrackKnobs = false;             // Track: the knobs stay on the track's own controls from track to track
  bool fSnapFixed = false;              // Fixed Length before the press
  int fMasterBank = 0;
  bool fClipTurned = false;             // a knob of the clip page moved it: one undo step
  int fStepPage = 0, fStepTrack = -1;
  std::string fSay;
  double fSayT = -1;
  int fDrumSel = 0;
  struct CmSink;
  std::unique_ptr<CmSink> fCmSink;  // Chord Match's window changes repaint the Push through this
  std::vector<float> fMeter = std::vector<float>(8, -120.f);  // Mixer mode pad meters, falling
  float fMasterMeter = -120;
  double fMasterClip = -1;
  // hold menus: the button, when it went down, whether it turned into a hold
  int fHoldBtn = -1;
  double fHoldT = 0;
  bool fHoldOpen = false;
  bool fSnapScales = false, fSnapScalesOn = false, fSnapRepeat = false, fSnapArp = false;  // state before the press (a hold restores it)
  Mode fSnapMode = Mode::Note;
  bool fSetsStay = false;               // the presets page stays without holding Note
  int fSetGroup = 0, fSetOff = 0, fSetTry = -1;
  std::map<int, int> fSetLast;          // group -> the preset used there last
  int fQuantGrid = 4, fQuantAmt = 100;  // Quantize hold page (1/16, 100 %)
  // browser
  int fBrKind = -1;                    // -1 closed; 0 instruments, 1 effects, 2 presets, 3 new track
  std::array<int, 3> fBrSel{};         // cursor per level
  std::array<int, 3> fBrTop{};         // the first row of each list the pads show
  std::array<int, 5> fBrTold{-1};      // what onPushList was told last
  int fBrLevel = 1;                    // list the arrows move
  double fFlashT = -1;                 // all-pad confirm flash start
  double fPeriodAt = -1;               // next stepped light update
  // Play: double press = back to where it started, triple = song start
  int fPlayN = 0;
  double fPlayT = 0, fPlayFrom = 0;
  std::vector<double> fTaps;
};

}  // namespace fn::ctl
