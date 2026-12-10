/* task PFB (Ilja, 10 Dec 2026): "if you're inside a map and you create a new device or a new track [on the Push], it should create that inside
   of the map, and it should scroll you towards there; and a blue box indicating where you're working with the Push".
   1. Select on the Push (pbrPick) with a group ("map") selected, or a track inside one: a new track goes into that group, right after the
      selected track (or at the end of the selected group), so it plays into the group's bus; a folded group opens. Every new track from the
      Push is scrolled into view (arrangement, and the mixer when open); a new effect is scrolled into view in the device panel.
   2. The Push focus box: a thin blue frame with a faint glow around what the Push is working on: the selected track's row (header and lane),
      the device its knobs are on, the 8 tracks of the volume / pan bank, the app's browser when the Push list mirrors it, the mixer strip,
      the Push panel while the arpeggiator page is up. Shown only while a Push 1 is connected. One fixed layer of at most 4 plain boxes
      (no mask, no filter), moved by transform; the targets are looked up only when the Push's state changes, each frame only measures them. */
const PFB={key:'',els:[],box:[],L:null,raf:0,to:0,last:[]};window.PFB=PFB;
function pfbGrp(t){if(!t||!S.tracks.includes(t))return null;return t.kind==='group'?t:grpOf(t)}
function pfbInto(nt,G,t0){const i0=S.tracks.indexOf(nt);if(i0<0||!S.tracks.includes(G))return;S.tracks.splice(i0,1);
  const ref=(!t0||t0===G||!S.tracks.includes(t0))?G:t0,after=[ref,...grpMembers(ref,true)].pop();
  S.tracks.splice(S.tracks.indexOf(after)+1,0,nt);nt.grp=G.id;delete nt.out;for(const g of[G,...grpAnc(G)])if(g.fold)g.fold=false;changed(true)}
function pfbShowTrack(t){requestAnimationFrame(()=>{try{layoutRows();const i=S.tracks.indexOf(t);if(i<0||HIDT.has(t))return;const y=TRY[i]??i*V.th,h=V.th;
    if(y<V.y||y+h>V.y+laneH){V.y=Math.max(0,y-Math.max(0,(laneH-h)/2));clampV();layoutRows();renderHeaders()}dirty=true;
    const m=document.querySelector('#mixWin:not([hidden]) .mx[data-id="'+CSS.escape(t.id)+'"]');if(m)m.scrollIntoView({block:'nearest',inline:'nearest'})}catch(e){}})}
function pfbShowDev(sel){requestAnimationFrame(()=>requestAnimationFrame(()=>{try{const f=document.getElementById('fxin'),el=f&&f.querySelector(sel);if(!el)return;
    const fr=f.getBoundingClientRect(),r=el.getBoundingClientRect();if(!fr.width)return;const k=f.clientWidth/fr.width;let dx=0;
    if(r.right>fr.right-8)dx=(r.right-fr.right+16)*k;else if(r.left<fr.left+8)dx=(r.left-fr.left-16)*k;if(!dx)return;
    /* the device panel keeps its scroll unless the user just scrolled it (live fix 7 Dec): say this one is wanted */
    try{f.dispatchEvent(new WheelEvent('wheel',{bubbles:false,deltaX:0,deltaY:0}))}catch(e){}f.scrollLeft+=dx}catch(e){}}))}
{const _pk=pbrPick;pbrPick=function(d){const B=d&&d.p1&&d.p1.br,t0=curT(),G=B&&B.kind!=='pre'?pfbGrp(t0):null,had=new Set(S.tracks),nf=t0&&Array.isArray(t0.fx)?t0.fx.length:-1;
  const r=_pk.apply(this,arguments);
  try{const nt=S.tracks.find(x=>!had.has(x));
    if(nt){if(G&&!grpOf(nt))pfbInto(nt,G,t0);pfbShowTrack(nt);PFB.key=''}
    else if(t0&&Array.isArray(t0.fx)&&t0.fx.length>nf){const f=t0.fx[t0.fx.length-1];pfbShowDev('.dev[data-d="fx"][data-id="'+CSS.escape(f.id)+'"]');PFB.key=''}}
  catch(e){console.error('Fortuan 4:2:1 Push focus',e)}return r}}
/* the focus box */
/* v6 (Ilja, 10 Dec 23:58): the box lagged behind scrolling, zooming and the device panel moving. Now each box is a CHILD of what it marks,
   so the browser moves it with the content in the same frame (scroll, pinch, zoom, fold, window drag, window layers, themes) and nothing
   is measured per frame:
   - one element with its own box (track header .hdr, mixer strip .mx, the browser sheet, a window): the box fills it (inset);
   - otherwise (a device card in the device panel, the 8-strip mixer bank): the box sits in their common offsetParent (#fxin, .mxs, both
     scroll containers) at their offsets, so it scrolls with them; offsets are re-read only when something in that container resizes
     (ResizeObserver: strip width, device added, window resize). The pinned Master (z-index 5) covers a box that slides under it.
   Earlier: v4 window layers, v5 Mixer zoom: both now come for free. */
const PFB_CSS=`.pfbB{position:absolute;box-sizing:border-box;border:1.5px solid #3d8bff;border-radius:7px;box-shadow:0 0 0 1px rgba(61,139,255,.12),0 0 9px rgba(61,139,255,.28);pointer-events:none;opacity:0;transition:opacity .12s linear;display:block;margin:0;padding:0;z-index:4}
.pfbB.on{opacity:1}
.pfbB.pfbF{left:-1px;top:-1px;right:-1px;bottom:-1px;z-index:50}
.pfbB.pfbF.pfbIn{left:0;top:0;right:0;bottom:0}`;
function pfbCss(){if(!document.getElementById('pfbCss')){const st=document.createElement('style');st.id='pfbCss';st.textContent=PFB_CSS;document.head.appendChild(st)}}
function pfbBx(i){let b=PFB.box[i];if(!b){b=document.createElement('pfb-b');b.className='pfbB';b.setAttribute('aria-hidden','true');PFB.box[i]=b}return b}
const pfbHdr=id=>document.querySelector('#hdrin .hdr[data-id="'+CSS.escape(id)+'"]');
const pfbMix=id=>document.querySelector('#mixWin:not([hidden]) .mx[data-id="'+CSS.escape(id)+'"]');
function pfbDevEls(){const fx=document.getElementById('fxin'),out=[];if(!fx)return out;
  for(const D of fx.querySelectorAll('.dev'))if([...D.querySelectorAll('[data-c^="fx:"]')].some(e=>{if(e.closest('.dev')!==D)return false;const C=CT.get(e.dataset.c);return C&&C.spec&&C.get&&C.set}))out.push(D);return out}
/* what the Push works on: a list of targets {els:[...], clip:element} */
function pfbPlan(d){const b=p1b(d),B=d.p1.br,T=[],t=curT(),sel=t&&S.tracks.includes(t)?t:null,fx=document.getElementById('fxin'),clipH=document.getElementById('hdrclip')||document.getElementById('hdrcol');
  const mixOpen=!!document.querySelector('#mixWin:not([hidden])');
  /* v2 (Ilja, 10 Dec 03:13): only the header of the track the Push works on (not across the clips); with the Mixer open, one box exactly around the Mixer */
  const mixW=mixOpen?document.getElementById('mixWin'):null,row=ts=>{const h=pfbHdr(ts[0].id);if(h)T.push({els:[h],clip:clipH,under:mixW})};
  /* v3 (Ilja, 10 Dec 06:46): in the Mixer only the channels the Push works on (the 8-strip bank in volume / pan, else the selected track's strip), not the whole Mixer */
  if(mixW){const ts=(b.em==='vol'||b.em==='pan')?p1bRow(d).filter(Boolean):sel?[sel]:[],m=ts.map(x=>pfbMix(x.id)).filter(Boolean);if(m.length)T.push({els:m,clip:document.querySelector('#mixWin .mxs'),stop:document.querySelector('#mixWin .mx.master')})}
  if(B){if(!$('#ib').hidden){const sh=document.querySelector('#ib>.sheet');if(sh)T.push({els:[sh]})}
    if(sel)row([sel]);
    if(B.kind==='pre'){try{const D=pbrPDevs(),x=D[clamp(B.dv,0,D.length-1)];const el=x&&fx&&(x.mode==='inst'?fx.querySelector('.dev[data-d="inst"]'):fx.querySelector('.dev[data-d="fx"][data-id="'+CSS.escape(x.f.id)+'"]'));if(el)T.push({els:[el],clip:fx})}catch(e){}}
    return T}
  if(sel)row([sel]);if(b.em!=='vol'&&b.em!=='pan'){try{const P=p1bParams(d);if(P.i>=0){const el=pfbDevEls()[P.i];if(el)T.push({els:[el],clip:fx})}}catch(e){}}
  if(typeof PRP!=='undefined'&&PRP.on&&PRP.pg){const w=document.querySelector('#p1pWin:not([hidden])');if(w)T.push({els:[w]})}
  return T.slice(0,4)}
function pfbKey(d){const b=p1b(d),B=d.p1.br,t=curT();return[d.id,selT,b.em,b.dev[selT],b.tb,B?B.kind+':'+(B.dv|0):'',$('#ib').hidden?0:1,
  document.querySelector('#mixWin:not([hidden])')?1:0,(typeof PRP!=='undefined'&&PRP.on&&PRP.pg)?1:0,t&&t.fx?t.fx.length:-1,S.tracks.length,S.tracks.reduce((n,x)=>n+(x.fold?1:0),0)].join('|')}
/* place box i on target T; fill = a child that fills the element, span = in the common offsetParent at the targets' offsets */
const pfbFill=e=>e.matches('.hdr,.mx,.sheet,.fwin,.modal');
function pfbPlace(i,T){const bx=pfbBx(i);if(!T||!T.els.length){bx.classList.remove('on');PFB.sp[i]=null;return}
  const e0=T.els[0],fill=T.els.length===1&&pfbFill(e0),H=fill?e0:e0.offsetParent;if(!H){bx.classList.remove('on');PFB.sp[i]=null;return}
  if(bx.parentNode!==H)H.appendChild(bx);
  if(fill){PFB.sp[i]=null;bx.className='pfbB pfbF'+(e0.matches('.fwin,.modal,.sheet')?' pfbIn':'')+' on';bx.style.cssText='';return}
  PFB.sp[i]={H,els:T.els.filter(e=>e.offsetParent===H)};bx.className='pfbB on';pfbSpan(i);
  try{PFB.ro.observe(H);for(const c of H.children)if(c!==bx&&!c.classList.contains('pfbB'))PFB.ro.observe(c)}catch(e){}}
function pfbSpan(i){const P=PFB.sp[i],bx=PFB.box[i];if(!P||!bx)return;let l=1e9,t=1e9,r=-1e9,b=-1e9;
  for(const e of P.els){if(!e.isConnected||!e.offsetWidth)continue;l=Math.min(l,e.offsetLeft);t=Math.min(t,e.offsetTop);r=Math.max(r,e.offsetLeft+e.offsetWidth);b=Math.max(b,e.offsetTop+e.offsetHeight)}
  if(r<l){bx.classList.remove('on');return}
  const s='left:'+(l-1)+'px;top:'+(t-1)+'px;width:'+(r-l+2)+'px;height:'+(b-t+2)+'px';if(bx.style.cssText!==s)bx.style.cssText=s;bx.classList.add('on')}
PFB.sp=[];PFB.ro=typeof ResizeObserver==='function'?new ResizeObserver(()=>{for(let i=0;i<PFB.sp.length;i++)if(PFB.sp[i])pfbSpan(i)}):{observe(){},disconnect(){}};
function pfbHide(){for(const b of PFB.box)if(b)b.classList.remove('on');PFB.sp=[];PFB.key='';try{PFB.ro.disconnect()}catch(e){}}
/* per frame only: has what the Push works on changed, or was a marked element re-rendered? */
function pfbTick(){PFB.raf=0;const d=typeof p1pDev==='function'?p1pDev():null;
  if(!d||document.hidden){pfbHide();PFB.to=setTimeout(pfbKick,d?300:400);return}
  try{pfbCss();const k=pfbKey(d);if(k!==PFB.key||PFB.els.some(T=>T.els.some(e=>!e.isConnected))){PFB.key=k;PFB.els=pfbPlan(d)||[];try{PFB.ro.disconnect()}catch(e){}
      for(let i=0;i<4;i++)pfbPlace(i,PFB.els[i])}
    else for(let i=0;i<4;i++){const b=PFB.box[i],T=PFB.els[i];if(T&&b&&!b.isConnected)pfbPlace(i,T)}}
  catch(e){console.error('Fortuan 4:2:1 Push focus',e);pfbHide()}
  PFB.raf=requestAnimationFrame(pfbTick)}
function pfbKick(){clearTimeout(PFB.to);PFB.to=0;if(!PFB.raf)PFB.raf=requestAnimationFrame(pfbTick)}
setTimeout(pfbKick,1500);
/* end of task PFB */
