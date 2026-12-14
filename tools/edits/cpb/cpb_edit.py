#!/usr/bin/env python3
"""Task CPB: the small sunk-in performance screen. Idempotent (every step is skipped when it is already in; the block is refreshed):
python3 tools/edits/cpb/cpb_edit.py"""
import os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
P = os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf8').read()
def rep(a, b):
    global s
    if b in s: return
    if s.count(a) != 1: sys.exit('anchor not found once: ' + a[:70] + ' x' + str(s.count(a)))
    s = s.replace(a, b)
block = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'cpb_block.js'), encoding='utf8').read()
# 1. the block, right after cpuBad
if '/* ===== task CPB (Ilja' in s:
    i = s.index('/* ===== task CPB (Ilja'); e = '/* ===== end task CPB ===== */\n'; j = s.index(e, i) + len(e)
    s = s[:i] + block + s[j:]
else:
    a = "function cpuBad(){"
    assert s.count(a) == 1
    j = s.index('\n', s.index(a))
    s = s[:j + 1] + block + s[j + 1:]
# 2. cpuFrame: no graph drawn into the hidden canvas, no redraw just because the history moved, the class goes through cpbSet
rep("&&!(DST2.n!==DST2.dn&&dsAC3())){const pop=$('#cpuPop')", "&&!(DST2.n!==DST2.dn&&dsAC3()&&!window.CPB_ON)){const pop=$('#cpuPop')")
rep("const bad=cpuBad();if(dsAC3()){dsT2Cpu(cv,bad)", "const bad=cpuBad();if(window.CPB_ON){/* task CPB: the box shows no graph */}else if(dsAC3()){dsT2Cpu(cv,bad)")
if "cpbSet(!!bad,now,load);const pop" not in s:
    rep("$('#cpu').classList.toggle('bad',!!bad);const pop=$('#cpuPop')", "cpbSet(!!bad,now);const pop=$('#cpuPop')")
    rep("cpbSet(!!bad,now);const pop=$('#cpuPop')", "cpbSet(!!bad,now,load);const pop=$('#cpuPop')")
# the old red frame and glow round the box are not for the new one
rep(".cpum.bad{border-color:#ff4d4d;box-shadow:0 0 8px rgba(255,77,77,.5)}", ".cpum.bad:not(.cpb){border-color:#ff4d4d;box-shadow:0 0 8px rgba(255,77,77,.5)}")
# 3. light engine: the screen is a lamp of the transport bar's room, and has the shared walls of the track screens
rep("{sel:'#tr',lit:'#bLogo.lspOn,'+GEN,", "{sel:'#tr',lit:'#bLogo.lspOn,#cpu.cpb,'+GEN,")
rep("'html body #hdrin .hdr .hb,html body #hdrin .hdr .vm,html body #hdrin .hdr .lfpw:not(.lfpf){box-shadow:0 1px 0",
    "'html body #hdrin .hdr .hb,html body #hdrin .hdr .vm,html body #hdrin .hdr .lfpw:not(.lfpf),html body #tr #cpu.cpb.cpb{box-shadow:0 1px 0")
rep("'html body #hdrin .hdr .hb::after,html body #hdrin .hdr .vm::after,html body #hdrin .hdr .lfpw:not(.lfpf)::after{content:\"\";",
    "'html body #hdrin .hdr .hb::after,html body #hdrin .hdr .vm::after,html body #hdrin .hdr .lfpw:not(.lfpf)::after,html body #tr #cpu.cpb.cpb::after{content:\"\";")
open(P, 'w', encoding='utf8').write(s)
print('ok')
