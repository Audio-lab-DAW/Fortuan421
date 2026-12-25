// Fortuan Native (task NUI stage 9): the device description format.
// Every effect and instrument the page knows is described by data, made from the page's own tables (FXDEF, FXPRE,
// FXSEL, PHY.reg, PRESETS, FBG/IBG) by tools/native-ui/devices_dump.py into devices/catalog.json, which is compiled in.
// One panel engine (panel.h) builds every device from this description; only the picture is per family (pictures.h).
#pragma once
#include <array>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "include/core/SkColor.h"
#include "value.h"

namespace fn::dev {

// the rate 421Thalamus plays at (Sample Delay shows samples)
double soundRate();
void setSoundRate(double hz);
std::string delayText(double ms, bool samples);  // Sample Delay: "+3 ms", "−144 smp", "0 ms"

struct ParamDef {
  std::string k, label, unit;  // unit as the page writes it ('dB', 'Hz', 'ph:s', ':1', '%')
  double lo = 0, hi = 1, def = 0;
  bool log = false, dial = true;
  bool count = false;  // whole numbers only (voices, steps ...)
  std::string tip;     // one line on what it does, for the tip (catalog.json: "t"); empty: its name says it all
  std::string says() const { return tip.empty() ? label : label + ": " + tip; }
  double toNorm(double v) const;    // real value -> 0..1 (log scale where the page uses one)
  double fromNorm(double t) const;  // 0..1 -> real value
  std::string format(double v) const;  // "-18.0 dB", "2.20 s", "4.0:1"; the unit after the last space
};

struct ChoiceDef {
  std::string tip;                                       // as ParamDef::tip
  std::string says() const { return tip.empty() ? label : label + ": " + tip; }
  std::string k, label, def;                             // def: what it is when the song does not say (empty: the first)
  bool check = false;                                    // an on/off box instead of a list
  bool number = false;                                   // its values stand for numbers and the engine wants the number (its presets hold numbers)
  std::vector<std::pair<std::string, std::string>> opts;  // value, shown text
  bool action() const { return opts.size() == 1 && opts[0].first.size() > 1 && opts[0].first[0] == '@' && opts[0].first != "@load"; }  // a button, not a setting
  bool presets() const { return k == "ipre" || k == "kpre"; }  // the instrument's preset list, not a setting
};

// One control in a designed group (design.h). Job: how big its dial is. 0 = a dial like any other, 1 = the main one of
// its group (larger), 2 = a small one for fine settings.
struct Cell {
  std::string k;
  int job = 0;
  bool choice = false;
  int pair = 0;  // with the next dial of its row it is a pair, a small picture between: 1 = two times and their curve, 2 = two cuts and the band they leave
};
struct Section {                  // a named group of parameters (and choices) shown together
  std::string name;
  std::vector<std::string> params, choices;
  int perRow = 6;                 // dials on one lit screen
  // a designed group: columns side by side, each a stack of rows. Empty = the old rule (dials six to a row, choices after)
  std::vector<std::vector<std::vector<Cell>>> cols;
  bool floats = false;            // its dials stand free on the card, not in a sunk-in screen
  std::string when;               // the group shows only while this setting is not 0 ("!key": while it is); "" = always
  bool under = false;             // it stands under the group before it, in the same column
};

struct Tab {
  std::string name, tip;
  std::vector<Section> sections;
  float width = 0;  // the page is this wide and its sections wrap (0: as wide as they are)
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
  bool operator==(const Band&) const = default;
  double db(double hz, double sr = 48000) const;  // this band's gain in dB at hz (RBJ biquads)
};
const char* bandTypeName(const std::string& t);  // "Bell", "Low cut"...
extern const std::vector<std::string> kBandTypes;

// one of the Arpeggiator's 16 steps (p.steps): how loud it plays (0 = silent) and its transpose in semitones
struct Step {
  double v = .8;
  int tr = 0;
  bool operator==(const Step&) const = default;
};

struct Preset {
  std::string id, name, folder;   // folder: the page's "Group|Name" names
  std::map<std::string, std::string> text;  // choices
  std::map<std::string, double> num;
  std::vector<Band> bands;  // Pro EQ presets
  bool hasBands = false;
  std::vector<Step> steps;  // Arpeggiator presets
  std::map<std::string, fm::Value> lists;  // an effect's settings that are a list or an object (a drawn curve, steps), as the song keeps them
  fm::Value full;           // an instrument's preset: its settings as the song keeps them (drum pads, Grid patch...)
  int twin = -1;            // an effect's preset with the name and settings of an earlier one: that one's place. The lists
                            // show only the earlier one; the id still loads, for a song or a favourite that names it
};

enum class Family {
  Dynamics, Eq, Delay, Space, Modulation, Drive, Analysis, Stereo, Midi, Pitch, Physical,
  Synth, Bass, Drums, Sampler, Plugin
};

// what the app keeps for every device beside its own settings, and where each of them rests (common(), parts())
inline constexpr std::pair<const char*, double> kCommonRest[] = {{"og", 0}, {"omx", 100}, {"olc", 20}, {"ohc", 20000}, {"oms", 0}};

struct DeviceDef {
  std::string type, name, group, desc;
  bool inst = false, midi = false;
  bool offered = true;            // false: no menu, browser or command offers it (silentEffect); a song that holds it still opens
  SkColor color = 0xff8a93a6;
  Family family = Family::Modulation;
  std::vector<ParamDef> params;
  std::vector<ChoiceDef> choices;
  std::vector<Tab> tabs;          // always >= 1 (made by the layout rule when the page has none)
  bool designed = false;          // its groups were laid out by hand (design.h), in the order the sound goes through them
  std::vector<Preset> presets;
  std::set<std::string> lists;    // an effect: the settings its presets keep as a list or an object (Preset::lists); its state keeps these too
  // its knobs can have lanes and modulators. Sample Delay moves the whole track in time: a new plan, never a moving value
  bool automates() const { return type != "sdly"; }
  fm::Value start;                // an instrument: what a new one starts with ("" preset id: startId)
  std::string startId;            // an effect: the preset a new one starts with ("" = the dials' own start values)
  std::string path, uid;          // a VST3 plug-in of this computer (type plugType(path, uid)); "" = a device of the app
  std::string cats;               // a plug-in's categories as the scan gave them ("Fx|Reverb"): its picture's mark (plug_marks.h)
  bool plug() const { return !path.empty(); }
  const ParamDef* param(const std::string& k) const;  // one of its own, or one of common()
  // what the app gives every device that makes or changes sound beside its own settings: Gain ("og"), and Mix ("omx") for an effect
  // without a dry and wet balance of its own (blends; the engine's Chain::blends says the same). Knobs like any other
  std::vector<const ParamDef*> common() const;
  bool blends() const;
  bool parts() const;  // it also takes Low cut ("olc"), High cut ("ohc") and Works on ("oms", 0 to 4) of its own sound: every effect but the measuring ones (Chain::parts)
  const ChoiceDef* choice(const std::string& k) const;
};

class Catalog {
 public:
  static const Catalog& get();  // the compiled-in catalog (parsed once)
  bool load(const std::string& json);  // tests
  bool loadInstPresets(std::string_view json);
  const DeviceDef* fx(const std::string& type) const;
  const DeviceDef* inst(const std::string& type) const;
  const DeviceDef* find(const std::string& type, bool inst) const { return inst ? this->inst(type) : fx(type); }
  const std::vector<DeviceDef>& effects() const { return fFx; }
  const std::vector<DeviceDef>& instruments() const { return fInst; }
  // the browser's groups in page order with their colours (offered devices only)
  struct Group { std::string name; SkColor color; std::vector<const DeviceDef*> items; };
  std::vector<Group> groups(bool inst) const;
  // the VST3 plug-ins found on this computer, after the app's own devices in groups() ("VST3 · EQ"), and by type through fx()
  // and inst(). UI thread. The descriptions of an older list stay valid: a card or a menu may still hold one.
  // others: not offered (the CLAP of a plug-in that is there as VST3), but found by type: a list by format can add them.
  static void setPlugins(std::vector<DeviceDef> list, std::vector<DeviceDef> others = {});
  static size_t plugins(bool inst);
  static uint64_t pluginsVersion();  // grows with every setPlugins
  // the note names in its lists, after "Middle C is called" changed (core/note_name.h)
  static void renameNotes();
  std::string pageVersion;

 private:
  std::vector<DeviceDef> fFx, fInst;
};

// The type a plug-in has in the catalog ("vst3~5f0c..."): the same class is the same type wherever its file lies. In a song every
// plug-in is a device of type "vst3" that names its file, its class and its own key (songPlug, song_link.h).
std::string plugType(const std::string& path, const std::string& uid);
std::string plugGroup(const std::string& cats);  // "Fx|EQ" -> "VST3 · EQ"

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
  std::map<std::string, std::vector<std::pair<double, double>>> curves;  // Kick designer: drawn pitch "pc" and level "ac"
  // an instrument's parts that are no number or text (pads, vp, g, loop). An effect: the lists and objects its presets
  // carry (DeviceDef::lists), as the song keeps them: a drawn curve (curveOf), steps, Black Hole's second state
  std::map<std::string, fm::Value> nest;
  std::set<std::string> bools;            // keys the song keeps as true / false
  std::set<std::string> nums;             // choices the song keeps as a number (Ballistic's waves)
  int pad = -1;             // a Kick designer inside a drum pad (id "kd"): which one
  std::string keySrc;       // the track the device listens to (sidechain, track_pick.h); "" = its own sound
  bool keyPre = true;       // it listens before that track's fader (p.sc.tap "fx"), so a muted track still drives it
  std::vector<RemotePage> rc;  // Remote Controls; empty = never changed: one page with the device's first dials
  std::map<std::string, double> nl;  // dials held to a note length, in beats (note_lengths.h)
  double get(const DeviceDef& d, const std::string& k) const;  // value or the parameter's default
  static DeviceState fresh(const DeviceDef& d, const std::string& id);  // defaults + the first preset's choices
  void apply(const DeviceDef& d, const Preset& p);
  void read(const DeviceDef& d, const fm::Value& o, std::string_view skip);  // an object of the song into v, s, nest
  bool same(const DeviceState& o) const;  // the same settings (id, on/off and preset name aside)
};
// The song keeps no preset name for an effect: the id of the preset whose settings these are, "" = settings of its own.
// loose: a setting the preset says nothing about may stand anywhere (else it has to stand where a new device has it).
std::string presetLike(const DeviceDef& d, const DeviceState& s, bool loose = false);

// A drawn curve of an effect (LFO Shaper and Volume Shaper "pts", Multi Shaper "pts_flt"...): points {x 0..1, y 0..1,
// bend -1..1 of the piece after it}, in the state's nest as the song's list of {x, y, c}. No list: no points, and
// the engine leaves the sound as it is.
using Curve = std::vector<std::array<double, 3>>;
Curve curveOf(const DeviceState& s, const std::string& key);
void setCurve(DeviceState& s, const std::string& key, const Curve& c);

}  // namespace fn::dev
