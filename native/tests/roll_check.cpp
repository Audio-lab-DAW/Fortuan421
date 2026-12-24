// Psy Bass's roll (instruments/psybass.cpp) through the bus graph: a held note must sound exactly as the same steps written
// as notes in the clip. Also: accents, octaves, triplets, the gate, a start in the middle, the loop's wrap, tempo changes,
// block sizes, live switches, keys played while the transport stands, notes swapped while playing, and a note device before it.
//   build/alrollcheck
#include "../engine/mix/scene_load.h"
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>

using namespace al;
static int fails = 0, oks = 0;
static void ok(bool c, const std::string& what) { if (c) { oks++; printf("ok   %s\n", what.c_str()); } else { fails++; printf("FAIL %s\n", what.c_str()); } }
static std::string dir;
static double BPM = 120;
using Buf = std::vector<float>;

static std::string note(double s, double l, int p, double v = .8) { char b[96]; snprintf(b, sizeof b, "{\"s\":%.9g,\"l\":%.9g,\"p\":%d,\"v\":%g}", s, l, p, v); return b; }
static std::unique_ptr<BusGraph> load(const std::string& inst, const std::string& notes, int Q = 128, const std::string& fx = "", const std::string& extra = "") {
    const std::string f = dir + "/s.json";
    { std::ofstream o(f);
      o << "{\"sr\":48000,\"bpm\":" << BPM << "," << extra << "\"frames\":0,\"quantum\":128,\"nodes\":[{\"id\":\"a\",\"kind\":\"midi\",\"inst\":{\"preset\":\"psyb\"" << (inst.empty() ? "" : ",") << inst
        << "},\"fx\":[" << fx << "],\"clips\":[{\"s\":0,\"l\":32,\"off\":0,\"notes\":[" << notes << "]}]}],\"inputs\":{\"@master\":[{\"from\":\"a\"}]}}"; }
    std::unique_ptr<BusGraph> g(new BusGraph()); size_t fr = 0; std::string err; SceneOpts o; o.quantum = Q; o.lenient = true;
    if (!loadScene(f, *g, fr, {}, err, o)) { printf("FAIL load: %s\n", err.c_str()); fails++; }
    return g;
}
static void play(BusGraph& g, long from, long to, Buf& out) {
    Buf l((size_t)g.quantum), r((size_t)g.quantum);
    for (long f = from; f < to; f += g.quantum) { g.renderQuantum((size_t)f, l.data(), r.data()); out.insert(out.end(), l.begin(), l.end()); }
}
static long at(double beat) { return std::lround(beat * 48000 * 60 / BPM); }
static Buf run(const std::string& inst, const std::string& notes, double beats, double from = 0, int Q = 128, const std::string& fx = "", const std::string& extra = "") {
    auto g = load(inst, notes, Q, fx, extra); const long a = at(from) / Q * Q; if (a) g->seek((size_t)a); Buf o; play(*g, a, at(beats), o); return o;
}
static double diff(const Buf& a, const Buf& b, size_t from = 0) { double m = 0; const size_t n = std::min(a.size(), b.size()); for (size_t i = from; i < n; i++) m = std::max(m, (double)std::fabs(a[i] - b[i])); return m; }
static double peak(const Buf& a, long i, long j) { double m = 0; for (long k = std::max(0L, i); k < j && k < (long)a.size(); k++) m = std::max(m, (double)std::fabs(a[(size_t)k])); return m; }
// the steps that sound, as a line of 0 and 1, from the level at the start of each
static std::string heard(const Buf& a, int div, int n, double from = 0) { std::string s; for (int i = 0; i < n; i++) { const long f = at((double)i / div + from) - at(from); s += peak(a, f + 40, f + at(.12)) > .02 ? '1' : '0'; } return s; }
static std::string steps(const std::string& pat, int div, double beats, int p, double from = 0) {   // the same steps as notes
    std::string s; const int N = div * 4;
    for (int i = 0; i < beats * div; i++) { if (pat[(size_t)(i % N)] == '0' || (double)i / div < from - 1e-9) continue;
        int d = 1; while (pat[(size_t)((i + d) % N)] == '0' && (i + d) % div) d++;
        s += (s.empty() ? "" : ",") + note((double)i / div, (double)d / div, p); }
    return s;
}
int main() {
    const auto d = std::filesystem::temp_directory_path() / "alrollcheck"; std::filesystem::create_directories(d); dir = d.string();
    const std::string on = "\"pon\":true", K = "0111011101110111";
    for (double bpm : {120., 145., 187.3}) {
        BPM = bpm; const std::string t = " at " + std::to_string((int)bpm);
        const Buf w = run("", steps(K, 4, 8, 33), 8), r = run(on, note(0, 8, 33), 8);
        ok(peak(w, 0, (long)w.size()) > .1 && diff(w, r) < 1e-6, "one held note sounds as the written 16ths" + t);
        ok(diff(run("", steps("0010001000100010", 4, 8, 33), 8), run(on + ",\"pat\":\"0010001000100010\"", note(0, 8, 33), 8)) < 1e-6, "Offbeat: eighths after the kick" + t);
        for (int Q : {32, 64, 256}) ok(diff(r, run(on, note(0, 8, 33), 8, 0, Q)) < 1e-6, "the same in blocks of " + std::to_string(Q) + t);
    }
    BPM = 120;
    // triplets: a written note's gate counts 16ths, so only the times are compared
    ok(heard(run(on + ",\"pdv\":3,\"pat\":\"011011011011\"", note(0, 4, 33), 4), 3, 12) == "011011011011", "triplets: three steps a beat");
    ok(heard(run("", note(0, 4, 33), 4), 4, 4) == "1000", "Roll off: one gated note, as before");
    ok(diff(run("\"pat\":\"1111111111111111\",\"pdv\":3", note(0, 4, 33), 4), run("", note(0, 4, 33), 4)) == 0, "Roll off: the pattern changes nothing");
    {   // octave and accent
        const Buf a = run(on + ",\"pat\":\"1111111111111111\",\"poc\":\"0+-0000000000000\"", note(0, 1, 40), 1);
        const Buf b = run("", note(0, .25, 40) + "," + note(.25, .25, 52) + "," + note(.5, .25, 28) + "," + note(.75, .25, 40), 1);
        ok(diff(a, b) < 1e-6, "a step an octave up and one down");
        const std::string flat = ",\"sat\":0,\"vl\":0,\"vc\":0,\"acc\":6";
        const Buf c = run(on + flat + ",\"pat\":\"1000200010002000\",\"cut\":8000", note(0, 2, 40), 2);
        const double q = peak(c, at(1), at(1.2)) / peak(c, 0, at(.2)); ok(q > 1.7 && q < 2.3, "an accent of 6 dB is about twice as loud (" + std::to_string(q) + ")");
    }
    {   // without the gate a step lasts to the next one, and ends with its note
        const Buf a = run(on + ",\"go\":false,\"as\":1,\"pat\":\"1000100010001000\"", note(0, 1.5, 40), 3);
        ok(peak(a, at(.8), at(.9)) > .05, "no gate: the step lasts to the next beat");
        ok(peak(a, at(1.3), at(1.45)) > .05 && peak(a, at(1.7), at(3)) < 1e-3, "no gate: it ends with the held note");
    }
    ok(heard(run(on + ",\"pat\":\"1111111111111111\"", note(.1, 1, 33), 2), 4, 8) == "01111000", "a note off the grid starts with the next step and stops at its end");
    ok(heard(run(on + ",\"pat\":\"1111111111111111\"", note(0, .5, 33) + "," + note(1, .5, 33), 2), 4, 8) == "11001100", "no step at a note's end");
    {   // the newest key plays, then the one before again
        const Buf a = run(on, note(0, 4, 33) + "," + note(1, 1, 45), 4);
        std::string s; for (int i = 0; i < 16; i++) if (K[(size_t)i] != '0') s += (s.empty() ? "" : ",") + note(i / 4., .25, i / 4 == 1 ? 45 : 33);
        ok(diff(a, run("", s, 4)) < 1e-6, "the newest key plays, then the held one goes on");
    }
    {   // a start in the middle and the loop's wrap
        const Buf all = run(on, note(0, 16, 33), 8), mid = run(on, note(0, 16, 33), 8, 4);
        ok(diff(Buf(all.begin() + at(4) + at(.25), all.end()), Buf(mid.begin() + at(.25), mid.end())) < 1e-4, "started in the middle of the note: the roll goes on");
        auto g = load(on, note(0, 16, 33)); Buf o, x; play(*g, 0, 96000, o); g->seek(48000 / 128 * 128, 96000); play(*g, 48000, 96000, x);
        ok(heard(x, 4, 8) == "01110111", "after the loop's wrap the held note rolls on");
        auto h = load(on, note(0, 1, 33)); h->seek(48000); x.clear(); play(*h, 48000, 96000, x); ok(peak(x, 0, 48000) == 0, "a note that ended before the start stays silent");
        auto s = load(on, note(0, 16, 33)); s->seek(48000, -1, false); s->liveOnly = true; x.clear(); play(*s, 48000, 96000, x); ok(peak(x, 0, 48000) == 0, "a jump while the song stands starts nothing");
    }
    {   // switches while a note is held
        auto g = load("", note(0, 16, 33)); Buf o; play(*g, 0, 48000, o);
        g->nodes[0].inst->set("pon", 1); o.clear(); play(*g, 48000, 96000, o); ok(heard(o, 4, 8) == "01110111", "Roll switched on in a held note starts at once");
        g->nodes[0].inst->setText("pat", "0010001000100010"); o.clear(); play(*g, 96000, 144000, o); ok(heard(o, 4, 8) == "00100010", "another pattern is heard at once");
        g->nodes[0].inst->set("pon", 0); o.clear(); play(*g, 144000, 192000, o); ok(peak(o, 6000, 48000) < 1e-3, "Roll switched off stops it");
    }
    {   // keys while the transport stands
        auto g = load(on, ""); g->liveOnly = true; Buf o; play(*g, 0, 12800, o);
        o.clear(); g->nodes[0].nOn(0, 33, .8, -1, 128, g->sr); play(*g, 0, 48000, o);
        ok(heard(o, 4, 8) == "11101110", "a key played while the song stands: heard at once, then the pattern");
        o.clear(); g->nodes[0].nOff(0, 33, 128); play(*g, 0, 48000, o); ok(peak(o, 6000, 48000) < 1e-3, "let go: it stops");
    }
    {   // the clips swapped while playing
        auto g = load(on, note(0, 1, 33)); auto n = load(on, note(0, 1, 33) + "," + note(1.5, 8, 40)); Buf o; play(*g, 0, 48000, o);
        std::vector<NoteEv> v = n->nodes[0].notes; BusGraph::swapClips(g->nodes[0], &v, nullptr, 48000, 128, g->sr);
        o.clear(); play(*g, 48000, 96000, o); ok(heard(o, 4, 8) == "01110111", "a long note drawn over the playhead rolls from there");
    }
    {   // a tempo change inside the note, 90 bpm from the third beat: the steps stay on the song's beats
        const std::string tm = "\"tmap\":[[0,0,120],[2,2,120],[2.0000001,2,90]],"; auto line = [](double b) { return b < 2 ? b : 2 + (b - 2) / .75; };
        std::string w; for (int i = 0; i < 32; i++) if (K[(size_t)(i % 16)] != '0') w += (w.empty() ? "" : ",") + note(line(i / 4.), line((i + 1) / 4.) - line(i / 4.), 33);
        const Buf a = run("", w, 10, 0, 128, "", tm), b = run(on, note(0, line(8), 33), 10, 0, 128, "", tm);
        const double e = diff(a, b), flat = diff(b, run(on, note(0, 10, 33), 10)); ok(e < 1e-6 && flat > .05, "tempo changes: on the written 16ths (" + std::to_string(e) + ")");
    }
    {   // through a note device (Note Velocity at its defaults passes the notes on)
        const std::string fx = "{\"id\":\"x\",\"type\":\"nfilt\",\"on\":true,\"p\":{}}";
        ok(diff(run(on, note(0, 8, 33), 8), run(on, note(0, 8, 33), 8, 0, 128, fx)) < 1e-6, "with a note device before it");
        ok(heard(run(on, note(0, 16, 33), 6, 4, 128, fx), 4, 8, 4) == "01110111", "with a note device, started in the middle");
    }
    {   // the signature: a pattern does not make the instrument again, the filter type does
        auto sig = [&](const std::string& i) { return load(i, "")->nodes[0].instSig; };
        ok(sig("\"pat\":\"1\",\"poc\":\"+\",\"ppk\":\"own\"") == sig("\"pat\":\"0\"") && sig("\"ft\":\"12\"") != sig("\"ft\":\"24\""), "a new pattern keeps the playing instrument");
    }
    printf("%d ok, %d failed\n", oks, fails);
    return fails ? 1 : 0;
}
