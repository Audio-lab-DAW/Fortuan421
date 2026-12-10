/* ===== task MXE (10 Dec, Ilja: "the frame rate of the frosting of the mixer is still extremely low. Why is the frosting on the settings
   fast and low on CPU but not on the mixer, even though it's the same engine supposedly?") =====
   It was not the same engine: section 18 took the Mixer off the glass engine (8 Dec) and section 19 gave it a small 2D copy redrawn about 30
   times a second while playing and once a second when stopped, and section 17 sent the arrangement to the Mixer's glass only 8 times a
   second. Now the Mixer is floating glass again, exactly like Settings: the same engine (GLF), every frame, no throttle, the same
   Transparency, Frosting and Dark tint. The strips are lightly tinted glass that follows Transparency (solid at 0 %).
   UI.mxeOn=false = the 8 Dec Mixer (solid window + cheap frost). */
{const _n=pr3NoGl;pr3NoGl=function(){return UI.mxeOn===false?_n.apply(this,arguments):false}}
{const _m=pr3MoOnly;pr3MoOnly=function(L){return UI.mxeOn===false?_m.apply(this,arguments):false}}
function mxeSync(){const w=document.getElementById('mixWin');if(!w)return;const on=UI.mxeOn!==false;if(w.classList.contains('mxe')!==on)w.classList.toggle('mxe',on);
  let t=1;try{t=mxgT()}catch(e){}const v=(.12+.88*(1-t)).toFixed(3);if(w.style.getPropertyValue('--mxea')!==v)w.style.setProperty('--mxea',v)}
{const _d=mxgDirty;mxgDirty=function(){const r=_d.apply(this,arguments);try{mxeSync()}catch(e){}return r}}
{const _gc=glfCands;glfCands=function(){const L=_gc.apply(this,arguments);try{mxeSync()}catch(e){}return L}}
(function mxeCss(){const s=document.createElement('style');s.id='mxeCss';s.textContent='html body #mixWin.mxe.mxe .mx[data-id]:not(.sel):not(.master){background-color:rgba(23,25,29,var(--mxea,.12))!important}';document.head.appendChild(s)})();
/* One shape (Ilja: the raised tab with the grip, Push and Waveform buttons is frosted as one piece with the Mixer, and the line goes around
   the whole shape): the window's own top line is hidden and drawn by i.mxeTop only from the left corner up to the tab, so no line runs
   between the tab and the body; the tab's sides continue into the window's sides, in the same colour. Sizes come from a ResizeObserver
   (read after layout, never forcing one). */
function mxeTop(){const w=document.getElementById('mixWin'),h=w&&w.querySelector(':scope>.fwh');if(!w||!h)return;let i=w.querySelector(':scope>i.mxeTop');
  if(!i){i=document.createElement('i');i.className='mxeTop';i.setAttribute('aria-hidden','true');w.appendChild(i)}
  if(!MXE.ro&&typeof ResizeObserver==='function'){MXE.ro=new ResizeObserver(()=>{const W=w.offsetWidth,T=h.offsetWidth,v=Math.max(0,W-T+1)+'px';if(w.style.getPropertyValue('--mxetw')!==v)w.style.setProperty('--mxetw',v)});MXE.ro.observe(w);MXE.ro.observe(h)}}
const MXE={ro:null};
{const _s=mxeSync;mxeSync=function(){const r=_s.apply(this,arguments);try{if(UI.mxeOn!==false){const w=document.getElementById('mixWin');if(w&&!w.hidden&&!w.querySelector(':scope>i.mxeTop'))mxeTop()}}catch(e){}return r}}
(function mxeCss2(){const s=document.createElement('style');s.id='mxeCss2';s.textContent=
  'html body #mixWin.mxe.mxe{border-top-color:transparent!important}'+
  'html body #mixWin:not(.mxe)>i.mxeTop{display:none}'+
  'html body #mixWin.mxe>i.mxeTop{position:absolute;left:-1px;top:-1px;width:var(--mxetw,0);height:14px;box-sizing:border-box;border:1px solid transparent;border-top-color:rgba(255,255,255,.24);border-top-left-radius:12px;pointer-events:none;z-index:7;display:block;margin:0;padding:0}'+
  'html body #mixWin.mxe>.fwh{border-color:rgba(255,255,255,.24)!important}'+
  /* the window's inner top light (::after inset shadows) would still draw a line under the tab: cut its top 10 px there */
  'html body #mixWin.mxe.mxe::after{clip-path:polygon(0 0,var(--mxetw,100%) 0,var(--mxetw,100%) 10px,100% 10px,100% 100%,0 100%)}';document.head.appendChild(s)})();
try{mxeSync()}catch(e){}
/* the glass engine bends the picture along every edge of a panel (the lens), which drew a bright seam where the tab meets the body: the body
   bends only on its left, right and bottom edges, the tab on its top, left and right edges, so the two read as one piece of glass */
function mxeEdges(it){if(UI.mxeOn===false||!it||!it.el)return '';const w=document.getElementById('mixWin');if(!w)return '';if(it.el===w)return 'lrb';if(it.el.parentElement===w&&it.el.classList.contains('fwh'))return 'tlr';return ''}
/* the window's 1 px top border row was not under any glass panel (the panels start inside the border), so with the top line hidden the
   unblurred song view showed through as a thin bright seam: the body's glass now starts 1 px higher and the tab's reaches 1 px lower */
function mxePanel(it,d){const e=mxeEdges(it);if(!e)return;d.edges=e;d.rimEdges=e;const R=d.rect;if(!R)return;d.rect=e==='lrb'?[R[0],R[1]-1,R[2],R[3]+1]:[R[0],R[1],R[2],R[3]+1]}
window.MXE_HOOKS={sync:mxeSync,top:mxeTop,edges:mxeEdges,panel:mxePanel};
/* ===== end task MXE ===== */
