// Fortuan Native (task ONE, 22 Dec 2026): the shaders Skia made, kept between runs in <settings>/shader-cache.bin, so a
// panel or effect seen in an earlier run does not hitch when it is drawn for the first time in this one.
// Metal: warm() builds the pipelines of the last run before the first frame. Direct3D: the made HLSL is reused.
// The file starts over when Fortuan, Skia, the GPU or the system changes, after a crash, and past 32 MB; a damaged end is cut.
#pragma once
#include <string>
#include <unordered_map>
#include <vector>

#include "include/core/SkData.h"
#include "include/gpu/ganesh/GrContextOptions.h"

class GrDirectContext;

namespace fn {

class ShaderCache : public GrContextOptions::PersistentCache {
 public:
  // reads the shaders kept in dir and keeps new ones there; stamp names what they were made for (GPU, system)
  void open(const std::string& dir, const std::string& stamp);
  int warm(GrDirectContext* ctx, double ms);  // in the order of first use, for at most ms; how many were built
  size_t size() const { return fOrder.size(); }
  int loaded() const { return fLoaded; }  // from the file

  sk_sp<SkData> load(const SkData& key) override;
  void store(const SkData& key, const SkData& data, const SkString& description) override;

 private:
  void put(const std::string& key, sk_sp<SkData> data);
  std::string fPath;
  std::unordered_map<std::string, sk_sp<SkData>> fMap;
  std::vector<std::string> fOrder;
  int fLoaded = 0;
};

}  // namespace fn
