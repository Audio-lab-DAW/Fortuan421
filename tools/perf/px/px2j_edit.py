#!/usr/bin/env python3
"""Task PX 2j: the mixer's fader meters keep a fixed box (no Layerize every frame), like the header meters of px2h.
Before (PX 2i/2j, layerize_bisect, cloud 4k, trackMeters + drawMixer only): the bars (.fm u) changed their clip-path every frame and the
peak lines (.fm s) their bottom and display: each made Chromium redo its whole layer list (8.2 ms a commit; both neutralised 3.3).
Composited transforms and layout inside a fixed box made it worse (16 to 25 ms): see tools/perf/px/px2j_probe.py.
Now (paint only, the boxes keep their bounds):
  - the bar: the same cut as a MASK whose edge is a custom property (--pxc, the same percentage as the old inset), so the design's
    own background, the veil (an inset shadow) and the level colour are untouched and cut exactly where the clip cut them;
  - the peak line: a box from 4 px above the meter to its bottom, the design's colour shown only in a band at the same height
    (--pxq: the old 'bottom' as a fraction, --pxsh: the design's line height read once), hidden by class pxo instead of display.
Designs whose bar already has a mask (segments, dots) or whose peak line has rounded ends keep the old way (checked once per design).
Same pixels, same writes on the same frames. Switch: UI.pxFm=false = as before.
Re-runnable:  python3 tools/perf/px/px2j_edit.py [repo root] [version]"""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PX 2j)' in s:
    print('already in'); sys.exit(0)
for nm in ('PXFM', 'pxFmK', 'pxFmCss', 'pxFmU', 'pxFmS'):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
EDITS = [
    ("if(fm[k]._c!==c){fm[k]._c=c;fm[k].style.clipPath=`inset(${c}% 0 0 0)`}", "if(fm[k]._c!==c){fm[k]._c=c;pxFmU(fm[k],c)/* task PX 2j */}", 1),
    ("if(u._c!==c){u._c=c;u.style.clipPath=`inset(${c}% 0 0 0)`}", "if(u._c!==c){u._c=c;pxFmU(u,c)/* task PX 2j */}", 1),
    ("if(s2._b!==b2){s2._b=b2;s2.style.display=b2?'block':'none';if(b2)s2.style.bottom=b2}", "if(s2._b!==b2){s2._b=b2;pxFmS(s2,b2)/* task PX 2j */}", 2),
]
for a, b, n in EDITS:
    assert s.count(a) == n, 'anchor moved (%d, want %d): %s' % (s.count(a), n, a[:80])
for a, b, n in EDITS:
    s = s.replace(a, b)
a = "/* ===== end task RN"
assert s.count(a) == 1, 'anchor: end task RN'
blk = r"""/* ===== (task PX 2j) the mixer's fader meters keep a fixed box (see tools/perf/px/px2j_edit.py): the bar's cut is a mask edge and the
   peak line a band painted inside a box that does not move, so a level change repaints instead of making Chromium redo its layer list.
   Designs with their own mask on the bar or rounded peak lines keep the old way. UI.pxFm=false = as before. ===== */
const PXFM={w:null,st:null,u:0,s:0};
function pxFmK(){const w=PXFM.w&&PXFM.w.isConnected?PXFM.w:(PXFM.w=document.getElementById('mixWin'));return (w&&w._fd)+'|'+(UI.pxFm===false?0:1)}
function pxFmCss(){if(PXFM.st&&PXFM.st.isConnected)return;const m='linear-gradient(to bottom,transparent var(--pxc,100%),#000 var(--pxc,100%))',q='calc((100% - 4px) * var(--pxq,0))',
  b='linear-gradient(to top,transparent '+q+',#000 '+q+',#000 calc('+q+' + var(--pxsh,1.5px)),transparent calc('+q+' + var(--pxsh,1.5px)))',z='linear-gradient(transparent,transparent)';
  PXFM.st=document.createElement('style');PXFM.st.id='pxFmCss';PXFM.st.textContent=
  'html body .fm u.pxfm.pxfm{clip-path:none!important;-webkit-mask:'+m+' 0 0/100% 100% no-repeat!important;mask:'+m+' 0 0/100% 100% no-repeat!important}'+
  'html body .fm s.pxfm.pxfm{top:-4px!important;bottom:0!important;height:auto!important;display:block!important;-webkit-mask:'+b+' 0 0/100% 100% no-repeat!important;mask:'+b+' 0 0/100% 100% no-repeat!important}'+
  'html body .fm s.pxfm.pxfm.pxo{-webkit-mask-image:'+z+'!important;mask-image:'+z+'!important}';document.head.appendChild(PXFM.st)}
/* the bar: c = the old inset's top in % */
function pxFmU(u,c){const k=pxFmK();if(u._pxk!==k){u._pxk=k;u.classList.remove('pxfm');let ok=UI.pxFm!==false;
    if(ok){const cs=getComputedStyle(u),mi=cs.maskImage||cs.webkitMaskImage||'none';ok=mi==='none'}u._pxf=ok;if(ok){pxFmCss();u.style.clipPath='';u.classList.add('pxfm');PXFM.u++}}
  if(u._pxf)u.style.setProperty('--pxc',c+'%');else u.style.clipPath=`inset(${c}% 0 0 0)`}
/* the peak line: b = the old 'bottom' ('37.5%'), '' = hidden */
function pxFmS(s,b){const k=pxFmK();if(s._pxk!==k){s._pxk=k;s.classList.remove('pxfm','pxo');let ok=UI.pxFm!==false;
    if(ok){const cs=getComputedStyle(s);ok=parseFloat(cs.borderTopLeftRadius)===0&&parseFloat(cs.borderBottomLeftRadius)===0&&cs.boxShadow==='none'&&(cs.maskImage||cs.webkitMaskImage||'none')==='none'&&parseFloat(cs.height)>0;
      if(ok)s.style.setProperty('--pxsh',cs.height)}
    s._pxf=ok;if(ok){pxFmCss();s.style.removeProperty('bottom');s.style.removeProperty('display');s.classList.add('pxfm');PXFM.s++}}
  if(!s._pxf){s.style.display=b?'block':'none';if(b)s.style.bottom=b;return}
  if(b)s.style.setProperty('--pxq',(parseFloat(b)/100).toFixed(4));s.classList.toggle('pxo',!b)}
"""
s = s.replace(a, blk + a, 1)
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if VER:
    s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER or cur)
