// Fortuan Native: the Mixer's Focus view (docs/native-ui/mixer.md, "The Focus view"). Every channel is one row
// (mixer/row.cpp), and this panel under them shows the one that is selected (Ilja's picks, 25 Dec 2026): its name, where it
// goes and its note, a picture with one button to choose it, its effects, the dials of the effect that was clicked, its
// stereo picture with pan and width, and its sends as bars.
//
// The panel paints itself; its dials are the app's own (ui::Dial), turned through ArrangeScreen::turnKnob, so a lane, a
// modulator or a recording has its say as everywhere. The picture and the live effect signs move with the Mixer's levels
// (ui::MixerRate); nothing here owns a timer, and while the song stands nothing is drawn but dials that a
// modulator moves (docs/perf/cpu-rules.md).
#pragma once
#include <string>
#include <vector>

#include "arrange/split_pan.h"
#include "core/ui/materials.h"
#include "core/ui/widgets.h"
#include "devices/catalog.h"
#include "include/core/SkPicture.h"
#include "mixer/pic_view.h"
#include "song/engine.h"
#include "song/knobs.h"

namespace fn::ui {
class MixerPanel;

// a split pan where the pan dial stands (arrange/split_pan.h)
class SplitPanBox : public View {
 public:
  SplitPanBox(MixerPanel* p, int track) : fP(p), fTrack(track) {}
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  Cursor cursorAt(SkPoint, uint32_t) const override { return Cursor::SizeH; }
  std::string describe() const override { return "split pan"; }
  void follow();  // a lane moved it: painted when its places changed
  bool held() const { return fHand.held(); }
  SkRect box() const;

 private:
  SplitPan::Sides sides() const;
  MixerPanel* fP;
  int fTrack;
  SplitPan fHand;
  SplitPan::Sides fSeen;
};

// a send in the panel: a bar that fills sideways, with everything else a dial does (lanes, modulators, recording)
class SendBar : public Dial {
 public:
  explicit SendBar(std::string name);
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  SkRect numberRect() const override { return SkRect::MakeEmpty(); }  // (Cmd-click types it)

 private:
  std::string fLabel;
};

class FocusPane : public View {
 public:
  static constexpr float kLeast = 900;  // its width while the window has room for it
  explicit FocusPane(MixerPanel* p);
  std::string describe() const override { return "Focus"; }
  void place(float w, float h);         // its size; then sync()
  void sync();                          // the channel, its parts and the values as they are now
  void meter(int track, const song::Meter& m);  // a channel's meter line (only the shown one's is used); -1 = the Master
  void signsIn();                       // the live effect signs take the screen's new values
  void stopped();                       // the song stands: the dials show the lanes where it stopped
  int track() const { return fTrack; }  // -1 = the Master, -2 = nothing to show
  int picture() const;                  // MixerOpts::Pic
  void pick(int pic);
  void step(int by);                    // the next or the last of the nine pictures
  void openFx(int i);                   // this effect shows its dials
  int openedFx() const;                 // which one does, -1 = none
  void setRival(const PicView::Rival& r, int fights);  // Clash: who sits in the same place, and the channel that fights this one (-1)
  int rival() const { return fRival; }

  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOver(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void hoverChanged() override;
  void wake(double now) override;
  bool tick(double now) override;       // modulated dials while the song stands
  Cursor cursorAt(SkPoint p, uint32_t) const override;
  std::string hintAt(SkPoint p) const override;
  std::string helpAt(SkPoint p, SkRect* area) const override;
  void knobSpots(std::vector<KnobSpot>& out) const override;
  void themeChanged() override { fEqPic = nullptr; }

  // tests (local rectangles, empty = not shown)
  SkRect picRect() const { return fPic; }
  SkRect stereoRect() const { return fPlace; }
  SkRect pickRect(int i) const {  // the picture's button: back, its name, on
    return i >= 0 && i < (int)fPick.size() ? fPick[(size_t)i] : SkRect::MakeEmpty(); }
  SkRect headRect(int fx) const { return fx >= 0 && fx < (int)fFx.size() ? fFx[(size_t)fx].head : SkRect::MakeEmpty(); }
  SkRect outRect() const { return fOutR; }
  SkRect noteRect() const { return fNote; }
  SkRect addRect() const { return fAdd; }
  int effects() const { return (int)fFx.size(); }
  SplitPanBox* splitBox() const { return fSplit; }
  Dial* dial(const std::string& pid) const;  // a shown dial by its knob's id; "width" = the channel's width
  int dialsOf(int fx) const;                 // how many dials of that effect are shown
  MeterView* signView(int fx) const;
  PicView* picView() const { return fPicView; }
  HistoryView* historyView() const { return fHist; }
  int builds = 0, eqDrawn = 0;

 private:
  static constexpr int kMost = 6;  // dials an effect shows at most
  enum What { Nothing, Pic, Pick, Out, FxDot, FxHead, AddFx, Note, AddReturn, Place };
  struct Hit { What what = Nothing; int i = -1; bool operator==(const Hit& o) const { return what == o.what && i == o.i; } };
  struct Knob { Dial* d = nullptr; song::Knob k; float w = 48; };
  struct Fx {
    std::string id, type;
    SkRect head = SkRect::MakeEmpty();
    std::vector<Knob> knobs;
    MeterView* sign = nullptr;
    std::vector<dev::Band> bands;  // a Pro EQ: its bands, and how far the reacting ones moved when they were last drawn
    std::vector<float> moves;
  };
  int choose() const;               // the channel to show
  std::string plan() const;         // what the parts are made for: when this changes they are made again
  void build();
  void layout();
  void placePicture(bool fresh);
  void values();
  void looks(bool all);
  Dial* wire(const song::Knob& k, SkColor col, const std::string& name);
  void paintPlace(SkCanvas* c, const Ctx& x);
  class MixerStrip* strip() const;  // the shown channel's row
  bool held() const;
  Hit hit(SkPoint p) const;
  SkRect rectOf(const Hit& h) const;
  void hot(const Hit& h);
  int gapAt(float y) const;         // an effect in the hand: the place it lands
  void drawEq(SkCanvas* c, const Ctx& x);
  MixerPanel* fP;
  int fTrack = -2;
  std::string fId, fMade, fOpenFx;  // the channel, plan() of the parts as they stand, the effect clicked last (its dials come first)
  float fW = 0, fH = 0;
  // the parts
  SkRect fPic = SkRect::MakeEmpty(), fAdd = SkRect::MakeEmpty(), fNote = SkRect::MakeEmpty(), fAddRet = SkRect::MakeEmpty(), fOutR = SkRect::MakeEmpty();
  std::vector<SkRect> fPick;
  SkRect fPlace = SkRect::MakeEmpty();  // the stereo picture: drag it sideways for the pan, up and down for the width
  SkPoint fPlaceDown{0, 0};
  bool fPlacing = false;
  SkPoint fFxAt{0, 0}, fSendAt{0, 0}, fPlaceAt{0, 0}, fDialAt{0, 0};  // the headings; x 0 = that part is not shown
  float fFxW = 0, fSideW = 0;
  int fFxShown = 0, fSendShown = 0;
  std::vector<Fx> fFx;
  std::vector<Knob> fSends;
  Knob fPan;
  SplitPanBox* fSplit = nullptr;    // its pan is split: this stands in the dial's place
  Knob fWide;
  bool fSyncing = false, fLate = false;
  // the picture
  PicView* fPicView = nullptr;
  PicView* fScope = nullptr;        // the small stereo picture over Pan and Width
  HistoryView* fHist = nullptr;
  bool fEqOn = false;
  sk_sp<SkPicture> fEqPic;
  fm::Value fFxOf;                  // the effects the bands were read from
  int fRival = -1, fHitGap = 0;
  float fHitAvg = 0;
  double fLookT = -1;
  bool fMoving = false;             // a shown dial has a modulator whose place can be drawn
  bool fPlayed = false;             // the dials followed the song since the last stop
  Hit fHot;
  // an effect's name in the hand
  int fDragFx = -1, fGap = -1;
  bool fDragging = false;
  SkPoint fDown{0, 0};
};

}  // namespace fn::ui
