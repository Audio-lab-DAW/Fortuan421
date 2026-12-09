/* ===== task PNS (Ilja, 9 Dec 2026, 22:00): the track pan as two screens. Ilja: "remove the C and the number counting from the pan. Make the whole
   screen a stereoscope with a line ... under it a separate screen along the length, that's the actual slider ... you can slide on the pan or on that
   slider ... it shows a small number ... C in the centre, and the C becomes a number when it's panned left or right."
   The half dial (.lfpw) keeps its job and its drag, but shows no arc, needle or read-out any more: the whole screen is the stereoscope (task UF3's
   goniometer fills it, as its canvas follows the dial's svg box) with a faint centre mark and a bright line where the pan sits. The pan slider
   (.lfps, the one small tracks already use) stands under it in the next grid row, same columns, when that cell is free and shown; otherwise the
   read-out sits small in the screen's corner. Layout is checked only when headers change (no work per frame); the line follows the dial's needle
   attribute through one MutationObserver per pan. ===== */
(function pnsPan(){
 const S='html body #hdrin#hdrin#hdrin .hdr .zw>.lfpw:not(.lfpf)',st=document.createElement('style');st.id='pnsCss';
 st.textContent=
  S+'>.hpd{position:absolute!important;inset:0;width:auto!important;height:auto!important;gap:0!important;cursor:ew-resize}'+
  S+' .hpd svg{position:absolute!important;left:2px;top:1px;width:calc(100% - 4px)!important;height:calc(100% - 2px)!important}'+
  S+' .hpd svg>*{visibility:hidden!important}'+
  /* UF3's goniometer is a half disc as high as the screen; stretched sideways it fills the whole screen */
  S+'>.ufsc{transform:scaleX(var(--pnsk,1));transform-origin:50% 50%}'+
  S+' .hpd output,'+S+' .hpd span{display:none!important}'+
  S+'>.pnsC{position:absolute;left:50%;top:3px;bottom:3px;width:0;margin-left:-.5px;border-left:1px dotted rgba(205,214,235,.22);pointer-events:none;z-index:1}'+
  S+'>.pnsP{position:absolute;top:2px;bottom:2px;left:calc(var(--pn,.5) * (100% - 8px) + 4px);width:1.5px;margin-left:-.75px;border-radius:1px;background:#eef1f7;box-shadow:0 0 2px rgba(238,241,247,.55);pointer-events:none;z-index:2}'+
  S+'.pnsK .hpd output{display:block!important;position:absolute;right:2px;bottom:0;margin:0!important;min-width:0!important;font-size:8px!important;line-height:9px!important;color:#aeb4c2!important;z-index:2;pointer-events:none}'+
  'html body #hdrin#hdrin#hdrin:not(.small):not(.huge) .hdr.hdr .zw>.lfps.pnsOn{display:flex!important;height:auto!important;min-height:0!important;align-self:stretch}'+
  /* the slider screen: a bright handle line, the read-out small and with no box of its own: 'C' in the middle when centred, else on the side away from the handle */
  'html body #hdrin#hdrin#hdrin:not(.small):not(.huge) .hdr.hdr .zw>.lfps.pnsOn output{display:block!important;position:absolute!important;top:50%!important;left:50%!important;transform:translate(-50%,-50%);margin:0!important;padding:0!important;min-width:0!important;background:none!important;box-shadow:none!important;border:0!important;font-size:8.5px!important;line-height:10px!important;color:#c9ceda!important;text-shadow:0 0 2px #0b0c0f,0 0 1px #0b0c0f;z-index:2;pointer-events:none}'+
  'html body #hdrin#hdrin#hdrin:not(.small):not(.huge) .hdr.hdr .zw>.lfps.pnsOn.pnsR output{left:3px!important;transform:translateY(-50%)}html body #hdrin#hdrin#hdrin:not(.small):not(.huge) .hdr.hdr .zw>.lfps.pnsOn.pnsL output{left:auto!important;right:3px!important;transform:translateY(-50%)}'+
  'html body #hdrin#hdrin#hdrin:not(.small):not(.huge) .hdr.hdr .zw>.lfps.pnsOn>em.hk{width:2px!important;margin-left:-1px;background:#eef1f7!important;box-shadow:0 0 3px rgba(238,241,247,.5)}';
 document.head.appendChild(st);
 const seen=new WeakSet(),span=v=>{const m=/(\d+)\s*\/\s*span\s*(\d+)/.exec(v||'');return m?[+m[1],+m[2]]:null};
 function pnsN(w){const n=w.querySelector('.hpd .hpn');if(!n)return;const x=+n.getAttribute('x2');if(!isFinite(x))return;const v=Math.asin(Math.max(-1,Math.min(1,(x-24)/15)))/Math.PI+.5;w.style.setProperty('--pn',v.toFixed(4));const sl=w.parentElement&&w.parentElement.querySelector(':scope>.lfps');if(sl){sl.classList.toggle('pnsR',v>.502);sl.classList.toggle('pnsL',v<.498)}}
 function pnsLay(){const H=document.getElementById('hdrin');if(!H)return;let ch=false;
  for(const w of H.querySelectorAll('.hdr .zw>.lfpw:not(.lfpf)')){const zw=w.parentElement,sl=zw.querySelector(':scope>.lfps');
   if(!seen.has(w)){seen.add(w);w.insertAdjacentHTML('beforeend','<i class="pnsC"></i><i class="pnsP"></i>');const n=w.querySelector('.hpd .hpn');if(n)new MutationObserver(()=>pnsN(w)).observe(n,{attributes:true,attributeFilter:['x2']})}
   pnsN(w);if(!w.offsetWidth){continue}
   {const sv=w.querySelector('.hpd svg');if(sv){const b=sv.getBoundingClientRect(),vb=sv.viewBox&&sv.viewBox.baseVal;if(b.width>4&&vb&&vb.width){const k0=Math.min(b.width/vb.width,b.height/vb.height),cy=(b.height-vb.height*k0)/2-vb.y*k0+24*k0,R=Math.max(6,Math.min(cy-1,b.width/2-1)),k=Math.max(1,Math.min(4,b.width/(2*R)));w.style.setProperty('--pnsk',k.toFixed(3))}}}
   /* the screen and the slider are the same control (one data-c); a drag paints only the one being dragged, so the other follows here */
   if(sl&&!sl._pnsO){const o1=sl.querySelector('output'),o2=w.querySelector('.hpd output'),id=sl.dataset.c;if(o1&&o2&&id){sl._pnsO=1;const sync=()=>{if(o1.textContent!==o2.textContent&&typeof ctlPaintId==='function')try{ctlPaintId(id)}catch(e){}};const mo=new MutationObserver(sync);mo.observe(o1,{childList:true,characterData:true,subtree:true});mo.observe(o2,{childList:true,characterData:true,subtree:true})}}
   const cs=getComputedStyle(w),C=span(cs.gridColumn),R=span(cs.gridRow);let ok=false;
   if(sl&&C&&R&&getComputedStyle(zw).display==='grid'){const r=R[0]+R[1];ok=true;
    for(const e of zw.children){if(e===w||e===sl||e.classList.contains('lfpw')||!e.offsetWidth)continue;const c2=span(getComputedStyle(e).gridColumn),r2=span(getComputedStyle(e).gridRow);if(!c2||!r2)continue;
     if(r2[0]<=r&&r<r2[0]+r2[1]&&c2[0]<C[0]+C[1]&&C[0]<c2[0]+c2[1]){ok=false;break}}
    if(ok){const v=r+' / span 1';/* the grid code sets grid-area inline with !important, so the row is set the same way and put back when the slider leaves */if(!sl.classList.contains('pnsOn')||sl.style.getPropertyValue('grid-row-start')!==String(r)){if(sl._pnsR==null)sl._pnsR=[sl.style.getPropertyValue('grid-row-start'),sl.style.getPropertyValue('grid-row-end'),sl.style.getPropertyPriority('grid-row-start')];sl.style.setProperty('grid-row',v,'important');sl.classList.add('pnsOn');ch=true}
     const zb=zw.getBoundingClientRect(),sb=sl.getBoundingClientRect();if(!sb.height||sb.bottom>zb.bottom+1){ok=false}}}
   if(!ok&&sl&&sl.classList.contains('pnsOn')){sl.classList.remove('pnsOn');const o=sl._pnsR;if(o){sl.style.setProperty('grid-row-start',o[0],o[2]);sl.style.setProperty('grid-row-end',o[1],o[2]);sl._pnsR=null}ch=true}
   if(w.classList.contains('pnsK')===ok){w.classList.toggle('pnsK',!ok);ch=true}}
  if(ch&&window.LSP_HOOKS&&LSP_HOOKS.refresh)LSP_HOOKS.refresh()}
 let q=0;const soon=()=>{if(q)return;q=requestAnimationFrame(()=>{q=0;pnsLay()})};
 function start(){const H=document.getElementById('hdrin');if(!H){setTimeout(start,500);return}
  new MutationObserver(ms=>{for(const m of ms){const t=m.target;if(t===H||(t.classList&&(t.classList.contains('zw')||t.classList.contains('hdr')))){soon();return}if(m.type==='attributes'&&t===H){soon();return}}}).observe(H,{childList:true,subtree:true,attributes:true,attributeFilter:['class']});
  new ResizeObserver(soon).observe(H);soon()}
 window.PNS_HOOKS={lay:pnsLay};
 if(document.readyState==='loading')document.addEventListener('DOMContentLoaded',start);else start()})();
/* ===== end of task PNS ===== */
