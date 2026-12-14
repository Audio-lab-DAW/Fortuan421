/* ===== task WCE 1 (14 Dec 2026): window tab engine, stage 1 = the Mixer. Ilja's picks from the WCE design rounds (PR 651/654/655):
   the tab sits in a notch inside the window's top-right corner and holds only NAME · pin · X; the name and the X sit in sunk-in wells that the
   light engine lights; right-click the name (anywhere on the tab) for the window's menu: a gear for all settings, the simple settings straight
   from the menu, "Keep on the tab" to put a setting back as a small button, Pin, Close. Pinned: the tab tucks away until the pointer is on the
   corner, a small amber dot stays. The Master strip steps down under the notch. No loop, timer, observer or canvas: CSS + one menu built on open.
   Off: UI.wceX=false (today's 34 px tab with all buttons). ===== */
const WCE={ids:['p1mxB','mxVw','mxDev','mxCmp','mxCab','mxSetB'],
  names:{p1mxB:'Push mixer mode',mxVw:'Channel view',mxDev:'Spectrum overlay',mxCmp:'Compact channels',mxCab:'Cables',mxSetB:'Mixer settings'},
  pin:'<svg viewBox="0 0 10 10" aria-hidden="true"><g class="wceG"><path class="wceHd" d="M3.6 1h2.8l-.5 3 1.8 1.6v1H2.3v-1L4.1 4z" fill="none" stroke="currentColor" stroke-width="1" stroke-linejoin="round"/><path d="M5 6.6V9.6" stroke="currentColor" stroke-width="1.1" stroke-linecap="round"/></g></svg>',
  gear:'<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"><circle cx="12" cy="12" r="3.4"/><path d="M12 2.5v3M12 18.5v3M2.5 12h3M18.5 12h3M5.3 5.3l2.1 2.1M16.6 16.6l2.1 2.1M5.3 18.7l2.1-2.1M16.6 7.4l2.1-2.1"/></svg>'};
function wceOn(){return UI.wceX!==false}
function wceCss(){if(document.getElementById('wceCss'))return;const st=document.createElement('style');st.id='wceCss';st.textContent=`
html body #mixWin.wceOn{border-top-right-radius:0!important}
html body #mixWin.wceOn>.fwh{top:-1px!important;right:-1px!important;left:auto!important;height:19px!important;min-height:0!important;max-width:none!important;padding:0 3px!important;gap:3px!important;box-sizing:border-box!important;
  border-radius:0 0 0 8px!important;border:1px solid rgba(255,255,255,.22)!important;border-top:0!important;border-right:0!important;background:rgb(14,15,20)!important;z-index:9!important;cursor:grab;transition:opacity .12s .3s}
html body #mixWin.wceOn>.fwh::before,html body #mixWin.wceOn>.fwh::after{display:none!important}
html body #mixWin.wceOn>.fwh .fwx{display:flex!important;align-items:center;gap:2px;min-width:0}
html body #mixWin.wceOn>.fwh .fwx>:not(.wceS),html body #mixWin.wceOn>.fwh #p1mxB:not(.wceS){display:none!important}
html body #mixWin.wceOn>.fwh .fwt,html body #mixWin.wceOn>.fwh .fwc{display:grid!important;place-items:center;box-sizing:border-box;height:13px!important;min-height:0!important;border-radius:3.5px;margin:0;
  background:linear-gradient(180deg,rgba(0,0,0,.62),rgba(0,0,0,.4) 5px)!important;border:1px solid!important;border-color:rgba(0,0,0,.8) rgba(0,0,0,.5) rgba(255,255,255,.12) rgba(0,0,0,.5)!important}
html body #mixWin.wceOn>.fwh .fwt{padding:0 5px;font:600 8.5px/1 Inter,system-ui,sans-serif!important;letter-spacing:.09em;text-transform:uppercase;color:#b9bdc9;white-space:nowrap;cursor:inherit}
html body #mixWin.wceOn>.fwh .fwc{width:13px!important;padding:0!important;font-size:0!important;color:#aeb3c1;cursor:pointer}
html body #mixWin.wceOn>.fwh .fwc::before{content:'';width:7px;height:7px;background:currentColor;-webkit-mask:url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 8 8'%3E%3Cpath d='M1 1l6 6M7 1l-6 6' stroke='black' stroke-width='1.35' stroke-linecap='round'/%3E%3C/svg%3E") center/contain no-repeat}
html body #mixWin.wceOn>.fwh .fwc:hover{color:#ff5d5d}
#mixWin>.fwh .wcePin{display:none}
html body #mixWin.wceOn>.fwh .wcePin{all:unset;display:grid;place-items:center;width:13px;height:13px;color:#8f94a3;cursor:pointer;flex:none}
#mixWin .wcePin svg{width:9px;height:9px;overflow:visible}
#mixWin .wcePin .wceG{transform:rotate(40deg);transform-origin:5px 5px;transition:transform .14s}
#mixWin .wcePin:hover{color:#fff}#mixWin .wcePin.on{color:#ffb054}#mixWin .wcePin.on .wceG{transform:none}#mixWin .wcePin.on .wceHd{fill:currentColor}
html body #mixWin.wceOn>.fwh .wceS,html body #mixWin.wceOn>.fwh #p1mxB.wceS{display:grid!important;place-items:center;height:13px!important;min-height:0!important;width:auto!important;min-width:13px;padding:0 2px!important;margin:0!important;border:0!important;border-radius:3px;background:transparent!important;color:#8f94a3;order:0}
html body #mixWin.wceOn>.fwh .wceS:hover{color:#fff}
html body #mixWin.wceOn>.fwh .wceS.on{color:#7fb8ff}
html body #mixWin.wceOn>.fwh .wceS>span,html body #mixWin.wceOn>.fwh .wceS>.cr{display:none!important}
html body #mixWin.wceOn>.fwh .wceS svg{width:10px!important;height:10px!important}
html body #mixWin.wceOn .mx.master{padding-top:24px!important}
#mixWin .wceDot{display:none}
html body #mixWin.wceOn.wcePinned>.fwh{opacity:0}
html body #mixWin.wceOn.wcePinned>.fwh:hover,html body #mixWin.wceOn.wcePinned>.fwh:focus-within,html body #mixWin.wceOn.wcePinned.mv>.fwh{opacity:1;transition-delay:0s}
html body #mixWin.wceOn.wcePinned>.wceDot{display:block;position:absolute;right:6px;top:6px;width:5px;height:5px;border-radius:50%;background:#ffb054;pointer-events:none;z-index:8;transition:opacity .12s .3s}
html body #mixWin.wceOn.wcePinned>.fwh:hover~.wceDot{opacity:0;transition-delay:0s}
@media (hover:none){html body #mixWin.wceOn.wcePinned>.fwh{opacity:1}}
body.fxmin #mixWin.wceOn>.fwh,body.fxmin #mixWin .wceDot{transition:none}`;document.head.appendChild(st)}
function wceStars(w){const all=UI.wceStar||{},s=all[w.id]||{};for(const id of WCE.ids){const b=w.querySelector('#'+id);if(b)b.classList.toggle('wceS',!!s[id])}}
function wceSetPin(w,on){w.classList.toggle('wcePinned',!!on);UI.wcePin=UI.wcePin||{};UI.wcePin[w.id]=!!on;saveUI();const b=w.querySelector('.wcePin');if(b){b.classList.toggle('on',!!on);b.setAttribute('aria-pressed',!!on)}try{window.LSP_HOOKS&&LSP_HOOKS.touch(w)}catch(_){}}
function wceMix(){const w=document.getElementById('mixWin');if(!w)return;wceCss();const on=wceOn();
  w.classList.toggle('wceOn',on);const h=w.querySelector(':scope>.fwh');if(!h)return;
  if(!h.querySelector('.wcePin')){const b=document.createElement('button');b.type='button';b.className='wcePin';b.title='Pin: the tab tucks away until you point at this corner';b.setAttribute('aria-label','Pin');b.innerHTML=WCE.pin;
    h.insertBefore(b,h.querySelector('.fwc'));b.addEventListener('pointerdown',e=>e.stopPropagation());b.onclick=e=>{e.stopPropagation();wceSetPin(w,!w.classList.contains('wcePinned'));if(e.detail)b.blur()}}
  if(!w.querySelector(':scope>.wceDot')){const d=document.createElement('i');d.className='wceDot';w.appendChild(d)}
  if(!h._wce){h._wce=1;h.addEventListener('contextmenu',e=>{if(!wceOn())return;e.preventDefault();e.stopPropagation();wceMenu(w,e.clientX,e.clientY)});
    try{if(window.LSP_HOOKS){LSP_HOOKS.room({sel:'#mixWin>.fwh',lit:'#mixWin>.fwh .wcePin.on'});LSP_HOOKS.relief('#mixWin.wceOn>.fwh .fwt,#mixWin.wceOn>.fwh .fwc',-1.5)}}catch(_){}}
  const t=h.querySelector('.fwt');if(t)t.title=on?'Drag to move · right-click for the Mixer menu':'';
  wceStars(w);wceSetPin(w,on&&!!(UI.wcePin&&UI.wcePin[w.id]))}
function wceMenu(w,x,y){const btn=id=>w.querySelector('#'+id),isOn=id=>{const b=btn(id);return !!b&&b.classList.contains('on')},clk=id=>{const b=btn(id);if(b)b.click()};
  const vk=UI.mxView||'wave',push=btn('p1mxB'),hasPush=!!push&&!push.hidden,stars=(UI.wceStar&&UI.wceStar[w.id])||{};
  const star=id=>({label:WCE.names[id],sw:1,check:!!stars[id],act:()=>{UI.wceStar=UI.wceStar||{};const s=UI.wceStar[w.id]=UI.wceStar[w.id]||{};s[id]=!s[id];saveUI();wceStars(w)}});
  const items=[{head:'Mixer'},
    {label:'Mixer settings…',sub:'everything: what the channels show, their size, the level meters, the fader design',ic:WCE.gear,act:()=>clk('mxSetB')},'-',
    {label:'Channels show',sub:(MXVI[vk]||{}).l||'',kids:Object.entries(MXVI).map(([k,v])=>({label:v.l,sub:v.d,ic:v.pv,check:vk===k,act:()=>{UI.mxView=k;saveUI();try{w9VwLabel()}catch(_){}}}))},
    {label:'Compact channels',sw:1,check:!!UI.mxCompact,act:()=>clk('mxCmp')},
    {label:'Cables',sw:1,check:isOn('mxCab'),act:()=>clk('mxCab')},
    {label:'Spectrum overlay',sw:1,check:isOn('mxDev'),act:()=>clk('mxDev')}];
  if(hasPush)items.push({label:'Push mixer mode',sw:1,check:isOn('p1mxB'),act:()=>clk('p1mxB')});
  items.push('-',{label:'Keep on the tab',sub:'a small button beside the name',kids:WCE.ids.filter(id=>btn(id)&&(id!=='p1mxB'||hasPush)).map(star)},'-',
    {label:'Pin',sub:'the tab tucks away until you point at the corner',sw:1,check:w.classList.contains('wcePinned'),act:()=>wceSetPin(w,!w.classList.contains('wcePinned'))},
    {label:'Close',act:()=>{const c=w.querySelector(':scope>.fwh .fwc');if(c)c.click()}});
  openMenu(x,y,items)}
{const _o=openMixer;openMixer=function(){const r=_o.apply(this,arguments);try{wceMix()}catch(e){console.warn('task WCE 1',e)}return r}}
window.WCE_HOOKS={mix:wceMix,menu:wceMenu,pin:wceSetPin};
/* ===== end of task WCE 1 ===== */
