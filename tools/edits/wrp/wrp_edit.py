# task WRP (audio warping round 2): Beats and Re-Pitch warp modes, hit ticks you can grab, Shift-drag slide,
# marker snapping in song time, last render kept while a new one is made. Run from the repo root: python3 tools/edits/wrp/wrp_edit.py
import sys
p='index.html';s=open(p,encoding='utf-8').read()
if 'function wrpBeats(' in s: print('already applied');sys.exit(0)
def rep(a,b,n=1):
  global s
  k=s.count(a)
  assert k==n,(k,a[:120])
  s=s.replace(a,b)

# 1. caches
rep("const WARPBUF=new Map(),WARPQ={w:null,jobs:new Map(),seq:0},WARPT=new Map();",
"const WARPBUF=new Map(),WARPQ={w:null,jobs:new Map(),seq:0},WARPT=new Map();\n/* task WRP: WRPON = hit times per source buffer (from the warp worker), WRPLAST = a clip's last finished render, shown and played while the next one is made */\nconst WRPON=new Map(),WRPLAST=new Map();")

# 2. the two new render modes (pure functions: the warp worker gets their source text)
NEW=r'''
/* task WRP: Beats mode (like Ableton's Beats / Logic's Slicing). The audio is cut at every warp marker and every hit; each piece
   plays at its own speed from its own start, so a hit is never smeared or doubled. A piece that has to fill more time loops its
   second half forward with short crossfades; a piece that is too long is cut with a 4 ms fade. ons = hit times (s) or null. */
function wrpBeats(chs,sr,pts,ons){const C=chs.length,N=chs[0].length,L=pts[pts.length-1],outN=Math.round(L.t*sr),out=[];for(let c=0;c<C;c++)out.push(new Float32Array(outN));
  const S=pts.map(q=>q.s);if(ons){let j=0;for(const x of ons){if(x<=pts[0].s+.02||x>=L.s-.02)continue;while(j<pts.length-1&&pts[j].s<x-.02)j++;if(Math.abs(pts[j].s-x)<.02||(j>0&&Math.abs(pts[j-1].s-x)<.02))continue;S.push(x)}}
  S.sort((a,b)=>a-b);const T=[];let g=1;for(const x of S){while(g<pts.length-1&&pts[g].s<x)g++;const a=pts[g-1],z=pts[g];T.push(a.t+(z.t-a.t)*(x-a.s)/Math.max(1e-9,z.s-a.s))}
  const xf=Math.max(16,Math.round(sr*.004)),fi=Math.max(8,Math.round(sr*.0008));
  for(let k=0;k<S.length-1;k++){const s0=Math.round(S[k]*sr),Ls=Math.round(S[k+1]*sr)-s0,o0=Math.round(T[k]*sr),Lt=Math.round(T[k+1]*sr)-o0;if(Lt<=0||Ls<=0)continue;
    const loop=Lt>Ls,Lw=Math.min(Ls,Math.max(2*xf,Math.min(Math.round(Ls*.3),Math.round(sr*.12)))),P=Lw-xf,ls0=s0+Ls-Lw,e0=s0+Ls-xf,tot=Lt+xf;
    /* each loop pass is scaled by R = level at the piece's end / level at the loop start, so the tail keeps decaying instead of re-attacking */
    let R=1;if(loop&&P>=1){let a=0,z=0;for(let c=0;c<C;c++){const x=chs[c];for(let i=0;i<2*xf;i++){const u=x[ls0+i]||0,w=x[s0+Ls-2*xf+i]||0;a+=u*u;z+=w*w}}R=a>1e-12?Math.min(1,Math.sqrt(z/a)):1}
    for(let c=0;c<C;c++){const x=chs[c],o=out[c];
      for(let j=0;j<tot;j++){const oi=o0+j;if(oi>=outN)break;let v;
        if(!loop||j<Ls-xf){const si=s0+j;v=si<N?x[si]:0}
        else if(P<1){const si=s0+j;v=j<Ls&&si<N?x[si]:0}
        else{const q=j-(Ls-xf),n=Math.floor(q/P),r=q-n*P,gn=Math.pow(R,n),g1=gn*R;if(r<xf){const a=r/xf,i1=e0+r,i2=ls0+r;v=(1-a)*gn*(i1<N?x[i1]:0)+a*g1*(i2<N?x[i2]:0)}else{const i2=ls0+r;v=g1*(i2<N?x[i2]:0)}}
        let w=j<fi&&k>0?j/fi:1;if(j>=Lt)w*=1-(j-Lt)/xf;o[oi]+=v*w}}}
  return out}
/* task WRP: Re-Pitch mode (varispeed, like a turntable): speed and pitch change together, no stretching artefacts. */
function wrpPitch(chs,sr,pts){const C=chs.length,N=chs[0].length,outN=Math.round(pts[pts.length-1].t*sr),out=[];
  for(let c=0;c<C;c++){const x=chs[c],o=new Float32Array(outN),at=i=>i>=0&&i<N?x[i]:0;let seg=0;
    for(let n=0;n<outN;n++){const t=n/sr;while(seg<pts.length-2&&t>=pts[seg+1].t)seg++;const a=pts[seg],b=pts[seg+1],sp=(a.s+(b.s-a.s)*(t-a.t)/Math.max(1e-9,b.t-a.t))*sr,i=Math.floor(sp),f=sp-i;
      const y0=at(i-1),y1=at(i),y2=at(i+1),y3=at(i+2);o[n]=y1+.5*f*(y2-y0+f*(2*y0-5*y1+4*y2-y3+f*(3*(y1-y2)+y3-y0)))}out.push(o)}
  return out}
/* task WRP: the hit finder on plain channel arrays, so the warp worker can run it (audioOnsets(buf) calls it on the page) */
function wrpOnsets(x0,x1,sr){const n=x0.length,hop=Math.max(64,Math.round(sr*.0058)),F=Math.floor(n/hop),e=new Float32Array(F);
  let p=0;for(let f=0;f<F;f++){let s=0,hp=0;for(let i=f*hop,end=i+hop;i<end;i++){const v=(x0[i]+x1[i])*.5,d=v-p;p=v;s+=v*v;hp+=d*d}e[f]=Math.log1p(1000*(s*.3+hp*2)/hop)}
  const fl=new Float32Array(F);for(let f=1;f<F;f++){const d=e[f]-e[f-1];fl[f]=d>0?d:0}const W=Math.round(.25*sr/hop),on=[],gap=Math.round(.045*sr/hop);let last=-1e9;
  for(let f=2;f<F-1;f++){if(fl[f]<fl[f-1]||fl[f]<fl[f+1])continue;let a=0,k=0;for(let j=Math.max(0,f-W);j<Math.min(F,f+W);j++){a+=fl[j];k++}const th=a/k*1.6+.08;if(fl[f]<th||f-last<gap)continue;
    let pk=f*hop,best=0;for(let i=Math.max(0,(f-2)*hop);i<Math.min(n,(f+1)*hop);i++){const v=Math.abs(x0[i])+Math.abs(x1[i]);if(v>best){best=v;pk=i}}
    on.push(Math.max(0,(pk-Math.round(sr*.004))/sr));last=f}return on}
/* task WRP: source seconds at a clip beat (inverse of warpMap) */
function wrpInv(P,b){let i=1;while(i<P.length-1&&P[i].b<b)i++;const a=P[i-1],z=P[i];return a.s+(z.s-a.s)*(b-a.b)/Math.max(1e-9,z.b-a.b)}
/* task WRP: hit times of a clip's source, asked from the warp worker once per buffer; null until known */
function wrpOns(c){const o=WRPON.get(c.buf);if(o)return o==='p'?null:o;const B=BUFS.get(c.buf);if(!B)return null;WRPON.set(c.buf,'p');
  const x0=B.buf.getChannelData(0).slice(),x1=(B.buf.numberOfChannels>1?B.buf.getChannelData(1):B.buf.getChannelData(0)).slice();
  warpWorker().postMessage({t:'ons',buf:c.buf,x0,x1,sr:B.buf.sampleRate},[x0.buffer,x1.buffer]);return null}
/* task WRP: grab the audio at x in the warp strip: a new marker on the nearest hit (within 6 px) or under the pointer. Returns its index or -1. */
function wrpGrab(c,G,x){const P=c.warp.pts,xb=s=>G.x+(warpMap(P,s)-c.off)*V.ppb,O=WRPON.get(c.buf);let s=null,bd=6,hit=0;
  if(Array.isArray(O))for(const o of O){const d=Math.abs(xb(o)-x);if(d<bd){bd=d;s=o;hit=1}}
  if(s==null)s=wrpInv(P,c.off+(x-G.x)/V.ppb);if(!(s>P[0].s+.002&&s<P[P.length-1].s-.002))return -1;
  for(let i=0;i<P.length;i++)if(Math.abs(P[i].s-s)<.004)return i>0&&i<P.length-1?i:-1;
  let i=1;while(i<P.length-1&&P[i].s<s)i++;const q={s,b:warpMap(P,s)};if(hit)q.hit=1;P.splice(i,0,q);return i}
/* task WRP: warp mode per clip: '' = Smooth (the time-stretch it always had), 'beats', 'pitch' */
function wrpMode(c,m){pushUndo();if(!c.warp||!c.warp.on)c.warp={mode:c.warp&&c.warp.mode,on:true,pts:(c.warp&&c.warp.pts)||warpDefault(c)};if(m)c.warp.mode=m;else delete c.warp.mode;changed(false);
  toast(m==='beats'?'Beats mode: every hit stays sharp, the audio between hits is cut or looped. Best for drums.':m==='pitch'?'Re-Pitch mode: speed and pitch change together, like a turntable.':'Smooth mode: stretches the audio and keeps its pitch. Best for vocals, pads and full mixes.')}
'''
rep("\nfunction warpKey(c){", NEW+"function warpKey(c){")

# 3. key, sig and view include the mode; last render while the new one is made
rep("+'|'+c.warp.pts.map(q=>q.s.toFixed(6)+':'+q.b.toFixed(6)).join(',')}",
    "+'|'+c.warp.pts.map(q=>q.s.toFixed(6)+':'+q.b.toFixed(6)).join(',')+(c.warp.mode?'|m'+c.warp.mode:'')}")
rep("function warpSig(c){return (c.warp.on?'1':'0')+':'",
    "function warpSig(c){return (c.warp.on?'1':'0')+(c.warp.mode||'')+':'")
rep("if(c.warp&&c.warp.on&&!c.notes){const W=WARPBUF.get(warpKey(c));if(W)return W}",
    "if(c.warp&&c.warp.on&&!c.notes){const W=WARPBUF.get(warpKey(c));if(W)return W;const L=UI.wrpX!==false&&WRPLAST.get(c.id);if(L)return L}")

# 4. marker placement snaps in song time (was snapping clip-relative beats, off the grid when a clip starts off a bar)
rep("const a=P[i-1],z=P[i];b=clamp(snapA(b,false),a.b+.001,z.b-.001);",
    "const a=P[i-1],z=P[i],og=c.start-c.off;b=clamp(snapA(b+og,false)-og,a.b+.001,z.b-.001);")

# 5. keep the mode when markers are rebuilt
rep("function warpReset(c){pushUndo();c.warp={on:true,","function warpReset(c){pushUndo();c.warp={mode:c.warp&&c.warp.mode,on:true,")
rep("pushUndo();c.warp={on:true,pts};changed(false);toast('Warped to '","pushUndo();c.warp={mode:c.warp&&c.warp.mode,on:true,pts};changed(false);toast('Warped to '")
rep("pushUndo();if(!c.warp||!c.warp.on)c.warp={on:true,pts:(c.warp&&c.warp.pts)||warpDefault(c)};\n  const P=c.warp.pts,lo=c.off",
    "pushUndo();if(!c.warp||!c.warp.on)c.warp={mode:c.warp&&c.warp.mode,on:true,pts:(c.warp&&c.warp.pts)||warpDefault(c)};\n  const P=c.warp.pts,lo=c.off")
rep("function warpTempo(c,bpm){pushUndo();c.warp={on:true,","function warpTempo(c,bpm){pushUndo();c.warp={mode:c.warp&&c.warp.mode,on:true,")
rep("else c.warp={on:true,pts:it.wp.map(q=>({s:q.s,b:q.b*f}))}","else c.warp={mode:o.warp&&o.warp.mode,on:true,pts:it.wp.map(q=>({s:q.s,b:q.b*f}))}")

# 6. audioOnsets uses the shared finder (same numbers)
i0=s.index("function audioOnsets(buf){");i1=s.index("function warpMap(P,s)",i0)
s=s[:i0]+"function audioOnsets(buf){const x0=buf.getChannelData(0);return wrpOnsets(x0,buf.numberOfChannels>1?buf.getChannelData(1):x0,buf.sampleRate)}\n"+s[i1:]

# 7. quantize: a clip that never picked a mode switches to Beats (Smooth stretching doubles drum hits)
rep("if(!c.warp||!c.warp.on)return;pushUndo();const P=c.warp.pts,og=c.start-c.off;let n=0;",
    "if(!c.warp||!c.warp.on)return;pushUndo();const P=c.warp.pts,og=c.start-c.off;let n=0;const wm=!c.warp.mode&&UI.wrpX!==false;if(wm)c.warp.mode='beats';")
rep("+(str<1?' at '+Math.round(str*100)+'%':'')+'. Undo with ⌘Z.')}",
    "+(str<1?' at '+Math.round(str*100)+'%':'')+(wm?' Warp mode set to Beats so every hit stays sharp.':'')+' Undo with ⌘Z.')}")

# 8. worker: modes, hit finder, last render per clip
rep("const code='onmessage=e=>{const d=e.data;const out=warpRender(d.chs,d.sr,d.pts).map(o=>o.slice());postMessage({id:d.id,key:d.key,out,beats:d.beats,sr:d.sr},out.map(o=>o.buffer))};\\n'+warpRender.toString();",
    "const code='onmessage=e=>{const d=e.data;if(d.t===\"ons\"){postMessage({t:\"ons\",buf:d.buf,ons:wrpOnsets(d.x0,d.x1,d.sr)});return}const ons=d.mode===\"beats\"?wrpOnsets(d.chs[0],d.chs[1]||d.chs[0],d.sr):null;const out=(d.mode===\"beats\"?wrpBeats(d.chs,d.sr,d.pts,ons):d.mode===\"pitch\"?wrpPitch(d.chs,d.sr,d.pts):warpRender(d.chs,d.sr,d.pts)).map(o=>o.slice());postMessage({id:d.id,key:d.key,cid:d.cid,buf:d.buf,ons,out,beats:d.beats,sr:d.sr},out.map(o=>o.buffer))};\\n'+warpRender.toString()+'\\n'+wrpBeats.toString()+'\\n'+wrpPitch.toString()+'\\n'+wrpOnsets.toString();")
rep("warpWorker().postMessage({id,key:k,chs,sr:B.buf.sampleRate,pts,beats:",
    "warpWorker().postMessage({id,key:k,cid:c.id,buf:c.buf,mode:c.warp.mode||'',chs,sr:B.buf.sampleRate,pts,beats:")
rep("function warpDone(e){const d=e.data;if(WARPQ.jobs.get(d.key)===d.id)WARPQ.jobs.delete(d.key);ensureCtx();",
    "function warpDone(e){const d=e.data;if(d.t==='ons'){WRPON.set(d.buf,d.ons);dirty=true;return}if(d.ons&&d.buf)WRPON.set(d.buf,d.ons);if(WARPQ.jobs.get(d.key)===d.id)WARPQ.jobs.delete(d.key);ensureCtx();")
rep("WARPBUF.set(d.key,{buf:ab,peaks:peaks(ab),full:d.beats});if(WARPBUF.size>24)WARPBUF.delete(WARPBUF.keys().next().value);dirty=true}",
    "const W={buf:ab,peaks:peaks(ab),full:d.beats};WARPBUF.set(d.key,W);if(WARPBUF.size>24)WARPBUF.delete(WARPBUF.keys().next().value);if(d.cid){WRPLAST.delete(d.cid);WRPLAST.set(d.cid,W);if(WRPLAST.size>64)WRPLAST.delete(WRPLAST.keys().next().value)}dirty=true}")

# 9. strip drawing: mode name + hit ticks on the selected / hovered clip (off in Lightest, Live and UI.wrpX=false)
rep("for(let i=0;i<P.length;i++){const mx=G.x+(P[i].b-c.off)*V.ppb;if(mx<G.x-6||mx>G.x+G.w+6)continue;const end=i===0||i===P.length-1;",
    "if(UI.wrpX!==false&&(c.id===selC||c.id===hovC)&&!document.body.classList.contains('fxmin')&&!document.body.classList.contains('lvmL')){const O=wrpOns(c);if(O&&O.length){g.fillStyle='rgba(255,255,255,.38)';let j=1;for(const o of O){while(j<P.length-1&&P[j].s<o)j++;const a=P[j-1],z=P[j],bb=a.b+(z.b-a.b)*(o-a.s)/Math.max(1e-9,z.s-a.s),tx=G.x+(bb-c.off)*V.ppb;if(tx<G.x||tx>G.x+G.w)continue;if(Math.abs(tx-(G.x+(a.b-c.off)*V.ppb))<4||Math.abs(tx-(G.x+(z.b-c.off)*V.ppb))<4)continue;g.fillRect(Math.round(tx),yb-4,1,8)}}}\n    if(c.warp.mode&&G.w>90){g.fillStyle='rgba(255,210,122,.8)';g.font='600 9px Inter,system-ui,sans-serif';g.textAlign='right';g.fillText(c.warp.mode==='beats'?'Beats':'Re-Pitch',G.x+G.w-6,G.y+G.h-4);g.textAlign='left'}\n    for(let i=0;i<P.length;i++){const mx=G.x+(P[i].b-c.off)*V.ppb;if(mx<G.x-6||mx>G.x+G.w+6)continue;const end=i===0||i===P.length-1;")

# 10. pointer: press in the strip grabs the audio (marker made on the first move), drag snaps in song time, Shift slides the audio
rep("  if(H.zone==='wstrip'){dirty=true;return}",
    "  if(H.zone==='wstrip'){if(UI.wrpX!==false)ad={k:'wgrab',c,t:H.t,t0:H.t,G:H.G,b0:H.b,x0:x,y0:y,pushed:false};dirty=true;return}")
rep("  if(ad.k==='loopn'){ftS2Move(ad,b,e,x);return}\n",
    "  if(ad.k==='loopn'){ftS2Move(ad,b,e,x);return}\n  if(ad.k==='wgrab'){if(Math.abs(x-ad.x0)<3)return;pushUndo();ad.pushed=true;const gi=wrpGrab(ad.c,ad.G,ad.x0);if(gi<0){ad.k='none';return}ad.k='wm';ad.pt=gi}\n  if(ad.k==='none')return;\n")
rep("  else if(ad.k==='wm'){const P=c.warp.pts,i=ad.pt,nb=clamp(snapA(b,e.altKey),P[i-1].b+.001,P[i+1].b-.001);P[i].b=nb}",
    "  else if(ad.k==='wm'){const P=c.warp.pts,i=ad.pt,og=c.start-c.off;if(ad.ws0==null){ad.ws0=P[i].s;ad.wb0=b}\n    if(e.shiftKey&&UI.wrpX!==false){const r=(P[i+1].s-P[i-1].s)/Math.max(1e-9,P[i+1].b-P[i-1].b);P[i].s=clamp(ad.ws0-(b-ad.wb0)*r,P[i-1].s+.001,P[i+1].s-.001)}\n    else{const nb=clamp((UI.wrpX!==false?snapA(b,e.altKey)-og:snapA(b,e.altKey)),P[i-1].b+.001,P[i+1].b-.001);P[i].b=nb}}")

# 11. menu: warp mode chips
rep("{label:'Reset warp markers',dis:!(c.warp&&c.warp.on),act:()=>warpReset(c)},",
    "{label:'Reset warp markers',dis:!(c.warp&&c.warp.on),act:()=>warpReset(c)},{head:'Warp mode'},{chips:[['Smooth','','keeps pitch, stretches the sound: vocals, pads, full mixes'],['Beats','beats','keeps every hit sharp: drums and percussion'],['Re-Pitch','pitch','speed and pitch change together, like a turntable']].map(([n,m,tp])=>({label:n,on:!!(c.warp&&c.warp.on)&&(c.warp.mode||'')===m,tip:n+': '+tp,act:()=>wrpMode(c,m)}))},")

# 12. release
import re
v=re.search(r"const VERSION='([\d.]+)'",s).group(1)
nv='%.3f'%(float(v)+.001)
s=s.replace("const VERSION='%s'"%v,"const VERSION='%s'"%nv,1)
open(p,'w',encoding='utf-8').write(s)
print('applied, version',v,'->',nv)
