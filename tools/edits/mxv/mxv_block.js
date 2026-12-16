/* ===== task MXV (Ilja, 15 Dec 2026): Output volume slides out from behind the Mixer tab =====
   Ilja (04:22): the master / DAC volume must be changeable from the top of the Mixer, instantly; (04:25) it reveals itself from the
   back of the Mixer when the mouse gets near it. The old bar only fitted in some widths (mxb2 hid it, so with many tracks only MIXER, gear
   and X were left). Now a small speaker stub with the level (44%) is always in the tab, at every width and track count; the slider and the
   device name are a drawer behind the tab, slid out by CSS :hover (stub, tab or a 48 px strip to its left) with the bounce ease of
   the Mixer button. Dragging the slider keeps it open. Cost: CSS only (transform/opacity on a held layer), one text write in dacPaint;
   no loop, no timer, no observer. UI.mxvX=false = the old bar. Lightest (body.fxmin) has no slide.    16 Dec (Ilja): the always-visible stub (speaker + 38%) overlapped the Proxima channel and made the tab wider than the Master strip. It is now
   a small speaker button (icon only); pressing it floats the panel (name, slider, %) above the Mixer, outside click / Esc closes it. Hover did not work for Ilja. */
const MXV_CSS=`
html body:not(.mxvOff) #mixWin>.fwh .dacw{display:flex!important;flex:none;overflow:visible;position:static;align-items:center}
html body:not(.mxvOff) #mixWin .dacw .mxvS{display:inline-flex;align-items:center;gap:4px;height:22px;padding:0 5px;box-sizing:border-box;border-radius:6px;font:var(--fw6) var(--fs1) var(--ffu);color:#e6e8ee;cursor:pointer;white-space:nowrap;min-width:26px;justify-content:center}
html body:not(.mxvOff) #mixWin .dacw .mxvS output{display:none}
html body:not(.mxvOff) #mixWin>.fwh.mxvO .dacw .mxvS{background:rgba(255,255,255,.14)}
html body:not(.mxvOff) #mixWin .dacw .mxvS svg{width:14px;height:14px;flex:none;stroke:currentColor;fill:none;stroke-width:1.7;stroke-linecap:round;stroke-linejoin:round}
html body:not(.mxvOff) #mixWin .dacw .mxvS.off{color:#7d8292}
html body:not(.mxvOff) #mixWin.fwin.fwin>.fwh{overflow:visible!important}
html body:not(.mxvOff) #mixWin .dacw .dacv{position:absolute;right:0;bottom:calc(100% + 8px);height:34px!important;padding:0 12px!important;margin:0;
 background:rgb(var(--gtr2));border:1px solid rgba(255,255,255,.24);border-radius:10px;opacity:0;transform:translateY(8px);pointer-events:none;
 transition:transform .3s cubic-bezier(.34,1.56,.64,1),opacity .16s linear}
html body:not(.mxvOff) #mixWin .dacw .dacv input{flex:none;width:110px}
html body:not(.mxvOff) #mixWin .dacw .dacv{flex-wrap:wrap;height:auto!important;width:max-content;min-width:250px;max-width:340px;box-sizing:border-box;padding:8px 12px!important;row-gap:6px}
html body:not(.mxvOff) #mixWin .dacw .dacv small{order:-1;flex:0 0 100%;max-width:none;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;font:var(--fw6) var(--fs2) var(--ffu);color:#e6e8ee}
html body:not(.mxvOff) #mixWin .dacw .dacv input{flex:1 1 120px;width:auto;min-width:100px}
html body:not(.mxvOff) #mixWin>.fwh.mxvO .dacv,html body:not(.mxvOff) #mixWin>.fwh:has(.dacv input:active) .dacv{opacity:1;transform:none;pointer-events:auto}
html body.fxmin:not(.mxvOff) #mixWin .dacw .dacv{transition:none}
`;
function mxvCss(){if(document.getElementById('mxvCss'))return;const st=document.createElement('style');st.id='mxvCss';st.textContent=MXV_CSS;document.head.appendChild(st)}
/* the level in the stub, copied from DAC; without the output-device API (older shell, other OS) the panel is the app's own Master level instead */
function mxvSync(){const s=document.querySelector('#mixWin .dacw .mxvS');if(!s)return;if(!DAC.ok){const f=document.querySelector('#mixWin .dacv.mxvF');if(f){const i=f.querySelector('input'),o=f.querySelector('output'),n=Math.round(SPEC_MASTER.n(S.master)*100);if(+i.value!==n&&document.activeElement!==i)i.value=n;o.textContent=SPEC_MASTER.f(S.master)}s.title='Master volume: click to set it';return}
  const o=s.querySelector('output'),t=DAC.has?Math.round(DAC.v*100)+'%':'fixed';if(o.textContent!==t)o.textContent=t;s.classList.toggle('off',!DAC.has);s.title=DAC.has?'Output volume of '+DAC.name+': click to set it':'Output volume: '+(DAC.name?DAC.name+' has a fixed level over USB':'no output device found')}
if(UI.mxvX===false)document.body.classList.add('mxvOff');
/* the speaker button in the Mixer tab (always, in the native app and in the browser); click floats the panel above the Mixer */
function mxvBtn(){try{if(UI.mxvX===false)return;mxvCss();const hd=document.querySelector('#mixWin>.fwh');if(!hd)return;let w=hd.querySelector('.dacw');
  if(!w){w=document.createElement('span');w.className='dacw';hd.insertBefore(w,hd.firstChild)}
  if(!DAC.ok&&!w.querySelector('.dacv')){w.insertAdjacentHTML('beforeend','<div class="dacv mxvF"><div class="dvh"><b>Master</b><output>–</output></div><input type="range" min="0" max="100" step="1" value="0" aria-label="Master volume"><small>Master volume (this app)</small></div>');
    const i=w.querySelector('input');i.addEventListener('input',()=>{S.master=SPEC_MASTER.v(i.value/100);try{changed(false)}catch(e){}try{lkOut($('#mBtnV'),SPEC_MASTER.f(S.master))}catch(e){}mxvSync()});
    i.addEventListener('wheel',e=>{e.preventDefault();e.stopPropagation();i.value=clamp(+i.value+(e.deltaY<0?2:-2),0,100);i.dispatchEvent(new Event('input'))},{passive:false});i.addEventListener('dblclick',e=>e.stopPropagation())}
  if(w.querySelector('.mxvS'))return;
  w.insertAdjacentHTML('beforeend','<b class="mxvS" aria-hidden="true"><svg viewBox="0 0 20 20"><path d="M3.5 8v4h3l4.5 3.5v-11L6.5 8z"/><path d="M14 7.5a3.6 3.6 0 0 1 0 5M16.3 5.4a6.6 6.6 0 0 1 0 9.2"/></svg><output>–</output></b>');
  const sp=w.querySelector('.mxvS');sp.addEventListener('click',e=>{e.stopPropagation();hd.classList.toggle('mxvO');mxvSync()});
  if(!window._mxvC){window._mxvC=1;document.addEventListener('pointerdown',e=>{const h=document.querySelector('#mixWin>.fwh.mxvO');if(h&&!e.target.closest('#mixWin .dacw'))h.classList.remove('mxvO')},true);document.addEventListener('keydown',e=>{if(e.key==='Escape')document.querySelector('#mixWin>.fwh.mxvO')?.classList.remove('mxvO')})}
  const r2=w.querySelector('input');if(r2&&DAC.ok)r2.addEventListener('input',mxvSync);mxvSync()}catch(e){}}
if(typeof DAC==='object'&&DAC.ok){
  {const _m=dacMount;dacMount=function(){const r=_m.apply(this,arguments);mxvBtn();return r}}
  {const _p=dacPaint;dacPaint=function(){const r=_p.apply(this,arguments);try{mxvSync()}catch(e){}return r}}
}else{
  {const _r=renderMixer;renderMixer=function(){const r=_r.apply(this,arguments);mxvBtn();return r}}
}
/* ===== end of task MXV ===== */
