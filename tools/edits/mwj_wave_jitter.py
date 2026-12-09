"""Task MWJ (9 Dec): Map wave scroll jitter. Re-runnable anchor edit on index.html.
Cause: zoomed out, each screen column took the song columns floor(bx(x)*K)..floor(bx(x+1)*K) with bx built from the
rounded anchor; float error flipped those bounds frame to frame (up to ~6% of columns at 120 bpm), so peaks jumped
between neighbouring pixels. Also the wave moved in whole CSS-px steps (2 device px on Retina, uneven at UI scale != 100%).
Fix: every screen column is tied to a fixed song column index k (bins from k*cpp only), and the wave moves in whole
device pixels (D), so each column always rasterizes the same. Zoomed in, samples are tied to k too. Same work per frame."""
import sys,re
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task MWJ' in s: print('already applied');sys.exit(0)
def rep(a,b):
    global s
    assert s.count(a)==1,('anchor',a[:80],s.count(a))
    s=s.replace(a,b)
rep("Aq=cpp>=1.2?Math.round(A/bpp)*bpp:A/* task MPH: whole columns, so the wave shifts without shimmer */,bx=x=>Aq+(x-ax)*bpp,xb=b=>ax+(b-Aq)/bpp,",
    "Aq=A,bx=x=>Aq+(x-ax)*bpp,xb=b=>ax+(b-Aq)/bpp,"
    "dps=(()=>{try{const a=g.getTransform().a;return a>0&&isFinite(a)?a:1}catch(e){return 1}})(),"
    "D=Math.round(A/bpp*dps)-Math.round(ax*dps),kb=Math.floor(D/dps+1e-9),fo=D/dps-kb/* task MWJ: the wave moves in whole device pixels (D) and screen column x always shows song column kb+x, drawn at x-fo, so it never changes shape while it scrolls */,")
rep("if(per)for(let b=Math.ceil(b0/per)*per;b<=b1;b+=per){const x=Math.round(xb(b));",
    "if(per)for(let b=Math.ceil(b0/per)*per;b<=b1;b+=per){const x=Math.round(b/bpp*dps-D)/dps;")
rep("let hx=null,hy=0,ht=0,hb=0,r0=-1;const cline=x=>{if(r0>=0&&!mic){g.fillStyle='rgba(255,255,255,.07)';g.fillRect(r0,mid,x-r0,1)}r0=-1};\n  for(let x=0;x<w;x++){let mn=0,mx=0,vs=0,has=false,cl=0;",
    "let hx=null,hy=0,ht=0,hb=0,r0=-1;const cline=x=>{if(r0>=0&&!mic){g.fillStyle='rgba(255,255,255,.07)';g.fillRect(r0,mid,x-r0,1)}r0=-1};\n  for(let xi=0;xi<=w;xi++){const k=kb+xi,x=xi-fo;let mn=0,mx=0,vs=0,has=false,cl=0;")
rep("if(cpp<1.2){const cf=bx(x+.5)*K-.5,c=Math.floor(cf)",
    "if(cpp<1.2){const cf=(k+.5)*cpp-.5,c=Math.floor(cf)")
rep("else{const c0=Math.max(s.lo,Math.floor(bx(x)*K)),c1=Math.min(s.hi,Math.max(Math.floor(bx(x)*K)+1,Math.floor(bx(x+1)*K)));",
    "else{const k0=Math.floor(k*cpp),c0=Math.max(s.lo,k0),c1=Math.min(s.hi,Math.max(k0+1,Math.floor((k+1)*cpp)));")
rep("  cline(w);for(let b=0;b<16;b++)if(P[b]){g.strokeStyle=tab[b];g.stroke(P[b])}\n  LFSG.A=A;",
    "  cline(w+1-fo);for(let b=0;b<16;b++)if(P[b]){g.strokeStyle=tab[b];g.stroke(P[b])}\n  LFSG.A=A;")
rep("else{const f1=hx===null||Math.abs(yt-ht)<=Math.abs(yb-ht)?yt:yb,f2=f1===yt?yb:yt,q=pth(bkt);q.moveTo(hx===null?x:hx,hx===null?f1:ht);q.lineTo(x,f1);q.lineTo(x,f2);hx=x;ht=f2}}",
    "else{const f1=k&1?yb:yt/* task MWJ: top-first on even song columns, bottom-first on odd, so the line's joins never depend on where the left edge is */,f2=f1===yt?yb:yt,q=pth(bkt);q.moveTo(hx===null?x:hx,hx===null?f1:ht);q.lineTo(x,f1);q.lineTo(x,f2);hx=x;ht=f2}}")
open(p,'w',encoding='utf-8').write(s);print('ok')
