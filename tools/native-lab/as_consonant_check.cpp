// task API (7 Dec): Proxima Centauri's consonants against the lab (tools/as-lab/reference.json, tuned_in_run_4,
// consonants: s t k p z sh before 'a', Language 0 and 100). The lab (run4_measure.py, part 2) speaks one syllable over
// 0.3 s at 110 Hz and compares the first 37.5 ms (the consonant) with 150 to 250 ms (the vowel): peak and RMS in dB.
// Here: mode Talk, the text '<c>a', one held note on key 45 (110 Hz), a flat amp envelope, the same two windows from
// the note's start. The engine's voice is not the lab's (envelope, Isotope), so the bar is wider than the presets':
// every row within 5 dB (peak and RMS) of the lab, and Language 0 -> 100 moves each consonant's RMS (against the vowel)
// the lab's way: the hisses (s, z, sh) come up, the stops (t, k, p) go down (the alien mouth turns them into ticks and chirps).
// First run (7 Dec, alengine 1.14): 11 of 12 rows within 3 dB; the k burst at Language 0 peaks 4.8 dB over the lab's.
// Build like as_field_level (native/instruments/CMakeLists.txt), or by hand against the al_instruments objects:
//   g++ -O2 -std=c++17 -DLIBC_NAMESPACE=__llvm_libc_al -Inative/third_party/llvm-libc -Inative/third_party/llvm-libc/include \
//       tools/native-lab/as_consonant_check.cpp <build>/native/instruments/CMakeFiles/al_instruments.dir/*.o -o as_consonant_check
// Usage (from the repository's root): as_consonant_check   (exit 1 on a failure)
#define main acen_check_main
#include "../../native/instruments/tests/acen_check.cpp"
#undef main

int main() {
    auto slurp = [](const char* p) { std::ifstream f(p); std::stringstream ss; ss << f.rdbuf(); return ss.str(); };
    JValue Rf; std::string err;
    if (!parseJson(slurp("tools/as-lab/reference.json"), Rf, err)) { std::fprintf(stderr, "as_consonant_check: run from the repository's root\n"); return 2; }
    const JValue& want = Rf["tuned_in_run_4"]["consonants"];
    const double sr = 44100, t0 = 0.05;
    // the lab's speaking patch (SPEAK in run4_measure.py): Core, Charge 1, no Charge envelope, Element 115 at 45 %, no drift
    const std::string base = "\"mode\":\"Talk\",\"iso\":\"Core\",\"ipos\":45,\"half\":100,\"charge\":1,\"cenv\":0,\"e115\":45,\"drift\":0,\"rand\":0,"
                             "\"talk\":100,\"aa\":0.001,\"ad\":2,\"as\":100,\"ar\":0.05,\"echo\":0,\"space\":0,\"shim\":0";
    struct Row { const char* name; const char* text; };
    const Row rows[6] = {{"s", "sa"}, {"t", "ta"}, {"k", "ka"}, {"p", "pa"}, {"z", "za"}, {"sh", "sha"}};
    auto dB = [](double v) { return 20 * std::log10(std::max(v, 1e-12)); };
    int n = 0; double rel[6][2], lab[6][2];
    for (int r = 0; r < 6; r++) for (int lang = 0; lang < 2; lang++) {
        const Out o = run(base + ",\"lang\":" + std::to_string(lang * 100) + ",\"text\":\"" + rows[r].text + "\"", {{t0, 0.3, 45, 1.0}}, t0 + 0.45, sr, 128);
        auto win = [&](double a, double b, double& pk, double& rm) {
            pk = 0; double s = 0; long n0 = (long)((t0 + a) * sr), n1 = (long)((t0 + b) * sr);
            for (long i = n0; i < n1; i++) { const double v = 0.5 * ((double)o.L[i] + o.R[i]); pk = std::max(pk, std::fabs(v)); s += v * v; }
            rm = std::sqrt(s / std::max(1L, n1 - n0));
        };
        double cp, cr, vp, vr; win(0, 0.0375, cp, cr); win(0.15, 0.25, vp, vr);
        const double gp = dB(cp) - dB(vp), gr = dB(cr) - dB(vr); rel[r][lang] = gr;
        char key[40]; std::snprintf(key, sizeof key, "consonant_%s_lang%d", rows[r].name, lang);
        const double lp = want[key]["peak_against_vowel_db"].num(1e9), lr = want[key]["rms_against_vowel_db"].num(1e9); lab[r][lang] = lr;
        char m[220]; std::snprintf(m, sizeof m, "consonant '%s', Language %d %%: peak %.1f dB, RMS %.1f dB against the vowel (lab %.1f, %.1f; within 5 dB)", rows[r].text, lang * 100, gp, gr, lp, lr);
        const bool good = finite(o) && vp > 1e-4 && std::fabs(gp - lp) <= 5.0 && std::fabs(gr - lr) <= 5.0;
        ok(good, m);
        n++;
    }
    for (int r = 0; r < 6; r++) {
        const double dg = rel[r][1] - rel[r][0], dl = lab[r][1] - lab[r][0];
        char m[200]; std::snprintf(m, sizeof m, "consonant '%s': Language 0 -> 100 moves its RMS against the vowel the lab's way (%+.1f dB, lab %+.1f)", rows[r].text, dg, dl);
        ok(dg * dl > 0, m);
    }
    ok(n == 12, "consonants: the lab has all twelve rows");
    std::printf("as_consonant_check: %s\n", fails ? "FAIL" : "PASS");
    return fails ? 1 : 0;
}
