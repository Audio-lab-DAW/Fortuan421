/* task HTR (Ilja 20 Dec 2026: a whole Heavy benchmark with "a trace of every look" came back with no trace in any report, and nothing said
   so until the end). A traced look now checks that its Chromium trace really started a few seconds in; when it did not, the run stops at
   once (no more 20 minutes for nothing) and a card that stays says why. The end of a run also leaves a card that stays when traces are missing. */
try{const _bp=bmkPass;bmkPass=async function(o){let live=true;
 const watch=(async()=>{try{const w0=performance.now();while(live&&!LTP.rec&&performance.now()-w0<20000)await bmkSleep(100);if(!live||!LTP.rec||UI.ltpTrace!==true)return;
  const w1=performance.now();while(live&&!PR2.trace&&!PR2.traceErr&&performance.now()-w1<6000)await bmkSleep(100);if(!live||PR2.trace)return;
  const why=PR2.traceErr?String(PR2.traceErr).replace(/^ERR: /,''):'the desktop app did not answer';BMK.htrErr=why;bmkLog('TRACE DID NOT START: '+why);
  if(BMK.run&&BMK.run.o&&BMK.run.o.trace!=='off'){BMK.ab=true;bmkNote('Trace did not start ('+why+'): stopping the run')}
  try{notify({text:'Benchmark stopped: the Chromium trace did not start ('+why+'). The run asked for traces, so it stopped right away instead of running on without them.',kind:'error',keep:true})}catch(e){}}catch(e){}})();
 try{return await _bp.apply(this,[o])}finally{live=false;try{await watch}catch(e){}}}}catch(e){}
try{const _br=bmkRun;bmkRun=async function(o){BMK.htrErr='';const r=await _br.apply(this,arguments);
 try{const out=BMK.last||[],want=out.filter(x=>x.wantTrace),miss=want.filter(x=>!x.trace);
  if(miss.length&&!BMK.htrErr)notify({text:miss.length+' of '+want.length+' benchmark traces are MISSING'+(PR2.traceErr?' ('+String(PR2.traceErr).replace(/^ERR: /,'')+')':'')+'. Each report says why at its top.',kind:'error',keep:true})}catch(e){}return r}}catch(e){}
