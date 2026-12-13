/* vVERSION (task WQ, Ilja 13 Dec 2026, 20:25: "Let's do quiet until you reach"): the warp view shows only the wave and thin grey marker lines at rest.
   Things appear where the pointer is: a marker near it turns yellow and grows a handle, the top edge shows the grid and where a new marker would land,
   the bottom edge shows the hits the same way; numbers only while something moves. The bar is a small pill (mode · snap, Apply, ✕) that opens on hover.
   Look only: task WZ keeps every press, drag and key (its rails keep their y-bands, they are just not painted). No loop, timer or canvas of its own:
   one normal redraw when the pointer changes what it is near. Off: UI.wqX=false (the look of v1.344 comes back); never on in Lightest. */
const WQ={h:false,near:-1,zone:'',gb:null,k:'',c:null,dt:0,dy:false};
function wqOk(){return UI.wqX!==false&&!document.body.classList.contains('fxmin')}
function wqHide(c){return WZ.on&&WZ.c===c&&wqOk()}
/* while the warped clip itself is being drawn: its gain badge, bar count, edge signs, fade dots and gain square step back (small guards in their drawing ask wqH()) */
function wqH(){return WQ.h}
{const _d=drawClip;drawClip=function(g,t,c,G,w){if(!WZ.on)return _d.apply(this,arguments);WQ.h=wqHide(c);try{return _d.apply(this,arguments)}finally{WQ.h=false}}}
function wqClear(){if(WQ.k){WQ.near=-1;WQ.zone='';WQ.gb=null;WQ.k='';dirty=true}}
function wqDeco(g){const c=WZ.c,i=wzTrackOf(c);if(i<0)return;const G=clipGeom(i,c);if(G.y>arr.height||G.y+G.h<AY||G.bh<30)return;const xb=b=>X0+(b-V.x)*V.ppb,P=c.warp&&c.warp.on?c.warp.pts:null,og=c.start-c.off;
  if(WQ.c!==c){WQ.c=c;WQ.near=-1;WQ.zone='';WQ.gb=null;WQ.k=''}
  g.save();g.beginPath();g.rect(Math.max(G.x,WZ.xa),Math.max(G.y,AY),Math.min(G.x+G.w,WZ.xb)-Math.max(G.x,WZ.xa),G.h);g.clip();
  const ty=G.by,by=G.y+G.h-15,bot=G.y+G.h,mv=P?wzMoving(c,P):null,drag=!!(ad&&ad.c===c),act=!!(mv||WZ.sl||drag),hp=!!(WZ.hp&&!WZ.hp.hidden);
  /* the grid: only while a marker moves or the pointer is on the top edge */
  if((mv&&!WZ.sl)||(!act&&WQ.zone==='top')){const st=wzStep(),fine=st*V.ppb>=5,b0=Math.ceil((c.start-1e-6)/st)*st;for(let b=b0,n=0;b<=c.start+c.len+1e-6&&n<2000;b+=st,n++){const beat=Math.abs(b-Math.round(b))<1e-6;if(!beat&&!fine)continue;g.fillStyle=beat?'rgba(255,255,255,.55)':'rgba(255,255,255,.3)';g.fillRect(Math.round(xb(b)),ty,1,beat?7:4)}}
  /* the hits: only on the bottom edge, while Find hits is open, or when some are picked; one quiet colour */
  if(hp||WZ.hsel.size||(!act&&WQ.zone==='bot')){const H=wzSugBeats(c);if(H){g.fillStyle='rgba(255,255,255,.5)';for(const[s0,b]of H)if(!WZ.hsel.has(s0))g.fillRect(Math.round(xb(b)),bot-9,1,9);g.fillStyle='#ffffff';for(const[s0,b]of H)if(WZ.hsel.has(s0))g.fillRect(xb(b)-1,bot-13,2,13)}}
  /* where a double-click would put a marker */
  if(!act&&WQ.gb!=null){const x=Math.round(xb(WQ.gb))+.5;g.strokeStyle='rgba(255,255,255,.6)';g.lineWidth=1;g.setLineDash([3,3]);g.beginPath();g.moveTo(x,ty);g.lineTo(x,bot);g.stroke();g.setLineDash([]);
    if(WQ.zone==='top'){g.fillStyle='#ffffff';g.font='700 12px Inter, Arial, sans-serif';g.fillText('+',x+5,ty+20)}else{g.fillStyle='#ffffff';g.fillRect(x-1,bot-13,2,13)}}
  if(P){wzSelClean(c);for(let k=1;k<P.length-1;k++){const x=xb(og+P[k].b),sl=WZ.sel.has(P[k]),hot=mv?mv.has(P[k]):(!act&&WQ.near===k),w=hot||sl?1.5:1;
      g.fillStyle=hot?WZY:sl?'#ffffff':'rgba(255,255,255,.34)';g.fillRect(x-w/2,ty,w,bot-ty);if(hot||sl){rr(g,x-5,ty,10,13,3);g.fill()}}
    if(mv){g.font='600 10px Inter, Arial, sans-serif';g.textAlign='center';const spb=60/(S.bpm||120);for(let k=1;k<P.length;k++){if(!(mv.has(P[k-1])||mv.has(P[k])))continue;const a=P[k-1],z=P[k],x0=xb(og+a.b),x1=xb(og+z.b);if(x1-x0<44)continue;const r=(z.s-a.s)/Math.max(1e-9,(z.b-a.b)*spb);if(Math.abs(r-1)<.005)continue;g.fillStyle='rgba(255,227,154,.9)';g.fillText(Math.round(r*100)+'%',(x0+x1)/2,ty+32)}g.textAlign='start'}
    if(!WARPBUF.has(warpKey(c))){g.fillStyle='rgba(255,255,255,.6)';g.font='600 9px Inter,system-ui,sans-serif';g.fillText('warping…',Math.max(G.x,WZ.xa)+6,bot-5)}
    const k=WZ.sl?WZ.sl.k:WZ.hv;if(k!=null&&k>=0&&k<P.length-1)wzSlDraw(g,P,k,xb,og,ty+12,by)}
  g.restore();if(WZ.box){const B=WZ.box,x0=Math.min(B.x0,B.x1),x1=Math.max(B.x0,B.x1);g.save();g.fillStyle='rgba(255,255,255,.08)';g.fillRect(x0,G.y,x1-x0,G.h);g.strokeStyle='rgba(255,255,255,.75)';g.setLineDash([4,3]);g.lineWidth=1;g.strokeRect(x0+.5,G.y+.5,x1-x0-1,G.h-1);g.restore()}WZ.G=G}
{const _d=wzDeco;wzDeco=function(g){return wqOk()?wqDeco(g):_d(g)}}
/* what the pointer is near; a redraw only when that changes */
function wqMove(e){if(!WZ.on||!wqOk())return;const c=WZ.c,G=WZ.G;if(e.target!==arr||!c||!G||!c.warp||!c.warp.on||ad||WZ.sl||e.buttons){wqClear();return}
  const p=arrPt(e),x=p.x,y=p.y;if(x<Math.max(G.x,WZ.xa)||x>Math.min(G.x+G.w,WZ.xb)||y<G.by||y>G.y+G.h){wqClear();return}
  let near=-1,zone='',gb=null;if(!e.shiftKey){near=warpMarkerAt(c,G,x);if(near<0){zone=y<G.by+22?'top':y>G.y+G.h-24?'bot':'';
    if(zone==='top'){const sb=V.x+(x-X0)/V.ppb;gb=(UI.wzSnap||'song')==='song'?snapA(sb,false):Math.round(sb/wzStep())*wzStep()}
    else if(zone==='bot'){const H=wzSugBeats(c);if(H){let bd=12;for(const q of H){const dd=Math.abs(X0+(q[1]-V.x)*V.ppb-x);if(dd<bd){bd=dd;gb=q[1]}}}}}}
  const k=near+'|'+zone+'|'+(gb==null?'':gb.toFixed(4));if(k!==WQ.k){WQ.k=k;WQ.near=near;WQ.zone=zone;WQ.gb=gb;dirty=true}}
addEventListener('pointermove',wqMove);arr.addEventListener('pointerleave',wqClear);addEventListener('keydown',e=>{if(e.key==='Shift'&&WZ.on)wqClear()},true);
/* the bar: a small pill at rest; the settings sit in a row under it that shows on hover (or after a tap on the pill, or while Find hits is open) */
{const _p=wzBarPaint;wzBarPaint=function(){_p.apply(this,arguments);const b=WZ.bar,c=WZ.c;if(!b||!c)return;const on=wqOk();if(b.classList.contains('wq')!==on){b.classList.toggle('wq',on);WZ.bk='';_p.apply(this,arguments)}if(!on)return;
  if(!b.querySelector('.wqs')){const m=document.createElement('span'),r=document.createElement('span'),s=document.createElement('span');m.className='wqm';r.className='wqr';s.className='wqs';s.title='Warp settings';
    for(const el of[...b.children]){const id=el.dataset&&el.dataset.wz;if(id==='apply'||id==='x')continue;if(el.tagName==='I'){el.remove();continue}r.appendChild(el)}
    const tx=q=>{const el=r.querySelector(q);return el?el.textContent.replace(/^(Mode|Snap): /,'').replace(/ ▾$/,''):''},md=tx('[data-wz=wse]')||tx('button.on[data-wz^="m:"]')||'Warp',sn=tx('[data-wz=snap]');
    s.textContent=md+(sn?'  ·  '+sn:'');m.appendChild(r);b.prepend(s,m);const ap=b.querySelector('[data-wz=apply]');if(ap)ap.textContent=ap.textContent.replace(' ✓','');WQ.dt=0}
  b.classList.toggle('wqo',!!(WZ.hp&&!WZ.hp.hidden)||!!b._wqo);if(WZ.G){const up=parseFloat(b.style.top)-arr.offsetTop<WZ.G.y;if(b.classList.contains('wqu')!==up)b.classList.toggle('wqu',up)}
  const now=performance.now();if(!ad&&!WZ.sl&&now-WQ.dt>250){WQ.dt=now;const dy=WZ.dft.size>0||WZ.org.get(c.id)!==wzSig(c.warp);const ap=b.querySelector('[data-wz=apply]');if(ap&&ap.classList.contains('wqd')!==dy)ap.classList.toggle('wqd',dy);WQ.dy=dy}}}
addEventListener('click',e=>{const b=WZ.bar;if(!b||!WZ.on)return;if(e.target&&e.target.classList&&e.target.classList.contains('wqs')){b._wqo=!b._wqo;b.classList.toggle('wqo',b._wqo)}else if(b._wqo&&!b.contains(e.target)&&!(e.target.closest&&e.target.closest('#ctxm,#wzHits'))){b._wqo=false;b.classList.remove('wqo')}},true);
{const st=document.createElement('style');st.textContent='#wzBar.wq{opacity:.8;transition:opacity .12s;gap:4px}#wzBar.wq:hover,#wzBar.wq.wqo{opacity:1}#wzBar.wq .wqs{padding:3px 10px;color:#aab3c8;cursor:default;font-weight:500}#wzBar.wq .wqm{display:none;position:absolute;left:50%;top:100%;transform:translateX(-50%);padding-top:5px}#wzBar.wq:hover .wqm,#wzBar.wq.wqo .wqm{display:block}#wzBar.wq.wqu .wqm{top:auto;bottom:100%;padding-top:0;padding-bottom:5px}#wzBar.wq .wqr{display:flex;align-items:center;gap:4px;padding:4px 6px;border-radius:16px;background:rgba(26,31,48,.96);border:1px solid rgba(255,255,255,.12)}#wzBar.wq button.on{color:#cfd6e6;background:rgba(255,255,255,.05);border-color:rgba(255,255,255,.08);font-weight:500}#wzBar.wq button[data-wz=apply]{color:#8d97ad}#wzBar.wq button[data-wz=apply].wqd{color:#10121a;background:#ffd35a;border-color:#ffd35a;font-weight:700}';document.head.appendChild(st)}
window.WQ_HOOKS={state:()=>({near:WQ.near,zone:WQ.zone,gb:WQ.gb,dirty:WQ.dy,on:wqOk()})};
/* ===== end task WQ ===== */
