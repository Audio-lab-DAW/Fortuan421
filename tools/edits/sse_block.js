/* ===== task SSE (Ilja, 11 Dec 2026, 04:51): ONE stereoscope engine for every track pan, in the track headers and in the Mixer. Ilja: "a lot of
   the pan screens are still showing the old pan ... redo a new stereoscope that goes reasonably wide ... keep the hairline in the middle, the
   screen look ... a single stereoscope engine ... it only has to render once ... the same stereoscope is mirrored on the tracks ... the
   stereoscope on the mixer will be the same screen-like rectangle."
   - Every header uses the screen (Track controls' Pan control choice and the small/huge variants are gone: one look at every height), and every
     Mixer channel's pan is the same screen (the Mixer's pan style menu and the old field behind the dials are gone).
   - The engine (sseTick, about 20 times a second, only while something sounds) reads each shown track's samples ONCE, draws its picture ONCE
     into a small offscreen canvas, and copies that picture (one drawImage) into the header screen and the Mixer screen of that track.
     Old drawers off: UF3's header goniometer (ufScTick) and the Mixer's field (w9PanTick).
   - The picture: across = where the sound is (hard left at the left edge, mono in the middle, hard right at the right edge; out of phase past
     the edges, in red); up = how loud (soft auto gain). A short afterglow. A silent track fades once and is then left alone.
   - With 421Thalamus playing, only the track's real samples are drawn (ufScReal, task PNW 3). SSE_HOOKS.stat() for tests. ===== */
const SSE={c:new Map(),W:160,H:40,on:false,n:{draw:0,copy:0,read:0},t:0,b:null};
function sseOff(id){let E=SSE.c.get(id);if(!E){const cv=document.createElement('canvas');cv.width=SSE.W;cv.height=SSE.H;E={cv,x:cv.getContext('2d'),pk:0,q:9,live:false};SSE.c.set(id,E)}return E}
/* one frame of one track's picture, into its offscreen canvas */
function sseDraw(E,L,R,n,col){const x=E.x,W=SSE.W,H=SSE.H;x.globalCompositeOperation='destination-out';x.fillStyle=L?'rgba(0,0,0,.42)':'rgba(0,0,0,.5)';x.fillRect(0,0,W,H);x.globalCompositeOperation='source-over';
  if(!L)return;let pk=0;for(let i=0;i<n;i++){const a=Math.abs(L[i])+Math.abs(R[i]);if(a>pk)pk=a}E.pk=Math.max(pk,E.pk*.9);const gn=1/Math.max(.02,E.pk),st=Math.max(1,n>>8),cx=W/2,hw=W/2-3,top=3,hh=H-6;
  for(let pass=0;pass<2;pass++){x.fillStyle=pass?'#ff4d6d':col;x.globalAlpha=pass?.8:.72;
    for(let i=0;i<n;i+=st){const l=L[i],r=R[i];let m=(l+r)*.7071,s=(r-l)*.7071;if(m<0){m=-m;s=-s}const a=m+Math.abs(s);if(a<1e-5)continue;const d=s/a,out=Math.abs(d)>.5;if(out!==!!pass)continue;
      const px=cx+Math.max(-1,Math.min(1,d*2))*hw,py=top+hh-Math.min(1,a*gn*.92)*hh;x.fillRect(px-1.3,py-1.3,2.6,2.6)}}
  x.globalAlpha=1}
/* a Mixer channel's screen canvas */
function sseMxCv(p){let cv=p._ssec;if(!cv||!cv.isConnected){cv=document.createElement('canvas');cv.className='ssec';cv.setAttribute('aria-hidden','true');p.prepend(cv);p._ssec=cv;p._sseg=null}
  const w=cv.clientWidth,h=cv.clientHeight;if(w<4||h<4)return null;let g=p._sseg;if(g&&g.w===w&&g.h===h)return g;const d=Math.min(2,devicePixelRatio||1)*(ZOOM||1),W=Math.max(1,Math.round(w*d)),H=Math.max(1,Math.round(h*d));
  if(cv.width!==W||cv.height!==H){cv.width=W;cv.height=H}g={w,h,cv,c:cv.getContext('2d')};p._sseg=g;return g}
/* the pan line and centre hairline of a Mixer screen (the header's come from task PNS) */
function sseMxDecor(p){if(p._ssed)return;const n=p.querySelector('.hpn');if(!n)return;p._ssed=1;p.insertAdjacentHTML('beforeend','<i class="pnsC"></i><i class="pnsP"></i>');
  const up=()=>{const x=+n.getAttribute('x2');if(isFinite(x))p.style.setProperty('--pn',(Math.asin(Math.max(-1,Math.min(1,(x-24)/15)))/Math.PI+.5).toFixed(4))};new MutationObserver(up).observe(n,{attributes:true,attributeFilter:['x2']});up()}
function sseCopy(E,g,W,H){const c=g.c||(g.c=g.cv.getContext('2d'));c.setTransform(1,0,0,1,0,0);c.globalCompositeOperation='copy';c.imageSmoothingEnabled=true;c.drawImage(E.cv,0,0,SSE.W,SSE.H,0,0,W,H);c.globalCompositeOperation='source-over';SSE.n.copy++}
function sseClear(g){const c=g.c||(g.c=g.cv.getContext('2d'));c.setTransform(1,0,0,1,0,0);c.clearRect(0,0,g.cv.width,g.cv.height)}
function sseTick(){try{if(document.hidden)return;
  const nb=typeof nbMLive==='function'&&nbMLive(),web=!!(ctx&&ctx.state==='running'),keys=typeof LIVE==='object'&&LIVE&&LIVE.size>0,go=(play.on||keys)&&(web||nb);
  if(!go&&!SSE.on)return;/* idle: nothing at all */
  const T=new Map(),add=(id,tg)=>{let a=T.get(id);if(!a)T.set(id,a=[]);a.push(tg)};
  const H=document.getElementById('hdrin');if(H){const hr=H.getBoundingClientRect();
    for(const p of H.querySelectorAll('.hdr .zw>.lfpw:not(.lfpf)')){const id=p.dataset.id;if(!id)continue;const r=p.getBoundingClientRect();if(!r.width||r.bottom<hr.top||r.top>hr.bottom)continue;const g=ufScGeo(p);if(g)add(id,g)}}
  const w=document.getElementById('mixWin');if(w&&!w.hidden&&w.offsetWidth){const ms=w.querySelector('.mxs'),mr=ms?ms.getBoundingClientRect():w.getBoundingClientRect();
    for(const mx of w.querySelectorAll('.mx[data-id]:not(.master)')){const p=mx.querySelector('.mxp[data-k="hp"]');if(!p)continue;const r=mx.getBoundingClientRect();if(!r.width||r.right<mr.left||r.left>mr.right)continue;sseMxDecor(p);const g=sseMxCv(p);if(g)add(mx.dataset.id,g)}}
  const col=ufScCols().ink,B=SSE.b||(SSE.b=[new Float32Array(512),new Float32Array(512)]);let any=false;
  for(const[id,gs]of T){const E=sseOff(id),N=NODES.get(id);let live=false;
    if(go&&N&&N.aL&&N.aR&&(!nb||ufScReal(id))){N.aL.getFloatTimeDomainData(B[0]);N.aR.getFloatTimeDomainData(B[1]);SSE.n.read++;const n=Math.min(N.aL.fftSize||512,512);let e=0;for(let i=0;i<n;i++)e+=Math.abs(B[0][i])+Math.abs(B[1][i]);
      if(e>n*1e-5){sseDraw(E,B[0],B[1],n,col);live=true;E.q=0}}
    if(!live){if(E.q>=8)continue;E.q++;sseDraw(E,null,null,0,col)}
    SSE.n.draw++;any=true;for(const g of gs){if(E.q>=8)sseClear(g);else sseCopy(E,g,g.cv.width,g.cv.height)}}
  SSE.on=go||any;SSE.t=performance.now()}catch(e){console.error('Fortuan 4:2:1 stereoscope engine',e)}}
/* the old drawers hand over to the engine */
ufScTick=sseTick;
w9PanTick=function(){};
/* one pan look everywhere: the header screen at every height (no slider, no round dial), the Mixer's pan is the same screen */
{const _g=hczGet;hczGet=function(){const c=_g.apply(this,arguments);if(c&&typeof c==='object')c.pan='half';return c}}
s1PanKind=function(){return 'hp'};
{const st=document.createElement('style');st.id='sseCss';const X='html body #hdrin#hdrin#hdrin#hdrin#hdrin .hdr.hdr .zw',M='html body #mixWin#mixWin .mx:not(.master) .mxp[data-k="hp"]';st.textContent=
  X+'>.lfpw:not(.lfpf){display:block!important}'+X+'>.lfpf,'+X+'>.lfps{display:none!important}'+
  /* the editor's Pan control choice: there is one pan look now */
  '.zpo[data-zo="pan"],h5:has(+.zpo[data-zo="pan"]){display:none!important}'+
  M+'{position:relative!important;display:block!important;align-self:stretch;width:calc(100% - 4px)!important;min-width:calc(100% - 4px)!important;height:18px!important;margin:2px 2px!important;box-sizing:border-box;border-radius:3px;background:#0b0c10;box-shadow:inset 0 1px 2px rgba(0,0,0,.75),inset 0 -1px 0 rgba(255,255,255,.06);overflow:hidden}'+
  M+'>.hpd{position:absolute!important;inset:0;width:auto!important;height:auto!important;gap:0!important;cursor:ew-resize}'+
  M+' .hpd svg{position:absolute!important;inset:0;width:100%!important;height:100%!important}'+M+' .hpd svg>*,'+M+' .w9pf{visibility:hidden!important}'+M+' .hpd output,'+M+' .hpd span{display:none!important}'+
  M+'>.ssec{position:absolute;left:2px;top:1px;width:calc(100% - 4px);height:calc(100% - 2px);pointer-events:none;z-index:0}'+
  M+'>.pnsC{position:absolute;left:50%;top:3px;bottom:3px;width:0;border-left:var(--pnsHw,1px) solid rgba(205,214,235,.3);pointer-events:none;z-index:1}'+
  M+'>.pnsP{position:absolute;top:2px;bottom:2px;left:calc(var(--pn,.5) * (100% - 8px) + 4px);width:0;border-left:var(--pnsHw,1px) solid #eef1f7;pointer-events:none;z-index:2}'+
  M+'.pnsG .hpd output{display:block!important;position:absolute;left:clamp(9px,calc(var(--pn,.5) * (100% - 8px) + 4px),calc(100% - 9px));top:50%;transform:translate(-50%,-50%);margin:0!important;padding:0 2px!important;min-width:0!important;border-radius:2px;background:rgba(11,12,15,.78)!important;font-size:8.5px!important;line-height:10px!important;color:#eef1f7!important;z-index:3;pointer-events:none}'+
  /* the Mixer's pan style choices (right-click menu, Settings) are gone with the single look */
  '#mixWin [data-mxpan]{display:none!important}';
 document.head.appendChild(st)}
{const sh=()=>{const hw=(1/Math.max(1,(window.devicePixelRatio||1)*(typeof ZOOM==='number'&&ZOOM>0?ZOOM:1))).toFixed(4)+'px';const w=document.getElementById('mixWin');if(w&&w.style.getPropertyValue('--pnsHw')!==hw)w.style.setProperty('--pnsHw',hw)};
 addEventListener('resize',sh);setInterval(sh,2000);sh()}
/* the Mixer pan's number shows on the screen while it is held (as on the tracks) */
addEventListener('pointerdown',e=>{const p=e.target&&e.target.closest&&e.target.closest('#mixWin .mxp[data-k="hp"]');if(!p)return;p.classList.add('pnsG');const up=()=>{p.classList.remove('pnsG');removeEventListener('pointerup',up,true);removeEventListener('pointercancel',up,true)};addEventListener('pointerup',up,true);addEventListener('pointercancel',up,true)},true);
try{window.SSE_HOOKS={stat:()=>({tracks:SSE.c.size,on:SSE.on,draw:SSE.n.draw,copy:SSE.n.copy,read:SSE.n.read,last:SSE.t})}}catch(e){}
/* ===== end of task SSE ===== */
