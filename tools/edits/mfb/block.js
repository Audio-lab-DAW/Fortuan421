/* ===== task MFB (Ilja 16 Dec 2026, pick "B + E" on the Mixer top designs page): each Mixer channel shows its track icon in the header (the same
   icon as on the track list), and a group and its channels sit together: one tinted background runs behind the group channel and all its channels,
   a bridge line in the group colour spans their tops with a folder tab (the group's icon and name), the grouped channels move down a little so the
   bridge has room, and the group channel itself is thinner (80 points, unless its width was dragged with MCW). Replaces the MXG coloured frame. No loop, canvas, timer or observer: it only adds a few
   elements and classes when the Mixer is rebuilt (wrapper on renderMixer after mxgSync). Switch: UI.mfbOff=true brings back the MXG frame. */
{const st=document.createElement('style');st.id='mfbCss';st.textContent=
 '#mixWin .mxn .mfbi{display:inline-grid;place-items:center;width:13px;height:13px;flex:none;margin-right:3px;color:var(--c);vertical-align:-2px}'+
 '#mixWin .mxn .mfbi svg{width:13px!important;height:13px!important;display:block}#mixWin .mx.kgrp .mxn .mfbi{display:none}'+
 'body:not(.mfbOff) #mixWin .mxs .mx.mxg{box-shadow:none!important;margin-top:15px;position:relative;overflow:visible}'+
 '#mixWin:not(.mxcmp) .mxs .mx.mfbN{width:80px!important;flex-basis:80px!important}'+
 '#mixWin .mx>.mfbg{position:absolute;left:-2px;right:-2px;top:-16px;bottom:-1px;z-index:-1;pointer-events:none;background:linear-gradient(color-mix(in srgb,var(--gc) 20%,transparent),color-mix(in srgb,var(--gc) 7%,transparent) 120px,color-mix(in srgb,var(--gc) 4%,transparent))}'+
 '#mixWin .mx.mxgl>.mfbg{left:-1px;border-top-left-radius:10px}#mixWin .mx.mxgr>.mfbg{right:-1px;border-top-right-radius:10px}'+
 '#mixWin .mx>.mfbg:before{content:"";position:absolute;left:0;right:0;top:0;height:9px;border-top:2px solid var(--gc)}'+
 '#mixWin .mx.mxgl>.mfbg:before{border-left:2px solid var(--gc);border-top-left-radius:10px}#mixWin .mx.mxgr>.mfbg:before{border-right:2px solid var(--gc);border-top-right-radius:10px}'+
 '#mixWin .mx>.mfbt{position:absolute;left:5px;top:-17px;height:13px;max-width:calc(100% + 40px);display:flex;align-items:center;gap:3px;padding:0 9px 0 5px;border-radius:6px 8px 0 0;background:var(--gc);color:#111;font:700 10px/13px system-ui,sans-serif;white-space:nowrap;overflow:hidden;z-index:2;pointer-events:none;clip-path:polygon(0 0,calc(100% - 6px) 0,100% 100%,0 100%)}'+
 '#mixWin .mx>.mfbt .mfbi{display:inline-grid;width:10px;height:10px;color:#111}#mixWin .mx>.mfbt .mfbi svg{width:10px!important;height:10px!important;display:block}'+
 '#mixWin .mx>.mfbt span{overflow:hidden;text-overflow:ellipsis}';document.head.appendChild(st)}
function mfbIcon(t){if(t.icon)return ticHtml(t.icon);if(t.kind==='group')return TGI.m;return t.kind==='audio'?ICW:ICK}
function mfbSync(){const w=document.getElementById('mixWin');if(!w||w.hidden)return;document.body.classList.toggle('mfbOff',!!UI.mfbOff);
  for(const mx of w.querySelectorAll('.mxs>.mx[data-id]')){const t=trkById(mx.dataset.id);if(!t)continue;
    const nm=mx.querySelector('.mxn');if(nm&&!nm.querySelector(':scope>.mfbi')){const i=document.createElement('i');i.className='mfbi';i.setAttribute('aria-hidden','true');i.innerHTML=mfbIcon(t);const b=nm.querySelector(':scope>b');if(b)b.before(i);else nm.prepend(i)}
    mx.classList.toggle('mfbN',!UI.mfbOff&&t.kind==='group'&&mx.classList.contains('mxg')&&!(typeof mcwW==='function'&&mcwW(t)));mx.querySelector(':scope>.mfbg')?.remove();mx.querySelector(':scope>.mfbt')?.remove();if(UI.mfbOff||!mx.classList.contains('mxg'))continue;
    const g=document.createElement('i');g.className='mfbg';mx.prepend(g);
    const G=t.kind==='group'?t:grpOf(t);if(G&&(t.kind==='group'||mx.classList.contains('mxgl'))){const b=document.createElement('i');b.className='mfbt';b.title='Group: '+G.name;b.innerHTML='<i class="mfbi">'+mfbIcon(G)+'</i><span>'+esc(G.name)+'</span>';mx.prepend(b)}}}/* a run of a group's channels that a loose channel splits gets its own tab */
{const _rmF=renderMixer;renderMixer=function(){const r=_rmF.apply(this,arguments);try{mfbSync()}catch(e){console.error('Fortuan mixer group tops',e)}return r}}
