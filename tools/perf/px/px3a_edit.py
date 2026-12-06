#!/usr/bin/env python3
"""Task PX 3a: the playhead layer and its time flag moved by the compositor (a Web Animation), not by a transform written every frame.
Found in PX 2j (tools/perf/px/px2j_probe.py playhead): a transform WRITTEN EACH FRAME on the playhead layer (#arrPhC, PHL) makes
Chromium redo its layer list (Layerize, ~8 ms a commit in the cloud at 4k); the same line moved by element.animate costs ~0.6.
Now, while the song plays and the playhead really travels across the view (follow off, Edge or page-turn follow between turns),
pxPhMove starts one animation per stretch: translate3d from the current whole device pixel to the view's edge, easing
steps(D, end) so that the line lands on the same whole device pixels as before (round((px - pad) * d) / d), linear in song time
(the tempo from secOf at the playhead). The frame function keeps computing the position: while the animation agrees within two
device pixels (or 25 ms of travel: the audio clock steps) nothing is written; on a jump (loop, scroll, zoom, tempo change, resize, the canvas made again) it is retargeted.
Stopped, counting in, Center/Stay/Lead follow (the playhead stands still there) and the overview: the old way (style writes).
More than 4 retargets in 250 ms (dragging the view): the old way for 400 ms. Same pixels; the line can move on a frame where the
page is late. The time flag over the playhead (#phFlag, 'left' each frame) the same way: left fixed at the stretch's start,
a transform animation on top, while it is clear of the tabs (no clip); near a tab the old way.
Measured (layerize_bisect, cloud 4k, follow off): the playhead layer alone 8.1 -> 0.4 to 0.7 ms Layerize a commit with the flag off.
Switch: UI.pxPh=false (as before).
Re-runnable:  python3 tools/perf/px/px3a_edit.py [repo root] [version]"""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PX 3a)' in s:
    print('already in'); sys.exit(0)
for nm in ('pxPhMove', 'PXPH', 'pxPhStop', 'PXFL', 'PXV', 'pxPhVel', 'pxGlide', 'pxGlideStop', 'pxFlMove'):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
A1 = "if(ts!==PHL.tx){PHL.tx=ts;c.style.transform=ts;PHL.n.move++}"
B1 = "if(pxPhMove(c,px-pad-(SUBAP||0),d,TY,w))PHL.tx='';/* task PX 3a: moved by the compositor */else if(ts!==PHL.tx){PHL.tx=ts;c.style.transform=ts;PHL.n.move++}"
A2 = "  else if(c.style.display!=='none')c.style.display='none';\n  if(FBJ){const jk=FBJ.left+'|'+d;"
B2 = "  else{pxPhStop(c);if(c.style.display!=='none')c.style.display='none'}\n  if(FBJ){const jk=FBJ.left+'|'+d;"
A3 = "if(Math.abs(x-TMFX)>.25){TMFX=x;f.style.left=x.toFixed(1)+'px';tmClip(f,x)}}"
B3 = "if(pxFlMove(f,x,w)){/* task PX 3a: moved by the compositor */}else if(Math.abs(x-TMFX)>.25){TMFX=x;f.style.left=x.toFixed(1)+'px';tmClip(f,x)}}"
for a in (A1, A2, A3):
    assert s.count(a) == 1, 'anchor moved: ' + a[:70]
for need in ("const PHL={on:true,w:null,c:null,j:null,k:'',tx:'',jk:'',jt:'',cp:null,wh:'',pad:80,",
             "function secOf(b){", "function paFollowMoves(){"):
    assert s.count(need) == 1, 'anchor moved: ' + need[:60]
s = s.replace(A1, B1, 1).replace(A2, B2, 1).replace(A3, B3, 1)
a = "{const _st=pxStat;pxStat=function(){const r=_st();r.soon=PXQ.ran;r.soonNow=PXQ.now;return r};PX_HOOKS.stat=pxStat}\n"
assert s.count(a) == 1, 'anchor: end of PX 2e'
blk = r"""/* ===== (task PX 3a) the playhead layer and the time flag over it moved by the compositor (see tools/perf/px/px3a_edit.py): while
   the playhead travels across the view, one Web Animation per stretch (steps of one device pixel, linear in song time) instead of a
   transform (#arrPhC) or a 'left' (#phFlag) written each frame: each of the two made Chromium redo its layer list every commit.
   pxGlide(S, el, a, lim, key, T): a = the position now in device px, lim = where the stretch ends, T(n) = the style at whole pixel n;
   true = the animation shows it (nothing to write). UI.pxPh=false = as before. ===== */
const PXPH={a:null,el:null,n0:0,t0:0,v:0,key:'',end:0,starts:0,keep:0,rt:[],hold:0,why:'',log:null};
const PXFL={a:null,el:null,n0:0,t0:0,v:0,key:'',end:0,starts:0,keep:0,rt:[],hold:0,why:'',log:null};
const PXV={t:-1,v:0};
function pxPhVel(){/* css px a millisecond at the playhead, once a frame; 0 = not travelling */const now=performance.now();if(now-PXV.t<1)return PXV.v;PXV.t=now;
  let v=0;if(UI.pxPh!==false&&play.on&&!play.counting&&!paFollowMoves()){const b=curDisp(),e=.01,sp=secOf(b+e)-secOf(b);v=sp>0?e/sp/1000*V.ppb:0;if(!(v>1e-6&&v<50))v=0}
  return PXV.v=v}
function pxGlideStop(S){const A=S.a;if(!A)return false;S.a=null;S.el=null;try{A.cancel()}catch(e){}return true}
function pxGlide(S,el,a,lim,key,T,v){const now=performance.now();
  if(!(v>0)||now<S.hold||!el.animate||!isFinite(a)){pxGlideStop(S);return false}
  const n=Math.round(a);
  if(S.a&&S.el===el&&S.key===key&&Math.abs(v-S.v)<=S.v*.003){const k=S.n0+Math.floor((now-S.t0)*S.v);
    if(Math.abs(k-n)<=Math.max(2,S.v*25)&&k<S.end){S.keep++;return true}S.why=k>=S.end?'end':'jump '+(k-n)}else S.why=!S.a?'new':S.el!==el?'element':S.key!==key?'box':'tempo';
  if(S.log)S.log.push(S.why);
  const D=Math.min(40000,Math.floor(lim-n));if(D<3){pxGlideStop(S);return false}
  const rt=S.rt;rt.push(now);while(rt.length&&now-rt[0]>250)rt.shift();if(rt.length>4){S.hold=now+400;rt.length=0;pxGlideStop(S);return false}
  pxGlideStop(S);const t0=now-(a-(n-.5))/v;
  let A;try{A=el.animate([{transform:T(n,n)},{transform:T(n+D,n)}],{duration:D/v,easing:'steps('+D+',end)',fill:'forwards'});A.startTime=t0}
  catch(err){if(A)try{A.cancel()}catch(_){}S.hold=now+2000;return false}
  Object.assign(S,{a:A,el,n0:n,t0,v,key,end:n+D});S.starts++;return true}
/* the playhead layer: x = the line's left edge in css px before rounding (as PHL computes it), w = the view's width */
function pxPhMove(c,x,d,ty,w){const v=pxPhVel()*d;if(!v&&!PXPH.a)return false;
  const T=y=>'translate3d('+(y/d)+'px,'+ty+'px,0)',was=PXPH.a;
  if(!pxGlide(PXPH,c,x*d,(w+40)*d,ty+'|'+d,T,v)){if(was)PHL.tx='';return false}
  if(PXPH.a!==was)c.style.transform=T(PXPH.n0);/* where it shows if the animation ends */return true}
function pxPhStop(c){if(pxGlideStop(PXPH)&&typeof PHL==='object')PHL.tx=''}
/* the time flag: x = its centre in css px, w = the view's width; only while it is clear of the tabs (no clip) */
function pxFlMove(f,x,w){const d=(window.devicePixelRatio||1)*ZOOM,v=pxPhVel()*d;if(!v&&!PXFL.a)return false;
  let lim=-1;if(v&&!f.style.clipPath&&!f.style.visibility){const R=tmRects(),h=56;let lo=-1e9,hi=1e9,inside=false;for(const[a,b] of R){if(x>=a-1&&x<=b+1){inside=true;break}if(b<=x&&b>lo)lo=b;if(a>=x&&a<hi)hi=a}
    if(!inside&&x-h>=lo&&x+h<=hi)lim=Math.min(hi-h,w)*d}
  const was=PXFL.a;let ok=lim>0&&pxGlide(PXFL,f,x*d,lim,String(d),(y,n0)=>'translateX(-50%) translateX('+((y-n0)/d)+'px)',v);
  if(!ok){if(lim<=0)pxGlideStop(PXFL);if(was)TMFX=-1e9;return false}
  if(PXFL.a!==was){f.style.left=(PXFL.n0/d)+'px';TMFX=-1e9}return true}
/* the travel ended (Stop, a follow mode that holds the playhead, count-in): end both animations at the start of the next frame and draw */
{const _f=frame0;frame0=function(now){if((PXPH.a||PXFL.a)&&!pxPhVel()){pxPhStop(PHL.c);if(pxGlideStop(PXFL))TMFX=-1e9;dirty=true}return _f.apply(this,arguments)}}
{const _st=pxStat;pxStat=function(){const r=_st();r.phStarts=PXPH.starts;r.phKeep=PXPH.keep;r.flStarts=PXFL.starts;r.flKeep=PXFL.keep;return r};PX_HOOKS.stat=pxStat}
"""
s = s.replace(a, a + blk, 1)
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if VER:
    s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER or cur)
