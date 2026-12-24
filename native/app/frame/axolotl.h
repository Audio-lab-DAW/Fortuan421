// Fortuan Native (Ilja, 23 Dec 2026): the wireframe axolotl, a 3D model drawn live and turning.
// - drawAxolotl(): one picture of it at a turning angle. The model (res/axolotl.mesh, about 8,000 squares, packed by
//   tools/native-app/axolotl/pack_axolotl.py) is turned and projected here, a small depth picture hides the lines on its
//   far side, and the lines go to Skia in a handful of calls (drawPoints per brightness), so one picture costs well under
//   a millisecond of work and next to nothing on the graphics card.
// - AxolotlCard: the Fortuan card in Settings: the axolotl turning, "Fortuan" and the version under it. It follows the
//   rule for slow ambient motion (arrange/settings_mark.h, docs/perf/cpu-rules.md): the axolotl is an overlay
//   (View::paintOverlay), so nothing under it is painted again, and it gets 20 pictures a second from Host::callLater
//   (AppCore::timeUp -> axolotlTimeUp()), never from the frame clock. It stands still when it is hidden, with Fewer
//   animations, the lightest look or the computer's Reduce motion, and while another app is in front.
// Until 1.845 the splash drew the same axolotl in white and gold (now frame/wall.h); the assistant (ai/screens.cpp, AxoBehind) has it
// turning behind its chat.
#pragma once
#include <functional>
#include <string>

#include "core/ui/view.h"

class SkCanvas;

namespace fn::frame {

struct AxoLook {
  SkColor line = 0xffffe391;   // the squares' lines and the outline
  SkColor gold = 0xffffffff;   // gills and eyes
  SkColor fill = 0xff090b26;   // the body: hides the far side; the colour it stands on, or a little lighter
  float fade = 0.55f;          // lines at the back are this much fainter
  float inner = 0.75f;         // the lines inside the outline, against the outline
  float lw = 1, gw = 1.4f, sil = 1.8f;  // line widths in points: squares, gills, outline
  float fine = 7;              // squares smaller than this many line widths draw fainter
};
AxoLook axoGold();        // gold lines, white gills and eyes (the Settings card)
AxoLook axoWhiteGold();   // white lines, gold gills and eyes (the Settings card)

// Draws the axolotl around `centre`; `unit` = half of its length in points when it is seen from the side. turn in degrees
// (0 = the still pictures' angle 0), seen from `elev` degrees above. False when the model is missing (nothing is drawn).
bool drawAxolotl(SkCanvas* c, SkPoint centre, float unit, float turn, const AxoLook& look, float elev = 10, float dist = 4);

// what the app tells the turning cards (set once by AppCore)
struct AxoHost {
  std::function<void(double)> later;   // Host::callLater
  std::function<bool()> front;         // the app is in front and nobody has left it alone for long
  std::function<double()> clock;       // seconds that always run on (empty = the steady clock; tests set their own)
};
AxoHost& axolotlHost();
void axolotlTimeUp();   // AppCore::timeUp: the next picture of every card that turns
void axolotlTurn();     // something that decides whether they may move changed

// the room it needs over a whole turn at elev 10, dist 8, gills and fins included, in units from its centre
// (measured by tests/ease_test.cpp)
inline constexpr float kAxoSide = 1.30f, kAxoUp = 0.78f, kAxoDown = 1.32f;

class AxolotlCard : public ui::View {
 public:
  AxolotlCard();
  ~AxolotlCard() override;
  std::function<void()> onClick;   // the Settings card opens the About page
  bool moves() const;              // it may turn now
  float turn() const { return fTurn; }   // degrees
  bool waiting() const { return fArmed; }  // a picture is asked for

  void paint(SkCanvas* c, const ui::Ctx& x) override;
  void paintOverlay(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool key(const KeyEvent& e) override;
  bool canFocus() const override { return !!onClick; }
  void stilled() override { fArmed = false; }
  std::string describe() const override;

  static constexpr double kRound = 6;    // seconds for one turn
  static constexpr double kStep = 0.05;  // 20 pictures a second
  static constexpr float kStart = -38;   // the angle it stands at

 protected:
  void arm();                      // from paint(): asks for the next picture while it may turn
  double fRound = kRound;          // seconds for one turn of this one

 private:
  friend void axolotlTimeUp();
  friend void axolotlTurn();
  void step();
  float fTurn = kStart;
  double fLast = -1;   // the clock at the last picture, -1 = it stood still
  bool fArmed = false;
};

}  // namespace fn::frame
