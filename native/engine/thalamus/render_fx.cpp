// thal::renderFx (thalamus.h): Clip FX. A file of its own, so the engine's state and locks stay out of reach.
#include <mutex>

#include "../core/offline_fx.h"
#include "thalamus.h"

namespace thal {

std::string renderFx(const std::string& chainJson, std::vector<float>& L, std::vector<float>& R, double rate, double bpm) {
    al::JValue chain;
    std::string err;
    if (!al::parseJson(chainJson, chain, err)) return "chain: " + err;
    std::vector<std::string> skipped;
    al::renderFxOffline(chain, L, R, rate, bpm, &skipped);
    std::string out;
    for (auto& s : skipped) out += (out.empty() ? "" : ", ") + s;
    return out;
}

}  // namespace thal
