#!/usr/bin/env python3
"""Task LSP MX 2 (Ilja, 10 Dec 2026, 07:37): the same lit texture on the devices panel (over the frosted glass behind the devices) and on the
transport bar's background, part of the light engine. Patches tools/edits/taskLSP8_block.js; then run tools/edits/taskLSP_sync.py."""
import io, os, sys
P = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskLSP8_block.js')
s = io.open(P, encoding='utf-8').read()
if 'task LSP MX 2' in s: sys.exit('already applied')
def rep(a, b, n=1):
    global s
    assert s.count(a) == n, (a[:80], s.count(a)); s = s.replace(a, b)
# rooms: own = the room's own background is a matte surface with the grain too (its other flats are holes in it); open = the lit grain
# is not cut at a surface's edge; matte = every lamp of the room lights the room's own background (the transport buttons sit in glass pills)
rep("{sel:'#fxin'}", "{sel:'#fxin',own:true,open:true}/* task LSP MX 2 (Ilja, 10 Dec 07:37): texture over the glass behind the devices too, lit by every lamp */")
rep("{sel:'#tr',lit:'#bLogo.lspOn,'+GEN}", "{sel:'#tr',lit:'#bLogo.lspOn,'+GEN,own:true,open:true,matte:true}/* task LSP MX 2: the transport bar's background takes the texture and the light */")
rep("const flats=fx.matches(FLAT)?[fx]:[...fx.querySelectorAll(FLAT)];", "const flats=fx.matches(FLAT)?[fx]:(room.own?[fx]:[]).concat([...fx.querySelectorAll(FLAT)]);")
rep("const M=L.frame?['matte',fx]:lspMat(L.el,fx),", "const M=L.frame||room.matte?['matte',fx]:lspMat(L.el,fx),")
rep("const list=sub.concat(scr.filter(c=>c.w*c.h<g.w*g.h*.6),ALL).filter(b=>sfE.contains(b.el))",
    "const list=sub.concat(scr.filter(c=>c.w*c.h<g.w*g.h*.6),ALL,sfE===fx&&room.own?flats.filter(f=>f!==fx).map(f=>Object.assign(loc(f.getBoundingClientRect()),{el:f})):[]).filter(b=>sfE.contains(b.el))")
rep("let gl=false;for(let p=sfE;p&&p!==fx.parentElement;", "let gl=false;if(!(sfE===fx&&room.own))for(let p=sfE;p&&p!==fx.parentElement;")
rep("['#mixWin .mx .mxi',-2]", "['#tr .mpat',-1.5]/* task LSP MX 2: the metronome's beat screen, no grain in it */,['#mixWin .mx .mxi',-2]")
# the grain of these rooms as strong as the Mixer's (task LSP MX), the lit grain too
rep("   S+' .lspL .lspF{opacity:.11}'+", "   S+' .lspL .lspF{opacity:.11}'+'#fxin>.lspL .lspF,#tr>.lspL .lspF{opacity:.11}#fxin>.lspL .lspG>b,#tr>.lspL .lspG>b{opacity:.55}'+")
io.open(P, 'w', encoding='utf-8', newline='').write(s)
print('ok')
# --- the Mixer's own part of the light engine block follows tools/edits/taskLSPMX_part.js (swap it in when it changed)
s = io.open(P, encoding='utf-8').read()
A = " /* ===== task LSP MX (Ilja, 10 Dec 2026): the Mixer channels"
E = " if(document.readyState==='loading')document.addEventListener('DOMContentLoaded',lspStart);else lspStart()})();\n"
a = s.index(A); b = s.index(E)
s = s[:a] + io.open(os.path.join(os.path.dirname(P), 'taskLSPMX_part.js'), encoding='utf-8').read() + s[b:]
io.open(P, 'w', encoding='utf-8', newline='').write(s)
# --- index.html (main block): the switch for the engine block, the Mixer 5 % smaller, window drags that follow a zoomed window
I = os.path.join(os.path.dirname(P), '..', '..', 'index.html'); t = io.open(I, encoding='utf-8').read()
M = "{const _s=mxeSync;mxeSync=function(){if(UI.lspMx===false)return _s.apply(this,arguments);const w=document.getElementById('mixWin');if(w&&w.classList.contains('mxe'))w.classList.remove('mxe')}}\n"
if 'LSP_MX_OFF' not in t:
    assert t.count(M) == 1
    t = t.replace(M, M + """window.LSP_MX_OFF=UI.lspMx===false;/* the light engine block cannot reach UI */
/* task LSP MX 2 (Ilja, 10 Dec 07:43: "the entire mixer, scale it down by 5 %"): the whole Mixer window (strips, text, tab, cables) at 95 %.
   CSS zoom keeps every pointer mapping (the engine, cables and faders measure with getBoundingClientRect); a window drag divides by it too. */
(function lspMxZoom(){const s=document.createElement('style');s.id='lspMxZoom';s.textContent='html body #mixWin.fwin{zoom:.95}';document.head.appendChild(s)})();
""")
    D = "d={x0:e.clientX,y0:e.clientY,l:w.offsetLeft,t:w.offsetTop,pid:e.pointerId,hd:e.currentTarget};"
    assert t.count(D) == 1
    t = t.replace(D, "d={x0:e.clientX,y0:e.clientY,l:w.offsetLeft,t:w.offsetTop,pid:e.pointerId,hd:e.currentTarget,z:ZOOM*(parseFloat(getComputedStyle(w).zoom)||1)};/* task LSP MX 2: a zoomed window (the Mixer) moves with the pointer */")
    D2 = "const z=ZOOM,dx=(e.clientX-d.x0)/z,"
    assert t.count(D2) >= 1
    t = t.replace(D2, "const z=d.z||ZOOM,dx=(e.clientX-d.x0)/z,")
    io.open(I, 'w', encoding='utf-8', newline='').write(t)
print('ok index')
