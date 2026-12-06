/* ===== task LSP 2 (Ilja, 6 Dec 2026): a small light engine. Every chosen glass button of a device is a lamp, and so is the sun of the
   Settings mark while it shines. The engine measures where the lamps are and what stands near them (buttons, menus, knobs, sliders, switches,
   read-outs; RCV below) and draws, in one layer per room (the devices panel, the transport bar):
   - a pool of light round each lamp that is bright at the lamp and dies away fast, like an LED (not cut off by the box a button sits in);
   - on each control within reach, a lit rim and a faint wash on the side that faces the lamp, fading with distance (two lamps add up);
   - behind each control, a soft shadow thrown away from the lamp, longer and darker the closer the lamp is;
   - surfaces: every lamp lies on a matte or a glass surface (LSP_MAT below: the nearest parent that matches decides; an element can also say
     data-lsp="glass" or "matte"; other lanes add theirs with LSP_HOOKS.material(selector,kind)). On matte the light shows a very fine paper grain,
     lit from the lamp's side with tiny shadows, see-through (white and black specks only) so it sits on any theme. On glass there is no grain:
     the lamp is mirrored faintly in the surface under it. Devices are matte; their pictures and the liquid glass bars (.lg) are glass.
   It runs only when something changes (a button is chosen, a device is added, folded or resized, the sun goes on or off): one measuring pass,
   then plain painted boxes that scroll with their room. Nothing per frame, no canvas; new boxes fade in once. The layer is an element of its
   own (like the chain's arrows); no control's own markup or style is touched. Device colours come from the theme's accent. */
(function lspLight(){const G='var(--lspC,var(--lfGlow,var(--tm-accent,#4c8dff)))',mix=(p,w)=>'color-mix(in srgb,'+(w?'color-mix(in srgb,'+G+' '+(100-w)+'%,#fff)':G)+' '+(+p).toFixed(1)+'%,transparent)',
 grp=['.seg','.abt','.etm','.ndtb','.eqty'],LIT=grp.map(g=>'.dev '+g+'>button.on,.dev '+g+'>button[aria-pressed="true"]').join(','),
 RCV='button,select,.kn>svg,.hb,.vb>.vt,.wst,label.tgl>i,.lcd',REACH=92,LAM=30,RIM=58,GE=50,st=document.createElement('style'),
 ROOMS=[{id:'fxin',lit:LIT,deep:true},{id:'tr',lit:'#bLogo.lspOn',deep:false}],
 LSP_MAT=[['glass','.dfv,.pinw,.glf'],['matte','.dev'],['glass','.lg']],
 tile=az=>'url("data:image/svg+xml,'+encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" width="128" height="128"><filter id="f" x="0" y="0" width="100%" height="100%" color-interpolation-filters="sRGB">'+
  '<feTurbulence type="fractalNoise" baseFrequency="1.1 1.5" numOctaves="2" seed="11" stitchTiles="stitch" result="n"/><feDiffuseLighting in="n" surfaceScale=".9" diffuseConstant="1" lighting-color="#fff" result="l"><feDistantLight azimuth="'+az+'" elevation="30"/></feDiffuseLighting>'+
  '<feColorMatrix in="l" type="matrix" values="0 0 0 0 1 0 0 0 0 1 0 0 0 0 1 1.5 0 0 0 -.75" result="a"/><feColorMatrix in="l" type="matrix" values="0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 -1.9 0 0 0 .95" result="b"/>'+
  '<feMerge><feMergeNode in="a"/><feMergeNode in="b"/></feMerge></filter><rect width="100%" height="100%" filter="url(#f)"/></svg>')+'")',
 half=(a,b)=>'linear-gradient(90deg,'+a+' 38%,'+b+' 62%)';
 st.textContent='.lspL{position:absolute;left:0;top:0;width:0;height:0;pointer-events:none;z-index:3}'+
  '.lspL>i{position:absolute;display:block;box-sizing:border-box;pointer-events:none;animation:lspIn .38s ease-out}@keyframes lspIn{from{opacity:0}}'+
  '.lspL>.lspP{box-shadow:0 0 3px '+mix(30)+',0 0 7px '+mix(19)+',0 0 15px '+mix(11)+',0 0 30px 1px '+mix(6)+',0 0 60px 2px '+mix(3)+'}'+
  '.lspL>.lspR{background:var(--f)}.lspL>.lspR::before{content:"";position:absolute;inset:0;border-radius:inherit;padding:1.25px;background:var(--r);'+
  '-webkit-mask:linear-gradient(#000 0 0) content-box,linear-gradient(#000 0 0);-webkit-mask-composite:xor;mask-composite:exclude}'+
  /* matte: the paper grain, lit from the right on the lamp's left and from the left on its right; glass: the lamp mirrored under it */
  '.lspL>.lspG::before,.lspL>.lspG::after{content:"";position:absolute;inset:0;opacity:.42;background:'+tile(0)+' 0 0/128px 128px;'+
  '-webkit-mask-image:var(--m),'+half('#000','transparent')+';mask-image:var(--m),'+half('#000','transparent')+';-webkit-mask-composite:source-in;mask-composite:intersect}'+
  '.lspL>.lspG::after{background-image:'+tile(180)+';-webkit-mask-image:var(--m),'+half('transparent','#000')+';mask-image:var(--m),'+half('transparent','#000')+'}'+
  '.lspL>.lspS{background:linear-gradient(180deg,'+mix(26,35)+','+mix(9,20)+' 42%,transparent);transform:perspective(60px) rotateX(-16deg);transform-origin:50% 0;filter:blur(.6px)}'+
  '@media (prefers-reduced-motion:reduce){.lspL>i{animation:none}}';
 document.head.appendChild(st);
 let tA=0,tB=0;const seen=new WeakSet();
 window.LSP_HOOKS=Object.assign(window.LSP_HOOKS||{},{material(sel,kind){LSP_MAT.unshift([kind==='glass'?'glass':'matte',sel]);lspSoon()},refresh(){lspSoon()}});
 /* the part of a box that its clipping parents let through */
 function lspClip(el,r,root,cache){let x0=r.left,y0=r.top,x1=r.right,y1=r.bottom;
  for(let p=el.parentElement;p&&p!==root;p=p.parentElement){let q=cache.get(p);
   if(q===undefined){const o=getComputedStyle(p);q=(o.overflowX!=='visible'||o.overflowY!=='visible')?p.getBoundingClientRect():null;cache.set(p,q)}
   if(q){x0=Math.max(x0,q.left);y0=Math.max(y0,q.top);x1=Math.min(x1,q.right);y1=Math.min(y1,q.bottom)}}
  return x1-x0>2&&y1-y0>2?{x:x0,y:y0,w:x1-x0,h:y1-y0}:null}
 /* the surface a lamp lies on: [kind, the element that is the surface] */
 function lspMat(el,root){for(let p=el.parentElement;p&&p.nodeType===1;p=p.parentElement){const d=p.dataset&&p.dataset.lsp;if(d==='glass'||d==='matte')return[d,p];for(const m of LSP_MAT)if(p.matches(m[1]))return[m[0],p];if(p===root)break}return['matte',root]}
 function lspGrad(L,R,a,w,reach){/* one lamp seen from one box: full strength over the lamp itself, then an exponential fall */
  const rx=L.w/2+(reach||REACH),ry=L.h/2+(reach||REACH),c0=Math.min(.6,Math.max(L.w,L.h)/2/Math.max(rx,ry));let s='radial-gradient(ellipse '+rx.toFixed(1)+'px '+ry.toFixed(1)+'px at '+(L.x+L.w/2-R.x).toFixed(1)+'px '+(L.y+L.h/2-R.y).toFixed(1)+'px,'+mix(a,w)+' '+(c0*100).toFixed(1)+'%';
  for(const u of [.15,.3,.45,.6,.8])s+=','+mix(a*Math.exp(-3.4*u),w)+' '+((c0+(1-c0)*u)*100).toFixed(1)+'%';return s+',transparent 100%)'}
 function lspRoom(room){const fx=document.getElementById(room.id);if(!fx)return;let lay=fx.querySelector(':scope>.lspL');const els=fx.querySelectorAll(room.lit);
  if(!els.length){if(lay&&lay.firstChild)lay.replaceChildren();return}
  const fr=fx.getBoundingClientRect(),k=(fx.offsetWidth&&fr.width/fx.offsetWidth)||1,ox=fr.left+fx.clientLeft*k,oy=fr.top+fx.clientTop*k,sx=fx.scrollLeft,sy=fx.scrollTop,cache=new Map(),
   loc=r=>({x:(r.left-ox)/k+sx,y:(r.top-oy)/k+sy,w:r.width/k,h:r.height/k}),
   box=el=>{const r=el.getBoundingClientRect();if(r.width<3||r.height<3)return null;const c=lspClip(el,r,fx,cache);if(!c||c.w*c.h<r.width*r.height*.86)return null;
    return Object.assign(loc({left:c.x,top:c.y,width:c.w,height:c.h}),{el})},
   rad=el=>{if(el.tagName==='svg')return'50%';const c=getComputedStyle(el);return[c.borderTopLeftRadius,c.borderTopRightRadius,c.borderBottomRightRadius,c.borderBottomLeftRadius].join(' ')},
   px=v=>v.toFixed(1)+'px',pos=b=>'left:'+px(b.x)+';top:'+px(b.y)+';width:'+px(b.w)+';height:'+px(b.h)+';border-radius:'+(b.rad||rad(b.el));
  if(room.deep)for(const d of fx.querySelectorAll(':scope>.dev'))if(!seen.has(d)){seen.add(d);ro.observe(d)}
  const Ls=[],Rs=[],Hs=[],out=[];
  for(const el of els){const b=box(el);if(!b)continue;
   /* a lamp can name its own colour and a round bulb in its middle (the sun of the Settings mark) */
   const d=el.dataset;if(d.lspC)b.col='--lspC:'+d.lspC.replace(/[^#\w(),.% ]/g,'')+';';if(+d.lspBulb){const s=+d.lspBulb,cy=d.lspY!=null&&d.lspY!==''?+d.lspY:b.h/2;b.x+=b.w/2-s/2;b.y+=cy-s/2;b.w=b.h=s;b.rad='50%';b.bulb=true}
   b.col=b.col||'';Ls.push(b)}
  if(Ls.length){const lit=new Set(Ls.map(l=>l.el));
   for(const L of Ls)out.push('<i class="lspP" style="'+L.col+pos(L)+'"></i>');
   for(const el of fx.querySelectorAll(RCV)){if(el.closest('.lspL'))continue;const r0=el.getBoundingClientRect();if(r0.width<3||r0.height<3)continue;const R0=loc(r0),near=[];
    for(const L of Ls){if(L.el===el||el.contains(L.el)||L.el.contains(el))continue;
     const dx=Math.max(L.x-(R0.x+R0.w),R0.x-(L.x+L.w),0),dy=Math.max(L.y-(R0.y+R0.h),R0.y-(L.y+L.h),0),d=Math.hypot(dx,dy);if(d<REACH)near.push({L,d,I:Math.exp(-d/LAM)})}
    if(!near.length)continue;Hs.push(R0);const R=box(el);if(!R)continue;Rs.push(R);near.sort((a,b)=>a.d-b.d);near.length=Math.min(near.length,3);
    let sh='';if(!lit.has(el))for(const n of near.slice(0,2)){let vx=R.x+R.w/2-(n.L.x+n.L.w/2),vy=R.y+R.h/2-(n.L.y+n.L.h/2);const m=Math.hypot(vx,vy)||1,o=2+5*n.I;
     sh+=(sh?',':'')+px(vx/m*o)+' '+px(vy/m*o)+' '+px(3+4*n.I)+' rgba(0,0,0,'+(.42*n.I).toFixed(3)+')'}
    /* each lamp's gradient carries its own colour: the nearest lamp's colour is used for the box */
    out.push('<i class="lspR" style="'+near[0].L.col+pos(R)+';--f:'+near.map(n=>lspGrad(n.L,R,lit.has(el)?7:15,0)).join(',')+';--r:'+near.map(n=>lspGrad(n.L,R,66,45,RIM)).join(',')+(sh?';box-shadow:'+sh:'')+'"></i>')}
   /* the surface under each lamp; the controls on it (and the lamps) are cut out, and it ends where the surface ends, so only the background takes the grain or the mirror image */
   for(const L of Ls){if(L.bulb)continue;const M=lspMat(L.el,fx),glass=M[0]==='glass',sf=M[1]===fx?null:loc(M[1].getBoundingClientRect()),
     g=glass?{x:L.x,y:L.y+L.h+2,w:L.w,h:Math.min(26,L.h*1.3)}:{x:L.x-GE,y:L.y-GE,w:L.w+2*GE,h:L.h+2*GE},
     a0=sf?Math.max(0,sf.x-g.x):0,b0=sf?Math.max(0,sf.y-g.y):0,a1=sf?Math.min(g.w,sf.x+sf.w-g.x):g.w,b1=sf?Math.min(g.h,sf.y+sf.h-g.y):g.h;if(a1-a0<2||b1-b0<2)continue;
    let cp='M'+a0.toFixed(1)+' '+b0.toFixed(1)+'H'+a1.toFixed(1)+'V'+b1.toFixed(1)+'H'+a0.toFixed(1)+'Z';
    for(const b of Hs.concat(Ls)){const x0=Math.max(a0,b.x-g.x-1),y0=Math.max(b0,b.y-g.y-1),x1=Math.min(a1,b.x+b.w-g.x+1),y1=Math.min(b1,b.y+b.h-g.y+1);
     if(x1>x0&&y1>y0)cp+='M'+x0.toFixed(1)+' '+y0.toFixed(1)+'H'+x1.toFixed(1)+'V'+y1.toFixed(1)+'H'+x0.toFixed(1)+'Z'}
    const rx=g.w/2,ry=g.h/2,c0=Math.max(L.w,L.h)/2/Math.max(rx,ry);let m='radial-gradient(ellipse '+px(rx)+' '+px(ry)+' at 50% 50%,rgba(0,0,0,.85) '+(c0*100).toFixed(1)+'%';
    for(const u of [.2,.4,.6,.8])m+=',rgba(0,0,0,'+(.85*Math.exp(-3*u)).toFixed(3)+') '+((c0+(1-c0)*u)*100).toFixed(1)+'%';m+=',transparent 100%)';
    out.push('<i class="'+(glass?'lspS':'lspG')+'" style="'+L.col+'left:'+px(g.x)+';top:'+px(g.y)+';width:'+px(g.w)+';height:'+px(g.h)+(glass?';border-radius:'+rad(L.el):';--m:'+m)+';clip-path:path(evenodd,\''+cp+'\')"></i>')}}
  if(!out.length){if(lay&&lay.firstChild)lay.replaceChildren();return}
  if(!lay){lay=document.createElement('div');lay.className='lspL';lay.setAttribute('aria-hidden','true');fx.appendChild(lay)}
  /* only what changed is touched: boxes that stay keep their element (and do not fade in again) */
  const want=new Set(out),have=new Set();for(const n of [...lay.children]){if(want.has(n._k)&&!have.has(n._k))have.add(n._k);else n.remove()}
  let add='';const ks=[];for(const s of out)if(!have.has(s)){have.add(s);add+=s;ks.push(s)}
  if(add){const t=document.createElement('template');t.innerHTML=add;[...t.content.children].forEach((n,i)=>{n._k=ks[i];lay.appendChild(n)})}}
 function lspPass(){tA=0;for(const r of ROOMS)try{lspRoom(r)}catch(e){console.error('light engine (LSP)',e)}}
 function lspSoon(){if(!tA)tA=setTimeout(lspPass,70);clearTimeout(tB);tB=setTimeout(lspPass,520)/* once more when a short motion has ended */}
 const ro=new ResizeObserver(lspSoon),own=n=>n&&n.nodeType===1&&(n.classList.contains('lspL')||!!(n.closest&&n.closest('.lspL'))),
  ctl=n=>n.nodeType===1&&!own(n)&&(n.tagName==='BUTTON'||n.classList.contains('dev')||n.classList.contains('kn')||!!n.querySelector('button,.kn'));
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
   if(r.deep)new MutationObserver(ms=>{for(const m of ms){if(own(m.target))continue;
     if(m.type==='attributes'){if(m.target.tagName==='BUTTON'||m.target.classList.contains('dev')||m.target===fx){lspSoon();return}}
     else{for(const n of m.addedNodes)if(ctl(n)){lspSoon();return}for(const n of m.removedNodes)if(ctl(n)){lspSoon();return}}}})
    .observe(fx,{subtree:true,childList:true,attributes:true,attributeFilter:['class','aria-pressed','hidden']});
   else for(const el of fx.querySelectorAll(':scope>button'))new MutationObserver(lspSoon).observe(el,{attributes:true,attributeFilter:['class']})}
  try{lspSun()}catch(e){console.error('light engine (LSP), sun',e)}
  addEventListener('resize',lspSoon,{passive:true});lspSoon()}
 if(document.readyState==='loading')document.addEventListener('DOMContentLoaded',lspStart);else lspStart()})();
