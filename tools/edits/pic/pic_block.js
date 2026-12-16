/* ===== task PIC (Ilja 16 Dec 2026, 01:49-02:14 Brussels): the piano roll inside the clip. Plan: docs/pianoroll/in-clip-plan.md.
   Double-click a MIDI clip: the clip fills the width, its track grows to the visible height minus the tracks around it, the clip
   loops, and the SAME piano roll (#pr / prc, every tool, Quantize/Feel, velocity views, keys with note names) sits right on the row.
   Then move, zoom, scroll and select freely; only X (or Escape) leaves. Click another MIDI clip = edit that one (fits again);
   Shift-click = its notes as ghosts (only the picked ones; the Ghost tracks button is hidden here, it stays in the window).
   PIC 2 (Ilja 02:27): everything inside the clip: the box is the clip itself (keys tab + notes + velocity in one clip frame in the
   clip's colour, name in the top strip), the tool bar floats under it like the warp bar. Window button (separate, top right of the clip) = the old window; the window has "Back to clip"; UI.prHost remembers.
   Cost: no new canvas, loop, timer or observer. The box is placed only when its rectangle changes (a key compare in a drawArr
   wrapper); horizontal scroll/zoom only change PR.x/PR.ppb. Off: UI.picX=false. ===== */
const PIC={on:false,c:null,t:null,sv:null,lp:null,hu:0,cut:0,k:'',rk:'',r:null,pick:new Set(),pickA:new Set(),gh:null,dn:null,in:0,open:null,rz:null};
const PICBAR=44;/* the floating tool bar under the clip (like the warp bar) */
function picOk(){return UI.picX!==false}
function picHost(){return UI.prHost==='win'?'win':'clip'}
function picTi(){return PIC.t?S.tracks.indexOf(PIC.t):-1}
function picTallH(){if(PIC.hr)return Math.max(24,Math.round(PIC.hr*V.th));const L=laneH>0?laneH:600;return Math.max(160,Math.round((L-2*V.th-PICBAR)*picK()))}
/* PIC 9 (Ilja 02:59): the fit leaves some of the surroundings in view (UI.picFitK, 1 = full) */
function picK(){const k=+UI.picFitK;return k>.3&&k<=1?k:.8}/* room for the floating bar under the clip; PIC 6: after the fit the height is a ratio of V.th, so the normal (linked) zoom scales it like every track */
function picCvOk(){return !!(arr&&arr.clientWidth>40&&!(typeof clvOpen==='function'&&clvOpen()))}
/* the loop follows the clip, back to how it was on leave (same as warp) */
function picLoop(c){if(UI.picLoop===false)return;if(c){if(!PIC.lp)PIC.lp={on:!!S.loop,r:S.loopRange?Object.assign({},S.loopRange):null};S.loopRange={a:c.start,b:c.start+c.len};S.loop=true}
  else{if(!PIC.lp)return;S.loop=PIC.lp.on;S.loopRange=PIC.lp.r;PIC.lp=null}if(play.on){play.la=loopA();play.lb=loopB();play.lo=!!S.loop;play.past=false}try{syncTransportUI()}catch(e){}}
/* fit: the clip fills the width (room for the keys on the left), its track fills the height minus one track above and below */
function picFit(){const i=picTi(),c=PIC.c;if(i<0||!c)return;try{layoutRows();renderHeaders()}catch(e){}
  const w=Math.max(80,(arrW-KEYW-28)*picK());V.ppb=Math.min(600,Math.max(.5,w/Math.max(.25,c.len)));V.x=c.start-Math.max(KEYW+10,(arrW-w)/2)/V.ppb;
  PIC.fp=V.ppb;PIC.hr=0;PIC.hr=picTallH()/Math.max(1,V.th);try{layoutRows();renderHeaders()}catch(e){}
  const up=i>0?Math.min(TRY[i]-TRY[i-1],V.th*1.5):0;V.y=Math.max(0,TRY[i]-up-PICBAR);try{clampV()}catch(e){}if(typeof UVT==='object')UVT.force=1;dirty=true}
function picGhost(){if(!PIC.on)return;PR.ghost=PIC.pick.size>0;PR.ghostOff=new Set(S.tracks.filter(t=>!t.clips.some(q=>PIC.pick.has(q.id))).map(t=>t.id))}
function picEnter(t,c){if(!picOk()||!t||!c||!c.notes||!picCvOk())return false;const i=S.tracks.indexOf(t);if(i<0||!t.clips.includes(c))return false;
  try{if(typeof WZ==='object'&&WZ.on)wzLeave()}catch(e){}try{if(typeof OVW==='object'&&OVW.on)ovwLeave(null)}catch(e){}try{if(typeof CPT==='object'&&CPT.on)cptLeave()}catch(e){}
  if(!PIC.on){PIC.sv={x:V.x,ppb:V.ppb,y:V.y};PIC.gh={g:PR.ghost,o:new Set(PR.ghostOff)};PIC.pick.clear();PIC.pickA.clear();PIC.rhS=PR.rh}PIC.th0=0;
  PIC.pick.delete(c.id);PR.y-=PIC.cut;PIC.on=true;PIC.c=c;PIC.t=t;PIC.hu=0;PIC.hr=0;PIC.cut=0;PIC.k='';PIC.rk='';
  /* PIC 5 (Ilja 02:41): the velocity lane starts hidden the first time the clip piano roll opens; after that the app keeps whatever he left */
  if(!UI.picVel0){UI.picVel0=1;try{prvHideSet(true)}catch(e){UI.prvHide=true}try{saveUI()}catch(e){}}
  picLoop(c);picFit();PIC.in=1;try{PIC.open(t,c)}finally{PIC.in=0}
  const el=$('#pr');el.classList.add('prnoanim','pic','prcmp');el.classList.remove('float','full');document.body.classList.remove('prfull');document.body.classList.add('picOn');
  picUI();try{el.style.setProperty('--picC',c.color||t.color||'#5a9bff');}catch(e){}picGhost();try{prAll()}catch(e){}try{picHdr()}catch(e){}try{changed(false)}catch(e){}dirty=true;return true}
function picLeave(){if(!PIC.on)return;PIC.on=false;PIC.xa=null;if(PIC.phe){PIC.phe.style.display='none';PIC.phv=0}const el=$('#pr');el.classList.remove('pic','picUp','picIn');el.style.removeProperty('--picC');el.style.removeProperty('--picF');el.style.removeProperty('--picHd');PIC.fx=null;PIC.hd=null;document.body.classList.remove('picOn');
  for(const k of['left','top','width','height','visibility'])el.style[k]='';if(PIC.gh){PR.ghost=PIC.gh.g;PR.ghostOff=PIC.gh.o;PIC.gh=null}
  PR.y-=PIC.cut;PIC.cut=0;if(PIC.rhS){PR.y=PR.y*PIC.rhS/PR.rh;PR.rh=PIC.rhS;PIC.rhS=0}PIC.th0=0;picLoop(null);const sv=PIC.sv;PIC.sv=null;PIC.c=null;PIC.t=null;PIC.pick.clear();PIC.pickA.clear();PIC.hu=0;PIC.hr=0;PIC.k='';
  if(sv){V.x=sv.x;V.ppb=sv.ppb;V.y=sv.y}try{layoutRows();renderHeaders();picHdr()}catch(e){}if(typeof UVT==='object')UVT.force=1;try{changed(false)}catch(e){}dirty=true}
/* place the piano roll over the clip's row: it spans the whole grid width, so a sideways scroll or zoom only moves PR.x/PR.ppb */
/* PIC 17 (Ilja 04:23): undo/redo rebuild the song objects; follow the same clip and track by id instead of leaving */
function picRebind(){if(!PIC.on||!PIC.c)return;const o=prClip();if(o&&o.c.id===PIC.c.id&&(o.c!==PIC.c||o.t!==PIC.t)){PIC.c=o.c;PIC.t=o.t;PIC.k='';try{layoutRows();renderHeaders()}catch(e){}}}
function picSync(){if(!PIC.on)return;if(!PR.open){picLeave();return}picRebind();const c=PIC.c,i=picTi(),o=prClip();if(i<0||!o||o.c!==c||!picCvOk()){const e=$('#pr');if(e&&PR.open)closePR();else picLeave();return}
  const el=$('#pr'),z=ZOOM||1,rk=[arrW,laneH,z,innerWidth,innerHeight,AY].join('|');if(PIC.rk!==rk||!PIC.r){PIC.rk=rk;PIC.r=arr.getBoundingClientRect();PIC.vb=picVisBot()}
  /* PIC 5 (Ilja 02:38): the box is exactly the clip's body under its own header, at every zoom and scroll; the keys sit inside on
     the left, so the clip's visible beats are spread over the room right of them */
  const G=clipGeom(i,c),top0=G.by,y0=Math.max(top0,AY),y1=Math.min(G.y+G.h,AY+laneH),cut=y0-top0;
  /* PIC 8 (Ilja 02:56): linked zoom changes the key height in the same proportion as the track (the same key stays at the top) */
  if(!PIC.th0||Math.abs(PR.rh-PIC.rhL)>1e-6){PIC.th0=V.th;PIC.rh0=PR.rh}{const nr=clamp(PIC.rh0*V.th/PIC.th0,4,40);if(Math.abs(nr-PR.rh)>1e-6){PR.y=(PR.y-PIC.cut)*nr/PR.rh+PIC.cut;PR.rh=nr}PIC.rhL=PR.rh}
  if(cut!==PIC.cut){PR.y+=cut-PIC.cut;PIC.cut=cut}
  /* PIC 7 (Ilja 02:47): the keys sit just outside the clip on the left; the notes inside use the arrangement's own scale, so they line up
     exactly with every other clip (once the clip start is scrolled off, the keys stay at the grid's left edge over the clip) */
  const xa=Math.max(X0,G.x-KEYW),xb=Math.min(X0+arrW,G.x+G.w);
  PR.ppb=V.ppb;PR.x=c.off+(xa+KEYW-G.x)/V.ppb;const hd=Math.round(G.by-G.y)+'px';if(PIC.hd!==hd){PIC.hd=hd;el.style.setProperty('--picHd',hd)}const fx=Math.round(G.x-xa);if(fx!==PIC.fx){PIC.fx=fx;el.style.setProperty('--picF',(fx>=KEYW?fx:-9)+'px')}
  const L=PIC.r.left/z+xa,T=PIC.r.top/z+y0,W=xb-xa,H=y1-y0,vb=Math.min(AY+laneH,(PIC.vb-PIC.r.top)/z),nb=G.y+G.h+PICBAR>vb,dn=nb&&G.y-PICBAR-30>=AY,ins=nb&&!dn,nl=fx<KEYW?1:0,nr=G.x+G.w>X0+arrW+1?1:0,nt=cut>0?1:0,nbm=G.y+G.h>y1+1?1:0,k=[L,T,W,H,dn?1:ins?2:0,nl,nr,nt,nbm].map(v=>Math.round(v)).join('|');PIC.xa=xa;PIC.W=W;PIC.H=H;
  if(k!==PIC.k){PIC.k=k;if(H<60||W<KEYW+40)el.style.visibility='hidden';else{el.style.visibility='';el.style.left=Math.round(L)+'px';el.style.top=Math.round(T)+'px';el.style.width=Math.round(W)+'px';el.style.height=Math.round(H)+'px';el.classList.toggle('picUp',dn);el.classList.toggle('picIn',ins);el.classList.toggle('picNL',!!nl);el.classList.toggle('picNR',!!nr);el.classList.toggle('picNT',!!nt);el.classList.toggle('picNB',!!nbm);PIC.pk=''}}}
/* task PIP (Ilja 16 Dec): the arrangement playhead lies under the fixed #pr; a thin line inside #pr (moved only when its place changes) shows it over the notes, not over the keys */
{const _p=arrPH;arrPH=function(){const r=_p.apply(this,arguments);try{picPh()}catch(e){console.error('task PIP',e)}return r}}
function picPh(){let e=PIC.phe;if(!PIC.on||!PR.open||PIC.xa==null){if(e&&PIC.phv){e.style.display='none';PIC.phv=0}return}
  const el=document.getElementById('pr');if(!el)return;if(!e||!e.isConnected){e=PIC.phe=document.createElement('div');e.id='picPh';PIC.phv=0;PIC.pk='';el.appendChild(e)}
  const P=phCfg(),rel=X0+(curDisp()-V.x)*V.ppb-PIC.xa,x=Math.round(rel*4)/4;
  if(rel<KEYW-1||rel>PIC.W||el.style.visibility==='hidden'){if(PIC.phv){e.style.display='none';PIC.phv=0}return}
  const k=P.c+'|'+P.w+'|'+Math.round(PIC.H)+'|'+x;if(k===PIC.pk&&PIC.phv)return;PIC.pk=k;
  e.style.background=P.c;e.style.width=P.w+'px';e.style.height=Math.round(PIC.H)+'px';e.style.transform='translate3d('+x+'px,0,0)';if(!PIC.phv){e.style.display='block';PIC.phv=1}}
/* PIC 15 (Ilja 04:18): the lowest point still in view: the devices panel and the transport cover the arrangement's bottom */
function picVisBot(){let b=innerHeight;for(const id of['fx','tr','dockB']){const e=document.getElementById(id);if(!e||e.hidden)continue;const r=e.getBoundingClientRect();if(r.height>4&&r.width>40&&r.top>PIC.r.top+40&&r.top<b)b=r.top}return Math.min(b,PIC.r.bottom)}
/* the separate Window button, the window's Back to clip button and the height handle (made once) */
function picUI(){const el=$('#pr');if(!el)return;/* PIC 6: the ✕ was bound to the first closePR (onclick=closePR), so it skipped the leave */const cx=document.getElementById('prClose');if(cx&&!cx._pic){cx._pic=1;cx.onclick=e=>{closePR()}}
  if(!document.getElementById('picWin')){const b=document.createElement('button');b.id='picWin';b.type='button';b.title='Open this clip in the piano roll window';
    b.innerHTML='<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><rect x="2" y="3" width="12" height="10" rx="1.6"/><path d="M2 6h12"/></svg><span>Window</span>';
    b.onclick=e=>{e.stopPropagation();UI.prHost='win';saveUI();const o=prClip();picLeave();if(o){PIC.in=1;try{PIC.open(o.t,o.c)}finally{PIC.in=0}}};el.appendChild(b)}
  if(!document.getElementById('picBack')){const w=el.querySelector('.prwin');if(w){const b=document.createElement('button');b.id='picBack';b.type='button';b.title='Back to editing inside the clip';b.setAttribute('aria-label','Back to clip');
    b.innerHTML='<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><rect x="1.5" y="5" width="13" height="6" rx="1.4"/><path d="M4 8h3M9 8h3"/></svg>';
    b.onclick=e=>{e.stopPropagation();UI.prHost='clip';saveUI();const o=prClip();if(o&&!picEnter(o.t,o.c))toast('This clip is not in the arrangement view right now.')};w.insertBefore(b,w.firstChild)}}
}
/* the grown track's header grows with it (same as warp's wfxHdr) */
function picHdr(){const t=PIC.on&&PIC.t,L=picHdr,h=t?lgzTh(t):0,k=t&&h>V.th?t.id+'@'+h:'';
  if(L.k===k&&(!L.el||L.el.isConnected&&L.el.style.getPropertyValue('--th')===h+'px'))return;
  if(L.el&&L.el!==lgzHdr.el){L.el.style.removeProperty('--th');L.el.style.removeProperty('--mh');L.el.classList.remove('lgzbig')}L.el=null;L.k=k;
  if(k&&typeof hdrin!=='undefined'&&hdrin){const el=[...hdrin.children].find(e=>e.classList.contains('hdr')&&e.dataset&&e.dataset.id===String(t.id));
    if(el){el.style.setProperty('--th',h+'px');el.style.setProperty('--mh',Math.max(4,h-7)+'px');el.classList.add('lgzbig');L.el=el}else L.k=null}}
{const _h=lgzHdr;lgzHdr=function(){const r=_h.apply(this,arguments);try{picHdr()}catch(e){console.error('task PIC header',e)}return r}}
{const _lz=lgzTh;lgzTh=function(x){if(PIC.on&&PIC.t){const t=typeof x==='number'?S.tracks[x]:x;if(t===PIC.t)return picTallH()}return _lz.apply(this,arguments)}}
{const _o=openPR;PIC.open=_o;openPR=function(t,c){if(!PIC.in&&picOk()&&picHost()==='clip'&&c&&c.notes&&picEnter(t,c))return;if(PIC.on&&!PIC.in)picLeave();return _o.apply(this,arguments)}}
{const _c=closePR;closePR=function(){if(PIC.on)picLeave();return _c.apply(this,arguments)}}
{const _d=drawArr;drawArr=function(){const r=_d.apply(this,arguments);if(PIC.on)try{picSync()}catch(e){console.error('task PIC',e)}return r}}
{const _f=prDockFit;prDockFit=function(){if(PIC.on)return;return _f.apply(this,arguments)}}
{const _m=prCmpSync;prCmpSync=function(){if(PIC.on){const el=$('#pr');if(el&&!el.classList.contains('prcmp'))el.classList.add('prcmp');return}return _m.apply(this,arguments)}}
/* sideways wheel, Shift and Cmd/Ctrl (pinch) over the clip move or zoom the arrangement itself; a plain wheel still scrolls the notes up and down */
prc.addEventListener('wheel',e=>{if(!PIC.on)return;if(!(e.ctrlKey||e.metaKey||e.shiftKey||Math.abs(e.deltaX)>Math.abs(e.deltaY)))return;e.preventDefault();e.stopImmediatePropagation();
  arr.dispatchEvent(new WheelEvent('wheel',{deltaX:e.deltaX,deltaY:e.deltaY,deltaMode:e.deltaMode,clientX:e.clientX,clientY:e.clientY,ctrlKey:e.ctrlKey,metaKey:e.metaKey,shiftKey:e.shiftKey,altKey:e.altKey,bubbles:true,cancelable:true}))},{capture:true,passive:false});
/* a click on another MIDI clip edits that one; Shift-click shows it as ghost notes (again = off) */
/* PIC 16 (Ilja 04:19): a drag keeps the surface it started on: one started in the arrangement keeps moving the arrangement over the
   piano roll, one started in the piano roll stays in it (pointer capture for the press) */
arr.addEventListener('pointerdown',e=>{if(PIC.on&&UI.picCap!==false)try{arr.setPointerCapture(e.pointerId)}catch(er){}},true);
prc.addEventListener('pointerdown',e=>{if(PIC.on&&UI.picCap!==false)try{prc.setPointerCapture(e.pointerId)}catch(er){}},true);
arr.addEventListener('pointerdown',e=>{PIC.dn=null;if(!PIC.on||e.button!==0)return;const{x,y}=arrPt(e),H=arrHit(x,y);if(H&&H.c&&H.c!==PIC.c&&(H.c.notes||e.shiftKey&&H.c.buf))PIC.dn={x,y,c:H.c,t:H.t,sh:e.shiftKey}},true);
addEventListener('pointerup',e=>{const d=PIC.dn;PIC.dn=null;if(!d||!PIC.on)return;const{x,y}=arrPt(e);if(Math.hypot(x-d.x,y-d.y)>4)return;
  if(d.sh&&!d.c.notes){const A=PIC.pickA;if(A.has(d.c.id))A.delete(d.c.id);else A.add(d.c.id);dirty=true;return}
  if(d.sh){if(PIC.pick.has(d.c.id))PIC.pick.delete(d.c.id);else PIC.pick.add(d.c.id);picGhost();dirty=true;return}picEnter(d.t,d.c)},true);
/* PIC 3 (Ilja 02:34): the track's own header handles resize only this track while it is open, the normal way round
   (bottom edge down = taller, top edge up = taller); the shared all-track drag would have changed V.th, which shrank it */
addEventListener('pointerdown',e=>{if(!PIC.on||e.button!==0||!e.target.closest)return;const r=e.target.closest('#hdrin .rsz');if(!r)return;const ri=+r.dataset.ri,j=S.tracks.indexOf(PIC.t),top=r.classList.contains('top')&&ri===j||!r.classList.contains('top')&&ri===j-1;/* PIC 12 (Ilja 03:55): the line above the track (the upper track's bottom handle) is this track's top edge */
  if(ri!==j&&!top)return;
  e.preventDefault();e.stopImmediatePropagation();PIC.rz={y:e.clientY,h:lgzTh(j),vy:V.y,top};document.body.style.cursor='ns-resize'},true);
addEventListener('pointermove',e=>{const R=PIC.rz;if(!R||!PIC.on||!R.hasOwnProperty('top'))return;const dy=(e.clientY-R.y)/(ZOOM||1),L=laneH>0?laneH:600;
  const h=clamp(R.top?R.h-dy:R.h+dy,40,Math.max(120,L*1.5));PIC.hr=h/Math.max(1,V.th);if(R.top)V.y=Math.max(-L*.4,R.vy+(h-R.h));/* top edge follows the pointer, the bottom stays */try{layoutRows();renderHeaders();picHdr()}catch(er){}dirty=true},true);
addEventListener('pointerup',()=>{if(PIC.rz&&PIC.rz.hasOwnProperty('top')){PIC.rz=null;document.body.style.cursor=''}},true);
/* PIC 4 (Ilja 02:37): windows opened from the clip's floating bar (Generate, Voice, Quantize/Feel) stay on the screen: one check one frame
   after the click (no loop): if one runs off the bottom it goes above the bar, else it is pinned inside the screen and scrolls */
function picFitPop(){if(!PIC.on)return;const bar=document.querySelector('#pr.pic>.prbar');if(!bar)return;const z=ZOOM||1,vh=innerHeight,vw=innerWidth,br=bar.getBoundingClientRect();
  for(const el of[typeof FTG==='object'&&FTG.el,typeof FTVC==='object'&&FTVC.el,document.getElementById('feelP')]){if(!el||el.hidden||!el.isConnected)continue;const r=el.getBoundingClientRect();if(!r.height)continue;
    let T=r.top;if(r.bottom>vh-4){T=br.top-r.height-6>=4?br.top-r.height-6:Math.max(4,vh-4-r.height);if(r.height>vh-8){T=4;el.style.maxHeight=Math.floor((vh-8)/z)+'px';el.style.overflowY='auto'}}
    let X=r.left;if(r.right>vw-4)X=Math.max(4,vw-4-r.width);if(X<4)X=4;
    if(Math.abs(T-r.top)>.5)el.style.top=(el.offsetTop+(T-r.top)/z)+'px';if(Math.abs(X-r.left)>.5)el.style.left=(el.offsetLeft+(X-r.left)/z)+'px'}}
document.addEventListener('click',e=>{if(!PIC.on||!e.target.closest||!e.target.closest('#pr.pic>.prbar'))return;requestAnimationFrame(()=>{try{picFitPop()}catch(er){console.error('task PIC pop',er)}})},true);
/* PIC 5 (Ilja 02:38): in the clip the piano roll uses the arrangement's own theme colours (TH, follows every theme), so it reads as
   part of the song: rows in the track-lane colours, darker out-of-scale / black-key rows, velocity lane and edges in the base colour */
function picRow(deg,blk,sc){if(sc)return sc.includes(deg)?(deg===0?TH.g1||TH.laneSel:TH.laneSel):TH.lane0;return blk?TH.lane0:TH.laneSel}
function picBg(){return TH.bg||'#0c0c0f'}
{const _r=dsP1Row;dsP1Row=function(DQ,deg,col){if(PIC.on&&UI.picTheme!==false){const k=(((deg+PR.root)%12)+12)%12;return picRow(deg,[1,3,6,8,10].includes(k),DQ&&DQ.sc||SCALES[PR.scale])}return _r.apply(this,arguments)}}
{const _p=pnfRow;pnfRow=function(DQ,deg,blk,sc){if(PIC.on&&UI.picTheme!==false)return picRow(deg,blk,sc);return _p.apply(this,arguments)}}
/* PIC 6 (Ilja 02:45): warp and the clip piano roll are never open together: opening warp closes the clip piano roll first; its edits
   are already in the song (no Apply step) */
{const _w=wzEnter;wzEnter=function(c){if(PIC.on&&c&&!c.notes){try{closePR()}catch(e){picLeave()}}return _w.apply(this,arguments)}}
/* PIC 8 (Ilja 02:54): Shift-click audio clips = their waves behind the notes, at their real place in time (several allowed, again = off);
   the Velocity buttons sit right of the keys, the wave ghost button is gone here (the window keeps it) */
function picWaves(g,w,gh){if(!PIC.on||!PIC.pickA.size)return;const c=PIC.c,o=c.start-c.off;g.save();g.beginPath();g.rect(KEYW,PRUL,w-KEYW,gh-PRUL);g.clip();g.globalAlpha=.26;
  for(const t of S.tracks)for(const a of t.clips){if(!PIC.pickA.has(a.id)||a.notes||!srcView(a))continue;const x=KEYW+(a.start-o-PR.x)*PR.ppb,W=a.len*PR.ppb;if(x>w||x+W<KEYW)continue;
    try{miniWave(g,a,x,PRUL+2,W,gh-PRUL-4,t.color,KEYW,w)}catch(e){}}
  g.restore()}
{const _w=prvWaveBehind;prvWaveBehind=function(g,c,t,w,gh){const r=_w.apply(this,arguments);try{picWaves(g,w,gh)}catch(e){console.error('task PIC waves',e)}return r}}
{const _b=prvBtns;prvBtns=function(){const r=_b.apply(this,arguments);if(PIC.on){const L=(prc.offsetLeft+KEYW+4)+'px';for(const id of['prvHideB','prvShowB','prvSel']){const e=document.getElementById(id);if(e&&e.style.left!==L)e.style.left=L}}return r}}
/* PIC 10 (Ilja 03:49): no Overview while the clip piano roll is open; zoom has limits both ways like warp (out to 45 % of the fit,
   in to 8x), always linked so the keys keep their proportion (Ableton-style time-only zoom still zooms time only) */
function picZoomF(f){const fp=PIC.fp;if(!fp||f===1)return f;const lo=fp*.45,hi=fp*8;let p=V.ppb*f;if(f<1&&p<lo)p=Math.min(V.ppb,lo);if(f>1&&p>hi)p=Math.max(V.ppb,hi);return p/V.ppb}
{const _e=ovwEnter;ovwEnter=function(){if(PIC.on)return;return _e.apply(this,arguments)}}
{const _oz=ovzZoom;ovzZoom=function(z,th,fx,fy,beat,row){if(!PIC.on||UI.picZl===false)return _oz.apply(this,arguments);
  const lk=fx!==1&&Math.abs(fx-fy)<1e-9,g=picZoomF(fx);if(lk)fy=g;fx=g;OVW.limT=0;OVW.acc=0;if(fx===1&&fy===1)return;return z.call(th,fx,fy,beat,row)}}
/* PIC 11 (Ilja 03:51): no fade dots and no fade drag on the clip being edited */
{const _d=drawClip;drawClip=function(g,t,c,G,w){if(!PIC.on||c!==PIC.c)return _d.apply(this,arguments);PIC.dc=1;try{return _d.apply(this,arguments)}finally{PIC.dc=0}}}
{const _f=chlFadeH;chlFadeH=function(){if(PIC.dc)return;return _f.apply(this,arguments)}}
function picIsG(G){if(!PIC.on)return false;const i=picTi();if(i<0)return false;const H=clipGeom(i,PIC.c);return Math.abs(H.x-G.x)<.5&&Math.abs(H.w-G.w)<.5&&Math.abs(H.y-G.y)<.5}
{const _z=chlFz;chlFz=function(x,y,G){if(picIsG(G))return false;return _z.apply(this,arguments)}}
/* PIC 13 (Ilja 03:53): Fold, like Ableton: only the rows that hold notes. The button sits in the grey corner above the keys, in the
   clip and in the window; off at first, remembered (UI.prFold). PR.fd = {p: pitches top to bottom, r: row per pitch, k} */
function picFoldCalc(){const o=UI.prFold&&typeof prClip==='function'?prClip():null,c=o&&o.c;if(!c||!c.notes||!c.notes.length){if(PR.fd){PR.fd=null;try{clampPR()}catch(e){}}return}
  const set=new Set();for(const n of c.notes)set.add(n.p);const p=[...set].sort((a,b)=>b-a),k=p.join(',');if(PR.fd&&PR.fd.k===k)return;
  const r=new Float32Array(128).fill(-1e4);p.forEach((q,i)=>r[q]=i);PR.fd={p,r,k};try{clampPR()}catch(e){}}
function picFoldSet(on){UI.prFold=!!on;saveUI();PR.fd=null;picFoldCalc();const o=prClip(),c=o&&o.c;
  if(on)PR.y=0;else if(c&&c.notes&&c.notes.length){const hi=Math.max(...c.notes.map(n=>n.p)),gh=prc.clientHeight-VELH-PRUL;PR.y=(127-hi-1)*PR.rh-Math.max(0,gh*.15)}
  try{clampPR()}catch(e){}dirty=true;if(typeof prDirty!=='undefined')prDirty=true}
function picFoldBtn(){let b=document.getElementById('prFoldB');const P=prc.parentElement;if(!P)return;
  if(!b){b=document.createElement('button');b.id='prFoldB';b.type='button';b.title='Fold: show only the rows that hold notes';b.setAttribute('aria-label','Fold');b.textContent='Fold';b.onclick=e=>{e.stopPropagation();picFoldSet(!UI.prFold)};P.appendChild(b)}
  if(b.parentElement!==P)P.appendChild(b);const L=prc.offsetLeft+'px',T=prc.offsetTop+'px';if(b.style.left!==L)b.style.left=L;if(b.style.top!==T)b.style.top=T;
  const W=KEYW+'px',H=Math.max(14,PRUL-2)+'px';if(b.style.width!==W)b.style.width=W;if(b.style.height!==H)b.style.height=H;b.classList.toggle('on',!!UI.prFold)}
{const _d=drawPR;drawPR=function(){try{picFoldCalc()}catch(e){}return _d.apply(this,arguments)}}
{const _b=prvBtns;prvBtns=function(){const r=_b.apply(this,arguments);try{picFoldBtn()}catch(e){}return r}}
window.PIC_HOOKS={state:()=>({on:PIC.on,cid:PIC.c&&PIC.c.id,tid:PIC.t&&PIC.t.id,pick:[...PIC.pick],host:picHost(),k:PIC.k,cut:PIC.cut}),enter:picEnter,leave:()=>{if(PIC.on)closePR()}};
/* ===== end task PIC ===== */
