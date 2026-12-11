# task SSE 5 (Ilja, 11 Dec 2026, 14:27: "the stereoscope ... still quite laggy ... without impacting CPU"): the scopes now change on every
# frame up to about 60 a second with the same sound reads (30 a second): each reading's dots are drawn in two halves, the second half on the
# in-between frame (the afterglow fades in two smaller steps). Same dots per second, same reads; only the small picture copies double.
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task SSE 5' in s: sys.exit('already applied')
def rep(a,b):
    global s
    assert s.count(a)==1,('anchor',a[:80],s.count(a))
    s=s.replace(a,b,1)
rep("function sseDraw(E,L,R,n,col){const x=E.x,W=SSE.W,H=SSE.H;x.globalCompositeOperation='destination-out';x.fillStyle=L?'rgba(0,0,0,.3)':'rgba(0,0,0,.4)';",
    "/* task SSE 5: part 0 = a new reading's first half of the dots (and its peak), part 1 = the second half, on the in-between frame */\nfunction sseDraw(E,L,R,n,col,part){part=part|0;const x=E.x,W=SSE.W,H=SSE.H;x.globalCompositeOperation='destination-out';x.fillStyle=L?'rgba(0,0,0,.16)':'rgba(0,0,0,.4)';")
rep("if(!L)return;let pk=0;for(let i=0;i<n;i++){const m=Math.abs(L[i]+R[i]),d=Math.abs(R[i]-L[i]),a=m>d?m:d;if(a>pk)pk=a}pk*=.7071;E.pk=Math.max(pk,E.pk*.92);",
    "if(!L)return;if(!part){let pk=0;for(let i=0;i<n;i++){const m=Math.abs(L[i]+R[i]),d=Math.abs(R[i]-L[i]),a=m>d?m:d;if(a>pk)pk=a}pk*=.7071;E.pk=Math.max(pk,E.pk*.92)}")
rep("for(let i=0;i<n;i+=st){const l=L[i],r=R[i];let m=(l+r)*.7071,sd=(r-l)*.7071;if(m<0){m=-m;sd=-sd}const as=sd<0?-sd:sd;if(m+as<1e-5)continue;const out=as>m*1.8;",
    "for(let i=part*st;i<n;i+=2*st){const l=L[i],r=R[i];let m=(l+r)*.7071,sd=(r-l)*.7071;if(m<0){m=-m;sd=-sd}const as=sd<0?-sd:sd;if(m+as<1e-5)continue;const out=as>m*1.8;")
rep("if(e>n*1e-5){sseDraw(E,B[0],B[1],n,col);live=true;E.q=0}}\n    if(!live){if(E.q>=8)continue;E.q++;sseDraw(E,null,null,0,col)}",
    "if(e>n*1e-5){sseDraw(E,B[0],B[1],n,col,0);live=true;E.q=0;/* task SSE 5: kept for the in-between frame */if(!E.L||E.L.length!==n){E.L=new Float32Array(n);E.R=new Float32Array(n)}E.L.set(B[0].subarray(0,n));E.R.set(B[1].subarray(0,n));E.n=n;E.gs=gs;E.tw=1}}\n    if(!live){E.tw=0;if(E.q>=8)continue;E.q++;sseDraw(E,null,null,0,col)}")
rep("function sseFrame(t){SSE.raf=0;if(document.hidden)return;if(t-SSE.lt>=30){SSE.lt=t;if(!(typeof pcuGest==='function'&&pcuGest()))sseTick()}",
    """/* task SSE 5: the in-between frame: the second half of each live picture's dots, copied to its screens (no sound read, no box read) */
function sseTween(){const col=ufScCols().ink;for(const E of SSE.c.values()){if(!E.tw||!E.L)continue;E.tw=0;sseDraw(E,E.L,E.R,E.n,col,1);for(const g of E.gs)if(g.cv.isConnected)sseCopy(E,g,g.cv.width,g.cv.height)}}
function sseFrame(t){SSE.raf=0;if(document.hidden)return;if(t-SSE.lt>=30){SSE.lt=t;if(!(typeof pcuGest==='function'&&pcuGest()))sseTick()}else if(t-SSE.lt>=12&&!(typeof pcuGest==='function'&&pcuGest()))sseTween()""")
open(p,'w',encoding='utf-8').write(s);print('ok')
