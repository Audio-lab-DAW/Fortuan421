// Fortuan Native (task NUI stage 4): files compiled into the program (cmake/Embed.cmake): the bundled fonts (Inter,
// JetBrains Mono) and the page's theme files (themes/*.tokens.json).
#pragma once
#include <cstddef>
#include <cstring>

namespace fn::res {
struct Blob {
  const char* name;
  const unsigned char* data;
  size_t size;
};
extern const Blob kBlobs[];  // ends with {nullptr, nullptr, 0}
inline const Blob* find(const char* name) {
  for (const Blob* b = kBlobs; b->name; ++b)
    if (!std::strcmp(b->name, name)) return b;
  return nullptr;
}
}  // namespace fn::res
