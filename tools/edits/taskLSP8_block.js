/* ===== task LSP 8 (Ilja, 7 Dec 2026): the light engine for the whole interface. Every lit button is a lamp in its own colour (read from how it
   is painted: solo red, mute yellow, record, play, the metronome, the keyboard ...), in the devices, the track headers, the mixer, the top bar and
   the transport bar; the selected track and the selected mixer channel are wide, faint lamps that shine round themselves, never inside. Nothing is
   listed by hand: the buttons are found where they are each time, so moving them changes nothing. Matte surfaces carry a very faint flat grain
   where no light falls. Below: the engine as built in LSP 3 to 7.
   ===== task LSP 3 (Ilja, 6 Dec 2026; replaces the engine of LSP 2): the light engine, on the rules of real light.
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
 LSP_MAP=[['.mxf .fv i>em.lspK',5]/* task LSP 10: the cap of a mixer fader */,['.hdr .ms>.pic',1.5]/* task LSP 15: the tile itself (with its round corners), so its highlight follows them */,['.hdr .ms:not(:has(>.pic))',1.5]/* task LSP 11: the square instrument icon of a track is a tile of its own, no grain on it */,['.kn>svg',-2.5],['.vb>.vt>.vk,.tvt>.tvk',5],['.vb>.vt,.tvt,.hb,.wst',-2],['label.tgl>i',-1.5],['.lcd',-1.5],['.tdm,#hdrin .vm',-1.5]/* task LSP 4: a level meter is a sunk-in light of its own; task LSP 22: also the track header's meter (.vm), so no grain lies inside it */,['select',1.5],['button',2.5],['input:not([type=range]):not([type=hidden]),[role="button"]',1.5]],
 LSP_MAT=[['glass','.dfv,.pinw,.glf'],['matte','.dev,.hdr,.mx'],['glass','.lg,#ptabs']],FLAT='.dev,.hdr,.mx',
 REACH=92,LAM=30,RIM=84,HL=14,BIGR=96,HK=[1.4,.85,.35]/* task LSP 15: the widths of the nested highlight shapes */,HT=2.3,HREF=30,HSZ=20,HLAM=22,SELX=2,RIMEL='.hdr .ms>.pic',WELL='#hdrin .hdr .hb'/* task LSP 22: the track volume slider, a well cut into the header */,st=document.createElement('style'),
 GEN='button.on,button[aria-pressed="true"],button.arm,button.rec,#bRec,#bTM',FRAME='.hdr.sel,.mx.sel',SOFT='#bTM',TINT='.lnb.on',MVR=34,MVL=16,/* task LSP 26 (Ilja, 9 Dec 03:31): record and the automation lanes button throw their light further, no brighter close by */THROW='button.arm.on,button.rec,#bRec.on,#bRec.rec,.lnb.on',THR=1.6,
 ROOMS=[{sel:'#fxin'},{sel:'#tr',lit:'#bLogo.lspOn,'+GEN},{sel:'#hdrin',gain:1.9,far:1.35,open:true}/* task LSP 9: on the tracks the highlights, shadows and grain are stronger and reach further; the coloured pool is not */,{sel:'#ptabs'},{sel:'#mixWin .mxs',skip:'.mx.master'},{sel:'#mixWin .mx.master'}/* task LSP 21 (Ilja, 7 Dec 06:10): the master strip stands in front of the mixer's layer (it sticks to the side), so the light of its own lit buttons (A and B, the pin) was hidden behind it; it is a room of its own */],
 tile=az=>'url("data:image/svg+xml,'+encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" width="128" height="128"><filter id="f" x="0" y="0" width="100%" height="100%" color-interpolation-filters="sRGB">'+
  '<feTurbulence type="fractalNoise" baseFrequency="2.1 2.7" numOctaves="2" seed="11" stitchTiles="stitch" result="n"/><feDiffuseLighting in="n" surfaceScale=".8" diffuseConstant="1" lighting-color="#fff" result="l"><feDistantLight azimuth="'+az+'" elevation="30"/></feDiffuseLighting>'+
  '<feColorMatrix in="l" type="matrix" values="0 0 0 0 1 0 0 0 0 1 0 0 0 0 1 1.5 0 0 0 -.75" result="a"/><feColorMatrix in="l" type="matrix" values="0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 -1.9 0 0 0 .95" result="b"/>'+
  '<feMerge><feMergeNode in="a"/><feMergeNode in="b"/></feMerge></filter><rect width="100%" height="100%" filter="url(#f)"/></svg>')+'")',
 /* task LSP 8: the same grain with no light on it, flat */
 flat='url("data:image/svg+xml,'+encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" width="128" height="128"><filter id="f" x="0" y="0" width="100%" height="100%" color-interpolation-filters="sRGB">'+
  '<feTurbulence type="fractalNoise" baseFrequency="2.1 2.7" numOctaves="2" seed="11" stitchTiles="stitch" result="n"/><feColorMatrix in="n" type="matrix" values="0 0 0 0 1 0 0 0 0 1 0 0 0 0 1 3 0 0 0 -1.5" result="a"/><feColorMatrix in="n" type="matrix" values="0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 -3 0 0 0 1.5" result="b"/>'+
  '<feMerge><feMergeNode in="a"/><feMergeNode in="b"/></feMerge></filter><rect width="100%" height="100%" filter="url(#f)"/></svg>')+'")',
 /* the weight of one light direction round the lamp: a cosine lobe, as a conic mask (css angle c = where on the lamp's clock this direction lights) */
 lobe=c=>'conic-gradient(from '+(c-90)+'deg at 50% 50%,transparent 0deg,rgba(0,0,0,.5) 30deg,rgba(0,0,0,.87) 60deg,#000 90deg,rgba(0,0,0,.87) 120deg,rgba(0,0,0,.5) 150deg,transparent 180deg,transparent 360deg)',
 ring='linear-gradient(#000 0 0) content-box,linear-gradient(#000 0 0)';
 let css='.lspL{position:absolute;left:0;top:0;width:0;height:0;pointer-events:none;z-index:3}'+
  '.lspL>i{position:absolute;display:block;box-sizing:border-box;pointer-events:none;}.lspL>i.lspN{animation:lspIn .22s ease-out}@keyframes lspIn{from{opacity:0}}'+
  /* task LSP 24 (Ilja, 9 Dec 01:14): while the tracks are scaled, a row of header controls stays until about a fifth of it is cut off, then it goes
     (it was dropped as soon as one pixel was missing); the part that does not fit is cut by the header's control area */
  'html body #hdrin#hdrin#hdrin#hdrin.hcz:not(.tiny) .hdr.hdr .zm .zw{max-height:max(calc(var(--zp,21px) - 3px),calc(round(down,calc(var(--th) - 27px + (var(--zp,21px) - 3px) * .5),var(--zp,21px)) - 3px))!important}'+
  'html body #hdrin#hdrin#hdrin#hdrin#hdrin#hdrin.hcz.hgd:not(.ufsm) .hdr.hdr .zm .zw{max-height:max(18px,calc(round(down,calc(var(--th) - 6px + 9px),21px) - 3px))!important}'+
  'html body #hdrin#hdrin#hdrin#hdrin#hdrin#hdrin.hcz.ufsm:not(.tiny):not(.hgd) .hdr.hdr .zm .zw{max-height:max(11px,calc(round(down,calc(var(--th) - 23px + 5.5px),13px) - 2px))!important}'+
  'html body #hdrin#hdrin#hdrin#hdrin#hdrin#hdrin.hcz.hgd.ufsm .hdr.hdr .zm .zw{max-height:max(11px,calc(round(down,calc(var(--th) - 6px + 5.5px),13px) - 2px))!important}'+
  '.lspL>.lspP{background:var(--p)}'+
  '.lspL>.lspMv{opacity:calc(var(--mv,0) * var(--mk,1));box-shadow:inset var(--mx) var(--my) 0 var(--mvc,#1fc8e0),inset calc(var(--mx) * 3) calc(var(--my) * 3) 3px color-mix(in srgb,var(--mvc,#1fc8e0) 22%,transparent)}'+
  /* task LSP 26: Mute, Solo and Record in the Mixer in exactly the track header's colours (mute yellow, solo red, record red) */
  'html body #mixWin .mx button.m.on{background:linear-gradient(rgb(255,212,94),rgb(224,167,33))!important;color:rgb(27,20,4)!important;border-color:rgb(138,100,14)!important}'+
  'html body #mixWin .mx button.s.on{background:linear-gradient(rgb(255,116,116),rgb(214,60,60))!important;color:#fff!important;border-color:rgb(122,20,20)!important}'+
  'html body #mixWin .mx button.arm.on{background:rgb(232,65,60)!important;color:#fff!important}'+
  /* a lit edge: the distance fall (--r) times the facing (--a: a ramp towards the lamp), kept to a 1.25 px ring */
  /* task LSP 7: a lit control is a bevelled body. Its highlight and shade are inset shadows (so they follow its round shape, inside it), one layer per lamp, faded with the distance from that lamp by a mask */
  '.lspL>.lspM::before,.lspL>.lspM::after{content:"";position:absolute;inset:0;border-radius:inherit;box-shadow:var(--hi);-webkit-mask:var(--r);mask:var(--r)}'+
  '.lspL>.lspM::after{box-shadow:var(--hi2,none);-webkit-mask:var(--r2,none);mask:var(--r2,none)}'+
  '.lspL>.lspG>b{position:absolute;inset:0;opacity:.33;background-size:128px 128px}'+
  /* task LSP 22: the track volume slider is a well in the header even with no lamp near: the top wall in shade, a faint lit bottom wall, the outer bottom lip catching the room light */
  'html body #hdrin .hdr .hb{box-shadow:0 1px 0 rgba(255,255,255,.1),0 -1px 0 rgba(0,0,0,.45)!important}'+
  /* the walls' shade lies over the handle and the readout too (they sit down in the well), on a plain static layer of the slider itself */
  'html body #hdrin .hdr .hb::after{content:"";position:absolute;inset:0;pointer-events:none;z-index:3;box-shadow:inset 0 2px 3px rgba(0,0,0,.9),inset 1px 0 2px rgba(0,0,0,.35),inset 0 -1px 0 rgba(255,255,255,.06)}'+
  '.lspL>.lspF{opacity:.055;background-size:128px 128px;background-image:'+flat+'}'+
  '.lspL>.lspS{background:linear-gradient(180deg,'+mix(26,35)+','+mix(9,20)+' 42%,transparent);transform:perspective(60px) rotateX(-16deg);transform-origin:50% 0;filter:blur(.6px)}'+
  /* task LSP 15: the picture tile of a track floats a little above the header: a close, soft shadow */
  '.hdr .ms>.pic{box-shadow:0 .5px 0 rgba(0,0,0,.45),.5px 1.5px 1px rgba(3,4,5,.4),1px 3px 4px rgba(3,4,5,.32)}'+
  '@media (prefers-reduced-motion:reduce){.lspL>i.lspN{animation:none}}';
 /* grain: light from azimuth az (svg: clockwise from +x) falls on the points on the opposite side of the lamp */
 [0,90,180,270].forEach((az,i)=>{const m='var(--m),'+lobe((az+270)%360);css+='.lspL>.lspG>b:nth-child('+(i+1)+'){background-image:'+tile(az)+';-webkit-mask-image:'+m+';mask-image:'+m+';-webkit-mask-composite:source-in;mask-composite:intersect}'});
 st.textContent=css;document.head.appendChild(st);
 let tA=0,tB=0;const seen=new WeakSet();
 window.LSP_HOOKS=Object.assign(window.LSP_HOOKS||{},{material(sel,kind){LSP_MAT.unshift([kind==='glass'?'glass':'matte',sel]);lspDirty()},relief(sel,h){LSP_MAP.unshift([sel,+h||0]);RCV=LSP_MAP.map(m=>m[0]).join(',');lspDirty()},map:()=>LSP_MAP.map(m=>m.slice()),refresh(){lspDirty()},touch(){lspSoon()}});
 let RCV=LSP_MAP.map(m=>m[0]).join(',');
 /* task LSP 8: is this button lit, and in which colour? Read from its own paint (first colour of its gradient, else its background); kept per button until its class changes */
 const paint=new WeakMap(),SHP=new WeakMap();let epoch=0;
 function lspRgb(v){const m=/rgba?\(\s*([\d.]+)[ ,]+([\d.]+)[ ,]+([\d.]+)(?:\s*[,/]\s*([\d.]+))?/.exec(v)||/color\(srgb\s+([\d.]+)\s+([\d.]+)\s+([\d.]+)(?:\s*\/\s*([\d.]+))?/.exec(v);if(!m)return null;const f=/^color/.test(m[0])?255:1;return[m[1]*f,m[2]*f,m[3]*f,m[4]==null?1:+m[4]]}
 function lspPaint(el){const key=epoch+'|'+el.className+'|'+el.getAttribute('aria-pressed');let p=paint.get(el);if(p&&p.key===key)return p.c;
  let c=null;if(el.matches(LIT))c='';else{const s=getComputedStyle(el),frame=el.matches(FRAME),soft=el.matches(SOFT);
   let v=soft?lspRgb(s.color):frame?(parseFloat(s.borderTopWidth)>1&&lspRgb(s.borderTopColor))||lspRgb(s.backgroundColor):(s.backgroundImage!=='none'&&lspRgb(s.backgroundImage))||lspRgb(s.backgroundColor);
   if(v&&(frame||soft||v[3]>=.5)){const mx=Math.max(v[0],v[1],v[2]),mn=Math.min(v[0],v[1],v[2]);
    if(frame&&mx>0){const g=255/mx;c='rgb('+v.slice(0,3).map(x=>Math.round(Math.min(255,x*g))).join(',')+')'}
    else if(soft||(mx>=150&&(mx-mn)/mx>=.3)||mx>=218)c='rgb('+v.slice(0,3).map(Math.round).join(',')+')'}
   /* task LSP 23 (Ilja, 8 Dec 21:38): the yellow automation lanes button is lit by its yellow text and rim over a faint wash, so its paint
      alone did not count as a lamp; such a button shines in its own text colour, as strong as the other lit buttons */
   if(c==null&&el.matches(TINT)){const t=lspRgb(s.color);if(t&&t[3]>=.5&&Math.max(t[0],t[1],t[2])>=150)c='rgb('+t.slice(0,3).map(Math.round).join(',')+')'}
   /* task SPB (Ilja, 8 Dec 21:48): a lit button can name its lamp colour in CSS (--lspLamp), when its paint is dark or a faint wash: the Mixer
      button shines in the theme's blue, the Spectrum button next to it in violet, and each lights the other */
   if(c==null){const t=lspRgb(s.getPropertyValue('--lspLamp'));if(t)c='rgb('+t.slice(0,3).map(Math.round).join(',')+')'}}
  paint.set(el,{key,c});return c}
 const HGT=new WeakMap();
 function lspHeight(el){const key=RCV.length+'|'+(typeof el.className==='string'?el.className:'');let h=HGT.get(el);if(h&&h.key===key)return h.v;let v=0;for(const m of LSP_MAP)if(el.matches(m[0])){v=m[1];break}HGT.set(el,{key,v});return v}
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
 function lspRoom(room){const fx=document.querySelector(room.sel);if(!fx)return;if(fx.classList.contains('uvz')&&room.lay&&room.lay.isConnected)return;/* task LSP 25: a pinch holds the header; its lights follow the rows (lspUv) */if(room.el!==fx){room.el=fx;room.lay=null;lspWatch(room,fx)}let lay=room.lay&&room.lay.isConnected&&room.lay.parentElement===fx?room.lay:fx.querySelector(':scope>.lspL');let els=fx.querySelectorAll((room.lit||GEN)+','+FRAME);if(room.skip)els=[...els].filter(e=>!e.closest(room.skip));const flats=fx.matches(FLAT)?[fx]:[...fx.querySelectorAll(FLAT)];
  if(!els.length&&!flats.length){if(lay&&lay.firstChild)lay.replaceChildren();return}
  const GN=room.gain||1,FAR=room.far||1,fr=fx.getBoundingClientRect(),k=(fx.offsetWidth&&fr.width/fx.offsetWidth)||1,ox=fr.left+fx.clientLeft*k,oy=fr.top+fx.clientTop*k,sx=fx.scrollLeft,sy=fx.scrollTop,cache=new Map(),
   loc=r=>({x:(r.left-ox)/k+sx,y:(r.top-oy)/k+sy,w:r.width/k,h:r.height/k}),
   box=el=>{const r=el.getBoundingClientRect();if(r.width<3||r.height<3)return null;const c=lspClip(el,r,fx,cache);if(!c||c.w*c.h<r.width*r.height*.86)return null;
    return Object.assign(loc({left:c.x,top:c.y,width:c.w,height:c.h}),{el})},
   /* task LSP 8: the shape of a control: its own round corners, or those of the round frame that holds it where its corner sits in the frame's corner */
   rr=(e,w,h)=>{const c=getComputedStyle(e),m=Math.min(w,h)/2;return[c.borderTopLeftRadius,c.borderTopRightRadius,c.borderBottomRightRadius,c.borderBottomLeftRadius].map(v=>{const n=parseFloat(v)||0;return Math.min(m,/%/.test(v)?n/100*Math.min(w,h):n)})},
   shape=el=>{let s=shapes.get(el);if(s)return s;const r=el.getBoundingClientRect(),key=epoch+'|'+(typeof el.className==='string'?el.className:'')+'|'+r.width.toFixed(1)+'|'+r.height.toFixed(1)+'|'+k.toFixed(3),old=SHP.get(el);if(old&&old.key===key){shapes.set(el,old.s);return old.s}if(el.tagName==='svg')s=Array(4).fill(Math.min(r.width,r.height)/2/k);else{s=rr(el,r.width/k,r.height/k);
     for(let p=el.parentElement,i=0;p&&p!==fx&&i<3;p=p.parentElement,i++){const q=p.getBoundingClientRect(),t=2.5*k;if(r.left-q.left>t&&r.top-q.top>t&&q.right-r.right>t&&q.bottom-r.bottom>t)break;const pr=rr(p,q.width/k,q.height/k);if(!(pr[0]||pr[1]||pr[2]||pr[3]))continue;
      const o=getComputedStyle(p);if(o.overflowX==='visible'&&!framed(p))continue;const L=r.left-q.left<=t,T=r.top-q.top<=t,R=q.right-r.right<=t,B=q.bottom-r.bottom<=t,near=[L&&T,R&&T,R&&B,L&&B],off=[Math.max(r.left-q.left,r.top-q.top),Math.max(q.right-r.right,r.top-q.top),Math.max(q.right-r.right,q.bottom-r.bottom),Math.max(r.left-q.left,q.bottom-r.bottom)];
      s=s.map((v,j)=>near[j]?Math.max(v,pr[j]-off[j]/k):v)}}
    s.bw=el.tagName==='svg'?0:parseFloat(getComputedStyle(el).borderTopWidth)||0;shapes.set(el,s);SHP.set(el,{key,s});return s},shapes=new Map(),mats=new Map(),
   framed=e=>{const c=getComputedStyle(e),t=v=>!v||v==='transparent'||/,\s*0\)$/.test(v);return c.backgroundImage!=='none'||!t(c.backgroundColor)||(parseFloat(c.borderTopWidth)>0&&!t(c.borderTopColor))},
   rad=el=>shape(el).map(v=>v.toFixed(1)+'px').join(' '),
   px=v=>v.toFixed(1)+'px',pos=b=>'left:'+px(b.x)+';top:'+px(b.y)+';width:'+px(b.w)+';height:'+px(b.h)+';border-radius:'+(b.rad||rad(b.el)),
   rnum=b=>b.rad==='50%'?Array(4).fill(Math.min(b.w,b.h)/2):b.el?shape(b.el):[0,0,0,0],
   /* task LSP 4: a hole has the round corners of what it goes round, and sits .4 px outside it */
   hole=(g,b,a0,b0,a1,b1)=>{const o=.4,X0=b.x-g.x-o,Y0=b.y-g.y-o,X1=b.x+b.w-g.x+o,Y1=b.y+b.h-g.y+o,x0=Math.max(a0,X0),y0=Math.max(b0,Y0),x1=Math.min(a1,X1),y1=Math.min(b1,Y1),f=v=>v.toFixed(1);
    if(!(x1>x0&&y1>y0))return'';const L0=x0===X0,T0=y0===Y0,R0=x1===X1,B0=y1===Y1,keep=[L0&&T0,R0&&T0,R0&&B0,L0&&B0],lim=Math.min(x1-x0,y1-y0)/2,
     r=(b.rn||(b.rn=rnum(b))).map((v,i)=>v&&keep[i]?Math.min(lim,v+o):0),arc=(v,x,y)=>v?'A'+f(v)+' '+f(v)+' 0 0 1 '+f(x)+' '+f(y):'';
    return'M'+f(x0+r[0])+' '+f(y0)+'H'+f(x1-r[1])+arc(r[1],x1,y0+r[1])+'V'+f(y1-r[2])+arc(r[2],x1-r[2],y1)+'H'+f(x0+r[3])+arc(r[3],x0,y1-r[3])+'V'+f(y0+r[0])+arc(r[0],x0+r[0],y0)+'Z'};
  if(room.deep)for(const d of fx.querySelectorAll(':scope>.dev'))if(!seen.has(d)){seen.add(d);ro.observe(d)}
  const Ls=[],out=[];
  for(const el of els){const pc=el.id==='bLogo'?'':lspPaint(el);if(pc==null)continue;const b=box(el);if(!b)continue;if(pc)b.col='--lspC:'+pc+';';
   b.frame=el.matches(FRAME);b.pow=b.frame?.3:el.matches(SOFT)?.5:1;b.thr=!b.frame&&el.matches(THROW)?THR:1;
   /* a lamp can name its own colour and a round bulb in its middle (the sun of the Settings mark) */
   const d=el.dataset;if(d.lspC)b.col='--lspC:'+d.lspC.replace(/[^#\w(),.% ]/g,'')+';';if(+d.lspBulb){const s=+d.lspBulb,cy=d.lspY!=null&&d.lspY!==''?+d.lspY:b.h/2;b.x+=b.w/2-s/2;b.y+=cy-s/2;b.w=b.h=s;b.rad='50%';b.bulb=true}
   b.col=b.col||'';b.span=b.frame?Math.min(b.w,b.h):Math.max(b.w,b.h);b.grp=b.frame?null:el.parentElement;b.tight=!!(b.grp&&b.grp.matches(GRP+',.cb'));Ls.push(b)}
  {const lit=new Set(Ls.map(l=>l.el)),C=[],ALL=[];
   /* everything in relief near a lamp, measured once */
   for(const el of fx.querySelectorAll(RCV)){if(el.closest('.lspL'))continue;const r0=el.getBoundingClientRect();if(r0.width<3||r0.height<3)continue;
    /* task LSP 24 (Ilja, 9 Dec 01:14): a control hidden or cut off by its clipping parent (a header row that no longer fits, while zooming or
       with an automation lane open) is not lit: its highlight and shadow showed as ghost boxes below the header. Lit only when (almost) whole. */
    {const cv=lspClip(el,r0,fx,cache);if(!cv||cv.w*cv.h<r0.width*r0.height*.97)continue}
   const R0=loc(r0);let near=false;
    for(const L of Ls){const dx=Math.max(L.x-(R0.x+R0.w),R0.x-(L.x+L.w),0),dy=Math.max(L.y-(R0.y+R0.h),R0.y-(L.y+L.h),0);if(Math.hypot(dx,dy)<REACH*L.thr){near=true;break}}
    R0.el=el;ALL.push(R0);if(near){R0.H=lspHeight(el);C.push(R0)}}
   /* the pool of each lamp: wide lamps spread and soften, small ones stay tight; the lamp itself is cut out */
   /* task LSP 6: light shows only where it lands. Every control (and the lamp's whole group) is cut out of the pool, largest first, never two holes over each other */
   let BIG=null;const lspBody=grp=>{if(!grp||!grp.matches(GRP+',.cb'))return null;if(bodies.has(grp))return bodies.get(grp);let e=framed(grp)?grp:null;const r=grp.getBoundingClientRect();
     for(let p=grp.parentElement,i=0;p&&p!==fx&&i<2;p=p.parentElement,i++){const q=p.getBoundingClientRect();if(r.left-q.left>14*k||r.top-q.top>14*k||q.right-r.right>14*k||q.bottom-r.bottom>14*k)break;if(framed(p))e=p}
     bodies.set(grp,e);return e},bodies=new Map(),
    lspCuts=(g,a0,b0,a1,b1,self)=>{let cp='';const done=new Set(),gb=[];
    for(const l of Ls){const e=lspBody(l.grp);if(e&&!done.has(e)){done.add(e);const b=Object.assign(loc(e.getBoundingClientRect()),{el:e});gb.push(b);cp+=hole(g,b,a0,b0,a1,b1)}}
    /* task LSP 16: the selected track (a wide, faint lamp) is cut out of its own light only; a button's light does land on it */
     if(self&&self.frame){cp+=hole(g,self,a0,b0,a1,b1);gb.push(self);done.add(self.el)}
     cp+=lspHoles(g,BIG||(BIG=C.concat(Ls.filter(l=>!l.frame)).sort((p,q)=>q.w*q.h-p.w*p.h)),a0,b0,a1,b1,done,gb,true);return cp},
    /* task LSP 8: holes for a list of boxes, largest first. A box that lies partly over one already cut is cut in the pieces that stick out (two holes over each other would fill again) */
    lspHoles=(g,list,a0,b0,a1,b1,done,gb,sorted)=>{let cp='';const gx1=g.x+g.w,gy1=g.y+g.h;
     for(const b of sorted?list:list.slice().sort((p,q)=>q.w*q.h-p.w*p.h)){if(done.has(b.el)||b.x>=gx1||b.y>=gy1||b.x+b.w<=g.x||b.y+b.h<=g.y)continue;done.add(b.el);let ps=[b],whole=true;
      for(const o of gb){const nx=[];for(const p of ps){if(!(p.x<o.x+o.w&&o.x<p.x+p.w&&p.y<o.y+o.h&&o.y<p.y+p.h)){nx.push(p);continue}whole=false;
        const y0=Math.max(p.y,o.y),y1=Math.min(p.y+p.h,o.y+o.h);if(o.y>p.y)nx.push({x:p.x,y:p.y,w:p.w,h:o.y-p.y});if(o.y+o.h<p.y+p.h)nx.push({x:p.x,y:o.y+o.h,w:p.w,h:p.y+p.h-o.y-o.h});
        if(o.x>p.x)nx.push({x:p.x,y:y0,w:o.x-p.x,h:y1-y0});if(o.x+o.w<p.x+p.w)nx.push({x:o.x+o.w,y:y0,w:p.x+p.w-o.x-o.w,h:y1-y0})}ps=nx;if(!ps.length)break}
      for(const p of ps){if(p.w<.5||p.h<.5)continue;cp+=hole(g,whole?p:{x:p.x,y:p.y,w:p.w,h:p.h,rn:[0,0,0,0]},a0,b0,a1,b1);gb.push(p)}}return cp};
   for(const L of Ls){const e=Math.min(60,38+L.span*.28),a=Math.max(19,33-L.span*.07)*(L.bulb?.8:.24)*L.pow,kf=Math.max(2.7,4.3-L.span*.011)+(L.bulb?0:.5),g={x:L.x-e,y:L.y-e,w:L.w+2*e,h:L.h+2*e};
    out.push('<i class="lspP" style="'+L.col+'left:'+px(g.x)+';top:'+px(g.y)+';width:'+px(g.w)+';height:'+px(g.h)+';--p:'+lspGrad(L,g,a,0,e,kf)+';clip-path:path(evenodd,\'M0 0H'+g.w.toFixed(1)+'V'+g.h.toFixed(1)+'H0Z'+(L.bulb?hole(g,L,0,0,g.w,g.h):lspCuts(g,0,0,g.w,g.h,L))+'\')"></i>')
    /* task LSP 19 (Ilja, 7 Dec 04:58): the selected track is a lighter surface, on which the same light showed much less, so a button's light looked cut off at its edge. Where a button's pool falls on the selected track it is laid on a second time */
    if(!L.frame&&!L.bulb)for(const F of Ls){if(!F.frame)continue;const a0=Math.max(0,F.x-g.x),b0=Math.max(0,F.y-g.y),a1=Math.min(g.w,F.x+F.w-g.x),b1=Math.min(g.h,F.y+F.h-g.y);if(a1-a0<2||b1-b0<2)continue;
     for(let t=0;t<SELX;t++)out.push('<i class="lspP" style="'+L.col+'left:'+px(g.x)+';top:'+px(g.y)+';width:'+px(g.w)+';height:'+px(g.h)+';--p:'+lspGrad(L,g,a,0,e,kf)+';clip-path:path(evenodd,\'M'+a0.toFixed(1)+' '+b0.toFixed(1)+'H'+a1.toFixed(1)+'V'+b1.toFixed(1)+'H'+a0.toFixed(1)+'Z'+lspCuts(g,a0,b0,a1,b1,L)+'\');--k:'+t+'"></i>')}}
   /* task LSP 20 (Ilja, 7 Dec 05:12): a lit track button has a glow of its own (another lane's box-shadow), and the box that holds the buttons cuts it off, which left a dark strip between the button and the edge of its track. The part that was cut is drawn here, in the layer: the same shadow on a box of the button's size, shown only outside the box that cut it */
   for(const L of Ls){if(L.frame||L.bulb||!L.el)continue;const sh=getComputedStyle(L.el).boxShadow;if(!sh||sh==='none')continue;let R=0;
    const o=sh.split(/,(?![^(]*\))/).filter(t=>{if(/inset/.test(t))return false;const n=(t.replace(/rgba?\([^)]*\)/,'').match(/-?[\d.]+px/g)||[]).map(parseFloat);if(!(n[2]>0))return false;R=Math.max(R,Math.abs(n[0])+Math.abs(n[1])+n[2]+(n[3]||0));return true});if(!o.length)continue;
    let K=null;for(let q=L.el.parentElement;q&&q!==fx;q=q.parentElement){const c=getComputedStyle(q);if(c.overflowX!=='visible'||c.overflowY!=='visible'){K=loc(q.getBoundingClientRect());break}}
    if(!K||(K.x<=L.x-R&&K.y<=L.y-R&&K.x+K.w>=L.x+L.w+R&&K.y+K.h>=L.y+L.h+R))continue;const f=v=>v.toFixed(1),x0=K.x-L.x,y0=K.y-L.y;
    out.push('<i class="lspO" style="'+pos(L)+';box-shadow:'+o.join(',')+';clip-path:path(evenodd,\'M'+f(-R)+' '+f(-R)+'H'+f(L.w+R)+'V'+f(L.h+R)+'H'+f(-R)+'ZM'+f(x0)+' '+f(y0)+'H'+f(x0+K.w)+'V'+f(y0+K.h)+'H'+f(x0)+'Z\')"></i>')}
   const HBS={};
   for(const R0 of C){const el=R0.el,H=R0.H,near=[],cx=R0.x+R0.w/2,cy=R0.y+R0.h/2;if(!H||lit.has(el))continue;
    for(const L of Ls){if(L.el===el||el.contains(L.el)||L.el.contains(el))continue;if(L.grp&&el.parentElement===L.grp&&((L.tight&&lspBody(L.grp))||(Math.max(L.x-(R0.x+R0.w),R0.x-(L.x+L.w))<1.5&&Math.max(L.y-(R0.y+R0.h),R0.y-(L.y+L.h))<1.5)))continue;/* one body with the lamp */
     const dx=Math.max(L.x-(R0.x+R0.w),R0.x-(L.x+L.w),0),dy=Math.max(L.y-(R0.y+R0.h),R0.y-(L.y+L.h),0),d=Math.hypot(dx,dy);if(d>=REACH*L.thr)continue;
     /* the lamp's nearest point, and whether something that stands out is in the way */
     const qx=Math.min(Math.max(cx,L.x),L.x+L.w),qy=Math.min(Math.max(cy,L.y),L.y+L.h);let I=Math.exp(-d/(LAM*FAR*L.thr))*L.pow;
     const sx0=Math.min(qx,cx),sx1=Math.max(qx,cx),sy0=Math.min(qy,cy),sy1=Math.max(qy,cy);
     for(const B of C){if(B===R0||B.H<=0||B.x>sx1||B.y>sy1||B.x+B.w<sx0||B.y+B.h<sy0||B.el===L.el||!lspCross(qx,qy,cx,cy,B)||B.el.contains(el)||el.contains(B.el)||(L.tight&&B.el.parentElement===L.grp))continue;I*=.22;break}
     let vx=qx-cx,vy=qy-cy;const m=Math.hypot(vx,vy)||1;vx/=m;vy/=m;if(I>.02)near.push({L,d,I,vx,vy,ang:Math.atan2(vx,-vy)*180/Math.PI})}
    if(!near.length)continue;const R=box(el);if(!R)continue;near.sort((a,b)=>b.I-a.I);near.length=Math.min(near.length,2);
    /* task LSP 7: bevel shading. v = the direction to the lamp; an inset shadow moved away from the lamp lies on the edge that faces it */
    const pe=el.parentElement;let mk=mats.get(pe);if(mk===undefined){mk=lspMat(el,fx)[0];mats.set(pe,mk)}const glass=mk==='glass',up=H>0,wl=!up&&el.matches(WELL),A=Math.abs(H),bw=Math.min(2.2,.5+A*.3),
     fall=q=>{const L=q.L,rx=L.w/2+RIM*FAR*L.thr,ry=L.h/2+RIM*FAR*L.thr,c0=Math.min(.6,Math.max(L.w,L.h)/2/Math.max(rx,ry));let m='radial-gradient(ellipse '+rx.toFixed(1)+'px '+ry.toFixed(1)+'px at '+(L.x+L.w/2-R.x).toFixed(1)+'px '+(L.y+L.h/2-R.y).toFixed(1)+'px,#000 '+(c0*100).toFixed(1)+'%';
      for(const u of [.15,.3,.45,.6,.8])m+=',rgba(0,0,0,'+Math.exp(-2.5*u).toFixed(3)+') '+((c0+(1-c0)*u)*100).toFixed(1)+'%';return m+',transparent 100%)'},
     shade=(q,F)=>{const o=Math.min(1,q.I/Math.exp(-q.d/(LAM*FAR*q.L.thr))*(q.L.frame?1:1/q.L.pow))*GN*(q.L.frame?.55:1)*F,x=q.vx,y=q.vy,hl=Math.max(.5,1/((window.devicePixelRatio||1)*k));/* the highlight is a hairline: one device pixel */
      const f2=v=>v.toFixed(2)+'px';return up?'inset '+f2(-x*hl)+' '+f2(-y*hl)+' 0 '+mix(Math.min(100,84*o),60)+',inset '+f2(-x*bw*.7)+' '+f2(-y*bw*.7)+' '+f2(bw*1.3)+' '+mix(Math.min(26,7*o),25)+',inset '+f2(x*hl)+' '+f2(y*hl)+' 0 rgba(0,0,0,'+Math.min(.4,.14*o).toFixed(3)+')'
       :wl?/* task LSP 22 (Ilja, 8 Dec 15:56): the track volume slider reads as a real well. The lip on the lamp's side throws a deep soft shadow into it; the far wall takes the light as a soft band
       that fades down into the floor (no hard line on the border); and the outer lip on the lamp's side, the one edge that looks at the lamp, catches a thin highlight outside the well */
       'inset '+f2(-x*A*.9)+' '+f2(-y*A*.9)+' '+f2(A*1.2)+' rgba(0,0,0,'+Math.min(.75,.6*o).toFixed(3)+'),inset '+f2(x*A*.5)+' '+f2(y*A*.5)+' '+f2(A*.9)+' '+mix(Math.min(50,34*o),25)+
       ','+f2(x*hl)+' '+f2(y*hl)+' 0 '+mix(Math.min(85,55*o),55)
       :'inset '+f2(-x*A*.7)+' '+f2(-y*A*.7)+' '+f2(A*.8+.4)+' rgba(0,0,0,'+Math.min(.7,.5*o).toFixed(3)+'),inset '+f2(x*hl)+' '+f2(y*hl)+' 0 '+mix(Math.min(90,46*o),50)+
       /* task LSP 17 (Ilja, 7 Dec 04:44): the lit far wall shows how deep the slot is: under the hairline a soft band as deep as the shade on the lamp's side */
       ',inset '+f2(x*A*.75)+' '+f2(y*A*.75)+' '+f2(A*.7+.3)+' '+mix(Math.min(34,18*o),20)},
     /* task LSP 13: the distance fall as one number (the old mask's value near the edge that faces the lamp), so a small control needs no mask */
     fallAt=q=>{const L=q.L,rx=L.w/2+RIM*FAR*L.thr,ry=L.h/2+RIM*FAR*L.thr,c0=Math.min(.6,Math.max(L.w,L.h)/2/Math.max(rx,ry)),lx=L.x+L.w/2,ly=L.y+L.h/2,nx=Math.min(Math.max(lx,R.x),R.x+R.w),ny=Math.min(Math.max(ly,R.y),R.y+R.h),
       tx=nx+(cx-nx)*.3,ty=ny+(cy-ny)*.3,t=Math.hypot((tx-lx)/rx,(ty-ly)/ry);if(t<=c0)return 1;if(t>=1)return 0;const u=(t-c0)/(1-c0);return u<=.8?Math.exp(-2.5*u):Math.exp(-2)*(1-u)/.2};
    let sh='';if(up)for(const q of near){/* the shadow it throws: its length from the height (the lamp counts as HL px high), its softness from the lamp's width */
       /* task LSP 18 (Ilja, 7 Dec 04:50): a shadow only where the same lamp also gives a highlight (the same fall with the distance), fainter than before, and short and tight so the control sits on its panel instead of floating above it */
       const hs=Math.pow(Math.min(1,1.3*Math.min(1,Math.sqrt(q.L.w*q.L.h)/HSZ)*Math.min(1,q.I/Math.exp(-q.d/(LAM*FAR*q.L.thr)))*Math.exp(-q.d/(HLAM*FAR*q.L.thr))),1.2);if(hs<.1)continue;
       const len=Math.min(.5+A*.4,A*Math.max(q.d,4)/(HL-A)),pen=Math.min(2.2,.8+q.L.span*len/Math.max(q.d+q.L.span*.5,6)*.5)*(glass?.6:1),al=Math.min(.42,(glass?.15:.24)*hs*Math.min(GN,1.5));
       sh+=(sh?',':'')+px(-q.vx*len*.5)+' '+px(-q.vy*len*.5)+' '+px(pen*.7+1)+' rgba(0,0,0,'+al.toFixed(3)+'),'+px(-q.vx*len)+' '+px(-q.vy*len)+' '+px(pen+1.5)+' rgba(0,0,0,'+(al*.5).toFixed(3)+')'}
    /* task LSP 14 (Ilja, 7 Dec 03:40): the highlight of a raised control lies on its top face (inside its border, with the face's own rounder corners); it is thickest where the face looks at the lamp and thins out along the sides. One clipped element, no mask */
    /* task LSP 15 (Ilja, 7 Dec 04:23, "round 4" of the light styles): the highlight keeps to the rim of the top face, so the top reads flat. It follows the face's outline point by point
       (even along the side that looks at the lamp, thinning round the corners, strongest nearest the lamp) and fades inwards gradually: three nested shapes of the lamp's own colour laid over
       each other, no hard line, no white core. Still plain clipped elements, no mask, nothing per frame */
    const HB=HBS[Math.floor(R.y/420)]||(HBS[Math.floor(R.y/420)]={x:0,y:Math.floor(R.y/420)*420,m:new Map()}),arc=q=>{const L=q.L,S=shape(el),bw=RIMEL&&el.matches(RIMEL)?0:Math.min(S.bw||0,2)/* task LSP 16: a dark tile with a light border is lit on that border, its rim */,fw=R.w-2*bw,fh=R.h-2*bw;if(fw<4||fh<4)return null;const m=Math.min(fw,fh)/2,rs=S.map(v=>Math.min(m,Math.max(0,v-bw))),P=[],
       lx0=L.x-R.x-bw,lx1=L.x+L.w-R.x-bw,ly0=L.y-R.y-bw,ly1=L.y+L.h-R.y-bw,add=(x,y,nx,ny)=>{const qx=Math.min(Math.max(x,lx0),lx1),qy=Math.min(Math.max(y,ly0),ly1),d=Math.hypot(qx-x,qy-y)||1;P.push([x,y,nx,ny,d,Math.max(0,((qx-x)*nx+(qy-y)*ny)/d)])},
       edge=(x0,y0,x1,y1,nx,ny)=>{const n=Math.max(2,Math.min(14,Math.round(Math.hypot(x1-x0,y1-y0)/2.5)));for(let i=0;i<=n;i++)add(x0+(x1-x0)*i/n,y0+(y1-y0)*i/n,nx,ny)},
       corner=(cx,cy,r,a0)=>{if(r<.3)return;for(let i=1;i<6;i++){const a=a0+i*Math.PI/12;add(cx+Math.cos(a)*r,cy+Math.sin(a)*r,Math.cos(a),Math.sin(a))}};
      edge(rs[0],0,fw-rs[1],0,0,-1);corner(fw-rs[1],rs[1],rs[1],-Math.PI/2);edge(fw,rs[1],fw,fh-rs[2],1,0);corner(fw-rs[2],fh-rs[2],rs[2],0);edge(fw-rs[3],fh,rs[3],fh,0,1);corner(rs[3],fh-rs[3],rs[3],Math.PI/2);edge(0,fh-rs[3],0,rs[0],-1,0);corner(rs[0],rs[0],rs[0],Math.PI);
      /* per point: how strongly the lamp reaches it (its size, what stands in the way, the distance) times how squarely the rim looks at it */
      const n=P.length,occ=Math.min(1,q.I/Math.exp(-q.d/(LAM*FAR*L.thr))),size=Math.min(1,Math.sqrt(L.w*L.h)/HSZ),lam=HLAM*FAR*L.thr,rim=!!RIMEL&&el.matches(RIMEL),T=HT*Math.min(.7,Math.max(.55,Math.min(fw,fh)/HREF))*(rim?.8:1);let mx=0;
      let I=P.map(p=>{const v=Math.min(1,1.3*size*occ*Math.exp(-p[4]/lam))*Math.min(1,p[5]/.4);if(v>mx)mx=v;return v});if(mx<.05)return null;
      /* task LSP 16: the ends of a lit run fade out over a few points instead of stopping short */
      for(let t=0;t<1;t++)I=I.map((v,i)=>(I[(i-1+n)%n]+2*v+I[(i+1)%n])/4);
      const X0=R.x+bw-HB.x,Y0=R.y+bw-HB.y,path=kk=>{const W=I.map(v=>{const w=T*kk*Math.sqrt(v);return w<.05?0:Math.min(w,m*.6)});
      /* the lit runs of the outline, each closed by its inner side */
      let d='',st=-1;for(let i=0;i<n;i++)if(!W[i]){st=i;break}if(st<0)st=0;
      for(let j=0;j<n;){const i=(st+j)%n;if(!W[i]){j++;continue}let e=j;while(e<n&&W[(st+e)%n])e++;const a=(st+j-1+n)%n,b=(st+e)%n,run=[];for(let t=j;t<e;t++)run.push((st+t)%n);
       d+='M'+(P[a][0]+X0).toFixed(1)+' '+(P[a][1]+Y0).toFixed(1);for(const u of run)d+='L'+(P[u][0]+X0).toFixed(1)+' '+(P[u][1]+Y0).toFixed(1);d+='L'+(P[b][0]+X0).toFixed(1)+' '+(P[b][1]+Y0).toFixed(1);for(let t=run.length-1;t>=0;t--){const u=run[t];d+='L'+(P[u][0]-P[u][2]*W[u]+X0).toFixed(2)+' '+(P[u][1]-P[u][3]*W[u]+Y0).toFixed(2)}d+='Z';j=e}
      return d};
      return{mx,rim,d:HK.map(path)}},
     face=q=>{const g=arc(q);if(!g)return;const a=.8*Math.pow(g.mx,1.2)*(q.L.frame?.55:1)*(g.rim?.42:1)/* task LSP 17: a floating tile stands higher than the lamps, so little of their light reaches its rim: much fainter and a little thinner there *//* task LSP 16: no floor, so a lamp further away gives a clearly fainter highlight */,
      /* all the highlights of one colour, strength and layer in one band of the room are one clipped element (each clipped element costs the browser a little on every frame) */
      al=Math.max(7,Math.round(39*a/7)*7);g.d.forEach((d,i)=>{if(!d)return;const key=(q.L.col||'')+'|'+al+'|'+i;let h=HB.m.get(key);if(!h){h={col:q.L.col||'',al,d:''};HB.m.set(key,h)}h.d+=d})};
    const n0=near[0],n1=near[1];
    if(up){if(sh)out.push('<i class="lspR" style="'+pos(R)+';box-shadow:'+sh+'"></i>');face(n0);if(n1)face(n1)}
    else if(Math.max(R.w,R.h)>BIGR)out.push('<i class="lspR lspM" style="'+n0.L.col+pos(R)+';--hi:'+shade(n0,1)+';--r:'+fall(n0)+(n1?';--hi2:'+shade(n1,1)+';--r2:'+fall(n1):'')+(sh?';box-shadow:'+sh:'')+'"></i>');
    else{/* one element, no mask: the bevel and the thrown shadow in one box-shadow (each lamp's colour written out) */
     const f0=fallAt(n0),f1=n1?fallAt(n1):0,one=(q,F)=>{if(F<=.03)return '';const c=/--lspC:([^;]+);/.exec(q.L.col||'');return c?shade(q,F).split(G).join(c[1]):shade(q,F)},a=one(n0,f0),b=n1?one(n1,f1):'',all=[a,b,sh].filter(Boolean).join(',');
     if(all)out.push('<i class="lspR" style="'+n0.L.col+pos(R)+';box-shadow:'+all+'"></i>')}}
   /* task LSP 26 (Ilja, 9 Dec 03:31): the track level meters light the controls beside them. Each raised control near a meter (same track) gets one
      static element: a hairline and a soft band on the edge that faces the meter, in the meter's colour; lspMvTick (15 a second, only numbers) sets
      how much it shows from the meter's level. No pass per frame, no mask, nothing new to lay out */
   if(room.sel==='#hdrin')for(const vm of fx.querySelectorAll('.hdr .vm')){const r=vm.getBoundingClientRect();if(r.width<3||r.height<6)continue;const cv=lspClip(vm,r,fx,cache);if(!cv||cv.w*cv.h<r.width*r.height*.97)continue;
     const M=loc(r),hd=vm.closest('.hdr'),id=hd&&hd.dataset.id;if(!id)continue;
     for(const R0 of ALL){const e=R0.el;if(vm.contains(e)||e.closest('.hdr')!==hd||!(lspHeight(e)>0))continue;const dx=Math.max(M.x-(R0.x+R0.w),R0.x-(M.x+M.w),0),dy=Math.max(M.y-(R0.y+R0.h),R0.y-(M.y+M.h),0),d=Math.hypot(dx,dy),kk=Math.exp(-d/MVL);if(d>MVR||kk<.1)continue;
      const cx=R0.x+R0.w/2,cy=R0.y+R0.h/2,qx=Math.min(Math.max(cx,M.x),M.x+M.w),qy=Math.min(Math.max(cy,M.y),M.y+M.h);let vx=qx-cx,vy=qy-cy;const m=Math.hypot(vx,vy)||1;vx/=m;vy/=m;
      out.push('<i class="lspMv" data-mv="'+id.replace(/[^\w-]/g,'')+'" style="'+pos(R0)+';--mx:'+(-vx*.9).toFixed(2)+'px;--my:'+(-vy*.9).toFixed(2)+'px;--mk:'+kk.toFixed(2)+'"></i>')}}
   room.mvDirty=true;
   for(const kb in HBS){const B=HBS[kb];for(const h of B.m.values())out.push('<i class="lspH" style="'+h.col+'left:0;top:'+px(B.y)+';width:'+px(fx.scrollWidth)+';height:440px;background:'+mix(h.al,10)+';clip-path:path(\''+h.d+'\')"></i>')}
   /* the surface under each lamp; every control on it (and the lamps) is cut out, and it ends where the surface ends, so only the background takes the grain or the mirror image */
   for(const L of Ls){if(L.bulb)continue;const M=L.frame?['matte',fx]:lspMat(L.el,fx),glass=M[0]==='glass',sf=M[1]===fx||(room.open&&!glass)?null:loc(M[1].getBoundingClientRect())/* task LSP 16: room.open = its surfaces lie edge to edge, so the lit grain is not cut off at the edge of the lamp's own surface */,e=Math.min(52,34+L.span*.2),
     g=glass?{x:L.x,y:L.y+L.h+2,w:L.w,h:Math.min(26,L.h*1.3)}:{x:L.x-e,y:L.y-e,w:L.w+2*e,h:L.h+2*e},
     a0=sf?Math.max(0,sf.x-g.x):0,b0=sf?Math.max(0,sf.y-g.y):0,a1=sf?Math.min(g.w,sf.x+sf.w-g.x):g.w,b1=sf?Math.min(g.h,sf.y+sf.h-g.y):g.h;if(a1-a0<2||b1-b0<2)continue;
    let cp='M'+a0.toFixed(1)+' '+b0.toFixed(1)+'H'+a1.toFixed(1)+'V'+b1.toFixed(1)+'H'+a0.toFixed(1)+'Z';cp+=lspCuts(g,a0,b0,a1,b1,L);
    const rx=g.w/2,ry=g.h/2,c0=Math.max(L.w,L.h)/2/Math.max(rx,ry);const ga=Math.min(1,.85*(L.frame?.22:Math.min(1,L.pow*1.6))*(GN>1?1.18:1));let m='radial-gradient(ellipse '+px(rx)+' '+px(ry)+' at 50% 50%,rgba(0,0,0,'+ga.toFixed(2)+') '+(c0*100).toFixed(1)+'%';
    for(const u of [.2,.4,.6,.8])m+=',rgba(0,0,0,'+(ga*Math.exp(-3*u)).toFixed(3)+') '+((c0+(1-c0)*u)*100).toFixed(1)+'%';m+=',transparent 100%)';
    out.push('<i class="'+(glass?'lspS':'lspG')+'" style="'+L.col+'left:'+px(g.x)+';top:'+px(g.y)+';width:'+px(g.w)+';height:'+px(g.h)+(glass?';border-radius:'+rad(L.el):';--m:'+m)+';clip-path:path(evenodd,\''+cp+'\')">'+(glass?'':'<b></b><b></b><b></b><b></b>')+'</i>')}
   /* task LSP 8: where no light falls, a matte surface still shows its grain, flat and very faint; every control and every drawn display on it is cut out */
   /* it is worked out again only when the room's layout has changed */
   if(room.flat&&!room.flatDirty)for(const s of room.flat)out.push(s);else{const k0=out.length;
   const GLS=LSP_MAT.filter(m=>m[0]==='glass').map(m=>m[1]).join(','),scr=[];for(const cv of fx.querySelectorAll('canvas')){const r=cv.getBoundingClientRect();if(r.width>3&&r.height>3)scr.push(Object.assign(loc(r),{el:cv}))}
   for(const sfE of flats){if(sfE.closest('.lspL'))continue;const r=sfE.getBoundingClientRect();if(r.width<8||r.height<8)continue;let gl=false;for(let p=sfE;p&&p!==fx.parentElement;p=p.parentElement){if(p.matches(GLS)||p.dataset.lsp==='glass'){gl=true;break}if(p===fx)break}if(gl)continue;
    const g=loc(r),sub=[];for(const e of sfE.querySelectorAll(GLS+',[data-lsp="glass"]')){const q=e.getBoundingClientRect();if(q.width>3&&q.height>3)sub.push(Object.assign(loc(q),{el:e}))}
    const list=sub.concat(scr.filter(c=>c.w*c.h<g.w*g.h*.6),ALL).filter(b=>sfE.contains(b.el));
    out.push('<i class="lspF" style="left:'+px(g.x)+';top:'+px(g.y)+';width:'+px(g.w)+';height:'+px(g.h)+';border-radius:'+rad(sfE)+';clip-path:path(evenodd,\'M0 0H'+g.w.toFixed(1)+'V'+g.h.toFixed(1)+'H0Z'+lspHoles(g,list,0,0,g.w,g.h,new Set(),[])+'\')"></i>')}
   room.flat=out.slice(k0);room.flatDirty=false}}
  if(!out.length){if(lay&&lay.firstChild)lay.replaceChildren();return}
  if(!lay){lay=room.lay||document.createElement('div');lay.className='lspL';lay.setAttribute('aria-hidden','true');fx.appendChild(lay)}room.lay=lay;
  /* only what changed is touched: boxes that stay keep their element (and do not fade in again) */
  const want=new Set(out),have=new Set();for(const n of [...lay.children]){if(want.has(n._k)&&!have.has(n._k))have.add(n._k);else n.remove()}
  let add='';const ks=[];for(const s of out)if(!have.has(s)){have.add(s);add+=s;ks.push(s)}
  if(add){const t=document.createElement('template');t.innerHTML=add;const fresh=[...t.content.children];
   /* task PR3 (8 Dec, 0.914 trace): while zooming or scrolling every pass moved the lights, and each moved light counted as new and faded in
      again: 1,233 fade animations in 4 s, each one a layer made and thrown away (the "100 to 190 animations" of the reports). A light fades in
      only when the change stands alone: at most 24 new boxes and no other new boxes in this room in the last 0.4 s. UI.pr3Lf=false = always fade. */
   const nw=performance.now(),fade=(typeof UI!=='undefined'&&UI.pr3Lf===false)||(fresh.length<=24&&nw-(room.addT||0)>400);room.addT=nw;
   fresh.forEach((n,i)=>{n._k=ks[i];if(fade)n.classList.add('lspN');lay.appendChild(n)});if(fade)setTimeout(()=>{for(const n of fresh)n.classList.remove('lspN')},260)}}
 function lspDirty(){for(const r of ROOMS)r.flatDirty=true;lspSoon()}
 function lspPass(){tA=0;if(!fadT)lspFadTick();for(const r of ROOMS)if(r.hot||!r.el||!r.el.isConnected){r.hot=false;try{lspRoom(r)}catch(e){console.error('light engine (LSP)',e)}}}
 /* a change is taken up in the very next frame (a fader cap being dragged is followed at the screen's own rate), and once more when a short motion has ended */
 /* task LSP 8: only the room where something changed is worked through; a click, a key, a resize or a new look goes round all of them */
 function lspSoon(r){if(r&&r.sel&&!r.type)r.hot=r.late=true;else for(const q of ROOMS)q.hot=q.late=true;if(!tA)tA=requestAnimationFrame(lspPass);clearTimeout(tB);tB=setTimeout(lspSoon2,520)}
 function lspSoon2(){for(const q of ROOMS)if(q.late){q.late=false;q.hot=true}if(!tA)tA=requestAnimationFrame(lspPass)}
 /* task LSP 23 (Ilja, 8 Dec 21:38): resizing the tracks left the lights behind (ghosting): the room's new size was seen after layout, and its
    lights were placed one frame later, by then for rows that had moved again. Now a room that changed size is relit right here, after this
    frame's layout and before its paint, so the lights move in the same frame as the rows. No extra work: the same pass, only earlier; the
    other rooms still go in the next frame as before. */
 function lspRO(ents){for(const q of ROOMS)q.flatDirty=true;lspSoon();for(const en of ents){const r=ROOMS.find(q=>q.el===en.target);if(!r||!r.el.isConnected)continue;
   r.hot=false;try{lspRoom(r)}catch(e){console.error('light engine (LSP)',e)}}}
 const ro=new ResizeObserver(lspRO),own=n=>n&&n.nodeType===1&&(n.classList.contains('lspL')||!!(n.closest&&n.closest('.lspL'))),
  ctl=n=>n.nodeType===1&&!own(n)&&(n.tagName==='BUTTON'||n.classList.contains('dev')||n.classList.contains('kn')||!!(n.querySelector&&n.querySelector('button,.kn'))),
  cap=n=>n.classList.contains('vk')||n.classList.contains('tvk')||(n.tagName==='I'&&!!n.parentElement&&n.parentElement.classList.contains('fv'));/* a fader cap that moves: its shadow moves with it */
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
 /* task LSP 8: a room is watched from the moment it exists (the mixer window is built when first opened) */
 function lspWatch(r,fx){ro.observe(fx);new MutationObserver(ms=>{if(r.lay&&!r.lay.isConnected&&fx.isConnected)fx.appendChild(r.lay);for(const m of ms){if(own(m.target))continue;
     if(m.type==='attributes'){/* 8 Dec (0.908 trace): a class written again with the same value (classList.add of a class that is there) is no change: it started a light pass 9 times a second with the Mixer open */if(m.attributeName==='class'&&m.oldValue===m.target.getAttribute('class'))continue;if(m.attributeName==='style'?cap(m.target):(m.target.tagName==='BUTTON'||m.target.matches('.dev,.hdr,.mx')||m.target===fx)){if(m.target.tagName!=='BUTTON'||m.attributeName==='hidden')r.flatDirty=true;lspSoon(r);return}}
     else{for(const n of m.addedNodes)if(ctl(n)){r.flatDirty=true;lspSoon(r);return}for(const n of m.removedNodes)if(ctl(n)){r.flatDirty=true;lspSoon(r);return}}}})
    .observe(fx,{subtree:true,childList:true,attributes:true,attributeOldValue:true,attributeFilter:['class','aria-pressed','hidden','style']})}
 /* task LSP 25 (Ilja, 9 Dec 02:23): while pinch-zooming, the view engine holds the header's layout and only moves each row (transform) and
    cuts it (clip-path) every frame (uvHdrPose, lane O); it moved the whole light layer by the list's tail offset, so the lights slid as one block.
    (lights move with the CSS translate property, which adds to their own transform; a light reaching into the cut part of its row is hidden) Now each
    light is given to the row it lies on when the pinch starts, and takes that row's move and cut in the same frame (a style write the engine
    makes is seen as a mutation, before paint). Nothing is measured per frame but the rows' two style strings; at rest the lights are relit. */
 const UVL={on:false,rows:null};
 function lspUvRows(hd,lay){const rows=[];for(const el of hd.children){if(el===lay||!(el.classList.contains('hdr')||el.classList.contains('lhd')))continue;rows.push({el,t:el.offsetTop,h:el.offsetHeight,L:[],tr:null,cp:null})}
  rows.sort((a,b)=>a.t-b.t);
  for(const n of lay.children){const t=n.offsetTop,h=n.offsetHeight,c=t+h/2;let r=null;for(const q of rows){if(c>=q.t&&c<q.t+q.h){r=q;break}}if(!r){let d=1e9;for(const q of rows){const e=Math.min(Math.abs(c-q.t),Math.abs(c-q.t-q.h));if(e<d){d=e;r=q}}}if(r)r.L.push({n,t,h,cp:''})}
  return rows}
 function lspUvTick(){const hd=document.getElementById('hdrin');if(!hd)return;const room=ROOMS.find(q=>q.el===hd),lay=room&&room.lay;const on=hd.classList.contains('uvz')&&!!lay&&lay.isConnected;
  if(!on){if(UVL.on){UVL.on=false;for(const r of UVL.rows||[])for(const l of r.L){l.n.style.translate='';l.n.style.visibility=''}UVL.rows=null;if(room){room.flatDirty=true;room.hot=false;try{lspRoom(room)}catch(e){console.error('light engine (LSP)',e)}}}return}
  /* the view engine moves every child of the header while it holds, this layer too (as 'the rest below the tracks'): the layer stays, its lights move */
  if(lay.style.transform)lay.style.transform='';
  if(!UVL.on){UVL.on=true;UVL.rows=lspUvRows(hd,lay)}
  for(const r of UVL.rows){const tr=r.el.style.transform,cp=r.el.style.clipPath;if(tr===r.tr&&cp===r.cp)continue;r.tr=tr;r.cp=cp;
   const m=/translate3d\(\s*0(?:px)?\s*,\s*(-?[\d.]+)px/.exec(tr||''),dy=m?+m[1]:0,k=/inset\(\s*0(?:px)?\s+0(?:px)?\s+([\d.]+)px/.exec(cp||''),cut=k?+k[1]:0,bot=r.t+r.h-cut,T=dy?'0 '+dy.toFixed(2)+'px':'';
   for(const l of r.L){if(l.n.style.translate!==T)l.n.style.translate=T;const c=l.t+l.h-bot>1.5?'hidden':'';if(c!==l.cp){l.cp=c;l.n.style.visibility=c}}}}
 /* task LSP 26: the meters' light, from the bar heights the meters already write (bar._h, px); one opacity number and one colour per element, only when they change */
 const MVT={G:null};
 /* the meter's own colours (its gradient, from the bottom): the light takes the colour the bar shows at its top */
 function lspMvStops(b){const out=[];if(!b)return out;const bg=getComputedStyle(b).backgroundImage;let last=0;for(const m of bg.matchAll(/(rgba?\([^)]*\)|#[0-9a-f]{3,8})\s*(-?[\d.]+%)?/gi)){const pc=m[2]!=null?parseFloat(m[2]):last;last=pc;out.push([pc,m[1]])}return out}
 function lspMvTick(){if(document.hidden)return;const room=ROOMS.find(q=>q.sel==='#hdrin'),lay=room&&room.lay;if(!lay||!lay.isConnected||!lay.querySelector(':scope>.lspMv')){MVT.G=null;return}
  if(room.mvDirty||!MVT.G){room.mvDirty=false;const G=new Map();for(const n of lay.querySelectorAll(':scope>.lspMv')){const id=n.dataset.mv;let g=G.get(id);if(!g){const hd=document.querySelector('#hdrin .hdr[data-id="'+id+'"]'),bars=hd?[...hd.querySelectorAll('.vm b')]:[];g={els:[],bars,H:bars.length&&bars[0].parentElement?bars[0].parentElement.clientHeight:0,v:-1,c:'',st:lspMvStops(bars[0]),gs:0};if(bars[0]){const m=/\s(-?[\d.]+)px\s*$/.exec(getComputedStyle(bars[0]).backgroundSize);g.gs=m?+m[1]:0}G.set(id,g)}g.els.push(n)}MVT.G=G}
  for(const g of MVT.G.values()){if(!g.H)continue;let lv=0;for(const b of g.bars){const h=+b._h||0;if(h>lv)lv=h}lv=Math.min(1,lv/g.H);const v=Math.round(Math.pow(lv,1.4)*20)/20;let c=g.st.length?g.st[0][1]:'#1fc8e0';const at=g.gs>0?lv*g.H/g.gs*100:lv*100;for(const q of g.st)if(q[0]<=at+.01)c=q[1];
   if(v===g.v&&c===g.c)continue;g.v=v;g.c=c;for(const n of g.els){n.style.setProperty('--mv',v);n.style.setProperty('--mvc',c)}}}
 function lspStart(){
  /* a new look repaints the buttons: read their colours again; a click or a key may have lit something anywhere */
  new MutationObserver(()=>{epoch++;lspDirty()}).observe(document.documentElement,{attributes:true,attributeFilter:['class','style','data-theme']});
  new MutationObserver(()=>{epoch++;lspDirty()}).observe(document.body,{attributes:true,attributeFilter:['class','style','data-theme']});
  addEventListener('pointerup',lspSoon,{passive:true,capture:true});addEventListener('keyup',lspSoon,{passive:true,capture:true});
  try{lspSun()}catch(e){console.error('light engine (LSP), sun',e)}
  setInterval(()=>{try{lspMvTick()}catch(e){}},66);
  {const hd=document.getElementById('hdrin');if(hd)new MutationObserver(ms=>{for(const m of ms)if(m.target===hd||m.target.parentElement===hd){lspUvTick();return}}).observe(hd,{subtree:true,attributes:true,attributeFilter:['style','class']})}
  addEventListener('resize',lspDirty,{passive:true});lspSoon()}
 /* ---- task LSP 10 (Ilja, 7 Dec 2026): the level meters light the fader caps of the mixer. In the fader designs with a solid cap (FD3D; Glass,
    Neon and In the groove are another task's) each cap carries a shading layer with the cap's own shape. The two level bars stand left and
    right of the cap: each lights the edge on its own side in the colour of its level, fully while the level stands as high as the cap, fading
    as it falls below it (then the light comes from below and catches the lower edge). Only numbers change per frame (three per strip, in
    steps, written only when they change); the highlight itself is plain CSS. The loop runs while the mixer is on screen and slows down when
    every meter is silent. Lit buttons near a cap light it through the engine above (the cap is in the height map). */
 const FD3D=[1,2,3,4,8,9,11,13,14,16,17,18,20,21],fadSt=document.createElement('style'),fadGeo=document.createElement('style'),fadN=new WeakMap();let fadT=0,fadKey='',fadIdle=0,fadAge=0,fadStops=[],fadSide=[-1,1];
 {const K=FD3D.map(n=>'#mixWin.fd'+n+' .mxf .fv i>em.lspK').join(','),hl=Math.max(.5,1/(window.devicePixelRatio||1)).toFixed(2)+'px',
   c=(v,s,p)=>'color-mix(in srgb,color-mix(in srgb,var(--lsp'+v+'c,#fff) 62%,#fff) calc(var(--lsp'+s+'s,0)*'+p+'%),transparent)';
  fadSt.textContent='.mxf .fv i>em.lspK{display:none;position:absolute;pointer-events:none;z-index:9;box-sizing:border-box}'+
   /* task LSP 21 (Ilja, 7 Dec 06:07): a cap is solid, and the LEDs stand behind it, so nothing lights up inside it. Their light only comes round its edge: a thin contour outside the cap on the lit sides, the cap's own face stays as the design drew it */
   /* 8 Dec (Ilja: "it looks like it's lighting up outside of the fader. It should look like it's lighting up the side of the fader"): a lit
      LED beside a solid cap lights the cap's side face, brightest at the edge that faces it and falling off within a few pixels towards the
      middle (no halo in the air outside). So the light is an inset rim line plus a short soft wash on the lit sides; the bottom edge the same
      when the light comes from below. UI.pr3Fl2=false = the old contour outside the cap (see the rule after this one). */
   K+'{display:block;box-shadow:inset '+hl+' 0 0 0 '+c('L','L',80)+',inset -'+hl+' 0 0 0 '+c('R','R',80)+',inset 0 -'+hl+' 0 0 '+c('B','B',66)+',inset 3px 0 4px -1px '+c('L','L',46)+',inset -3px 0 4px -1px '+c('R','R',46)+',inset 0 -3px 4px -1px '+c('B','B',34)+'}'+
   K.split(',').map(x=>'html.lspOldFl '+x).join(',')+'{box-shadow:-'+hl+' 0 0 0 '+c('L','L',78)+','+hl+' 0 0 0 '+c('R','R',78)+',0 '+hl+' 0 0 '+c('B','B',66)+',-2px 0 3px -1px '+c('L','L',42)+',2px 0 3px -1px '+c('R','R',42)+',0 2px 3px -1px '+c('B','B',32)+'}'+
   /* the LED ladder (design 3): its own cap was tinted and lit from inside by the level colour (a live fix of 6 Dec); the same cap, solid */
   'html body #mixWin.fd3.fd3 .mxf .fv i::after{background:linear-gradient(90deg,transparent 18%,color-mix(in srgb,#ff4d4d 85%,#fff) 18% 82%,transparent 82%) 0 50%/100% 1px no-repeat,linear-gradient(#4a4d57,#2a2c33 22%,#1a1b20 60%,#0b0c0f)!important;box-shadow:0 4px 6px rgba(0,0,0,.6),0 1px 1px rgba(0,0,0,.8),inset 0 1px 0 rgba(255,255,255,.28),inset 0 -2px 2px rgba(0,0,0,.6)!important}';
  /* task LSP 12 (Ilja, 7 Dec 2026, 01:49): the LED ladder (design 3). The lit LEDs no longer tint the plastic of every cell up to the top (that was a
     drop shadow round the whole ladder, unlit cells included): their light now reaches about two cells above the level and fades there */
  fadSt.textContent+='html body #mixWin.fd3.fd3 .mxf .fm{filter:none!important}'+
   '#mixWin.fd3 .mxf .fm::after{content:"";position:absolute;left:0;right:0;top:0;bottom:0;pointer-events:none;'+
   /* 8 Dec: was a 12 px box moved with bottom and faded with opacity on every level step (each a layer list rebuild); now a full-height box whose gradient stops sit at the level */
   '--lspY:calc(var(--lspLv,0)*100%);--lspK:color-mix(in srgb,var(--lflc,transparent) calc(34% * min(1,var(--lspLv,0)*50)),transparent);'+
   'background:linear-gradient(to top,transparent var(--lspY),var(--lspK) var(--lspY),transparent calc(var(--lspY) + 12px)) left/6px 100% no-repeat,linear-gradient(to top,transparent var(--lspY),var(--lspK) var(--lspY),transparent calc(var(--lspY) + 12px)) right/6px 100% no-repeat}';
  document.head.appendChild(fadSt);document.head.appendChild(fadGeo)}
 function lspFadTick(ts){/* task PR3 (8 Dec): with the Mixer open, on the frames on which the Mixer draws (see pr3Dom in the PR3 block) */if(typeof ts==='number'&&window.PR3_HOOKS&&PR3_HOOKS.domAt&&!PR3_HOOKS.domAt(ts)){fadT=requestAnimationFrame(lspFadTick);return}fadT=0;try{const w=document.getElementById('mixWin');if(!w||document.hidden||!w.getClientRects().length)return;let on=false;for(const n of FD3D)if(w.classList.contains('fd'+n)){on=true;break}if(!on)return;
   const L=fadStops,col=(n,u)=>{const own=u&&u.style.background&&/rgba?\([^)]*\)|#[0-9a-f]{3,8}\b/i.exec(u.style.background);if(own)return own[0];for(let i=L.length-1;i>=0;i--)if(n>=L[i][0]-1e-4)return L[i][1];return L.length?L[0][1]:'#fff'},
    lv=u=>{if(u._c!=null)return 1-u._c/100;const x=/inset\(([\d.]+)%/.exec(u.style.clipPath||'');return x?1-x[1]/100:0},q=v=>(Math.round(Math.min(1,Math.max(0,v))*20)/20).toFixed(2);let any=false,first=null;
   for(const f of w.querySelectorAll('.mxf')){let N=fadN.get(f);if(!N||!N.i.isConnected||!N.em.isConnected){const us=f.querySelectorAll('.fm u'),i=f.querySelector('.fv i');if(!us.length||!i)continue;let em=i.querySelector('em.lspK');if(!em){em=document.createElement('em');em.className='lspK';em.setAttribute('aria-hidden','true');i.appendChild(em)}N={us,i,em,v:{}};fadN.set(f,N)}
    first=first||N;const l=lv(N.us[0]),r=N.us[1]?lv(N.us[1]):l,t=(parseFloat(N.i.style.height)||0)/100,m=Math.max(l,r),side=x=>x<=.002?0:x>=t?1:Math.max(0,1-(t-x)*7);if(m>.002)any=true;
    const S=fadSide,wl=s=>s<0?1:s?0:.5,a0=side(l),a1=side(r),cl=wl(S[0])*a0>=wl(S[1])*a1?0:1,cr=wl(-S[0])*a0>=wl(-S[1])*a1?0:1,lc=[l,r];
    const V={'--lspLs':q(Math.max(wl(S[0])*a0,wl(S[1])*a1)),'--lspRs':q(Math.max(wl(-S[0])*a0,wl(-S[1])*a1)),'--lspBs':q(m>.002&&m<t?Math.max(0,1-(t-m)*3)*.8:0),'--lspLc':lc[cl]>.002?col(Math.min(lc[cl],t),N.us[cl]||N.us[0]):'#fff','--lspRc':lc[cr]>.002?col(Math.min(lc[cr],t),N.us[cr]||N.us[0]):'#fff','--lspBc':m>.002?col(m,N.us[0]):'#fff','--lspLv':(Math.round(m*50)/50).toFixed(2)};
    for(const k in V)if(N.v[k]!==V[k]){N.v[k]=V[k];f.style.setProperty(k,V[k])}}
   /* the cap's shape: taken from the design's own cap, once per design */
   if(first&&(fadKey.split('|')[0]!==w.className||++fadAge>120)){fadAge=0;const c=getComputedStyle(first.i,'::after'),bg=getComputedStyle(first.us[0]).backgroundImage,key=w.className+'|'+c.height+'|'+c.left+'|'+c.top+'|'+c.borderTopLeftRadius+'|'+bg;if(key!==fadKey){fadKey=key;
     /* the colours of the level bar, from its own gradient: [height 0..1, colour] */
     {const e=first.em.getBoundingClientRect(),cx=e.left+e.width/2,sd=u=>{if(!u)return 0;const b=u.getBoundingClientRect(),d=b.left+b.width/2-cx;return e.width&&Math.abs(d)<e.width*.3?0:d<0?-1:1};fadSide=[sd(first.us[0]),sd(first.us[1]||first.us[0])]}/* on which side of the cap each level bar stands */
     fadStops=[];bg.replace(/(rgba?\([^)]*\)|#[0-9a-f]{3,8})\s+([\d.]+)%/gi,(m,cc,pp)=>{fadStops.push([pp/100,cc]);return m});fadGeo.textContent='#mixWin .mxf .fv i>em.lspK{left:'+c.left+';right:'+c.right+';top:'+c.top+';height:'+c.height+';border-radius:'+c.borderTopLeftRadius+'}';lspDirty()}}
   fadIdle=any?0:fadIdle+1;if(fadIdle>90)fadT=setTimeout(()=>{fadT=requestAnimationFrame(lspFadTick)},140);else fadT=setTimeout(()=>{fadT=requestAnimationFrame(lspFadTick)},26)}catch(e){console.error('light engine (LSP), faders',e)}}
 if(document.readyState==='loading')document.addEventListener('DOMContentLoaded',lspStart);else lspStart()})();
