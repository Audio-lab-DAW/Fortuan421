/* ===== task TXR (Ilja, 16 Dec 2026): the original grain, 10 % bigger with darker darks; devices textured only on their bodies; Mixer background black =====
   Ilja 05:02: "keep the original texture, make it like 10% bigger, and make the darker parts darker ... I do not want texture in between of the
   devices, only behind the devices itself, not over the headers ... It's just like background for devices. And the same for background for the
   mixer. It's just going to be black, basically."
   - Mixer channels: the light engine's own grain (same noise), tile 154 -> 170 px, its dark half stronger (flat and lit grain).
   - Mixer window (between the channels and round them): the paper stays, on a near-black base (05:03), tile 10 % bigger.
   - Devices: no grain between the devices or over their title strips (the light engine's flat grain in #fxin is hidden); the same grain as the
     Mixer channels is the background of each device body (.devb, the Modulators list, the track strip body).
   All of it is CSS with SVG tiles the browser draws once; nothing runs per frame. TXR_HOOKS.on(false) = the look before (kept in localStorage 'fortuanTxrOff'). */
(function(){
 const T=154*1.1|0/* 169 px */,TS=T+'px '+T+'px',
  svg=b=>'url("data:image/svg+xml,'+encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" width="128" height="128"><filter id="f" x="0" y="0" width="100%" height="100%" color-interpolation-filters="sRGB">'+
   '<feTurbulence type="fractalNoise" baseFrequency="2.1 2.7" numOctaves="2" seed="11" stitchTiles="stitch" result="n"/>'+b+'</filter><rect width="100%" height="100%" filter="url(#f)"/></svg>')+'")',
  /* the light engine's flat grain: white where the noise is high, black where it is low; w / k scale the white / black halves, s the whole */
  flat=(w,k,s)=>svg('<feColorMatrix in="n" type="matrix" values="0 0 0 0 1 0 0 0 0 1 0 0 0 0 1 '+(3*w)+' 0 0 0 '+(-1.5*w)+'" result="a"/><feColorMatrix in="n" type="matrix" values="0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 '+(-3.8*k)+' 0 0 0 '+(1.95*k)+'" result="b"/>'+
   '<feMerge result="m"><feMergeNode in="a"/><feMergeNode in="b"/></feMerge><feComponentTransfer in="m"><feFuncA type="linear" slope="'+s+'"/></feComponentTransfer>'),
  /* the lit grain from one light direction (same as the engine's tile(az)), its shaded half k times stronger */
  lit=(az,k)=>svg('<feDiffuseLighting in="n" surfaceScale=".8" diffuseConstant="1" lighting-color="#fff" result="l"><feDistantLight azimuth="'+az+'" elevation="30"/></feDiffuseLighting>'+
   '<feColorMatrix in="l" type="matrix" values="0 0 0 0 1 0 0 0 0 1 0 0 0 0 1 1.5 0 0 0 -.75" result="a"/><feColorMatrix in="l" type="matrix" values="0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 '+(-2.5*k)+' 0 0 0 '+(1.25*k)+'" result="b"/>'+
   '<feMerge><feMergeNode in="a"/><feMergeNode in="b"/></feMerge>');
 const S='html:not(.lspMxOff) body #mixWin#mixWin#mixWin',F='html body #fxin#fxin',BLK='6,7,9',
  /* the Mixer showed the grain at opacity .11; now .16 with the white kept where it was (x .69) and the black about twice as deep */
  GF=flat(.69,1.5,1),GD=flat(.69,1.5,.16);
 let css=S+' .lspL .lspF{background-image:'+GF+'!important;background-size:'+TS+'!important;opacity:.16!important}';
 [0,90,180,270].forEach((az,i)=>{const u=lit(az,1.5);css+=S+' .lspL .lspG>b:nth-child('+(i+1)+'),'+F+' .lspL .lspG>b:nth-child('+(i+1)+'){background-image:'+u+'!important;background-size:'+TS+'!important}'});
 /* the Mixer window (Ilja 05:03: keep the paper, the dark parts very dark): the paper and its top light stay, on a near-black base, tile 10 % bigger.
    Only the colour and size longhands are set, so the paper layers of the light engine's sheet (#lspMxTex) are kept as they are */
 css+=S+' .pr3ng,'+S+' .pr3ng>.fwh{background-color:rgb('+BLK+')!important}'+
  S+' .pr3ng{background-size:100% 100%,100% 100%,127px 127px!important}'+S+' .pr3ng>.fwh{background-size:100% 100%,127px 127px!important}'+
  S+' .pr3ng>.fwh::before{background:radial-gradient(circle,rgba(255,255,255,.27) 1.1px,transparent 1.3px) 0 0/6px 5px,rgb('+BLK+')!important;box-shadow:0 0 0 4px rgb('+BLK+'),0 0 0 5px rgba(255,255,255,.05)!important}';
 /* devices: no flat grain anywhere in the device row (between devices, title strips); the grain is the body's own background instead */
 css+=F+' .lspL .lspF{display:none!important}'+
  F+' .dev>.devb,'+F+' .dev>.mlist,'+F+' .dev>.tdb2{background-image:'+GD+'!important;background-size:'+TS+'!important}';
 const st=document.createElement('style');st.id='txrTex';st.textContent=css;
 let off=false;try{off=localStorage.getItem('fortuanTxrOff')==='1'}catch(e){}
 const put=()=>{if(!off)document.head.appendChild(st)/* after the light engine's sheets */};
 window.TXR_HOOKS={on(v){off=!v;try{localStorage.setItem('fortuanTxrOff',off?'1':'0')}catch(e){}if(off)st.remove();else put();return !off},css:()=>css.length};
 if(document.readyState==='loading')document.addEventListener('DOMContentLoaded',put);else put();
})();
/* ===== end of task TXR ===== */
