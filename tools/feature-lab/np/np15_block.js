/* v0.000 (task NP 15, lane V): Reference A/B (FT-F25, FT-F25c) in 421Brain. The Reference tracks panel switched between the mix and a
   reference with two web gains after MON.out (FTR.mixG, FTR.refG), and measured the mix on an analyser fed by MON.out. With 421Brain
   playing, the mix never passes MON: switching to the reference left the engine's mix playing under it, and the panel's spectra and
   the Low-end punch needle measured silence. Now, while the reference is the one heard (FTR.act >= 0) and 421Brain is on, the scene
   sent for playback carries the master at 0 (full and lite scene, so the live knob path sends it at once and the engine glides it
   over one quantum); exports, stems and Bounce are never touched (NPRF.bounce around nbBounce and npBxScene). The panel's mix
   analyser is read from the engine's master samples (the meter lines, as every other master analyser: NBMC), and while the mix is
   muted for the reference it holds its last window, as the web mix tap keeps measuring the mix. Not yet: the Mono and Side listening
   stage reaches only the reference. Engine off: nothing changes. The web engine is unchanged. Names npRf..., NPRF. */
const NPRF={bounce:0,held:false};
function npRfMute(){try{return!!(typeof NBE!=='undefined'&&NBE.on&&NBE.ready&&!NPRF.bounce&&typeof FTR!=='undefined'&&FTR&&FTR.mixG&&FTR.act>=0)}catch(e){return false}}
function npRfScene(sc){if(!sc||!npRfMute())return sc;if(isFinite(+sc.master))sc.master=0;return sc}
{const _ns=nbScene;nbScene=function(lite){const r=_ns.apply(this,arguments);try{npRfScene(r&&r.scene)}catch(e){console.error('Fortuan 4:2:1 reference A/B (421Thalamus)',e)}return r}}
{const _b=nbBounce;nbBounce=async function(){NPRF.bounce++;try{return await _b.apply(this,arguments)}finally{NPRF.bounce--}}}
{const _x=npBxScene;npBxScene=function(){NPRF.bounce++;try{return _x.apply(this,arguments)}finally{NPRF.bounce--}}}
{const _f=ftrFade;ftrFade=function(){const r=_f.apply(this,arguments);try{if(typeof NBE!=='undefined'&&NBE.on)nbKnobs()}catch(e){}return r}}
{const _a=ftr2Analyser;ftr2Analyser=function(){const a=_a.apply(this,arguments);try{if(a&&outBus&&!a._npRf){a._npRf=1;NBMC.set(a,[outBus,0])}}catch(e){}return a}}
try{const P=AnalyserNode.prototype,oF=P.getFloatTimeDomainData;P.getFloatTimeDomainData=function(a){
  try{if(this._npRf&&npRfMute()&&nbMLive()){NPRF.held=true;return}}catch(e){}NPRF.held=false;return oF.apply(this,arguments)}}catch(e){console.warn('Fortuan 4:2:1 reference A/B (421Thalamus)',e)}
/* end of task NP 15 */
