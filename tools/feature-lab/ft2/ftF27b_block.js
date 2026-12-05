/* v0.6xx (task FT-F27b, lane I2): VCA automation (AE3 pick X14, the second part of card F27). Each VCA's level is an automation lane, id vca:<vcaId> in S.pauto
   (points 0..1 on the fader scale, -60 to +6 dB, curves as every lane), labelled '<VCA> (VCA) · Level' in the parameter lists. Moving a VCA while recording writes it.
   The lane multiplies its members: live (paApply moves the VCA level, the members' volume nodes follow), in every render (mxPaPlan: a member's own volume curve reads the
   VCA at the same beat, a member without one gets fader x VCA as its curve) and in 421Brain (nbAutoList: fader x VCA as the member's volume lane, or both lanes baked
   into one; a static VCA level now also scales a member's own volume lane, which fixes the known gap of v0.633). A member's volume lane shows a grey dashed line: the level
   it really plays at (own lane times the VCA). The VCA window gets 'Automate' (shows the VCA lane under its first member) and 'Merge into tracks': the VCA's level, mute
   and automation are folded into each member's own fader or volume lane (within 0.05 dB), then the VCA is removed; one undo step. A bounce or freeze of one track still
   leaves the VCA out (FT27.off). Names ftF27b*, FT27B, hook FT_HOOKS.vca.lane/merge/at. Nothing runs while idle. */
const FT27B={spec:{n:db=>dbN(db),v:n=>nDb(n),f:db=>db<=-60?'-inf':((db>0?'+':'')+(+db).toFixed(1)+' dB'),d:0,zero:1},col:null,nk:''};
const ftF27bId=vid=>'vca:'+vid;
function ftF27bPts(vid){const P=(S.pauto||{})[ftF27bId(vid)];return P&&P.length?P:null}
function ftF27bLin(v,b){if(!v)return 1;if(v.mute)return 0;const P=b===undefined?null:ftF27bPts(v.id);if(!P)return ftF27Lin(v);const db=nDb(envAt(P,b,dbN(v.db)));return db<=-60?0:Math.pow(10,db/20)}
/* the VCA gain of a track, at beat b when given (renders), else at the VCA's current level (live: paApply moves the level) */
{const _g=ftF27G;ftF27G=function(t,b){if(b===undefined)return _g(t);if(FT27.off||!t||!t.vca||!S.vca)return 1;const v=ftF27Get(t.vca);return v?ftF27bLin(v,b):1}}
ftF27Gid=function(id,b){return ftF27G(S.tracks.find(q=>q.id===id||String(q.id)===String(id)),b)};
function ftF27bLive(v){const w=FT27.w;if(!w||w.hidden)return;const r=w.querySelector('.v[data-id="'+v.id+'"]');if(!r)return;const s=r.querySelector('input[type=range]');if(s&&document.activeElement!==s)s.value=v.db;
  const o=r.querySelector('output');if(o)o.textContent=(v.db<=-60?'-inf':(v.db>0?'+':'')+v.db.toFixed(1))+' dB'}
{const _pe=paEnum;paEnum=function(){const out=_pe.apply(this,arguments);try{for(const v of ftF27List()){const m=ftF27Members(v.id);
  out.push({id:ftF27bId(v.id),label:v.n+' (VCA) · Level',owner:m[0]||null,spec:FT27B.spec,get:()=>v.db,set:x=>{v.db=Math.max(-60,Math.min(6,+x||0));ftF27bLive(v)}})}}catch(e){}return out}}
/* renders: a member with no volume lane of its own plays fader x VCA lane (members with one read the VCA in mxPaPlan's own curve, edit marked task FT-F27b) */
function ftF27bPlan(oc,b0,NN){if(FT27.off||!S.vca||!S.vca.length)return 0;const A=S.pauto||{},sr=oc.sampleRate,L=oc.length,s0=secOf(b0),B=tau=>beatOf(s0+tau);let n=0;
  for(const t of S.tracks){if(!t.vca)continue;const v=ftF27Get(t.vca);if(!v||!ftF27bPts(v.id))continue;const own=A['t:'+t.id+':vol'];if(own&&own.length&&t.read!==false)continue;
    const x=NN.get(t.id)||NN.get(String(t.id));if(!x||!x.aud||!x.vol)continue;const fv=+t.vol||0;mxCurve(x.vol.gain,tau=>fv*ftF27G(t,B(tau)),sr,L);n++}
  return n}
{const _mp=mxPaPlan;mxPaPlan=function(oc,b0,NN){let n=_mp.apply(this,arguments)||0;try{n+=ftF27bPlan(oc,b0,NN)}catch(e){console.error('Fortuan 4:2:1 VCA automation (render)',e)}return n}}
/* the level a member really plays at, normalised on the fader scale (own lane, else the fader, times the VCA), clamped to the fader's top */
function ftF27bEff(t,b){const own=(S.pauto||{})['t:'+t.id+':vol'],base=own&&own.length?SPEC_VOL.v(envAt(own,b,SPEC_VOL.n(+t.vol||0))):(+t.vol||0);return Math.min(1,SPEC_VOL.n(base*ftF27G(t,b)))}
/* one lane of points that follows f(b) within tol (normalised) between the given breakpoints */
function ftF27bFit(f,bs,tol){bs=[...new Set(bs.map(b=>Math.max(0,+b||0)))].sort((a,z)=>a-z);if(!bs.length)bs=[0];const out=[{b:bs[0],v:f(bs[0])}];
  const seg=(a,va,z,vz,d)=>{const m=(a+z)/2,vm=f(m);if(d<7&&z-a>1/64&&Math.abs(vm-(va+vz)/2)>tol){seg(a,va,m,vm,d+1);seg(m,vm,z,vz,d+1)}else out.push({b:z,v:vz})};
  for(let i=1;i<bs.length;i++)seg(bs[i-1],out[out.length-1].v,bs[i],f(bs[i]),0);
  return out.map(q=>({b:Math.round(q.b*1e6)/1e6,v:Math.round(clamp(q.v,0,1)*1e6)/1e6}))}
function ftF27bBaked(t,v){const own=(S.pauto||{})['t:'+t.id+':vol']||[],P=ftF27bPts(v.id)||[];return ftF27bFit(b=>ftF27bEff(t,b),own.map(q=>q.b).concat(P.map(q=>q.b)),.0015)}
/* Merge: fold the VCA into its members' own faders or volume lanes, then remove it. Returns {tracks, lanes, clipped} or null */
function ftF27bMerge(vid){const v=ftF27Get(vid);if(!v)return null;const mem=ftF27Members(vid),P=ftF27bPts(vid);pushUndo();S.pauto=S.pauto||{};let lanes=0,clipped=0;
  for(const t of mem){const id='t:'+t.id+':vol',own=S.pauto[id];
    if(v.mute){t.mute=true}
    else if(P||(own&&own.length)){const pts=ftF27bBaked(t,v);if(pts.some(q=>q.v>=1-1e-6))clipped++;S.pauto[id]=pts;S.pautoL=S.pautoL||{};S.pautoL[id]=t.name+' · Volume';lanes++;
      t.lanes=t.lanes||[];if(!t.lanes.includes('p:'+id))t.lanes.push('p:'+id)}
    else{const g=t.vol*ftF27Lin(v),top=SPEC_VOL.v(1);if(g>top+1e-9)clipped++;t.vol=Math.min(top,g)}
    delete t.vca}
  for(const t of S.tracks)if(t.lanes)t.lanes=t.lanes.filter(k=>k!=='p:'+ftF27bId(vid));
  delete S.pauto[ftF27bId(vid)];if(S.pautoL)delete S.pautoL[ftF27bId(vid)];S.vca.splice(S.vca.indexOf(v),1);ftF27Sync(true);try{paintAll(document)}catch(e){}
  return{tracks:mem.length,lanes,clipped}}
/* show the VCA's lane under its first member (or the selected track when it is a member) */
function ftF27bShow(vid){const m=ftF27Members(vid);if(!m.length)return null;const t=m.find(q=>q.id===selT)||m[0],k='p:'+ftF27bId(vid);{const v=ftF27Get(vid);S.pautoL=S.pautoL||{};if(v)S.pautoL[ftF27bId(vid)]=v.n+' (VCA) · Level'}t.lanes=t.lanes||[];
  if(!t.lanes.includes(k)){t.lanes.push(k);dirty=true;try{renderHeaders()}catch(e){}changed(false)}return t}
/* 421Brain: the lanes say fader x VCA (no engine change needed) */
function ftF27bNode(t){try{if(typeof FTR33==='object'&&(t.fx||[]).some(f=>f&&f.type===FTR33.TYPE&&f.on!==false)){const pl=ftF33NbPlan(t);if(pl&&pl.fin)return pl.fin}}catch(e){}return String(t.id)}
function ftF27bNb(L){if(!S.vca||!S.vca.length||!Array.isArray(L))return L;const solo=S.tracks.some(t=>t.solo),M=65;
  const map=f=>{const r=[];for(let j=0;j<M;j++){let x=+f(j/(M-1));if(!isFinite(x))x=0;r.push(Math.round(x*1e6)/1e6)}return r},flat=P=>{const r=[];for(const q of P)r.push(+q.b||0,clamp(+q.v||0,0,1),+q.c||0);return r};
  for(const t of S.tracks){if(!t.vca)continue;const v=ftF27Get(t.vca);if(!v)continue;const nd=ftF27bNode(t),i=L.findIndex(o=>o&&o.k==='vol'&&o.n===nd),P=ftF27bPts(v.id);
    if(!P){if(i>=0){const g=ftF27Lin(v);if(g!==1)L[i].map=L[i].map.map(x=>Math.round(x*g*1e6)/1e6)}continue}
    if(!trkAudible(t,solo))continue;const fv=+t.vol||0;
    if(i<0)L.push({n:nd,k:'vol',map:map(n=>{if(v.mute)return 0;const db=nDb(n);return db<=-60?0:fv*Math.pow(10,db/20)}),pts:flat(P)});
    else{L[i].pts=flat(ftF27bBaked(t,v));L[i].map=map(SPEC_VOL.v)}}
  return L}
{const _na=nbAutoList;nbAutoList=function(){const L=_na.apply(this,arguments);try{return ftF27bNb(L)}catch(e){console.error('Fortuan 4:2:1 VCA automation (421Thalamus)',e);return L}}}
{const _as=nbAutoSync;nbAutoSync=function(force){try{if(S.vca&&S.vca.length||FT27B.nk){const k=JSON.stringify(S.vca||[])+S.tracks.map(t=>t.vca||'').join(',')+'|'+S.tracks.map(t=>t.vol).join(',');if(k!==FT27B.nk){FT27B.nk=k;force=true}}}catch(e){}return _as.call(this,force)}}
/* the grey line on a member's volume lane: what it really plays at */
function ftF27bGrey(g,w,top,vy,LI){const m=/^t:(.+):vol$/.exec(LI.id||'');if(!m)return;const t=S.tracks.find(q=>String(q.id)===m[1]);if(!t||!t.vca)return;const v=ftF27Get(t.vca);if(!v)return;
  if(!ftF27bPts(v.id)&&ftF27Lin(v)===1)return;
  if(!FT27B.col){try{FT27B.col=getComputedStyle(document.documentElement).getPropertyValue('--tm-mut').trim()||'#8d93a0'}catch(e){FT27B.col='#8d93a0'}}
  const step=3,b0=V.x;g.save();g.beginPath();g.rect(X0,top,w-X0,LH);g.clip();g.beginPath();
  for(let x=X0;x<=w+step;x+=step){const y=vy(ftF27bEff(t,b0+(x-X0)/V.ppb));if(x===X0)g.moveTo(x,y);else g.lineTo(x,y)}
  g.strokeStyle=FT27B.col;g.globalAlpha=.85;g.lineWidth=Math.max(1,(typeof lfAutoLine==='function'?lfAutoLine():1.5)*.75);g.setLineDash([4,3]);g.stroke();g.restore()}
{const _dl=paDrawLane;paDrawLane=function(g,w,top,vy,LI){const r=_dl.apply(this,arguments);try{ftF27bGrey(g,w,top,vy,LI)}catch(e){}return r}}
{const _ta=tmApply;tmApply=function(){FT27B.col=null;return _ta.apply(this,arguments)}}
/* the VCA window: Automate and Merge per VCA */
{const _pt=ftF27Paint;ftF27Paint=function(){const r=_pt.apply(this,arguments);try{const w=FT27.w;if(!w||w.hidden)return r;
  for(const row of w.querySelectorAll('.v[data-id]')){if(row.querySelector('.ft27b'))continue;const id=row.dataset.id,P=ftF27bPts(id),d=document.createElement('div');d.className='ft27b';
    d.innerHTML=`<button data-b="au" title="Show this VCA's level lane under its first member; draw points or record moves of the VCA">Automate</button><button data-b="mg" title="Fold this VCA's level, mute and automation into each member's own fader or volume lane, then remove the VCA (one undo step)">Merge into tracks</button><small>${P?P.length+' automation points':'Level not automated'}</small>`;
    row.appendChild(d)}}catch(e){console.error('Fortuan 4:2:1 VCA automation',e)}return r}}
{const _op=ftF27Open;ftF27Open=function(){const w=_op.apply(this,arguments);try{if(!document.getElementById('ftF27bCss')){const st=document.createElement('style');st.id='ftF27bCss';
    st.textContent='.ft27 .ft27b{display:flex;gap:6px;align-items:center}.ft27 .ft27b button{height:22px;padding:0 8px}.ft27 .ft27b small{margin-left:auto;color:var(--tm-mut,#8d93a0)}';document.head.appendChild(st)}
  if(w&&!w.dataset.ft27b){w.dataset.ft27b='1';w.addEventListener('click',e=>{const b=e.target.closest('[data-b]');if(!b)return;const r=b.closest('.v'),id=r&&r.dataset.id,v=id&&ftF27Get(id);if(!v)return;
    if(b.dataset.b==='au'){const t=ftF27bShow(id);toast(t?'The lane of '+v.n+' is under '+t.name+'. Draw points there, or arm and move the VCA while playing.':'Add a track to '+v.n+' first.')}
    else{const n=v.n,x=ftF27bMerge(id);if(x)toast('Merged '+n+' into '+x.tracks+' track'+(x.tracks===1?'':'s')+(x.clipped?'; '+x.clipped+' reached the top of the fader':'')+'. Undo brings the VCA back.')}})}
  ftF27Paint()}catch(e){console.error('Fortuan 4:2:1 VCA automation',e)}return w}}
try{for(const c of[['mixer.vca.automate','#ft27Win [data-b="au"]','VCA: show the level lane'],['mixer.vca.merge','#ft27Win [data-b="mg"]','VCA: merge into tracks']]){if(!XTCI.has(c[0])){CONTROLS.push(c);XTCI.set(c[0],c)}}}catch(e){}
Object.assign(FT_HOOKS.vca,{gain:ftF27G,open:ftF27Open,lane:ftF27bId,at:(vid,b)=>ftF27bLin(ftF27Get(vid),b),merge:ftF27bMerge,show:ftF27bShow,effective:ftF27bEff});
