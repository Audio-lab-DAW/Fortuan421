/* v0.633 (task FT-F27): VCA faders. A VCA is a fader that has no sound of its own: it sets the level of the tracks (and groups) given to it, without moving their own faders.
   The VCA window (button under Snapshots on the master, command mix.vca) makes VCAs, gives each a level in dB and a mute, and lists its members; a track belongs to one VCA at most.
   The VCA level multiplies the member's own fader: live, in every render and bounce-free export, in the volume automation curve and in 421Brain's scene. A bounce or freeze of one track
   leaves the VCA out (it is a mix move, like the fader). Stored in S.vca = [{id,n,db,mute}] and t.vca = the VCA's id (both optional, ignored when missing). Names ftF27*, FT27,
   hook FT_HOOKS.vca. Not yet: automation of the VCA level (the grey relative line beside the lane and Merge, X14), planned as the next part. Nothing runs while idle. */
const FT27={w:null,off:0};
function ftF27List(){return Array.isArray(S.vca)?S.vca:[]}
function ftF27Get(id){return ftF27List().find(v=>v.id===id)||null}
function ftF27Lin(v){return !v?1:v.mute||v.db<=-60?0:Math.pow(10,v.db/20)}
function ftF27G(t){if(FT27.off||!t||!t.vca||!S.vca)return 1;const v=ftF27Get(t.vca);return v?ftF27Lin(v):1}
function ftF27Gid(id){return ftF27G(S.tracks.find(q=>q.id===id))}
function ftF27Members(id){return S.tracks.filter(t=>t.vca===id)}
function ftF27Sync(struct){dirty=true;changed(!!struct);try{if(ctx)syncGraph()}catch(e){}ftF27Paint()}
function ftF27New(name){S.vca=ftF27List();pushUndo();const v={id:rid(),n:(name||'').trim()||'VCA '+(S.vca.length+1),db:0,mute:false};S.vca.push(v);ftF27Sync(false);return v}
function ftF27Set(id,o,noUndo){const v=ftF27Get(id);if(!v)return false;o=o||{};const nv={n:o.n!==undefined?String(o.n).trim()||v.n:v.n,db:o.db!==undefined?Math.max(-60,Math.min(6,Math.round(+o.db*10)/10)):v.db,mute:o.mute!==undefined?!!o.mute:v.mute};
  if(nv.n===v.n&&nv.db===v.db&&nv.mute===v.mute)return false;if(!noUndo)pushUndo();Object.assign(v,nv);ftF27Sync(false);return true}
function ftF27Del(id){const i=ftF27List().findIndex(v=>v.id===id);if(i<0)return false;pushUndo();S.vca.splice(i,1);for(const t of S.tracks)if(t.vca===id)delete t.vca;ftF27Sync(true);return true}
function ftF27Add(id,tid){const t=S.tracks.find(q=>q.id===tid);if(!t||!ftF27Get(id)||t.kind==='return'||t.vca===id)return false;pushUndo();t.vca=id;ftF27Sync(true);return true}
function ftF27Rem(tid){const t=S.tracks.find(q=>q.id===tid);if(!t||!t.vca)return false;pushUndo();delete t.vca;ftF27Sync(true);return true}
{const _tr=trackRender;trackRender=async function(){FT27.off++;try{return await _tr.apply(this,arguments)}finally{FT27.off--}}}
/* 421Brain: the member's fader node is multiplied, like the fair compare does (the track's node, or with a rack the last '<track>~rk<i>' node, which carries the fader) */
function ftF27Scene(sc){if(!sc||!Array.isArray(sc.nodes)||!S.vca||!S.vca.length)return;
  for(const t of S.tracks){const g=ftF27G(t);if(g===1)continue;const id=String(t.id);let best=null,bi=-1;
    for(const n of sc.nodes){if(!n)continue;if(n.id===id){if(bi<0)best=n;continue}const m=/^(.*)~rk(\d+)$/.exec(String(n.id));if(m&&m[1]===id&&+m[2]>bi){bi=+m[2];best=n}}
    if(best&&isFinite(+best.vol))best.vol=+best.vol*g}}
{const _ns=nbScene;nbScene=function(lite){const r=_ns.apply(this,arguments);try{ftF27Scene(r&&r.scene)}catch(e){console.error('Fortuan 4:2:1 VCA faders (421Thalamus)',e)}return r}}
function ftF27Css(){if(document.getElementById('ftF27Css'))return;const st=document.createElement('style');st.id='ftF27Css';st.textContent=`
.ft27{display:flex;flex-direction:column;width:100%;height:100%;min-height:0;box-sizing:border-box;padding:6px 10px 8px;gap:6px;font:var(--fw5,500) var(--fs2,11px)/1.3 var(--ffu,Inter,system-ui,sans-serif);color:var(--tm-ink,#ececf1)}
.ft27 .r1{display:flex;gap:6px}.ft27 input[type=text]{flex:1;min-width:0;height:24px;padding:0 8px;border-radius:6px;border:1px solid var(--tm-line,rgba(255,255,255,.18));background:rgba(255,255,255,.05);color:inherit;font:inherit}
.ft27 button,.ft27 select{height:24px;padding:0 10px;border-radius:6px;border:1px solid var(--tm-line,rgba(255,255,255,.18));background:transparent;color:inherit;font:inherit;cursor:pointer}.ft27 button:hover{background:rgba(255,255,255,.08)}
.ft27 .l{flex:1 1 auto;min-height:0;overflow:auto;display:flex;flex-direction:column;gap:6px}
.ft27 .v{display:flex;flex-direction:column;gap:5px;padding:7px 8px;border-radius:9px;border:1px solid color-mix(in srgb,currentColor 14%,transparent)}
.ft27 .v.mu{opacity:.6}.ft27 .h{display:grid;grid-template-columns:1fr 62px auto auto;gap:6px;align-items:center}
.ft27 .h b{min-width:0;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;font-weight:600;cursor:text}.ft27 .h output{text-align:right;font-variant-numeric:tabular-nums;color:var(--tm-mut,#8d93a0)}
.ft27 input[type=range]{width:100%;accent-color:var(--tm-accent,#7aa2ff)}.ft27 button.on{color:var(--tm-accent,#7aa2ff);border-color:color-mix(in srgb,var(--tm-accent,#7aa2ff) 55%,transparent)}
.ft27 .m{display:flex;flex-wrap:wrap;gap:4px;align-items:center}.ft27 .m i{font-style:normal;display:inline-flex;gap:5px;align-items:center;height:20px;padding:0 7px;border-radius:10px;background:rgba(255,255,255,.08);cursor:pointer}
.ft27 .m i:hover{background:rgba(255,255,255,.16)}.ft27 .m select{height:20px;padding:0 4px}.ft27 .e{color:var(--tm-mut,#8d93a0);padding:8px 4px}
:root[data-theme="light"] .ft27 button:hover,:root[data-theme="light"] .ft27 .m i{background:rgba(0,0,0,.06)}:root[data-theme="light"] .ft27 input[type=text]{background:rgba(0,0,0,.04)}`;document.head.appendChild(st)}
function ftF27Paint(){const w=FT27.w;if(!w||w.hidden)return;const L=w.querySelector('.l');if(!L)return;if(L.contains(document.activeElement)&&document.activeElement.type==='range')return;
  const a=ftF27List();L.innerHTML=a.length?a.map(v=>{const mem=ftF27Members(v.id),free=S.tracks.filter(t=>t.kind!=='return'&&t.vca!==v.id);
    return`<div class="v${v.mute?' mu':''}" data-id="${v.id}"><div class="h"><b title="Double-click to rename">${esc(v.n)}</b><output>${v.db<=-60?'-inf':(v.db>0?'+':'')+v.db.toFixed(1)} dB</output><button data-a="mu" class="${v.mute?'on':''}" title="Mute everything on this VCA">Mute</button><button data-a="dl" title="Delete this VCA; the tracks keep their own faders">Delete</button></div>
<input type="range" min="-60" max="6" step="0.1" value="${v.db}" data-a="db" title="Level of the whole VCA. Double-click for 0 dB" aria-label="${esc(v.n)} level">
<div class="m">${mem.map(t=>`<i data-a="rm" data-t="${t.id}" title="Take ${esc(t.name)} off this VCA">${esc(t.name)} ×</i>`).join('')}<select data-a="ad" aria-label="Add a track"><option value="">${mem.length?'Add track…':'No tracks yet. Add one…'}</option>${free.map(t=>`<option value="${t.id}">${esc(t.name)}${t.vca?' (moves from another VCA)':''}</option>`).join('')}</select></div></div>`}).join(''):'<div class="e">No VCAs yet. A VCA moves several tracks together without moving their own faders: type a name, press New VCA, then add tracks.</div>'}
function ftF27Open(){ftF27Css();const z=ZOOM,vw=innerWidth/z,vh=innerHeight/z;
  const w=fwin('ft27Win','VCA faders',{x:Math.round(vw*.32),y:Math.round(vh*.14),w:Math.round(Math.min(440,vw*.4)),h:Math.round(Math.min(460,vh*.66))},()=>{});
  if(!FT27.w||FT27.w!==w){FT27.w=w;w.querySelector('.fwt').title='Faders that move several tracks together without moving their own faders';
    w.querySelector('.fwb').innerHTML=`<div class="ft27"><div class="r1"><input type="text" maxlength="40" placeholder="Name of the VCA" aria-label="VCA name"><button data-a="nw" title="Make a VCA">New VCA</button></div><div class="l"></div></div>`;
    const inp=w.querySelector('.r1 input'),mk=()=>{const v=ftF27New(inp.value);inp.value='';toast('Made '+v.n+'. Add the tracks it should move.')};let drag=0;
    w.addEventListener('click',e=>{const b=e.target.closest('[data-a]');if(!b||b.tagName==='SELECT'||b.tagName==='INPUT')return;const a=b.dataset.a;if(a==='nw'){mk();return}const r=b.closest('.v'),id=r&&r.dataset.id;if(!id)return;
      if(a==='mu')ftF27Set(id,{mute:!ftF27Get(id).mute});else if(a==='dl'){const v=ftF27Get(id);ftF27Del(id);toast('Deleted '+v.n+'. Undo brings it back.')}else if(a==='rm')ftF27Rem(b.dataset.t)});
    w.addEventListener('change',e=>{const s=e.target;if(s.dataset.a==='ad'&&s.value){ftF27Add(s.closest('.v').dataset.id,s.value)}if(s.dataset.a==='db')drag=0});
    w.addEventListener('input',e=>{const s=e.target;if(s.dataset.a==='db'){const r=s.closest('.v');const ch=ftF27Set(r.dataset.id,{db:+s.value},drag);if(ch)drag=1;const v=ftF27Get(r.dataset.id);r.querySelector('output').textContent=(v.db<=-60?'-inf':(v.db>0?'+':'')+v.db.toFixed(1))+' dB'}});
    w.addEventListener('dblclick',e=>{const s=e.target;if(s.dataset&&s.dataset.a==='db'){ftF27Set(s.closest('.v').dataset.id,{db:0});return}const b=e.target.closest('.h b');if(b){const r=b.closest('.v'),v=ftF27Get(r.dataset.id),i=document.createElement('input');i.type='text';i.value=v.n;i.maxLength=40;b.replaceWith(i);i.focus();i.select();let d=0;const fin=ok=>{if(d)return;d=1;if(ok)ftF27Set(v.id,{n:i.value});else ftF27Paint()};i.addEventListener('keydown',k=>{k.stopPropagation();if(k.key==='Enter')fin(true);else if(k.key==='Escape')fin(false)});i.addEventListener('blur',()=>fin(true))}});
    inp.addEventListener('keydown',e=>{e.stopPropagation();if(e.key==='Enter')mk()});
  }
  w.hidden=false;ftF27Paint();return w}
function ftF27Mount(){const w=document.getElementById('mixWin');if(!w||w.hidden)return;const m=w.querySelector('.mx.master');if(!m)return;const row=m.querySelector(':scope>.fhrow');if(!row||row.querySelector('[data-ft27]'))return;
  const b=document.createElement('button');b.type='button';b.dataset.ft27='1';b.textContent='VCA';b.title='VCA faders: move several tracks together without moving their own faders';b.onclick=e=>{e.stopPropagation();ftF27Open()};row.appendChild(b)}
{const _rm=renderMixer;renderMixer=function(){const x=_rm.apply(this,arguments);try{ftF27Mount()}catch(e){console.error('Fortuan 4:2:1 VCA faders',e)}return x}}
try{SCA.push({id:'mix.vca',g:'view',l:'VCA faders (move several tracks together without moving their faders)',d:'',ic:'M6 3v14M14 3v14M4 8h4M12 12h4',run:()=>{ftF27Open();return true}});SCM.set('mix.vca',SCA[SCA.length-1])}catch(e){}
FT_HOOKS.vca={list:ftF27List,get:ftF27Get,create:ftF27New,set:ftF27Set,remove:ftF27Del,add:ftF27Add,take:ftF27Rem,members:ftF27Members,gain:ftF27G,open:ftF27Open};
