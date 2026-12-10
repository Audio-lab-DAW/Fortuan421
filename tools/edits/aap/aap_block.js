/* ===== task AAP (10 Dec 2026, Ilja): one ＋ at the top right of a track's automation lanes adds a lane: a searchable list of this
   track's controls, the most relevant first (lanes with points that are hidden, knobs you just moved, what you often automate, macros,
   common picks). The automation button's right-click menu no longer lists lanes; it has the automation settings instead.
   Nothing runs until the list or menu opens (AAPT, the "last moved" stamps, is only written by pmScan when a value really changes). ===== */
var AAP={t:null,c:[],q:'',sel:0,rows:[]};
/* the generic name of a control, the same on every track: what "you often automate" counts */
function aapGen(t,id){if(!id)return'';const p=id.split(':');
  if(p[0]==='t')return't:'+p[2];if(p[0]==='i')return'i:'+p[2];if(p[0]==='x'){const it=t&&t.macro&&t.macro.items.find(q=>q.id===p[2]);return'x:'+(it?it.name:p[2])}
  if(p[0]==='f'){const m=t&&(t.fx||[]).find(q=>q.id===p[2]);return'f:'+(m?m.type:'?')+':'+p[3]}
  if(p[0]==='c')return'c:'+(t&&t.inst&&t.inst.preset||'')+':'+p.slice(2).join(':');return id}
function aapAgo(s){return s<60?'just now':s<3600?Math.round(s/60)+' min ago':Math.round(s/3600)+' h ago'}
/* every control of this track that can have a lane, with a score and the reason it is near the top */
function aapCands(t){let E=[];try{E=paEnum()}catch(e){}const out=[],seen=new Set(),lanes=new Set(t.lanes||[]),H=UI.aapHist||{},now=performance.now();
  const preset=t.inst&&t.inst.preset,instNm=preset?({wtab:'Wavetable',sfx:'SFX',perc:'Perc'})[preset]||(preset[0].toUpperCase()+preset.slice(1)):'Instrument';
  const other=new Set();for(const id in(S.pauto||{})){const P=S.pauto[id];if(!P||!P.length)continue;let o=null;try{o=paOwner(id)}catch(e){}if(o&&o!==t)other.add(aapGen(o,id))}
  const add=(k,id,dev,nm,full,ord)=>{if(seen.has(k))return;seen.add(k);out.push({k,id,dev,nm,full,ord,on:lanes.has(k)})};
  E.forEach((e,i)=>{if(e.owner!==t)return;const p=String(e.label||paLabel(e.id)).split(' · ');let dev=p.length>2?p[1]:'Track',nm=p.length>2?p.slice(2).join(' · '):(p.slice(1).join(' · ')||e.id);
    if(e.id.startsWith('i:'))dev=instNm;add('p:'+e.id,e.id,dev,nm,e.label,i)});
  for(const id in(S.pauto||{})){let o=null;try{o=paOwner(id)}catch(e){}if(o!==t||seen.has('p:'+id))continue;const p=String(paLabel(id)).split(' · ');add('p:'+id,id,p.length>2?p[1]:'Track',p.length>2?p.slice(2).join(' · '):(p.slice(1).join(' · ')||id),paLabel(id),9e3)}
  for(const k of lanes)if(k.startsWith('p:')&&!seen.has(k)){const p=String(paLabel(k.slice(2))).split(' · ');add(k,k.slice(2),p.length>2?p[1]:'Track',p.length>2?p.slice(2).join(' · '):(p.slice(1).join(' · ')||k),paLabel(k.slice(2)),9e3)}
  ENVK.forEach((k,i)=>add(k,null,'Clip envelopes',ENVNAME[k]+' (clip envelope)',ENVNAME[k],1e4+i));
  for(const c of out){let s=0,why='';const pts=c.id?((S.pauto||{})[c.id]||[]).length:t.clips.reduce((n,q)=>n+((q.env&&q.env[c.k])?q.env[c.k].length:0),0);c.pts=pts;
    const g=c.id?aapGen(t,c.id):'env:'+c.k,h=H[g],tm=c.id&&AAPT.get(c.id),nm=(c.nm||'').toLowerCase(),R=[];
    if(pts&&!c.on){s+=100+Math.min(20,pts/5);R.push(pts+' points, lane hidden')}
    if(tm){const a=(now-tm)/1000;if(a<1800){s+=20+80*(1-a/1800);R.push('You moved it '+aapAgo(a))}}
    if(h&&h.n){s+=Math.min(40,12*h.n);R.push('You often automate this')}
    if(other.has(g)){s+=12;R.push('Automated on other tracks')}
    if(c.id&&c.id.startsWith('x:')){s+=25;R.push('Macro')}
    if(!c.id){}else if(/^t:.*:vol$/.test(c.id))s+=22;else if(/^t:.*:pan$/.test(c.id))s+=14;
    else if(/cut|filter|freq|tone/.test(nm))s+=18;else if(/res|reso|\bq\b/.test(nm))s+=10;else if(/mix|wet|dry|send|amount|depth/.test(nm))s+=10;else if(/drive|gain|decay|time|feedback/.test(nm))s+=6;
    if(!c.id)s+=c.k==='vol'?6:3;
    if(!R.length&&s>=10)R.push('Common choice');c.s=s;c.why=R[0]||''}
  return out}
function aapCol(c){if(!c.id)return ENVCOL[c.k]||'#ffe08a';const A=S.acol||{};return(c.on||c.pts)&&A[c.k]?A[c.k]:'rgba(255,255,255,.28)'}
function aapRow(c,i,sub){return`<button class="aapR${c.on?' on':''}${i===AAP.sel?' sel':''}" data-ai="${i}" title="${esc(c.full||c.nm)}${c.on?' (open: click to hide)':''}"><i class="aapD" style="background:${aapCol(c)}"></i><span class="aapN">${esc(c.nm)}${sub?`<em>${esc(sub)}</em>`:''}</span>${c.on?'<b class="aapK">✓</b>':c.pts&&!sub?`<small>${c.pts}</small>`:''}</button>`}
/* the list: Suggested (top 8) then every control by device; a search shows one list ranked by match and relevance */
function aapList(){const L=AAP.c,q=AAP.q.trim().toLowerCase(),host=ctxm.querySelector('.aapL');if(!host)return;let h='';AAP.rows=[];
  if(q){const T=q.split(/\s+/);const m=[];for(const c of L){const hay=(c.nm+' '+c.dev).toLowerCase();if(!T.every(w=>hay.includes(w)))continue;const n=c.nm.toLowerCase();m.push([c,c.s+(n.startsWith(q)?60:(' '+n).includes(' '+T[0])?30:0)-(c.on?40:0)])}
    m.sort((a,z)=>z[1]-a[1]);if(!m.length)h='<p class="aapE">No control on this track matches. Try another word.</p>';
    for(const[c]of m){AAP.rows.push(c);h+=aapRow(c,AAP.rows.length-1,c.dev)}}
  else{const sug=L.filter(c=>!c.on&&c.s>=12).sort((a,z)=>z.s-a.s).slice(0,8);
    if(sug.length){h+='<div class="aapH">Suggested</div>';for(const c of sug){AAP.rows.push(c);h+=aapRow(c,AAP.rows.length-1,c.why)}}
    const G=new Map();for(const c of[...L].sort((a,z)=>a.ord-z.ord))(G.get(c.dev)||G.set(c.dev,[]).get(c.dev)).push(c);
    for(const[dev,cs]of G){h+=`<div class="aapH">${esc(dev)}</div>`;for(const c of cs){AAP.rows.push(c);h+=aapRow(c,AAP.rows.length-1,'')}}}
  AAP.sel=Math.max(0,Math.min(AAP.sel,AAP.rows.length-1));host.innerHTML=h}
function aapMark(scroll){const B=ctxm.querySelectorAll('.aapR');B.forEach(b=>b.classList.toggle('sel',+b.dataset.ai===AAP.sel));const b=ctxm.querySelector('.aapR.sel');if(scroll&&b)b.scrollIntoView({block:'nearest'})}
function aapPick(c,keep){const t=AAP.t;if(!t||!c)return;t.lanes=t.lanes||[];
  if(c.on){t.lanes=t.lanes.filter(q=>q!==c.k);c.on=false}
  else{t.lanes=t.lanes.filter(k=>k!=='+');t.lanes.push(c.k);c.on=true;if(c.id){const e=PAREG.get(c.id);S.pautoL=S.pautoL||{};S.pautoL[c.id]=(e&&e.label)||c.full||c.nm;dsAutoCol(c.k)}
    const g=c.id?aapGen(t,c.id):'env:'+c.k,H=UI.aapHist=UI.aapHist||{},o=H[g]||(H[g]={n:0});o.n++;o.t=Date.now();
    const ks=Object.keys(H);if(ks.length>200){ks.sort((a,z)=>(H[a].t||0)-(H[z].t||0));for(const k of ks.slice(0,ks.length-200))delete H[k]}try{saveUI()}catch(e){}}
  renderHeaders();changed(false);dirty=true;if(keep){aapList();aapMark(false)}else closeMenu()}
/* opens the list in the menu box (same glass, closes the same way); x,y = client point, the box opens below and to the left of it */
function aapOpen(t,x,y){if(!t)return;try{if(curT()!==t)selectTrack(t.id)}catch(e){}
  AAP.t=t;AAP.q='';AAP.sel=0;AAP.c=aapCands(t);
  openMenu(x,y,[{head:'Add automation'}]);MENU=[];ctxm.classList.add('aapM');
  ctxm.innerHTML=`<div class="mh">Add automation · ${esc(t.name)}</div><input class="aapS" type="search" placeholder="Search ${AAP.c.length} controls of this track" aria-label="Search controls" autocomplete="off" spellcheck="false"><div class="aapL" role="listbox"></div><p class="aapF">Shift-click adds more than one. Only this track's controls.</p>`;
  aapList();const r0=ctxm.getBoundingClientRect();ctxm.style.left='100px';const r1=ctxm.getBoundingClientRect(),zf=r1.left>0?r1.left/100:1;
  ctxm.style.left=clamp(x-r0.width,4,innerWidth-r0.width-6)/zf+'px';ctxm.style.top=clamp(y,4,innerHeight-r0.height-6)/zf+'px';
  const i=ctxm.querySelector('.aapS');if(i)i.focus({preventScroll:true})}
ctxm.addEventListener('input',e=>{if(!e.target.classList||!e.target.classList.contains('aapS'))return;AAP.q=e.target.value;AAP.sel=0;aapList()});
/* window capture: before the menu's own keys and the app's shortcuts (Space, letters) */
addEventListener('keydown',e=>{if(ctxm.hidden||!ctxm.classList.contains('aapM')||!e.target||!e.target.classList||!e.target.classList.contains('aapS'))return;const k=e.key,n=AAP.rows.length;
  if(k==='ArrowDown'||k==='ArrowUp'){e.preventDefault();e.stopPropagation();if(n){AAP.sel=(AAP.sel+(k==='ArrowDown'?1:n-1))%n;aapMark(true)}return}
  if(k==='Enter'){e.preventDefault();e.stopPropagation();aapPick(AAP.rows[AAP.sel],e.shiftKey);return}
  if(k==='Escape'){e.preventDefault();e.stopPropagation();if(e.target.value){e.target.value='';AAP.q='';aapList()}else closeMenu();return}
  e.stopPropagation()},true);
ctxm.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('.aapR');if(!b||!ctxm.classList.contains('aapM'))return;e.stopImmediatePropagation();AAP.sel=+b.dataset.ai;aapPick(AAP.rows[AAP.sel],e.shiftKey||e.metaKey||e.ctrlKey)},true);
ctxm.addEventListener('pointermove',e=>{const b=e.target.closest&&e.target.closest('.aapR');if(!b||+b.dataset.ai===AAP.sel)return;AAP.sel=+b.dataset.ai;aapMark(false)});
{const _o=openMenu;openMenu=function(){ctxm.classList.remove('aapM');return _o.apply(this,arguments)}}
/* the empty automation area (v1.069): t.lanes ['+'] = open with no lane yet, one row with only the ＋. It goes as soon as a real lane is open. */
function aapEmpty(t){return`<div class="lhd aape" data-id="${t.id}" data-ek="+" style="--c:${t.color};--ec:#ffe08a"><b class="aapEb"></b><i class="lrz" title="Drag to make all lanes taller or shorter"></i></div>`}
{const _la=laneAt;laneAt=function(){const r=_la.apply(this,arguments);return r&&r.k==='+'?null:r}}
{const _li=laneInfo;laneInfo=function(k){if(k==='+')return{name:'',col:'#ffe08a',ic:'',def:.5,pts:null,id:null};return _li.apply(this,arguments)}}
{const _rh=renderHeaders;renderHeaders=function(){try{for(const t of S.tracks)if(t.lanes&&t.lanes.length>1&&t.lanes.includes('+'))t.lanes=t.lanes.filter(k=>k!=='+')}catch(e){}return _rh.apply(this,arguments)}}
/* the top right of a track's lanes: its own small group, not part of a lane: Write automation (only when the track controls don't show it,
   so there is never a second one) and the ＋. Both lit like the lanes button (the light engine takes the ＋ as a yellow lamp). */
const AAPPEN='<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M1.5 12.5 5 8.5l2.5 2 3-4.5"/><path d="M10.5 6l3-3 1.5 1.5-3 3z" fill="currentColor"/></svg>';
function aapPlace(){for(const t of S.tracks){if(!t.lanes||!t.lanes.length)continue;const L=hdrin.querySelectorAll('.lhd[data-id="'+t.id+'"]');if(!L.length)continue;for(const l of L){const b=l.querySelector(':scope>b');if(b&&!b.title&&b.textContent)b.title=b.textContent}
  const h=hdrin.querySelector('.hdr[data-id="'+t.id+'"]'),w=!(h&&h.querySelector('.aar')),f=L[0],X=f.querySelector(':scope>.aapX'),sig=(w?1:0)+(t.autoArm?2:0);
  if(X&&+X.dataset.s===sig)continue;if(X)X.remove();
  const x=document.createElement('span');x.className='aapX';x.dataset.s=sig;
  x.innerHTML=(w?`<button class="aar aapW${t.autoArm?' on':''}" data-aap="w" aria-pressed="${!!t.autoArm}" title="Write automation on ${esc(t.name)}: while on, moving any of its controls during playback writes a lane. Right-click: automation settings. To have it in the track header instead, drag Write automation into Track controls.">${AAPPEN}</button>`:'')+
   `<button class="aapP on" data-aap="add" title="Add an automation lane for ${esc(t.name)}: pick or search any of its controls. Right-click: automation settings." aria-label="Add automation lane">＋</button>`;
  f.appendChild(x);f.classList.toggle('aapc',!w);f.classList.toggle('aapc2',w)}}
{let q=false;new MutationObserver(R=>{if(q)return;let hit=false;for(const r of R){for(const n of r.addedNodes)if(n.nodeType===1&&(n.classList.contains('lhd')||n.classList.contains('hdr')||n.classList.contains('autb')||n.querySelector&&n.querySelector('.lhd,.aar'))){hit=true;break}if(hit)break}
  if(!hit)return;q=true;queueMicrotask(()=>{q=false;try{aapPlace()}catch(e){console.error('task AAP',e)}})}).observe(hdrin,{childList:true,subtree:true})}
setTimeout(()=>{try{aapPlace()}catch(e){}},0);
hdrin.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('.aapX [data-aap]');if(!b)return;e.stopImmediatePropagation();e.preventDefault();const h=b.closest('.lhd'),t=S.tracks.find(q=>q.id===h.dataset.id);if(!t)return;
  if(b.dataset.aap==='w'){t.autoArm=!t.autoArm;renderHeaders();changed(false);toast(t.autoArm?t.name+' records automation':t.name+' does not record automation');return}
  if(!ctxm.hidden&&ctxm.classList.contains('aapM')&&AAP.t===t){closeMenu();return}const r=b.closest('.aapX').getBoundingClientRect();aapOpen(t,r.right,r.bottom+3)},true);
hdrin.addEventListener('pointerdown',e=>{if(e.target.closest&&e.target.closest('.aapX'))e.stopPropagation()},true);
hdrin.addEventListener('contextmenu',e=>{const b=e.target.closest&&e.target.closest('.aapX');if(!b)return;e.preventDefault();e.stopImmediatePropagation();const t=S.tracks.find(q=>q.id===b.closest('.lhd').dataset.id);const z=ZOOM||1;if(t)laneMenu(t,e.clientX/z,e.clientY/z)},true);
/* right-click a track anywhere (its header or its row in the arrangement): the menu has "Customise track controls…" */
{const _tm=trackMenu;trackMenu=function(){try{if(typeof HCZ==='object'&&HCZ)HCZ.ctx=performance.now()}catch(e){}return _tm.apply(this,arguments)}}

/* the automation button's right-click: settings, no lane list (adding lanes is the ＋) */
function aapLanesAll(t,off){pushUndo();for(const k of t.lanes||[]){if(/^tk:/.test(k))continue;if(/^p:/.test(k)){const id=k.slice(2);aqoSet(id,off);if(!off)AQO.tst.delete(id)}else for(const c of t.clips||[]){c.envOff=c.envOff||{};if(off)c.envOff[k]=true;else delete c.envOff[k]}}
  dirty=true;renderHeaders();changed(true);toast(t.name+': '+(off?'all open lanes off (kept, not played)':'all open lanes on'))}
function aapClear(t){const ids=Object.keys(S.pauto||{}).filter(id=>{try{return paOwner(id)===t}catch(e){return false}});
  if(!confirm('Remove all automation on '+t.name+' (its parameter lanes and the clip envelopes)?'))return;pushUndo();for(const id of ids){delete S.pauto[id];if(S.pautoOff)delete S.pautoOff[id]}for(const c of t.clips)c.env={};renderHeaders();changed(true);dirty=true}
laneMenu=function(t,x,y){t.lanes=t.lanes||[];const ref=()=>{renderHeaders();changed(false);dirty=true},z=ZOOM||1,cx=x*z,cy=y*z;
  const envN=k=>t.clips.reduce((n,c)=>n+((c.env&&c.env[k])?c.env[k].length:0),0),mine=Object.keys(S.pauto||{}).filter(id=>{try{return paOwner(id)===t&&S.pauto[id].length}catch(e){return false}});
  const inUse=[...mine.map(id=>'p:'+id),...ENVK.filter(k=>envN(k))],anyPts=inUse.length>0,open=t.lanes.filter(k=>!/^tk:/.test(k)&&k!=='+'),offN=open.filter(k=>aqoLaneOff(t,k)).length;
  const m=typeof tlMode==='function'?tlMode():'write',g=+(UI.autoGlide??250),setM=k=>{UI.autoMode=k;try{TL.a.clear()}catch(e){}saveUI();try{tlBadge()}catch(e){}toast('Automation record mode: '+({write:'Write',touch:'Touch',latch:'Latch'})[k])};
  const edId=open.find(k=>k.startsWith('p:')&&((S.pauto||{})[k.slice(2)]||[]).length>1)||mine.map(id=>'p:'+id).find(k=>S.pauto[k.slice(2)].length>1);
  const plus='<svg viewBox="0 0 16 16"><path d="M8 3v10M3 8h10" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round"/></svg>';
  openMenu(cx,cy,[{head:'Automation · '+t.name},
    {label:'Add automation lane…',ic:plus,sub:'Search this track\'s controls. Same as the ＋ at the top right of its lanes.',act:()=>setTimeout(()=>aapOpen(t,cx+300,cy),0)},
    {head:'Show lanes'},{chips:[{label:'In use',dis:!anyPts,tip:'Open every lane that has points, hide the rest',act:()=>{t.lanes=[...inUse,...t.lanes.filter(k=>/^tk:/.test(k))];ref()}},
      {label:'Last open',dis:!(t.lanesPrev&&t.lanesPrev.length)||!!open.length,tip:'Open the lanes you had open last time',act:()=>{t.lanes=t.lanesPrev.slice();ref()}},
      {label:'No empty',dis:!open.some(k=>!inUse.includes(k)),tip:'Hide open lanes without points',act:()=>{t.lanes=t.lanes.filter(k=>/^tk:/.test(k)||inUse.includes(k));ref()}},
      {label:'None',dis:!open.length,tip:'Hide all lanes of this track',act:()=>{t.lanesPrev=open.slice();t.lanes=t.lanes.filter(k=>/^tk:/.test(k));try{if(typeof paHideAll==='function')paHideAll(t)}catch(e){}ref()}}]},
    {head:'This track'},{chips:[{label:'Read',tog:1,on:t.read!==false,tip:'Read: play back the automation of this track',act:()=>{pushUndo();t.read=t.read===false;changed(true);renderHeaders()}},
      {label:'Record',tog:1,on:!!t.autoArm,tip:'Record automation on this track: moving any of its controls while playing writes a lane (the round button on the track)',act:()=>{t.autoArm=!t.autoArm;changed(false);renderHeaders()}},
      {label:'Clip write',tog:1,on:!!t.aw,tip:'Write volume and pan moves into the clips\' envelopes while playing',act:()=>{t.aw=!t.aw;changed(false);renderHeaders()}}]},
    {label:offN?'Turn all open lanes on':'Turn all open lanes off',sub:offN?offN+' of '+open.length+' open lanes are off':'Kept, not played. Same as each lane\'s power button.',dis:!open.length,act:()=>aapLanesAll(t,!offN)},
    {label:'Automation editor…',sub:edId?'Shapes, waves and Simplify for '+paLabel(edId.slice(2)).split(' · ').slice(1).join(' · '):'Needs a parameter lane with dots',dis:!edId||typeof asmOpen!=='function',ic:'<svg viewBox="0 0 16 16"><path d="M3 13l1-3.5L11 2.5l2.5 2.5L6.5 12z" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linejoin="round"/></svg>',act:()=>asmOpen(t,edId.slice(2),cx,cy)},
    '-',{head:'Record mode (all tracks)'},{chips:[['write','Write','Writes while you move a control; the old line plays again when you stop'],['touch','Touch','Writes while your hand is on the control, then glides back'],['latch','Latch','Keeps writing the last value until playback stops']].map(([k,l,tip])=>({label:l,on:m===k,tip,act:()=>setM(k)}))},
    {head:'Glide back after Touch'},{chips:[[0,'Off'],[100,'100 ms'],[250,'250 ms'],[500,'500 ms'],[1000,'1 s']].map(([v,l])=>({label:l,on:g===v,tip:'Glide back: '+l,act:()=>{UI.autoGlide=v;saveUI();toast('Glide back: '+l)}}))},
    {label:'Simplify recorded moves',sw:true,check:UI.asmRec!==false,sub:'Fewer dots, bent lines, 0.7 s after you record a knob',act:()=>{UI.asmRec=UI.asmRec===false;saveUI()}},
    '-',{label:'Clear automation on this track…',danger:true,dis:!anyPts,act:()=>aapClear(t)}])};
{const st=document.createElement('style');st.textContent=`
.lhd.aapc{padding-right:30px}.lhd.aapc2{padding-right:50px}
.lhd>.aapX{position:absolute;right:6px;top:3px;display:flex;gap:3px;z-index:4}
.lhd>.aapX>button{flex:none;width:19px;min-width:19px!important;height:17px;min-height:17px!important;padding:0!important;display:grid;place-items:center;border-radius:4px;border:1px solid rgba(255,255,255,.16);background:rgba(255,255,255,.06);color:#c9ccd6;font:700 13px/1 Inter,system-ui,sans-serif}
.lhd>.aapX>button svg{width:11px;height:11px}
.lhd>.aapX>.aapP.on{background:rgba(255,224,138,.22);border-color:#ffe08a;color:#ffe08a;box-shadow:0 0 6px rgba(255,214,102,.55)}
.lhd>.aapX>.aapP.on:hover{background:rgba(255,224,138,.34)}
.lhd>.aapX>.aar{position:static!important;transform:none!important;border-radius:50%;width:17px;min-width:17px!important}
.lhd>.aapX>.aar:hover{background:rgba(255,255,255,.14);color:#e5484d}
.lhd>.aapX>.aar.on{background:#e5484d;border-color:#ff8a8e;color:#fff;box-shadow:0 0 6px 1px rgba(229,72,77,.85),0 0 14px 2px rgba(229,72,77,.45)}
.lhd.aape .aapEb{font-weight:400;color:#8a8f9c;font-style:italic}
#hdrin.lh2 .lhd:not(.aape){flex-wrap:wrap;align-content:center;justify-content:flex-end;row-gap:2px;column-gap:4px}
#hdrin.lh2 .lhd:not(.aape)>b{flex:1 0 calc(100% - 44px);min-width:0;line-height:13px}
#hdrin.lh2 .lhd:not(.aape)>button{min-height:16px;height:16px}
#ctxm.aapM{width:300px;max-width:300px;min-width:300px;padding:6px}
#ctxm.aapM .aapS{margin:2px 2px 6px;height:26px;padding:0 9px;border-radius:7px;border:1px solid rgba(255,255,255,.16);background:rgba(0,0,0,.28);color:#e6e8ee;font:var(--fs2,12px) var(--ffu,Inter,sans-serif);outline:none}
#ctxm.aapM .aapS:focus{border-color:rgba(62,207,142,.6)}
#ctxm.aapM .aapL{max-height:min(380px,60vh);overflow-y:auto;overscroll-behavior:contain}
#ctxm.aapM .aapH{padding:7px 8px 3px;font-size:var(--fs1);font-weight:var(--fw6,600);letter-spacing:.04em;text-transform:uppercase;color:#8a8f9c}
#ctxm.aapM .aapR{display:flex;align-items:center;gap:7px;width:100%;min-height:24px;padding:3px 8px;border:0;border-radius:6px;background:none;color:#dfe2ea;text-align:left;cursor:pointer}
#ctxm.aapM .aapR.sel{background:rgba(255,255,255,.09)}
#ctxm.aapM .aapR.on{color:#9aa0ad}
#ctxm.aapM .aapD{flex:none;width:7px;height:7px;border-radius:50%}
#ctxm.aapM .aapN{flex:1;min-width:0;display:flex;flex-direction:column;line-height:1.25;overflow:hidden}
#ctxm.aapM .aapN,#ctxm.aapM .aapN em{white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
#ctxm.aapM .aapN em{font-style:normal;font-size:var(--fs1);color:#8a8f9c}
#ctxm.aapM .aapR small{font-size:var(--fs1);color:#8a8f9c}
#ctxm.aapM .aapK{color:#3ecf8e;font-weight:700}
#ctxm.aapM .aapE{padding:10px 8px;color:#8a8f9c;font-size:var(--fs1);margin:0}
#ctxm.aapM .aapF{margin:5px 6px 1px;font-size:var(--fs1);color:#6f7480}`;document.head.appendChild(st)}
/* ===== end of task AAP ===== */
