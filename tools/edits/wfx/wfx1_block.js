/* task WFX stage 1 (Ilja 15 Dec 2026: "you have multiple warp markers over each other", "when you press quantize, it doesn't do it correctly";
   causes in docs/warp/warp-audit.md, R1 and R2). ONE rule for warp markers: two markers are never closer than WFX.ms of song time
   (10 ms), and while you drag in the warp view never closer than WFX.px on screen. wrpNorm(c) merges what is closer (the start and
   end of the clip always stay; else the marker on a hit stays; else the first). It runs in the existing once-a-second warp check
   (warpSync) and when the warp view opens, so piles in old projects go away by themselves. Quantize (wfxQuantize) works from the
   hits Find hits shows, one hit per grid line. No new timer, loop or canvas. Off switch: UI.wfxX=false (old Quantize, no merging). */
const WFX={ms:.010,px:4,gs:.002,made:0};
/* smallest gap in clip beats; view=true adds the on-screen minimum at the current zoom */
function wfxGap(c,view){const g=WFX.ms*(S&&S.bpm||120)/60;return view&&V.ppb>0?Math.max(g,WFX.px/V.ppb):g}
/* a marker of c is being dragged right now (never merge under the user's hand) */
function wfxBusy(c){return !!(typeof ad==='object'&&ad&&ad.c===c&&(ad.k==='wm'||ad.k==='wgrab'))||!!(typeof WZ==='object'&&WZ.sl&&WZ.c===c)}
/* merge markers that are too close or out of order; pri(q) picks which of two stays (higher wins, ties keep the earlier one). Returns how many went. */
function wrpNorm(c,pri,gap){const w=c&&c.warp;if(!w||!Array.isArray(w.pts)||w.pts.length<3)return 0;const P=w.pts,g=gap!=null?gap:wfxGap(c),n0=P.length,pr=pri||(q=>q.hit?1:0),out=[P[0]];
  for(let i=1;i<n0;i++){const q=P[i],end=i===n0-1;let drop=false;
    while(out.length>1){const t=out[out.length-1];if(q.b-t.b>=g-1e-9&&q.s-t.s>=WFX.gs-1e-9)break;if(end||pr(q)>pr(t)){out.pop();continue}drop=true;break}
    if(!drop&&!end&&out.length===1&&(q.b-out[0].b<g-1e-9||q.s-out[0].s<WFX.gs-1e-9))drop=true;if(!drop)out.push(q)}
  if(out.length===n0)return 0;P.length=0;for(const q of out)P.push(q);return n0-out.length}
/* the hits of a clip as Find hits shows them (the sensitivity slider); found on the page once if the worker has not answered yet */
function wfxHits(c){let O=WRPON.get(c.buf);if(!Array.isArray(O)){const B=BUFS.get(c.buf);if(!B)return null;O=audioOnsets(B.buf);WRPON.set(c.buf,O)}
  if(typeof wzSug==='function'){try{const L=wzSug(c);if(Array.isArray(L))return L}catch(e){}}return O}
/* how strong each hit is (the same score the slider ranks by); all equal when unknown */
function wfxScore(c){const O=WRPON.get(c.buf),v=typeof wzScores==='function'&&Array.isArray(O)?wzScores(c):null;if(!v)return()=>1;const M=new Map();O.forEach((s,i)=>M.set(s,v[i]));return s=>M.get(s)||0}
/* right-click on a marker line: every marker within WFX.px of it goes, so one click always clears what looks like one line */
function wfxDelAt(c,G,i){const P=c.warp.pts,q=P[i];if(!q)return 0;const x=G.x+(q.b-c.off)*V.ppb;let n=0;for(let k=P.length-2;k>0;k--){if(Math.abs(G.x+(P[k].b-c.off)*V.ppb-x)<=WFX.px){P.splice(k,1);n++}}return n}
/* Quantize (Ableton-style): every hit Find hits shows belongs to its nearest grid line; per line only the strongest hit gets a marker and moves
   (at the chosen strength). Hits that are not picked get no marker, so the audio between follows smoothly. Hand-made markers stay where
   they are (one only goes if a moved hit would pass it). Markers from earlier Find hits / Quantize runs that were not picked are dropped. */
function wfxQuantize(c,grid,str){const B=BUFS.get(c.buf);if(!B){toast('This clip has no audio loaded yet.');return}const H=wfxHits(c);if(!H||!H.length){toast(H?'No hits at this sensitivity. Raise it under Find hits.':'No clear hits found in this audio.');return}
  pushUndo();if(!c.warp||!c.warp.on){c.warp={mode:c.warp&&c.warp.mode,mp:c.warp&&c.warp.mp,on:true,pts:(c.warp&&c.warp.pts)||warpDefault(c)};if(!c.warp.mode)delete c.warp.mode;if(!c.warp.mp)delete c.warp.mp}
  const P=c.warp.pts,og=c.start-c.off,E0=P[0],E1=P[P.length-1],lo=c.off-1e-6,hi=c.off+c.len+1e-6,sc=wfxScore(c),best=new Map();
  const wm=!c.warp.mode&&!c.warp.mp&&UI.wrpX!==false;if(wm){c.warp.mode='beats';delete c.warp.am}
  for(const s of H){if(!(s>E0.s+.005&&s<E1.s-.005))continue;const b=warpMap(P,s);if(b<lo||b>hi)continue;const L=Math.round((og+b)/grid),v=sc(s),o=best.get(L),d=Math.abs(og+b-L*grid);if(!o||v>o.v||(v===o.v&&d<o.d))best.set(L,{s,b,v,d})}
  const keep=new Set();let n=0;
  for(const[L,h]of best){let q=null,dd=.03;for(let i=1;i<P.length-1;i++){const e=Math.abs(P[i].s-h.s);if(e<dd&&!keep.has(P[i])){dd=e;q=P[i]}}const b0=q?q.b:h.b;if(!q)q={s:h.s,b:h.b};q.s=h.s;q.hit=1;
    const nb=h.b+(L*grid-og-h.b)*str;if(Math.abs(nb-b0)>1e-4)n++;q.b=nb;keep.add(q)}
  const NP=[E0,...P.slice(1,-1).filter(q=>!q.hit&&!keep.has(q)),...keep,E1].sort((a,b)=>a.s-b.s);
  /* a hand-made marker that a moved hit passed goes; then the one gap rule */
  const out=[NP[0]];for(let i=1;i<NP.length;i++){const q=NP[i];while(out.length>1&&q.b<=out[out.length-1].b&&!keep.has(out[out.length-1]))out.pop();if(q.b<=out[out.length-1].b&&q!==E1)continue;out.push(q)}
  c.warp.pts=out;wrpNorm(c,q=>keep.has(q)?2:q.hit?1:0);changed(false);
  toast('Quantized '+n+' hit'+(n===1?'':'s')+' to '+({1:'1/4',.5:'1/8',.25:'1/16',.125:'1/32'}[grid]||(Math.abs(grid-1/6)<1e-6?'1/16 triplets':Math.abs(grid-1/3)<1e-6?'1/8 triplets':grid))+(str<1?' at '+Math.round(str*100)+'%':'')+' ('+keep.size+' markers, one per grid line, from the hits Find hits shows).'+(wm?' Warp mode set to Beats so every hit stays sharp.':'')+' Undo with ⌘Z.')}
/* a marker just made by a press-drag on the wave that was let go right next to another one is not kept (it would sit on that line) */
addEventListener('pointerup',()=>{if(UI.wfxX===false||typeof ad!=='object'||!ad||ad.k!=='wm'||!ad.wfxN||!ad.c||!ad.c.warp)return;const c=ad.c,P=c.warp.pts,i=ad.pt,q=P[i];if(!q||i<=0||i>=P.length-1)return;
  const gg=wfxGap(c,true)*1.05;if(q.b-P[i-1].b<=gg||P[i+1].b-q.b<=gg){P.splice(i,1);ad.pt=null;if(typeof WZ==='object')WZ.sel.delete(q)}},true);
