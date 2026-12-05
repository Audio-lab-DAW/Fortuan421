"""Task PW 3 (alengine 0.70): the displays of Compressor, Limiter, Gate, OTT and Multiband read 421Brain/421Thalamus.
Re-runnable: each edit checks its anchor once and is skipped when its marker is already there.
    python3 tools/perf/pw/pw3_native.py
"""
import os, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
def edit(rel, pairs):
    p = os.path.join(ROOT, rel); s = open(p).read(); o = s
    for mark, old, new in pairs:
        if new in s: continue   # already applied
        assert s.count(old) == 1, (rel, old[:80], s.count(old))
        s = s.replace(old, new)
    if s != o: open(p, "w").write(s); print("edited", rel)
    else: print("unchanged", rel)

M = "task PW 3"
edit("native/engine/core/device.h", [(M,
"    virtual std::vector<std::pair<std::string, double>> meters() const { return {}; }\n",
"    virtual std::vector<std::pair<std::string, double>> meters() const { return {}; }\n"
"    // task PW 3 (alengine 0.70): what the page's display of this device reads (the numbers its web worklet posts), for the meter\n"
"    // line's \"dr\". Writes at most 8 numbers into o and returns how many (0: nothing to report); seq counts the device's report\n"
"    // windows (one per window, so the page adds as many history entries as the web worklet would have posted). Read-only, no allocation.\n"
"    virtual int drRead(float* o, uint32_t& seq) const { (void)o; (void)seq; return 0; }\n")])
edit("native/engine/core/dev_dynamics.h", [
 (M + ": Lim",
 "        if (c >= 1024) { c = 0; lastIn = ip; lastOut = op; lastGain = mn; ip = op = 0; mn = 1; }\n    }\n    double lastIn = 0, lastOut = 0, lastGain = 1;\n",
 "        if (c >= 1024) { c = 0; lastIn = ip; lastOut = op; lastGain = mn; ip = op = 0; mn = 1; drSeq++; }\n    }\n    double lastIn = 0, lastOut = 0, lastGain = 1;\n"
 "    uint32_t drSeq = 0;   // task PW 3: Lim: the worklet's {i,o,g} every 1024 frames\n"
 "    int drRead(float* o, uint32_t& seq) const override { seq = drSeq; o[0] = (float)lastIn; o[1] = (float)lastOut; o[2] = (float)lastGain; return 3; }\n"),
 (M + ": Gate",
 "        if (c >= 512) { c = 0; lastLv = ml; lastG = mg; lastOpen = mo; mg = 1; ml = -120; mo = 0; }\n    }\n    double lastLv = -120, lastG = 1, lastOpen = 0;\n",
 "        if (c >= 512) { c = 0; lastLv = ml; lastG = mg; lastOpen = mo; mg = 1; ml = -120; mo = 0; drSeq++; }\n    }\n    double lastLv = -120, lastG = 1, lastOpen = 0;\n"
 "    uint32_t drSeq = 0;   // task PW 3: Gate: the worklet's {lv,g,open} every 512 frames\n"
 "    int drRead(float* o, uint32_t& seq) const override { seq = drSeq; o[0] = (float)lastLv; o[1] = (float)lastG; o[2] = (float)lastOpen; return 3; }\n"),
])
edit("native/engine/core/dev_mb.h", [(M,
"        if (cnt >= 2048) { for (int b = 0; b < 3; b++) { mG[b] = sumG[b] / cnt; mL[b] = pk[b]; sumG[b] = 0; pk[b] = 0; } cnt = 0; }\n    }\n",
"        if (cnt >= 2048) { for (int b = 0; b < 3; b++) { mG[b] = sumG[b] / cnt; mL[b] = pk[b]; sumG[b] = 0; pk[b] = 0; } cnt = 0; drSeq++; }\n    }\n"
"    uint32_t drSeq = 0;   // task PW 3: OTT / Multiband: the worklet's report {g:[3] mean gain dB, lv:[3] band peaks}, every 2048 frames here\n"
"    int drRead(float* o, uint32_t& seq) const override { seq = drSeq; for (int b = 0; b < 3; b++) { o[b] = (float)mG[b]; o[3 + b] = (float)mL[b]; } return 6; }\n")])
edit("native/engine/core/dev_comp.h", [(M,
"        if (makeup != 1.f) { gainFixed(makeup, oL, oL, n); gainFixed(makeup, oR, oR, n); }\n    }\n",
"        if (makeup != 1.f) { gainFixed(makeup, oL, oL, n); gainFixed(makeup, oR, oR, n); }\n"
"        {   // task PW 3: the input's peak per 1024 frames for the page's display (its analyser's live point); the sound is untouched\n"
"            float m = drPk; for (int i = 0; i < n; i++) { const float a = std::fabs(L[i]), b = (monoIn || !R) ? a : std::fabs(R[i]); if (a > m) m = a; if (b > m) m = b; }\n"
"            drPk = m; drC += n; if (drC >= 1024) { drC = 0; drLast = drPk; drPk = 0; drSeq++; }\n"
"        }\n    }\n"
"    float drPk = 0, drLast = 0; int drC = 0; uint32_t drSeq = 0;\n"
"    int drRead(float* o, uint32_t& seq) const override { seq = drSeq; o[0] = (float)k.reduction(); o[1] = drLast; return 2; }\n")])

edit("native/engine/engine_main.cpp", [
 (M + ": header",
 "// alengine 0.69 (task NP 21,",
 "// alengine 0.70 (task PW 3, the web engine rests while 421Brain plays): the meter line also carries \"dr\":{\"<fx id>\":[n, v...], ...}\n"
 "//   for the Compressor, Limiter, Gate, OTT and Multiband of every track whose page entry has an id: what each device's web worklet\n"
 "//   would have posted for its display (comp: reduction dB, input peak; limit: i, o, g; gate: lv, g, open; ott/mband: g1..g3 mean\n"
 "//   gain dB, lv1..lv3 band peaks), only when the device finished a new window since the last line (n: how many windows, at most 16).\n"
 "//   Live path only (an export never reports). 'caps' also answers \"devGr\":true. No message changed.\n"
 "// alengine 0.69 (task NP 21,"),
 (M + ": slots",
 "    std::atomic<uint64_t> mtMsgs{0}, mtUsSum{0}, mtUsMax{0}, mtPubNs{0}, mtPubs{0};\n",
 "    std::atomic<uint64_t> mtMsgs{0}, mtUsSum{0}, mtUsMax{0}, mtPubNs{0}, mtPubs{0};\n"
 "    // task PW 3 (alengine 0.70): at each hand-over the device's thread copies each chain slot's display report (Processor::drRead)\n"
 "    // here (no lock, no allocation); the meter thread sends the new ones as \"dr\" under the page's fx ids (drIds, made at load)\n"
 "    struct DrSlot { uint32_t seq; uint16_t node, slot; uint8_t n; float v[8]; };\n"
 "    static constexpr int DRN = 256;\n"
 "    DrSlot dr[DRN]; std::atomic<uint32_t> drN{0}; std::atomic<uint64_t> drSent{0};\n"
 "    std::vector<std::vector<std::string>> drIds;   // under mtIdM: node -> chain slot -> the page's fx id ('' = none)\n"),
 (M + ": hand-over",
 "            E.mtNodes.store((uint32_t)n, std::memory_order_relaxed);\n",
 "            E.mtNodes.store((uint32_t)n, std::memory_order_relaxed);\n"
 "            {   // task PW 3: the devices' display reports (read-only calls, a few per track)\n"
 "                uint32_t dn = 0;\n"
 "                for (int i = 0; i < n && dn < (uint32_t)Eng::DRN; i++) { BusNode& nd = g->nodes[i]; if (!nd.chain) continue;\n"
 "                    for (size_t k = 0; k < nd.chain->size() && k < 65535 && dn < (uint32_t)Eng::DRN; k++) { ChainSlot& s = nd.chain->slot(k); if (!s.on) continue;\n"
 "                        Eng::DrSlot& d = E.dr[dn]; uint32_t sq = 0; const int m = s.dev->proc().drRead(d.v, sq);\n"
 "                        if (m <= 0) continue; d.n = (uint8_t)std::min(m, 8); d.seq = sq; d.node = (uint16_t)i; d.slot = (uint16_t)k; dn++; } }\n"
 "                E.drN.store(dn, std::memory_order_relaxed);\n"
 "            }\n"),
 (M + ": ids",
 "        std::lock_guard<std::mutex> l(E.mtIdM); E.mtIds = ids + \"]\"; E.mtGen = E.gen;\n",
 "        std::vector<std::vector<std::string>> di; for (size_t i = 0; i < E.graph->nodes.size() && i < (size_t)Eng::MTN; i++) di.push_back(E.graph->nodes[i].slotIds);   // task PW 3\n"
 "        std::lock_guard<std::mutex> l(E.mtIdM); E.mtIds = ids + \"]\"; E.mtGen = E.gen; E.drIds.swap(di);\n"),
 (M + ": line",
 "        line += taps.line(rate);   // task NB FX run 47: the analysis devices\n",
 "        line += taps.line(rate);   // task NB FX run 47: the analysis devices\n"
 "        if (pg == gen) {   // task PW 3 (alengine 0.70): the devices' display reports that are new since the last line\n"
 "            if (drGen != gen) { std::lock_guard<std::mutex> l(E.mtIdM); drIdsL = E.drIds; drGen = gen; drSeen.clear(); }\n"
 "            std::string dr; const uint32_t dn = std::min<uint32_t>(E.drN.load(std::memory_order_relaxed), (uint32_t)Eng::DRN);\n"
 "            for (uint32_t j = 0; j < dn; j++) { const Eng::DrSlot& d = E.dr[j];\n"
 "                if (d.node >= drIdsL.size() || d.slot >= drIdsL[d.node].size()) continue; const std::string& id = drIdsL[d.node][d.slot];\n"
 "                if (id.empty() || !al::npsg::idOk(id)) continue;\n"
 "                const uint32_t key = (uint32_t)d.node << 16 | d.slot; auto it = drSeen.find(key);\n"
 "                const uint32_t was = it == drSeen.end() ? d.seq - 1 : it->second, dd = d.seq - was; if (!dd) continue; drSeen[key] = d.seq;\n"
 "                dr += (dr.empty() ? \"\" : \",\") + std::string(\"\\\"\") + id + \"\\\":[\" + std::to_string(std::min<uint32_t>(dd, 16));\n"
 "                for (int q = 0; q < d.n; q++) { char b[24]; snprintf(b, sizeof b, \",%.4g\", std::isfinite(d.v[q]) ? (double)d.v[q] : 0.0); dr += b; }\n"
 "                dr += \"]\"; }\n"
 "            if (!dr.empty()) { line += \",\\\"dr\\\":{\" + dr + \"}\"; E.drSent++; }\n"
 "        }\n"),
 (M + ": locals",
 "    TapRead taps;   // task NB FX run 47\n",
 "    TapRead taps;   // task NB FX run 47\n"
 "    std::vector<std::vector<std::string>> drIdsL; uint64_t drGen = UINT64_MAX; std::map<uint32_t, uint32_t> drSeen;   // task PW 3\n"),
 (M + ": caps",
 "\\\"devRead\\\":true}\");",
 "\\\"devRead\\\":true,\\\"devGr\\\":true}\");   // task PW 3: devGr"),
])
edit("native/engine/engine_main.cpp", [(M + ": ready",
 "\\\"engine\\\":\\\"alengine 0.69\\\"",
 "\\\"engine\\\":\\\"alengine 0.70\\\"")])
