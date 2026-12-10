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
/* v4 (Ilja, 10 Dec 06:52): a box never shows over a window that lies above it. A box for something inside a window (Mixer, Push panel,
   the browser) lives inside that window, so it takes the window's own layer and is covered by every window above it; boxes for the page
   itself (track header, device) sit in a page-level layer under every window (windows start at z-index 50). */
const PFB_CSS=`#pfbL{position:fixed;left:0;top:0;width:1000px;height:0;z-index:45;pointer-events:none}
.pfbB{position:absolute;left:0;top:0;box-sizing:border-box;border:1.5px solid #3d8bff;border-radius:7px;box-shadow:0 0 0 1px rgba(61,139,255,.12),0 0 9px rgba(61,139,255,.28);pointer-events:none;opacity:0;transition:opacity .12s linear;will-change:transform;display:block;z-index:2147483000;margin:0;padding:0}
.pfbB.on{opacity:1}
.pfbP{position:absolute;left:0;top:0;width:1000px;height:0;margin:0;padding:0;border:0;pointer-events:none;visibility:hidden;display:block}`;
function pfbLayer(){if(PFB.L&&PFB.L.isConnected)return PFB.L;if(!document.getElementById('pfbCss')){const st=document.createElement('style');st.id='pfbCss';st.textContent=PFB_CSS;document.head.appendChild(st)}
  const L=document.createElement('div');L.id='pfbL';L.setAttribute('aria-hidden','true');document.body.appendChild(L);
  for(const b of PFB.box||[])b.remove();PFB.L=L;PFB.box=[];for(let i=0;i<4;i++){const b=document.createElement('i');b.className='pfbB';L.appendChild(b);PFB.box.push(b)}PFB.last=[];return L}
/* the window a target is in (its box goes inside it), or the page layer */
const pfbHost=T=>{const e=T&&T.els[0];return(e&&e.closest&&e.closest('.fwin,.modal'))||PFB.L};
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
function pfbRect(T,H){let l=1e9,tp=1e9,r=-1e9,bt=-1e9;for(const e of T.els){const q=e.getBoundingClientRect();if(q.width<1||q.height<1)continue;l=Math.min(l,q.left);tp=Math.min(tp,q.top);r=Math.max(r,q.right);bt=Math.max(bt,q.bottom)}
  if(r<l)return null;
  /* a header under the Mixer window gets no box (it would float on the Mixer) */
  if(T.under&&!T.under.hidden){const u=T.under.getBoundingClientRect();if(u.width&&l<u.right&&r>u.left&&tp<u.bottom&&bt>u.top)return null}
  if(T.clip){const c=T.clip.getBoundingClientRect();if(c.width&&c.height){l=Math.max(l,c.left);r=Math.min(r,c.right);tp=Math.max(tp,c.top);bt=Math.min(bt,c.bottom)}}
  /* strips scrolled under the pinned Master channel are hidden: the box ends at the Master's left edge */
  if(T.stop){const m=T.stop.getBoundingClientRect();if(m.width&&m.left>l&&m.left<r)r=m.left}
  l=Math.max(l,0);tp=Math.max(tp,0);r=Math.min(r,innerWidth);bt=Math.min(bt,innerHeight);if(r-l<6||bt-tp<6)return null;
  /* the page is zoomed (Settings > scale: zoom on <html>), so the layer's own px differ from the measured ones: divide by the measured
     factor; edges snapped to whole device pixels, 1 px outside the element */
  /* v5 (Ilja, 10 Dec 18:24): the Mixer window has its own zoom (.95) on top of the page scale, so each host is measured by a probe of its
     own (1000 host-px wide, at the host's 0,0): its measured left/top is the origin, its width/1000 the host's real scale. Follows window
     resize, strip width, page scale, window zoom and themes without knowing any of them. */
  const dp=window.LSP_DPR||devicePixelRatio||1,sn=v=>Math.round(v*dp)/dp,P=pfbProbe(H||PFB.L).getBoundingClientRect(),k=P.width>1?P.width/1000:1;l=sn(l-1);tp=sn(tp-1);r=sn(r+1);bt=sn(bt+1);
  /* inside a window: relative to the window's padding box */
  const ox=P.left,oy=P.top;
  return[+((l-ox)/k).toFixed(3),+((tp-oy)/k).toFixed(3),+((r-l)/k).toFixed(3),+((bt-tp)/k).toFixed(3)]}
/* measured px per layer px: the layer is 1000 layer-px wide (no paint), its measured width gives the page zoom */
const PFBP=new WeakMap();
function pfbProbe(H){if(H===PFB.L)return H;let p=PFBP.get(H);if(!p||p.parentNode!==H){p=document.createElement('i');p.className='pfbP';p.setAttribute('aria-hidden','true');H.appendChild(p);PFBP.set(H,p)}return p}
function pfbK(){const L=PFB.L;if(!L)return 1;const w=L.getBoundingClientRect().width;return w>1?w/1000:1}
function pfbHide(){for(let i=0;i<PFB.box.length;i++)if(PFB.last[i]){PFB.last[i]='';PFB.box[i].classList.remove('on')}PFB.key=''}
function pfbTick(){PFB.raf=0;const d=typeof p1pDev==='function'?p1pDev():null;
  if(!d||document.hidden){pfbHide();PFB.to=setTimeout(pfbKick,d?300:400);return}
  try{pfbLayer();const k=pfbKey(d);if(k!==PFB.key||PFB.els.some(T=>T.els.some(e=>!e.isConnected))){PFB.key=k;PFB.els=pfbPlan(d)}
    for(let i=0;i<PFB.box.length;i++){const T=PFB.els[i],bx=PFB.box[i],H=T?pfbHost(T):PFB.L;if(bx.parentNode!==H){H.appendChild(bx);PFB.last[i]=''}const R=T&&pfbRect(T,H),s=R?R.join(','):'';if(s===PFB.last[i])continue;PFB.last[i]=s;
      if(!R){bx.classList.remove('on');continue}bx.style.transform='translate('+R[0]+'px,'+R[1]+'px)';bx.style.width=R[2]+'px';bx.style.height=R[3]+'px';bx.classList.add('on')}}
  catch(e){console.error('Fortuan 4:2:1 Push focus',e);pfbHide()}
  PFB.raf=requestAnimationFrame(pfbTick)}
function pfbKick(){clearTimeout(PFB.to);PFB.to=0;if(!PFB.raf)PFB.raf=requestAnimationFrame(pfbTick)}
setTimeout(pfbKick,1500);
/* end of task PFB */
