// Fortuan Native: Novation Launchpad (Mini MK3, X, Pro MK3) and Akai APC (APC40 MK2, APC mini, APC mini mk2), as in the old app: the grid
// shows 8 tracks across and the clip launcher's scenes down, the buttons on its right launch a scene, the arrows move it. Launchpads
// also play notes in key (Keys) and a 4x4 drum kit (Drums). APCs: faders on the 8 levels (Shift + track buttons: pan, the selected
// device), track buttons; the APC40 also has arm / solo / mute, knobs with rings, transport and tempo. Event driven.
#pragma once
#include <algorithm>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "ctl/hub.h"

namespace fn::ctl {

struct GridModel;

class Grid : public Surface {
 public:
  using Send = std::function<void(const uint8_t*, size_t)>;
  Grid(Hub& hub, const std::string& kind, Send send);
  const char* profile() const override { return "grid"; }
  void attach() override;
  void detach() override;
  bool message(const uint8_t* b, size_t n) override;
  void tick(double now) override;
  double nextDue() const override { return fPaintAt; }
  void refresh() override { soon(); }
  enum class Mode : uint8_t { Session, Keys, Drums };
  Mode mode() const { return fMode; }

  // what it shows now, for the app's picture of it (keyboard/mini_push.h); x 8 = the scene buttons, r 0 = the top row
  bool launchpad() const;
  const char* name() const;
  int rows() const;
  int firstTrack() const { return std::max(0, track(0)); }
  int firstScene() const { return fScene; }
  uint8_t lightAt(int x, int r) const;
  std::set<int> heldNotes() const;
  void click(int x, int r, bool down);  // the same path as the hardware

  static std::string byName(const std::string& device);  // the kind of a device name, "" = no grid
  static std::vector<std::pair<std::string, std::string>> kinds();  // id, shown name

 private:
  void soon();
  void paint();
  void paintSession();
  void paintNotes();
  void paintSide();
  void pad(int n, int colour, bool pulse, bool cc = false);
  void button(int n, int v, int ch = 0);
  void light(int key, std::vector<uint8_t> b);
  int noteOf(int x, int r) const;
  bool cellOf(int n, int* x, int* r) const;
  void launchPad(int x, int r);
  void move(int dx, int dy, bool big);  // big = by a whole page
  void setMode(Mode m);
  void play(int x, int r, int vel);
  int pitch(int x, int y) const;
  void fader(int slot, const std::string& id, double v);
  std::string faderId(int i);
  void trackButton(char what, int i);
  void releaseAll();
  int track(int x) const;

  Hub& fHub;
  Model& fM;
  Send fSend;
  const GridModel* fG;
  Mode fMode = Mode::Session;
  bool fShift = false, fOn = false;
  int fScene = 0;
  char fFaders = 'v';  // v volume, p pan, d the selected device
  std::map<int, std::vector<uint8_t>> fOut;
  std::map<int, std::pair<int, int>> fHeld;  // pad note -> (track, pitch)
  std::map<int, std::pair<std::string, Caught>> fCaught;
  double fPaintAt = -1, fPainted = -1;
  bool fChanged = false;  // a light changed since the last paint()
};

}  // namespace fn::ctl
