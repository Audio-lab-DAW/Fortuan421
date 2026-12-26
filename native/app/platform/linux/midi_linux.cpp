// Fortuan Native: MIDI on Linux (ALSA's sequencer) for ctl::MidiSystem. One thread sleeps until a message comes or a device is
// plugged in or out (the sequencer announces it); both go to the main thread at once. Ports are named as Windows names them,
// because the controller profiles know those names: a box's first port has the box's name, the next ones are "MIDIIN2 (box)".
#include <alsa/asoundlib.h>
#include <poll.h>
#include <sys/eventfd.h>
#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <map>
#include <mutex>
#include <thread>

#include "ctl/midi.h"
#include "platform/linux/main_thread.h"

namespace fn::ctl {
namespace {

struct Seq {  // one connection to the sequencer; a connection belongs to one thread at a time
  snd_seq_t* h = nullptr;
  int port = -1;
  ~Seq() { if (h) snd_seq_close(h); }
  int open(int dir, int mode, unsigned caps) {
    int e = snd_seq_open(&h, "default", dir, mode);
    if (e < 0) { h = nullptr; return e; }
    snd_seq_set_client_name(h, "Fortuan");
    port = snd_seq_create_simple_port(h, "Fortuan", caps, SND_SEQ_PORT_TYPE_MIDI_GENERIC | SND_SEQ_PORT_TYPE_APPLICATION);
    return port < 0 ? port : 0;
  }
};

class AlsaMidi : public MidiSystem {
 public:
  AlsaMidi() : fAlive(std::make_shared<bool>(true)) {
    int e = fIn.open(SND_SEQ_OPEN_INPUT, SND_SEQ_NONBLOCK, SND_SEQ_PORT_CAP_WRITE | SND_SEQ_PORT_CAP_NO_EXPORT);
    if (e >= 0) e = fOut.open(SND_SEQ_OPEN_OUTPUT, 0, SND_SEQ_PORT_CAP_READ | SND_SEQ_PORT_CAP_NO_EXPORT);
    if (e >= 0) e = fList.open(SND_SEQ_OPEN_DUPLEX, 0, SND_SEQ_PORT_CAP_NO_EXPORT);
    if (e < 0) {
      fError = e == -ENOENT ? "This computer has no MIDI sequencer (the kernel module snd-seq)" : std::string("MIDI did not start: ") + snd_strerror(e);
      return;
    }
    snd_seq_connect_from(fIn.h, fIn.port, SND_SEQ_CLIENT_SYSTEM, SND_SEQ_PORT_SYSTEM_ANNOUNCE);
    fWake = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    fT = std::thread([this] { run(); });
  }
  ~AlsaMidi() override {
    *fAlive = false;
    if (fT.joinable()) {
      fQuit = true;
      const uint64_t one = 1;
      const ssize_t n = write(fWake, &one, sizeof one);
      (void)n;
      fT.join();
    }
    if (fWake >= 0) ::close(fWake);
    if (fCode) snd_midi_event_free(fCode);
  }
  std::string name() const override { return "ALSA MIDI"; }
  std::string error() const override { return fError; }

  std::vector<MidiPort> ports() override {
    std::vector<MidiPort> out;
    if (!fError.empty()) return out;
    fAt.clear();
    snd_seq_client_info_t* ci;
    snd_seq_client_info_malloc(&ci);
    snd_seq_port_info_t* pi;
    snd_seq_port_info_malloc(&pi);
    std::map<std::string, int> boxes;  // two of the same box
    snd_seq_client_info_set_client(ci, -1);
    while (snd_seq_query_next_client(fList.h, ci) >= 0) {
      const int client = snd_seq_client_info_get_client(ci);
      if (client == SND_SEQ_CLIENT_SYSTEM || own(client)) continue;
      std::string box = snd_seq_client_info_get_name(ci);
      const bool card = snd_seq_client_info_get_type(ci) == SND_SEQ_KERNEL_CLIENT;
      int nIn = 0, nOut = 0;
      snd_seq_port_info_set_client(pi, client);
      snd_seq_port_info_set_port(pi, -1);
      while (snd_seq_query_next_port(fList.h, pi) >= 0) {
        const unsigned caps = snd_seq_port_info_get_capability(pi), type = snd_seq_port_info_get_type(pi);
        if (caps & SND_SEQ_PORT_CAP_NO_EXPORT) continue;
        const std::pair<int, int> at{client, snd_seq_port_info_get_port(pi)};
        auto add = [&](bool input, int& n) {
          if (++n == 1 && nIn + nOut == 1)
            if (const int k = ++boxes[box]; k > 1) box += " #" + std::to_string(k);
          MidiPort p;
          p.name = n == 1 ? box : (input ? "MIDIIN" : "MIDIOUT") + std::to_string(n) + " (" + box + ")";
          p.id = (input ? "in:" : "out:") + p.name;
          p.input = input;
          p.isVirtual = !card || !(type & SND_SEQ_PORT_TYPE_HARDWARE);
          fAt[p.id] = at;
          out.push_back(std::move(p));
        };
        constexpr unsigned kFrom = SND_SEQ_PORT_CAP_READ | SND_SEQ_PORT_CAP_SUBS_READ, kTo = SND_SEQ_PORT_CAP_WRITE | SND_SEQ_PORT_CAP_SUBS_WRITE;
        if ((caps & kFrom) == kFrom) add(true, nIn);
        if ((caps & kTo) == kTo) add(false, nOut);
      }
    }
    snd_seq_port_info_free(pi);
    snd_seq_client_info_free(ci);
    forget();
    return out;
  }

  bool open(const std::string& id) override {
    if (!fAt.count(id)) ports();
    const auto it = fAt.find(id);
    if (it == fAt.end()) return false;
    const auto [client, port] = it->second;
    if (id.rfind("in:", 0) == 0) {
      const int e = link(client, port, true);
      if (e < 0 && e != -EBUSY) return false;  // busy = it is connected already
      std::lock_guard g(fM);
      fFrom[{client, port}] = id;
      return true;
    }
    std::lock_guard g(fOutM);  // the clock sender's thread sends too
    if (fTo.count(id)) return true;
    const int e = snd_seq_connect_to(fOut.h, fOut.port, client, port);
    if (e < 0 && e != -EBUSY) return false;
    fTo[id] = {client, port};
    return true;
  }
  void close(const std::string& id) override {
    {
      std::lock_guard g(fM);
      for (auto it = fFrom.begin(); it != fFrom.end();) {
        if (it->second != id) { ++it; continue; }
        link(it->first.first, it->first.second, false);
        it = fFrom.erase(it);
      }
    }
    std::lock_guard g(fOutM);
    if (const auto it = fTo.find(id); it != fTo.end()) {
      snd_seq_disconnect_to(fOut.h, fOut.port, it->second.first, it->second.second);
      fTo.erase(it);
    }
  }
  bool send(const std::string& outId, const uint8_t* b, size_t n) override {
    std::lock_guard g(fOutM);
    const auto it = fTo.find(outId);
    if (it == fTo.end() || !n) return false;
    snd_seq_event_t ev;
    auto put = [&] {
      snd_seq_ev_set_source(&ev, (unsigned char)fOut.port);
      snd_seq_ev_set_dest(&ev, (unsigned char)it->second.first, (unsigned char)it->second.second);
      snd_seq_ev_set_direct(&ev);
      return snd_seq_event_output_direct(fOut.h, &ev) >= 0;
    };
    if (b[0] == 0xF0) {  // in pieces, as the sequencer's buffer is small
      for (size_t at = 0; at < n; at += 256) {
        snd_seq_ev_clear(&ev);
        snd_seq_ev_set_sysex(&ev, (unsigned)std::min<size_t>(256, n - at), const_cast<uint8_t*>(b + at));
        if (!put()) return false;
      }
      return true;
    }
    if (!fCode && snd_midi_event_new(16, &fCode) < 0) return false;
    snd_midi_event_reset_encode(fCode);
    snd_seq_ev_clear(&ev);
    return snd_midi_event_encode(fCode, b, (long)n, &ev) > 0 && ev.type != SND_SEQ_EVENT_NONE && put();
  }

 private:
  using At = std::pair<int, int>;  // client, port
  struct Msg { At from; std::vector<uint8_t> b; int64_t at = 0; };

  bool own(int client) const { return client == snd_seq_client_id(fIn.h) || client == snd_seq_client_id(fOut.h) || client == snd_seq_client_id(fList.h); }
  // asked by the input connection itself: the system lets nobody else link a port that is not shown to other programs
  // (one call to the system, so it may happen while the thread waits for messages)
  int link(int client, int port, bool on) {
    snd_seq_port_subscribe_t* s;
    snd_seq_port_subscribe_malloc(&s);
    const snd_seq_addr_t from{(unsigned char)client, (unsigned char)port}, to{(unsigned char)snd_seq_client_id(fIn.h), (unsigned char)fIn.port};
    snd_seq_port_subscribe_set_sender(s, &from);
    snd_seq_port_subscribe_set_dest(s, &to);
    const int e = on ? snd_seq_subscribe_port(fIn.h, s) : snd_seq_unsubscribe_port(fIn.h, s);
    snd_seq_port_subscribe_free(s);
    return e;
  }

  void forget() {  // what was open and is not there any more
    auto there = [&](const std::string& id, At at) { const auto i = fAt.find(id); return i != fAt.end() && i->second == at; };
    {
      std::lock_guard g(fM);
      std::erase_if(fFrom, [&](const auto& f) { return !there(f.second, f.first); });
    }
    std::lock_guard g(fOutM);
    std::erase_if(fTo, [&](const auto& t) { return !there(t.first, t.second); });
  }

  void run() {
    snd_midi_event_t* text = nullptr;
    snd_midi_event_new(16, &text);
    snd_midi_event_no_status(text, 1);  // every message whole
    std::map<At, std::vector<uint8_t>> sysex;
    std::vector<pollfd> f((size_t)snd_seq_poll_descriptors_count(fIn.h, POLLIN) + 1);
    bool changed = false;
    while (!fQuit) {
      snd_seq_poll_descriptors(fIn.h, f.data() + 1, (unsigned)f.size() - 1, POLLIN);
      f[0] = {fWake, POLLIN, 0};
      if (poll(f.data(), f.size(), changed ? 300 : -1) == 0) {  // a box brings its ports one after the other
        changed = false;
        platform::onMain([this, alive = fAlive] { if (*alive && onPortsChanged) onPortsChanged(); });
        continue;
      }
      std::vector<Msg> got;
      bool gone = false;
      const int64_t now = midiNowNs();
      for (snd_seq_event_t* ev = nullptr;;) {
        const int e = snd_seq_event_input(fIn.h, &ev);
        if (e == -ENOSPC) continue;  // too much came at once: some is lost, go on
        if (e < 0 || !ev) break;
        const At from{ev->source.client, ev->source.port};
        if (ev->source.client == SND_SEQ_CLIENT_SYSTEM) {
          if (ev->type == SND_SEQ_EVENT_PORT_START) changed = true;
          else if (ev->type == SND_SEQ_EVENT_PORT_EXIT || ev->type == SND_SEQ_EVENT_CLIENT_EXIT) gone = true;
          continue;
        }
        if (ev->type == SND_SEQ_EVENT_SYSEX) {
          const auto* p = (const uint8_t*)ev->data.ext.ptr;
          auto& s = sysex[from];
          if (ev->data.ext.len && p[0] == 0xF0) s.clear();
          if (s.size() < 1 << 20) s.insert(s.end(), p, p + ev->data.ext.len);
          if (!s.empty() && s.back() == 0xF7) { got.push_back({from, std::move(s), now}); s.clear(); }
          continue;
        }
        uint8_t b[16];
        const long n = snd_midi_event_decode(text, b, sizeof b, ev);
        if (n <= 0 || b[0] == 0xFE || b[0] == 0xFF) continue;  // active sensing
        got.push_back({from, std::vector<uint8_t>(b, b + n), now});
      }
      // said at once: a box that is back a moment later is a new one, and is greeted again
      if (gone) platform::onMain([this, alive = fAlive] { if (*alive && onPortsChanged) onPortsChanged(); });
      if (got.empty()) continue;
      platform::onMain([this, alive = fAlive, got = std::move(got)] { if (*alive) deliver(got); });
    }
    snd_midi_event_free(text);
  }
  void deliver(const std::vector<Msg>& got) {
    for (const Msg& m : got) {
      std::string id;
      {
        std::lock_guard g(fM);
        const auto it = fFrom.find(m.from);
        if (it == fFrom.end()) continue;
        id = it->second;
      }
      MidiEventTime when(m.at);
      const auto& f = isSyncMessage(m.b.data(), m.b.size()) ? onSync : onMessage;
      if (f) f(id, m.b.data(), m.b.size());
    }
  }

  Seq fIn, fOut, fList;  // the thread's, the senders' (under fOutM), the main thread's
  std::string fError;
  std::map<std::string, At> fAt;
  std::map<At, std::string> fFrom;  // open inputs, under fM
  std::map<std::string, At> fTo;    // open outputs, under fOutM
  std::mutex fM, fOutM;
  snd_midi_event_t* fCode = nullptr;
  std::shared_ptr<bool> fAlive;  // main thread
  std::atomic<bool> fQuit{false};
  int fWake = -1;
  std::thread fT;
};

}  // namespace

std::unique_ptr<MidiSystem> makePlatformMidi() { return std::make_unique<AlsaMidi>(); }

}  // namespace fn::ctl
