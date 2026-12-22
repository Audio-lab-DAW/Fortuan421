// Fortuan Native (task NUI stage 12): Core MIDI for ctl::MidiSystem. Core MIDI reads on its own thread; each complete
// message is posted to the main queue, so the app handles it on the UI thread at once (no frame wait, no lock in the app).
// Hot-plug: the client's notify proc posts "ports changed". A device without an entity (IAC, Network Session, another
// app's port) counts as virtual and is never turned on by itself.
#include <CoreMIDI/CoreMIDI.h>
#include <dispatch/dispatch.h>

#include <map>
#include <memory>
#include <mutex>

#include "ctl/midi.h"

#pragma clang diagnostic ignored "-Wdeprecated-declarations"  // MIDIInputPortCreate / MIDISend: still the simplest path

namespace fn::ctl {
namespace {

std::string cfStr(CFStringRef s) {
  if (!s) return {};
  char buf[512];
  if (!CFStringGetCString(s, buf, sizeof buf, kCFStringEncodingUTF8)) return {};
  return buf;
}
std::string prop(MIDIObjectRef o, CFStringRef key) {
  CFStringRef s = nullptr;
  if (MIDIObjectGetStringProperty(o, key, &s) != noErr || !s) return {};
  std::string r = cfStr(s);
  CFRelease(s);
  return r;
}

class CoreMidi;

// lives as long as any post is in flight: the system may go away first
struct Shared {
  CoreMidi* sys = nullptr;
};

struct Post {
  std::shared_ptr<Shared> sh;
  std::string id;
  std::vector<uint8_t> b;
  bool ports = false;
  int64_t at = midiNowNs();
};

// one input: turns Core MIDI packets into whole messages (running status, SysEx over several packets)
struct InState {
  std::string id;
  std::shared_ptr<Shared> sh;
  uint8_t status = 0;
  std::vector<uint8_t> cur, sx;
  bool inSx = false;
};

class CoreMidi : public MidiSystem {
 public:
  CoreMidi() : fSh(std::make_shared<Shared>()) {
    fSh->sys = this;
    auto* ctx = new std::shared_ptr<Shared>(fSh);  // the notify proc's context (kept for the client's life)
    fErr = MIDIClientCreate(CFSTR("Fortuan Native"), &CoreMidi::notify, ctx, &fClient);
    if (fErr == noErr) fErr = MIDIInputPortCreate(fClient, CFSTR("in"), &CoreMidi::read, nullptr, &fIn);
    if (fErr == noErr) fErr = MIDIOutputPortCreate(fClient, CFSTR("out"), &fOut);
  }
  ~CoreMidi() override {
    fSh->sys = nullptr;
    for (auto& [id, src] : fOpenIn) MIDIPortDisconnectSource(fIn, src.first);
    if (fClient) MIDIClientDispose(fClient);
    for (auto& [id, src] : fOpenIn) delete src.second;
  }
  std::string name() const override { return "Core MIDI"; }
  std::string error() const override {
    return fErr == noErr ? std::string() : "Core MIDI error " + std::to_string((int)fErr) + " (quit and reopen the app)";
  }

  std::vector<MidiPort> ports() override {
    std::vector<MidiPort> r;
    if (fErr != noErr) return r;
    auto add = [&](MIDIEndpointRef e, bool input) {
      SInt32 uid = 0;
      MIDIObjectGetIntegerProperty(e, kMIDIPropertyUniqueID, &uid);
      MidiPort p;
      p.id = std::string(input ? "in:" : "out:") + std::to_string(uid);
      p.name = prop(e, kMIDIPropertyDisplayName);
      if (p.name.empty()) p.name = prop(e, kMIDIPropertyName);
      p.maker = prop(e, kMIDIPropertyManufacturer);
      p.input = input;
      MIDIEntityRef ent = 0;
      p.isVirtual = MIDIEndpointGetEntity(e, &ent) != noErr || !ent;
      if (!p.isVirtual) {
        MIDIDeviceRef dev = 0;
        if (MIDIEntityGetDevice(ent, &dev) == noErr && dev) {
          if (p.maker.empty()) p.maker = prop(dev, kMIDIPropertyManufacturer);
        }
      }
      r.push_back(p);
    };
    for (ItemCount i = 0, n = MIDIGetNumberOfSources(); i < n; i++) add(MIDIGetSource(i), true);
    for (ItemCount i = 0, n = MIDIGetNumberOfDestinations(); i < n; i++) add(MIDIGetDestination(i), false);
    return r;
  }

  bool open(const std::string& id) override {
    if (fErr != noErr) return false;
    const bool input = id.rfind("in:", 0) == 0;
    MIDIEndpointRef e = find(id);
    if (!e) return false;
    if (!input) {
      std::lock_guard<std::mutex> g(fOutM);
      fOpenOut[id] = e;
      return true;
    }
    if (fOpenIn.count(id)) return true;
    auto* st = new InState{id, fSh};
    if (MIDIPortConnectSource(fIn, e, st) != noErr) { delete st; return false; }
    fOpenIn[id] = {e, st};
    return true;
  }
  void close(const std::string& id) override {
    auto it = fOpenIn.find(id);
    if (it != fOpenIn.end()) {
      MIDIPortDisconnectSource(fIn, it->second.first);
      // the read proc may still be running on its thread with this state: keep it (a few bytes per unplug)
      fOpenIn.erase(it);
    }
    std::lock_guard<std::mutex> g(fOutM);
    fOpenOut.erase(id);
  }
  bool send(const std::string& outId, const uint8_t* b, size_t n) override {
    std::lock_guard<std::mutex> g(fOutM);  // the clock sender thread sends too
    auto it = fOpenOut.find(outId);
    if (it == fOpenOut.end()) return false;
    Byte buf[1024];
    if (n + 64 > sizeof buf) return false;
    auto* pl = (MIDIPacketList*)buf;
    MIDIPacket* p = MIDIPacketListInit(pl);
    p = MIDIPacketListAdd(pl, sizeof buf, p, 0, n, b);
    if (!p) return false;
    return MIDISend(fOut, it->second, pl) == noErr;
  }

 private:
  MIDIEndpointRef find(const std::string& id) {
    const bool input = id.rfind("in:", 0) == 0;
    const ItemCount n = input ? MIDIGetNumberOfSources() : MIDIGetNumberOfDestinations();
    for (ItemCount i = 0; i < n; i++) {
      MIDIEndpointRef e = input ? MIDIGetSource(i) : MIDIGetDestination(i);
      SInt32 uid = 0;
      MIDIObjectGetIntegerProperty(e, kMIDIPropertyUniqueID, &uid);
      if (id == std::string(input ? "in:" : "out:") + std::to_string(uid)) return e;
    }
    return 0;
  }

  static void deliver(void* c) {  // main queue
    std::unique_ptr<Post> p((Post*)c);  // main thread, like the destructor: no lock needed to read sys
    CoreMidi* s = p->sh->sys;
    if (!s) return;
    if (p->ports) { if (s->onPortsChanged) s->onPortsChanged(); return; }
    MidiEventTime when(p->at);
    if (isSyncMessage(p->b.data(), p->b.size())) {
      if (s->onSync) s->onSync(p->id, p->b.data(), p->b.size());
    } else if (s->onMessage) {
      s->onMessage(p->id, p->b.data(), p->b.size());
    }
  }
  static void post(InState* st, std::vector<uint8_t> b) {
    auto* p = new Post{st->sh, st->id, std::move(b), false};
    dispatch_async_f(dispatch_get_main_queue(), p, &CoreMidi::deliver);
  }
  static void notify(const MIDINotification* n, void* ctx) {
    if (n->messageID != kMIDIMsgSetupChanged) return;
    auto* p = new Post{*(std::shared_ptr<Shared>*)ctx, {}, {}, true};
    dispatch_async_f(dispatch_get_main_queue(), p, &CoreMidi::deliver);
  }
  static void read(const MIDIPacketList* pl, void*, void* srcCtx) {
    auto* st = (InState*)srcCtx;
    const MIDIPacket* p = &pl->packet[0];
    for (UInt32 k = 0; k < pl->numPackets; k++, p = MIDIPacketNext(p)) {
      for (UInt16 i = 0; i < p->length; i++) {
        const uint8_t b = p->data[i];
        if (b >= 0xF8) {  // real time, may sit inside any message: clock / start / continue / stop go to onSync
          if (b == 0xF8 || b == 0xFA || b == 0xFB || b == 0xFC) post(st, {b});
          continue;
        }
        if (b == 0xF0) { st->inSx = true; st->sx.assign(1, b); continue; }
        if (st->inSx) {
          if (b & 0x80 && b != 0xF7) { st->inSx = false; }  // broken SysEx: drop it, read the byte below
          else {
            st->sx.push_back(b);
            if (b == 0xF7) { st->inSx = false; post(st, st->sx); }
            continue;
          }
        }
        if (b & 0x80) { st->status = b; st->cur.assign(1, b); }
        else if (st->status) { if (st->cur.empty()) st->cur.assign(1, st->status); st->cur.push_back(b); }
        else continue;
        const uint8_t hi = st->status & 0xF0;
        const uint8_t s0 = st->status;
        const size_t need = (hi == 0xC0 || hi == 0xD0 || s0 == 0xF1 || s0 == 0xF3) ? 2 : s0 == 0xF2 ? 3 : s0 >= 0xF0 ? 1 : 3;
        if (st->cur.size() >= need) {
          post(st, st->cur);
          st->cur.clear();
          if (s0 >= 0xF0) st->status = 0;  // system common ends running status
        }
      }
    }
  }

  std::shared_ptr<Shared> fSh;
  OSStatus fErr = noErr;
  MIDIClientRef fClient = 0;
  MIDIPortRef fIn = 0, fOut = 0;
  std::map<std::string, std::pair<MIDIEndpointRef, InState*>> fOpenIn;
  std::map<std::string, MIDIEndpointRef> fOpenOut;
  std::mutex fOutM;
};

}  // namespace

std::unique_ptr<MidiSystem> makePlatformMidi() { return std::make_unique<CoreMidi>(); }

}  // namespace fn::ctl
