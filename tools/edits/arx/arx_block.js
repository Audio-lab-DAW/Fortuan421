/* ===== task ARX (Ilja 13 Dec 2026): the ✕ on an automation lane removes the automation, it no longer only hides the lane =====
   Before: ✕ took the lane out of t.lanes, but S.pauto / the clip envelopes stayed, so the Map strip still drew them and both engines kept playing them.
   Now ✕ on a lane with dots asks first (the delete-track pop-up, placed next to the lane): Remove deletes the automation (parameter dots in S.pauto,
   their label and on/off state, and every clip envelope layer of that lane: for a parameter lane the 'e:<id>' envelopes on any clip), so the Map
   strip, the web engine (paApply reads S.pauto) and 421Thalamus (nbAutoList is rebuilt from S.pauto, clip envelopes via changed(true)) lose it.
   Archive does the same but keeps the automation in S.arch (kind 'auto'), listed under Automation in the clip dock's Archive; Bring back puts it
   on the same track and lane (what the lane has by then is archived first, so nothing is lost). One undo step each. An empty lane closes at once.
   Take lanes (tk:) keep their plain Hide. CPU: runs only on a click; no loop, timer, canvas or observer. */
const ARX_TRASH='<svg viewBox="0 0 24 24" width="26" height="26" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"><path d="M4 7h16M10 11v6M14 11v6M6 7l1 13h10l1-13M9 7V4h6v3"/></svg>';
const ARX_F=['envL','env','envOff','envLoop'];
/* the lane's own name, without the track name in front ("Audio 1 · Volume" -> "Volume") */
function arxName(t,k){let n='Automation';try{n=laneInfo(k).name||n}catch(e){}n=String(n);if(t&&n.startsWith(t.name+' · '))n=n.slice(t.name.length+3);return n}
/* what lane k of track t holds: parameter dots and clip envelope layers (a parameter lane's envelopes are 'e:<id>' on any clip) */
function arxStuff(t,k){const isP=k.startsWith('p:'),id=isP?k.slice(2):null,ek=isP?'e:'+id:k,pts=isP?(((S.pauto||{})[id])||[]).length:0;let env=0,clips=0;
  for(const x of isP?S.tracks:[t])for(const c of x.clips||[]){const L=c.envL&&c.envL[ek],E=c.env&&c.env[ek],n=(L&&L.length)||(E&&E.length?1:0);if(n){env+=n;clips++}}
  return{isP,id,ek,pts,env,clips,any:pts>0||env>0}}
/* takes the lane's automation out of the song and returns it (for the archive) */
function arxTake(t,k){const s=arxStuff(t,k),o={pts:null,lab:null,off:0,cl:[]};
  if(s.isP){const id=s.id;if(S.pauto&&id in S.pauto){if(S.pauto[id]&&S.pauto[id].length)o.pts=S.pauto[id];delete S.pauto[id]}
    if(S.pautoL&&S.pautoL[id]!=null){o.lab=S.pautoL[id];delete S.pautoL[id]}if(aqoOff(id))o.off=1;aqoSet(id,false);try{AQO.tst.delete(id)}catch(e){}
    try{if(PSEL.id===id){PSEL.set=new Set();PSEL.ids=null}}catch(e){}}
  for(const x of s.isP?S.tracks:[t])for(const c of x.clips||[]){let r=null;for(const f of ARX_F){if(c[f]&&typeof c[f]==='object'&&s.ek in c[f]){(r||(r={tid:x.id,cid:c.id}))[f]=c[f][s.ek];delete c[f][s.ek]}}
    if(r){o.cl.push(r);try{tlDirty(c,s.ek)}catch(e){}}}
  return o}
function arxCount(s){const P=[];if(s.pts)P.push(s.pts+' point'+(s.pts===1?'':'s'));if(s.env)P.push(s.env+' clip envelope'+(s.env===1?'':'s'));return P.join(' and ')}
function arxDone(t,k){t.lanes=(t.lanes||[]).filter(q=>q!==k);try{tlNormAll()}catch(e){}dirty=true;renderHeaders();changed(true)}
/* the ✕ on a lane header */
async function arxX(t,k,el){if(!t||!k)return;
  if(/^tk:/.test(k)){t.lanes=t.lanes.filter(q=>q!==k);renderHeaders();changed(false);return}
  const s=arxStuff(t,k);
  if(!s.any){/* nothing drawn: the lane just closes (and an empty parameter entry goes with it) */if(s.isP&&S.pauto&&S.pauto[s.id]&&!S.pauto[s.id].length)delete S.pauto[s.id];t.lanes=t.lanes.filter(q=>q!==k);renderHeaders();changed(false);return}
  const nm=arxName(t,k),near=el&&el.isConnected&&el.offsetWidth?el:null;
  const r=await askChoice('Remove this automation?',`“${nm}” on “${t.name}” has ${arxCount(s)}. Remove deletes them, so ${nm} is no longer automated; only Undo (⌘Z) brings them back. Archive takes them out of the song too but keeps them in the clip dock's Archive, to bring back later.`,
    [{label:'Cancel',v:null},{label:'Archive',v:2},{label:'Remove',v:1,cls:'dng pri'}],ARX_TRASH,{near});
  if(!r||!S.tracks.includes(t))return;arxRemove(t,k,r===2)}
function arxRemove(t,k,keep){const s=arxStuff(t,k),nm=arxName(t,k);try{smPre()}catch(e){}pushUndo();const o=arxTake(t,k);
  if(keep)arvList().push({id:'arx'+rid(),kind:'auto',at:Date.now(),tid:t.id,tname:t.name,k,name:nm,col:(()=>{try{return dsAutoCol(k)}catch(e){return null}})(),pts:o.pts,lab:o.lab,off:o.off,cl:o.cl,np:s.pts,ne:s.env});
  arxDone(t,k);toast(keep?'“'+nm+'” on “'+t.name+'” archived. Bring it back from Archive in the clip dock.':'“'+nm+'” automation removed from “'+t.name+'”. ⌘Z brings it back.');return true}
/* Bring back: same track, same lane. Whatever the lane holds by then is archived first. */
function arxBack(e,noUndo){const A=arvList(),i=A.indexOf(e);if(i<0)return false;const t=S.tracks.find(x=>x.id===e.tid);
  if(!t){toast('“'+(e.tname||'Its track')+'” is not in the song now. Bring the track back first, then its automation.');return false}
  try{smPre()}catch(x){}if(!noUndo)pushUndo();const k=e.k,s=arxStuff(t,k);let swapped=false;
  if(s.any){const o=arxTake(t,k);A.push({id:'arx'+rid(),kind:'auto',at:Date.now(),tid:t.id,tname:t.name,k,name:arxName(t,k),col:e.col,pts:o.pts,lab:o.lab,off:o.off,cl:o.cl,np:s.pts,ne:s.env});swapped=true}
  A.splice(A.indexOf(e),1);let miss=0;
  if(k.startsWith('p:')){const id=k.slice(2);if(e.pts){S.pauto=S.pauto||{};S.pauto[id]=e.pts}if(e.lab!=null){S.pautoL=S.pautoL||{};S.pautoL[id]=e.lab}if(e.off)aqoSet(id,true)}
  const ek=k.startsWith('p:')?'e:'+k.slice(2):k;
  for(const r of e.cl||[]){const x=S.tracks.find(q=>q.id===r.tid),c=x&&(x.clips||[]).find(q=>q.id===r.cid);if(!c){miss++;continue}for(const f of ARX_F)if(f in r){c[f]=c[f]||{};c[f][ek]=r[f]}try{tlDirty(c,ek)}catch(x2){}}
  t.lanes=(t.lanes||[]).filter(q=>q!=='+');if(!t.lanes.includes(k))t.lanes.push(k);
  if(!noUndo){try{tlNormAll()}catch(x){}dirty=true;renderHeaders();changed(true);toast('“'+e.name+'” is back on “'+t.name+'”.'+(miss?' '+miss+' envelope'+(miss>1?'s were':' was')+' on clips that are gone.':'')+(swapped?' What the lane had is in the Archive now.':''))}
  return true}
function arxForget(e){const A=arvList(),i=A.indexOf(e);if(i<0)return;pushUndo();A.splice(i,1);changed(false);toast('Archived “'+e.name+'” deleted. Press ⌘Z to undo.')}
/* the Archive list: tracks first, then automation */
arvMenu=function(cx,cy){const A=arvList(),TR=A.filter(e=>e.kind!=='auto'),AU=A.filter(e=>e.kind==='auto');const items=[{head:'Archive'+(A.length?' · '+A.length:'')}];
  if(!A.length)items.push({label:'Nothing archived yet',sub:'Archive a track from its delete pop-up or right-click menu, or a lane\'s automation from its ✕: it leaves the song and waits here, silent',dis:true,act:()=>{}});
  if(TR.length&&AU.length)items.push({head:'Tracks'});
  for(const e of TR.slice().reverse()){const t=e.tracks[0],nc=e.tracks.reduce((s,x)=>s+((x.clips&&x.clips.length)||0),0),nf=e.tracks.reduce((s,x)=>s+((x.fx&&x.fx.length)||0),0);
    const sub=arvKind(t)+(e.tracks.length>1?' + '+(e.tracks.length-1)+' tracks':'')+' · '+nc+' clip'+(nc===1?'':'s')+(nf?' · '+nf+' device'+(nf===1?'':'s'):'')+' · archived '+arvWhen(e.at);
    items.push({label:t.name,sub,dot:t.color,kids:[{label:'Bring back',sub:'Back where it was, with its clips, devices and automation',act:()=>arvRestore(e)},{label:'Delete for good',danger:1,sub:'Undo can still bring it back',act:()=>arvForget(e)}]})}
  if(AU.length){items.push({head:'Automation'});
    for(const e of AU.slice().reverse()){const there=S.tracks.some(x=>x.id===e.tid),n=arxCount({pts:e.np|0,env:e.ne|0})||'empty';
      items.push({label:e.name,sub:'on “'+e.tname+'” · '+n+' · archived '+arvWhen(e.at),dot:e.col||'#9aa0aa',kids:[{label:'Bring back',dis:!there,sub:there?'Onto its lane on “'+e.tname+'” again':'Its track is not in the song: bring the track back first',act:()=>arxBack(e)},{label:'Delete for good',danger:1,sub:'Undo can still bring it back',act:()=>arxForget(e)}]})}}
  if(A.length>1)items.push('-',{label:'Bring all back',act:()=>arxAllBack()});openMenu(cx,cy,items)};
function arxAllBack(){const A=arvList().slice();if(!A.length)return;pushUndo();let n=0;for(const e of A.filter(x=>x.kind!=='auto').reverse())if(arvRestore(e,true))n++;
  for(const e of A.filter(x=>x.kind==='auto').reverse()){const t=S.tracks.find(x=>x.id===e.tid);if(t&&arxBack(e,true))n++}try{tlNormAll()}catch(e){}changed(true);toast(n+' archived item'+(n===1?' is':'s are')+' back.')}
window.ARX_HOOKS={x:arxX,remove:arxRemove,back:arxBack,stuff:arxStuff};
/* ===== end task ARX ===== */
