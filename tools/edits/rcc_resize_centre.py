#!/usr/bin/env python3
"""Task RCC (9 Dec 2026, Ilja): resizing a track or an automation lane grows/shrinks
at top and bottom together, so the dragged row's centre stays put on screen."""
import sys,io
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=io.open(p,encoding='utf-8').read()
def rep(a,b):
    global s
    if b in s: return
    assert s.count(a)==1,('anchor',a[:80],s.count(a))
    s=s.replace(a,b)
# tracks
rep("""rz={y0:e.clientY,th0:V.th,n:i+(r.classList.contains('top')?0:1)||1};document.body.style.cursor='ns-resize'},true);
 addEventListener('pointermove',e=>{if(!rz)return;const dy=(e.clientY-rz.y0)/ZOOM;V.th=clamp(rz.th0+dy/rz.n,24,240);clampV();dirty=true});""",
"""rz={y0:e.clientY,th0:V.th,sg:r.classList.contains('top')?-1:1,a:rccAt(i,null)};document.body.style.cursor='ns-resize'},true);
 addEventListener('pointermove',e=>{if(!rz)return;const dy=(e.clientY-rz.y0)/ZOOM;V.th=clamp(rz.th0+2*rz.sg*dy,24,240);clampV();rccKeep(rz.a);dirty=true});""")
# lanes
rep("""d={y0:e.clientY,z0:UI.laneZ||1,lh:LH};r.setPointerCapture(e.pointerId)},true);
 addEventListener('pointermove',e=>{if(!d)return;UI.laneZ=clamp(d.z0*(d.lh+(e.clientY-d.y0)/ZOOM)/d.lh,.3,4);dirty=true});""",
"""const lh=r.closest('.lhd'),ti=lh?S.tracks.findIndex(t=>String(t.id)===lh.dataset.id):-1;d={y0:e.clientY,z0:UI.laneZ||1,lh:LH,a:ti>=0?rccAt(ti,lh.dataset.ek):null};r.setPointerCapture(e.pointerId)},true);
 addEventListener('pointermove',e=>{if(!d)return;UI.laneZ=clamp(d.z0*(d.lh+2*(e.clientY-d.y0)/ZOOM)/d.lh,.3,4);if(d.a)rccKeep(d.a);dirty=true});""")
# helpers
rep("/* --- track height drag: all tracks share one height --- */",
"""/* task RCC: track and lane resizing keeps the dragged row's centre where it is on screen (grows/shrinks at top and bottom) */
function rccMid(a){layoutRows();const t=S.tracks[a.i];if(!t)return null;if(a.k==null)return TRY[a.i]+V.th/2;const j=(t.lanes||[]).indexOf(a.k);return j<0?null:TRY[a.i]+V.th+j*LH+LH/2}
function rccAt(i,k){const a={i,k};const m=rccMid(a);if(m==null)return null;a.s=m-V.y;return a}
function rccKeep(a){if(!a)return;const m=rccMid(a);if(m==null)return;V.y=m-a.s;clampV()}
/* --- track height drag: all tracks share one height --- */""")
io.open(p,'w',encoding='utf-8').write(s)
print('ok')
