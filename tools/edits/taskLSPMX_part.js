 /* ===== task LSP MX (Ilja, 10 Dec 2026): the Mixer channels, part of the light engine. Each channel body is solid (only the gaps between
    channels stay glass) and carries more of the engine's grain; the effects box is a screen sunk into the channel and the level bars sit in a
    sunk well, both without grain. Inside the screen every instrument shines in its own colour and every switched-on effect's small LED shines a
    little, smaller light: the light lands on the screen's floor round the tile and on the screen's walls (brighter where they are near), never
    outside the screen. The walls of a level well catch the light of the level bars, in the bars' own colours, up to the level.
    Everything is drawn ahead: a screen's light is a list of gradients written once when its effects change (the engine's mixer pass); a well's
    wall light is the bars' own gradient covered above the level, so per frame only one number per bar changes, and only when it moves a step.
    UI.lspMx=false = the look before. */
 const MXS={st:document.createElement('style'),g:'',gk:'',wr:false,off:false};
 {const S='html:not(.lspMxOff) body #mixWin#mixWin',FL='#0a0b0f',cov='linear-gradient(to top,transparent calc(50% - 4px),'+FL+' calc(50% + 5px))';
  MXS.st.id='lspMxCss';MXS.st.textContent=
   /* the channel bodies: solid, the glass shows only between them (the selected one and the master were solid already) */
   S+' .mx[data-id]:not(.sel):not(.master){background-color:rgb(23,25,29)!important}'+
   /* a little more of the engine's grain on the channels; the screens and the wells are holes in it (LSP_MAP) */
   S+' .lspL .lspF{opacity:.11}'+
   /* the lit grain round a lamp (Mute, Solo, arm ...) shows more on the channels' texture (Ilja: the lights react on the texture) */
   S+' .lspL .lspG>b{opacity:.55}'+
   /* the effects screen: a dark glass floor sunk into the channel; crisp shaded top wall, faint lit lip below. Its light: --lspMxP (floor, under the tiles) and --lspMxW (walls, over the shading) */
   S+' .mx .mxi{position:relative;background-color:'+FL+'!important;background-image:var(--lspMxP,none)!important;border-radius:5px;'+
    'box-shadow:inset 0 1px 0 rgba(0,0,0,.8),inset 0 3px 4px -1px rgba(0,0,0,.6),inset 1px 0 1px -.5px rgba(0,0,0,.5),inset -1px 0 1px -.5px rgba(0,0,0,.5),inset 0 -1px 0 rgba(255,255,255,.035),0 1px 0 rgba(255,255,255,.075),0 -.5px 0 rgba(0,0,0,.5)!important}'+
   S+' .mx .mxi::after{content:"";position:absolute;inset:0;border-radius:inherit;pointer-events:none;background:var(--lspMxW,none)}'+
   /* an effect's LED is a small lens now; its light is the screen's, not a halo round it (Ilja, LSP 5) */
   S+' .mx .mxi .slot .pw{box-shadow:inset 0 1px .5px rgba(255,255,255,.55),inset 0 -1px 1px rgba(0,0,0,.3)!important}'+
   /* the level well: a plain dark floor 2 px round the bars (no grain), a crisp dark top edge, a faint lit lip below */
   S+' .mxf .fm{background-color:'+FL+'!important;box-shadow:0 0 0 2px '+FL+',0 -2.5px 0 .5px rgba(0,0,0,.55),0 2.5px 0 .5px rgba(255,255,255,.07)!important}'+
   /* its side walls catch the bars' light in the bars' colours, up to the level, softly above it; the top wall is in shade. One small box per well
      (i.lspWw): the bars' own gradient on the two walls, dimmed, under a dark cover twice the well's height whose edge is moved to the level with
      background-position (a paint-only change of one box; nothing inherits it) */
   /* the Mixer window itself (Ilja, 10 Dec 07:22: no frost any more, texture instead): solid, with the same grain as the channels, faint */
   S+'.pr3ng,'+S+'.pr3ng>.fwh{background:linear-gradient(rgba(var(--gtr2),.9),rgba(var(--gtr2),.9)),'+flat+' 0 0/128px 128px,rgb(var(--gtr2))!important}'+
   '.lspWw{display:none}';
  /* the wall rule holds the bars' gradient as written text, not a var(): a var() in it is parsed again at every restyle of the box, which is every level step */
  MXS.ww=g=>'html:not(.lspMxOff) body #mixWin#mixWin .mxf .fm>i.lspWw{display:block;position:absolute;left:-2px;right:-2px;top:-2px;bottom:-2px;border-radius:2.5px;pointer-events:none;z-index:0;'+
    'background:'+cov+' 0 0/2px 200% no-repeat,'+cov+' 100% 0/2px 200% no-repeat,linear-gradient(to right,rgba(10,11,15,.78),rgba(10,11,15,.3)) left top/2px 100% no-repeat,linear-gradient(to left,rgba(10,11,15,.78),rgba(10,11,15,.3)) right top/2px 100% no-repeat,'+
    g+' left 2px/2px calc(100% - 4px) no-repeat,'+g+' right 2px/2px calc(100% - 4px) no-repeat;'+
    'box-shadow:inset 0 1.5px 1px -.5px rgba(0,0,0,.75),inset 0 -1px 0 rgba(255,255,255,.05)}';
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
 function lspMxScr(r){const fx=r.el,w=document.getElementById('mixWin');if(!fx||!w||!fx.isConnected)return;if(!MXS.st.isConnected)document.head.appendChild(MXS.st);if(!MXS.wst.isConnected)document.head.appendChild(MXS.wst);
  MXS.off=typeof UI!=='undefined'&&UI.lspMx===false;if(document.documentElement.classList.contains('lspMxOff')!==MXS.off)document.documentElement.classList.toggle('lspMxOff',MXS.off);if(MXS.off)return;lspMxWrap();
  /* the bars' own gradient, once per fader design */
  if(MXS.gk!==w.className){const u=w.querySelector('.mx:not(.master) .fm u');if(u){MXS.gk=w.className;const g=lspMxFirst(getComputedStyle(u).backgroundImage||'');if(/gradient/.test(g)&&g!==MXS.g){MXS.g=g;MXS.wst.textContent=MXS.ww(g)}}}
  for(const m of fx.querySelectorAll('.mxi')){const R=m.getBoundingClientRect();if(R.width<6||R.height<6){if(m._lk){m._lk='';m.style.removeProperty('--lspMxP');m.style.removeProperty('--lspMxW')}continue}
   const k=(m.offsetWidth&&R.width/m.offsetWidth)||1,W=R.width/k,H=R.height/k,L=[];
   for(const sl of m.children){const cl=sl.classList;if(!cl||!cl.contains('slot')||cl.contains('add')||cl.contains('off'))continue;const b=sl.getBoundingClientRect();if(b.width<2||b.bottom<=R.top+1||b.top>=R.bottom-1)continue;
    if(cl.contains('inst')){const c=getComputedStyle(sl).getPropertyValue('--c').trim();if(c)L.push({x:(b.left-R.left)/k,y:(b.top-R.top)/k,w:b.width/k,h:b.height/k,c,a:.9,s:15})}
    else{const p=sl.querySelector('.pw');if(!p)continue;const q=p.getBoundingClientRect();if(q.width<1)continue;const c=getComputedStyle(p).backgroundColor;if(!c||/^rgba?\(\s*0,\s*0,\s*0,\s*0\)/.test(c))continue;
     L.push({x:(q.left-R.left)/k,y:(q.top-R.top)/k,w:q.width/k,h:q.height/k,c,a:1,s:8})}}
   const key=W.toFixed(1)+'|'+H.toFixed(1)+'|'+L.map(l=>l.x.toFixed(1)+','+l.y.toFixed(1)+','+l.w.toFixed(1)+','+l.h.toFixed(1)+l.c).join(';');if(m._lk===key)continue;m._lk=key;
   const P=[],Wl=[],ww='1.5px';
   for(const l of L){const cx=l.x+l.w/2,cy=l.y+l.h/2,A=l.a,s=l.s;
    /* the floor round the tile: light that lands, faint, a little wider than the lamp */
    const rx=l.w/2+s*2.2,ry=l.h/2+s*1.6,c0=Math.min(.7,Math.max(l.w/2/rx,l.h/2/ry));let g='radial-gradient(ellipse '+rx.toFixed(1)+'px '+ry.toFixed(1)+'px at '+cx.toFixed(1)+'px '+cy.toFixed(1)+'px,'+mxC(l.c,A*.55)+' '+(c0*100).toFixed(1)+'%';
    for(const u of [.2,.4,.6,.8])g+=','+mxC(l.c,A*.55*mxF(u*3,1))+' '+((c0+(1-c0)*u)*100).toFixed(1)+'%';P.push(g+',transparent 100%)');
    /* the four walls, each as near as it is (a wall the lamp touches is lit fully along the lamp) */
    const wl=[['left',l.x,'v'],['right',W-(l.x+l.w),'v'],['top',l.y,'h'],['bottom',H-(l.y+l.h),'h']];
    for(const [sd,dist,dir] of wl){const Aw=A*1.15*mxF(dist,s);if(Aw<.03)continue;
     const st=dir==='v'?mxSeg(l.y,l.y+l.h,H,s,Aw,l.c,22):mxSeg(l.x,l.x+l.w,W,s,Aw,l.c,22);if(!st)continue;
     Wl.push('linear-gradient('+(dir==='v'?'to bottom':'to right')+','+st+') '+(dir==='v'?sd+' top/'+ww+' 100%':'left '+sd+'/100% '+ww)+' no-repeat')}}
   m.style.setProperty('--lspMxP',P.length?P.join(','):'none');m.style.setProperty('--lspMxW',Wl.length?Wl.join(','):'none')}}
