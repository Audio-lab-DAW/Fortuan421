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
#include "ctl/push_map.h"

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
  // ---- push1_cues.cpp: waves and flashes over the pads
  enum class Cue : uint8_t { None, OctUp, OctDn, AccentOn, AccentOff, RepeatOn, RepeatOff, ScalesOn, ScalesOff, Ripple, MixerOn, MixerOff };
  static double cueSec(Cue k);
  static float cueAt(Cue k, int x, int y, float t);
  static uint8_t oppositeColor(uint32_t rgb, int turn);
  void cue(Cue k);
  void flashText(const std::string& s, Cue wave = Cue::None);
  void flashKeys(uint64_t mask, uint64_t root, Cue wave = Cue::None);
  void endCue();
  void wantCue(Want& w) const;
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
  Cue fCue = Cue::None;
  double fCueT = -1, fCueLen = 0;      // len 0 = nothing runs; T -1 = starts with the next frame
  double fCueAt = 0;                   // the next step of a cue or a list wave
  uint64_t fCueMask = 0, fCueRoot = 0;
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
