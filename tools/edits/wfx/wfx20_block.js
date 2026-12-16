/* task WFX stage 20 (Ilja 16 Dec 2026, 00:58): "Hit markers still only go up and not down ... 2 hit markers selected, it only should show 2 ... 106 ... it
   should be 106." Cause: in a linked group the open clip's markers are rebuilt from the group after each step (new point objects), so the per-point flag that
   said "placed by the slider" was lost and those markers were never taken away again. Now the clip remembers WHERE the slider put its markers
   (c.warp.hfb, beats in the clip), which survives the rebuild: every step removes the markers still standing on one of those places and puts the
   markers of the current Sensitivity back. A marker you dragged away from its place is yours and stays. Off: UI.wfxX=false. */
function wfxOnHfb(c,b){const A=c.warp.hfb;if(!Array.isArray(A)||!A.length)return false;let lo=0,hi=A.length-1;while(lo<hi){const m=(lo+hi)>>1;if(A[m]<b)lo=m+1;else hi=m}for(const k of [lo-1,lo,lo+1])if(k>=0&&k<A.length&&Math.abs(A[k]-b)<.03)return true;return false}
function wfxDropAuto(c){const P=c.warp.pts;let n=0;for(let i=P.length-2;i>=1;i--){const q=P[i];if((q.hf&&q.hb!=null&&Math.abs(q.b-q.hb)<.03)||wfxOnHfb(c,q.b)){P.splice(i,1);n++}}return n}
wfxMarkNew=function(c,before){const A=[];for(const q of c.warp.pts)if(!before.has(q)&&q.hit){q.hf=1;q.hb=q.b;A.push(q.b)}c.warp.hf=1;const o=Array.isArray(c.warp.hfb)?c.warp.hfb.filter(b=>c.warp.pts.some(q=>Math.abs(q.b-b)<.03)):[];c.warp.hfb=[...o,...A].sort((a,b)=>a-b);WFX.hfs.set(c.id,wzSens(c))};
wfxFollow=function(c){if(UI.wfxX===false||!c||!c.warp||!c.warp.on||!c.warp.hf)return;const hs=wzSens(c);if(WFX.hfs.get(c.id)===hs)return;const L=wzSug(c);if(!L)return;
  const now=performance.now();if(now-(WFX.hfT||0)>900)pushUndo();WFX.hfT=now;WFX.hfs.set(c.id,hs);wfxDropAuto(c);c.warp.hfb=[];
  const P=c.warp.pts,before=new Set(P),u=UNDO.length;wzAddHits(c,L);while(UNDO.length>u)UNDO.pop();wfxMarkNew(c,before);WZ.sel.clear();changed(false);dirty=true};
wfxHitsOff=function(c){if(!c||!c.warp)return;const u=UNDO.length;pushUndo();const n=wfxDropAuto(c);for(const q of c.warp.pts){delete q.hf;delete q.hb}c.warp.hf=0;c.warp.hfb=[];WFX.hfs.delete(c.id);if(!n)while(UNDO.length>u)UNDO.pop();WZ.sel.clear();changed(false);dirty=true};
/* Ilja 16 Dec 00:00: "keep the drop-down menu and the warp at the same size when you're sliding qualities ... there should be 3 ticks, fast, normal, and high
   ... You should be able to click it and it goes automatically ... like a 3-part knob ... Do any of the others have different qualities ... just add it".
   The Mode menu has one fixed width. Under the mode in use sits a 3-step selector (three ticks on a line, a label under each, click to jump):
   Complex = Quality Fast | Normal | High; Tones = Grain Small | Normal | Large; Texture = Grain 40 | 60 | 120 ms; Smooth = Grain 12 | 23 | 46 ms;
   Beats = Slices Hits | 1/8 | 1/4. Re-Pitch has none. Picking a mode keeps the menu open so its row shows. */
const WFXSEG={cx:{h:'Quality',k:'q',o:[['l','Fast','Fastest render, a little softer. Good while you work.'],['','Normal','The default: clean for most material.'],['h','High','Heaviest: keeps every attack and a busy bass line punchy when slowed down.']]},
  ton:{h:'Grain',k:'tg',o:[[.6,'Small','Shorter grains: tighter for fast notes.'],['','Normal','One grain about four periods of the pitch.'],[1.6,'Large','Longer grains: smoother for long, low notes.']]},
  tex:{h:'Grain',k:'tg',o:[[40,'40 ms','Small grains: keeps more movement.'],['','60 ms','The default grain.'],[120,'120 ms','Big grains: smoother, more washed.']]},
  '':{h:'Grain',k:'tg',o:[[12,'12 ms','Small: pitched material stays clearer.'],['','23 ms','The default grain.'],[46,'46 ms','Large: smoother, a little blurred.']]},
  beats:{h:'Slices',k:'bp',o:[['','Hits','Cut at every hit.'],[.5,'1/8','Cut on the 1/8 grid.'],[1,'1/4','Cut on the 1/4 grid.']]}};
function wfxSegRow(c,m){const S=WFXSEG[m];if(!S)return null;const w=c.warp||{},cur=String(w[S.k]==null?'':w[S.k]),d=document.createElement('div');d.className='wfxSeg';
  d.innerHTML='<div class="h">'+S.h+'</div><div class="r">'+S.o.map(([v,n],i)=>'<button type="button" data-i="'+i+'"><i></i><span>'+n+'</span></button>').join('')+'</div>';
  const paint=()=>{const now=String((c.warp||{})[S.k]==null?'':(c.warp||{})[S.k]);d.querySelectorAll('button').forEach((b,i)=>b.classList.toggle('on',String(S.o[i][0])===now))};paint();
  const tip=i=>{const f=ctxm.querySelector('.wfxFoot');if(f)f.textContent=S.o[i][2]};
  d.addEventListener('pointerdown',e=>e.stopPropagation());d.addEventListener('pointerover',e=>{const b=e.target.closest('button');if(b)tip(+b.dataset.i)});
  d.addEventListener('click',e=>{e.stopPropagation();const b=e.target.closest('button');if(!b)return;const v=S.o[+b.dataset.i][0];if(String(v)===String((c.warp||{})[S.k]==null?'':(c.warp||{})[S.k]))return;
    if(m==='cx')wseSetMode(c,'cx',v);else wfxSet(c,S.k,v);paint();tip(+b.dataset.i);WZ.bk='';try{wzBarPaint()}catch(er){}});return d}
{const _m=wfxModeMenu;wfxModeMenu=function(c,el){const r=_m.apply(this,arguments);if(UI.wfxX===false)return r;try{ctxm.classList.add('wfxMM');ctxm.querySelectorAll('.wfxQS').forEach(x=>x.remove());const w=c.warp||{},m=w.mode||'';
  for(let i=0;i<MENU.length;i++){const it=MENU[i];if(!it||typeof it!=='object'||!it.wfxTip)continue;const row=WFXM.find(z=>z[1]===it.label);if(!row)continue;
    if(it.label!=='Complex'){const a=it.act;it.act=()=>{a();const b=WZ.bar&&WZ.bar.querySelector('[data-wz="wfm"]');if(WZ.c===c&&b)wfxModeMenu(c,b)}}
    if(w.on&&row[0]===m){const btn=ctxm.querySelector('button[data-i="'+i+'"]'),s=wfxSegRow(c,m);if(btn&&s)btn.after(s)}}
}catch(e){console.error('Fortuan warp mode row',e)}return r}}
{const _om=openMenu;openMenu=function(){try{ctxm.classList.remove('wfxMM')}catch(e){}return _om.apply(this,arguments)}}
{const st=document.createElement('style');st.textContent='html body #ctxm#ctxm.wfxMM:not(#_a):not(#_b){width:250px!important;min-width:250px!important;max-width:250px!important;box-sizing:border-box!important}#ctxm.wfxMM .wfxFoot{max-width:none;min-height:30px}#ctxm .wfxSeg{margin:0 8px 6px 26px;padding:5px 6px 4px;border-radius:8px;background:rgba(255,255,255,.05);font:500 11px Inter,Arial,sans-serif;color:#cfd6e6}#ctxm .wfxSeg .h{color:#8d97ad;font-size:10px;margin:0 0 2px 2px}#ctxm .wfxSeg .r{display:flex;position:relative}#ctxm .wfxSeg .r::before{content:"";position:absolute;left:16.6%;right:16.6%;top:7px;height:1px;background:rgba(255,255,255,.22)}#ctxm .wfxSeg button{all:unset;flex:1;display:flex;flex-direction:column;align-items:center;gap:3px;cursor:pointer;position:relative;padding:1px 0;color:#9aa3b5}#ctxm .wfxSeg button i{width:9px;height:9px;border-radius:50%;background:#2a2f3d;border:1px solid rgba(255,255,255,.35);margin-top:2px}#ctxm .wfxSeg button span{font-size:10.5px}#ctxm .wfxSeg button:hover{color:#fff}#ctxm .wfxSeg button,#ctxm .wfxSeg button.on,#ctxm .wfxSeg button:hover{background:none!important}#ctxm .wfxSeg button.on{color:#ffe39a}#ctxm .wfxSeg button.on i{background:#ffd35a;border-color:#ffd35a}';document.head.appendChild(st)}
/* Ilja 16 Dec 00:01: "the color of the grid is very similar to the color of the hit markers ... The grid should be a little bit more transparent, and the hit
   markers ... clearly differential from the grid." The grid is a cool, dimmer blue-grey; the warp markers at rest are warm amber (picked ones stay white). */
WFX.gridCol=['rgba(160,190,255,.07)','rgba(160,190,255,.12)','rgba(160,190,255,.2)'];
{const _d=wzDeco;wzDeco=function(g){const r=_d.apply(this,arguments);try{const c=WZ.c;if(UI.wfxX===false||!c||!c.warp||!c.warp.on)return r;const i=wzTrackOf(c);if(i<0)return r;const G=clipGeom(i,c),P=c.warp.pts,og=c.start-c.off,xa=Math.max(G.x,WZ.xa,X0),xz=Math.min(G.x+G.w,WZ.xb);
  g.save();g.fillStyle='rgba(255,178,64,.85)';for(let k=1;k<P.length-1;k++){const q=P[k];if(WZ.sel.has(q)||(ad&&ad.c===c&&ad.pt===k))continue;const x=Math.round(X0+(og+q.b-V.x)*V.ppb);if(x<xa||x>xz)continue;g.fillRect(x,G.y+14,1,G.h-16)}g.restore()}catch(e){}return r}}
