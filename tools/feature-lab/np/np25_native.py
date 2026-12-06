#!/usr/bin/env python3
"""Task NP 25 (lane V): the Voice device's Live button in 421Thalamus (alengine 0.89). Engine and shell side, anchored and
re-runnable.   python3 tools/feature-lab/np/np25_native.py   (from the repository root)
New: the command {"cmd":"vxin","tracks":"[{id, ch, mode, armed, gain}]","uid"} = 'monitor' that also takes mode "add": the
input (one channel, or two averaged) times gain is ADDED to the track's own sound before its chain, on any track (audio or
instrument), crossfaded over 64 frames. 'caps' answers voiceIn:true. The existing 'monitor' message is unchanged."""
import os
R = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
def edit(path, pairs, mark):
    p = os.path.join(R, path); s = open(p, encoding='utf-8').read()
    if mark in s: print('already', path); return
    for a, b in pairs:
        assert s.count(a) == 1, (path, s.count(a), a[:90])
        s = s.replace(a, b)
    open(p, 'w', encoding='utf-8').write(s); print('ok', path)

M = 'task NP 25'
edit('native/engine/mix/bus_graph.h', [
 ('    bool monOn = false; int monC0 = 0, monC1 = 0; float monG = 0;\n',
  '    bool monOn = false; int monC0 = 0, monC1 = 0; float monG = 0;\n'
  '    // task NP 25 (alengine 0.89): mode "add" (the Voice device\'s Live): the input times monGain is added to the track\'s sound\n'
  '    bool monAdd = false; float monGain = 1.f;\n'),
 ('            if (nd.inst->wantsInput()) {   // task NP 13: a monitored instrument that listens (the Sing Synth): this quantum\'s input, mono\n                if (monIn && nd.monOn) {',
  '            if (nd.inst->wantsInput()) {   // task NP 13: a monitored instrument that listens (the Sing Synth): this quantum\'s input, mono\n                if (monIn && nd.monOn && !nd.monAdd) {   // task NP 25: not in mode "add"'),
 ('        if (monIn && (nd.monOn || nd.monG > 0.f) && !nd.inst) {   // task NB, input monitoring: the input in place of the source\n',
  '        if (monIn && nd.monAdd && (nd.monOn || nd.monG > 0.f)) {   // task NP 25: mode "add": the input (mono) added to the track\'s sound\n'
  '            if (mono) { for (int i = 0; i < Q; i++) R[i] = L[i]; mono = false; }\n'
  '            const float tg = nd.monOn ? 1.f : 0.f; float gm = nd.monG; const bool k0 = nd.monC0 < monCh, k1 = nd.monC1 < monCh && nd.monC1 != nd.monC0;\n'
  '            for (int i = 0; i < Q; i++) {\n'
  '                gm = tg > gm ? std::min(tg, gm + 1.f / 64) : std::max(tg, gm - 1.f / 64);\n'
  '                const float* f = monIn + (size_t)i * monStride;\n'
  '                const float x = (k0 && k1 ? .5f * (f[nd.monC0] + f[nd.monC1]) : k0 ? f[nd.monC0] : k1 ? f[nd.monC1] : 0.f) * nd.monGain * gm;\n'
  '                L[i] += x; R[i] += x;\n'
  '            }\n'
  '            nd.monG = gm;\n'
  '        } else\n'
  '        if (monIn && (nd.monOn || nd.monG > 0.f) && !nd.inst) {   // task NB, input monitoring: the input in place of the source\n'),
], M)
edit('native/engine/engine_main.cpp', [
 ('// alengine 0.87 (task QS2 T2):',
  '// alengine 0.89 (task NP 25, the Voice device\'s Live in 421Thalamus): {"cmd":"vxin",...} = \'monitor\' (same list, same answer) that\n'
  '//   also takes mode "add" with "gain" (0..4): the input (ch: one channel, or two averaged) times gain is ADDED to the track\'s own\n'
  '//   sound before its chain, on audio and instrument tracks alike (an instrument that listens does not get it), crossfaded over\n'
  '//   64 frames. The page sends the whole list through \'vxin\' only while a Voice is Live. \'caps\' answers voiceIn:true. \'monitor\'\n'
  '//   is unchanged (it skips "add").\n'
  '// alengine 0.87 (task QS2 T2):'),
 ('    struct MonSlot { char id[48] = {}; int c0 = 0, c1 = 0, mode = 0; bool armed = false; };',
  '    struct MonSlot { char id[48] = {}; int c0 = 0, c1 = 0, mode = 0; bool armed = false; float gain = 1.f; };   // task NP 25: mode 3 = "add", gain'),
 ('        const bool on = in && (m.mode == 1 || (m.mode == 2 && m.armed && (!play || rec)));',
  '        const bool on = in && (m.mode == 1 || m.mode == 3 || (m.mode == 2 && m.armed && (!play || rec)));   // task NP 25: 3 = "add"'),
 ('        nd.monOn = on; nd.monC0 = m.c0; nd.monC1 = m.c1;\n',
  '        nd.monOn = on; nd.monC0 = m.c0; nd.monC1 = m.c1;\n'
  '        if (on) { nd.monAdd = m.mode == 3; nd.monGain = m.gain; }   // task NP 25 (kept while fading out)\n'),
 ('static std::string monitorCmd(const Msg& m) {', 'static std::string monitorCmd(const Msg& m, bool addOk = false) {   // task NP 25: addOk for \'vxin\''),
 ('        if (md != "in" && md != "auto") continue;   // "off": not listed\n        memcpy(x.id, id.c_str(), id.size() + 1); x.mode = md == "in" ? 1 : 2;',
  '        if (md != "in" && md != "auto" && !(addOk && md == "add")) continue;   // "off": not listed\n'
  '        if (t["gain"].t == JValue::Number) x.gain = (float)std::max(0.0, std::min(4.0, t["gain"].n));   // task NP 25\n'
  '        memcpy(x.id, id.c_str(), id.size() + 1); x.mode = md == "in" ? 1 : md == "add" ? 3 : 2;'),
 ('        else if (c == "monitor") say(re + monitorCmd(m) + "}");   // alengine 0.17, input monitoring\n',
  '        else if (c == "monitor") say(re + monitorCmd(m) + "}");   // alengine 0.17, input monitoring\n'
  '        else if (c == "vxin") say(re + monitorCmd(m, true) + "}");   // task NP 25 (alengine 0.89): monitoring with mode "add"\n'),
 ('"devOut2\\":true}");', '"devOut2\\":true,\\"voiceIn\\":true}");   // task NP 25: voiceIn'),
 ('"engine\\":\\"alengine 0.88\\"', '"engine\\":\\"alengine 0.89\\"'),
], M)
edit('desktop/native-engine.js', [
 ("'where', 'click', 'eqspec']);", "'where', 'click', 'eqspec', 'vxin']);   // vxin: task NP 25 (alengine 0.89), 'monitor' with mode \"add\" (the Voice's Live)"),
], M)
