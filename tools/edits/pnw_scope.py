# task PNW (Ilja, 9 Dec 2026, 23:49): the track pan's stereoscope: no white guide lines when sound plays,
# drawn wider (sides spread 1.6x, drawn straight at the screen's width instead of a stretched canvas), centre and pan line one device pixel.
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
def rep(a,b,n=1):
    global s
    c=s.count(a)
    if c!=n: sys.exit('anchor count %d != %d: %s'%(c,n,a[:80]))
    s=s.replace(a,b)
if 'task PNW' in s: sys.exit('already applied')
# 1) geometry: on a PNS screen the canvas is drawn at full width (kx), no CSS stretch
rep("g={k,w,h,d,cx:ox+24*s,cy:oy+24*s,cv};g.R=Math.max(6,Math.min(g.cy-1,w/2-1));",
    "g={k,w,h,d,cx:ox+24*s,cy:oy+24*s,cv};g.R=Math.max(6,Math.min(g.cy-1,w/2-1));/* task PNW: a PNS screen draws the half disc stretched to its full width itself (was a CSS scaleX: smeared dots into lines) */g.kx=p.matches('.hdr .zw>.lfpw:not(.lfpf)')?Math.max(1,Math.min(4,(w/2-1)/g.R)):1;g.wd=g.kx>1?1.6:1;")
# 2) dots: x spread by wd (wider sound reads wider), then kx to the screen width
old="const x=cx+Math.max(-r,Math.min(r,s*K)),y=cy-Math.min(r,m*K);c.fillRect(x-.65,y-.65,1.3,1.3)}"
new="const x=cx+Math.max(-r,Math.min(r,s*K*wd))*kx,y=cy-Math.min(r,m*K);c.fillRect(x-.65,y-.65,1.3,1.3)}"
rep(old,new,2)
rep("const cx=g.cx,cy=g.cy,r=g.R;\n  if(!fadeOnly){/* auto gain",
    "const cx=g.cx,cy=g.cy,r=g.R,kx=g.kx||1,wd=g.wd||1;\n  if(!fadeOnly){/* auto gain")
rep("c.fillStyle=C.unit;c.beginPath();c.arc(cx+Math.max(-r,Math.min(r,s*K)),cy-Math.min(r,m*K),1.3,0,7);c.fill()}}",
    "c.fillStyle=C.unit;c.beginPath();c.arc(cx+Math.max(-r,Math.min(r,s*K*wd))*kx,cy-Math.min(r,m*K),1.3,0,7);c.fill()}}")
# 3) no guide lines (they were stroked on every frame with sound and built up in the afterglow as white lines)
rep("  if(!fadeOnly){c.globalAlpha=.2;c.strokeStyle=C.mut;c.lineWidth=hp;c.beginPath();c.moveTo(cx,cy);c.lineTo(cx,cy-r);c.moveTo(cx,cy);c.lineTo(cx-r*.7071,cy-r*.7071);c.moveTo(cx,cy);c.lineTo(cx+r*.7071,cy-r*.7071);c.moveTo(cx-r,cy);c.lineTo(cx+r,cy);c.stroke()}\n",
    "  /* task PNW: no guides any more (Ilja: the white lines that appeared with every sound) */\n")
# 4) CSS: drop the stretch, hairline centre mark and pan line
rep("S+'>.ufsc{transform:scaleX(var(--pnsk,1));transform-origin:50% 50%}'+","")
rep("S+'>.pnsC{position:absolute;left:50%;top:3px;bottom:3px;width:0;margin-left:-.5px;border-left:1px dotted rgba(205,214,235,.22);pointer-events:none;z-index:1}'+",
    "S+'>.pnsC{position:absolute;left:50%;top:3px;bottom:3px;width:0;border-left:var(--pnsHw,1px) solid rgba(205,214,235,.3);pointer-events:none;z-index:1}'+")
rep("width:1.5px;margin-left:-.75px;border-radius:1px;background:#eef1f7;box-shadow:0 0 2px rgba(238,241,247,.55);pointer-events:none;z-index:2}'+",
    "width:0;border-left:var(--pnsHw,1px) solid #eef1f7;pointer-events:none;z-index:2}'+")
# 5) one device pixel in CSS px (page zoom included), set when the headers lay out
rep("function pnsLay(){const H=document.getElementById('hdrin');if(!H)return;let ch=false;",
    "function pnsLay(){const H=document.getElementById('hdrin');if(!H)return;let ch=false;{const hw=(1/Math.max(1,(window.devicePixelRatio||1)*(typeof ZOOM==='number'&&ZOOM>0?ZOOM:1))).toFixed(4)+'px';if(H.style.getPropertyValue('--pnsHw')!==hw)H.style.setProperty('--pnsHw',hw)}/* task PNW */")
open(p,'w',encoding='utf-8').write(s)
print('ok')
# 6) Ilja 22:51: no slider screen under the stereoscope; while the pan is grabbed, its number sits on the pan line on the scope
s=open(p,encoding='utf-8').read()
rep("S+'.pnsK .hpd output{display:block!important;position:absolute;right:2px;bottom:0;margin:0!important;min-width:0!important;font-size:8px!important;line-height:9px!important;color:#aeb4c2!important;z-index:2;pointer-events:none}'+",
    "S+'.pnsG .hpd output{display:block!important;position:absolute;left:clamp(9px,calc(var(--pn,.5) * (100% - 8px) + 4px),calc(100% - 9px));top:50%;transform:translate(-50%,-50%);margin:0!important;padding:0 2px!important;min-width:0!important;border-radius:2px;background:rgba(11,12,15,.78)!important;font-size:8.5px!important;line-height:10px!important;color:#eef1f7!important;z-index:3;pointer-events:none}'+")
rep("const cs=getComputedStyle(w),C=span(cs.gridColumn),R=span(cs.gridRow);let ok=false;\n   if(sl&&C&&R&&getComputedStyle(zw).display==='grid'){",
    "const cs=getComputedStyle(w),C=span(cs.gridColumn),R=span(cs.gridRow);let ok=false;\n   if(0/* task PNW: the slider screen under the scope is gone (Ilja 22:51) */&&sl&&C&&R&&getComputedStyle(zw).display==='grid'){")
rep("   pnsN(w);if(!w.offsetWidth){continue}",
    "   pnsN(w);w.classList.toggle('pnsG',!!pnsG&&w.dataset.id===pnsG);if(!w.offsetWidth){continue}")
rep(" let q=0;const soon=()=>{if(q)return;q=requestAnimationFrame(()=>{q=0;pnsLay()})};",
    " let q=0;const soon=()=>{if(q)return;q=requestAnimationFrame(()=>{q=0;pnsLay()})};\n /* task PNW: while a pan is held its number shows on the scope (the headers may be rebuilt by the press, so the held track id is kept and re-applied) */\n let pnsG=null;const pnsGSet=id=>{pnsG=id;for(const e of document.querySelectorAll('#hdrin .lfpw.pnsG'))if(e.dataset.id!==id)e.classList.remove('pnsG');if(id)for(const e of document.querySelectorAll('#hdrin .hdr .zw>.lfpw:not(.lfpf)'))if(e.dataset.id===id)e.classList.add('pnsG')};\n addEventListener('pointerdown',e=>{const w=e.target&&e.target.closest&&e.target.closest('#hdrin .hdr .zw>.lfpw:not(.lfpf)');if(w&&w.dataset.id)pnsGSet(w.dataset.id)},true);\n for(const t of ['pointerup','pointercancel'])addEventListener(t,()=>{if(pnsG)pnsGSet(null)},true);")
open(p,'w',encoding='utf-8').write(s)
print('ok2')
