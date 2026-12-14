/* ===== task CLG (Ilja, 14 Dec): Where it clipped, the clipping map =====
   Right-click Mixer > Where it clipped (clfShow, task CLF) opens CLG.open. A miniature of the song: the tracks and their clips on top,
   the master's waveform at the bottom, a red dot on top of the waveform for every place that clipped (merged per track and bar, with
   how many times), and a red mark on the clip that clipped. Clicking a dot or a row jumps the arrangement there, selects the track and
   opens the Mixer on exactly that strip.
   Cost: the clip events are the ones the meters already log (NI_clipSeen, max 200 per session, merged); the master waveform is one byte
   per quarter beat written by meters() while playing (clgRec: one array write per frame, at most 16 KB, typically 1-3 KB). Nothing runs
   while the window is closed; when open it draws one canvas on open, on resize, on hover and (at most twice a second) on a new event.
   Kept for the session per song, cleared only by the Clear button (NI_clipClearAll). UI.clgX=false = the older explain card. */
const CLG=window.CLG=window.CLG||{};Object.assign(CLG,{el:null,cv:null,pj:null,wv:null,wp:null,pass:0,was:false,G:[],hot:-1,sel:-1,t:0,lsp:false,lay:null,subs:[]});
/* meters() calls this with the master's peak (dB, after the safety limiter) every frame */
function clgRec(db){if(UI.clgX===false)return;const on=!!play.on;if(on!==CLG.was){CLG.was=on;if(on)CLG.pass=(CLG.pass%255)+1}if(!on)return;
  const pj=PJ&&PJ.cur;if(CLG.pj!==pj){CLG.pj=pj;CLG.wv=CLG.wp=null}const k=(curDisp()*4)|0;if(k<0||k>=16384)return;
  if(!CLG.wv||k>=CLG.wv.length){const n=Math.min(16384,Math.max(1024,1<<Math.ceil(Math.log2(k+1)))),a=new Uint8Array(n),b=new Uint8Array(n);if(CLG.wv){a.set(CLG.wv);b.set(CLG.wp)}CLG.wv=a;CLG.wp=b}
  const v=Math.max(0,Math.min(255,Math.round((db+60)*255/66)));if(CLG.wp[k]!==CLG.pass){CLG.wp[k]=CLG.pass;CLG.wv[k]=v}else if(v>CLG.wv[k])CLG.wv[k]=v}
/* NI_clipSeen calls this on every over (a new event or a repeat merged into one); CLG.on(fn) lets other parts listen (e.g. a flash) */
function clgHit(e){for(const f of CLG.subs)try{f(e)}catch(_){}if(!CLG.el||CLG.el.hidden)return;if(CLG.t)return;CLG.t=setTimeout(()=>{CLG.t=0;if(CLG.el&&!CLG.el.hidden){clgData();clgList();clgDraw()}},500)}
CLG.on=f=>{if(typeof f==='function'&&!CLG.subs.includes(f))CLG.subs.push(f)};
/* the log grouped per track (or master) and bar: the loudest moment, how many hits */
function clgData(){const M=new Map();for(const e of NI_clipLog()){const w=NI_bb(e.t),k=e.src+'|'+w.bar;let g=M.get(k);
    if(!g){g={src:e.src,bar:w.bar,t:e.t,db:e.db,sat:!!e.sat,n:0};M.set(k,g)}g.n+=e.n||1;if(e.db>g.db){g.db=e.db;g.t=e.t;g.sat=!!e.sat}}
  CLG.G=[...M.values()].sort((a,b)=>a.t-b.t||(a.src==='master')-(b.src==='master'));if(CLG.sel>=CLG.G.length)CLG.sel=-1;CLG.hot=-1;return CLG.G}
const clgName=s=>s==='master'?'Master':((trkById(s)||{}).name||'Track');
const clgCol=s=>s==='master'?'#cfd3db':((trkById(s)||{}).color||'#8a90a2');
function clgClock(b){const s=Math.max(0,secOf(Math.max(0,b))),m=Math.floor(s/60),r=s-m*60;return m+':'+(r<10?'0':'')+r.toFixed(1)}
const clgDb=g=>(g.sat?'≥ ':'')+'+'+Math.max(0,g.db).toFixed(1)+' dB';
function clgOpen(anchor){if(UI.clgX===false){if(NI_clipLog().length){NI_clipCard(null,anchor||$('#mBtn'));return}toast('Nothing has clipped in this song yet.');return}
  let W=CLG.el;if(W&&!W.hidden&&!anchor){clgClose();return}
  if(!W||!W.isConnected){W=CLG.el=document.createElement('div');W.id='clgPop';W.hidden=true;W.setAttribute('role','dialog');W.setAttribute('aria-label','Where it clipped');
    W.innerHTML=`<h4><svg class="clgic" viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round"><path d="M2 12h2l2-6 3 10 3-12 2 8h4"/><circle cx="12" cy="3.2" r="1.6" fill="currentColor" stroke="none"/></svg>Where it clipped<small class="clgsum"></small><button class="clgclr" title="Forget where this song clipped (the red dots) and reset the peak read-outs">Clear</button><button class="clgx" title="Close (Escape)" aria-label="Close">×</button></h4>
<div class="clgwell"><canvas class="clgcv"></canvas><span class="clgtip" hidden></span><span class="clgemp" hidden>Nothing has clipped yet. Play the song: every place a track or the master goes over 0 dB shows up here as a red dot.</span></div>
<div class="clglist" role="list"></div>`;
    document.body.appendChild(W);CLG.cv=W.querySelector('.clgcv');
    W.addEventListener('click',clgClick);popDrag(W,W.querySelector('h4'));
    const cv=CLG.cv;cv.addEventListener('pointermove',e=>{const i=clgPick(e);if(i!==CLG.hot){CLG.hot=i;clgDraw();clgTip(i,e)}else if(i>=0)clgTip(i,e)});
    cv.addEventListener('pointerleave',()=>{if(CLG.hot>=0){CLG.hot=-1;clgDraw()}clgTip(-1)});
    cv.addEventListener('click',e=>{const i=clgPick(e);if(i>=0)clgGo(i)});
    addEventListener('resize',()=>{if(!W.hidden)clgDraw()},{passive:true})}
  if(!CLG.lsp&&window.LSP_HOOKS&&LSP_HOOKS.room){CLG.lsp=true;try{LSP_HOOKS.material('#clgPop','matte');LSP_HOOKS.relief('#clgPop .clgclr,#clgPop .clgx',2);LSP_HOOKS.relief('#clgPop .clgwell,#clgPop .clglist',-2);LSP_HOOKS.room({sel:'#clgPop',lit:'#clgPop .clgr.on'})}catch(_){}}
  clgData();W.hidden=false;clgList();popPlace(W,anchor&&anchor.isConnected?anchor:($('#mBtn')||document.body));clgDraw();
  try{if(window.LSP_HOOKS&&LSP_HOOKS.touch)LSP_HOOKS.touch()}catch(_){}}
function clgClose(){if(CLG.el)CLG.el.hidden=true;clgTip(-1)}
CLG.open=clgOpen;CLG.close=clgClose;CLG.data=clgData;
function clgList(){const W=CLG.el;if(!W)return;const L=W.querySelector('.clglist'),G=CLG.G,srcs=new Set(G.map(g=>g.src)),hits=G.reduce((a,g)=>a+g.n,0);
  W.querySelector('.clgsum').textContent=G.length?`${G.length} place${G.length===1?'':'s'} · ${hits} hit${hits===1?'':'s'} · ${srcs.size} ${srcs.size===1?'source':'sources'}`:'';
  W.querySelector('.clgemp').hidden=!!G.length;W.querySelector('.clgclr').disabled=!G.length;
  L.innerHTML=G.map((g,i)=>`<button class="clgr${i===CLG.sel?' on':''}" data-i="${i}" role="listitem" title="Go there: the arrangement jumps to bar ${g.bar} and the Mixer opens on ${esc(clgName(g.src))}"><i class="clgd"></i><b>Bar ${g.bar}</b><span class="clgt">${clgClock(g.t)}</span><span class="clgn" style="--c:${clgCol(g.src)}"><u></u>${esc(clgName(g.src))}</span><span class="clgv">${clgDb(g)}</span><span class="clgk">${g.n>1?'×'+g.n:''}</span></button>`).join('');
  L.hidden=!G.length}
function clgClick(e){const t=e.target;if(t.closest('.clgx')){clgClose();return}
  if(t.closest('.clgclr')){NI_clipClearAll();CLG.sel=-1;clgData();clgList();clgDraw();return}
  const r=t.closest('.clgr');if(r)clgGo(+r.dataset.i)}
/* the layout of the miniature, from the song (built when the window draws, never per frame) */
function clgLayout(w,h){const G=CLG.G,need=new Set(G.map(g=>g.src));let end=songEnd();for(const g of G)end=Math.max(end,g.t+1);
  if(CLG.wv&&CLG.pj===(PJ&&PJ.cur)){let k=CLG.wv.length-1;while(k>0&&!CLG.wv[k])k--;end=Math.max(end,k/4)}
  const P=barPos(Math.max(4,end)),L=Math.max(4,P.start+(P.inBar>1e-6?P.len:0)),rows=S.tracks.filter(t=>(t.clips&&t.clips.length)||need.has(t.id));
  const top=14,wvH=58,rh=rows.length?Math.max(3,Math.min(20,Math.floor(170/rows.length))):0,wvY=top+rows.length*rh+8;
  return CLG.lay={w,h,L,x:b=>2+(w-4)*b/L,rows,top,rh,wvY,wvH,ri:new Map(rows.map((t,i)=>[t.id,i]))}}
/* the canvas is as tall as the miniature needs (set only when the number of rows changes) */
function clgH(){const need=new Set(CLG.G.map(g=>g.src)),n=S.tracks.filter(t=>(t.clips&&t.clips.length)||need.has(t.id)).length,rh=n?Math.max(3,Math.min(20,Math.floor(170/n))):0;return Math.max(110,14+n*rh+8+58)}
function clgDraw(){const cv=CLG.cv;if(!cv||!CLG.el||CLG.el.hidden)return;const hh0=clgH();if(cv._h!==hh0){cv._h=hh0;cv.style.height=hh0+'px'}const dpr=Math.min(3,window.devicePixelRatio||1),w=cv.clientWidth,h=hh0;if(!(w>10))return;
  const bw=Math.round(w*dpr),bh=Math.round(h*dpr);if(cv.width!==bw||cv.height!==bh){cv.width=bw;cv.height=bh}
  const g=cv.getContext('2d'),Y=clgLayout(w,h),G=CLG.G;g.setTransform(dpr,0,0,dpr,0,0);g.clearRect(0,0,w,h);
  /* bar grid + numbers */
  g.font='500 9px Inter,system-ui,sans-serif';g.textBaseline='top';const pxBar=(w-4)/(Y.L/4),step=pxBar>=36?1:pxBar>=18?2:pxBar>=9?4:pxBar>=4.5?8:16;
  for(let b=0,n=0;b<Y.L-1e-6&&n<4000;n++){const P=barPos(b+1e-6),x=Math.round(Y.x(P.start))+.5;if(P.bar%step===0){g.fillStyle='rgba(255,255,255,.07)';g.fillRect(x-.5,Y.top,1,Y.wvY-Y.top);g.fillStyle='#6f7588';g.fillText(String(P.bar+1),x+2,2)}b=P.start+P.len}
  /* the miniature arrangement */
  const hitClip=new Map();for(const g2 of G)if(g2.src!=='master'){const t=trkById(g2.src);if(!t)continue;const c=(t.clips||[]).find(c=>!c.mute&&c.start<=g2.t&&c.start+c.len>g2.t);if(c)hitClip.set(c,1)}
  Y.rows.forEach((t,i)=>{const y=Y.top+i*Y.rh,hh=Math.max(1,Y.rh-1);g.fillStyle=i%2?'rgba(255,255,255,.018)':'rgba(255,255,255,.035)';g.fillRect(0,y,w,Y.rh);
    for(const c of t.clips||[]){const x0=Y.x(c.start),x1=Math.max(x0+1,Y.x(c.start+c.len));g.globalAlpha=c.mute?.25:.78;g.fillStyle=t.color||'#8a90a2';g.fillRect(x0,y,x1-x0-.5,hh);
      if(hitClip.has(c)){g.globalAlpha=1;g.strokeStyle='#ff4d4d';g.lineWidth=1;g.strokeRect(x0+.5,y+.5,Math.max(1,x1-x0-1.5),Math.max(1,hh-1))}}g.globalAlpha=1});
  /* the master waveform, mirrored: recorded while playing (bright), the rest estimated from the clips (faint) */
  const mid=Y.wvY+Y.wvH/2+3,amp=Y.wvH/2-6,cols=Math.max(1,Math.floor(w-4)),wv=CLG.pj===(PJ&&PJ.cur)?CLG.wv:null;
  g.fillStyle='rgba(0,0,0,.35)';g.fillRect(0,Y.wvY,w,Y.wvH);g.fillStyle='rgba(255,255,255,.08)';g.fillRect(0,Math.round(mid),w,1);
  const est=new Float32Array(cols);{const pk=new Map();for(const t of S.tracks){if(t.mute)continue;for(const c of t.clips||[]){if(c.mute)continue;let v=pk.get(c.id);if(v==null){v=.35;try{if(typeof lgqPeak==='function'&&c.buf)v=lgqPeak(c)||.35}catch(_){}pk.set(c.id,v)}
      const a=Math.max(0,Math.floor((Y.x(c.start)-2))),z=Math.min(cols,Math.ceil(Y.x(c.start+c.len)-2));for(let k=a;k<z;k++)est[k]=Math.min(1,est[k]+v*.6)}}}
  const red=new Uint8Array(cols);for(const q of G){const c=Math.round(Y.x(q.t)-2);for(let k=Math.max(0,c-2);k<=Math.min(cols-1,c+2);k++)red[k]=1}
  for(let k=0;k<cols;k++){const b0=k*Y.L/cols,b1=(k+1)*Y.L/cols;let m=0;if(wv){const q0=Math.floor(b0*4),q1=Math.min(wv.length,Math.max(q0+1,Math.ceil(b1*4)));for(let q=q0;q<q1;q++)if(wv[q]>m)m=wv[q]}
    if(m){const db=m*66/255-60,a=Math.max(0,Math.min(1,(db+48)/54)),hh=Math.max(1,a*amp);g.fillStyle=red[k]?'#ff5a52':'#6fb7ff';g.fillRect(2+k,mid-hh,1,hh*2)}
    else if(est[k]>0){const hh=Math.max(1,est[k]*amp*.8);g.fillStyle='rgba(160,170,195,.22)';g.fillRect(2+k,mid-hh,1,hh*2)}}
  /* the red dots on top of the waveform, a hairline up to the clip that clipped */
  G.forEach((q,i)=>{const x=Math.round(Y.x(q.t))+.5,ri=Y.ri.get(q.src),on=i===CLG.hot||i===CLG.sel,r=Math.min(6,3+Math.log2(1+q.n)*.8)+(on?1.5:0),y=Y.wvY+r+2;
    g.strokeStyle=on?'rgba(255,90,82,.9)':'rgba(255,90,82,.35)';g.lineWidth=1;g.beginPath();g.moveTo(x,y-r);g.lineTo(x,ri!=null?Y.top+ri*Y.rh+Y.rh:Y.top);g.stroke();
    if(ri!=null){const yy=Y.top+ri*Y.rh;g.fillStyle='#ff4d4d';g.fillRect(x-1,yy,2,Math.max(2,Y.rh-1))}
    g.fillStyle=on?'#ff7a72':'#ff3b36';g.beginPath();g.arc(x,y,r,0,Math.PI*2);g.fill();g.fillStyle='rgba(255,255,255,.55)';g.beginPath();g.arc(x-r*.3,y-r*.35,r*.35,0,Math.PI*2);g.fill()});
  /* the playhead, where the song is now */
  {const x=Math.round(Y.x(Math.min(Y.L,Math.max(0,pos))))+.5;g.fillStyle='rgba(255,255,255,.55)';g.fillRect(x-.5,Y.top,1,h-Y.top)}}
function clgPick(e){const Y=CLG.lay;if(!Y||!CLG.G.length)return-1;const x=e.offsetX,y=e.offsetY;
  let best=-1,bd=7;CLG.G.forEach((q,i)=>{const d=Math.abs(Y.x(q.t)-x);const ri=Y.ri.get(q.src),inRow=ri!=null&&y>=Y.top+ri*Y.rh&&y<Y.top+(ri+1)*Y.rh,onWv=y>=Y.wvY;
    if(d<bd+(inRow?2:0)&&(onWv||inRow||y<Y.top)){bd=d;best=i}});return best}
function clgTip(i,e){const W=CLG.el;if(!W)return;const tp=W.querySelector('.clgtip');if(!tp)return;if(i<0||!CLG.G[i]){tp.hidden=true;return}const q=CLG.G[i],w=NI_bb(q.t);
  tp.innerHTML=`<b>${esc(clgName(q.src))}</b> ${clgDb(q)}${q.n>1?' · '+q.n+' times':''}<br>bar ${w.bar}, beat ${w.beat} · ${clgClock(q.t)}<small>Click to go there</small>`;tp.hidden=false;
  if(e){const Y=CLG.lay,x=Y.x(q.t),ww=CLG.cv.clientWidth;tp.style.left=Math.max(4,Math.min(ww-170,x-80))+'px';tp.style.top=Math.max(4,Y.wvY-52)+'px'}}
/* go there: the arrangement shows the bar (playhead at its start), the track is selected and in view, the Mixer opens on its strip */
function clgGo(i){const q=CLG.G[i];if(!q)return;CLG.sel=i;clgList();clgDraw();
  try{const P=barPos(Math.max(0,q.t)+2e-3);if(play.on)stop();pos=P.start;if(typeof syncTransportUI==='function')syncTransportUI();
    const vis=arrW/V.ppb;if(q.t<V.x||q.t>V.x+vis*.85)V.x=Math.max(0,P.start-vis*.25);
    const ti=q.src==='master'?-1:S.tracks.findIndex(t=>t.id===q.src);
    if(ti>=0){layoutRows();if(typeof laneH==='number'&&laneH>0){const top=TRY[ti]-V.y,hh=lgzTh(ti);if(top+hh>laneH-8||top<0)V.y=TRY[ti]-Math.max(0,(laneH-hh)/2)}selectTrack(q.src);
      const t=S.tracks[ti],c=(t.clips||[]).find(c=>!c.mute&&c.start<=q.t&&c.start+c.len>q.t);if(c)selC=c.id}
    clampV();dirty=true;if(typeof renderHeaders==='function')renderHeaders()}catch(err){console.warn('CLG go',err)}
  try{const mw=$('#mixWin');if(!mw||mw.hidden)$('#mBtn').click();setTimeout(()=>{const s=document.querySelector(`#mixWin .mx[data-id="${q.src==='master'?'master':q.src}"]`);if(!s)return;
    s.scrollIntoView({block:'nearest',inline:'center'});s.classList.remove('clgHit');setTimeout(()=>{s.classList.add('clgHit');s.addEventListener('animationend',()=>s.classList.remove('clgHit'),{once:true})},20)},60)}catch(_){}}
document.addEventListener('keydown',ev=>{if(ev.key==='Escape'&&CLG.el&&!CLG.el.hidden){clgClose();ev.stopPropagation()}},true);
{const st=document.createElement('style');st.textContent=`
#clgPop{position:fixed;z-index:9450;width:600px;max-width:calc(100vw - 16px);max-height:calc(100vh - 16px);display:flex;flex-direction:column;gap:8px;padding:10px 12px 12px;border-radius:16px;color:#d9dce6;font-size:var(--fs2);background:linear-gradient(180deg,#252833,#1b1c24 55%,#17181f);border:1px solid rgba(255,255,255,.11);box-shadow:inset 0 1px 0 rgba(255,255,255,.07),0 24px 60px rgba(0,0,0,.6)}
#clgPop[hidden]{display:none}
#clgPop h4{margin:0;display:flex;align-items:center;gap:7px;font-size:var(--fs3);cursor:grab;user-select:none}#clgPop .clgic{width:18px;height:18px;color:#ff5a52;flex:none}
#clgPop .clgsum{margin-left:6px;font-weight:var(--fw5);font-size:var(--fs1);color:#9aa0b2}
#clgPop .clgclr{margin-left:auto;min-height:24px;height:24px;padding:0 10px;border-radius:8px;font-size:var(--fs1)}#clgPop .clgclr:disabled{opacity:.45}
#clgPop .clgx{width:24px;min-height:24px;height:24px;padding:0;border-radius:7px;font-size:15px;line-height:1}
#clgPop .clgwell{position:relative;border-radius:10px;background:#0a0b10;overflow:hidden}
#clgPop .clgcv{display:block;width:100%;height:150px;cursor:pointer;touch-action:none}
#clgPop .clgtip{position:absolute;width:160px;padding:5px 8px;border-radius:8px;background:rgba(14,15,21,.94);border:1px solid rgba(255,90,82,.45);color:#e6e8ef;font-size:10.5px;line-height:1.35;pointer-events:none}
#clgPop .clgtip[hidden]{display:none}#clgPop .clgtip small{display:block;color:#8d93a6;margin-top:2px}
#clgPop .clgemp{position:absolute;left:50%;top:38%;transform:translate(-50%,-50%);width:70%;text-align:center;color:#8d93a6;line-height:1.45;pointer-events:none}#clgPop .clgemp[hidden]{display:none}
#clgPop .clglist{display:flex;flex-direction:column;gap:2px;max-height:132px;overflow:auto;padding:3px;border-radius:10px;background:rgba(0,0,0,.22)}#clgPop .clglist[hidden]{display:none}
#clgPop .clgr{display:grid;grid-template-columns:10px 54px 48px minmax(0,1fr) 70px 30px;align-items:center;gap:8px;min-height:24px;padding:0 8px;border-radius:7px;border-color:transparent;background:transparent;text-align:left;font-size:var(--fs1);color:#c9cdd8}
#clgPop .clgr:hover{background:rgba(255,255,255,.05)}#clgPop .clgr.on{background:linear-gradient(#4a2b2f,#38232a);border-color:rgba(255,90,82,.55);color:#fff}
#clgPop .clgd{width:7px;height:7px;border-radius:50%;background:#ff3b36}
#clgPop .clgr b{font-weight:var(--fw6)}#clgPop .clgt,#clgPop .clgv,#clgPop .clgk{font-variant-numeric:tabular-nums;color:#9aa0b2}#clgPop .clgv{color:#ff8a82;text-align:right}#clgPop .clgk{text-align:right}
#clgPop .clgn{display:flex;align-items:center;gap:6px;overflow:hidden;white-space:nowrap;text-overflow:ellipsis}#clgPop .clgn u{width:8px;height:8px;border-radius:2px;flex:none;background:var(--c)}
#mixWin .mx.clgHit{animation:clgHit .55s ease-out 3}
@keyframes clgHit{0%{outline:2px solid rgba(255,70,64,.95);outline-offset:-2px}100%{outline:2px solid rgba(255,70,64,0);outline-offset:-2px}}
body.fxmin #mixWin .mx.clgHit{animation:none;outline:2px solid #ff4640;outline-offset:-2px}`;document.head.appendChild(st)}
/* ===== end of task CLG ===== */
