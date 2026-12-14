#!/usr/bin/env python3
"""Task MBS: the Mixer button as a sunk-in live screen. Idempotent (each step is skipped when already in; the block is refreshed):
python3 tools/edits/mbs/mbs_edit.py"""
import os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
P = os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf8').read()
def rep(a, b):
    global s
    if b in s: return
    if s.count(a) != 1: sys.exit('anchor not found once: ' + a[:80] + ' x' + str(s.count(a)))
    s = s.replace(a, b)
block = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'mbs_block.js'), encoding='utf8').read()
# 1. the block, right before meters()
if '/* ===== task MBS (Ilja' in s:
    i = s.index('/* ===== task MBS (Ilja'); e = '/* ===== end task MBS ===== */\n'; j = s.index(e, i) + len(e)
    s = s[:i] + block + s[j:]
else:
    a = "\nfunction meters(dt){"
    assert s.count(a) == 1
    s = s.replace(a, "\n" + block + "function meters(dt){")
# 2. meters(): the level goes to the light, the bars are drawn the new way on a clear canvas
rep("MT2.l=dl;MT2.r=dr;\n", "MT2.l=dl;MT2.r=dr;mbsLv(dl,dr);/* task MBS: the Mixer button's light follows the level */\n")
rep("+'|'+dsAC3(),same=mk===meters.k;", "+'|'+dsAC3()+(window.MBS_K||''),same=mk===meters.k;")
rep("if(!same){g.fillStyle='#050608';g.fillRect(0,0,w,h);", "if(!same){if(window.MBS_ON)g.clearRect(0,0,w,h);else{g.fillStyle='#050608';g.fillRect(0,0,w,h)}")
rep("if(dsAC3())dsT2Mtr(g,w,h,sx);else{/* task DS-T2: TM1 above */", "if(window.MBS_ON)mbsDraw(g,w,h,sx,bar,bh);else if(dsAC3())dsT2Mtr(g,w,h,sx);else{/* task DS-T2: TM1 above */")
# 3. light engine: the screen is a lamp of the bar's room with the shared walls; a 'live' lamp's lights take their strength and colour from two numbers on the layer
rep("lit:'#bLogo.lspOn,#cpu.cpb,'+GEN,", "lit:'#bLogo.lspOn,#cpu.cpb.bad,#mBtn.mbs,'+GEN,")
rep("html body #hdrin .hdr .lfpw:not(.lfpf),html body #tr #cpu.cpb.cpb{box-shadow:0 1px 0", "html body #hdrin .hdr .lfpw:not(.lfpf),html body #tr #cpu.cpb.cpb,html body #tr#tr#tr .mgrp.mbsG #mBtn#mBtn.mbs{box-shadow:0 1px 0")
rep("html body #hdrin .hdr .lfpw:not(.lfpf)::after,html body #tr #cpu.cpb.cpb::after{content:\"\";", "html body #hdrin .hdr .lfpw:not(.lfpf)::after,html body #tr #cpu.cpb.cpb::after,html body #tr#tr#tr .mgrp.mbsG #mBtn#mBtn.mbs::after{content:\"\";")
rep("b.w=b.h=s;b.rad='50%';b.bulb=true}\n", "b.w=b.h=s;b.rad='50%';b.bulb=true}\n   /* task MBS hook: a live lamp (data-lsp-live=\"name\"): its lights are laid out once; --lv-<name>A (strength) and --lv-<name>C (colour) on the room's light layer turn them, with no light pass */\n   if(d.lspLive){const n=d.lspLive.replace(/[^\\w-]/g,''),c0=/--lspC:([^;]+);/.exec(b.col||'');b.col='--lspC:var(--lv-'+n+'C,'+(c0?c0[1]:G)+');opacity:var(--lv-'+n+'A,1);'}\n")
# 4. 05:36 Ilja: the clip flash glows less (a weaker lamp while the Mixer button is the screen)
if "m.dataset.lspBoost='8';" in s: rep("m.dataset.lspBoost='8';", "m.dataset.lspBoost=window.MBS_ON?'1':'8';")
rep("m.dataset.lspBoost=window.MBS_ON?'2':'8';", "m.dataset.lspBoost=window.MBS_ON?'1':'8';")
open(P, 'w', encoding='utf8').write(s)
print('ok')

