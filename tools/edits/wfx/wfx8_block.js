/* task WFX stage 8: Tones mode ('ton'): for voices, bass and solo instruments. c.warp.tg = grain scale (.6 small, 1 normal, 1.6 large). */
{const _o=wfxOpt;wfxOpt=function(c){const w=c&&c.warp;if(UI.wfxX!==false&&w&&w.mode==='ton'){const o={ton:1};if(+w.tg>0)o.gs=+w.tg;return o}return _o.apply(this,arguments)}}
{const _k=wseKey;wseKey=function(c){const r=_k.apply(this,arguments),w=c&&c.warp;return w&&w.mode==='ton'?r+'|n'+(w.tg||1):r}}
{const _n=wseMName;wseMName=function(m){return m==='ton'?'Tones':_n.apply(this,arguments)}}
WSE.rate.ton=.008;
{const _sm=wseSetMode;wseSetMode=function(c,m){if(m==='ton'&&UI.wfxX!==false){wrpMode(c,'ton');delete c.warp.au;delete c.warp.tg;wseBar();toast('Tones: the grains follow the pitch of the clip, so a voice, a bass or a solo instrument stretches without warble. Grain size fine-tunes it.');return}return _sm.apply(this,arguments)}}
{const _it=wseItems;wseItems=function(c){const R=_it.apply(this,arguments);if(UI.wfxX===false||!wseOn())return R;const w=c.warp||{},on=!!w.on,m=w.mode||'';
  if(R[0]&&R[0].chips&&!R[0].chips.some(q=>q.label==='Tones')){const i=R[0].chips.findIndex(q=>q.label==='Texture');R[0].chips.splice(i>=0?i:R[0].chips.length,0,{label:'Tones',on:on&&!!w.mp&&m==='ton',tip:'Tones: grains that follow the pitch. For voices, bass and solo instruments. '+wseCost('ton','',c.dur||0),act:()=>wseSetMode(c,'ton')})}
  if(on&&m==='ton')R.push({head:'Grain size (follows the pitch)'},{chips:[['Small',.6],['Normal',''],['Large',1.6]].map(([n,v])=>({label:n,on:String(w.tg||'')===String(v),act:()=>wfxSet(c,'tg',v)}))});
  return R}}
