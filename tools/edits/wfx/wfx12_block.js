/* task WFX stage 12 (Ilja 15 Dec 2026, 23:11): Mode and Quality as two drop-downs, like Ableton and Bitwig. Mode: Auto on top, then
   Beats, Complex, Re-Pitch, Tones, Texture, Smooth (the mode's own settings below a line); Quality (Complex only): Light, Normal, High.
   No render times and no long lines: what a row does shows at the bottom of the menu while the pointer is on it. */
const WFXM=[['beats','Beats','Drums and percussion: every hit stays sharp.'],['cx','Complex','Full songs, chords and voices: keeps pitch and sound.'],['pitch','Re-Pitch','Speed and pitch change together, like a turntable.'],['ton','Tones','Voices, bass and solo instruments: grains follow the pitch.'],['tex','Texture','Pads, noise and drones: overlapping grains.'],['','Smooth','The classic stretch of earlier versions.']];
const WFXQ=[['l','Light','Fastest render, a little softer.'],['','Normal','The default: clean for most material.'],['h','High','Heaviest: keeps every attack and a busy bass line punchy when slowed down.']];
function wfxMenuAt(el){const b=WZ.bar;let ox=0,e=el;while(e&&e!==b){ox+=e.offsetLeft;e=e.offsetParent}const z=ZOOM||1;return[(WZ.bx||200)+ox*z,(WZ.by||200)+((b&&b.offsetHeight)||30)*z+4]}
function wfxFootMenu(x,y,items){openMenu(x,y,items);try{ctxm.dataset.wfx='1';const f=document.createElement('div');f.className='wfxFoot';f.textContent=items.find(it=>it&&it.check&&it.wfxTip)?.wfxTip||'';ctxm.appendChild(f)}catch(e){}}
ctxm.addEventListener('pointerover',e=>{if(!ctxm.dataset.wfx)return;const b=e.target.closest&&e.target.closest('button[data-i]'),f=ctxm.querySelector('.wfxFoot');if(!b||!f)return;const it=MENU[+b.dataset.i];if(it&&it.wfxTip&&f.textContent!==it.wfxTip)f.textContent=it.wfxTip});
{const _om=openMenu;openMenu=function(){try{delete ctxm.dataset.wfx}catch(e){}return _om.apply(this,arguments)}}
function wfxModeMenu(c,el){const w=c.warp||{},on=!!w.on,m=w.mode||'',auto=on&&!w.mp,[x,y]=wfxMenuAt(el);
  const L=[{label:auto&&m?'Auto ('+wseMName(m,w.q)+')':'Auto',check:auto,wfxTip:'Auto picks the mode for this clip: Beats for drums, Complex for everything else.',act:()=>wseSetMode(c,'auto')},'-'];
  for(const[v,n,t] of WFXM)L.push({label:n,check:on&&!auto&&m===v,wfxTip:t,act:()=>wseSetMode(c,v)});
  let ex=[];try{ex=wseItems(c).slice(1)}catch(e){}const out=[];for(let i=0;i<ex.length;i++){const it=ex[i];if(it&&it.head&&/^Complex quality/.test(it.head)){i++;continue}out.push(it)}
  if(out.length)L.push('-',...out);wfxFootMenu(x,y,L)}
function wfxQualMenu(c,el){const w=c.warp||{},[x,y]=wfxMenuAt(el);wfxFootMenu(x,y,WFXQ.map(([q,n,t])=>({label:n,check:(w.q||'')===q,wfxTip:t,act:()=>wseSetMode(c,'cx',q)})))}
{const _p=wzBarPaint;wzBarPaint=function(){const r=_p.apply(this,arguments);try{const b=WZ.bar,c=WZ.c;if(!b||!c||UI.wfxX===false||!wseOn())return r;const w=c.warp||{},on=!!w.on,m=w.mode||'',auto=on&&!w.mp;
  const ws=b.querySelector('[data-wz="wse"]');if(ws){const mb=document.createElement('button');mb.type='button';mb.dataset.wz='wfm';mb.title='Warp mode';ws.replaceWith(mb)}
  const mb=b.querySelector('[data-wz="wfm"]');if(mb){const t=(auto?'Auto: ':'')+(on?(m||w.mp||auto?wseMName(m,''):'Smooth'):'Off')+' ▾';if(mb.textContent!==t)mb.textContent=t;
    let qb=b.querySelector('[data-wz="wfq"]');const sh=on&&m==='cx';if(sh&&!qb){qb=document.createElement('button');qb.type='button';qb.dataset.wz='wfq';qb.title='Complex quality';mb.after(qb)}if(!sh&&qb)qb.remove();
    if(sh&&qb){const n=(WFXQ.find(z=>z[0]===(w.q||''))||WFXQ[1])[1]+' ▾';if(qb.textContent!==n)qb.textContent=n}}}catch(e){console.error('Fortuan warp mode',e)}return r}}
{const _a=wzBarAct;wzBarAct=function(id,el){const c=WZ.c;if(c&&UI.wfxX!==false&&(id==='wfm'||id==='wfq')){if(id==='wfm')wfxModeMenu(c,el);else wfxQualMenu(c,el);return}return _a.apply(this,arguments)}}
{const st=document.createElement('style');st.textContent='#ctxm .wfxFoot{margin:6px 4px 2px;padding:6px 8px 2px;border-top:1px solid rgba(255,255,255,.1);font-size:11px;line-height:1.35;color:#9aa3b5;max-width:260px;white-space:normal}';document.head.appendChild(st)}
