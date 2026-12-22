// Fortuan Native (task NUI stage 15): jobs, the memory key store, SHA-256 and the generic download (net.h).
#include "ai/net.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace fn::ai {
std::unique_ptr<Http> (*testHttp)() = nullptr;

// ---- Http::download default: one send() into memory (platforms override with a streamed file write)
HttpResponse Http::download(const std::string& url, const std::string& path,
                            const std::function<void(int64_t, int64_t)>& progress) {
  HttpRequest r;
  r.url = url;
  r.timeoutS = 3600;
  HttpResponse res = send(r);
  if (res.status / 100 != 2) return res;
  const std::string part = path + ".part";
  {
    std::ofstream f(part, std::ios::binary);
    f.write(res.body.data(), (std::streamsize)res.body.size());
    if (!f) { res.status = 0; res.err = "could not write " + part; return res; }
  }
  if (progress) progress((int64_t)res.body.size(), (int64_t)res.body.size());
  std::error_code ec;
  std::filesystem::rename(part, path, ec);
  if (ec) { res.status = 0; res.err = ec.message(); }
  res.body.clear();
  return res;
}

// ---- memory key store
std::string MemoryKeyStore::get(const std::string& a) {
  for (auto& k : fKeys) if (k.first == a) return k.second;
  return {};
}
bool MemoryKeyStore::set(const std::string& a, const std::string& s) {
  for (auto& k : fKeys) if (k.first == a) { k.second = s; return true; }
  fKeys.emplace_back(a, s);
  return true;
}
bool MemoryKeyStore::remove(const std::string& a) {
  for (size_t i = 0; i < fKeys.size(); ++i) if (fKeys[i].first == a) { fKeys.erase(fKeys.begin() + i); return true; }
  return false;
}

// ---- jobs
Jobs::Jobs(int threads) {
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
  threads = 0;  // the browser build has no threads: work runs inline in run()
#endif
  for (int i = 0; i < threads; ++i) fT.emplace_back([this] { worker(); });
}
Jobs::~Jobs() {
  {
    std::lock_guard<std::mutex> l(fM);
    fQuit = true;
    fCancel = true;
  }
  fCv.notify_all();
  for (auto& t : fT) t.join();
}
void Jobs::run(std::function<std::function<void()>(Cancel)> work) {
  if (fT.empty()) {  // no worker threads (browser build): run now, report at the next pump
    fCancel = false;
    std::function<void()> ui = work(fCancel);
    std::lock_guard<std::mutex> l(fM);
    if (ui) fDone.push_back(std::move(ui));
    return;
  }
  {
    std::lock_guard<std::mutex> l(fM);
    fCancel = false;
    fWork.push_back(std::move(work));
  }
  fCv.notify_one();
}
void Jobs::post(std::function<void()> ui) {
  std::lock_guard<std::mutex> l(fM);
  fDone.push_back(std::move(ui));
}
bool Jobs::busy() const {
  std::lock_guard<std::mutex> l(fM);
  return fBusy.load() > 0 || !fWork.empty() || !fDone.empty();
}
bool Jobs::pending() const {
  std::lock_guard<std::mutex> l(fM);
  return !fWork.empty() || !fDone.empty();
}
int Jobs::pump() {
  std::deque<std::function<void()>> d;
  {
    std::lock_guard<std::mutex> l(fM);
    d.swap(fDone);
  }
  for (auto& f : d) if (f) f();
  return (int)d.size();
}
void Jobs::wait() {
  for (;;) {
    pump();
    if (!busy()) { pump(); return; }
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
}
void Jobs::worker() {
  for (;;) {
    std::function<std::function<void()>(Cancel)> w;
    {
      std::unique_lock<std::mutex> l(fM);
      fCv.wait(l, [&] { return fQuit || !fWork.empty(); });
      if (fQuit) return;
      w = std::move(fWork.front());
      fWork.pop_front();
      ++fBusy;
    }
    std::function<void()> ui;
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    try {
      ui = w(fCancel);
    } catch (...) {
      ui = nullptr;
    }
#else
    ui = w(fCancel);
#endif
    {
      std::lock_guard<std::mutex> l(fM);
      if (ui) fDone.push_back(std::move(ui));
      --fBusy;
    }
  }
}

// ---- SHA-256 (FIPS 180-4)
namespace {
struct Sha {
  uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
  uint8_t buf[64];
  size_t used = 0;
  uint64_t len = 0;
  static uint32_t ror(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
  void block(const uint8_t* p) {
    static const uint32_t K[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01,
        0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc,
        0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
        0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08,
        0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
        0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t w[64];
    for (int i = 0; i < 16; ++i) w[i] = (uint32_t)p[i * 4] << 24 | (uint32_t)p[i * 4 + 1] << 16 | (uint32_t)p[i * 4 + 2] << 8 | p[i * 4 + 3];
    for (int i = 16; i < 64; ++i) {
      uint32_t s0 = ror(w[i - 15], 7) ^ ror(w[i - 15], 18) ^ (w[i - 15] >> 3);
      uint32_t s1 = ror(w[i - 2], 17) ^ ror(w[i - 2], 19) ^ (w[i - 2] >> 10);
      w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 64; ++i) {
      uint32_t S1 = ror(e, 6) ^ ror(e, 11) ^ ror(e, 25), ch = (e & f) ^ (~e & g), t1 = hh + S1 + ch + K[i] + w[i];
      uint32_t S0 = ror(a, 2) ^ ror(a, 13) ^ ror(a, 22), mj = (a & b) ^ (a & c) ^ (b & c), t2 = S0 + mj;
      hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
  }
  void add(const uint8_t* p, size_t n) {
    len += n;
    while (n) {
      size_t k = std::min(n, 64 - used);
      std::memcpy(buf + used, p, k);
      used += k; p += k; n -= k;
      if (used == 64) { block(buf); used = 0; }
    }
  }
  std::string hex() {
    uint64_t bits = len * 8;
    uint8_t one = 0x80, zero = 0;
    add(&one, 1);
    while (used != 56) add(&zero, 1);
    uint8_t L[8];
    for (int i = 0; i < 8; ++i) L[i] = (uint8_t)(bits >> (56 - 8 * i));
    add(L, 8);
    char out[65];
    for (int i = 0; i < 8; ++i) std::snprintf(out + i * 8, 9, "%08x", h[i]);
    return std::string(out, 64);
  }
};
}  // namespace

std::string sha256(const void* data, size_t n) {
  Sha s;
  s.add((const uint8_t*)data, n);
  return s.hex();
}
std::string sha256File(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return {};
  Sha s;
  std::vector<char> b(1 << 16);
  while (f) {
    f.read(b.data(), (std::streamsize)b.size());
    if (f.gcount() > 0) s.add((const uint8_t*)b.data(), (size_t)f.gcount());
  }
  return s.hex();
}

}  // namespace fn::ai
