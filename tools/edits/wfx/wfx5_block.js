/* task WFX stage 5 (Ilja 15 Dec 2026, Ableton research in docs/warp/warp-audit.md "Ableton settings"): settings per clip in c.warp:
   bp Beats Preserve ('' = the hits Find hits shows, or a grid in beats), bl Transient loop ('' Forward, 'o' Off, 'b' Back and forth),
   be Transient envelope (100 = no fade), tg grain in ms (Smooth = Tones' Grain size; Texture), tf Flux (Texture). Mode 'tex' = Texture.
   All rendered once in the warp worker like every mode (nothing while playing). */
function wfxOpt(c){const w=c.warp||{},m=w.mode||'',o={};if(UI.wfxX===false)return null;
  if(m==='beats'){if(w.bl)o.bl=w.bl;if(w.be!=null&&w.be<100)o.be=w.be;const P=w.pts,g=+w.bp;
    if(g>0){const og=c.start-c.off,L=[];for(let b=Math.ceil((og+P[0].b)/g)*g;b<og+P[P.length-1].b-1e-6&&L.length<20000;b+=g)L.push(wrpInv(P,b-og));o.ons=L}else{try{const H=wfxHits(c);if(H)o.ons=H.slice()}catch(e){}}}
  if(m==='tex'){o.tex=1;o.g=w.tg||60;o.f=w.tf!=null?w.tf:.25}else if(m===''&&w.tg)o.g=w.tg;return Object.keys(o).length?o:null}
{const _k=wseKey;wseKey=function(c){const r=_k.apply(this,arguments),w=c&&c.warp;if(!w||UI.wfxX===false)return r;const m=w.mode||'';
  return r+(m==='beats'?'|b'+(w.bp||'h'+wzSens(c))+(w.bl||'')+(w.be!=null?w.be:''):m==='tex'?'|t'+(w.tg||60)+':'+(w.tf!=null?w.tf:.25):m===''&&w.tg?'|g'+w.tg:'')}}
{const _n=wseMName;wseMName=function(m){return m==='tex'?'Texture':_n.apply(this,arguments)}}
WSE.rate.tex=.009;
function wfxSet(c,k,v){if(!c.warp)return;pushUndo();if(v==null||v==='')delete c.warp[k];else c.warp[k]=v;changed(false);dirty=true;wseBar()}
{const _sm=wseSetMode;wseSetMode=function(c,m){if(m==='tex'&&UI.wfxX!==false){wrpMode(c,'tex');delete c.warp.au;wseBar();toast('Texture: the audio is cut into grains that overlap; Grain size and Flux shape it. For pads, noise, drones and soundscapes.');return}return _sm.apply(this,arguments)}}
{const _it=wseItems;wseItems=function(c){const R=_it.apply(this,arguments);if(UI.wfxX===false||!wseOn())return R;const w=c.warp||{},on=!!w.on,m=w.mode||'';
  if(R[0]&&R[0].chips&&!R[0].chips.some(q=>q.label==='Texture'))R[0].chips.splice(4,0,{label:'Texture',on:on&&!!w.mp&&m==='tex',tip:'Texture: overlapping grains, Grain size and Flux. For pads, noise and drones. '+wseCost('tex','',c.dur||0),act:()=>wseSetMode(c,'tex')});
  const ch=(k,L,cur)=>({chips:L.map(([n,v])=>({label:n,on:String(cur)===String(v),act:()=>wfxSet(c,k,v)}))});
  if(on&&m==='beats')R.push({head:'Preserve: where Beats cuts'},ch('bp',[['Hits','' ],['1/16',.25],['1/8',.5],['1/4',1]],w.bp||''),{head:'Transient loop: how a slowed piece fills its gap'},ch('bl',[['Off','o'],['Forward',''],['Back and forth','b']],w.bl||''),{head:'Transient envelope: fade each piece (100 = none)'},ch('be',[['100',''],['75',75],['50',50],['25',25],['0',0]],w.be!=null?w.be:''));
  if(on&&m==='tex')R.push({head:'Grain size'},ch('tg',[['20 ms',20],['40 ms',40],['60 ms',''],['120 ms',120],['250 ms',250]],w.tg||''),{head:'Flux: how much the grains wander'},ch('tf',[['0',0],['25 %',''],['50 %',.5],['100 %',1]],w.tf!=null?w.tf:''));
  if(on&&m==='')R.push({head:'Grain size (small = pitched, large = smooth)'},ch('tg',[['12 ms',12],['23 ms',''],['46 ms',46],['93 ms',93]],w.tg||''));
  return R}}
/* Quantize menu: triplets and the strength (25, 50, 75 or 100 %, kept) */
{const _a=wzBarAct;wzBarAct=function(id,el){const c=WZ.c;if(id!=='q'||!c||UI.wfxX===false)return _a.apply(this,arguments);const cx=WZ.bx||200,cy=WZ.by||200,st=UI.wfxQs||1;
  const it=(n,g)=>({label:n,act:()=>{warpQuantize(c,g,UI.wfxQs||1);dirty=true}}),open=()=>wzBarAct('q',el);
  openMenu(cx,cy+34,[{head:'Quantize: pull the hits onto the grid'},it('1/4',1),it('1/8',.5),it('1/16',.25),it('1/32',.125),it('1/8 triplets',1/3),it('1/16 triplets',1/6),'-',{head:'Strength (keeps some feel below 100 %)'},
    {chips:[25,50,75,100].map(p=>({label:p+' %',on:Math.round(st*100)===p,act:()=>{UI.wfxQs=p===100?undefined:p/100;try{saveUI()}catch(e){}setTimeout(open,0)}}))}]);return}}
