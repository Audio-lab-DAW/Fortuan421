/* v0.607 (task FT-F33a, lane I2): Racks, part 1: parallel chains in one device slot. A Rack (device 'ftrack', group Stereo & utility) splits
   the sound into chains; each chain runs its own effects in order, has a level, a pan, mute and solo, and the chains are added back together
   (Output knob after the sum). No chains: the sound passes through unchanged; an empty chain is the dry sound. Shorter chains are delayed to
   the longest one (fxLat of a Rack = its longest chain), so parallel paths stay in time. Data, saved in the .421 file with the device:
   f.p.ch = [{id, n (name), g (dB), pan (-1..1), m (mute), s (solo), fx:[ordinary devices from mkFx]}], f.p.out (dB). The panel shows the chains
   and the selected chain's devices with their main knobs (no device pictures inside a rack yet); Move in takes a device of the track into the
   selected chain, the arrow moves one back out. Command fx.rack puts the track's effects into a new rack. Not in a rack: MIDI devices, the
   Ducker (its key is the track's), VST3 and another Rack. 421Brain: the scene splits the track at the rack into nodes (the track's node keeps
   what comes before the rack, one group node per playing chain, one node '<track>~rk<i>' after the rack with the fader, pan and sends), so the
   native engine plays racks with no engine change; NB needs a native 'ftrack' device for the meters and lanes of devices inside a chain.
   Hook FT_HOOKS.racks. Part b adds rack macros and saving a rack as a preset. */
const FTR33={TYPE:'ftrack',sel:new Map(),SG:null,PLB:{lo:'Low',mid:'Mid',hi:'High',out:'Output',lowcut:'Low cut',highcut:'High cut',freq:'Cutoff',q:'Resonance',mix:'Mix',drive:'Drive',time:'Time',feedback:'Feedback',decay:'Decay'}};
function ftF33Db(v){v=+v||0;return v<=-60?0:Math.pow(10,v/20)}
function ftF33Chains(p){if(!p)return[];if(!Array.isArray(p.ch))p.ch=[];return p.ch}
function ftF33Act(p){const ch=ftF33Chains(p),so=ch.some(c=>c&&c.s);return ch.map(c=>!!c&&(so?!!c.s:!c.m))}
function ftF33Ok(type){return !!(type&&FXDEF[type]&&type!==FTR33.TYPE&&type!=='vst3'&&type!=='duck'&&type!=='chord'&&type!=='arp'&&!MIDIFX.has(type)&&!FXDEF[type].midi)}
function ftF33Lat(p,sr){let L=0;for(const c of ftF33Chains(p)){let l=0;for(const f of(c&&c.fx)||[])if(f&&f.on)l+=(+fxLat(f,sr)||0);L=Math.max(L,l)}return L}
function ftF33Chain(n){return{id:rid(),n:n||'Chain',g:0,pan:0,m:false,s:false,fx:[]}}
function ftF33Copy(f){const o=JSON.parse(JSON.stringify(f));o.id=rid();return o}
/* the audio: in -> every chain (devices in order -> delay to the longest chain -> level -> pan) -> sum -> Output */
function ftF33Node(c){const i=c.createGain(),o=c.createGain(),sr=c.sampleRate,M=new Map(),off=c!==ctx;let sig=null;
  const X={in:i,out:o,
    set(p){p=p||{};const ch=ftF33Chains(p),now=c.currentTime,put=(a,v)=>{if(off||!a._ft33)a.value=v;else a.setTargetAtTime(v,now,.01);a._ft33=1};
      const s=ch.map(q=>q.id+':'+((q.fx||[]).map(f=>f&&(f.id+(f.on?'1':'0')+f.type)).join(','))).join('|');
      if(s!==sig){sig=s;try{i.disconnect()}catch(e){}const keep=new Set(ch.map(q=>q.id));
        for(const[id,C] of M)if(!keep.has(id)){for(const[,x] of C.n){try{x.out.disconnect()}catch(e){}}try{C.dl.disconnect();C.pn.disconnect()}catch(e){}M.delete(id)}
        if(!ch.length)i.connect(o);
        for(const q of ch){let C=M.get(q.id);if(!C){C={n:new Map(),dl:c.createDelay(2),g:c.createGain(),pn:c.createStereoPanner()};C.dl.delayTime.value=0;C.dl.connect(C.g);C.g.connect(C.pn);C.pn.connect(o);M.set(q.id,C)}
          const fl=(q.fx||[]).filter(f=>f&&f.type&&ftF33Ok(f.type));
          for(const[fid,x] of C.n)if(!fl.some(f=>f.id===fid)){try{x.out.disconnect()}catch(e){}C.n.delete(fid)}
          for(const[,x] of C.n){try{x.out.disconnect()}catch(e){}if(x.anOut&&x.an)try{x.out.connect(x.an)}catch(e){}}
          let prev=i;for(const f of fl){if(!f.on)continue;let x=C.n.get(f.id);if(!x){try{x=mkFxNode(c,f.type)}catch(e){console.warn('AudioLab rack device',e);x=null}if(!x)continue;C.n.set(f.id,x)}prev.connect(x.in);prev=x.out}
          prev.connect(C.dl)}}
      const act=ftF33Act(p),L=ftF33Lat(p,sr);
      ch.forEach((q,j)=>{const C=M.get(q.id);if(!C)return;let l=0;for(const f of q.fx||[])if(f&&f.on&&C.n.has(f.id)){C.n.get(f.id).set(f.p);l+=(+fxLat(f,sr)||0)}
        C.dl.delayTime.value=Math.max(0,Math.min(1.99,(L-l)/sr));put(C.g.gain,act[j]?ftF33Db(q.g??0):0);C.pn.pan.value=clamp(+q.pan||0,-1,1)});
      put(o.gain,ftF33Db(p.out||0))},
    resync(){for(const[,C] of M)for(const[,x] of C.n)if(x&&x.resync)try{x.resync()}catch(e){}}};
  return X}
{const _fl=fxLat;fxLat=function(f,sr){if(f&&f.type===FTR33.TYPE)return f.on?ftF33Lat(f.p,sr):0;return _fl.apply(this,arguments)}}
FTR33.SG=specD([-48,12,0,'dB']);
ND('ftrack',{name:'Rack',vw:700,grp:['Stereo & utility','#8fb7ff'],desc:'Parallel chains of effects in one device slot, added back together',
  hint:'Chains run side by side: each has its own effects, level and pan, and the chains are added back together.',
  logo:['#8fb7ff','#3ecf8e','<path d="M4 22h8M32 22h8M12 22c4 0 4-10 8-10h4c4 0 4 10 8 10M12 22h20M12 22c4 0 4 10 8 10h4c4 0 4-10 8-10" stroke-width="2.2"/>','RACK'],
  p:{out:[-24,12,0,'dB']},dial:['out'],lab:{out:'Output'},init:{ch:[]},node:c=>ftF33Node(c),draw:()=>{}});
function ftF33Sel(f){const ch=ftF33Chains(f.p);let id=FTR33.sel.get(f.id);if(!ch.some(c=>c.id===id))id=ch.length?ch[0].id:null;return id}
function ftF33Keys(d){const D=FXDEF[d.type],P=Object.entries((D&&D.p)||{}),dl=D&&D.dial&&D.dial.length?P.filter(([k])=>D.dial.includes(k)):[],rest=P.filter(([k])=>!dl.some(q=>q[0]===k));
  return dl.concat(rest).filter(([k])=>typeof d.p[k]==='number').slice(0,6)}
function ftF33Html(t,f){const p=f.p,ch=ftF33Chains(p),act=ftF33Act(p),sid=ftF33Sel(f),C=ch.find(c=>c.id===sid),pal=typeof PAL!=='undefined'&&PAL.length?PAL:['#8fb7ff'];
  const rows=ch.map((c,j)=>{const n=(c.fx||[]).length;return`<div class="ftrk-ch${c.id===sid?' on':''}${act[j]?'':' dim'}" data-f33="sel" data-ch="${c.id}" title="Click to see this chain's devices"><i style="--c:${pal[j%pal.length]}"></i><b data-f33="ren" title="Double-click to rename">${esc(c.n||('Chain '+(j+1)))}</b><em>${n?n+' dev':'dry'}</em><button data-f33="m" class="${c.m?'on':''}" aria-pressed="${!!c.m}" title="Mute this chain">M</button><button data-f33="s" class="${c.s?'on':''}" aria-pressed="${!!c.s}" title="Solo this chain: only soloed chains play">S</button><button data-f33="dup" title="Duplicate this chain">⧉</button><button data-f33="del" title="Remove this chain">✕</button></div>`}).join('');
  const devs=C?(C.fx||[]).map((d,k)=>{const D=FXDEF[d.type];if(!D)return'';const ks=ftF33Keys(d).map(([k2,sp])=>ctl('kn','ftrk:'+d.id+':'+k2,(D.lab&&D.lab[k2])||FTR33.PLB[k2]||(k2[0].toUpperCase()+k2.slice(1)),specD(sp),()=>d.p[k2]??sp[2],v=>{d.p[k2]=v;changed(false)})).join('');
    return`<div class="ftrk-dv${d.on?'':' off'}" data-dv="${d.id}"><div class="ftrk-dh"><button data-f33="pw" class="${d.on?'on':''}" aria-pressed="${!!d.on}" title="On / off">⏻</button><b title="${esc(D.name)}">${esc(D.name)}</b><button data-f33="lt" title="Move earlier in the chain"${k?'':' disabled'}>‹</button><button data-f33="rt" title="Move later in the chain"${k<C.fx.length-1?'':' disabled'}>›</button><button data-f33="mo" title="Move out of the rack, onto the track right after it">⇥</button><button data-f33="dx" title="Remove">✕</button></div><div class="ftrk-kn">${ks||'<small>No knobs</small>'}</div></div>`}).join(''):'';
  const other=(t.fx||[]).some(q=>q!==f&&ftF33Ok(q.type));
  return`<div class="ftrk" style="width:${FXDEF.ftrack.vw}px"><div class="ftrk-l"><div class="ftrk-list">${rows||'<p class="ftrk-e">No chains: the sound passes through unchanged. Add a chain, or move a device in.</p>'}</div>`
    +`<div class="ftrk-bar"><button data-f33="add" title="Add an empty chain (it plays the dry sound until you add devices). Chains add up: two chains with the same sound play 6 dB louder.">＋ Chain</button><button data-f33="addd" title="Add a device to the selected chain">＋ Device</button><button data-f33="in"${other?'':' disabled'} title="Move one of this track's devices into the selected chain">Move in</button></div></div>`
    +`<div class="ftrk-r">`+(C?`<div class="ftrk-st"><b>${esc(C.n||'Chain')}</b>${ctl('hb','ftrk:'+C.id+':g','Level',FTR33.SG,()=>C.g??0,v=>{C.g=v;changed(false)})}${ctl('hb','ftrk:'+C.id+':pan','Pan',SPEC_PAN,()=>C.pan||0,v=>{C.pan=v;changed(false)})}</div><div class="ftrk-dvs">${devs||'<p class="ftrk-e">Empty chain: it plays the dry sound. Add a device.</p>'}</div>`:'<p class="ftrk-e">Chains run side by side and are added back together.</p>')+`</div></div>`}
{const _fd=fxDevHtml;fxDevHtml=function(t,f,kn){const h=_fd.apply(this,arguments);if(!f||f.type!==FTR33.TYPE||typeof h!=='string')return h;
  let P='';try{P=ftF33Html(t,f)}catch(e){console.error('AudioLab rack',e)}const r=h.replace(/<canvas class="viz"[^>]*><\/canvas>/,()=>P);return r!==h?r:h.replace('<div class="devb">',()=>'<div class="devb">'+P)}}
{const _rf=renderFx;renderFx=function(){for(const k of[...CT.keys()])if(k.startsWith('ftrk:'))CT.delete(k);return _rf.apply(this,arguments)}}
function ftF33Find(el){const dv=el&&el.closest&&el.closest('.dev[data-id]'),t=curT();if(!dv||!t)return null;const f=(t.fx||[]).find(q=>q.id===dv.dataset.id);return f&&f.type===FTR33.TYPE?{t,f}:null}
function ftF33Done(struct){changed(!!struct);if(!struct)renderFx()}
function ftF33Cur(f,make){const ch=ftF33Chains(f.p);let c=ch.find(q=>q.id===ftF33Sel(f));if(!c&&make){c=ftF33Chain('Chain '+(ch.length+1));ch.push(c);FTR33.sel.set(f.id,c.id)}return c}
function ftF33AddDev(t,f,type){if(!ftF33Ok(type))return null;pushUndo();const c=ftF33Cur(f,true),d=mkFx(type);c.fx.push(d);ftF33Done(false);return d}
function ftF33MoveIn(t,f,d){const i=(t.fx||[]).indexOf(d);if(i<0||d===f||!ftF33Ok(d.type))return false;pushUndo();t.fx.splice(i,1);ftF33Cur(f,true).fx.push(d);ftF33Done(true);return true}
function ftF33MoveOut(t,f,c,d){const k=c.fx.indexOf(d);if(k<0)return false;pushUndo();c.fx.splice(k,1);t.fx.splice(t.fx.indexOf(f)+1,0,d);ftF33Done(true);return true}
function ftF33DevMenu(x,y,act){const L=[];for(const[g,,types] of FBG){const k=types.filter(ftF33Ok).map(ty=>({label:FXDEF[ty].name,act:()=>act(ty)}));if(k.length)L.push({label:g,kids:k})}openMenu(x,y,L)}
function ftF33Do(t,f,b,e){const a=b.dataset.f33,ch=ftF33Chains(f.p),row=b.closest('[data-ch]'),c=row&&ch.find(q=>q.id===row.dataset.ch),dvEl=b.closest('[data-dv]'),C=ftF33Cur(f,false),d=dvEl&&C&&(C.fx||[]).find(q=>q.id===dvEl.dataset.dv);
  if(a==='sel'&&c){FTR33.sel.set(f.id,c.id);renderFx();return}
  if(a==='ren'){if(c&&ftF33Sel(f)!==c.id){FTR33.sel.set(f.id,c.id);renderFx()}return}
  if((a==='m'||a==='s')&&c){pushUndo();c[a]=!c[a];ftF33Done(false);return}
  if(a==='dup'&&c){pushUndo();const n=JSON.parse(JSON.stringify(c));n.id=rid();n.n=(c.n||'Chain')+' copy';n.fx=(n.fx||[]).map(q=>{q.id=rid();return q});ch.splice(ch.indexOf(c)+1,0,n);FTR33.sel.set(f.id,n.id);ftF33Done(false);return}
  if(a==='del'&&c){pushUndo();ch.splice(ch.indexOf(c),1);ftF33Done(false);return}
  if(a==='add'){pushUndo();const n=ftF33Chain('Chain '+(ch.length+1));ch.push(n);FTR33.sel.set(f.id,n.id);ftF33Done(false);return}
  if(a==='addd'){ftF33DevMenu(e.clientX,e.clientY,ty=>ftF33AddDev(t,f,ty));return}
  if(a==='in'){const L=(t.fx||[]).filter(q=>q!==f&&ftF33Ok(q.type)).map(q=>({label:(FXDEF[q.type]||{}).name||q.type,act:()=>ftF33MoveIn(t,f,q)}));if(L.length)openMenu(e.clientX,e.clientY,L);return}
  if(!d||!C)return;const k=C.fx.indexOf(d);
  if(a==='pw'){pushUndo();d.on=!d.on;ftF33Done(false);return}
  if((a==='lt'&&k>0)||(a==='rt'&&k<C.fx.length-1)){pushUndo();const j=a==='lt'?k-1:k+1;C.fx[k]=C.fx[j];C.fx[j]=d;ftF33Done(false);return}
  if(a==='mo'){ftF33MoveOut(t,f,C,d);return}
  if(a==='dx'){pushUndo();C.fx.splice(k,1);ftF33Done(false);return}}
document.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('.ftrk [data-f33]');if(!b||b.disabled)return;if(b.dataset.f33==='sel'&&e.target.closest('[data-c]'))return;const F=ftF33Find(b);if(!F)return;e.stopPropagation();try{ftF33Do(F.t,F.f,b,e)}catch(x){console.error('AudioLab rack',x)}},true);
document.addEventListener('dblclick',e=>{const b=e.target.closest&&e.target.closest('.ftrk [data-f33="ren"]');if(!b)return;const F=ftF33Find(b),row=b.closest('[data-ch]'),c=F&&row&&ftF33Chains(F.f.p).find(q=>q.id===row.dataset.ch);if(!c)return;e.stopPropagation();
  askText('Chain name',c.n||'').then(v=>{if(v==null||!String(v).trim())return;pushUndo();c.n=String(v).trim().slice(0,40);ftF33Done(false)})},true);
/* command fx.rack: the track's effects go into chain 1 of a new rack (where the first of them was); with none, an empty rack at the end */
function ftF33Wrap(t){t=t||curT();if(!t||t.kind==='master'||!Array.isArray(t.fx)){toast('Pick a track first.');return null}pushUndo();
  const mv=t.fx.filter(q=>ftF33Ok(q.type)),r=mkFx(FTR33.TYPE);if(mv.length){const c=ftF33Chain('Chain 1');c.fx=mv;r.p.ch=[c];const at=t.fx.indexOf(mv[0]);t.fx=t.fx.filter(q=>!mv.includes(q));t.fx.splice(Math.min(at,t.fx.length),0,r)}else t.fx.push(r);
  changed(true);toast(mv.length?'The track’s effects are in a rack now (Chain 1). Add a chain to run effects side by side.':'Added an empty rack: add chains and devices in it.');return r}
/* 421Brain: a track with a rack becomes several nodes (no engine change). Node ids after rack i (its place among the track's playing devices): '<track>~rk<i>'. */
function ftF33NbSplit(sc,n,tid,off){const fx=n.fx||[],k=fx.findIndex(f=>f&&f.type===FTR33.TYPE);if(k<0)return false;
  const p=fx[k].p||{},ch=ftF33Chains(p),act=ftF33Act(p),base=tid+'~rk'+(off+k),og=ftF33Db(p.out||0),F={id:base,kind:'group',vol:n.vol,pan:n.pan,fx:fx.slice(k+1)};
  for(const q of['trim','width','phase'])if(q in n){F[q]=n[q];delete n[q]}
  n.fx=fx.slice(0,k);n.vol=1;n.pan=0;
  for(const key in sc.inputs)for(const c of sc.inputs[key])if(c.from===n.id)c.from=F.id;
  const ins=sc.inputs[F.id]=[];
  if(!ch.length){const C={id:base+'c',kind:'group',vol:og,pan:0,fx:[]};sc.nodes.push(C);sc.inputs[C.id]=[{from:n.id}];ins.push({from:C.id})}
  else ch.forEach((q,j)=>{if(!act[j])return;const C={id:base+'c'+j,kind:'group',vol:ftF33Db(q.g??0)*og,pan:clamp(+q.pan||0,-1,1),fx:nbFx((q.fx||[]).filter(f=>f&&ftF33Ok(f.type)))};sc.nodes.push(C);sc.inputs[C.id]=[{from:n.id}];ins.push({from:C.id})});
  sc.nodes.push(F);ftF33NbSplit(sc,F,tid,off+k+1);return true}
function ftF33NbScene(sc){if(!sc||!Array.isArray(sc.nodes))return;let any=false;for(const n of sc.nodes.slice()){if(!(n.fx||[]).some(f=>f&&f.type===FTR33.TYPE))continue;sc.inputs=sc.inputs||{};if(ftF33NbSplit(sc,n,String(n.id),0))any=true}
  if(any)try{mdShNbFx(sc)}catch(e){}}
{const _ns=nbScene;nbScene=function(lite){const r=_ns.apply(this,arguments);try{ftF33NbScene(r&&r.scene)}catch(e){console.error('AudioLab racks (421Thalamus)',e)}return r}}
function ftF33NbPlan(t){const fl=(t.fx||[]).filter(f=>f&&f.on!==false&&f.type),tid=String(t.id);let node=tid,st=0;const at=[];
  fl.forEach((f,i)=>{if(f.type===FTR33.TYPE){at.push(null);node=tid+'~rk'+i;st=i+1}else at.push({n:node,i:i-st})});return{fin:node,at,any:node!==tid}}
{const _na=nbAutoList;nbAutoList=function(){const L=_na.apply(this,arguments);try{const P=new Map();for(const t of S.tracks)if((t.fx||[]).some(f=>f&&f.type===FTR33.TYPE&&f.on!==false))P.set(String(t.id),ftF33NbPlan(t));if(!P.size)return L;
    return L.filter(o=>{if(!o)return false;const pl=P.get(o.k==='send'?o.from:o.n);if(!pl)return true;if(o.k==='vol'||o.k==='pan'){o.n=pl.fin;return true}if(o.k==='send'){o.from=pl.fin;return true}
      if(o.k==='fx'){const m=pl.at[o.i];if(!m)return false;o.n=m.n;o.i=m.i;return true}return true})}catch(e){console.error('AudioLab racks (421Thalamus lanes)',e);return L}}}
FT_HOOKS.racks={type:FTR33.TYPE,chains:f=>ftF33Chains(f&&f.p),active:f=>ftF33Act(f&&f.p),latency:(f,sr)=>ftF33Lat(f&&f.p,sr||48000),wrap:ftF33Wrap,addChain:(f,name)=>{pushUndo();const c=ftF33Chain(name||'Chain '+(ftF33Chains(f.p).length+1));ftF33Chains(f.p).push(c);ftF33Done(false);return c},
  addDevice:(t,f,type)=>ftF33AddDev(t,f,type),moveIn:ftF33MoveIn,moveOut:ftF33MoveOut,select:(f,id)=>{FTR33.sel.set(f.id,id);renderFx()},canHold:ftF33Ok,nbSplit:ftF33NbScene,nbPlan:ftF33NbPlan};
{const st=document.createElement('style');st.textContent=`.ftrk.ftrk{flex-direction:row!important;align-items:stretch!important}
.ftrk{display:flex;gap:8px;padding:6px 8px;box-sizing:border-box;font-size:var(--fs1,11px);color:inherit;height:100%;min-height:0}
.ftrk-l{flex:0 0 228px;display:flex;flex-direction:column;gap:5px;min-height:0}
.ftrk-r{flex:1;min-width:0;display:flex;flex-direction:column;gap:4px;min-height:0}
.ftrk-list{flex:0 1 auto;display:flex;flex-direction:column;gap:3px;min-height:26px;overflow:auto}
.ftrk-ch{flex:0 0 auto;display:grid;grid-template-columns:8px minmax(40px,1fr) auto 20px 20px 20px 20px;align-items:center;gap:4px;padding:2px 4px 2px 6px;border-radius:6px;border:1px solid color-mix(in srgb,currentColor 12%,transparent);cursor:pointer}
.ftrk-ch.on{border-color:var(--tm-accent,#8fb7ff);background:color-mix(in srgb,var(--tm-accent,#8fb7ff) 12%,transparent)}
.ftrk-ch.dim>b,.ftrk-ch.dim>em{opacity:.45}
.ftrk-ch>i{width:8px;height:8px;border-radius:50%;background:var(--c)}
.ftrk-ch>b{font-weight:600;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.ftrk-ch>em{font-style:normal;color:color-mix(in srgb,currentColor 58%,transparent);white-space:nowrap}
.ftrk button{min-width:20px;height:20px;padding:0 6px;border-radius:5px;border:1px solid color-mix(in srgb,currentColor 16%,transparent);background:transparent;color:inherit;font:inherit;cursor:pointer;white-space:nowrap}
.ftrk-ch button{padding:0}
.ftrk button.on{background:var(--tm-accent,#8fb7ff);color:var(--tm-on,#0b0d12);border-color:transparent}
.ftrk button:disabled{opacity:.35;cursor:default}
.ftrk-bar{display:flex;align-items:center;gap:5px;flex:0 0 auto}
.ftrk-e{margin:4px 2px;color:color-mix(in srgb,currentColor 58%,transparent)}
.ftrk-st{display:grid;grid-template-columns:minmax(50px,auto) 1fr 1fr;align-items:center;gap:8px}.ftrk-st b{font-weight:600;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.ftrk-dvs{display:flex;gap:6px;overflow:auto;padding-bottom:2px;min-height:0}
.ftrk-dv{flex:0 0 auto;border:1px solid color-mix(in srgb,currentColor 16%,transparent);border-radius:7px;padding:4px 5px;min-width:140px}
.ftrk-dv.off .ftrk-kn{opacity:.45}
.ftrk-dh{display:flex;align-items:center;gap:3px;margin-bottom:3px}.ftrk-dh b{flex:1;min-width:0;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;font-weight:600}
.ftrk-dh button{min-width:18px;height:18px;padding:0 3px}
.ftrk-kn{display:flex;flex-wrap:wrap;gap:2px;max-width:230px}
.ftrk-kn small{color:color-mix(in srgb,currentColor 58%,transparent)}`;document.head.appendChild(st)}
