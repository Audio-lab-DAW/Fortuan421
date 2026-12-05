/* v0.612 (task FT-F33b, lane I2): Racks, part 2: macros and rack presets. Every Rack has four macro knobs (p.m1..p.m4, 0 to 100 %, in the
   device strip next to Output; names in p.mn). A macro moves any number of knobs of the devices in its chains: p.mm = [{m (1..4), d (device
   id), k (parameter), lo, hi (0..1 of that knob's travel)}], one macro per knob. The stored knob values stay as they are; a mapped knob plays at
   lo + (hi - lo) * macro (ftF33Eff), and turning a mapped knob in the rack turns its macro. Macros automate like any device knob
   (f:<track>:<rack>:m1..m4). 421Brain: the chain nodes get the mapped values, and a macro lane becomes one lane per mapped knob on its chain
   node (no engine change). Rack presets: Presets in the rack saves the whole rack (chains, devices, macros, mappings) under a name in this
   computer's settings (UI.ftRackPre, at most 60); loading gives every chain and device a new id. Command fx.rackPreset adds a saved rack to the
   selected track. Hooks FT_HOOKS.racks.macros and FT_HOOKS.racks.presets (a controller can turn macros through them). */
const FTR33B={mv:new Set(),N:4,MAX:60,sig:'',PS:specD([0,100,0,'%'])};
function ftF33Mm(p){return p&&Array.isArray(p.mm)?p.mm.filter(q=>q&&q.d&&q.k&&q.m>=1&&q.m<=FTR33B.N):[]}
function ftF33MacV(p,m){const v=+(p&&p['m'+m]);return isFinite(v)?clamp(v/100,0,1):0}
function ftF33MacName(p,m){const n=p&&Array.isArray(p.mn)?p.mn[m-1]:'';return String(n||'').trim()||'Macro '+m}
function ftF33Spec(d,k){const D=FXDEF[d&&d.type],sp=D&&D.p&&D.p[k];return sp?specD(sp):null}
function ftF33Lab(d,k){const D=FXDEF[d.type]||{};return(D.lab&&D.lab[k])||FTR33.PLB[k]||(k[0].toUpperCase()+k.slice(1))}
function ftF33MapVal(p,q,d){const s=ftF33Spec(d,q.k);if(!s)return null;const lo=+q.lo||0,hi=+q.hi||0;return s.v(clamp(lo+(hi-lo)*ftF33MacV(p,q.m),0,1))}
function ftF33Eff(rp,d){if(!d||!d.p)return d&&d.p;let o=null;for(const q of ftF33Mm(rp)){if(q.d!==d.id||typeof d.p[q.k]!=='number')continue;const v=ftF33MapVal(rp,q,d);if(v==null||!isFinite(v))continue;if(!o)o=Object.assign({},d.p);o[q.k]=v}return o||d.p}
function ftF33EffDev(rp,d){const e=ftF33Eff(rp,d);return e===d.p?d:Object.assign({},d,{p:e})}
function ftF33Where(p,id){for(const c of ftF33Chains(p)){const d=(c.fx||[]).find(x=>x&&x.id===id);if(d)return{c,d}}return null}
/* a knob of a chain device in the panel; a mapped one shows its macro's effect and turning it turns the macro */
function ftF33Knob(f,d,k,sp,D){const lb=ftF33Lab(d,k),q=ftF33Mm(f.p).filter(x=>x.d===d.id&&x.k===k).pop(),S0=specD(sp);
  if(!q)return ctl('kn','ftrk:'+d.id+':'+k,lb,S0,()=>d.p[k]??sp[2],v=>{d.p[k]=v;changed(false)});
  const h=ctl('kn','ftrk:'+d.id+':'+k,ftF33MacName(f.p,q.m)+': '+lb,S0,()=>{const v=ftF33MapVal(f.p,q,d);return v??(d.p[k]??sp[2])},
    v=>{const lo=+q.lo||0,hi=+q.hi||0,n=S0.n(v);f.p['m'+q.m]=Math.round(clamp(Math.abs(hi-lo)<1e-6?0:(n-lo)/(hi-lo),0,1)*1000)/10;changed(false)});
  return h.replace('<div class="kn"','<div class="kn ftrk-mp"').replace(/<span>[^<]*<\/span>/,'<span>M'+q.m+' '+esc(lb)+'</span>')}
function ftF33MapAdd(f,m,d,k){const s=ftF33Spec(d,k);if(!s||!d||typeof d.p[k]!=='number'||!(m>=1&&m<=FTR33B.N))return null;pushUndo();const p=f.p;if(!Array.isArray(p.mm))p.mm=[];
  const lo=Math.round(clamp(s.n(d.p[k]),0,1)*1000)/1000,q={m,d:d.id,k,lo,hi:lo<.999?1:0};
  p.mm=p.mm.filter(x=>!(x&&x.d===d.id&&x.k===k));p.mm.push(q);ftF33Done(false);
  toast(ftF33MacName(p,m)+' now moves '+(FXDEF[d.type]||{}).name+' · '+ftF33Lab(d,k)+'. Set its range under Macros.');return q}
function ftF33MapDel(f,q){const L=f&&f.p&&f.p.mm,i=L?L.indexOf(q):-1;if(i<0)return false;pushUndo();L.splice(i,1);ftF33Done(false);return true}
function ftF33MapMenu(t,f,d,x,y){const D=FXDEF[d.type];if(!D||!D.p)return;const ks=Object.keys(D.p).filter(k=>typeof d.p[k]==='number');
  if(!ks.length){toast('This device has no knobs to map.');return}const mm=ftF33Mm(f.p);
  openMenu(x,y,[{head:'Map a knob of '+D.name+' to'},...[1,2,3,4].map(m=>({label:ftF33MacName(f.p,m),kids:ks.map(k=>({label:ftF33Lab(d,k),check:mm.some(q=>q.m===m&&q.d===d.id&&q.k===k),act:()=>ftF33MapAdd(f,m,d,k)}))}))])}
function ftF33MacHtml(t,f){const p=f.p,mm=ftF33Mm(p),all=Array.isArray(p.mm)?p.mm:[];
  const box=m=>{const L=mm.filter(q=>q.m===m).map(q=>{const w=ftF33Where(p,q.d);if(!w)return'';const D=FXDEF[w.d.type]||{},i=all.indexOf(q),id='ftrk:mm:'+f.id+':'+i;
      return`<div class="ftrk-mm" data-mi="${i}"><span title="${esc((w.c.n||'Chain')+' · '+(D.name||w.d.type)+' · '+ftF33Lab(w.d,q.k))}">${esc((D.name||w.d.type)+' · '+ftF33Lab(w.d,q.k))}</span>`
        +ctl('hb',id+':lo','From',FTR33B.PS,()=>(+q.lo||0)*100,v=>{q.lo=clamp(v/100,0,1);changed(false)})+ctl('hb',id+':hi','To',FTR33B.PS,()=>(+q.hi||0)*100,v=>{q.hi=clamp(v/100,0,1);changed(false)})
        +`<button data-f33="unm" title="Remove this mapping">✕</button></div>`}).join('');
    return`<div class="ftrk-mc" data-m="${m}"><div class="ftrk-mh"><b data-f33="mren" title="Double-click to rename">${esc(ftF33MacName(p,m))}</b></div>${L||'<small>Not mapped yet: press Map on a device in a chain.</small>'}</div>`};
  return`<div class="ftrk-ms">${[1,2,3,4].map(box).join('')}</div>`}
function ftF33BarB(f){const on=FTR33B.mv.has(f.id);return`<button data-f33="mac" class="${on?'on':''}" aria-pressed="${on}" title="Macros: four knobs that each move knobs inside the chains">Macros</button><button data-f33="pre" title="Save this rack as a preset, or load a saved one">Presets</button>`}
/* rack presets, kept in this computer's settings */
function ftF33PreList(){const L=UI.ftRackPre;return Array.isArray(L)?L.filter(x=>x&&x.p&&Array.isArray(x.p.ch)):[]}
function ftF33PreSub(o){const n=(o.p.ch||[]).length,k=(o.p.mm||[]).length;return n+' chain'+(n===1?'':'s')+(k?', '+k+' mapped knob'+(k===1?'':'s'):'')}
function ftF33PreSave(f,name){name=String(name||'').trim().slice(0,60);if(!name||!f||!f.p)return null;const o={id:rid(),n:name,at:Date.now(),p:JSON.parse(JSON.stringify(f.p))};
  UI.ftRackPre=[o,...ftF33PreList().filter(x=>x.n!==name)].slice(0,FTR33B.MAX);saveUI();return o}
function ftF33PreDel(id){UI.ftRackPre=ftF33PreList().filter(x=>x.id!==id);saveUI()}
function ftF33Fresh(p){const q=JSON.parse(JSON.stringify(p||{})),M=new Map();
  q.ch=(Array.isArray(q.ch)?q.ch:[]).filter(Boolean).map(c=>{c.id=rid();c.fx=(c.fx||[]).filter(d=>d&&FXDEF[d.type]&&ftF33Ok(d.type)).map(d=>{const n=rid();M.set(d.id,n);d.id=n;return d});return c});
  q.mm=(Array.isArray(q.mm)?q.mm:[]).filter(x=>x&&M.has(x.d)).map(x=>Object.assign(x,{d:M.get(x.d)}));return q}
function ftF33PreLoad(f,o){if(!f||!f.p||!o||!o.p)return false;pushUndo();const q=ftF33Fresh(o.p);for(const k of Object.keys(f.p))delete f.p[k];Object.assign(f.p,mkFx(FTR33.TYPE).p,q);FTR33.sel.delete(f.id);ftF33Done(true);toast('Loaded the rack “'+o.n+'”.');return true}
function ftF33PreAdd(t,o){t=t||curT();if(!t||t.kind==='master'||!Array.isArray(t.fx)){toast('Pick a track first.');return null}if(!o||!o.p)return null;pushUndo();const r=mkFx(FTR33.TYPE);Object.assign(r.p,ftF33Fresh(o.p));t.fx.push(r);changed(true);toast('Added the rack “'+o.n+'” to '+t.name+'.');return r}
function ftF33PreMenu(t,f,x,y){const L=ftF33PreList();openMenu(x,y,[{label:'Save this rack as a preset…',act:()=>askText('Rack preset name',L.length?'My rack '+(L.length+1):'My rack').then(v=>{if(v==null)return;const o=ftF33PreSave(f,v);if(o)toast('Saved “'+o.n+'”. Load it from Presets in any Rack, or run Add a saved rack.')})},
  ...(L.length?[{head:'Load into this rack'},...L.map(o=>({label:o.n,sub:ftF33PreSub(o),act:()=>ftF33PreLoad(f,o)})),'-',{label:'Delete a saved rack',kids:L.map(o=>({label:o.n,act:()=>{ftF33PreDel(o.id);toast('Deleted the rack preset “'+o.n+'”.')}}))}]:[{head:'No saved racks yet'}])])}
function ftF33PreCmd(){const L=ftF33PreList();if(!L.length){toast('No saved racks yet: open Presets in a Rack and save one.');return}const t=curT();
  openMenu(innerWidth/2-140,innerHeight/3,[{head:'Add a saved rack to '+((t&&t.name)||'the track')},...L.map(o=>({label:o.n,sub:ftF33PreSub(o),act:()=>ftF33PreAdd(null,o)}))])}
/* the panel's new buttons (called from ftF33Do before its own actions) */
function ftF33DoB(t,f,b,e,a,d){
  if(a==='sel'){FTR33B.mv.delete(f.id);return false}
  if(a==='mac'){if(FTR33B.mv.has(f.id))FTR33B.mv.delete(f.id);else FTR33B.mv.add(f.id);renderFx();return true}
  if(a==='pre'){ftF33PreMenu(t,f,e.clientX,e.clientY);return true}
  if(a==='map'){if(d)ftF33MapMenu(t,f,d,e.clientX,e.clientY);return true}
  if(a==='unm'){const r=b.closest('[data-mi]'),q=r&&(f.p.mm||[])[+r.dataset.mi];if(q)ftF33MapDel(f,q);return true}
  if(a==='mren')return true;
  return false}
document.addEventListener('dblclick',e=>{const b=e.target.closest&&e.target.closest('.ftrk [data-f33="mren"]');if(!b)return;const F=ftF33Find(b),mc=b.closest('[data-m]'),m=mc?+mc.dataset.m:0;if(!F||!(m>=1&&m<=FTR33B.N))return;e.stopPropagation();
  askText('Macro name',ftF33MacName(F.f.p,m)).then(v=>{if(v==null)return;pushUndo();const p=F.f.p;p.mn=Array.isArray(p.mn)?p.mn.slice(0,FTR33B.N):[];while(p.mn.length<FTR33B.N)p.mn.push('');p.mn[m-1]=String(v).trim().slice(0,24);ftF33Done(false)})},true);
/* the strip's macro knobs carry their names */
{const _fd=fxDevHtml;fxDevHtml=function(t,f){let h=_fd.apply(this,arguments);if(!f||f.type!==FTR33.TYPE||typeof h!=='string')return h;
  try{const mm=ftF33Mm(f.p);for(let m=1;m<=FTR33B.N;m++){const nm=ftF33MacName(f.p,m),n=mm.filter(q=>q.m===m).length,id=('fx:'+f.id+':m'+m).replace(/[.*+?^${}()|[\]\\]/g,'\\$&');
      h=h.replace(new RegExp('(data-c="'+id+'" title=")Macro '+m+'(:[^"]*">)<span>Macro '+m+'</span>'),(_,a,b2)=>a+esc(nm)+(n?' (moves '+n+' knob'+(n>1?'s':'')+')':' (map it: Map on a device in a chain)')+b2+'<span>'+esc(nm)+'</span>');
      const c=CT.get('fx:'+f.id+':m'+m);if(c)c.label=nm}}catch(e){console.error('Fortuan 4:2:1 rack macros',e)}return h}}
/* the knobs already on screen (renderFx keeps knob elements it can reuse) get the names too */
function ftF33MacDom(){const t=curT(),box=typeof fxin!=='undefined'&&fxin;if(!t||!box)return;
  for(const f of t.fx||[]){if(!f||f.type!==FTR33.TYPE)continue;const mm=ftF33Mm(f.p);for(let m=1;m<=FTR33B.N;m++){const el=box.querySelector('.kn[data-c="fx:'+f.id+':m'+m+'"]');if(!el)continue;
    const nm=ftF33MacName(f.p,m),n=mm.filter(q=>q.m===m).length,ti=nm+(n?' (moves '+n+' knob'+(n>1?'s':'')+')':' (map it: Map on a device in a chain)')+': drag up/down, shift for fine, double-click to reset';
    if(el.title!==ti)el.title=ti;const sp=el.querySelector(':scope>span');if(sp&&sp.textContent!==nm)sp.textContent=nm}}}
{const _rf=renderFx;renderFx=function(){const r=_rf.apply(this,arguments);try{ftF33MacDom()}catch(e){console.error('Fortuan 4:2:1 rack macros',e)}return r}}
/* 421Brain: a macro lane becomes one lane per mapped knob, on the chain node */
function ftF33NbMacLanes(){const out=[],pa=S.pauto||{},M=65;
  for(const t of S.tracks){const fl=(t.fx||[]).filter(f=>f&&f.on!==false&&f.type);fl.forEach((f,i)=>{if(f.type!==FTR33.TYPE)return;const p=f.p||{},ch=ftF33Chains(p),act=ftF33Act(p),mm=ftF33Mm(p);if(!mm.length)return;
    for(let m=1;m<=FTR33B.N;m++){const P=pa['f:'+t.id+':'+f.id+':m'+m];if(!P||!P.length)continue;const pts=[];for(const q of P)pts.push(+q.b||0,clamp(+q.v||0,0,1),+q.c||0);const ms=specD(FXDEF[FTR33.TYPE].p['m'+m]);
      for(const q of mm){if(q.m!==m)continue;ch.forEach((c,j)=>{if(!act[j])return;const L=(c.fx||[]).filter(d=>d&&ftF33Ok(d.type)&&d.on!==false&&d.type),di=L.findIndex(d=>d.id===q.d);if(di<0)return;const d=L[di],s=ftF33Spec(d,q.k);if(!s||typeof d.p[q.k]!=='number')return;
        const map=[];for(let x=0;x<M;x++){const mv=clamp((+ms.v(x/(M-1))||0)/100,0,1);let v=+s.v(clamp((+q.lo||0)+((+q.hi||0)-(+q.lo||0))*mv,0,1));if(!isFinite(v))v=0;map.push(Math.round(v*1e6)/1e6)}
        out.push({n:String(t.id)+'~rk'+i+'c'+j,k:'fx',i:di,key:q.k,map,pts})})}}})}
  return out}
{const _na=nbAutoList;nbAutoList=function(){const L=_na.apply(this,arguments);try{const X=ftF33NbMacLanes();if(X.length)return L.concat(X)}catch(e){console.error('Fortuan 4:2:1 rack macros (421Thalamus lanes)',e)}return L}}
function ftF33MapSig(){let s='';for(const t of S.tracks)for(const f of t.fx||[])if(f&&f.type===FTR33.TYPE&&f.p&&Array.isArray(f.p.mm)&&f.p.mm.length)s+=f.id+JSON.stringify(f.p.mm)+';';return s}
{const _as=nbAutoSync;nbAutoSync=function(force){try{if(NBE.on&&NBE.ready&&!NBA.busy){const g=ftF33MapSig();if(g!==FTR33B.sig){FTR33B.sig=g;force=true}}}catch(e){}return _as.call(this,force)}}
FT_HOOKS.racks.macros={count:FTR33B.N,get:(f,m)=>+(f.p['m'+m]||0),set:(f,m,v)=>{if(!(m>=1&&m<=FTR33B.N))return;f.p['m'+m]=clamp(+v||0,0,100);changed(false)},name:(f,m)=>ftF33MacName(f.p,m),
  list:f=>ftF33Mm(f&&f.p),map:ftF33MapAdd,unmap:ftF33MapDel,effective:ftF33Eff,view:(f,on)=>{if(on)FTR33B.mv.add(f.id);else FTR33B.mv.delete(f.id);renderFx()}};
FT_HOOKS.racks.presets={list:ftF33PreList,save:ftF33PreSave,load:ftF33PreLoad,add:ftF33PreAdd,del:ftF33PreDel,fresh:ftF33Fresh};
{const st=document.createElement('style');st.textContent=`div.ftrk .ftrk-bar{flex-wrap:wrap}
.ftrk-ms{display:grid;grid-template-columns:1fr 1fr;gap:6px;overflow:auto;min-height:0;align-content:start}
.ftrk-mc{border:1px solid color-mix(in srgb,currentColor 16%,transparent);border-radius:7px;padding:4px 6px;display:flex;flex-direction:column;gap:3px;min-width:0}
.ftrk-mh b{font-weight:600;cursor:text}
.ftrk-mc>small{color:color-mix(in srgb,currentColor 58%,transparent)}
.ftrk-mm{display:grid;grid-template-columns:minmax(50px,1fr) 64px 64px 18px;gap:4px;align-items:center}
.ftrk-mm>span{white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.ftrk-mm>button{min-width:18px;height:18px;padding:0}
.ftrk-mp>span{color:var(--tm-accent,#8fb7ff)}`;document.head.appendChild(st)}
