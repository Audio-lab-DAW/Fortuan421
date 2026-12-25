#include "platform/logi_receiver.h"

#include <algorithm>
#include <chrono>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <thread>

namespace fn::platform {

bool logiReceiver(uint16_t vendor, uint16_t product) {
  static constexpr uint16_t kProducts[] = {0xc548, 0xc52b, 0xc532, 0xc52f, 0xc52e, 0xc531, 0xc534, 0xc539, 0xc53a, 0xc53d, 0xc53f, 0xc541, 0xc545, 0xc547, 0xc54d};
  return vendor == 0x046d && std::find(std::begin(kProducts), std::end(kProducts), product) != std::end(kProducts);
}

// 10 device command register ...; the answer has the same device, command and register, an error 8f (or ff) in front of them
bool answers(const HidQuestion& q, const uint8_t* r, size_t n) {
  if (n < 5 || (r[0] != 0x10 && r[0] != 0x11) || r[1] != q[1]) return false;
  if (r[2] == 0x8f || r[2] == 0xff) return r[3] == q[2] && r[4] == q[3];
  return r[2] == q[2] && r[3] == q[3] && (q[1] != 0xff || r[4] == q[4]);
}

std::vector<MouseDevice> pairedMice(const std::function<HidAnswer(const HidQuestion&)>& ask) {
  auto read = [&](uint8_t what, uint8_t more = 0) {  // the long register b5: what is paired
    HidAnswer r = ask({0x10, 0xff, 0x83, 0xb5, what, more, 0});
    if (r.size() < 14 || r[2] != 0x83) return HidAnswer();
    return HidAnswer(r.begin() + 4, r.end());  // [0] = `what` again
  };
  struct Found {
    MouseDevice m;
    bool on;
  };
  std::vector<Found> all;
  int silent = 0;
  for (uint8_t n = 1; n <= 6 && silent < 2; ++n) {
    bool bolt = false;
    HidAnswer info = ask({0x10, 0xff, 0x83, 0xb5, uint8_t(0x20 + n - 1), 0, 0});
    if (info.empty()) { ++silent; continue; }  // it does not talk at all
    if (info.size() >= 14 && info[2] == 0x83) info.erase(info.begin(), info.begin() + 4);
    else info = read(uint8_t(0x50 + n)), bolt = true;
    if (info.size() < 8) continue;  // nothing is paired there
    const int kind = info[bolt ? 1 : 7] & 0x0f;
    if (kind != 2 && kind != 8 && kind != 9) continue;  // a mouse, a trackball, a touchpad
    MouseDevice m{0x046d, uint16_t(bolt ? info[3] << 8 | info[2] : info[3] << 8 | info[4]), {}};
    const HidAnswer name = bolt ? read(uint8_t(0x60 + n), 1) : read(uint8_t(0x40 + n - 1));
    const size_t at = bolt ? 2 : 1;
    if (name.size() > at + 1)
      for (size_t i = 0; i < std::min<size_t>(name[at], name.size() - at - 1); ++i)
        if (const uint8_t c = name[at + 1 + i]; c >= 32 && c < 127) m.name += (char)c;
    if (!m.product && m.name.empty()) continue;
    const HidAnswer ping = ask({0x10, n, 0x00, 0x1a, 0, 0, 0x5a});  // an old one answers with an error, one that is off says so or nothing
    const bool off = ping.empty() || (ping.size() > 5 && (ping[2] == 0x8f || ping[2] == 0xff) && (ping[5] == 0x04 || ping[5] == 0x08 || ping[5] == 0x09));
    all.push_back({std::move(m), !off});
  }
  std::stable_sort(all.begin(), all.end(), [](const Found& a, const Found& b) { return a.on > b.on; });
  std::vector<MouseDevice> out;
  for (Found& f : all) out.push_back(std::move(f.m));
  return out;
}

namespace {
struct Asked {
  std::vector<MouseDevice> mice;
  bool done = false, busy = false;
  std::chrono::steady_clock::time_point at{};
};
struct Known {
  std::mutex m;
  std::map<uint16_t, Asked> all;
};
}  // namespace

std::vector<MouseDevice> miceOfReceiver(uint16_t product, bool* done) {
  static const auto known = std::make_shared<Known>();  // the thread may outlive the app's window
  std::lock_guard lock(known->m);
  Asked& a = known->all[product];
  const auto now = std::chrono::steady_clock::now();
  if (!a.busy && (!a.done || now - a.at > std::chrono::seconds(20))) {  // another mouse may be switched on by now
    a.busy = true;
    a.at = now;
    std::thread([k = known, product] {
      std::vector<MouseDevice> got;
      withReceiver(product, [&](const std::function<HidAnswer(const HidQuestion&)>& ask) { if (got.empty()) got = pairedMice(ask); });
      std::lock_guard l(k->m);
      Asked& q = k->all[product];
      q.mice = std::move(got);
      q.done = true;
      q.busy = false;
    }).detach();
  }
  if (done) *done = a.done;
  return a.mice;
}

#if !defined(__APPLE__) && !defined(_WIN32)
void withReceiver(uint16_t, const std::function<void(const std::function<HidAnswer(const HidQuestion&)>&)>&) {}
#endif

}  // namespace fn::platform
