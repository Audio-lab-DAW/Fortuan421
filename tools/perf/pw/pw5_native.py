"""Task PW 5 (alengine 0.76): the metronome's click played by 421Thalamus (engine/mix/pw_click.h).
Re-runnable: each edit checks its anchor once and is skipped when its new text is already there.
    python3 tools/perf/pw/pw5_native.py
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

M = "task PW 5"
edit("native/engine/engine_main.cpp", [
 (M + ": header",
  "// alengine 0.75 (task QS2 G3)",
  "// alengine 0.76 (task PW 5): {\"cmd\":\"click\",\"on\":true,\"hi\":b64,\"lo\":b64,\"at\":\"beat:1|2,...\",\"gain\":g} the metronome's click\n"
  "//   played by the engine while the project plays (engine/mix/pw_click.h), after the meters and the listening stage, never in an\n"
  "//   export; {\"cmd\":\"click\",\"gain\":g} level only, \"on\":false none, {\"cmd\":\"click\"} answers its counts. 'caps' also answers\n"
  "//   \"click\":true. No message changed.\n"
  "// alengine 0.75 (task QS2 G3)"),
 (M + ": include",
  "static al::np::Listen NPL;\n",
  "static al::np::Listen NPL;\n"
  "#include \"mix/pw_click.h\"   // task PW 5: the metronome's click in the engine\n"
  "static al::pw::Click PWK;\n"),
 (M + ": begin",
  "    BusGraph* g = E.graph;\n    applyParams(g);\n",
  "    BusGraph* g = E.graph;\n    PWK.begin(g && g->ctx.lineBpm() > 0 ? g->sr * 60.0 / g->ctx.lineBpm() : 0);   // task PW 5: a new click set, this callback's clicks\n    applyParams(g);\n"),
 (M + ": at",
  "        float a = E.qL[E.qRead], b = E.qR[E.qRead]; E.qRead++;\n",
  "        float a = E.qL[E.qRead], b = E.qR[E.qRead]; E.qRead++;\n"
  "        if (E.playing.load(std::memory_order_relaxed)) PWK.at(i, E.playFrame.load(std::memory_order_relaxed) - E.qFill + E.qRead - 1);   // task PW 5\n"),
 (M + ": mix",
  "        NPL.process(out[0], out[1], frames, E.rate.load());   // task NP 15b: after the meters' samples, as the web's MON\n",
  "        NPL.process(out[0], out[1], frames, E.rate.load());   // task NP 15b: after the meters' samples, as the web's MON\n"
  "        PWK.mix(out[0], out[1], frames);   // task PW 5: the click, past the meters and the listening stage (as the web click)\n"),
 (M + ": command",
  "        else if (c == \"where\") {   // task NP 22",
  "        else if (c == \"click\") {   // task PW 5 (alengine 0.76): the metronome's click in the engine\n"
  "            std::string e; bool ok = true;\n"
  "            if (m.has(\"gain\")) { const double gn = m.num(\"gain\", -1); if (!std::isfinite(gn) || gn < 0 || gn > 4) { ok = false; e = \"gain is 0 to 4\"; } }\n"
  "            al::pw::ClickSet* S = nullptr;\n"
  "            if (ok && m.has(\"on\")) {\n"
  "                S = new al::pw::ClickSet();\n"
  "                if (m.flag(\"on\")) ok = al::pw::clickB64(m.str(\"hi\"), S->s[0], e) && al::pw::clickB64(m.str(\"lo\"), S->s[1], e) && al::pw::clickAt(m.str(\"at\"), *S, e);\n"
  "            }\n"
  "            if (!ok) { delete S; say(re + \"\\\"ok\\\":false,\\\"error\\\":\" + jstr(e) + \"}\"); continue; }\n"
  "            if (m.has(\"gain\")) PWK.gain.store((float)m.num(\"gain\", 0.5));\n"
  "            size_t nb = S ? S->b.size() : 0; if (S) PWK.hand(S);\n"
  "            say(re + \"\\\"ok\\\":true,\\\"clicks\\\":\" + std::to_string(nb) + \",\\\"sets\\\":\" + std::to_string(PWK.sets.load()) + \",\\\"taken\\\":\" + std::to_string(PWK.taken.load()) + \",\\\"fired\\\":\" + std::to_string(PWK.fired.load()) + \",\\\"gain\\\":\" + jnum(PWK.gain.load()) + \"}\"); }\n"
  "        else if (c == \"where\") {   // task NP 22"),
 (M + ": caps", "\\\"where\\\":true}\");", "\\\"where\\\":true,\\\"click\\\":true}\");"),
 (M + ": ready", "\\\"engine\\\":\\\"alengine 0.75\\\"", "\\\"engine\\\":\\\"alengine 0.76\\\""),
])
edit("tools/native-lab/ci_local.sh", [
 (M + ": check",
  "  \"np_where_check:out-npwhere\"",
  "  \"pw_click_check:out-pwclick\"   # task PW 5: the metronome's click in the engine, on its beats' frames, past the meters, off = bit for bit\n"
  "  \"np_where_check:out-npwhere\""),
])
edit("desktop/native-engine.js", [
 (M + ": command",
  "'listen', 'where']);",
  "'listen', 'where', 'click']);   // click: task PW 5 (alengine 0.76), the metronome's click in the engine\n//"),
])
