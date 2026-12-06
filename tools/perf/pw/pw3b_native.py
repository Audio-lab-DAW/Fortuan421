"""Task PW 3b (alengine 0.71): the Ducker's display reads 421Thalamus (its trigger level and gain, as the web worklet posts them).
Re-runnable: each edit checks its anchor once and is skipped when its new text is already there.
    python3 tools/perf/pw/pw3b_native.py
"""
import os
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
def edit(rel, pairs):
    p = os.path.join(ROOT, rel); s = open(p).read(); o = s
    for mark, old, new in pairs:
        if new in s: continue
        assert s.count(old) == 1, (rel, mark, old[:80], s.count(old))
        s = s.replace(old, new)
    if s != o: open(p, "w").write(s); print("edited", rel)
    else: print("unchanged", rel)

M = "task PW 3b"
edit("native/engine/core/dev_nb.h", [
 (M + ": level",
  "            const double lev = gainToDb(det.tickPeak(std::max(std::fabs(xl), std::fabs(xr))));\n",
  "            const double kpk = det.tickPeak(std::max(std::fabs(xl), std::fabs(xr))), lev = gainToDb(kpk);\n"),
 (M + ": window",
  "            maxGr = std::max(maxGr, 1 - g);\n",
  "            maxGr = std::max(maxGr, 1 - g);\n"
  "            if (kpk > drK) drK = kpk; if (g < drG) drG = g;   // task PW 3b: the display's window (read only, the sound is untouched)\n"
  "            if (++drC >= 512) { drC = 0; drLK = drK; drLG = drG; drK = 0; drG = 1; drSeq++; }\n"),
 (M + ": read",
  "    std::vector<std::pair<std::string, double>> meters() const override { return {{\"duck\", gr}, {\"env\", env}}; }\n",
  "    std::vector<std::pair<std::string, double>> meters() const override { return {{\"duck\", gr}, {\"env\", env}}; }\n"
  "    // task PW 3b (alengine 0.71): what the web Ducker posts for its display every 512 frames: {k: the trigger's peak (linear, after\n"
  "    // its focus filter and gain), g: the lowest gain of the window}\n"
  "    double drK = 0, drG = 1, drLK = 0, drLG = 1; int drC = 0; uint32_t drSeq = 0;\n"
  "    int drRead(float* o, uint32_t& seq) const override { seq = drSeq; o[0] = (float)drLK; o[1] = (float)drLG; return 2; }\n"),
])
edit("native/engine/engine_main.cpp", [
 (M + ": header",
  "// alengine 0.70 (task PW 3, the web engine rests while 421Brain plays):",
  "// alengine 0.71 (task PW 3b): \"dr\" also carries the Ducker's display (duck: k the trigger's peak, linear, g the lowest gain, per\n"
  "//   512 frames, as its web worklet posts). 'caps' also answers \"devDuck\":true. No message changed.\n"
  "// alengine 0.70 (task PW 3, the web engine rests while 421Brain plays):"),
 (M + ": caps", "\\\"devGr\\\":true}\");   // task PW 3: devGr", "\\\"devGr\\\":true,\\\"devDuck\\\":true}\");   // task PW 3: devGr; PW 3b: devDuck"),
 (M + ": ready", "\\\"engine\\\":\\\"alengine 0.70\\\"", "\\\"engine\\\":\\\"alengine 0.71\\\""),
])
