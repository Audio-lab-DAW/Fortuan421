// Fortuan Native: the two places of Electrum (type "etrum"), the container that melts any two of the app's instruments into each
// other. Each place holds an instrument with all its settings, as the song keeps an instrument of a track (nest "a" and "b").
// The two main dials of that instrument (main_dials.h) also stand on Electrum itself, as "a1", "a2", "b1" and "b2" in percent of
// their way, so that they have lanes and modulators. Where one of the four stands is the truth: the setting inside follows it.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "devices/catalog.h"

namespace fn::dev {

class DevicePanel;
struct DeviceHost;
struct NoteIn;

namespace melts {
bool holds(const DeviceDef& d);                              // can this instrument stand in a place?
const DeviceDef* def(const DeviceState& s, int place);       // the instrument there (0 = A, 1 = B)
DeviceState state(const DeviceState& s, int place);          // and its settings; its id is "place:a" or "place:b"
void put(DeviceState& s, int place, const DeviceState& in);  // another instrument, or other settings of the same
void swap(DeviceState& s);                                   // A and B with all that belongs to them
std::string presetName(const DeviceState& s, int place);     // "" = own settings
std::string dialName(const DeviceState& s, const std::string& key);   // what "a1" turns: "Cutoff"; "" = no such dial there
std::string dialValue(const DeviceState& s, const std::string& key);  // where it stands: "2.4 kHz"
// "a:cut", a number of the instrument in A: the engine's name of it ("a.cut") and its value; false: it needs a new scene
bool liveNumber(const DeviceState& s, const std::string& key, std::string& name, double& v);
// the app's instruments by group; pick gets the new settings of the place
std::vector<ui::MenuItem> instruments(const DeviceState& s, int place, std::function<void(DeviceState)> pick);
std::vector<ui::MenuItem> presets(const DeviceState& s, int place, std::function<void(DeviceState)> pick);
}  // namespace melts

// the instrument of a place in a window of its own, with its whole panel
class PlaceWindow : public ui::View {
 public:
  // get: Electrum's settings now (type "" = it is gone); edit: the instrument's new ones and what changed ("cut", "c:way", "preset")
  PlaceWindow(int place, std::function<DeviceState()> get, std::function<void(const DeviceState&, const std::string& key)> edit,
              const DeviceHost& from);
  ~PlaceWindow() override;
  std::function<void()> onGone;
  int place() const { return fPlace; }
  DevicePanel* panel() const { return fPanel; }
  void setTrack(const std::string& name);
  void refresh();  // the song changed
  void close();
  void heard(const std::vector<NoteIn>& in, float level, bool stopped);
  float cornerRadius() const override { return 12; }
  bool key(const KeyEvent& e) override;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  std::string describe() const override { return "instrument in a place"; }

 private:
  void build(const DeviceState& in);
  int fPlace;
  std::function<DeviceState()> fGet;
  std::function<void(const DeviceState&, const std::string&)> fEdit;
  std::unique_ptr<DeviceHost> fHost;
  ui::WinTab* fTab = nullptr;
  View* fBox = nullptr;
  DevicePanel* fPanel = nullptr;
  std::string fTrack;
};

}  // namespace fn::dev
