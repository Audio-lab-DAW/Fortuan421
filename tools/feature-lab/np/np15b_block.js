/* v0.000 (task NP 15b, lane V): the listening stage in 421Brain. The master strip's Mono, Swap and Dim, the balance and the DC
   blocker (Settings > Audio, monSet: the web's MON) and the Reference panel's listening modes (Stereo, Mono, Side, Sub only, Small
   speaker: ftr2Stage after MON) acted only on the web engine's sound. With 421Brain playing, the mix never passes MON, so these
   buttons did nothing. Now the same settings go to the engine ('listen', alengine 0.62, native/engine/mix/np_listen.h), which
   applies them on the device's thread after the master's meter samples (as the web's meters read before MON); exports, stems and
   bounces are never touched; bit-perfect output turns the monitor part off (the panel's mode stays, as in the web engine). Sent when monSet or ftrMode run, and checked twice a second (an
   engine that restarted forgets it). An older engine (no 'listen' in 'caps') or 421Brain off: nothing changes. The web engine is
   unchanged. Names npLs..., NPLS. */
const NPLS={eng:null,caps:null,busy:null,sig:'',off:null,sent:0};
function npLsWant(){let mode='stereo';try{if(typeof FTR!=='undefined'&&FTR&&FTR.stage&&(!FTR.ctx||FTR.ctx===ctx))mode=FTR.stage.mode||'stereo'}catch(e){}
  if(typeof UI==='undefined'||!UI||UI.bitPerfect)return{mode,mono:false,swap:false,bal:0,dim:false,dc:false};
  let dim=false;try{dim=!!MONDIM}catch(e){}const b=Math.max(-100,Math.min(100,Math.round(+UI.bal||0)));
  return{mode,mono:!!UI.monoChk,swap:!UI.monoChk&&!!UI.swapChk,bal:b,dim,dc:!!UI.dcBlock}}
function npLsApi(){if(!(typeof NBE!=='undefined'&&NBE.on&&NBE.ready))return null;let A=null;try{A=nbApi()}catch(e){}return A&&A.cmd?A:null}
function npLsSync(){const A=npLsApi();if(!A)return false;
  if(NPLS.eng!==A){try{if(NPLS.off)NPLS.off()}catch(e){}NPLS.eng=A;NPLS.caps=null;NPLS.sig='';NPLS.off=null;
    try{if(A.on)NPLS.off=A.on(e=>{if(e&&(e.ev==='restarted'||e.ev==='rate')){NPLS.sig='';NPLS.caps=null}})}catch(e){}}
  if(NPLS.caps===null){if(!NPLS.busy)NPLS.busy=Promise.resolve().then(()=>A.cmd('caps')).then(r=>{NPLS.caps=!!(r&&r.ok&&r.listen)}).catch(()=>{NPLS.caps=false}).finally(()=>{NPLS.busy=null;if(NPLS.caps)npLsSync()});return false}
  if(!NPLS.caps)return false;const w=npLsWant(),k=JSON.stringify(w);if(k===NPLS.sig)return true;NPLS.sig=k;NPLS.sent++;
  Promise.resolve().then(()=>A.cmd('listen',w)).then(r=>{if(!r||!r.ok)NPLS.sig=''}).catch(()=>{NPLS.sig=''});return true}
{const _m=monSet;monSet=function(){const r=_m.apply(this,arguments);try{npLsSync()}catch(e){console.warn('Fortuan 4:2:1 listening stage (421Thalamus)',e)}return r}}
{const _f=ftrMode;ftrMode=function(){const r=_f.apply(this,arguments);try{npLsSync()}catch(e){console.warn('Fortuan 4:2:1 listening stage (421Thalamus)',e)}return r}}
setInterval(()=>{try{npLsSync()}catch(e){}},500);
/* end of task NP 15b */
