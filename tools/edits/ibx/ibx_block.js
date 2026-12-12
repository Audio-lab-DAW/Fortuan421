/* ===== task IBX (12 Dec 2026, Ilja: "remove the mini instrument on the bottom right in the instrument browser, and also remove
   that whole side. We will integrate the instrument browser into the devices ... come up as a fast 200 millisecond animation from
   the bottom, from behind the devices ... the devices will pick live as you press on it ... double click on the instrument to pick
   it, or click add, and then the instrument browser will slide again behind the devices ... I do still want the cards system ...
   an almost full screen experience ... the whole browser system should be one system for effects and for instruments"):
   - one drawer for instruments and effects (a switch in its bar). It sits in a clip box whose bottom edge is the top of the devices
     panel and slides up in 200 ms (a CSS transform, nothing per frame), so it comes out from behind the devices; it slides back
     when it closes. No floating piano, no Piano button, no preview side (waveform, preset list, tempo switch, device picture):
     the device itself is in the devices panel, live, with its preset box (the preset wheel, task DS-B2/PR 406).
   - every pick is live on the track (task D's change visit). Adding a new instrument makes the track at the first pick and
     swaps it on later picks; Add or a double-click keeps it (one undo step), Cancel / Esc / the cross takes it away again.
   - List is a grid of tiles with the categories as a row of pills; arrow keys walk the grid. Cards fills nearly the whole window.
   Off switch: UI.ibxOn=false (then reload). Costs nothing while closed: no loop, no timer, no observer. ===== */
const IBX={on:()=>UI.ibxOn!==false,busy:0};
const ibxOpen=()=>IBX.on()&&!!ib&&!$('#ib').hidden;
function ibxCss(){if(document.getElementById('ibxCss'))return;const st=document.createElement('style');st.id='ibxCss';st.textContent=
 `#ibxBar{display:none}`
+`body.ibx #ib{left:var(--ibxL,0px)!important;top:var(--ibxT,120px)!important;right:auto!important;bottom:auto!important;width:var(--ibxW,100vw);height:var(--ibxH,420px);display:block!important;overflow:hidden;visibility:visible;transition:visibility 0s}`
+`body.ibx #ib[hidden]{visibility:hidden;transition:visibility 0s .2s}`
+`body.ibx #ib>.sheet{position:absolute!important;inset:0;width:auto!important;height:auto!important;max-width:none!important;max-height:none!important;min-width:0!important;min-height:0!important;translate:none!important;margin:0;`
 +`display:grid!important;grid-template-rows:46px minmax(0,1fr)!important;grid-template-columns:minmax(0,1fr)!important;place-items:stretch!important;place-content:stretch!important;padding:0!important;gap:0!important;border-radius:14px 14px 0 0;border:1px solid rgba(255,255,255,.12);border-bottom:0;background:#0c0e13!important;`
 +`transform:translate3d(0,102%,0);transition:transform .2s cubic-bezier(.2,.75,.25,1)}`
+`body.ibx #ib:not([hidden])>.sheet{transform:none}`
+`body.ibx #ib[hidden]>.sheet{pointer-events:none}`
+`body.ibx #ib.ibxcards>.sheet{border-radius:14px;border-bottom:1px solid rgba(255,255,255,.12)}`
+`body.ibx #ib>.sheet>.sh,body.ibx #ib>.sheet>.sf,body.ibx #ib>.sheet>.rzh,body.ibx #ibTry,body.ibx #ibTeth,body.ibx #lfPiano,body.ibx #ibOrg{display:none!important}`
/* the bar */
+`body.ibx #ibxBar{display:flex;align-items:center;gap:12px;padding:0 12px 0 12px;position:relative;min-width:0;border-bottom:1px solid rgba(255,255,255,.07);background:linear-gradient(#181b24,#10131a);border-radius:13px 13px 0 0}`
+`#ibxBar::before{content:'';position:absolute;left:50%;top:4px;width:46px;height:4px;margin-left:-23px;border-radius:2px;background:rgba(255,255,255,.14)}`
+`#ibxBar .ibxseg{display:inline-flex;flex:none;padding:2px;gap:2px;border-radius:9px;background:rgba(0,0,0,.5);border:1px solid rgba(255,255,255,.08)}`
+`#ibxBar .ibxseg button{border:0;background:none;color:#99a0ae;font:600 12px/1 Inter,system-ui,sans-serif;padding:7px 14px;border-radius:7px;cursor:pointer;min-height:0;height:auto}`
+`#ibxBar .ibxseg button:hover{color:#fff}#ibxBar .ibxseg button.on{background:#2b3244;color:#fff}`
+`#ibxCtx{flex:0 1 auto;font-weight:600;color:#eceef4;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;min-width:0}`
+`#ibxCtx:empty{display:none}`
+`#ibxHint{flex:0 10 auto;color:#7c8391;font-size:11.5px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;min-width:0}`
+`#ibxBar .ibsp{flex:1 1 0}`
+`#ibxBar #ibCancel,#ibxBar #ibAdd{flex:none;height:30px;padding:0 16px;border-radius:8px;margin:0}`
+`#ibxBar #ibAdd{min-width:74px;font-weight:700}`
/* list: search at the left, the categories as pills, the entries as a grid of tiles */
+`body.ibx #ib .ibwrap{min-height:0}`
+`body.ibx #ib .ibnav.dsbnav{position:absolute;top:0;left:0;right:auto;width:262px;height:50px;padding:10px 6px 0 12px;background:none;border:0;z-index:3}`
+`body.ibx #ib .ibnav .ibttl,body.ibx #ib .ibnav .dsbkeys,body.ibx #ib .ibnav #dsbView,body.ibx #ib .ibnav .ibx2,body.ibx #ib .ibnav.dsbnav .ibsp{display:none!important}`
+`body.ibx #ib .ibnav.dsbnav .dsbq{flex:1 1 auto;width:auto;max-width:none;height:32px;border-radius:9px}`
+`body.ibx #ib #ibPlane.dsbcat{display:block!important;inset:0!important}`
+`body.ibx #ib #ibPlane.dsbcat>.dsbpv,body.ibx #ib #ibPlane.dsbcat>.acxgut,body.ibx #ib #ibPlane.dsbcat .dsbhd{display:none!important}`
+`body.ibx #ib #ibPlane.dsbcat>.dsbside{position:absolute;top:0;left:266px;right:0;height:50px;display:flex;flex-direction:row;align-items:center;gap:6px;padding:10px 12px 0 0;overflow-x:auto;overflow-y:hidden;border:0;background:none;scrollbar-width:none}`
+`body.ibx #ib #ibPlane.dsbcat>.dsbside button{flex:none;width:auto;display:inline-flex;align-items:center;gap:7px;height:30px;padding:0 12px;border-radius:15px;border:1px solid rgba(255,255,255,.09);background:rgba(255,255,255,.04);color:#c9cdd8;font-weight:600;white-space:nowrap}`
+`body.ibx #ib #ibPlane.dsbcat>.dsbside button:hover{background:rgba(255,255,255,.09);color:#fff}`
+`body.ibx #ib #ibPlane.dsbcat>.dsbside button.on{background:color-mix(in srgb,var(--gc) 30%,#12151c);border-color:var(--gc);color:#fff}`
+`body.ibx #ib #ibPlane.dsbcat>.dsbside button.none{opacity:.38}`
+`body.ibx #ib #ibPlane.dsbcat>.dsbside button>i{flex:none;width:8px;height:8px;border-radius:50%;background:var(--gc)}`
+`body.ibx #ib #ibPlane.dsbcat>.dsbside button>small{opacity:.6;font-weight:500;margin:0}`
+`body.ibx #ib #ibPlane.dsbcat>.dsbmain{position:absolute;inset:56px 0 0 0;display:block;border:0}`
+`body.ibx #ib #dsbRows{display:grid;grid-template-columns:repeat(auto-fill,minmax(236px,1fr));grid-auto-rows:54px;gap:7px;align-content:start;height:100%;overflow-y:auto;overflow-x:hidden;padding:2px 12px 14px}`
+`body.ibx #ib #ibPlane #dsbRows .ibc.dsbr{position:relative;display:grid;grid-template-columns:34px minmax(0,1fr);grid-template-rows:auto auto;column-gap:11px;row-gap:2px!important;align-content:center;height:54px;min-height:54px;margin:0;padding:0 34px 0 10px;border-radius:11px;border:1px solid rgba(255,255,255,.07);background:linear-gradient(rgba(255,255,255,.055),rgba(255,255,255,.025));cursor:pointer}`
+`body.ibx #ib #ibPlane #dsbRows .ibc.dsbr>:first-child{grid-row:1/3;grid-column:1;width:34px;height:34px;align-self:center}`
+`body.ibx #ib #ibPlane #dsbRows .ibc.dsbr>b{grid-row:1;grid-column:2;align-self:end;font-size:13px;line-height:1.2;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;min-width:0}`
+`body.ibx #ib #ibPlane #dsbRows .ibc.dsbr>small{grid-row:2;grid-column:2;align-self:start;font-size:11px;line-height:1.25;color:#8a90a0;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;min-width:0}`
+`body.ibx #ib #ibPlane #dsbRows .ibc.dsbr>.dsbtg,body.ibx #ib #ibPlane #dsbRows .ibc.dsbr>.dsbk{display:none}`
+`body.ibx #ib #ibPlane #dsbRows .ibc.dsbr::after{content:'';position:absolute;right:12px;top:50%;width:8px;height:8px;margin-top:-4px;border-radius:50%;border:1.5px solid rgba(255,255,255,.16)}`
+`body.ibx #ib #ibPlane #dsbRows .ibc.dsbr:hover{border-color:rgba(255,255,255,.2);background:linear-gradient(rgba(255,255,255,.09),rgba(255,255,255,.045))}`
+`body.ibx #ib #ibPlane #dsbRows .ibc.dsbr.on{border-color:var(--gc);background:linear-gradient(color-mix(in srgb,var(--gc) 34%,#11141b),color-mix(in srgb,var(--gc) 16%,#11141b))}`
+`body.ibx #ib #ibPlane #dsbRows .ibc.dsbr.on>small{color:#c5cad6}`
+`body.ibx #ib #ibPlane #dsbRows .ibc.dsbr.on::after{background:var(--gc);border-color:#fff}`
+`body.ibx #ib #dsbRows .dsbnone{grid-column:1/-1;margin:18px 4px;color:#8a90a0}`
/* cards: the plane keeps its own bar of groups, without the title and the old buttons */
+`body.ibx #ib .ibnav:not(.dsbnav){background:linear-gradient(rgba(12,14,19,.96),rgba(12,14,19,.8))}`;
 document.head.appendChild(st)}
/* where the drawer sits: over the devices panel in the list, nearly the whole window for the cards. Read once when it opens or the window changes. */
function ibxPlace(){const m=$('#ib');if(!m)return;const z=ZOOM||1,W=innerWidth/z,H=innerHeight/z,cards=UI.ibView==='cards';let L,T,w,h;
  if(cards){L=8;T=8;w=W-16;h=H-16}
  else{const fx=$('#fx'),r=fx&&!fx.classList.contains('collapsed')?fx.getBoundingClientRect():null;
    if(r&&r.height>60&&r.top/z>170){const b=r.top/z;L=r.left/z;w=r.width/z;h=Math.min(b-40,470);T=b-h}
    else{w=Math.min(W-16,1500);L=(W-w)/2;h=Math.min(470,H-60);T=H-h}}
  const s=m.style;s.setProperty('--ibxL',Math.round(L)+'px');s.setProperty('--ibxT',Math.round(T)+'px');s.setProperty('--ibxW',Math.round(w)+'px');s.setProperty('--ibxH',Math.round(h)+'px');m.classList.toggle('ibxcards',cards)}
function ibxBarSync(){const b=$('#ibxBar');if(!b||!ib)return;const fx=ib.mode==='fx',cards=UI.ibView==='cards';
  for(const x of b.querySelectorAll('[data-ibxm]'))x.classList.toggle('on',(x.dataset.ibxm==='fx')===fx);for(const x of b.querySelectorAll('[data-ibxv]'))x.classList.toggle('on',(x.dataset.ibxv==='cards')===cards);
  let T=$('#ibT').textContent.replace(/^(Instrument|Effects) Browser( · )?/,'');
  if(CHG&&CHG.add&&CHG.mode==='inst')T='New track · '+(ib.sel?ibName(ib.sel):'');else if(!T)T=fx?'':'New track';else if(fx&&!/^(replace|change) /.test(T))T='Add to '+T;else T=T[0].toUpperCase()+T.slice(1);
  const c=$('#ibxCtx');if(c.textContent!==T)c.textContent=T}
/* the devices panel shows the device that is being picked (task D emptied it: 'Being changed in the browser') */
function ibxStrip(){if(!ibxOpen()||UI.ibView==='cards')return;try{renderFx();const C=CHG,D=C&&(C.mode==='fx'?fxin.querySelector('.dev[data-d=fx][data-id="'+C.id+'"]'):fxin.querySelector('.dev[data-d=inst]'));if(D)D.scrollIntoView({block:'nearest',inline:'nearest'})}catch(e){console.warn('task IBX strip',e)}}
/* a new instrument: the first pick makes the track (or, from the Push's Device list on an instrument track, starts a change of that track) */
function ibxAddLive(){if(!ib||ib.mode!=='inst'||ib.chg||CHG||ib.track||!ib.sel||$('#ib').hidden||!PRESETS[ib.sel])return;const k=ib.sel;try{ensureCtx()}catch(e){}
  let pd=null;try{pd=PBR.inM&&pbrDevsOpen().some(d=>d.p1&&d.p1.br&&d.p1.br.kind==='dev')?curT():null}catch(e){}
  if(pd&&pd.kind==='inst'&&pd.inst&&PRESETS[pd.inst.preset]&&S.tracks.includes(pd)){const t=pd,k0=t.inst.preset;if(!NODES.get(t.id))syncGraph();
    CHG={mode:'inst',t,key:k0,cur:k0,id:null,id0:null,orig:JSON.stringify(t.inst),snap:undoSnap(),top:UNDO[UNDO.length-1],redo:REDO,n:0,blank:1,name:t.name,tt:0,ibx:1};
    const ft=ibMkTrack(k0);ft.inst=t.inst;ITRK.set(t.inst,t);ib.t=ft;ib.chg=1;return}
  const snap=undoSnap(),top=UNDO[UNDO.length-1],sel0=selT,t=mkTrack('inst',k);try{DV5.q=DV5.q.filter(x=>x!==t.inst)}catch(e){}/* it stays open: its preset box is where the presets are picked */S.tracks.splice(clamp(ib.idx??S.tracks.length,0,S.tracks.length),0,t);selT=t.id;
  CHG={mode:'inst',t,key:'',cur:k,id:null,id0:null,orig:'',snap,top,redo:REDO,n:0,blank:1,name:t.name,tt:0,add:1,ibx:1,sel0};
  const ft=ibMkTrack(k);ft.inst=t.inst;ITRK.set(t.inst,t);ib.t=ft;ib.chg=1;changed(true);const a=$('#ibAdd');if(a)a.disabled=false}
function ibxMode(m){if(!ibxOpen()||ib.mode===m||IBX.busy)return;const t=CHG?CHG.t:(ib.track||curT());
  if(m==='fx'&&(!t||(t!==MSTO&&!S.tracks.includes(t)))){toast('Pick an instrument first: effects go on a track.');return}
  IBX.busy=1;try{if(CHG)chgEnd(true);DSB.q='';DSB.cat=-1;if(m==='fx')openFxBrowser(t);else if(t&&t!==MSTO&&t.kind==='inst'&&t.inst&&PRESETS[t.inst.preset])openBrowser(t);else openBrowser(null)}finally{IBX.busy=0}}
function ibxView(v){if(!ibxOpen()||(UI.ibView==='cards')===(v==='cards'))return;UI.ibView=v;IBX.cz=0;saveUI();IBLAY=null;const l=$('#ibList');l.dataset.k='';l.dataset.k2='';renderIB();
  if(v!=='cards')ibxStrip()}
/* cards: packed as wide as the window at a size you can read and play (half size), more below; Fit still shows them all */
const IBXZ=.5;
function ibxCardsFit(){const v=$('#ibList');if(!v||!IBLAY||!ibxOpen()||UI.ibView!=='cards')return;const W=v.clientWidth,H=v.clientHeight-NAVH,fa=Math.min((W-24)/IBLAY.w,(H-20)/IBLAY.h);IBV2.z=clamp(Math.max(fa,IBXZ),.2,1);IBV2.x=Math.max(12,(W-IBLAY.w*IBV2.z)/2);IBV2.y=NAVH+8;ibApply()}
/* arrow keys walk the grid of tiles */
function ibxNav(dx,dy){const R=[...document.querySelectorAll('#dsbRows .dsbr')];if(!R.length)return;let i=R.findIndex(r=>r.dataset.k===ib.sel);
  if(i<0)i=0;else{let cols=1;while(cols<R.length&&R[cols].offsetTop===R[0].offsetTop)cols++;const j=i+dx+dy*cols;if(j<0||j>=R.length)return;i=j}
  const n=R[i];if(!n||n.dataset.k===ib.sel)return;n.click();n.scrollIntoView({block:'nearest'})}
function ibxInit(){if(!IBX.on()||document.getElementById('ibxBar'))return;ibxCss();const sh=$('#ib .sheet'),wrap=sh&&sh.querySelector('.ibwrap');if(!wrap)return;
  const b=document.createElement('div');b.id='ibxBar';
  b.innerHTML=`<div class="ibxseg" role="tablist" aria-label="What to browse"><button data-ibxm="inst" data-al="browser.instruments" title="Instruments: a click puts one on the track, live">Instruments</button><button data-ibxm="fx" data-al="browser.effects" title="Effects for this track: a click puts one on the track, live">Effects</button></div>`
   +`<b id="ibxCtx"></b><span id="ibxHint">Click: hear it on the track · Double-click or Enter keeps it · Esc puts things back · Presets: the preset box on the device</span><span class="ibsp"></span>`
   +`<div class="ibxseg" role="tablist" aria-label="View"><button data-ibxv="list" data-al="browser.viewList" title="A compact grid over the devices">List</button><button data-ibxv="cards" data-al="browser.viewCards" title="Every device as a large live card, nearly the whole window">Cards</button></div>`;
  sh.insertBefore(b,wrap);b.append($('#ibCancel'),$('#ibAdd'));document.body.classList.add('ibx');
  b.addEventListener('click',e=>{const m=e.target.closest('[data-ibxm]'),v=e.target.closest('[data-ibxv]');if(m)ibxMode(m.dataset.ibxm);else if(v)ibxView(v.dataset.ibxv)});
  addEventListener('resize',()=>{if(ibxOpen())ibxPlace()});
  /* a click in the arrangement or on the track headers closes the drawer and keeps what is on the track */
  document.addEventListener('pointerdown',e=>{if(!ibxOpen()||e.button||!e.target.closest||!e.target.closest('#arr,#arrBack,#arrPhW,#hdrcol'))return;if(chgOn())chooseIB();else $('#ib').hidden=true},true);
  {const pre=()=>{if(!IBX.on())return;if($('#ib').hidden)UI.ibView='list';try{if($('#fx').classList.contains('collapsed'))devHide(false)}catch(e){}},
    aft=r=>{if(IBX.on()&&!$('#ib').hidden)try{if(kbOn()){const a=document.activeElement;if(a&&a.id==='dsbQ')a.blur()}}catch(e){}return r};
   const _ob=openBrowser,_of=openFxBrowser,_co=chgOpen;openBrowser=function(){pre();return aft(_ob.apply(this,arguments))};openFxBrowser=function(){pre();return aft(_of.apply(this,arguments))};chgOpen=function(){pre();return aft(_co.apply(this,arguments))}}
  /* no arrow from the button that opened it (it was redrawn every frame while the browser was open) */
  {const _os=ibOriginSet;ibOriginSet=function(){if(!IBX.on())return _os.apply(this,arguments);IBORG=null;cancelAnimationFrame(IBRAF)}}
  {const _r=renderIB;renderIB=function(){if(!IBX.on())return _r.apply(this,arguments);if(!$('#ib').hidden)ibxPlace();const r=_r.apply(this,arguments);ibxBarSync();return r}}
  {const _t=renderIBTry;renderIBTry=function(){if(!IBX.on())return _t.apply(this,arguments);const c0=CHG;try{ibxAddLive()}catch(e){console.warn('task IBX add',e)}const r=_t.apply(this,arguments);if(CHG&&CHG!==c0&&CHG.mode==='fx')ibxStrip();ibxBarSync();return r}}
  {const _s=chgSwap;chgSwap=function(k){const C=CHG;if(IBX.on()&&C)C.blank=1;const r=_s.apply(this,arguments);if(IBX.on()){if(C&&C.add&&C.mode==='inst'&&PRESETS[k]&&C.t.name!==PRESETS[k].name){C.t.name=PRESETS[k].name;try{renderHeaders()}catch(e){}}ibxStrip()}return r}}
  {const _e=chgEnd;chgEnd=function(keep){const C=CHG;if(!C||!C.add||C.mode!=='inst')return _e.apply(this,arguments);
    if(keep){const r=_e.apply(this,arguments);try{toast(C.t.name+' added. Double-click its lane to add a MIDI clip.',{track:C.t.id})}catch(e){}return r}
    CHG=null;clearTimeout(C.tt);if(ib)ib.chg=0;const i=S.tracks.indexOf(C.t);if(i<0)return;
    if(C.top===undefined||UNDO.includes(C.top))while(UNDO.length&&UNDO[UNDO.length-1]!==C.top)UNDO.pop();REDO=C.redo;
    S.tracks.splice(i,1);selT=S.tracks.some(x=>x.id===C.sel0)?C.sel0:(S.tracks[0]?S.tracks[0].id:null);changed(true)}}
  /* no preview side: only the chosen tile is marked; nothing is measured or drawn for it */
  {const _p=dsB1PvSync;dsB1PvSync=function(){if(!IBX.on())return _p.apply(this,arguments);if(!$('#dsbRows')||!dsB1Cat())return;const k=ib.sel||'';for(const r of document.querySelectorAll('#dsbRows .dsbr')){const on=r.dataset.k===k;r.classList.toggle('on',on);r.setAttribute('aria-selected',on)}}}
  {const _w=dsB1WaveSoon;dsB1WaveSoon=function(){if(!IBX.on())return _w.apply(this,arguments)}}
  {const _ps=dsB1PreSet;dsB1PreSet=function(){const r=_ps.apply(this,arguments);if(IBX.on()&&chgOn())ibxStrip();return r}}
  {const _sq=ibSquare;ibSquare=function(items,gap){if(!ibxOpen()||UI.ibView!=='cards'||ib.mode==='fx'||!items.length)return _sq.apply(this,arguments);
    const v=$('#ibList'),mw=Math.max(...items.map(i=>i.w)),grp=UI.ibGroups!==false&&!items[0].its;return ibPack(items,Math.max(mw,((v?v.clientWidth:1400)-24)/IBXZ-(grp?22:0)),gap)}}
  /* the cards keep their size and place while you click through them (they jumped to 90 % on every pick) */
  {const _fi=ibFitInst;ibFitInst=function(all){if(all||!ibxOpen()||UI.ibView!=='cards')return _fi.apply(this,arguments);if(IBX.cz)ibApply();else{IBX.cz=1;ibxCardsFit()}}}
  {const _st=dsB1Step,_pp=dsB1PreStep;dsB1Step=function(d){if(!IBX.on())return _st.apply(this,arguments);if(DSM.el)dsmMove(d,'Y');else ibxNav(0,d)};dsB1PreStep=function(d){if(!IBX.on())return _pp.apply(this,arguments);if(DSM.el)dsmMove(d,'X');else ibxNav(d,0)}}
  /* while the preset wheel is open over the drawer, the arrows and Enter are the wheel's (the browser's key handlers run first) */
  {const _cn=chgNav;chgNav=function(key){if(IBX.on()&&DSM.el){dsmMove(key==='ArrowRight'||key==='ArrowDown'?1:-1,key==='ArrowLeft'||key==='ArrowRight'?'X':'Y');return}return _cn.apply(this,arguments)}}
  {const _ch=chooseIB;chooseIB=function(){if(IBX.on()&&DSM.el&&IBX.key){dsmClose(true);return}return _ch.apply(this,arguments)}}
  addEventListener('keydown',e=>{IBX.key=e.key==='Enter'},true);addEventListener('pointerdown',()=>{IBX.key=0},true)}
try{ibxInit()}catch(e){console.warn('task IBX',e)}
/* ===== end task IBX ===== */
