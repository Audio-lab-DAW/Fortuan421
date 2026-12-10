#!/usr/bin/env python3
"""Task LSP MX (Ilja, 10 Dec 2026): the Mixer channels in the light engine. Patches tools/edits/taskLSP8_block.js (the one source of the
engine), then run tools/edits/taskLSP_sync.py. Re-running is a no-op once applied."""
import io, os, sys
P = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskLSP8_block.js')
s = io.open(P, encoding='utf-8').read()
if 'task LSP MX' in s: sys.exit('already applied (run on a fresh block)')
def rep(a, b, n=1):
    global s
    assert s.count(a) == n, (a[:80], s.count(a)); s = s.replace(a, b)
# 1. the effects box is a sunk-in screen of the engine (no grain on it, a well for the lamps round it)
rep("['#mixWin .mxf .fm',-2]", "['#mixWin .mx .mxi',-2]/* task LSP MX: the effects box is a screen sunk into the channel */,['#mixWin .mxf .fm',-2]")
# 2. the mixer rooms also light their effect screens and level wells
rep("{sel:'#mixWin .mxs',skip:'.mx.master'}", "{sel:'#mixWin .mxs',skip:'.mx.master',mx:true,gain:1.7,far:1.25}")
rep("{sel:'#mixWin .mx.master'}", "{sel:'#mixWin .mx.master',mx:true,gain:1.7,far:1.25}")
rep("try{lspRoom(r)}catch(e){console.error('light engine (LSP)',e)}", "try{lspRoom(r);if(r.mx)lspMxScr(r)}catch(e){console.error('light engine (LSP)',e)}", 2)
# 3. the grain hole of a level well takes in its walls (2 px round the bars)
rep("const list=sub.concat(scr.filter(c=>c.w*c.h<g.w*g.h*.6),ALL).filter(b=>sfE.contains(b.el));",
    "const list=sub.concat(scr.filter(c=>c.w*c.h<g.w*g.h*.6),ALL).filter(b=>sfE.contains(b.el)).map(b=>b.el.classList&&b.el.classList.contains('fm')&&b.el.closest('#mixWin')?Object.assign({},b,{x:b.x-2.5,y:b.y-2.5,w:b.w+5,h:b.h+5}):b);")
# 4. an effect switched on or off, added or removed, relights its screen
rep("m.target.matches('.dev,.hdr,.mx')", "m.target.matches('.dev,.hdr,.mx,.mxi .slot')")
rep("n.classList.contains('kn')||", "n.classList.contains('kn')||n.classList.contains('slot')||")
BLOCK = io.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskLSPMX_part.js'), encoding='utf-8').read()
END = " if(document.readyState==='loading')document.addEventListener('DOMContentLoaded',lspStart);else lspStart()})();\n"
rep(END, BLOCK + END)
io.open(P, 'w', encoding='utf-8', newline='').write(s)
# 5. the Mixer without frost (inside the main block, where the glass functions live): see the comment below
I = os.path.join(os.path.dirname(P), '..', '..', 'index.html')
t = io.open(I, encoding='utf-8').read(); E = '/* ===== end task MXE ===== */'
if 'task LSP MX (Ilja, 10 Dec 2026, 07:22' not in t:
    assert t.count(E) == 1
    t = t.replace(E, '''/* task LSP MX (Ilja, 10 Dec 2026, 07:22: "remove the frost effects entirely from the mixer ... instead we'll have the texture effects. And all
   the lights will be reacting on the texture effects ... instead of the frosted glass transparency effect that is taking up way too much CPU"):
   the Mixer is no floating glass any more and gets no cheap frost either: a solid window with the light engine's grain (the light engine block,
   task LSP MX), which its own lit buttons (Mute, Solo, arm ...) light. The glass engine does no work for the Mixer. UI.lspMx=false = the MXE glass. */
{const _n=pr3NoGl;pr3NoGl=function(){return UI.lspMx!==false||_n.apply(this,arguments)}}
{const _f=pr3FrOn;pr3FrOn=function(){return UI.lspMx===false&&_f.apply(this,arguments)}}
{const _s=mxeSync;mxeSync=function(){if(UI.lspMx===false)return _s.apply(this,arguments);const w=document.getElementById('mixWin');if(w&&w.classList.contains('mxe'))w.classList.remove('mxe')}}
''' + E)
    io.open(I, 'w', encoding='utf-8', newline='').write(t)
print('ok')
