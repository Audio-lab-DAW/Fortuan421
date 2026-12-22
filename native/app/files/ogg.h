// Fortuan Native: Ogg Vorbis files in (stb_vorbis). Shared by the song's import and the Sample browser.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace fn::files {
bool isOgg(const std::string& bytes);
// at most `maxFrames` frames into L and R (R is empty for a mono file); `total` = the length of the whole file
bool readOgg(const std::string& bytes, int64_t maxFrames, std::vector<float>& L, std::vector<float>& R, double& sr, int64_t& total, std::string& err);
}  // namespace fn::files
