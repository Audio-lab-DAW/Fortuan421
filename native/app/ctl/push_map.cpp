// Fortuan Native: the Push 1's controls, actions and lights (see push_map.h).
#include "ctl/push_map.h"

#include <algorithm>
#include <cmath>

#include "ctl/push1.h"
#include "frame/store.h"

namespace fn::ctl {

using frame::Json;

// ================================================================ the controls, measured from Ilja's photos of the Push
namespace {
std::vector<PushControl> makeControls() {
  constexpr float gx = 63, px = 28.6f, py = 21.8f, pw = 25.6f, ph = 18.7f, padY = 99.6f, row1 = 75, row2 = 88, rowH = 9.6f;
  constexpr float scX = 294, scW = 19.5f, r1 = 319.5f, r2 = 338.5f, rw = 18, lx = 11.8f, lw = 21.7f;
  std::vector<PushControl> v;
  auto put = [&](PushControl::Kind k, PushControl::Led led, std::string id, std::string label, int num, float x, float y, float w, float h) -> PushControl& {
    PushControl c;
    c.kind = k; c.led = led; c.id = std::move(id); c.label = std::move(label); c.num = num;
    c.x = x; c.y = y; c.w = w; c.h = h;
    v.push_back(std::move(c));
    return v.back();
  };
  using P = PushControl;
  for (int r = 0; r < 8; r++)
    for (int c = 0; c < 8; c++) {
      const int n = 36 + (7 - r) * 8 + c;
      put(P::Pad, P::Colour, "pad" + std::to_string(n), "Pad, row " + std::to_string(8 - r) + ", column " + std::to_string(c + 1), n, gx + c * px, padY + r * py, pw, ph);
    }
  for (int i = 0; i < 8; i++) {
    put(P::Button, P::Two, "up" + std::to_string(i), "Upper row " + std::to_string(i + 1), 20 + i, gx + i * px, row1, pw, rowH).column = i;
    put(P::Button, P::Colour, "lo" + std::to_string(i), "Lower row " + std::to_string(i + 1), 102 + i, gx + i * px, row2, pw, rowH).column = i;
    put(P::Knob, P::None, "enc" + std::to_string(i), "Knob " + std::to_string(i + 1), 71 + i, gx + i * px + pw / 2 - 9, 9.7f, 18, 18);
  }
  static const char* div[8] = {"1/4", "1/4t", "1/8", "1/8t", "1/16", "1/16t", "1/32", "1/32t"};
  for (int r = 0; r < 8; r++) put(P::Button, P::Two, "sc" + std::to_string(43 - r), div[r], 43 - r, scX, padY + r * py, scW, ph);
  put(P::Knob, P::None, "encM", "Knob 9", 79, scX + scW / 2 - 6, 9.7f, 18, 18);
  put(P::Knob, P::None, "encT", "Tempo knob", 14, 16.2f, 75.5f, 15, 15);
  put(P::Knob, P::None, "encS", "Swing knob", 15, 41.8f, 75.5f, 15, 15);
  put(P::Strip, P::None, "strip", "Touch strip", 0, 38.5f, padY, 20, 8 * py - 3);
  put(P::Screen, P::None, "lcd", "Screen", 0, 65, 36.5f, 223, 27.6f);
  auto b = [&](const char* id, const char* label, int cc, float x, float y, float w, float h, uint32_t tint = 0xffa733) {
    put(P::Button, P::Single, id, label, cc, x, y, w, h).tint = tint;
  };
  b("tap", "Tap Tempo", 3, lx, 33.5f, lw, 19.8f);
  b("metro", "Metronome", 9, lx, 55, lw, 12);
  b("undo", "Undo", 119, lx, 98.6f, lw, 12.8f);
  b("delete", "Delete", 118, lx, 113.4f, lw, 12.8f);
  b("double", "Double", 117, lx, 128.2f, lw, 12);
  b("quantize", "Quantize", 116, lx, 142.2f, lw, 12.8f);
  b("fixed", "Fixed Length", 90, lx, 164.7f, lw, 12.9f);
  b("auto", "Automation", 89, lx, 179.5f, lw, 11.9f);
  b("dup", "Duplicate", 88, lx, 193, lw, 12.8f);
  b("new", "New", 87, lx, 208, lw, 20.5f);
  b("rec", "Record", 86, lx, 231.8f, lw, 20.7f, 0xff3030);
  b("play", "Play", 85, lx, 254.6f, lw, 19.6f, 0x3ee05a);
  b("master", "Master", 28, scX, row1, scW, rowH);
  b("stop", "Stop", 29, scX, row2, scW, rowH, 0xff3a2a);
  b("in", "In", 62, r1, row1, rw, rowH);
  b("out", "Out", 63, r2, row1, rw, rowH);
  b("mute", "Mute", 60, r1, row2, rw, rowH);
  b("solo", "Solo", 61, r2, row2, rw, rowH, 0x3d7bff);
  struct Pair { const char *a, *la; int ca; const char *b, *lb; int cb; float y; };
  for (const Pair& p : {Pair{"vol", "Volume", 114, "pan", "Pan & Send", 115, 25.6f}, {"track", "Track", 112, "clip", "Clip", 113, 40.4f},
                        {"device", "Device", 110, "browse", "Browse", 111, 53.6f}, {"scales", "Scales", 58, "user", "User", 59, 97.6f},
                        {"repeat", "Repeat", 56, "accent", "Accent", 57, 112.5f}, {"octdn", "Octave Down", 54, "octup", "Octave Up", 55, 126.3f},
                        {"addfx", "Add Effect", 52, "addtrk", "Add Track", 53, 163.7f}, {"note", "Note", 50, "session", "Session", 51, 177.6f},
                        {"select", "Select", 48, "shift", "Shift", 49, 191.4f}}) {
    b(p.a, p.la, p.ca, r1, p.y, rw, 12.4f);
    b(p.b, p.lb, p.cb, r2, p.y, rw, 12.4f);
  }
  constexpr float cx = (r1 + r2 + rw) / 2, cy = 238.7f, a = 11, o = 8.6f;
  b("up", "Up", 46, cx - a / 2, cy - o - a / 2, a, a);
  b("down", "Down", 47, cx - a / 2, cy + o - a / 2, a, a);
  b("left", "Left", 44, cx - o - a / 2, cy - a / 2, a, a);
  b("right", "Right", 45, cx + o - a / 2, cy - a / 2, a, a);
  return v;
}
}  // namespace

const std::vector<PushControl>& pushControls() {
  static const std::vector<PushControl> v = makeControls();
  return v;
}

const PushControl* pushButton(int cc) {
  static const auto by = [] {
    std::vector<const PushControl*> v(128, nullptr);
    for (auto& c : pushControls()) if (c.kind == PushControl::Button) v[c.num] = &c;
    return v;
  }();
  return cc >= 0 && cc < 128 ? by[cc] : nullptr;
}

const PushControl* pushControl(const std::string& id) {
  for (auto& c : pushControls()) if (c.id == id) return &c;
  return nullptr;
}

// ================================================================ lights
namespace {
// where a wave of three or two levels changes, as parts of its period: (1 - cos) / 2 crosses 1/3 and 2/3, or 1/2
const std::vector<double>& turns(size_t levels) {
  static const std::vector<double> three = {.19591, .30409, .69591, .80409}, two = {.25, .75}, four = {1 / 6., .25, 1 / 3., 2 / 3., .75, 5 / 6.}, none;
  return levels == 3 ? three : levels == 2 ? two : levels == 4 ? four : none;
}
}  // namespace

uint8_t PushGlow::at(double t) const {
  if (levels.empty()) return 0;
  if (levels.size() == 1) return levels[0];
  t -= origin;
  if (from.size() == levels.size()) {
    const double u = t / period - std::floor(t / period);
    size_t i = levels.size() - 1;
    while (i && from[i] > u + 1e-6) i--;
    return levels[i];
  }
  const double u = t / period - std::floor(t / period);
  const double ph = saw ? u : cut ? (u < .5 ? .99 : 0) : (1 - std::cos(2 * 3.14159265358979 * u)) / 2;
  return levels[std::min(levels.size() - 1, (size_t)(ph * levels.size() + 1e-6))];
}

double PushGlow::next(double t) const {
  if (levels.size() < 2) return -1;
  if (origin) { PushGlow g = *this; g.origin = 0; return g.next(t - origin) + origin; }
  const double base = std::floor(t / period), u = t / period - base;
  if (from.size() == levels.size()) {
    for (double x : from) if (x > u + 1e-4) return (base + x) * period;
    return (base + 1 + from[0]) * period;
  }
  if (saw) return (base + (std::floor(u * levels.size() + 1e-6) + 1) / levels.size()) * period;
  if (cut) return (base + (u < .5 - 1e-6 ? .5 : 1)) * period;
  const auto& T = turns(levels.size());
  for (double x : T) if (x > u + 1e-4) return (base + x) * period;
  return T.empty() ? t + period / 8 : (base + 1 + T[0]) * period;
}

PushGlow pushGlow(PushControl::Led led, const PushLight& l, int trackColour, double beat, double beatAt) {
  PushGlow g;
  g.period = kPushPeriods[std::clamp(l.speed, 0, 5)];
  std::vector<uint8_t> up;  // dark to full
  uint8_t full = 0;
  if (led == PushControl::Single) {
    full = l.v >= 4 ? p1::kFull : (uint8_t)std::clamp(l.v, 0, 1);
    up = {0, 1, p1::kFull};
  } else if (led == PushControl::Two) {
    full = (uint8_t)std::clamp(l.v, 0, 24);
    const int k = full ? (full - 1) / 6 * 6 : 0;
    up = {0, (uint8_t)(k + 1), (uint8_t)(k + 4)};
  } else {
    full = (uint8_t)std::clamp(l.v < 0 ? trackColour : l.v, 0, 127);
    if (full >= 4 && full < 60) up = {0, p1::shade(full, 2), p1::shade(full, 1), p1::shade(full, 0)};
    else if (full && full < 4) up = {0, 1, 2, 3};
    else up = {0, full};
  }
  if (l.motion == PushLight::Rainbow && led == PushControl::Colour) {
    for (int i = 5; i <= 57; i += 4) g.levels.push_back((uint8_t)i);
    g.saw = true;
    return g;
  }
  if (!full || l.motion == PushLight::Steady) { g.levels = {full}; return g; }
  if (l.motion == PushLight::Blink) { g.levels = {0, full}; g.cut = true; return g; }
  auto shape = [&](double period, std::vector<uint8_t> v, std::vector<double> at) { g.period = period; g.levels = std::move(v); g.from = std::move(at); };
  switch (l.motion) {
    case PushLight::Dip: shape(1, {0, full}, {0, .12}); return g;
    case PushLight::Heart: shape(1.3, {0, full, 0, full}, {0, .1 / 1.3, .22 / 1.3, .32 / 1.3}); return g;
    case PushLight::Fast: shape(.2, {full, 0}, {0, .5}); return g;
    case PushLight::Beat: shape(std::max(.1, beat), {full, 0}, {0, .8}); g.origin = beatAt; return g;
    default: break;
  }
  g.levels = up;
  if (l.motion == PushLight::SoftWave && up.size() > 3) g.levels.pop_back();       // dark, dim, medium
  if (l.motion == PushLight::Pulse && up.size() > 2) g.levels.erase(g.levels.begin());  // never quite dark
  return g;
}

namespace {
const char* const kMotion[10] = {"", "wave", "smooth", "pulse", "blink", "rainbow", "dip", "heart", "fast", "beat"};

Json lightJson(PushControl::Led led, const PushLight& l) {
  Json j = Json::object();
  if (led == PushControl::Colour) {
    j.set("c", l.v);
    if (l.motion) j.set("an", kMotion[l.motion]).set("ws", l.speed);
  } else {
    j.set("v", l.v);
    if (l.motion == PushLight::Wave) j.set("wv", 1).set("ws", l.speed);
    else if (l.motion) j.set("an", kMotion[l.motion]).set("ws", l.speed);
  }
  return j;
}

PushLight lightOf(PushControl::Led led, const Json* j) {
  PushLight l;
  if (!j) return l;
  l.speed = std::clamp((int)j->getNum("ws", 1), 0, 5);
  std::string an = j->get("an");
  if (an == "dimwave") an = "smooth";
  for (int i = 1; i < 10; i++) if (an == kMotion[i]) l.motion = (PushLight::Motion)i;
  if (led == PushControl::Colour) {
    l.v = std::clamp((int)j->getNum("c"), -1, 127);
    return l;
  }
  // the old editor's values also had blinking ones (2, 3, 5, 6 of each six): now a motion of its own
  int v = std::clamp((int)j->getNum("v"), 0, led == PushControl::Single ? 6 : 24);
  if (v) {
    const int k = (v - 1) / 6 * 6, s = (v - 1) % 6;
    l.v = k + (s < 3 ? 1 : 4);
    if (s % 3 && !l.motion) l.motion = PushLight::Blink, l.speed = s % 3 == 1 ? 3 : 4;
  }
  if (j->getNum("wv")) l.motion = PushLight::Wave;
  return l;
}
}  // namespace

// ================================================================ actions
const std::vector<PushAction>& pushActions() {
  using namespace p1;
  static const std::vector<PushAction> v = {
      {"none", "Nothing (dark)", ""},
      {"play", "Play / stop", "Transport", Play},
      {"stop", "Stop", "Transport", Stop},
      {"record", "Record", "Transport", Rec},
      {"loop", "Loop on / off", "Transport", -1, false, "transport.loop"},
      {"metro", "Metronome on / off", "Transport", Metro},
      {"countin", "Count-in on / off", "Transport", -1, false, "transport.countIn"},
      {"tap", "Tap tempo", "Transport", Tap},
      {"tempoUp", "Tempo 1 BPM up", "Transport"},
      {"tempoDn", "Tempo 1 BPM down", "Transport"},
      {"tostart", "Back to the start", "Transport", -1, false, "transport.home"},
      {"fixedlen", "Fixed length recording (hold: how many bars)", "Transport", FixedLen},
      {"follow", "Follow the playhead", "Transport", -1, false, "view.follow"},
      {"stopall", "Stop everything, clips too", "Transport"},
      {"capture", "Capture what I just played", "Transport", -1, false, "transport.capture"},
      {"undo", "Undo", "Edit", Undo},
      {"redo", "Redo", "Edit", Undo, true},
      {"delete", "Delete", "Edit", Delete},
      {"duplicate", "Duplicate clip or track", "Edit", Dup},
      {"dupsec", "Duplicate the section", "Edit", -1, false, "arr.secDup"},
      {"quantize", "Quantize (hold: grid and amount)", "Edit", Quantize},
      {"double", "Double the clip or loop", "Edit", Double},
      {"split", "Split clip at the playhead", "Edit", -1, false, "clip.split"},
      {"clipmute", "Mute the selected clip", "Edit", -1, false, "clip.mute"},
      {"newtrack", "New instrument track", "Edit", New},
      {"newaudio", "New audio track", "Edit", -1, false, "track.newAudio"},
      {"addtrack", "New track: pick its instrument on the screen", "Edit", AddTrack},
      {"addfx", "Add an effect: pick it on the screen", "Edit", AddFx},
      {"m_note", "Pads: play notes (hold: Chord Match presets)", "Pads", Note},
      {"m_session", "Live on or off, its pads", "Pads", Session},
      {"m_chords", "Pads: Chord Match", "Pads", Note, true},
      {"m_scales", "Scale and layout", "Pads", Scales},
      {"octdn", "Octave down", "Pads", OctDn},
      {"octup", "Octave up", "Pads", OctUp},
      {"accent", "Accent (full velocity)", "Pads", Accent},
      {"repeat", "Repeat (arpeggiator)", "Pads", Repeat},
      {"shift", "Shift (hold)", "Pads", Shift},
      {"select", "Select (hold)", "Pads", Select},
      {"m_device", "Knobs: device", "Knobs", p1::Device},
      {"m_volume", "Knobs: volume, with the Mixer", "Knobs", Volume},
      {"m_pan", "Knobs: pan", "Knobs", Pan},
      {"m_track", "Knobs: the track (volume, pan, sends)", "Knobs", Track},
      {"m_clip", "Knobs: the clip (start, length, repeats)", "Knobs", Clip},
      {"m_master", "Knobs: the Master and its effects", "Knobs", Master},
      {"m_browse", "Presets on the screen", "Knobs", Browse},
      {"dprev", "Previous device", "Knobs", Left},
      {"dnext", "Next device", "Knobs", Right},
      {"dbankL", "Previous 8 knobs of the device", "Knobs", PgL},
      {"dbankR", "Next 8 knobs of the device", "Knobs", PgR},
      {"tsel", "Select this column's track", "Tracks"},
      {"tarm", "Arm this column's track", "Tracks"},
      {"tmute", "Mute this column's track", "Tracks"},
      {"tsolo", "Solo this column's track", "Tracks"},
      {"tstop", "Stop this column's clip", "Tracks"},
      {"row_mute", "Upper row: mute", "Tracks", Mute},
      {"row_solo", "Upper row: solo", "Tracks", Solo},
      {"tprev", "Previous track", "Tracks", Up},
      {"tnext", "Next track", "Tracks", Down},
      {"bankL", "Previous 8 tracks", "Tracks"},
      {"bankR", "Next 8 tracks", "Tracks"},
      {"tmutesel", "Mute the selected track", "Tracks", -1, false, "track.mute"},
      {"tsolosel", "Solo the selected track", "Tracks", -1, false, "track.solo"},
      {"seclaunch", "Hold this row's track in Live", "Pads"},
      {"rate", "This row's Repeat rate", "Pads"},
      {"openmixer", "Open the Mixer", "Windows", -1, false, "view.mixer"},
      {"openbrowser", "Open the instrument browser", "Windows", -1, false, "view.instrumentBrowser"},
      {"openpiano", "Open the clip in the piano roll", "Windows", -1, false, "view.pianoRoll"},
      {"automode", "Automation: Read, Write, Touch, Latch", "Transport", Automation},
      {"learn", "MIDI learn on / off", "Windows", -1, false, "ctl.learn"},
      {"automation", "Show automation lanes", "Windows", -1, false, "view.automation"},
      {"zoomIn", "Bigger interface", "Windows", -1, false, "view.zoomIn"},
      {"zoomOut", "Smaller interface", "Windows", -1, false, "view.zoomOut"},
  };
  return v;
}

const PushAction* pushAction(const std::string& id) {
  for (auto& a : pushActions()) if (id == a.id) return &a;
  return nullptr;
}

std::string pushActionName(const std::string& id) {
  const PushAction* a = pushAction(id);
  return a ? a->name : id;
}

// ================================================================ the built-in table
static const std::map<std::string, std::string>& builtInAll() {
  static const std::map<std::string, std::string> all = {
      {"play", "play"}, {"rec", "record"}, {"stop", "stop"}, {"metro", "metro"}, {"tap", "tap"}, {"undo", "undo"}, {"new", "newtrack"},
      {"dup", "duplicate"}, {"delete", "delete"}, {"quantize", "quantize"}, {"auto", "automation"}, {"device", "m_device"}, {"vol", "m_volume"},
      {"pan", "m_pan"}, {"clip", "openpiano"}, {"browse", "m_browse"}, {"scales", "m_scales"}, {"note", "m_note"}, {"session", "m_session"},
      {"shift", "shift"}, {"select", "select"}, {"repeat", "repeat"}, {"accent", "accent"}, {"addfx", "addfx"}, {"addtrk", "addtrack"},
      {"octdn", "octdn"}, {"octup", "octup"}, {"mute", "row_mute"}, {"solo", "row_solo"}, {"master", "openmixer"}, {"in", "dbankL"},
      {"out", "dbankR"}, {"left", "dprev"}, {"right", "dnext"}, {"up", "tprev"}, {"down", "tnext"},
      {"double", "double"}, {"fixed", "fixedlen"}, {"track", "m_track"}, {"user", "learn"}};
  return all;
}
static std::string builtInAction(const std::string& id) { const auto it = builtInAll().find(id); return it == builtInAll().end() ? "" : it->second; }

PushEntry PushMap::builtIn(const std::string& layer, const std::string& id) {
  const auto& all = builtInAll();
  static const std::map<std::string, std::string> shift = {{"undo", "redo"}, {"play", "loop"}, {"stop", "stopall"}, {"new", "newaudio"},
                                                           {"dup", "dupsec"}, {"tap", "tempoUp"}, {"metro", "countin"}, {"note", "m_chords"},
                                                           {"auto", "automode"}, {"clip", "m_clip"}, {"master", "m_master"}};
  PushEntry e;
  const PushControl* c = pushControl(id);
  if (!c || c->kind != PushControl::Button) return e;
  if (layer == "all|") {
    if (auto it = all.find(id); it != all.end()) e.action = it->second;
    else if (id.rfind("up", 0) == 0) e.action = "tarm";
    else if (id.rfind("lo", 0) == 0) e.action = "tsel";
    else if (id.rfind("sc", 0) == 0) e.action = "rate";
  } else if (layer == "all|shift") {
    if (auto it = shift.find(id); it != shift.end()) e.action = it->second;
  } else if (layer == "p:session|" && id.rfind("sc", 0) == 0) {
    e.action = "seclaunch";
  }
  e.off = builtInLight(*c, false, e.action);
  e.on = builtInLight(*c, true, e.action);
  return e;
}

// Ilja's rule: a button you can use is at full brightness, a dark one does nothing. What is on speaks by its rhythm (his picks of
// 25 Dec 2026): a switch glows in a quick wave, the page you are on dips once a second, what is held or locked beats like a heart,
// what records goes with the song's beat.
PushLight PushMap::builtInLight(const PushControl& c, bool on, const std::string& action) {
  static const std::map<std::string, PushLight::Motion> kinds = {
      {"m_note", PushLight::Dip}, {"m_session", PushLight::Dip}, {"m_chords", PushLight::Dip}, {"m_scales", PushLight::Dip}, {"m_device", PushLight::Dip},
      {"m_volume", PushLight::Dip}, {"m_pan", PushLight::Dip}, {"m_track", PushLight::Dip}, {"m_clip", PushLight::Dip}, {"m_master", PushLight::Dip},
      {"m_browse", PushLight::Dip}, {"addfx", PushLight::Dip}, {"addtrack", PushLight::Dip}, {"openmixer", PushLight::Dip}, {"openpiano", PushLight::Dip},
      {"accent", PushLight::Heart}, {"shift", PushLight::Heart}, {"select", PushLight::Heart}, {"fixedlen", PushLight::Heart}, {"record", PushLight::Beat}};
  PushLight l;
  if (c.led == PushControl::Single) {
    const auto k = kinds.find(action.empty() ? builtInAction(c.id) : action);
    l = {!on ? PushLight::Steady : k == kinds.end() ? PushLight::Wave : k->second, 4, 4};
  }
  else if (c.id.rfind("up", 0) == 0) l = {PushLight::Steady, on ? p1::kRed : 0, 4};
  else if (c.id.rfind("lo", 0) == 0) l = {on ? PushLight::SoftWave : PushLight::Steady, -1, 5};
  else if (c.led == PushControl::Two) l = {on ? PushLight::Wave : PushLight::Steady, on ? p1::kGreen : p1::kAmber, 4};
  return l;
}

// ================================================================ the user's own
PushMap::PushMap(frame::Prefs* prefs) : fPrefs(prefs) {
  if (!fPrefs) return;
  const Json j = fPrefs->get("midi.pushMap");
  read(j);
  fOn = !(j.find("off") && j.find("off")->boolean());
}

bool PushMap::read(const Json& j) {
  const Json* m = j.find("map");
  if (!m || m->type != Json::Obj) return false;
  fMap.clear();
  for (auto& [layer, ids] : m->o)
    for (auto& [id, q] : ids.o) {
      const PushControl* c = pushControl(id);
      if (!c || c->kind != PushControl::Button || layer.find('|') == std::string::npos) continue;
      PushEntry e;
      e.action = q.get("a", "none");
      if (e.action.rfind("cmd:", 0) != 0 && !pushAction(e.action)) continue;  // an old action this app does not have: the built-in one stays
      e.lights = q.find("on") || q.find("off");
      e.on = lightOf(c->led, q.find("on"));
      e.off = lightOf(c->led, q.find("off"));
      // the old editor saved its whole table: what is its default there is no setting of the user's
      const PushEntry b = builtIn(layer, id);
      if (j.find("grid")) {
        const bool plain = e.on.v == 4 && e.off.v == 4 && e.on.motion == PushLight::Wave && !e.off.motion;
        const bool row = c->led == PushControl::Colour ? e.on.motion == PushLight::SoftWave : c->led == PushControl::Two;
        if ((c->led == PushControl::Single && plain) || row) e.lights = false;
        const bool page = (id == "in" && e.action == "bankL") || (id == "out" && e.action == "bankR");  // the same buttons, by their old names
        const bool sel = id == "clip" || id == "track" || id == "browse" || id == "master" || id == "auto";
        if (!e.lights && (e.action == b.action || b.action.empty() || page || (sel && !q.find("own") && e.action != "none"))) continue;
      }
      fMap[layer][id] = e;
    }
  return true;
}

Json PushMap::json() const {
  Json m = Json::object();
  for (auto& [layer, ids] : fMap) {
    if (ids.empty()) continue;
    Json l = Json::object();
    for (auto& [id, e] : ids) {
      Json q = Json::object();
      q.set("a", e.action);
      const auto led = pushControl(id)->led;
      if (e.lights) q.set("on", lightJson(led, e.on)).set("off", lightJson(led, e.off));
      l.set(id, q);
    }
    m.set(layer, l);
  }
  Json j = Json::object();
  j.set("v", 1).set("map", m);
  if (!fOn) j.set("off", true);
  return j;
}

void PushMap::save() {
  if (fPrefs) fPrefs->set("midi.pushMap", json());
  if (onChange) onChange();
}

void PushMap::setOn(bool on) {
  if (on == fOn) return;
  fOn = on;
  save();
}

const PushEntry* PushMap::own(const std::string& layer, const std::string& id) const {
  auto l = fMap.find(layer);
  if (l == fMap.end()) return nullptr;
  auto e = l->second.find(id);
  return e == l->second.end() ? nullptr : &e->second;
}

PushEntry PushMap::get(const std::string& id, const std::vector<std::string>& layers, bool* mine, std::string* layer) const {
  if (mine) *mine = false;
  for (auto& l : layers) {
    if (fOn)
      if (const PushEntry* e = own(l, id)) {
        if (mine) *mine = true;
        if (layer) *layer = l;
        return *e;
      }
    PushEntry b = builtIn(l, id);
    if (!b.action.empty()) {
      if (layer) *layer = l;
      return b;
    }
  }
  return {};
}

void PushMap::set(const std::string& layer, const std::string& id, const PushEntry& e) {
  const PushEntry b = builtIn(layer, id);
  if (e.action == b.action && !e.lights) { reset(layer, id); return; }
  fMap[layer][id] = e;
  save();
}

void PushMap::reset(const std::string& layer, const std::string& id) {
  auto l = fMap.find(layer);
  if (l == fMap.end() || !l->second.erase(id)) return;
  save();
}

void PushMap::resetAll() {
  fMap.clear();
  save();
}

int PushMap::count() const {
  int n = 0;
  for (auto& [l, ids] : fMap) n += (int)ids.size();
  return n;
}

std::string PushMap::text() const { return json().dump(true); }

bool PushMap::load(const std::string& text) {
  bool ok = false;
  const Json j = Json::parse(text, &ok);
  if (!ok || j.getNum("v") != 1) return false;
  const auto keep = fMap;
  if (!read(j)) { fMap = keep; return false; }
  save();
  return true;
}

}  // namespace fn::ctl
