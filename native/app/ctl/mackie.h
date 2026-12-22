// Fortuan Native: Mackie Control and HUI mixing surfaces (Behringer X-Touch, Icon, Mackie and others in those modes), as in the old
// app: 8 motor faders on the levels of 8 tracks, a master fader, knobs on pan or (Plug-in) the selected device, Rec / Solo /
// Mute / Select per track, banks, transport, jog wheel, undo, save, arrows, and the displays. An extender ("Ext", "XT" in its
// name) shows the next 8 tracks. Only what changed is sent; while the song plays it looks 15 times a second.
#pragma once
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "ctl/hub.h"

namespace fn::ctl {

class Mackie : public Surface {
 public:
  using Send = std::function<void(const uint8_t*, size_t)>;
  Mackie(Hub& hub, const std::string& name, bool hui, Send send);
  const char* profile() const override { return fHui ? "hui" : "mcu"; }
  void attach() override;
  void detach() override;
  bool message(const uint8_t* b, size_t n) override;
  void tick(double now) override;
  double nextDue() const override;
  void refresh() override { soon(); }
  std::string line(int i) const { return fLcd[i]; }  // Mackie: what its display shows (tests)

 private:
  struct Shown {
    double fader[9], knob[8];  // knob < 0 = none
    std::string name[8], value[8];
    bool sel[8], mute[8], solo[8], rec[8];
    bool plug = false;
  };
  Shown shown();
  void soon();  // paint on the next wake, at most 30 times a second
  void paint();
  void paintMackie(const Shown& s);
  void paintHui(const Shown& s);
  void out(const std::vector<uint8_t>& b) { fSend(b.data(), b.size()); }
  void light(const std::string& key, int v, const std::vector<uint8_t>& b);  // only when v changed
  void led(int note, bool on);
  void zone(int z, int port, bool on);
  void text(const std::string& key, const std::string& s, std::vector<uint8_t> head);
  int track(int strip);                 // index into tracks(), -1 none
  std::string knobId(int strip);
  void fader(int i, double v);
  void nudge(const std::string& id, double d);
  void button(const std::string& name, bool on, int i);
  void moveBank(int by);
  void seek(double beat);
  void jog(int steps);
  std::string clock();                  // bar 3, beat 2, sixteenth 2, tick 3 digits

  Hub& fHub;
  Model& fM;
  Send fSend;
  bool fHui, fExt, fShift = false, fOn = false;
  std::set<int> fTouch;
  std::map<std::string, int> fOut;
  std::map<std::string, std::string> fText;
  std::string fLcd[2];
  int fFader[9];                        // the place each motor was sent to
  int fHigh[8] = {};                    // HUI: the first half of a fader move
  int fZone = 0;
  std::map<std::string, double> fAcc;   // smooth value of a knob under its steps
  double fPaintAt = -1, fPainted = -1, fPingAt = -1, fSeekAt = -1, fSeekTo = 0;
};

// what a device is by its name: "mcu", "hui" or "" (neither)
std::string mackieByName(const std::string& device);

}  // namespace fn::ctl
