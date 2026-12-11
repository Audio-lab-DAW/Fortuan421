# task MSQ 8 (Ilja, 11 Dec 2026, 17:11): switching compact -> large (button, Mixer size, by itself) could leave the window too low for the
# large Mixer, so the channels ran over the bottom (delay row, M/S buttons and the cable legend on top of each other). Now, outside a drag,
# a large Mixer that does not fit grows its window by exactly what is missing (moving up when the screen ends); if the screen is too small
# for it, a Dynamic Mixer goes compact instead.
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task MSQ 8' in s: sys.exit('already applied')
def rep(a,b):
    global s
    assert s.count(a)==1,('anchor',a[:80],s.count(a))
    s=s.replace(a,b,1)
rep("setTimeout(()=>{try{msqSnap(w)}catch(e){console.error('AudioLab mixer square',e)}},0)}",
    "{const need=Math.ceil(pw-av)+2;setTimeout(()=>{try{if(OVH27.on)msqSnap(w);else msqGrow(w,need)}catch(e){console.error('AudioLab mixer square',e)}},0)}}")
rep("function msqSnap(w){",r"""/* task MSQ 8: outside a drag, a large Mixer that does not fit grows by what is missing; no room on screen = compact (Dynamic) */
function msqGrow(w,need){if(UI.msqGrow===false||w.hidden||w.classList.contains('mxcmp')||!(need>1))return;const now=performance.now();if(now-(w._msqGt||0)<400&&(w._msqGn||0)>=3)return;if(now-(w._msqGt||0)>=400)w._msqGn=0;w._msqGt=now;w._msqGn=(w._msqGn||0)+1;
  const Z=ZOOM||1,vh=innerHeight/Z,r=w.getBoundingClientRect(),top=r.top/Z,H=w.offsetHeight+need;
  if(H>vh-16){if(UI.mxCmpMan!==false){ovH27Set(w,true);return}}
  const h=Math.min(H,vh-16);w.style.setProperty('height',Math.round(h)+'px','important');UI.winSized=UI.winSized||{};UI.winSized.mixWin=1;
  if(top+h>vh-8){const d=top+h-(vh-8);w.style.top=Math.max(8,(parseFloat(getComputedStyle(w).top)||0)-d)+'px';w.style.bottom='auto'}
  saveUI();try{mxFit()}catch(e){}}
function msqSnap(w){""")
open(p,'w',encoding='utf-8').write(s);print('ok')
