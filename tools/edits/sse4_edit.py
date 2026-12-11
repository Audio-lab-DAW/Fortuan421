# task SSE 4 (Ilja, 11 Dec 2026, 13:24): stereoscopes smoother (30 a second, in step with the screen's frames, instead of a 20/s timer) at
# about the same CPU (256 samples a read instead of 512), and a width scale where narrow sounds show some width and very wide ones stay on screen.
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task SSE 4' in s: sys.exit('already applied')
def rep(a,b):
    global s
    assert s.count(a)==1,('anchor',a[:70],s.count(a))
    s=s.replace(a,b,1)
# 1) the drawing: polar angle with a square-root spread; level as radius
old_start="function sseDraw(E,L,R,n,col){"
i=s.index(old_start);j=s.index("\n  x.globalAlpha=1}\n",i)+len("\n  x.globalAlpha=1}\n")
new='''/* task SSE 4: the width scale. A stereo-field scope (goniometer) folded to its front half: up = mid (L+R), across = side (R-L), both against
   the recent peak, so a quiet part stays near the bottom centre instead of scattering. Mono is a vertical line, a hard left/right sound a
   diagonal, a wide or out-of-phase sound spreads sideways. Across is gently compressed (log curve): a narrow sound gets visible width, a very
   wide one stays on screen (it reaches the edges, never past them). Red: clearly more side than mid (out of phase). */
function sseDraw(E,L,R,n,col){const x=E.x,W=SSE.W,H=SSE.H;x.globalCompositeOperation='destination-out';x.fillStyle=L?'rgba(0,0,0,.3)':'rgba(0,0,0,.4)';x.fillRect(0,0,W,H);x.globalCompositeOperation='source-over';
  if(!L)return;let pk=0;for(let i=0;i<n;i++){const m=Math.abs(L[i]+R[i]),d=Math.abs(R[i]-L[i]),a=m>d?m:d;if(a>pk)pk=a}pk*=.7071;E.pk=Math.max(pk,E.pk*.92);const gn=1/Math.max(.02,E.pk),st=Math.max(1,n>>7),cx=W/2,hw=W/2-2,top=3,hh=H-6,KX=6,LK=1/Math.log(1+KX);
  for(let pass=0;pass<2;pass++){x.fillStyle=pass?'#ff4d6d':col;x.globalAlpha=pass?.8:.75;
    for(let i=0;i<n;i+=st){const l=L[i],r=R[i];let m=(l+r)*.7071,sd=(r-l)*.7071;if(m<0){m=-m;sd=-sd}const as=sd<0?-sd:sd;if(m+as<1e-5)continue;const out=as>m*1.8;if(out!==!!pass)continue;
      const v=Math.min(1,as*gn),px=cx+(sd<0?-1:1)*Math.log(1+KX*v)*LK*hw,py=top+hh-Math.min(1,m*gn)*hh;x.fillRect(px-1.2,py-1.2,2.4,2.4)}}
  x.globalAlpha=1}
'''
s=s[:i]+new+s[j:]
# 2) 256 samples a read (the newest), the same buffers for the web and the engine path
rep("const col=ufScCols().ink,B=SSE.b||(SSE.b=[new Float32Array(512),new Float32Array(512)]);","const col=ufScCols().ink,B=SSE.b||(SSE.b=[new Float32Array(256),new Float32Array(256)]);")
rep("SSE.n.read++;const n=Math.min(N.aL.fftSize||512,512);","SSE.n.read++;const n=Math.min(N.aL.fftSize||256,256);")
# 3) in step with the frames: the 50 ms timer only wakes a frame loop, which draws every ~33 ms while anything sounds or fades, then stops
rep("/* the old drawers hand over to the engine */\nufScTick=sseTick;",
"""/* the old drawers hand over to the engine; task SSE 4: the old 20/s timer only starts a frame loop (30 a second, in the frame) that stops when all is still */
function sseKick(){if(SSE.raf||document.hidden)return;const go=(play.on||(typeof LIVE==='object'&&LIVE&&LIVE.size>0));if(!go&&!SSE.on)return;SSE.lt=0;SSE.raf=requestAnimationFrame(sseFrame)}
function sseFrame(t){SSE.raf=0;if(document.hidden)return;if(t-SSE.lt>=30){SSE.lt=t;if(!(typeof pcuGest==='function'&&pcuGest()))sseTick()}
  if(SSE.on||play.on||(typeof LIVE==='object'&&LIVE&&LIVE.size>0))SSE.raf=requestAnimationFrame(sseFrame)}
ufScTick=sseKick;""")
open(p,'w',encoding='utf-8').write(s);print('ok')
