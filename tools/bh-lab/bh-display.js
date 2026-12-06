/* ===== task BH3: the Black Hole display (look A, the lensed disk seen almost edge-on). docs/black-hole-display.md =====
   One name is added to the page: bhDisplay. Everything else lives inside it.
     k = bhDisplay(canvas, report, set, nowMs)
   canvas  a canvas of its own for this display (visible, or an OffscreenCanvas that the caller copies when k is not 0). Its
           pixels must stay as this function left them: it only repaints the part that changed.
   report  the engine's 56 numbers (array or Float32Array; null = the resting picture): 0..23 band levels dB (lows first),
           24..47 band radii r' 0..1 (1 = in orbit), 48 attack flash 0..1, 49 spin phase 0..1, 50 orbit phase 0..1,
           51 orbit level dB, 52 Hawking level dB, 53 freeze 0..1, 54 redshift now in semitones, 55 triggers counted.
   set     w, h (size in points), dpr (device pixels per point); mass, hor, hlabel, shift, bend, blue, sdir, dopp, orbits, pgap,
           pfade, pol (the device's own values); lod 0 full, 1 cheap; tok {bg, ink, mut, unit, red, blue, hole, grid} (colours:
           '#rrggbb', 'rgb()' or [r,g,b]) or theme 'dark' / 'light'; font; incl (view angle, 0 or missing = chosen by the box);
           lin 1 when numbers 51 and 52 are already 0..1; css 1 to also set the canvas's style size.
   returns 0 nothing drawn (same report, nothing moving), 1 drawn, 2 drawn and wants a call next frame even without a new report.
   Also: bhDisplay.stat(canvas), bhDisplay.forget(canvas), bhDisplay.repaint(canvas), bhDisplay.rest, bhDisplay.phys.
   Made by tools/bh-lab/make_dropin.js from tools/bh-lab/display.html: change it there, then run the script again. ===== */
const bhDisplay=(()=>{'use strict';
const BH_BC=Math.sqrt(27),BH_NA=257,BH_NRAY=380,BH_NR=112,BH_NP=128,BH_RMIN=2.0005,BH_RMAX=220,BH_NB=24;
const bhRayB=new Float64Array(BH_NRAY),bhRayU=new Float32Array(BH_NRAY*BH_NA);
function bhRays(){
  let n=0;const lo=100,hi=BH_NRAY-lo;
  for(let i=0;i<lo;i++)bhRayB[n++]=BH_BC-Math.pow(10,-5+5.69*(1-i/(lo-1)));      /* 0.3 .. b_c, dense at b_c */
  for(let i=0;i<hi;i++)bhRayB[n++]=BH_BC+Math.pow(10,-5+7.4*i/(hi-1));           /* b_c .. about 250, dense at b_c */
  const sub=4,h=2*Math.PI/(BH_NA-1)/sub;
  for(let j=0;j<BH_NRAY;j++){
    let u=0,v=1/bhRayB[j],st=0;const o=j*BH_NA;bhRayU[o]=0;
    for(let a=1;a<BH_NA;a++){
      if(st===0){
        for(let s=0;s<sub;s++){                                                     /* RK4 on (u, v) */
          const k1u=v,k1v=-u+3*u*u,u2=u+.5*h*k1u,v2=v+.5*h*k1v,k2u=v2,k2v=-u2+3*u2*u2,
                u3=u+.5*h*k2u,v3=v+.5*h*k2v,k3u=v3,k3v=-u3+3*u3*u3,u4=u+h*k3u,v4=v+h*k3v,k4u=v4,k4v=-u4+3*u4*u4;
          u+=h*(k1u+2*k2u+2*k3u+k4u)/6;v+=h*(k1v+2*k2v+2*k3v+k4v)/6;
        }
        bhRayU[o+a]=u;if(u<0)st=1;else if(u>.5)st=2;                                /* left for good, or crossed the horizon */
      }else bhRayU[o+a]=st===1?-1:1;
    }
  }
}
/* impact parameter of the ray that reaches radius r after sweeping gamma (0 .. 2 pi) */
function bhB(r,gamma){
  const t=1/r,x=gamma/(2*Math.PI)*(BH_NA-1),a0=Math.min(BH_NA-2,x|0),fa=x-a0;
  let lo=0,hi=BH_NRAY-1;
  const g=j=>{const o=j*BH_NA+a0;return bhRayU[o]+(bhRayU[o+1]-bhRayU[o])*fa};
  if(g(lo)<t)return bhRayB[0];if(g(hi)>=t)return bhRayB[hi];
  while(hi-lo>1){const m=(lo+hi)>>1;if(g(m)>=t)lo=m;else hi=m}
  const gl=g(lo),gh=g(hi);return bhRayB[lo]+(bhRayB[hi]-bhRayB[lo])*(gl-t)/(gl-gh||1);
}
/* The image table for a view tilted inc (radians, from the disk's axis; 90 degrees = edge-on).
   Disk in the x,y plane, viewer along (sin inc, 0, cos inc). A point of the disk at radius r and azimuth phi
   (phi = 0 is the near side) lies at angle gamma from the line of sight, cos(gamma) = sin(inc) cos(phi), and is seen
   in the direction (sin phi, -cos inc cos phi) from the centre, at distance b(r, gamma): the direct image.
   The second image (light that left the underside and passed behind the hole) is at -b(r, 2 pi - gamma). */
function bhTable(inc,T1,T2){
  const si=Math.sin(inc),ci=Math.cos(inc),lr=Math.log(BH_RMAX/BH_RMIN);
  for(let m=0;m<BH_NR;m++){const r=BH_RMIN*Math.exp(lr*m/(BH_NR-1));
    for(let n=0;n<BH_NP;n++){const ph=bhPhi(n/BH_NP),cg=si*Math.cos(ph),gam=Math.acos(Math.max(-1,Math.min(1,cg)));
      let dx=Math.sin(ph),dy=-ci*Math.cos(ph);const dn=Math.hypot(dx,dy)||1;dx/=dn;dy/=dn;
      const o=(m*BH_NP+n)*2,b1=bhB(r,gam);
      T1[o]=b1*dx;T1[o+1]=-b1*dy;                                                   /* canvas y points down */
      /* the second image has its own samples, dense on the near side (phi = 0): that part is stretched round the top of the shadow */
      const p2=2*Math.PI*n/BH_NP-.85*Math.sin(2*Math.PI*n/BH_NP),g2=Math.acos(Math.max(-1,Math.min(1,si*Math.cos(p2))));
      let ex=Math.sin(p2),ey=-ci*Math.cos(p2);const en=Math.hypot(ex,ey)||1,b2=bhB(r,2*Math.PI-g2);ex/=en;ey/=en;
      T2[o]=-b2*ex;T2[o+1]=b2*ey;}}
}
/* the table's azimuth samples are not evenly spaced: the far side (phi = pi), which lensing stretches most, gets 12 times the density of the near side.
   bhPhi(t) is the azimuth of sample t (0..1); BH_TINV is its inverse as a small table (azimuth in 1/256 turns to t). */
function bhPhi(t){return 2*Math.PI*t+.85*Math.sin(2*Math.PI*t)}
const BH_TINV=new Float32Array(258);(function(){for(let i=0;i<=257;i++){const ph=2*Math.PI*i/256;let lo=0,hi=1.01;for(let k=0;k<30;k++){const m=(lo+hi)/2;if(bhPhi(m)<ph)lo=m;else hi=m}BH_TINV[i]=(lo+hi)/2}})();
const bhRow=r=>(BH_NR-1)*Math.log(Math.max(BH_RMIN,Math.min(BH_RMAX,r))/BH_RMIN)/Math.log(BH_RMAX/BH_RMIN);
const BH_THEMES={
  dark:{bg:'#07080c',ink:[236,236,241],mut:[159,159,171],unit:[232,162,85],red:[255,84,72],blue:[92,150,255],hole:'#000000',grid:[236,236,241]},
  light:{bg:'#FAF6EE',ink:[27,35,64],mut:[87,92,114],unit:[154,107,0],red:[196,48,43],blue:[42,98,240],hole:'#1B2340',grid:[27,35,64]}};
const BH_NC=16,BH_FONT='ui-monospace,Menlo,Consolas,monospace';
const rgb=(c,a)=>a===undefined?'rgb('+c[0]+','+c[1]+','+c[2]+')':'rgba('+c[0]+','+c[1]+','+c[2]+','+a+')';
const mix=(a,b,t)=>[Math.round(a[0]+(b[0]-a[0])*t),Math.round(a[1]+(b[1]-a[1])*t),Math.round(a[2]+(b[2]-a[2])*t)];
function bhRgb(c){                                                                     /* '#rgb', '#rrggbb', 'rgb(r,g,b)' or [r,g,b] to [r,g,b] */
  if(typeof c!=='string')return c;
  if(c[0]==='#')return c.length<7?[parseInt(c[1]+c[1],16),parseInt(c[2]+c[2],16),parseInt(c[3]+c[3],16)]:[parseInt(c.slice(1,3),16),parseInt(c.slice(3,5),16),parseInt(c.slice(5,7),16)];
  const m=c.match(/[\d.]+/g)||[0,0,0];return[+m[0],+m[1],+m[2]];
}
const BH_INCL=a=>a>2.2?Math.min(84,Math.round(80+(a-2.2)*BH_FLAT)):80,BH_FLAT=10;   /* the view angle for a box of aspect a */
const bhLv=d=>{const x=(d+60)/54;return x<0?0:x>1?1:x};                                 /* a level in dB as 0..1 (-60 dB and under: 0; -6 dB and over: 1) */
const BH_2ND=[17,20,23],BH_WIND=2.5,BH_KEEP=.3;                                         /* lanes that show their second image; turns a tracer winds while falling; allowed bend of a lane line in pixels */
function bhaMake(cv){
  return{cv,g:cv.getContext('2d',{alpha:false}),still:document.createElement('canvas'),veil:document.createElement('canvas'),sg:null,vg:null,
    T1:new Float32Array(BH_NR*BH_NP*2),T2:new Float32Array(BH_NR*BH_NP*2),inc:-1,key:'',
    last:new Float32Array(56).fill(NaN),prr:new Float32Array(BH_NB),home:new Float32Array(BH_NB),homeRow:new Float32Array(BH_NB),
    idx:new Uint8Array(BH_NB*BH_NP),cnt:new Uint8Array(BH_NB),bb:new Float32Array(BH_NB*4),
    tx:new Float32Array(BH_NB),ty:new Float32Array(BH_NB),ta:new Float32Array(BH_NB),hp:new Array(BH_NB),hp2:new Array(BH_NB),
    col:new Array(BH_NC),c:null,W:0,H:0,w:0,h:0,dpr:1,u:1,s:1,cx:0,cy:0,rsh:0,coreR:0,hawkR:0,qx:0,qy:0,
    px0:0,py0:0,px1:0,py1:0,by0:0,by1:0,vy0:0,vy1:0,hasVeil:false,
    on:new Float64Array(4).fill(-1e9),onI:0,echoEnd:-1e9,anim:false,hawkT:0,lastT:0,
    txtSw:-1,txtRs:1e9,txtAt:-1e9,txtDue:false,cl:new Float32Array(4),cr:new Float32Array(4),fV:'',fL:'',fs:9,
    txtOnly:false,pSw:0,pRs:0,q:new Float32Array(BH_NB),la:new Float32Array(BH_NB),lf:new Float32Array(BH_NB),inv:false,holeP:null,incD:80,
    draws:0,skips:0,lod:0};
}
/* adds the lane at table row f (may be fractional) to the current path; k >= 0: use lane k's kept points, k < 0: every (-k)th point */
function bhaPath(g,S,T,f,k){
  const m=Math.min(BH_NR-2,f|0),fr=f-m,o0=m*BH_NP*2,o1=o0+BH_NP*2,s=S.s,cx=S.cx,cy=S.cy;
  if(k>=0){const ix=S.idx,b=k*BH_NP,n=S.cnt[k];let i=ix[b]*2;
    g.moveTo(cx+(T[o0+i]+(T[o1+i]-T[o0+i])*fr)*s,cy+(T[o0+i+1]+(T[o1+i+1]-T[o0+i+1])*fr)*s);
    for(let j=1;j<n;j++){i=ix[b+j]*2;g.lineTo(cx+(T[o0+i]+(T[o1+i]-T[o0+i])*fr)*s,cy+(T[o0+i+1]+(T[o1+i+1]-T[o0+i+1])*fr)*s)}
  }else{const st=-k;g.moveTo(cx+(T[o0]+(T[o1]-T[o0])*fr)*s,cy+(T[o0+1]+(T[o1+1]-T[o0+1])*fr)*s);
    for(let n=st;n<BH_NP;n+=st){const i=n*2;g.lineTo(cx+(T[o0+i]+(T[o1+i]-T[o0+i])*fr)*s,cy+(T[o0+i+1]+(T[o1+i+1]-T[o0+i+1])*fr)*s)}}
  g.closePath();
}
function bhaPoint(S,T,f,phi){                                                          /* where the point (row f, azimuth phi in turns) is seen: S.qx, S.qy */
  const m=Math.min(BH_NR-2,f|0),fr=f-m,q=(phi-Math.floor(phi))*256,qi=q|0,x=(BH_TINV[qi]+(BH_TINV[qi+1]-BH_TINV[qi])*(q-qi))*BH_NP,n0=Math.min(BH_NP-1,x|0),fn=x-n0,n1=(n0+1)%BH_NP,o0=(m*BH_NP)*2,o1=o0+BH_NP*2;
  const ax=T[o0+n0*2]+(T[o0+n1*2]-T[o0+n0*2])*fn,ay=T[o0+n0*2+1]+(T[o0+n1*2+1]-T[o0+n0*2+1])*fn,
        bx=T[o1+n0*2]+(T[o1+n1*2]-T[o1+n0*2])*fn,by=T[o1+n0*2+1]+(T[o1+n1*2+1]-T[o1+n0*2+1])*fn;
  S.qx=S.cx+(ax+(bx-ax)*fr)*S.s;S.qy=S.cy+(ay+(by-ay)*fr)*S.s;
}
/* label in muted capitals, value in ink, unit in amber; x is the left edge, or the right edge when right is true */
function bhaText(g,S,x,y,label,val,unit,right){
  const c=S.c;g.textBaseline='alphabetic';g.textAlign='left';
  g.font=S.fL;const lw=g.measureText(label+' ').width,uw=unit?g.measureText(' '+unit).width:0;
  g.font=S.fV;const vw=g.measureText(val).width;let x0=right?x-lw-vw-uw:x;
  g.font=S.fL;g.fillStyle=c.mutS;g.fillText(label,x0,y);x0+=lw;
  g.font=S.fV;g.fillStyle=c.inkS;g.fillText(val,x0,y);x0+=vw;
  if(unit){g.font=S.fL;g.fillStyle=c.unitS;g.fillText(' '+unit,x0,y)}
}
/* settings read: theme 'dark' 'light' or tok {bg,ink,mut,unit,red,blue,hole,grid} and font; mass 0..150; hor ms; hlabel (a note name or '');
   shift st; bend; blue 0/1; sdir 'Left' 'Right' 'Both'; dopp 0..100; orbits 0..6; pgap ms; pfade dB; pol 'Black' 'White'; incl degrees; lod 0 full, 1 cheap.
   Returns true when the still picture was rebuilt (size, theme or one of these settings changed). */
function bhaLayout(S,w,h,dpr,set){
  const tok=set.tok||BH_THEMES[set.theme]||BH_THEMES.dark;
  const key=[w,h,dpr,set.theme,set.tok?[set.tok.bg,set.tok.ink,set.tok.mut,set.tok.unit,set.tok.red,set.tok.blue,set.tok.hole,set.tok.grid].join(','):'',set.mass,set.hor,set.hlabel,set.shift,set.blue,set.sdir,set.dopp,set.pol,set.incl,set.lod,set.font].join('|');
  if(key===S.key)return false;S.key=key;
  const cv=S.cv,W=Math.round(w*dpr),H=Math.round(h*dpr),u=dpr,white=set.pol==='White';
  if(cv.width!==W||cv.height!==H){cv.width=W;cv.height=H}
  if(set.css&&cv.style){cv.style.width=w+'px';cv.style.height=h+'px'}
  if(S.still.width!==W||S.still.height!==H){S.still.width=W;S.still.height=H;S.veil.width=W;S.veil.height=H}
  S.sg=S.sg||S.still.getContext('2d',{alpha:false});S.vg=S.vg||S.veil.getContext('2d');
  S.W=W;S.H=H;S.w=w;S.h=h;S.dpr=dpr;S.u=u;S.lod=set.lod|0;
  const c=S.c={bg:bhRgb(tok.bg),ink:bhRgb(tok.ink),mut:bhRgb(tok.mut),unit:bhRgb(tok.unit),red:bhRgb(tok.red),blue:bhRgb(tok.blue),hole:bhRgb(tok.hole),grid:bhRgb(tok.grid||tok.ink)};
  c.bgS=rgb(c.bg);c.inkS=rgb(c.ink);c.mutS=rgb(c.mut);c.unitS=rgb(c.unit);c.holeS=rgb(c.hole);c.hawkS=rgb(c.blue);c.shiftS=rgb(set.blue?c.blue:c.red);
  for(let i=0;i<BH_NC;i++)S.col[i]=rgb(mix(c.ink,set.blue?c.blue:c.red,Math.pow(i/(BH_NC-1),.8)));   /* the line colour, toward red as a lane falls */
  /* the view: 80 degrees from the disk's axis; a box wider than 2.2 : 1 gets a flatter view (up to 84), so the disk fills the width */
  const incD=S.incD=set.incl||BH_INCL(w/h),inc=incD*Math.PI/180;if(inc!==S.inc){bhTable(inc,S.T1,S.T2);S.inc=inc}
  /* the scale: the shadow's radius follows Mass; the outermost lane is the largest orbit whose picture still fits the box */
  const half=Math.min(W*.5,H*.82),rsh=half*(.075+.14*Math.pow(Math.min(1.5,Math.max(0,set.mass/150)),.7)),s=rsh/BH_BC;
  S.s=s;S.rsh=rsh;S.cx=Math.floor(W/2)+.5;S.cy=Math.floor(H/2)+.5;
  const xs=(W/2-8*u)/s,ys=(H/2-18*u)/s,rin=6.6;let lo=rin*1.3,hi=BH_RMAX*.9;
  for(let i=0;i<24;i++){const r=(lo+hi)/2;if(bhB(r,Math.PI/2)<=xs&&bhB(r,Math.PI/2+inc)<=ys)lo=r;else hi=r}
  const T=S.T1,cx=S.cx,cy=S.cy;
  for(let k=0;k<BH_NB;k++){                                                             /* band 0 (lows) outside, band 23 (highs) inside */
    S.home[k]=rin*Math.pow(lo/rin,1-k/(BH_NB-1));const f=S.homeRow[k]=bhRow(S.home[k]),m=Math.min(BH_NR-2,f|0),fr=f-m,o0=m*BH_NP*2,o1=o0+BH_NP*2;
    /* keep only the points the line needs: drop a point while the line stays within BH_KEEP pixels of it */
    let x0=1e9,x1=-1e9,y0=1e9,y1=-1e9,n=0,a=0;const X=i=>(T[o0+i*2]+(T[o1+i*2]-T[o0+i*2])*fr)*s,Y=i=>(T[o0+i*2+1]+(T[o1+i*2+1]-T[o0+i*2+1])*fr)*s;
    S.idx[k*BH_NP+n++]=0;
    for(let i=0;i<BH_NP;i++){const x=X(i),y=Y(i);if(x<x0)x0=x;if(x>x1)x1=x;if(y<y0)y0=y;if(y>y1)y1=y}
    for(let i=2;i<=BH_NP;i++){const ax=X(a),ay=Y(a),bx=X(i%BH_NP),by=Y(i%BH_NP),dx=bx-ax,dy=by-ay,dl=Math.hypot(dx,dy)||1;let bad=false;
      for(let j=a+1;j<i;j++)if(Math.abs((X(j)-ax)*dy-(Y(j)-ay)*dx)/dl>BH_KEEP){bad=true;break}
      if(bad){a=i-1;S.idx[k*BH_NP+n++]=a}}
    S.cnt[k]=n;S.hp[k]=new Path2D();bhaPath(S.hp[k],S,T,f,k);S.hp2[k]=null;                           /* a lane at rest is one kept path: one call a frame */
    S.bb[k*4]=cx+x0;S.bb[k*4+1]=cy+y0;S.bb[k*4+2]=cx+x1;S.bb[k*4+3]=cy+y1;
  }
  for(let j=0;j<BH_2ND.length;j++){const k=BH_2ND[j];S.hp2[k]=new Path2D();bhaPath(S.hp2[k],S,S.T2,S.homeRow[k],-1)}
  /* when the line colour and the shadow are both dark (Light), the part of a lane that passes in front of the shadow is drawn in the background colour */
  const lum=q=>.3*q[0]+.59*q[1]+.11*q[2];S.inv=!white&&Math.abs(lum(c.ink)-lum(c.hole))<Math.abs(lum(c.bg)-lum(c.hole));
  if(S.inv){S.holeP=new Path2D();S.holeP.arc(cx,cy,Math.max(1,rsh-.5),0,6.2832)}
  S.coreR=rsh*1.45+4*u;S.hawkR=Math.min(W,H)*.42+3*u;
  S.fs=h<150?8:9;S.fV=(S.fs*u)+'px '+(set.font||BH_FONT);S.fL='500 '+((S.fs-1.5)*u)+'px '+(set.font||BH_FONT);
  /* the Doppler veil: nothing on the side that comes toward us, up to 78 % of the background on the side that moves away */
  const vg=S.vg,d=Math.min(1,Math.max(0,set.dopp/100))*.78;vg.setTransform(1,0,0,1,0,0);vg.globalCompositeOperation='source-over';vg.clearRect(0,0,W,H);
  S.hasVeil=set.sdir!=='Both'&&d>.01;S.vy0=Math.max(0,Math.floor(S.bb[1])-2);S.vy1=Math.min(H,Math.ceil(S.bb[3])+2);
  if(S.hasVeil){
    /* Laying a see-through copy of the background colour over the background can come out one step darker (rounding).
       So first try all 256 strengths on a small canvas and keep the ones that leave the background exactly as it is. */
    const ta=S.tA||(S.tA=document.createElement('canvas')),tb=S.tB||(S.tB=document.createElement('canvas'));ta.width=256;ta.height=1;tb.width=256;tb.height=1;
    const ga=ta.getContext('2d',{alpha:false,willReadFrequently:true}),gb=tb.getContext('2d'),im=gb.createImageData(256,1),dd=im.data;
    for(let i=0;i<256;i++){dd[i*4]=c.bg[0];dd[i*4+1]=c.bg[1];dd[i*4+2]=c.bg[2];dd[i*4+3]=i}gb.putImageData(im,0,0);
    ga.fillStyle=c.bgS;ga.fillRect(0,0,256,1);const want=ga.getImageData(0,0,1,1).data,w0=want[0],w1=want[1],w2=want[2];ga.drawImage(tb,0,0);const got=ga.getImageData(0,0,256,1).data;
    const safe=S.safe||(S.safe=new Uint8Array(256));let last=0;for(let i=0;i<256;i++){if(got[i*4]===w0&&got[i*4+1]===w1&&got[i*4+2]===w2)last=i;safe[i]=last}
    /* one row of the veil, then stretched over the band of the lanes */
    const row=S.tC||(S.tC=document.createElement('canvas'));row.width=W;row.height=1;const gr=row.getContext('2d'),ir=gr.createImageData(W,1),rd=ir.data,ext=S.bb[2]-cx,left=set.sdir==='Left';
    for(let x=0;x<W;x++){let t=(x+.5-(cx-ext))/(2*ext);t=t<0?0:t>1?1:t;if(left)t=1-t;rd[x*4]=c.bg[0];rd[x*4+1]=c.bg[1];rd[x*4+2]=c.bg[2];rd[x*4+3]=safe[Math.round(t*d*255)]}
    gr.putImageData(ir,0,0);vg.imageSmoothingEnabled=false;vg.drawImage(row,0,0,W,1,0,S.vy0,W,S.vy1-S.vy0);
    vg.globalCompositeOperation='destination-out';vg.fillStyle='#000';vg.beginPath();vg.arc(cx,cy,rsh+1.5*u,0,6.2832);vg.fill();vg.globalCompositeOperation='source-over'}
  bhaStill(S,set);
  S.last.fill(NaN);S.prr.fill(1);S.txtSw=-1;S.txtRs=1e9;S.txtAt=-1e9;S.txtDue=false;S.txtOnly=false;S.px0=0;S.py0=S.by0;S.px1=W;S.py1=S.by1;
  S.g.setTransform(1,0,0,1,0,0);S.g.globalAlpha=1;S.g.drawImage(S.still,0,0);                /* the one full copy; frames only touch the band between the read-out rows */
  return true;
}
function bhaStill(S,set){
  const g=S.sg,c=S.c,W=S.W,H=S.H,u=S.u,cx=S.cx,cy=S.cy,s=S.s,rsh=S.rsh,white=set.pol==='White',m=7*u;
  g.setTransform(1,0,0,1,0,0);g.globalAlpha=1;g.setLineDash([]);g.fillStyle=c.bgS;g.fillRect(0,0,W,H);
  /* the scale: the equator with a tick every Schwarzschild radius (every fifth one longer), and the axis */
  g.lineWidth=1;g.strokeStyle=rgb(c.grid,.16);g.beginPath();g.moveTo(6*u,cy);g.lineTo(W-6*u,cy);g.moveTo(cx,16*u);g.lineTo(cx,H-16*u);g.stroke();
  const rs=2*s,every=rs>=3*u?1:5;if(rs*every>=3*u){g.strokeStyle=rgb(c.grid,.3);g.beginPath();
    for(let i=every;cx+i*rs<W-8*u;i+=every){const l=(i%5===0?3:1.5)*u,xa=Math.floor(cx+i*rs)+.5,xb=Math.floor(cx-i*rs)+.5;g.moveTo(xa,cy-l);g.lineTo(xa,cy+l);g.moveTo(xb,cy-l);g.lineTo(xb,cy+l)}g.stroke()}
  /* the shadow (2.6 r_s); the near side of the disk passes in front of it, so the lanes come after */
  g.fillStyle=white?c.bgS:c.holeS;g.beginPath();g.arc(cx,cy,rsh,0,6.2832);g.fill();
  if(white){g.fillStyle=rgb(c.ink,.08);g.fill()}
  g.strokeStyle=rgb(c.grid,.13);for(let k=0;k<BH_NB;k++)g.stroke(S.hp[k]);
  if(S.inv){g.save();g.clip(S.holeP);g.strokeStyle=rgb(c.bg,.22);for(let k=0;k<BH_NB;k++)g.stroke(S.hp[k]);g.restore()}
  g.strokeStyle=rgb(c.grid,.09);for(let j=0;j<BH_2ND.length;j++)g.stroke(S.hp2[BH_2ND[j]]);
  /* the innermost stable orbit (3 r_s), dashed amber */
  g.strokeStyle=rgb(c.unit,.6);g.setLineDash([2*u,2*u]);g.beginPath();bhaPath(g,S,S.T1,bhRow(6),-1);g.stroke();g.setLineDash([]);
  /* the photon ring on the shadow's edge */
  g.strokeStyle=rgb(c.ink,white?.9:.55);g.lineWidth=Math.max(1,.75*u);g.beginPath();g.arc(cx,cy,rsh,0,6.2832);g.stroke();
  if(white){g.lineWidth=1;g.strokeStyle=rgb(c.ink,.5);g.beginPath();for(let i=0;i<24;i++){const a=i/24*6.2832;g.moveTo(cx+Math.cos(a)*(rsh+2*u),cy+Math.sin(a)*(rsh+2*u));g.lineTo(cx+Math.cos(a)*(rsh+4.5*u),cy+Math.sin(a)*(rsh+4.5*u))}g.stroke()}
  /* the horizon itself (1 r_s), a dashed line inside the shadow: the shadow is 2.6 times larger than the hole */
  g.lineWidth=1;g.strokeStyle=white?rgb(c.ink,.45):'rgba(150,150,160,.45)';g.setLineDash([1.5*u,2*u]);g.beginPath();g.arc(cx,cy,2*s,0,6.2832);g.stroke();g.setLineDash([]);
  /* read-outs: the two that never move, and the boxes of the two that do */
  bhaText(g,S,m,m+7*u,'HORIZON',set.hlabel||String(Math.round(set.hor)),set.hlabel?'':'MS',false);
  bhaText(g,S,W-m,m+7*u,white?'WHITE HOLE':'MASS',String(Math.round(set.mass)),'%',true);
  g.font=S.fL;const lwA=g.measureText('BLUESHIFT  ST').width,lwB=g.measureText('SWALLOWED ').width;g.font=S.fV;const cw=g.measureText('0').width,th=(S.fs+3)*u;
  S.cl[0]=0;S.cl[1]=H-m-th+2*u;S.cl[2]=Math.ceil(m+lwA+5*cw+2*u);S.cl[3]=H-S.cl[1];
  S.cr[2]=Math.ceil(m+lwB+5*cw+2*u);S.cr[0]=W-S.cr[2];S.cr[1]=S.cl[1];S.cr[3]=S.cl[3];
  S.by0=Math.ceil(m+9*u);S.by1=Math.floor(S.cl[1]);
  /* the key between them, when there is room: which line is which radius */
  if(S.h>=150){g.font='500 '+(6.5*u)+'px '+(set.font||BH_FONT);const items=W-S.cl[2]-S.cr[2]>g.measureText('0').width*31+8*u?3:2,cw2=g.measureText('0').width,y=H-m,
      wid=k=>10*u+3*u+cw2*(k===1?6:4)+7*u;let x=Math.round(W/2-((items===3?wid(0)+wid(1)+wid(2):wid(0)+wid(1))-7*u)/2);
    if(W-S.cl[2]-S.cr[2]>cw2*20+8*u)for(let k=0;k<items;k++){const yl=Math.floor(y-2.2*u)+.5;g.lineWidth=k===1?Math.max(1,.75*u):1;
      g.strokeStyle=k===0?rgb(c.unit,.8):k===1?rgb(c.ink,.7):'rgba(150,150,160,.7)';g.setLineDash(k===0?[2*u,2*u]:k===2?[1.5*u,2*u]:[]);g.beginPath();g.moveTo(x,yl);g.lineTo(x+10*u,yl);g.stroke();g.setLineDash([]);
      g.fillStyle=k===0?rgb(c.unit,.95):rgb(c.mut,.95);g.fillText(k===0?'3 RS':k===1?'2.6 RS':'1 RS',x+13*u,y);x+=wid(k)}}
}
/* one frame. Returns 0 when nothing had to be drawn (the report is the same as last time and nothing is moving by itself),
   1 when it drew, 2 when it drew and wants to be called again next frame even if the report stays the same
   (Hawking dots on their way, photon ring echoes still to come, a read-out waiting for its turn). now is in ms. */
function bhaDraw(S,R,set,now){
  const L=S.last;let same=true;for(let i=0;i<56;i++)if(L[i]!==R[i]){same=false;break}
  if(same&&!S.anim){S.skips++;return 0}
  const tn=now/1000,white=set.pol==='White';
  if(same&&S.txtOnly){                                                                    /* only a read-out is waiting for its turn: no picture work */
    if(tn-S.txtAt<.09&&tn>=S.txtAt){S.skips++;return 2}
    bhaNums(S,set,S.pSw,S.pRs,tn,white);S.anim=false;S.txtOnly=false;S.draws++;return 1}
  const cheap=S.lod>0,orbits=cheap?0:(set.orbits|0),gap=(set.pgap||40)/1000;
  if(!same){
    if((L[55]===L[55]&&R[55]!==L[55])||R[48]-L[48]>.25){S.on[S.onI]=tn;S.onI=(S.onI+1)&3;if(orbits)S.echoEnd=tn+orbits*gap+.45}
    for(let i=0;i<56;i++)L[i]=R[i]}
  if(tn<S.lastT-.5){S.echoEnd=-1e9;S.on.fill(-1e9);S.txtAt=-1e9}                                     /* the clock went back (a new session): forget the echoes */
  /* orbit and Hawking levels come in dB (set.lin: already 0..1). The radii come as r' = 1 - min(Mass, 100 %) x (1 - r) (docs/black-hole-dsp.md 3.2):
     a finished fall ends at 1 - Mass. Shown: q = 1 - (1 - r') / max(Mass, 60 %), so from Mass 60 % up a finished fall reaches the shadow, and under it lanes stop short. */
  const ol=set.lin?R[51]:bhLv(R[51]),hk=set.lin?R[52]:bhLv(R[52]),dk=1/Math.max(.6,Math.min(1,set.mass/100)),Q=S.q;
  for(let k=0;k<BH_NB;k++){const x=1-(1-R[24+k])*dk;Q[k]=x<0?0:x>1?1:x}
  let dt=tn-S.lastT;S.lastT=tn;if(!(dt>0))dt=0;else if(dt>.1)dt=.1;S.hawkT+=dt*(.4+hk);if(S.hawkT>1e4)S.hawkT-=1e4;
  const g=S.g,W=S.W,H=S.H,u=S.u,cx=S.cx,cy=S.cy,rsh=S.rsh,bb=S.bb,c=S.c,T1=S.T1;
  /* the rectangle this frame can touch: the outermost lit lane, the ring's surroundings, the Hawking dots, the captured orbit */
  let kOut=-1;for(let k=0;k<BH_NB;k++)if(R[k]>-60&&Q[k]>.004){kOut=k;break}
  let x0=cx-S.coreR,y0=cy-S.coreR,x1=cx+S.coreR,y1=cy+S.coreR;
  if(ol>.01&&(kOut<0||kOut>(BH_NB>>1)))kOut=BH_NB>>1;
  if(kOut>=0){const b=kOut*4;if(bb[b]<x0)x0=bb[b];if(bb[b+1]<y0)y0=bb[b+1];if(bb[b+2]>x1)x1=bb[b+2];if(bb[b+3]>y1)y1=bb[b+3]}
  if(hk>.01&&!white){const q=S.hawkR;if(cx-q<x0)x0=cx-q;if(cy-q<y0)y0=cy-q;if(cx+q>x1)x1=cx+q;if(cy+q>y1)y1=cy+q}
  let ux0=Math.min(x0,S.px0),uy0=Math.min(y0,S.py0),ux1=Math.max(x1,S.px1),uy1=Math.max(y1,S.py1);S.px0=x0;S.py0=y0;S.px1=x1;S.py1=y1;
  ux0=Math.max(0,Math.floor(ux0)-2);uy0=Math.max(S.by0,Math.floor(uy0)-2);ux1=Math.min(W,Math.ceil(ux1)+2);uy1=Math.min(S.by1,Math.ceil(uy1)+2);
  const uw=ux1-ux0,uh=uy1-uy0;
  g.setTransform(1,0,0,1,0,0);g.globalAlpha=1;g.drawImage(S.still,ux0,uy0,uw,uh,ux0,uy0,uw,uh);
  /* the lanes: one closed 1 pixel line per band at its radius; brightness from the level, colour from how far it has fallen */
  const bend=set.bend||1.5,shift=Math.min(1,set.shift/24),stepK=cheap?2:1;let lastCi=-1;g.lineWidth=1;
  for(let k=0;k<BH_NB;k+=stepK){
    let lv=R[k],rr=Q[k];if(cheap&&R[k+1]>lv&&Q[k+1]>.004){lv=R[k+1];rr=Q[k+1]}
    S.ta[k]=0;S.la[k]=0;if(lv<=-60||rr<=.004)continue;
    const r=2+(S.home[k]-2)*rr,fade=r<6?Math.pow(Math.max(0,(r-2.6)/3.4),.7):1,lx=Math.min(1,(lv+60)/54),a=(.22+.78*lx)*fade;if(a<.03)continue;   /* inside 3 r_s a lane fades: gone before it reaches the photon sphere */
    const ci=Math.min(BH_NC-1,(Math.pow(1-rr,bend)*shift*(BH_NC-1)+.5)|0),f=rr>=.999?S.homeRow[k]:bhRow(r);
    if(ci!==lastCi){g.strokeStyle=S.col[ci];lastCi=ci}
    const rest=rr>=.999;g.globalAlpha=a;S.la[k]=a;S.lf[k]=rest?-1:f;if(rest)g.stroke(S.hp[k]);else{g.beginPath();bhaPath(g,S,T1,f,r<10?-1:k);g.stroke()}   /* a small lane takes every point, so it stays round */
    if(!cheap&&S.hp2[k]){g.globalAlpha=a*.5;if(rest)g.stroke(S.hp2[k]);else{g.beginPath();bhaPath(g,S,S.T2,f,-1);g.stroke()}}   /* its second image: light from the underside, bent round behind the hole */
    if(lv>-48&&rr>.02){S.ta[k]=Math.min(1,(lv+54)/40)*fade;S.tx[k]=f;S.ty[k]=rr}
  }
  /* a tracer on every lit lane: where the sound is on its orbit (inner lanes turn faster); its tail lies on the path it came along,
     so while a band falls the tail shows the inward spiral */
  const dirAll=set.sdir==='Left'?-1:1,both=set.sdir==='Both',wsign=white?-1:1,hs=Math.max(1,Math.round(u));
  if(!cheap){g.strokeStyle=c.inkS;g.globalAlpha=.42;g.beginPath()}
  for(let k=0;k<BH_NB;k+=stepK){if(!(S.ta[k]>0))continue;
    const f=S.tx[k],rr=S.ty[k],dir=both?((k&1)?-1:1):dirAll,ph=dir*(R[49]*(1+(k>>3))+wsign*(1-rr)*BH_WIND)+k*.381966,moving=Math.abs(rr-S.prr[k])>1e-4;
    bhaPoint(S,T1,f,ph);S.tx[k]=S.qx;S.ty[k]=S.qy;
    if(!cheap){g.moveTo(S.qx,S.qy);for(let j=1;j<=4;j++){let r2=moving?rr+wsign*j*.025/BH_WIND:rr;if(r2>1)r2=1;else if(r2<0)r2=0;
        bhaPoint(S,T1,bhRow(2+(S.home[k]-2)*r2),ph-dir*j*.025);g.lineTo(S.qx,S.qy)}}
  }
  if(!cheap)g.stroke();
  g.fillStyle=c.inkS;for(let k=0;k<BH_NB;k+=stepK)if(S.ta[k]>0){g.globalAlpha=S.ta[k];g.fillRect(S.tx[k]-hs,S.ty[k]-hs,2*hs,2*hs)}
  for(let k=0;k<BH_NB;k++)S.prr[k]=Q[k];
  if(S.inv){g.save();g.clip(S.holeP);g.strokeStyle=c.bgS;g.fillStyle=c.bgS;                 /* Light: in front of the dark shadow the lit lanes and tracers are drawn again in the background colour */
    for(let k=0;k<BH_NB;k+=stepK){const a=S.la[k];if(!(a>0))continue;g.globalAlpha=a;if(S.lf[k]<0)g.stroke(S.hp[k]);else{g.beginPath();bhaPath(g,S,T1,S.lf[k],-1);g.stroke()}
      if(S.ta[k]>0){g.globalAlpha=S.ta[k];g.fillRect(S.tx[k]-hs,S.ty[k]-hs,2*hs,2*hs)}}
    g.restore()}
  /* Doppler: the veil dims the side that moves away */
  if(S.hasVeil){const vy0=Math.max(uy0,S.vy0),vh=Math.min(uy1,S.vy1)-vy0;g.globalAlpha=1;if(vh>0)g.drawImage(S.veil,ux0,vy0,uw,vh,ux0,vy0,uw,vh)}
  /* the frozen glow: sound held at the horizon, just inside the shadow's edge */
  const fz=R[53],fl=R[48];
  if(fz>.01&&!white){g.strokeStyle=c.shiftS;g.globalAlpha=Math.min(1,fz)*.28;g.lineWidth=3.2*u;g.beginPath();g.arc(cx,cy,Math.max(1,rsh-2.4*u),0,6.2832);g.stroke();
    g.globalAlpha=Math.min(1,fz)*.9;g.lineWidth=Math.max(1,u);g.beginPath();g.arc(cx,cy,Math.max(1,rsh-1.3*u),0,6.2832);g.stroke()}
  /* the photon ring flashes on an attack; its sub-rings (Orbits) light one Gap after another, each fainter (Fade) and closer to the edge */
  if(fl>.01){g.strokeStyle=c.inkS;g.globalAlpha=Math.min(1,fl);g.lineWidth=(1+fl)*u;g.beginPath();g.arc(cx,cy,rsh+.5*u,0,6.2832);g.stroke()}
  if(orbits>0&&tn<S.echoEnd){const fd=Math.max(.55,Math.pow(10,-(set.pfade||12)/20));let am=1;g.strokeStyle=c.inkS;g.lineWidth=1;
    for(let i=1;i<=orbits;i++){am*=fd;let e=0;for(let o=0;o<4;o++){const x=tn-S.on[o]-i*gap;if(x>=0){const v=Math.exp(-x/.12);if(v>e)e=v}}
      if(e*am<.03)continue;g.globalAlpha=e*am;g.beginPath();g.arc(cx,cy,rsh*(1+.34*Math.pow(.55,i)),0,6.2832);g.stroke()}}
  /* Hawking: small dots leaving outward */
  if(hk>.01&&!white){g.fillStyle=c.hawkS;const n=cheap?6:14,reach=Math.min(W,H)*.42-rsh,ds=Math.max(1,Math.round(.75*u));
    for(let j=0;j<n;j++){let f=S.hawkT*.35+j*.61803;f-=Math.floor(f);const a=j*2.39996+.4,d=rsh+2*u+f*reach;
      const y=cy+Math.sin(a)*d;if(y<S.by0+ds||y>S.by1-ds)continue;
      g.globalAlpha=Math.min(1,hk*1.6)*(1-f)*(1-f);g.fillRect(cx+Math.cos(a)*d-ds,y-ds,2*ds,2*ds)}}
  /* the captured sound: one amber dot on its own orbit, the dashed path shrinking as it spirals in */
  if(ol>.01){const lvl=Math.min(1,ol),f=bhRow(6+(S.home[BH_NB>>1]-6)*lvl),dir=both?1:dirAll;g.globalAlpha=.6*Math.min(1,lvl*3);g.strokeStyle=c.unitS;g.lineWidth=1;
    g.setLineDash([2*u,2*u]);g.beginPath();bhaPath(g,S,T1,f,BH_NB>>1);g.stroke();g.setLineDash([]);
    g.fillStyle=c.unitS;for(let j=3;j>=0;j--){bhaPoint(S,T1,f,dir*(R[50]-j*.012));g.globalAlpha=Math.min(1,lvl*4)*(j?.5-.12*j:1);const q=j?Math.max(1,.9*u):2*u;
      if(j)g.fillRect(S.qx-q,S.qy-q,2*q,2*q);else{g.beginPath();g.arc(S.qx,S.qy,q,0,6.2832);g.fill()}}}
  /* the two read-outs that move: redrawn in their own boxes (outside the band) at most about 11 times a second */
  let sw=0;for(let k=0;k<BH_NB;k++)if(Q[k]<.05)sw++;
  const rs=Math.round(R[54]*10);
  S.pSw=sw;S.pRs=rs;
  if(sw!==S.txtSw||rs!==S.txtRs){if(tn-S.txtAt>=.09||tn<S.txtAt)bhaNums(S,set,sw,rs,tn,white);else S.txtDue=true}
  g.globalAlpha=1;S.draws++;
  const mov=(hk>.01&&!white)||tn<S.echoEnd;S.anim=mov||S.txtDue;S.txtOnly=S.txtDue&&!mov;
  return S.anim?2:1;
}
function bhaNums(S,set,sw,rs,tn,white){
  const g=S.g,cl=S.cl,cr=S.cr,m=7*S.u,H=S.H;S.txtSw=sw;S.txtRs=rs;S.txtAt=tn;S.txtDue=false;
  g.setTransform(1,0,0,1,0,0);g.globalAlpha=1;g.fillStyle=S.c.bgS;g.fillRect(cl[0],cl[1],cl[2],cl[3]);g.fillRect(cr[0],cr[1],cr[2],cr[3]);
  bhaText(g,S,m,H-m,set.blue?'BLUESHIFT':'REDSHIFT',(set.blue?'+':rs?'−':'')+(Math.abs(rs)/10).toFixed(1),'ST',false);
  bhaText(g,S,S.W-m,H-m,white?'INSIDE':'SWALLOWED',sw+'/'+BH_NB,'',true);
}


let ready=false;
const REST=new Float32Array(56);for(let i=0;i<BH_NB;i++){REST[i]=-90;REST[24+i]=1}REST[51]=-90;REST[52]=-90;
function bhDisplay(cv,R,set,now){
  let S=cv._bh3;
  if(!S){if(!ready){bhRays();ready=true}S=cv._bh3=bhaMake(cv)}
  const fresh=bhaLayout(S,set.w,set.h,set.dpr||1,set),k=bhaDraw(S,R||REST,set,now===undefined?performance.now():now);
  return k||(fresh?1:0);
}
bhDisplay.rest=REST;
/* counters and layout of one display (for tests and the frame scheduler) */
bhDisplay.stat=cv=>{const S=cv._bh3;return S?{draws:S.draws,skips:S.skips,swallowed:S.txtSw,incl:S.incD,W:S.W,H:S.H,cx:S.cx,cy:S.cy,shadow:S.rsh,bandTop:S.by0,bandBottom:S.by1,lod:S.lod,moving:S.anim}:null};
/* drop the kept pictures of a canvas that goes away */
bhDisplay.forget=cv=>{delete cv._bh3};
/* the canvas was cleared or drawn on by somebody else: the next call paints everything again */
bhDisplay.repaint=cv=>{if(cv._bh3)cv._bh3.key=''};
/* the physics table, for checks: b(r, gamma) in M, the shadow edge, the view angle for a box */
bhDisplay.phys={b:(r,g)=>{if(!ready){bhRays();ready=true}return bhB(r,g)},shadow:BH_BC,incl:BH_INCL};
return bhDisplay})();
/* ===== end task BH3 display ===== */
