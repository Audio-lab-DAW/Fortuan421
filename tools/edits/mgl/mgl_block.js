/* ===== task MGL (14 Dec 2026, benchmark B1 fix #3): the graphics process drew about 40 page canvases a frame (2,077 canvas jobs a second at
   Normal on the Mac mini). The stereoscope engine alone gave each shown track an offscreen picture (160x40) that was redrawn every frame while
   playing: one canvas job per track. Now all those pictures are tiles of ONE shared canvas (the atlas), so the engine's drawing is one job a
   frame whatever the number of tracks; the copies into the header and Mixer screens read their tile. Same pictures, same rate, same look.
   Tiles are 2 px apart (smoothing never reads a neighbour). Off switch: UI.mglAt=false (back to one canvas per track, from the next track). ===== */
const MGLA={cv:null,x:null,cols:8,rows:0,pw:0,ph:0,n:0};
function mglAtOn(){try{return UI.mglAt!==false}catch(e){return true}}
/* make the atlas big enough for tile i (grows by 8 rows; the old tiles are copied over) */
function mglAtFit(i){const pw=SSE.W+4,ph=SSE.H+4,need=Math.floor(i/MGLA.cols)+1;if(MGLA.cv&&need<=MGLA.rows)return true;
 const rows=Math.max(8,Math.ceil(need/8)*8);if(rows>64)return false;/* over 512 tracks: the old way */
 const cv=document.createElement('canvas');cv.width=MGLA.cols*pw;cv.height=rows*ph;const x=cv.getContext('2d');if(!x)return false;
 if(MGLA.cv){x.drawImage(MGLA.cv,0,0);for(const E of SSE.c.values())if(E.ma){E.cv=cv;E.x=x}}
 MGLA.cv=cv;MGLA.x=x;MGLA.rows=rows;MGLA.pw=pw;MGLA.ph=ph;return true}
{const _o=sseOff;sseOff=function(id){let E=SSE.c.get(id);if(E||!mglAtOn())return _o.apply(this,arguments);
 const used=new Set();for(const e of SSE.c.values())if(e.ma)used.add(e.ti);let i=0;while(used.has(i))i++;
 if(!mglAtFit(i))return _o.apply(this,arguments);
 const ox=(i%MGLA.cols)*MGLA.pw+2,oy=Math.floor(i/MGLA.cols)*MGLA.ph+2;MGLA.x.setTransform(1,0,0,1,0,0);MGLA.x.clearRect(ox-2,oy-2,MGLA.pw,MGLA.ph);
 E={cv:MGLA.cv,x:MGLA.x,pk:0,q:9,live:false,ma:1,ti:i,ox,oy};SSE.c.set(id,E);MGLA.n=SSE.c.size;return E}}
/* a tile is drawn with the atlas moved to it: the picture's own code draws at 0,0 to W,H as before */
{const _d=sseDraw;sseDraw=function(E){if(!E||!E.ma)return _d.apply(this,arguments);const x=E.x;x.setTransform(1,0,0,1,E.ox,E.oy);try{return _d.apply(this,arguments)}finally{x.setTransform(1,0,0,1,0,0)}}}
/* task MGL 2 (fix #13, script cost that grows with the song): while automation plays, paApply repainted EVERY control in the page (paintAll(document):
   each knob, fader and pan of every track, the Mixer and the devices, about 30 times a second) when any one automated value moved. Each control now
   remembers the value it was last drawn with (in every paint, from anywhere), and the automation pass repaints only the controls whose value is
   different. Same pictures; controller feedback still goes out for every control that changed. Off switch: UI.mglPa=false. */
const MGLP={n:0,all:0};
{const _p=paintCtl;paintCtl=function(el){const r=_p.apply(this,arguments);try{const C=el&&el.dataset&&CT.get(el.dataset.c);if(C)el._mglV=C.get()}catch(e){}return r}}
function mglPaintAuto(){let off=false;try{off=UI.mglPa===false}catch(e){}if(off){paintAll(document);return}
 for(const el of document.querySelectorAll('[data-c]')){MGLP.all++;const C=CT.get(el.dataset.c);if(!C)continue;let v;try{v=C.get()}catch(e){continue}if(v===el._mglV)continue;MGLP.n++;paintCtl(el)}}
/* task MGL 3 (fix #3, part 2): the track headers' stereoscope screens were one canvas each, and every frame while playing each shown screen got a
   copy of its track's picture: one canvas job per header (47 a frame at Heavy, with the screens of tracks scrolled out of view copied too). Now
   one shared canvas lies over the header column (in #hdrclip, above the rows, under the column's title) and every screen's copy goes into it:
   one canvas job a frame, and screens outside the visible part are skipped. The screen's own canvas stays (sizes, and the held screen).
   Look: the screen's centre hairline and pan line are drawn again on top of the dots, only where there are dots (source-atop), so dots under
   the lines look exactly as before and the lines elsewhere are the screens' own. A screen that is held (its number showing) draws in its own
   canvas as before. The shared canvas follows the rows when they scroll (a transform, set with the rows' own transform) and is blank while a
   pinch holds the headers. Off switch: UI.mglH=false (back to one canvas per header, at the next tick). */
const MGLH={cv:null,g:null,clip:null,H:null,tick:0,ox:0,oy:0,m:1,z:1,ty:0,on:false,mo:null,n:0};
function mglHOk(){let off=false;try{off=UI.mglH===false}catch(e){}if(off)return false;const C=document.getElementById('hdrclip'),H=document.getElementById('hdrin');return!!(C&&H&&H.parentElement===C&&!H.classList.contains('uvz'))}
function mglHTy(H){const m=/translate3d\([^,]*,\s*(-?[\d.]+)px/.exec(H.style.transform||'');return(parseFloat(H.style.top)||0)+(m?+m[1]:0)}
function mglHClear(){if(MGLH.g&&MGLH.cv){MGLH.g.setTransform(1,0,0,1,0,0);MGLH.g.clearRect(0,0,MGLH.cv.width,MGLH.cv.height)}}
/* at the start of a tick: the canvas over the visible header column, sized and cleared; null = the old way */
function mglHPrep(){if(!mglHOk()){if(MGLH.on){MGLH.on=false;mglHClear();if(MGLH.clip)MGLH.clip.classList.remove('mglH')}return}
 const C=document.getElementById('hdrclip'),H=document.getElementById('hdrin');let c=MGLH.cv;
 if(!c||!c.isConnected||c.parentElement!==C){if(c)c.remove();c=MGLH.cv=document.createElement('canvas');c.className='mglHc';c.setAttribute('aria-hidden','true');C.appendChild(c);MGLH.g=c.getContext('2d')}
 if(!MGLH.mo||MGLH.H!==H){try{MGLH.mo&&MGLH.mo.disconnect()}catch(e){}MGLH.mo=new MutationObserver(()=>{if(H.classList.contains('uvz'))mglHClear()});MGLH.mo.observe(H,{attributes:true,attributeFilter:['class']})}
 MGLH.clip=C;MGLH.H=H;C.classList.add('mglH');const Z=ZOOM||1,m=Math.min(2,window.devicePixelRatio||1),cw=C.clientWidth,ch=C.clientHeight,W=Math.max(1,Math.round(cw*Z*m)),Hh=Math.max(1,Math.round(ch*Z*m));
 if(c.width!==W||c.height!==Hh){c.width=W;c.height=Hh;c.style.width=cw+'px';c.style.height=ch+'px'}else mglHClear();
 const r=C.getBoundingClientRect();MGLH.ox=r.left+C.clientLeft*Z;MGLH.oy=r.top+C.clientTop*Z;MGLH.r=r;MGLH.m=m;MGLH.z=Z;MGLH.ty=mglHTy(H);if(c.style.transform)c.style.transform='';MGLH.on=true}
/* the rows moved (scroll): the canvas moves with them until the next tick */
function mglHFollow(){if(!MGLH.on||!MGLH.cv||!MGLH.H)return;const d=mglHTy(MGLH.H)-MGLH.ty,t=d?'translate3d(0,'+d.toFixed(3)+'px,0)':'';if(MGLH.cv.style.transform!==t)MGLH.cv.style.transform=t}
{const _s=paSet;paSet=function(el,prop){const r=_s.apply(this,arguments);if(MGLH.on&&prop==='transform'&&el===MGLH.H)try{mglHFollow()}catch(e){}return r}}
{const _t=sseTick;sseTick=function(){MGLH.tick=1;try{mglHPrep()}catch(e){MGLH.on=false;console.error('Fortuan header scopes',e)}try{return _t.apply(this,arguments)}finally{MGLH.tick=0}}}
/* a header screen inside a tick: where its canvas lies on the shared canvas, clipped to its row and the visible column; off screen = skipped */
{const _g=ufScGeo;ufScGeo=function(p){const g=_g.apply(this,arguments);if(!g||!MGLH.tick||!MGLH.on||!p||!p.matches('.hdr .zw>.lfpw:not(.lfpf)'))return g;
 if(p.classList.contains('pnsG')){g.mh=null;return g}/* held: its number shows; drawn in its own canvas */
 const r=g.cv.getBoundingClientRect(),z=p.parentElement?p.parentElement.getBoundingClientRect():r,R=MGLH.r,k=MGLH.m;
 const x0=Math.max(r.left,z.left,R.left),y0=Math.max(r.top,z.top,R.top),x1=Math.min(r.right,z.right,R.right),y1=Math.min(r.bottom,z.bottom,R.bottom);
 if(x1-x0<1||y1-y0<1){g.mh=null;return null}
 const pr=p.getBoundingClientRect(),X=v=>Math.round((v-MGLH.ox)*k),Y=v=>Math.round((v-MGLH.oy)*k);
 g.mh={x:X(r.left),y:Y(r.top),w:Math.round(r.width*k),h:Math.round(r.height*k),cx:X(x0),cy:Y(y0),cw:X(x1)-X(x0),ch:Y(y1)-Y(y0),px:(pr.left-MGLH.ox)*k,py:(pr.top-MGLH.oy)*k,pw:pr.width*k,ph:pr.height*k,q:k*MGLH.z,p,c:MGLH.cv};return g}}
function mglHDraw(E,g,clr){const c=MGLH.g,R=g.mh;c.save();c.setTransform(1,0,0,1,0,0);c.beginPath();c.rect(R.cx,R.cy,R.cw,R.ch);c.clip();c.clearRect(R.x,R.y,R.w,R.h);
 if(!clr){c.imageSmoothingEnabled=true;c.drawImage(E.cv,E.ox|0,E.oy|0,SSE.W,SSE.H,R.x,R.y,R.w,R.h);SSE.n.copy++;MGLH.n++;
  /* the screen's lines over the dots only (the screen's own lines show everywhere else): task PNS's hairline and pan line, same places */
  const q=R.q,lw=Math.max(1,Math.round(MGLH.m/(window.devicePixelRatio||1))),pn=parseFloat(R.p.style.getPropertyValue('--pn'));c.globalCompositeOperation='source-atop';
  c.fillStyle='rgba(205,214,235,.3)';c.fillRect(Math.round(R.px+R.pw/2),Math.round(R.py+3*q),lw,Math.round(R.ph-6*q));
  c.fillStyle='#eef1f7';c.fillRect(Math.round(R.px+((isFinite(pn)?pn:.5)*(R.pw/q-8)+4)*q),Math.round(R.py+2*q),lw,Math.round(R.ph-4*q));c.globalCompositeOperation='source-over'}
 c.restore()}
{const _c=sseCopy;sseCopy=function(E,g){if(g&&g.mh&&MGLH.on&&g.mh.c===MGLH.cv&&!(g.mh.p&&g.mh.p.classList.contains('pnsG'))){mglHDraw(E,g,0);return}return _c.apply(this,arguments)}}
{const _c=sseClear;sseClear=function(g){if(g&&g.mh&&MGLH.on&&g.mh.c===MGLH.cv){mglHDraw(null,g,1);return}return _c.apply(this,arguments)}}
{const st=document.createElement('style');st.id='mglHCss';st.textContent='#hdrclip>.mglHc{position:absolute;left:0;top:0;pointer-events:none;will-change:transform}#hdrclip:not(.mglH)>.mglHc,#hdrin.uvz~.mglHc{visibility:hidden}'
 +'html body #hdrclip.mglH #hdrin#hdrin .hdr .zw>.lfpw:not(.pnsG)>.ufsc{opacity:0!important}';document.head.appendChild(st)}
try{window.MGL_HOOKS={atlas:()=>({on:mglAtOn(),tiles:[...SSE.c.values()].filter(E=>E.ma).length,w:MGLA.cv?MGLA.cv.width:0,h:MGLA.cv?MGLA.cv.height:0}),paint:()=>({painted:MGLP.n,seen:MGLP.all}),hdr:()=>({on:MGLH.on,copies:MGLH.n,w:MGLH.cv?MGLH.cv.width:0,h:MGLH.cv?MGLH.cv.height:0})}}catch(e){}
/* ===== end of task MGL ===== */
