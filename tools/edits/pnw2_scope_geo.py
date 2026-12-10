# task PNW 2 (Ilja, 10 Dec 2026, 05:26): some pan screens showed a small old-style stereo field off to one side. The scope canvas took its
# place and size from the svg's measured box, kept until that size changed: a box measured mid-layout, while zooming/pinching or before the
# screen CSS applied stayed put (small, off-centre, unstretched). A PNS screen now places its canvas with CSS and sizes it from layout sizes.
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task PNW 2' in s: sys.exit('already applied')
a="function ufScGeo(p){const sv=p.querySelector('.hpd svg')||p.querySelector('svg');if(!sv)return null;"
assert s.count(a)==1
s=s.replace(a,a+"""
  /* task PNW 2: a PNS screen (the track pan screen) fills its box by CSS, sized from layout (no measured boxes, so zoom, pinch and late styles can't leave it small or off-centre) */
  if(p.matches('.hdr .zw>.lfpw:not(.lfpf)')){const pw=p.clientWidth,ph=p.clientHeight;if(pw<8||ph<4)return null;
    let cv=p._ufsc;if(!cv||!cv.isConnected){cv=document.createElement('canvas');cv.className='ufsc';cv.setAttribute('aria-hidden','true');p.prepend(cv);p._ufsc=cv;p._ufg=null}
    const w=pw-4,h=ph-2,k='pns'+w+'x'+h;let g=p._ufg;if(g&&g.k===k)return g;
    const s=Math.min(w/48,h/28),d=Math.min(2,devicePixelRatio||1)*(ZOOM||1);
    g={k,w,h,d,cx:w/2,cy:(h-28*s)/2+24*s,cv};g.R=Math.max(6,Math.min(g.cy-1,w/2-1));g.kx=Math.max(1,Math.min(4,(w/2-1)/g.R));g.wd=g.kx>1?1.6:1;
    cv.style.cssText='';const W=Math.max(1,Math.round(w*d)),H=Math.max(1,Math.round(h*d));if(cv.width!==W||cv.height!==H){cv.width=W;cv.height=H}else cv.getContext('2d').clearRect(0,0,W,H);p._ufg=g;return g}""",1)
b="S+' .hpd svg>*{visibility:hidden!important}'+"
assert s.count(b)==1
s=s.replace(b,b+"S+'>.ufsc{left:2px!important;top:1px!important;width:calc(100% - 4px)!important;height:calc(100% - 2px)!important}'+/* task PNW 2 */",1)
open(p,'w',encoding='utf-8').write(s);print('ok')
