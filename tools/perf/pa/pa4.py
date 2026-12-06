#!/usr/bin/env python3
"""TRIED 6 Dec 2026 02:00 UTC, MEASURED WORSE IN THE CLOUD, NOT APPLIED (index.html unchanged; see docs/lanes/pa-next.md). Kept as the
working start of PA 1b: it applies cleanly to v0.753 and its picture matched a full draw in page (tools/perf/pa/pa4_cmp.js).
Task PA 4 (PA 1b, first part): follow by the compositor. While Center or Stay follow plays, the arrangement view moves a little
every frame, so lane A's drawArr painted the whole canvas every frame (the scroll tiles were refused: their kept copy cost a
whole-canvas copy each frame). Now the scrolling area's picture lives on its own canvas layer under the arrangement canvas
(#arrPaW > div > #arrPaC), a strip wider than the view, and is moved with a transform by whole device pixels; the arrangement
canvas is transparent over that area. Each frame lane A's drawArr paints only what the scroll tiles paint anyway (uvPrep: the
band that scrolled in, everything outside the scrolling area, the master lane, clips crossing the left edge, group bars, hints,
automation lanes, changed clips); those pixels are copied into the strip and cleared from the arrangement canvas. When the
strip runs out (every few seconds) it is moved back once. Anything else (a full draw: an edit the tiles cannot do, a zoom, the
overview, recording, a drag, a software renderer) draws in full as before and starts a fresh strip. What is drawn never changes,
only where its pixels are kept. Readers of the arrangement's pixels (the edge light's tiny copy, the overview's picture) get the
whole picture painted back for the moment they read.
Re-runnable:  python3 tools/perf/pa/pa4.py [repo root]"""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PA 4)' in s:
    print('already in'); sys.exit(0)
for nm in ('PAS', 'paGrid', 'paStripOk', 'paSrc', 'paStripBox', 'paStripShift', 'paStripPost', 'paStripPlace', 'paStripFill', 'paStripHide'):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'

def rep(a, b):
    global s
    assert s.count(a) == 1, 'anchor: ' + a[:80]
    s = s.replace(a, b, 1)

# 1. uvPrep: following is refused only when the strip cannot be used
rep("if(paFollowMoves()){UVT.why='follow';UVT.force=0;UVT.next=null;return null}",
    "if(paFollowMoves()&&!paStripOk()){UVT.why='follow';UVT.force=0;UVT.next=null;return null}")
# 2. the kept picture while the strip is used: the strip itself
rep("const own=typeof PHL==='object'&&PHL.on&&!PHL.keep,src=own?(",
    "const own=typeof PHL==='object'&&PHL.on&&!PHL.keep,src=paStripOk()?paSrc(W,H)/* task PA 4 */:own?(")
rep("&&!(play.on&&UI.follow&&(UI.followMode==='center'||UI.followMode==='stay'));",
    "&&!(paFollowMoves()&&!paStripOk())&&!(PAS.live&&!paStripOk())/* task PA 4 */;")
# 3. the strip moves only sideways and only forwards (a jump back or a vertical move draws in full and starts a fresh strip)
rep("if(moved&&(kx1-kx0<64||ky1-ky0<32)){UVT.why='far';return null}",
    "if(moved&&(kx1-kx0<64||ky1-ky0<32)){UVT.why='far';return null}\n  if(src&&src===PAS.c&&(dy||PAS.T+dx>0||Math.abs(dxU*D-dx)>1e-3)){UVT.why='pa back';return null}/* task PA 4: and only by whole device pixels (the strip's picture and the view on the same pixel grid) */")
# 4. instead of copying the kept picture back onto the canvas: move the strip, clear its area on the canvas
rep("if(moved&&(dx||dy)){g.save();g.beginPath();g.rect(kx0,ky0,kx1-kx0,ky1-ky0);g.clip();",
    "if(src&&src===PAS.c){paStripShift(g,dx)}/* task PA 4 */\n  else if(moved&&(dx||dy)){g.save();g.beginPath();g.rect(kx0,ky0,kx1-kx0,ky1-ky0);g.clip();")
# 5. after lane A's drawing: the new pixels go into the strip (or a fresh strip after a full draw)
rep("  UVT.next=null;UVT.px.all+=W*H;",
    "  try{paStripPost(p)}catch(e){console.warn('Fortuan PA 4: strip off',e);PAS.on=false;paStripHide()}/* task PA 4 */\n  UVT.next=null;UVT.px.all+=W*H;")

# 6. the strip itself, after the scroll tiles' wrapper
a = "/* ===== task TM1 (lane S): themes, the semantic tokens on top of LOOK"
assert s.count(a) == 1, 'anchor TM1'
s = s.replace(a, r"""/* (task PA 4) follow by the compositor (plan item PA 1b, first part): the scrolling area's picture is a strip on its own layer under the
   arrangement canvas, moved with a transform; the canvas is transparent there. The strip has the canvas's origin and scale (so both land on the same
   screen pixels) and holds pixels only inside the box: PAS.T is its offset in device pixels (view x = strip x + T, view y = strip y).
   PAS.P: the box [x0,y0,x1,y1] in device pixels (the scroll tiles' kept box: the scrolling area, one pixel in from every edge). PAS.on=false: off. */
const PAS={on:true,live:false,c:null,w:null,T:0,P:null,key:'',M:0,cur:null,tf:'',bf:'',cp:null,n:{strip:0,build:0,rebase:0,fill:0,hide:0}};
function paStripOk(){return!!(PAS.on&&!PAS.hold&&paFollowMoves()&&uvShift()&&typeof PHL==='object'&&PHL.on&&!PHL.keep&&!(typeof OVW==='object'&&(OVW.on||OVW.a))&&!REC.on&&!ad&&!RS&&UVT.on&&!UVT.bad)}
function paStripBox(){const D=DPX,w=fitRect(arr).width/ZOOM,h=fitRect(arr).height/ZOOM,ax0=X0,ax1=X0+arrW,ay1=TH.under?h-BY:h;
  return[Math.ceil((ax0+UVT.sticky)*D)+1,Math.ceil(AY*D)+1,Math.floor(Math.min(ax1,w)*D)-1,Math.floor(Math.min(ay1,h)*D)-1]}
function paSrc(W,H){if(!PAS.live||!PAS.c)return null;const P=paStripBox();return PAS.key===W+'x'+H+'|'+P.join(',')+'|'+DPX?PAS.c:null}
/* the view moved by dx device pixels (dx<0: forwards): move the strip; when it runs out, its picture moves back once to its start */
function paStripShift(g,dx){const P=PAS.P,bw=P[2]-P[0],x=PAS.c.getContext('2d');let T=PAS.T+dx;x.setTransform(1,0,0,1,0,0);
  if(-T>PAS.M){const o=-PAS.T;x.globalCompositeOperation='copy';x.drawImage(PAS.c,o,0,PAS.c.width-o,PAS.c.height,0,0,PAS.c.width-o,PAS.c.height);x.globalCompositeOperation='source-over';T=dx;x.clearRect(0,0,Math.max(0,P[0]-T),PAS.c.height);PAS.n.rebase++}
  /* what scrolled out of the box on the left leaves the strip (it holds pixels only inside the box) */
  else if(dx<0){const k=Math.max(64,2-dx);x.clearRect(Math.max(0,P[0]-T-k),0,k,PAS.c.height)}
  PAS.T=T;g.clearRect(P[0],P[1],bw,P[3]-P[1]);PAS.cur=1}
function paStripMake(){if(PAS.w&&PAS.w.isConnected)return;const w=document.createElement('div');w.id='arrPaW';w.setAttribute('aria-hidden','true');
  w.style.cssText='position:absolute;left:0;top:0;width:100%;height:100%;overflow:hidden;pointer-events:none;display:none';
  w.innerHTML='<canvas id="arrPaC" width="1" height="1" style="position:absolute;left:0;top:0;will-change:transform"></canvas>';
  arr.before(w);PAS.w=w;PAS.c=w.firstChild;PAS.tf=PAS.bf='';PAS.cp=null}
/* where the strip shows: at the canvas's origin, in the canvas's own CSS pixel size per device pixel, moved by T and the canvas's sub-pixel offset */
function paStripPlace(){const sx=fitRect(arr).width/ZOOM/arr.width,sy=fitRect(arr).height/ZOOM/arr.height,c=PAS.c;
  const bf=sx+'|'+sy+'|'+c.width+'x'+c.height;if(bf!==PAS.bf){PAS.bf=bf;c.style.width=c.width*sx+'px';c.style.height=c.height*sy+'px';PAS.tf=''}
  if(PAS.cp!==GB.clip){PAS.cp=GB.clip;PAS.w.style.clipPath=GB.clip||''}
  const t='translate3d('+(PAS.T*sx-(SUBAP||0)).toFixed(4)+'px,0,0)';if(t!==PAS.tf){PAS.tf=t;c.style.transform=t}
  if(PAS.w.style.display==='none')PAS.w.style.display=''}
/* the view on the device pixel grid (Center and Stay follow put it there; the glide into follow does not): only then a fresh strip */
function paGrid(){const v=V.x*V.ppb*DPX;return Math.abs(v-Math.round(v))<1e-3}
function paStripHide(){if(PAS.w&&PAS.w.style.display!=='none'){PAS.w.style.display='none';PAS.n.hide++}PAS.live=false;PAS.cur=null}
/* after lane A's drawArr (inside the scroll tiles' wrapper): a strip frame copies what was painted inside the box into the strip and clears it from
   the canvas; a full draw while following starts a fresh strip from the canvas; any other full draw puts the canvas back on its own */
function paStripPost(p){const W=arr.width,H=arr.height,g=arr.getContext('2d');
  if(p&&PAS.cur&&PAS.live){PAS.cur=null;const P=PAS.P,R=(UVT.last&&UVT.last.rects)||[],x=PAS.c.getContext('2d'),Q=[];x.setTransform(1,0,0,1,0,0);
    for(const r of R){const x0=Math.max(r[0],P[0]),y0=Math.max(r[1],P[1]),x1=Math.min(r[0]+r[2],P[2]),y1=Math.min(r[1]+r[3],P[3]);if(x1>x0&&y1>y0)Q.push([x0,y0,x1-x0,y1-y0])}
    for(const q of Q){const sx=q[0]-PAS.T,sy=q[1];x.clearRect(sx,sy,q[2],q[3]);x.drawImage(arr,q[0],q[1],q[2],q[3],sx,sy,q[2],q[3])}
    g.save();g.setTransform(1,0,0,1,0,0);for(const q of Q)g.clearRect(q[0],q[1],q[2],q[3]);g.restore();PAS.n.strip++;paStripPlace();return}
  PAS.cur=null;
  if(!p&&paStripOk()&&UVT.base&&initFit&&paGrid()){const P=paStripBox(),bw=P[2]-P[0],bh=P[3]-P[1];if(bw<64||bh<32){paStripHide();return}
    paStripMake();const M=Math.max(1024,Math.round(bw/2)),c=PAS.c;if(c.width!==P[2]+M||c.height!==P[3]){c.width=P[2]+M;c.height=P[3]}
    const x=c.getContext('2d');x.setTransform(1,0,0,1,0,0);x.clearRect(0,0,c.width,c.height);x.drawImage(arr,P[0],P[1],bw,bh,P[0],P[1],bw,bh);
    g.save();g.setTransform(1,0,0,1,0,0);g.clearRect(P[0],P[1],bw,bh);g.restore();
    PAS.P=P;PAS.M=M;PAS.T=0;PAS.key=W+'x'+H+'|'+P.join(',')+'|'+DPX;PAS.live=true;PAS.n.build++;paStripPlace();return}
  if(!p&&PAS.live)paStripHide()}
/* someone reads the arrangement's pixels: paint the strip's picture back into the canvas for that moment (on), then clear it again (off) */
function paStripFill(on){if(!PAS.live||!PAS.P||!PAS.c)return false;const P=PAS.P,g=arr.getContext('2d'),bw=P[2]-P[0],bh=P[3]-P[1];g.save();g.setTransform(1,0,0,1,0,0);
  if(on){g.save();g.beginPath();g.rect(P[0],P[1],bw,bh);g.clip();g.globalCompositeOperation='destination-over';g.drawImage(PAS.c,PAS.T,0);g.restore();PAS.n.fill++}else g.clearRect(P[0],P[1],bw,bh);g.restore();return true}
{const _el=elTick;elTick=function(){const f=paStripFill(true);try{return _el.apply(this,arguments)}finally{if(f)paStripFill(false)}}}
/* the overview fades from a picture of the arrangement: the whole picture, drawn in full, and no strip while it is on */
{const _oe=ovwEnter;ovwEnter=function(){if(PAS.live){PAS.hold=1;try{UVT.base=null;drawArr()}catch(e){}finally{PAS.hold=0}}return _oe.apply(this,arguments)}}
""" + a, 1)
open(f, 'w', encoding='utf-8').write(s)
print('ok')
