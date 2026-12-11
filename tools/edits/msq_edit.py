# task MSQ (Ilja, 11 Dec 2026, 15:08): the Mixer channel pictures (stereo field, waves, every view) stay square at the top of each channel.
# A lower Mixer makes them smaller, still square; the room they leave goes to the faders. They are never hidden for lack of room any more
# (UF2's ufmxt hid them): below the smallest square the Mixer snaps to compact while the edge is dragged, and back when it is dragged larger.
# Also: the level meters kept still when the pictures were hidden (Mixer settings), because both the meter fast path (pr3FastBars) and
# drawMixer skipped a channel whose picture was not visible. They now follow the channel itself.
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task MSQ' in s: sys.exit('already applied')
def rep(a,b):
    global s
    assert s.count(a)==1,('anchor',a[:80],s.count(a))
    s=s.replace(a,b,1)
A="{const st=document.createElement('style');st.id='ufMxCss';st.textContent='#mixWin.ufmxt .mx:not(.master) .mxv{display:none!important}';document.head.appendChild(st)}"
rep(A,A+r"""
/* ===== task MSQ (11 Dec, Ilja): square channel pictures, compact instead of hidden, meters independent of the picture ===== */
const MSQ={min:24,fmax:300,io:null,v:new WeakMap()};
function msqHid(cv){const w=cv._mw||(cv._mw=cv.closest('#mixWin'));return!!w&&w.classList.contains('mxnov')}
/* a channel's meters run while the channel is on screen, whether or not its picture shows */
function msqOn(cv){if(CVIS.get(cv)!==false)return true;if(!msqHid(cv))return false;const st=cv._st||(cv._st=cv.closest('.mx'));if(!st)return false;
  if(!MSQ.io)MSQ.io=new IntersectionObserver(es=>{for(const e of es)MSQ.v.set(e.target,e.isIntersecting)});if(!st._msqO){st._msqO=1;MSQ.io.observe(st);return true}return MSQ.v.get(st)!==false}
function msqBars(cv){const N=NODES.get(cv.dataset.id),aL=N&&N.aL,aR=N&&N.aR;if(!aL||!cv.parentElement)return;const fm=cv._fm||(cv._fm=cv.parentElement.querySelectorAll('.fm u'));if(fm.length!==2)return;
  const n2=performance.now(),hold=mtrHold(),dn=x=>x>1e-6?dbN(20*Math.log10(x)):0,lv=[dn(peakOf(aL)),dn(peakOf(aR))];
  for(let k=0;k<2;k++){const ub=fm[k],v=lv[k],cc=((1-v)*100).toFixed(1);if(ub._c!==cc){ub._c=cc;pr3Bar(ub,cc)}const sp=ub._s;if(!sp)continue;if(v>=ub._pv||n2-ub._pt>hold){ub._pv=v;ub._pt=n2}const bp=ub._pv>.01?(ub._pv*100).toFixed(1)+'%':'';if(sp._b!==bp){sp._b=bp;pr3Pk(sp,bp,ub)}}}
/* room left in the tightest channel (negative = it overflows) */
function msqSlack(ms){const z=ZOOM||1;let n=-1e9;for(const mx of ms.querySelectorAll('.mx[data-id]:not(.master)')){const r=mx.getBoundingClientRect(),pb=parseFloat(getComputedStyle(mx).paddingBottom)||0;
  for(const c of mx.children){if(!c.offsetParent&&getComputedStyle(c).display==='none')continue;const p=getComputedStyle(c).position;if(p==='absolute'||p==='fixed')continue;n=Math.max(n,(c.getBoundingClientRect().bottom-(r.bottom-pb*z))/z)}}return n===-1e9?0:-n}
function msqFit(w){const ms=w.querySelector('.mxs');if(!ms||w.classList.contains('mxnov'))return;const pr=ms.querySelector('.mx[data-id]:not(.master)'),cv=pr&&pr.querySelector('canvas.mxv');if(!cv||!cv.offsetParent)return;
  /* measured with the picture growing into the free room (as before), then fixed as a square */
  const sl=Math.min(0,msqSlack(ms)),av=cv.offsetHeight+sl,cs=getComputedStyle(pr),pw=Math.floor(pr.clientWidth-(parseFloat(cs.paddingLeft)||0)-(parseFloat(cs.paddingRight)||0)),S=Math.max(MSQ.min,Math.min(pw,Math.floor(av)));
  w.classList.remove('msqM');w.style.setProperty('--msq',S+'px');const ex=Math.floor(av-S);
  if(ex>2){const p=pr.querySelector('.fwrap'),fh=parseFloat(ms.style.getPropertyValue('--fh'))||(p?p.offsetHeight:0);if(fh>0&&fh<MSQ.fmax)ms.style.setProperty('--fh',Math.min(MSQ.fmax,fh+ex)+'px')}
  if(av<MSQ.min-1&&!w.classList.contains('mxcmp'))setTimeout(()=>{try{msqSnap(w)}catch(e){console.error('AudioLab mixer square',e)}},0)}
/* too low even for the smallest square: compact while the edge is dragged; it comes back full 36 points higher than where it went */
function msqSnap(w){if(!OVH27.on||OVH27.cur!=='full'||!OVH27.T||w.classList.contains('mxcmp'))return;const H=w.offsetHeight;OVH27.cur='cmp';OVH27.T.fh=Math.max(OVH27.T.fh,H+36);ovH27Set(w,true);if(UI.mxCmpAt)UI.mxCmpAt.h=Math.max(UI.mxCmpAt.h||0,H+24)}
{const _f=mxFit;mxFit=function(){const w=document.getElementById('mixWin'),on=!!w&&!w.hidden&&UI.msqSq!==false;if(w)w.classList.toggle('msq',on);if(on)w.classList.add('msqM');
  let r;try{r=_f.apply(this,arguments);if(on)msqFit(w)}catch(e){console.error('AudioLab mixer square',e)}if(w)w.classList.remove('msqM');return r}}
{const st=document.createElement('style');st.id='msqCss';st.textContent='#mixWin.msq .mx:not(.master) .mxv{flex:none!important;width:var(--msq,40px)!important;height:var(--msq,40px)!important;min-height:0!important;align-self:center}#mixWin.msq.msqM .mx:not(.master) .mxv{flex:1 1 0!important;width:100%!important;height:auto!important;min-height:'+MSQ.min+'px!important}#mixWin.msq.ufmxt:not(.mxnov) .mx:not(.master) .mxv{display:block!important}';document.head.appendChild(st)}
/* ===== end of task MSQ ===== */""")
rep("else if(typeof CVIS!=='undefined'&&CVIS.get(cv)===false)continue;if(!fm||fm.length!==2)continue;",
    "else{if(!msqOn(cv))continue;if(!fm)fm=cv._fm=cv.parentElement.querySelectorAll('.fm u')}/* task MSQ: the channel, not its picture */if(!fm||fm.length!==2)continue;")
rep("if(off){if(pcuT)continue;H0.i=(H0.i+1)%200;",
    "if(off){if(!isM&&!cv.dataset.v&&msqHid(cv)&&msqOn(cv))msqBars(cv);/* task MSQ */if(pcuT)continue;H0.i=(H0.i+1)%200;")
open(p,'w',encoding='utf-8').write(s);print('ok')
