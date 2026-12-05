/* v0.000 (task NP 1, lane V): fair compare (FT-X20) in 421Brain. The matched gain of a fair compare (FTXF, ftXfG) lived only in the web
   engine's volume node; the scene sent to 421Brain carried the plain fader, so with 421Brain playing the switched-off device was compared
   at the wrong level. Here the scene's fader node of that track (the track's node, or with a rack the last '<track>~rk<i>' node, which
   carries the fader) is multiplied by the same gain, in the full scene and the lite one, so the live knob path (nbKnobs) sends it without
   a reload. The web engine is unchanged. Names np*. */
function npXfScene(sc){if(!sc||!Array.isArray(sc.nodes)||typeof FTXF==='undefined'||!FTXF.size)return;
  for(const t of S.tracks){const g=ftXfG(t);if(!(g>0)||g===1)continue;const id=String(t.id);let best=null,bi=-1;
    for(const n of sc.nodes){if(!n)continue;if(n.id===id){if(bi<0)best=n;continue}const m=/^(.*)~rk(\d+)$/.exec(String(n.id));if(m&&m[1]===id&&+m[2]>bi){bi=+m[2];best=n}}
    if(best&&isFinite(+best.vol))best.vol=+best.vol*g}}
{const _ns=nbScene;nbScene=function(lite){const r=_ns.apply(this,arguments);try{npXfScene(r&&r.scene)}catch(e){console.error('Fortuan 4:2:1 fair compare (421Thalamus)',e)}return r}}
/* end of task NP 1 */
