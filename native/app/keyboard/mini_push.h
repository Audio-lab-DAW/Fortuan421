// Fortuan Native: the small Push in the keyboard piano window (Ilja, 10 Dec 2026). While a Push, a Launchpad or an APC is
// on, it shows what lies under the hand: the pads as they are lit and the notes played, and in Session mode the clips of
// the launcher by name. A click does what the pad does; a clip can be dragged from here into the song.
// It has no loop of its own: the hub says when a light or the song changed, and only the pads that differ are painted.
#pragma once
#include <array>
#include <functional>
#include <string>

#include "core/ui/widgets.h"
#include "ctl/hub.h"

namespace fn::ui {
class ArrangeScreen;

class MiniPush : public View {
 public:
  MiniPush(ArrangeScreen* a, ctl::Hub& hub);
  ~MiniPush() override;
  static std::string shortName(ctl::Hub& hub);  // "Push", "Launchpad", "APC", "" = none is on
  void setLook(bool bare);                      // bare: no line under the pads
  void setOut(float buttons, float alpha);      // while the pointer is away its buttons are gone and the pads a little see-through
  bool session() const { return fSession; }
  const std::string& line() const { return fLine; }  // the text under the pads
  std::function<void()> onPanel;                // opens the Push window
  void sync();                                  // reads the controller again, repaints what differs
  // geometry (tests drive the real pointer through these); r 0 = the top row, x 8 = the buttons beside the pads
  SkRect cell(int x, int r) const;
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  std::string describe() const override { return "small Push"; }

 private:
  struct Cell { int x = -1, r = -1; };
  struct Look { uint32_t rgb = 0; std::string text; bool operator==(const Look& o) const { return rgb == o.rgb && text == o.text; } };
  Cell cellAt(SkPoint p) const;
  SkRect area() const;                          // the dark plate
  int track(int x) const { return fT0 + x < fTracks ? fT0 + x : -1; }
  int scene(int r) const { return r < fRows && fS0 + r < fScenes ? fS0 + r : -1; }
  std::string sceneId(int scene) const;
  void press(Cell c, bool down);
  void paintPads(SkCanvas* c, const Ctx& x);
  void paintSession(SkCanvas* c, const Ctx& x);
  ArrangeScreen* fA;
  ctl::Hub& fHub;
  Button *fPanel, *fStop, *fBack;
  bool fSession = false, fBare = false;
  float fOut = 1, fSee = 1;
  int fT0 = 0, fS0 = 0, fTracks = 0, fScenes = 0, fRows = 8;
  std::array<std::array<Look, 9>, 8> fLook;     // [row][x]
  std::string fClips, fLine;                    // everything the session view shows, as text; the line under the pads
  Cell fDown;
  SkPoint fAt{0, 0};
  bool fDrag = false;
};

}  // namespace fn::ui
