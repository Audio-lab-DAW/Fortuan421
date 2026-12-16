/* ===== task TXR (Ilja, 16 Dec 2026): darker, coarser Mixer texture options to pick from =====
   Ilja: the Mixer texture is "a little bit too light and a little bit too fine"; wants several to choose from, some with much darker blacks
   and more contrast, the grain of the light-up effect only slightly bigger, and the same texture on the devices. Once one is picked it gets
   baked in as the default. Until then the options sit behind a switch: LSP_HOOKS.mixGrain(n) (n 0 = today's look, 1..5 = the options),
   kept in localStorage 'fortuanTxrTex'. TXR_HOOKS.list() names them.
   Cost: each option is ONE height map drawn once on a canvas when picked (256 px, a few ms) and kept as five PNG tiles (one flat, four lit
   from the light engine's four directions). They replace the light engine's own grain tiles in the Mixer and the devices with a style sheet:
   no filter, no loop, nothing per frame (docs/perf/cpu-rules.md). Option 0 writes no style at all. */
(function(){
 const N=256,K='fortuanTxrTex',TXR={n:0,st:null,tiles:{}};
 const rng=s=>()=>(s=(s*16807)%2147483647)/2147483647,W=i=>(i%N+N)%N;
 /* smooth value noise that wraps round the tile, g cells across */
 function vn(H,rn,g,a){const V=new Float32Array(g*g);for(let k=0;k<g*g;k++)V[k]=rn();const c=N/g;
  for(let y=0;y<N;y++){const fy=y/c,y0=Math.floor(fy),ty=fy-y0,sy=ty*ty*(3-2*ty),r0=(y0%g)*g,r1=((y0+1)%g)*g;
   for(let x=0;x<N;x++){const fx=x/c,x0=Math.floor(fx),tx=fx-x0,sx=tx*tx*(3-2*tx),a0=x0%g,a1=(x0+1)%g;
    H[y*N+x]+=a*((V[r0+a0]*(1-sx)+V[r0+a1]*sx)*(1-sy)+(V[r1+a0]*(1-sx)+V[r1+a1]*sx)*sy)}}}
 /* soft round bumps (r px) or pits (h<0) dropped at random */
 function bumps(H,rn,n,r0,r1,h0,h1){for(let k=0;k<n;k++){const cx=rn()*N,cy=rn()*N,r=r0+rn()*(r1-r0),h=h0+rn()*(h1-h0),R=Math.ceil(r);
  for(let dy=-R;dy<=R;dy++)for(let dx=-R;dx<=R;dx++){const d=Math.hypot(dx,dy)/r;if(d<1){const f=1-d*d;H[W(Math.round(cy+dy))*N+W(Math.round(cx+dx))]+=h*f*f}}}}
 /* pebbled cells (leather): distance to the nearest two seeds */
 function cells(H,rn,G,a){const c=N/G,P=[];for(let j=0;j<G;j++)for(let i=0;i<G;i++)P.push([(i+.1+.8*rn())*c,(j+.1+.8*rn())*c,.7+.6*rn()]);
  for(let y=0;y<N;y++){const cy=Math.floor(y/c);for(let x=0;x<N;x++){const cx=Math.floor(x/c);let d1=1e9,d2=1e9,k=1;
   for(let dj=-1;dj<=1;dj++)for(let di=-1;di<=1;di++){const gi=(cx+di+G)%G,gj=(cy+dj+G)%G,q=P[gj*G+gi],dx=q[0]+(cx+di-gi)*c-x,dy=q[1]+(cy+dj-gj)*c-y,d=Math.hypot(dx,dy);
    if(d<d1){d2=d1;d1=d;k=q[2]}else if(d<d2)d2=d}
   const e=Math.min(1,(d2-d1)/(c*.28));H[y*N+x]+=a*(e*e*(3-2*e))*(.6+.4*k*(1-Math.min(1,d1/c)))}}}
 /* short fibres */
 function fibres(H,rn,n,l0,l1,h,ang,spread){for(let k=0;k<n;k++){let x=rn()*N,y=rn()*N,an=ang==null?rn()*Math.PI*2:ang+(rn()-.5)*spread;const L=l0+rn()*(l1-l0),cu=(rn()-.5)*.06,hh=h*(.6+.8*rn());
  for(let j=0;j<L;j++){an+=cu;x+=Math.cos(an);y+=Math.sin(an);H[W(Math.round(y))*N+W(Math.round(x))]+=hh}}}
 function blur1(H){const T=new Float32Array(N*N);for(let y=0;y<N;y++)for(let x=0;x<N;x++){let s=0;for(let dy=-1;dy<=1;dy++)for(let dx=-1;dx<=1;dx++)s+=H[W(y+dy)*N+W(x+dx)]*(dx||dy?(dx&&dy?.0625:.125):.25);T[y*N+x]=s}H.set(T)}
 /* the five options: D = shown tile size in CSS px (the light engine's grain today: a 128 px noise tile shown at 154 px, grain ~0.6 px),
    base = channel body, win = the window round the channels, fo/go = flat / lit grain strength, wk/bk = white / black weight of the grain */
 const OPT=[null,
  {id:'graphite',name:'Graphite paper',D:150,base:'14,15,18',win:'11,12,15',fo:.25,go:.85,wk:.65,bk:1.7,
   h(H,rn){vn(H,rn,8,.35);vn(H,rn,32,.35);vn(H,rn,96,.5);const F=new Float32Array(N*N).map(rn);for(let i=0;i<N*N;i++)H[i]+=.28*F[i];blur1(H);fibres(H,rn,140,4,10,.16)}},
  {id:'basalt',name:'Basalt',D:170,base:'11,12,14',win:'8,9,11',fo:.28,go:.85,wk:.55,bk:2.1,
   h(H,rn){vn(H,rn,6,.3);vn(H,rn,48,.45);vn(H,rn,128,.4);bumps(H,rn,900,1.2,2.4,-.9,-.4);bumps(H,rn,260,1,1.8,.2,.4);blur1(H)}},
  {id:'leather',name:'Dark leather',D:190,base:'13,13,15',win:'9,9,11',fo:.25,go:.8,wk:.75,bk:1.8,
   h(H,rn){cells(H,rn,56,1);vn(H,rn,128,.12);blur1(H)}},
  {id:'castiron',name:'Cast iron',D:160,base:'9,10,12',win:'6,7,8',fo:.28,go:.9,wk:.6,bk:2.4,
   h(H,rn){vn(H,rn,16,.25);bumps(H,rn,1700,.9,1.6,.2,.45);vn(H,rn,128,.25);blur1(H)}},
  {id:'slate',name:'Brushed slate',D:180,base:'12,13,16',win:'9,10,12',fo:.25,go:.85,wk:.7,bk:1.9,
   h(H,rn){vn(H,rn,4,.3);fibres(H,rn,2600,10,40,.16,0,.08);vn(H,rn,64,.25);const F=new Float32Array(N*N).map(rn);for(let i=0;i<N*N;i++)H[i]+=.12*F[i];blur1(H)}}];
 function norm(H){let m=0,v=0;for(let i=0;i<N*N;i++)m+=H[i];m/=N*N;for(let i=0;i<N*N;i++){H[i]-=m;v+=H[i]*H[i]}const s=Math.sqrt(v/(N*N))||1;for(let i=0;i<N*N;i++)H[i]/=s}
 function png(fn){const cv=document.createElement('canvas');cv.width=cv.height=N;const g=cv.getContext('2d'),im=g.createImageData(N,N),D=im.data;
  for(let i=0;i<N*N;i++){const v=fn(i),o=i*4;if(v>0){D[o]=D[o+1]=D[o+2]=255;D[o+3]=Math.min(255,v*255)}else{D[o+3]=Math.min(255,-v*255)}}
  g.putImageData(im,0,0);
  /* a short blob: address, so the style sheet stays small (a data: picture written 20 times was 1.7 MB of style text) */
  const b=atob(cv.toDataURL('image/png').split(',')[1]),u=new Uint8Array(b.length);for(let i=0;i<b.length;i++)u[i]=b.charCodeAt(i);
  return 'url("'+URL.createObjectURL(new Blob([u],{type:'image/png'}))+'")'}
 function tiles(n){if(TXR.tiles[n])return TXR.tiles[n];const o=OPT[n],H=new Float32Array(N*N),rn=rng(4210+n*977);o.h(H,rn);norm(H);
  const sx=i=>{const x=i%N,y=(i-x)/N;return(H[y*N+W(x+1)]-H[y*N+W(x-1)])/2},sy=i=>{const x=i%N,y=(i-x)/N;return(H[W(y+1)*N+x]-H[W(y-1)*N+x])/2};
  const tone=v=>v>0?v*.42*o.wk:v*.42*o.bk;
  /* flat: the relief as if lit softly from the top, plus the height itself (deep pits darker) */
  const flat=png(i=>tone(-sy(i)*1.1+H[i]*.35));
  /* lit: the light engine's four directions (svg azimuth, clockwise from +x): faces turned to the light brighter, the others darker */
  const lit=[0,90,180,270].map(az=>{const c=Math.cos(az*Math.PI/180),s=Math.sin(az*Math.PI/180);return png(i=>tone((sx(i)*c+sy(i)*s)*1.6+H[i]*.12))});
  return TXR.tiles[n]={flat,lit}}
 function css(n){const o=OPT[n],t=tiles(n),D=o.D+'px '+o.D+'px',S='html:not(.lspMxOff) body #mixWin#mixWin#mixWin',F='html body #fxin#fxin';
  let c='';
  for(const R of [S,F]){const d=R===F;
   c+=R+' .lspL .lspF{background-image:'+t.flat+'!important;background-size:'+D+'!important;opacity:'+(d?o.fo*.8:o.fo)+'!important}';
   t.lit.forEach((u,i)=>{c+=R+' .lspL .lspG>b:nth-child('+(i+1)+'){background-image:'+u+'!important;background-size:'+D+'!important}'});
   c+=R+' .lspL .lspG>b{opacity:'+(d?o.go*.85:o.go)+'!important}'}
  /* the channel bodies and the master: darker */
  c+=S+' .mx[data-id]:not(.sel):not(.master){background-color:rgb('+o.base+')!important}';
  c+=S+' .mx.master{background:linear-gradient(rgba(207,211,219,.07),rgba(207,211,219,.015)),rgb('+o.base+')!important}';
  /* the window round the channels and its tab: the same tile, a soft light from the top, a dark foot */
  const win='linear-gradient(180deg,rgba(0,0,0,.12) 0,rgba(255,250,240,.06) 46px,rgba(255,250,240,.025) 22%,rgba(255,250,240,0) 60%) 0 0/100% 100% no-repeat,'+
   'linear-gradient(0deg,rgba(0,0,0,.34),rgba(0,0,0,0) 40%) 0 0/100% 100% no-repeat,'+t.flat+' right 0 top 0/'+D+',rgb('+o.win+')';
  c+=S+' .pr3ng,'+S+' .pr3ng>.fwh{background:'+win+'!important}'+S+' .pr3ng>.fwh{background:linear-gradient(rgba(0,0,0,.12),rgba(0,0,0,.12)),'+t.flat+' right 0 bottom 0/'+D+',rgb('+o.win+')!important}';
  c+=S+' .pr3ng>.fwh::before{background:radial-gradient(circle,rgba(255,255,255,.27) 1.1px,transparent 1.3px) 0 0/6px 5px,rgb('+o.win+')!important;box-shadow:0 0 0 4px rgb('+o.win+'),0 0 0 5px rgba(255,255,255,.05)!important}';
  /* devices: the panels a touch darker so the grain reads the same as on the channels */
  c+=F+' .dev{background-color:rgb('+o.base+')!important}';
  return c}
 function pick(n){n=+n||0;if(!OPT[n])n=0;TXR.n=n;try{localStorage.setItem(K,String(n))}catch(e){}
  if(!n){if(TXR.st)TXR.st.remove();return 0}
  if(!TXR.st){TXR.st=document.createElement('style');TXR.st.id='txrTex'}
  TXR.st.textContent=css(n);document.head.appendChild(TXR.st);/* after the light engine's sheets */return n}
 window.TXR_HOOKS={pick,list:()=>OPT.map((o,i)=>i+': '+(o?o.name:'today (Paper, fine)')),tiles:n=>tiles(n)};
 window.LSP_HOOKS=Object.assign(window.LSP_HOOKS||{},{mixGrain:pick});
 {let n=0;try{n=+localStorage.getItem(K)||0}catch(e){}if(n)setTimeout(()=>pick(n),0)}
})();
/* ===== end of task TXR ===== */
