/* ===== task PEQ (Pro EQ menu, Ilja 14 Dec 2026) =====
   The Pro EQ's right-click menu (empty graph) and its analyser '…' button were one tall list of 26 rows (Add band x8, Speed x4,
   Resolution x4, Tilt x4, Range x3, Peak line x3). Now one compact solid panel inside #ctxm, built like FabFilter Pro-Q's analyser
   pop-up and Ableton EQ Eight's filter-type icons:
     Add band: 8 icon tiles (4 x 2), each drawing its curve; click adds that band where you right-clicked (same act as before).
     Analyser: Off | Post | Pre+Post switch; under it, when on, one row per setting with a segmented switch:
       Speed, Resolution, Tilt (dB/oct), Range (dB), Peak line (+ a reset button). Settings change at once and the panel stays open,
       so the change can be seen on the graph; Escape or a click outside closes it.
   Cost: built once and reused (one element, kept as the light-engine room), class changes on click only. No timers, no frames,
   no canvas, nothing while closed. The panel is solid (no glass) and matte in the light engine.
   Off switch: UI.peqX=false (the old long list comes back). */
const PEQ={el:null,f:null,items:null,lsp:false,opens:0};
const PEQ_ICO={peaking:'M1 13C8 13 10 4 14 4S20 13 27 13',lowshelf:'M1 5H7C12 5 13 13 18 13H27',highshelf:'M1 13H10C15 13 16 5 21 5H27',
  highpass:'M2 17C5 8 8 5 14 5H27',lowpass:'M1 5H14C20 5 23 8 26 17',notch:'M1 6H11C13 6 13.2 16 14 16S15 6 17 6H27',
  bandpass:'M3 16C9 16 10 4 14 4S19 16 25 16',tilt:'M1 14C9 14 19 4 27 4'};
const PEQ_SHORT={peaking:'Bell',lowshelf:'Low shelf',highshelf:'High shelf',highpass:'Low cut',lowpass:'High cut',notch:'Notch',bandpass:'Band pass',tilt:'Tilt'};
const PEQ_TIP={peaking:'Bell: lifts or cuts around one frequency',lowshelf:'Low shelf: lifts or cuts everything below',highshelf:'High shelf: lifts or cuts everything above',
  highpass:'Low cut: removes the lows (high-pass)',lowpass:'High cut: removes the highs (low-pass)',notch:'Notch: a deep, narrow cut',bandpass:'Band pass: keeps only a band',tilt:'Tilt shelf: tips the whole sound darker or brighter'};
function peqCss(){if(document.getElementById('peqCss'))return;const st=document.createElement('style');st.id='peqCss';st.textContent=
 'html body #ctxm#ctxm.peqM:not(#_a):not(#_b){background:rgb(var(--gtr2,22,24,29))!important;padding:0!important;min-width:0!important;width:auto!important;max-width:none!important;overflow:visible}'+
 '#ctxm.peqM::before,#ctxm.peqM::after{display:none!important}'+
 '#ctxm .peq{position:relative;display:flex;flex-direction:column;gap:7px;padding:9px 10px 10px;width:316px;box-sizing:border-box;font:12px/1.2 var(--ffu,Inter,system-ui,sans-serif);color:#e8eaf0}'+
 '#ctxm .peq .peqh{display:flex;align-items:center;gap:8px;font:var(--ov-lab,600 10.5px/1.2 inherit);letter-spacing:var(--ov-labsp,.04em);text-transform:uppercase;color:var(--ov-amb,#9a9daa);padding:0 2px}'+
 '#ctxm .peq .peqh::after{content:"";flex:1;border-top:1px solid var(--ov-ln,rgba(255,255,255,.1))}'+
 '#ctxm .peq .peqg{display:grid;grid-template-columns:repeat(4,1fr);gap:5px}'+
 '#ctxm .peq button{all:unset;box-sizing:border-box;cursor:pointer;-webkit-user-select:none;user-select:none}'+
 '#ctxm .peq .peqt{display:flex!important;flex-direction:column;align-items:center;justify-content:center;gap:3px;min-height:50px!important;padding:5px 2px 4px!important;border-radius:8px;'+
   'background:linear-gradient(rgba(255,255,255,.075),rgba(255,255,255,.035));border:1px solid rgba(255,255,255,.1);color:#d9dce6;font-size:10.5px;text-align:center;line-height:1.1}'+
 '#ctxm .peq .peqt svg{width:30px;height:18px;flex:none;overflow:visible}'+
 '#ctxm .peq .peqt svg .z{stroke:rgba(255,255,255,.16);stroke-width:1;stroke-dasharray:2 2}'+
 '#ctxm .peq .peqt svg .c{stroke:var(--blf,#7fb0ff);stroke-width:1.8;fill:none;stroke-linecap:round;stroke-linejoin:round}'+
 '#ctxm .peq .peqt:hover,#ctxm .peq .peqt:focus-visible{background:linear-gradient(rgba(255,255,255,.14),rgba(255,255,255,.07));color:#fff;border-color:rgba(255,255,255,.2)}'+
 '#ctxm .peq .peqt:hover svg .c,#ctxm .peq .peqt:focus-visible svg .c{stroke:#fff}'+
 '#ctxm .peq .peqt:focus-visible,#ctxm .peq .peqs button:focus-visible,#ctxm .peq .peqr0:focus-visible{outline:2px solid var(--blf,#4c8dff);outline-offset:1px}'+
 '#ctxm .peq .peqa{display:grid;grid-template-columns:66px 1fr;align-items:center;gap:6px 8px}'+
 '#ctxm .peq .peqa>span{color:#a9adba;font-size:11.5px;white-space:nowrap;padding-left:2px}'+
 '#ctxm .peq .peqa>span small{color:#737888;font-size:10px;margin-left:3px}'+
 '#ctxm .peq [hidden]{display:none!important}'+
 '#ctxm .peq .peqs{display:flex;padding:2px;gap:2px;border-radius:7px;background:rgba(0,0,0,.32)}'+
 '#ctxm .peq .peqs button{flex:1 1 0;min-width:0;display:flex!important;align-items:center;justify-content:center;min-height:22px!important;height:22px;padding:0 3px!important;border-radius:5px;color:#b9bdc9;font-size:11px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}'+
 '#ctxm .peq .peqs button:hover:not(.on){background:rgba(255,255,255,.08);color:#fff}'+
 '#ctxm .peq .peqs button.on{background:linear-gradient(var(--blu1,#3f7cf0),var(--blu2,#2a5fd0));color:#fff;font-weight:600}'+
 '#ctxm .peq .peqpk{display:flex;gap:5px;align-items:center}#ctxm .peq .peqpk .peqs{flex:1}'+
 '#ctxm .peq .peqr0{display:grid!important;place-items:center;width:26px;height:26px;min-height:26px!important;border-radius:7px;background:linear-gradient(rgba(255,255,255,.075),rgba(255,255,255,.035));border:1px solid rgba(255,255,255,.1);color:#cfd3dd}'+
 '#ctxm .peq .peqr0:hover:not([aria-disabled=true]){color:#fff;background:rgba(255,255,255,.14)}#ctxm .peq .peqr0[aria-disabled=true]{opacity:.35;cursor:default}'+
 '#ctxm .peq .peqr0 svg{width:14px;height:14px}'+
 /* light themes: the panel follows the theme's own menu colours */
 'body.light #ctxm .peq,html.light #ctxm .peq{color:#20232b}'+
 'body.fxmin #ctxm .peq .peqt{background:rgba(255,255,255,.06)}';
 document.head.appendChild(st)}
/* the current analyser settings of one EQ (same defaults as task EQS S3) */
function peqCfg(f){const c=f.p.eqs||{};return{an:f.p.an||'post',sp:EQS2.SP[c.sp]?c.sp:'m',res:EQS2.RES[c.res]?c.res:'m',tilt:c.tilt!=null&&EQS3.TILT.includes(+c.tilt)?+c.tilt:4.5,
  rng:EQS3.RNG.includes(c.rng)?c.rng:90,pk:c.pk==='hold'||c.pk==='freeze'?c.pk:'off'}}
const PEQ_ROWS=[['sp','Speed','',[['s','Slow'],['m','Medium'],['f','Fast'],['v','Very fast']],'How quickly the spectrum follows the sound'],
  ['res','Resolution','',[['l','Low'],['m','Medium'],['h','High'],['x','Max']],'Detail of the spectrum (higher shows more detail in the lows)'],
  ['tilt','Tilt','dB/oct',[[0,'0'],[3,'3'],[4.5,'4.5'],[6,'6']],'Tilts the picture so a balanced mix looks flat'],
  ['rng','Range','dB',[[60,'60'],[90,'90'],[120,'120']],'How many dB the spectrum shows from top to bottom']];
function peqHTML(){const seg=(k,opts,tip)=>`<div class="peqs" role="radiogroup" data-tip="${esc(tip)}">${opts.map(([v,l])=>`<button type="button" role="radio" data-peqk="${k}" data-peqv="${v}">${esc(l)}</button>`).join('')}</div>`;
  return `<div class="peqh peqbh">Add band</div><div class="peqg" role="group" aria-label="Add band">${Object.keys(PEQ_SHORT).map(k=>`<button type="button" class="peqt" data-peqb="${k}" data-tip="${esc(PEQ_TIP[k])}" aria-label="Add ${esc(PEQ_SHORT[k])}"><svg viewBox="0 0 28 18" aria-hidden="true"><path class="z" d="M0 9.5H28"/><path class="c" d="${PEQ_ICO[k]}"/></svg>${esc(PEQ_SHORT[k])}</button>`).join('')}</div>
<div class="peqh">Analyser</div><div class="peqa"><span>Spectrum</span>${seg('an',[['off','Off'],['post','Post'],['prepost','Pre+Post']],'Off hides the spectrum; Post shows the sound after the EQ; Pre+Post also shows it before')}</div>
<div class="peqa peqset">${PEQ_ROWS.map(([k,l,u,o,t])=>`<span>${l}${u?`<small>${u}</small>`:''}</span>${seg(k,o,t)}`).join('')}
<span>Peak line</span><div class="peqpk">${seg('pk',[['off','Off'],['hold','Hold'],['freeze','Freeze']],'Hold: the loudest level falls back slowly. Freeze: keeps the loudest level until you reset it')}<button type="button" class="peqr0" data-peqr="1" data-tip="Reset the peak line" aria-label="Reset the peak line"><svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round"><path d="M3 8a5 5 0 1 0 1.5-3.6"/><path d="M3 2.5V5h2.5"/></svg></button></div></div>`}
/* mark the current choices (class changes only) */
function peqSync(){const W=PEQ.el,f=PEQ.f;if(!W||!f)return;const c=peqCfg(f);
  for(const b of W.querySelectorAll('[data-peqk]')){const k=b.dataset.peqk,v=b.dataset.peqv,on=String(c[k])===v;if(b.classList.contains('on')!==on)b.classList.toggle('on',on);b.setAttribute('aria-checked',on)}
  const set=W.querySelector('.peqset'),off=c.an==='off';if(set.hidden!==off)set.hidden=off;
  const r=W.querySelector('.peqr0');r.setAttribute('aria-disabled',c.pk==='off')}
/* fill #ctxm with the panel; items = the menu's own items (Add band acts), or null for the analyser-only '…' button */
function peqShow(f,items,cx,cy){peqCss();if(!PEQ.el){const W=PEQ.el=document.createElement('div');W.className='peq';W.setAttribute('role','group');W.setAttribute('aria-label','Pro EQ');W.innerHTML=peqHTML();W.addEventListener('click',peqClick)}
  PEQ.f=f;PEQ.items=items;PEQ.opens++;const W=PEQ.el,addOn=!!(items&&items.length>1);
  for(const e of W.querySelectorAll('.peqbh,.peqg'))e.hidden=!addOn;
  ctxm.classList.add('peqM');ctxm.replaceChildren(W);peqSync();
  const z=ZOOM||1,r=ctxm.getBoundingClientRect();ctxm.style.left=clamp(cx,4,innerWidth-r.width-6)/z+'px';ctxm.style.top=clamp(cy,4,innerHeight-r.height-6)/z+'px';
  if(!PEQ.lsp&&window.LSP_HOOKS&&LSP_HOOKS.room){PEQ.lsp=true;try{LSP_HOOKS.material('#ctxm .peq','matte');LSP_HOOKS.relief('#ctxm .peq .peqt,#ctxm .peq .peqr0',2);LSP_HOOKS.relief('#ctxm .peq .peqs',-2);
    LSP_HOOKS.room({sel:'#ctxm .peq',lit:'#ctxm .peq .peqs button.on',own:true,matte:true})}catch(e){}}
  try{window.LSP_HOOKS&&LSP_HOOKS.touch&&LSP_HOOKS.touch()}catch(e){}
  const fb=W.querySelector(addOn?'.peqt':'.peqs button.on');if(fb)fb.focus({preventScroll:true})}
function peqClick(e){const f=PEQ.f;if(!f)return;const b=e.target.closest('button');if(!b)return;e.stopPropagation();
  if(b.dataset.peqb){const i=Object.keys(EQT).indexOf(b.dataset.peqb),it=PEQ.items&&PEQ.items[i+1];closeMenu();if(it&&it.act)it.act();return}
  if(b.dataset.peqr){if(b.getAttribute('aria-disabled')==='true')return;const s=EQS2.st.get(String(f.id));if(s)s.post.K.fill(EQS2.FL);try{changed(false)}catch(er){}return}
  const k=b.dataset.peqk;if(!k)return;let v=b.dataset.peqv;if(String(peqCfg(f)[k])===v)return;
  if(k==='an'){pushUndo();f.p.an=v;f.p.anU=v==='off'?1:0;changed(false);try{renderFx()}catch(er){}}
  else{if(k==='tilt'||k==='rng')v=+v;eqsSet(f,k,k==='pk'&&v==='off'?undefined:v)}
  peqSync();try{window.LSP_HOOKS&&LSP_HOOKS.touch&&LSP_HOOKS.touch()}catch(er){}}
/* take over the EQ's menu (right-click on the empty graph) and the analyser '…' button */
{const _om=openMenu;openMenu=function(cx,cy,items){ctxm.classList.remove('peqM');const M=EQS3.menu;
  if(UI.peqX!==false&&M&&Array.isArray(items)&&items[0]&&items[0].head==='Add band'&&performance.now()-M.at<300){
    try{const f=eqsFxById(M.id);if(f){EQS3.menu=null;const r=_om.call(this,cx,cy,items.slice(0,1+Object.keys(EQT).length));peqShow(f,items,cx,cy);return r}}catch(err){console.error('task PEQ',err)}}
  return _om.call(this,cx,cy,items)}}
{const _em=eqsMenu;eqsMenu=function(f,x,y){if(UI.peqX===false)return _em.apply(this,arguments);EQS3.opens++;openMenu(x,y,[{head:'Analyser'}]);peqShow(f,null,x,y)}}
window.PEQ=PEQ;
/* ===== end task PEQ ===== */
