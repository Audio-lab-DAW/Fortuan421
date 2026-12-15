/* task WFX stage 13 (Ilja 15 Dec 2026, 23:14-23:16): Quantize is a setting of the clip, like Ableton's: Off or a grid (1/4 ... 1/32,
   triplets) and an Amount slider that moves the markers live. Off puts the markers back where they were. The grid shows as faint
   hairlines behind the markers. The hit ticks on the bottom edge are gone (UI.wfxTicks=true brings them back).
   c.warp.qg grid in beats (0 = off), qa amount 0..1, qo the markers before quantizing (JSON), qk the markers after it (a hand edit
   since then makes the next quantize start from the edited markers). */
const WFXG=[[0,'Off','The markers stay where you put them.'],[1,'1/4','Every hit to the nearest beat.'],[.5,'1/8','To the nearest eighth note.'],[.25,'1/16','To the nearest sixteenth note.'],[.125,'1/32','To the nearest thirty-second note.'],[2/3,'1/4T','Quarter-note triplets.'],[1/3,'1/8T','Eighth-note triplets.'],[1/6,'1/16T','Sixteenth-note triplets.']];
function wfxQName(g){const r=WFXG.find(z=>Math.abs(z[0]-(g||0))<1e-9);return r?r[1]:'Off'}
function wfxQApply(c){const w=c&&c.warp;if(!w||UI.wfxX===false)return;const g=+w.qg||0;
  if(!g){if(w.qo){try{w.pts=JSON.parse(w.qo)}catch(e){}}delete w.qo;delete w.qk;changed(false);dirty=true;return}
  const now=JSON.stringify(w.pts);if(!w.qo||now!==w.qk)w.qo=now;try{w.pts=JSON.parse(w.qo)}catch(e){}
  const u=UNDO.length,_t=toast;toast=function(){};try{wfxQuantize(c,g,w.qa!=null?+w.qa:1)}finally{toast=_t;while(UNDO.length>u)UNDO.pop()}
  w.qk=JSON.stringify(w.pts);changed(false);dirty=true}
function wfxQMenu(c,el){const w=c.warp||{},[x,y]=wfxMenuAt(el),cur=+w.qg||0;
  wfxFootMenu(x,y,WFXG.map(([g,n,t])=>({label:n,check:Math.abs(cur-g)<1e-9,wfxTip:t,act:()=>{if(!c.warp)return;pushUndo();if(g)c.warp.qg=g;else delete c.warp.qg;wfxQApply(c);WZ.bk='';wzBarPaint();if(g)wfxQAOpen();else wfxQAClose()}})))}
/* the Amount slider hangs under the Quantize button while quantize is on */
function wfxQAOpen(){let P=WFX.qa;if(!P||!P.isConnected){P=document.createElement('div');P.id='wfxQA';P.innerHTML='<b>Amount</b><input type="range" min="0" max="100" step="1" aria-label="Quantize amount"><span class="n"></span><button type="button" data-a="x" aria-label="Close">✕</button>';
    P.addEventListener('pointerdown',e=>{e.stopPropagation();if(e.target.tagName==='INPUT')pushUndo()});const I=P.querySelector('input');
    I.addEventListener('input',()=>{const c=WZ.c;if(!c||!c.warp)return;const v=+I.value/100;if(v>=1)delete c.warp.qa;else c.warp.qa=v;P.querySelector('.n').textContent=I.value+' %';wfxQApply(c);WZ.bk='';wzBarPaint()});
    P.addEventListener('click',e=>{if(e.target.closest('[data-a="x"]'))wfxQAClose()});arr.after(P);WFX.qa=P}
  const c=WZ.c,v=Math.round(((c&&c.warp&&c.warp.qa!=null)?+c.warp.qa:1)*100);P.querySelector('input').value=v;P.querySelector('.n').textContent=v+' %';P.hidden=false;try{wzBarPlace()}catch(e){}}
function wfxQAClose(){if(WFX.qa)WFX.qa.hidden=true}
{const _bp=wzBarPlace;wzBarPlace=function(){const r=_bp.apply(this,arguments);try{const b=WZ.bar,P=WFX.qa,h=b&&b.querySelector('[data-wz="q"]');if(!P||P.hidden)return r;if(!h||b.hidden||!WZ.on){P.hidden=true;return r}
  let ox=0,e=h;while(e&&e!==b){ox+=e.offsetLeft;e=e.offsetParent}const x=(parseFloat(b.style.left)||0)+ox,y=(parseFloat(b.style.top)||0)+b.offsetHeight-1,k=Math.round(x)+'|'+Math.round(y);if(P.dataset.k!==k){P.dataset.k=k;P.style.left=x+'px';P.style.top=y+'px'}}catch(e){}return r}}
{const _lv=wzLeave;wzLeave=function(){wfxQAClose();return _lv.apply(this,arguments)}}
{const _p=wzBarPaint;wzBarPaint=function(){const r=_p.apply(this,arguments);try{const b=WZ.bar,c=WZ.c;if(!b||!c||UI.wfxX===false)return r;const q=b.querySelector('[data-wz="q"]');if(q){const w=c.warp||{},g=+w.qg||0,a=w.qa!=null?Math.round(w.qa*100):100;
  const t='Quantize: '+wfxQName(g)+(g&&a<100?' · '+a+'%':'')+' ▾';if(q.textContent!==t)q.textContent=t;q.title='Pull the markers onto a grid; Off puts them back'}}catch(e){}return r}}
{const _a=wzBarAct;wzBarAct=function(id,el){const c=WZ.c;if(id==='q'&&c&&UI.wfxX!==false){if(c.warp&&!c.warp.on)wfxToB('quantize');wfxQMenu(c,el);return}return _a.apply(this,arguments)}}
/* the quantize grid, faint, in the clip while quantize is on */
{const _d=wzDeco;wzDeco=function(g){try{const c=WZ.c,gq=c&&c.warp&&c.warp.on&&+c.warp.qg;if(gq&&UI.wfxX!==false&&gq*V.ppb>=4){const i=wzTrackOf(c);if(i>=0){const G=clipGeom(i,c),xa=Math.max(G.x,WZ.xa,X0),xz=Math.min(G.x+G.w,WZ.xb);
  g.save();g.fillStyle='rgba(255,255,255,.07)';for(let b=Math.ceil((Math.max(c.start,V.x)-1e-6)/gq)*gq,n=0;n<4000;b+=gq,n++){const x=Math.round(X0+(b-V.x)*V.ppb);if(x>xz)break;if(x>=xa)g.fillRect(x,G.y+2,1,G.h-4)}g.restore()}}}catch(e){}return _d.apply(this,arguments)}}
{const st=document.createElement('style');st.textContent='#wfxQA{position:absolute;z-index:31;display:flex;align-items:center;gap:8px;padding:6px 10px;border-radius:0 0 12px 12px;background:rgba(26,31,48,.96);border:1px solid rgba(255,255,255,.12);border-top-color:rgba(255,211,90,.45);font:500 11.5px Inter,Arial,sans-serif;color:#cfd6e6}#wfxQA[hidden]{display:none}#wfxQA input{width:150px;accent-color:#ffd35a}#wfxQA .n{color:#ffe39a;min-width:38px}#wfxQA button{all:unset;cursor:pointer;padding:3px 8px;border-radius:11px;background:rgba(255,255,255,.06)}body.fxmin #wfxQA{display:none}';document.head.appendChild(st)}
