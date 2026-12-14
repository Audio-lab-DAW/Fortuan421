#!/usr/bin/env python3
"""Task CPB: the small lit performance box. Run on a clean index.html (idempotent): python3 tools/edits/cpb/cpb_edit.py"""
import os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
P = os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf8').read()
if 'task CPB (Ilja' in s:
    print('already applied'); sys.exit(0)
def rep(a, b):
    global s
    if s.count(a) != 1: sys.exit('anchor not found once: ' + a[:70] + ' x' + str(s.count(a)))
    s = s.replace(a, b)
block = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'cpb_block.js'), encoding='utf8').read()
# 1. the block, right after cpuBad
a = "function cpuBad(){"
i = s.index(a); assert s.count(a) == 1
j = s.index('\n', i)
s = s[:j + 1] + block + s[j + 1:]
# 2. cpuFrame: no graph drawn into the hidden canvas, no redraw just because the history moved, the class goes through cpbSet
rep("&&!(DST2.n!==DST2.dn&&dsAC3())){const pop=$('#cpuPop')", "&&!(DST2.n!==DST2.dn&&dsAC3()&&!window.CPB_ON)){const pop=$('#cpuPop')")
rep("const bad=cpuBad();if(dsAC3()){dsT2Cpu(cv,bad)", "const bad=cpuBad();if(window.CPB_ON){/* task CPB: the box shows no graph */}else if(dsAC3()){dsT2Cpu(cv,bad)")
rep("$('#cpu').classList.toggle('bad',!!bad);const pop=$('#cpuPop')", "cpbSet(!!bad,now);const pop=$('#cpuPop')")
# the old red glow round the box is not for the new one (the light engine throws its light)
rep(".cpum.bad{border-color:#ff4d4d;box-shadow:0 0 8px rgba(255,77,77,.5)}", ".cpum.bad:not(.cpb){border-color:#ff4d4d;box-shadow:0 0 8px rgba(255,77,77,.5)}")
# 3. light engine: the box is a lamp of the transport bar's room
rep("{sel:'#tr',lit:'#bLogo.lspOn,'+GEN,", "{sel:'#tr',lit:'#bLogo.lspOn,#cpu.cpb,'+GEN,")
open(P, 'w', encoding='utf8').write(s)
print('ok')
