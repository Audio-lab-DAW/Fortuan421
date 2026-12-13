/* task EVS (Ilja, 13 Dec 2026): select several clip envelopes at once and merge them into one.
   Rule: a right-drag box that STARTS outside every envelope (an empty part of an automation lane, a gap between envelopes) selects the whole envelopes it touches;
   a box that starts inside an envelope picks the dots inside, as before. Shift/Cmd-click on an envelope's name strip adds or removes it (also two envelopes of one clip).
   Right-click on one of several selected envelopes: Merge into one envelope, Bypass, Delete. The box shows a small "Envelopes" / "Dots" label while it is drawn.
   Event-only code: no loop, no timer, no canvas of its own (the label is two fillText calls in the existing box drawing while a box is up). UI.evsX=false = old behaviour. */
/* TL.ep (key 'clipId|lane' -> layer id) may now hold a Set of layer ids: several envelopes of one clip on one lane */
function evsOk(key,id){const v=TL.ep.get(key);return v==null||v===id||(v instanceof Set&&v.has(id))}
function evsAdd(key,id){const v=TL.ep.get(key);if(v==null||v===id){TL.ep.set(key,id);return}const s=v instanceof Set?v:new Set([v]);s.add(id);TL.ep.set(key,s)}
/* drops one layer from a key; true = nothing of that key is left selected */
function evsDrop(key,id){const v=TL.ep.get(key);if(v instanceof Set&&v.size>1&&v.has(id)){v.delete(id);if(v.size===1)TL.ep.set(key,[...v][0]);return false}return true}
function evsN(){let n=0;for(const key of TL.es){const v=TL.ep.get(key);n+=v instanceof Set?v.size:1}return n}
/* the visible pieces of every selected envelope: [{t,k,c,L,p}] */
function evsSel(){const out=[];if(!TL.es.size)return out;for(const t of S.tracks){const ks=new Set();for(const c of t.clips||[])if(c.envL)for(const k in c.envL)if(TL.es.has(c.id+'|'+k))ks.add(k);
  for(const k of ks){tlFresh(t,k);for(const p of tlLaneP(t,k)){const key=p.c.id+'|'+k;if(p.pts.length&&TL.es.has(key)&&evsOk(key,p.L.id))out.push({t,k,c:p.c,L:p.L,p})}}}return out}
/* the start of the box decides: 'env' (outside every envelope of an automation lane), 'dots' (inside one), '' (not on a clip-envelope lane: the old rules) */
function evsMode(R){if(!(R.b0>=-1e9)||!(R.yc0>=-1e9))return'';const ax=X0+(R.b0-V.x)*V.ppb,ay=AY+R.yc0-V.y,LA=laneAt(ax,ay);if(!LA||typeof LA.k!=='string')return'';const k=LA.k;if(k==='+'||k.startsWith('tk:'))return'';
  if(k.startsWith('e:'))return'dots';if(k.startsWith('p:'))return'';tlFresh(LA.t,k);for(const p of tlLaneP(LA.t,k))if(p.pts.length&&R.b0>=p.as-1e-6&&R.b0<=p.ae+1e-6)return'dots';return'env'}
function evsCopyEp(m){return new Map([...m].map(([k,v])=>[k,v instanceof Set?new Set(v):v]))}
function evsBox(R){const r=R.rect;if(R.evb===undefined)R.evb=R.sh?{es:new Set(TL.es),ep:evsCopyEp(TL.ep)}:null;
  const es=R.evb?new Set(R.evb.es):new Set(),ep=R.evb?evsCopyEp(R.evb.ep):new Map(),lanes=[];
  S.tracks.forEach((t,i)=>{if(HIDT.has(t)||!t.lanes)return;t.lanes.forEach((k0,j)=>{if(k0==='+'||k0.startsWith('tk:'))return;const top=AY+TRY[i]+lgzTh(i)+j*LH-V.y;if(top>r.y1||top+LH<r.y0)return;
    const k=k0.startsWith('p:')?'e:'+k0.slice(2):k0;if(!(t.clips||[]).some(c=>c.envL&&c.envL[k]))return;lanes.push([k,t]);tlFresh(t,k);
    for(const p of tlLaneP(t,k)){if(!p.pts.length)continue;const x0=X0+(p.as-V.x)*V.ppb,x1=X0+(p.ae-V.x)*V.ppb;if(x1<r.x0||x0>r.x1)continue;const key=p.c.id+'|'+k;
      if(!es.has(key)){es.add(key);ep.set(key,p.L.id)}else{const v=ep.get(key);if(v==null||v===p.L.id)continue;const s=v instanceof Set?v:new Set([v]);s.add(p.L.id);ep.set(key,s)}}})});
  const sig=(a,m)=>[...a].sort().map(k=>{const v=m.get(k);return k+':'+(v instanceof Set?[...v].sort().join(','):v)}).join(';');
  if(sig(es,ep)===sig(TL.es,TL.ep)&&!TL.sel.size&&!PSEL.set.size)return;
  TL.es=es;TL.ep=ep;TL.sel=new Set();PSEL.set=new Set();PSEL.ids=null;for(const[k,t]of lanes)try{uvATouch(k,t)}catch(er){}dirty=true;
  if(es.size)toastOnce('evsBox','A box that starts outside the envelopes selects whole envelopes. Start it inside an envelope to pick its dots. Right-click a selected envelope to merge them.')}
{const _m=uvAMarq;uvAMarq=function(R){if(!R||!R.rect||UI.evsX===false)return _m.apply(this,arguments);if(R.evm===undefined)R.evm=evsMode(R);if(R.evm!=='env')return _m.apply(this,arguments);evsBox(R)}}
{const _d=akDraw;akDraw=function(g,w,h){_d.apply(this,arguments);const R=RS;if(!R||R.fake||!R.moved||R.alt||!R.rect||!R.evm||UI.evsX===false)return;const r=R.rect;if(r.x1-r.x0<46||r.y1-r.y0<14)return;
  g.save();g.font='600 10px Inter,system-ui,sans-serif';g.textBaseline='top';const s=R.evm==='env'?'Envelopes':'Dots',tw=g.measureText(s).width;g.fillStyle='rgba(20,28,48,.85)';g.fillRect(r.x0+3,r.y0+3,tw+8,13);g.fillStyle='rgba(190,215,255,.98)';g.fillText(s,r.x0+7,r.y0+4.5);g.restore()}}
/* one envelope's piece, cut to [a,z], as absolute dots (a looped knob envelope is written out repeat by repeat) */
function evsPiece(p,k,a,z){const E=1e-6,def=ENVDEF[k]??.5,lo=Math.max(p.as,a),hi=Math.min(p.ae,z),rel=p.pts.map(q=>Object.assign({},q,{b:q.b-p.s})),Lp=MLE(k)&&p.c.envLoop&&+p.c.envLoop[k],len=p.ae-p.as,L=Lp>0?Math.min(Lp,len):len,out=[];
  const edge=(b,o)=>{let pr=null;for(const q of rel){if(q.b<b-o-E)pr=q;else break}const d={b,v:envAt(rel,b-o,def)};if(pr&&!pr.s&&pr.c)d.c=pr.c;return d};
  for(let r=Math.max(0,Math.floor((lo-p.as)/L+1e-9));p.as+r*L<hi-E;r++){const o=p.as+r*L,l=Math.max(o,lo),h=Math.min(o+L,hi),seg=[];
    for(const q of rel){const bb=o+q.b;if(bb>=l-E&&bb<=h+E){const n=Object.assign({},q,{b:Math.min(h,Math.max(l,bb))});delete n.x;seg.push(n)}}
    if(!seg.length||seg[0].b>l+E)seg.unshift(edge(l,o));if(seg[seg.length-1].b<h-E){const d=edge(h,o);delete d.c;seg.push(d)}out.push(...seg)}
  return{lo,hi,pts:out}}
/* merge the selected envelopes of each lane into ONE envelope from the first to the last: what plays there now is written into it, so the sound stays the same
   (gaps between them become the default value, as they play now); the new envelope is on top; the merged ones are removed; one undo step */
function evsMerge(){const sel=evsSel(),G=new Map();for(const s of sel){const g=s.t.id+'|'+s.k;if(!G.has(g))G.set(g,{t:s.t,k:s.k,L:new Map()});G.get(g).L.set(s.L,s.c)}
  const todo=[...G.values()].filter(g=>g.L.size>1);if(!todo.length){toast('Select two or more envelopes on the same lane to merge them.');return 0}
  if(sel.some(s=>s.c.envOff&&s.c.envOff[s.k])){toast('Turn Bypass off on the selected envelopes first: a bypassed envelope cannot be merged without changing the sound.');return 0}
  const plan=[];for(const g of todo){const{t,k}=g,own=[...g.L].sort((x,y)=>(x[1].start+tlLW(x[1],x[0]).s)-(y[1].start+tlLW(y[1],y[0]).s));let a=1e18,z=-1e18;
    for(const[L,c]of own){const W=tlLW(c,L);a=Math.min(a,c.start+W.s);z=Math.max(z,c.start+W.e)}
    const lp=c=>MLE(k)&&c.envLoop&&+c.envLoop[k]>0,host=(own.find(([,c])=>!lp(c))||own.find(([,c])=>(c.envL[k]||[]).every(L=>g.L.has(L)))||[])[1];
    if(!host){toast('These envelopes loop inside clips that keep other envelopes: give one of them Loop = Clip first.');continue}plan.push({t,k,g,a,z,host})}
  if(!plan.length)return 0;pushUndo();const es=new Set(),ep=new Map();let n=0;
  for(const{t,k,g,a,z,host}of plan){tlFresh(t,k);const def=ENVDEF[k]??.5,P=tlLaneP(t,k).filter(p=>p.pts.length&&p.ae>a+1e-6&&p.as<z-1e-6&&!(p.c.envOff&&p.c.envOff[k])).sort((x,y)=>x.as-y.as);if(!P.length)continue;
    const parts=P.map(p=>evsPiece(p,k,a,z)).filter(q=>q.pts.length&&q.hi>q.lo+1e-6),pts=[];
    parts.forEach((q,i)=>{const pv=parts[i-1];if(pv&&q.lo-pv.hi>3e-4){pts.push({b:pv.hi+1e-4,v:def},{b:q.lo-1e-4,v:def})}pts.push(...q.pts)});
    /* two dots at one moment (a cut or a loop seam): the first moves back a hair so the jump stays a jump */
    for(let i=1;i<pts.length;i++){const p0=pts[i-1],p1=pts[i];if(Math.abs(p1.b-p0.b)<1e-5){if(Math.abs(p1.v-p0.v)<1e-9&&!p1.s&&!p1.c){pts.splice(i,1);i--}else p0.b=Math.max(p1.b-1e-4,i>1?pts[i-2].b+1e-6:p1.b-1e-4)}}
    const A=parts[0].lo,Z=parts[parts.length-1].hi,L={id:tlLid(),z:tlTopZ(),pts:pts.map(q=>Object.assign(q,{b:q.b-host.start}))};
    for(const[Ls,c]of g.L){const LL=c.envL[k].filter(q=>q!==Ls);if(LL.length)c.envL[k]=LL;else delete c.envL[k];tlDirty(c,k)}
    tlSetW(host,L,A-host.start,Z-host.start);((host.envL=host.envL||{})[k]=host.envL[k]||[]).push(L);if(MLE(k)&&host.envLoop&&host.envLoop[k]&&host.envL[k].length===1)delete host.envLoop[k];
    tlDirty(host,k);const key=host.id+'|'+k;es.add(key);ep.set(key,L.id);n+=g.L.size;try{uvATouch(k,t)}catch(e){}}
  tlNormAll();TL.es=es;TL.ep=ep;TL.sel=new Set();for(const{k}of plan)try{tlEdSync(k)}catch(e){}changed(false);dirty=true;toast(n+' envelopes merged into '+(es.size>1?es.size+' envelopes (one per lane)':'one')+'.');return n}
function evsDelete(){const sel=evsSel();if(!sel.length)return;pushUndo();const done=new Set();for(const s of sel){if(done.has(s.L))continue;done.add(s.L);const c=s.c,k=s.k;if(!c.envL||!c.envL[k])continue;const LL=c.envL[k].filter(q=>q!==s.L);if(LL.length)c.envL[k]=LL;else delete c.envL[k];tlDirty(c,k);try{uvATouch(k,s.t)}catch(e){}}
  TL.es=new Set();TL.ep=new Map();tlNormAll();changed(false);dirty=true}
function evsBypass(){const sel=evsSel(),cs=new Map();for(const s of sel)cs.set(s.c.id+'|'+s.k,s);const all=[...cs.values()].every(s=>s.c.envOff&&s.c.envOff[s.k]);pushUndo();
  for(const s of cs.values()){s.c.envOff=s.c.envOff||{};if(all)delete s.c.envOff[s.k];else s.c.envOff[s.k]=true;try{uvATouch(s.k,s.t)}catch(e){}}changed(false);dirty=true;return all}
function evsMenu(cx,cy){const sel=evsSel(),Ls=new Set(sel.map(s=>s.L)),ks=new Set(sel.map(s=>s.k)),nm=ks.size===1?(ENVNAME[[...ks][0]]||[...ks][0]):'several lanes',
    byLane=new Map();for(const s of sel){const g=s.t.id+'|'+s.k;if(!byLane.has(g))byLane.set(g,new Set());byLane.get(g).add(s.L)}const canM=[...byLane.values()].some(v=>v.size>1),
    off=sel.length&&sel.every(s=>s.c.envOff&&s.c.envOff[s.k]);
  openMenu(cx,cy,[{head:Ls.size+' envelopes · '+nm},
    {label:'Merge into one envelope',sub:canM?'One envelope from the first to the last, every dot in place: it sounds the same.':'Select two or more envelopes on the same lane.',dis:!canM,act:()=>evsMerge()},
    {label:'Bypass',crow:off?'mute':'spk',crowL:'Bypass',on:off,act:()=>evsBypass()},
    {label:'Delete',danger:1,crow:'del',crowL:'Delete',act:()=>evsDelete()}])}
/* called by the envelope right-click (task EVM) before it narrows the selection: several selected and this one among them = the menu for all of them */
function evsCtx(e,E){if(UI.evsX===false)return false;const key=E.c.id+'|'+E.k;if(!TL.es.has(key)||!evsOk(key,E.L.id)||evsN()<2)return false;
  e.preventDefault();e.stopImmediatePropagation();TL.sel=new Set();dirty=true;evsMenu(e.clientX,e.clientY);return true}
