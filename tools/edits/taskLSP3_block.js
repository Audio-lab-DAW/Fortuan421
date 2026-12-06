/* ===== task LSP 3 (Ilja, 6 Dec 2026; replaces the engine of LSP 2): the light engine, on the rules of real light.
   Lamps: every chosen glass button of a device, and the sun of the Settings mark while it shines. Each room (the devices panel, the transport
   bar) gets one layer of plain painted boxes; one measuring pass when something changes, nothing per frame, no canvas.
   THE HEIGHT MAP (LSP_MAP): what each kind of control is in relief, in px above (+) or below (-) its surface. A button stands 2.5 px out, a
   fader cap 5 px, a dial is a lens sunk 2.5 px into the panel (not a knob that sticks out), a slider slot is sunk 2 px. First match wins;
   other lanes add theirs with LSP_HOOKS.relief(selector,height). The surface under it is matte or glass (LSP_MAT, LSP_HOOKS.material).
   What the light does with it:
   - the pool: an area lamp. Brightest at the middle of the lamp, an exponential fall; a wide lamp spreads wider and softer, a small one is
     tight and sharp;
   - something that stands out is lit only on the edges that face the lamp (nearer = brighter), dark on the edges that face away, and throws a
     shadow away from the lamp whose length follows its height (a fader cap's is about twice a button's) and whose softness follows the lamp's
     width (penumbra); light does not pass through a raised control to the one behind it (it is dimmed there), nor round a corner;
   - something sunk in is the other way round: the wall on the lamp's side shades the inside, the far wall catches the light; it throws nothing;
   - the buttons joined to the lamp in one piece (the other tabs of its group) are one body with it: no edge, no shadow, only the pool;
   - matte surfaces show a fine paper grain where the pool falls, lit from the lamp's direction all the way round (four directions blended
     by angle, so there is no seam), never on the controls themselves; glass shows the lamp mirrored instead and keeps shadows fainter and crisper. */
(function lspLight(){const G='var(--lspC,var(--lfGlow,var(--tm-accent,#4c8dff)))',mix=(p,w)=>'color-mix(in srgb,'+(w?'color-mix(in srgb,'+G+' '+(100-w)+'%,#fff)':G)+' '+Math.max(0,+p).toFixed(1)+'%,transparent)',
 grp=['.seg','.abt','.etm','.ndtb','.eqty'],GRP=grp.join(','),LIT=grp.map(g=>'.dev '+g+'>button.on,.dev '+g+'>button[aria-pressed="true"]').join(','),
 LSP_MAP=[['.kn>svg',-2.5],['.vb>.vt>.vk,.tvt>.tvk',5],['.vb>.vt,.tvt,.hb,.wst',-2],['label.tgl>i',-1.5],['.lcd',-1.5],['select',1.5],['button',2.5]],
 LSP_MAT=[['glass','.dfv,.pinw,.glf'],['matte','.dev'],['glass','.lg']],
 REACH=92,LAM=30,RIM=84,HL=14,st=document.createElement('style'),
 ROOMS=[{id:'fxin',lit:LIT,deep:true},{id:'tr',lit:'#bLogo.lspOn',deep:false}],
 tile=az=>'url("data:image/svg+xml,'+encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" width="128" height="128"><filter id="f" x="0" y="0" width="100%" height="100%" color-interpolation-filters="sRGB">'+
  '<feTurbulence type="fractalNoise" baseFrequency="1.1 1.5" numOctaves="2" seed="11" stitchTiles="stitch" result="n"/><feDiffuseLighting in="n" surfaceScale=".9" diffuseConstant="1" lighting-color="#fff" result="l"><feDistantLight azimuth="'+az+'" elevation="30"/></feDiffuseLighting>'+
  '<feColorMatrix in="l" type="matrix" values="0 0 0 0 1 0 0 0 0 1 0 0 0 0 1 1.5 0 0 0 -.75" result="a"/><feColorMatrix in="l" type="matrix" values="0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 -1.9 0 0 0 .95" result="b"/>'+
  '<feMerge><feMergeNode in="a"/><feMergeNode in="b"/></feMerge></filter><rect width="100%" height="100%" filter="url(#f)"/></svg>')+'")',
 /* the weight of one light direction round the lamp: a cosine lobe, as a conic mask (css angle c = where on the lamp's clock this direction lights) */
 lobe=c=>'conic-gradient(from '+(c-90)+'deg at 50% 50%,transparent 0deg,rgba(0,0,0,.5) 30deg,rgba(0,0,0,.87) 60deg,#000 90deg,rgba(0,0,0,.87) 120deg,rgba(0,0,0,.5) 150deg,transparent 180deg,transparent 360deg)',
 ring='linear-gradient(#000 0 0) content-box,linear-gradient(#000 0 0)';
 let css='.lspL{position:absolute;left:0;top:0;width:0;height:0;pointer-events:none;z-index:3}'+
  '.lspL>i{position:absolute;display:block;box-sizing:border-box;pointer-events:none;}.lspL>i.lspN{animation:lspIn .22s ease-out}@keyframes lspIn{from{opacity:0}}'+
  '.lspL>.lspP{background:var(--p)}'+
  /* a lit edge: the distance fall (--r) times the facing (--a: a ramp towards the lamp), kept to a 1.25 px ring */
  '.lspL>.lspR{background:var(--f,none);border:1.25px solid transparent}.lspL>.lspR::before,.lspL>.lspR::after{content:"";position:absolute;inset:-1.25px;border-radius:inherit;padding:1.25px;background:var(--r);'+
  '-webkit-mask:linear-gradient(var(--a),transparent 30%,#000 96%),'+ring+';-webkit-mask-composite:source-in,xor;mask:linear-gradient(var(--a),transparent 30%,#000 96%),'+ring+';mask-composite:intersect,exclude}'+
  '.lspL>.lspR::after{background:var(--r2,none);-webkit-mask:linear-gradient(var(--a2,0deg),transparent 30%,#000 96%),'+ring+';-webkit-mask-composite:source-in,xor;mask:linear-gradient(var(--a2,0deg),transparent 30%,#000 96%),'+ring+';mask-composite:intersect,exclude}'+
  '.lspL>.lspG>b{position:absolute;inset:0;opacity:.42;background-size:128px 128px}'+
  '.lspL>.lspS{background:linear-gradient(180deg,'+mix(26,35)+','+mix(9,20)+' 42%,transparent);transform:perspective(60px) rotateX(-16deg);transform-origin:50% 0;filter:blur(.6px)}'+
  '@media (prefers-reduced-motion:reduce){.lspL>i.lspN{animation:none}}';
 /* grain: light from azimuth az (svg: clockwise from +x) falls on the points on the opposite side of the lamp */
 [0,90,180,270].forEach((az,i)=>{const m='var(--m),'+lobe((az+270)%360);css+='.lspL>.lspG>b:nth-child('+(i+1)+'){background-image:'+tile(az)+';-webkit-mask-image:'+m+';mask-image:'+m+';-webkit-mask-composite:source-in;mask-composite:intersect}'});
 st.textContent=css;document.head.appendChild(st);
 let tA=0,tB=0;const seen=new WeakSet();
 window.LSP_HOOKS=Object.assign(window.LSP_HOOKS||{},{material(sel,kind){LSP_MAT.unshift([kind==='glass'?'glass':'matte',sel]);lspSoon()},relief(sel,h){LSP_MAP.unshift([sel,+h||0]);RCV=LSP_MAP.map(m=>m[0]).join(',');lspSoon()},map:()=>LSP_MAP.map(m=>m.slice()),refresh(){lspSoon()}});
 let RCV=LSP_MAP.map(m=>m[0]).join(',');
 function lspHeight(el){for(const m of LSP_MAP)if(el.matches(m[0]))return m[1];return 0}
 /* the part of a box that its clipping parents let through */
 function lspClip(el,r,root,cache){let x0=r.left,y0=r.top,x1=r.right,y1=r.bottom;
  for(let p=el.parentElement;p&&p!==root;p=p.parentElement){let q=cache.get(p);
   if(q===undefined){const o=getComputedStyle(p);q=(o.overflowX!=='visible'||o.overflowY!=='visible')?p.getBoundingClientRect():null;cache.set(p,q)}
   if(q){x0=Math.max(x0,q.left);y0=Math.max(y0,q.top);x1=Math.min(x1,q.right);y1=Math.min(y1,q.bottom)}}
  return x1-x0>2&&y1-y0>2?{x:x0,y:y0,w:x1-x0,h:y1-y0}:null}
 /* the surface an element lies on: [kind, the element that is the surface] */
 function lspMat(el,root){for(let p=el.parentElement;p&&p.nodeType===1;p=p.parentElement){const d=p.dataset&&p.dataset.lsp;if(d==='glass'||d==='matte')return[d,p];for(const m of LSP_MAT)if(p.matches(m[1]))return[m[0],p];if(p===root)break}return['matte',root]}
 /* does the straight line from a to b cross the box (shrunk by 1 px)? Liang-Barsky */
 function lspCross(ax,ay,bx,by,B){const x0=B.x+1,y0=B.y+1,x1=B.x+B.w-1,y1=B.y+B.h-1,dx=bx-ax,dy=by-ay;let t0=0,t1=1;
  for(const[p,q]of[[-dx,ax-x0],[dx,x1-ax],[-dy,ay-y0],[dy,y1-ay]]){if(p===0){if(q<0)return false}else{const t=q/p;if(p<0){if(t>t1)return false;if(t>t0)t0=t}else{if(t<t0)return false;if(t<t1)t1=t}}}return t1-t0>.02}
 function lspGrad(L,R,a,w,reach,k){/* one lamp seen from one box: full strength over the lamp itself, then an exponential fall */
  const rx=L.w/2+reach,ry=L.h/2+reach,c0=Math.min(.6,Math.max(L.w,L.h)/2/Math.max(rx,ry));let s='radial-gradient(ellipse '+rx.toFixed(1)+'px '+ry.toFixed(1)+'px at '+(L.x+L.w/2-R.x).toFixed(1)+'px '+(L.y+L.h/2-R.y).toFixed(1)+'px,'+mix(a,w)+' '+(c0*100).toFixed(1)+'%';
  for(const u of [.15,.3,.45,.6,.8])s+=','+mix(a*Math.exp(-(k||3.4)*u),w)+' '+((c0+(1-c0)*u)*100).toFixed(1)+'%';return s+',transparent 100%)'}
 function lspRoom(room){const fx=document.getElementById(room.id);if(!fx)return;let lay=room.lay&&room.lay.isConnected&&room.lay.parentElement===fx?room.lay:fx.querySelector(':scope>.lspL');const els=fx.querySelectorAll(room.lit);
  if(!els.length){if(lay&&lay.firstChild)lay.replaceChildren();return}
  const fr=fx.getBoundingClientRect(),k=(fx.offsetWidth&&fr.width/fx.offsetWidth)||1,ox=fr.left+fx.clientLeft*k,oy=fr.top+fx.clientTop*k,sx=fx.scrollLeft,sy=fx.scrollTop,cache=new Map(),
   loc=r=>({x:(r.left-ox)/k+sx,y:(r.top-oy)/k+sy,w:r.width/k,h:r.height/k}),
   box=el=>{const r=el.getBoundingClientRect();if(r.width<3||r.height<3)return null;const c=lspClip(el,r,fx,cache);if(!c||c.w*c.h<r.width*r.height*.86)return null;
    return Object.assign(loc({left:c.x,top:c.y,width:c.w,height:c.h}),{el})},
   rad=el=>{if(el.tagName==='svg')return'50%';const c=getComputedStyle(el);return[c.borderTopLeftRadius,c.borderTopRightRadius,c.borderBottomRightRadius,c.borderBottomLeftRadius].join(' ')},
   px=v=>v.toFixed(1)+'px',pos=b=>'left:'+px(b.x)+';top:'+px(b.y)+';width:'+px(b.w)+';height:'+px(b.h)+';border-radius:'+(b.rad||rad(b.el)),
   hole=(g,b,a0,b0,a1,b1)=>{const x0=Math.max(a0,b.x-g.x-1),y0=Math.max(b0,b.y-g.y-1),x1=Math.min(a1,b.x+b.w-g.x+1),y1=Math.min(b1,b.y+b.h-g.y+1);
    return x1>x0&&y1>y0?'M'+x0.toFixed(1)+' '+y0.toFixed(1)+'H'+x1.toFixed(1)+'V'+y1.toFixed(1)+'H'+x0.toFixed(1)+'Z':''};
  if(room.deep)for(const d of fx.querySelectorAll(':scope>.dev'))if(!seen.has(d)){seen.add(d);ro.observe(d)}
  const Ls=[],out=[];
  for(const el of els){const b=box(el);if(!b)continue;
   /* a lamp can name its own colour and a round bulb in its middle (the sun of the Settings mark) */
   const d=el.dataset;if(d.lspC)b.col='--lspC:'+d.lspC.replace(/[^#\w(),.% ]/g,'')+';';if(+d.lspBulb){const s=+d.lspBulb,cy=d.lspY!=null&&d.lspY!==''?+d.lspY:b.h/2;b.x+=b.w/2-s/2;b.y+=cy-s/2;b.w=b.h=s;b.rad='50%';b.bulb=true}
   b.col=b.col||'';b.span=Math.max(b.w,b.h);b.grp=el.parentElement&&el.parentElement.matches(GRP)?el.parentElement:null;Ls.push(b)}
  if(Ls.length){const lit=new Set(Ls.map(l=>l.el)),C=[];
   /* everything in relief near a lamp, measured once */
   for(const el of fx.querySelectorAll(RCV)){if(el.closest('.lspL'))continue;const r0=el.getBoundingClientRect();if(r0.width<3||r0.height<3)continue;const R0=loc(r0);let near=false;
    for(const L of Ls){const dx=Math.max(L.x-(R0.x+R0.w),R0.x-(L.x+L.w),0),dy=Math.max(L.y-(R0.y+R0.h),R0.y-(L.y+L.h),0);if(Math.hypot(dx,dy)<REACH){near=true;break}}
    if(near){R0.el=el;R0.H=lspHeight(el);C.push(R0)}}
   /* the pool of each lamp: wide lamps spread and soften, small ones stay tight; the lamp itself is cut out */
   for(const L of Ls){const e=38+L.span*.28,a=Math.max(19,33-L.span*.07),kf=Math.max(2.7,4.3-L.span*.011),g={x:L.x-e,y:L.y-e,w:L.w+2*e,h:L.h+2*e};
    out.push('<i class="lspP" style="'+L.col+'left:'+px(g.x)+';top:'+px(g.y)+';width:'+px(g.w)+';height:'+px(g.h)+';--p:'+lspGrad(L,g,a,0,e,kf)+';clip-path:path(evenodd,\'M0 0H'+g.w.toFixed(1)+'V'+g.h.toFixed(1)+'H0Z'+hole(g,L,0,0,g.w,g.h)+'\')"></i>')}
   for(const R0 of C){const el=R0.el,H=R0.H,near=[],cx=R0.x+R0.w/2,cy=R0.y+R0.h/2;if(!H||lit.has(el))continue;
    for(const L of Ls){if(L.el===el||el.contains(L.el)||L.el.contains(el))continue;if(L.grp&&el.parentElement===L.grp)continue;/* one body with the lamp */
     const dx=Math.max(L.x-(R0.x+R0.w),R0.x-(L.x+L.w),0),dy=Math.max(L.y-(R0.y+R0.h),R0.y-(L.y+L.h),0),d=Math.hypot(dx,dy);if(d>=REACH)continue;
     /* the lamp's nearest point, and whether something that stands out is in the way */
     const qx=Math.min(Math.max(cx,L.x),L.x+L.w),qy=Math.min(Math.max(cy,L.y),L.y+L.h);let I=Math.exp(-d/LAM);
     for(const B of C){if(B===R0||B.H<=0||B.el===L.el||B.el.contains(el)||el.contains(B.el)||(L.grp&&B.el.parentElement===L.grp))continue;if(lspCross(qx,qy,cx,cy,B)){I*=.22;break}}
     let vx=qx-cx,vy=qy-cy;const m=Math.hypot(vx,vy)||1;vx/=m;vy/=m;if(I>.03)near.push({L,d,I,vx,vy,ang:Math.atan2(vx,-vy)*180/Math.PI})}
    if(!near.length)continue;const R=box(el);if(!R)continue;near.sort((a,b)=>b.I-a.I);near.length=Math.min(near.length,2);
    const glass=lspMat(el,fx)[0]==='glass',up=H>0,side=[[0,-1],[1,0],[0,1],[-1,0]].map(n=>{let v=0;for(const q of near)v+=q.I*Math.max(0,(up?-1:1)*(n[0]*q.vx+n[1]*q.vy));return'rgba(0,0,0,'+Math.min(.5,(up?.42:.5)*v).toFixed(3)+')'});
    let sh='';for(const q of near){const A=Math.abs(H);
      if(up){/* the shadow: its length from the height (the lamp counts as HL px high), its softness from the lamp's width */
       const len=Math.min(3*A+2,A*Math.max(q.d,4)/(HL-A)),pen=Math.min(8,.8+q.L.span*len/Math.max(q.d+q.L.span*.5,6)*.5)*(glass?.6:1),al=(glass?.26:.46)*q.I;
       sh+=(sh?',':'')+px(-q.vx*len*.5)+' '+px(-q.vy*len*.5)+' '+px(pen*.7)+' rgba(0,0,0,'+al.toFixed(3)+'),'+px(-q.vx*len)+' '+px(-q.vy*len)+' '+px(pen)+' rgba(0,0,0,'+(al*.5).toFixed(3)+')'}
      else sh+=(sh?',':'')+'inset '+px(-q.vx*A*(.7+q.I))+' '+px(-q.vy*A*(.7+q.I))+' '+px(A+.5)+' rgba(0,0,0,'+(.42*q.I).toFixed(3)+')'}
    const n0=near[0],n1=near[1],ra=up?84:50,rim=q=>lspGrad(q.L,{x:R.x-1.25,y:R.y-1.25},ra*Math.min(1,q.I/Math.exp(-q.d/LAM)),45,RIM,2.5),an=q=>(up?q.ang:q.ang+180).toFixed(0)+'deg';
    out.push('<i class="lspR" style="'+n0.L.col+pos(R)+';border-color:'+side.join(' ')+(up?';--f:'+near.map(q=>lspGrad(q.L,R,11*Math.min(1,q.I/Math.exp(-q.d/LAM)),0,REACH)).join(','):'')+';--r:'+rim(n0)+';--a:'+an(n0)+(n1?';--r2:'+rim(n1)+';--a2:'+an(n1):'')+';box-shadow:'+sh+'"></i>')}
   /* the surface under each lamp; every control on it (and the lamps) is cut out, and it ends where the surface ends, so only the background takes the grain or the mirror image */
   for(const L of Ls){if(L.bulb)continue;const M=lspMat(L.el,fx),glass=M[0]==='glass',sf=M[1]===fx?null:loc(M[1].getBoundingClientRect()),e=34+L.span*.2,
     g=glass?{x:L.x,y:L.y+L.h+2,w:L.w,h:Math.min(26,L.h*1.3)}:{x:L.x-e,y:L.y-e,w:L.w+2*e,h:L.h+2*e},
     a0=sf?Math.max(0,sf.x-g.x):0,b0=sf?Math.max(0,sf.y-g.y):0,a1=sf?Math.min(g.w,sf.x+sf.w-g.x):g.w,b1=sf?Math.min(g.h,sf.y+sf.h-g.y):g.h;if(a1-a0<2||b1-b0<2)continue;
    let cp='M'+a0.toFixed(1)+' '+b0.toFixed(1)+'H'+a1.toFixed(1)+'V'+b1.toFixed(1)+'H'+a0.toFixed(1)+'Z';const cut=new Set();
    /* a control inside another (a cap in its slot) is covered by the outer one's hole; the same box is never cut twice (that would fill it again) */
    for(const b of C.concat(Ls)){if(cut.has(b.el))continue;let inner=false;for(const o of C)if(o!==b&&o.el!==b.el&&o.el.contains(b.el)){inner=true;break}if(inner)continue;cut.add(b.el);cp+=hole(g,b,a0,b0,a1,b1)}
    const rx=g.w/2,ry=g.h/2,c0=Math.max(L.w,L.h)/2/Math.max(rx,ry);let m='radial-gradient(ellipse '+px(rx)+' '+px(ry)+' at 50% 50%,rgba(0,0,0,.85) '+(c0*100).toFixed(1)+'%';
    for(const u of [.2,.4,.6,.8])m+=',rgba(0,0,0,'+(.85*Math.exp(-3*u)).toFixed(3)+') '+((c0+(1-c0)*u)*100).toFixed(1)+'%';m+=',transparent 100%)';
    out.push('<i class="'+(glass?'lspS':'lspG')+'" style="'+L.col+'left:'+px(g.x)+';top:'+px(g.y)+';width:'+px(g.w)+';height:'+px(g.h)+(glass?';border-radius:'+rad(L.el):';--m:'+m)+';clip-path:path(evenodd,\''+cp+'\')">'+(glass?'':'<b></b><b></b><b></b><b></b>')+'</i>')}}
  if(!out.length){if(lay&&lay.firstChild)lay.replaceChildren();return}
  if(!lay){lay=room.lay||document.createElement('div');lay.className='lspL';lay.setAttribute('aria-hidden','true');fx.appendChild(lay)}room.lay=lay;
  /* only what changed is touched: boxes that stay keep their element (and do not fade in again) */
  const want=new Set(out),have=new Set();for(const n of [...lay.children]){if(want.has(n._k)&&!have.has(n._k))have.add(n._k);else n.remove()}
  let add='';const ks=[];for(const s of out)if(!have.has(s)){have.add(s);add+=s;ks.push(s)}
  if(add){const t=document.createElement('template');t.innerHTML=add;const fresh=[...t.content.children];fresh.forEach((n,i)=>{n._k=ks[i];n.classList.add('lspN');lay.appendChild(n)});setTimeout(()=>{for(const n of fresh)n.classList.remove('lspN')},260)}}
 function lspPass(){tA=0;for(const r of ROOMS)try{lspRoom(r)}catch(e){console.error('light engine (LSP)',e)}}
 /* a change is taken up in the very next frame (a fader cap being dragged is followed at the screen's own rate), and once more when a short motion has ended */
 function lspSoon(){if(!tA)tA=requestAnimationFrame(lspPass);clearTimeout(tB);tB=setTimeout(lspSoon2,520)}
 function lspSoon2(){if(!tA)tA=requestAnimationFrame(lspPass)}
 const ro=new ResizeObserver(lspSoon),own=n=>n&&n.nodeType===1&&(n.classList.contains('lspL')||!!(n.closest&&n.closest('.lspL'))),
  ctl=n=>n.nodeType===1&&!own(n)&&(n.tagName==='BUTTON'||n.classList.contains('dev')||n.classList.contains('kn')||!!n.querySelector('button,.kn')),
  cap=n=>n.classList.contains('vk')||n.classList.contains('tvk');/* a fader cap that moves: its shadow moves with it */
 /* ---- the sun of the Settings mark (task SM / PL, wrapped): it lights up on hover already and is a lamp of the engine while it shines
    (its sharp drawing when the interface is zoomed is a one-line change in smSize, see tools/edits/taskLSP2.py) */
 function lspSun(){const b=document.getElementById('bLogo'),H=window.SM_HOOKS;if(!b||!H||typeof smTo!=='function')return;let hov=false;
  const lamp=()=>{let on=hov;try{on=on||!!H.state().open}catch(e){}
   try{const c=smColours(),v=c.sun||c.gold;b.dataset.lspC='rgb('+v.map(Math.round).join(',')+')'}catch(e){b.dataset.lspC='#ffd166'}
   b.dataset.lspBulb='7';b.classList.toggle('lspOn',!!on)};
  b.addEventListener('pointerenter',()=>{hov=true;smTo('L',1,H.K.litOn,false,true);lamp()});
  b.addEventListener('pointerleave',()=>{hov=false;let open=false;try{open=!!H.state().open}catch(e){}if(!open)smTo('L',0,H.K.litOff,false,true);lamp()});
  const set=document.getElementById('set');if(set)new MutationObserver(()=>setTimeout(lamp,0)).observe(set,{attributes:true,attributeFilter:['hidden']});
  lamp()}
 function lspStart(){for(const r of ROOMS){const fx=document.getElementById(r.id);if(!fx)continue;ro.observe(fx);
   if(r.deep)new MutationObserver(ms=>{if(r.lay&&!r.lay.isConnected)fx.appendChild(r.lay);for(const m of ms){if(own(m.target))continue;
     if(m.type==='attributes'){if(m.attributeName==='style'?cap(m.target):(m.target.tagName==='BUTTON'||m.target.classList.contains('dev')||m.target===fx)){lspSoon();return}}
     else{for(const n of m.addedNodes)if(ctl(n)){lspSoon();return}for(const n of m.removedNodes)if(ctl(n)){lspSoon();return}}}})
    .observe(fx,{subtree:true,childList:true,attributes:true,attributeFilter:['class','aria-pressed','hidden','style']});
   else for(const el of fx.querySelectorAll(':scope>button'))new MutationObserver(lspSoon).observe(el,{attributes:true,attributeFilter:['class']})}
  try{lspSun()}catch(e){console.error('light engine (LSP), sun',e)}
  addEventListener('resize',lspSoon,{passive:true});lspSoon()}
 if(document.readyState==='loading')document.addEventListener('DOMContentLoaded',lspStart);else lspStart()})();
