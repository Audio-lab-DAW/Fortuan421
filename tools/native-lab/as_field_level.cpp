// task API-2 (6 Dec): Proxima Centauri's Field level against the lab (tools/as-lab/reference.json, tuned_in_run_4,
// field_wet_against_dry_db: space 10, 25, 50, 75, 100). The lab sends a steady band of noise in full and compares the wet
// part's power (1 to 2 s) with the dry part's. Here: a held, bright Hover note (Tick-free, steady), rendered once with
// Space 0 and once with Space s (the same patch, the same seeded pattern); the wet part is the difference, the dry part
// the Space 0 render, with the emitters at the edge so the send is 1 (as the lab's 'sent in full'). Pass when every row is within 2 dB of the lab (the spectrum differs from the lab's noise band).
// It reuses the helpers and the render of native/instruments/tests/acen_check.cpp, like as_ref_dump.cpp.
// Build like acen_check with this file as the source, or by hand against the al_instruments objects:
//   g++ -O2 -std=c++17 -DLIBC_NAMESPACE=__llvm_libc_al -Inative/third_party/llvm-libc -Inative/third_party/llvm-libc/include \
//       tools/native-lab/as_field_level.cpp <build>/CMakeFiles/al_instruments.dir/*.o -o as_field_level
// Usage (from the repository's root): as_field_level   (exit 1 on a failure)
#define main acen_check_main
#include "../../native/instruments/tests/acen_check.cpp"
#undef main

int main() {
    auto slurp = [](const char* p) { std::ifstream f(p); std::stringstream ss; ss << f.rdbuf(); return ss.str(); };
    JValue Rf; std::string err;
    if (!parseJson(slurp("tools/as-lab/reference.json"), Rf, err)) { std::fprintf(stderr, "as_field_level: run from the repository's root\n"); return 2; }
    const JValue& want = Rf["tuned_in_run_4"]["field_wet_against_dry_db"];
    const double sr = 44100;
    // a steady, bright held tone: Hover, no Charge envelope, Stability 100 %, no Echo; key 72 keeps the energy over 150 Hz;
    // the emitters at the plate's top edge send in full (send = 0.3 + 0.7 x (x^2 + y^2), dsp doc 2.6), as the lab measures
    const std::string base = "\"mode\":\"Hover\",\"charge\":2,\"cenv\":0,\"stab\":100,\"echo\":0,\"shim\":0,\"sub\":-90,\"e1y\":100,\"e2y\":100,\"e3y\":100";
    // five keys (a tone can sit between the room's resonances; the lab's noise band covers many): power summed over them
    const int keys[5] = {66, 69, 72, 75, 78};
    std::vector<Out> d; for (int k : keys) d.push_back(run(base + ",\"space\":0", {{0.0, 2.5, k, 1.0}}, 2.5, sr, 256));
    const long a = (long)sr, b = (long)(2 * sr);
    double pd = 0; for (const Out& o : d) for (long i = a; i < b; i++) pd += (double)o.L[i] * o.L[i] + (double)o.R[i] * o.R[i];
    int n = 0;
    for (int sp : {10, 25, 50, 75, 100}) {
        char key[32]; std::snprintf(key, sizeof key, "space %d", sp);
        const double lab = want[key].num(1e9);
        double pw = 0; bool fin = true;
        for (int j = 0; j < 5; j++) {
            const Out w = run(base + ",\"space\":" + std::to_string(sp), {{0.0, 2.5, keys[j], 1.0}}, 2.5, sr, 256); fin = fin && finite(w);
            for (long i = a; i < b; i++) { const double l = (double)w.L[i] - d[j].L[i], r = (double)w.R[i] - d[j].R[i]; pw += l * l + r * r; }
        }
        const double got = 10 * std::log10(pw / (pd + 1e-30) + 1e-30);
        char m[200]; std::snprintf(m, sizeof m, "field level: Space %d %%: wet %.1f dB against dry (lab %.1f, within 2 dB)", sp, got, lab);
        ok(fin && std::fabs(got - lab) <= 2.0, m); n++;
    }
    ok(pd > 1e-6 && n == 5, "field level: the dry tone sounds and the lab has all five rows");
    std::printf("as_field_level: %s\n", fails ? "FAIL" : "PASS");
    return fails ? 1 : 0;
}
