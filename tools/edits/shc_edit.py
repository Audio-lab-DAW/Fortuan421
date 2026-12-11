# task MXC (Ilja, 11 Dec 2026, 17:19: "let's have all the waves draw in one shared canvas for all channels ... everything needs to be in a
# shared canvas"): step 1, the Mixer. Every channel picture (waves, meters, spectrum, spectrogram, stereo field, fun; master too) is now
# drawn into ONE canvas laid over the channel row, each picture clipped to its own box, instead of 30+ separate canvases. The per-channel
# canvases stay in place (invisible) for layout, clicks and right-click menus, with a 1x1 backing store. Boxes are measured only when the
# layout changes (Mixer fit, resize) and shifted on horizontal scroll (the pinned master stays put); nothing is measured per frame.
# UI.mxc=false = the old separate canvases.
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task MXC' in s: sys.exit('already applied')
def rep(a,b):
    global s
    assert s.count(a)==1,('anchor',a[:80],s.count(a))
    s=s.replace(a,b,1)
rep("const{g,w:W,h:H}=fit(cv);g.fillStyle=view==='stereo'","const{g,w:W,h:H}=mxcG(cv)||fit(cv);/* task MXC */g.fillStyle=view==='stereo'")
A="/* ===== end of task MSQ ===== */"
rep(A,A+r"""
/* ===== task MXC: one shared canvas for all Mixer channel pictures ===== */
const MXC={cv:null,g:null,ms:null,w:null,r:new WeakMap(),sl:0,open:false,force:0,ng:null,k:1,ks:1,ok:false};
function mxcOn(){return UI.mxc!==false}
/* measure: the overlay over the channel row's visible box, and each picture's box in it (CSS px of the app zoom) */
function mxcGeo(){const w=document.getElementById('mixWin');MXC.ok=false;if(!mxcOn()||!w||w.hidden)return;const ms=w.querySelector('.mxs');if(!ms||!ms.offsetParent)return;
  let c=MXC.cv;if(!c||!c.isConnected||c.parentElement!==ms.offsetParent){if(c)c.remove();c=MXC.cv=document.createElement('canvas');c.className='mxcCv';c.setAttribute('aria-hidden','true');ms.offsetParent.appendChild(c);MXC.g=c.getContext('2d')}
  MXC.w=w;MXC.ms=ms;w.classList.add('mxc');const Z=ZOOM||1,d=window.devicePixelRatio||1,mr=ms.getBoundingClientRect(),s=ms.offsetWidth?mr.width/ms.offsetWidth:1,iw=ms.clientWidth,ih=ms.clientHeight;
  c.style.left=(ms.offsetLeft+ms.clientLeft)+'px';c.style.top=(ms.offsetTop+ms.clientTop)+'px';c.style.width=iw+'px';c.style.height=ih+'px';
  const bw=Math.max(1,Math.round(iw*s*d)),bh=Math.max(1,Math.round(ih*s*d));if(c.width!==bw||c.height!==bh){c.width=bw;c.height=bh}else MXC.g.clearRect(0,0,bw,bh);
  const x0=mr.left+ms.clientLeft*s,y0=mr.top+ms.clientTop*s;MXC.sl=ms.scrollLeft;MXC.k=d;MXC.ks=s*d;
  for(const cv of (typeof MXV!=='undefined'&&MXV)||[]){if(!cv.isConnected)continue;const r=cv.getBoundingClientRect();if(r.width<2||r.height<2){MXC.r.delete(cv);continue}
    const mx=cv.closest('.mx');MXC.r.set(cv,{x:(r.left-x0)*d,y:(r.top-y0)*d,w:r.width/Z,h:r.height/Z,pin:!!(mx&&mx.classList.contains('master'))});if(cv.width>1){cv.width=1;cv.height=1}}
  MXC.ok=true;MXC.force=2;
  if(!ms._mxcS){ms._mxcS=1;ms.addEventListener('scroll',()=>{if(!MXC.ok||MXC.ms!==ms)return;MXC.g.clearRect(0,0,MXC.cv.width,MXC.cv.height);MXC.force=2;try{dirty=true}catch(e){}},{passive:true})}}
/* the shared context for one picture: translated to its box and clipped; null = draw the old way */
function mxcG(cv){if(!MXC.ok||!mxcOn())return null;const g=MXC.g;if(MXC.open){g.restore();MXC.open=false}const R=MXC.r.get(cv);
  if(!R){if(!MXC.ng){const o=document.createElement('canvas');o.width=o.height=1;MXC.ng=o.getContext('2d')}return{g:MXC.ng,w:1,h:1}}
  const dx=R.pin?0:(MXC.sl-MXC.ms.scrollLeft)*MXC.ks,Z=ZOOM||1;g.save();MXC.open=true;g.setTransform(MXC.k*Z,0,0,MXC.k*Z,R.x+dx,R.y);g.beginPath();g.rect(0,0,R.w,R.h);g.clip();return{g,w:R.w,h:R.h}}
{const _d=drawMixer;drawMixer=function(){let r;try{r=_d.apply(this,arguments)}finally{if(MXC.open){MXC.g.restore();MXC.open=false}if(MXC.force>0)MXC.force--}return r}}
/* after a layout change the pictures are drawn once even while the Mixer rests */
{const _p=pm3Rest;pm3Rest=function(){if(MXC.force>0&&MXC.ok)return false;return _p.apply(this,arguments)}}
{const _q=ltMxQuiet;ltMxQuiet=function(){if(MXC.force>0&&MXC.ok)return false;return _q.apply(this,arguments)}}
{const _f=mxFit;mxFit=function(){const r=_f.apply(this,arguments);try{mxcGeo()}catch(e){console.error('AudioLab shared canvas',e)}return r}}
addEventListener('resize',()=>{if(MXC.ok)requestAnimationFrame(()=>{try{mxcGeo()}catch(e){}})});
{const st=document.createElement('style');st.id='mxcCss';st.textContent='.mxcCv{position:absolute;pointer-events:none;z-index:3}#mixWin.mxc .mx canvas.mxv{opacity:0}#mixWin:not(.mxc) .mxcCv{display:none}';document.head.appendChild(st)}
/* ===== end of task MXC ===== */""")
open(p,'w',encoding='utf-8').write(s);print('ok')
