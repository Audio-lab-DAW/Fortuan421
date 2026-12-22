// The Ducker (dev_nb.h): the plain duck, "Only this band" (bd) and the Spectral focus (fo "spec"), as in the web app's worklet:
// the band around Focus goes down and the rest stays; Spectral lowers only the bands where the trigger plays, is a clean delay
// of one frame while nothing ducks, and reports that delay; clean in any block size; the display report.   build/alduckcheck
#include "../engine/core/dev_nb.h"
#include "../engine/core/json_value.h"
#include <cstdio>
#include <cstdlib>

using namespace al;
static const double SR = 48000;
static int fails = 0, total = 0;
static void check(const char* name, bool ok, double v) { total++; if (!ok) fails++; printf("%s %-66s %.6g\n", ok ? "ok  " : "FAIL", name, v); }
static JValue jv(const std::string& s) { JValue v; std::string e; if (!parseJson(s, v, e)) { fprintf(stderr, "bad json %s\n", s.c_str()); exit(2); } return v; }
static std::vector<float> tones(std::initializer_list<double> hz, double amp) {
    std::vector<float> t((size_t)(2 * SR)); for (size_t i = 0; i < t.size(); i++) for (double f : hz) t[i] += (float)(amp * std::sin(2 * M_PI * f * i / SR)); return t;
}
static double level(const std::vector<float>& x, double hz) {   // dB over the second second
    const size_t a = (size_t)SR, b = (size_t)(2 * SR); double c = 0, s = 0;
    for (size_t i = a; i < b; i++) { c += x[i] * std::cos(2 * M_PI * hz * i / SR); s += x[i] * std::sin(2 * M_PI * hz * i / SR); }
    return 20 * std::log10(std::max(1e-9, std::sqrt(c * c + s * s) / ((b - a) / 2.0)));
}
struct Out { std::vector<float> l; int lat = 0; float k = 0, g = 1; };
static Out run(const std::string& p, const std::vector<float>& in, const std::vector<float>& key, int block = 128) {
    RenderContext c; c.sampleRate = SR; nb::Duck d(c); d.init(jv(p)); d.ready();
    Out o; o.l.assign(in.size(), 0); std::vector<float> r(in.size());
    d.keyL = key.data(); d.keyR = key.data();
    for (size_t i = 0; i < in.size(); i += (size_t)block) { const int m = (int)std::min<size_t>((size_t)block, in.size() - i); d.keyPos = (int)i; d.process(&in[i], &in[i], &o.l[i], &r[i], m); }
    o.lat = d.addedLatency(); uint32_t q; float v[8]; d.drRead(v, q); o.k = v[0]; o.g = v[1]; return o;
}

int main() {
    const auto in = tones({100, 3000}, .2), kick = tones({100}, .7), none = std::vector<float>(in.size(), 0.f);
    const std::string on = "\"amt\":90,\"th\":-30,\"at\":1,\"hd\":30,\"rl\":200";
    const double full = 20 * std::log10(.2);
    Out o = run("{" + on + ",\"fo\":\"all\"}", in, kick);
    check("duck_all_of_it_goes_down_20_dB (100 Hz)", std::fabs(level(o.l, 100) - full + 20) < .5, level(o.l, 100) - full);
    check("duck_all_of_it_goes_down_20_dB (3 kHz)", std::fabs(level(o.l, 3000) - full + 20) < .5, level(o.l, 3000) - full);
    check("duck_report_gain", std::fabs(o.g - .1) < .02, o.g);
    o = run("{" + on + ",\"fo\":\"band\",\"ff\":100,\"bd\":true}", in, kick);
    check("only_this_band_ducks_the_band (100 Hz)", level(o.l, 100) - full < -15, level(o.l, 100) - full);
    check("only_this_band_leaves_the_rest (3 kHz)", std::fabs(level(o.l, 3000) - full) < .3, level(o.l, 3000) - full);
    o = run("{" + on + ",\"fo\":\"band\",\"ff\":100,\"bd\":true}", in, none);
    double worst = 0; for (size_t i = 0; i < in.size(); i++) worst = std::max(worst, (double)std::fabs(o.l[i] - in[i]));
    check("only_this_band_without_a_trigger_changes_nothing", worst < 1e-6, worst);
    o = run("{" + on + ",\"fo\":\"spec\"}", in, none);
    worst = 0; for (size_t i = 4096; i < in.size(); i++) worst = std::max(worst, (double)std::fabs(o.l[i] - in[i - (size_t)o.lat]));
    check("spectral_reports_its_delay (samples)", o.lat == 1024, o.lat);
    check("spectral_without_a_trigger_is_a_clean_delay", worst < 1e-5, worst);
    o = run("{" + on + ",\"fo\":\"spec\"}", in, kick);
    check("spectral_ducks_where_the_trigger_plays (100 Hz)", level(o.l, 100) - full < -12, level(o.l, 100) - full);
    check("spectral_leaves_the_rest (3 kHz)", std::fabs(level(o.l, 3000) - full) < .3, level(o.l, 3000) - full);
    const Out p = run("{" + on + ",\"fo\":\"spec\"}", in, kick, 31);
    worst = 0; for (size_t i = 0; i < in.size(); i++) worst = std::max(worst, (double)std::fabs(o.l[i] - p.l[i]));
    check("spectral_same_in_blocks_of_31", worst < 1e-6, worst);
    o = run("{" + on + ",\"fo\":\"spec\",\"ls\":true}", in, kick);
    check("spectral_hear_the_trigger (100 Hz)", std::fabs(level(o.l, 100) - 20 * std::log10(.7)) < .3 && level(o.l, 3000) < -60, level(o.l, 100));
    o = run("{" + on + ",\"fo\":\"spec\",\"la\":5}", in, none);
    check("spectral_and_look_ahead_delay (samples)", o.lat == 1264, o.lat);
    printf("duck_check: %d of %d passed\n", total - fails, total);
    return fails ? 1 : 0;
}
