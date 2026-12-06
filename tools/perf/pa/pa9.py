#!/usr/bin/env python3
"""Task PA 9 (DRAFT, NOT APPLIED, 6 Dec 13:40 UTC): measured no gain in the cloud, so reverted. style_trace --size small,
Center follow, 160 bars across (travel per frame as at 240 Hz), meters/mixer/glow/map knocked out, 3 rounds: Layerize
2.9/1.1/0.9 -> 11.5(11 fps outlier)/1.0/1.2 ms a commit; full page 4k-style runs within noise. The SUBPX write is not a
Layerize trigger worth removing here; retry only with Mac numbers (DevTools: Layerize per commit, Center follow).
Check: tools/perf/pa/pa9_check.py <index.html> (12/12 on a patched copy).
Task PA 9: Center, Stay and Lead follow move the arrangement canvas's sub-step offset (SUBPX) by a Web Animation.
Since PA 6 the canvas is drawn again only about every 2.5 device pixels of travel; between draws frame0 wrote
arr.style.transform = translate3d(-SUBPX px) EVERY frame, and a transform written each frame makes Chromium redo its layer
list each commit (Layerize; PX 3a found the same for the playhead layer; PX's cheat sheet item 3 hands this one to PA).
Now paSubGlide(sub, now) runs one linear animation per drawn view (from the offset now, moving at the playhead's speed in
css px a ms, back-dated to the frame's time): kept while its value stays within a third of a device pixel of what frame0
computes, restarted when the canvas is drawn at a new view (V.x), on a tempo, zoom or speed change, or a drift. SUBAP (the
playhead layer's compensation) is still set every frame, so the playhead layer sits where it sat. Edge follow (eased, not
linear), the 200 ms glide into follow, stop and count-in keep the old write. UI.paGlide=false = as before.
Re-runnable:  python3 tools/perf/pa/pa9.py [repo root]"""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PA 9)' in s:
    print('already in'); sys.exit(0)
for nm in ('paSubGlide', 'PAGL'):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'

a = "  if(SUBPX!==SUBAP){SUBAP=SUBPX;arr.style.transform=SUBPX?`translate3d(${(-SUBPX).toFixed(3)}px,0,0)`:''}"
assert s.count(a) == 1, 'anchor SUBPX write'
s = s.replace(a, "  if(paSubGlide(SUBPX,now))SUBAP=SUBPX;/* task PA 9: the compositor moves it */else " + a.strip(), 1)

a = "function frame0(now){if(EXFZ){cpuFrame(0);return}"
assert s.count(a) == 1, 'anchor frame0'
B = r"""/* (task PA 9) Center/Stay/Lead follow: the canvas's sub-step offset SUBPX moves by ONE Web Animation per drawn view (linear,
   at the playhead's speed) instead of a transform written every frame (each write made Chromium redo its layer list).
   true = the animation shows sub (frame0 writes nothing). UI.paGlide=false = as before. tools/perf/pa/pa9.py */
const PAGL={a:null,key:'',s0:0,t0:0,v:0,end:0,starts:0,keep:0,rt:[],hold:0,why:''};
function paSubGlideStop(){const A=PAGL.a;if(!A)return false;PAGL.a=null;try{A.cancel()}catch(e){}SUBAP=NaN;/* frame0 writes the inline value again */return true}
function paSubGlide(sub,now){const tl=document.timeline&&document.timeline.currentTime!=null?document.timeline.currentTime:now,pn=performance.now();
  const fm=UI.followMode;if(UI.paGlide===false||!arr.animate||pn<PAGL.hold||!(play.on&&!play.counting&&UI.follow&&(fm==='center'||fm==='stay'||fm==='lead'))||LFF||(md&&md.k!=='move')||(ad&&ad.k!=='pan')||!isFinite(sub)){paSubGlideStop();return false}
  const b=curDisp(),e=.01,sp=secOf(b+e)-secOf(b),v=sp>0?e/sp/1000*V.ppb:0;if(!(v>1e-6&&v<50)){paSubGlideStop();return false}
  const d=(window.devicePixelRatio||1)*ZOOM,key=V.x+'|'+V.ppb+'|'+d;
  if(PAGL.a&&PAGL.key===key&&Math.abs(v-PAGL.v)<=PAGL.v*.003){const p=PAGL.s0+(tl-PAGL.t0)*PAGL.v;if(Math.abs(p-sub)*d<=.34&&tl<PAGL.end){PAGL.keep++;return true}PAGL.why=tl>=PAGL.end?'end':'drift'}
  else PAGL.why=!PAGL.a?'new':PAGL.key!==key?'view':'tempo';
  const rt=PAGL.rt;rt.push(pn);while(rt.length&&pn-rt[0]>250)rt.shift();if(rt.length>45){rt.length=0;paSubGlideStop();PAGL.hold=pn+500;return false}
  const D=600,T=x=>'translate3d('+(-x).toFixed(3)+'px,0,0)';if(PAGL.a){try{PAGL.a.cancel()}catch(_){}PAGL.a=null}
  let A;try{A=arr.animate([{transform:T(sub)},{transform:T(sub+v*D)}],{duration:D,easing:'linear',fill:'forwards'});A.startTime=tl}
  catch(err){if(A)try{A.cancel()}catch(_){}PAGL.hold=pn+2000;SUBAP=NaN;return false}
  Object.assign(PAGL,{a:A,key,s0:sub,t0:tl,v,end:tl+D-30});PAGL.starts++;return true}
"""
s = s.replace(a, B + a, 1)
open(f, 'w', encoding='utf-8').write(s)
print('ok')
