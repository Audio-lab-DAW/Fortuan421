# task WRP2 (Ilja 12 Dec 17:14 "yes"): a clip with drums starts in Beats mode on its own. Run from the repo root.
import sys,re
p='index.html';s=open(p,encoding='utf-8').read()
if 'function wrpDrum(' in s: print('already applied');sys.exit(0)
def rep(a,b,n=1):
  global s
  k=s.count(a);assert k==n,(k,a[:120]);s=s.replace(a,b)

rep("const WRPON=new Map(),WRPLAST=new Map();","const WRPON=new Map(),WRPLAST=new Map(),WRPDR=new Map()/* task WRP2: drum score per source buffer */;")

NEW=r'''/* task WRP2: how drum-like a file is. For each hit (up to 200), the level in the 30 ms after it against the level 40-120 ms after it
   (stopping before the next hit): drums fall away fast, voices, pads and bass hold. Returns the median ratio, 0 when there are
   fewer than 0.8 hits a second. A ratio of 6 or more (about 8 dB drop) counts as drums. */
function wrpDrum(x0,x1,sr,ons){const n=x0.length,dur=n/sr;if(!ons||ons.length<4||ons.length/dur<.8)return 0;
  const a=Math.round(sr*.03),b0=Math.round(sr*.04),b1=Math.round(sr*.12),g=Math.round(sr*.005),step=Math.max(1,Math.floor(ons.length/200)),R=[];
  for(let k=0;k<ons.length;k+=step){const i=Math.round(ons[k]*sr),nx=k+1<ons.length?Math.round(ons[k+1]*sr)-g:n,e=Math.min(i+b1,nx,n);if(e-(i+b0)<Math.round(sr*.02))continue;
    let e1=0,e2=0;for(let j=i;j<i+a;j++){const v=x0[j]+x1[j];e1+=v*v}for(let j=i+b0;j<e;j++){const v=x0[j]+x1[j];e2+=v*v}R.push((e1/a)/(e2/(e-i-b0)+1e-12))}
  if(R.length<4)return 0;R.sort((p,q)=>p-q);return R[R.length>>1]}
/* task WRP2: a clip whose warp was just switched on and never picked a mode gets am=1; its first render waits for the drum score */
function wrpAuto(c){if(c.warp&&c.warp.on&&!c.warp.mode&&!c.warp.mp&&UI.wrpX!==false)c.warp.am=1;return c}
'''
rep("/* task WRP: source seconds at a clip beat (inverse of warpMap) */",NEW+"/* task WRP: source seconds at a clip beat (inverse of warpMap) */")

# hit request also brings the drum score
rep("function wrpOns(c){const o=WRPON.get(c.buf);if(o)return o==='p'?null:o;const B=BUFS.get(c.buf);if(!B)return null;WRPON.set(c.buf,'p');",
    "function wrpOns(c){const o=WRPON.get(c.buf);if(o==='p')return null;if(o&&WRPDR.has(c.buf))return o;const B=BUFS.get(c.buf);if(!B)return Array.isArray(o)?o:null;WRPON.set(c.buf,'p');")
rep('if(d.t===\\"ons\\"){postMessage({t:\\"ons\\",buf:d.buf,ons:wrpOnsets(d.x0,d.x1,d.sr)});return}' if False else 'if(d.t==="ons"){postMessage({t:"ons",buf:d.buf,ons:wrpOnsets(d.x0,d.x1,d.sr)});return}',
    'if(d.t==="ons"){const o=wrpOnsets(d.x0,d.x1,d.sr);postMessage({t:"ons",buf:d.buf,ons:o,dr:wrpDrum(d.x0,d.x1,d.sr,o)});return}')
s=s.replace("+'\\n'+wrpOnsets.toString();","+'\\n'+wrpOnsets.toString()+'\\n'+wrpDrum.toString();",1) if "+'\\n'+wrpOnsets.toString();" in s else (_ for _ in ()).throw(AssertionError('worker tail'))
rep("if(d.t==='ons'){WRPON.set(d.buf,d.ons);dirty=true;return}",
    "if(d.t==='ons'){WRPON.set(d.buf,d.ons);if(d.dr!=null)WRPDR.set(d.buf,d.dr);dirty=true;warpSync(true);return}")

# the render waits for the score once, then picks Beats for drums
rep("function warpRun(c){const B=BUFS.get(c.buf);if(!B||!c.warp||!c.warp.on)return;",
    "function warpRun(c){const B=BUFS.get(c.buf);if(!B||!c.warp||!c.warp.on)return;if(c.warp.am){if(c.warp.mode||c.warp.mp||UI.wrpX===false)delete c.warp.am;else{if(!WRPDR.has(c.buf)){wrpOns(c);return}delete c.warp.am;const dr=WRPDR.get(c.buf);if(dr>=6){c.warp.mode='beats';dirty=true;toast('Drums found in '+(c.name||'this clip')+': warp mode set to Beats so every hit stays sharp. Change it in the clip menu › Warp markers and quantize.')}}}")

# fresh warps get the auto pick; toggling keeps the mode
rep("function warpToggle(c){pushUndo();if(c.warp&&c.warp.on)c.warp.on=false;else c.warp={on:true,pts:(c.warp&&c.warp.pts)||warpDefault(c)};changed(false)}",
    "function warpToggle(c){pushUndo();if(c.warp&&c.warp.on)c.warp.on=false;else{c.warp={mode:c.warp&&c.warp.mode,mp:c.warp&&c.warp.mp,on:true,pts:(c.warp&&c.warp.pts)||warpDefault(c)};if(!c.warp.mode)delete c.warp.mode;if(!c.warp.mp)delete c.warp.mp;wrpAuto(c)}changed(false)}")
rep("pushUndo();c.warp={mode:c.warp&&c.warp.mode,on:true,pts};changed(false);toast('Warped to '",
    "pushUndo();c.warp={mode:c.warp&&c.warp.mode,mp:c.warp&&c.warp.mp,on:true,pts};wrpAuto(c);changed(false);toast('Warped to '")
rep("function warpTempo(c,bpm){pushUndo();c.warp={mode:c.warp&&c.warp.mode,on:true,pts:[{s:0,b:0},{s:c.dur,b:c.dur*bpm/60}]};",
    "function warpTempo(c,bpm){pushUndo();c.warp={mode:c.warp&&c.warp.mode,mp:c.warp&&c.warp.mp,on:true,pts:[{s:0,b:0},{s:c.dur,b:c.dur*bpm/60}]};wrpAuto(c);")
rep("pushUndo();if(!c.warp||!c.warp.on)c.warp={mode:c.warp&&c.warp.mode,on:true,pts:(c.warp&&c.warp.pts)||warpDefault(c)};\n  const P=c.warp.pts,lo=c.off",
    "pushUndo();if(!c.warp||!c.warp.on){c.warp={mode:c.warp&&c.warp.mode,mp:c.warp&&c.warp.mp,on:true,pts:(c.warp&&c.warp.pts)||warpDefault(c)};wrpAuto(c)}\n  const P=c.warp.pts,lo=c.off")
# a mode picked by hand (Smooth too) is never changed by the auto pick
rep("if(m)c.warp.mode=m;else delete c.warp.mode;changed(false);","if(m)c.warp.mode=m;else delete c.warp.mode;c.warp.mp=1;delete c.warp.am;changed(false);")

rep("const wm=!c.warp.mode&&UI.wrpX!==false;","const wm=!c.warp.mode&&!c.warp.mp&&UI.wrpX!==false;")
v=re.search(r"const VERSION='([\d.]+)'",s).group(1);nv='%.3f'%(float(v)+.001)
s=s.replace("const VERSION='%s'"%v,"const VERSION='%s'"%nv,1);open(p,'w',encoding='utf-8').write(s);print('applied',v,'->',nv)
