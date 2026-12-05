#!/usr/bin/env python3
"""Task PM 1b: lfMvTick (the Map strip's analyser views: stereo field, spectrum, waveform, level) costs nothing at rest
and less while playing. Re-runnable edit of index.html with asserted anchors. python3 tools/perf/pm/pm1b.py [index.html]
1. At rest (no sound for 1.8 s, nothing forced) the views were drawn again every 300 ms forever. Now, once what they
   show has not changed for 60 of those redraws (18 s: the stereo field's fade has reached its last pixel by then), the
   redraws stop until something they show changes (pmMvSig: sizes, zoom, meter and loudness values and holds, sources,
   accent colour, the waveform's history and offset, playing, held keys). A change draws at once, as before.
2. lfMvDots (the stereo field's dots) went over all 1024 samples 24 times, once per colour; now one pass sorts them
   by colour (same order inside a colour, same coordinates), so the same rectangles are drawn in the same order.
3. lfMvVis (4 times a second) read the strip's clientWidth and clientHeight, which forced a layout in the middle of the
   frame (about 1 ms each in the cloud, at rest too). Now a ResizeObserver keeps those two numbers (read in its callback,
   when the layout is fresh anyway); lfMvVis uses them, so its decisions are the same without the forced layout."""
import sys
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(F, encoding='utf-8').read()
def rep(old, new, tag, mark=None):
    global s
    if (mark or new) in s: print(tag, 'already applied'); return
    assert s.count(old) == 1, (tag, s.count(old)); s = s.replace(old, new); print(tag, 'applied')
rep("if(sig)ov.act=now;const active=now-(ov.act||-1e9)<1800;if(!active&&!LFMV.force){if(now-(ov.idle||0)<300)return;ov.idle=now}",
    "if(sig)ov.act=now;const active=now-(ov.act||-1e9)<1800;if(!active&&!LFMV.force){if(now-(ov.idle||0)<300)return;ov.idle=now;if(pmMvRest(ov))return}else PM1B.n=0;/* task PM 1b: at rest, no redraw once nothing shown changes */",
    'rest gate')
OLD_DOTS = """function lfMvDots(g,L,R,o,len,cx,cy,r,k,M,st){const n=len-o;if(!M.lfb||M.lfb.length<n)M.lfb=new Uint8Array(Math.max(n,1024));const B=M.lfb;
  for(let i=0;i<n;i++){const l=L[o+i],rr=R[o+i],sd=(rr-l)*.7071,m=(l+rr)*.7071,a=Math.max(sd<0?-sd:sd,m<0?-m:m);B[i]=a<1e-4?255:Math.min(23,Math.floor(Math.pow(Math.min(1,a),.7)*24))}
  for(let q=0;q<24;q++){g.fillStyle=st.noHeat?'#e8ecf4':LFHC[q];for(let i=0;i<n;i++){if(B[i]!==q)continue;const l=L[o+i],rr=R[o+i],sd=(rr-l)*.7071,m=(l+rr)*.7071;g.fillRect(cx+clamp(sd*k,-r,r)-.6,cy-clamp(m*k,-r,r)-.6,1.3,1.3)}}}"""
NEW_DOTS = """function lfMvDots(g,L,R,o,len,cx,cy,r,k,M,st){const n=len-o;if(!M.lfb||M.lfb.length<n){const N=Math.max(n,1024);M.lfb=new Uint8Array(N);M.lfx=new Float64Array(N);M.lfy=new Float64Array(N);M.lfo=new Int32Array(N)}const B=M.lfb,X=M.lfx,Y=M.lfy,O=M.lfo,C=new Int32Array(25);
  /* task PM 1b: one pass sorts the dots by colour (ascending index inside each colour, the same coordinates as before), then each colour draws its own; it used to go over every sample once per colour */
  for(let i=0;i<n;i++){const l=L[o+i],rr=R[o+i],sd=(rr-l)*.7071,m=(l+rr)*.7071,a=Math.max(sd<0?-sd:sd,m<0?-m:m),q=a<1e-4?255:Math.min(23,Math.floor(Math.pow(Math.min(1,a),.7)*24));B[i]=q;if(q<24){C[q+1]++;X[i]=cx+clamp(sd*k,-r,r)-.6;Y[i]=cy-clamp(m*k,-r,r)-.6}}
  for(let q=0;q<24;q++)C[q+1]+=C[q];const P=C.slice(0,24);for(let i=0;i<n;i++){const q=B[i];if(q<24)O[P[q]++]=i}
  for(let q=0;q<24;q++){g.fillStyle=st.noHeat?'#e8ecf4':LFHC[q];for(let j=C[q],e=C[q+1];j<e;j++){const i=O[j];g.fillRect(X[i],Y[i],1.3,1.3)}}}
/* task PM 1b: lfMvFrame at rest. pmMvSig is everything the four views show when no sound plays; pmMvRest lets 60 rest redraws
   (300 ms apart, as before) through after any change, so fades and holds finish, then skips until the signature changes */
const PM1B={s:'',n:0,skip:0,draws:0};
function pmMvSig(ov){const w=ov.ms&&ov.ms.wave,T=typeof lmTarget==='function'?lmTarget():[],I=typeof INL==='object'?INL:{};let ac='';try{ac=(typeof TMS==='object'&&TMS.tok&&TMS.tok.accent)||''}catch(e){}let sc='';try{sc=spoCol('master')}catch(e){}
  return[LFMV.sig,FITV,ZOOM,MT2.l,MT2.r,MT2.hl,MT2.hr,MT2.over,MT2.max,LM.M,LM.S,LM.I,LM.tpMax,LM.LRA,I.i,I.n,T.join(':'),ov.src.join('+'),LFMV.wo,sc,ac,w?w.tot:-1,w?w.n:-1,play.on,typeof LIVE==='object'&&LIVE?LIVE.size:0,UI.lfMapV,JSON.stringify([UI.lfLv,UI.lfT,UI.lfWv])].join('|')}
function pmMvRest(ov){const P=PM1B,s=pmMvSig(ov);if(s!==P.s){P.s=s;P.n=0}if(P.n>=60){P.skip++;return true}P.n++;P.draws++;return false}"""
rep(OLD_DOTS, NEW_DOTS, 'dots', 'task PM 1b: one pass sorts the dots')
i0 = s.index('function lfMvVis(){'); i1 = s.index("\n/* the analyser's frame loop", i0); VIS = s[i0:i1]
if 'PM1BV' not in VIS:
    A = "function lfMvVis(){const mw=document.getElementById('mapw'),cv=mw&&mw.querySelector('.cv');"
    assert VIS.startswith(A) and VIS.count('cv.clientWidth') == 3 and VIS.count('cv.clientHeight') == 3, 'lfMvVis anchors'
    V2 = A + 'if(cv)pmMvSize(cv);/* task PM 1b: sizes from a ResizeObserver, no forced layout */' + VIS[len(A):].replace('cv.clientWidth', 'PM1BV.w').replace('cv.clientHeight', 'PM1BV.h')
    s = s[:i0] + V2 + s[i1:]; print('vis applied')
else: print('vis already applied')
rep("function pmMvRest(ov){", """/* task PM 1b: the strip's size (clientWidth, clientHeight), kept by a ResizeObserver; read directly where it cannot observe */
const PM1BV={cv:null,w:0,h:0,ro:null};
function pmMvSize(cv){const P=PM1BV;if(P.cv!==cv){P.cv=cv;try{if(P.ro)P.ro.disconnect();P.ro=new ResizeObserver(()=>{P.w=cv.clientWidth;P.h=cv.clientHeight});P.ro.observe(cv,{box:'border-box'})}catch(e){P.ro=null}P.w=cv.clientWidth;P.h=cv.clientHeight}else if(!P.ro){P.w=cv.clientWidth;P.h=cv.clientHeight}return P}
function pmMvRest(ov){""", 'size cache', 'const PM1BV=')
open(F, 'w', encoding='utf-8').write(s)
