# task WFX stage 4 (Ilja 15 Dec 2026: "when you choose a different mode, like beats or complex, ... the WAV file changes"; audit R3):
#   Smooth re-anchors every grain on the marker map (no drift, sample-exact when nothing moved), Beats crossfades are equal (no bump at
#   each hit), Complex never goes over the source's peak (a short look-ahead-free block limiter).  python3 tools/edits/wfx/wfx4_edit.py index.html
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html';s=open(p,encoding='utf-8').read()
if 'task WFX stage 4' in s:print('already applied');sys.exit(0)
def rep(a,b):
  global s
  n=s.count(a);assert n==1,(n,a[:120]);s=s.replace(a,b,1)
# Smooth: start one hop early so the first samples are not faded in; read position comes from the marker map every grain (was added up, so it drifted);
# where carrying on is already where the map says, no search (the search could jump to a louder match and change the wave with nothing moved)
rep("  let anaPos = 0, prev = 0, seg = 0, emitted = 0;\n  while (emitted < outN) {\n    const t = emitted / sr;",
    "  /* task WFX stage 4: start one hop early, read position from the marker map every grain, no search where carrying on already fits */\n  let anaPos = 0, prev = -2 * H, seg = 0, emitted = -H;\n  while (emitted < outN) {\n    const t = emitted / sr;")
rep("    const nominal = Math.round(anaPos), cont = prev + H;",
    "    anaPos = (a.s + (t - a.t) * rate) * sr;\n    const nominal = Math.round(anaPos), cont = prev + H;")
rep("      if (cc > bestC) { bestC = cc; best = cand; }\n    }\n    for (let c = 0; c < C; c++) {",
    "      if (cc > bestC) { bestC = cc; best = cand; }\n    }\n    if (Math.abs(cont - nominal) <= 1) best = cont; else if (Math.abs(rate - 1) < 1e-4) best = nominal;\n    for (let c = 0; c < C; c++) {")
rep("      for (let i = 0; i < H; i++) o[emitted + i] = ac[i];",
    "      for (let i = 0; i < H; i++) { const k = emitted + i; if (k >= 0) o[k] = ac[i]; }")
rep("    emitted += H; prev = best; anaPos += H * rate;","    emitted += H; prev = best;")
# Beats: each piece after the first starts xf before its hit with a fade-in, the piece before fades out over the same xf (equal, so at the
# original speed the sum is the source itself); the hit itself is never faded
rep("const loop=Lt>Ls,Lw=Math.min(Ls,Math.max(2*xf,Math.min(Math.round(Ls*.3),Math.round(sr*.12)))),P=Lw-xf,ls0=s0+Ls-Lw,e0=s0+Ls-xf,tot=Lt+xf;",
    "const loop=Lt>Ls,Lw=Math.min(Ls,Math.max(2*xf,Math.min(Math.round(Ls*.3),Math.round(sr*.12)))),P=Lw-xf,ls0=s0+Ls-Lw,e0=s0+Ls-xf,last=k===S.length-2,tot=Lt,j0=k>0?-xf:0;/* task WFX stage 4 */")
rep("      for(let j=0;j<tot;j++){const oi=o0+j;if(oi>=outN)break;let v;",
    "      for(let j=j0;j<tot;j++){const oi=o0+j;if(oi>=outN)break;if(oi<0)continue;let v;")
rep("        if(!loop||j<Ls-xf){const si=s0+j;v=si<N?x[si]:0}",
    "        if(!loop||j<Ls-xf){const si=s0+j;v=si>=0&&si<N?x[si]:0}")
rep("        let w=j<fi&&k>0?j/fi:1;if(j>=Lt)w*=1-(j-Lt)/xf;o[oi]+=v*w}}}",
    "        let w=j<0?(j+xf)/xf:1;if(!last&&j>=Lt-xf)w*=Math.max(0,(Lt-j)/xf);o[oi]+=v*w}}}")
# Complex: never louder than the source's peak
rep('if(d.mode==="cx"){try{out=await wseRun(d)}catch(x){err=String(x&&x.message||x);out=null}self.wseFreeBig()}',
    'const spk=wrpPk(d.chs);if(d.mode==="cx"){try{out=await wseRun(d)}catch(x){err=String(x&&x.message||x);out=null}self.wseFreeBig();if(out)wrpGuard(out,spk)}')
rep("+'\\n'+wrpDrum.toString();","+'\\n'+wrpDrum.toString()+'\\n'+wrpPk.toString()+'\\n'+wrpGuard.toString();")
rep("/* task WRP: the hit finder on plain channel arrays,",
    """/* task WFX stage 4: peak of channel arrays, and a block limiter that keeps a render at or under lim (gain per 256 samples = min of its
   neighbours, glided between block centres, so no sample passes lim and no click). Run in the warp worker on Complex renders. */
function wrpPk(chs){let m=0;for(const x of chs)for(let i=0;i<x.length;i++){const v=x[i]<0?-x[i]:x[i];if(v>m)m=v}return m}
function wrpGuard(out,lim){if(!(lim>0))return;const N=out[0].length,B=256,nb=Math.ceil(N/B),g=new Float32Array(nb);let any=false;
  for(let b=0;b<nb;b++){let m=0;const e=Math.min(N,(b+1)*B);for(const x of out)for(let i=b*B;i<e;i++){const v=x[i]<0?-x[i]:x[i];if(v>m)m=v}g[b]=m>lim?lim/m:1;if(m>lim)any=true}if(!any)return;
  const h=new Float32Array(nb);for(let b=0;b<nb;b++)h[b]=Math.min(g[b],b>0?g[b-1]:1,b<nb-1?g[b+1]:1);
  for(let b=0;b<nb;b++){const c0=b*B+B/2;for(let i=b*B,e=Math.min(N,(b+1)*B);i<e;i++){const nbh=i<c0?(b>0?h[b-1]:h[b]):(b<nb-1?h[b+1]:h[b]),f=Math.abs(i-c0)/B,gg=h[b]+(nbh-h[b])*f;if(gg<1)for(const x of out)x[i]*=gg}}}
/* task WRP: the hit finder on plain channel arrays,""")
open(p,'w',encoding='utf-8').write(s);print('ok')
