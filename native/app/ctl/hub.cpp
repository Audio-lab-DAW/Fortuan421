// Fortuan Native (task NUI stage 12): controller hub, generic MIDI, MIDI learn, the virtual MIDI system (see hub.h).
#include "ctl/hub.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <regex>

#include "ctl/push1.h"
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
  std::string n = port;
  for (const char* tail : {" MIDI In", " MIDI Out", " In", " Out", " Input", " Output"}) {
    const size_t L = std::char_traits<char>::length(tail);
    if (n.size() > L && n.compare(n.size() - L, L, tail) == 0) n.resize(n.size() - L);
  }
  return n;
}

// ---------------------------------------------------------------- generic MIDI (keyboards, knobs)
namespace {
class Generic : public Surface {
 public:
  Generic(Hub& h, std::string dev) : fHub(h), fDev(std::move(dev)) {}
  const char* profile() const override { return "generic"; }
  void attach() override {}
  void detach() override {
    for (auto& [p, t] : fOn) fHub.model().note(t, false, p, 0);
    fOn.clear();
  }
  bool message(const uint8_t* b, size_t n) override {
    if (n < 2 || b[0] >= 0xF0) return false;
    Model& m = fHub.model();
    const int c = b[0] & 0xF0, d1 = b[1], d2 = n > 2 ? b[2] : 0;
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
  Hub& fHub;
  std::string fDev;
  std::vector<std::pair<int, int>> fOn;  // pitch, track
};
}  // namespace

// ---------------------------------------------------------------- hub
Hub::Hub(std::unique_ptr<MidiSystem> midi, Model& model, frame::Prefs* prefs, std::function<double()> clock)
    : fMidi(std::move(midi)), fModel(model), fPrefs(prefs), fClock(std::move(clock)) {
  loadMaps();
  if (fMidi) {
    fMidi->onMessage = [this](const std::string& id, const uint8_t* b, size_t n) { message(id, b, n); };
    fMidi->onPortsChanged = [this] { scan(); };
  }
  scan();
}

Hub::~Hub() {
  for (auto& d : fDevs)
    if (d->s) d->s->detach();  // goodbye: screens cleared, lights dark
  if (fMidi) {
    fMidi->onMessage = nullptr;
    fMidi->onPortsChanged = nullptr;
  }
}

Device* Hub::find(const std::string& name) {
  for (auto& d : fDevs)
    if (d->name == name) return d.get();
  return nullptr;
}

bool Hub::autoOn(const Device& d) const {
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
    }
  }
  fDevs = std::move(next);
  for (auto& d : fDevs)
    if (!d->s && autoOn(*d)) startSurface(*d);
  if (onChanged) onChanged();
  rewake();
}

void Hub::startSurface(Device& d) {
  fMidi->open(d.inId);
  if (!d.outId.empty()) fMidi->open(d.outId);
  const std::string out = d.outId;
  if (isPush1(d.name) && !d.isVirtual) {
    d.s = std::make_unique<Push1>(*this, [this, out](const uint8_t* b, size_t n) {
      if (!out.empty()) fMidi->send(out, b, n);
    });
  } else {
    d.s = std::make_unique<Generic>(*this, d.name);
  }
  d.on = true;
  d.s->attach();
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
  if (on && !d->s) startSurface(*d);
  if (!on && d->s) {
    d->s->detach();
    d->s.reset();
    d->on = false;
    fMidi->close(d->inId);
  }
  if (onChanged) onChanged();
  rewake();
}

void Hub::stopAll() {
  std::vector<std::string> names;
  for (auto& d : fDevs)
    if (d->on) names.push_back(d->name);
  for (auto& n : names) setOn(n, false);
}

Push1* Hub::push() {
  for (auto& d : fDevs)
    if (d->s && std::string(d->s->profile()) == "push1") return static_cast<Push1*>(d->s.get());
  return nullptr;
}

void Hub::message(const std::string& inId, const uint8_t* b, size_t n) {
  for (auto& d : fDevs) {
    if (d->inId != inId || !d->s) continue;
    if (learnInput(d->name, b, n)) return;
    d->s->message(b, n);
    rewake();
    return;
  }
}

void Hub::tick() {
  const double t = now();
  fAsked = -1;
  for (auto& d : fDevs)
    if (d->s) {
      double due = d->s->nextDue();
      if (due >= 0 && due <= t + 0.002) d->s->tick(t);
    }
  rewake();
}

double Hub::nextDue() const {
  double best = -1;
  for (auto& d : fDevs)
    if (d->s) {
      double due = d->s->nextDue();
      if (due >= 0 && (best < 0 || due < best)) best = due;
    }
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
  for (auto& d : fDevs)
    if (d->s) d->s->refresh();
  rewake();
}

// ---------------------------------------------------------------- MIDI learn
void Hub::learn(const std::string& target) {
  fLearn = target;
  if (onChanged) onChanged();
}

void Hub::unmap(const std::string& target) {
  fMaps.erase(std::remove_if(fMaps.begin(), fMaps.end(), [&](const Mapping& m) { return m.target == target; }), fMaps.end());
  saveMaps();
  if (onChanged) onChanged();
}

bool Hub::learnInput(const std::string& dev, const uint8_t* b, size_t n) {
  if (n < 2 || b[0] >= 0xF0) return false;
  const int c = b[0] & 0xF0, ch = b[0] & 15;
  char type = c == 0xB0 ? 'c' : (c == 0x90 || c == 0x80) ? 'n' : c == 0xE0 ? 'p' : 0;
  if (!type) return false;
  const int num = type == 'p' ? 0 : b[1];
  if (!fLearn.empty()) {
    if (type == 'n' && (c == 0x80 || (n > 2 && b[2] == 0))) return true;  // a key's release while learning
    fMaps.erase(std::remove_if(fMaps.begin(), fMaps.end(), [&](const Mapping& m) {
                  return m.target == fLearn || (m.type == type && m.ch == ch && m.num == num && (m.dev == dev || m.dev == "*"));
                }), fMaps.end());
    Mapping m{dev, type, ch, num, fLearn, false};
    fMaps.push_back(m);
    fLearn.clear();
    saveMaps();
    if (onChanged) onChanged();
    return true;
  }
  for (auto& m : fMaps) {
    if (m.type != type || m.ch != ch || m.num != num || (m.dev != "*" && m.dev != dev)) continue;
    double v;
    if (type == 'p') v = ((b[2] << 7) | b[1]) / 16383.0;
    else if (type == 'n') {
      if (c == 0x80 || b[2] == 0) return true;
      CParam p = fModel.param(m.target);
      v = p.norm > 0.5 ? 0 : 1;  // a pad or key toggles
    } else if (m.relative) {
      const int raw = b[2], dl = raw < 64 ? raw : raw - 128;
      v = std::clamp(fModel.param(m.target).norm + dl / 127.0, 0.0, 1.0);
    } else {
      v = b[2] / 127.0;
    }
    fModel.setParam(m.target, v);
    return true;
  }
  return false;
}

void Hub::saveMaps() {
  if (!fPrefs) return;
  frame::Json a = frame::Json::array();
  for (auto& m : fMaps) {
    frame::Json j = frame::Json::object();
    j.set("dev", m.dev).set("type", std::string(1, m.type)).set("ch", m.ch).set("num", m.num).set("target", m.target);
    if (m.relative) j.set("rel", true);
    a.push(j);
  }
  fPrefs->set("midi.maps", a);
}

void Hub::loadMaps() {
  if (!fPrefs) return;
  frame::Json a = fPrefs->get("midi.maps");
  for (auto& j : a.a) {
    Mapping m;
    m.dev = j.get("dev", "*");
    const std::string t = j.get("type", "c");
    m.type = t.empty() ? 'c' : t[0];
    m.ch = (int)j.getNum("ch");
    m.num = (int)j.getNum("num");
    m.target = j.get("target");
    if (auto* r = j.find("rel")) m.relative = r->boolean();
    if (!m.target.empty()) fMaps.push_back(m);
  }
}

std::string Hub::status() const {
  if (!fMidi) return "MIDI is not available on this system yet";
  if (!fMidi->error().empty()) return fMidi->name() + " could not start: " + fMidi->error();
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
  sent.push_back({outId, std::vector<uint8_t>(b, b + n)});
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
