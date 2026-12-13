/* ===== task SBD (13 Dec 2026, Ilja: "let's build a sample browser"; his standing rule: one system for all browsers):
   Samples is the third mode of the browser drawer: Instruments | Effects | Samples. It is a drawer of its own (#sbd) in the same
   clip box as the instrument drawer (ibxPlace), so it also slides up from behind the devices in 200 ms and the three modes swap in
   place. Everything the old Sample browser window (task FT-F31, ftsb*) could do is here, through its functions and its hook
   FT_HOOKS.sampleBrowser; none of that code is changed, only wrapped (ftsbOpen, ftsbClose, ftsbPaint, ftsbPvPaint).
   - left: the library (all, favourites, each folder, tags); middle: filter chips (Fits this song, Loops, One-shots, Sounds, the
     character words, colours) over a list that only makes the rows you can see; right: the chosen sample (wave, facts, character,
     tags, colour, Find similar, To a track, To Sampler). Preview controls sit in the bar.
   - each row has a small waveform from entry.a.pk (one inline SVG path, cached per picture; no canvas).
   - right-click a row: Find similar, Favourite, Colour, To a track, To Sampler. Find similar puts a "Similar to <name>" pill in front
     of the chips and ranks the list by H.similar. The listening engine's hooks (task SBX: similar, similarTo, fits, song, words,
     entry.a v2) are used when they are there; without them Find similar is greyed out and Fits this song compares tempo only.
   Light engine: the sheet is a room (LSP_HOOKS.room); the rows are not buttons, so the engine never has to follow the list.
   Costs nothing while closed: no loop, no timer, no observer, no canvas. Lightest / Live: no playhead animation, flat rows.
   Off switch: UI.sbdX=false (the old window opens again). Hook window.SBD_HOOKS={open,close,similar(entryOrAnalysis,name),state}. ===== */
const SBD={on:()=>UI.sbdX!==false&&typeof IBX==='object'&&IBX.on(),open:false,el:null,res:[],sc:null,q:'',show:'all',col:'',dir:'',kind:'',fit:false,words:new Set(),seed:null,seedKind:true,a0:-1,a1:-1,vh:360,RH:30,wp:new Map(),lsp:0,detK:'',pvS:null,host:0};
const SBD_KIND={loop:['Loop','#3ecf8e','Loops'],'one-shot':['One-shot','#f5c84c','One-shots'],sound:['Sound','#b583ff','Sounds'],long:['Long','#7f8aa3','Long files']};
const sbdH=()=>FT_HOOKS.sampleBrowser;
const sbdQ=a=>SBD.el&&SBD.el.querySelector('[data-s="'+a+'"]');
const sbdNum=n=>String(n).replace(/\B(?=(\d{3})+$)/g,' ');
const sbdLen=d=>!d?'':d<10?d.toFixed(2)+' s':d<60?d.toFixed(1)+' s':Math.floor(d/60)+':'+String(Math.round(d%60)).padStart(2,'0');
const sbdName=e=>e.n.replace(/\.[^.]+$/,'');
const sbdKeyLong=k=>k?FTA_NOTE[k.r]+(k.m===1?' minor':k.m===2?'':' major'):'';
function sbdCss(){if(document.getElementById('sbdCss'))return;const st=document.createElement('style');st.id='sbdCss';st.textContent=
 `#sbd{position:fixed;z-index:9000;left:var(--ibxL,0px);top:var(--ibxT,120px);width:var(--ibxW,100vw);height:var(--ibxH,420px);overflow:hidden;pointer-events:none;visibility:visible;transition:visibility 0s;color:#eceef4;font:500 12px/1.3 Inter,system-ui,sans-serif}`
+`#sbd[hidden]{display:block;visibility:hidden;transition:visibility 0s .2s}`
+`#sbd>.sbdS{position:absolute;inset:0;display:grid;grid-template-rows:46px minmax(0,1fr);border-radius:14px 14px 0 0;border:1px solid rgba(255,255,255,.12);border-bottom:0;background:#0c0e13;pointer-events:auto;transform:translate3d(0,102%,0);transition:transform .2s cubic-bezier(.2,.75,.25,1)}`
+`#sbd:not([hidden])>.sbdS{transform:none}#sbd[hidden]>.sbdS{pointer-events:none}`
+`body.sbdSwap #sbd,body.sbdSwap #sbd>.sbdS,body.sbdSwap #ib,body.sbdSwap #ib>.sheet{transition:none!important}`
+`.ftsb.sbdHost{display:none!important}`
/* the bar: the same switch as the instrument drawer, then search, preview and folders */
+`.sbdBar{display:flex;align-items:center;gap:10px;padding:0 10px 0 12px;position:relative;min-width:0;border-bottom:1px solid rgba(255,255,255,.07);background:linear-gradient(#181b24,#10131a);border-radius:13px 13px 0 0}`
+`.sbdBar::before{content:'';position:absolute;left:50%;top:4px;width:46px;height:4px;margin-left:-23px;border-radius:2px;background:rgba(255,255,255,.14)}`
+`.sbdSeg{display:inline-flex;flex:none;padding:2px;gap:2px;border-radius:9px;background:rgba(0,0,0,.5);border:1px solid rgba(255,255,255,.08)}`
+`.sbdSeg button{border:0;background:none;color:#99a0ae;font:600 12px/1 Inter,system-ui,sans-serif;padding:7px 14px;border-radius:7px;cursor:pointer;min-height:0;height:auto}`
+`.sbdSeg button:hover{color:#fff}.sbdSeg button.on{background:#2b3244;color:#fff}`
+`#sbd input[type=search],#sbd input[type=text],#sbd select{background:rgba(0,0,0,.42);color:#eceef4;border:1px solid rgba(255,255,255,.1);border-radius:9px;height:30px;min-height:0;padding:0 10px;font:500 12px/1 Inter,system-ui,sans-serif;box-sizing:border-box;outline:0}`
+`#sbd input:focus-visible,#sbd select:focus-visible,#sbd .sbdList:focus-visible{border-color:var(--tm-accent,#4c8dff)}`
+`.sbdBar input[type=search]{flex:0 1 250px;min-width:110px}`
+`.sbdBar .sp{flex:1 1 0;min-width:0}`
+`.sbdB{flex:none;display:inline-flex;align-items:center;justify-content:center;gap:6px;height:30px;min-height:0;padding:0 11px;border-radius:8px;border:1px solid rgba(255,255,255,.09);background:rgba(255,255,255,.045);color:#c9cdd8;font:600 12px/1 Inter,system-ui,sans-serif;cursor:pointer;white-space:nowrap}`
+`.sbdB:hover{background:rgba(255,255,255,.09);color:#fff}.sbdB.on{background:color-mix(in srgb,var(--tm-accent,#4c8dff) 34%,#12151c);border-color:var(--tm-accent,#4c8dff);color:#fff}`
+`.sbdB:disabled{opacity:.4;cursor:default}.sbdB.pri{background:var(--tm-accentFill,#2f6fe6);border-color:transparent;color:var(--tm-onAccent,#fff)}`
+`.sbdB.ico{width:30px;padding:0}.sbdB.pp{width:38px;padding:0;font-size:13px}`
+`.sbdPv{display:inline-flex;align-items:center;gap:5px;flex:none;padding:0 2px}.sbdPv select{height:30px;padding:0 6px;border-radius:8px}`
+`.sbdPv label{display:inline-flex;align-items:center;gap:5px;color:#8a90a0;font-size:11.5px}`
/* the body: library | list | the chosen sample */
+`.sbdBody{display:grid;grid-template-columns:196px minmax(0,1fr) 276px;min-height:0;min-width:0}`
+`#sbd.sbdNar .sbdBody{grid-template-columns:168px minmax(0,1fr)}#sbd.sbdNar .sbdDet{display:none}#sbd.sbdNar .sbdPv label>span{display:none}`
+`.sbdRail{display:flex;flex-direction:column;min-height:0;border-right:1px solid rgba(255,255,255,.06);background:rgba(255,255,255,.015)}`
+`.sbdLib{flex:1 1 0;min-height:0;overflow-y:auto;overflow-x:hidden;padding:8px 8px 4px;scrollbar-width:thin}`
+`.sbdLh{margin:9px 6px 4px;color:#737a89;font-size:10.5px;font-weight:700;letter-spacing:.08em;text-transform:uppercase}.sbdLh:first-child{margin-top:2px}`
+`.sbdLi{display:flex;align-items:center;gap:7px;height:27px;padding:0 6px 0 8px;border-radius:7px;color:#c9cdd8;cursor:pointer;white-space:nowrap}`
+`.sbdLi>span{flex:1 1 0;min-width:0;overflow:hidden;text-overflow:ellipsis}.sbdLi>small{flex:none;color:#737a89;font-size:11px}`
+`.sbdLi:hover{background:rgba(255,255,255,.06);color:#fff}.sbdLi.on{background:color-mix(in srgb,var(--tm-accent,#4c8dff) 26%,transparent);color:#fff}`
+`.sbdLi>em{flex:none;display:none;width:20px;height:20px;border-radius:5px;font-style:normal;text-align:center;line-height:20px;color:#9aa1b0}.sbdLi:hover>em{display:block}.sbdLi:hover>small{display:none}.sbdLi>em:hover{background:rgba(255,255,255,.14);color:#fff}`
+`.sbdLi.add{color:#8a90a0}.sbdLi>u{flex:none;width:14px;text-align:center;text-decoration:none;color:#8a90a0}`
+`.sbdFoot{flex:none;padding:7px 10px 9px;border-top:1px solid rgba(255,255,255,.06);color:#8a90a0;font-size:11px;line-height:1.35}`
+`.sbdFoot .row{display:flex;gap:6px;margin-top:6px}.sbdFoot .sbdB{height:24px;padding:0 9px;font-size:11px;flex:1 1 0}`
+`.sbdMid{display:grid;grid-template-rows:auto minmax(0,1fr);min-width:0;min-height:0}`
+`.sbdTop{display:flex;align-items:center;min-width:0;padding-right:12px}.sbdChips{flex:1 1 0;display:flex;align-items:center;gap:6px;padding:8px 10px 7px;overflow-x:auto;overflow-y:hidden;scrollbar-width:none;min-width:0}`
+`.sbdC{flex:none;display:inline-flex;align-items:center;gap:6px;height:26px;min-height:0;padding:0 11px;border-radius:13px;border:1px solid rgba(255,255,255,.09);background:rgba(255,255,255,.04);color:#c9cdd8;font:600 11.5px/1 Inter,system-ui,sans-serif;cursor:pointer;white-space:nowrap}`
+`.sbdC:hover{background:rgba(255,255,255,.09);color:#fff}.sbdC.on{background:color-mix(in srgb,var(--kc,var(--tm-accent,#4c8dff)) 30%,#12151c);border-color:var(--kc,var(--tm-accent,#4c8dff));color:#fff}`
+`.sbdC>i{flex:none;width:7px;height:7px;border-radius:50%;background:var(--kc,#8a90a0)}.sbdC.w{font-weight:500;padding:0 9px}`
+`.sbdC.seed{background:color-mix(in srgb,#f5c84c 22%,#12151c);border-color:#f5c84c;color:#fff;max-width:300px;padding-right:4px}.sbdC.seed>span{overflow:hidden;text-overflow:ellipsis}.sbdC.seed>b{font-weight:700}`
+`.sbdC.seed>em{flex:none;width:20px;height:20px;border-radius:50%;font-style:normal;text-align:center;line-height:20px}.sbdC.seed>em:hover{background:rgba(255,255,255,.18)}`
+`.sbdChips>hr{flex:none;width:1px;height:16px;border:0;margin:0 2px;background:rgba(255,255,255,.1)}`
+`.sbdDot{flex:none;width:16px;height:16px;min-height:0;min-width:0;padding:0;border-radius:50%;border:2px solid transparent;background:var(--c);background-clip:padding-box;cursor:pointer}.sbdDot.on{border-color:#fff}`
+`.sbdCnt{flex:none;padding-left:6px;color:#737a89;font-size:11px;white-space:nowrap}`
+`.sbdList{position:relative;overflow-y:auto;overflow-x:hidden;margin:0 8px 8px 10px;border-radius:10px;border:1px solid rgba(255,255,255,.07);background:rgba(0,0,0,.34);outline:0;min-height:0}`
+`.sbdSp{position:relative}.sbdIn{position:absolute;left:0;right:0}`
+`.sbdR{display:grid;grid-template-columns:22px 9px 112px minmax(60px,1fr) auto 52px;column-gap:9px;align-items:center;height:30px;padding:0 10px 0 6px;box-sizing:border-box;cursor:grab;border-bottom:1px solid rgba(255,255,255,.035);--wc:var(--kc,#7f8aa3)}`
+`.sbdR:hover{background:rgba(255,255,255,.05)}.sbdR.on{background:linear-gradient(90deg,color-mix(in srgb,var(--tm-accent,#4c8dff) 30%,transparent),color-mix(in srgb,var(--tm-accent,#4c8dff) 12%,transparent))}`
+`.sbdR>.f{font-style:normal;text-align:center;font-size:14px;line-height:22px;color:#565d6c;cursor:pointer}.sbdR>.f:hover{color:#fff}.sbdR>.f.on{color:#f5c84c}`
+`.sbdR>.c{width:9px;height:9px;border-radius:50%;background:var(--c,transparent);border:1px solid rgba(255,255,255,.16);box-sizing:border-box}`
+`.sbdW{display:block;width:100%;height:22px;overflow:visible}.sbdW path{fill:none;stroke:var(--wc,#7f8aa3);stroke-width:1.4;stroke-linecap:round;vector-effect:non-scaling-stroke}.sbdW.none path{stroke:rgba(255,255,255,.16);stroke-dasharray:1 5}`
+`.sbdR.pl .sbdW path{stroke:#fff}`
+`.sbdR>.n{overflow:hidden;text-overflow:ellipsis;white-space:nowrap;font-weight:600;font-size:12.5px}.sbdR>.n small{margin-left:8px;color:#6d7483;font-weight:500;font-size:11px}`
+`.sbdR>.k{display:inline-flex;align-items:center;gap:4px;white-space:nowrap}`
+`.sbdR>.k>b{display:inline-flex;align-items:center;height:18px;padding:0 6px;border-radius:5px;background:rgba(255,255,255,.07);color:#b9bfcc;font-weight:600;font-size:10.5px}`
+`.sbdR>.k>b.t{background:color-mix(in srgb,var(--kc) 20%,transparent);color:color-mix(in srgb,var(--kc) 70%,#fff)}.sbdR>.k>b.w{background:none;border:1px solid rgba(255,255,255,.1);color:#9aa1b0;font-weight:500}`
+`.sbdR>.k>b.fit{background:color-mix(in srgb,#3ecf8e 24%,transparent);color:#8fe9bf}.sbdR>.k>b.m{position:relative;min-width:34px;justify-content:center;overflow:hidden;background:rgba(245,200,76,.12);color:#ffe7a3}.sbdR>.k>b.m>i{position:absolute;left:0;top:0;bottom:0;background:rgba(245,200,76,.3)}.sbdR>.k>b.m>span{position:relative}`
+`.sbdR>.d{text-align:right;color:#8a90a0;font-size:11px;font-variant-numeric:tabular-nums}`
+`.sbdNone[hidden]{display:none!important}.sbdNone{position:absolute;inset:0;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:10px;padding:16px;text-align:center;color:#8a90a0}.sbdNone b{color:#eceef4;font-size:14px}.sbdNone .sbdB{height:34px;padding:0 18px}`
/* the chosen sample */
+`.sbdDet{display:flex;flex-direction:column;gap:8px;min-height:0;overflow-y:auto;overflow-x:hidden;padding:10px 12px 10px 4px;scrollbar-width:thin}`
+`.sbdDet>*{flex:none}.sbdDh b{display:block;font-size:13.5px;font-weight:700;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}.sbdDh small{display:block;margin-top:2px;color:#737a89;font-size:11px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}`
+`.sbdDw{position:relative;flex:none;height:56px;padding:6px 8px;box-sizing:border-box;border-radius:9px;border:1px solid rgba(255,255,255,.07);background:rgba(0,0,0,.4);overflow:hidden;cursor:pointer;--wc:var(--kc,#7f8aa3)}`
+`.sbdDw .sbdW{height:100%}.sbdDw .sbdW path{stroke-width:3}`
+`.sbdPh{position:absolute;left:8px;right:8px;top:4px;bottom:4px;pointer-events:none}.sbdPh>i{position:absolute;left:0;top:0;bottom:0;width:100%;border-left:2px solid #fff;opacity:.9;animation:sbdPh linear both}`
+`@keyframes sbdPh{from{transform:translateX(0)}to{transform:translateX(100%)}}`
+`body.fxmin .sbdPh,body.lvmL .sbdPh{display:none}body.fxmin .sbdR.on,body.lvmL .sbdR.on{background:color-mix(in srgb,var(--tm-accent,#4c8dff) 24%,transparent)}body.fxmin .sbdBar,body.lvmL .sbdBar{background:#141720}`
+`.sbdDf{color:#c9cdd8;font-weight:600}.sbdDi{color:#8a90a0;font-size:11px;line-height:1.4;min-height:15px}.sbdDi b{color:#8fe9bf;font-weight:600}`
+`.sbdCh{display:grid;grid-template-columns:44px minmax(0,1fr) 34px minmax(0,1fr);gap:5px 7px;align-items:center;color:#8a90a0;font-size:11px;white-space:nowrap}.sbdCh>i{height:5px;border-radius:3px;background:rgba(255,255,255,.08);overflow:hidden}.sbdCh>i>i{display:block;height:100%;border-radius:3px;background:var(--kc,#7f8aa3)}`
+`.sbdTg{display:flex;flex-wrap:wrap;gap:5px}.sbdTg .sbdC{height:22px;padding:0 8px;font-size:11px}`
+`.sbdDet input[type=text]{width:100%;height:28px}`
+`.sbdSw{display:flex;align-items:center;gap:7px}.sbdSw .sbdB{margin-left:auto;height:24px;padding:0 9px;font-size:11px}`
+`.sbdAct{display:grid;grid-template-columns:1fr 1fr;gap:6px;margin-top:auto;padding-top:6px;position:sticky;bottom:-10px;padding-bottom:10px;margin-bottom:-10px;background:linear-gradient(transparent,#0c0e13 8px)}.sbdAct .sbdB{padding:0 6px}.sbdAct .sbdB:first-child{grid-column:1/-1;background:color-mix(in srgb,#f5c84c 16%,#12151c);border-color:color-mix(in srgb,#f5c84c 55%,transparent);color:#ffe7a3}.sbdAct .sbdB:first-child:hover:not(:disabled){background:color-mix(in srgb,#f5c84c 26%,#12151c);color:#fff}`
+`.sbdHint{margin:auto 0;text-align:center;color:#737a89;line-height:1.5;padding:0 10px}`;
 document.head.appendChild(st)}
/* the small waveform: 48 peaks in entry.a.pk (0-9a-z) as one path of mirrored strokes; the path text is kept per picture */
function sbdWave(a){const pk=a&&typeof a.pk==='string'&&a.pk.length>3?a.pk:'';if(!pk)return'<svg class="sbdW none" viewBox="0 0 96 24" preserveAspectRatio="none" aria-hidden="true"><path d="M2 12h92"/></svg>';
  let d=SBD.wp.get(pk);if(!d){const n=pk.length,st=96/n;d='';for(let i=0;i<n;i++){const v=parseInt(pk[i],36),h=Math.max(.5,(v>0?v:0)/35*11);d+='M'+(i*st+st/2).toFixed(1)+' '+(12-h).toFixed(1)+'v'+(2*h).toFixed(1)}if(SBD.wp.size>6000)SBD.wp.clear();SBD.wp.set(pk,d)}
  return'<svg class="sbdW" viewBox="0 0 96 24" preserveAspectRatio="none" aria-hidden="true"><path d="'+d+'"/></svg>'}
/* does it fit the song: the listening engine's answer, or (until it is there) the tempo alone */
function sbdSong(){const H=sbdH();try{if(H.song){const s=H.song();if(s)return s}}catch(e){}return{bpm:S.bpm,key:null,src:null}}
function sbdFits(e){const H=sbdH(),a=e&&e.a;if(!a)return null;try{if(H.fits)return H.fits(e)}catch(x){}
  if(!a.b||!S.bpm)return null;let r=S.bpm/a.b;while(r>1.42)r/=2;while(r<.71)r*=2;const ok=Math.abs(r-1)<.04;return{s:ok?1:Math.max(0,1-Math.abs(r-1)*8),key:null,tempo:ok,why:ok?'Same tempo as the song':'Another tempo than the song'}}
function sbdWords(){const H=sbdH();try{if(H.words)return(H.words()||[]).slice(0,10)}catch(e){}return[]}
/* the list: the search (every word in the name, folder, a tag or what was heard; favourites, tag, colour), then folder, kind, character, fit and, with a seed, the order of likeness */
/* the files in name order, sorted once per library (the old search sorts on every key press: 80 ms at 20 000 files) */
function sbdBase(){const F=FTSB.files;if(SBD.srt&&SBD.srtF===F&&SBD.srtN===F.length)return SBD.srt;SBD.srtF=F;SBD.srtN=F.length;const c=new Intl.Collator(undefined,{numeric:true,sensitivity:'base'});return SBD.srt=F.slice().sort((x,y)=>c.compare(x.n,y.n))}
function sbdFind(){const w=String(SBD.q||'').toLowerCase().split(/\s+/).filter(Boolean),show=SBD.show,col=SBD.col,tag=show.startsWith('tag:')?show.slice(4):'',r=[];
  for(const e of sbdBase()){const m=FTSB.meta.get(e.k);if(show==='fav'&&!(m&&m.f))continue;if(tag&&!(m&&m.t.includes(tag)))continue;if(col&&!(m&&m.c===col))continue;
    if(w.length){const h=(e.p+' '+(m?m.t.join(' '):'')+ftsbHay(e)+(e.a&&e.a.w?' '+e.a.w.join(' '):'')).toLowerCase();let ok=true;for(const x of w)if(!h.includes(x)){ok=false;break}if(!ok)continue}r.push(e)}
  return r}
function sbdRun(){const H=sbdH();let R=sbdFind();SBD.sc=null;const sd=SBD.seed;
  if(sd&&(sd.e?H.similar:H.similarTo)){let L=[];try{L=(sd.e?H.similar(sd.e,{n:400,kind:SBD.seedKind}):H.similarTo(sd.an,{n:400}))||[]}catch(x){console.warn('task SBD similar',x)}
    const ok=new Map(R.map(e=>[e.k,e])),sc=new Map();R=[];for(const x of L){const e=x&&x.e&&ok.get(x.e.k);if(e&&!sc.has(e.k)){R.push(e);sc.set(e.k,+x.s||0)}}SBD.sc=sc}
  if(SBD.dir)R=R.filter(e=>e.d===SBD.dir);
  if(SBD.kind)R=R.filter(e=>e.a&&e.a.t===SBD.kind);
  if(SBD.words.size){const W=[...SBD.words];R=R.filter(e=>e.a&&e.a.w&&W.every(w=>e.a.w.includes(w)))}
  if(SBD.fit){const F=new Map();R=R.filter(e=>{const f=sbdFits(e);if(f&&f.s>=.6){F.set(e,f.s);return true}return false});if(!SBD.sc)R.sort((a,b)=>F.get(b)-F.get(a))}
  SBD.res=R;SBD.a0=-1;if(FTSB.sel&&!FTSB.files.includes(FTSB.sel))FTSB.sel=null}
function sbdRowHtml(e,i){const m=FTSB.meta.get(e.k),a=e.a,K=a&&SBD_KIND[a.t],fo=e.p.includes('/')?e.p.slice(0,e.p.lastIndexOf('/')):'',on=FTSB.sel&&FTSB.sel.k===e.k;let ch='';
  if(SBD.sc&&SBD.sc.has(e.k)){const p=Math.round(clamp(SBD.sc.get(e.k),0,1)*100);ch+=`<b class="m" title="How close it sounds: ${p} %"><i style="width:${p}%"></i><span>${p}</span></b>`}
  if(a){const f=sbdFits(e);if(f&&f.s>=.75)ch+=`<b class="fit" title="${esc(f.why||'Fits this song')}">Fits</b>`;
    if(a.w)for(const w of a.w.slice(0,2))ch+=`<b class="w">${esc(w)}</b>`;
    if(a.b)ch+=`<b title="Tempo ${Math.round(a.b*10)/10} BPM">${Math.round(a.b)}</b>`;if(a.k)ch+=`<b title="Key ${esc(sbdKeyLong(a.k))}">${ftaKeyName(a.k)}</b>`;
    if(K)ch+=`<b class="t">${K[0]}</b>`}
  return`<div class="sbdR${on?' on':''}${FTP.on===e.k?' pl':''}" data-i="${i}" draggable="true" role="option" aria-selected="${!!on}"${K?` style="--kc:${m&&m.c||K[1]}"`:m&&m.c?` style="--kc:${m.c}"`:''} title="${esc(e.p)}"><i class="f${m&&m.f?' on':''}" title="Favourite">${m&&m.f?'★':'☆'}</i><i class="c"${m&&m.c?` style="--c:${m.c}"`:''}></i>${sbdWave(a)}<span class="n">${esc(sbdName(e))}<small>${esc(fo)}</small></span><span class="k">${ch}</span><span class="d">${a?sbdLen(a.d):''}</span></div>`}
/* only the rows in view (and a few around them) exist; a scroll rebuilds them only when the first or last one changes */
function sbdRows(force){const L=sbdQ('list');if(!L||!SBD.open)return;const R=SBD.res,RH=SBD.RH,top=L.scrollTop,a0=Math.max(0,Math.floor(top/RH)-4),a1=Math.min(R.length,Math.ceil((top+SBD.vh)/RH)+4);
  if(!force&&a0===SBD.a0&&a1===SBD.a1)return;SBD.a0=a0;SBD.a1=a1;const sp=L.firstElementChild,inn=sp.firstElementChild;sp.style.height=R.length*RH+'px';inn.style.top=a0*RH+'px';
  let h='';for(let i=a0;i<a1;i++)h+=sbdRowHtml(R[i],i);inn.innerHTML=h;
  const no=sbdQ('none');if(R.length){no.hidden=true}else{no.hidden=false;const nd=!FTSB.dirs.length;no.innerHTML=nd?`<b>No sample folders yet</b><span>Add the folder where your samples live. Your files stay where they are; Fortuan only reads them.</span><button class="sbdB pri" data-a="add">Add folder…</button>`:FTSB.busy?`<b>Reading “${esc(FTSB.busy.name)}”…</b>`:SBD.seed&&!SBD.sc?`<b>Find similar is not here yet</b><span>It arrives with the listening engine.</span>`:`<b>Nothing fits</b><span>${SBD.fit||SBD.kind||SBD.words.size||SBD.col||SBD.dir||SBD.show!=='all'||SBD.seed?'Take a filter away, or search for something else.':'Try another word.'}</span>${SBD.fit||SBD.kind||SBD.words.size||SBD.col||SBD.dir||SBD.show!=='all'||SBD.seed?'<button class="sbdB" data-a="clear">Clear filters</button>':''}`}}
function sbdRail(){const el=sbdQ('lib');if(!el)return;const tags=new Map();let fav=0;for(const m of FTSB.meta.values()){if(m.f)fav++;for(const t of m.t)tags.set(t,(tags.get(t)||0)+1)}
  if(SBD.show.startsWith('tag:')&&!tags.has(SBD.show.slice(4)))SBD.show='all';if(SBD.dir&&!FTSB.dirs.some(d=>d.id===SBD.dir))SBD.dir='';
  const all=SBD.show==='all'&&!SBD.dir;let h=`<div class="sbdLh">Library</div><div class="sbdLi${all?' on':''}" data-show="all"><u>♪</u><span>All samples</span><small>${sbdNum(FTSB.files.length)}</small></div><div class="sbdLi${SBD.show==='fav'?' on':''}" data-show="fav"><u>★</u><span>Favourites</span><small>${fav}</small></div><div class="sbdLh">Folders</div>`;
  for(const d of FTSB.dirs)h+=`<div class="sbdLi${SBD.dir===d.id?' on':''}" data-dir="${esc(d.id)}" title="${esc(d.name)}${d.handle?'':' · kept until you close the app (this browser cannot remember folders)'}"><u>▸</u><span>${esc(d.name)}</span><small>${sbdNum(d.n||0)}</small><em data-rs="${esc(d.id)}" title="Read this folder again">↻</em><em data-rm="${esc(d.id)}" title="Take this folder out of the browser (your files stay where they are)">✕</em></div>`;
  h+=`<div class="sbdLi add" data-a="add"><u>＋</u><span>Add folder…</span></div>`;
  if(tags.size){h+='<div class="sbdLh">Tags</div>';for(const t of[...tags.keys()].sort())h+=`<div class="sbdLi${SBD.show==='tag:'+t?' on':''}" data-show="tag:${esc(t)}"><u>#</u><span>${esc(t)}</span><small>${tags.get(t)}</small></div>`}
  el.innerHTML=h}
function sbdChips(){const el=sbdQ('chips');if(!el)return;const sd=SBD.seed,song=sbdSong(),H=sbdH();let h='';
  if(sd)h+=`<span class="sbdC seed" title="The list is ordered by how close each sample sounds to this one"><span>Similar to <b>${esc(sd.name)}</b></span><em data-a="unseed" title="Back to the whole list">✕</em></span>${sd.e?`<button class="sbdC${SBD.seedKind?' on':''}" data-a="samekind" title="Only samples of the same kind (a loop for a loop, a one-shot for a one-shot)">Same kind</button>`:''}<hr>`;
  h+=`<button class="sbdC${SBD.fit?' on':''}" data-a="fit" style="--kc:#3ecf8e" title="Only what fits this song: ${song.bpm?Math.round(song.bpm*10)/10+' BPM':''}${song.key?', '+esc(sbdKeyLong(song.key)):H.fits?', no key found yet':''}"><i></i>Fits this song</button>`;
  for(const k of['loop','one-shot','sound'])h+=`<button class="sbdC${SBD.kind===k?' on':''}" data-kind="${k}" style="--kc:${SBD_KIND[k][1]}"><i></i>${SBD_KIND[k][2]}</button>`;
  const W=sbdWords();for(const w of SBD.words)if(!W.includes(w))W.unshift(w);if(W.length){h+='<hr>';for(const w of W)h+=`<button class="sbdC w${SBD.words.has(w)?' on':''}" data-word="${esc(w)}">${esc(w)}</button>`}
  h+='<hr>';for(const c of FTSB_COL)h+=`<button class="sbdDot${SBD.col===c?' on':''}" data-fc="${c}" style="--c:${c}" title="Only this colour" aria-label="Only this colour"></button>`;
  el.innerHTML=h;sbdStat()}
/* the chosen sample (rebuilt only when it, its facts or its marks change; never while its tags are being typed) */
function sbdDet(){const el=sbdQ('det');if(!el)return;const s=FTSB.sel,H=sbdH();
  if(!s){if(SBD.detK!=='-'){SBD.detK='-';el.innerHTML=`<div class="sbdHint">Click a sample to hear it.<br>Drag it onto a track or into the Sampler.<br>Double-click or Enter puts it at the playhead.<br>Right-click for more.</div>`}return}
  const m=ftsbMeta(s.k),a=s.a,f=a?sbdFits(s):null,R=a?ftsbPvRate(s):{s:''},K=a&&SBD_KIND[a.t],key=[s.k,JSON.stringify(m),a?JSON.stringify(a):'',f?f.why:'',R.s,!!H.similar,S.bpm].join('|');
  if(key===SBD.detK)return;const tg=el.querySelector('[data-s="tags"]');if(tg&&document.activeElement===tg&&SBD.detK.startsWith(s.k+'|')){SBD.detK=key;return}SBD.detK=key;SBD.pvS=null;
  const fo=s.p.includes('/')?s.p.slice(0,s.p.lastIndexOf('/')):'',dn=(FTSB.dirs.find(d=>d.id===s.d)||{}).name||'';
  let h=`<div class="sbdDh"><b title="${esc(s.n)}">${esc(sbdName(s))}</b><small title="${esc(dn+'/'+s.p)}">${esc(dn+(fo?' / '+fo.replace(/\//g,' / '):''))}</small></div>`
   +`<div class="sbdDw" data-a="pp" title="Click to play or stop (Space)"${K||m.c?` style="--kc:${m.c||K[1]}"`:''}>${sbdWave(a)}<div class="sbdPh" data-s="ph"></div></div>`;
  if(!a)h+=`<div class="sbdDi">Not analysed yet.</div>`;
  else{h+=`<div class="sbdDf">${[K?K[0]:'',sbdLen(a.d),a.b?Math.round(a.b*10)/10+' BPM':'',sbdKeyLong(a.k)].filter(Boolean).join(' · ')}</div><div class="sbdDi" data-s="pi"></div>`;
    if(a.v>=2&&a.br!=null)h+=`<div class="sbdCh"${K?` style="--kc:${K[1]}"`:''}>${[['Bright',a.br],['Air',a.ai],['Punch',a.pu],['Tonal',a.tn],['Low',a.lo],['Noise',a.nz]].filter(x=>x[1]!=null).map(([n,v])=>`<span>${n}</span><i><i style="width:${Math.round(clamp(+v||0,0,1)*100)}%"></i></i>`).join('')}</div>`;
    if(a.w&&a.w.length)h+=`<div class="sbdTg">${a.w.map(w=>`<button class="sbdC w${SBD.words.has(w)?' on':''}" data-word="${esc(w)}" title="Show only “${esc(w)}” samples">${esc(w)}</button>`).join('')}</div>`}
  h+=`<input type="text" data-s="tags" placeholder="Your tags, separated by commas" value="${esc(m.t.join(', '))}" aria-label="Tags" spellcheck="false">`
   +`<div class="sbdSw">${FTSB_COL.map(c=>`<button class="sbdDot${m.c===c?' on':''}" data-sw="${c}" style="--c:${c}" title="Colour this sample" aria-label="Colour"></button>`).join('')}<button class="sbdB${m.f?' on':''}" data-a="fav" title="Favourite">${m.f?'★ Favourite':'☆ Favourite'}</button></div>`
   +`<div class="sbdAct"><button class="sbdB" data-a="sim"${H.similar&&a?'':' disabled'} title="${H.similar?'Order the list by how close each sample sounds to this one':'Arrives with the listening engine'}">Find similar</button><button class="sbdB" data-a="tr" title="A new audio track with it, at the playhead (double-click or Enter)">To a track</button><button class="sbdB" data-a="sm" title="Load it into the selected track's Sampler">To Sampler</button></div>`;
  el.innerHTML=h;sbdPv()}
function sbdStat(){const c=sbdQ('cnt');if(c){const n=SBD.res.length,t=FTSB.files.length;c.textContent=n===t?sbdNum(t)+(t===1?' sample':' samples'):sbdNum(n)+' of '+sbdNum(t)}
  const f=sbdQ('foot');if(!f)return;const b=FTSB.busy,left=FTSB.files.length-FTSB.files.reduce((n,e)=>n+(e.a?1:0),0),allow=/^Allow reading/.test(FTA.msg||'')||/^Allow reading/.test(FTSB.msg||'');
  const t=b?`Reading “${esc(b.name)}”: ${sbdNum(b.n)} found`:esc(FTSB.msg||FTA.msg||(FTA.run?'Listening to your samples: '+sbdNum(left)+' to go':left?sbdNum(left)+' not listened to yet':FTSB.files.length?'All listened to':''));
  const btn=b?'<button class="sbdB" data-a="stop">Stop</button>':allow?'<button class="sbdB pri" data-a="allow" title="Let Fortuan read your sample folders again">Allow</button>':FTSB.dirs.length?`<button class="sbdB" data-a="an" title="Work out length, tempo, key, kind and character of every file, once">${FTA.run?'Pause':'Listen'}</button><button class="sbdB" data-a="rescan" title="Read the folders again">Rescan</button>`:'';
  const k=t+'|'+btn;if(f.dataset.k!==k){f.dataset.k=k;f.innerHTML=`<div>${t}</div>${btn?'<div class="row">'+btn+'</div>':''}`}}
/* preview: the play button, its switches, what the preview does to the sample, the playhead over the big wave (one CSS animation, only while it plays) */
function sbdPv(){if(!SBD.open)return;const on=!!(FTP.src||FTP.on),pp=sbdQ('pp'),s=FTSB.sel;if(pp){pp.textContent=on?'■':'▶';pp.classList.toggle('on',on);pp.disabled=!s&&!on}
  for(const[a,v]of[['pa',FTP.auto],['pt',FTP.tempo],['pl',FTP.loop]]){const b=sbdQ(a);if(b&&b.classList.contains('on')!==!!v){b.classList.toggle('on',!!v);b.setAttribute('aria-pressed',!!v);SBD.lit=1}}
  const pk=sbdQ('pk');if(pk&&document.activeElement!==pk)pk.value=String(FTP.key);
  const pi=sbdQ('pi');if(pi&&s&&s.a){const f=sbdFits(s),R=FTP.info&&FTP.on===s.k?FTP.info:ftsbPvRate(s).s,t=(f&&f.why?(f.s>=.75?'<b>'+esc(f.why)+'</b>':esc(f.why)):'')+(R?(f&&f.why?' · ':'')+'Preview '+esc(R):'');if(pi.dataset.k!==t){pi.dataset.k=t;pi.innerHTML=t}}
  const ph=sbdQ('ph'),src=s&&FTP.src&&FTP.on===s.k?FTP.src:null;if(ph&&SBD.pvS!==src){SBD.pvS=src;let d=0;try{d=src?src.buffer.duration/(src.playbackRate.value||1):0}catch(e){}ph.innerHTML=src&&d>.05?`<i style="animation-duration:${d.toFixed(3)}s;animation-iteration-count:${src.loop?'infinite':1}"></i>`:''}
  const L=sbdQ('list');if(L){const was=L.querySelector('.sbdR.pl'),i=FTP.on?SBD.res.findIndex(e=>e.k===FTP.on):-1,now=i>=0?L.querySelector('.sbdR[data-i="'+i+'"]'):null;if(was!==now){if(was)was.classList.remove('pl');if(now)now.classList.add('pl')}}
  if(SBD.lit){SBD.lit=0;sbdLit()}}
function sbdLit(){try{window.LSP_HOOKS&&LSP_HOOKS.touch&&LSP_HOOKS.touch()}catch(e){}}
function sbdPaint(light){if(!SBD.open)return;sbdRows(true);if(light===true){sbdStat();sbdDet();return}sbdRail();sbdChips();sbdDet();sbdStat();sbdPv()}
function sbdFilter(){sbdRun();const L=sbdQ('list');if(L)L.scrollTop=0;sbdPaint();sbdLit()}
function sbdSel(e,play){if(!e)return;FTSB.sel=e;const i=SBD.res.indexOf(e),L=sbdQ('list');if(L&&i>=0){const y=i*SBD.RH;if(y<L.scrollTop)L.scrollTop=y;else if(y+SBD.RH>L.scrollTop+SBD.vh)L.scrollTop=y+SBD.RH-SBD.vh}
  sbdRows(true);sbdDet();sbdPv();if(play&&FTP.auto){ftsbPvPlay(e);clearTimeout(SBD.pre);SBD.pre=setTimeout(()=>{if(!SBD.open)return;for(const n of[SBD.res[i+1],SBD.res[i-1]])if(n&&!FTP.cache.has(n.k)&&!FTP.pend.size)ftsbPvDec(n)},250)}}
function sbdSeed(x,name){const H=sbdH();if(!x){SBD.seed=null}else if(x.k&&x.n){if(!H.similar){toast('Find similar arrives with the listening engine.');return false}SBD.seed={e:x,name:sbdName(x)}}else{if(!H.similarTo){toast('Find similar arrives with the listening engine.');return false}SBD.seed={e:null,an:x,name:String(name||'this sound').slice(0,60)}}
  if(!SBD.open)sbdOpen();else sbdFilter();return true}
function sbdClear(){SBD.q='';SBD.show='all';SBD.col='';SBD.dir='';SBD.kind='';SBD.fit=false;SBD.words.clear();SBD.seed=null;const q=sbdQ('q');if(q)q.value='';sbdFilter()}
function sbdMenu(e,x,y){const H=sbdH(),m=ftsbMeta(e.k),t=curT(),cols=[['Red','#ff6b6b'],['Orange','#ff9a3c'],['Yellow','#f5c84c'],['Green','#3ecf8e'],['Blue','#4cc9f0'],['Violet','#b583ff']];
  openMenu(x,y,[{head:sbdName(e)},
    {label:'Find similar',sub:H.similar?(e.a?'':'not listened to yet'):'arrives with the listening engine',dis:!H.similar||!e.a,act:()=>sbdSeed(e)},
    {label:m.f?'Remove from favourites':'Favourite',act:()=>ftsbSetMeta(e.k,{f:m.f?0:1})},
    {label:'Colour',kids:[{head:'Colour'},...cols.map(([n,c])=>({label:n,dot:c,check:m.c===c,act:()=>ftsbSetMeta(e.k,{c:m.c===c?'':c})})),'-',{label:'No colour',dis:!m.c,act:()=>ftsbSetMeta(e.k,{c:''})}]},'-',
    {label:'To a track',sub:'a new audio track, at the playhead',act:()=>ftsbUse(e,'track')},
    {label:'To Sampler',sub:t&&t.inst?'on '+t.name:'select an instrument track first',dis:!(t&&t.inst),act:()=>ftsbUse(e,'sampler')},'-',
    {label:'Show only its folder',act:()=>{SBD.dir=e.d;sbdFilter()}}])}
/* where it sits: the instrument drawer's own box (one read of the devices panel, in ibxPlace) */
function sbdPlace(){const el=SBD.el,m=$('#ib');if(!el||!m)return;const v=UI.ibView;UI.ibView='list';try{ibxPlace()}finally{UI.ibView=v}
  for(const p of['--ibxL','--ibxT','--ibxW','--ibxH'])el.style.setProperty(p,m.style.getPropertyValue(p));el.classList.toggle('sbdNar',(parseFloat(m.style.getPropertyValue('--ibxW'))||1200)<940);
  const L=sbdQ('list');SBD.vh=Math.max(60,(parseFloat(m.style.getPropertyValue('--ibxH'))||420)-46-49);if(L&&L.clientHeight>40)SBD.vh=L.clientHeight;SBD.a0=-1}
function sbdBuild(){if(SBD.el)return SBD.el;sbdCss();const el=document.createElement('div');el.id='sbd';el.hidden=true;
  el.innerHTML=`<div class="sbdS" role="dialog" aria-label="Sample browser"><div class="sbdBar">`
   +`<div class="sbdSeg" role="tablist" aria-label="What to browse"><button data-sbdm="inst" title="Instruments: a click puts one on the track, live">Instruments</button><button data-sbdm="fx" title="Effects for this track: a click puts one on the track, live">Effects</button><button class="on" data-sbdm="smp" title="Your own samples and loops">Samples</button></div>`
   +`<input type="search" data-s="q" placeholder="Search names, folders, tags, tempo, key" aria-label="Search samples" title="Every word you type must be in the name, the folder, a tag or what was heard (loop, 120bpm, Am)" spellcheck="false" autocomplete="off">`
   +`<span class="sp"></span><div class="sbdPv" role="group" aria-label="Preview"><button class="sbdB pp" data-s="pp" data-a="pp" title="Play or stop the chosen sample (Space)" aria-label="Preview">▶</button>`
   +`<button class="sbdB" data-s="pa" data-a="pa" title="Play a sample as soon as you choose it">Auto-play</button><button class="sbdB" data-s="pt" data-a="pt" title="Play loops at the song's tempo, by speed (the pitch moves with it)">Song tempo</button><button class="sbdB" data-s="pl" data-a="pl" title="Repeat loops">Loop</button>`
   +`<label title="Move a sample that is not a loop to this key, by speed"><span>Key</span><select data-s="pk" aria-label="Preview key"><option value="-1">Off</option>${FTA_NOTE.map((n,i)=>`<option value="${i}">${n}</option>`).join('')}</select></label></div>`
   +`<button class="sbdB ico" data-a="x" title="Close (Esc)" aria-label="Close">✕</button></div>`
   +`<div class="sbdBody"><div class="sbdRail"><div class="sbdLib" data-s="lib"></div><div class="sbdFoot" data-s="foot"></div></div>`
   +`<div class="sbdMid"><div class="sbdTop"><div class="sbdChips" data-s="chips"></div><span class="sbdCnt" data-s="cnt"></span></div><div class="sbdList" data-s="list" tabindex="0" role="listbox" aria-label="Samples"><div class="sbdSp"><div class="sbdIn"></div></div><div class="sbdNone" data-s="none" hidden></div></div></div>`
   +`<div class="sbdDet" data-s="det"></div></div></div>`;
  document.body.appendChild(el);SBD.el=el;const ent=t=>{const r=t&&t.closest&&t.closest('.sbdR');return r?SBD.res[+r.dataset.i]||null:null};
  el.addEventListener('click',e=>{const t=e.target,c=s=>t.closest&&t.closest(s);let b;
    if(b=c('[data-sbdm]')){sbdMode(b.dataset.sbdm);return}
    if(b=c('[data-rs]')){ftsbScan(b.dataset.rs);return}if(b=c('[data-rm]')){ftsbRemove(b.dataset.rm);return}
    if(b=c('[data-show]')){SBD.show=b.dataset.show;SBD.dir='';sbdFilter();return}if(b=c('[data-dir]')){SBD.dir=SBD.dir===b.dataset.dir?'':b.dataset.dir;SBD.show='all';sbdFilter();return}
    if(b=c('[data-kind]')){SBD.kind=SBD.kind===b.dataset.kind?'':b.dataset.kind;sbdFilter();return}
    if(b=c('[data-word]')){const w=b.dataset.word;if(SBD.words.has(w))SBD.words.delete(w);else SBD.words.add(w);SBD.detK='';sbdFilter();return}
    if(b=c('[data-fc]')){SBD.col=SBD.col===b.dataset.fc?'':b.dataset.fc;sbdFilter();return}
    if(b=c('[data-sw]')){const s=FTSB.sel;if(s)ftsbSetMeta(s.k,{c:ftsbMeta(s.k).c===b.dataset.sw?'':b.dataset.sw});return}
    if(b=c('[data-a]')){const a=b.dataset.a,s=FTSB.sel;
      if(a==='x')sbdClose();else if(a==='add')ftsbPick();else if(a==='clear')sbdClear();else if(a==='unseed')sbdSeed(null);else if(a==='samekind'){SBD.seedKind=!SBD.seedKind;sbdFilter()}else if(a==='fit'){SBD.fit=!SBD.fit;sbdFilter()}
      else if(a==='pp')ftsbPvToggle();else if(a==='pa'||a==='pt'||a==='pl'){const k={pa:'auto',pt:'tempo',pl:'loop'}[a];FTP[k]=!FTP[k];ftaSave();if(a==='pt'&&FTP.src&&s)ftsbPvPlay(s);else sbdPv();SBD.detK='';sbdDet()}
      else if(a==='stop'){if(FTSB.busy)FTSB.busy.stop=true}else if(a==='rescan'){(async()=>{for(const d of FTSB.dirs.slice())await ftsbScan(d.id)})()}
      else if(a==='an'){if(FTA.run)FTA.stop=true;else{FTA.msg='';ftsbAnRun()}sbdStat()}
      else if(a==='allow'){(async()=>{for(const d of FTSB.dirs)if(d.handle)try{await d.handle.requestPermission({mode:'read'})}catch(x){}FTA.skip.clear();FTA.msg='';FTSB.msg='';ftsbAnRun();sbdStat()})()}
      else if(a==='fav'&&s)ftsbSetMeta(s.k,{f:ftsbMeta(s.k).f?0:1});else if(a==='sim'&&s)sbdSeed(s);else if(a==='tr'&&s)ftsbUse(s,'track');else if(a==='sm'&&s)ftsbUse(s,'sampler');return}
    const en=ent(t);if(en){if(t.classList.contains('f')){ftsbSetMeta(en.k,{f:ftsbMeta(en.k).f?0:1});return}sbdSel(en,true)}});
  el.addEventListener('dblclick',e=>{const en=ent(e.target);if(en&&!e.target.classList.contains('f'))ftsbUse(en,'track')});
  el.addEventListener('contextmenu',e=>{const en=ent(e.target);if(!en)return;e.preventDefault();sbdSel(en,false);sbdMenu(en,e.clientX,e.clientY)});
  el.addEventListener('input',e=>{if(e.target.dataset.s==='q'){SBD.q=e.target.value;sbdRun();const L=sbdQ('list');L.scrollTop=0;sbdRows(true);sbdStat()}});
  el.addEventListener('change',e=>{const a=e.target.dataset.s,s=FTSB.sel;if(a==='tags'&&s)ftsbSetMeta(s.k,{t:e.target.value.split(',')});else if(a==='pk'){FTP.key=+e.target.value;ftaSave();e.target.blur();if(FTP.src&&s)ftsbPvPlay(s);SBD.detK='';sbdDet()}});
  sbdQ('list').addEventListener('scroll',()=>sbdRows(false),{passive:true});
  el.addEventListener('dragstart',e=>{const en=ent(e.target);if(!en){e.preventDefault();return}FTSB.drag=en;e.dataTransfer.effectAllowed='copy';try{e.dataTransfer.setData('text/plain',en.n)}catch(x){}});
  el.addEventListener('dragend',()=>{setTimeout(()=>{FTSB.drag=null},0)});
  /* keys while the drawer has the focus: Space plays, the arrows walk the list, Enter puts the sample at the playhead, Esc closes; nothing reaches the app's own shortcuts */
  el.addEventListener('keydown',e=>{if(e.metaKey||e.ctrlKey)return;const t=e.target,inp=t.closest&&t.closest('input,select,textarea');e.stopPropagation();
    if(e.key==='Escape'){e.preventDefault();if(inp&&t.dataset.s==='q'&&t.value){t.value='';SBD.q='';sbdFilter();return}sbdClose();return}
    if(inp){if(e.key==='Enter')t.blur();if(t.dataset.s==='q'&&(e.key==='ArrowDown'||e.key==='Enter')&&SBD.res.length){e.preventDefault();sbdQ('list').focus();sbdSel(FTSB.sel&&SBD.res.includes(FTSB.sel)?FTSB.sel:SBD.res[0],true)}return}
    const R=SBD.res;if(e.key===' '){e.preventDefault();ftsbPvToggle()}
    else if(e.key==='ArrowDown'||e.key==='ArrowUp'||e.key==='PageDown'||e.key==='PageUp'||e.key==='Home'||e.key==='End'){e.preventDefault();if(!R.length)return;const pg=Math.max(1,Math.floor(SBD.vh/SBD.RH)-1);let i=FTSB.sel?R.indexOf(FTSB.sel):-1;
      i=e.key==='Home'?0:e.key==='End'?R.length-1:clamp(i+(e.key==='ArrowDown'?1:e.key==='ArrowUp'?-1:e.key==='PageDown'?pg:-pg),0,R.length-1);if(R[i]!==FTSB.sel)sbdSel(R[i],true)}
    else if(e.key==='Enter'&&FTSB.sel){e.preventDefault();ftsbUse(FTSB.sel,'track')}
    else if((e.key==='f'||e.key==='F')&&FTSB.sel){ftsbSetMeta(FTSB.sel.k,{f:ftsbMeta(FTSB.sel.k).f?0:1})}
    else if(e.key==='/'){e.preventDefault();sbdQ('q').focus()}});
  el.addEventListener('keyup',e=>{if(!e.metaKey&&!e.ctrlKey)e.stopPropagation()});
  return el}
function sbdOpen(){if(!SBD.on())return false;const el=sbdBuild(),ibm=$('#ib'),swap=ibm&&!ibm.hidden;
  if(swap){document.body.classList.add('sbdSwap');try{if(chgOn())chooseIB();else ibm.hidden=true}catch(e){ibm.hidden=true}}
  try{if($('#fx').classList.contains('collapsed'))devHide(false)}catch(e){}
  /* the old window is the engine's "the browser is open" sign (ftsbAnRun, ftsbPaint): it is built, counted as shown, and never displayed */
  const host=ftsbBuild();host.classList.add('sbdHost');host.hidden=false;SBD.host=1;
  SBD.open=true;sbdPlace();el.hidden=false;if(swap){void el.offsetWidth;document.body.classList.remove('sbdSwap')}
  sbdRun();sbdPlace();sbdPaint();
  if(!SBD.lsp&&window.LSP_HOOKS&&LSP_HOOKS.room){SBD.lsp=1;try{LSP_HOOKS.material('#sbd>.sbdS','matte');LSP_HOOKS.relief('#sbd .sbdList,#sbd .sbdDw,#sbd .sbdSeg',-2);LSP_HOOKS.relief('#sbd .sbdDot,#sbd .sbdSeg button',0);LSP_HOOKS.room({sel:'#sbd>.sbdS',lit:'#sbd .sbdBar .sbdB.on,#sbd .sbdC.on',own:true,matte:true})}catch(e){}}
  else sbdLit();
  ftsbLoad().then(()=>{if(!SBD.open)return;sbdRun();sbdPaint();ftsbAnRun()});
  const q=sbdQ('q');if(q&&!kbOn())try{q.focus({preventScroll:true})}catch(e){}return true}
function sbdClose(quick){if(!SBD.open)return;SBD.open=false;clearTimeout(SBD.pre);try{ftsbPvStop()}catch(e){}if(SBD.host&&FTSB.el){FTSB.el.hidden=true;FTSB.el.classList.remove('sbdHost');SBD.host=0}
  const el=SBD.el;if(el){const a=document.activeElement;if(a&&el.contains(a))a.blur();el.hidden=true;const inn=el.querySelector('.sbdIn');if(inn&&quick)inn.innerHTML=''}}
/* the three modes swap in place: no slide between them */
function sbdMode(m){if(m==='smp'){sbdOpen();return}const t=curT();
  if(m==='fx'&&(!t||(t!==MSTO&&!S.tracks.includes(t)))){toast('Pick a track first: effects go on a track.');return}
  document.body.classList.add('sbdSwap');try{sbdClose(true);if(m==='fx')openFxBrowser(t);else if(t&&t!==MSTO&&t.kind==='inst'&&t.inst&&PRESETS[t.inst.preset])openBrowser(t);else openBrowser(null);void $('#ib').offsetWidth}finally{document.body.classList.remove('sbdSwap')}}
function sbdInit(){if(!SBD.on())return;sbdCss();
  /* a Samples button in the instrument drawer's switch */
  const seg=document.querySelector('#ibxBar .ibxseg');if(seg&&!seg.querySelector('[data-sbdm]')){const b=document.createElement('button');b.dataset.sbdm='smp';b.dataset.al='browser.samples';b.title='Your own samples and loops';b.textContent='Samples';seg.appendChild(b);b.addEventListener('click',e=>{e.stopPropagation();sbdOpen()})}
  /* the instrument drawer opening closes this one (Push, the + buttons, a device's change button) */
  {const pre=()=>{if(SBD.open){document.body.classList.add('sbdSwap');sbdClose(true)}},aft=r=>{if(document.body.classList.contains('sbdSwap')){void $('#ib').offsetWidth;document.body.classList.remove('sbdSwap')}return r};
   const _ob=openBrowser,_of=openFxBrowser,_co=chgOpen;openBrowser=function(){pre();try{return _ob.apply(this,arguments)}finally{aft()}};openFxBrowser=function(){pre();try{return _of.apply(this,arguments)}finally{aft()}};chgOpen=function(){pre();try{return _co.apply(this,arguments)}finally{aft()}}}
  /* the old window's open and close, its redraw and its preview redraw now drive the drawer */
  {const _o=ftsbOpen,_c=ftsbClose,_p=ftsbPaint,_v=ftsbPvPaint,H=sbdH();
   ftsbOpen=function(){return SBD.on()?sbdOpen():_o.apply(this,arguments)};ftsbClose=function(){if(SBD.open){sbdClose();return}return _c.apply(this,arguments)};
   ftsbPaint=function(light){const r=_p.apply(this,arguments);if(SBD.open)try{if(light!==true)sbdRun();sbdPaint(light)}catch(e){console.warn('task SBD paint',e)}return r};
   ftsbPvPaint=function(){const r=_v.apply(this,arguments);if(SBD.open)try{sbdPv()}catch(e){}return r};
   H.open=ftsbOpen;H.close=ftsbClose;H.shown=()=>SBD.open}
  addEventListener('resize',()=>{if(SBD.open){sbdPlace();sbdRows(true)}});
  /* the listening engine finished a batch (at most once a second): new facts, new order */
  addEventListener('sbxchange',()=>{if(!SBD.open)return;try{sbdRun();sbdPaint()}catch(e){}});
  window.SBD_HOOKS={open:sbdOpen,close:sbdClose,similar:sbdSeed,clear:sbdClear,state:()=>SBD}}
try{sbdInit()}catch(e){console.warn('task SBD',e)}
/* ===== end task SBD ===== */
