#include "core/shader_cache.h"

#include "fn_version.h"

#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>

#include "include/core/SkMilestone.h"
#include "include/gpu/ganesh/GrDirectContext.h"

#ifndef FN_DAW_VERSION
#define FN_DAW_VERSION ""
#endif

namespace fn {
namespace fs = std::filesystem;
namespace {
constexpr size_t kMaxFile = 32u << 20, kMaxPart = 4u << 20;
constexpr int kMaxWarm = 200;  // Skia keeps 256 pipelines

// one record: key length, data length, checksum of both, key, data
struct Head { uint32_t key, data; uint64_t sum; };
uint64_t fnv(const void* p, size_t n, uint64_t h = 1469598103934665603ull) {
  for (auto* b = (const unsigned char*)p; n--; ++b) h = (h ^ *b) * 1099511628211ull;
  return h;
}
uint64_t sumOf(const std::string& key, const void* data, size_t n) { return fnv(data, n, fnv(key.data(), key.size())); }
}  // namespace

void ShaderCache::put(const std::string& key, sk_sp<SkData> data) {
  auto [it, fresh] = fMap.insert_or_assign(key, std::move(data));
  if (fresh) fOrder.push_back(it->first);
}

void ShaderCache::open(const std::string& dir, const std::string& stamp) {
  if (dir.empty()) return;
  std::error_code ec;
  const fs::path path = fs::u8path(dir) / "shader-cache.bin";
  const std::string head = "FNSC1 " FN_DAW_VERSION " m" + std::to_string(SK_MILESTONE) + " " + stamp + "\n";
  std::string b;
  const auto len = fs::file_size(path, ec);
  // running.lock: the last run crashed (frame/store.h CrashGuard); a bad shader must not crash the next one too
  if (!ec && len < kMaxFile && !fs::exists(fs::u8path(dir) / "running.lock", ec)) {
    std::ifstream f(path, std::ios::binary);
    b.assign(std::istreambuf_iterator<char>(f), {});
  }
  size_t good = 0;
  if (b.compare(0, head.size(), head) == 0) {
    good = head.size();
    Head h;
    while (b.size() - good >= sizeof h) {
      std::memcpy(&h, b.data() + good, sizeof h);
      const size_t at = good + sizeof h;
      if (h.key == 0 || h.key > kMaxPart || h.data > kMaxPart || b.size() - at < (size_t)h.key + h.data) break;
      std::string key(b, at, h.key);
      if (sumOf(key, b.data() + at + h.key, h.data) != h.sum) break;
      put(key, SkData::MakeWithCopy(b.data() + at + h.key, h.data));
      good = at + h.key + h.data;
    }
  }
  if (good == 0) {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    f << head;
    if (!f) return;  // cannot write there: this run keeps its shaders in memory only
  } else if (good < b.size()) {
    fs::resize_file(path, good, ec);
    if (ec) return;
  }
  fLoaded = (int)fOrder.size();
  const auto u = path.u8string();
  fPath.assign(u.begin(), u.end());
}

int ShaderCache::warm(GrDirectContext* ctx, double ms) {
  using clk = std::chrono::steady_clock;
  const auto t0 = clk::now();
  int n = 0;
  for (const std::string& k : fOrder) {
    if (n >= kMaxWarm || std::chrono::duration<double, std::milli>(clk::now() - t0).count() > ms) break;
    if (!ctx->precompileShader(*SkData::MakeWithoutCopy(k.data(), k.size()), *fMap[k])) break;  // not on this backend
    ++n;
  }
  return n;
}

sk_sp<SkData> ShaderCache::load(const SkData& key) {
  auto it = fMap.find(std::string((const char*)key.data(), key.size()));
  return it == fMap.end() ? nullptr : it->second;
}

void ShaderCache::store(const SkData& key, const SkData& data, const SkString&) {
  const std::string k((const char*)key.data(), key.size());
  put(k, SkData::MakeWithCopy(data.data(), data.size()));
  if (fPath.empty() || k.empty() || k.size() > kMaxPart || data.size() > kMaxPart) return;
  const Head h{(uint32_t)k.size(), (uint32_t)data.size(), sumOf(k, data.data(), data.size())};
  std::string r((const char*)&h, sizeof h);
  r += k;
  r.append((const char*)data.data(), data.size());
  std::ofstream(fs::u8path(fPath), std::ios::binary | std::ios::app).write(r.data(), (std::streamsize)r.size());
}

}  // namespace fn
