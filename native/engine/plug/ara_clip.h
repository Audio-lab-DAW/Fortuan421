// task ARA stage 2: one audio clip as the ARA host takes it (plain data, no SDK); see ara_link.h.
#pragma once
#include <memory>
#include <string>
#include <vector>

namespace al {
struct AraClip {   // one clip, in frames at the graph's rate (the buffers are already at that rate)
    long at = 0, off = 0, len = 0;
    std::shared_ptr<const std::vector<float>> L, R;
    std::string src;   // the sound file's name (the audio source's persistent id)
};
}  // namespace al
