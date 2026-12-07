/* task FGR (7 Dec, the user): the glass fader caps refract what is behind them (meter bars, scale lines, the groove), like the floating
   glass does. Each design's cap gets backdrop-filter:url(#fgrN), an SVG feDisplacementMap fed by a lens map drawn once here on a small
   canvas (a dome: no bend in the middle, strong bend at the rim, like a real lens edge). Cost: one small filter per visible cap, done by
   the compositor; nothing runs per frame in JS. Designs: 6 Glass (round disc), 10 Neon (see-through capsule), 12 In the groove
   (hairline outline). An exception to GS2's rule (no backdrop-filter anywhere): only these caps, a few hundred pixels each. Browsers without SVG backdrop
   filters (Safari) show the cap without the bend. FGR_HOOKS.add(n,{w,h,r,s,css}) adds a design. */
const FGR={D:{6:{w:22,h:22,r:11,s:13,mag:.35},10:{w:28,h:12,r:6,s:9,mag:.15},12:{w:28,h:14,r:4,s:10,mag:.2}}};
function fgrMap(w,h,r,mag){const S=2,W=w*S,H=h*S,c=document.createElement('canvas');c.width=W;c.height=H;const g=c.getContext('2d'),im=g.createImageData(W,H),d=im.data,R=r*S,b=Math.max(3*S,Math.min(W,H)/2),cx=W/2,cy=H/2;
  for(let y=0;y<H;y++)for(let x=0;x<W;x++){const px=x+.5-cx,py=y+.5-cy,qx=Math.abs(px)-(W/2-R),qy=Math.abs(py)-(H/2-R);
    /* signed distance to the rounded box and its outward normal */
    const ox=Math.max(qx,0),oy=Math.max(qy,0),ol=Math.hypot(ox,oy),sd=ol+Math.min(Math.max(qx,qy),0)-R;let nx,ny;
    if(ol>0){nx=ox/ol*Math.sign(px);ny=oy/ol*Math.sign(py)}else if(qx>qy){nx=Math.sign(px);ny=0}else{nx=0;ny=Math.sign(py)}
    const t=clamp(-sd/b,0,1),u=1-t,slope=u/Math.sqrt(Math.max(.04,1-u*u));/* dome edge: slope of a quarter circle, steep at the rim */
    const k=Math.min(1,slope*.55),lx=(px/(W/2)),ly=(py/(H/2));
    let dx=-nx*k-lx*mag,dy=-ny*k-ly*mag;const m=Math.hypot(dx,dy);if(m>1){dx/=m;dy/=m}
    const i=(y*W+x)*4;d[i]=128+dx*127;d[i+1]=128+dy*127;d[i+2]=128;d[i+3]=255}
  g.putImageData(im,0,0);return c.toDataURL()}
function fgrBuild(){let sv=document.getElementById('fgrSvg');if(!sv){sv=document.createElementNS('http://www.w3.org/2000/svg','svg');sv.id='fgrSvg';sv.setAttribute('aria-hidden','true');
  sv.setAttribute('width','0');sv.setAttribute('height','0');sv.style.cssText='position:absolute;width:0;height:0;overflow:hidden;pointer-events:none';document.body.appendChild(sv)}
  let h='';for(const n in FGR.D){const o=FGR.D[n];
    h+=`<filter id="fgr${n}" x="0" y="0" width="${o.w}" height="${o.h}" filterUnits="userSpaceOnUse" primitiveUnits="userSpaceOnUse" color-interpolation-filters="sRGB">`+
      `<feImage href="${fgrMap(o.w,o.h,o.r,o.mag)}" x="0" y="0" width="${o.w}" height="${o.h}" preserveAspectRatio="none" result="m"/>`+
      `<feGaussianBlur in="SourceGraphic" stdDeviation=".35" result="b"/>`+
      `<feDisplacementMap in="b" in2="m" scale="${o.s}" xChannelSelector="R" yChannelSelector="G" result="d"/>`+
      `<feColorMatrix in="d" type="saturate" values="1.6"/></filter>`}
  sv.innerHTML=h}
function fgrCss(){let st=document.getElementById('fgrCss');if(!st){st=document.createElement('style');st.id='fgrCss';document.head.appendChild(st)}
  const T=n=>`html body .fd${n}.fd${n} .mxf .fv i::after`;
  st.textContent=
  /* 6 Glass: the disc bends what is behind it, a touch brighter like glass catching light */
  `@supports (backdrop-filter:url(#a)){${T(6)}{-webkit-backdrop-filter:url(#fgr6) brightness(1.18)!important;backdrop-filter:url(#fgr6) brightness(1.18)!important}`+
  /* 10 Neon: the capsule is see-through tinted glass inside its neon rim */
  `${T(10)}{background:linear-gradient(rgba(255,255,255,.16),rgba(255,255,255,.02) 55%,rgba(255,255,255,.08))!important;-webkit-backdrop-filter:url(#fgr10) brightness(1.12)!important;backdrop-filter:url(#fgr10) brightness(1.12)!important;`+
    `box-shadow:0 0 0 1.5px var(--c),0 0 10px var(--c),inset 0 0 5px color-mix(in srgb,var(--c) 45%,transparent),inset 0 1px 0 rgba(255,255,255,.35)!important}`+
  /* 12 In the groove: a hairline outline, the inside bends the meters and the groove */
  `${T(12)}{background:linear-gradient(rgba(255,255,255,.12),rgba(255,255,255,0) 50%,rgba(255,255,255,.05))!important;-webkit-backdrop-filter:url(#fgr12) brightness(1.15)!important;backdrop-filter:url(#fgr12) brightness(1.15)!important}}`+
  /* the hairline outline (all browsers) */
  `${T(12)}{box-shadow:inset 0 0 0 .5px #eef1f6,0 0 0 .5px rgba(0,0,0,.45),0 2px 6px rgba(0,0,0,.7)!important}`}
const FGR_HOOKS={add(n,o){FGR.D[n]=o;fgrBuild();fgrCss()}};
setTimeout(()=>{try{fgrBuild();fgrCss()}catch(e){console.error('AudioLab fader glass',e)}},60);
