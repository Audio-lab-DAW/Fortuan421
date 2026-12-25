// Fortuan Native: what the rows of Settings > Audio do beside the listening stage: the lists of outputs and inputs, the pair
// of outputs, the read-outs under "Running now", the test tone, the measured recording delay, "Stop all sound" and
// "Restart the audio engine". It also follows the computer when its default output changes. No own timer: the read-outs
// are asked for while the page is open, everything else when a row changes or the engine says something.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/device_profiles.h"

namespace fn {
namespace ui { class ArrangeScreen; class Window; }
namespace frame { class AppFrame; struct Json; }

class SoundPage {
 public:
  SoundPage(ui::ArrangeScreen& a, frame::AppFrame& f, ui::Window& w, std::function<void(bool say)> openOutput);
  ~SoundPage();
  void changed(const std::string& id);  // a row has a new value
  void findDevices(bool say, std::function<void()> then = {});
  void panic();
  void restart();
  void toneOn(bool on);
  void measure();
  void opening();              // the output is about to open: a device the sound was not on before comes in softly
  void setup(const std::string& mode, bool byArming = false, bool say = true);  // "listen" or "rec": its output and input
  void normalLevel();
  void armed(bool any);        // a track that asks for the Recording setup is armed, or none is any more
  void testInput(bool on);
  std::function<bool()> inputInUse;  // a track plays or records the input: the test leaves it open
  // the volume a player's own knob would have: the device's, or Fortuan's own level before it for a device with a fixed level
  // and for a Bluetooth one (each volume command makes such a speaker lose about 50 ms of sound, so none is sent)
  struct Volume { std::string name; double v = 1; bool own = false, bluetooth = false; };
  Volume volume() const;
  void setVolume(double v);          // 0..1
  std::function<void()> onVolume;    // it changed, here or on the device, or the output did
  // The computer's volume keys, while Fortuan is in front and plays through a Bluetooth output: they move Fortuan's own level.
  bool keysWanted() const;           // the platform should hand them over now (Host::volumeKeys)
  bool volumeKey(int dir, bool fine = false);  // +1 or -1; false = not used, the computer should have the key
  std::function<void()> onKeys;      // keysWanted() may have changed
  std::function<bool()> keysAllowed; // the computer lets Fortuan take them
  std::function<void()> askKeys;     // its own question for that permission
  bool switching() const { return fBusy; }
  bool quietStart() const { return fLow; }
  bool tone() const { return fTone; }
  double wantedRate() const;   // to open the output with; 0 = the rate the sound card has
  bool measuring() const { return fMeasuring; }

 private:
  struct Now { bool known = false, open = false; std::string device, wire; double rate = 0, songRate = 0, latency = 0; bool low = false; int buffer = 0, outs = 2, first = 1; long long drops = 0, skips = 0; };
  struct Device { std::string uid, name, transport; int outs = 0, ins = 0; bool defOut = false, defIn = false, pretend = false; double rate = 0, delayMs = 0; int bufMin = 0, bufMax = 0;
                  std::vector<double> rates; bool rateSettable = false, volumeSettable = false; double volume = -1; int owner = -1; std::string wire; };
  struct Pair { std::string out, in; };             // of a setup: "" = the system default
  const Device* device(const std::string& uid, bool out) const;  // "" = the default one
  std::string nameOf(const std::string& uid, bool out) const;
  Pair recording() const;                           // what the Recording setup uses now, the parts nobody chose filled in
  Pair stored(const char* which) const;
  void store(const char* which, const Pair& p);
  void keepChoice();                                // the output and input chosen by hand belong to the setup in use
  std::string sameCard(const std::string& input) const;  // the output of the card an input belongs to
  void lost();
  std::string inputHint();     // of the input test; asks for the next level while it runs
  void cameBack();
  void checkOutput();
  static std::string trouble(const Device& d, bool brief);  // why an output is not ideal for listening, "" = it is fine
  // the group "Interface and DAC": about the output in use
  const DeviceProfile* known() const;               // its profile, or null for a model that is not in the list
  bool interfaceMode() const;
  std::string whatItIs() const, tipsText() const, modeText() const, recommendedText() const, rateText() const, volumeText() const, bufferText() const;
  std::string bitCheck(std::string* why) const;     // the verdict, and what it is made of
  void recommended();
  void setDeviceVolume(double percent);
  void showVolume(double v);                        // 0..1, or -1 = fixed: the slider shows it
  void ownLevel(double v, double sec);              // Fortuan's own level; a Bluetooth output's is kept for the next time
  double keptLevel(const std::string& uid) const;   // 1 = none kept
  void keepLevel(const std::string& uid, double v);
  void offerKeys();                                 // the keys moved the speaker, because the permission is missing
  void rateChanged();
  void dropped(const frame::Json& j);               // the engine was late: which track cost the most
  bool heardBefore(const std::string& uid);         // and from now on it is known
  std::string outputNow() const;
  void event(const std::string& line);
  void askNow(std::function<void()> then = {});
  void sendTone();
  void setLive();
  void command(const char* id, const char* title, const char* keywords, std::function<void()> run);
  std::string measureHint() const;
  ui::ArrangeScreen& fArr;
  frame::AppFrame& fFrame;
  ui::Window& fUi;
  std::function<void(bool)> fOpen;
  std::vector<std::string> fLive;  // the ids of settingLive() that point here
  bool fArmed = false, fTesting = false;
  double fTestT = 0, fTestPeak = 0, fTestNow = 0;
  std::string fTested;             // what the input test found
  Now fNow;
  bool fTone = false, fMeasuring = false, fAsking = false, fHeard = false;
  double fExtra = 0, fAskT = -1, fFollowT = -10;
  std::string fMeasured, fTrouble;
  std::vector<Device> fDevices;
  mutable std::string fKnownFor = "?";
  mutable DeviceProfile fKnown;
  mutable bool fIsKnown = false;
  bool fShowing = false, fLoose = false;  // the slider is being set from the device; the chosen rate is not asked for (keepRate off)
  double fLookT = 0, fKeepT = -100;
  std::string fDropWho;              // the heaviest track at the last dropout, and its share
  double fDropT = -100, fDropNoteT = -100;
  int fDrops = 0;
  bool fBusy = false, fLow = false;  // a setup is being switched to; Fortuan's own level is below normal
  bool fQuiet = false;               // because the device is new here
  bool fKeysOffered = false;         // the note about the volume keys came since the start
  double fHandT = -100;              // the device's own volume was moved in Settings
  double fLevel = 1;                 // that level
  std::string fOn, fGone, fGoneName, fSetup = "listen";  // the uid the sound is on; the one that was unplugged
};

}  // namespace fn
