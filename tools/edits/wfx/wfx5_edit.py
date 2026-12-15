# task WFX stage 5 (Ilja 15 Dec 2026: "do the Ableton research ... which warp settings we still lack, add the useful ones"):
#   Beats Preserve (hits Find hits shows / 1/16 / 1/8 / 1/4), Transient loop (Off / Forward / Back and forth), Transient envelope;
#   Texture mode (grains, Grain size + Flux); Grain size for Smooth (= Ableton's Tones); Quantize triplets and strength 25/50/75/100 %.
#   python3 tools/edits/wfx/wfx5_edit.py index.html  (after wfx4_edit.py)
import sys,os
p=sys.argv[1] if len(sys.argv)>1 else 'index.html';s=open(p,encoding='utf-8').read()
assert 'task WFX stage 4' in s
if 'task WFX stage 5' in s:print('already applied');sys.exit(0)
def rep(a,b):
  global s
  n=s.count(a);assert n==1,(n,a[:120]);s=s.replace(a,b,1)
# worker: settings object d.o (hits to cut at, loop, envelope, grain, flux); the full hit list it returns stays the detector's own
rep('ons=d.mode==="beats"?wrpOnsets(d.chs[0],d.chs[1]||d.chs[0],d.sr):null;out=(d.mode==="beats"?wrpBeats(d.chs,d.sr,d.pts,ons):d.mode==="pitch"?wrpPitch(d.chs,d.sr,d.pts):warpRender(d.chs,d.sr,d.pts))',
    'ons=d.mode==="beats"&&!(d.o&&d.o.ons)?wrpOnsets(d.chs[0],d.chs[1]||d.chs[0],d.sr):null;out=(d.mode==="beats"?wrpBeats(d.chs,d.sr,d.pts,d.o&&d.o.ons||ons,d.o):d.mode==="pitch"?wrpPitch(d.chs,d.sr,d.pts):warpRender(d.chs,d.sr,d.pts,d.o))')
rep("warpWorker().postMessage({id,key:k,cid:c.id,buf:c.buf,mode:","warpWorker().postMessage({o:typeof wfxOpt==='function'?wfxOpt(c):null,id,key:k,cid:c.id,buf:c.buf,mode:")
# Smooth / Texture: grain size, and Texture's grains without the alignment search, scattered by Flux
rep("function warpRender(chs, sr, pts) {\n  const W = 1024, H = 512, D = 256, DS = 4, DD = 64;     // grain, hop, search, decimation",
    "function warpRender(chs, sr, pts, o) {\n  /* task WFX stage 5: o.g = grain in ms (Smooth = Tones' Grain size, Texture), o.tex = Texture (no search, o.f = Flux 0..1 scatters the grains) */\n  const W = o && o.g ? Math.max(256, Math.min(8192, Math.pow(2, Math.round(Math.log2(o.g * sr / 1000))))) : 1024, H = W / 2, D = W / 4, DS = 4, DD = W / 16;     // grain, hop, search, decimation\n  let rs = 12345; const rnd = () => { rs = (rs * 16807) % 2147483647; return rs / 2147483647; };")
rep("    if (Math.abs(cont - nominal) <= 1) best = cont; else if (Math.abs(rate - 1) < 1e-4) best = nominal;",
    "    if (Math.abs(cont - nominal) <= 1) best = cont; else if (Math.abs(rate - 1) < 1e-4) best = nominal;\n    if (o && o.tex) best = nominal + Math.round((rnd() * 2 - 1) * (o.f || 0) * W);")
# Beats: Transient loop Off / Back and forth, Transient envelope
rep("function wrpBeats(chs,sr,pts,ons){","function wrpBeats(chs,sr,pts,ons,o){const bl=o&&o.bl||'',be=o&&o.be!=null?o.be:100;/* task WFX stage 5 */")
rep("        else if(P<1){const si=s0+j;v=j<Ls&&si<N?x[si]:0}",
    "        else if(P<1||bl==='o'){const si=s0+j;v=j<Ls&&si<N?x[si]:0;if(bl==='o'&&j>=Ls-xf)v*=Math.max(0,(Ls-j)/xf)}\n        else if(bl==='b'){const q=j-(Ls-xf),n=Math.floor(q/Lw),r=q-n*Lw,gn=Math.pow(R,n+1),i2=n%2===0?e0+xf-1-r:ls0+r;v=q<xf?(1-q/xf)*(x[s0+j]||0)+(q/xf)*gn*(x[e0+xf-1-q]||0):gn*(i2>=0&&i2<N?x[i2]:0)}")
rep("let w=j<0?(j+xf)/xf:1;if(!last&&j>=Lt-xf)w*=Math.max(0,(Lt-j)/xf);o[oi]+=v*w}}}",
    "let w=j<0?(j+xf)/xf:1;if(!last&&j>=Lt-xf)w*=Math.max(0,(Lt-j)/xf);if(be<100&&j>0)w*=Math.pow(Math.max(0,1-j/Math.max(1,Lt)),(100-be)/20);o[oi]+=v*w}}}")
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'wfx5_block.js'),encoding='utf-8').read()
a="/* a marker just made by a press-drag on the wave that was let go";rep(a,blk+a)
open(p,'w',encoding='utf-8').write(s);print('ok')
