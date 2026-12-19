/* ===== task BTS (Ilja, 17 Dec 2026, 05:27): "samples and chords in a devices panel: does that make sense? I don't think so ... place them somewhere
   else where it makes sense." The device browser is for devices only (Instruments | Effects). The two others keep their drawer, each with its own door:
     Samples (audio): a Samples button on the top bar, left of Snap, beside the arrangement tools: samples land on the timeline. Click again closes it.
     Chord sets (MIDI): the chord lane's right-click menu, a Sets button beside the piano roll's Chord menu, and as before the Push window's Chords
       tab, Settings > Record and MIDI and the command palette.
   No new drawing, loop or light: two plain buttons in existing lit groups, and CSS that hides the old switch buttons. Off: UI.btsX=false + reload. ===== */
const BTS={on:()=>UI.btsX!==false};
function btsSmp(){try{if(typeof SBD!=='undefined'&&SBD.open){sbdClose();return}sbdOpen()}catch(e){console.warn('bts',e)}btsSync()}
function btsChords(){try{if(CMB.dOpen){cmbdClose();return}cmbdOpen()}catch(e){console.warn('bts',e)}}
function btsSync(){const b=document.getElementById('bSmp');if(b){const on=typeof SBD!=='undefined'&&!!SBD.open;b.classList.toggle('on',on);b.setAttribute('aria-pressed',on?'true':'false')}}
function btsMount(){if(!BTS.on())return;document.body.classList.add('bts');
  const sg=document.getElementById('gsngrp');
  if(sg&&!document.getElementById('btsgrp')){const g=document.createElement('div');g.className='cb';g.id='btsgrp';g.setAttribute('role','group');g.setAttribute('aria-label','Samples');
    g.innerHTML='<button id="bSmp" type="button" aria-pressed="false" data-al="browser.samples" title="Samples: your own samples and loops. Drag one onto the timeline or into the Sampler."><svg class="ti" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" aria-hidden="true"><path d="M2 8v0M4.400 5.500v5M6.800 3v10M9.200 6v4M11.600 4.500v7M14 7.200v1.600"/></svg><b>Samples</b></button>';
    sg.parentElement.insertBefore(g,sg);g.firstChild.addEventListener('click',e=>{e.stopPropagation();btsSmp()})}
  const cl=document.getElementById('prChordL');
  if(cl&&!document.getElementById('prChSets')){const b=document.createElement('button');b.id='prChSets';b.type='button';b.className='prsel';b.title='Chord sets: your saved sets of chords, to load, edit and pin';b.innerHTML='<span>Sets</span>';
    cl.insertAdjacentElement('afterend',b);b.addEventListener('click',e=>{e.stopPropagation();btsChords()})}
  if(!BTS.w){BTS.w=1;try{const _o=sbdOpen,_c=sbdClose;sbdOpen=function(){const r=_o.apply(this,arguments);btsSync();return r};sbdClose=function(){const r=_c.apply(this,arguments);btsSync();return r};try{SBD_HOOKS.open=sbdOpen}catch(e){}}catch(e){}}}
{const st=document.createElement('style');st.id='btsCss';st.textContent='body.bts #ibxBar .ibxseg [data-sbdm],body.bts #ibxBar .ibxseg [data-cmbm],body.bts #sbd .sbdSeg button:not(.on),body.bts #cmbd .sbdSeg button:not(.on){display:none!important}'
  +'body.bts #sbd .sbdSeg button.on,body.bts #cmbd .sbdSeg button.on{pointer-events:none}'
  +'#ptabs>#btsgrp{order:1;margin-right:6px!important}#btsgrp #bSmp{display:flex!important;align-items:center;gap:5px;width:auto!important;padding:0 8px 0 7px!important;color:#cfe8ff;font:var(--fw6) var(--fs1) var(--ffu);letter-spacing:.01em}#btsgrp #bSmp svg.ti{width:15px;height:15px}#btsgrp #bSmp b{color:#e8f1ff;font-weight:inherit}#btsgrp #bSmp.on{color:#ffd23c}#btsgrp #bSmp.on b{color:#ffd23c}';
  document.head.appendChild(st)}
setTimeout(()=>{try{btsMount()}catch(e){console.warn('bts',e)}},0);setTimeout(()=>{try{btsMount()}catch(e){}},1500);
window.BTS_HOOKS={samples:btsSmp,chords:btsChords,mount:btsMount};
/* ===== end task BTS ===== */
