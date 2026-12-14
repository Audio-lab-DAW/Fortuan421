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
   WCE 1g (Ilja 15 Dec 00:00): no outline (a raised piece, shaded, joined to the frame by two small round fillets placed with CSS anchor
   positioning); hover light is local: only the piece under the pointer lights the nearby part of its own well's walls (a ring with a radial
   fall-off), the name lights brighter, everything a little more subtle.
   WCE 1f: the tab is a raised piece of the light engine (.wceRim, height 2.5); lamps of the strips next to it light its sides through the
   engine hook room.ext (added in lspRoom; reads only lamps within reach, only when this room is relit). ===== */
const WCE={ids:['p1mxB','mxVw','mxDev','mxCmp','mxCab','mxSetB'],
  names:{p1mxB:'Push mixer mode',mxVw:'Channel view',mxDev:'Spectrum overlay',mxCmp:'Compact channels',mxCab:'Cables',mxSetB:'Mixer settings'},
  gear:'<svg viewBox="0 0 24 24" aria-hidden="true"><path fill="currentColor" fill-rule="evenodd" d="M10.34 4.28L10.59 1.49L13.41 1.49L13.66 4.28L16.29 5.36L18.43 3.57L20.43 5.57L18.64 7.71L19.72 10.34L22.51 10.59L22.51 13.41L19.72 13.66L18.64 16.29L20.43 18.43L18.43 20.43L16.29 18.64L13.66 19.72L13.41 22.51L10.59 22.51L10.34 19.72L7.71 18.64L5.57 20.43L3.57 18.43L5.36 16.29L4.28 13.66L1.49 13.41L1.49 10.59L4.28 10.34L5.36 7.71L3.57 5.57L5.57 3.57L7.71 5.36ZM12 8.7a3.3 3.3 0 1 0 0 6.6a3.3 3.3 0 1 0 0 -6.6Z"/></svg>',wasOpen:false};
function wceOn(){return UI.wceX!==false}
function wceCss(){if(document.getElementById('wceCss'))return;const st=document.createElement('style');st.id='wceCss';st.textContent=`
html body #mixWin.wceOn{border-top-right-radius:12px!important}
html body #mixWin.wceOn>.fwh{top:-1px!important;right:-1px!important;left:auto!important;height:28px!important;min-height:0!important;max-width:none!important;padding:0 5px!important;gap:5px!important;box-sizing:border-box!important;display:flex!important;align-items:center!important;
  border-radius:0 12px 0 12px!important;border:0!important;background:linear-gradient(180deg,rgb(27,29,36),rgb(20,21,27) 60%,rgb(15,16,21))!important;box-shadow:inset 0 -2px 2px -1px rgba(0,0,0,.55),inset 2px 0 2px -1px rgba(255,255,255,.05)!important;anchor-name:--wceTab;overflow:clip!important;z-index:41!important;cursor:grab;transition:opacity .12s .3s}
html body #mixWin.wceOn>.fwh::before,html body #mixWin.wceOn>.fwh::after{display:none!important}
html body #mixWin.wceOn>.fwh .fwx{display:flex!important;align-items:center;gap:2px;min-width:0}
html body #mixWin.wceOn>.fwh .fwx>:not(.wceS),html body #mixWin.wceOn>.fwh #p1mxB:not(.wceS),html body #mixWin>.fwh .wcePin{display:none!important}
html body #mixWin.wceOn>.fwh .fwt,html body #mixWin.wceOn>.fwh .fwc{box-sizing:border-box;height:20px!important;min-height:0!important;border-radius:5px;margin:0!important;flex:none;
  background:linear-gradient(180deg,rgba(0,0,0,.62),rgba(0,0,0,.4) 7px)!important;border:1px solid!important;border-color:rgba(0,0,0,.8) rgba(0,0,0,.5) rgba(255,255,255,.12) rgba(0,0,0,.5)!important;transition:border-color .12s,color .12s}
html body #mixWin.wceOn>.fwh .fwt{display:flex!important;align-items:center;gap:7px;padding:0 3px 0 9px!important;font:600 11px/1 Inter,system-ui,sans-serif!important;letter-spacing:.1em;text-transform:uppercase;color:#b9bdc9;white-space:nowrap;cursor:inherit}
#mixWin .wceN{display:block;text-box:trim-both cap alphabetic;pointer-events:none}
html body #mixWin.wceOn>.fwh .fwc{display:grid!important;place-items:center!important;place-content:center!important;width:20px!important;min-width:0!important;max-width:20px!important;padding:0!important;font-size:0!important;line-height:0!important;color:#aeb3c1;cursor:pointer}
#mixWin>.fwh .wceXi{display:none}
html body #mixWin.wceOn>.fwh .wceXi{display:block;width:10px;height:10px;pointer-events:none;background:currentColor;-webkit-mask:url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 8 8'%3E%3Cpath d='M1 1l6 6M7 1l-6 6' stroke='black' stroke-width='1.3' stroke-linecap='round'/%3E%3C/svg%3E") center/contain no-repeat}
#mixWin>.fwh .wceGear{display:none}
html body #mixWin.wceOn>.fwh .wceGear{all:unset;display:grid;place-items:center;width:14px;height:14px;border-radius:3px;color:#8f94a3;cursor:pointer;flex:none;transition:color .12s}
#mixWin .wceGear svg{width:12px;height:12px;display:block;transition:transform .3s}
html body #mixWin.wceOn>.fwh .fwc.wceHot{color:#ff7a7a}
html body #mixWin.wceOn>.fwh .wceGear.wceHot{color:#fff}
html body #mixWin.wceOn>.fwh .wceGear.wceHot svg{transform:rotate(22.5deg)}
html body #mixWin.wceOn>.fwh .fwt.wceHot{color:#eef1f8}
html body #mixWin.wceOn>.fwh .fwt.wceHot:has(.wceGear.wceHot){color:#b9bdc9}
html body #mixWin.wceOn>.fwh .fwt,html body #mixWin.wceOn>.fwh .fwc{position:relative}
html body #mixWin.wceOn>.fwh .fwt::after,html body #mixWin.wceOn>.fwh .fwc::after{content:'';position:absolute;inset:-1px;border-radius:inherit;padding:1px;pointer-events:none;opacity:0;transition:opacity .14s;
  background:radial-gradient(circle at var(--wceLx,50%) 55%,rgba(var(--wceLc,170,205,255),var(--wceLa,.38)),rgba(var(--wceLc,170,205,255),0) var(--wceLr,30px));-webkit-mask:linear-gradient(#000 0 0) content-box,linear-gradient(#000 0 0);-webkit-mask-composite:xor;mask-composite:exclude}
html body #mixWin.wceOn>.fwh .fwt.wceHot::after{opacity:1;--wceLx:38%;--wceLr:46px;--wceLa:.42;--wceLc:220,228,245}
html body #mixWin.wceOn>.fwh .fwt.wceHot:has(.wceGear.wceHot)::after{--wceLx:calc(100% - 10px);--wceLr:26px;--wceLa:.4;--wceLc:170,205,255}
html body #mixWin.wceOn>.fwh .fwc.wceHot::after{opacity:1;--wceLr:20px;--wceLa:.4;--wceLc:255,120,120}
html body #mixWin.wceOn>.fwh .fwt.wceHot .wceN{color:#f4f6fb}
#mixWin>.wceFil{display:none}
html body #mixWin.wceOn:not(.wcePinned)>.wceFil{display:block;position:absolute;position-anchor:--wceTab;width:8px;height:8px;pointer-events:none;z-index:41}
html body #mixWin.wceOn>.wceFil.a{right:anchor(left);top:anchor(top);background:radial-gradient(circle at 0 100%,transparent 7.5px,rgb(27,29,36) 8px)}
html body #mixWin.wceOn>.wceFil.b{right:anchor(right);top:anchor(bottom);background:radial-gradient(circle at 0 100%,transparent 7.5px,rgb(16,17,22) 8px)}
html body #mixWin.wceOn>.fwh .wceS,html body #mixWin.wceOn>.fwh #p1mxB.wceS{display:grid!important;place-items:center;height:20px!important;min-height:0!important;width:auto!important;min-width:20px;padding:0 3px!important;margin:0!important;border:0!important;border-radius:5px;background:transparent!important;color:#8f94a3;order:0}
html body #mixWin.wceOn>.fwh .wceS.wceHot{color:#fff}
html body #mixWin.wceOn>.fwh .wceS.on{color:#7fb8ff}
html body #mixWin.wceOn>.fwh .wceS>span,html body #mixWin.wceOn>.fwh .wceS>.cr{display:none!important}
html body #mixWin.wceOn>.fwh .wceS svg{width:13px!important;height:13px!important}
html body #mixWin.wceOn .mx.master{padding-top:33px!important}
#mixWin>.fwh>.wceRim{display:none}
html body #mixWin.wceOn>.fwh>.wceRim{display:block;position:absolute;inset:0;border-radius:inherit;pointer-events:none}
#mixWin .wceDot{display:none}
html body #mixWin.wceOn.wcePinned>.fwh{opacity:0}
html body #mixWin.wceOn.wcePinned>.fwh:hover,html body #mixWin.wceOn.wcePinned>.fwh:focus-within,html body #mixWin.wceOn.wcePinned.mv>.fwh{opacity:1;transition-delay:0s}
html body #mixWin.wceOn.wcePinned>.wceDot{display:block;position:absolute;right:9px;top:9px;width:6px;height:6px;border-radius:50%;background:#ffb054;pointer-events:none;z-index:8;transition:opacity .12s .3s}
html body #mixWin.wceOn.wcePinned>.fwh:hover~.wceDot{opacity:0;transition-delay:0s}
@media (hover:none){html body #mixWin.wceOn.wcePinned>.fwh{opacity:1}}
body.fxmin #mixWin.wceOn>.fwh,body.fxmin #mixWin .wceDot,body.fxmin #mixWin .wceGear svg{transition:none}`;document.head.appendChild(st)}
function wceStars(w){const all=UI.wceStar||{},s=all[w.id]||{};for(const id of WCE.ids){const b=w.querySelector('#'+id);if(b)b.classList.toggle('wceS',!!s[id])}}
function wceSetPin(w,on){w.classList.toggle('wcePinned',!!on);UI.wcePin=UI.wcePin||{};UI.wcePin[w.id]=!!on;saveUI();try{window.LSP_HOOKS&&LSP_HOOKS.touch(w)}catch(_){}}
function wceMix(){const w=document.getElementById('mixWin');if(!w)return;wceCss();const on=wceOn();
  w.classList.toggle('wceOn',on);const h=w.querySelector(':scope>.fwh');if(!h)return;
  const t0=h.querySelector('.fwt');
  if(t0&&!t0.querySelector('.wceN')){const n=document.createElement('span');n.className='wceN';while(t0.firstChild)n.appendChild(t0.firstChild);t0.appendChild(n)}
  if(t0&&!t0.querySelector('.wceGear')){const b=document.createElement('span');b.setAttribute('role','button');b.tabIndex=0;b.className='wceGear';b.onkeydown=e=>{if(e.key==='Enter'||e.key===' '){e.preventDefault();e.stopPropagation();wceSettings(w)}};b.title='Mixer settings';b.setAttribute('aria-label','Mixer settings');b.innerHTML=WCE.gear;
    t0.appendChild(b);b.addEventListener('pointerdown',e=>{e.stopPropagation()});b.onclick=e=>{e.stopPropagation();if(!WCE.wasOpen)wceSettings(w);WCE.wasOpen=false;if(e.detail)b.blur()}}
  const xc=h.querySelector('.fwc');if(xc&&!xc.querySelector('.wceXi')){const i=document.createElement('i');i.className='wceXi';xc.appendChild(i)}
  if(!WCE.cap){WCE.cap=1;window.addEventListener('pointerdown',e=>{const g=e.target&&e.target.closest&&e.target.closest('#mixWin .wceGear');if(g){const p=document.getElementById('mxsPop');WCE.wasOpen=!!p&&!p.hidden}},true)}
  if(!h.querySelector(':scope>.wceRim')){const r=document.createElement('i');r.className='wceRim';h.appendChild(r)}
  if(!w.querySelector(':scope>.wceFil')){for(const c of ['a','b']){const f=document.createElement('i');f.className='wceFil '+c;w.appendChild(f)}}
  if(!w.querySelector(':scope>.wceDot')){const d=document.createElement('i');d.className='wceDot';w.appendChild(d)}
  if(!h._wce){h._wce=1;h.addEventListener('contextmenu',e=>{if(!wceOn())return;e.preventDefault();e.stopPropagation();wceMenu(w,e.clientX,e.clientY)});
    const setHot=t=>{const g=t&&t.closest&&t.closest('.wceGear'),x=t&&t.closest&&t.closest('.fwc'),st=t&&t.closest&&t.closest('.wceS'),f=t&&t.closest&&t.closest('.fwt'),want=new Set([g,x,st,f].filter(Boolean));
      for(const e of h.querySelectorAll('.wceHot'))if(!want.has(e))e.classList.remove('wceHot');for(const e of want)e.classList.add('wceHot');
      /* the hover light stays local (a ring on the hovered piece's own well, CSS): an engine lamp inside the tab also lit the tab's raised rim and cut a hole round the gear */};
    h.addEventListener('pointerover',e=>setHot(e.target));h.addEventListener('pointerleave',()=>setHot(null));
    try{if(window.LSP_HOOKS){LSP_HOOKS.room({sel:'#mixWin>.fwh',lit:'#mixWin>.fwh .wceNoLamp'/* no lamps inside the tab: its rim is lit from outside only */,ext:'#mixWin .mxs'});LSP_HOOKS.relief('#mixWin.wceOn>.fwh>.wceRim',2.5);LSP_HOOKS.relief('#mixWin.wceOn>.fwh .fwt,#mixWin.wceOn>.fwh .fwc',-1.5)}}catch(_){}}
  const t=t0;if(t)t.title=on?'Drag to move · right-click for the Mixer menu':'';
  wceStars(w);wceSetPin(w,on&&!!(UI.wcePin&&UI.wcePin[w.id]))}
function wceSettings(w){/* the Mixer settings pop-up, placed under the gear (its own button #mxSetB is hidden in the notch) */const g=w.querySelector(':scope>.fwh .wceGear'),b=document.getElementById('mxSetB');
  if(!g||!wceOn()||(b&&b.classList.contains('wceS'))){if(b)b.click();return}mxsPop();const p=document.getElementById('mxsPop');if(!p||p.hidden)return;
  const r0=p.getBoundingClientRect(),zf=(parseFloat(p.style.left)>0&&r0.left>0)?r0.left/parseFloat(p.style.left):1,r=g.getBoundingClientRect();let y=r.bottom+8;if(y+r0.height>innerHeight-6)y=Math.max(6,innerHeight-r0.height-6);
  p.style.left=clamp(r.right+40-r0.width,6,innerWidth-r0.width-6)/zf+'px';p.style.top=y/zf+'px'}
function wceMenu(w,x,y){const btn=id=>w.querySelector('#'+id),isOn=id=>{const b=btn(id);return !!b&&b.classList.contains('on')},clk=id=>{const b=btn(id);if(b)b.click()};
  const vk=UI.mxView||'wave',push=btn('p1mxB'),hasPush=!!push&&!push.hidden,stars=(UI.wceStar&&UI.wceStar[w.id])||{};
  const star=id=>({label:WCE.names[id],sw:1,check:!!stars[id],act:()=>{UI.wceStar=UI.wceStar||{};const s=UI.wceStar[w.id]=UI.wceStar[w.id]||{};s[id]=!s[id];saveUI();wceStars(w)}});
  const items=[{head:'Mixer'},
    {label:'Mixer settings…',sub:'everything: what the channels show, their size, the level meters, the fader design',ic:WCE.gear,act:()=>wceSettings(w)},'-',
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
window.WCE_HOOKS={mix:wceMix,menu:wceMenu,pin:wceSetPin,settings:wceSettings};
/* ===== end of task WCE 1 ===== */
