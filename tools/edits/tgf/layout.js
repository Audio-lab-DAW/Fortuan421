/* task TGF: rows of a group that is folding or unfolding shrink or grow (k), rows that make room while a track is dragged glide (offset) */
var TG=null,TGKV=new Map(),TGO=new Map();
function layoutRows(){LH=uvLaneH();let y=0;HIDT=new WeakSet();const G=TG;if(G&&G.s!==S){G.s=S;G.hv.clear();G.f.clear();G.m.clear();G.p.clear()}TGKV.clear();TGO.clear();
  for(const t of S.tracks)if(grpAnc(t).some(g=>g.fold))HIDT.add(t);
  if(G){let st=false;for(const t of S.tracks){const hd=HIDT.has(t),pv=G.hv.get(t.id);if(pv!==undefined&&pv!==hd){const a=G.f.get(t.id),now=performance.now(),k0=a?tgKAt(a,now):(pv?0:1);G.f.set(t.id,{k0,k1:hd?0:1,t0:now});st=true}G.hv.set(t.id,hd)}if(st)tgRun()}
  const an=G&&(G.f.size||G.m.size||G.p.size);if(an)G.now=performance.now();
  TRY=S.tracks.map(t=>{const hh=V.th+((t.lanes&&t.lanes.length)||0)*LH;let r=y;if(an){const k=tgK(t);if(k!=null){HIDT.add(t);TGKV.set(t,k);y+=hh*k;return r}const o=tgOff(t);if(o){TGO.set(t,o);r+=o}}if(!HIDT.has(t))y+=hh;return r});TOTH=y}
