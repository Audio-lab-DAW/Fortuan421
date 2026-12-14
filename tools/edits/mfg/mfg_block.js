/* ===== task MFG (Mixer add-effect grid, Ilja 14 Dec 2026) =====
   Right-click on a Mixer strip / devices panel, or "+ Add effect": all effects as slot tiles in columns
   (like the Mixer's device slots), Pinned first, then Your plug-ins (VST3), then the built-in devices by kind.
   Built on open, nothing runs while closed (no timers, no canvas, no light-engine hooks). Pins in UI.mfgPin.
   Off switch: UI.mfgOff=true + reload (old menu comes back). Also: #ctxm gets a solid floor so menus over the
   Mixer stay readable when the glass copy has a hole there. */
const MFG={el:null,t:null,q:'',x:0,y:0};
const MFG_COL={'Dynamics':'#ff9a3c','EQ & filter':'#f5c84c','Space & time':'#4cc9f0','Colour & distortion':'#ff6b6b','Modulation':'#3ecf8e','Pitch & voice':'#e58cff','MIDI':'#b583ff','Utility':'#9aa6b8','More':'#8a93a6'};
const MFG_PIN='<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M9 4h6l-1 6 4 4H6l4-4z"/><path d="M12 14v6"/></svg>';
function mfgCss(){if(document.getElementById('mfgCss'))return;const st=document.createElement('style');st.id='mfgCss';st.textContent=
 'html body #ctxm{background:rgba(var(--gtr2),max(var(--ga),.94))}'+
 '#mfg{position:fixed;z-index:9790;display:flex;flex-direction:column;gap:8px;padding:10px 12px 12px;border-radius:14px;background:rgb(var(--gtr2,22,24,29));color:#e8eaf0;border:1px solid rgba(255,255,255,.14);box-shadow:0 22px 60px rgba(0,0,0,.6),inset 0 1px 0 rgba(255,255,255,.08);max-width:calc(100vw - 16px);box-sizing:border-box;font:var(--fs2,12px)/1.25 var(--ffu,Inter,system-ui,sans-serif)}'+
 '#mfg[hidden]{display:none}'+
 '#mfg .mfgh{display:flex;align-items:center;gap:8px;min-height:26px}'+
 '#mfg .mfgh b{font-weight:600;white-space:nowrap}#mfg .mfgh small{opacity:.55;white-space:nowrap}'+
 '#mfg .mfgq{flex:1;min-width:120px;max-width:260px;margin-left:auto;height:26px;box-sizing:border-box;padding:0 9px;border-radius:7px;border:1px solid rgba(255,255,255,.14);background:rgba(0,0,0,.3);color:#fff;font:inherit;outline:none}'+
 '#mfg .mfgq:focus{border-color:var(--blf,#4c8dff)}'+
 '#mfg .mfgb{height:26px;padding:0 10px;border-radius:7px;border:1px solid rgba(255,255,255,.12);background:rgba(255,255,255,.06);color:#e8eaf0;font:inherit;cursor:pointer;white-space:nowrap}'+
 '#mfg .mfgb:hover{background:rgba(255,255,255,.12)}'+
 '#mfg .mfgw{display:flex;gap:6px;overflow:auto;align-items:flex-start;padding-bottom:2px}'+
 '#mfg .mfgc{flex:none;width:var(--mfgw,150px);display:flex;flex-direction:column;gap:3px;padding:6px;border-radius:10px;background:rgba(0,0,0,.24);box-shadow:inset 0 1px 2px rgba(0,0,0,.45),inset 0 -1px 0 rgba(255,255,255,.04)}'+
 '#mfg .mfgc>i{display:block;font-style:normal;font-size:var(--fs1,11px);font-weight:600;letter-spacing:.02em;color:color-mix(in srgb,var(--k) 70%,#fff);padding:1px 2px 4px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;min-height:14px}'+
 '#mfg .mfgc.mfgpin{background:color-mix(in srgb,var(--blf,#4c8dff) 12%,rgba(0,0,0,.24))}'+
 '#mfg .mfgt{position:relative;display:flex;align-items:center;gap:6px;height:26px;padding:0 6px 0 7px;border-radius:6px;border:1px solid color-mix(in srgb,var(--k) 38%,transparent);background:linear-gradient(180deg,color-mix(in srgb,var(--k) 20%,#1b1d23),color-mix(in srgb,var(--k) 11%,#14161b));color:#eef0f5;font:inherit;text-align:left;cursor:pointer;box-shadow:inset 0 1px 0 rgba(255,255,255,.09),0 1px 1px rgba(0,0,0,.35)}'+
 '#mfg .mfgt:hover,#mfg .mfgt.mfgsel{background:linear-gradient(180deg,color-mix(in srgb,var(--k) 34%,#1b1d23),color-mix(in srgb,var(--k) 20%,#14161b));border-color:color-mix(in srgb,var(--k) 65%,transparent)}'+
 '#mfg .mfgt:focus-visible{outline:2px solid var(--blf,#4c8dff);outline-offset:1px}'+
 '#mfg .mfgt .sfi{display:grid;place-items:center;width:13px;height:13px;flex:none;color:color-mix(in srgb,var(--k) 80%,#fff)}#mfg .mfgt .sfi svg{width:13px;height:13px}'+
 '#mfg .mfgt .plogo{border-radius:3px;flex:none}'+
 '#mfg .mfgt .sfn{flex:1;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}'+
 '#mfg .mfgt u{display:none;place-items:center;width:18px;height:18px;flex:none;border-radius:4px;color:rgba(255,255,255,.55);text-decoration:none}#mfg .mfgt u svg{width:12px;height:12px}'+
 '#mfg .mfgt:hover u{display:grid}#mfg .mfgt u:hover{background:rgba(255,255,255,.14);color:#fff}'+
 '#mfg .mfgt.on u{display:grid;color:var(--blf,#4c8dff)}#mfg .mfgt.on u svg{fill:currentColor}'+
 '#mfg .mfgn{font-size:var(--fs1,11px);opacity:.6;padding:2px 3px;white-space:normal}'+
 '#mfg .mfgf{font-size:var(--fs1,11px);opacity:.5}'+
 'body.lt #mfg,html.lt #mfg{color:#1a1c22}';
 document.head.appendChild(st)}
mfgCss();
function mfgPins(){const p=Array.isArray(UI.mfgPin)?UI.mfgPin:[];return p.filter(k=>FXDEF[k])}
function mfgPinTog(k){const p=Array.isArray(UI.mfgPin)?UI.mfgPin.slice():[];const i=p.indexOf(k);if(i>=0)p.splice(i,1);else p.push(k);UI.mfgPin=p;try{saveUI()}catch(e){}mfgPaint()}
function mfgLists(){const plug=[],used=new Set(['vst3']),cats=[];
  for(const k of Object.keys(FXDEF)){if(FXDEF[k]&&FXDEF[k].nbv){plug.push(k);used.add(k)}}
  for(const[c,ks] of FXCAT){const L=ks.filter(k=>FXDEF[k]&&!used.has(k));L.forEach(k=>used.add(k));if(L.length)cats.push([c,L])}
  const rest=Object.keys(FXDEF).filter(k=>!used.has(k)&&FXDEF[k]&&FXDEF[k].name);if(rest.length)cats.push(['More',rest]);
  return{plug,cats}}
function mfgCatOf(k){if(FXDEF[k]&&FXDEF[k].nbv)return'Your plug-ins';for(const[c,ks] of FXCAT)if(ks.includes(k))return c;return'More'}
function mfgTile(k,col,pins){const d=FXDEF[k],on=pins.includes(k),pl=d.nbv;
  return`<button class="mfgt${on?' on':''}" data-k="${esc(k)}" style="--k:${col}" title="${esc(d.name)}: click to add${pl?' (VST3, plays through 421Thalamus)':''}. Shift-click adds and keeps this open. Right-click or the pin to pin it to the top.">`+
    (pl?`<span class="sfi">${typeof logoSvg==='function'?logoSvg(k,13):''}</span>`:`<span class="sfi">${fxIcon(k)}</span>`)+`<span class="sfn">${esc(d.name)}</span><u data-pin="1" title="${on?'Unpin':'Pin to the top'}">${MFG_PIN}</u></button>`}
function mfgPaint(){const el=MFG.el,t=MFG.t;if(!el||el.hidden||!t)return;
  const q=MFG.q.trim().toLowerCase(),hit=k=>!q||(FXDEF[k].name+' '+k+' '+mfgCatOf(k)).toLowerCase().includes(q);
  const pins=mfgPins(),{plug,cats}=mfgLists(),z=ZOOM||1;
  const rows=Math.max(4,Math.min(14,Math.floor((innerHeight/z*.78-90)/29)));   /* as many tile rows as fit the window */
  const cols=[];const split=(name,col,ks,cls)=>{for(let i=0;i<ks.length;i+=rows)cols.push({name:i?'':name,col,ks:ks.slice(i,i+rows),cls})};
  const P=pins.filter(hit);if(P.length)split('Pinned','#4c8dff',P,'mfgpin');
  const pl=plug.filter(hit);
  if(pl.length)split('Your plug-ins','#8fa6c4',pl,'');
  else if(!q)cols.push({name:'Your plug-ins',col:'#8fa6c4',ks:[],cls:'',note:(typeof nbApi==='function'&&nbApi())?'No VST3 effects scanned yet.':'Your VST3 plug-ins show here in the Mac and Windows app.'});
  for(const[c,ks] of cats){const L=ks.filter(hit);if(L.length)split(c,MFG_COL[c]||'#8a93a6',L,'')}
  const scan=typeof nbApi==='function'&&nbApi()&&typeof nbVstOpen==='function';
  el.querySelector('.mfgw').innerHTML=cols.map(c=>`<div class="mfgc ${c.cls}" style="--k:${c.col}"><i>${esc(c.name)||'&nbsp;'}</i>${c.ks.map(k=>mfgTile(k,c.cls==='mfgpin'?(MFG_COL[mfgCatOf(k)]||'#8fa6c4'):c.col,pins)).join('')}${c.note?`<div class="mfgn">${esc(c.note)}</div>`+(scan?'<button class="mfgb" data-scan="1">Scan plug-ins…</button>':''):''}</div>`).join('')||'<div class="mfgn">Nothing matches.</div>';
  mfgPlace()}
function mfgPlace(){const el=MFG.el,z=ZOOM||1;el.style.left='0px';el.style.top='0px';const r=el.getBoundingClientRect(),w=r.width/z,h=r.height/z;
  el.style.left=clamp(MFG.x,6,innerWidth/z-w-8)+'px';el.style.top=clamp(MFG.y,6,innerHeight/z-h-8)+'px'}
function mfgClose(){if(MFG.el&&!MFG.el.hidden){MFG.el.hidden=true;MFG.el.querySelector('.mfgw').innerHTML='';MFG.t=null}}
function mfgAdd(k,keep){const t=MFG.t;if(!t||!FXDEF[k])return;pushUndo();t.fx=t.fx||[];t.fx.push(mkFx(k));changed(true);try{renderMixer()}catch(e){}try{if(t.id===selT&&typeof renderFx==='function')renderFx()}catch(e){}
  if(!keep)mfgClose()}
function mfgOpen(x,y,t){if(!t)return;let el=MFG.el;
  if(!el){el=MFG.el=document.createElement('div');el.id='mfg';el.hidden=true;el.setAttribute('role','dialog');el.setAttribute('aria-label','Add effect');document.body.appendChild(el);
    el.innerHTML='<div class="mfgh"><b></b><small></small><input class="mfgq" type="search" placeholder="Search effects" spellcheck="false" autocomplete="off" aria-label="Search effects"><button class="mfgb mfgpaste" hidden></button></div><div class="mfgw"></div><div class="mfgf">Click adds · Shift-click adds and keeps this open · Right-click or 📌 pins to the top</div>';
    const qi=el.querySelector('.mfgq');qi.oninput=()=>{MFG.q=qi.value;mfgPaint()};
    qi.onkeydown=e=>{if(e.key==='Enter'){const b=el.querySelector('.mfgt');if(b)mfgAdd(b.dataset.k,e.shiftKey);e.preventDefault()}else if(e.key==='ArrowDown'){const b=el.querySelector('.mfgt');if(b)b.focus();e.preventDefault()}};
    el.addEventListener('click',e=>{if(e.target.closest('[data-scan]')){mfgClose();nbVstOpen();return}
      if(e.target.closest('.mfgpaste')){const t=MFG.t;if(t&&DEVCLIP){pushUndo();t.fx=t.fx||[];t.fx.push(cloneFx(DEVCLIP));changed(true);try{renderMixer()}catch(e){}try{if(t.id===selT)renderFx()}catch(e){}}mfgClose();return}
      const b=e.target.closest('.mfgt');if(!b)return;if(e.target.closest('[data-pin]')){mfgPinTog(b.dataset.k);return}mfgAdd(b.dataset.k,e.shiftKey)});
    el.addEventListener('contextmenu',e=>{e.preventDefault();e.stopPropagation();const b=e.target.closest('.mfgt');if(b)mfgPinTog(b.dataset.k)});
    el.addEventListener('keydown',e=>{if(e.key==='Escape'){e.stopPropagation();mfgClose();return}
      const b=e.target.closest&&e.target.closest('.mfgt');if(!b||!/^Arrow/.test(e.key))return;e.preventDefault();
      const all=[...el.querySelectorAll('.mfgt')],r0=b.getBoundingClientRect();let best=null,bd=1e9;
      for(const o of all){if(o===b)continue;const r=o.getBoundingClientRect(),dx=r.left-r0.left,dy=r.top-r0.top;
        const okD=e.key==='ArrowDown'?dy>2&&Math.abs(dx)<4:e.key==='ArrowUp'?dy<-2&&Math.abs(dx)<4:e.key==='ArrowRight'?dx>4:dx<-4;if(!okD)continue;
        const d=Math.abs(dx)+Math.abs(dy)*(e.key==='ArrowLeft'||e.key==='ArrowRight'?3:1);if(d<bd){bd=d;best=o}}
      if(best)best.focus()});
    document.addEventListener('pointerdown',e=>{if(MFG.el&&!MFG.el.hidden&&!MFG.el.contains(e.target))mfgClose()},true);
    addEventListener('blur',()=>mfgClose())}
  try{closeMenu()}catch(e){}
  MFG.t=t;MFG.x=x;MFG.y=y;MFG.q='';el.querySelector('.mfgh b').textContent='Add effect to '+t.name;
  const nT=(t.fx||[]).length;el.querySelector('.mfgh small').textContent=nT?nT+' on it now':'';
  const pb=el.querySelector('.mfgpaste');pb.hidden=!DEVCLIP;if(DEVCLIP&&FXDEF[DEVCLIP.type])pb.textContent='Paste '+FXDEF[DEVCLIP.type].name;
  const qi=el.querySelector('.mfgq');qi.value='';el.hidden=false;mfgPaint();setTimeout(()=>{if(!el.hidden)qi.focus({preventScroll:true})},10)}
{const _cm=chainMenu,_fa=fxAddPop;
 chainMenu=function(x,y,t){if(UI.mfgOff)return _cm.apply(this,arguments);mfgOpen(x,y,t)};
 fxAddPop=function(x,y,t){if(UI.mfgOff)return _fa.apply(this,arguments);mfgOpen(x,y,t)}}
/* ===== end task MFG ===== */
