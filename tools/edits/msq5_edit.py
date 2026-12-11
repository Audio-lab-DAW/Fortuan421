# task MSQ 5 (Ilja, 11 Dec 2026, 17:03): Mixer size mode in the Mixer settings: Dynamic (switches by window size), Compact (locked),
# Large (locked). A locked mode never switches while resizing; Large cannot be made lower than the large Mixer needs. Choosing Large
# grows the window to the large Mixer's height (the bug: turning compact off left a compact-height window with the large Mixer cut off);
# choosing Compact gives the window the compact Mixer's own low height. In Dynamic the window keeps the size being dragged.
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task MSQ 5' in s: sys.exit('already applied')
def rep(a,b):
    global s
    assert s.count(a)==1,('anchor',a[:80],s.count(a))
    s=s.replace(a,b,1)
rep("if(want!==on&&UI.mxCmpMan===true&&!want)return;","if(want!==on&&UI.mxCmpMan===true&&!want)return;if(want!==on&&UI.mxCmpMan===false)return;/* task MSQ 5: Large locked */")
rep("if(lfMxDrag&&user&&UI.mxCmpMan!==true)UI.mxCmpMan=null;","")
A="/* task MSQ 3 (outermost)"
rep(A,r"""/* ===== task MSQ 5: Mixer size mode (Dynamic / Compact / Large) ===== */
function msqMode(){return UI.mxCmpMan===true?'cmp':UI.mxCmpMan===false?'full':'auto'}
function msqSetMode(v){const w=document.getElementById('mixWin');if(v==='auto'){UI.mxCmpMan=null;saveUI();try{LFMXF.once=1;lfMxAuto();mxFit()}catch(e){}try{mxsSync()}catch(e){}return}
  mxsSet('compact',v==='cmp');if(!w||w.hidden)return;
  const size=()=>{try{lfMxAuto()}catch(e){}const T=w._ovT;if(!T)return;let h=w.offsetHeight;if(v==='full')h=Math.max(h,T.lim.h-24);else h=Math.max(T.minH,Math.min(h,T.minH+40));h=Math.min(h,innerHeight/(ZOOM||1)-24);
    if(Math.abs(h-w.offsetHeight)>1){w.style.setProperty('height',Math.round(h)+'px','important');UI.winSized=UI.winSized||{};UI.winSized.mixWin=1;saveUI()}try{mxFit()}catch(e){}};
  requestAnimationFrame(()=>requestAnimationFrame(size))}
/* Large locked: resizing never goes below the large Mixer's height and never switches */
{const _o=ovH27Fit;ovH27Fit=function(w,rw,rh,k){const T=OVH27.T;if(UI.mxCmpMan===false&&T){OVH27.hold=false;if(/[ns]/.test(k))rh=Math.max(rh,T.fh-12);return lfMxClampRz(w,rw,rh,k)}return _o.apply(this,arguments)}}
{const R=/<label class="mxst"((?:(?!<\/label>)[\s\S])*?)data-mxs="compact"[\s\S]*?<\/label>/;const _h=mxsHtml;mxsHtml=function(){const h=_h.apply(this,arguments);if(UI.msqSel===false)return h;
  return h.replace(R,'<label class="mxst msqsel" title="Dynamic: the mixer turns compact by itself when the window gets small, and large again when it grows. Compact or Large: locked, resizing keeps that mode."><span>Mixer size</span><select data-msqm="1"><option value="auto">Dynamic</option><option value="cmp">Compact</option><option value="full">Large</option></select></label>')}}
{const _ms=mxsSync;mxsSync=function(){const r=_ms.apply(this,arguments);try{const m=msqMode();for(const el of document.querySelectorAll('[data-msqm]'))if(el.value!==m)el.value=m;for(const el of document.querySelectorAll('[data-mxpan]')){const l=el.closest('label')||el.parentElement;if(l&&!l.hidden)l.hidden=true}/* one pan (MSQ 3): the pan-style row also in the pop-up */}catch(e){}return r}}
document.addEventListener('change',e=>{const el=e.target;if(el&&el.dataset&&el.dataset.msqm){msqSetMode(el.value)}});
/* ===== end of task MSQ 5 ===== */
"""+A)
open(p,'w',encoding='utf-8').write(s);print('ok')
