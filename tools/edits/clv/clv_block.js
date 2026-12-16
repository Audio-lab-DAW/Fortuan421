/* vVERSION (task CLV, Ilja 15 Dec 2026): Clip view and arrangement-only view. Plan and research: docs/clips/clip-view-plan.md.
   A small switch on the transport bar picks the view: Arrangement (the song only: no loop dock, no clip dock), Both (the arrangement
   with the loop dock, as before) or Clips (a full clip grid in place of the arrangement, like Ableton's Session view: tracks are columns,
   scenes are rows). Tab toggles Clips and the last arrangement view. The grid shows the clip launcher's slots (S.ses, task FT-F8), so docked
   loops, Push and Launchpad pads and the grid are the same clips. Playing from the Clips view plays only clips (task CVP's clip-only play):
   tracks without a launched clip stay silent. The grid is one canvas, redrawn on a change; while clips play, only the playing cells are
   redrawn, at most 30 times a second, and only while the Clips view is open. The arrangement is not drawn while the grid covers it.
   Off switch: UI.clvX=false (no switch, old arrangement). window.CLV_HOOKS: view, setView, draw, state. */
const CLV={el:null,cv:null,g:null,bar:null,sw:null,w:0,h:0,dpr:1,sx:0,sy:0,sel:null,raf:0,lt:0,R:[],P:[],drag:null,ret:'both',tip:0};
const CLV_K={CW:112,HR:30,RH:32,SW:132,SR:34,PAD:3};
function clvOn(){return UI.clvX!==false}
function clvView(){if(!clvOn())return'both';const v=UI.clvV;return v==='arr'||v==='clips'?v:'both'}
/* task CVD (Ilja 16 Dec): Clips only is the loop dock itself, stretched over the whole arrangement area (the same clips at their own
   lengths, one row per track, scenes stacked in the row), not a separate grid. The old grid stays behind UI.clvGrid=true. */
function clvGridOn(){return UI.clvGrid===true}
function clvDockOnly(){return clvView()==='clips'&&!clvGridOn()&&odkOn()}
function clvOpen(){return clvView()==='clips'&&clvGridOn()&&!!CLV.el}
function clvSetView(v){if(!clvOn())return false;v=v==='arr'||v==='clips'?v:'both';const o=clvView();if(v===o){clvSwPaint();return true}
  if(v!=='clips')CLV.ret=v;UI.clvV=v;try{saveUI()}catch(e){}
  if(v==='arr'&&typeof FTL8B==='object'&&FTL8B.st.size){/* the song only: tracks playing a loop go back to the song at the next launch point */try{ftF8bBack()}catch(e){}}
  clvApply();try{clampV()}catch(e){}dirty=true;return true}
function clvApply(){const m=document.getElementById('main');if(!m)return;const on=clvOpen()||(clvView()==='clips'&&clvGridOn());
  if(on){clvBuild();CLV.el.hidden=false;m.classList.add('clvOn');clvInset();CLV.w=0;clvDraw();clvRun()}else if(CLV.el){CLV.el.hidden=true;m.classList.remove('clvOn')}
  const dk=clvDockOnly();if(dk&&!CLV.vs)CLV.vs={x:V.x,ppb:V.ppb};else if(!dk&&CLV.vs){V.x=CLV.vs.x;V.ppb=CLV.vs.ppb;CLV.vs=null}
  document.body.classList.toggle('clvDock',dk);document.body.classList.toggle('clvArr',clvView()==='arr');clvSwPaint();dirty=true}
/* Clips only: the view is held so the loop dock (and the clip dock left of it) fills the arrangement area and the song starts at its right edge */
function clvDockFit(){if(!(arrW>0))return;const L=odkLeft();if(!(L>0))return;V.ppb=arrW/L;V.x=-L}
{const _c=clampV;clampV=function(){const r=_c.apply(this,arguments);if(clvDockOnly())clvDockFit();return r}}
/* task VTG (Ilja 16 Dec 2026): the view switch is two toggles like Bitwig's, Clip (left) and Arrangement (right), at the top of the track
   header column, left of the song start, in their own band under the ruler and the marker strip. Either one or both can be on, never none:
   Clip only = 'clips', Arrangement only = 'arr', both = 'both' (UI.clvV keeps the same three values, so saved state needs no change).
   The marker strip button (#bSecs) sits right above the toggles: in the marker strip's own row when the strip is shown, otherwise in the
   Tracks row. Nothing here runs per frame: the band is placed only when the arrangement's top (AY) changes (CLV_HOOKS.pos). */
const CLV_TG={band:22,bh:16,bw:28};
window.CLVB=clvOn()?CLV_TG.band:0;
function clvTgSet(k){if(!clvOn())return false;const v=clvView();let c=v!=='arr',a=v!=='clips';if(k==='clip')c=!c;else if(k==='arr')a=!a;else return false;
  if(!c&&!a){/* both off is not allowed: the last lit toggle stays on */clvSwPaint();const b=CLV.sw&&CLV.sw.querySelector(`[data-t="${k}"]`);if(b){b.classList.remove('nope');void b.offsetWidth;b.classList.add('nope')}return false}
  return clvSetView(c&&a?'both':c?'clips':'arr')}
function clvSwBuild(){if(CLV.sw||!clvOn())return;const m=document.getElementById('main');if(!m)return;
  const st=document.createElement('style');st.textContent=`
#clvTg{position:absolute;left:8px;top:0;z-index:13;display:flex;gap:3px;height:${CLV_TG.bh}px;pointer-events:auto}
body.tr-right #clvTg{left:auto;right:8px}
#clvTg button{width:${CLV_TG.bw}px;height:${CLV_TG.bh}px;min-height:0;padding:0;margin:0;display:grid;place-items:center;border-radius:4px;border:1px solid rgba(255,255,255,.1);background:rgba(255,255,255,.04);color:#7d8190;cursor:pointer;line-height:0}
#clvTg button:hover{color:#d6d9e2;background:rgba(255,255,255,.09)}
#clvTg button.on{color:var(--tm-accent,#5b9bff);border-color:rgba(91,155,255,.38);background:rgba(91,155,255,.12)}
#clvTg button.on:hover{color:#8fbcff}
#clvTg svg{width:16px;height:12px;display:block}
#clvTg button.nope{animation:clvNope .22s ease-out}
@keyframes clvNope{0%,100%{transform:none}30%{transform:translateX(-2px)}65%{transform:translateX(2px)}}
#main.clvOn>#clvTg{top:8px!important}
#main.clvOn #clvw .clvB{padding-left:${2*CLV_TG.bw+22}px}
body.tr-right #main.clvOn #clvw .clvB{padding-left:10px;padding-right:${2*CLV_TG.bw+22}px}
#main>#bSecs{position:absolute;left:8px;top:0;margin:0;height:16px;width:22px;min-height:0;padding:0;display:flex;align-items:center;justify-content:center;border-radius:3px;border:1px solid rgba(255,255,255,.08);background:rgba(255,255,255,.04);color:#a9aebb;pointer-events:auto;cursor:pointer;z-index:6}
#main>#bSecs svg{width:12px;height:12px}
#main>#bSecs:hover,#main>#bSecs:focus-visible{color:#e4e8f1;background:rgba(255,255,255,.1)}
#main>#bSecs.on{color:#e8f1ff;border-color:rgba(255,255,255,.22);background:rgba(255,255,255,.08)}
body.tr-right #main>#bSecs{left:auto;right:8px}
#main.clvOn>#bSecs{visibility:hidden}
#hdrcol .cap{padding-left:${2*CLV_TG.bw+19}px!important}
body.tr-right #hdrcol .cap{padding-left:10px!important;padding-right:${2*CLV_TG.bw+19}px!important}
#hdrcol .cap #bColl{right:6px!important}#hdrcol .cap #bHcz{right:32px}
body.tr-right #hdrcol .cap #bColl{right:auto!important;left:6px!important}body.tr-right #hdrcol .cap #bHcz{right:auto;left:32px}
${clvCollCss()}`;document.head.appendChild(st);
  const d=document.createElement('div');d.id='clvTg';d.className='clvSw';d.setAttribute('role','group');d.setAttribute('aria-label','View');
  const I={clip:'<g fill="currentColor"><rect x="1" y="1" width="4" height="4" rx="1"/><rect x="6" y="1" width="4" height="4" rx="1"/><rect x="11" y="1" width="4" height="4" rx="1"/><rect x="1" y="7" width="4" height="4" rx="1"/><rect x="6" y="7" width="4" height="4" rx="1"/><rect x="11" y="7" width="4" height="4" rx="1"/></g>',
    arr:'<g fill="currentColor"><rect x="1" y="1.5" width="14" height="3.6" rx="1.4"/><rect x="1" y="6.9" width="14" height="3.6" rx="1.4"/></g>'};
  const T={clip:'Clips: the clip launcher (loop dock). Turn on with Arrangement for both side by side, or alone for clips only. Tab switches.',arr:'Arrangement: the song timeline. Turn on with Clips for both side by side, or alone for the song only.'};
  d.innerHTML=['clip','arr'].map(k=>`<button type="button" data-t="${k}" aria-pressed="false" title="${T[k]}" aria-label="${k==='clip'?'Clips':'Arrangement'}"><svg viewBox="0 0 16 12" aria-hidden="true">${I[k]}</svg></button>`).join('');
  d.addEventListener('click',e=>{const b=e.target.closest('[data-t]');if(b){e.stopPropagation();clvTgSet(b.dataset.t)}});
  d.addEventListener('pointerdown',e=>e.stopPropagation());
  m.appendChild(d);CLV.sw=d;clvCapWord();clvSecMove();clvSwPaint();clvPos()}
function clvSwPaint(){const d=CLV.sw;if(!d)return;const v=clvView(),L={clip:v!=='arr',arr:v!=='clips'};for(const b of d.querySelectorAll('[data-t]')){const on=L[b.dataset.t];if(b.classList.contains('on')!==on){b.classList.toggle('on',on);b.setAttribute('aria-pressed',String(on))}}}
/* the marker strip button moves out of the Tracks row into #main, right above the toggles */
function clvSecMove(){const m=document.getElementById('main'),b=document.getElementById('bSecs');if(!m||!b||b.parentNode===m)return;m.appendChild(b);clvPos()}
/* place the band: the toggles sit in the CLVB rows right above the first track; the marker strip button sits in the row above them */
function clvPos(ay){if(!CLV.sw)return;if(ay==null)ay=(typeof AY==='number'?AY:0)-(typeof TY==='number'?TY:0);const top=(typeof TY==='number'?TY:0)+ay-CLV_TG.bh-1;/* level with the Tracks row (18 px, right above the first track) */
  const k=top+'|'+SECH;if(CLV.posK===k)return;CLV.posK=k;CLV.sw.style.top=top+'px';
  const b=document.getElementById('bSecs');if(b&&b.parentNode!==document.getElementById('main'))clvSecMove();
  if(b){const ty=(typeof TY==='number'?TY:0),y=SECH?ty+RUL+((SECH-16)>>1):ty+((RUL-16)>>1);b.style.top=y+'px'}}
/* the "Tracks" word leaves the Tracks row: the toggles take its place */
function clvCapWord(){const c=document.querySelector('#hdrcol .cap');if(!c)return;for(const n of c.childNodes)if(n.nodeType===3&&/Tracks/.test(n.textContent))n.textContent=''}
/* Collapse every track (Ilja 16 Dec): one clean row per track, the name and M / S / arm always whole; no track icon or picture.
   It is keyed to the 'nano' height class (V.th < 21) so any very thin height looks the same; sizes shrink with --th below 20 px. */
function clvCollCss(){const N='html body '+'#hdrin'.repeat(9)+'.nano .hdr.hdr';return `
${N} .tc svg,${N} .tc b{display:none!important}
${N} .tc svg{display:none!important}
${N} .zm{padding:0!important;margin:0!important;position:absolute!important;left:18px!important;right:0!important;top:0!important;height:var(--th,20px)!important;overflow:hidden!important}
${N} .zw{display:flex!important;flex-wrap:nowrap!important;align-items:center!important;gap:3px!important;height:100%!important;max-height:none!important;padding:0 4px 0 2px!important;grid-template-columns:none!important;grid-template-rows:none!important}
${N} .zw>*{display:none!important}
${N} .zw>.zr1{display:flex!important;order:1;flex:1 1 auto!important;min-width:0!important;width:auto!important;height:auto!important;align-items:center!important;overflow:hidden!important;padding:0!important;margin:0!important;grid-area:auto!important}
${N} .zw>.zr1>*:not(.nm){display:none!important}
${N} .nm{display:block!important;font-size:min(11px,calc(var(--th,20px) - 6px))!important;line-height:normal!important;white-space:nowrap!important;overflow:hidden!important;text-overflow:ellipsis!important;padding:0 2px!important;margin:0!important;max-width:100%!important}
${N} .zw>.m,${N} .zw>.s,${N} .zw>.arm{display:grid!important;place-items:center;order:2;flex:0 0 18px!important;width:18px!important;min-width:0!important;height:min(14px,calc(var(--th,20px) - 5px))!important;max-height:none!important;min-height:0!important;padding:0!important;margin:0!important;font-size:min(10px,calc(var(--th,20px) - 9px))!important;line-height:1!important;grid-area:auto!important}
${N} .zw>.s{order:3}${N} .zw>.arm{order:4}
${N} .zw>.m,${N} .zw>.s,${N} .zw>.arm,${N} .zw>.vm,${N} .zw>.zr1{align-self:center!important;position:static!important;transform:none!important;top:auto!important}
${N} .zw>.vm{display:flex!important;order:5;flex:0 0 9px!important;width:9px!important;height:min(14px,calc(var(--th,20px) - 5px))!important;padding:0!important;margin:0 0 0 1px!important;grid-area:auto!important}
${N} .ms,${N} .pic{display:none!important}`}
/* the grid */
function clvBuild(){if(CLV.el)return CLV.el;const st=document.createElement('style');st.textContent=`
#clvw{position:absolute;inset:0;z-index:12;display:flex;flex-direction:column;background:var(--tm-bg,#0e0e11);color:var(--tm-ink,#ececf1);font:400 12px Inter,system-ui,sans-serif}
#clvw[hidden]{display:none!important}#main.clvOn>#arr,#main.clvOn>#hdrcol{visibility:hidden}
#clvw .clvB{display:flex;align-items:center;gap:6px;padding:5px 10px;min-height:34px;border-bottom:1px solid var(--tm-line,rgba(255,255,255,.08))}
#clvw .clvB b{font-weight:600;font-size:12px;margin-right:6px;color:var(--tm-mut,#9f9fab)}#clvw .clvB .sp{flex:1}
#clvw button.bt{min-height:24px;padding:0 9px;font:500 12px Inter,system-ui,sans-serif;border-radius:6px;border:1px solid var(--tm-line,rgba(255,255,255,.14));background:transparent;color:inherit;cursor:pointer}
#clvw button.bt.lit{background:#d9822b;border-color:transparent;color:#160c02}
#clvw label{display:flex;align-items:center;gap:5px;color:var(--tm-mut,#9f9fab)}#clvw select{font:inherit;color:inherit;background:var(--tm-panel2,rgba(255,255,255,.05));border:1px solid var(--tm-line,rgba(255,255,255,.14));border-radius:6px;min-height:24px}
#clvw canvas{flex:1;min-height:0;width:100%;display:block;touch-action:none}
.clvSw button.on{color:var(--tm-accent,#5b9bff)!important}
body.fxmin #clvw .clvB{border-bottom-color:rgba(255,255,255,.1)}`;document.head.appendChild(st);
  const el=document.createElement('div');el.id='clvw';el.hidden=true;el.tabIndex=-1;el.setAttribute('role','region');el.setAttribute('aria-label','Clip view');
  el.innerHTML=`<div class="clvB"><b>Clips</b><label title="Launch quantise: launched clips, scenes and stops wait for the next point">Launch <select data-c="q" aria-label="Launch quantise">${FTF8B_Q.map(o=>`<option value="${o[0]}">${o[1]}</option>`).join('')}</select></label>
<button class="bt" data-c="stop" title="Stop every playing clip at the next launch point">Stop all</button><button class="bt" data-c="back" title="Lit while some tracks play clips instead of the song: hands every track back to the song">Back to arrangement</button><span class="sp"></span>
<button class="bt" data-c="secs" title="One new scene per section of the song, with its clips">Scenes from sections</button><button class="bt" data-c="cap" title="A new scene from the selected range or clips in the arrangement">Capture</button><button class="bt" data-c="add" title="A new empty scene (row)">New scene</button></div><canvas aria-label="Clip grid"></canvas>`;
  const m=document.getElementById('main');m.appendChild(el);CLV.el=el;CLV.bar=el.querySelector('.clvB');CLV.cv=el.querySelector('canvas');CLV.g=CLV.cv.getContext('2d');
  const A={stop:()=>{ftF8bStopAll();clvSoon()},back:()=>{ftF8bBack();clvSoon()},secs:ftF8FromSections,cap:()=>{const r=ftF8Capture();if(r)clvSoon()},add:()=>{ftF8AddScene();clvSoon()}};
  CLV.bar.addEventListener('click',e=>{const b=e.target.closest('[data-c]');if(b&&A[b.dataset.c])A[b.dataset.c]()});
  CLV.bar.querySelector('select').addEventListener('change',e=>{ftF8bSetQ(e.target.value);clvSoon()});
  const cv=CLV.cv;
  cv.addEventListener('pointerdown',clvDown);cv.addEventListener('pointermove',clvMove);cv.addEventListener('pointerup',clvUp);cv.addEventListener('pointercancel',()=>{CLV.drag=null;clvRelease();clvSoon()});
  cv.addEventListener('dblclick',clvDbl);cv.addEventListener('contextmenu',clvCtx);cv.addEventListener('wheel',clvWheel,{passive:false});
  el.addEventListener('keydown',clvKey);el.addEventListener('keyup',e=>{if(e.key==='Enter'&&CLV.gate)clvRelease()});
  addEventListener('resize',()=>{if(clvOpen()){CLV.w=0;clvSoon()}});
  return el}
function clvTheme(){const b=TH.bg||'#0e0e11',m=/(\d+)%\)?\s*$/.exec(String(TH.lane1||''));let light=false;try{const c=String(b);if(c[0]==='#'&&c.length>=7){const n=parseInt(c.slice(1,7),16);light=((n>>16&255)+(n>>8&255)+(n&255))/3>140}else{const k=/hsl\([^,]+,[^,]+,\s*(\d+)/.exec(c)||/(\d+)\s*%\s*\)/.exec(c);light=!!k&&+k[1]>55}}catch(e){}
  return{bg:b,lane:TH.lane1||'#17171c',sep:TH.sep||'#08080a',ink:light?'#16161a':'#e8e8ee',mut:light?'#5a5a66':'#8d8d99',slot:light?'rgba(0,0,0,.07)':'rgba(255,255,255,.035)',line:light?'rgba(0,0,0,.14)':'rgba(255,255,255,.09)',go:'#4fd17a',acc:'#5b9bff',warn:'#d9822b',light}}
function clvFit(){const cv=CLV.cv;if(!cv)return false;const w=cv.clientWidth|0,h=cv.clientHeight|0,d=(window.devicePixelRatio||1);if(w===CLV.w&&h===CLV.h&&d===CLV.dpr)return false;
  CLV.w=w;CLV.h=h;CLV.dpr=d;cv.width=Math.max(1,Math.round(w*d));cv.height=Math.max(1,Math.round(h*d));CLV.font='';return true}
function clvCols(){return ftF8Tracks()}
function clvGeom(){const T=clvCols(),s=ftF8Ses(),K=CLV_K,gw=Math.max(0,CLV.w-K.SW),gh=Math.max(0,CLV.h-K.HR-K.SR);
  const cw=T.length?Math.max(84,Math.min(K.CW*1.5,gw/Math.max(1,T.length))):K.CW;
  const mx=Math.max(0,T.length*cw-gw),my=Math.max(0,s.sc.length*K.RH-gh);CLV.sx=Math.max(0,Math.min(CLV.sx,mx));CLV.sy=Math.max(0,Math.min(CLV.sy,my));
  return{T,s,cw,gw,gh,K}}
function clvRR(g,x,y,w,h,r){g.beginPath();if(g.roundRect)g.roundRect(x,y,w,h,r);else g.rect(x,y,w,h)}
function clvFont(g,f){if(CLV.font!==f){g.font=f;CLV.font=f}}
function clvTxt(g,t,x,y,w){t=String(t==null?'':t);if(w<=6)return;if(g.measureText(t).width<=w){g.fillText(t,x,y);return}let a=0,b=t.length;while(a<b){const k=(a+b+1)>>1;if(g.measureText(t.slice(0,k)+'…').width<=w)a=k;else b=k-1}g.fillText(a?t.slice(0,a)+'…':'',x,y)}
function clvTri(g,x,y,s,fill,col){g.beginPath();g.moveTo(x,y-s);g.lineTo(x+s*1.6,y);g.lineTo(x,y+s);g.closePath();if(fill){g.fillStyle=col;g.fill()}else{g.strokeStyle=col;g.lineWidth=1.4;g.stroke()}}
/* how far a playing slot is through its loop, 0..1 (task CVP's legato anchor when it has one) */
function clvPhase(tid,c){const z=FTL8B.st.get(String(tid));if(!z||!z.cur||!c||!play.on)return-1;const L=Math.max(1/64,+c.len||0);let q=z.cur.q;
  try{if(typeof CVP_HOOKS==='object'&&CVP_HOOKS.anchor){const a=CVP_HOOKS.anchor(z.cur);if(a!=null&&isFinite(a))q=a}}catch(e){}
  const b=curDisp();return(((b-q)%L)+L)%L/L}
function clvOver(tid){const z=FTL8B.st.get(String(tid));return!!z}
function clvCell(g,C,o){const{x,y,w,h,t,c,sc}=o,P=CLV_K.PAD,tid=String(t.id),st=c?ftF8bState(tid,sc.id):'',sel=CLV.sel&&CLV.sel[0]===tid&&CLV.sel[1]===sc.id;
  g.fillStyle=C.bg;g.fillRect(x,y,w,h);
  if(c){const col=t.color||'#888';clvRR(g,x+P,y+P,w-2*P,h-2*P,5);g.globalAlpha=st==='play'?.62:.4;g.fillStyle=col;g.fill();g.globalAlpha=1;
    if(st==='play'){g.strokeStyle=col;g.lineWidth=1;g.stroke()}
    const cy=y+h/2;clvTri(g,x+P+8,cy,4.5,st!=='queued',st==='play'?C.go:st==='queued'?C.go:st==='stopping'?C.mut:C.ink);
    clvFont(g,'600 11.5px Inter,system-ui,sans-serif');g.fillStyle=C.ink;g.textBaseline='middle';g.textAlign='left';clvTxt(g,c.name||'Clip',x+P+20,cy,w-2*P-24-(st==='play'?16:0));
    if(st==='play'){const p=clvPhase(tid,c),rx=x+w-P-11,r=5.5;g.beginPath();g.arc(rx,cy,r,0,Math.PI*2);g.strokeStyle=C.light?'rgba(0,0,0,.25)':'rgba(255,255,255,.22)';g.lineWidth=2;g.stroke();
      if(p>=0){g.beginPath();g.arc(rx,cy,r,-Math.PI/2,-Math.PI/2+p*Math.PI*2);g.strokeStyle=C.go;g.stroke()}CLV.P.push(o)}}
  else{g.fillStyle=C.slot;clvRR(g,x+P,y+P,w-2*P,h-2*P,5);g.fill();const s=7;g.strokeStyle=C.line;g.lineWidth=1;g.strokeRect(Math.round(x+w/2-s/2)+.5,Math.round(y+h/2-s/2)+.5,s,s)}
  if(sel){clvRR(g,x+P-1,y+P-1,w-2*P+2,h-2*P+2,6);g.strokeStyle=C.acc;g.lineWidth=2;g.stroke()}
  if(CLV.drag&&CLV.drag.m&&CLV.drag.over&&CLV.drag.over[0]===tid&&CLV.drag.over[1]===sc.id){clvRR(g,x+P,y+P,w-2*P,h-2*P,5);g.setLineDash([4,3]);g.strokeStyle=C.acc;g.lineWidth=1.5;g.stroke();g.setLineDash([])}}
function clvDraw(){const cv=CLV.cv,g=CLV.g;if(!cv||!clvOpen())return;clvFit();const D=CLV.dpr,C=clvTheme(),{T,s,cw,gw,gh,K}=clvGeom(),W=CLV.w,H=CLV.h;
  g.setTransform(D,0,0,D,0,0);g.fillStyle=C.bg;g.fillRect(0,0,W,H);CLV.R=[];CLV.P=[];CLV.geo={cw,gw,gh};
  /* the bar above */
  try{const q=CLV.bar.querySelector('select'),v=String(ftF8bQ());if(q.value!==v)q.value=v;const bk=CLV.bar.querySelector('[data-c="back"]'),lit=FTL8B.st.size>0;if(bk.classList.contains('lit')!==lit)bk.classList.toggle('lit',lit)}catch(e){}
  if(!T.length||!s.sc.length){clvFont(g,'400 13px Inter,system-ui,sans-serif');g.fillStyle=C.mut;g.textAlign='center';g.textBaseline='middle';
    g.fillText(!T.length?'Add an instrument or audio track to fill the clip grid.':'No scenes yet. A scene is a row of clips that belong together, like a verse or a drop.',W/2,H/2-10);
    if(T.length)g.fillText('Make them with Scenes from sections, Capture, or New scene above, or dock loops in the arrangement.',W/2,H/2+12);return}
  /* cells (clipped to the grid area) */
  g.save();g.beginPath();g.rect(0,K.HR,gw,gh);g.clip();
  const c0=Math.max(0,Math.floor(CLV.sx/cw)),c1=Math.min(T.length-1,Math.floor((CLV.sx+gw)/cw)),r0=Math.max(0,Math.floor(CLV.sy/K.RH)),r1=Math.min(s.sc.length-1,Math.floor((CLV.sy+gh)/K.RH));
  for(let i=c0;i<=c1;i++){const t=T[i],x=i*cw-CLV.sx;g.fillStyle=i%2?C.bg:C.lane;g.globalAlpha=.35;g.fillRect(x,K.HR,cw,gh);g.globalAlpha=1;
    for(let j=r0;j<=r1;j++){const sc=s.sc[j],y=K.HR+j*K.RH-CLV.sy,c=ftF8Slot(t.id,sc.id),o={x,y,w:cw,h:K.RH,t,c,sc,i,j};clvCell(g,C,o);CLV.R.push({k:'cell',x,y,w:cw,h:K.RH,t,sc,c:!!c})}}
  g.restore();
  /* track names */
  g.save();g.beginPath();g.rect(0,0,gw,K.HR);g.clip();g.fillStyle=C.bg;g.fillRect(0,0,gw,K.HR);
  for(let i=c0;i<=c1;i++){const t=T[i],x=i*cw-CLV.sx,ov=clvOver(t.id);g.fillStyle=t.color||'#888';g.fillRect(x+3,3,cw-6,3);
    clvFont(g,'600 12px Inter,system-ui,sans-serif');g.fillStyle=String(selT)===String(t.id)?C.acc:C.ink;g.textAlign='left';g.textBaseline='middle';clvTxt(g,t.name,x+8,K.HR/2+3,cw-16-(ov?12:0));
    if(ov){g.beginPath();g.arc(x+cw-11,K.HR/2+3,3.2,0,Math.PI*2);g.fillStyle=C.warn;g.fill()}
    CLV.R.push({k:'head',x,y:0,w:cw,h:K.HR,t})}
  g.restore();
  /* stop row */
  const sy=H-K.SR;g.fillStyle=C.bg;g.fillRect(0,sy,W,K.SR);g.fillStyle=C.line;g.fillRect(0,sy,W,1);
  g.save();g.beginPath();g.rect(0,sy,gw,K.SR);g.clip();
  for(let i=c0;i<=c1;i++){const t=T[i],x=i*cw-CLV.sx,z=FTL8B.st.get(String(t.id)),pl=!!(z&&z.cur&&z.cur.k==='slot'&&play.on),bw=26,bx=x+cw/2-(z?bw+2:bw/2);
    clvRR(g,bx,sy+6,bw,K.SR-12,5);g.fillStyle=pl?(C.light?'rgba(0,0,0,.12)':'rgba(255,255,255,.12)'):C.slot;g.fill();g.fillStyle=pl?C.ink:C.mut;g.fillRect(bx+bw/2-4,sy+K.SR/2-4,8,8);CLV.R.push({k:'stop',x:bx,y:sy+4,w:bw,h:K.SR-8,t});
    if(z){const ax=bx+bw+4;clvRR(g,ax,sy+6,bw,K.SR-12,5);g.fillStyle=C.warn;g.globalAlpha=.85;g.fill();g.globalAlpha=1;g.strokeStyle='#160c02';g.lineWidth=1.6;g.beginPath();g.moveTo(ax+17,sy+K.SR/2-3);g.lineTo(ax+9,sy+K.SR/2-3);g.lineTo(ax+9,sy+K.SR/2+4);g.moveTo(ax+12,sy+K.SR/2-6);g.lineTo(ax+9,sy+K.SR/2-3);g.lineTo(ax+12,sy+K.SR/2);g.stroke();
      CLV.R.push({k:'back',x:ax,y:sy+4,w:bw,h:K.SR-8,t})}}
  g.restore();
  /* scene column */
  const xs=W-K.SW;g.fillStyle=C.bg;g.fillRect(xs,0,K.SW,H);g.fillStyle=C.line;g.fillRect(xs,0,1,H);clvFont(g,'600 11px Inter,system-ui,sans-serif');g.fillStyle=C.mut;g.textAlign='left';g.textBaseline='middle';g.fillText('Scenes',xs+10,K.HR/2+3);
  g.save();g.beginPath();g.rect(xs,K.HR,K.SW,gh);g.clip();
  for(let j=r0;j<=r1;j++){const sc=s.sc[j],y=K.HR+j*K.RH-CLV.sy,on=T.some(t=>{const z=FTL8B.st.get(String(t.id));return z&&z.cur&&z.cur.k==='slot'&&z.cur.sc===sc.id&&play.on}),qd=T.some(t=>{const z=FTL8B.st.get(String(t.id));return z&&z.nx&&z.nx.k==='slot'&&z.nx.sc===sc.id});
    clvRR(g,xs+4,y+3,K.SW-8,K.RH-6,5);g.fillStyle=on?(C.light?'rgba(0,0,0,.1)':'rgba(255,255,255,.08)'):C.slot;g.fill();clvTri(g,xs+13,y+K.RH/2,4.5,!qd,on||qd?C.go:C.ink);
    clvFont(g,'500 12px Inter,system-ui,sans-serif');g.fillStyle=C.ink;clvTxt(g,sc.n,xs+26,y+K.RH/2,K.SW-34);
    CLV.R.push({k:'scene',x:xs,y,w:K.SW,h:K.RH,sc,j})}
  g.restore();
  {const bw=K.SW-8,bx=xs+4;clvRR(g,bx,sy+6,bw,K.SR-12,5);g.fillStyle=C.slot;g.fill();g.fillStyle=FTL8B.st.size?C.ink:C.mut;g.fillRect(bx+9,sy+K.SR/2-4,8,8);clvFont(g,'500 12px Inter,system-ui,sans-serif');g.textAlign='left';g.fillText('Stop all',bx+24,sy+K.SR/2);CLV.R.push({k:'stopall',x:bx,y:sy+4,w:bw,h:K.SR-8})}
  if(CLV.drag&&CLV.drag.m&&CLV.drag.ghost){const d=CLV.drag;g.globalAlpha=.75;clvRR(g,d.gx-cw/2+4,d.gy-K.RH/2+4,cw-8,K.RH-8,5);g.fillStyle=d.ghost.col;g.fill();g.globalAlpha=1;clvFont(g,'600 11.5px Inter,system-ui,sans-serif');g.fillStyle=C.ink;g.textAlign='left';clvTxt(g,d.ghost.n,d.gx-cw/2+12,d.gy,cw-24)}}
/* the playing cells only, at most 30 a second, while clips play and the grid is open */
function clvTick(){const g=CLV.g;if(!g||!CLV.P.length)return;const C=clvTheme(),D=CLV.dpr,{gw,gh}=CLV.geo||{};g.setTransform(D,0,0,D,0,0);g.save();g.beginPath();g.rect(0,CLV_K.HR,gw,gh);g.clip();const L=CLV.P;CLV.P=[];
  for(const o of L){o.c=ftF8Slot(o.t.id,o.sc.id);clvCell(g,C,o)}g.restore()}
function clvRun(){if(CLV.raf||!clvOpen()||!play.on||(!FTL8B.st.size&&!CLV.rec)||document.hidden)return;CLV.raf=requestAnimationFrame(function f(ts){CLV.raf=0;if(!clvOpen()||!play.on||(!FTL8B.st.size&&!CLV.rec))return;
  if(ts-CLV.lt>=32){CLV.lt=ts;try{clvTick()}catch(e){console.error('Fortuan clip view',e)}}if(!document.hidden)CLV.raf=requestAnimationFrame(f)})}
function clvSoon(){if(!clvOpen())return;if(CLV.sraf)return;CLV.sraf=requestAnimationFrame(()=>{CLV.sraf=0;try{clvDraw()}catch(e){console.error('Fortuan clip view',e)}clvRun()})}
function clvAt(e){const r=CLV.cv.getBoundingClientRect(),z=r.width/(CLV.w||r.width)||1,x=(e.clientX-r.left)/z,y=(e.clientY-r.top)/z;for(let i=CLV.R.length-1;i>=0;i--){const R=CLV.R[i];if(x>=R.x&&x<R.x+R.w&&y>=R.y&&y<R.y+R.h)return Object.assign({px:x,py:y},R)}return{k:'',px:x,py:y}}
/* launching from the Clips view while stopped plays only the clips (task CVP) */
function clvClipOnly(){if(play.on||UI.clvSolo===false)return;try{if(typeof CVP_HOOKS==='object'&&CVP_HOOKS.enter&&!CVP_HOOKS.st.on){const C=CVP_HOOKS.st;C.tip=true;FTL8B.hint=true;C.pre=new Set(FTL8B.st.keys());CVP_HOOKS.enter();
  const b=$('#bPlay');if(b)b.title='Playing only the clips you launch (Clip view). Space or Play stops.';if(!CLV.tip){CLV.tip=1;toast('Clip view plays only the clips you launch. The song stays silent until you go back to the arrangement.')}}}catch(e){}}
/* in the Clips view, Play while clips play stops (it does not jump to the song as in the loop dock) */
addEventListener('click',e=>{const b=e.target&&e.target.closest&&e.target.closest('#bPlay');if(!b||!clvOpen()||typeof CVP_HOOKS!=='object'||!CVP_HOOKS.st.on)return;e.preventDefault();e.stopImmediatePropagation();if(play.on){pos=Math.max(0,curDisp());stop()}},true);
function clvScene(sc,j){clvClipOnly();ftF8bScene(sc.id);const s=ftF8Ses(),nx=s.sc[j+1];if(nx){const T=clvCols(),t=T.find(x=>ftF8Slot(x.id,nx.id))||T[0];if(t)CLV.sel=[String(t.id),nx.id]}clvSoon()}
function clvDown(e){if(e.button)return;const h=clvAt(e);CLV.el.focus({preventScroll:true});
  if(h.k==='cell'){if(CLV.rec&&CLV.rec.tid===String(h.t.id)&&CLV.rec.sc===h.sc.id){clvRecGo(h.t,h.sc);return}if(h.c){CLV.drag={f:[String(h.t.id),h.sc.id],x:e.clientX,y:e.clientY,m:false,h,ghost:{col:h.t.color||'#888',n:(ftF8Slot(h.t.id,h.sc.id)||{}).name||'Clip'}};try{CLV.cv.setPointerCapture(e.pointerId)}catch(x){}
      if(clvPm(h.t.id,h.sc.id)==='hold'&&!e.altKey&&!e.shiftKey){CLV.drag.gated=true;CLV.drag.nomove=true;clvPress(h.t,h.sc)}}
    else{if(clvArmed(h.t)||(CLV.rec&&CLV.rec.tid===String(h.t.id)&&CLV.rec.sc===h.sc.id)){clvRecGo(h.t,h.sc);return}CLV.sel=[String(h.t.id),h.sc.id];if(FTL8B.st.has(String(h.t.id)))ftF8bStopT(h.t.id);clvSoon()}return}
  if(h.k==='scene'){if(h.px<h.x+26)clvScene(h.sc,h.j);else{CLV.drag=null;clvSceneMenu(e.clientX,e.clientY,h.sc,h.j)}return}
  if(h.k==='stop'){ftF8bStopT(h.t.id);clvSoon();return}
  if(h.k==='back'){ftF8bSet(h.t.id,{k:'arr'});ftF8bChanged();clvSoon();return}
  if(h.k==='stopall'){ftF8bStopAll();clvSoon();return}
  if(h.k==='head'){try{selectTrack(h.t.id)}catch(x){}clvSoon()}}
function clvMove(e){const d=CLV.drag;if(!d||d.nomove)return;if(!d.m&&Math.hypot(e.clientX-d.x,e.clientY-d.y)>5)d.m=true;if(!d.m)return;const h=clvAt(e);d.gx=h.px;d.gy=h.py;d.over=h.k==='cell'?[String(h.t.id),h.sc.id]:null;clvSoon()}
function clvUp(e){const d=CLV.drag;CLV.drag=null;if(!d)return;
  if(!d.m){if(d.gated){clvRelease();return}const h=d.h;clvPress(h.t,h.sc);return}
  if(d.over&&!(d.over[0]===d.f[0]&&d.over[1]===d.f[1])){ftF8Move(d.f,d.over,e.altKey);CLV.sel=d.over}clvSoon()}
function clvDbl(e){const h=clvAt(e);if(h.k!=='cell')return;if(h.c)ftF8Edit(h.t.id,h.sc.id);else ftF8New(h.t.id,h.sc.id);clvSoon()}
function clvCtx(e){e.preventDefault();const h=clvAt(e);if(h.k==='cell')ftF8SlotMenu(e.clientX,e.clientY,String(h.t.id),h.sc.id);else if(h.k==='scene')clvSceneMenu(e.clientX,e.clientY,h.sc,h.j);
  else if(h.k==='head'||h.k==='stop'||h.k==='back'){const t=h.t;openMenu(e.clientX,e.clientY,[{head:t.name},{label:'Stop this track',dis:!FTL8B.st.has(String(t.id)),act:()=>{ftF8bStopT(t.id);clvSoon()}},{label:'Back to the song on this track',dis:!FTL8B.st.has(String(t.id)),act:()=>{ftF8bSet(t.id,{k:'arr'});ftF8bChanged();clvSoon()}}])}
  else openMenu(e.clientX,e.clientY,[{head:'Clips'},{label:'New scene',act:()=>{ftF8AddScene();clvSoon()}},{label:'Scenes from sections',act:ftF8FromSections},{label:'Stop all clips',act:()=>{ftF8bStopAll();clvSoon()}},{label:'Back to arrangement',dis:!FTL8B.st.size,act:()=>{ftF8bBack();clvSoon()}}])}
function clvWheel(e){e.preventDefault();const dx=e.shiftKey?e.deltaY:e.deltaX,dy=e.shiftKey?0:e.deltaY;CLV.sx+=dx;CLV.sy+=dy;clvSoon()}
function clvKey(e){if(e.target.closest&&e.target.closest('input,select,textarea'))return;const s=ftF8Ses(),T=clvCols();if(!T.length||!s.sc.length)return;
  let sel=CLV.sel,i=sel?T.findIndex(t=>String(t.id)===sel[0]):0,j=sel?s.sc.findIndex(x=>x.id===sel[1]):0;if(i<0)i=0;if(j<0)j=0;const k=e.key;
  if(k==='ArrowLeft'||k==='ArrowRight'||k==='ArrowUp'||k==='ArrowDown'){if(k==='ArrowLeft')i=Math.max(0,i-1);if(k==='ArrowRight')i=Math.min(T.length-1,i+1);if(k==='ArrowUp')j=Math.max(0,j-1);if(k==='ArrowDown')j=Math.min(s.sc.length-1,j+1);
    CLV.sel=[String(T[i].id),s.sc[j].id];const{cw,gw,gh}=CLV.geo||clvGeom();if(i*cw<CLV.sx)CLV.sx=i*cw;if((i+1)*cw>CLV.sx+gw)CLV.sx=(i+1)*cw-gw;if(j*CLV_K.RH<CLV.sy)CLV.sy=j*CLV_K.RH;if((j+1)*CLV_K.RH>CLV.sy+gh)CLV.sy=(j+1)*CLV_K.RH-gh;
    e.preventDefault();e.stopPropagation();clvSoon();return}
  if(k==='Enter'&&sel){e.preventDefault();e.stopPropagation();const t=T[i],sc=s.sc[j];if(e.shiftKey){clvScene(sc,j);return}if(ftF8Slot(t.id,sc.id)){if(e.repeat)return;clvPress(t,sc)}else{ftF8bStopT(t.id);clvSoon()}return}
  if((k==='Delete'||k==='Backspace')&&sel){e.preventDefault();e.stopPropagation();ftF8Del(sel[0],sel[1]);clvSoon()}}
/* Tab toggles the Clips view and the last arrangement view (not while typing, not in a dialog) */
addEventListener('keydown',e=>{if(e.key!=='Tab'||e.ctrlKey||e.metaKey||e.altKey||!clvOn())return;const a=document.activeElement;if(a&&a.closest&&a.closest('input,select,textarea,[contenteditable="true"],#cdlg,#dlg,[role="dialog"],[role="menu"]'))return;
  if([document.getElementById('cdlg'),document.getElementById('dlg')].some(x=>x&&!x.hidden))return;e.preventDefault();clvSetView(clvView()==='clips'?(CLV.ret||'both'):'clips');if(clvOpen())CLV.el.focus({preventScroll:true})});
/* hooks into the app: no arrangement drawing under the grid; the grid follows every change; the song-only view has no docks */
/* the grid sits between the floating bars above and below the arrangement (the same TY / BY the arrangement keeps, task PA 2) */
function clvInset(){const e=CLV.el;if(!e)return;try{paDockH()}catch(x){}try{paSet(e,'top',(TY|0)+'px');paSet(e,'bottom',(BY|0)+'px')}catch(x){e.style.top=(TY|0)+'px';e.style.bottom=(BY|0)+'px'}}
{const _d=drawArr;drawArr=function(phOnly){if(clvOpen()){if(!phOnly){clvInset();if(clvFit())clvSoon()}return}return _d.apply(this,arguments)}}
{const _o=odkOn;odkOn=function(){if(clvView()==='arr')return false;return _o.apply(this,arguments)}}
{const _c=changed;changed=function(){const r=_c.apply(this,arguments);if(clvOpen())clvSoon();return r}}
{const _s=start;start=function(){if(clvOpen())clvClipOnly();const r=_s.apply(this,arguments);if(clvOpen())clvSoon();return r}}
{const _p=stop;stop=function(){const r=_p.apply(this,arguments);if(CLV.el)clvSoon();return r}}
/* ---- stage 2 (task CLV 2): launch options per clip, follow-action chances, scene option, the clip box ----
   On a slot clip: c.pm = 're' (Trigger: a click starts it again from the top), 'tog' (Toggle: a click starts, the next stops), 'hold'
   (Gate: plays while held); none = Trigger in the grid, Toggle for loop-dock loops (as before). c.lg = start: none = Continue (takes over
   the place in the loop of the clip it replaces, task CVP legato), 'start' = From start, 'sync' = Synced (where it would be had it played
   since bar 1). c.q = own launch quantise (none = the global one). c.fa gains b (second action) and p (chance of the first, 0-100).
   On a scene: sc.keep = tracks with no clip in the scene keep playing (Ableton); none = they stop (Bitwig, as before).
   All of it goes through wrappers of ftF8bLaunch, ftF8bFollow and ftF8bScene, so Push and Launchpad pads get the same rules. */
const CLV_PM=[['re','Trigger','A click starts it again from the top'],['tog','Toggle','A click starts it, the next click stops it'],['hold','Gate','It plays while you hold the mouse button or Enter']];
const CLV_LG=[['','Continue','Takes over the place in the loop of the clip it replaces, so the groove carries on'],['start','From start','Starts from its beginning at the launch point'],['sync','Synced','Starts where it would be if it had been playing since bar 1']];
function clvPm(tid,scid){const c=ftF8Slot(tid,scid);if(c&&(c.pm==='hold'||c.pm==='re'||c.pm==='tog'))return c.pm;try{return odkIsDock(scid)?'tog':'re'}catch(e){return're'}}
function clvRaw(tid,scid){const o=typeof ODK==='object'?ODK.raw:0;try{if(typeof ODK==='object')ODK.raw=1;return ftF8bLaunch(tid,scid)}finally{if(typeof ODK==='object')ODK.raw=o}}
function clvPress(t,sc){const tid=String(t.id),m=clvPm(tid,sc.id),st=ftF8bState(tid,sc.id);CLV.sel=[tid,sc.id];if(String(selT)!==tid)try{selectTrack(t.id)}catch(e){}
  if(m==='tog'&&(st==='play'||st==='queued')){ftF8bStopT(tid);clvSoon();return}
  clvClipOnly();clvRaw(tid,sc.id);if(m==='hold')CLV.gate={tid,sc:sc.id};clvSoon()}
function clvRelease(){const g=CLV.gate;CLV.gate=null;if(!g)return;const z=FTL8B.st.get(g.tid);if(z&&((z.cur&&z.cur.sc===g.sc)||(z.nx&&z.nx.sc===g.sc)))ftF8bStopT(g.tid);clvSoon()}
{const _l=ftF8bLaunch;ftF8bLaunch=function(tid,scid){const c=ftF8Slot(tid,scid);if(!c||!clvOn())return _l.apply(this,arguments);
  const s=S.ses,own=c.q!=null&&!!s&&FTF8B_Q.some(o=>o[0]===+c.q),q0=s&&s.q;if(own)s.q=+c.q;let r;
  try{r=_l.apply(this,arguments)}finally{if(own){if(q0==null)delete s.q;else s.q=q0}}
  try{if(c.lg&&typeof CVP==='object'&&CVP.an){const z=FTL8B.st.get(String(tid)),B=z&&(z.nx&&z.nx.k==='slot'&&z.nx.sc===scid?z.nx:z.cur&&z.cur.k==='slot'&&z.cur.sc===scid?z.cur:null);
    if(B){if(c.lg==='start')CVP.an.delete(B.id);else if(c.lg==='sync')CVP.an.set(B.id,0)}}}catch(e){}
  return r}}
{const _f=ftF8bFollow;ftF8bFollow=function(tid,B){const c=B&&ftF8Slot(tid,B.sc),fa=c&&c.fa;if(!fa||fa.p==null||!(+fa.p<100)||!clvOn())return _f.apply(this,arguments);
  if(Math.random()*100<+fa.p)return _f.apply(this,arguments);if(!fa.b)return null;const a0=fa.a;fa.a=fa.b;try{return _f.apply(this,arguments)}finally{fa.a=a0}}}
{const _s=ftF8bScene;ftF8bScene=function(scid){const sc=ftF8Ses().sc.find(x=>x.id===scid);if(!sc||!sc.keep||!clvOn())return _s.apply(this,arguments);
  const keep=new Map();for(const t of ftF8Tracks())if(!ftF8Slot(t.id,scid)){const z=FTL8B.st.get(String(t.id));if(z)keep.set(z,z.nx)}
  const r=_s.apply(this,arguments);for(const[z,nx] of keep)z.nx=nx;ftF8bChanged();return r}}
function clvSet(tid,scid,k,v){const c=ftF8Slot(tid,scid);if(!c)return false;pushUndo();if(v==null||v==='')delete c[k];else c[k]=v;ftF8Done();CLV.boxK='';clvSoon();return true}
function clvFaSet(tid,scid,o){const c=ftF8Slot(tid,scid);if(!c)return false;pushUndo();const f=Object.assign({a:'',n:1},c.fa||{},o);
  if(!f.a&&!f.b){delete c.fa}else{f.n=Math.max(1,Math.min(64,f.n|0||1));if(f.p==null||+f.p>=100||!f.b){delete f.p;if(!f.b)delete f.b}else f.p=Math.max(0,Math.min(100,Math.round(+f.p)));c.fa=f}
  ftF8Done();CLV.boxK='';clvSoon();return true}
function clvSceneKeep(scid,v){const sc=ftF8Ses().sc.find(x=>x.id===scid);if(!sc)return;pushUndo();if(v)sc.keep=true;else delete sc.keep;ftF8Done();clvSoon()}
function clvSceneMenu(x,y,sc,j){const s=ftF8Ses(),i=s.sc.findIndex(q=>q.id===sc.id);
  openMenu(x,y,[{head:sc.n},{label:'Launch this scene',act:()=>clvScene(sc,i)},{label:'Other tracks keep playing',check:!!sc.keep,sub:sc.keep?'tracks with no clip here carry on':'tracks with no clip here stop',act:()=>clvSceneKeep(sc.id,!sc.keep)},
    {label:'Place in the song at the playhead',act:()=>ftF8Place(sc.id)},{label:'Rename…',act:()=>ftF8SceneRename(sc.id)},{label:'Duplicate',act:()=>ftF8SceneDup(sc.id)},
    {label:'Move up',dis:i===0,act:()=>ftF8SceneMove(sc.id,-1)},{label:'Move down',dis:i===s.sc.length-1,act:()=>ftF8SceneMove(sc.id,1)},{label:'Delete scene',act:()=>ftF8SceneDel(sc.id)}])}
/* the clip box under the bar: the selected clip's launch options (DOM, rebuilt only when the selection or the clip changes) */
function clvBoxEl(){let b=CLV.box;if(b)return b;b=document.createElement('div');b.className='clvC';b.hidden=true;CLV.bar.after(b);CLV.box=b;
  const st=document.createElement('style');st.textContent=`#clvw .clvC{display:flex;align-items:center;flex-wrap:wrap;gap:6px 12px;padding:5px 10px;min-height:32px;border-bottom:1px solid var(--tm-line,rgba(255,255,255,.08));color:var(--tm-mut,#9f9fab)}
#clvw .clvC[hidden]{display:none!important}#clvw .clvC .nm{display:flex;align-items:center;gap:6px;color:var(--tm-ink,#ececf1);font-weight:600;max-width:220px;overflow:hidden;white-space:nowrap;text-overflow:ellipsis}#clvw .clvC .nm i{flex:none;width:9px;height:9px;border-radius:2px}
#clvw .clvC .gr{display:flex;align-items:center;gap:4px}#clvw .clvC .ch{display:flex;border:1px solid var(--tm-line,rgba(255,255,255,.14));border-radius:6px;overflow:hidden}
#clvw .clvC .ch button{border:0;background:transparent;color:inherit;font:500 11.5px Inter,system-ui,sans-serif;padding:3px 8px;cursor:pointer}#clvw .clvC .ch button+button{border-left:1px solid var(--tm-line,rgba(255,255,255,.14))}
#clvw .clvC .ch button.on{background:var(--tm-accentFill,#2f6fe6);color:var(--tm-onAccent,#fff)}#clvw .clvC input{width:54px;font:inherit;color:var(--tm-ink,#ececf1);background:var(--tm-panel2,rgba(255,255,255,.05));border:1px solid var(--tm-line,rgba(255,255,255,.14));border-radius:6px;min-height:22px;padding:0 4px}`;document.head.appendChild(st);
  b.addEventListener('click',e=>{const k=e.target.closest('[data-k]'),se=CLV.sel;if(!k||!se)return;const v=k.dataset.v;
    if(k.dataset.k==='pm')clvSet(se[0],se[1],'pm',v==='re'&&!odkIsDock(se[1])?null:v);else if(k.dataset.k==='lg')clvSet(se[0],se[1],'lg',v||null);else if(k.dataset.k==='ed'){ftF8Edit(se[0],se[1])}});
  b.addEventListener('change',e=>{const k=e.target.dataset.k,se=CLV.sel;if(!k||!se)return;const v=e.target.value;
    if(k==='q')clvSet(se[0],se[1],'q',v===''?null:+v);else if(k==='fa')clvFaSet(se[0],se[1],{a:v});else if(k==='fb')clvFaSet(se[0],se[1],{b:v});else if(k==='fp')clvFaSet(se[0],se[1],{p:+v});else if(k==='fn')clvFaSet(se[0],se[1],{n:+v})});
  b.addEventListener('keydown',e=>e.stopPropagation());
  return b}
function clvBox(){if(!CLV.el)return;const b=clvBoxEl(),se=CLV.sel,c=se&&ftF8Slot(se[0],se[1]),t=c&&S.tracks.find(x=>String(x.id)===se[0]);
  if(!c||!t){if(!b.hidden){b.hidden=true;CLV.w=0}return}
  const fa=c.fa||{},key=JSON.stringify([se,c.name,c.len,c.pm,c.lg,c.q,fa,t.color,odkIsDock(se[1])]);if(key===CLV.boxK&&!b.hidden)return;CLV.boxK=key;
  const pm=clvPm(se[0],se[1]),lg=c.lg||'',E=ftF8Esc,ch=(k,L,v)=>`<span class="ch" role="group">${L.map(o=>`<button type="button" data-k="${k}" data-v="${o[0]}" class="${o[0]===v?'on':''}" title="${E(o[2])}" aria-pressed="${o[0]===v}">${o[1]}</button>`).join('')}</span>`,
    opt=(L,v)=>L.map(o=>`<option value="${o[0]}"${String(o[0])===String(v)?' selected':''}>${o[1]}</option>`).join('');
  b.innerHTML=`<span class="nm"><i style="background:${E(t.color||'#888')}"></i>${E(c.name||'Clip')}</span><span>${ftF8Len(c)}</span>
<span class="gr" title="What a click on the clip does">Click ${ch('pm',CLV_PM,pm)}</span><span class="gr" title="Where the clip starts when it takes over">Start ${ch('lg',CLV_LG,lg)}</span>
<label class="gr" title="This clip's own launch quantise">Quantise <select data-k="q" aria-label="Clip launch quantise"><option value="">Global</option>${opt(FTF8B_Q,c.q==null?'':c.q)}</select></label>
<span class="gr" title="What happens after the clip has played: the first action, or the second one by chance">Then <select data-k="fa" aria-label="Follow action">${opt(FTF8B_FA.map(o=>[o[0],o[0]?o[1]:'Keep looping']),fa.a||'')}</select>
<input data-k="fp" type="number" min="0" max="100" step="5" value="${fa.p==null?100:fa.p}" aria-label="Chance of the first action, percent" title="Chance of the first action (%)">% else <select data-k="fb" aria-label="Second follow action">${opt(FTF8B_FA.map(o=>[o[0],o[0]?o[1]:'Keep looping']),fa.b||'')}</select>
after <input data-k="fn" type="number" min="1" max="64" value="${Math.max(1,fa.n|0||1)}" aria-label="Loops before the follow action"> loops</span>${c.notes&&!c.steps?'<button class="bt" data-k="ed" title="Edit the notes in the piano roll">Edit notes</button>':''}`;
  if(b.hidden){b.hidden=false;CLV.w=0}}
{const _d=clvDraw;clvDraw=function(){try{clvBox()}catch(e){console.error('Fortuan clip view',e)}return _d.apply(this,arguments)}}
/* small marks in a cell for Toggle / Gate and a follow action */
{const _c=clvCell;clvCell=function(g,C,o){_c.apply(this,arguments);const c=o.c;if(!c)return;const m=clvPm(o.t.id,o.sc.id),dk=(()=>{try{return odkIsDock(o.sc.id)}catch(e){return false}})(),fa=c.fa&&(c.fa.a||c.fa.b);
  const tag=(m==='hold'?'G':m==='tog'&&!dk?'T':'')+(fa?'→':'');if(!tag)return;const st=ftF8bState(o.t.id,o.sc.id);clvFont(g,'600 9.5px Inter,system-ui,sans-serif');g.fillStyle=C.mut;g.textAlign='right';g.textBaseline='middle';
  g.fillText(tag,o.x+o.w-CLV_K.PAD-(st==='play'?22:6),o.y+o.h/2)}}
/* ---- stage 3 (task CLV 3): recording new clips into slots, overdub ----
   On an armed instrument track the empty slots show a record dot. A click records a new MIDI clip there from the next launch point
   (the track's playing clip stops there; the track plays the empty slot, so the new clip plays on in time when the take ends): with a fixed length (UI.clvRecLen 1, 2, 4 or 8 bars) it ends by itself and the new clip
   plays on in time; with Open (0) a second click ends it at the next launch point, rounded up to whole bars. Overdub (the bar's button,
   UI.clvOd) adds what you play into the clip a track is playing, at its place in the loop. Notes come from noteOff, like the song's
   recording (same latency offset). The check for the end runs in the scheduler's stretch (no timer of its own). Audio slots: not yet. */
const CLV_RL=[[0,'Open'],[1,'1 bar'],[2,'2 bars'],[4,'4 bars'],[8,'8 bars']];
function clvRecLen(){const v=+UI.clvRecLen;return CLV_RL.some(o=>o[0]===v)?v:4}
function clvArmed(t){return!!(t&&t.arm&&t.kind==='inst')}
function clvRecGo(t,sc){if(CLV.rec){if(CLV.rec.tid===String(t.id)&&CLV.rec.sc===sc.id){clvRecEnd(false);return}clvRecEnd(false)}
  if(!clvArmed(t)){toast('Arm the track first (its round ● button), then click an empty slot to record into it.');return}
  CLV.sel=[String(t.id),sc.id];const tid=String(t.id),L=clvRecLen(),bar=ftF8Bar();
  /* the slot gets an empty clip (the take) that the track plays from the launch point: nothing sounds, the notes land in it at the end and it plays on in time */
  pushUndo();ftF8Put(tid,sc.id,mkClip({start:0,len:(L||64)*bar,name:t.name+' '+(ftF8Ses().sc.findIndex(x=>x.id===sc.id)+1),notes:[],rec:1}));
  if(!play.on){pos=barPos(pos).start;clvClipOnly();ftF8bSet(tid,{k:'slot',sc:sc.id});CLV.rec={tid,sc:sc.id,q:pos,pass:play.pass+1,len:L?L*bar:0,notes:[]};start();CLV.rec.pass=play.pass}
  else{const v=ftF8bQ(),m=v===0||v===-1?ftF8bMap(barStart(barPos(play.sched).bar+1)):ftF8bNext();CLV.rec={tid,sc:sc.id,q:m.q,pass:m.pass,len:L?L*bar:0,notes:[]};ftF8bSet(tid,{k:'slot',sc:sc.id,at:m})}
  ftF8bChanged();clvSoon();clvRun()}
function clvRecEnd(cancel){const r=CLV.rec;if(!r)return null;CLV.rec=null;const t=S.tracks.find(x=>String(x.id)===r.tid),c=t&&ftF8Slot(t.id,r.sc);
  if(cancel||!t||!c){if(t&&c&&c.rec){ftF8Put(t.id,r.sc,null);ftF8bStopT(t.id)}ftF8Done();clvSoon();return null}
  let len=r.len;if(!len){const b=play.on?curDisp():r.q;len=Math.max(1,Math.ceil((b-r.q)/ftF8Bar()-1e-6))*ftF8Bar()}
  const ns=r.notes.filter(n=>n.s<len-1e-6).map(n=>({id:rid(),p:n.p,s:+Math.max(0,n.s).toFixed(5),l:+Math.max(1/16,Math.min(n.l,len-n.s)).toFixed(5),v:n.v}));
  c.len=len;c.notes=ns;delete c.rec;
  ftF8Done();ftF8bChanged();toast('Recorded '+ns.length+' note'+(ns.length===1?'':'s')+' into '+(c.name)+'.');return c}
/* notes: what noteOff hands back (the same as the song's recording) */
{const _n=noteOff;noteOff=function(key){const L=LIVE.get(key),r=CLV.rec;
  try{if(L&&L.b!=null&&play.on&&(r||UI.clvOd)){let e=curDisp();const off=((UI.recOff||0)/1000)*S.bpm/60;
    for(const x of L.hs){const tid=String(x.t.id);
      if(r&&r.tid===tid){const s0=L.b-r.q-off-ltRecSec(x.t)*S.bpm/60;if(s0>-.125&&(!r.len||s0<r.len))r.notes.push({p:L.p,s:Math.max(0,s0),l:Math.max(1/16,e-L.b),v:L.v});continue}
      if(UI.clvOd&&clvArmed(x.t)){const z=FTL8B.st.get(tid),B=z&&z.cur;if(!B||B.k!=='slot')continue;const c=ftF8Slot(tid,B.sc);if(!c||!c.notes||c.steps)continue;
        let a=B.q;try{if(typeof CVP_HOOKS==='object')a=CVP_HOOKS.anchor(B)}catch(x2){}const Lc=Math.max(1/64,c.len),s1=((((L.b-off-a)%Lc)+Lc)%Lc);
        c.notes.push({id:rid(),p:L.p,s:+s1.toFixed(5),l:+Math.max(1/16,Math.min(e-L.b,Lc)).toFixed(5),v:L.v});CLV.odN=(CLV.odN||0)+1;clvOdSoon()}}}}catch(x){console.error('Fortuan clip view',x)}
  return _n.apply(this,arguments)}}
function clvOdSoon(){if(CLV.odT)return;CLV.odT=setTimeout(()=>{CLV.odT=0;try{changed(false);ftF8bChanged(true)}catch(e){}},120)}
/* the take ends by itself (fixed length) inside the scheduler's stretch */
{const _sc=schedule;schedule=function(){const r=CLV.rec;if(r&&r.len&&play.on&&play.pass>=r.pass&&curDisp()>=r.q+r.len-1e-6&&!r.ending){r.ending=1;setTimeout(()=>{if(CLV.rec===r)clvRecEnd(false)},0)}return _sc.apply(this,arguments)}}
{const _p=stop;stop=function(){const was=!!CLV.rec;const r=_p.apply(this,arguments);if(was&&!play.on)clvRecEnd(false);return r}}
/* drawing: record dots in empty slots of armed tracks, the take in red */
{const _c=clvCell;clvCell=function(g,C,o){const r=CLV.rec,tid=String(o.t.id);
  if(r&&r.tid===tid&&r.sc===o.sc.id){const{x,y,w,h}=o,P=CLV_K.PAD;g.fillStyle=C.bg;g.fillRect(x,y,w,h);clvRR(g,x+P,y+P,w-2*P,h-2*P,5);const go=play.on&&curDisp()>=r.q-1e-6;g.fillStyle=go?'rgba(230,60,60,.55)':'rgba(230,60,60,.18)';g.fill();g.strokeStyle='#e64040';g.lineWidth=1.2;g.stroke();
    g.beginPath();g.arc(x+P+9,y+h/2,4,0,Math.PI*2);g.fillStyle='#ff5a5a';g.fill();clvFont(g,'600 11.5px Inter,system-ui,sans-serif');g.fillStyle=C.ink;g.textAlign='left';g.textBaseline='middle';
    const b=play.on?curDisp():r.q,txt=go?(r.len?Math.min(r.len,b-r.q).toFixed(0)+' / '+r.len+' beats':((b-r.q)/ftF8Bar()+1|0)+' bars'):'waiting…';clvTxt(g,'Recording '+txt,x+P+18,y+h/2,w-2*P-22);CLV.P.push(o);return}
  _c.apply(this,arguments);if(!o.c&&clvArmed(o.t)){const{x,y,w,h}=o;g.fillStyle=C.bg;g.fillRect(x+w/2-6,y+h/2-6,12,12);g.beginPath();g.arc(x+w/2,y+h/2,4.2,0,Math.PI*2);g.fillStyle='rgba(230,70,70,.85)';g.fill()}}}
/* the bar: record length and Overdub */
function clvRecBar(){const bar=CLV.bar;if(!bar||bar.querySelector('[data-c="rl"]'))return;const sp=bar.querySelector('.sp');const w=document.createElement('span');w.style.cssText='display:flex;align-items:center;gap:6px';
  w.innerHTML=`<label title="Length of a new clip recorded into an empty slot (click a slot's red dot on an armed track). Open: click again to end it.">Record <select data-c="rl" aria-label="Record length">${CLV_RL.map(o=>`<option value="${o[0]}">${o[1]}</option>`).join('')}</select></label><button class="bt" data-c="od" aria-pressed="false" title="Overdub: what you play on an armed track goes into the clip it is playing">Overdub</button>`;
  bar.insertBefore(w,sp);w.querySelector('select').value=String(clvRecLen());w.querySelector('select').addEventListener('change',e=>{UI.clvRecLen=+e.target.value;try{saveUI()}catch(x){}});
  w.querySelector('[data-c="od"]').addEventListener('click',e=>{UI.clvOd=!UI.clvOd;try{saveUI()}catch(x){}clvOdPaint()});clvOdPaint()}
function clvOdPaint(){const b=CLV.bar&&CLV.bar.querySelector('[data-c="od"]');if(!b)return;const on=!!UI.clvOd;b.classList.toggle('lit',on);b.setAttribute('aria-pressed',String(on))}
{const _b=clvBuild;clvBuild=function(){const had=!!CLV.el,r=_b.apply(this,arguments);if(!had)try{clvRecBar()}catch(e){}return r}}
/* ---- stage 4 + 5 (task CLV 4): between the views, and the Push box ----
   In the arrangement, the song clips of a track that plays launcher clips are drawn faded (as Ableton greys them) until Back to
   arrangement. The Clips bar gets "Record to song" (the launcher's record into the arrangement, task FT-F8c, ftF8cArm), lit while armed.
   A Push 1 in Session mode shows its 8 x 8 window as a box on the grid (the track bank and the scene offset it scrolls). */
function clvFaded(t,c){return clvOn()&&UI.clvFade!==false&&!!t&&!!c&&FTL8B.st.size>0&&FTL8B.st.has(String(t.id))&&c.start>=0&&t.clips.indexOf(c)>=0}
{const _cc=drawClipC;drawClipC=function(g,t,c,G,w){if(!clvFaded(t,c))return _cc.apply(this,arguments);
  const a=g.globalAlpha;g.globalAlpha=a*.32;try{return _cc.apply(this,arguments)}finally{g.globalAlpha=a}}}
FTL8.subs.push(()=>{if(!clvOpen())dirty=true});
function clvRecSong(){try{ftF8cArm()}catch(e){console.error('Fortuan clip view',e)}clvRsPaint()}
function clvRsPaint(){const b=CLV.bar&&CLV.bar.querySelector('[data-c="rs"]');if(!b)return;const on=!!(FTL8C.arm||FTL8C.rec);if(b.classList.contains('lit')!==on){b.classList.toggle('lit',on);b.setAttribute('aria-pressed',String(on))}}
{const _b=clvBuild;clvBuild=function(){const had=!!CLV.el,r=_b.apply(this,arguments);if(!had)try{const od=CLV.bar.querySelector('[data-c="od"]'),x=document.createElement('button');x.className='bt';x.dataset.c='rs';x.setAttribute('aria-pressed','false');
  x.title='Record to song: while it is lit, every clip you launch is written into the arrangement when you stop (Undo removes it). Needs the song loop off.';x.textContent='Record to song';x.addEventListener('click',clvRecSong);(od||CLV.bar.querySelector('.sp')).after(x);clvRsPaint()}catch(e){}return r}}
{const _d=clvDraw;clvDraw=function(){const r=_d.apply(this,arguments);try{clvRsPaint();clvPushBox()}catch(e){console.error('Fortuan clip view',e)}return r}}
function clvPushWin(){const out=[];try{if(typeof CTL!=='object'||typeof pssClip!=='function')return out;for(const d of CTL.devs.values()){if(!d.prof||d.prof.id!=='push1'||!d.p1||(typeof ctlOff==='function'&&ctlOff(d))||!pssClip(d))continue;
  const row=p1bRow(d).map(t=>String(t.id)),so=d.p1.so|0;out.push({row,so})}}catch(e){}return out}
function clvPushBox(){const W=clvPushWin();CLV.pbK=JSON.stringify(W);if(!W.length||!CLV.geo)return;const g=CLV.g,{cw,gw,gh}=CLV.geo,T=clvCols(),D=CLV.dpr;g.setTransform(D,0,0,D,0,0);g.save();g.beginPath();g.rect(0,CLV_K.HR,gw,gh);g.clip();
  for(const w of W){const ix=w.row.map(id=>T.findIndex(t=>String(t.id)===id)).filter(i=>i>=0);if(!ix.length)continue;const i0=Math.min(...ix),i1=Math.max(...ix),x=i0*cw-CLV.sx+1,y=CLV_K.HR+w.so*CLV_K.RH-CLV.sy+1;
    g.strokeStyle='rgba(255,170,60,.9)';g.lineWidth=2;g.setLineDash([]);clvRR(g,x,y,(i1-i0+1)*cw-2,8*CLV_K.RH-2,7);g.stroke()}
  g.restore()}
/* the box follows the Push's arrows: pssPads runs on every Push session refresh; the grid is redrawn only when the window moved */
try{const _pp=pssPads;pssPads=function(){const r=_pp.apply(this,arguments);try{if(clvOpen()&&JSON.stringify(clvPushWin())!==CLV.pbK)clvSoon()}catch(e){}return r}}catch(e){}
FTL8.subs.push(()=>{clvSoon()});
document.addEventListener('visibilitychange',()=>{if(!document.hidden)clvRun()});
window.CLV_HOOKS={pos:clvPos,tg:clvTgSet,rec:clvRecGo,recEnd:clvRecEnd,view:clvView,setView:clvSetView,draw:()=>clvDraw(),state:CLV,at:clvAt,geom:clvGeom,press:clvPress,set:clvSet,fa:clvFaSet,sceneKeep:clvSceneKeep};
try{clvSwBuild();clvApply()}catch(e){console.error('Fortuan clip view',e)}
setTimeout(()=>{try{clvSecMove();CLV.posK='';clvPos()}catch(e){}},1600);/* #bSecs is made after a 0 / 1500 ms timer (task LGF B) */
/* ===== end task CLV ===== */
