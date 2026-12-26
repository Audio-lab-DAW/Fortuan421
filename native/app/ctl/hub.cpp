// Fortuan Native (task NUI stage 12): controller hub, generic MIDI, MIDI learn, the virtual MIDI system (see hub.h).
#include "ctl/hub.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <regex>

#include "ctl/grid.h"
#include "ctl/mackie.h"
#include "ctl/push1.h"
#include "ctl/push_map.h"
#include "frame/store.h"

namespace fn::ctl {

// ---------------------------------------------------------------- port names
static std::string lower(std::string s) {
  for (auto& c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}

bool isPush1(const std::string& portName) {
  const std::string n = lower(portName);
  if (n.find("ableton push") == std::string::npos && n.rfind("push", 0) != 0) return false;
  if (std::regex_search(n, std::regex("push\\s*[23]\\b"))) return false;
  if (n.find("user") != std::string::npos) return false;
  if (std::regex_search(n, std::regex("^midiin\\d"))) return false;
  return n.find("push") != std::string::npos;
}

bool isVirtualPort(const MidiPort& p) {
  if (p.isVirtual) return true;
  const std::string n = lower(p.name), m = lower(p.maker);
  if (m.find("apple") != std::string::npos) return true;  // IAC, Network Session
  for (const char* k : {"iac", "network session", "loopmidi", "to cubase", "fortuan", "virtual", "midi through", "bus "})
    if (n.find(k) != std::string::npos) return true;
  return false;
}

// a device's name: the port name without "Live Port"/"MIDI In"/"Out" endings, so the input and output pair up
static std::string devName(const std::string& port) {
  // Windows numbers a box's further ports: "MIDIIN2 (LPX MIDI)" and "MIDIOUT2 (LPX MIDI)" are one device
  std::string n = std::regex_replace(port, std::regex("^MIDIOUT(\\d+)", std::regex::icase), "MIDIIN$1");
  for (const char* tail : {" MIDI In", " MIDI Out", " In", " Out", " Input", " Output"}) {
    const size_t L = std::char_traits<char>::length(tail);
    if (n.size() > L && n.compare(n.size() - L, L, tail) == 0) n.resize(n.size() - L);
  }
  return n;
}

// ---------------------------------------------------------------- generic MIDI (keyboards, knobs)
// MPE (MIDI Polyphonic Expression): every finger has a channel of its own, so its pitch bend and its pressure move one note.
// Channel 1 (or 16, when the controller says so) is the master: what comes there is for all fingers.
namespace {
struct Finger {
  int pitch = -1;           // the note it holds
  std::vector<int> tracks;  // where it plays
  float bend = 0, press = 0, sentBend = 0, sentPress = -1, slide = .5f, sentSlide = -1;
  bool presses = false, slides = false;  // this channel sends pressure, its place on the pad
};
class Generic : public Surface {
 public:
  Generic(Hub& h, std::string dev) : fHub(h), fDev(std::move(dev)) {}
  const char* profile() const override { return "generic"; }
  void attach() override {}
  void detach() override {
    for (auto& [p, t] : fOn) fHub.model().note(t, false, p, 0);
    fOn.clear();
    letGo();
  }
  void refresh() override {  // another track, another song, or the switch in Settings
    const bool on = fHub.mpe();
    if (!on) letGo();
    if (on) fHub.model().mpeTracks(targets());
    else if (fMpe) fHub.model().mpeTracks({});
    fMpe = on;
  }
  bool message(const uint8_t* b, size_t n) override {
    Model& m = fHub.model();
    if (n >= 6 && b[0] == 0xF0 && b[1] == 0x7F && b[3] == 6) {  // a keyboard's transport buttons (MIDI Machine Control)
      const int k = b[4];
      if (k == 1) fHub.follow().command("stop");
      else if (k == 2 || k == 3) m.play();
      else if (k == 9) m.stop();
      else if (k == 6) m.record();
      return true;
    }
    if (n < 2 || b[0] >= 0xF0) return false;
    const int c = b[0] & 0xF0, d1 = b[1], d2 = n > 2 ? b[2] : 0;
    if (setup(b[0] & 15, c, d1, d2)) return true;
    if (fHub.mpe() && ((b[0] & 15) != fMaster || c == 0xE0) && finger(b[0] & 15, c, d1, d2)) return true;
    if ((c == 0xA0 || c == 0xD0) && !fHub.pressure()) return true;
    auto tracks = targets();
    if (c == 0x90 && d2 > 0) {
      for (int t : tracks) m.note(t, true, d1, d2 / 127.f);
      if (!tracks.empty()) fOn.emplace_back(d1, tracks[0]);
      return true;
    }
    if (c == 0x80 || c == 0x90) {
      for (auto it = fOn.begin(); it != fOn.end();)
        if (it->first == d1) { m.note(it->second, false, d1, 0); it = fOn.erase(it); } else ++it;
      return true;
    }
    if (c == 0xE0) { for (int t : tracks) m.bend(t, (((d2 << 7) | d1) - 8192) / 8192.f); return true; }
    if (c == 0xB0) { for (int t : tracks) m.cc(t, d1, d2 / 127.f); return true; }
    if (c == 0xA0) { for (int t : tracks) m.pressure(t, d1, d2 / 127.f); return true; }
    if (c == 0xD0) { for (int t : tracks) m.pressure(t, -1, d1 / 127.f); return true; }
    return false;
  }

 private:
  std::vector<int> targets() {  // armed instrument tracks, else the selected one
    Model& m = fHub.model();
    std::vector<int> r;
    auto ts = m.tracks();
    for (int i = 0; i < (int)ts.size(); i++)
      if (ts[i].arm && ts[i].inst) r.push_back(i);
    if (r.empty()) {
      int s = m.selectedTrack();
      if (s >= 0 && s < (int)ts.size() && ts[s].inst) r.push_back(s);
    }
    return r;
  }
  // the controller's own setup: how far a bend goes, and which channels are its fingers (true = nothing else is to do)
  bool setup(int ch, int c, int num, int v) {
    if (c != 0xB0) return false;
    if (num == 101 || num == 100) { (num == 101 ? fRpnHi : fRpnLo)[ch] = v; return fHub.mpe(); }
    if (num != 6 || fRpnHi[ch] != 0) return false;
    if (fRpnLo[ch] == 0) (ch == fMaster ? fMasterRange : fRange) = (float)std::clamp(v, 0, 96);  // semitones
    else if (fRpnLo[ch] == 6 && (ch == 0 || ch == 15) && v > 0) {
      fMaster = ch;
      fRange = 48;
      fMasterRange = 2;
      if (!fHub.mpe() && !fTold && fHub.say) {
        fTold = true;
        fHub.say(fDev + " can bend every finger by itself. Turn on MPE Input in Settings › Record and MIDI to use it.");
      }
    } else return false;
    return fHub.mpe();
  }
  bool finger(int ch, int c, int d1, int d2) {
    Finger& f = fFingers[ch];
    if (c == 0xE0) {
      const float v = (float)(((d2 << 7) | d1) - 8192) / 8192.f;
      if (ch == fMaster) {  // the whole hand; what is played on the master channel itself bends as on any keyboard
        fMasterBend = v * fMasterRange;
        for (int i = 0; i < 16; ++i) sendBend(i);
        return false;
      }
      f.bend = v * fRange;
      sendBend(ch);
      return true;
    }
    if (c == 0x90 && d2 > 0) {
      end(ch);
      f.pitch = d1;
      f.tracks = targets();
      fHub.model().mpeTracks(f.tracks);
      for (int t : f.tracks) fHub.model().mpe(t, "on", ch, d1, d2 / 127.f);
      f.sentBend = 0;
      f.sentPress = f.sentSlide = -1;
      sendBend(ch);  // a controller says where the finger is before the note starts
      if (f.slides) sendSlide(ch);
      if (f.presses) sendPress(ch);
      return true;
    }
    if (c == 0x80 || c == 0x90) { if (f.pitch == d1) end(ch); return true; }
    if (c == 0xD0 || c == 0xA0) {
      if (c == 0xA0 && d1 != f.pitch) return true;
      f.press = (c == 0xD0 ? d1 : d2) / 127.f;
      f.presses = true;
      sendPress(ch);
      return true;
    }
    if (c == 0xB0 && d1 == 74) {  // how high on the pad the finger is: 64 is the middle, exactly
      f.slide = d2 <= 64 ? d2 / 128.f : .5f + (d2 - 64) / 126.f;
      f.slides = true;
      sendSlide(ch);
      return true;
    }
    return c == 0xB0 && d1 == 38;
  }
  void sendBend(int ch) {
    Finger& f = fFingers[ch];
    const float st = std::clamp(f.bend + fMasterBend, -48.f, 48.f);
    if (f.pitch < 0 || std::fabs(st - f.sentBend) < 0.004f) return;
    f.sentBend = st;
    for (int t : f.tracks) fHub.model().mpe(t, "bend", ch, f.pitch, st);
  }
  void sendSlide(int ch) {
    Finger& f = fFingers[ch];
    if (f.pitch < 0 || f.slide == f.sentSlide) return;
    f.sentSlide = f.slide;
    for (int t : f.tracks) fHub.model().mpe(t, "slide", ch, f.pitch, f.slide);
  }
  void sendPress(int ch) {
    Finger& f = fFingers[ch];
    if (f.pitch < 0 || !fHub.pressure() || f.press == f.sentPress) return;
    f.sentPress = f.press;
    // the engine makes loudness of it (squared, down to silence): a light finger stays audible, 14 dB under a firm one
    for (int t : f.tracks) fHub.model().mpe(t, "press", ch, f.pitch, 0.45f + 0.55f * f.press);
  }
  void end(int ch) {
    Finger& f = fFingers[ch];
    if (f.pitch < 0) return;
    for (int t : f.tracks) fHub.model().mpe(t, "off", ch, f.pitch, 0);
    f.pitch = -1;
    f.tracks.clear();
  }
  void letGo() { for (int i = 0; i < 16; ++i) end(i); }

  Hub& fHub;
  std::string fDev;
  std::vector<std::pair<int, int>> fOn;  // pitch, track
  Finger fFingers[16];
  int fMaster = 0, fRpnHi[16] = {}, fRpnLo[16] = {};
  float fRange = 48, fMasterRange = 2, fMasterBend = 0;  // semitones
  bool fMpe = false, fTold = false;
};
}  // namespace

// ---------------------------------------------------------------- hub
Hub::Hub(std::unique_ptr<MidiSystem> midi, Model& model, frame::Prefs* prefs, std::function<double()> clock)
    : fMidi(std::move(midi)), fModel(model), fPrefs(prefs), fClock(std::move(clock)), fMaps(model, prefs), fFollow(model), fTemplates(fMaps, prefs) {
  fStopped = fPrefs && fPrefs->get("midi.stopAll").boolean();
  fMaps.onChanged = [this] {
    changed();
    appChangedSoon();
  };
  fPushMap = std::make_unique<PushMap>(prefs);
  fPushMap->onChange = [this] {
    if (Push1* p = push()) p->refresh();
    changed();
  };
  fFollow.say = fTemplates.say = [this](const std::string& t) { tell(t); };
  fTemplates.onChanged = [this] { changed(); };
  fMaps.resolve = [this](const std::string& t) { return fFollow.resolve(t); };
  fMaps.command = [this](const std::string& c) { fFollow.command(c); };
  fMaps.pad = [this](const std::string& dev, int ch, int num, int pad, int raw) { return templatePad(dev, ch, num, pad, raw); };
  fMaps.say = [this](const std::string& t) { tell(t); };
  setMidi(std::move(fMidi));
}

void Hub::setMidi(std::unique_ptr<MidiSystem> m) {
  for (auto& d : fDevs)
    if (d->s) d->s->detach();
  fDevs.clear();
  fMidi = std::move(m);
  if (fMidi) {
    fMidi->onMessage = [this](const std::string& id, const uint8_t* b, size_t n) { message(id, b, n); };
    fMidi->onPortsChanged = [this] { scan(); };
  }
  scan();
}

Hub::~Hub() {
  if (fPractice) fPractice->detach();
  for (auto& d : fDevs)
    if (d->s) d->s->detach();  // goodbye: screens cleared, lights dark
  if (fMidi) {
    fMidi->onMessage = nullptr;
    fMidi->onPortsChanged = nullptr;
  }
}

bool Hub::mpe() const { return fPrefs && fPrefs->get("midi.mpe").boolean(); }
bool Hub::pressure() const { return !fPrefs || fPrefs->get("midi.pressure").boolean(true); }

Device* Hub::find(const std::string& name) {
  for (auto& d : fDevs)
    if (d->name == name) return d.get();
  return nullptr;
}

bool Hub::autoOn(const Device& d) const {
  if (fStopped || !d.halt.empty()) return false;
  if (fPrefs) {
    frame::Json sw = fPrefs->get("midi.devices");
    if (auto* j = sw.find(d.name)) return j->boolean();
    if (isPush1(d.name) && !fPrefs->get("midi.push1").boolean(true)) return false;
  }
  return !d.isVirtual;  // every hardware controller is plug-and-play; virtual ports only when the user says so
}

void Hub::scan() {
  if (!fMidi) return;
  auto ports = fMidi->ports();
  std::vector<std::unique_ptr<Device>> next;
  for (auto& p : ports) {
    if (!p.input) continue;
    auto d = std::make_unique<Device>();
    d->name = devName(p.name);
    d->inId = p.id;
    d->isVirtual = isVirtualPort(p);
    for (auto& o : ports)
      if (!o.input && devName(o.name) == d->name) d->outId = o.id;
    next.push_back(std::move(d));
  }
  // keep devices that are still there (their state), start the new ones, say goodbye to the gone ones
  for (auto& old : fDevs) {
    auto it = std::find_if(next.begin(), next.end(), [&](auto& n) { return n->inId == old->inId; });
    if (it == next.end()) {
      if (old->s) old->s->detach();
      fMidi->close(old->inId);
    } else {
      (*it)->on = old->on;
      (*it)->s = std::move(old->s);
      (*it)->halt = old->halt;
      (*it)->startedOut = old->startedOut;
      (*it)->startedAs = old->startedAs;
      (*it)->again = old->again;
    }
  }
  fDevs = std::move(next);
  for (auto& d : fDevs) {
    // a box that has just been switched on shows its ports one by one: the input first, its name or its output a moment
    // later. What was started on half of it starts again with the whole.
    if (d->s && (d->startedOut != d->outId || kindOf(*d) != d->startedAs)) stopSurface(*d);
    if (!d->s && autoOn(*d)) startSurface(*d);
  }
  if (log) {
    std::string l = !fMidi->error().empty() ? fMidi->error() : fDevs.empty() ? "no MIDI devices" : "";
    for (auto& d : fDevs)
      l += (l.empty() ? "" : "; ") + d->name + (d->outId.empty() ? " (no output)" : "") + ": " +
           (d->s ? d->s->profile() : !d->halt.empty() ? "stopped, " + d->halt : fStopped ? "all stopped" : d->isVirtual ? "off, software" : "off");
    if (l != fLogged) log(fLogged = l);
  }
  changed();
  rewake();
}

void Hub::startSurface(Device& d) {
  fMidi->open(d.inId);
  if (!d.outId.empty()) fMidi->open(d.outId);
  const std::string out = d.outId;
  const auto toDevice = [this, out](const uint8_t* b, size_t n) { send(out, b, n); };
  const std::string kind = kindOf(d);
  if (kind == "push1") {
    if (fPractice) { fPractice->detach(); fPractice.reset(); }  // the real one is here
    d.s = std::make_unique<Push1>(*this, toDevice);
  } else if (kind == "mcu" || kind == "hui") {
    d.s = std::make_unique<Mackie>(*this, d.name, kind == "hui", toDevice);
  } else if (kind != "generic") {
    d.s = std::make_unique<Grid>(*this, kind, toDevice);
  } else {
    d.s = std::make_unique<Generic>(*this, d.name);
    fTemplates.greet(d.name);
    const std::string looks = looksLike(d.name);
    if (!looks.empty() && worksAs(d.name).empty() && fHinted.insert(d.name).second)
      tell(d.name + " looks like " + (looks == "mcu" ? "a Mackie Control" : looks == "hui" ? "a HUI" : "a Launchpad or APC") +
           ". To let it control Fortuan, open Controllers and turn on Control surface.");
  }
  d.on = true;
  d.startedOut = d.outId;
  d.startedAs = kind;
  d.s->attach();
  // a Push still shows its own start picture when its ports appear, and forgets what it was sent: say it again
  d.again.clear();
  if (d.s->saysAgain()) d.again = {now() + 1, now() + 3, now() + 6};
  if (std::string(d.s->profile()) == "generic") d.s->refresh();
}

void Hub::setOn(const std::string& name, bool on) {
  Device* d = find(name);
  if (!d) return;
  if (fPrefs) {
    frame::Json sw = fPrefs->get("midi.devices");
    if (sw.type != frame::Json::Obj) sw = frame::Json::object();
    sw.set(name, on);
    fPrefs->set("midi.devices", sw);
  }
  d->halt.clear();
  d->count = d->echoes = 0;
  if (on && fStopped) { stopAll(false); return; }  // the switch says "use it": that starts the controllers again
  if (on && !d->s) startSurface(*d);
  if (!on) stopSurface(*d);
  changed();
  rewake();
}

void Hub::stopSurface(Device& d) {
  if (d.s) {
    for (auto it = fPads.begin(); it != fPads.end();)  // template pads still held on it
      if (it->first.rfind(d.name + ":", 0) == 0) { fModel.note(it->second.first, false, it->second.second, 0); it = fPads.erase(it); }
      else ++it;
    d.s->detach();
    d.s.reset();
  }
  d.on = false;
  d.again.clear();
  fMidi->close(d.inId);
}

void Hub::stopAll(bool stop) {
  fStopped = stop;
  if (fPrefs) fPrefs->set("midi.stopAll", stop);
  if (stop) {
    for (auto& d : fDevs)
      if (d->s) stopSurface(*d);
  } else {
    for (auto& d : fDevs) d->halt.clear();
    scan();
  }
  changed();
  rewake();
}

void Hub::tell(const std::string& t) {
  if (say) say(t);
  else fLater.push_back(t);
}

std::string Hub::worksAs(const std::string& name) const {
  const frame::Json as = fPrefs ? fPrefs->get("midi.worksAs") : frame::Json();
  return as.get(name);
}
std::string Hub::looksLike(const std::string& name) const {
  const std::string m = mackieByName(name);
  if (!m.empty()) return m;
  const std::string g = Grid::byName(name);
  if (g.rfind("lp", 0) == 0 && name.rfind("MIDIIN", 0) != 0)  // Windows: a Launchpad's second port is the one that takes orders
    for (auto& d : fDevs)
      if (d->name.rfind("MIDIIN", 0) == 0 && Grid::byName(d->name) == g) return {};
  return g;
}
std::string Hub::kindOf(const Device& d) const {
  const std::string as = worksAs(d.name);
  if (!as.empty()) return as;
  if (isPush1(d.name) && !d.isVirtual) return "push1";
  const std::string looks = looksLike(d.name);
  return !looks.empty() && surface(d.name) ? looks : "generic";
}
int Hub::surfaces(const std::string& profile) const {
  int n = 0;
  for (auto& d : fDevs) n += d->s && profile == d->s->profile();
  return n;
}
void Hub::restart(const std::string& name) {
  Device* d = find(name);
  if (!d || !d->s) return;
  stopSurface(*d);
  startSurface(*d);
}
void Hub::setWorksAs(const std::string& name, const std::string& kind) {
  if (!fPrefs || worksAs(name) == kind) return;
  const frame::Json was = fPrefs->get("midi.worksAs");
  frame::Json as = frame::Json::object();
  for (auto& [k, v] : was.o)
    if (k != name) as.set(k, v);
  if (!kind.empty()) as.set(name, kind);
  fPrefs->set("midi.worksAs", as);
  restart(name);
  changed();
  rewake();
}

bool Hub::surface(const std::string& name) const {
  if (!fPrefs) return false;
  const std::string as = worksAs(name);
  if (!as.empty() && as != "generic") return true;
  const frame::Json sw = fPrefs->get("midi.surfaces");
  const frame::Json* j = sw.find(name);
  return j && j->boolean();
}
void Hub::setSurface(const std::string& name, bool on) {
  if (!fPrefs) return;
  frame::Json sw = fPrefs->get("midi.surfaces");
  if (sw.type != frame::Json::Obj) sw = frame::Json::object();
  sw.set(name, on);
  fPrefs->set("midi.surfaces", sw);
  if (Device* d = find(name); d && d->s && kindOf(*d) != d->s->profile() && !(std::string(d->s->profile()) == "grid" && on)) restart(name);
  fMaps.resend(name);
  changed();
  appChangedSoon();
}

// ---------------------------------------------------------------- what goes out, and the guard against loops
static uint32_t shortKey(const uint8_t* b, size_t n) {
  return (uint32_t)b[0] << 16 | (uint32_t)(n > 1 ? b[1] : 0) << 8 | (n > 2 ? b[2] : 0);
}

void Hub::send(const std::string& outId, const uint8_t* b, size_t n) {
  if (outId.empty() || !fMidi) return;
  const double t = now();  // before it goes out: an echo can be back before send() returns
  fMidi->send(outId, b, n);
  if (onMidi)
    for (auto& d : fDevs)  // the lights and the screen of a pad controller are its picture, not music that goes out
      if (d->outId == outId && d->s && std::string(d->s->profile()) != "push1" && std::string(d->s->profile()) != "grid") onMidi(true);
  if (n < 1 || n > 3) return;
  if (fEcho.size() > 4096) {
    for (auto it = fEcho.begin(); it != fEcho.end();) it = t - it->second > 1 ? fEcho.erase(it) : std::next(it);
    if (fEcho.size() > 4096) fEcho.clear();
  }
  fEcho[shortKey(b, n)] = t;
}

// A device whose output comes back into its input (a cable, a virtual port) would play its own lights: what we sent and
// read back within 50 ms is dropped (by when it came in: the UI thread may have been busy since), and a device that keeps
// doing it, or floods us, is stopped with a line to the user.
bool Hub::guard(Device& d, const uint8_t* b, size_t n) {
  const double t = now();
  if (t - d.t0 > 1) { d.t0 = t; d.count = d.echoes = 0; }
  ++d.count;
  const int c = n ? b[0] & 0xF0 : 0;
  const std::string profile = d.s->profile();
  // never dropped: a note-off (a lost one is a stuck note), and a motor fader (the hand may put it where it was just sent)
  const bool off = n == 3 && (c == 0x80 || (c == 0x90 && b[2] == 0) || (c == 0xE0 && profile == "mcu") ||
                              (c == 0xB0 && profile == "hui" && (b[1] < 8 || (b[1] >= 0x20 && b[1] < 0x28))));
  double ago = 10;
  if (!off && n >= 1 && n <= 3)
    if (auto it = fEcho.find(shortKey(b, n)); it != fEcho.end()) {
      const double d1 = t - midiEventAge() - it->second;
      if (d1 > -0.005) ago = std::max(0.0, d1);  // earlier than that: it came in before we sent it, so it is no echo
    }
  // 127 and 0 are what a Push button sends, and also what a glowing light is stepped through: a finger, unless other
  // lights came back in this second too
  const bool finger = c == 0xB0 && n == 3 && (b[2] == 127 || b[2] == 0) && profile == "push1" && !d.echoes;
  if (ago <= 1 && !finger) ++d.echoes;
  // ten fingers that bend and press send thousands of messages a second
  const bool flood = d.count > (mpe() && profile == "generic" ? 12000 : 1500), loop = d.echoes >= 24 && d.echoes >= d.count * 0.6;
  if (flood || loop) {
    stopSurface(d);
    d.halt = flood ? "flood" : "loop";
    tell(flood ? "Fortuan stopped listening to " + d.name + ": it sends far too many messages. Turn it on again in Controllers."
          : "Fortuan stopped listening to " + d.name + ": what it sends there comes straight back (a MIDI loop). Turn it on again in Controllers.");
    changed();
    return true;
  }
  // a Push button only sends 127 or 0: any other value that equals a light we sent is that light, however late
  const bool light = ago <= 1 && c == 0xB0 && b[2] != 0 && b[2] != 127 && b[1] >= 20 && (b[1] < 71 || b[1] > 79) && b[1] != 14 && b[1] != 15 &&
                     profile == "push1";
  return (ago <= 0.05 && !finger) || light;
}

void Hub::practise(bool on) {
  if (on == practising()) return;
  if (on) {
    if (push()) return;
    fPractice = std::make_unique<Push1>(*this, [](const uint8_t*, size_t) {});
    fPractice->attach();
  } else {
    fPractice->detach();
    fPractice.reset();
  }
  changed();
  rewake();
}

Push1* Hub::push() {
  for (auto& d : fDevs)
    if (d->s && std::string(d->s->profile()) == "push1") return static_cast<Push1*>(d->s.get());
  return fPractice.get();
}

Grid* Hub::grid() {
  for (auto& d : fDevs)
    if (d->s && std::string(d->s->profile()) == "grid") return static_cast<Grid*>(d->s.get());
  return nullptr;
}

void Hub::message(const std::string& inId, const uint8_t* b, size_t n) {
  for (auto& d : fDevs) {
    if (d->inId != inId || !d->s) continue;
    if (guard(*d, b, n)) return;
    if (n >= 2 && b[0] < 0xF0) {
      const int c = b[0] & 0xF0, d2 = n > 2 ? b[2] : 0;
      const char type = c == 0xB0 ? 'c' : c == 0xE0 ? 'p' : c == 0x90 || c == 0x80 ? 'n' : 'a';
      last = {d->name, type, b[0] & 15, c == 0xE0 ? 0 : b[1], c == 0xE0 ? (d2 << 7) | b[1] : d2};
      if (onActivity) onActivity();
      if (onMidi) onMidi(false);
      // the touch notes of a Push knob say nothing to MIDI learn: the turn does
      // (nor a motor fader's, nor how a HUI numbers its buttons)
      const std::string profile = d->s->profile();
      const bool touch = (type == 'n' && ((b[1] < 36 && profile == "push1") || (b[1] >= 104 && profile == "mcu") || profile == "hui")) ||
                         (type == 'c' && profile == "hui" && (b[1] == 0x0F || b[1] == 0x2F));
      const bool done = fMaps.learnOn() && type == 'c' && profile == "push1" && b[1] == p1::User;  // the button that ends MIDI learn
      if (!touch && !done && learnInput(d->name, b, n)) return;
    }
    d->s->message(b, n);
    rewake();
    return;
  }
}

void Hub::tick() {
  const double t = now();
  fAsked = -1;
  if (say && !fLater.empty()) {
    for (auto& l : fLater) say(l);
    fLater.clear();
  }
  if (fStale >= 0) {
    fStale = -1;
    fMaps.songChanged();
    for (auto& d : fDevs)
      if (d->s) d->s->refresh();
    if (fPractice) fPractice->refresh();
    paintApp();
    if (fFbDue < 0) fFbDue = t;
  }
  if (fFbDue >= 0 && fFbDue <= t + 0.002) feedback(t);
  for (auto& d : fDevs)
    if (d->s) {
      if (!d->again.empty() && d->again.front() <= t + 0.002) {
        d->again.erase(d->again.begin());
        d->s->sayAgain();
      }
      double due = d->s->nextDue();
      if (due >= 0 && due <= t + 0.002) d->s->tick(t);
    }
  if (fPractice)
    if (const double due = fPractice->nextDue(); due >= 0 && due <= t + 0.002) fPractice->tick(t);
  rewake();
}

// The values of mapped controls go back to control surfaces: at most 30 times a second, only what changed. Lanes and
// modulators move them without a song change, so while playing it looks again 15 times a second (only then).
void Hub::feedback(double t) {
  fFbDue = -1;
  auto wants = [this](const std::string& dev) { return surface(dev); };
  if (fMaps.all().empty() || !fMaps.wantsFeedback(wants)) return;
  if (fFbAt >= 0 && t - fFbAt < 0.033 && t >= fFbAt) { fFbDue = fFbAt + 0.033; return; }
  fFbAt = t;
  for (auto& o : fMaps.feedback(wants))
    for (auto& d : fDevs)
      if (d->s && d->name == o.dev) send(d->outId, o.bytes.data(), o.bytes.size());
  if (fModel.playing()) fFbDue = t + 0.066;
}

double Hub::nextDue() const {
  double best = fStale;
  if (say && !fLater.empty()) return now();
  if (fFbDue >= 0 && (best < 0 || fFbDue < best)) best = fFbDue;
  for (auto& d : fDevs)
    if (d->s) {
      double due = d->s->nextDue();
      if (due >= 0 && (best < 0 || due < best)) best = due;
      if (!d->again.empty() && (best < 0 || d->again.front() < best)) best = d->again.front();
    }
  if (fPractice)
    if (const double due = fPractice->nextDue(); due >= 0 && (best < 0 || due < best)) best = due;
  return best;
}

void Hub::rewake() {
  const double due = nextDue();
  if (due < 0 || !wakeAt) return;
  if (fAsked >= 0 && std::fabs(fAsked - due) < 0.0005) return;
  fAsked = due;
  wakeAt(due);
}

void Hub::appChanged() {
  fMaps.songChanged();
  if (fFbDue < 0) fFbDue = now();
  for (auto& d : fDevs)
    if (d->s) d->s->refresh();
  paintApp();
  rewake();
}

void Hub::appChangedSoon() {
  if (fStale >= 0) return;
  bool any = false;
  for (auto& d : fDevs) any |= d->s != nullptr;
  if (!any) return;
  fStale = now();
  rewake();
}

// ---------------------------------------------------------------- MIDI learn
bool Hub::learnInput(const std::string& dev, const uint8_t* b, size_t n) {
  if (n < 2 || b[0] >= 0xF0) return false;
  const int c = b[0] & 0xF0, d2 = n > 2 ? b[2] : 0;
  const char type = c == 0xB0 ? 'c' : (c == 0x90 || c == 0x80) ? 'n' : c == 0xE0 ? 'p' : 0;
  if (!type) return false;
  const int ch = b[0] & 15, num = type == 'p' ? 0 : b[1], raw = type == 'p' ? (d2 << 7) | b[1] : c == 0x80 ? 0 : d2;
  if (!fMaps.learnOn() && fMaps.relearning().empty() && fTemplates.input(dev, type, ch, num, raw)) return true;
  return fMaps.input(dev, type, ch, num, raw);
}

// A template's pad plays the drum kit: the armed one, else the selected track when it is one
bool Hub::templatePad(const std::string& dev, int ch, int num, int pad, int raw) {
  const std::string key = dev + ":" + std::to_string(ch) + ":" + std::to_string(num);
  auto held = fPads.find(key);
  if (raw == 0) {
    if (held == fPads.end()) return false;
    fModel.note(held->second.first, false, held->second.second, 0);
    fPads.erase(held);
    return true;
  }
  const auto ts = fModel.tracks();
  int t = -1;
  for (int i = 0; i < (int)ts.size(); ++i)
    if (ts[i].arm && ts[i].drum) t = i;
  const int s = fModel.selectedTrack();
  if (t < 0 && s >= 0 && s < (int)ts.size() && ts[s].drum) t = s;
  if (t < 0) return false;
  if (held != fPads.end()) fModel.note(held->second.first, false, held->second.second, 0);
  fPads[key] = {t, 36 + pad};
  fModel.note(t, true, 36 + pad, raw / 127.f);
  return true;
}

std::string Hub::status() const {
  if (!fMidi) return "MIDI is not available on this system yet";
  if (!fMidi->error().empty()) return fMidi->name() + " could not start: " + fMidi->error();
  if (fStopped) return "All controllers are stopped: Fortuan ignores MIDI controllers and sends them nothing.";
  int on = 0;
  bool push = false;
  for (auto& d : fDevs) {
    on += d->on;
    push |= d->s && std::string(d->s->profile()) == "push1";
  }
  return fMidi->name() + ": " + std::to_string(fDevs.size()) + " device" + (fDevs.size() == 1 ? "" : "s") + ", " +
         std::to_string(on) + " on" + (push ? ", Push 1 connected" : "");
}

// ---------------------------------------------------------------- virtual MIDI
bool VirtualMidi::open(const std::string& id) {
  if (!isOpen(id)) fOpen.push_back(id);
  return true;
}
void VirtualMidi::close(const std::string& id) { fOpen.erase(std::remove(fOpen.begin(), fOpen.end(), id), fOpen.end()); }
bool VirtualMidi::isOpen(const std::string& id) const { return std::find(fOpen.begin(), fOpen.end(), id) != fOpen.end(); }
bool VirtualMidi::send(const std::string& outId, const uint8_t* b, size_t n) {
  if (!isOpen(outId)) return false;
  sent.push_back({outId, std::vector<uint8_t>(b, b + n), midiNowNs()});
  return true;
}
void VirtualMidi::plug(MidiPort in, MidiPort out) {
  in.input = true;
  fPorts.push_back(in);
  if (!out.id.empty()) {
    out.input = false;
    fPorts.push_back(out);
  }
  if (onPortsChanged) onPortsChanged();
}
void VirtualMidi::unplug(const std::string& name) {
  fPorts.erase(std::remove_if(fPorts.begin(), fPorts.end(), [&](const MidiPort& p) { return devName(p.name) == name; }),
               fPorts.end());
  if (onPortsChanged) onPortsChanged();
}
void VirtualMidi::inject(const std::string& inId, std::vector<uint8_t> msg) {
  if (!isOpen(inId)) return;
  if (isSyncMessage(msg.data(), msg.size())) {
    if (onSync) onSync(inId, msg.data(), msg.size());
  } else if (onMessage) {
    onMessage(inId, msg.data(), msg.size());
  }
}

}  // namespace fn::ctl
