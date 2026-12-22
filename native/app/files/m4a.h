// Fortuan Native: M4A files in (AAC sound, FAAD2). Shared by the song's import and the Sample browser.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace fn::files {
bool isM4a(const std::string& bytes);  // an MP4 file, or bare AAC (.aac)
// at most `maxFrames` frames into L and R (R is empty for a mono file); `total` = the length of the whole file. The
// encoder's silence at both ends is taken off when the file says how long it is, so loops stay in time.
bool readM4a(const std::string& bytes, int64_t maxFrames, std::vector<float>& L, std::vector<float>& R, double& sr, int64_t& total, std::string& err);
}  // namespace fn::files
