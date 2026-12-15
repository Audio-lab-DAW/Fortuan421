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
 LSP_MAP=[['.mxf .fv i>em.lspK',5]/* task LSP 10: the cap of a mixer fader */,['.hdr .ms>.pic',1.5]/* task LSP 15: the tile itself (with its round corners), so its highlight follows them */,['.hdr .ms:not(:has(>.pic))',1.5]/* task LSP 11: the square instrument icon of a track is a tile of its own, no grain on it */,['.kn>svg',-2.5],['.vb>.vt>.vk,.tvt>.tvk',5],['.vb>.vt,.tvt,.hb,.wst,#hdrin .lfpw:not(.lfpf)',-2]/* task LSP 29: the track pan (arc + stereo field) is a sunk-in screen too */,['label.tgl>i',-1.5],['.lcd',-1.5],['.tdm,#hdrin .vm',-1.5],['#tr .mpat',-1.5]/* task LSP MX 2: the metronome's beat screen, no grain in it */,['#mixWin .mx .mxi',-2]/* task LSP MX: the effects box is a screen sunk into the channel */,['#mixWin .mxf .fm',-2]/* task MXQ (9 Dec): the Mixer's level bars (and the slot they sit in) are sunk in, no grain inside *//* task LSP 4: a level meter is a sunk-in light of its own; task LSP 22: also the track header's meter (.vm), so no grain lies inside it */,['select',1.5],['button',2.5],['input:not([type=range]):not([type=hidden]),[role="button"]',1.5]],
 LSP_MAT=[['glass','.dfv,.pinw,.glf'],['matte','.dev,.hdr,.mx'],['glass','.lg,#ptabs']],FLAT='.dev,.hdr,.mx',
 REACH=92,LAM=30,HL=14,HSZ=20,HLAM=22,SELX=2,RIMEL='.hdr .ms>.pic',st=document.createElement('style'),
 GEN='button.on,button[aria-pressed="true"],button.arm,button.rec,#bRec,#bTM',FRAME='.hdr.sel,.mx.sel',SOFT='#bTM',TINT='.lnb.on,.aapP.on',
 ROOMS=[{sel:'#fxin',own:true,open:true,lit:GEN+',#fxin i.krwLp'/* task KRW: each dial in a row screen is a lamp */}/* task LSP MX 2 (Ilja, 10 Dec 07:37): texture over the glass behind the devices too, lit by every lamp */,{sel:'#tr',lit:'#bLogo.lspOn,'+GEN,own:true,open:true,matte:true}/* task LSP MX 2: the transport bar's background takes the texture and the light */,{sel:'#hdrin',gain:1.9,far:1.35,open:true,rows:true}/* task LSP 9: on the tracks the highlights, shadows and grain are stronger and reach further; the coloured pool is not */,{sel:'#ptabs'},{sel:'#mixWin .mxs',skip:'.mx.master',mx:true,gain:1.7,far:1.25},{sel:'#mixWin .mx.master',mx:true,gain:1.7,far:1.25}/* task LSP 21 (Ilja, 7 Dec 06:10): the master strip stands in front of the mixer's layer (it sticks to the side), so the light of its own lit buttons (A and B, the pin) was hidden behind it; it is a room of its own */],
 tile=az=>'url("data:image/svg+xml,'+encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" width="128" height="128"><filter id="f" x="0" y="0" width="100%" height="100%" color-interpolation-filters="sRGB">'+
  '<feTurbulence type="fractalNoise" baseFrequency="2.1 2.7" numOctaves="2" seed="11" stitchTiles="stitch" result="n"/><feDiffuseLighting in="n" surfaceScale=".8" diffuseConstant="1" lighting-color="#fff" result="l"><feDistantLight azimuth="'+az+'" elevation="30"/></feDiffuseLighting>'+
  '<feColorMatrix in="l" type="matrix" values="0 0 0 0 1 0 0 0 0 1 0 0 0 0 1 1.5 0 0 0 -.75" result="a"/><feColorMatrix in="l" type="matrix" values="0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 -2.5 0 0 0 1.25" result="b"/>'+
  '<feMerge><feMergeNode in="a"/><feMergeNode in="b"/></feMerge></filter><rect width="100%" height="100%" filter="url(#f)"/></svg>')+'")',
 /* task LSP 8: the same grain with no light on it, flat */
 flat='url("data:image/svg+xml,'+encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" width="128" height="128"><filter id="f" x="0" y="0" width="100%" height="100%" color-interpolation-filters="sRGB">'+
  '<feTurbulence type="fractalNoise" baseFrequency="2.1 2.7" numOctaves="2" seed="11" stitchTiles="stitch" result="n"/><feColorMatrix in="n" type="matrix" values="0 0 0 0 1 0 0 0 0 1 0 0 0 0 1 3 0 0 0 -1.5" result="a"/><feColorMatrix in="n" type="matrix" values="0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 -3.8 0 0 0 1.95" result="b"/>'+
  '<feMerge><feMergeNode in="a"/><feMergeNode in="b"/></feMerge></filter><rect width="100%" height="100%" filter="url(#f)"/></svg>')+'")',
 /* the weight of one light direction round the lamp: a cosine lobe, as a conic mask (css angle c = where on the lamp's clock this direction lights) */
 lobe=c=>'conic-gradient(from '+(c-90)+'deg at 50% 50%,transparent 0deg,rgba(0,0,0,.5) 30deg,rgba(0,0,0,.87) 60deg,#000 90deg,rgba(0,0,0,.87) 120deg,rgba(0,0,0,.5) 150deg,transparent 180deg,transparent 360deg)',
 ring='linear-gradient(#000 0 0) content-box,linear-gradient(#000 0 0)';
 let css='.lspL{position:absolute;left:0;top:0;width:0;height:0;pointer-events:none;z-index:3}'+
  '.lspL i{position:absolute;display:block;box-sizing:border-box;pointer-events:none;}.lspL>.lspW{left:0;top:0;width:0;height:0}.lspL i.lspN{animation:lspIn .22s ease-out}@keyframes lspIn{from{opacity:0}}.lspN{animation-duration:.05s!important}'+
  /* task LSP 24 (Ilja, 9 Dec 01:14): while the tracks are scaled, a row of header controls stays until about a fifth of it is cut off, then it goes
     (it was dropped as soon as one pixel was missing); the part that does not fit is cut by the header's control area */
  /* task LSP 27 (Ilja, 9 Dec): Solo on the tracks takes the theme accent, the same fill as Solo in the Mixer (.mxb .s.on) */
  'html body #hdrin#hdrin#hdrin .hdr.hdr button.s.on{background:linear-gradient(color-mix(in srgb,var(--blf) 82%,#fff),var(--blf))!important;color:var(--onblf,#fff)!important;border-color:color-mix(in srgb,var(--blf) 45%,#000)!important;box-shadow:0 0 7px 1px rgba(var(--bl3),.85),inset 0 0 4px rgba(255,255,255,.45)!important}'+
  'html body #hdrin#hdrin#hdrin#hdrin.hcz:not(.tiny) .hdr.hdr .zm .zw{max-height:max(calc(var(--zp,21px) - 3px),calc(round(down,calc(var(--th) - 27px + (var(--zp,21px) - 3px) * .2),var(--zp,21px)) - 3px))!important}'+
  'html body #hdrin#hdrin#hdrin#hdrin#hdrin#hdrin.hcz.hgd:not(.ufsm) .hdr.hdr .zm .zw{max-height:max(18px,calc(round(down,calc(var(--th) - 6px + 3.6px),21px) - 3px))!important}'+
  'html body #hdrin#hdrin#hdrin#hdrin#hdrin#hdrin.hcz.ufsm:not(.tiny):not(.hgd) .hdr.hdr .zm .zw{max-height:max(11px,calc(round(down,calc(var(--th) - 23px + 2.2px),13px) - 2px))!important}'+
  'html body #hdrin#hdrin#hdrin#hdrin#hdrin#hdrin.hcz.hgd.ufsm .hdr.hdr .zm .zw{max-height:max(11px,calc(round(down,calc(var(--th) - 6px + 2.2px),13px) - 2px))!important}'+
  '.lspL .lspP{background:var(--p)}'+
  '.lspL .lspG>b{position:absolute;inset:0;opacity:.33;background-size:154px 154px}'+
  /* task LSP 31 (Ilja, 9 Dec 21:16): the three screens of a track (volume slider, pan, level meter) are sunk into the header, under the room's own soft light from above,
     drawn the way it would fall: the upper wall is turned away from the light (a dark crisp edge) and throws a short soft shadow on the screen below it, tight in the corners;
     the lower wall looks up into the light (a faint clean lit edge); outside, the header's own lip catches the light below the opening. Plain static shadows that follow the
     corner radius, on a layer over the handle and the readout (they sit down in the well). What a lit button adds is the engine's work (the far wall, see 'band'). */
  'html body #hdrin .hdr .hb,html body #hdrin .hdr .vm,html body #hdrin .hdr .lfpw:not(.lfpf){box-shadow:0 1px 0 rgba(255,255,255,.11),0 -.5px 0 rgba(0,0,0,.45)!important}'+
  'html body #hdrin .hdr .vm{position:relative}html body #hdrin .hdr .lfpw:not(.lfpf){background:#15171d;border-radius:2px}'+
  'html body #hdrin .hdr .lfpw:not(.lfpf)>.hpd{gap:1px}html body #hdrin .hdr .lfpw:not(.lfpf) .hpd .hpb{stroke:#333844}'+
  'html body #hdrin .hdr .hb::after,html body #hdrin .hdr .vm::after,html body #hdrin .hdr .lfpw:not(.lfpf)::after{content:"";position:absolute;inset:0;border-radius:inherit;pointer-events:none;z-index:3;'+
   'box-shadow:inset 0 0 0 .5px rgba(0,0,0,.6),inset 0 1px 0 0 rgba(0,0,0,.6),inset 0 -1px 0 0 rgba(255,255,255,.08),inset 0 3px 2.5px -1.5px rgba(0,0,0,.55),inset 0 6px 5px -4px rgba(0,0,0,.3),inset 1.5px 0 1.5px -1px rgba(0,0,0,.4),inset -1.5px 0 1.5px -1px rgba(0,0,0,.4)}'+
  /* task PCR 1 dials >>> */'html body:not(.fxmin):not(.pcrDialOff) .kn>svg{box-sizing:content-box;padding:2px;margin:-2px;border-radius:50%;background:radial-gradient(circle at 50% 60%,#1d212c 0,#141720 58%,#0c0d13 100%);box-shadow:0 1px 0 rgba(255,255,255,.16),0 -.5px 0 rgba(0,0,0,.55),inset 0 0 0 .5px rgba(0,0,0,.7),inset 0 1px 0 0 rgba(0,0,0,.7),inset 0 -1px 0 0 rgba(255,255,255,.13),inset 0 4px 3.5px -1.5px rgba(0,0,0,.62),inset 0 8px 7px -4px rgba(0,0,0,.34),inset 0 -5px 5px -4px rgba(150,175,230,.07)}html body:not(.fxmin):not(.pcrDialOff) .kn>svg .kb{stroke:#2b2f3b}'+/* <<< task PCR 1 */
  '.lspL .lspF{opacity:.055;background-size:154px 154px;background-image:'+flat+'}'+
  '.lspL .lspS{background:linear-gradient(180deg,'+mix(26,35)+','+mix(9,20)+' 42%,transparent);transform:perspective(60px) rotateX(-16deg);transform-origin:50% 0;filter:blur(.6px)}'+
  /* task LSP 15: the picture tile of a track floats a little above the header: a close, soft shadow */
  '.hdr .ms>.pic{box-shadow:0 .5px 0 rgba(0,0,0,.45),.5px 1.5px 1px rgba(3,4,5,.4),1px 3px 4px rgba(3,4,5,.32)}'+
  '@media (prefers-reduced-motion:reduce){.lspL i.lspN{animation:none}}';
 /* grain: light from azimuth az (svg: clockwise from +x) falls on the points on the opposite side of the lamp */
 [0,90,180,270].forEach((az,i)=>{const m='var(--m),'+lobe((az+270)%360);css+='.lspL .lspG>b:nth-child('+(i+1)+'){background-image:'+tile(az)+';-webkit-mask-image:'+m+';mask-image:'+m+';-webkit-mask-composite:source-in;mask-composite:intersect}'});
 st.textContent=css;document.head.appendChild(st);
 let tA=0,tB=0;const seen=new WeakSet();
 window.LSP_HOOKS=Object.assign(window.LSP_HOOKS||{},{material(sel,kind){LSP_MAT.unshift([kind==='glass'?'glass':'matte',sel]);lspDirty()},relief(sel,h){LSP_MAP.unshift([sel,+h||0]);RCV=LSP_MAP.map(m=>m[0]).join(',');lspDirty()},map:()=>LSP_MAP.map(m=>m.slice()),refresh(){lspDirty()},touch(){lspSoon()},roomOf(sel){/* task MXO: a room's settings object (cull) */return ROOMS.find(r=>r.sel===sel)||null},room(o){/* task P1P: a room of another lane (a window of its own) */if(o&&o.sel&&!ROOMS.some(r=>r.sel===o.sel))ROOMS.push(o);lspDirty()}});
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
 /* task LSP 31: how fast a lamp's light on an edge falls with the distance: a small lamp is sharp, a wide one carries further */
 /* a lit button shines mostly out of the screen, towards you; little of it goes sideways along the panel, so along the panel it falls off fast (with the cube of the distance) */
 function lspS0(L,far){return(6+L.span*.3)*far}
 function lspGrad(L,R,a,w,reach,k){/* one lamp seen from one box: full strength over the lamp itself, then an exponential fall */
  const rx=L.w/2+reach,ry=L.h/2+reach,c0=Math.min(.6,Math.max(L.w,L.h)/2/Math.max(rx,ry));let s='radial-gradient(ellipse '+rx.toFixed(1)+'px '+ry.toFixed(1)+'px at '+(L.x+L.w/2-R.x).toFixed(1)+'px '+(L.y+L.h/2-R.y).toFixed(1)+'px,'+mix(a,w)+' '+(c0*100).toFixed(1)+'%';
  for(const u of [.15,.3,.45,.6,.8])s+=','+mix(a*Math.exp(-(k||3.4)*u),w)+' '+((c0+(1-c0)*u)*100).toFixed(1)+'%';return s+',transparent 100%)'}
 function lspRoom(room){const fx=document.querySelector(room.sel);if(!fx)return;if(fx.classList.contains('uvz')&&room.lay&&room.lay.isConnected)return;/* task LSP 25: a pinch holds the header; its lights follow the rows (lspUv) */if(room.el!==fx){room.el=fx;room.lay=null;lspWatch(room,fx)}let lay=room.lay&&room.lay.isConnected&&room.lay.parentElement===fx?room.lay:fx.querySelector(':scope>.lspL');let els=fx.querySelectorAll((room.lit||GEN)+','+FRAME);if(room.skip)els=[...els].filter(e=>!e.closest(room.skip));if(room.cull)els=[...els].filter(e=>!e.closest(room.cull));/* task MXO: sleeping (off-screen) Mixer strips */let flats=fx.matches(FLAT)?[fx]:(room.own?[fx]:[]).concat([...fx.querySelectorAll(FLAT)]);if(room.cull)flats=flats.filter(e=>e===fx||!e.closest(room.cull));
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
   /* task LSP 33 (Ilja, 9 Dec 23:52: "align the light perfectly with the button"): the browser draws a control's box on whole screen pixels, while its measured
      place can lie between two; the edge light is put where the control is drawn, not where it is measured (a sliver of the button showed between its rim and the light) */
   DPR=window.LSP_DPR||window.devicePixelRatio||1,snx=v=>(Math.round(((v-sx)*k+ox)*DPR)/DPR-ox)/k+sx,sny=v=>(Math.round(((v-sy)*k+oy)*DPR)/DPR-oy)/k+sy,
   anc=b=>room.rows?' data-a="'+Math.round(b.y+b.h/2)+','+Math.round(b.y+b.h)+'"':''/* task LSP 31: what a light belongs to (its lamp or the control it lies on): the middle and the lower edge, for the pinch */,
   px=v=>v.toFixed(1)+'px',pos=b=>'left:'+px(b.x)+';top:'+px(b.y)+';width:'+px(b.w)+';height:'+px(b.h)+';border-radius:'+(b.rad||rad(b.el)),
   rnum=b=>b.rad==='50%'?Array(4).fill(Math.min(b.w,b.h)/2):b.el?shape(b.el):[0,0,0,0],
   /* task LSP 4: a hole has the round corners of what it goes round, and sits .4 px outside it */
   hole=(g,b,a0,b0,a1,b1)=>{const o=.4,X0=b.x-g.x-o,Y0=b.y-g.y-o,X1=b.x+b.w-g.x+o,Y1=b.y+b.h-g.y+o,x0=Math.max(a0,X0),y0=Math.max(b0,Y0),x1=Math.min(a1,X1),y1=Math.min(b1,Y1),f=v=>v.toFixed(1);
    if(!(x1>x0&&y1>y0))return'';const L0=x0===X0,T0=y0===Y0,R0=x1===X1,B0=y1===Y1,keep=[L0&&T0,R0&&T0,R0&&B0,L0&&B0],lim=Math.min(x1-x0,y1-y0)/2,
     r=(b.rn||(b.rn=rnum(b))).map((v,i)=>v&&keep[i]?Math.min(lim,v+o):0),arc=(v,x,y)=>v?'A'+f(v)+' '+f(v)+' 0 0 1 '+f(x)+' '+f(y):'';
    return'M'+f(x0+r[0])+' '+f(y0)+'H'+f(x1-r[1])+arc(r[1],x1,y0+r[1])+'V'+f(y1-r[2])+arc(r[2],x1-r[2],y1)+'H'+f(x0+r[3])+arc(r[3],x0,y1-r[3])+'V'+f(y0+r[0])+arc(r[0],x0+r[0],y0)+'Z'};
  if(room.deep)for(const d of fx.querySelectorAll(':scope>.dev'))if(!seen.has(d)){seen.add(d);ro.observe(d)}
  /* task LSP 31: on the tracks every light belongs to one row (the row of its lamp, or of the control it lies on) */
  const RW=room.rows?[...fx.children].filter(e=>e!==lay&&(e.classList.contains('hdr')||e.classList.contains('lhd'))).map(e=>Object.assign(loc(e.getBoundingClientRect()),{el:e})):[],
   rowAt=y=>{let r=-1,d=1e9;for(let i=0;i<RW.length;i++){const q=RW[i];if(y>=q.y&&y<q.y+q.h)return i;const e=Math.min(Math.abs(y-q.y),Math.abs(y-q.y-q.h));if(e<d){d=e;r=i}}return r};
  const Ls=[],out=[];
  for(const el of els){const pc=el.id==='bLogo'?'':lspPaint(el);if(pc==null)continue;const b=box(el);if(!b)continue;if(pc)b.col='--lspC:'+pc+';';
   b.frame=el.matches(FRAME);b.pow=b.frame?.3:el.matches(SOFT)?.5:1;if(+el.dataset.lspPow>0)b.pow*=Math.min(1,+el.dataset.lspPow);/* task PPV 17 hook: a smaller, softer lamp */
   /* a lamp can name its own colour and a round bulb in its middle (the sun of the Settings mark) */
   const d=el.dataset;if(d.lspC)b.col='--lspC:'+d.lspC.replace(/[^#\w(),.% ]/g,'')+';';if(+d.lspBulb){const s=+d.lspBulb,cy=d.lspY!=null&&d.lspY!==''?+d.lspY:b.h/2;b.x+=b.w/2-s/2;b.y+=cy-s/2;b.w=b.h=s;b.rad='50%';b.bulb=true}
   b.krw=el._krwR||null;/* task KRW: a dial's lamp lights only its own row screen */b.col=b.col||'';b.span=b.frame?Math.min(b.w,b.h):Math.max(b.w,b.h);b.grp=b.frame?null:el.parentElement;b.tight=!!(b.grp&&b.grp.matches(GRP+',.cb'));b.i=Ls.length;Ls.push(b)}
  {const lit=new Set(Ls.map(l=>l.el)),C=[],ALL=[];
   /* everything in relief near a lamp, measured once */
   for(const el of fx.querySelectorAll(RCV)){if(el.closest('.lspL')||(room.cull&&el.closest(room.cull)))continue;const r0=el.getBoundingClientRect();if(r0.width<3||r0.height<3)continue;
    /* task LSP 24 (Ilja, 9 Dec 01:14): a control hidden or cut off by its clipping parent (a header row that no longer fits, while zooming or
       with an automation lane open) is not lit: its highlight and shadow showed as ghost boxes below the header. Lit only when (almost) whole. */
    {const cv=lspClip(el,r0,fx,cache);if(!cv||cv.w*cv.h<r0.width*r0.height*.97)continue}
   const R0=loc(r0);let near=false;
    for(const L of Ls){const dx=Math.max(L.x-(R0.x+R0.w),R0.x-(L.x+L.w),0),dy=Math.max(L.y-(R0.y+R0.h),R0.y-(L.y+L.h),0);if(Math.hypot(dx,dy)<REACH){near=true;break}}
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
     cp+=lspHoles(g,BIG||(BIG=lspWeld(C.concat(Ls.filter(l=>!l.frame))).sort((p,q)=>q.w*q.h-p.w*p.h)),a0,b0,a1,b1,done,gb,true);return cp},
    /* task LSP 8: holes for a list of boxes, largest first. A box that lies partly over one already cut is cut in the pieces that stick out (two holes over each other would fill again) */
    /* task RBT (Ilja, 12 Dec 2026: "the button is rounded out, but the texture behind it is not ... it all needs to be consolidated"): controls that touch edge
       to edge with square corners at the joint (the buttons of one switch, A and B with the copy button under them) are ONE body for every hole of the engine
       (grain, pool, flat grain): one hole with the round corners of the outer ends. Before, each button was a hole of its own; where two met, the second
       was cut as square pieces (a square corner behind a round button) and the .4 px the holes overlap filled with texture again (a line between A and B).
       Every surface texture goes through lspHoles, so a new switch needs nothing of its own. Two passes over the list: rows, then rows on top of each other. */
    lspWeld=list=>{if(list.length<2)return list;const sq=v=>!(v>1.5),R=b=>b.rn||(b.rn=rnum(b)),seen=new Set();let n=0;
     const pass=(L,hz)=>{const P=hz?'y':'x',S=hz?'h':'w',Q=hz?'x':'y',T=hz?'w':'h',o=[];let a=null;
       L.sort((p,q)=>Math.round(p[P]*2)-Math.round(q[P]*2)||Math.round(p[S]*2)-Math.round(q[S]*2)||p[Q]-q[Q]);
       for(const b of L){if(a&&Math.abs(a[P]-b[P])<=.75&&Math.abs(a[S]-b[S])<=.75){const gap=b[Q]-a[Q]-a[T];
          if(gap>=-2.5&&gap<=1.5){const ra=R(a),rb=R(b);if(hz?sq(ra[1])&&sq(ra[2])&&sq(rb[0])&&sq(rb[3]):sq(ra[2])&&sq(ra[3])&&sq(rb[0])&&sq(rb[1])){n++;
            a=o[o.length-1]={x:a.x,y:a.y,w:hz?b.x+b.w-a.x:Math.max(a.w,b.w),h:hz?Math.max(a.h,b.h):b.y+b.h-a.y,el:a.el,els:(a.els||[a.el]).concat(b.els||[b.el]),rn:hz?[ra[0],rb[1],rb[2],ra[3]]:[ra[0],ra[1],rb[2],rb[3]]};continue}}}
        o.push(a=b)}return o};
     const r=pass(pass(list.filter(b=>b.el&&!seen.has(b.el)&&seen.add(b.el)),true),false);return n?r:list},
    lspHoles=(g,list,a0,b0,a1,b1,done,gb,sorted)=>{let cp='';const gx1=g.x+g.w,gy1=g.y+g.h;
     for(const b of sorted?list:lspWeld(list).slice().sort((p,q)=>q.w*q.h-p.w*p.h)){if(done.has(b.el)||b.x>=gx1||b.y>=gy1||b.x+b.w<=g.x||b.y+b.h<=g.y)continue;if(b.els)for(const e of b.els)done.add(e);else done.add(b.el);let ps=[b],whole=true;
      /* task RBT 2: a box that lies partly over a hole already cut is cut in the pieces that stick out; each piece keeps the round corners it still has of the box (a corner of the box, not a cut edge), so a button half over a well has no square corner behind it */
      if(!b.rn)b.rn=rnum(b);ps=[Object.assign({},b,{rn:b.rn.slice()})];
      for(const o of gb){const nx=[];for(const p of ps){if(!(p.x<o.x+o.w&&o.x<p.x+p.w&&p.y<o.y+o.h&&o.y<p.y+p.h)){nx.push(p);continue}whole=false;
        const y0=Math.max(p.y,o.y),y1=Math.min(p.y+p.h,o.y+o.h),r=p.rn,Z=0,top=o.y>p.y,bot=o.y+o.h<p.y+p.h,lft=o.x>p.x,rgt=o.x+o.w<p.x+p.w;
        if(top)nx.push({x:p.x,y:p.y,w:p.w,h:o.y-p.y,rn:[r[0],r[1],Z,Z]});if(bot)nx.push({x:p.x,y:o.y+o.h,w:p.w,h:p.y+p.h-o.y-o.h,rn:[Z,Z,r[2],r[3]]});
        if(lft)nx.push({x:p.x,y:y0,w:o.x-p.x,h:y1-y0,rn:[top?Z:r[0],Z,Z,bot?Z:r[3]]});if(rgt)nx.push({x:o.x+o.w,y:y0,w:p.x+p.w-o.x-o.w,h:y1-y0,rn:[Z,top?Z:r[1],bot?Z:r[2],Z]})}ps=nx;if(!ps.length)break}
      for(const p of ps){if(p.w<.5||p.h<.5)continue;cp+=hole(g,p,a0,b0,a1,b1);gb.push(p)}}return cp};
   for(const L of Ls){if(L.krw)continue;/* task KRW: and no pool on the device */const e=Math.min(60,38+L.span*.28),a=Math.max(19,33-L.span*.07)*(L.bulb?.8:.24)*L.pow,kf=Math.max(2.7,4.3-L.span*.011)+(L.bulb?0:.5),g={x:L.x-e,y:L.y-e,w:L.w+2*e,h:L.h+2*e};
    out.push('<i class="lspP"'+anc(L)+' style="'+L.col+'left:'+px(g.x)+';top:'+px(g.y)+';width:'+px(g.w)+';height:'+px(g.h)+';--p:'+lspGrad(L,g,a,0,e,kf)+';clip-path:path(evenodd,\'M0 0H'+g.w.toFixed(1)+'V'+g.h.toFixed(1)+'H0Z'+(L.bulb?hole(g,L,0,0,g.w,g.h):lspCuts(g,0,0,g.w,g.h,L))+'\')"></i>')
    /* task LSP 19 (Ilja, 7 Dec 04:58): the selected track is a lighter surface, on which the same light showed much less, so a button's light looked cut off at its edge. Where a button's pool falls on the selected track it is laid on a second time */
    if(!L.frame&&!L.bulb)for(const F of Ls){if(!F.frame)continue;const a0=Math.max(0,F.x-g.x),b0=Math.max(0,F.y-g.y),a1=Math.min(g.w,F.x+F.w-g.x),b1=Math.min(g.h,F.y+F.h-g.y);if(a1-a0<2||b1-b0<2)continue;
     for(let t=0;t<SELX;t++)out.push('<i class="lspP"'+anc(L)+' style="'+L.col+'left:'+px(g.x)+';top:'+px(g.y)+';width:'+px(g.w)+';height:'+px(g.h)+';--p:'+lspGrad(L,g,a,0,e,kf)+';clip-path:path(evenodd,\'M'+a0.toFixed(1)+' '+b0.toFixed(1)+'H'+a1.toFixed(1)+'V'+b1.toFixed(1)+'H'+a0.toFixed(1)+'Z'+lspCuts(g,a0,b0,a1,b1,L)+'\');--k:'+t+'"></i>')}}
   /* task LSP 20 (Ilja, 7 Dec 05:12): a lit track button has a glow of its own (another lane's box-shadow), and the box that holds the buttons cuts it off, which left a dark strip between the button and the edge of its track. The part that was cut is drawn here, in the layer: the same shadow on a box of the button's size, shown only outside the box that cut it */
   for(const L of Ls){if(L.frame||L.bulb||!L.el)continue;const sh=getComputedStyle(L.el).boxShadow;if(!sh||sh==='none')continue;let R=0;
    const o=sh.split(/,(?![^(]*\))/).filter(t=>{if(/inset/.test(t))return false;const n=(t.replace(/rgba?\([^)]*\)/,'').match(/-?[\d.]+px/g)||[]).map(parseFloat);if(!(n[2]>0))return false;R=Math.max(R,Math.abs(n[0])+Math.abs(n[1])+n[2]+(n[3]||0));return true});if(!o.length)continue;
    let K=null;for(let q=L.el.parentElement;q&&q!==fx;q=q.parentElement){const c=getComputedStyle(q);if(c.overflowX!=='visible'||c.overflowY!=='visible'){K=loc(q.getBoundingClientRect());break}}
    if(!K||(K.x<=L.x-R&&K.y<=L.y-R&&K.x+K.w>=L.x+L.w+R&&K.y+K.h>=L.y+L.h+R))continue;const f=v=>v.toFixed(1),x0=K.x-L.x,y0=K.y-L.y;
    out.push('<i class="lspO"'+anc(L)+' style="'+pos(L)+';box-shadow:'+o.join(',')+';clip-path:path(evenodd,\'M'+f(-R)+' '+f(-R)+'H'+f(L.w+R)+'V'+f(L.h+R)+'H'+f(-R)+'ZM'+f(x0)+' '+f(y0)+'H'+f(x0+K.w)+'V'+f(y0+K.h)+'H'+f(x0)+'Z\')"></i>')}
   const HG=new Map();
   for(const R0 of C){const el=R0.el,H=R0.H,near=[],cx=R0.x+R0.w/2,cy=R0.y+R0.h/2;if(!H||lit.has(el))continue;
    for(const L of Ls){if(L.krw&&L.krw!==el)continue;if(L.el===el||el.contains(L.el)||L.el.contains(el))continue;if(!L.krw&&L.grp&&el.parentElement===L.grp&&((L.tight&&lspBody(L.grp))||(Math.max(L.x-(R0.x+R0.w),R0.x-(L.x+L.w))<1.5&&Math.max(L.y-(R0.y+R0.h),R0.y-(L.y+L.h))<1.5)))continue;/* one body with the lamp */
     const dx=Math.max(L.x-(R0.x+R0.w),R0.x-(L.x+L.w),0),dy=Math.max(L.y-(R0.y+R0.h),R0.y-(L.y+L.h),0),d=Math.hypot(dx,dy);if(d>=REACH)continue;
     /* the lamp's nearest point, and whether something that stands out is in the way */
     const qx=Math.min(Math.max(cx,L.x),L.x+L.w),qy=Math.min(Math.max(cy,L.y),L.y+L.h);let I=Math.exp(-d/(LAM*FAR))*L.pow;
     const sx0=Math.min(qx,cx),sx1=Math.max(qx,cx),sy0=Math.min(qy,cy),sy1=Math.max(qy,cy);
     for(const B of C){if(B===R0||B.H<=0||B.x>sx1||B.y>sy1||B.x+B.w<sx0||B.y+B.h<sy0||B.el===L.el||!lspCross(qx,qy,cx,cy,B)||B.el.contains(el)||el.contains(B.el)||(L.tight&&B.el.parentElement===L.grp))continue;I*=.22;break}
     let vx=qx-cx,vy=qy-cy;const m=Math.hypot(vx,vy)||1;vx/=m;vy/=m;if(I>.02)near.push({L,d,I,vx,vy,ang:Math.atan2(vx,-vy)*180/Math.PI})}
    if(!near.length)continue;const R=box(el);if(!R)continue;near.sort((a,b)=>b.I-a.I);near.length=Math.min(near.length,el.classList.contains('krwR')?48:2)/* task KRW: every dial of a row lights its screen */;
    /* task LSP 7: bevel shading. v = the direction to the lamp; an inset shadow moved away from the lamp lies on the edge that faces it */
    const pe=el.parentElement;let mk=mats.get(pe);if(mk===undefined){mk=lspMat(el,fx)[0];mats.set(pe,mk)}const glass=mk==='glass',up=H>0,A=Math.abs(H);
    let sh='';if(up)for(const q of near){/* the shadow it throws: its length from the height (the lamp counts as HL px high), its softness from the lamp's width */
       /* task LSP 18 (Ilja, 7 Dec 04:50): a shadow only where the same lamp also gives a highlight (the same fall with the distance), fainter than before, and short and tight so the control sits on its panel instead of floating above it */
       const hs=Math.pow(Math.min(1,1.3*Math.min(1,Math.sqrt(q.L.w*q.L.h)/HSZ)*Math.min(1,q.I/Math.exp(-q.d/(LAM*FAR)))*Math.exp(-q.d/(HLAM*FAR))),1.2);if(hs<.1)continue;
       const len=Math.min(.5+A*.4,A*Math.max(q.d,4)/(HL-A)),pen=Math.min(2.2,.8+q.L.span*len/Math.max(q.d+q.L.span*.5,6)*.5)*(glass?.6:1),al=Math.min(.42,(glass?.15:.24)*hs*Math.min(GN,1.5));
       sh+=(sh?',':'')+px(-q.vx*len*.5)+' '+px(-q.vy*len*.5)+' '+px(pen*.7+1)+' rgba(0,0,0,'+al.toFixed(3)+'),'+px(-q.vx*len)+' '+px(-q.vy*len)+' '+px(pen+1.5)+' rgba(0,0,0,'+(al*.5).toFixed(3)+')'}
    /* task LSP 31 (Ilja, 9 Dec 21:16: "it should look correct ... good and realistic"; one engine for buttons, slots and screens). Light is drawn where it lands on the
       little slanted edge (the bevel) that every control has, and nowhere else. A raised control has its bevel round its top face: the part that looks at the lamp is lit.
       A sunk-in control (a screen, a slot, a dial) has its bevel going down into it: the far wall looks at the lamp and is lit, the wall on the lamp's side stays dark.
       The band has the bevel's own width all along (it thins out only where the edge turns away, round the corners), so it follows the outline and its radius. How bright it
       is comes from the distance to the lamp, point by point (close = bright, falling off fast like an LED), with a short whiter glint where the edge mirrors the lamp itself.
       In a sunk-in control the lamp-side rim keeps the lower part of the far wall in shadow when the lamp is far away, so the band gets thinner there.
       All the edges one lamp lights are ONE clipped element with a gradient centred on the lamp: no blur, no mask, nothing per frame. */
    const band=q=>{const L=q.L;if(L.frame)return;const KRWS=!!L.krw;/* the selected track is no lamp for edges: it only tints the surface round itself */const S=shape(el),rim=!!RIMEL&&el.matches(RIMEL),b0=rim?0:Math.min(S.bw||0,2),bw=b0?Math.max(1,Math.floor(b0*k*DPR+.01))/(k*DPR):0,RX=snx(R.x),RY=sny(R.y),fw=snx(R.x+R.w)-RX-2*bw,fh=sny(R.y+R.h)-RY-2*bw;if(fw<4||fh<4)return;
      const m=Math.min(fw,fh)/2,rs=S.map(v=>Math.min(m,Math.max(0,v-bw))),P=[],X0=RX+bw,Y0=RY+bw,lx0=L.x-X0,lx1=L.x+L.w-X0,ly0=L.y-Y0,ly1=L.y+L.h-Y0,sd=lspS0(L,FAR),
       cw=up?Math.min(1.7,Math.max(1,Math.min(fw,fh)*.075)):el.classList.contains('krwR')?1.5/* task KRW: the row screen's wall, as wide as it is drawn */:Math.min(1.5,Math.max(.9,A*.6)),
       add=(x,y,nx,ny)=>{const qx=Math.min(Math.max(x,lx0),lx1),qy=Math.min(Math.max(y,ly0),ly1),dx=qx-x,dy=qy-y,d=Math.hypot(dx,dy)||.01;let f=(dx*nx+dy*ny)/d,lit=1;
        if(!up){f=-f;if(f>0){/* how far the light travels over the opening before it meets this wall, and from that how deep the wall is lit */
          let t=d;if(dx>0)t=Math.min(t,(fw-x)*d/dx);else if(dx<0)t=Math.min(t,-x*d/dx);if(dy>0)t=Math.min(t,(fh-y)*d/dy);else if(dy<0)t=Math.min(t,-y*d/dy);lit=Math.min(1,2.5*t/(Math.max(.5,d-t)*A))}}
        const I=1/(1+d*d*d/(sd*sd*sd)),e=f<=.12?0:f>=.5?1:(f-.12)/.38;/* task LSP 33: the band ends inside the corner, it does not run on along the next side */P.push([x,y,nx,ny,I<.04?0:KRWS?cw/* task KRW: a row screen's wall is lit as one even band, its brightness alone follows the lamps */:cw*e*e*(3-2*e)*(lit>=.5?1:lit<=.15?0:(lit-.15)/.35)])},
       edge=(x0,y0,x1,y1,nx,ny)=>{const n=Math.max(2,Math.min(18,Math.round(Math.hypot(x1-x0,y1-y0)/2.5)));for(let i=0;i<=n;i++)add(x0+(x1-x0)*i/n,y0+(y1-y0)*i/n,nx,ny)},
       corner=(cx,cy,r,a0)=>{if(r<.3)return;for(let i=1;i<6;i++){const a=a0+i*Math.PI/12;add(cx+Math.cos(a)*r,cy+Math.sin(a)*r,Math.cos(a),Math.sin(a))}};
      edge(rs[0],0,fw-rs[1],0,0,-1);corner(fw-rs[1],rs[1],rs[1],-Math.PI/2);edge(fw,rs[1],fw,fh-rs[2],1,0);corner(fw-rs[2],fh-rs[2],rs[2],0);edge(fw-rs[3],fh,rs[3],fh,0,1);corner(rs[3],fh-rs[3],rs[3],Math.PI/2);edge(0,fh-rs[3],0,rs[0],-1,0);corner(rs[0],rs[0],rs[0],Math.PI);
      const n=P.length,lim=m*.6;let W=P.map(p=>p[4]),st=-1;W=W.map((v,i)=>{const w=v?(W[(i-1+n)%n]+2*v+W[(i+1)%n])/4:0;return w<.1?0:Math.min(w,lim)});
      for(let i=0;i<n;i++)if(!W[i]){st=i;break}if(st<0)st=0;
      /* something that stands in the way keeps the light off the lower part of the edge: a thinner line, not a fainter one; the same for the track picture, which stands higher than the lamps */
      if(q.I<Math.exp(-q.d/(LAM*FAR))*L.pow*.6)W=W.map(v=>v*.45);if(rim)W=W.map(v=>v*.7);
      const key=L.i+'|'+rowAt(cy);let g=HG.get(key);
      /* the lit runs of the outline, each closed by its inner side */
      for(let j=0;j<n;){const i=(st+j)%n;if(!W[i]){j++;continue}let e=j;while(e<n&&W[(st+e)%n])e++;const a=(st+j-1+n)%n,b=(st+e)%n,pc=[[P[a][0]+X0,P[a][1]+Y0]];
       for(let t=j;t<e;t++){const u=(st+t)%n;pc.push([P[u][0]+X0,P[u][1]+Y0])}pc.push([P[b][0]+X0,P[b][1]+Y0]);for(let t=e-1;t>=j;t--){const u=(st+t)%n;pc.push([P[u][0]-P[u][2]*W[u]+X0,P[u][1]-P[u][3]*W[u]+Y0])}
       if(!g){g={L,pcs:[],x0:1e9,y0:1e9,x1:-1e9,y1:-1e9,b:0};HG.set(key,g)}g.pcs.push(pc);g.x0=Math.min(g.x0,R.x);g.y0=Math.min(g.y0,R.y);g.x1=Math.max(g.x1,R.x+R.w);g.y1=Math.max(g.y1,R.y+R.h);g.b=Math.max(g.b,R.y+R.h);j=e}};
    if(up&&sh)out.push('<i class="lspR"'+anc(R)+' style="'+pos(R)+';box-shadow:'+sh+'"></i>');for(const q of near)band(q)}
   /* one element per lamp (and, on the tracks, per line of controls, so each goes with its own controls while the tracks are pinched) */
   for(const g of HG.values()){g.x0=Math.floor(g.x0);g.y0=Math.floor(g.y0);const L=g.L,sd=lspS0(L,FAR),a=100*L.pow,w=g.x1-g.x0,h=g.y1-g.y0,cxy=px(L.x+L.w/2-g.x0)+' '+px(L.y+L.h/2-g.y0),re=Math.min(REACH*FAR,sd*3.2),rx=L.w/2+re,ry=L.h/2+re,c0=Math.min(.6,Math.max(L.w,L.h)/2/Math.max(rx,ry));
    /* task LSP 32 (Ilja, 9 Dec 22:47: the reach is right, but right beside a lamp the highlight was too harsh): the curve is flattened at the top. Close by it is
       about 40 % gentler, a few buttons away it is as before, and the glint is only a soft lift */
    /* task KRW (Ilja, 14 Dec 21:15: still too harsh on the button right beside a lit one): another 40 % gentler right beside the lamp, the reach unchanged */const soft=v=>.62*Math.pow(v,.6)*(1-.4*v);let bg='radial-gradient(ellipse '+px(rx)+' '+px(ry)+' at '+cxy+','+mix(a*soft(1),14)+' '+(c0*100).toFixed(1)+'%';for(const u of [.08,.16,.24,.32,.4,.5,.62,.8]){const dd=u*re;bg+=','+mix(a*(1-u*u)*soft(1/(1+dd*dd*dd/(sd*sd*sd))),14)+' '+((c0+(1-c0)*u)*100).toFixed(1)+'%'}bg+=',transparent 100%)';
    /* the glint: the edge mirrors the lamp over about the lamp's own length, whiter, only close by */
    if(!L.frame){const sp=7*FAR,sx=L.w/2+sp,sy=L.h/2+sp,c1=Math.min(.8,Math.min(L.w,L.h)/2/Math.max(sx,sy));bg='radial-gradient(ellipse '+px(sx)+' '+px(sy)+' at '+cxy+','+mix(a*.1,40)+' '+(c1*100).toFixed(1)+'%,'+mix(a*.05,30)+' '+((c1+(1-c1)*.55)*100).toFixed(1)+'%,transparent 100%),'+bg}
    let d='';for(const pc of g.pcs){d+='M';for(let i=0;i<pc.length;i++)d+=(i?'L':'')+(pc[i][0]-g.x0).toFixed(2)+' '+(pc[i][1]-g.y0).toFixed(2);d+='Z'}
    out.push('<i class="lspH'+(L.krw?' krwH':'')+'"'+anc({x:g.x0,y:g.y0,w:0,h:g.b-g.y0})+' style="'+L.col+'left:'+px(g.x0)+';top:'+px(g.y0)+';width:'+px(w)+';height:'+px(h)+';background:'+bg+';clip-path:path(\''+d+'\')"></i>')}
   /* the surface under each lamp; every control on it (and the lamps) is cut out, and it ends where the surface ends, so only the background takes the grain or the mirror image */
   for(const L of Ls){if(L.bulb||L.krw)continue;/* task KRW: a dial's lamp throws no grain light outside its screen */const M=L.frame||room.matte?['matte',fx]:lspMat(L.el,fx),glass=M[0]==='glass',sf=M[1]===fx||(room.open&&!glass)?(fx.id==='fxin'&&L.el.closest&&L.el.closest('#fxin .dev')?loc(L.el.closest('#fxin .dev').getBoundingClientRect()):null)/* task KRW (Ilja, 14 Dec 23:33): behind the devices the lit grain ends at the lamp's own device, never past its edge */:loc(M[1].getBoundingClientRect())/* task LSP 16: room.open = its surfaces lie edge to edge, so the lit grain is not cut off at the edge of the lamp's own surface */,e=Math.min(52,34+L.span*.2),
     g=glass?{x:L.x,y:L.y+L.h+2,w:L.w,h:Math.min(26,L.h*1.3)}:{x:L.x-e,y:L.y-e,w:L.w+2*e,h:L.h+2*e},
     a0=sf?Math.max(0,sf.x-g.x):0,b0=sf?Math.max(0,sf.y-g.y):0,a1=sf?Math.min(g.w,sf.x+sf.w-g.x):g.w,b1=sf?Math.min(g.h,sf.y+sf.h-g.y):g.h;if(a1-a0<2||b1-b0<2)continue;
    let cp='M'+a0.toFixed(1)+' '+b0.toFixed(1)+'H'+a1.toFixed(1)+'V'+b1.toFixed(1)+'H'+a0.toFixed(1)+'Z';cp+=lspCuts(g,a0,b0,a1,b1,L);
    const rx=g.w/2,ry=g.h/2,c0=Math.max(L.w,L.h)/2/Math.max(rx,ry);const ga=Math.min(1,.85*(L.frame?.22:Math.min(1,L.pow*1.6))*(GN>1?1.18:1));let m='radial-gradient(ellipse '+px(rx)+' '+px(ry)+' at 50% 50%,rgba(0,0,0,'+ga.toFixed(2)+') '+(c0*100).toFixed(1)+'%';
    for(const u of [.2,.4,.6,.8])m+=',rgba(0,0,0,'+(ga*Math.exp(-3*u)).toFixed(3)+') '+((c0+(1-c0)*u)*100).toFixed(1)+'%';m+=',transparent 100%)';
    out.push('<i class="'+(glass?'lspS':'lspG')+'"'+anc(L)+' style="'+L.col+'left:'+px(g.x)+';top:'+px(g.y)+';width:'+px(g.w)+';height:'+px(g.h)+(glass?';border-radius:'+rad(L.el):';--m:'+m)+';clip-path:path(evenodd,\''+cp+'\')">'+(glass?'':'<b></b><b></b><b></b><b></b>')+'</i>')}
   /* task LSP 8: where no light falls, a matte surface still shows its grain, flat and very faint; every control and every drawn display on it is cut out */
   /* it is worked out again only when the room's layout has changed */
   if(room.flat&&!room.flatDirty)for(const s of room.flat)out.push(s);else{const k0=out.length;
   const GLS=LSP_MAT.filter(m=>m[0]==='glass').map(m=>m[1]).join(','),scr=[];for(const cv of fx.querySelectorAll('canvas')){if(room.cull&&cv.closest(room.cull))continue;const r=cv.getBoundingClientRect();if(r.width>3&&r.height>3)scr.push(Object.assign(loc(r),{el:cv}))}
   for(const sfE of flats){if(sfE.closest('.lspL'))continue;const r=sfE.getBoundingClientRect();if(r.width<8||r.height<8)continue;let gl=false;if(!(sfE===fx&&room.own))for(let p=sfE;p&&p!==fx.parentElement;p=p.parentElement){if(p.matches(GLS)||p.dataset.lsp==='glass'){gl=true;break}if(p===fx)break}if(gl)continue;
    const g=loc(r),sub=[];for(const e of sfE.querySelectorAll(GLS+',[data-lsp="glass"]')){const q=e.getBoundingClientRect();if(q.width>3&&q.height>3)sub.push(Object.assign(loc(q),{el:e}))}
    const list=sub.concat(scr.filter(c=>c.w*c.h<g.w*g.h*.6),ALL,sfE===fx&&room.own?flats.filter(f=>f!==fx).map(f=>Object.assign(loc(f.getBoundingClientRect()),{el:f})):[]).filter(b=>sfE.contains(b.el)).map(b=>b.el.classList&&b.el.classList.contains('fm')&&b.el.closest('#mixWin')?Object.assign({},b,{x:b.x-2.5,y:b.y-2.5,w:b.w+5,h:b.h+5}):b);
    out.push('<i class="lspF"'+anc(g)+' style="left:'+px(g.x)+';top:'+px(g.y)+';width:'+px(g.w)+';height:'+px(g.h)+';border-radius:'+rad(sfE)+';clip-path:path(evenodd,\'M0 0H'+g.w.toFixed(1)+'V'+g.h.toFixed(1)+'H0Z'+lspHoles(g,list,0,0,g.w,g.h,new Set(),[])+'\')"></i>')}
   room.flat=out.slice(k0);room.flatDirty=false}}
  if(!out.length){if(lay&&lay.firstChild)lay.replaceChildren();return}
  if(!lay){lay=room.lay||document.createElement('div');lay.className='lspL';lay.setAttribute('aria-hidden','true');fx.appendChild(lay)}room.lay=lay;
  /* only what changed is touched: boxes that stay keep their element (and do not fade in again) */
  const fresh=[],sync=(par,list)=>{const want=new Set(list),have=new Set();for(const n of [...par.children]){if(want.has(n._k)&&!have.has(n._k))have.add(n._k);else n.remove()}
    let add='';const ks=[];for(const s of list)if(!have.has(s)){have.add(s);add+=s;ks.push(s)}
    if(add){const t=document.createElement('template');t.innerHTML=add;[...t.content.children].forEach((n,i)=>{n._k=ks[i];fresh.push(n);par.appendChild(n)})}};
  /* task LSP 31 (Ilja, 9 Dec 21:18: "it should be all one thing consolidated"): on the tracks the lights of one row (pools, edges, shadows, grain: all of them) sit together in
     one holder per row, so that while the tracks are pinched every kind of light moves and is cut with its row in the same way, by one style write per row */
  if(RW.length){const B=new Map();for(const s of out){const m=/ data-a="(-?\d+),/.exec(s),r=RW[rowAt(m?+m[1]:0)].el;let l=B.get(r);if(!l)B.set(r,l=[]);l.push(s)}
   const hv=new Map();for(const n of [...lay.children]){if(n._row&&n._row.isConnected&&B.has(n._row)&&!hv.has(n._row))hv.set(n._row,n);else n.remove()}
   for(const [el,list] of B){let c=hv.get(el);if(!c){c=document.createElement('i');c.className='lspW';c._row=el;lay.appendChild(c)}sync(c,list)}}
  else sync(lay,out);
  if(fresh.length){
   /* task PR3 (8 Dec, 0.914 trace): while zooming or scrolling every pass moved the lights, and each moved light counted as new and faded in
      again: 1,233 fade animations in 4 s, each one a layer made and thrown away (the "100 to 190 animations" of the reports). A light fades in
      only when the change stands alone: at most 24 new boxes and no other new boxes in this room in the last 0.4 s. UI.pr3Lf=false = always fade. */
   const nw=performance.now(),fade=(typeof UI!=='undefined'&&UI.pr3Lf===false)||(fresh.length<=24&&nw-(room.addT||0)>400);room.addT=nw;
   if(fade){for(const n of fresh)n.classList.add('lspN');setTimeout(()=>{for(const n of fresh)n.classList.remove('lspN')},260)}}}
 function lspDirty(){for(const r of ROOMS)r.flatDirty=true;lspSoon()}
 function lspPass(){if(document.body.classList.contains('fxmin')){tA=0;return}/* task PCU 11: no lights in Lightest */if(window.pcuGest&&pcuGest()){tA=(window.pcuFirst||requestAnimationFrame)(lspPass);return}/* task PCU 10 */tA=0;if(!fadT)lspFadTick();for(const r of ROOMS)if(r.hot||!r.el||!r.el.isConnected){r.hot=false;try{lspRoom(r);if(r.mx)lspMxScr(r)}catch(e){console.error('light engine (LSP)',e)}}}
 /* a change is taken up in the very next frame (a fader cap being dragged is followed at the screen's own rate), and once more when a short motion has ended */
 /* task LSP 8: only the room where something changed is worked through; a click, a key, a resize or a new look goes round all of them */
 function lspSoon(r){if(r&&r.sel&&!r.type)r.hot=r.late=true;else for(const q of ROOMS)q.hot=q.late=true;if(!tA)tA=(window.pcuFirst||requestAnimationFrame)(lspPass);clearTimeout(tB);tB=setTimeout(lspSoon2,520)}
 function lspSoon2(){for(const q of ROOMS)if(q.late){q.late=false;q.hot=true}if(!tA)tA=(window.pcuFirst||requestAnimationFrame)(lspPass)}
 /* task LSP 23 (Ilja, 8 Dec 21:38): resizing the tracks left the lights behind (ghosting): the room's new size was seen after layout, and its
    lights were placed one frame later, by then for rows that had moved again. Now a room that changed size is relit right here, after this
    frame's layout and before its paint, so the lights move in the same frame as the rows. No extra work: the same pass, only earlier; the
    other rooms still go in the next frame as before. */
 function lspRO(ents){const mxoR=window.MXO_HOOKS&&MXO_HOOKS.roMix&&MXO_HOOKS.roMix(ents,ROOMS);/* task MXO: the Mixer window (it floats) resized: only its own rooms are relit */if(mxoR){for(const q of mxoR){q.flatDirty=true;lspSoon(q)}}else{for(const q of ROOMS)q.flatDirty=true;lspSoon()}for(const en of ents){const r=ROOMS.find(q=>q.el===en.target);if(!r||!r.el.isConnected)continue;
   r.hot=false;try{lspRoom(r);if(r.mx)lspMxScr(r)}catch(e){console.error('light engine (LSP)',e)}}}
 const ro=new ResizeObserver(lspRO),own=n=>n&&n.nodeType===1&&(n.classList.contains('lspL')||!!(n.closest&&n.closest('.lspL'))),
  ctl=n=>n.nodeType===1&&!own(n)&&(n.tagName==='BUTTON'||n.classList.contains('dev')||n.classList.contains('kn')||n.classList.contains('slot')||!!(n.querySelector&&n.querySelector('button,.kn'))),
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
     if(m.type==='attributes'){/* 8 Dec (0.908 trace): a class written again with the same value (classList.add of a class that is there) is no change: it started a light pass 9 times a second with the Mixer open */if(m.attributeName==='class'&&m.oldValue===m.target.getAttribute('class'))continue;if(m.attributeName==='style'?cap(m.target):(m.target.tagName==='BUTTON'||m.target.matches('.dev,.hdr,.mx,.mxi .slot')||m.target===fx)){if(m.target.tagName!=='BUTTON'||m.attributeName==='hidden')r.flatDirty=true;lspSoon(r);return}}
     else{for(const n of m.addedNodes)if(ctl(n)){r.flatDirty=true;lspSoon(r);return}for(const n of m.removedNodes)if(ctl(n)){r.flatDirty=true;lspSoon(r);return}}}})
    .observe(fx,{subtree:true,childList:true,attributes:true,attributeOldValue:true,attributeFilter:['class','aria-pressed','hidden','style']})}
 /* task LSP 25 (Ilja, 9 Dec 02:23): while pinch-zooming, the view engine holds the header's layout and only moves each row (transform) and
    cuts it (clip-path) every frame (uvHdrPose, lane O); it moved the whole light layer by the list's tail offset, so the lights slid as one block.
    (lights move with the CSS translate property, which adds to their own transform; a light reaching into the cut part of its row is hidden) Now each
    light is given to the row it lies on when the pinch starts, and takes that row's move and cut in the same frame (a style write the engine
    makes is seen as a mutation, before paint). Nothing is measured per frame but the rows' two style strings; at rest the lights are relit. */
 const UVL={on:false,rows:null};
 function lspUvRows(lay){const rows=[];for(const c of lay.children)if(c._row)rows.push({el:c._row,c,t:c._row.offsetTop,h:c._row.offsetHeight,tr:null,cp:null});return rows}
 function lspUvTick(){const hd=document.getElementById('hdrin');if(!hd)return;const room=ROOMS.find(q=>q.el===hd),lay=room&&room.lay;const on=hd.classList.contains('uvz')&&!!lay&&lay.isConnected;
  if(!on){if(UVL.on){UVL.on=false;for(const r of UVL.rows||[]){r.c.style.translate='';r.c.style.clipPath=''}UVL.rows=null;if(room){room.flatDirty=true;room.hot=false;const go=()=>{try{lspRoom(room)}catch(e){console.error('light engine (LSP)',e)}};if(window.pcuFirst&&UI.pcuFirst!==false)window.pcuFirst(go);else go()}}return}
  /* the view engine moves every child of the header while it holds, this layer too (as 'the rest below the tracks'): the layer stays, its lights move */
  if(lay.style.transform)lay.style.transform='';
  if(!UVL.on){UVL.on=true;UVL.rows=lspUvRows(lay)}
  /* task LSP 31: one holder per row takes the row's own move and the row's own cut: every light of the row, whatever its kind, behaves as the row does */
  for(const r of UVL.rows){const tr=r.el.style.transform,cp=r.el.style.clipPath;if(tr===r.tr&&cp===r.cp)continue;r.tr=tr;r.cp=cp;
   const m=/translate3d\(\s*0(?:px)?\s*,\s*(-?[\d.]+)px/.exec(tr||''),dy=m?+m[1]:0,k=/inset\(\s*0(?:px)?\s+0(?:px)?\s+([\d.]+)px/.exec(cp||''),cut=k?+k[1]:0,bot=(r.t+r.h-cut).toFixed(1)+'px';
   r.c.style.translate=dy?'0 '+dy.toFixed(2)+'px':'';r.c.style.clipPath=cut>.5?'polygon(-9999px -9999px,9999px -9999px,9999px '+bot+',-9999px '+bot+')':''}}
 function lspStart(){
  /* a new look repaints the buttons: read their colours again; a click or a key may have lit something anywhere */
  new MutationObserver(()=>{epoch++;lspDirty()}).observe(document.documentElement,{attributes:true,attributeFilter:['class','style','data-theme']});
  new MutationObserver(()=>{epoch++;lspDirty()}).observe(document.body,{attributes:true,attributeFilter:['class','style','data-theme']});
  addEventListener('pointerup',lspSoon,{passive:true,capture:true});addEventListener('keyup',lspSoon,{passive:true,capture:true});
  try{lspSun()}catch(e){console.error('light engine (LSP), sun',e)}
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
 /* ===== task LSP MX (Ilja, 10 Dec 2026): the Mixer channels, part of the light engine. Each channel body is solid (only the gaps between
    channels stay glass) and carries more of the engine's grain; the effects box is a screen sunk into the channel and the level bars sit in a
    sunk well, both without grain. Inside the screen every instrument shines in its own colour and every switched-on effect's small LED shines a
    little, smaller light: the light lands on the screen's floor round the tile and on the screen's walls (brighter where they are near), never
    outside the screen. The walls of a level well catch the light of the level bars, in the bars' own colours, up to the level.
    Everything is drawn ahead: a screen's light is a list of gradients written once when its effects change (the engine's mixer pass); a well's
    wall light is the bars' own gradient covered above the level, so per frame only one number per bar changes, and only when it moves a step.
    UI.lspMx=false = the look before (read in the main block, passed here as window.LSP_MX_OFF). */
 const MXS={st:document.createElement('style'),g:'',gk:'',wr:false,off:false},FLC='#0a0b0f',WLC='#121318';
 {const S='html:not(.lspMxOff) body #mixWin#mixWin',FL='#0a0b0f',cov='linear-gradient(to top,transparent calc(50% - 4px),'+FL+' calc(50% + 5px))';
  MXS.st.id='lspMxCss';MXS.st.textContent=
   /* the channel bodies: solid, the glass shows only between them (the selected one and the master were solid already) */
   S+' .mx[data-id]:not(.sel):not(.master){background-color:rgb(23,25,29)!important}'+
   /* a little more of the engine's grain on the channels; the screens and the wells are holes in it (LSP_MAP) */
   S+' .lspL .lspF{opacity:.11}'+
   /* the lit grain round a lamp (Mute, Solo, arm ...) shows more on the channels' texture (Ilja: the lights react on the texture) */
   S+' .lspL .lspG>b{opacity:.55}'+
   /* the effects screen: a dark glass floor sunk into the channel; crisp shaded top wall, faint lit lip below. Its light: --lspMxP (floor, under the tiles) and --lspMxW (walls, over the shading) */
   S+' .mx .mxi{position:relative;border:1.5px solid transparent!important;padding:.5px!important;background:linear-gradient('+FLC+','+FLC+') border-box padding-box,linear-gradient('+WLC+','+WLC+')!important;border-radius:5px;'+
    'box-shadow:inset 0 1px 0 rgba(0,0,0,.8),inset 0 3px 4px -1px rgba(0,0,0,.6),inset 1px 0 1px -.5px rgba(0,0,0,.5),inset -1px 0 1px -.5px rgba(0,0,0,.5),inset 0 -1px 0 rgba(255,255,255,.035),0 1px 0 rgba(255,255,255,.075),0 -.5px 0 rgba(0,0,0,.5)!important}'+
   /* an effect's LED is a small lens now; its light is the screen's, not a halo round it (Ilja, LSP 5) */
   S+' .mx .mxi .slot .pw{box-shadow:inset 0 1px .5px rgba(255,255,255,.55),inset 0 -1px 1px rgba(0,0,0,.3)!important}'+
   /* the level well: a plain dark floor 2 px round the bars (no grain), a crisp dark top edge, a faint lit lip below */
   S+' .mxf .fm{background-color:'+FL+'!important;box-shadow:0 0 0 2px '+FL+',0 -2.5px 0 .5px rgba(0,0,0,.55),0 2.5px 0 .5px rgba(255,255,255,.07)!important}'+
   /* its side walls catch the bars' light in the bars' colours, up to the level, softly above it; the top wall is in shade. One small box per well
      (i.lspWw): the bars' own gradient on the two walls, dimmed, under a dark cover twice the well's height whose edge is moved to the level with
      background-position (a paint-only change of one box; nothing inherits it) */
   /* the Mixer window itself (Ilja, 10 Dec 07:22: no frost any more, texture instead): solid, with the same grain as the channels, faint */
   '.lspWw{display:none}';
  /* the wall rule holds the bars' gradient as written text, not a var(): a var() in it is parsed again at every restyle of the box, which is every level step */
  MXS.ww=g=>'html:not(.lspMxOff) body #mixWin#mixWin .mxf .fm>i.lspWw{display:block;position:absolute;left:-2px;right:-2px;top:-2px;bottom:-2px;border-radius:2.5px;pointer-events:none;z-index:0;'+
    'background:'+cov+' 0 0/2px 200% no-repeat,'+cov+' 100% 0/2px 200% no-repeat,linear-gradient(to right,rgba(10,11,15,.78),rgba(10,11,15,.3)) left top/2px 100% no-repeat,linear-gradient(to left,rgba(10,11,15,.78),rgba(10,11,15,.3)) right top/2px 100% no-repeat,'+
    g+' left 2px/2px calc(100% - 4px) no-repeat,'+g+' right 2px/2px calc(100% - 4px) no-repeat;'+
    'box-shadow:inset 0 1.5px 1px -.5px rgba(0,0,0,.75),inset 0 -1px 0 rgba(255,255,255,.05)}';
  /* 10 Dec 07:42 (Ilja): where the glass used to be (the window and the gaps between the channels), a glass texture; several to compare
     (LSP_HOOKS.mixTex('paper'|'leather'|'gloss'|'frost'|'hammered'|'reeded'|'sand'), kept in localStorage 'fortuanLspMxTex4'; paper is the default since 10 Dec 17:50). Each is a small tile drawn once by the browser; nothing moves. */
  const svg=(w,h,body)=>'url("data:image/svg+xml,'+encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" width="'+w+'" height="'+h+'">'+body+'</svg>')+'")',
   noise=(id,f,o,a,b,extra)=>'<filter id="'+id+'" x="0" y="0" width="100%" height="100%" color-interpolation-filters="sRGB"><feTurbulence type="fractalNoise" baseFrequency="'+f+'" numOctaves="'+o+'" stitchTiles="stitch"/>'+(extra||'')+'<feColorMatrix type="matrix" values="0 0 0 0 1 0 0 0 0 1 0 0 0 0 1 '+a+' 0 0 0 '+b+'"/></filter>',
   SH='linear-gradient(165deg,rgba(255,255,255,.045),rgba(255,255,255,0) 35%,rgba(255,255,255,0) 70%,rgba(255,255,255,.02))';
  /* 10 Dec 16:37 (Ilja: the gloss felt heavy; wants a leather-like matte surface lit from the top, CPU friendly): a pebbled leather tile drawn ONCE
     on a canvas at start (cells with soft domes and dark creases, shaded by a light from above) and kept as a plain PNG picture: no SVG
     filter, nothing computed while the Mixer runs. Over it a soft light falling from the top edge down, and a darker foot */
  MXS.leather=()=>{if(MXS.ltile)return MXS.ltile;const N=256,G=52,c=N/G,P=[];let sd=421;const rn=()=>(sd=(sd*16807)%2147483647)/2147483647;
   for(let j=0;j<G;j++)for(let i=0;i<G;i++)P.push([(i+.15+.7*rn())*c,(j+.15+.7*rn())*c,.75+.5*rn()]);
   const H=new Float32Array(N*N),CR=new Float32Array(N*N);
   for(let y=0;y<N;y++){const cy=Math.floor(y/c);for(let x=0;x<N;x++){const cx=Math.floor(x/c);let d1=1e9,d2=1e9,k=1;
    for(let dj=-1;dj<=1;dj++)for(let di=-1;di<=1;di++){const gi=(cx+di+G)%G,gj=(cy+dj+G)%G,q=P[gj*G+gi];let dx=q[0]+(cx+di-((cx+di+G)%G))*c-x,dy=q[1]+(cy+dj-((cy+dj+G)%G))*c-y;
     const d=Math.hypot(dx,dy);if(d<d1){d2=d1;d1=d;k=q[2]}else if(d<d2)d2=d}
    const e=Math.min(1,(d2-d1)/(c*.2)),cr=e*e*(3-2*e),dm=1-Math.min(1,d1/(c*.85));CR[y*N+x]=cr;H[y*N+x]=cr*(.55+.45*dm*k)+.04*Math.sin(x*1.7+y*2.3)*Math.sin(x*.9-y*1.3)}}
   const cv=document.createElement('canvas');cv.width=cv.height=N;const g=cv.getContext('2d'),im=g.createImageData(N,N),D=im.data;
   for(let y=0;y<N;y++)for(let x=0;x<N;x++){const i=y*N+x,up=H[((y-1+N)%N)*N+x],dn=H[((y+1)%N)*N+x],lf=H[y*N+(x-1+N)%N],rt=H[y*N+(x+1)%N];
    let v=(up-dn)*1.5+(lf-rt)*.35-(1-CR[i])*.32+(H[i]-.6)*.18;const o=i*4;
    if(v>0){D[o]=D[o+1]=D[o+2]=255;D[o+3]=Math.min(255,v*38)}else{D[o]=D[o+1]=D[o+2]=0;D[o+3]=Math.min(255,-v*55)}}
   g.putImageData(im,0,0);return MXS.ltile='url("'+cv.toDataURL('image/png')+'")'};
  /* 10 Dec 17:50 (Ilja): paper instead of leather, fine, fainter, the same light from the top; drawn ONCE on a canvas (fine pulp grain, soft
     clouds, short fibres), shaded by a light from above, kept as a PNG tile; no filter while the Mixer runs */
  MXS.paper=()=>{if(MXS.ptile)return MXS.ptile;const N=256;let sd=4210;const rn=()=>(sd=(sd*16807)%2147483647)/2147483647;
   const H=new Float32Array(N*N),W=i=>(i%N+N)%N;
   const vn=(g,a)=>{const V=[];for(let k=0;k<g*g;k++)V.push(rn());const c=N/g;for(let y=0;y<N;y++)for(let x=0;x<N;x++){const fx=x/c,fy=y/c,x0=Math.floor(fx),y0=Math.floor(fy),tx=fx-x0,ty=fy-y0,
     sx=tx*tx*(3-2*tx),sy=ty*ty*(3-2*ty),v=(gx,gy)=>V[(gy%g)*g+(gx%g)];H[y*N+x]+=a*((v(x0,y0)*(1-sx)+v(x0+1,y0)*sx)*(1-sy)+(v(x0,y0+1)*(1-sx)+v(x0+1,y0+1)*sx)*sy)}};
   vn(4,.4);vn(16,.3);vn(64,.35);vn(128,.25);
   const F=new Float32Array(N*N);for(let k=0;k<N*N;k++)F[k]=rn();
   for(let y=0;y<N;y++)for(let x=0;x<N;x++)H[y*N+x]+=.22*(F[y*N+x]+F[W(y+1)*N+x]+F[y*N+W(x+1)])/3;
   for(let k=0;k<260;k++){let x=rn()*N,y=rn()*N;const a=rn()*Math.PI*2,L=6+rn()*16,h=.25+rn()*.3;let cu=(rn()-.5)*.08,an=a;
    for(let j=0;j<L;j++){an+=cu;x+=Math.cos(an);y+=Math.sin(an);H[W(Math.round(y))*N+W(Math.round(x))]+=h}}
   const cv=document.createElement('canvas');cv.width=cv.height=N;const g=cv.getContext('2d'),im=g.createImageData(N,N),D=im.data;
   /* 10 Dec 18:04 (Ilja): more relief, as if lit by a very low light from the top: slopes facing up brighter, and a tiny shadow below
      every rise (a point is in shadow when something within 4 px above stands higher than the light's slope) */
   for(let y=0;y<N;y++)for(let x=0;x<N;x++){const i=y*N+x;let sh=0;for(let k=1;k<=4;k++){const d=H[W(y-k)*N+x]-H[i]-k*.035;if(d>sh)sh=d}
    const v=(H[W(y-1)*N+x]-H[W(y+1)*N+x])*1.3+(H[i]-1.1)*.1-sh*1.6,o=i*4;
    if(v>0){D[o]=D[o+1]=D[o+2]=255;D[o+3]=Math.min(255,v*62)}else{D[o]=D[o+1]=D[o+2]=0;D[o+3]=Math.min(255,-v*108)}}
   g.putImageData(im,0,0);return MXS.ptile='url("'+cv.toDataURL('image/png')+'")'};
  MXS.TEX={
   /* 18:04 (Ilja): darker round the grab handle (the tab and the window's top edge share one shade), lighter just below, darker again at the
      foot. The tile is anchored to the right edge (the tab sits flush right) and to the tab's bottom / the window's top, so the paper runs on */
   paper:()=>'linear-gradient(180deg,rgba(0,0,0,.09) 0,rgba(255,250,240,.075) 46px,rgba(255,250,240,.035) 22%,rgba(255,250,240,.01) 48%,rgba(255,250,240,0) 70%) 0 0/100% 100% no-repeat,'+
    'linear-gradient(0deg,rgba(0,0,0,.26),rgba(0,0,0,0) 38%) 0 0/100% 100% no-repeat,'+MXS.paper()+' right 0 top 0/115px 115px',

   leather:()=>'linear-gradient(180deg,rgba(255,250,240,.085),rgba(255,250,240,.035) 18%,rgba(255,250,240,.01) 45%,rgba(255,250,240,0) 70%) 0 0/100% 100% no-repeat,'+
    'radial-gradient(70% 38% at 50% 0,rgba(255,250,240,.05),rgba(255,250,240,0)) 0 0/100% 100% no-repeat,'+
    'linear-gradient(0deg,rgba(0,0,0,.26),rgba(0,0,0,0) 38%) 0 0/100% 100% no-repeat,'+MXS.leather()+' 0 0/128px 128px',
   /* 10 Dec 16:27 (Ilja: the frost "does not look like a glossy glass effect, it's full of dots"): glossy glass, no grain at all. A bright
      edge along the top, two soft diagonal reflections across the whole window, a very soft cloudiness (blurred, so no dots) and a darker foot */
   gloss:'linear-gradient(180deg,rgba(255,255,255,.075),rgba(255,255,255,.02) 6%,rgba(255,255,255,0) 22%) 0 0/100% 100% no-repeat,'+
    'linear-gradient(112deg,rgba(255,255,255,0) 18%,rgba(255,255,255,.045) 27%,rgba(255,255,255,.012) 33%,rgba(255,255,255,0) 40%,rgba(255,255,255,0) 58%,rgba(255,255,255,.03) 63%,rgba(255,255,255,0) 70%) 0 0/100% 100% no-repeat,'+
    svg(320,320,'<filter id="g" x="0" y="0" width="100%" height="100%" color-interpolation-filters="sRGB"><feTurbulence type="fractalNoise" baseFrequency=".008" numOctaves="2" stitchTiles="stitch"/><feGaussianBlur stdDeviation="10" edgeMode="wrap"/><feColorMatrix type="matrix" values="0 0 0 0 1 0 0 0 0 1 0 0 0 0 1 .32 0 0 0 -.12"/></filter><rect width="320" height="320" filter="url(#g)"/>')+' 0 0/320px 320px,'+
    'linear-gradient(0deg,rgba(0,0,0,.22),rgba(0,0,0,0) 35%) 0 0/100% 100% no-repeat',
   /* fine frosted glass: dense soft grain, a little lighter than the window */
   frost:SH+','+svg(160,160,noise('f',.9,2,.55,-.24)+'<rect width="160" height="160" filter="url(#f)"/>')+' 0 0/160px 160px',
   /* hammered glass: wide soft dents lit from the top left */
   hammered:SH+','+svg(220,220,'<filter id="h" x="0" y="0" width="100%" height="100%" color-interpolation-filters="sRGB"><feTurbulence type="fractalNoise" baseFrequency=".035" numOctaves="2" stitchTiles="stitch" result="n"/><feDiffuseLighting in="n" surfaceScale="5" lighting-color="#fff"><feDistantLight azimuth="225" elevation="48"/></feDiffuseLighting><feColorMatrix type="matrix" values="0 0 0 0 1 0 0 0 0 1 0 0 0 0 1 .5 0 0 0 -.33"/></filter><rect width="220" height="220" filter="url(#h)"/>')+' 0 0/220px 220px,'+svg(220,220,'<filter id="d" x="0" y="0" width="100%" height="100%" color-interpolation-filters="sRGB"><feTurbulence type="fractalNoise" baseFrequency=".035" numOctaves="2" stitchTiles="stitch" result="n"/><feDiffuseLighting in="n" surfaceScale="5" lighting-color="#fff"><feDistantLight azimuth="225" elevation="48"/></feDiffuseLighting><feColorMatrix type="matrix" values="0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 -.6 0 0 0 .3"/></filter><rect width="220" height="220" filter="url(#d)"/>')+' 0 0/220px 220px',
   /* reeded glass: fine vertical ribs, each with a lit and a shaded side */
   reeded:SH+',repeating-linear-gradient(90deg,rgba(255,255,255,.05) 0,rgba(255,255,255,.012) 1.6px,rgba(0,0,0,.16) 3.4px,rgba(255,255,255,.03) 4px),'+svg(128,128,noise('r',.8,1,.3,-.14)+'<rect width="128" height="128" filter="url(#r)"/>')+' 0 0/128px 128px',
   /* sandblasted glass: very fine grain with a few bright specks */
   sand:SH+','+svg(140,140,noise('s',1.6,1,1.2,-.62)+'<rect width="140" height="140" filter="url(#s)"/>')+' 0 0/140px 140px,'+svg(140,140,noise('t',2.4,1,3.2,-2.1)+'<rect width="140" height="140" filter="url(#t)"/>')+' 0 0/140px 140px'};
  MXS.tex=document.createElement('style');MXS.tex.id='lspMxTex';
  MXS.texSet=n=>{if(!MXS.TEX[n])n='paper';MXS.texN=n;const t=MXS.TEX[n];MXS.tex.textContent=S+'.pr3ng,'+S+'.pr3ng>.fwh{background:'+(typeof t==='function'?t():t)+',rgb(var(--gtr2))!important}'+(n==='leather'?S+'.pr3ng>.fwh{background:linear-gradient(180deg,rgba(255,250,240,.085),rgba(255,250,240,.035)),rgb(var(--gtr2))!important}':'')+(n==='paper'?S+'.pr3ng>.fwh{background:linear-gradient(rgba(0,0,0,.09),rgba(0,0,0,.09)),'+MXS.paper()+' right 0 bottom 0/115px 115px,rgb(var(--gtr2))!important}':'')+S+'.pr3ng>.fwh::before{background:radial-gradient(circle,rgba(255,255,255,.27) 1.1px,transparent 1.3px) 0 0/6px 5px,rgb(var(--gtr2))!important;opacity:1!important;box-shadow:0 0 0 4px rgb(var(--gtr2)),0 0 0 5px rgba(255,255,255,.05)}'};/* 10 Dec 17:09 (Ilja): the grab handle's dots got lost in the leather, so the tab stays plain; 17:50: paper reaches the tab too, the handle sits in a plain box */
  MXS.wst=document.createElement('style');MXS.wst.id='lspMxWw';MXS.wst.textContent=MXS.ww('linear-gradient(#2fc27c,#2fc27c)')}
 /* the level bars write their level (pr3Bar, PR3 block); the well's walls follow in steps of 1/25, only when they move: the cover's edge
    sits at the level (background-position y = level in %, on a cover twice the well's height) */
 const MXD=new Set();let mxQ=false;
 function lspMxFlush(){mxQ=false;for(const e of MXD){const t='0 '+Math.max(0,e._l)+'%,100% '+Math.max(0,e._r)+'%,left top,right top,left 2px,right 2px';if(e._t!==t){e._t=t;e.style.backgroundPosition=t}}MXD.clear()}
 function lspMxWrap(){if(MXS.wr||typeof pr3Bar!=='function')return;MXS.wr=true;const _b=pr3Bar;
  pr3Bar=function(u,c){const r=_b.apply(this,arguments);try{if(!MXS.off){const p=u.parentElement;if(p){let e=p._ww;if(!e||e.parentElement!==p){e=p._ww=document.createElement('i');e.className='lspWw';e.setAttribute('aria-hidden','true');e._l=e._r=-1;p.appendChild(e)}
    const v=Math.round(Math.max(0,Math.min(1,1-c/100))*25)*4;if(u._wl==null)u._wl=p.querySelector('u')===u;if(u._wl?e._l!==v:e._r!==v){if(u._wl)e._l=v;else e._r=v;
     /* both bars of a well usually move in the same frame: one write for the pair, after the meters' frame work */MXD.add(e);if(!mxQ){mxQ=true;queueMicrotask(lspMxFlush)}}}}}catch(e){}return r}}
 function lspMxFirst(s){/* the first layer of a background-image list */let d=0;for(let i=0;i<s.length;i++){const ch=s[i];if(ch==='(')d++;else if(ch===')')d--;else if(ch===','&&!d)return s.slice(0,i)}return s}
 /* how a lamp's light falls along a surface: the engine's law (lspS0): flat over the lamp, then with the cube of the distance */
 const mxF=(d,s)=>1/(1+Math.pow(Math.max(0,d)/s,3)),mxC=(c,a,wt)=>'color-mix(in srgb,'+(wt?'color-mix(in srgb,'+c+' '+(100-wt)+'%,#fff)':c)+' '+Math.max(0,Math.min(100,a*100)).toFixed(1)+'%,transparent)',
  mxSeg=(a0,a1,len,s,A,c,wt)=>{/* one wall: the lamp covers a0..a1 along it; stops in px along the wall's length */const T=[a0-s*3,a0-s*1.8,a0-s*1.1,a0-s*.6,a0-s*.25,a0,a1,a1+s*.25,a1+s*.6,a1+s*1.1,a1+s*1.8,a1+s*3],o=[];
   for(const t of T){if(t<-s||t>len+s)continue;const d=Math.max(0,a0-t,t-a1),v=A*mxF(d,s);o.push(mxC(c,v,wt)+' '+t.toFixed(1)+'px')}return o.length>1?o.join(','):''};
 function lspMxScr(r){const fx=r.el,w=document.getElementById('mixWin');if(!fx||!w||!fx.isConnected)return;if(!MXS.st.isConnected)document.head.appendChild(MXS.st);if(!MXS.wst.isConnected)document.head.appendChild(MXS.wst);{let n='paper';try{n=localStorage.getItem('fortuanLspMxTex4')||n}catch(e){}/* a new key: the frost some had picked by default is not kept */if(MXS.texN!==n)MXS.texSet(n);if(!MXS.tex.isConnected)document.head.appendChild(MXS.tex)}
  MXS.off=window.LSP_MX_OFF===true;/* set by the main block from UI.lspMx (UI is not reachable from here) */if(document.documentElement.classList.contains('lspMxOff')!==MXS.off)document.documentElement.classList.toggle('lspMxOff',MXS.off);if(MXS.off)return;lspMxWrap();
  /* the bars' own gradient, once per fader design */
  if(MXS.gk!==w.className){const u=w.querySelector('.mx:not(.master) .fm u');if(u){MXS.gk=w.className;const g=lspMxFirst(getComputedStyle(u).backgroundImage||'');if(/gradient/.test(g)&&g!==MXS.g){MXS.g=g;MXS.wst.textContent=MXS.ww(g)}}}
  if(window.MXO_HOOKS&&MXO_HOOKS.scrSame&&MXO_HOOKS.scrSame(r,fx,w))return;/* task MXO: effect lists unchanged */for(const m of fx.querySelectorAll('.mxi')){if(r.cull&&m.closest(r.cull))continue;const R=m.getBoundingClientRect();if(R.width<6||R.height<6){if(m._lk){m._lk='';m.style.removeProperty('background')}continue}
   const k=(m.offsetWidth&&R.width/m.offsetWidth)||1,W=R.width/k,H=R.height/k,L=[];
   for(const sl of m.children){const cl=sl.classList;if(!cl||!cl.contains('slot')||cl.contains('add')||cl.contains('off'))continue;const b=sl.getBoundingClientRect();if(b.width<2||b.bottom<=R.top+1||b.top>=R.bottom-1)continue;
    if(cl.contains('inst')){const c=getComputedStyle(sl).getPropertyValue('--c').trim();if(c)L.push({x:(b.left-R.left)/k,y:(b.top-R.top)/k,w:b.width/k,h:b.height/k,c,a:.9,s:15})}
    else{const p=sl.querySelector('.pw');if(!p)continue;const q=p.getBoundingClientRect();if(q.width<1)continue;const c=getComputedStyle(p).backgroundColor;if(!c||/^rgba?\(\s*0,\s*0,\s*0,\s*0\)/.test(c))continue;
     L.push({x:(q.left-R.left)/k,y:(q.top-R.top)/k,w:q.width/k,h:q.height/k,c,a:1,s:8,led:true})}}
   const key=W.toFixed(1)+'|'+H.toFixed(1)+'|'+L.map(l=>l.x.toFixed(1)+','+l.y.toFixed(1)+','+l.w.toFixed(1)+','+l.h.toFixed(1)+l.c).join(';');if(m._lk===key)continue;m._lk=key;
   /* 10 Dec 07:42 (Ilja): the wall light much dimmer (the green most), the green reaching the far wall too, very dimly, and following the
      round corners. The wall is now the screen's own 1.5 px border ring: each lamp's light on it is a radial gradient (clipped to the ring, which
      the browser rounds with the corners), the floor covers the inside; the light on the floor is clipped to the inside. One background, inline. */
   const P=[],Rg=[],bp=' border-box padding-box';
   for(const l of L){const cx=l.x+l.w/2,cy=l.y+l.h/2,A=l.a,s=l.s,led=l.led;
    /* the floor round the tile: light that lands, faint, a little wider than the lamp */
    {const rx=l.w/2+s*2.2,ry=l.h/2+s*1.6,c0=Math.min(.7,Math.max(l.w/2/rx,l.h/2/ry));let g='radial-gradient(ellipse '+rx.toFixed(1)+'px '+ry.toFixed(1)+'px at '+cx.toFixed(1)+'px '+cy.toFixed(1)+'px,'+mxC(l.c,A*.5)+' '+(c0*100).toFixed(1)+'%';
     for(const u of [.2,.4,.6,.8])g+=','+mxC(l.c,A*.5*mxF(u*3,1))+' '+((c0+(1-c0)*u)*100).toFixed(1)+'%';P.push(g+',transparent 100%)'+bp)}
    /* the walls (the ring): an LED reaches across the screen to the far wall, faintly; a tile lights the walls beside it */
    {const rx=led?Math.max(W-l.x,l.x+l.w)+4:l.w/2+s*3,ry=l.h/2+s*(led?2.6:2.4),hw=l.w/2,Aw=A*(led?.2:.36);let g='radial-gradient(ellipse '+rx.toFixed(1)+'px '+ry.toFixed(1)+'px at '+cx.toFixed(1)+'px '+cy.toFixed(1)+'px';
     for(const u of [0,.12,.25,.4,.55,.7,.85,1]){const d=Math.max(0,u*rx-hw),v=u>=1?0:Aw*mxF(d,led?s*1.6:s);g+=','+mxC(l.c,v,22)+' '+(u*100).toFixed(0)+'%'}Rg.push(g+')')}}
   const bg=P.concat(['linear-gradient('+FLC+','+FLC+')'+bp],Rg,['linear-gradient('+WLC+','+WLC+')']).join(',');
   if(L.length)m.style.setProperty('background',bg,'important');else m.style.removeProperty('background')}}
 window.LSP_HOOKS=Object.assign(window.LSP_HOOKS||{},{mixTex(n){try{localStorage.setItem('fortuanLspMxTex4',n)}catch(e){}MXS.texSet(n);if(!MXS.tex.isConnected)document.head.appendChild(MXS.tex);return MXS.texN}});
 if(document.readyState==='loading')document.addEventListener('DOMContentLoaded',lspStart);else lspStart()})();
