// 421Thalamus (libthalamus), part of thalamus/engine.cpp: included there in order, not compiled alone (task NUI1).
static std::string formatsJson(uint32_t dev) {
    std::string s = "[";
    auto v = listPhysicalFormats(dev);
    for (size_t i = 0; i < v.size(); i++) s += std::string(i ? "," : "") + "{\"rate\":" + jnum(v[i].rate) + ",\"bits\":" + std::to_string(v[i].bits) + ",\"float\":" + tf(v[i].isFloat) + ",\"mixable\":" + tf(v[i].mixable) + ",\"channels\":" + std::to_string(v[i].channels) + "}";
    return s + "]";
}
static double ceilingOf(uint32_t dev) { std::lock_guard<std::mutex> g(E.ceilLock); auto it = E.ceiling.find(dev); return it == E.ceiling.end() ? -1 : it->second; }
static void raiseCeiling(uint32_t dev, double v) { if (!(v >= 0)) return; std::lock_guard<std::mutex> g(E.ceilLock); auto it = E.ceiling.find(dev); if (it == E.ceiling.end() || v > it->second) E.ceiling[dev] = v; }
static void stopRamp() { E.rampStop = true; if (E.rampThread.joinable()) E.rampThread.join(); E.rampStop = false; E.ramping = false; }

// task NB-R4 (review C10): a number from the page is used only when it is a plain finite number in range
static bool numArg(const Msg& m, const char* k, double lo, double hi, bool whole, double& out, std::string& err) {
    std::string raw = m.str(k); char* end = nullptr;
    double v = raw.empty() ? NAN : strtod(raw.c_str(), &end);
    if (raw.empty() || (end && *end) || !std::isfinite(v) || v < lo || v > hi || (whole && v != std::floor(v))) {
        err = std::string(k) + " must be " + (whole ? "a whole number" : "a number") + " from " + jnum(lo) + " to " + jnum(hi) + " (got " + (raw.empty() ? "nothing" : raw) + ")";
        return false;
    }
    out = v; return true;
}
