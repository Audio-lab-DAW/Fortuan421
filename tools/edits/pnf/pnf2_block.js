/* ===== task PNF 2 (Ilja's picks, 13 Dec 2026): flat piano roll. Tint notes (see-through body, solid start, louder = more filled),
   selected = warm white, muted = grey outline, a quiet dot on notes outside the scale, grid picked by itself (bar bands for drums,
   scale lanes when a scale is set, keys otherwise; UI.pnfGrid = 'bands' | 'lanes' | 'keys' forces one), and the selection light as
   crisp highlights on the edges of neighbours that face a selected note: no glow, no pool, no tint. Everything is drawn inside
   drawPR's own picture, only when it redraws. UI.pnfX=false brings the old look back. ===== */
const PNF={sel:'#fff3cf',rc:{}};
function pnfOn(){return UI.pnfX!==false}
function pnfNote(g,n,x,y,nw,col){const B=lfPx(g,x,y+1,nw,PR.rh-2),p=B.p,r=Math.min(3,B.h/2,B.w/2);g.fillStyle=col;
  if(B.w<=4*p){g.globalAlpha=.55+.45*n.v;g.fillRect(B.x,B.y,B.w,B.h);return}
  g.globalAlpha=.16+.5*n.v;rr(g,B.x,B.y,B.w,B.h,r);g.fill();g.globalAlpha=.9;g.strokeStyle=col;g.lineWidth=p;rr(g,B.x+p/2,B.y+p/2,B.w-p,B.h-p,r);g.stroke();
  if(B.w>=9){g.globalAlpha=1;g.beginPath();if(g.roundRect)g.roundRect(B.x,B.y,3,B.h,[r,0,0,r]);else g.rect(B.x,B.y,3,B.h);g.fill()}}
function pnfSel(g,n,x,y,nw){const B=lfPx(g,x,y+1,nw,PR.rh-2);g.fillStyle=PNF.sel;if(n.m)g.globalAlpha=.42;rr(g,B.x,B.y,B.w,B.h,Math.min(3,B.h/2,B.w/2));g.fill();g.globalAlpha=1}
function pnfMuted(g,x,y,nw){const B=lfPx(g,x,y+1,nw,PR.rh-2),p=B.p;g.strokeStyle='rgba(138,142,156,.6)';g.lineWidth=p;rr(g,B.x+p/2,B.y+p/2,Math.max(p,B.w-p),B.h-p,Math.min(3,B.h/2,B.w/2));g.stroke()}
function pnfTxt(n){return n.sel?'rgba(8,9,12,.78)':n.m?'#8a8e9c':'rgba(255,255,255,.9)'}
function pnfDot(g,n,x,y,nw){if(nw<9||PR.rh<7)return;g.fillStyle=n.sel?'rgba(8,9,12,.45)':'rgba(255,255,255,.5)';g.beginPath();g.arc(x+nw-5.5,y+PR.rh/2,Math.min(1.8,PR.rh/7),0,7);g.fill()}
/* the light: a neighbour within about five rows of a selected note gets a highlight on the edge that faces it, brightest opposite the note's middle */
function pnfLit(g,x,y,nw){const D=Math.max(70,PR.rh*5),h=PR.rh-2,y0=y+1;let T=0,Bo=0,L=0,R=0,tc=0,bc=0;
  for(const[sx,sy,sw] of PRVL.r){const ly=sy+1,dy=Math.max(0,ly-(y0+h),y0-(ly+h));if(dy>=D)continue;const dx=Math.max(0,sx-(x+nw),x-(sx+sw)),d=Math.hypot(dx,dy);if(d>=D||d===0)continue;const k=Math.pow(1-d/D,1.6);
    if(dy>0){const q=k*(dx>0?.6:1);if(ly<y0){if(q>T){T=q;tc=sx+sw/2}}else if(q>Bo){Bo=q;bc=sx+sw/2}}
    if(dx>0){const q=k*(dy>0?.6:1);if(sx<x){if(q>L)L=q}else if(q>R)R=q}}
  if(T<.04&&Bo<.04&&L<.04&&R<.04)return;const B=lfPx(g,x,y0,nw,h),th=Math.max(1,Math.round(1.6/B.p))*B.p,A=q=>Math.min(1,q*1.5).toFixed(3),C='rgba(255,246,216,';
  const hz=(q,c,yy)=>{if(q<.04||B.w<4)return;c=Math.max(B.x,Math.min(B.x+B.w,c));const gr=g.createLinearGradient(c-D,0,c+D,0),a=A(q);gr.addColorStop(0,C+'0)');gr.addColorStop(.5,C+a+')');gr.addColorStop(1,C+'0)');g.fillStyle=gr;g.fillRect(B.x+1,yy,B.w-2,th)};
  hz(T,tc,B.y);hz(Bo,bc,B.y+B.h-th);if(L>=.04){g.fillStyle=C+A(L)+')';g.fillRect(B.x,B.y+1,th,B.h-2)}if(R>=.04){g.fillStyle=C+A(R)+')';g.fillRect(B.x+B.w-th,B.y+1,th,B.h-2)}}
/* the grid */
function pnfGridMode(DQ,sc){const u=UI.pnfGrid;if(u==='bands'||u==='keys')return u;if(u==='lanes')return sc?'lanes':'keys';return DQ.drum?'bands':sc?'lanes':'keys'}
function pnfRootCol(c){if(PNF.rc[c])return PNF.rc[c];let o='#1c2a23';const m=/^#([0-9a-f]{6})$/i.exec(c||'');if(m){const v=parseInt(m[1],16),b=[0x19,0x1a,0x21],k=.14;o='rgb('+[v>>16&255,v>>8&255,v&255].map((q,i)=>Math.round(b[i]+(q-b[i])*k)).join(',')+')'}return PNF.rc[c]=o}
function pnfRow(DQ,deg,blk,sc){const m=pnfGridMode(DQ,sc);if(m==='bands')return'#131317';if(m==='lanes')return!sc.includes(deg)?'#0d0d11':deg===0?pnfRootCol(DQ.t.color):'#191a21';return blk?'#101014':'#18181d'}
function pnfBands(g,DQ,w,gh){if(!pnfOn()||pnfGridMode(DQ,SCALES[PR.scale])!=='bands')return;g.fillStyle='rgba(255,255,255,.04)';const bw=4*PR.ppb;
  for(let i=Math.max(0,Math.floor(PR.x/4));;i++){const x=KEYW+(i*4-PR.x)*PR.ppb;if(x>w)break;if(i%2)g.fillRect(Math.max(KEYW,x),PRUL,x+bw-Math.max(KEYW,x),gh-PRUL)}
  if(PR.rh>=8){g.fillStyle='rgba(255,255,255,.045)';for(let p=Math.min(127,127-Math.floor(PR.y/PR.rh));p>=0;p--){const y=py(p);if(y>gh)break;g.fillRect(KEYW,Math.round(y)-.5,w-KEYW,1)}}}
/* ===== end task PNF 2 ===== */
