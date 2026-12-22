// Fortuan Native (task NUI stage 9): the device description format.
// Every effect and instrument the page knows is described by data, made from the page's own tables (FXDEF, FXPRE,
// FXSEL, PHY.reg, PRESETS, FBG/IBG) by tools/native-ui/devices_dump.py into devices/catalog.json, which is compiled in.
// One panel engine (panel.h) builds every device from this description; only the picture is per family (pictures.h).
#pragma once
#include <array>
#include <map>
#include <string>
#include <vector>

#include "include/core/SkColor.h"

namespace fn::dev {

struct ParamDef {
  std::string k, label, unit;  // unit as the page writes it ('dB', 'Hz', 'ph:s', ':1', '%')
  double lo = 0, hi = 1, def = 0;
  bool log = false, dial = true;
  double toNorm(double v) const;    // real value -> 0..1 (log scale where the page uses one)
  double fromNorm(double t) const;  // 0..1 -> real value
  std::string format(double v) const;  // "-18.0 dB", "2.20 s", "4.0:1"; the unit after the last space
};

struct ChoiceDef {
  std::string k, label;
  bool check = false;                                    // an on/off box instead of a list
  std::vector<std::pair<std::string, std::string>> opts;  // value, shown text
};

struct Section {                  // a named group of parameters (and choices) shown together
  std::string name;
  std::vector<std::string> params, choices;
};

struct Tab {
  std::string name, tip;
  std::vector<Section> sections;
};

// a Pro EQ band (the page's p.bands entries): type peaking/lowshelf/highshelf/highpass/lowpass/notch/bandpass/tilt
struct Band {
  std::string t = "peaking";
  double f = 1000, q = 1, g = 0;
  bool on = true;
  int sl = 12;               // a cut's slope, dB per octave
  std::string pl = "st";     // the part it works on: st = both, m = the middle, s = the sides
  bool solo = false;         // only this band is heard
  bool dyn = false;          // reacts to the level in its own band: over th it moves by up to dr
  double dr = -6, th = -24;  // dB
  double db(double hz, double sr = 48000) const;  // this band's gain in dB at hz (RBJ biquads)
};
const char* bandTypeName(const std::string& t);  // "Bell", "Low cut"...
extern const std::vector<std::string> kBandTypes;

// one of the Arpeggiator's 16 steps (p.steps): how loud it plays (0 = silent) and its transpose in semitones
struct Step {
  double v = .8;
  int tr = 0;
};

struct Preset {
  std::string id, name, folder;   // folder: the page's "Group|Name" names
  std::map<std::string, std::string> text;  // choices
  std::map<std::string, double> num;
  std::vector<Band> bands;  // Pro EQ presets
  bool hasBands = false;
  std::vector<Step> steps;  // Arpeggiator presets
};

enum class Family {
  Dynamics, Eq, Delay, Space, Modulation, Drive, Analysis, Stereo, Midi, Pitch, Physical,
  Synth, Bass, Drums, Sampler, Plugin
};

struct DeviceDef {
  std::string type, name, group, desc;
  bool inst = false, midi = false;
  bool offered = true;            // false: no menu, browser or command offers it (silentEffect); a song that holds it still opens
  SkColor color = 0xff8a93a6;
  Family family = Family::Modulation;
  std::vector<ParamDef> params;
  std::vector<ChoiceDef> choices;
  std::vector<Tab> tabs;          // always >= 1 (made by the layout rule when the page has none)
  std::vector<Preset> presets;
  const ParamDef* param(const std::string& k) const;
  const ChoiceDef* choice(const std::string& k) const;
};

class Catalog {
 public:
  static const Catalog& get();  // the compiled-in catalog (parsed once)
  bool load(const std::string& json);  // tests
  const DeviceDef* fx(const std::string& type) const;
  const DeviceDef* inst(const std::string& type) const;
  const DeviceDef* find(const std::string& type, bool inst) const { return inst ? this->inst(type) : fx(type); }
  const std::vector<DeviceDef>& effects() const { return fFx; }
  const std::vector<DeviceDef>& instruments() const { return fInst; }
  // the browser's groups in page order with their colours (offered devices only)
  struct Group { std::string name; SkColor color; std::vector<const DeviceDef*> items; };
  std::vector<Group> groups(bool inst) const;
  std::string pageVersion;

 private:
  std::vector<DeviceDef> fFx, fInst;
};

// effects 421Thalamus has no processor for: the slot would pass the sound through unchanged, so nothing offers them. Take a
// type off this list when its processor lands in engine/core/devices.cpp (devices_test compares the two).
bool silentEffect(const std::string& type);

Family familyOf(const std::string& type, const std::string& group, bool inst);
const char* familyName(Family f);

// one page of a device's Remote Controls: 8 dials, each turns the parameter with that key ("" = a free dial)
struct RemotePage {
  std::string name;
  std::array<std::string, 8> s;
  bool operator==(const RemotePage& o) const { return name == o.name && s == o.s; }
};

// The state of one device on a track (what the song keeps): values by key, choices as text.
struct DeviceState {
  std::string id, type;
  bool inst = false, on = true;
  std::map<std::string, double> v;
  std::map<std::string, std::string> s;
  std::string preset;  // preset id last applied ("" = own settings)
  std::vector<Band> bands;  // Pro EQ
  std::map<std::string, std::string> eqs;  // Pro EQ: how its spectrum is drawn (EqDisplay, eq.h)
  std::vector<Step> steps;  // Arpeggiator: always 16
  std::string keySrc;       // the track the device listens to (sidechain, track_pick.h); "" = its own sound
  bool keyPre = true;       // it listens before that track's fader (p.sc.tap "fx"), so a muted track still drives it
  std::vector<RemotePage> rc;  // Remote Controls; empty = never changed: one page with the device's first dials
  double get(const DeviceDef& d, const std::string& k) const;  // value or the parameter's default
  static DeviceState fresh(const DeviceDef& d, const std::string& id);  // defaults + the first preset's choices
  void apply(const DeviceDef& d, const Preset& p);
};

}  // namespace fn::dev
