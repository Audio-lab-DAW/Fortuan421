// task AGC-1: dumps what the engine plays for AS1's 20 Proxima Centauri presets, for tools/native-lab/as_ref_more.py.
// It reuses the helpers and the render of native/instruments/tests/acen_check.cpp (same note, same length as its R4b check).
// Build it like acen_check (same objects and flags) with this file as the source instead; the script's header says how.
// Usage (from the repository's root): as_ref_dump OUTDIR   -> OUTDIR/<n>.f32 (L then R, float32) and OUTDIR/index.json
#define main acen_check_main
#include "../../native/instruments/tests/acen_check.cpp"
#undef main
#ifdef _WIN32
#include <direct.h>   // task NB: MinGW/MSVC mkdir takes no mode
#define AS_REF_MKDIR(d) _mkdir(d)
#else
#include <sys/stat.h>
#define AS_REF_MKDIR(d) mkdir(d, 0755)
#endif

int main(int argc, char** argv) {
    const std::string dir = argc > 1 ? argv[1] : "out-asref";
    AS_REF_MKDIR(dir.c_str());
    auto slurp = [](const char* p) { std::ifstream f(p); std::stringstream ss; ss << f.rdbuf(); return ss.str(); };
    const std::string ps = slurp("docs/alpha-centauri-presets.json"), rs = slurp("tools/as-lab/reference.json");
    JValue P, Rf; std::string err;
    if (ps.empty() || !parseJson(ps, P, err) || !parseJson(rs, Rf, err)) { std::fprintf(stderr, "as_ref_dump: run from the repository's root\n"); return 2; }
    const double sr = 44100; int n = 0;
    std::string idx = "[";
    for (const JValue& pr : P["presets"].a) {
        JValue o = P["defaults"];
        for (const auto& kv : pr["set"].o) { bool hit = false; for (auto& d : o.o) if (d.first == kv.first) { d.second = kv.second; hit = true; } if (!hit) o.o.push_back(kv); }
        const std::string name = pr["name"].str();
        const JValue& t = Rf["presets"][name]["test"];
        auto I = makeInstrument("acen"); I->prepare(sr); I->setJson(o); I->setTempo(t["bpm"].num(145));
        const bool warp = o["mode"].str() == "Warp", held = t["hold"].t == JValue::Number;
        const double dur = held ? t["hold"].n : warp ? 6.0 : 0.1, len = std::min(8.0, dur + 3.0);
        const int key = (int)t["key"].num(48);
        const Out r = render(*I, sr, {{0.01, dur, key, t["velocity"].num(127) / 127.0}}, len, 256);
        char fn[256]; std::snprintf(fn, sizeof fn, "%s/%d.f32", dir.c_str(), n);
        std::ofstream f(fn, std::ios::binary);
        f.write((const char*)r.L.data(), r.L.size() * sizeof(float)); f.write((const char*)r.R.data(), r.R.size() * sizeof(float));
        char m[512]; std::snprintf(m, sizeof m, "%s{\"name\":\"%s\",\"file\":\"%d.f32\",\"frames\":%zu,\"sr\":%d,\"key\":%d,\"f0mul\":%g}", n ? "," : "", name.c_str(), n, r.L.size(), (int)sr, key,
                                   (o["mode"].str() == "Hover" && o["sub"].num(-99) > -20) ? std::pow(2.0, o["suboct"].num(0)) : 1.0);
        idx += m; n++;
    }
    idx += "]";
    std::ofstream("" + dir + "/index.json") << idx << "\n";
    std::printf("as_ref_dump: %d presets written to %s\n", n, dir.c_str());
    return n == 20 ? 0 : 1;
}
