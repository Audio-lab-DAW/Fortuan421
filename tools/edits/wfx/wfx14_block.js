/* task WFX stage 14 (Ilja 15 Dec 2026, 23:28): "I can't see any live hit markers showing up when you slide the sensitivity ... And the same for the snap ... if you want 1/16, you should be seeing a grid that's 1/16."
   1. Live hit markers: pressing Find Hit Markers while the clip's hits were still being found (long songs, linked groups) placed nothing and never started
      following, so the slider moved a number only. Now the press always arms following (c.warp.hf), moving the slider arms it too, and the markers are
      placed as soon as the hits arrive (wfxFlush runs when the worker returns them). 2. The faint grid behind the wave follows the Snap choice (1/4 to 1/32,
      1/16 triplets; Song grid = the top bar's snap) and Quantize when that is on; Free and Only hits draw none. When the lines would be closer than 6 px
      every 2nd/4th... line is drawn so a whole song still shows a grid. Off: UI.wfxX=false. */
function wfxArm(c){if(!c||!c.warp||UI.wfxX===false)return;if(!c.warp.on){c.warp.on=true}c.warp.hf=1;WFX.hfs.delete(c.id)}
function wfxLive(){const c=WZ.c;if(!c||!c.warp||!c.warp.hf||!wfxHpOn()||WFX.hfIn)return;if(WFX.hfs.get(c.id)===wzSens(c)&&c.warp.pts.some(q=>q.hf))return;wzHpCount()}
{const _t=toast;toast=function(){if(WFX.tm)return;return _t.apply(this,arguments)}}
{const _a=wzBarAct;wzBarAct=function(id,el){const c=WZ.c,was=wfxHpOn();let r;WFX.tm=id==='hits'&&!!c&&!was&&UI.wfxX!==false&&!wzSug(c);/* the hits are on their way: they are placed when they arrive, no 'try again' toast */try{r=_a.apply(this,arguments)}finally{WFX.tm=0}try{if(id==='hits'&&c&&!was&&wfxHpOn()&&!c.warp.pts.some(q=>q.hf)){wfxArm(c);wfxLive()}}catch(e){console.error('Fortuan warp hits',e)}return r}}
{const _f=wfxFlush;wfxFlush=function(){const r=_f.apply(this,arguments);try{wfxLive()}catch(e){}return r}}
{const _o=wzHpOpen;wzHpOpen=function(c){const r=_o.apply(this,arguments);try{const I=WZ.hp&&WZ.hp.querySelector('input');if(I&&!I.dataset.wfx14){I.dataset.wfx14=1;I.addEventListener('input',()=>{const cc=WZ.c;if(cc&&cc.warp&&!cc.warp.hf){wfxArm(cc);wzHpCount()}},true)}}catch(e){}return r}}
function wfxGridStep(c){const q=c&&c.warp&&c.warp.on&&+c.warp.qg;if(q)return q;const m=UI.wzSnap||'song';if(m==='free'||m==='hits')return 0;const s=wzStep();return s>0?s:0}
{const _d=wzDeco;wzDeco=function(g){try{const c=WZ.c;if(c&&UI.wfxX!==false){let st=wfxGridStep(c);if(st>0){let k=1;while(st*k*V.ppb<6&&k<4096)k*=2;st*=k;const i=wzTrackOf(c);if(i>=0){const G=clipGeom(i,c),xa=Math.max(G.x,WZ.xa,X0),xz=Math.min(G.x+G.w,WZ.xb);
  g.save();const isBar=b=>{const p=barPos(b);return p.inBar<1e-4||p.len-p.inBar<1e-4},on=(b,u)=>Math.abs(b/u-Math.round(b/u))<1e-4;for(let b=Math.ceil((Math.max(c.start,V.x)-1e-6)/st)*st,n=0;n<4000;b+=st,n++){const x=Math.round(X0+(b-V.x)*V.ppb);if(x>xz)break;if(x<xa)continue;g.fillStyle=isBar(b)?'rgba(255,255,255,.3)':on(b,1)?'rgba(255,255,255,.2)':'rgba(255,255,255,.13)';g.fillRect(x,G.y+2,1,G.h-4)}g.restore()}}}}catch(e){}return _d.apply(this,arguments)}}
/* in a linked group the count reads "N of all the group's hits" (it said "88 of 32" before: the open clip's hits only) */
{const _hc=wzHpCount;wzHpCount=function(){const r=_hc.apply(this,arguments);try{const P=WZ.hp,c=WZ.c;if(P&&!P.hidden&&c&&UI.wfxX!==false&&typeof wgOn==='function'&&wgOn()){const M=wgMembers(c),ref=M.find(q=>q.wg.r),src=ref?[ref]:M;let t=0;for(const q of src){const O=WRPON.get(q.buf);if(Array.isArray(O))t+=O.length}const L=wzSug(c),n=P.querySelector('.n');if(L&&n){const s=L.length+' of '+t+' hits';if(n.textContent!==s)n.textContent=s}}}catch(e){}return r}}
/* Ilja 23:38: "The find hit markers only go up and they don't go down" - the markers the slider placed count as moved by hand once the one-marker-per-gap
   rule (wrpNorm) nudged them by a hair, so they were never taken away again. Now a marker counts as hand-moved only when it moved more than 0.03 beat.
   "when you press hit marker again, it should turn it completely off": the second press takes the slider's markers away and stops following.
   "when it's on, it should say hit markers": the button reads "Hit markers · 22%". The slider sits tucked behind the bar, no yellow line.
   "I still cannot see the grid at all": the lines are stronger (subdivisions .13, beats .2, bars .3 white) and drawn over the wave. */
function wfxHitsOff(c){if(!c||!c.warp)return;const P=c.warp.pts,u=UNDO.length;pushUndo();let n=0;for(let i=P.length-2;i>=1;i--){const q=P[i];if(q.hf&&Math.abs(q.b-q.hb)<.03){P.splice(i,1);n++}}for(const q of P){delete q.hf;delete q.hb}c.warp.hf=0;WFX.hfs.delete(c.id);if(!n)while(UNDO.length>u)UNDO.pop();WZ.sel.clear();changed(false);dirty=true}
{const _a=wzBarAct;wzBarAct=function(id,el){const c=WZ.c;if(id==='hits'&&c&&c.warp&&UI.wfxX!==false&&wfxHpOn()){try{wfxHitsOff(c)}catch(e){console.error('Fortuan warp hits off',e)}}return _a.apply(this,arguments)}}
wfxHitsLabel=function(c){return 'Hit markers · '+Math.round(wzSens(c)*100)+'%'};
{const st=document.createElement('style');st.textContent='#wzHits.wfxHang,#wfxQA{z-index:29!important;margin-top:-14px;padding-top:18px!important;border-top-color:rgba(255,255,255,.12)!important}';document.head.appendChild(st)}
