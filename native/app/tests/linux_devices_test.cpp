// Fortuan Native on Linux: sound cards and controllers that come and go, with the kernel's stand-ins for real ones (snd-aloop
// as a card with four outputs, two sequencer ports as an Ableton Push). Needs root and the kernel modules, so it is no ctest:
//   modprobe snd-seq && modprobe snd-aloop && fortuan_linux_devices_test
#include <alsa/asoundlib.h>
#include <sys/stat.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <deque>
#include <fstream>
#include <mutex>
#include <thread>

#include "../../common/coreaudio.h"
#include "ctl/hub.h"
#include "ctl/midi.h"
#include "platform/linux/main_thread.h"

namespace {
int bad = 0;
void check(bool ok, const std::string& what) { std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); bad += !ok; }

std::mutex callsM;
std::deque<std::function<void()>> calls;
bool until(const std::function<bool()>& f, double seconds = 3) {  // runs what came for the main thread meanwhile
  const auto end = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
  for (;;) {
    for (;;) {
      std::function<void()> c;
      { std::lock_guard g(callsM); if (calls.empty()) break; c = std::move(calls.front()); calls.pop_front(); }
      c();
    }
    if (f()) return true;
    if (std::chrono::steady_clock::now() > end) return false;
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
}

struct Box {  // a controller with two ports, as the Push 1 has them
  snd_seq_t* h = nullptr;
  int port[2] = {};
  std::vector<uint8_t> got;
  explicit Box(const char* name) {
    snd_seq_open(&h, "default", SND_SEQ_OPEN_DUPLEX, SND_SEQ_NONBLOCK);
    snd_seq_set_client_name(h, name);
    for (int i : {0, 1})
      port[i] = snd_seq_create_simple_port(h, (std::string(name) + " MIDI " + std::to_string(i + 1)).c_str(),
        SND_SEQ_PORT_CAP_READ | SND_SEQ_PORT_CAP_SUBS_READ | SND_SEQ_PORT_CAP_WRITE | SND_SEQ_PORT_CAP_SUBS_WRITE, SND_SEQ_PORT_TYPE_MIDI_GENERIC | SND_SEQ_PORT_TYPE_HARDWARE);
  }
  ~Box() { snd_seq_close(h); }
  void out(snd_seq_event_t& e) { snd_seq_ev_set_source(&e, port[0]); snd_seq_ev_set_subs(&e); snd_seq_ev_set_direct(&e); snd_seq_event_output_direct(h, &e); }
  size_t read() {
    for (snd_seq_event_t* e = nullptr; snd_seq_event_input(h, &e) >= 0 && e;)
      if (e->type == SND_SEQ_EVENT_SYSEX) got.insert(got.end(), (uint8_t*)e->data.ext.ptr, (uint8_t*)e->data.ext.ptr + e->data.ext.len);
      else if (e->type == SND_SEQ_EVENT_NOTEON) got.insert(got.end(), {0x90, e->data.note.note, e->data.note.velocity});
    return got.size();
  }
};

void midi() {
  auto m = fn::ctl::makePlatformMidi();
  check(m->error().empty(), "MIDI starts " + m->error());
  if (!m->error().empty()) return;
  int changes = 0;
  std::vector<std::vector<uint8_t>> in;
  int sync = 0;
  m->onPortsChanged = [&] { ++changes; };
  m->onMessage = [&](const std::string&, const uint8_t* b, size_t n) { in.emplace_back(b, b + n); };
  m->onSync = [&](const std::string&, const uint8_t*, size_t) { ++sync; };
  auto pushes = [&] { std::vector<fn::ctl::MidiPort> v; for (auto& p : m->ports()) if (p.name.find("Ableton Push") != std::string::npos) v.push_back(p); return v; };
  for (int round = 0; round < 2; ++round) {  // plugged in while the app runs, pulled out, plugged in again
    const std::string when = round ? " (plugged in again)" : "";
    changes = 0;
    in.clear();
    auto box = std::make_unique<Box>("Ableton Push");
    check(until([&] { return changes > 0; }), "Push: noticed when it is plugged in" + when);
    std::string inId, outId;
    int right = 0;
    for (auto& p : pushes()) if (fn::ctl::isPush1(p.name) && p.name.rfind("MIDIOUT", 0) != 0) { ++right; (p.input ? inId : outId) = p.id; }
    check(pushes().size() == 4 && right == 2, "Push: two ports, the right one is taken" + when);
    check(m->open(inId), "Push: its input opens" + when);
    check(m->open(outId), "Push: its output opens" + when);
    snd_seq_event_t e;
    snd_seq_ev_clear(&e);
    snd_seq_ev_set_noteon(&e, 0, 36, 100);
    box->out(e);
    uint8_t s[] = {0xF0, 0x47, 0x7F, 0x15, 0xF7};
    snd_seq_ev_clear(&e);
    snd_seq_ev_set_sysex(&e, sizeof s, s);
    box->out(e);
    snd_seq_ev_clear(&e);
    e.type = SND_SEQ_EVENT_CLOCK;
    box->out(e);
    check(until([&] { return in.size() == 2 && sync == round + 1; }) && in[0] == std::vector<uint8_t>{0x90, 36, 100} && in[1] == std::vector<uint8_t>(s, s + 5), "Push: a pad, a SysEx and a clock come in whole" + when);
    std::vector<uint8_t> text(700, 0x20);  // more than one piece
    text.front() = 0xF0;
    text.back() = 0xF7;
    const uint8_t light[] = {0x90, 37, 5};
    check(m->send(outId, text.data(), text.size()) && m->send(outId, light, 3), "Push: takes messages" + when);
    text.insert(text.end(), light, light + 3);
    check(until([&] { return box->read() >= text.size(); }) && box->got == text, "Push: display text and a light arrive in order" + when);
    changes = 0;
    box.reset();
    check(until([&] { return changes > 0; }, 0.25) && pushes().empty(), "Push: noticed at once when it is pulled out" + when);
    check(!m->send(outId, light, 3), "Push: nothing is sent to a box that is gone" + when);
  }
}

double phase = 0;
void tone(void*, float** out, int ch, int n) {
  for (int i = 0; i < n; ++i) {
    phase += 2 * M_PI * 441 / 48000;
    for (int c = 0; c < ch; ++c) out[c][i] = 0.5f * (float)std::sin(phase);
  }
}
// The other end of the loop. The loop takes the shape of whoever opens it first: four channels, as a small USB card has them
struct Ear {
  snd_pcm_t* h = nullptr;
  bool open() {
    int e = -ENOENT;
    until([&] { return (e = snd_pcm_open(&h, "hw:Loopback,1,0", SND_PCM_STREAM_CAPTURE, SND_PCM_NONBLOCK)) >= 0; });
    if (e >= 0) snd_pcm_nonblock(h, 0);
    if (e >= 0) e = snd_pcm_set_params(h, SND_PCM_FORMAT_S32_LE, SND_PCM_ACCESS_RW_INTERLEAVED, 4, 48000, 0, 200000);
    if (e < 0) std::printf("     the other end: %s\n", snd_strerror(e));
    return e >= 0;
  }
  void close() { if (h) snd_pcm_close(h); h = nullptr; }
  std::vector<double> loud() {  // each output, over 0.3 seconds
    std::vector<double> sum(4);
    std::vector<int32_t> b(2400 * 4);
    snd_pcm_drop(h);
    snd_pcm_prepare(h);
    snd_pcm_start(h);
    for (int k = 0; k < 9; ++k) {
      const snd_pcm_sframes_t n = snd_pcm_readi(h, b.data(), 2400);
      if (n < 0) { std::printf("     the other end: %s\n", snd_strerror((int)n)); snd_pcm_recover(h, (int)n, 1); continue; }
      if (k < 3) continue;  // the start
      for (size_t i = 0; i < (size_t)n * 4; ++i) { const double v = b[i] / 2147483648.0; sum[i % 4] += v * v; }
    }
    return sum;
  }
};
uint32_t card() {
  for (const al::DeviceInfo& i : al::listDevices())
    if (i.uid == "hw:CARD=Loopback,DEV=0") return i.id;
  return 0;
}
void bind(const char* what) { std::ofstream(std::string("/sys/bus/platform/drivers/snd_aloop/") + what) << "snd_aloop.0" << std::flush; }

// the system's sound is one card, opened directly, and it has no input
const char* kConf = "/tmp/fortuan-asound.conf";
void systemIs(const char* cardId) {
  const std::string t = std::string(kConf) + ".new";
  std::ofstream(t) << "</usr/share/alsa/alsa.conf>\npcm.!default { type asym playback.pcm { type plug slave.pcm \"hw:" << cardId << ",0,0\" } }\n";
  std::rename(t.c_str(), kConf);
}

// "System sound" where no sound server runs: it is the card, so it goes and comes with it
void systemSound() {
  const uint32_t d = al::deviceByUid("default");
  check(d != 0, "system sound: there");
  if (!d) return;
  al::outPair() = 0;
  al::Watcher watcher;
  std::atomic<int> moved{0};
  watcher.start([](void* n, const char* what, uint32_t) { if (std::string(what) == "default-output") ++*(std::atomic<int>*)n; }, &moved);
  watcher.watchDevice(d);
  for (int round = 0; round < 2; ++round) {
    al::OutputStream s;
    std::string err;
    const bool on = s.start(d, tone, nullptr, err);
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    check(on && s.callbacks > 4, std::string("system sound: plays") + (round ? " (plugged in again) " : " ") + err);
    if (round) {  // the system gives its sound to another card, a second after that one came
      moved = 0;
      chmod("/dev/snd/timer", 0660);
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
      systemIs("Second");
      check(until([&] { return moved > 0; }, 5), "system sound: the app hears that it goes to another card");
      const bool on2 = s.start(d, tone, nullptr, err);
      std::this_thread::sleep_for(std::chrono::milliseconds(300));
      std::string line;
      std::getline(std::ifstream("/proc/asound/Second/pcm0p/sub0/status") >> std::ws, line);
      check(on2 && line == "state: RUNNING", "system sound: and plays there when it is opened again: " + line + " " + err);
      s.stop();
      break;
    }
    // another device comes (a controller, or the rights on the files are set): the sound stays where it is, though the card is in use
    chmod("/dev/snd/timer", 0660);
    std::this_thread::sleep_for(std::chrono::milliseconds(1200));
    const auto before = s.callbacks.load();
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    check(al::deviceThere(d) && al::deviceInfo(d).outChannels == 2 && s.callbacks > before, "system sound: stays while it plays and something else is plugged in");
    std::this_thread::sleep_for(std::chrono::milliseconds(2500));
    check(moved == 0, "system sound: and it isn't opened again for that");
    bind("unbind");
    check(until([&] { return !al::deviceThere(d); }), "system sound: gone with the card");
    s.stop();
    bind("bind");
    check(until([&] { return al::deviceThere(d); }, 5), "system sound: back with the card");
    check(until([&] { return moved > 0; }, 5), "system sound: the app hears that it is back");
  }
  watcher.stop();
}

void sound() {
  Ear ear;
  if (!ear.open()) { check(false, "card: the loop is there"); return; }
  uint32_t d = card();
  check(d && al::deviceInfo(d).outChannels == 4, "card: found, with its four outputs");
  if (!d) return;
  al::Watcher watcher;  // the app has it running, too
  watcher.start([](void*, const char*, uint32_t) {}, nullptr);
  watcher.watchDevice(d);
  const std::string uid = al::deviceInfo(d).uid;
  for (int round = 0; round < 2; ++round) {
    const std::string when = round ? " (plugged in again)" : "";
    for (int pair : {0, 1}) {
      al::outPair() = pair;
      auto s = std::make_unique<al::OutputStream>();
      std::string err;
      const bool on = s->start(d, tone, nullptr, err);
      std::this_thread::sleep_for(std::chrono::milliseconds(200));
      const auto h = ear.loud();
      std::string text;
      double others = 0;
      for (size_t c = 0; c < h.size(); ++c) if ((int)c / 2 != pair) others = std::max(others, h[c]);
      for (double v : h) text += " " + std::to_string((int)v);
      check(on && h[(size_t)pair * 2] > 100 && h[(size_t)pair * 2 + 1] > 100 && others < 1e-6, "card: plays on outputs " + std::string(pair ? "3 + 4" : "1 + 2") + when + ":" + text + " " + err + " (" + s->formatText + ", " + std::to_string(s->callbacks.load()) + " blocks, " + std::to_string(s->overloads.load()) + " dropouts)");
      if (round == 0 && pair == 1) {  // the cable comes out while it plays
        ear.close();
        bind("unbind");
        check(until([&] { return !al::deviceThere(d); }), "card: gone when the cable is out");
        s->stop();
        s.reset();
        bind("bind");
        ear.open();
        check(until([&] { d = al::deviceByUid(uid); return d != 0; }), "card: there again, the same one for the app");
        continue;
      }
      s->stop();
    }
  }
  watcher.stop();
  ear.close();
}
}  // namespace

void fn::platform::onMain(std::function<void()> f) { std::lock_guard g(callsM); calls.push_back(std::move(f)); }

int main() {
  std::setvbuf(stdout, nullptr, _IOLBF, 0);
  systemIs("Loopback");
  setenv("ALSA_CONFIG_PATH", kConf, 1);
  midi();
  sound();
  systemSound();
  std::printf("%d failed\n", bad);
  return bad != 0;
}
