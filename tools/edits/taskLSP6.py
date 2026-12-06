#!/usr/bin/env python3
"""Task LSP 6 (Ilja, 6 Dec 2026, 23:55): less of a glow, more like light falling on things. Light is only seen where it lands: the coloured
pool on the panel is much fainter and is cut out round every control (no haze over or inside the buttons next to the lamp), the lit controls
no longer get a tint inside, only their facing edges and shadows; the paper grain carries the light on the panel.
Patches this task's own engine block. Run from the repository root: python3 tools/edits/taskLSP6.py   (re-run on a fresh index.html after a rebase)"""
import io, sys
P = 'index.html'
s = io.open(P, encoding='utf-8').read()
if 'task LSP 6' in s: sys.exit('already applied')
def rep(a, b):
    global s
    assert s.count(a) == 1, (s.count(a), a[:70])
    s = s.replace(a, b, 1)
# the pool: fainter, a quicker fall, and cut out round every control
rep("""   for(const L of Ls){const e=38+L.span*.28,a=Math.max(19,33-L.span*.07),kf=Math.max(2.7,4.3-L.span*.011),g={x:L.x-e,y:L.y-e,w:L.w+2*e,h:L.h+2*e};""",
"""   /* task LSP 6: light shows only where it lands. Every control (and the lamp's whole group) is cut out of the pool, largest first, never two holes over each other */
   const lspCuts=(g,a0,b0,a1,b1)=>{let cp='';const done=new Set(),gb=[];
    for(const l of Ls)if(l.grp&&!done.has(l.grp)){done.add(l.grp);const b=Object.assign(loc(l.grp.getBoundingClientRect()),{el:l.grp});gb.push(b);cp+=hole(g,b,a0,b0,a1,b1)}
    for(const b of C.concat(Ls).sort((p,q)=>q.w*q.h-p.w*p.h)){if(done.has(b.el))continue;let inner=false;for(const o of gb)if(b.x<o.x+o.w&&o.x<b.x+b.w&&b.y<o.y+o.h&&o.y<b.y+b.h){inner=true;break}if(inner)continue;done.add(b.el);gb.push(b);cp+=hole(g,b,a0,b0,a1,b1)}return cp};
   for(const L of Ls){const e=38+L.span*.28,a=Math.max(19,33-L.span*.07)*(L.bulb?1:.4),kf=Math.max(2.7,4.3-L.span*.011)+(L.bulb?0:.5),g={x:L.x-e,y:L.y-e,w:L.w+2*e,h:L.h+2*e};""")
rep("""'H0Z'+hole(g,L,0,0,g.w,g.h)+'\\')"></i>')}""", """'H0Z'+(L.bulb?hole(g,L,0,0,g.w,g.h):lspCuts(g,0,0,g.w,g.h))+'\\')"></i>')}""")
# no tint inside the lit controls: only the edges that face the lamp, and the shadows
rep("""(up?';--f:'+near.map(q=>lspGrad(q.L,R,11*Math.min(1,q.I/Math.exp(-q.d/LAM)),0,REACH)).join(','):'')+""", "")
io.open(P, 'w', encoding='utf-8', newline='').write(s)
print('ok')
