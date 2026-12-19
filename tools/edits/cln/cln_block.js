/* ===== task CLN (Ilja, 19 Dec 2026): chord lane on the timeline + follow mode (Reason-style chord sequencing) =====
   The song's chord list (S.chords, task FT-F12: {b start beat, l beats, r root 0-11, q quality}) now shows as a lane under the
   section strip (and the tempo lane): write a progression once, there. Double-click adds a chord, drag moves it, its edges resize it,
   right-click (or double-click a chord) picks root, quality, chords of the key or of the loaded Chord memory set; 1-7 set a chord of the
   key, Delete removes it. Right-click the empty lane: progressions, fill from the chord set, new tracks that follow.
   Follow mode (track right-click > Follow the chord lane…, saved as t.chf): a track plays the chord lane by itself:
     chords  : a rhythm pattern (hold, pulses, off-beat stabs, push, Charleston, skank, gate...), octave, voice leading, strum
     bass    : root patterns (hold, 8ths, root-fifth, octaves, walking, off-beat, syncopated)
     arp     : up / down / up-down / random, 1/16, 1/8, 1/8T, 1/4, one or two octaves
     fit     : the track's own MIDI clips are moved onto the chord (chord notes, key + chord notes on the beats, or moved with the root)
   How it plays: render-once. The notes are written into an ordinary MIDI clip (or into the track's clips for fit, the originals kept
   in c.clnS) whenever the chords or the follow settings change, inside changed(). The web engine and 421Thalamus just play notes, so
   nothing runs while playing: no loop, timer, canvas, observer or meter (CPU rules). A follow clip edited by hand stops following
   (it says so) until it is rebuilt.
   Push: while the song plays and no chord pad is held, the melody pads of Chord memory fit the chord lane's chord at the playhead.
   Clip right-click > Chords from this clip → chord lane: listens once (task GNM's analysis) and writes what it hears.
   Off switch: UI.clnX=false (no lane, no follow, no Push hook). Lane visibility: UI.clnShow (true / false / unset = when there are chords). */
const CLN={H:30,sel:-1,focus:false,d:null,pan:null,menu:null,cmenu:null,tk:new Map(),
  RH:[['hold','Hold',0,[]],['bar','Every bar',1,[[0,4,.8]]],['half','Half notes',1,[[0,2,.8],[2,2,.7]]],['qtr','Quarter pulse',1,[[0,.9,.82],[1,.9,.66],[2,.9,.74],[3,.9,.66]]],
   ['8th','Eighth pulse',1,[[0,.45,.85],[.5,.4,.6],[1,.45,.72],[1.5,.4,.6],[2,.45,.78],[2.5,.4,.6],[3,.45,.72],[3.5,.4,.6]]],
   ['off','Off-beat stabs',0,[[.5,.3,.85],[1.5,.3,.75],[2.5,.3,.82],[3.5,.3,.75]]],['push','Pop push',1,[[0,1.4,.85],[1.5,1.4,.75],[3.5,.5,.7]]],
   ['charl','Charleston',1,[[0,1.4,.85],[1.5,2.4,.75]]],['synco','Syncopated',1,[[0,.7,.85],[.75,.7,.7],[1.5,1.2,.78],[3,.45,.7],[3.5,.45,.66]]],
   ['skank','Reggae skank',0,[[1,.35,.8],[3,.35,.8]]],['gate','Trance gate 1/16',1,[...Array(16)].map((_,i)=>[i*.25,.18,i%4===2?.85:i%2?.55:.7])]],
  BS:[['hold','Hold the root',[]],['r8','Root eighths',[[0,.45,.9,'r'],[.5,.4,.7,'r'],[1,.45,.8,'r'],[1.5,.4,.7,'r'],[2,.45,.85,'r'],[2.5,.4,.7,'r'],[3,.45,.8,'r'],[3.5,.4,.7,'r']]],
   ['r5','Root and fifth',[[0,1.9,.9,'r'],[2,1.9,.8,'5']]],['oct','Octave bounce',[[0,.45,.9,'r'],[.5,.4,.75,'o'],[1,.45,.8,'r'],[1.5,.4,.75,'o'],[2,.45,.85,'r'],[2.5,.4,.75,'o'],[3,.45,.8,'r'],[3.5,.4,.75,'o']]],
   ['walk','Walking',[[0,.95,.9,'r'],[1,.95,.75,'3'],[2,.95,.8,'5'],[3,.95,.75,'a']]],['off','Off-beat (house)',[[.5,.4,.9,'r'],[1.5,.4,.85,'r'],[2.5,.4,.9,'r'],[3.5,.4,.85,'r']]],
   ['synco','Syncopated',[[0,.7,.9,'r'],[.75,.7,.75,'r'],[1.5,.45,.8,'o'],[2.5,.45,.8,'r'],[3,.95,.75,'5']]]],
  AD:[['up','Up'],['down','Down'],['ud','Up and down'],['rnd','Random']],AR:[[.25,'1/16'],[.5,'1/8'],[1/3,'1/8 triplets'],[1,'1/4']],
  FS:[['tones','Onto chord notes'],['key','Key, chord notes on the beats'],['shift','Move with the root']],
  M:[['','Off'],['chords','Chords'],['bass','Bass'],['arp','Arpeggio'],['fit','Fit notes']]};
const clnOn=()=>!(typeof UI==='object'&&UI&&UI.clnX===false);
const clnShown=()=>clnOn()&&(UI.clnShow===true||(UI.clnShow!==false&&ftcList().length>0));
function clnLaneH(){return clnShown()?CLN.H:0}
function clnY(){return TY+RUL+SECH+(UI.tempoLane?44:0)+NI_arcH()}
function clnShow(on){UI.clnShow=!!on;saveUI();dirty=true;try{renderHeaders()}catch(e){}if(on&&!ftcList().length)toast('Chord lane: double-click to add a chord, right-click for progressions and tracks that follow.')}
/* every Chord memory quality the lane can hold (FTC.Q keeps the old nine; the rest come from CMB_Q) */
const CLN_C2F={'7':'dom7','m7':'min7'},CLN_F2C={dom7:'7',min7:'m7'};
try{if(typeof CMB_Q!=='undefined')for(const x of CMB_Q){const k=CLN_C2F[x[0]]||x[0];if(!FTC.Q[k])FTC.Q[k]=[x[1],x[3].slice()]}}catch(e){}
const clnQF=q=>CLN_C2F[q]||(FTC.Q[q]?q:'maj');
const clnIv=q=>(FTC.Q[q]||FTC.Q.maj)[1];
const clnMinor=q=>{const I=clnIv(q);return I.includes(3)&&!I.includes(4)};
/* roman numeral and job (tonic / subdominant / dominant / other) in the song key */
function clnRoman(c,key){const st=((c.r-key.root)%12+12)%12,R=(/minor|aeol|dor|phryg/.test(key.scale||'')?['I','♭II','II','III','♯III','IV','♭V','V','VI','♯VI','VII','♯VII']:['I','♭II','II','♭III','III','IV','♭V','V','♭VI','VI','♭VII','VII'])[st],I=clnIv(c.q),lo=I.includes(3)&&!I.includes(4);
  return(lo?R.toLowerCase():R)+(I.includes(6)&&I.includes(3)&&!I.includes(7)?'°':'')}
function clnJob(c,key){const st=((c.r-key.root)%12+12)%12,mi=/minor|aeol|dor|phryg/.test(key.scale||'');
  const T=mi?[0,3]:[0,9,4],SD=mi?[5,8,2]:[5,2],D=mi?[7,10,11]:[7,11];return T.includes(st)?0:SD.includes(st)?1:D.includes(st)?2:3}
const CLN_COL=['#3ecf8e','#4c8dff','#f59f4c','#b583ff'];
function clnNorm(L){L.sort((x,y)=>x.b-y.b);for(let i=0;i<L.length-1;i++){const a=L[i],b=L[i+1];if(a.b+a.l>b.b+1e-6)a.l=+(b.b-a.b).toFixed(5)}return L.filter(x=>x.l>1e-3)}
/* put chord c in, cutting what it covers (c wins) */
function clnPlace(L,c){const out=[];const e=c.b+c.l;for(const x of L){if(x===c)continue;const xe=x.b+x.l;if(xe<=c.b+1e-6||x.b>=e-1e-6){out.push(x);continue}
  if(x.b<c.b-1e-6){out.push({...x,l:+(c.b-x.b).toFixed(5)});if(xe>e+1e-6)out.push({...x,b:+e.toFixed(5),l:+(xe-e).toFixed(5)})}else if(xe>e+1e-6)out.push({...x,b:+e.toFixed(5),l:+(xe-e).toFixed(5)})}
  out.push(c);return clnNorm(out)}
function clnSetChords(L){L=clnNorm(L);if(L.length)S.chords=L;else delete S.chords}
/* ---------- drawing (inside drawArr, only when the arrangement redraws; nothing per frame) ---------- */
function clnDraw(g,w){if(!clnLaneH())return;const y=clnY(),H=CLN.H,L=ftcList(),key=ftcKey(),xb=b=>X0+(b-V.x)*V.ppb;
  g.fillStyle='#101218';g.fillRect(0,y,w,H);g.fillStyle='rgba(255,255,255,.07)';g.fillRect(0,y+H-1,w,1);
  g.save();g.beginPath();g.rect(X0,y,UI.tracksRight?arrW:w-X0,H);g.clip();
  if(!L.length){g.fillStyle='rgba(255,255,255,.3)';g.font='10px Inter,system-ui,sans-serif';g.fillText('Double-click to add a chord · right-click for progressions and tracks that follow',X0+10,y+18)}
  g.font='600 11px Inter,system-ui,sans-serif';
  for(let i=0;i<L.length;i++){const c=L[i],x1=xb(c.b),x2=xb(c.b+c.l);if(x2<X0-2||x1>w+2)continue;const col=CLN_COL[clnJob(c,key)],sel=i===CLN.sel,bw=Math.max(2,x2-x1-2);
    rr(g,x1+1,y+4,bw,H-9,4);g.globalAlpha=sel?.42:.22;g.fillStyle=col;g.fill();g.globalAlpha=1;g.strokeStyle=sel?'#fff':col;g.lineWidth=sel?1.5:1;g.stroke();g.fillStyle=col;g.fillRect(x1+1,y+4,2.5,H-9);
    if(bw>14){g.save();g.beginPath();g.rect(x1+4,y,bw-5,H);g.clip();const tx=Math.max(x1,X0)+8;g.fillStyle='#eceef4';const nm=ftcName(c);g.fillText(nm,tx,y+18);
      if(bw>64){const nw=g.measureText(nm).width;g.fillStyle='rgba(236,238,244,.5)';g.fillText(clnRoman(c,key),tx+nw+7,y+18)}g.restore()}}
  if(CLN.d&&CLN.d.k==='new'&&CLN.d.l>0){const x1=xb(CLN.d.b),x2=xb(CLN.d.b+CLN.d.l);g.strokeStyle='#fff';g.setLineDash([3,3]);rr(g,x1+1,y+4,Math.max(2,x2-x1-2),H-9,4);g.stroke();g.setLineDash([])}
  g.restore();
  const lx=UI.tracksRight?X0+arrW:0,lw=UI.tracksRight?HDRW:X0;g.fillStyle='#14161c';g.fillRect(lx,y,lw,H-1);g.fillStyle='#9aa0ae';g.font='600 9px Inter,system-ui,sans-serif';g.fillText('CHORDS',lx+10,y+18);
  const nf=S.tracks.filter(t=>t.chf&&t.chf.m).length;if(nf&&lw>120){g.fillStyle='#3ecf8e';g.fillText(nf+(nf===1?' track follows':' tracks follow'),lx+62,y+18)}}
/* ---------- editing on the lane ---------- */
function clnHit(x,y){if(!clnLaneH())return null;const Y=clnY();if(y<Y||y>=Y+CLN.H)return null;if(x<X0||(UI.tracksRight&&x>X0+arrW))return{k:'label'};
  const b=V.x+(x-X0)/V.ppb,L=ftcList();for(let i=L.length-1;i>=0;i--){const c=L[i],x1=X0+(c.b-V.x)*V.ppb,x2=X0+(c.b+c.l-V.x)*V.ppb;if(x<x1-1||x>x2+1)continue;
    const ed=Math.min(6,(x2-x1)/4);return{k:x>=x2-ed?'r':x<=x1+ed?'l':'c',i,c,b}}return{k:'lane',b}}
function clnNewAt(b){const L=ftcList().slice(),P=barPos(Math.max(0,b)),a=P.start;let e=a+P.len;const nx=L.find(x=>x.b>a+1e-6);if(nx&&nx.b<e)e=nx.b;
  const prev=[...L].reverse().find(x=>x.b<a),k=prev?{r:prev.r,q:prev.q}:ftcDeg(ftcKey(),1,false),c={b:+a.toFixed(5),l:+(e-a).toFixed(5),r:k.r,q:k.q};
  pushUndo();clnSetChords(clnPlace(L,c));CLN.sel=ftcList().indexOf(ftcList().find(x=>Math.abs(x.b-c.b)<1e-6));changed(false);dirty=true;return CLN.sel}
function clnEdit(i,f){const L=ftcList().slice(),c=L[i];if(!c)return;pushUndo();f(c);clnSetChords(clnPlace(L,c));CLN.sel=ftcList().indexOf(c);changed(false);dirty=true;try{if(FTC.open)ftcPaint()}catch(e){}}
function clnDel(i){const L=ftcList().slice();if(!L[i])return;pushUndo();L.splice(i,1);clnSetChords(L);CLN.sel=Math.min(i,ftcList().length-1);changed(false);dirty=true;try{if(FTC.open)ftcPaint()}catch(e){}}
function clnSetDeg(i,deg){const k=ftcDeg(ftcKey(),deg,false);clnEdit(i,c=>{c.r=k.r;c.q=k.q})}
/* the chords of the loaded Chord memory set (rows 1 and 2), for the picker and the fill */
function clnSetChordsCMB(){try{if(typeof cmbStrip!=='function'||(typeof cmbEn==='function'&&!cmbEn()))return null;const s=cmbStrip();if(!s)return null;
  return{name:s.name,ch:s.ch.slice(0,16).map(c=>c?{r:c.r|0,q:clnQF(c.q)}:null)}}catch(e){return null}}
function clnPick(mx,my,i){const L=ftcList(),c=L[i];if(!c)return;const key=ftcKey(),cm=clnSetChordsCMB(),bars=barPos(c.b).bar+1;
  const QS=['maj','min','dom7','maj7','min7','sus2','sus4','dim','aug'].concat(['m7b5','6','m6','9','add9','7sus4','dim7'].filter(q=>FTC.Q[q]));
  const LEN=[[1,'1 beat'],[2,'2 beats'],[barPos(c.b).len,'1 bar'],[barPos(c.b).len*2,'2 bars'],[barPos(c.b).len*4,'4 bars']];
  const items=[{head:ftcName(c)+' · bar '+bars+' · '+clnRoman(c,key)},{head:'Chords of the key ('+FTC.NN[key.root]+(key.scale==='none'?'':' '+key.scale)+')'},
    {chips:[1,2,3,4,5,6,7].map(d=>{const k=ftcDeg(key,d,false),x={r:k.r,q:k.q};return{label:ftcName(x),tip:clnRoman(x,key)+' (key '+d+')',on:k.r===c.r&&k.q===c.q,act:()=>clnEdit(i,z=>{z.r=k.r;z.q=k.q})}})},
    {head:'Root'},{chips:FTC.NN.map((n,r)=>({label:n,on:r===c.r,act:()=>clnEdit(i,z=>{z.r=r})}))},
    {head:'Kind'},{chips:QS.map(q=>({label:FTC.NN[c.r]+FTC.Q[q][0],on:q===c.q,act:()=>clnEdit(i,z=>{z.q=q})}))}];
  if(cm){const ch=cm.ch.filter(Boolean);if(ch.length)items.push({head:'From the chord set “'+cm.name+'”'},{chips:cm.ch.map(x=>x&&{label:ftcName(x),on:x.r===c.r&&x.q===c.q,act:()=>clnEdit(i,z=>{z.r=x.r;z.q=x.q})}).filter(Boolean)})}
  items.push({head:'Length'},{chips:LEN.map(([l,t])=>({label:t,on:Math.abs(l-c.l)<1e-6,act:()=>clnEdit(i,z=>{z.l=l})}))},'-',
    {label:'Duplicate after it',act:()=>{const nc={...c,b:+(c.b+c.l).toFixed(5)};pushUndo();clnSetChords(clnPlace(ftcList().slice(),nc));CLN.sel=ftcList().indexOf(ftcList().find(x=>Math.abs(x.b-nc.b)<1e-6));changed(false);dirty=true}},
    {label:'Split in half',dis:c.l<.5,act:()=>{const h=+(c.l/2).toFixed(5),nc={...c,b:+(c.b+h).toFixed(5),l:+(c.l-h).toFixed(5)},L2=ftcList().slice();pushUndo();c.l=h;L2.push(nc);clnSetChords(L2);changed(false);dirty=true}},
    {label:'Chord window…',sub:'All chords as a strip, progressions, write into a clip',act:()=>ftcOpen()},'-',{label:'Delete chord',key:'⌫',danger:1,act:()=>clnDel(i)});
  openMenu(mx,my,items)}
function clnFillRange(b){const lr=S.loopRange,P=barPos(Math.max(0,b));if(lr&&lr.b>lr.a&&b>=lr.a-1e-6&&b<lr.b)return{a:lr.a,e:lr.b};const a=P.start;return{a,e:barStart(P.bar+8)}}
function clnFill(b,list,label){if(!list.length)return;const R=clnFillRange(b);let L=ftcList().filter(x=>x.b+x.l<=R.a+1e-6||x.b>=R.e-1e-6);const out=[];let k=barPos(R.a+1e-6).bar,i=0;
  for(let a=barStart(k);a<R.e-1e-6&&i<512;k++,i++){const e=Math.min(R.e,barStart(k+1)),x=list[i%list.length];out.push({b:+a.toFixed(5),l:+(e-a).toFixed(5),r:x.r,q:x.q});a=e}
  pushUndo();clnSetChords(L.concat(out));CLN.sel=-1;changed(false);dirty=true;try{if(FTC.open)ftcPaint()}catch(e){}toast(label+': '+out.length+' chords, one per bar from bar '+(barPos(R.a).bar+1)+'.')}
function clnLaneMenu(mx,my,b){const key=ftcKey(),cm=clnSetChordsCMB(),R=clnFillRange(b),bars=Math.round((R.e-R.a)/4);
  const progs=FTC.PRE.map(p=>({label:p[1],act:()=>clnFill(b,p[2].map(d=>ftcDeg(key,d,false)),p[1].split(':')[0])}));
  const sev=FTC.PRE.map(p=>({label:p[1]+' (7ths)',act:()=>clnFill(b,p[2].map(d=>ftcDeg(key,d,true)),p[1].split(':')[0])}));
  const fol=[['chords','keys','Chords','Plays the chords with a rhythm'],['bass','sub','Bass','Plays the roots with a bass pattern'],['arp','pluck','Arpeggio','Plays the chord notes one by one']];
  const items=[{head:'Chord lane'},{label:'Add a chord here',act:()=>{const i=clnNewAt(b);if(i>=0)clnPick(mx,my,i)}},
    {label:'Fill a progression',sub:(R.a===(S.loopRange&&S.loopRange.a)?'Over the loop':bars+' bars from bar '+(barPos(R.a).bar+1))+', in '+FTC.NN[key.root]+(key.scale==='none'?'':' '+key.scale),kids:[...progs,'-',...sev]}];
  if(cm){const row=cm.ch.slice(0,8).filter(Boolean).slice(0,4);if(row.length)items.push({label:'Fill from the chord set “'+cm.name+'”',sub:row.map(ftcName).join(' ')+', one per bar',act:()=>clnFill(b,row,cm.name)})}
  items.push('-',{label:'New track that follows',sub:'Plays the chord lane by itself',kids:fol.map(([m,p,n,s])=>({label:n,sub:s,act:()=>clnNewFollow(m,p,n)}))},
    {label:'Push melody pads follow the lane',sub:'While the song plays and no chord pad is held',check:UI.clnPush!==false,act:()=>{UI.clnPush=UI.clnPush===false;saveUI()}},
    {label:'Chord window…',act:()=>ftcOpen()},'-',{label:'Clear all chords',danger:1,dis:!ftcList().length,act:()=>{pushUndo();delete S.chords;CLN.sel=-1;changed(false);dirty=true}},{label:'Hide the chord lane',act:()=>clnShow(false)});
  openMenu(mx,my,items)}
arr.addEventListener('pointerdown',e=>{if(!clnOn())return;const{x,y}=arrPt(e),H=clnHit(x,y);if(!H){if(CLN.focus){CLN.focus=false}return}
  if(H.k==='label'){e.stopImmediatePropagation();e.preventDefault();return}if(e.button!==0)return;e.stopImmediatePropagation();e.preventDefault();CLN.focus=true;
  if(H.k==='lane'){CLN.sel=-1;CLN.d={k:'new',x0:x,a:snapA(H.b,e.altKey),b:snapA(H.b,e.altKey),l:0};dirty=true;arr.setPointerCapture(e.pointerId);return}
  CLN.sel=H.i;CLN.d={k:H.k==='c'?'mv':H.k,x0:x,i:H.i,base:ftcList().map(c=>({...c})),o:{...H.c},grab:H.b-H.c.b,moved:false};arr.setPointerCapture(e.pointerId);dirty=true},true);
arr.addEventListener('pointermove',e=>{const D=CLN.d;if(!D){if(clnOn()&&clnLaneH()&&!e.buttons){const{x,y}=arrPt(e),H=clnHit(x,y);if(H){const cu=H.k==='l'||H.k==='r'?'ew-resize':H.k==='c'?'grab':'';if(arr.style.cursor!==cu)arr.style.cursor=cu;CLN.cur=1}else if(CLN.cur){CLN.cur=0;arr.style.cursor=''}}return}
  e.stopImmediatePropagation();const{x}=arrPt(e),b=V.x+(x-X0)/V.ppb;
  if(D.k==='new'){const s=snapA(b,e.altKey),a=Math.min(D.a,s),z=Math.max(D.a,s);D.b=a;D.l=Math.abs(x-D.x0)>3?z-a:0;dirty=true;return}
  if(!D.moved&&Math.abs(x-D.x0)<3)return;if(!D.moved){D.moved=true;pushUndo()}
  const L=D.base.map(c=>({...c})),c=L[D.i],o=D.o,mn=Math.min(1,barPos(o.b).len/4);
  if(D.k==='mv'){c.b=Math.max(0,+snapA(b-D.grab,e.altKey).toFixed(5))}
  else if(D.k==='r'){c.l=+Math.max(mn,snapA(b,e.altKey)-o.b).toFixed(5)}
  else{const nb=Math.min(o.b+o.l-mn,Math.max(0,snapA(b,e.altKey)));c.b=+nb.toFixed(5);c.l=+(o.b+o.l-nb).toFixed(5)}
  clnSetChords(clnPlace(L,c));CLN.sel=ftcList().indexOf(c);dirty=true},true);
arr.addEventListener('pointerup',e=>{const D=CLN.d;if(!D)return;CLN.d=null;e.stopImmediatePropagation();
  if(D.k==='new'){if(D.l>1e-3){const prev=[...ftcList()].reverse().find(x=>x.b<D.b),k=prev?{r:prev.r,q:prev.q}:ftcDeg(ftcKey(),1,false),c={b:+D.b.toFixed(5),l:+D.l.toFixed(5),r:k.r,q:k.q};pushUndo();clnSetChords(clnPlace(ftcList().slice(),c));CLN.sel=ftcList().indexOf(c);changed(false);clnPick(e.clientX,e.clientY,CLN.sel)}dirty=true;return}
  if(D.moved){changed(false);try{if(FTC.open)ftcPaint()}catch(e){}}dirty=true},true);
arr.addEventListener('dblclick',e=>{if(!clnOn())return;const{x,y}=arrPt(e),H=clnHit(x,y);if(!H)return;e.stopImmediatePropagation();e.preventDefault();if(H.k==='label')return;
  if(H.k==='lane'){const i=clnNewAt(H.b);if(i>=0)clnPick(e.clientX,e.clientY,i)}else clnPick(e.clientX,e.clientY,H.i)},true);
arr.addEventListener('contextmenu',e=>{if(!clnOn())return;const{x,y}=arrPt(e),H=clnHit(x,y);if(!H)return;e.preventDefault();e.stopImmediatePropagation();CLN.focus=true;
  if(H.k==='lane'||H.k==='label'){clnLaneMenu(e.clientX,e.clientY,H.b!=null?H.b:(play.on?curDisp():pos));return}CLN.sel=H.i;dirty=true;clnPick(e.clientX,e.clientY,H.i)},true);
addEventListener('pointerdown',e=>{if(CLN.focus&&e.target!==arr)CLN.focus=false},true);
addEventListener('keydown',e=>{if(!CLN.focus||!clnOn()||!clnLaneH()||e.metaKey||e.ctrlKey||e.altKey)return;const t=e.target;if(t&&(t.isContentEditable||/^(INPUT|TEXTAREA|SELECT)$/.test(t.tagName)))return;
  const L=ftcList(),i=CLN.sel;let done=true;
  if((e.key==='Delete'||e.key==='Backspace')&&L[i])clnDel(i);else if(e.key==='ArrowRight'&&L.length){CLN.sel=Math.min(L.length-1,i+1);dirty=true}else if(e.key==='ArrowLeft'&&L.length){CLN.sel=Math.max(0,i-1);dirty=true}
  else if(/^[1-7]$/.test(e.key)&&L[i])clnSetDeg(i,+e.key);else if(e.key==='Escape'){CLN.sel=-1;CLN.focus=false;dirty=true}else done=false;
  if(done){e.preventDefault();e.stopImmediatePropagation()}},true);
/* ---------- follow mode: render-once note writing ---------- */
const clnHash=ns=>{let h=0;for(const n of ns)h=(h*31+n.p*7+Math.round(n.s*960)*3+Math.round(n.l*960)+Math.round((n.v==null?.8:n.v)*100))%2147483647;return ns.length+':'+h};
const clnStrH=s=>{let h=5381;for(let i=0;i<s.length;i++)h=((h*33)^s.charCodeAt(i))>>>0;return h};
function clnCfg(t){const f=t.chf||{};return{m:f.m||'',r:f.r||'qtr',o:f.o==null?(f.m==='bass'?2:4):f.o,vl:f.vl!==false,st:f.st||0,b:f.b||'hold',ad:f.ad||'up',ar:f.ar||.25,ao:f.ao||1,fs:f.fs||'key'}}
function clnVoice(c,prev,o,vl){const I=clnIv(c.q),n=I.length,ctr=12*(o+1)+4,cand=[];
  for(let m=1;m<=8;m++)for(let k=0;k<n;k++){const ns=I.map((x,i)=>12*m+c.r+x+(i<k?12:0)).sort((a,b)=>a-b);if(ns[0]<24||ns[n-1]>100)continue;cand.push({ns,k,mean:ns.reduce((a,b)=>a+b,0)/n})}
  let best=null,bs=1e9;for(const q of cand){let s;if(vl&&prev&&prev.length){s=0;for(const p of q.ns){let d=99;for(const r of prev)d=Math.min(d,Math.abs(p-r));s+=d}s+=.35*Math.abs(q.mean-ctr)}else s=Math.abs(q.mean-ctr)+q.k*2.5;if(s<bs){bs=s;best=q}}
  return best?best.ns:I.map(x=>ctr-4+c.r+x)}
/* hits of a rhythm inside one chord, in song beats */
function clnHits(c,pat,st){const out=[],e=c.b+c.l;if(!pat.length){out.push({t:c.b,l:c.l,v:.8});return out}
  for(let k=barPos(c.b+1e-6).bar,n=0;n<256;k++,n++){const bs=barStart(k);if(bs>=e-1e-6)break;const bl=barStart(k+1)-bs;for(const[p,l,v]of pat){if(p>=bl-1e-6)continue;const t=bs+p;if(t>=c.b-1e-6&&t<e-1e-6)out.push({t,l,v,q:arguments[3]?arguments[3](p):null})}}
  out.sort((a,b)=>a.t-b.t);if(st&&(!out.length||out[0].t>c.b+1e-6))out.unshift({t:c.b,l:(out.length?out[0].t:e)-c.b,v:.85});
  for(let i=0;i<out.length;i++){const nx=i+1<out.length?out[i+1].t:e;out[i].l=Math.max(.05,Math.min(out[i].l,nx-out[i].t,e-out[i].t))}return out}
function clnGen(t){const C=clnCfg(t),L=ftcList(),out=[];let prev=null;
  for(let ci=0;ci<L.length;ci++){const c=L[ci],I=clnIv(c.q);
    if(C.m==='chords'){const R=CLN.RH.find(x=>x[0]===C.r)||CLN.RH[0],ns=clnVoice(c,prev,C.o,C.vl);prev=ns;const sp=[0,.03,.07][C.st|0]||0;
      for(const h of clnHits(c,R[3],!!R[2]))ns.forEach((p,j)=>{const d=sp*j;if(d<h.l-.02)out.push({p,s:h.t+d,l:h.l*.96-d,v:+Math.min(1,h.v-(j?.04:0)).toFixed(3)})})}
    else if(C.m==='bass'){const B=CLN.BS.find(x=>x[0]===C.b)||CLN.BS[0],root=Math.max(24,12*(C.o+1)+c.r-(c.r>=7?12:0)),nx=L[ci+1];
      const deg={r:0,'5':I.includes(7)?7:I.includes(6)?6:8,o:12,'3':I[1]||4};
      const hs=B[2].length?clnHits(c,B[2].map(x=>[x[0],x[1],x[2]]),true,p=>{const q=B[2].find(z=>Math.abs(z[0]-p)<1e-6);return q?q[3]:'r'}):[{t:c.b,l:c.l,v:.85,q:'r'}];
      for(const h of hs){let p=root+(deg[h.q]||0);if(h.q==='a'){if(nx&&Math.abs(nx.b-(c.b+c.l))<1e-6){const nr=Math.max(24,12*(C.o+1)+nx.r-(nx.r>=7?12:0));p=Math.abs(nr-1-root)<=7?nr-1:nr+1}else p=root+deg['5']}
        out.push({p,s:h.t,l:h.l*.95,v:+h.v.toFixed(3)})}}
    else if(C.m==='arp'){const base=clnVoice(c,prev,C.o,C.vl);prev=base;let pool=base.slice();if(C.ao>1)pool=pool.concat(base.map(p=>p+12));
      const seq=C.ad==='down'?pool.slice().reverse():C.ad==='ud'?pool.concat(pool.slice(1,-1).reverse()):pool;let rs=(ci+1)*9301+49297;const st=C.ar,e=c.b+c.l;
      for(let tt=c.b,i=0;tt<e-1e-6&&i<4096;i++,tt=c.b+i*st){let p;if(C.ad==='rnd'){rs=(rs*9301+49297)%233280;p=pool[Math.floor(rs/233280*pool.length)]}else p=seq[i%seq.length];
        const onb=Math.abs(tt-Math.round(tt))<1e-6;out.push({p,s:tt,l:Math.min(st*.85,e-tt),v:onb?.82:.64})}}}
  return out}
/* fit: one note moved onto the chord that sounds at its time */
function clnFitNote(n,ts,C,key,c0){const h=ftcAt(ts);if(!h)return n.p;const pc=((n.p%12)+12)%12,near=set=>{let bp=n.p,bd=99;for(let p=n.p-6;p<=n.p+6;p++)if(set.includes(((p%12)+12)%12)){const d=Math.abs(p-n.p)+(p<n.p?.1:0);if(d<bd){bd=d;bp=p}}return bp};
  if(C.fs==='shift'){if(!c0)return n.p;let d=((h.r-c0.r)%12+12)%12;if(d>6)d-=12;return n.p+d}
  if(C.fs==='tones')return near(h.pcs);
  const onb=Math.abs(ts-Math.round(ts))<.08||n.l>=1;if(onb)return near(h.pcs);
  let sc=SCALES[key.scale];if(!sc||key.scale==='none')return h.pcs.includes(pc)?n.p:near(h.pcs);const ks=sc.map(i=>(key.root+i)%12).concat(h.pcs);return near(ks)}
function clnFit(t,c,C){const a=c.off||0,key=ftcKey(),c0=ftcList()[0]||null;return c.clnS.map(n=>({...n,p:clamp(clnFitNote(n,c.start+n.s-a,C,key,c0),0,127)}))}
const clnKeyOf=(cs,C,c)=>clnStrH(cs+'|'+[C.m,C.r,C.o,C.vl,C.st,C.b,C.ad,C.ar,C.ao,C.fs].join(',')+'|'+c.start+'|'+c.len+'|'+(c.off||0));
function clnTrack(t,cs){const C=clnCfg(t);
  if(C.m==='fit'){for(const c of t.clips){if(!Array.isArray(c.notes)||c.clnG||c.sq)continue;const h=clnHash(c.notes);if(c.clnH!==h||!Array.isArray(c.clnS)){c.clnS=c.notes.map(n=>({...n}));c.clnK=0}
      const k=clnKeyOf(cs,C,c);if(c.clnK===k&&c.clnH===h)continue;c.notes=clnFit(t,c,C);c.clnH=clnHash(c.notes);c.clnK=k}return}
  for(const c of t.clips)if(c.clnG&&c.id!==t.chf.cid){delete c.clnG;delete c.clnH;delete c.clnK;delete c.clnR;delete c.clnFull}
  if(t.chf.p)return;let c=t.clips.find(x=>x.id===t.chf.cid&&x.clnG);const L=ftcList();
  if(c&&clnHash(c.notes||[])!==c.clnH){for(const k of['clnG','clnH','clnK','clnR','clnFull'])delete c[k];c.name=(c.name||'Follows chords')+' (edited)';t.chf.p=1;t.chf.cid=null;
    CLN.tk.set('p'+t.id,1);queueMicrotask(()=>toast('“'+t.name+'” stopped following the chord lane: its clip was edited by hand. Rebuild it from Follow the chord lane… in the track menu.'));return}
  if(c&&c.clnR&&(Math.abs(c.clnR[0]-c.start)>1e-6||Math.abs(c.clnR[1]-c.len)>1e-6))c.clnFull=false;
  if(!L.length&&(!c||c.clnFull!==false)){if(c){t.clips=t.clips.filter(x=>x!==c);t.chf.cid=null}return}
  const a=L.length?Math.min(...L.map(x=>x.b)):0,e=L.length?Math.max(...L.map(x=>x.b+x.l)):0;
  if(!c){c=mkClip({start:+a.toFixed(5),len:+(e-a).toFixed(5),name:'Follows chords',notes:[]});c.clnG=1;c.clnFull=true;t.chf.cid=c.id;t.clips.push(c)}
  if(c.clnFull!==false){c.start=+a.toFixed(5);c.len=+(e-a).toFixed(5);c.off=0}
  const k=clnKeyOf(cs,C,c);if(c.clnK===k)return;const s0=c.start,s1=c.start+c.len,o=c.off||0;
  c.notes=clnGen(t).filter(n=>n.s>=s0-1e-6&&n.s<s1-1e-6).map(n=>({p:n.p,s:+(n.s-s0+o).toFixed(5),l:+Math.max(.03,Math.min(n.l,s1-n.s)).toFixed(5),v:n.v}));
  c.clnH=clnHash(c.notes);c.clnK=k;c.clnR=[c.start,c.len]}
function clnSync(){if(!clnOn()||!S||!Array.isArray(S.tracks))return;let cs=null;
  for(const t of S.tracks){if(!t.chf||!t.chf.m||t.kind!=='inst'||!Array.isArray(t.clips))continue;if(cs===null)cs=JSON.stringify(ftcList())+'|'+JSON.stringify(S.sigs||0)+'|'+(S.sigN||4)+'/'+(S.sigD||4);
    try{clnTrack(t,cs)}catch(e){console.error('task CLN follow',e)}}}
{const _c=changed;changed=function(){try{clnSync()}catch(e){console.error('task CLN',e)}return _c.apply(this,arguments)}}
/* leaving a mode: fit clips get their own notes back (if not edited since), a follow clip stays as a normal clip */
function clnLeave(t){const C=clnCfg(t);for(const c of t.clips){if(C.m==='fit'&&Array.isArray(c.clnS)){if(clnHash(c.notes||[])===c.clnH)c.notes=c.clnS;delete c.clnS;delete c.clnH;delete c.clnK}
    if(c.clnG){for(const k of['clnG','clnH','clnK','clnR','clnFull'])delete c[k]}}}
function clnSetMode(t,m){if(!t||t.kind!=='inst')return;pushUndo();const old=clnCfg(t).m;if(old&&old!==m)clnLeave(t);
  if(!m){if(t.chf){const keep={...t.chf};delete keep.m;delete keep.cid;delete keep.p;t.chf=Object.keys(keep).length?keep:undefined;if(!t.chf)delete t.chf}}
  else{t.chf=Object.assign(t.chf||{},{m});if(old!==m||t.chf.p){delete t.chf.cid;delete t.chf.p}if(UI.clnShow===false){UI.clnShow=true;saveUI()}}
  changed(true);dirty=true;try{renderTracks()}catch(e){}}
function clnSetOpt(t,k,v){if(!t||!t.chf)return;pushUndo();t.chf[k]=v;changed(false);dirty=true}
function clnNewFollow(m,preset,name){pushUndo();const t=mkTrack('inst',PRESETS[preset]?preset:'keys',name);t.chf={m};S.tracks.push(t);selT=t.id;if(!ftcList().length)toast('The new track plays as soon as the chord lane has chords.');
  changed(true);dirty=true;try{renderTracks()}catch(e){}clnPanel(t)}
/* ---------- follow panel (one small solid window; built once) ---------- */
function clnPanelBuild(){if(CLN.pan)return CLN.pan;const st=document.createElement('style');st.textContent=`
.clnp{position:fixed;z-index:46;width:390px;display:flex;flex-direction:column;gap:8px;padding:10px 12px;background:var(--tm-panel,#121216);border:1px solid rgba(255,255,255,.14);border-radius:12px;color:var(--tm-ink,#ececf1);font:400 12px Inter,system-ui,sans-serif}
.clnp[hidden]{display:none!important}.clnp .h{display:flex;align-items:center;gap:8px}.clnp .h b{flex:1;font-weight:600;font-size:13px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.clnp .seg{display:flex;gap:3px}.clnp .seg button{flex:1;min-height:26px;font-size:11.5px;border-radius:6px;border:1px solid rgba(255,255,255,.13);background:transparent;color:inherit}
.clnp .seg button.on{background:var(--tm-accentFill,#2f6fe6);border-color:transparent;color:var(--tm-onAccent,#fff)}
.clnp .row{display:flex;align-items:center;gap:8px}.clnp .row>span{width:78px;color:var(--tm-mut,#9f9fab)}.clnp .row select{flex:1;min-height:24px;font-size:12px}
.clnp .note{color:var(--tm-mut,#9f9fab);font-size:11px;line-height:1.35}.clnp .x{min-height:22px;border:0;background:transparent;color:inherit;font-size:13px}
.clnp button.pri{min-height:24px;padding:0 10px;border-radius:6px;border:0;background:var(--tm-accentFill,#2f6fe6);color:var(--tm-onAccent,#fff)}`;document.head.appendChild(st);
  const el=document.createElement('div');el.className='clnp';el.hidden=true;el.setAttribute('role','dialog');el.setAttribute('aria-label','Follow the chord lane');document.body.appendChild(el);CLN.pan=el;
  el.addEventListener('click',e=>{const b=e.target.closest('button');if(!b)return;const t=S.tracks.find(x=>x.id===el.dataset.t);if(b.dataset.a==='x'){clnPanelClose();return}if(!t)return;
    if(b.dataset.m!=null){clnSetMode(t,b.dataset.m);clnPanelPaint()}else if(b.dataset.a==='rb'){pushUndo();delete t.chf.p;delete t.chf.cid;changed(true);dirty=true;clnPanelPaint()}});
  el.addEventListener('change',e=>{const s=e.target,t=S.tracks.find(x=>x.id===el.dataset.t);if(!t||!s.dataset.k)return;const k=s.dataset.k;let v=s.type==='checkbox'?s.checked:s.value;if(['o','st','ar','ao'].includes(k))v=+v;clnSetOpt(t,k,v);clnPanelPaint()});
  el.addEventListener('keydown',e=>{if(e.key==='Escape'){clnPanelClose();e.stopPropagation()}});return el}
function clnPanelClose(){if(CLN.pan)CLN.pan.hidden=true}
function clnPanelPaint(){const el=CLN.pan;if(!el||el.hidden)return;const t=S.tracks.find(x=>x.id===el.dataset.t);if(!t){clnPanelClose();return}const C=clnCfg(t),o=(L,v)=>L.map(([k,n])=>`<option value="${k}"${String(k)===String(v)?' selected':''}>${n}</option>`).join('');
  const sel=(k,L,v,lab)=>`<div class="row"><span>${lab}</span><select data-k="${k}">${o(L,v)}</select></div>`;let body='';
  if(C.m==='chords')body=sel('r',CLN.RH.map(x=>[x[0],x[1]]),C.r,'Rhythm')+sel('o',[[3,'Low (3)'],[4,'Middle (4)'],[5,'High (5)']],C.o,'Octave')+sel('st',[[0,'None'],[1,'Light'],[2,'Slow']],C.st,'Strum')+`<div class="row"><span>Voice leading</span><label><input type="checkbox" data-k="vl"${C.vl?' checked':''}> notes move as little as possible</label></div>`;
  else if(C.m==='bass')body=sel('b',CLN.BS.map(x=>[x[0],x[1]]),C.b,'Pattern')+sel('o',[[1,'Deep (1)'],[2,'Bass (2)'],[3,'High (3)']],C.o,'Octave');
  else if(C.m==='arp')body=sel('ad',CLN.AD,C.ad,'Direction')+sel('ar',CLN.AR,C.ar,'Rate')+sel('ao',[[1,'One octave'],[2,'Two octaves']],C.ao,'Range')+sel('o',[[3,'Low (3)'],[4,'Middle (4)'],[5,'High (5)']],C.o,'Octave')+`<div class="row"><span>Voice leading</span><label><input type="checkbox" data-k="vl"${C.vl?' checked':''}> stay close between chords</label></div>`;
  else if(C.m==='fit')body=sel('fs',CLN.FS,C.fs,'Fit')+'<div class="note">Your MIDI clips on this track are moved onto the chord that plays; the notes you wrote are kept, so Off brings them back.</div>';
  else body='<div class="note">Pick how this track plays the chord lane. It writes its own clip and rewrites it whenever the chords change; nothing extra runs while playing.</div>';
  if(t.chf&&t.chf.p&&C.m&&C.m!=='fit')body+='<div class="row"><span class="note" style="width:auto;flex:1">Paused: its clip was edited by hand.</span><button class="pri" data-a="rb">Rebuild</button></div>';
  if(!ftcList().length&&C.m)body+='<div class="note">The chord lane is empty: double-click it to add chords.</div>';
  el.innerHTML=`<div class="h"><b>Follow the chord lane · ${esc(t.name)}</b><button class="x" data-a="x" aria-label="Close" title="Close (Esc)">✕</button></div><div class="seg">${CLN.M.map(([k,n])=>`<button data-m="${k}" class="${k===C.m?'on':''}">${n}</button>`).join('')}</div>${body}`}
function clnPanel(t,mx,my){const el=clnPanelBuild(),z=ZOOM||1;el.dataset.t=t.id;el.hidden=false;const x=mx!=null?mx/z:(innerWidth/z-400)/2,y=my!=null?my/z:120;
  el.style.left=Math.max(4,Math.min(innerWidth/z-400,x))+'px';el.style.top=Math.max(4,Math.min(innerHeight/z-330,y))+'px';clnPanelPaint();if(UI.clnShow===false){UI.clnShow=true;saveUI();dirty=true}}
/* ---------- menus: track (Follow…), clip (chords from this clip) ---------- */
{const _tm=trackMenu;trackMenu=function(x,y,t){CLN.menu=clnOn()&&t&&t.kind==='inst'?{t,x,y}:null;try{return _tm.apply(this,arguments)}finally{CLN.menu=null}}}
{const _cm=clipMenu;clipMenu=function(x,y,t,c){CLN.cmenu=clnOn()&&c&&(Array.isArray(c.notes)?c.notes.length>0:!!c.buf)?{t,c}:null;try{return _cm.apply(this,arguments)}finally{CLN.cmenu=null}}}
{const _om=openMenu;openMenu=function(cx,cy,items){if(Array.isArray(items)){const M=CLN.menu,K=CLN.cmenu;
  if(M){CLN.menu=null;const C=clnCfg(M.t),nm=(CLN.M.find(x=>x[0]===C.m)||CLN.M[0])[1],it={label:'Follow the chord lane…',sub:C.m?'Now: '+nm+(M.t.chf.p?' (paused)':''):'Plays chords, a bass line or an arpeggio by itself, or fits its notes',act:()=>clnPanel(M.t,cx,cy)};
    const i=items.findIndex(o=>o&&o.label==='Add MIDI clip here');if(i>=0)items=items.slice(0,i+1).concat([it],items.slice(i+1))}
  if(K){CLN.cmenu=null;const it={label:'Chords from this clip → chord lane',sub:'Listens once and writes the chords it hears over the clip',act:()=>clnDetect(K.t,K.c)};let i=items.findIndex(o=>o&&o.label==='Open in piano roll');if(i<0&&items[0]&&items[0].head&&/audio clip/.test(items[0].head))i=0;if(i>=0)items=items.slice(0,i+1).concat([it],items.slice(i+1))}}
  return _om.call(this,cx,cy,items)}}
async function clnDetect(t,c){if(typeof gnmAnalyse!=='function'){toast('Chord detection is not available.');return}const au=!Array.isArray(c.notes),s={k:t.id+':'+c.id,t,c,au};if(au)toast('Listening to “'+(c.name||'clip')+'” for chords…');
  const an=await gnmAnalyse(s);const res=an&&gnmResult(an);if(!res||!res.chords.length){toast('No chords found in this clip.');return}const a=c.start,b=c.start+c.len;
  let L=ftcList().filter(x=>x.b+x.l<=a+1e-6||x.b>=b-1e-6);const add=[];for(const h of res.chords){const s0=Math.max(a,h.b),e0=Math.min(b,h.b+h.l);if(e0-s0<=1e-6)continue;const l=add[add.length-1];
    if(l&&l.r===h.r&&l.q===h.q&&Math.abs(l.b+l.l-s0)<1e-6)l.l=+(e0-l.b).toFixed(5);else add.push({b:+s0.toFixed(5),l:+(e0-s0).toFixed(5),r:h.r,q:h.q})}
  pushUndo();clnSetChords(L.concat(add));if(UI.clnShow===false){UI.clnShow=true;saveUI()}changed(false);dirty=true;try{if(FTC.open)ftcPaint()}catch(e){}
  toast('Chord lane: '+add.map(ftcName).slice(0,12).join(' ')+(add.length>12?' …':'')+' ('+add.length+' chords from “'+(c.name||'clip')+'”).')}
/* ---------- Push: melody pads fit the lane's chord while playing ---------- */
if(typeof cmbHarm==='function'){const _h=cmbHarm;cmbHarm=function(){try{if(clnOn()&&UI.clnPush!==false&&play.on&&!(CMB.hold&&CMB.hold.size)){const x=ftcAt(curDisp());if(x){const q=CLN_F2C[x.q]||x.q;return{r:x.r,q:(typeof cmbQ==='function'&&cmbQ(q)[0]===q)?q:(clnMinor(x.q)?'min':'maj'),o:4,inv:'a'}}}}catch(e){}return _h.apply(this,arguments)}}
/* ---------- chord window: show the lane; palette ---------- */
{const _o=ftcOpen;ftcOpen=function(){const r=_o.apply(this,arguments);try{const el=FTC.el;if(el&&!el._cln){el._cln=1;const row=document.createElement('label');row.className='row';row.style.gap='6px';row.innerHTML='<input type="checkbox" data-cln> Show the chords as a lane on the timeline';el.querySelector('.strip').after(row);
    row.querySelector('input').addEventListener('change',e=>{e.stopPropagation();clnShow(e.target.checked)})}const i=el&&el.querySelector('[data-cln]');if(i)i.checked=clnShown()}catch(e){}return r};FT_HOOKS.chords.open=ftcOpen}
try{XT_CMD_DYN.set('view.chordLane',{id:'view.chordLane',g:'view',l:'Chord lane on the timeline (show / hide)',run:()=>{clnShow(!clnShown());return true}});XT_CMD.map=null;XT_CMD.n=-1}catch(e){}
window.CLN_HOOKS={sync:clnSync,gen:clnGen,voice:clnVoice,hits:clnHits,fill:clnFill,place:clnPlace,detect:clnDetect,setMode:clnSetMode,panel:clnPanel,show:clnShow,height:clnLaneH,state:CLN};
/* ===== end task CLN ===== */
