# for: task WSE (stage 1 of the stretching engine, Ilja 13 Dec 2026). Re-runnable on a fresh index.html.
# Adds: the stretch core (#wseCore, Signalsmith Stretch MIT, WebAssembly), Complex mode (Light/Normal) in the warp worker,
# Auto (Beats or Complex per clip), the mode menu with render cost, stretchPitch() in the worker for the Audio Clip device.
import sys, os, re
P = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
D = os.path.dirname(os.path.abspath(__file__))
s = open(P, encoding='utf-8').read()
if 'id="wseCore"' in s:
    print('already applied'); sys.exit(0)
def rep(old, new, n=1):
    global s
    c = s.count(old)
    assert c == n, (c, old[:120])
    s = s.replace(old, new)

core = open(os.path.join(D, 'wse.js'), encoding='utf-8').read()
assert '</script' not in core.lower() and '<!--' not in core
# 1. the core, as text for the worker
rep('</body>', '<script type="text/plain" id="wseCore">/* task WSE: Signalsmith Stretch (MIT licence, (c) 2022 Geraint Luff / Signalsmith Audio Ltd, github.com/Signalsmith-Audio/signalsmith-stretch) with Signalsmith linear (MIT), compiled to WebAssembly by tools/edits/wse/build_core.sh from tools/edits/wse/wse.cpp */\n' + core + '\n</script>\n</body>')

# 2. engine functions, after warpDone
anchor = '/* ---------- stem splitter (quick DSP'
JS = r'''/* task WSE (Ilja 13 Dec 2026): stage 1 of the stretching engine (research: https://claude.ai/artifact/KyUMgC6qtKAoqLUosdats6).
   Auto picks Beats (drums) or Complex (everything else) once per clip; Complex = Signalsmith Stretch (MIT) as WebAssembly (#wseCore),
   run in the warp worker and rendered once like every warp mode, so web and 421Thalamus play the same copy and playback costs nothing.
   Quality: Light (cheaper preset) or Normal. stretchPitch(chs,sr,semis,formant,keep) in the worker is for the Audio Clip device's Transpose.
   No new timer, frame loop, canvas or worker. Off switch: UI.wseX=false (old Auto, no Complex: Complex clips play Smooth). */
const WSE={src:null,err:0,rate:{cx:.024,cxl:.016,beats:.009,'':.007,pitch:.018}};
function wseOn(){return UI.wseX!==false}
function wseSrc(){if(WSE.src==null){const el=document.getElementById('wseCore');WSE.src=el?el.textContent:''}return WSE.src}
function wseKey(c){const w=c.warp;return w&&w.mode==='cx'?(w.q==='l'?'|ql':'')+(wseOn()?'':'|x'):''}
function wseMName(m,q){return m==='beats'?'Beats':m==='pitch'?'Re-Pitch':m==='cx'?'Complex'+(q==='l'?' Light':''):'Smooth'}
function wseLabel(c){const w=c.warp;return (w.au&&!w.mp?'Auto: ':'')+wseMName(w.mode||'',w.q)}
function wseRk(m,q){return m==='cx'?(q==='l'?'cxl':'cx'):(m||'')}
function wseCost(m,q,dur){const r=WSE.rate[wseRk(m,q)]||.01,n=r<.012?1:r<.04?2:3,s=(dur||0)*r;return'Render '+'▮▮▮'.slice(0,n)+'▯▯▯'.slice(0,3-n)+', '+(s<1?'under a second':'about '+Math.round(s)+' s')+' for this clip, nothing while it plays'}
/* Auto: the first render of a clip with no mode waits for the drum score (wrpDrum, worker), then picks once. */
function wseAuto(c){const w=c.warp;if(!wseOn()||UI.wrpX===false||w.mode||w.mp)return true;if(!WRPDR.has(c.buf)){wrpOns(c);return false}
  delete w.am;w.mode=WRPDR.get(c.buf)>=6?'beats':'cx';w.au=1;dirty=true;
  if(w.mode==='beats')toast('Drums found in '+(c.name||'this clip')+': Auto picked Beats so every hit stays sharp. Change it in the clip menu › Warp markers and quantize.');return true}
function wseSetMode(c,m,q){if(m!=='auto'&&m!=='cx'){wrpMode(c,m);delete c.warp.au;wseBar();return}
  pushUndo();if(!c.warp||!c.warp.on)c.warp={on:true,pts:(c.warp&&c.warp.pts)||warpDefault(c),q:c.warp&&c.warp.q};const w=c.warp;delete w.am;delete w.au;
  if(m==='auto'){delete w.mode;delete w.mp;toast('Auto: Beats for drums, Complex for everything else, picked once for this clip.')}
  else{w.mode='cx';w.mp=1;if(q!=null)w.q=q;if(w.q!=='l')delete w.q;toast('Complex'+(w.q==='l'?' Light':'')+': keeps the pitch and the sound of voices, chords and full mixes. '+wseCost('cx',w.q,c.dur)+'.')}
  changed(false);dirty=true;wseBar()}
function wseBar(){if(typeof WZ==='object'&&WZ&&WZ.bar){WZ.bk='';try{wzBarPaint()}catch(e){}}}
/* the mode chips for the clip menu and the warp bar */
function wseItems(c){const w=c.warp||{},on=!!w.on,m=w.mode||'',auto=on&&!w.mp,d=c.dur||0;
  if(!wseOn())return[{chips:[['Smooth',''],['Beats','beats'],['Re-Pitch','pitch']].map(([n,v])=>({label:n,on:on&&m===v,act:()=>wrpMode(c,v)}))}];
  const M=[['Auto','auto','picks the best mode for this clip, Beats for drums and Complex for everything else'],['Beats','beats','keeps every hit sharp: drums and percussion'],['Complex','cx','keeps the pitch and the sound of voices, chords and full mixes'],['Re-Pitch','pitch','speed and pitch change together, like a turntable'],['Smooth','','the classic stretch of earlier versions']];
  const R=[{chips:M.map(([n,v,tp])=>({label:v==='auto'&&auto&&m?'Auto: '+wseMName(m,w.q):n,on:v==='auto'?auto:on&&!!w.mp&&m===v,tip:n+': '+tp+'. '+(v==='auto'?'':wseCost(v,v==='cx'?w.q:'',d)),act:()=>wseSetMode(c,v)}))}];
  if(on&&m==='cx')R.push({head:'Complex quality (render time, nothing while playing)'},{chips:[['Light','l'],['Normal','']].map(([n,q])=>{const r=WSE.rate[q?'cxl':'cx'],x=d*r;return{label:n+(d?' · '+(x<1?'<1':Math.round(x))+' s':''),on:(w.q||'')===q,tip:n+': '+wseCost('cx',q,d),act:()=>wseSetMode(c,'cx',q)}})});
  return R}
function wseMenu(c,x,y){openMenu(x,y,[{head:'Warp mode'},...wseItems(c)])}
function wseDone(d){if(!d||!d.ms||!d.out||!d.out[0]||!d.sr)return;const sec=d.out[0].length/d.sr;if(sec>1){const k=wseRk(d.mode,d.q),r=d.ms/1000/sec;WSE.rate[k]=(WSE.rate[k]||r)*.7+r*.3}
  if(d.err&&!WSE.err){WSE.err=1;toast('Complex could not run on this computer ('+String(d.err).slice(0,80)+'). The clip uses Smooth for now.')}}
/* worker side: the core is loaded the first time Complex or stretchPitch is used */
function wseWk(){let M=null,MP=null;
  self.stretchCore=()=>{if(!MP)MP=typeof WSEMod==='function'?WSEMod().then(m=>M=m):Promise.reject(new Error('no stretch core'));return MP};
  self.stretchPitch=async(chs,sr,semis,formant,keep)=>{await self.stretchCore();const n=chs[0].length/sr;return wseCx(M,chs,sr,[{s:0,t:0},{s:n,t:n}],semis||0,formant||0,keep!==false,0)};
  self.wseFreeBig=()=>{if(M&&M.HEAPF32&&M.HEAPF32.byteLength>268435456){M=null;MP=null}};
  self.wseRun=async d=>{await self.stretchCore();return wseCx(M,d.chs,d.sr,d.pts,0,0,true,d.q==='l')}}
/* Complex: one render of the whole clip through the time map. With a pitch or formant change the input loses its DC first (10 Hz
   high-pass): a DC offset threw off the formant pitch estimate (+7 st came out at +1, found by the clip devices thread). M = the compiled core, pts = [{s, t}] in seconds. */
function wseCx(M,chs,sr,pts,st,fm,fk,cheap){const C=chs.length,N=chs[0].length,outN=Math.max(1,Math.round(pts[pts.length-1].t*sr)),pad=Math.ceil(sr*2),stride=N+pad;
  const ip=M._wseAlloc(C*stride*4),op=M._wseAlloc(C*outN*4),mp=M._wseAlloc(pts.length*16);if(!ip||!op||!mp)throw new Error('out of memory');
  let H=M.HEAPF32;const sh=!!(st||fm),R=1-2*Math.PI*10/sr;for(let c=0;c<C;c++){const o=(ip>>2)+c*stride;H.set(chs[c],o);if(sh){let px=0,py=0;for(let i=o;i<o+N;i++){const x=H[i];py=x-px+R*py;px=x;H[i]=py}}}const D=M.HEAPF64;pts.forEach((p,i)=>{D[(mp>>3)+2*i]=p.s*sr;D[(mp>>3)+2*i+1]=p.t*sr});
  M._wseRender(ip,C,N,stride,op,outN,mp,pts.length,st||0,fm||0,fk&&sh?1:0,cheap?1:0,sr);H=M.HEAPF32;const out=[];
  for(let c=0;c<C;c++)out.push(H.slice((op>>2)+c*outN,(op>>2)+(c+1)*outN));M._wseFree(ip);M._wseFree(op);M._wseFree(mp);return out}
'''
rep(anchor, JS + anchor)

# 3. the worker: Complex jobs, timing, stretchPitch
old_w = '''const code='onmessage=e=>{const d=e.data;if(d.t==="ons"){const o=wrpOnsets(d.x0,d.x1,d.sr);postMessage({t:"ons",buf:d.buf,ons:o,dr:wrpDrum(d.x0,d.x1,d.sr,o)});return}const ons=d.mode==="beats"?wrpOnsets(d.chs[0],d.chs[1]||d.chs[0],d.sr):null;const out=(d.mode==="beats"?wrpBeats(d.chs,d.sr,d.pts,ons):d.mode==="pitch"?wrpPitch(d.chs,d.sr,d.pts):warpRender(d.chs,d.sr,d.pts)).map(o=>o.slice());postMessage({id:d.id,key:d.key,cid:d.cid,buf:d.buf,ons,out,beats:d.beats,sr:d.sr},out.map(o=>o.buffer))};\\n'+warpRender.toString()'''
new_w = '''const code=wseSrc()+'\\n('+wseWk.toString()+')();\\nonmessage=async e=>{const d=e.data;if(d.t==="ons"){const o=wrpOnsets(d.x0,d.x1,d.sr);postMessage({t:"ons",buf:d.buf,ons:o,dr:wrpDrum(d.x0,d.x1,d.sr,o)});return}const t0=performance.now();let ons=null,out,err="";if(d.mode==="cx"){try{out=await wseRun(d)}catch(x){err=String(x&&x.message||x);out=null}self.wseFreeBig()}if(!out){ons=d.mode==="beats"?wrpOnsets(d.chs[0],d.chs[1]||d.chs[0],d.sr):null;out=(d.mode==="beats"?wrpBeats(d.chs,d.sr,d.pts,ons):d.mode==="pitch"?wrpPitch(d.chs,d.sr,d.pts):warpRender(d.chs,d.sr,d.pts)).map(o=>o.slice())}postMessage({id:d.id,key:d.key,cid:d.cid,buf:d.buf,ons,out,beats:d.beats,sr:d.sr,ms:performance.now()-t0,mode:err?"":d.mode,q:d.q,err},out.map(o=>o.buffer))};\\n'+wseCx.toString()+'\\n'+warpRender.toString()'''
rep(old_w, new_w)

# 4. warpRun: Auto, Complex jobs carry the quality; Complex plays Smooth when the engine is switched off
rep("function warpRun(c){const B=BUFS.get(c.buf);if(!B||!c.warp||!c.warp.on)return;if(c.warp.am){",
    "function warpRun(c){const B=BUFS.get(c.buf);if(!B||!c.warp||!c.warp.on)return;if(!wseAuto(c))return;if(c.warp.am){")
rep("warpWorker().postMessage({id,key:k,cid:c.id,buf:c.buf,mode:c.warp.mode||'',chs,",
    "warpWorker().postMessage({id,key:k,cid:c.id,buf:c.buf,mode:c.warp.mode==='cx'&&!wseOn()?'':c.warp.mode||'',q:c.warp.q||'',chs,")
# 5. warpKey knows the quality
rep("+(c.warp.mode?'|m'+c.warp.mode:'')}", "+(c.warp.mode?'|m'+c.warp.mode:'')+wseKey(c)}")
# 6. warpDone learns the render speed
rep("const W={buf:ab,peaks:peaks(ab),full:d.beats};WARPBUF.set(d.key,W);", "const W={buf:ab,peaks:peaks(ab),full:d.beats};WARPBUF.set(d.key,W);wseDone(d);")
# 7. clip menu chips
old_c = "{chips:[['Smooth','','keeps pitch, stretches the sound: vocals, pads, full mixes'],['Beats','beats','keeps every hit sharp: drums and percussion'],['Re-Pitch','pitch','speed and pitch change together, like a turntable']].map(([n,m,tp])=>({label:n,on:!!(c.warp&&c.warp.on)&&(c.warp.mode||'')===m,tip:n+': '+tp,act:()=>wrpMode(c,m)}))}"
rep(old_c, "...wseItems(c)")
# 8. warp bar (task WZ): one Mode chip opens the mode menu
rep("b.innerHTML=ch('m:beats','Beats',on&&m==='beats')+ch('m:','Smooth',on&&m==='')+ch('m:pitch','Re-Pitch',on&&m==='pitch')+'<i></i>'",
    "b.innerHTML=(wseOn()?ch('wse','Mode: '+(on?(c.warp.mp||m?wseLabel(c):'Auto'):'off')+' ▾',1):ch('m:beats','Beats',on&&m==='beats')+ch('m:','Smooth',on&&m==='')+ch('m:pitch','Re-Pitch',on&&m==='pitch'))+'<i></i>'")
rep("if(id.startsWith('m:')){wrpMode(c,id.slice(2));WZ.bk='';wzBarPaint();return}",
    "if(id.startsWith('m:')){wrpMode(c,id.slice(2));WZ.bk='';wzBarPaint();return}\n  if(id==='wse'){wseMenu(c,cx,cy+34);return}")
rep("const k=[m,on,sn,UI.wzHits].join('|');if(k===WZ.bk)return;", "const k=[m,on,sn,UI.wzHits,c.warp&&c.warp.au,c.warp&&c.warp.mp,c.warp&&c.warp.q].join('|');if(k===WZ.bk)return;")
# 9. the mode name on the clip
rep("g.fillText(c.warp.mode==='beats'?'Beats':'Re-Pitch',G.x+G.w-6,G.y+G.h-4)", "g.fillText(wseLabel(c),G.x+G.w-6,G.y+G.h-4)")
# 10. texts
rep("'Smooth mode: stretches the audio and keeps its pitch. Best for vocals, pads and full mixes.'", "'Smooth (classic): the stretch of earlier versions. For voices, chords and full mixes Complex usually sounds better.'")
rep("'Warp markers, hits found for you, and Smooth, Beats or Re-Pitch modes, so a loose recording can sit on your grid. Drum clips pick Beats on their own.'",
    "'Warp markers, hits found for you, and Auto, Beats, Complex, Re-Pitch or Smooth modes, so a loose recording can sit on your grid. Auto picks Beats for drums and Complex for the rest.'")
open(P, 'w', encoding='utf-8').write(s)
print('ok')
