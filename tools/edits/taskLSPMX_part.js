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
  for(const m of fx.querySelectorAll('.mxi')){const R=m.getBoundingClientRect();if(R.width<6||R.height<6){if(m._lk){m._lk='';m.style.removeProperty('background')}continue}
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
