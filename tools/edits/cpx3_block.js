/* ===================== task CPX 3 (Ilja, 11 Dec 2026, 01:54): the Capture window, redone. One timeline for the selected track's MIDI notes and
   the sound buffer, the newest moment at the right, both scrolling past while the window is open (nothing is drawn while it is closed).
   Drag across a lane to choose a part, and its button says "Keep this". The length is a drop-down (30 s to 5 min, 1 min by default); the
   web buffer keeps older audio smaller (see the al-retro worklet). The window never runs off the screen: it scrolls inside and moves up
   when More options opens. Look: matte panel, sunk-in screens with a dark top wall and a lit lip, lit keep buttons (the light engine's
   language). ===================== */
const C3={raf:0,last:0,ts:0,ro:null,sz:new Map(),sel:{midi:null,snd:null},dr:null,pt:0,lens:[[30,'30 seconds'],[60,'1 minute'],[120,'2 minutes'],[180,'3 minutes'],[300,'5 minutes']]};
function c3Fmt(s){s=Math.max(0,Math.round(s));return Math.floor(s/60)+':'+String(s%60).padStart(2,'0')}
function c3Track(){const id=typeof cpxTid==='function'?cpxTid():null;return S.tracks.find(t=>t.id===id)||null}
function c3Notes(){const t=c3Track();if(!t)return[];const a=performance.now()-RBUF.sec*1000-500,out=[];for(let i=RETRO.notes.length-1;i>=0;i--){const n=RETRO.notes[i];if(n.t1<a)break;if(n.tr.includes(t.id))out.push(n)}return out.reverse()}
function c3SelNotes(){const s=C3.sel.midi;if(!s)return[];const a=Math.min(s.a,s.b),b=Math.max(s.a,s.b);return c3Notes().filter(n=>n.t0>=a&&n.t0<=b)}
capOpen=function(){if(CAPP){capClose();return}const b=$('#bCap');if(!b)return;if(typeof cpxHistClose==='function')cpxHistClose();CAPP=document.createElement('div');CAPP.id='capPop';CAPP.className='c3';
  CAPP.innerHTML=`<h4><svg class="c3ic" viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="M4.2 7.2A6.8 6.8 0 1 1 3.3 11"/><path d="M2.6 4.4l1.6 2.9 3-1.2"/><circle cx="10.2" cy="10.6" r="2.9" fill="currentColor" stroke="none"/></svg>Capture what you just did<span class="cpq" tabindex="0">?<span>Fortuan 4:2:1 keeps what you play on the selected track and, when the sound buffer is on, what you hear, even when nothing was recording. Both lanes scroll past, the newest moment on the right.<br><br><b>Drag across a lane</b> to choose a part, then press <b>Keep this</b>. With nothing chosen, MIDI keeps your latest phrase and Sound keeps everything in the buffer. Double-click a lane to clear its choice.<br><br>The newest minute of sound is kept exactly as played; older sound is stored smaller, so 5 minutes use about half the memory.</span></span><button class="c3x" data-c3="x" title="Close" aria-label="Close">×</button></h4>
<div class="c3bar"><label>Remember <select id="c3Len">${C3.lens.map(([v,l])=>`<option value="${v}">${l}</option>`).join('')}</select></label><span class="c3src" role="group" aria-label="Sound from"><span>Sound from</span><button data-cps="off">Off</button><button data-cps="master">Master</button><button data-cps="in">Input</button></span></div>
<div class="c3lane" data-k="midi"><div class="c3lh"><i class="c3lamp"></i><b>MIDI</b><small id="c3Mi"></small><button class="c3k" data-c3="midi"></button></div><div class="c3well"><canvas class="c3cv" data-k="midi"></canvas></div></div>
<div class="c3lane" data-k="snd"><div class="c3lh"><i class="c3lamp"></i><b>Sound</b><small id="c3Si"></small><button class="c3k" data-c3="snd"></button></div><div class="c3well"><canvas class="c3cv" data-k="snd"></canvas></div></div>
<div class="c3ax"><span id="c3A0"></span><span>Drag across a lane to choose a part · double-click to clear</span><span>now</span></div>`;
  document.body.appendChild(CAPP);popPlace(CAPP,b);popDrag(CAPP,CAPP.querySelector('h4'));
  CAPP.addEventListener('click',capClick);CAPP.querySelector('#c3Len').addEventListener('change',e=>{capSetSec(+e.target.value);capPaint()});
  CAPP.addEventListener('toggle',()=>setTimeout(c3Fit,0),true);
  C3.ro=new ResizeObserver(es=>{for(const e of es)C3.sz.set(e.target.dataset.k,{w:e.contentRect.width,h:e.contentRect.height})});for(const cv of CAPP.querySelectorAll('.c3cv'))C3.ro.observe(cv);
  for(const cv of CAPP.querySelectorAll('.c3cv'))c3Wire(cv);
  setTimeout(()=>{document.addEventListener('pointerdown',capOut,true);c3Fit()},0);C3.sel.midi=C3.sel.snd=null;capPaint();c3Loop()};
/* keep the whole window on the screen (More options used to push it below the bottom edge) */
function c3Fit(){const P=CAPP;if(!P)return;const r=P.getBoundingClientRect(),sl=parseFloat(P.style.left)||1,zf=r.left>0&&sl?r.left/sl:1;if(r.bottom>innerHeight-8){const top=Math.max(8,innerHeight-8-r.height);P.style.top=top/zf+'px'}}
capClose=function(){if(CAPP){CAPP.remove();CAPP=null}clearInterval(CAPT);cancelAnimationFrame(C3.raf);C3.raf=0;if(C3.ro){C3.ro.disconnect();C3.ro=null}C3.sz.clear();document.removeEventListener('pointerdown',capOut,true)};
capDrawWave=function(){C3.ts=performance.now()};
capPaint=function(){if(typeof cpxPaint==='function')cpxPaint();const b=$('#bCap');if(b)b.classList.toggle('ls',!!RBUF.src);if(!CAPP)return;
  const t=c3Track(),G=c3SelNotes(),ph=capGroup().length,ns=c3Notes().length,src=RBUF.src,fill=Math.min(RBUF.sec,(RBUF.fill||0)*RBUF.sec);
  const l=$('#c3Len');if(l&&+l.value!==RBUF.sec){if(![...l.options].some(o=>+o.value===RBUF.sec))l.insertAdjacentHTML('beforeend',`<option value="${RBUF.sec}">${RBUF.sec} seconds</option>`);l.value=String(RBUF.sec)}
  for(const x of CAPP.querySelectorAll('[data-cps]'))x.classList.toggle('on',(x.dataset.cps==='off'&&!src)||x.dataset.cps===src);
  $('#c3Mi').textContent=(t?t.name+' · ':'')+(ns?ns+' note'+(ns>1?'s':'')+' in view':'play something on this track');
  $('#c3Si').textContent=src?(src==='in'?'your input':'the master')+(fill?' · '+c3Fmt(fill)+' kept':''):'off: choose Master or Input';
  const bm=CAPP.querySelector('[data-c3="midi"]'),bs=CAPP.querySelector('[data-c3="snd"]'),s=C3.sel.snd;
  bm.textContent=C3.sel.midi?(G.length?'Keep this · '+G.length+' note'+(G.length>1?'s':''):'No notes in this part'):ph?'Keep the last phrase · '+ph:'Nothing to keep';bm.disabled=C3.sel.midi?!G.length:!ph;bm.classList.toggle('lit',!!(C3.sel.midi&&G.length));
  bs.textContent=s?'Keep this · '+c3Fmt(Math.abs(s.b-s.a)/1000):src&&fill?'Keep all '+c3Fmt(fill):'Keep';bs.disabled=!src||!fill;bs.classList.toggle('lit',!!(s&&src));
  $('#c3A0').textContent='-'+c3Fmt(RBUF.sec)};
capClick=function(e){const b=e.target.closest('[data-c3],[data-cps]');if(!b)return;if(b.dataset.cps){const v=b.dataset.cps;if(v==='off')capStop();else capListen(v);return}
  const k=b.dataset.c3;if(k==='x'){capClose();return}if(k==='midi'){if(C3.sel.midi){c3KeepMidi()}else capMidi();capClose()}else if(k==='snd'){c3KeepSound();capClose()}};
function c3KeepMidi(){const G=c3SelNotes();if(!G.length)return;const C=capBuild(G);if(!C)return;const t0=c3Track();let t=t0&&t0.kind==='inst'?t0:C.src;if(!t){const c=curT();t=c&&c.kind==='inst'?c:S.tracks.find(x=>x.kind==='inst')}if(!t){toast('Add an instrument track first.');return}
  const start=C.at!=null?C.at:Math.floor(pos/4)*4;capInsert(C,t,start);toast(`Kept ${G.length} note${G.length>1?'s':''} on ${t.name} at bar ${Math.floor(start/4)+1}.`,{track:t.id})}
async function c3KeepSound(){if(!RBUF.node||!RBUF.src){toast('Turn on the sound buffer first.');return}const now=performance.now(),s=C3.sel.snd,fill=Math.min(RBUF.sec,(RBUF.fill||0)*RBUF.sec);
  const aAgo=s?Math.min(fill,(now-Math.min(s.a,s.b))/1000):fill,bAgo=s?Math.max(0,(now-Math.max(s.a,s.b))/1000):0;if(aAgo-bAgo<.05){toast('That part is too short to keep.');return}
  const sr=ctx.sampleRate,d=await new Promise(res=>{CAPRES=res;RBUF.node.port.postMessage({t:'get',n:Math.ceil(aAgo*sr)})});if(!d.L.length){toast('The buffer is still empty.');return}
  const cut=Math.min(d.L.length,Math.round(bAgo*sr)),L=d.L.subarray(0,d.L.length-cut),Rr=d.R.subarray(0,d.R.length-cut);if(!L.length){toast('Nothing was kept in that part.');return}
  let pk=0;for(let i=0;i<L.length;i+=7)pk=Math.max(pk,Math.abs(L[i]),Math.abs(Rr[i]));if(pk<1e-4){toast('That part is silent: nothing to keep.');return}
  const buf=ctx.createBuffer(2,L.length,sr);buf.copyToChannel(L,0);buf.copyToChannel(Rr,1);const id=addBuf(buf),lenB=buf.duration*S.bpm/60,start=Math.max(0,play.on?curDisp()-(L.length/sr+bAgo)*S.bpm/60:pos);
  pushUndo();const cur=curT(),at=cur&&S.tracks.includes(cur)?S.tracks.indexOf(cur)+1:S.tracks.length,nt=mkTrack('audio',null,RBUF.src==='in'?'Captured input':'Captured mix');S.tracks.splice(at,0,nt);
  nt.clips.push(mkClip({start,len:lenB,name:(RBUF.src==='in'?'Input':'Mix')+' · '+c3Fmt(buf.duration),buf:id,dur:buf.duration,gain:0,fi:0,fo:0}));selectTrack(nt.id);changed(true);toast(`Kept ${c3Fmt(buf.duration)} of sound as a clip on a new track.`)}
/* drag across a lane: the choice is kept in real time, so it scrolls along with what it holds */
function c3Wire(cv){const k=cv.dataset.k,ago=e=>{const r=cv.getBoundingClientRect();return clamp((r.right-e.clientX)/r.width,0,1)*RBUF.sec*1000};
  cv.addEventListener('pointerdown',e=>{if(e.button!==0)return;e.preventDefault();cv.setPointerCapture(e.pointerId);const now=performance.now(),t=now-ago(e);C3.dr={k,x0:e.clientX,a:t,moved:false};C3.sel[k]={a:t,b:t};capPaint()});
  cv.addEventListener('pointermove',e=>{const D=C3.dr;if(!D||D.k!==k)return;if(Math.abs(e.clientX-D.x0)>3)D.moved=true;C3.sel[k]={a:D.a,b:performance.now()-ago(e)};C3.pt++;if(C3.pt%3===0)capPaint()});
  const up=()=>{const D=C3.dr;if(!D||D.k!==k)return;C3.dr=null;if(!D.moved)C3.sel[k]=null;capPaint()};cv.addEventListener('pointerup',up);cv.addEventListener('pointercancel',up);
  cv.addEventListener('dblclick',()=>{C3.sel[k]=null;capPaint()})}
/* the loop runs only while the window is open: ~30 frames a second for the scroll, peaks asked for 7 times a second */
function c3Loop(){cancelAnimationFrame(C3.raf);const f=now=>{if(!CAPP){C3.raf=0;return}C3.raf=requestAnimationFrame(f);if(document.hidden||now-C3.last<32)return;C3.last=now;
  if(RBUF.node&&RBUF.src&&now-(C3.pq||0)>140){C3.pq=now;RBUF.node.port.postMessage({t:'peaks',b:Math.max(60,Math.min(900,Math.round((C3.sz.get('snd')||{w:300}).w/2)))})}
  c3DrawMidi(now);c3DrawSnd(now);if((C3.pp=(C3.pp||0)+1)%15===0)capPaint()};C3.raf=requestAnimationFrame(f)}
function c3Ctx(k){const cv=CAPP&&CAPP.querySelector(`.c3cv[data-k="${k}"]`),s=C3.sz.get(k);if(!cv||!s||!s.w)return null;const d=(devicePixelRatio||1)*(typeof ZOOM==='number'&&ZOOM>0?ZOOM:1),pw=Math.round(s.w*d),ph=Math.round(s.h*d);if(cv.width!==pw||cv.height!==ph){cv.width=pw;cv.height=ph}const g=cv.getContext('2d');g.setTransform(d,0,0,d,0,0);g.clearRect(0,0,s.w,s.h);return{g,w:s.w,h:s.h}}
function c3Grid(g,w,h,now){const sec=RBUF.sec,step=sec<=60?10:sec<=180?30:60;g.strokeStyle='rgba(255,255,255,.06)';g.lineWidth=1;g.beginPath();for(let s=step;s<sec;s+=step){const x=Math.round(w-s/sec*w)+.5;g.moveTo(x,0);g.lineTo(x,h)}g.stroke()}
function c3Sel(g,w,h,now,k,col){const s=C3.sel[k];if(!s)return;const sec=RBUF.sec*1000,X=t=>w-(now-t)/sec*w,x0=X(Math.min(s.a,s.b)),x1=X(Math.max(s.a,s.b));g.fillStyle='rgba(0,0,0,.45)';g.fillRect(0,0,Math.max(0,x0),h);g.fillRect(x1,0,Math.max(0,w-x1),h);
  g.fillStyle=col.replace('1)','.12)');g.fillRect(x0,0,x1-x0,h);g.fillStyle=col;g.fillRect(Math.round(x0),0,1.5,h);g.fillRect(Math.round(x1)-1,0,1.5,h)}
function c3DrawMidi(now){const c=c3Ctx('midi');if(!c)return;const{g,w,h}=c,sec=RBUF.sec*1000,X=t=>w-(now-t)/sec*w;c3Grid(g,w,h,now);const ns=c3Notes(),held=[],t=c3Track();
  if(t)for(const L of LIVE.values())if(L&&L.rt!=null&&L.hs&&L.hs.some(x=>x.t&&x.t.id===t.id))held.push({p:L.p,t0:L.rt,t1:now,v:L.v});
  const all=ns.concat(held);if(!all.length){g.fillStyle='rgba(255,255,255,.28)';g.font='11px Inter,system-ui,sans-serif';g.textAlign='center';g.fillText(t?'Notes you play on '+t.name+' appear here':'Select an instrument track',w/2,h/2+4);g.textAlign='left';return}
  let lo=127,hi=0;for(const n of all){if(n.p<lo)lo=n.p;if(n.p>hi)hi=n.p}if(hi-lo<12){const m=(hi+lo)/2;lo=Math.floor(m-6);hi=Math.ceil(m+6)}const rh=Math.max(1.5,Math.min(5,(h-8)/(hi-lo+1))),Y=p=>4+(hi-p)/(hi-lo+1)*(h-8);
  for(const n of all){const x0=X(n.t0),x1=X(n.t1);if(x1<0)continue;g.fillStyle=n.u?'rgba(62,207,142,.35)':'rgba(62,207,142,.95)';g.fillRect(x0,Y(n.p),Math.max(2,x1-x0),rh);g.fillStyle='rgba(210,255,235,.9)';g.fillRect(x0,Y(n.p),1,rh)}
  c3Sel(g,w,h,now,'midi','rgba(62,207,142,1)')}
function c3DrawSnd(now){const c=c3Ctx('snd');if(!c)return;const{g,w,h}=c;c3Grid(g,w,h,now);const P=RBUF.peaks,mid=h/2;
  if(!RBUF.src||!P||!P.length){g.fillStyle='rgba(255,255,255,.28)';g.font='11px Inter,system-ui,sans-serif';g.textAlign='center';g.fillText(RBUF.src?'Listening…':'The sound buffer is off',w/2,mid+4);g.textAlign='left';return}
  /* the newest snapshot of peaks, slid left by the time since it came, so the waves glide instead of jumping */
  const n=P.length,cw=w/n,sh=Math.min(cw*3,(now-(C3.ts||now))/(RBUF.sec*1000)*w),gr=g.createLinearGradient(0,0,0,h);gr.addColorStop(0,'rgba(255,138,128,.95)');gr.addColorStop(.5,'rgba(255,90,90,.75)');gr.addColorStop(1,'rgba(255,138,128,.95)');g.fillStyle=gr;
  g.beginPath();g.moveTo(-sh,mid);for(let i=0;i<n;i++){const a=Math.min(1,Math.pow(P[i],.7))*(mid-3);g.lineTo(i*cw+cw/2-sh,mid-a)}g.lineTo(w,mid);for(let i=n-1;i>=0;i--){const a=Math.min(1,Math.pow(P[i],.7))*(mid-3);g.lineTo(i*cw+cw/2-sh,mid+a)}g.closePath();g.fill();
  g.fillStyle='rgba(255,200,190,.35)';g.fillRect(0,mid-.5,w,1);const f=Math.min(1,RBUF.fill||0);if(f<1){g.fillStyle='rgba(0,0,0,.35)';g.fillRect(0,0,w*(1-f),h)}c3Sel(g,w,h,now,'snd','rgba(255,110,100,1)')}
const C3CSS=`#capPop.c3{width:540px;max-width:calc(100vw - 16px);max-height:calc(100vh - 16px);overflow:auto;padding:12px 14px 12px;gap:10px;border-radius:14px;background:linear-gradient(180deg,#24262f,#1a1b22 60%,#17181e);border:1px solid rgba(255,255,255,.11);box-shadow:inset 0 1px 0 rgba(255,255,255,.07),0 24px 60px rgba(0,0,0,.6),0 2px 6px rgba(0,0,0,.4)}
#capPop.c3 h4{gap:8px}#capPop.c3 .c3ic{width:18px;height:18px;color:#4cc9f0;flex:none}#capPop.c3 .cpq{margin-left:auto}#capPop.c3 .c3x{width:26px;min-height:26px;height:26px;padding:0;border-radius:7px;font-size:16px;line-height:1}
#capPop.c3 .c3bar{display:flex;align-items:center;gap:14px;flex-wrap:wrap;color:#9aa0b2;font-size:var(--fs1)}#capPop.c3 .c3bar label{display:flex;align-items:center;gap:7px}#capPop.c3 .c3bar select{min-height:26px}
#capPop.c3 .c3src{display:flex;align-items:center;gap:2px;margin-left:auto}#capPop.c3 .c3src>span{margin-right:6px}#capPop.c3 .c3src button{min-height:24px;padding:0 9px;font-size:var(--fs1);border-radius:6px}#capPop.c3 .c3src button.on{background:linear-gradient(#3b4560,#2c3448);border-color:#5b7cff;color:#fff;box-shadow:inset 0 1px 0 rgba(255,255,255,.18),0 0 8px rgba(91,124,255,.35)}
#capPop.c3 .c3lane{display:flex;flex-direction:column;gap:6px}#capPop.c3 .c3lh{display:flex;align-items:center;gap:8px}#capPop.c3 .c3lh b{font-weight:var(--fw6)}#capPop.c3 .c3lh small{color:#8d92a3;font-size:var(--fs1);min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
#capPop.c3 .c3lamp{width:7px;height:7px;border-radius:50%;flex:none;background:#3ecf8e;box-shadow:0 0 6px rgba(62,207,142,.8)}#capPop.c3 .c3lane[data-k="snd"] .c3lamp{background:#ff6a60;box-shadow:0 0 6px rgba(255,106,96,.8)}
#capPop.c3 .c3k{margin-left:auto;min-height:28px;padding:0 12px;border-radius:8px;white-space:nowrap;font-weight:var(--fw6);background:linear-gradient(#2c2f3a,#23252e);border:1px solid rgba(255,255,255,.12);box-shadow:inset 0 1px 0 rgba(255,255,255,.08),0 1px 2px rgba(0,0,0,.4)}
#capPop.c3 .c3k:disabled{opacity:.5}#capPop.c3 .c3lane[data-k="midi"] .c3k.lit{background:linear-gradient(#41b985,#2c8a60);border-color:#62e0a8;color:#04150d;box-shadow:inset 0 1px 0 rgba(255,255,255,.35),0 0 14px rgba(62,207,142,.45)}
#capPop.c3 .c3lane[data-k="snd"] .c3k.lit{background:linear-gradient(#ff7b70,#d9483f);border-color:#ff9d94;color:#1c0402;box-shadow:inset 0 1px 0 rgba(255,255,255,.35),0 0 14px rgba(255,106,96,.45)}
#capPop.c3 .c3well{border-radius:9px;padding:0;background:#0a0b10;box-shadow:inset 0 2px 3px rgba(0,0,0,.8),inset 0 -1px 0 rgba(255,255,255,.07),0 1px 0 rgba(255,255,255,.05);overflow:hidden}
#capPop.c3 .c3cv{display:block;width:100%;height:78px;background:transparent;border-radius:0;cursor:crosshair;touch-action:none}#capPop.c3 .c3lane[data-k="snd"] .c3cv{height:70px}
#capPop.c3 .c3ax{display:flex;justify-content:space-between;gap:8px;color:#6f7588;font-size:var(--fs1);margin-top:-4px}#capPop.c3 .c3ax span:nth-child(2){text-align:center;flex:1}
#capPop.c3 #st15More{padding:0;background:none;border:0;border-top:1px solid rgba(255,255,255,.07);border-radius:0;padding-top:8px}#capPop.c3 #st15More>summary{cursor:pointer;color:#9aa0b2;font-weight:var(--fw5);font-size:var(--fs1);list-style:none}#capPop.c3 #st15More>summary::before{content:'▸ ';}#capPop.c3 #st15More[open]>summary::before{content:'▾ '}
#capPop.c3 #st15More[open]{display:grid;grid-template-columns:1fr 1fr;gap:6px 12px}#capPop.c3 #st15More>summary{grid-column:1/3}#capPop.c3 #st15More .cprow{display:flex;flex-direction:column;gap:3px;font-size:var(--fs1);color:#9aa0b2}#capPop.c3 #st15More .cprow select{min-height:26px;width:100%}`;
{const st=document.createElement('style');st.textContent=C3CSS;document.head.appendChild(st)}
