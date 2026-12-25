// Fortuan Native: one open macro device and its thread (decks/link.h).
#include "decks/link.h"

#include <algorithm>
#include <chrono>
#include <utility>

namespace fn::decks {
namespace {
using Clock = std::chrono::steady_clock;
int msTo(Clock::time_point t) { return (int)std::max<long long>(0, std::chrono::duration_cast<std::chrono::milliseconds>(t - Clock::now()).count()); }
}  // namespace

bool usable(const Model& m, const Port& p) {
  const bool line = m.talk == Talk::Loupedeck || m.talk == Talk::TourBox;
  if (p.line != line) return false;
  if (line) return true;
  if (p.page == 1 && (p.usage == 2 || p.usage == 6 || p.usage == 4)) return false;  // mouse, keyboard, joystick
  if (m.talk == Talk::Mirabox || m.talk == Talk::MxKeypad || m.talk == Talk::MxDialpad) return p.page >= 0xff00;
  if (m.talk == Talk::XKeys) return p.page == 0x0c;
  return true;
}

Link::Link(const Model& m, std::unique_ptr<Wire> w, std::function<void()> tell) : fM(m), fWire(std::move(w)), fProto(makeProto(m)), fTell(std::move(tell)) {
#ifndef __EMSCRIPTEN__
  if (fProto) fThread = std::thread([this] { run(); });
#endif
}

Link::~Link() {
  fStop = true;
  fWire->wake();
  if (fThread.joinable()) fThread.join();
}

void Link::picture(int control, Image i) {
  { std::lock_guard<std::mutex> l(fMu); fPics[control] = std::move(i); }
  fWire->wake();
}
void Link::light(int control, uint32_t rgb) {
  { std::lock_guard<std::mutex> l(fMu); fLights[control] = rgb; }
  fWire->wake();
}
void Link::brightness(int percent) {
  { std::lock_guard<std::mutex> l(fMu); fBright = percent; }
  fWire->wake();
}
std::vector<Event> Link::take() {
  std::lock_guard<std::mutex> l(fMu);
  return std::exchange(fEvents, {});
}

// what the device said, to the UI thread; turns that wait there become one
bool Link::sayNew(uint8_t* b, int n) {
  if (n <= 0) return n == 0;
  std::vector<Event> now;
  fProto->read(b, (size_t)n, now);
  if (now.empty()) return true;
  {
    std::lock_guard<std::mutex> l(fMu);
    for (const Event& e : now) {
      if (e.what == Event::Turn && !fEvents.empty() && fEvents.back().what == Event::Turn && fEvents.back().control == e.control) fEvents.back().value += e.value;
      else fEvents.push_back(e);
    }
  }
  fTell();
  return true;
}

bool Link::send(const Packets& all) {
  uint8_t in[8192];
  for (const Packet& p : all) {
    if (!fWire->write(p.to, p.bytes.data(), p.bytes.size())) return false;
    // a key that is pressed meanwhile is not kept waiting; an answer that never comes holds up nothing for long
    const auto listen = [&](int ms, bool answer) {
      const auto until = Clock::now() + std::chrono::milliseconds(ms);
      do {
        const int n = fWire->read(in, sizeof in, msTo(until));
        if (n < 0) return false;
        sayNew(in, n);
        if (n && answer && p.answer(in, (size_t)n)) return true;
      } while (msTo(until) > 0 && !fStop);
      return true;
    };
    if (!listen(p.answer ? 500 : 0, (bool)p.answer) || (p.pauseMs && !listen(p.pauseMs, false))) return false;
  }
  return true;
}

void Link::run() {
  uint8_t in[8192];
  bool ok = send(fProto->start());
  const int beat = fProto->aliveSeconds();
  auto next = Clock::now() + std::chrono::seconds(beat);
  while (ok && !fStop) {
    std::map<int, Image> pics;
    std::map<int, uint32_t> lights;
    int bright;
    {
      std::lock_guard<std::mutex> l(fMu);
      if (!fPics.empty()) pics.insert(fPics.extract(fPics.begin()));  // one at a time: a newer one may come while it goes out
      lights = std::exchange(fLights, {});
      bright = std::exchange(fBright, -1);
    }
    if (bright >= 0) ok = send(fProto->brightness(bright));
    for (auto& [c, rgb] : lights) ok = ok && send(fProto->light(c, rgb));
    for (auto& [c, i] : pics) ok = ok && send(fProto->picture(c, i));
    if (ok && beat && Clock::now() >= next) {
      ok = send(fProto->alive());
      next = Clock::now() + std::chrono::seconds(beat);
    }
    // looked at after everything was sent: a wake that came meanwhile is used up
    const auto waiting = [&](bool all) {
      std::lock_guard<std::mutex> l(fMu);
      return !fPics.empty() || (all && (!fLights.empty() || fBright >= 0));
    };
    if (ok && !pics.empty() && !waiting(false)) ok = send(fProto->shown());
    if (!ok || waiting(true) || fStop) continue;
    const int n = fWire->read(in, sizeof in, beat ? msTo(next) : -1);
    ok = sayNew(in, n);
  }
  if (ok) {
    fStop = false;  // so that the farewell is not cut short
    send(fProto->stop());
    return;
  }
  fGone = true;
  fTell();
}

}  // namespace fn::decks
