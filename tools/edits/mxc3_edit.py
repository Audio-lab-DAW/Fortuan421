# task MXC 3 (Ilja, 11 Dec 2026, 18:27): the Master's scrolling wave was drawn beside the Master strip. The shared Mixer canvas treated the
# master as always pinned (sticky); with "Keep the master in view" off it scrolls with the channels, and a sticky master also shifts a little
# at the end of the row. Now the master counts as pinned only while it is sticky, and a pinned master's box is measured again on each scroll
# (one box read in the scroll event, none per frame).
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task MXC 3' in s: sys.exit('already applied')
def rep(a,b):
    global s
    assert s.count(a)==1,('anchor',a[:80],s.count(a))
    s=s.replace(a,b,1)
rep("pin:!!(mx&&mx.classList.contains('master'))});",
    "pin:!!(mx&&mx.classList.contains('master')&&getComputedStyle(mx).position==='sticky')});/* task MXC 3 */")
rep("ms.addEventListener('scroll',()=>{if(!MXC.ok||MXC.ms!==ms)return;",
    "ms.addEventListener('scroll',()=>{if(!MXC.ok||MXC.ms!==ms)return;try{mxcPin()}catch(e){}")
rep("/* ===== end of task MXC ===== */","""/* task MXC 3: a pinned (sticky) master is measured again on scroll */
function mxcPin(){const M=MXC.ms&&MXC.ms.querySelector('.mx.master canvas.mxv');if(!M)return;const R=MXC.r.get(M);if(!R||!R.pin)return;const mr=MXC.ms.getBoundingClientRect(),d=MXC.k,s=MXC.ks/d,r=M.getBoundingClientRect();
  R.x=(r.left-(mr.left+MXC.ms.clientLeft*s))*d;R.y=(r.top-(mr.top+MXC.ms.clientTop*s))*d}
/* ===== end of task MXC ===== */""")
open(p,'w',encoding='utf-8').write(s);print('ok')
