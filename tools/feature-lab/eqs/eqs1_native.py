"""Task EQS S1 (alengine 0.80): the Pro EQ's live spectrum from 421Thalamus, the engine side.
Re-runnable: each edit checks its anchor once and is skipped when its new text is already there.
    python3 tools/feature-lab/eqs/eqs1_native.py
The spectrum itself is native/engine/core/eqs_spec.h (lane EQS's own file); here only the small hooks into dev_eq.h
(the spectrum part of the Pro EQ), the meter line, one command, 'caps', the version, the shell's command list and the build.
"""
import os
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
def edit(rel, pairs):
    p = os.path.join(ROOT, rel); s = open(p).read(); o = s
    for old, new in pairs:
        if new in s: continue   # already applied
        assert s.count(old) == 1, (rel, old[:90], s.count(old))
        s = s.replace(old, new)
    if s != o: open(p, "w").write(s); print("edited", rel)
    else: print("unchanged", rel)

edit("native/engine/core/dev_eq.h", [
 ('#include "device.h"\n',
  '#include "device.h"\n#include "eqs_spec.h"   // task EQS S1: the live spectrum (pre and post) for the page\'s display\n'),
 ("    explicit ProEQ(RenderContext& ctx) : sr(ctx.sampleRate) {}\n",
  "    explicit ProEQ(RenderContext& ctx) : sr(ctx.sampleRate), eqsC(&ctx) {}\n"
  "    // task EQS S1 (alengine 0.80): the live spectrum. The playing project's EQ with its page id (p._nbid) gets a ring (eqs_spec.h);\n"
  "    // while the page shows its display, process() copies its input and output there (reads only: the sound is the same)\n"
  "    RenderContext* eqsC = nullptr; std::shared_ptr<eqs::Ring> eqsR; eqs::Writer eqsW;\n"
  "    void ready() override { if (!eqsC || !eqsC->taps || eqsR) return; const JValue& id = p.at(\"_nbid\"); if (id.t == JValue::String && !id.s.empty()) eqsR = eqs::attach(id.s); }\n"),
 ("        NodeFloatState fz;   // denormals flushed\n        ensure();\n",
  "        NodeFloatState fz;   // denormals flushed\n        eqsW.pre(eqsR.get(), L, R, monoIn, n);   // task EQS S1\n        ensure();\n"),
 ("        if (monoOut) std::copy(oL, oL + n, oR);\n    }\n",
  "        if (monoOut) std::copy(oL, oL + n, oR);\n        eqsW.post(eqsR.get(), oL, oR, n);   // task EQS S1\n    }\n"),
])
edit("native/engine/engine_main.cpp", [
 ('#include "core/dev_tap.h"     // task NB FX run 47, the analysis devices\n',
  '#include "core/dev_tap.h"     // task NB FX run 47, the analysis devices\n#include "core/eqs_spec.h"    // task EQS S1: the Pro EQ\'s live spectrum\n'),
 ("// alengine 0.76 (task PW 5): {\"cmd\":\"click\"",
  "// alengine 0.80 (task EQS S1): the Pro EQ's live spectrum. New command {\"cmd\":\"eqspec\",\"ids\":\"<fx id>,<fx id>\",\"pre\":\"<fx id>,...\"}:\n"
  "//   the Pro EQs whose display the page shows (their page entries carry p._nbid; \"pre\": the ones drawn Pre+Post; asked again at least\n"
  "//   every 2 s, a list older than 6 s is dropped). The meter line then carries \"eqs\":{\"<fx id>\":[\"<post>\"(,\"<pre>\")]} about 30 times a\n"
  "//   second while that EQ plays: 200 log-spaced points 10 Hz..22 kHz, one byte each, dB = 12 - b / 2, base64 (core/eqs_spec.h:\n"
  "//   Blackman window, 4096 points, |X| / N as the web analyser). Live path only (never an export); the EQ's sound is untouched.\n"
  "//   The answer: {\"ok\":true,\"shown\":n,\"reports\":n,\"usPerReport\":x}. 'caps' also answers \"eqSpec\":true. No message changed.\n"
  "// alengine 0.76 (task PW 5): {\"cmd\":\"click\""),
 ("        line += taps.line(rate);   // task NB FX run 47: the analysis devices\n",
  "        line += taps.line(rate);   // task NB FX run 47: the analysis devices\n"
  "        line += al::eqs::reader().line(rate, [](const uint8_t* b, size_t n) { return base64(b, n); }, [](const std::string& s) { return jstr(s); });   // task EQS S1\n"),
 ('\\"instDr\\":true}");',
  '\\"instDr\\":true,\\"eqSpec\\":true}");'),
 ('        else if (c == "meters") {',
  '        else if (c == "eqspec") {   // task EQS S1 (alengine 0.80): the Pro EQs whose spectrum the page shows\n'
  '            const size_t k = al::eqs::ask(m.str("ids"), m.str("pre")); const al::eqs::Reader& q = al::eqs::reader();\n'
  '            say(re + "\\"ok\\":true,\\"shown\\":" + std::to_string(k) + ",\\"reports\\":" + std::to_string(q.reports) + ",\\"usPerReport\\":" + jnum(q.reports ? std::round(q.ns / 1e3 / q.reports * 10) / 10 : 0) + "}");\n'
  '        }\n'
  '        else if (c == "meters") {'),
 ('\\"engine\\":\\"alengine 0.79\\"', '\\"engine\\":\\"alengine 0.80\\"'),
])
edit("desktop/native-engine.js", [
 ("'where', 'click']);", "'where', 'click', 'eqspec']);"),
])
edit("native/CMakeLists.txt", [
 ("add_executable(aleqlincheck tests/eqlin_check.cpp)\ntarget_link_libraries(aleqlincheck PRIVATE al_jsmath al_fdlibm)\n",
  "add_executable(aleqlincheck tests/eqlin_check.cpp)\ntarget_link_libraries(aleqlincheck PRIVATE al_jsmath al_fdlibm)\n"
  "# task EQS S1: the Pro EQ's live spectrum (core/eqs_spec.h)\nadd_executable(aleqspeccheck tests/eqspec_check.cpp)\ntarget_link_libraries(aleqspeccheck PRIVATE al_jsmath al_fdlibm)\n"),
])
