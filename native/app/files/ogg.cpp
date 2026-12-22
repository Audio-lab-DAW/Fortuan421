#include "files/ogg.h"

#include <algorithm>

#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#endif
#include "stb/stb_vorbis.c"
#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
// the file leaves these behind
#undef L
#undef C
#undef R

namespace fn::files {

bool isOgg(const std::string& b) { return b.size() >= 4 && b.compare(0, 4, "OggS") == 0; }

bool readOgg(const std::string& b, int64_t maxFrames, std::vector<float>& left, std::vector<float>& right, double& sr, int64_t& total, std::string& err) {
  left.clear();
  right.clear();
  if (b.size() > 0x7fffffff) { err = "the OGG file is too big"; return false; }
  int e = 0;
  stb_vorbis* v = stb_vorbis_open_memory((const unsigned char*)b.data(), (int)b.size(), &e, nullptr);
  if (!v) {
    err = b.substr(0, 512).find("OpusHead") != std::string::npos ? "OGG files with Opus sound cannot be read" : "the OGG file could not be read";
    return false;
  }
  const stb_vorbis_info in = stb_vorbis_get_info(v);
  sr = in.sample_rate;
  total = stb_vorbis_stream_length_in_samples(v);
  const int ch = std::min(in.channels, 2);
  std::vector<float> l(4096), r(4096);
  float* p[2] = {l.data(), r.data()};
  while ((int64_t)left.size() < maxFrames) {
    const int n = stb_vorbis_get_samples_float(v, ch, p, 4096);
    if (n <= 0) break;
    const size_t take = (size_t)std::min<int64_t>(n, maxFrames - (int64_t)left.size());
    left.insert(left.end(), l.begin(), l.begin() + (std::ptrdiff_t)take);
    if (ch > 1) right.insert(right.end(), r.begin(), r.begin() + (std::ptrdiff_t)take);
  }
  stb_vorbis_close(v);
  if (total <= 0) total = (int64_t)left.size();
  if (left.empty() || !(sr > 0)) { err = "the OGG file could not be read"; return false; }
  return true;
}

}  // namespace fn::files
