/* ===== task ARV (Ilja 13 Dec 2026): archive tracks instead of deleting them =====
   The delete-track pop-up, the track's right-click menu and the instrument's delete get "Archive": the track leaves S.tracks (so neither the web
   engine nor 421Thalamus sees it: both only read S.tracks) and waits in S.arch with its clips, devices, lanes, automation (S.pauto/S.pautoL),
   docked loops (S.ses.sl) and the sends other tracks had to it. A group takes its members along. S.arch is part of S, so it is saved with the
   project (packProject walks it for audio) and every archive / bring back is one undo step. The Archive button sits in the clip dock (top left), on the
   dock's own row right before the song start, with a count; it opens the archive list (a normal menu: each track = bring back or delete for good).
   CPU: drawn inside the arrangement redraw (one icon + badge), no loop, timer, canvas, observer or DOM of its own. Off: UI.arvBtn=false hides the button. */
const ARV={btn:null};
function arvList(){return Array.isArray(S.arch)?S.arch:(S.arch=[])}
function arvKids(t,out){out=out||[];if(out.includes(t))return out;out.push(t);if(t.kind==='group')for(const m of S.tracks)if(m.grp===t.id)arvKids(m,out);return out}
function arvKind(t){return{audio:'Audio',inst:'Instrument',group:'Group',return:'Return'}[t.kind]||'Track'}
function arvArchive(t){if(!t||!S.tracks.includes(t)||t.kind==='master')return false;try{smPre()}catch(e){}
  const L=arvKids(t),ids=new Set(L.map(x=>x.id));for(const x of L){try{ftF8bStopT(x.id)}catch(e){}}
  pushUndo();const e={id:'arv'+rid(),at:Date.now(),idx:S.tracks.indexOf(t),tracks:L,pauto:{},pautoL:{},ses:{},sends:{}};
  for(const id of ids){if(S.pauto&&S.pauto[id]){e.pauto[id]=S.pauto[id];delete S.pauto[id]}if(S.pautoL&&S.pautoL[id]!=null){e.pautoL[id]=S.pautoL[id];delete S.pautoL[id]}
    if(S.ses&&S.ses.sl&&S.ses.sl[id]){e.ses[id]=S.ses.sl[id];delete S.ses.sl[id]}}
  for(const m of S.tracks)if(!ids.has(m.id)&&m.sends)for(const id of ids)if(id in m.sends){(e.sends[m.id]||(e.sends[m.id]={}))[id]=m.sends[id];delete m.sends[id]}
  S.tracks=S.tracks.filter(x=>!ids.has(x.id));arvList().push(e);
  if(PR.tid&&ids.has(PR.tid))closePR();if(ids.has(selT))selT=S.tracks[0]?S.tracks[0].id:null;try{for(const id of ids)TSEL.delete(id)}catch(x){}
  changed(true);toast('“'+t.name+'” archived'+(L.length>1?' with '+(L.length-1)+' track'+(L.length>2?'s':''):'')+'. Bring it back from Archive in the clip dock.');return true}
function arvRestore(e,noUndo){const A=arvList(),i=A.indexOf(e);if(i<0)return false;try{smPre()}catch(x){}if(!noUndo)pushUndo();A.splice(i,1);
  const have=new Set(S.tracks.map(x=>x.id)),mine=new Set(e.tracks.map(x=>x.id));
  for(const t of e.tracks){if(have.has(t.id))t.id=rid();if(t.grp&&!have.has(t.grp)&&!mine.has(t.grp))delete t.grp}
  S.tracks.splice(clamp(e.idx|0,0,S.tracks.length),0,...e.tracks);
  for(const id in e.pauto){S.pauto=S.pauto||{};S.pauto[id]=e.pauto[id]}for(const id in e.pautoL){S.pautoL=S.pautoL||{};S.pautoL[id]=e.pautoL[id]}
  for(const id in e.ses){S.ses=S.ses||{};S.ses.sl=S.ses.sl||{};S.ses.sl[id]=e.ses[id]}
  for(const mid in e.sends){const m=S.tracks.find(x=>x.id===mid);if(m){m.sends=m.sends||{};Object.assign(m.sends,e.sends[mid])}}
  selT=e.tracks[0].id;if(!noUndo){changed(true);toast('“'+e.tracks[0].name+'” is back.')}return true}
function arvRestoreAll(){const A=arvList().slice();if(!A.length)return;pushUndo();for(const e of A.reverse())arvRestore(e,true);changed(true);toast(A.length+' archived track'+(A.length>1?'s are':' is')+' back.')}
function arvForget(e){const A=arvList(),i=A.indexOf(e);if(i<0)return;pushUndo();A.splice(i,1);changed(false);toast('“'+e.tracks[0].name+'” deleted. Press ⌘Z to undo.')}
function arvWhen(ms){const d=new Date(ms),n=new Date(),hm=String(d.getHours()).padStart(2,'0')+':'+String(d.getMinutes()).padStart(2,'0');return d.toDateString()===n.toDateString()?hm:d.toLocaleDateString(undefined,{day:'numeric',month:'short'})+' '+hm}
function arvMenu(cx,cy){const A=arvList();const items=[{head:'Archived tracks'+(A.length?' · '+A.length:'')}];
  if(!A.length)items.push({label:'Nothing archived yet',sub:'Archive a track from its delete pop-up or right-click menu: it leaves the song and waits here, silent',dis:true,act:()=>{}});
  for(const e of A.slice().reverse()){const t=e.tracks[0],nc=e.tracks.reduce((s,x)=>s+((x.clips&&x.clips.length)||0),0),nf=e.tracks.reduce((s,x)=>s+((x.fx&&x.fx.length)||0),0);
    const sub=arvKind(t)+(e.tracks.length>1?' + '+(e.tracks.length-1)+' tracks':'')+' · '+nc+' clip'+(nc===1?'':'s')+(nf?' · '+nf+' device'+(nf===1?'':'s'):'')+' · archived '+arvWhen(e.at);
    items.push({label:t.name,sub,dot:t.color,kids:[{label:'Bring back',sub:'Back where it was, with its clips, devices and automation',act:()=>arvRestore(e)},{label:'Delete for good',danger:1,sub:'Undo can still bring it back',act:()=>arvForget(e)}]})}
  if(A.length>1)items.push('-',{label:'Bring all back',act:()=>arvRestoreAll()});openMenu(cx,cy,items)}
/* the button: in the clip dock (top left of the arrangement), on the dock's own row with the loop button and the record dot, right before the song start */
function arvBtn(g,w){ARV.btn=null;if(UI.arvBtn===false||!odkOn())return;const xs=X0+(0-V.x)*V.ppb,hh=RUL/2,y0=odkRowY(),cy=y0+hh/2,n=arvList().length,bw=n?(n>9?40:34):22;
  /* in the one-bar gap between the loop dock and the song start (the dock's ladder numbers end before it) */
  const bx=Math.round(xs-bw-5);if(bx<X0+2)return;
  g.save();g.strokeStyle=n?'rgba(255,255,255,.72)':'rgba(255,255,255,.45)';g.lineWidth=1.3;g.lineJoin='round';g.lineCap='round';g.beginPath();
  const x=bx+3;rr(g,x,cy-5,15,4,1.2);g.moveTo(x+1.5,cy-1);g.lineTo(x+1.5,cy+5);g.lineTo(x+13.5,cy+5);g.lineTo(x+13.5,cy-1);g.moveTo(x+5.5,cy+1.6);g.lineTo(x+9.5,cy+1.6);g.stroke();
  if(n){const s=n>99?'99+':String(n);g.font='700 9px Inter,system-ui,sans-serif';const tw=Math.max(12,g.measureText(s).width+7),tx=x+18;g.fillStyle='rgba(76,141,255,.9)';rr(g,tx,cy-6,tw,12,6);g.fill();g.fillStyle='#fff';g.textAlign='center';g.fillText(s,tx+tw/2,cy+3.2);g.textAlign='left';ARV.btn={x:bx-2,y:y0-2,w:tw+24,h:hh+4}}
  else ARV.btn={x:bx-2,y:y0-2,w:bw,h:hh+4};g.restore()}
arr.addEventListener('pointerdown',e=>{const B=ARV.btn;if(!B||e.button!==0)return;const p=arrPt(e);if(p.x>=B.x&&p.x<=B.x+B.w&&p.y>=B.y&&p.y<=B.y+B.h){e.preventDefault();e.stopImmediatePropagation();arvMenu(e.clientX,e.clientY+8)}},true);
arr.addEventListener('contextmenu',e=>{const B=ARV.btn;if(!B)return;const p=arrPt(e);if(p.x>=B.x&&p.x<=B.x+B.w&&p.y>=B.y&&p.y<=B.y+B.h){e.preventDefault();e.stopImmediatePropagation();arvMenu(e.clientX,e.clientY+8)}},true);
OV_IC.arch='M3 4h14v3H3zM4.5 7v9h11V7M8 10.5h4';
window.ARV_HOOKS={archive:arvArchive,restore:arvRestore,list:arvList,menu:arvMenu,btn:()=>ARV.btn};
/* ===== end task ARV ===== */
