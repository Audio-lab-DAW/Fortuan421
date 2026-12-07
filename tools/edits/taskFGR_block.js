/* task FGR (7 Dec, the user): the glass fader caps refract what is behind them (meter bars, scale lines, the groove), like the floating
   glass does. Each design's cap gets backdrop-filter:url(#fgrN), an SVG feDisplacementMap fed by a lens map drawn once here on a small
   canvas (a dome: no bend in the middle, strong bend at the rim, like a real lens edge). Cost: one small filter per visible cap, done by
   the compositor; nothing runs per frame in JS. Designs: 6 Glass (round disc), 10 Neon (see-through capsule), 12 In the groove
   (hairline outline). An exception to GS2's rule (no backdrop-filter anywhere): only these caps, a few hundred pixels each. Browsers without SVG backdrop
   filters (Safari) show the cap without the bend. FGR_HOOKS.add(n,{w,h,r,b,s}) adds a design. */
/* FGR 2 (7 Dec 00:40, the user: "it should come from the top and the bottom ... the radius much smaller ... a tiny bit of blur", and
   less CPU): the bend is vertical only, in a thin rim band (b px) along the top and bottom edges, squeezing in what is just outside
   the edge like the rim of a glass slab; nothing bends sideways (that pulled the meters to the left). A 0.45 px blur under it.
   Cheaper: 3 filter steps (was 4), and off in Lite mode (body.lite). */
const FGR={D:{6:{w:22,h:22,r:11,b:7,s:16,bl:.38},10:{w:28,h:12,r:6,b:5,s:12,bl:.38},12:{w:28,h:14,r:4,b:6,s:14,bl:.38}}};
function fgrMap(w,h,r,b){const S=4,W=w*S,H=h*S,c=document.createElement('canvas');c.width=W;c.height=H;const g=c.getContext('2d'),im=g.createImageData(W,H),d=im.data,R=r*S,B=b*S,cx=W/2,cy=H/2;
  for(let y=0;y<H;y++)for(let x=0;x<W;x++){const px=x+.5-cx,py=y+.5-cy,qx=Math.abs(px)-(W/2-R),qy=Math.abs(py)-(H/2-R);
    /* signed distance to the rounded box; ny = the vertical part of its outward normal (1 on the flat top and bottom, 0 at the sides) */
    const ox=Math.max(qx,0),oy=Math.max(qy,0),ol=Math.hypot(ox,oy),sd=ol+Math.min(Math.max(qx,qy),0)-R;
    const ny=ol>0?oy/ol*Math.sign(py):(qy>=qx?Math.sign(py):0),t=clamp(1+sd/B,0,1),dy=ny*t*Math.sqrt(t);/* rim band only, steepest at the edge */
    const i=(y*W+x)*4;d[i]=128;d[i+1]=Math.round(128+dy*127);d[i+2]=128;d[i+3]=255}
  g.putImageData(im,0,0);return c.toDataURL()}
function fgrBuild(){let sv=document.getElementById('fgrSvg');if(!sv){sv=document.createElementNS('http://www.w3.org/2000/svg','svg');sv.id='fgrSvg';sv.setAttribute('aria-hidden','true');
  sv.setAttribute('width','0');sv.setAttribute('height','0');sv.style.cssText='position:absolute;width:0;height:0;overflow:hidden;pointer-events:none';document.body.appendChild(sv)}
  let h='';for(const n in FGR.D){const o=FGR.D[n];
    h+=`<filter id="fgr${n}" x="0" y="0" width="${o.w}" height="${o.h}" filterUnits="userSpaceOnUse" primitiveUnits="userSpaceOnUse" color-interpolation-filters="sRGB">`+
      `<feImage href="${fgrMap(o.w,o.h,o.r,o.b)}" x="0" y="0" width="${o.w}" height="${o.h}" preserveAspectRatio="none" result="m"/>`+
      `<feGaussianBlur in="SourceGraphic" stdDeviation="${o.bl||.3}" result="b"/>`+
      `<feDisplacementMap in="b" in2="m" scale="${o.s}" xChannelSelector="R" yChannelSelector="G"/></filter>`}
  sv.innerHTML=h}
function fgrCss(){let st=document.getElementById('fgrCss');if(!st){st=document.createElement('style');st.id='fgrCss';document.head.appendChild(st)}
  const T=n=>`html body:not(.lite) .fd${n}.fd${n} .mxf .fv i::after`;
  st.textContent=
  /* 6 Glass: the disc bends what is behind it at its top and bottom rim */
  `@supports (backdrop-filter:url(#a)){${T(6)}{-webkit-backdrop-filter:url(#fgr6) brightness(1.12)!important;backdrop-filter:url(#fgr6) brightness(1.12)!important}`+
  /* 10 Neon: the capsule is see-through tinted glass inside its neon rim */
  `${T(10)}{background:linear-gradient(rgba(255,255,255,.16),rgba(255,255,255,.02) 55%,rgba(255,255,255,.08))!important;-webkit-backdrop-filter:url(#fgr10) brightness(1.12)!important;backdrop-filter:url(#fgr10) brightness(1.12)!important;`+
    `box-shadow:0 0 0 1.5px var(--c),0 0 10px var(--c),inset 0 0 5px color-mix(in srgb,var(--c) 45%,transparent),inset 0 1px 0 rgba(255,255,255,.35)!important}`+
  /* 12 In the groove: a hairline outline, the inside bends the meters and the groove */
  `${T(12)}{background:linear-gradient(rgba(255,255,255,.12),rgba(255,255,255,0) 50%,rgba(255,255,255,.05))!important;-webkit-backdrop-filter:url(#fgr12) brightness(1.12)!important;backdrop-filter:url(#fgr12) brightness(1.12)!important}}`+
  /* the hairline outline (all browsers) */
  `html body .fd12.fd12 .mxf .fv i::after{box-shadow:inset 0 0 0 .5px #eef1f6,0 0 0 .5px rgba(0,0,0,.45),0 2px 6px rgba(0,0,0,.7)!important}`}
const FGR_HOOKS={add(n,o){FGR.D[n]=o;fgrBuild();fgrCss()}};
setTimeout(()=>{try{fgrBuild();fgrCss()}catch(e){console.error('AudioLab fader glass',e)}},60);
