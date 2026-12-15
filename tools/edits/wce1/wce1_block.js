/* ===== task WCE 1 (14 Dec 2026): window tab engine, stage 1 = the Mixer. Ilja's picks from the WCE design rounds (PR 651/654/655):
   the tab sits in a notch inside the window's top-right corner and holds only NAME · pin · X; the name and the X sit in sunk-in wells that the
   light engine lights; right-click the name (anywhere on the tab) for the window's menu: a gear for all settings, the simple settings straight
   from the menu, "Keep on the tab" to put a setting back as a small button, Pin, Close. Pinned: the tab tucks away until the pointer is on the
   corner, a small amber dot stays. The Master strip steps down under the notch. No loop, timer, observer or canvas: CSS + one menu built on open.
   Off: UI.wceX=false (today's 34 px tab with all buttons).
   WCE 1c (Ilja 14 Dec 22:10, his pick T5 of PR 666): the tab is 22 px; the name well holds MIXER on the left and an 8-tooth gear on the right
   (opens the Mixer settings); the X sits in a square well; name, gear dot and X are centred on one line; the window's top-right corner is
   rounded and the notch follows it; Pin moved into the menu only; any button under the pointer lights up and lights its neighbours through the
   light engine (one class on pointerenter/leave + LSP_HOOKS.touch for this room only, no loop).
   WCE 1e (Ilja 14 Dec 23:40): the tab's light and texture stay inside its outline (overflow clip, so nothing above the window or over the
   strips); the tab looks raised (lit top/left rim, dark lower rim, short shadow); the gear is no longer a <button>, so the engine does not
   draw a raised band on it.
   WCE 1g (Ilja 15 Dec 00:00): no outline (a raised piece, shaded, its top-left and bottom-right corners rounded by 2 px (Ilja 00:21)); hover light is local: only the piece under the pointer lights the nearby part of its own well's walls (a ring with a radial
   fall-off), the name lights brighter, everything a little more subtle.
   WCE 1f: the tab is a raised piece of the light engine (.wceRim, height 2.5); lamps of the strips next to it light its sides through the
   engine hook room.ext (added in lspRoom; reads only lamps within reach, only when this room is relit).
   WCE 2f (Ilja 15 Dec 05:37, Push corner 'cut off'): the tab's top-right radius is 11 px / zoom, so a zoomed-down tab (Push shrinks to .6-.86) still follows the window's rounded corner instead of poking over its edge line.
   WCE 2c (Ilja 15 Dec 01:33, 'fix corners like these'): the tab sits inside the window's frame (top/right 0), so the window draws its own rounded corner and edges unbroken;
   the tab only adds the line along its left and bottom.
   WCE 2b (Ilja 15 Dec 01:22): the window's edge line runs round the tab (border in the window's own colour), the window body's top-right corner is rounded so nothing shows behind the tab, hover also by CSS :hover, the Push tab is smaller and shrinks with the panel.
   WCE 2 (Ilja 15 Dec 00:23): the same tab on every window. One table WCE.win names each window: its short name on the tab, its gear
   (settings), its own menu rows, which of its top-row buttons stay on the tab, and the row inside the window that steps aside for the
   tab. fwin() is wrapped once; a window in the table gets the tab when it opens. The Mixer keeps everything it had. ===== */
const WCE={ids:['p1mxB','mxVw','mxDev','mxCmp','mxCab','mxSetB'],
  names:{p1mxB:'Push mixer mode',mxVw:'Channel view',mxDev:'Spectrum overlay',mxCmp:'Compact channels',mxCab:'Cables',mxSetB:'Mixer settings'},
  gear:'<svg viewBox="0 0 24 24" aria-hidden="true"><path fill="currentColor" fill-rule="evenodd" d="M10.34 4.28L10.59 1.49L13.41 1.49L13.66 4.28L16.29 5.36L18.43 3.57L20.43 5.57L18.64 7.71L19.72 10.34L22.51 10.59L22.51 13.41L19.72 13.66L18.64 16.29L20.43 18.43L18.43 20.43L16.29 18.64L13.66 19.72L13.41 22.51L10.59 22.51L10.34 19.72L7.71 18.64L5.57 20.43L3.57 18.43L5.36 16.29L4.28 13.66L1.49 13.41L1.49 10.59L4.28 10.34L5.36 7.71L3.57 5.57L5.57 3.57L7.71 5.36ZM12 8.7a3.3 3.3 0 1 0 0 6.6a3.3 3.3 0 1 0 0 -6.6Z"/></svg>',wasOpen:false,
  /* WCE 2: one entry per window. name = the short name on the tab (the full title heads the menu); settings(w) = what the gear opens (no gear without it);
     menu(w) = the window's own rows; row = the row inside the window that keeps clear of the tab; keep = top-row buttons that stay on the tab at first */
  win:{}};
function wceOn(){return UI.wceX!==false}
function wceCss(){if(document.getElementById('wceCss'))return;const st=document.createElement('style');st.id='wceCss';
  /* :is(#mixWin,.fwin) gives every rule an id's weight, so the tab wins over the Mixer's and the Devices' older id rules too */
  const W='html body :is(#mixWin,.fwin).wceOn',B=':is(#mixWin,.fwin)';st.textContent=`
${W}{border-top-right-radius:12px!important}
${W}:not(#mixWin){grid-template-rows:minmax(0,1fr)!important}
${W}>.fwb{border-top-right-radius:11px!important}
${W}>.fwh{position:absolute!important;top:0!important;right:0!important;left:auto!important;height:30px!important;min-height:0!important;max-width:none!important;padding:calc(1px / var(--wceZ,1)) 6px 0!important;/* top padding = the bottom line, so the wells stay centred */gap:6px!important;box-sizing:border-box!important;display:flex!important;align-items:center!important;transform:none!important;
  border-radius:0 calc(11px / var(--wceZ,1)) 0 13px!important;/* 11 px on screen whatever the tab's zoom: the window's inner corner */border:0 solid!important;border-width:0 0 calc(1px / var(--wceZ,1)) calc(1px / var(--wceZ,1))!important;border-color:inherit!important;zoom:var(--wceZ,1);background:linear-gradient(180deg,rgb(27,29,36),rgb(20,21,27) 60%,rgb(15,16,21))!important;box-shadow:inset 0 -2px 2px -1px rgba(0,0,0,.55),inset 2px 0 2px -1px rgba(255,255,255,.05)!important;overflow:clip!important;z-index:41!important;cursor:grab;transition:opacity .12s .3s}
${W}>.fwh::before,${W}>.fwh::after{display:none!important}
${W}>.fwh .fwx{display:flex!important;align-items:center;gap:2px;min-width:0}
${W}>.fwh .fwx>:not(.wceS),${W}>.fwh #p1mxB:not(.wceS),${B}>.fwh .wcePin,${B}>.fwh .wceT0{display:none!important}
${W}>.fwh .fwt,${W}>.fwh .fwc{box-sizing:border-box;height:22px!important;min-height:0!important;border-radius:5.5px;margin:0!important;flex:none;
  background:linear-gradient(180deg,rgba(0,0,0,.62),rgba(0,0,0,.4) 7px)!important;border:1px solid!important;border-color:rgba(0,0,0,.8) rgba(0,0,0,.5) rgba(255,255,255,.12) rgba(0,0,0,.5)!important;transition:border-color .12s,color .12s}
${W}>.fwh .fwt{display:flex!important;align-items:center;gap:8px;padding:0 3px 0 10px!important;font:600 12px/1 Inter,system-ui,sans-serif!important;letter-spacing:.1em;text-transform:uppercase;color:#b9bdc9;white-space:nowrap;cursor:inherit;position:static!important;opacity:1!important;transform:none!important}
${W}>.fwh .fwt:not(:has(.wceGear)){padding-right:10px!important}
${B} .wceN{display:block;text-box:trim-both cap alphabetic;pointer-events:none}
${W}>.fwh .fwc{display:grid!important;place-items:center!important;place-content:center!important;width:22px!important;min-width:0!important;max-width:22px!important;padding:0!important;font-size:0!important;line-height:0!important;color:#aeb3c1;cursor:pointer}
${B}>.fwh .wceXi{display:none}
${W}>.fwh .wceXi{display:block;width:11px;height:11px;pointer-events:none;background:currentColor;-webkit-mask:url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 8 8'%3E%3Cpath d='M1 1l6 6M7 1l-6 6' stroke='black' stroke-width='1.3' stroke-linecap='round'/%3E%3C/svg%3E") center/contain no-repeat}
${B}>.fwh .wceGear{display:none}
${W}>.fwh .wceGear{all:unset;display:grid;place-items:center;width:16px;height:16px;border-radius:3px;color:#8f94a3;cursor:pointer;flex:none;transition:color .12s}
${B} .wceGear svg{width:14px;height:14px;display:block;transition:transform .3s}
${W}>.fwh .fwc.wceHot{color:#ff7a7a}
${W}>.fwh .wceGear.wceHot{color:#fff}
${W}>.fwh .wceGear.wceHot svg{transform:rotate(22.5deg)}
${W}>.fwh .fwt.wceHot{color:#eef1f8}
${W}>.fwh .fwt.wceHot:has(.wceGear.wceHot){color:#b9bdc9}
${W}>.fwh .fwt,${W}>.fwh .fwc{position:relative}
${W}>.fwh .fwt::after,${W}>.fwh .fwc::after{content:'';position:absolute;inset:-1px;border-radius:inherit;padding:1px;pointer-events:none;opacity:0;transition:opacity .14s;
  background:radial-gradient(circle at var(--wceLx,50%) 55%,rgba(var(--wceLc,170,205,255),var(--wceLa,.38)),rgba(var(--wceLc,170,205,255),0) var(--wceLr,30px));-webkit-mask:linear-gradient(#000 0 0) content-box,linear-gradient(#000 0 0);-webkit-mask-composite:xor;mask-composite:exclude}
${W}>.fwh .fwt:hover::after{opacity:1;--wceLx:38%;--wceLr:46px;--wceLa:.42;--wceLc:220,228,245}
${W}>.fwh .fwt:has(.wceGear:hover)::after{--wceLx:calc(100% - 10px);--wceLr:26px;--wceLa:.4;--wceLc:170,205,255}
${W}>.fwh .fwc:hover::after{opacity:1;--wceLr:20px;--wceLa:.4;--wceLc:255,120,120}
${W}>.fwh .fwc:hover{color:#ff7a7a}
${W}>.fwh .wceGear:hover{color:#fff}
${W}>.fwh .wceGear:hover svg{transform:rotate(22.5deg)}
${W}>.fwh .fwt.wceHot::after{opacity:1;--wceLx:38%;--wceLr:46px;--wceLa:.42;--wceLc:220,228,245}
${W}>.fwh .fwt.wceHot:has(.wceGear.wceHot)::after{--wceLx:calc(100% - 10px);--wceLr:26px;--wceLa:.4;--wceLc:170,205,255}
${W}>.fwh .fwc.wceHot::after{opacity:1;--wceLr:20px;--wceLa:.4;--wceLc:255,120,120}
${W}>.fwh .fwt.wceHot .wceN{color:#f4f6fb}
${B}>.wceFil{display:none!important}
${W}>.fwh .wceS,${W}>.fwh #p1mxB.wceS{display:grid!important;place-items:center;height:22px!important;min-height:0!important;width:auto!important;min-width:22px;padding:0 3px!important;margin:0!important;border:0!important;border-radius:5.5px;background:transparent!important;color:#8f94a3;order:0;font:600 13px/1 Inter,system-ui,sans-serif!important}
${W}>.fwh .wceS.wceHot{color:#fff}
${W}>.fwh .wceS.on{color:#7fb8ff}
${W}>.fwh .wceS>span,${W}>.fwh .wceS>.cr{display:none!important}
${W}>.fwh .wceS svg{width:14px!important;height:14px!important}
html body #mixWin.wceOn .mx.master{padding-top:35px!important}
${W}.wceGrabbing,${W}.wceGrabbing *,#aip.wceGrabbing,#aip.wceGrabbing *{cursor:grabbing!important;user-select:none!important}
${W} [data-wcerow]{padding-right:calc(var(--wceTW,150px) + 8px)!important;box-sizing:border-box!important;min-height:24px}
${W}.wceBand{grid-template-rows:auto minmax(0,1fr)!important}
${W}.wceBand>.fwh{position:relative!important;top:0!important;right:0!important;width:auto!important;padding:0 6px 0 10px!important;border-radius:11px 11px 0 0!important;border-left-width:0!important}
${W}.wceBand>.fwh .fwt{flex:1 1 auto;min-width:0;overflow:hidden;background:none!important;border:0!important;padding:0!important;font:inherit!important;letter-spacing:0;text-transform:none;color:inherit}
${W}.wceBand>.fwh .fwt::after{display:none}
${W}.wceBand>.fwh .fwx>*{display:grid!important;place-items:center;height:22px!important;min-height:0!important;min-width:22px;padding:0 3px!important;border:0!important;background:transparent!important;color:#8f94a3}
${W}.wceSpine>.fwh{flex-direction:column!important;width:30px!important;height:auto!important;max-height:calc(100% + 2px);padding:6px 0 8px!important;justify-content:flex-start!important}
${W}.wceSpine>.fwh .fwc{order:-1}
${W}.wceSpine>.fwh .fwt{writing-mode:vertical-rl;height:auto!important;width:22px;padding:10px 0!important;flex-direction:row}
${W}.wceSpine>.fwh .fwx{flex-direction:column}
${W}.wceSpine>.fwh .wceN{text-box:none}
${W}>.fwh .p1pPin{display:grid!important;place-items:center;width:22px!important;height:22px!important;min-height:0!important;padding:0!important;border:0!important;background:transparent!important;color:#8f94a3;flex:none}
${W}>.fwh .p1pPin.on{color:#ffb054}
html body #p1pWin.wceOn .p1pTop>label:has([data-a=auto]),html body #p1pWin.wceOn .p1pTop>[data-a=more],html body #devWin.wceOn .fwx>.dvdock{display:none!important}
html body #p1pWin.wceOn.p1pPinned .p1p{padding-top:36px}
${W} .wtur[data-wcerow]{flex-wrap:wrap;height:auto;row-gap:4px}
html body #vizWin.wceOn .vzh>b,html body #vizWin.wceOn .vzx,html body #vizWin.wceOn .vzdock{display:none!important}
${W} :is(.nhst,.ngst){min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
${B}>.fwh>.wceRim{display:none}
${W}>.fwh>.wceRim{display:block;position:absolute;inset:0;border-radius:inherit;pointer-events:none}
${B} .wceDot{display:none}
${W}.wcePinned>.fwh{opacity:0}
${W}.wcePinned>.fwh:hover,${W}.wcePinned>.fwh:focus-within,${W}.wcePinned.mv>.fwh{opacity:1;transition-delay:0s}
${W}.wcePinned>.wceDot{display:block;position:absolute;right:9px;top:9px;width:6px;height:6px;border-radius:50%;background:#ffb054;pointer-events:none;z-index:42;transition:opacity .12s .3s}
${W}.wcePinned>.fwh:hover~.wceDot{opacity:0;transition-delay:0s}
@media (hover:none){${W}.wcePinned>.fwh{opacity:1}}
body.fxmin ${B}.wceOn>.fwh,body.fxmin ${B} .wceDot,body.fxmin ${B} .wceGear svg{transition:none}`;document.head.appendChild(st)}
/* the window's top-row buttons (the .fwx group): the Mixer names its own; any other window takes each button's title */
function wceBtns(w){const c=WCE.win[w.id]||{};if(w.id==='mixWin')return WCE.ids.map(id=>({key:id,el:w.querySelector('#'+id),name:WCE.names[id]})).filter(b=>b.el);
  return [...w.querySelectorAll(':scope>.fwh .fwx>*')].map((el,i)=>{const key=el.dataset.wcek||el.id||'b'+i;return {key,el,name:(c.names&&c.names[key])||((el.title||el.getAttribute('aria-label')||el.textContent||'Button').split(/[:.(]/)[0].trim())}})}
function wceStarred(w,key){const s=(UI.wceStar||{})[w.id]||{},c=WCE.win[w.id]||{};return key in s?!!s[key]:!!(c.keep&&c.keep.includes(key))}
function wceStars(w){for(const b of wceBtns(w))b.el.classList.toggle('wceS',wceStarred(w,b.key))}
function wceSetPin(w,on){w.classList.toggle('wcePinned',!!on);UI.wcePin=UI.wcePin||{};UI.wcePin[w.id]=!!on;saveUI();try{window.LSP_HOOKS&&LSP_HOOKS.touch(w)}catch(_){}}
/* WCE 2: the tab for any window in WCE.win (the Mixer is one of them) */
function wceApply(w){if(!w||!WCE.win[w.id])return;wceCss();const on=wceOn(),c=WCE.win[w.id];
  w.classList.toggle('wceOn',on);w.classList.toggle('wceBand',on&&c.fit==='band');w.classList.toggle('wceSpine',on&&c.fit==='spine');const h=w.querySelector(':scope>.fwh');if(!h)return;
  const t0=h.querySelector('.fwt');
  if(t0&&!c.keepTitle&&!t0.querySelector('.wceN')){/* the window's own title stays (hidden, for the menu head); the tab shows the short name */const k=document.createElement('span');k.className='wceT0';while(t0.firstChild)k.appendChild(t0.firstChild);t0.appendChild(k);
    const n=document.createElement('span');n.className='wceN';n.textContent=c.name||k.textContent.split('·')[0].trim();t0.appendChild(n)}
  if(t0&&c.settings&&!t0.querySelector('.wceGear')){const b=document.createElement('span');b.setAttribute('role','button');b.tabIndex=0;b.className='wceGear';b.onkeydown=e=>{if(e.key==='Enter'||e.key===' '){e.preventDefault();e.stopPropagation();c.settings(w)}};const lb=c.gearTip||((c.name||'Window')+' settings');b.title=lb;b.setAttribute('aria-label',lb);b.innerHTML=WCE.gear;
    t0.appendChild(b);b.addEventListener('pointerdown',e=>{e.stopPropagation()});b.onclick=e=>{e.stopPropagation();if(!WCE.wasOpen)c.settings(w);WCE.wasOpen=false;if(e.detail)b.blur()}}
  /* WCE 2: tab buttons for a window's own buttons (c.tab: [key, glyph, the button's text]); each presses that button inside the window */
  const fx=h.querySelector('.fwx');if(fx&&c.tab)for(const [k,g,tx] of c.tab)if(!fx.querySelector('[data-wcek="'+k+'"]')){const b=document.createElement('button');b.dataset.wcek=k;b.textContent=g;b.title=tx;b.setAttribute('aria-label',tx);
    b.onclick=e=>{e.stopPropagation();const el=[...w.querySelectorAll(':scope>.fwb button')].find(q=>q.offsetWidth&&q.textContent.trim().startsWith(tx));if(el)el.click()};fx.appendChild(b)}
  const xc=h.querySelector('.fwc');if(xc&&!xc.querySelector('.wceXi')){const i=document.createElement('i');i.className='wceXi';xc.appendChild(i)}
  if(!WCE.cap){WCE.cap=1;window.addEventListener('pointerdown',e=>{const g=e.target&&e.target.closest&&e.target.closest('#mixWin .wceGear');if(g){const p=document.getElementById('mxsPop');WCE.wasOpen=!!p&&!p.hidden}},true)}
  if(!h.querySelector(':scope>.wceRim')){const r=document.createElement('i');r.className='wceRim';h.appendChild(r)}
  if(!w.querySelector(':scope>.wceDot')){const d=document.createElement('i');d.className='wceDot';w.appendChild(d)}
  if(!h._wce){h._wce=1;h.addEventListener('contextmenu',e=>{if(!wceOn())return;e.preventDefault();e.stopPropagation();wceMenu(w,e.clientX,e.clientY)});
    const setHot=t=>{const g=t&&t.closest&&t.closest('.wceGear'),x=t&&t.closest&&t.closest('.fwc'),st=t&&t.closest&&t.closest('.wceS'),f=t&&t.closest&&t.closest('.fwt'),want=new Set([g,x,st,f].filter(Boolean));
      for(const e of h.querySelectorAll('.wceHot'))if(!want.has(e))e.classList.remove('wceHot');for(const e of want)e.classList.add('wceHot');
      /* the hover light stays local (a ring on the hovered piece's own well, CSS): an engine lamp inside the tab also lit the tab's raised rim and cut a hole round the gear */};
    h.addEventListener('pointerover',e=>setHot(e.target));h.addEventListener('pointerleave',()=>setHot(null));
    try{if(window.LSP_HOOKS){const s='#'+w.id+'>.fwh';LSP_HOOKS.room(Object.assign({sel:s,lit:s+' .wceNoLamp'/* no lamps inside the tab: its rim is lit from outside only */},c.ext?{ext:c.ext}:{}));
      if(!WCE.rel){WCE.rel=1;LSP_HOOKS.relief(':is(#mixWin,.fwin).wceOn>.fwh>.wceRim',2.5);LSP_HOOKS.relief(':is(#mixWin,.fwin).wceOn>.fwh .fwt,:is(#mixWin,.fwin).wceOn>.fwh .fwc',-1.5)}}}catch(_){}}
  if(t0)t0.title=on?'Drag to move · right-click for the '+(c.name||'window')+' menu':'';
  wceStars(w);wceSetPin(w,on&&!!(UI.wcePin&&UI.wcePin[w.id]));
  /* the row inside the window that keeps clear of the tab: the tab's width is read once per opening */
  wceZoom(w);
  if(c.row){const r=w.querySelector(c.row);for(const e of w.querySelectorAll('[data-wcerow]'))if(e!==r)e.removeAttribute('data-wcerow');if(r&&on){r.setAttribute('data-wcerow','');w.style.setProperty('--wceTW',(h.offsetWidth*(c.rowK?c.rowK(w):1)).toFixed(1)+'px')}else if(r)r.removeAttribute('data-wcerow')}}
/* WCE 2b (Ilja 15 Dec 01:22): a window whose content scales (the Push) scales its tab with it; c.zoom(w) gives the size */
function wceZoom(w){const c=WCE.win[w&&w.id];if(!c||!c.zoom)return;const z=+c.zoom(w).toFixed(3);if(w._wceZ!==z){w._wceZ=z;w.style.setProperty('--wceZ',z)}}
function wceMix(){wceApply(document.getElementById('mixWin'))}
function wceSettings(w){/* the Mixer settings pop-up, placed under the gear (its own button #mxSetB is hidden in the notch) */const g=w.querySelector(':scope>.fwh .wceGear'),b=document.getElementById('mxSetB');
  if(!g||!wceOn()||(b&&b.classList.contains('wceS'))){if(b)b.click();return}mxsPop();const p=document.getElementById('mxsPop');if(!p||p.hidden)return;
  const r0=p.getBoundingClientRect(),zf=(parseFloat(p.style.left)>0&&r0.left>0)?r0.left/parseFloat(p.style.left):1,r=g.getBoundingClientRect();let y=r.bottom+8;if(y+r0.height>innerHeight-6)y=Math.max(6,innerHeight-r0.height-6);
  p.style.left=clamp(r.right+40-r0.width,6,innerWidth-r0.width-6)/zf+'px';p.style.top=y/zf+'px'}
function wceMixItems(w){const btn=id=>w.querySelector('#'+id),isOn=id=>{const b=btn(id);return !!b&&b.classList.contains('on')},clk=id=>{const b=btn(id);if(b)b.click()};
  const vk=UI.mxView||'wave',push=btn('p1mxB'),hasPush=!!push&&!push.hidden;
  const items=[{label:'Channels show',sub:(MXVI[vk]||{}).l||'',kids:Object.entries(MXVI).map(([k,v])=>({label:v.l,sub:v.d,ic:v.pv,check:vk===k,act:()=>{UI.mxView=k;saveUI();try{w9VwLabel()}catch(_){}}}))},
    {label:'Compact channels',sw:1,check:!!UI.mxCompact,act:()=>clk('mxCmp')},
    {label:'Cables',sw:1,check:isOn('mxCab'),act:()=>clk('mxCab')},
    {label:'Spectrum overlay',sw:1,check:isOn('mxDev'),act:()=>clk('mxDev')}];
  if(hasPush)items.push({label:'Push mixer mode',sw:1,check:isOn('p1mxB'),act:()=>clk('p1mxB')});return items}
function wceMenu(w,x,y){const c=WCE.win[w.id]||{},full=(c.keepTitle?c.name:((w.querySelector(':scope>.fwh .wceT0')||{}).textContent||c.name||'')).trim();
  const star=b=>({label:b.name,sw:1,check:wceStarred(w,b.key),act:()=>{UI.wceStar=UI.wceStar||{};const s=UI.wceStar[w.id]=UI.wceStar[w.id]||{};s[b.key]=!wceStarred(w,b.key);saveUI();wceStars(w);if(c.row)wceApply(w)}});
  const push=document.getElementById('p1mxB'),bs=wceBtns(w).filter(b=>b.key!=='p1mxB'||(push&&!push.hidden)),items=[{head:full||c.name}];
  if(c.settings)items.push({label:(c.name||'Window')+' settings…',sub:c.setSub||'',ic:WCE.gear,act:()=>c.settings(w)});
  let own=[];try{own=c.menu?c.menu(w)||[]:[]}catch(e){console.warn('task WCE 2',e)}
  /* acts: buttons inside the window that the menu can press too (found by their text when the menu opens) */
  for(const a of c.acts||[]){const el=[...w.querySelectorAll(':scope>.fwb button')].find(e=>e.offsetWidth&&e.textContent.trim().startsWith(a));if(el)own.push({label:el.textContent.trim(),check:el.classList.contains('on')||undefined,act:()=>el.click()})}
  /* a top-row button the window's own rows do not cover yet: one plain row that presses it */
  if(w.id!=='mixWin')for(const b of bs)if(!b.el.dataset.wcek&&(!c.covers||!c.covers.includes(b.key)))own.push({label:b.name,check:b.el.classList.contains('on')||undefined,act:()=>b.el.click()});
  if(own.length){if(items.length>1)items.push('-');items.push(...own)}
  if(bs.length)items.push('-',{label:'Keep on the tab',sub:'a small button beside the name',kids:bs.map(star)});
  items.push('-',{label:'Pin',sub:'the tab tucks away until you point at the corner',sw:1,check:w.classList.contains('wcePinned'),act:()=>wceSetPin(w,!w.classList.contains('wcePinned'))},
    {label:'Close',act:()=>{const x=w.querySelector(':scope>.fwh .fwc');if(x)x.click()}});
  openMenu(x,y,items)}
WCE.win.mixWin={name:'Mixer',grab:false,settings:wceSettings,gearTip:'Mixer settings',setSub:'everything: what the channels show, their size, the level meters, the fader design',menu:wceMixItems,ext:'#mixWin .mxs'};
/* WCE 2 stage 1: the simple tool windows (fit study F1: the first row keeps clear of the tab) */
Object.assign(WCE.win,{
  cmbWin:{name:'Chord memory',row:'.cmbTop'},fhWin:{name:'Headroom',row:'.fht'},ftcoWin:{name:'Send & notes',row:'.ftc1'},ft27Win:{name:'VCA faders',row:'.ft27>.r1'},
  ftsnWin:{name:'Snapshots',row:'.ftsn1'},niMap:{name:'Frequency map',row:'.nimt'},niMono:{name:'Mono loss',row:'.nmt',acts:['Hear in mono','Measure again'],tab:[['again','↻','Measure again']]},
  niJour:{name:'Level journey',row:'.njt',acts:['Measure again'],tab:[['again','↻','Measure again']]},niHp:{name:'High-pass hints',row:'.nht',acts:['Measure again'],tab:[['again','↻','Measure again']]},niGain:{name:'Gain staging',row:'.ngt',acts:['Measure again'],tab:[['again','↻','Measure again']]},
  xtWs:{name:'Workshop',row:'.xttabs'},bncWin:{name:'Bounce'},audWin:{name:'Audio devices',keep:['b0']},asmLib:{name:'Shapes',row:'.asmlt'}});
/* WCE 2 phase 3: the Push (its status row keeps clear of the tab, the gear opens the Push settings, Open by itself and Screen only in the menu),
   the Automation editor (a band: its title chips and undo/redo stay, X well at the end), the Devices (a spine down the right edge) */
function wcePushItems(w){const a=w.querySelector('[data-a=auto]'),pin=w.querySelector(':scope>.fwh .p1pPin'),r=[];
  if(a)r.push({label:'Open by itself',sub:'when a Push connects',sw:1,check:!!a.checked,act:()=>a.click()});
  if(pin)r.push({label:'Screen only',sub:'just the Push screen',sw:1,check:pin.classList.contains('on'),act:()=>pin.click()});return r}
Object.assign(WCE.win,{
  /* the Push tab is a little smaller than the others and shrinks with the panel (P1P.fit.s); its status row sits inside the scaled panel, so the room it keeps is the tab's width divided by that scale */
  p1pWin:{name:'Push',row:'.p1pTop',zoom:()=>Math.max(.6,Math.min(1,(P1P.fit&&P1P.fit.s)||1)*.86),rowK:()=>{const s=(P1P.fit&&P1P.fit.s)||1;return Math.max(.6,Math.min(1,s)*.86)/s},settings:w=>{const b=w.querySelector('[data-a=more]');if(b)b.click()},gearTip:'Push settings',setSub:'MIDI controllers: the Push mapping, light brightness and the rest',menu:wcePushItems},
  asmWin:{name:'Automation editor',fit:'band',keepTitle:1,keep:['b0','b1']},
  devWin:{name:'Devices',fit:'spine',row:'.wrap',keep:['b0'],covers:['b1'],menu:w=>{const b=w.querySelector('.fwx>.dvdock')||w.querySelector('.fwx>.fwdock');return b?[{label:'Back to panel',sub:'put the devices back in the panel at the bottom',act:()=>b.click()}]:[]}}});
/* WCE 2 phase 2: the rest of the tool windows, each tailored */
Object.assign(WCE.win,{
  ftphWin:{name:'Phrases',row:'.ftp1',acts:['Mark intro and outro']},
  wtuWin:{name:'Wavetable',row:'.wtur',acts:['Import audio','Copy current table','Use on this device']},
  gridWin:{name:'Grid',row:'.gbar',acts:['＋ Module','Fit'],tab:[['fit','⤢','Fit']],keep:['fit']},
  vnWin:{name:'Venom'},cdmWin:{name:'Strip silence'},
  /* the floating Visualizer: its own name and ✕ go (the tab has them); where it sits moves into the menu */
  vizWin:{name:'Visualizer',row:'.vzh',menu:w=>{const d=UI.vizDock||'bottom';return [{label:'Where it sits',sub:{top:'Top',bottom:'Bottom',left:'Left',right:'Right',float:'Window'}[d]||'',kids:[['top','Top'],['bottom','Bottom'],['left','Left'],['right','Right'],['float','Window']].map(([k,l])=>({label:l,check:d===k,act:()=>{UI.vizDock=k;saveUI();vizApply()}}))}]}}});
try{if(typeof p1pFit==='function'){const _p=p1pFit;p1pFit=function(w){const r=_p.apply(this,arguments);try{const W=document.getElementById('p1pWin');if(W&&W.classList.contains('wceOn')){const z=W._wceZ;wceZoom(W);if(W._wceZ!==z)wceApply(W)}}catch(e){}return r}}}catch(e){}
{const _o=openMixer;openMixer=function(){const r=_o.apply(this,arguments);try{wceMix()}catch(e){console.warn('task WCE 1',e)}return r}}
/* WCE 2: one wrap of fwin; the opener fills its window first, the tab follows in the same task (before the window is painted) */
{const _f=fwin;fwin=function(id){const w=_f.apply(this,arguments);if(WCE.win[id])queueMicrotask(()=>{try{wceApply(w)}catch(e){console.warn('task WCE 2',e)}});return w}}
/* WCE 2d (Ilja 15 Dec 01:38): move a window by dragging any empty spot in it, not only the tab. One shared listener set on the page:
   a press that no control took (not prevented, not captured, not on a button, field, picture, knob, scrollbar or anything with a role)
   arms; after 4 px of movement the window's own tab drag takes over from the press point, so a plain click stays a click.
   c.grab names where a window may be grabbed, c.grab=false none (the Mixer for now: its pinned Master is nearly all controls); otherwise the whole body.
   The assistant window (#aip) moves the same way and keeps its place (UI.wceAiPos). UI.wceGrab=false switches it off. */
const WCE_HIT='button,a,input,select,textarea,label,option,canvas,svg,video,img,iframe,[role],[contenteditable],[draggable="true"],[tabindex],[data-a],[data-k],[data-i],[data-h],[data-vz],[data-lb],[title],.rzh,.fwh,.k,.kn,.seg,.wceS,.lspL';
function wceGrabArm(e){if(e.button!==0||e.defaultPrevented||!wceOn()||UI.wceGrab===false)return;const t=e.target;if(!t||!t.closest)return;
  /* the assistant window (#aip, Ilja 01:47): any empty spot that is not a control, a message or text moves it */
  const ai=t.closest('#aip');if(ai){if(t.closest(WCE_HIT)||t.closest('.aim>*:not(.aiw),.asset,.axcSp,.axsMenu,.aiq'))return;for(const n of t.childNodes)if(n.nodeType===3&&n.textContent.trim())return;
    if((t.scrollHeight>t.clientHeight+1&&e.offsetX>t.clientWidth)||(t.scrollWidth>t.clientWidth+1&&e.offsetY>t.clientHeight))return;WCE.g={w:ai,ai:1,x:e.clientX,y:e.clientY,id:e.pointerId};return}
  const w=t.closest('.fwin.wceOn');if(!w||w.hidden)return;const c=WCE.win[w.id];if(!c||c.grab===false)return;
  const zone=c.grab?t.closest(c.grab):w.querySelector(':scope>.fwb');if(!zone||!w.contains(zone)||!zone.contains(t)||t.closest(WCE_HIT)||(c.skip&&t.closest(c.skip)))return;
  if(t.hasPointerCapture&&t.hasPointerCapture(e.pointerId))return;
  /* a scrollbar: the press lies past the element's client box */if((t.scrollHeight>t.clientHeight+1&&e.offsetX>t.clientWidth)||(t.scrollWidth>t.clientWidth+1&&e.offsetY>t.clientHeight))return;
  WCE.g={w,x:e.clientX,y:e.clientY,id:e.pointerId}}
function wceGrabMove(e){const g=WCE.g;if(!g||e.pointerId!==g.id)return;if(g.ai){wceAiMove(e,g);return}if(!(e.buttons&1)){WCE.g=null;return}
  if(Math.abs(e.clientX-g.x)+Math.abs(e.clientY-g.y)<4)return;WCE.g=null;const h=g.w.querySelector(':scope>.fwh');if(!h)return;
  try{const sel=getSelection();if(sel&&sel.removeAllRanges)sel.removeAllRanges()}catch(_){}
  /* hand over to the window's own drag (fwin's tab handler), started at the press point */
  h.dispatchEvent(new PointerEvent('pointerdown',{bubbles:true,cancelable:true,clientX:g.x,clientY:g.y,pointerId:g.id,pointerType:e.pointerType,isPrimary:true,button:0,buttons:1}));
  g.w.classList.add('wceGrabbing')}
/* moving the assistant window: it is pinned right/top/bottom by its own style; once moved it keeps a left/top and its size (UI.wceAiPos) */
function wceAiMove(e,g){if(!(e.buttons&1)){WCE.g=null;return}const z=(typeof ZOOM==='number'&&ZOOM)||1,w=g.w;
  if(!g.on){if(Math.abs(e.clientX-g.x)+Math.abs(e.clientY-g.y)<4)return;g.on=1;g.l=w.offsetLeft;g.t=w.offsetTop;g.ww=w.offsetWidth;g.hh=w.offsetHeight;w.classList.add('wceGrabbing');try{getSelection().removeAllRanges()}catch(_){}}
  const l=Math.max(0,Math.min(innerWidth/z-60,g.l+(e.clientX-g.x)/z)),t=Math.max(0,Math.min(innerHeight/z-40,g.t+(e.clientY-g.y)/z));wceAiPlace(w,{l,t,w:g.ww,h:g.hh});g.p={l,t,w:g.ww,h:g.hh}}
function wceAiPlace(w,p){if(!w||!p)return;Object.assign(w.style,{left:p.l+'px',top:p.t+'px',right:'auto',bottom:'auto',width:p.w+'px',height:p.h+'px'})}
addEventListener('pointerup',()=>{const g=WCE.g;if(g&&g.ai&&g.p){UI.wceAiPos=g.p;saveUI()}});
try{if(typeof aiOpen==='function'){const _a=aiOpen;aiOpen=function(){const r=_a.apply(this,arguments);try{const w=document.getElementById('aip');if(w&&UI.wceAiPos&&wceOn()&&UI.wceGrab!==false)wceAiPlace(w,UI.wceAiPos)}catch(_){}return r}}}catch(_){}
addEventListener('pointerdown',wceGrabArm);/* the assistant panel stops its presses from reaching the page, so it is read on the way in */addEventListener('pointerdown',e=>{if(e.target&&e.target.closest&&e.target.closest('#aip'))wceGrabArm(e)},true);addEventListener('pointermove',wceGrabMove,{passive:true});
addEventListener('pointerup',()=>{setTimeout(()=>{WCE.g=null},0);for(const w of document.querySelectorAll('.wceGrabbing'))w.classList.remove('wceGrabbing')});addEventListener('gotpointercapture',e=>{if(WCE.g&&e.target!==(WCE.g.w.querySelector(':scope>.fwh')))WCE.g=null},true);
window.WCE_HOOKS={win:WCE.win,apply:wceApply,mix:wceMix,menu:wceMenu,pin:wceSetPin,settings:wceSettings};
/* ===== end of task WCE 1 ===== */
