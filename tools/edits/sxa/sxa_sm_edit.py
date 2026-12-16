#!/usr/bin/env python3
"""task SXA (16 Dec 2026): the transport Settings mark (task SM) can no longer be cut at the bottom by a stale measurement. Re-runnable on index.html."""
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html';s=open(p,encoding='utf-8').read()
if 'task SXA (Ilja, 16 Dec' in s: print('already applied');sys.exit(0)
old_geo="const K=SM.K,T=K.turn*Math.PI/180,c=K.c1,R3=K.R[2],u0=(Math.min(SM.W,SM.bh)-2)/2/(R3+K.rm[2]*2)"
new_geo="const K=SM.K,T=K.turn*Math.PI/180,c=K.c1,R3=K.R[2],u0=(Math.min(SM.W,SM.bh,SM.H)-3)/2/(R3+K.rm[2]*2)/* task SXA: the closed mark also fits the canvas's own height, with a 1.5 px margin */"
old_sz="""  SM.W=b.offsetWidth||36;SM.bh=b.offsetHeight||30;SM.H=tr.clientHeight||40;const top=(br.top-rr.top)/sc-tr.clientTop;SM.cy=top+SM.bh/2;
  cv.style.top=(-top)+'px';cv.style.width=SM.W+'px';cv.style.height=SM.H+'px';"""
new_sz="""  SM.W=b.offsetWidth||36;SM.bh=b.offsetHeight||30;
  /* task SXA (Ilja, 16 Dec, the 5th time the mark was cut at the bottom): the canvas used to sit at a measured offset (-top) and be the bar's full height. A measurement taken while
     the button was off its resting place stayed until the bar changed size, and the canvas then ended above the mark's bottom. Now the canvas is centred on the button by CSS
     (top: 50% - H/2, nothing measured can go stale), its height is the room the bar has above AND below the button's centre (never past the bar's clip), and the mark is drawn
     about the canvas's centre, sized to fit it (smGeo). Measured again on every bar or button resize, on hover and when Settings opens. Test: tools/ui-tests/taskSXA.py */
  const trH=tr.clientHeight||40;let H=trH;const top=(br.top-rr.top)/sc-tr.clientTop;
  if(br.height>0&&isFinite(top)){const room=Math.min(top+SM.bh/2,trH-top-SM.bh/2);if(room>0)H=Math.min(trH,2*room)}
  H=Math.max(Math.min(SM.W,SM.bh),Math.floor(H*2)/2);SM.H=H;SM.cy=H/2;
  cv.style.top='calc(50% - '+(H/2)+'px)';cv.style.width=SM.W+'px';cv.style.height=H+'px';"""
old_ro="addEventListener('resize',()=>smSize());try{new ResizeObserver(()=>smSize()).observe(document.getElementById('tr'))}catch(e){}"
new_ro="addEventListener('resize',()=>smSize());try{const ro=new ResizeObserver(()=>smSize());ro.observe(document.getElementById('tr'));ro.observe(b)/* task SXA: the button's own size too */}catch(e){}\n  b.addEventListener('pointerenter',()=>smSize());/* task SXA: measured again when it is about to move (and in sync() when Settings opens) */"
old_sy="const sync=()=>{if(!set.hidden){if(!SM.open){"
new_sy="const sync=()=>{if(!set.hidden){if(!SM.open){try{smSize()}catch(e){}/* task SXA */"
for o,n in((old_geo,new_geo),(old_sz,new_sz),(old_ro,new_ro),(old_sy,new_sy)):
    assert s.count(o)==1,o[:60];s=s.replace(o,n)
open(p,'w',encoding='utf-8').write(s);print('applied')
