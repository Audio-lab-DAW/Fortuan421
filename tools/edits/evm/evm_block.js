/* task EVM (Ilja, 13 Dec 2026): a right-click on a clip envelope (the block, not a dot, not the line between two dots) opens a menu about THAT envelope only:
   Bypass, Duplicate, Delete, Open in the Automation editor, Simplify, Reverse, Flip upside down, Reset to flat. A dot still deletes on right-click and the line still
   offers the segment shape menu. Event-only code: no loop, no timer, no drawing. */
function evmAt(x,y){if(x<X0)return null;const LA=laneAt(x,y);if(!LA||LA.k==='+'||LA.k.startsWith('tk:')||LA.k.startsWith('p:'))return null;
  const k=LA.k,b=V.x+(x-X0)/V.ppb;tlFresh(LA.t,k);let p=null;for(const q of tlLaneP(LA.t,k))if(q.pts.length&&b>=q.as-1e-6&&b<=q.ae+1e-6){p=q;break}
  return p?{t:LA.t,k,c:p.c,L:p.L,b}:null}
function evmEdit(E,f){pushUndo();f();tlDirty(E.c,E.k);tlNormAll();try{uvATouch(E.k,E.t)}catch(e){}changed(false);dirty=true}
function evmWin(E,fn){const W=tlLW(E.c,E.L);return fn(W)}
function evmRev(E){evmWin(E,W=>evmEdit(E,()=>{const e=1e-6,L=E.L,all=L.pts,P=all.filter(q=>q.b>=W.s-e&&q.b<=W.e+e),n=P.length,out=[];
  for(let j=0;j<n;j++){const o=P[n-1-j],q={b:W.s+W.e-o.b,v:o.v},sg=P[n-2-j];if(sg){if(sg.s)q.s=sg.s;if(sg.c)q.c=-sg.c}out.push(q)}
  L.pts=[...all.filter(q=>q.b<W.s-e),...out,...all.filter(q=>q.b>W.e+e)]}))}
function evmFlip(E){evmEdit(E,()=>{for(const q of E.L.pts)q.v=1-q.v})}
function evmFlat(E){evmWin(E,W=>evmEdit(E,()=>{const e=1e-6,L=E.L,v=ENVDEF[E.k]??.5;L.pts=[...L.pts.filter(q=>q.b<W.s-e),{b:W.s,v},{b:W.e,v},...L.pts.filter(q=>q.b>W.e+e)]}))}
function evmSimp(E){evmWin(E,W=>{let r=null;evmEdit(E,()=>{r=asmLane(null,W.s,W.e,.01,E.L.pts)});toast(r&&r.n1<r.n0?'Simplified: '+r.n0+' dots became '+r.n1+'.':'Nothing to simplify: the dots are already needed.')})}
function evmDup(E){evmWin(E,W=>{const c=E.c,w=W.e-W.s,e=1e-6;if(W.e+w>c.len+e){toast('No room after this envelope in its clip. Make the clip longer or the envelope shorter.');return}
  const def=ENVDEF[E.k]??.5,P=E.L.pts.filter(q=>q.b>=W.s-e&&q.b<=W.e+e).map(q=>Object.assign({},q));if(!P.length||P[0].b>W.s+e)P.unshift({b:W.s,v:envAt(E.L.pts,W.s,def)});if(P[P.length-1].b<W.e-e)P.push({b:W.e,v:envAt(E.L.pts,W.e,def)});
  const L2={id:tlLid(),z:tlTopZ(),pts:P.map(q=>Object.assign(q,{b:q.b+w}))};
  evmEdit(E,()=>{tlSetW(c,L2,W.s+w,W.e+w);c.envL[E.k].push(L2)});const key=c.id+'|'+E.k;TL.es=new Set([key]);TL.ep.set(key,L2.id)})}
function evmDel(E){evmEdit(E,()=>{const LL=E.c.envL[E.k].filter(q=>q!==E.L);if(LL.length)E.c.envL[E.k]=LL;else delete E.c.envL[E.k];TL.es=new Set()})}
function evmMenu(cx,cy,E){const off=!!(E.c.envOff&&E.c.envOff[E.k]),nm=ENVNAME[E.k]||E.k,n=E.L.pts.length;
  openMenu(cx,cy,[{head:'Envelope · '+nm},
    {label:'Bypass',crow:off?'mute':'spk',crowL:'Bypass',on:off,act:()=>{pushUndo();E.c.envOff=E.c.envOff||{};if(off)delete E.c.envOff[E.k];else E.c.envOff[E.k]=true;try{uvATouch(E.k,E.t)}catch(e){}changed(false);dirty=true}},
    {label:'Duplicate',crow:'dup',crowL:'Duplicate',act:()=>evmDup(E)},
    {label:'Delete',danger:1,crow:'del',crowL:'Delete',act:()=>evmDel(E)},
    {label:'Open in Automation editor',sub:'Shape it with the generator, scale, offset and ramp tools.',act:()=>asmMake(E.t,null,E.c,E.k,cx,cy)},
    {label:'Simplify',sub:'Fewer dots, same shape ('+n+' now).',dis:n<3,act:()=>evmSimp(E)},
    '-',{label:'Reverse',sub:'Play this envelope backwards.',act:()=>evmRev(E)},
    {label:'Flip upside down',act:()=>evmFlip(E)},
    {label:'Reset to flat',sub:'Back to a straight line at the default value.',act:()=>evmFlat(E)}])}
addEventListener('contextmenu',e=>{if(e.target!==arr||(RS&&!RS.fake)||performance.now()-RSEND<450)return;const{x,y}=arrPt(e);const E=evmAt(x,y);if(!E)return;if(tlDotAt(x,y)||tlSegAt(x,y))return;if(typeof evsCtx==='function'&&evsCtx(e,E))return;
  e.preventDefault();e.stopImmediatePropagation();const key=E.c.id+'|'+E.k;TL.es=new Set([key]);TL.ep.set(key,E.L.id);TL.sel=new Set();dirty=true;evmMenu(e.clientX,e.clientY,E)},true);
