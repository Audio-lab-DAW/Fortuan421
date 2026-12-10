/* ===================== task CPX (Ilja, 10 Dec 2026, 17:57): a wider Capture button that says what it holds, flashes on every new note or
   knob move, and shows the selected track's last seconds as a tiny scrolling clip (notes + hairline automation). Each track keeps its own
   history: right-click the button to go back in time, pick a track, select takes and drag them onto the arrangement.
   v1.066 (Ilja, 21:41): no word on the button (icon, mini clip, count); the mini clip runs on its own clock per track that only moves while
   you play (it stops ~1.5 s after the last note or knob move, so nothing scrolls away) and its width is set in bars (seconds as an option).
   Cost: the mini clip draws only while something happened in its last 10 seconds (10 times a second), otherwise it is still. ===================== */
const CPX={par:[],pmax:4000,clk:new Map(),hold:1500,tid:undefined,fl:0,tm:0,pend:new Map(),pt:0,sel:new Set(),H:null,htid:null};
/* each track's play clock: it advances only while a note is held there or for CPX.hold ms after its last note or control move */
function cpxHeld(tid){for(const L of LIVE.values())if(L&&L.hs&&L.hs.some(x=>x.t&&x.t.id===tid))return true;return false}
function cpxClk(tid,now){now=now||performance.now();let c=CPX.clk.get(tid);if(!c){c={vt:0,lr:now,le:-1e9};CPX.clk.set(tid,c)}const end=cpxHeld(tid)?now:Math.min(now,c.le+CPX.hold);if(end>c.lr)c.vt+=end-c.lr;c.lr=now;return c}
function cpxWinMs(){const u=UI.cpxWu||'bars',n=UI.cpxWn||(u==='bars'?4:10);return u==='bars'?n*4*60000/Math.max(20,S.bpm||120):n*1000}
/* every note that starts sounding (keyboard, MIDI, Push, pads) is stamped, so the capture and the history see all of them */
{const _set=LIVE.set.bind(LIVE);LIVE.set=function(k,v){if(v&&typeof v==='object'&&v.rt==null&&!LIVE.has(k)){v.rt=performance.now();v.rb=play.on&&!play.counting?curDisp():null}const isNew=v&&v.hs&&!LIVE.has(k);if(isNew){const now=performance.now();v.cv={};for(const x of v.hs){if(!x.t)continue;const c=cpxClk(x.t.id,now);v.cv[x.t.id]=c.vt;c.le=now}}const r=_set(k,v);if(isNew)cpxEv(v.hs.map(x=>x.t&&x.t.id));return r}}
/* when a note really stops, its end is stamped on each track's clock (sustained notes stop later) */
{const _off2=noteOff;noteOff=function(key){const L=LIVE.get(key);const r=_off2.apply(this,arguments);if(L&&L.cv&&!LIVE.has(key)){const now=performance.now(),cv={};for(const tid in L.cv){const c=cpxClk(tid,now);cv[tid]=[L.cv[tid],c.vt];c.le=now}L.cve=cv;const N=RETRO.notes;for(let i=N.length-1;i>=Math.max(0,N.length-8);i--)if(N[i].t0===L.rt&&N[i].p===L.p){N[i].cv=cv;break}cpxWake()}return r}}
function cpxTid(){const t=curT&&curT();return t&&S.tracks.includes(t)?t.id:(S.tracks[0]&&S.tracks[0].id)}
function cpxTrack(id){return S.tracks.find(t=>t.id===id)||null}
/* a knob, fader or slider moved by hand: which track it belongs to */
function cpxOwner(id){if(!id||id==='ms')return null;const p=String(id).split(':');return S.tracks.find(t=>p.includes(String(t.id)))||(id.startsWith('fx:')?(curT&&curT()):null)}
function cpxParQ(id){if(!id)return;CPX.pend.set(id,1);if(!CPX.pt)CPX.pt=setTimeout(cpxParFlush,40)}
function cpxParFlush(){CPX.pt=0;const now=performance.now();for(const id of CPX.pend.keys()){const C=CT.get(id),t=cpxOwner(id);if(!C||!t||!C.spec||!C.get||!S.tracks.includes(t))continue;let n;try{n=C.spec.n(C.get())}catch(e){continue}if(!isFinite(n))continue;
  const lb=C.label||id.split(':').pop(),k=t.id+'|'+lb,L=CPX.par,last=L.length&&L[L.length-1];if(last&&last.k===k&&Math.abs(last.n-n)<.002)continue;const ck=cpxClk(t.id,now);L.push({tr:t.id,k,lb,n,t:now,v:ck.vt});ck.le=now;if(L.length>CPX.pmax)L.splice(0,L.length-CPX.pmax);cpxEv([t.id])}CPX.pend.clear()}
document.addEventListener('pointermove',()=>{if(typeof cd==='object'&&cd&&cd.el)cpxParQ(cd.el.dataset.c)},{passive:true});
document.addEventListener('wheel',e=>{const el=e.target.closest&&e.target.closest('[data-c]');if(el)cpxParQ(el.dataset.c)},{passive:true});
document.addEventListener('dblclick',e=>{const el=e.target.closest&&e.target.closest('[data-c]');if(el)cpxParQ(el.dataset.c)});
/* something new for these tracks: flash (two alternating animations, so no layout is forced) and wake the mini clip */
function cpxEv(ids){const tid=cpxTid();if(!ids||!ids.includes(tid))return;CPX.dirty=1;const b=$('#bCap');if(b){CPX.fl^=1;b.classList.remove(CPX.fl?'cpxFb':'cpxFa');b.classList.add(CPX.fl?'cpxFa':'cpxFb')}cpxWake()}
function cpxWake(){if(!CPX.tm)CPX.tm=setTimeout(cpxTick,16)}
function cpxTick(){CPX.tm=0;const live=cpxDraw();if(CPX.dirty){CPX.dirty=0;cpxText()}if(live&&!document.hidden)CPX.tm=setTimeout(cpxTick,100)}
/* the history of one track, cut into takes at silences (the same gap as the capture uses) */
function cpxEvents(tid){const ns=RETRO.notes.filter(n=>n.tr.includes(tid)),ps=CPX.par.filter(p=>p.tr===tid);return{ns,ps}}
function cpxTakes(tid){const{ns,ps}=cpxEvents(tid),gap=(UI.capGap||10)*1000,E=[];for(const n of ns)E.push({a:n.t0,b:n.t1,n});for(const p of ps)E.push({a:p.t,b:p.t,p});E.sort((x,y)=>x.a-y.a);const out=[];let cur=null;
  for(const e of E){if(!cur||e.a-cur.b>gap){cur={a:e.a,b:e.b,notes:[],pars:[]};out.push(cur)}cur.b=Math.max(cur.b,e.b);if(e.n)cur.notes.push(e.n);else cur.pars.push(e.p)}
  for(const T of out){T.used=T.notes.length&&T.notes.every(n=>n.u);T.keys=[...new Set(T.pars.map(p=>p.lb))]}return out.reverse()}
const CPXCOL=['#ffb36b','#7fd0ff','#c49bff','#ff8fb1','#9be38a','#ffd76b'];
function cpxKeyCol(k,ks){return CPXCOL[ks.indexOf(k)%CPXCOL.length]}
/* draw notes + hairlines between times a..b into g (w x h) */
function cpxPaintClip(g,w,h,a,b,ns,ps,held){const span=Math.max(1,b-a),X=t=>(t-a)/span*w;let lo=1e9,hi=-1e9;for(const n of ns){lo=Math.min(lo,n.p);hi=Math.max(hi,n.p)}for(const L of held){lo=Math.min(lo,L.p);hi=Math.max(hi,L.p)}
  if(hi<lo){lo=60;hi=72}if(hi-lo<12){const m=(hi+lo)/2;lo=m-6;hi=m+6}const Y=p=>2+(1-(p-lo)/(hi-lo))*(h-6);
  const ks=[...new Set(ps.map(p=>p.k))];g.lineWidth=1;for(const k of ks){const P=ps.filter(p=>p.k===k);if(!P.length)continue;g.strokeStyle=cpxKeyCol(k,ks);g.globalAlpha=.8;g.beginPath();let first=true;for(const p of P){const x=X(p.t),y=1+(1-p.n)*(h-2);if(first){g.moveTo(Math.max(0,x),y);first=false}else g.lineTo(x,y)}g.lineTo(Math.min(w,X(b)),1+(1-P[P.length-1].n)*(h-2));g.stroke()}
  g.globalAlpha=1;g.fillStyle='#8ff0c0';for(const n of ns){const x=X(n.t0),x2=X(n.t1);g.fillRect(x,Y(n.p)-1,Math.max(1.5,x2-x),2)}g.fillStyle='#d4ffe9';for(const L of held){const x=X(L.rt);g.fillRect(x,Y(L.p)-1,Math.max(1.5,w-x),2)}}
function cpxDraw(){const cv=$('#bCap .cpxV');if(!cv)return false;const z=(typeof ZOOM==='number'&&ZOOM>0?ZOOM:1)*(devicePixelRatio||1),W=72,H=22,pw=Math.round(W*z),ph=Math.round(H*z);if(cv.width!==pw||cv.height!==ph){cv.width=pw;cv.height=ph}
  const g=cv.getContext('2d');g.setTransform(z,0,0,z,0,0);g.clearRect(0,0,W,H);const tid=cpxTid(),now=performance.now(),ck=cpxClk(tid,now),win=cpxWinMs(),b=ck.vt,a=b-win;
  const ns=[],held=[];for(let i=RETRO.notes.length-1,k=0;i>=0&&k<400;i--,k++){const n=RETRO.notes[i],q=n.cv&&n.cv[tid];if(!q)continue;if(q[1]<a)break;ns.push({p:n.p,t0:q[0],t1:q[1]})}
  for(const L of LIVE.values())if(L&&L.cv&&L.cv[tid]!=null)held.push({p:L.p,rt:L.cv[tid]});
  const ps=[],before=new Map();for(const p of CPX.par){if(p.tr!==tid||p.v==null)continue;const q={k:p.k,n:p.n,t:p.v};if(q.t<a){before.set(p.k,q);continue}ps.push(q)}
  for(const p of before.values())if(ps.some(q=>q.k===p.k))ps.unshift({...p,t:a});
  /* bar lines (or second lines) so the picture reads like a clip */
  const step=(UI.cpxWu||'bars')==='bars'?4*60000/Math.max(20,S.bpm||120):1000;g.strokeStyle='rgba(255,255,255,.08)';g.beginPath();for(let t=Math.ceil(a/step)*step;t<b;t+=step){const x=Math.round((t-a)/win*W)+.5;g.moveTo(x,2);g.lineTo(x,H-2)}g.stroke();
  cpxPaintClip(g,W,H,a,b,ns,ps,held);return held.length>0||now<ck.le+CPX.hold+50}
/* the words on the button: which track, how many notes and moved controls are waiting */
function cpxText(){const b=$('#bCap');if(!b)return;const tid=cpxTid(),t=cpxTrack(tid),T=cpxTakes(tid)[0],n=capGroup(tid).length,k=T&&!T.used?T.keys.length:0;
  const c=b.querySelector('.cpxC'),s2=n>999?'999+':n?String(n):'';if(c.textContent!==s2)c.textContent=s2;b.classList.toggle('cpxHas',!!(n||k));
  const tt=(t?t.name+': ':'')+(n||k?(n?n+' note'+(n>1?'s':''):'')+(n&&k?' and ':'')+(k?k+' control'+(k>1?'s':'')+' moved':'')+' waiting':'nothing played yet')+'. Click for the panel, drag onto the arrangement to place it, right-click for history and options. ⇧⌘C captures straight away.';if(b.title!==tt)b.title=tt}
function cpxPaint(){cpxText();cpxDraw();if(CPX.H)cpxHistDraw()}
/* follow the selected track */
setInterval(()=>{if(document.hidden)return;const t=cpxTid();if(t!==CPX.tid){CPX.tid=t;CPX.dirty=1;cpxWake()}},300);
{const b=$('#bCap');if(b&&!b.querySelector('.cpxV')){b.insertAdjacentHTML('beforeend','<canvas class="cpxV" aria-hidden="true"></canvas><small class="cpxC"></small>');setTimeout(cpxPaint,0)}}
const CPXCSS=`#tr .cb #bCap{width:auto!important;min-width:0;display:flex;align-items:center;gap:6px;padding:0 6px 0 6px;justify-content:flex-start;overflow:hidden;position:relative}
#bCap .cpn{display:none!important}#bCap .cpi{flex:none}
#bCap .cpxC{font:var(--fw6) var(--fs1) var(--ffu);color:#8a93a6;white-space:nowrap;font-variant-numeric:tabular-nums;min-width:1.4em;text-align:left}#bCap .cpxC:empty{display:none}#bCap.cpxHas .cpxC{color:#3ecf8e}
#bCap .cpxV{flex:none;width:72px;height:22px;border-radius:4px;background:rgba(0,0,0,.35);box-shadow:inset 0 0 0 1px rgba(255,255,255,.07)}
#bCap::after{content:'';position:absolute;inset:0;border-radius:inherit;background:#3ecf8e;opacity:0;pointer-events:none}
#bCap.cpxFa::after{animation:cpxFa .26s ease-out}#bCap.cpxFb::after{animation:cpxFb .26s ease-out}@keyframes cpxFa{0%{opacity:.38}100%{opacity:0}}@keyframes cpxFb{0%{opacity:.38}100%{opacity:0}}
#cpxH{position:fixed;z-index:9400;width:420px;max-height:min(560px,80vh);padding:12px;border-radius:14px;background:rgba(19,20,27,.98);border:1px solid rgba(255,255,255,.14);box-shadow:0 20px 60px rgba(0,0,0,.65);color:#d9dce6;font-size:var(--fs2);display:flex;flex-direction:column;gap:10px}
#cpxH h4{margin:0;font-size:var(--fs3);display:flex;align-items:center;gap:8px}#cpxH h4 select{margin-left:auto;max-width:170px}#cpxH h4 button{min-height:26px;padding:0 8px}
#cpxH .cpxL{overflow:auto;display:flex;flex-direction:column;gap:6px;min-height:60px}#cpxH .cpxE{color:#8d92a3;padding:18px 6px;text-align:center;line-height:1.45}
#cpxH .cpxK{border-radius:9px;padding:6px 8px;background:rgba(255,255,255,.04);border:1px solid rgba(255,255,255,.08);cursor:grab;user-select:none}#cpxH .cpxK:hover{border-color:rgba(255,255,255,.2)}
#cpxH .cpxK.on{border-color:#3ecf8e;background:rgba(62,207,142,.1)}#cpxH .cpxK canvas{display:block;width:100%;height:40px;border-radius:5px;background:#0b0c11;pointer-events:none}
#cpxH .cpxM{display:flex;gap:8px;align-items:baseline;margin-top:4px;color:#9aa0b2;font-size:var(--fs1)}#cpxH .cpxM b{color:#d9dce6;font-weight:var(--fw6)}#cpxH .cpxM i{margin-left:auto;font-style:normal;color:#6f7588}#cpxH .cpxM .pl{color:#3ecf8e}
#cpxH .cpxF{display:flex;gap:6px;align-items:center;color:#8d92a3;font-size:var(--fs1)}#cpxH .cpxF button{margin-left:auto;min-height:28px}#cpxH .cpxF .pri{background:#2f6fe0;border-color:#4c8dff;color:#fff}#cpxH .cpxF button+button{margin-left:0}`;
{const st=document.createElement('style');st.textContent=CPXCSS;document.head.appendChild(st)}
/* ---------- history popover (right-click; Ilja asked for this over the old jump to Settings) ---------- */
addEventListener('contextmenu',e=>{const b=e.target.closest&&e.target.closest('#bCap');if(!b)return;e.preventDefault();e.stopImmediatePropagation();cpxHistOpen()},true);
function cpxAgo(t){const s=Math.max(0,(performance.now()-t)/1000);return s<60?Math.round(s)+' s ago':s<3600?Math.round(s/60)+' min ago':Math.round(s/3600)+' h ago'}
function cpxHistOpen(){if(CPX.H){cpxHistClose();return}const b=$('#bCap');if(!b)return;if(typeof capClose==='function')capClose();CPX.htid=cpxTid();CPX.sel.clear();const P=document.createElement('div');P.id='cpxH';CPX.H=P;
  P.innerHTML=`<h4>Capture history<select class="cpxS" title="Each track keeps what was played and moved on it"></select><button data-cx="opt" title="Capture options">⋯</button></h4><div class="cpxL"></div><div class="cpxF"><span class="cpxI"></span><button data-cx="place" class="pri">Place at playhead</button></div>`;
  document.body.appendChild(P);popPlace(P,b);popDrag(P,P.querySelector('h4'));
  P.querySelector('.cpxS').addEventListener('change',e=>{CPX.htid=e.target.value;CPX.sel.clear();cpxHistDraw()});
  P.addEventListener('click',e=>{const x=e.target.closest('[data-cx]');if(x){if(x.dataset.cx==='opt'){const r=x.getBoundingClientRect();capMenu(r.left/ZOOM,r.bottom/ZOOM)}else if(x.dataset.cx==='place')cpxPlace();return}
    const k=e.target.closest('.cpxK');if(!k||k._drag)return;const i=+k.dataset.i;if(e.shiftKey||e.metaKey||e.ctrlKey){CPX.sel.has(i)?CPX.sel.delete(i):CPX.sel.add(i)}else{const only=CPX.sel.size===1&&CPX.sel.has(i);CPX.sel.clear();if(!only)CPX.sel.add(i)}cpxHistSel()});
  cpxHistDragWire(P);setTimeout(()=>document.addEventListener('pointerdown',cpxHistOut,true),0);cpxHistDraw()}
function cpxHistOut(e){if(CPX.H&&!CPX.H.contains(e.target)&&!e.target.closest('#bCap,#ctxm'))cpxHistClose()}
function cpxHistClose(){if(CPX.H){CPX.H.remove();CPX.H=null}document.removeEventListener('pointerdown',cpxHistOut,true)}
function cpxHistDraw(){const P=CPX.H;if(!P)return;const s=P.querySelector('.cpxS'),ids=new Set([...RETRO.notes.flatMap(n=>n.tr),...CPX.par.map(p=>p.tr)]);
  const opts=S.tracks.filter(t=>ids.has(t.id)||t.id===CPX.htid).map(t=>`<option value="${esc(t.id)}"${t.id===CPX.htid?' selected':''}>${esc(t.name)}</option>`).join('');if(s.innerHTML!==opts)s.innerHTML=opts;
  const T=CPX.T=cpxTakes(CPX.htid),L=P.querySelector('.cpxL');
  if(!T.length){L.innerHTML=`<div class="cpxE">Nothing played or moved on this track yet.<br>Everything you play or turn here is kept, even when nothing is recording.</div>`}
  else{L.innerHTML=T.slice(0,40).map((x,i)=>`<div class="cpxK${CPX.sel.has(i)?' on':''}" data-i="${i}" title="Click to select (Shift for more), drag onto the arrangement to place it"><canvas></canvas><div class="cpxM"><b>${x.notes.length} note${x.notes.length===1?'':'s'}</b><span>${(UI.cpxWu||'bars')==='bars'?Math.max(1,Math.round((x.b-x.a)/1000*Math.max(20,S.bpm||120)/240))+' bar'+(Math.round((x.b-x.a)/1000*Math.max(20,S.bpm||120)/240)>1?'s':''):((x.b-x.a)/1000).toFixed(1)+' s'}</span>${x.keys.length?`<span>${esc(x.keys.slice(0,3).join(', '))}${x.keys.length>3?' +'+(x.keys.length-3):''}</span>`:''}${x.used?'<span class="pl">placed</span>':''}<i>${cpxAgo(x.b)}</i></div></div>`).join('');
    L.querySelectorAll('.cpxK').forEach(k=>{const x=T[+k.dataset.i],cv=k.querySelector('canvas');const{g,w,h}=fit(cv);g.clearRect(0,0,w,h);const pad=(x.b-x.a)*.04+200;cpxPaintClip(g,w,h,x.a-pad,x.b+pad,x.notes,x.pars,[])})}
  cpxHistSel()}
function cpxHistSel(){const P=CPX.H;if(!P)return;P.querySelectorAll('.cpxK').forEach(k=>k.classList.toggle('on',CPX.sel.has(+k.dataset.i)));const G=cpxSelNotes();P.querySelector('.cpxI').textContent=CPX.sel.size?CPX.sel.size+' selected · '+G.length+' notes':'Select takes, or drag one onto the arrangement';P.querySelector('[data-cx="place"]').disabled=!G.length}
function cpxSelNotes(extra){const T=CPX.T||[],ix=new Set(CPX.sel);if(extra!=null)ix.add(extra);return[...ix].flatMap(i=>T[i]?T[i].notes:[]).sort((a,b)=>a.t0-b.t0)}
function cpxBuildFor(G){if(!G.length)return null;const C=capBuild(G);if(!C)return null;const t=cpxTrack(CPX.htid);if(t&&t.kind==='inst')C.src=t;return C}
function cpxPlace(){const C=cpxBuildFor(cpxSelNotes());if(!C){toast('Select a take with notes first.');return}let t=C.src;if(!t){const c=curT();t=c&&c.kind==='inst'?c:S.tracks.find(x=>x.kind==='inst')}if(!t){toast('Add an instrument track first.');return}
  const start=Math.floor(pos/4)*4;capInsert(C,t,start);toast(`Placed ${C.G.length} captured notes on ${t.name} at bar ${Math.floor(start/4)+1}.`,{track:t.id});cpxHistDraw()}
/* drag a take (or the selected takes) onto the arrangement, with the same ghost clip as the button */
function cpxHistDragWire(P){let d=null;P.addEventListener('pointerdown',e=>{const k=e.target.closest('.cpxK');if(!k||e.button!==0)return;k._drag=false;d={k,x:e.clientX,y:e.clientY,i:+k.dataset.i,on:false,id:e.pointerId}});
  P.addEventListener('pointermove',e=>{if(!d)return;if(!d.on&&Math.hypot(e.clientX-d.x,e.clientY-d.y)>6){const G=CPX.sel.has(d.i)?cpxSelNotes():(CPX.T[d.i]?CPX.T[d.i].notes.slice():[]),C=cpxBuildFor(G);
      if(!C){d=null;toast('This take has no notes to place (only control moves).');return}d.on=capDragStart(e,C);d.k._drag=true;try{d.k.setPointerCapture(d.id)}catch(x){}P.style.visibility='hidden'}else if(d.on)capDragMove(e)});
  const up=e=>{if(!d)return;const was=d.on,k=d.k;d=null;if(was){P.style.visibility='';capDragEnd(e);setTimeout(()=>{k._drag=false;cpxHistDraw()},0)}};P.addEventListener('pointerup',up);
  P.addEventListener('pointercancel',()=>{if(d&&d.on&&CAPDRAG){CAPDRAG.gh.remove();CAPDRAG=null;dirty=true}P.style.visibility='';d=null})}
/* the mini clip's width: bars by default, seconds as an option (in the Capture options menu) */
{const _cm=capMenu;capMenu=function(x,y){const _om=openMenu;openMenu=function(cx,cy,items){openMenu=_om;const u=UI.cpxWu||'bars',n=UI.cpxWn||(u==='bars'?4:10),set=(uu,nn)=>{UI.cpxWu=uu;UI.cpxWn=nn;saveUI();cpxWake()};
  const add=[{head:'Mini clip on the button shows'},...[1,2,4,8].map(v=>({label:v+' bar'+(v>1?'s':''),check:u==='bars'&&n===v,act:()=>set('bars',v)})),...[5,10,20].map(v=>({label:v+' seconds',check:u==='sec'&&n===v,act:()=>set('sec',v)}))];
  const i=items.findIndex(it=>it&&it.head==='Quantize the capture');if(i>0)items.splice(i,0,...add);else items.push('-',...add);return _om.call(this,cx,cy,items)};try{return _cm.apply(this,arguments)}finally{openMenu=_om}}}
