//@@ function asSkin( @@ function asSheen(
function asSkin(c,p,y0,y1,lift){c.save();asBlob(c,p);const g=c.createLinearGradient(0,y0,0,y1);g.addColorStop(0,lift?'#2e3954':'#1c2335');g.addColorStop(.1,lift?'#19213a':'#111624');g.addColorStop(.45,lift?'#0d111c':'#0a0d16');g.addColorStop(1,'#05060a');
  c.fillStyle=g;c.fill();c.clip();asBlur(c,5);c.lineWidth=6;c.strokeStyle='rgba(150,180,240,.45)';c.translate(0,5);asBlob(c,p);c.stroke();
  c.translate(0,-12);c.lineWidth=12;c.strokeStyle='rgba(0,0,0,.8)';asBlob(c,p);c.stroke();c.restore()}
/* task PCR: the deck is a round landing pad seen from the pilot's seat: rings round the reactor and spokes out of it, flattened by the view,
   fading with the distance. Drawn once into the still picture. */
function asFloor(c,g){const q=g.re,p=g.sk[1],cx=q.x,cy=q.y+q.r*.12,F=.3;c.save();asBlob(c,p);c.clip();
  let gr=c.createRadialGradient(cx,cy,q.r*.6,cx,cy,g.W*.6);gr.addColorStop(0,'rgba(70,120,210,.20)');gr.addColorStop(.35,'rgba(40,70,140,.08)');gr.addColorStop(1,'rgba(0,0,0,0)');
  c.save();c.translate(cx,cy);c.scale(1,F*1.5);c.translate(-cx,-cy);c.fillStyle=gr;c.fillRect(-g.W,-g.H*3,g.W*3,g.H*8);c.restore();
  c.lineWidth=.7;for(let i=1;i<=7;i++){const rx=q.r*(1.25+i*i*.21+i*.5);c.strokeStyle='rgba(125,170,250,'+(.15-i*.014).toFixed(3)+')';c.beginPath();c.ellipse(cx,cy,rx,rx*F,0,0,TAU);c.stroke()}
  for(let i=0;i<24;i++){const a=(i+.5)/24*TAU,r0=q.r*1.96,r1=g.W;c.strokeStyle='rgba(125,170,250,'+(i%2?.05:.09)+')';c.beginPath();c.moveTo(cx+Math.cos(a)*r0,cy+Math.sin(a)*r0*F);c.lineTo(cx+Math.cos(a)*r1,cy+Math.sin(a)*r1*F);c.stroke()}
  /* landing marks on the second ring */
  c.fillStyle='rgba(150,205,255,.34)';for(let i=0;i<12;i++){const a=i/12*TAU,rx=q.r*2.66;c.beginPath();c.ellipse(cx+Math.cos(a)*rx,cy+Math.sin(a)*rx*F,1.5,.7,0,0,TAU);c.fill()}
  c.restore()}
/* the reactor stands on a low metal ring: its wall is lit from the upper left, a row of small lights runs round it */
function asPed(c,q){const rx=q.r*1.24,ry=q.r*.27,y=q.y+q.r*.05,t=q.r*.17;c.save();
  c.save();asBlur(c,5);c.fillStyle='rgba(0,0,0,.75)';c.beginPath();c.ellipse(q.x,y+t+3,rx*1.1,ry*1.2,0,0,TAU);c.fill();c.restore();
  let gr=c.createLinearGradient(q.x-rx,0,q.x+rx,0);gr.addColorStop(0,'#0a0d16');gr.addColorStop(.22,'#39486c');gr.addColorStop(.42,'#1f2840');gr.addColorStop(.8,'#0b0e17');gr.addColorStop(1,'#151b2b');
  c.beginPath();c.moveTo(q.x-rx,y);c.lineTo(q.x-rx,y+t);c.ellipse(q.x,y+t,rx,ry,0,Math.PI,0,true);c.lineTo(q.x+rx,y);c.ellipse(q.x,y,rx,ry,0,0,Math.PI,false);c.closePath();c.fillStyle=gr;c.fill();
  c.strokeStyle='rgba(0,0,0,.6)';c.lineWidth=.8;c.beginPath();c.ellipse(q.x,y+t,rx,ry,0,.05,Math.PI-.05);c.stroke();
  gr=c.createLinearGradient(0,y-ry,0,y+ry);gr.addColorStop(0,'#1a2136');gr.addColorStop(1,'#323e5e');c.beginPath();c.ellipse(q.x,y,rx,ry,0,0,TAU);c.fillStyle=gr;c.fill();c.strokeStyle='rgba(175,205,255,.42)';c.lineWidth=.8;c.stroke();
  c.beginPath();c.ellipse(q.x,q.y,q.r*1.03,q.r*.21,0,0,TAU);c.fillStyle='#03040a';c.fill();c.strokeStyle='rgba(0,0,0,.8)';c.stroke();
  for(let i=0;i<9;i++){const a=Math.PI*(.1+.8*i/8),x=q.x+Math.cos(a)*rx,yy=y+Math.sin(a)*ry+t*.55;c.fillStyle='rgba(99,204,255,.16)';c.beginPath();c.arc(x,yy,2.2,0,TAU);c.fill();c.fillStyle='rgba(170,230,255,.8)';c.beginPath();c.arc(x,yy,.8,0,TAU);c.fill()}
  c.restore()}
//@@ function asHollow( @@ function asCaps(
function asHollow(c,x,y,rx,ry){c.save();asBlur(c,7);c.fillStyle='rgba(0,0,0,.6)';c.beginPath();c.ellipse(x,y-2,rx,ry,0,0,TAU);c.fill();
  c.strokeStyle='rgba(140,170,240,.28)';c.lineWidth=4;c.beginPath();c.ellipse(x,y+3,rx,ry,0,.25,Math.PI-.25);c.stroke();c.restore()}
/* task PCR: a bay is a round screen sunk into the deck behind a metal ring: the ring catches the light on its upper left, the glass lies
   below it in the shadow of the upper wall, the lower wall and the glass take a faint reflection */
function asWell(c,x,y,r){c.save();
  c.save();asBlur(c,3);c.fillStyle='rgba(0,0,0,.7)';c.beginPath();c.arc(x,y+2.5,r+3.5,0,TAU);c.fill();c.restore();
  let g=c.createLinearGradient(x-r,y-r,x+r,y+r);g.addColorStop(0,'#7686b2');g.addColorStop(.3,'#2a3450');g.addColorStop(.68,'#0b0e17');g.addColorStop(1,'#34405f');c.fillStyle=g;c.beginPath();c.arc(x,y,r+2.8,0,TAU);c.fill();
  c.strokeStyle='rgba(0,0,0,.7)';c.lineWidth=.6;c.stroke();
  g=c.createRadialGradient(x,y+r*.4,r*.1,x,y,r);g.addColorStop(0,'#0e1424');g.addColorStop(1,'#03040a');c.fillStyle=g;c.beginPath();c.arc(x,y,r,0,TAU);c.fill();c.clip();
  c.save();asBlur(c,3);c.lineWidth=7;c.strokeStyle='rgba(0,0,0,.92)';c.beginPath();c.arc(x,y+4.5,r+1.5,0,TAU);c.stroke();c.restore();
  c.strokeStyle='rgba(150,185,245,.30)';c.lineWidth=1;c.beginPath();c.arc(x,y-.9,r,.3,Math.PI-.3);c.stroke();
  c.fillStyle='rgba(200,225,255,.045)';c.beginPath();c.ellipse(x-r*.22,y-r*.5,r*.6,r*.24,-.35,0,TAU);c.fill();
  c.restore()}
//@@ function asDome( @@ function asLab(
/* task PCR: the dome is glass: dark and clear in the middle, brighter towards its edge where the glass is seen at a slant. Its window
   reflection (asGloss) is drawn over the light inside, in the reactor's zone. */
function asDome(c,g){const x=g.x,y=g.y,r=g.r;c.save();asDomePath(c,g);
  const gr=c.createRadialGradient(x,y-r*.22,r*.15,x,y-r*.1,r*1.04);gr.addColorStop(0,'rgba(8,12,26,.72)');gr.addColorStop(.62,'rgba(16,26,54,.6)');gr.addColorStop(.9,'rgba(60,98,180,.42)');gr.addColorStop(1,'rgba(160,205,255,.62)');
  c.fillStyle=gr;c.fill();c.lineWidth=1;c.strokeStyle='rgba(165,205,255,.6)';c.stroke();c.restore()}
function asGloss(c,q){const r=q.r;c.globalAlpha=1;c.fillStyle='rgba(225,240,255,.17)';c.beginPath();c.ellipse(q.x-r*.42,q.y-r*.6,r*.21,r*.075,-.75,0,TAU);c.fill();
  c.fillStyle='rgba(235,246,255,.5)';c.beginPath();c.ellipse(q.x-r*.5,q.y-r*.67,r*.06,r*.028,-.75,0,TAU);c.fill();
  c.strokeStyle='rgba(170,210,255,.26)';c.lineWidth=1;c.beginPath();c.arc(q.x,q.y,r-2.4,-.62,-.08);c.stroke()}
/* a jagged spark from one point to another (the reactor's own random numbers, so nothing is made per frame) */
function asBolt(c,x0,y0,x1,y1,j,n){const dx=x1-x0,dy=y1-y0,L=Math.sqrt(dx*dx+dy*dy)||1,nx=-dy/L,ny=dx/L;c.beginPath();c.moveTo(x0,y0);
  for(let i=1;i<n;i++){const t=i/n,o=(asRand()-.5)*j*(1.15-Math.abs(t-.5)*1.3);c.lineTo(x0+dx*t+nx*o,y0+dy*t+ny*o)}c.lineTo(x1,y1);c.stroke()}
//@@ function asCryPath( @@ /* a pill moulded into the skin
/* task PCR: a crystal is a six-sided column with a point, seen a little from above: two faces and two roof faces show. The light inside
   stands as high as the value; the left face is lit by the room, the right one lies in shade (and is lit by the reactor when it fires). */
function asCryPath(c,w,h){const by=.07*h;c.beginPath();c.moveTo(-.5*w,0);c.lineTo(-.06*w,by);c.lineTo(.5*w,0);c.lineTo(.5*w,-.64*h);c.lineTo(.04*w,-h);c.lineTo(-.5*w,-.6*h);c.closePath()}
function asCry(c,x,y,w,h,v,hot){c.save();c.translate(x,y);const L=-.5*w,M=-.06*w,R=.5*w,by=.07*h,sl=-.6*h,sm=-.54*h,sr=-.64*h,ax=.04*w;
  c.globalAlpha=(hot?.3:.12)+.5*v;c.drawImage(asSp[hot?0:1],-w*1.3,-w*.75,w*2.6,w*1.3);c.globalAlpha=1;
  asCryPath(c,w,h);c.fillStyle='rgba(13,17,30,.96)';c.fill();c.save();c.clip();
  const yl=by-(h+by)*v;
  if(v>.001){const g=c.createLinearGradient(0,by,0,yl-by);g.addColorStop(0,hot?'#b8ecff':'#e4dcff');g.addColorStop(.35,hot?BLUE:LILAC);g.addColorStop(1,hot?'rgba(99,204,255,.5)':'rgba(196,181,255,.46)');c.fillStyle=g;
    c.beginPath();c.moveTo(L,yl-by);c.lineTo(M,yl);c.lineTo(R,yl-by);c.lineTo(R,by);c.lineTo(L,by);c.closePath();c.fill()}
  c.fillStyle='rgba(0,0,10,.38)';c.beginPath();c.moveTo(M,by);c.lineTo(R,0);c.lineTo(R,sr);c.lineTo(M,sm);c.fill();
  c.fillStyle='rgba(0,0,10,.22)';c.beginPath();c.moveTo(M,sm);c.lineTo(R,sr);c.lineTo(ax,-h);c.fill();
  c.fillStyle='rgba(255,255,255,.15)';c.beginPath();c.moveTo(L,sl);c.lineTo(M,sm);c.lineTo(ax,-h);c.fill();
  const g2=c.createLinearGradient(L,0,M,0);g2.addColorStop(0,'rgba(255,255,255,.2)');g2.addColorStop(.45,'rgba(255,255,255,.03)');g2.addColorStop(1,'rgba(255,255,255,0)');c.fillStyle=g2;c.fillRect(L,sl,M-L,by-sl);
  if(v>.001){c.strokeStyle='rgba(255,255,255,.9)';c.lineWidth=1;c.beginPath();c.moveTo(L,yl-by);c.lineTo(M,yl);c.lineTo(R,yl-by);c.stroke()}
  c.restore();
  c.lineWidth=.6;c.strokeStyle='rgba(215,228,255,.34)';c.beginPath();c.moveTo(M,by);c.lineTo(M,sm);c.moveTo(L,sl);c.lineTo(M,sm);c.lineTo(R,sr);c.moveTo(M,sm);c.lineTo(ax,-h);c.stroke();
  asCryPath(c,w,h);c.lineWidth=hot?1.1:.8;c.strokeStyle=hot?'rgba(170,230,255,.98)':'rgba(205,215,255,.55)';c.stroke();c.restore()}
/* the reactor's light on a crystal: the face that looks at the reactor takes its colour (drawn in the light layer, added to what is there) */
function asCryLit(c,q,left,a,col){const w=q.w,h=q.h,by=.07*h;c.save();c.translate(q.x,q.y);c.globalAlpha=a;c.fillStyle=col;c.beginPath();
  if(left){c.moveTo(-.5*w,0);c.lineTo(-.06*w,by);c.lineTo(-.06*w,-.54*h);c.lineTo(.04*w,-h);c.lineTo(-.5*w,-.6*h)}else{c.moveTo(-.06*w,by);c.lineTo(.5*w,0);c.lineTo(.5*w,-.64*h);c.lineTo(.04*w,-h);c.lineTo(-.06*w,-.54*h)}
  c.closePath();c.fill();c.restore()}
/* task PCR: a dial is a small round screen sunk into the panel (the same look as the dials of every device): a dark floor in the shadow of its
   upper wall, a lit lower wall, the value as a lit arc on the screen */
function asKnob(c,x,y,r,v,hot,bi){const R=r+4.4;if(hot){c.globalAlpha=.4;c.drawImage(asSp[0],x-R*1.25,y-R*1.25,R*2.5,R*2.5);c.globalAlpha=1}
  c.fillStyle='rgba(255,255,255,.15)';c.beginPath();c.arc(x,y+.8,R,0,TAU);c.fill();
  let g=c.createRadialGradient(x,y+R*.3,R*.1,x,y,R);g.addColorStop(0,'#1e2330');g.addColorStop(.6,'#141722');g.addColorStop(1,'#0a0b11');c.fillStyle=g;c.beginPath();c.arc(x,y,R,0,TAU);c.fill();
  g=c.createLinearGradient(0,y-R,0,y+R);g.addColorStop(0,'rgba(0,0,0,.8)');g.addColorStop(.32,'rgba(0,0,0,0)');g.addColorStop(.84,'rgba(150,175,230,0)');g.addColorStop(1,'rgba(150,175,230,.24)');c.fillStyle=g;c.fill();
  c.lineWidth=.7;c.strokeStyle='rgba(0,0,0,.85)';c.stroke();
  const a0=.75*Math.PI,a=a0+1.5*Math.PI*v,am=bi?a0+.75*Math.PI:a0;c.lineWidth=2;c.lineCap='round';c.strokeStyle='rgba(70,80,108,.55)';c.beginPath();c.arc(x,y,r+.6,a0,a0+1.5*Math.PI);c.stroke();
  c.strokeStyle=hot?'#9fe2ff':LILAC;c.beginPath();c.arc(x,y,r+.6,Math.min(am,a),Math.max(am,a)+.001);c.stroke();
  c.strokeStyle='#eef2ff';c.lineWidth=1.6;c.beginPath();c.moveTo(x+Math.cos(a)*r*.18,y+Math.sin(a)*r*.18);c.lineTo(x+Math.cos(a)*r*.66,y+Math.sin(a)*r*.66);c.stroke()}
//@@ function asPill( @@ function asModeShape(
function asPill(c,x,y,w,h,on,hot,t){asCaps(c,x-w/2,y-h/2+1,w,h);c.fillStyle='rgba(0,0,0,.5)';c.fill();asCaps(c,x-w/2,y-h/2,w,h);const g=c.createLinearGradient(0,y-h/2,0,y+h/2);g.addColorStop(0,on?'#2b628f':'#2b3450');g.addColorStop(.5,on?'#15395a':'#151a29');g.addColorStop(1,on?'#0c2238':'#090b12');c.fillStyle=g;c.fill();
  c.lineWidth=on||hot?1.2:.8;c.strokeStyle=hot?BLUE:on?'rgba(120,205,255,.85)':'rgba(150,165,205,.45)';c.stroke();
  c.strokeStyle='rgba(255,255,255,'+(on?.3:.14)+')';c.lineWidth=.7;c.beginPath();c.moveTo(x-w/2+h*.45,y-h/2+1.3);c.lineTo(x+w/2-h*.45,y-h/2+1.3);c.stroke();
  if(t)asLab(c,t,x,y+.5,'center',on?'#e6f6ff':INK);else{c.fillStyle=on?'#bfeaff':'#59627c';c.beginPath();c.arc(x+(on?w/2-h/2:-w/2+h/2),y,h*.26,0,TAU);c.fill();if(on){c.globalAlpha=.6;c.drawImage(asSp[0],x+w/2-h/2-h*.6,y-h*.6,h*1.2,h*1.2);c.globalAlpha=1}}}
/* task PCR: a round push button with a domed glass cap, lit from inside when it is on */
function asCap(c,x,y,r,on,hot){c.fillStyle='rgba(0,0,0,.6)';c.beginPath();c.arc(x,y+1.6,r+1.4,0,TAU);c.fill();
  if(on||hot){c.globalAlpha=on?.6:.3;c.drawImage(asSp[0],x-r*1.38,y-r*1.38,r*2.76,r*2.76);c.globalAlpha=1}
  const g=c.createRadialGradient(x-r*.35,y-r*.5,r*.08,x,y,r);if(on){g.addColorStop(0,'#b5e9ff');g.addColorStop(.45,'#3792cc');g.addColorStop(1,'#0e3050')}else{g.addColorStop(0,'#515e80');g.addColorStop(.5,'#1c2338');g.addColorStop(1,'#080a11')}
  c.beginPath();c.arc(x,y,r,0,TAU);c.fillStyle=g;c.fill();c.lineWidth=on||hot?1.3:.8;c.strokeStyle=on?'#9fe2ff':hot?BLUE:'rgba(150,165,205,.45)';c.stroke();
  c.fillStyle='rgba(255,255,255,'+(on?.42:.2)+')';c.beginPath();c.ellipse(x-r*.3,y-r*.55,r*.36,r*.15,-.5,0,TAU);c.fill()}
//@@ function asGeo( @@ function asBase(
/* task PCR: the compact layout is wider (640 x 300; without the tray 640 x 232) */
function asGeo(cp){return cp?{W:640,H:300,fs:10,kr:10,cp:1,
  re:{x:320,y:160,r:36},ho:{x:238,y:4,w:164,h:60},fp:{x:320,y:38},hr:{x:320,y:70,rx:62,ry:5},
  bay:[{x:66,y:176,r:29},{x:320,y:207,r:21},{x:574,y:176,r:29}],bl:[{x:66,y:216},{x:290,y:226,al:'right'},{x:574,y:216}],
  em:{x:320,y:98,rx:84,ry:20},tx:{x:14,y:56,w:200,h:22},ti:{x:14,y:82,w:200,h:16},co:{x:522,y:0,w:62,h:74},ab:{x:522,y:90,r:12},
  cry:[{id:'charge',x:218,y:200,w:18,h:44},{id:'half',x:258,y:190,w:18,h:42},{id:'stab',x:382,y:190,w:18,h:42},{id:'focus',x:422,y:200,w:18,h:44},
       {id:'a1amt',x:140,y:166,w:16,h:40},{id:'a2amt',x:358,y:228,w:13,h:26,lx:369,ly:222,al:'left'},{id:'a3amt',x:500,y:166,w:16,h:40}],
  kn:[{id:'level',x:604,y:26},{id:'e115',x:604,y:80}],sw:[],
  md:[0,1,2,3,4,5].map(i=>({x:27+i*35,y:20,r:12})),
  sk:[[-40,150,125,122,320,112,515,122,680,150,680,360,-40,360],[-40,172,115,138,320,128,525,138,680,172,680,360,-40,360]],
  tr:{x:8,y:236,w:624,h:60,n:8},sec:[]}
 :{W:900,H:420,fs:9.5,kr:11,cp:0,
  re:{x:450,y:234,r:50},ho:{x:320,y:8,w:260,h:92},fp:{x:450,y:58},hr:{x:450,y:106,rx:96,ry:7},
  bay:[{x:128,y:292,r:36},{x:450,y:306,r:30},{x:772,y:292,r:36}],bl:[{x:128,y:338},{x:450,y:346},{x:772,y:338}],
  em:{x:450,y:138,rx:112,ry:30},tx:{x:592,y:40,w:198,h:28},ti:{x:592,y:74,w:198,h:18},co:{x:846,y:0,w:80,h:118},ab:{x:846,y:132,r:15},
  cry:[{id:'charge',x:330,y:268,w:24,h:62},{id:'half',x:372,y:258,w:24,h:58},{id:'stab',x:528,y:258,w:24,h:58},{id:'focus',x:570,y:268,w:24,h:62},
       {id:'a1amt',x:206,y:262,w:22,h:54},{id:'a2amt',x:502,y:334,w:18,h:44},{id:'a3amt',x:694,y:262,w:22,h:54}],
  kn:[{id:'a1',x:186,y:318},{id:'fiss',x:252,y:304},{id:'fus',x:298,y:312},{id:'e115',x:346,y:318},{id:'a2',x:398,y:300},
      {id:'ipos',x:554,y:318},{id:'space',x:602,y:312},{id:'level',x:648,y:304},{id:'a3',x:714,y:318}],
  sw:[{id:'belly',x:668,y:134}],
  md:[{x:50,y:118,r:14},{x:94,y:98,r:14},{x:140,y:84,r:14},{x:188,y:76,r:14},{x:236,y:72,r:14},{x:284,y:74,r:14}],
  sk:[[-60,256,170,202,450,182,730,202,960,256,960,520,-60,520],[-60,284,150,226,450,208,750,226,960,284,960,520,-60,520]],
  tr:{x:20,y:354,w:860,h:62,n:12},sec:[['Mode',34,50,3],['Hologram',556,104,19],['Emitters',574,134,25],['Transmission',596,30,12],['Reactor',420,262,7]]}}
//@@ function asBase( @@ function asStripStill(
/* task PCR (Ilja, 12 Dec 2026: "redo the whole graphic screen ... really good and 3D ... lighting reacting to each other"): the still picture.
   One scene with depth: the hull curving away behind, a round deck seen from the seat, the reactor on its ring in the middle with the glass
   plate of the emitters floating over it, the three bays as screens sunk into the deck, crystals standing on it. The room's own light comes
   from the upper left; everything the sound lights is added in the light layers (asBeams, the zones). */
function asBase(c,g){const W=g.W,H=g.H,q=g.re,s0=g.sk[0],s1=g.sk[1];
  let gr=c.createLinearGradient(0,0,0,H);gr.addColorStop(0,'#02030a');gr.addColorStop(.55,'#070a15');gr.addColorStop(1,'#0b0e18');c.fillStyle=gr;c.fillRect(-300,-300,W+600,H+600);
  gr=c.createRadialGradient(q.x,s1[5]+6,8,q.x,s1[5]+6,W*.5);gr.addColorStop(0,'rgba(70,110,200,.28)');gr.addColorStop(.45,'rgba(35,55,115,.10)');gr.addColorStop(1,'rgba(0,0,0,0)');c.fillStyle=gr;c.fillRect(-300,-300,W+600,H+600);
  /* the hull's ribs: each a strut with a shadow under it and a lit upper edge; faint seams run up to the pole */
  for(let i=0;i<5;i++){const rx=W*(.22+i*.166),ry=H*(.78+i*.086);c.strokeStyle='rgba(0,0,0,.55)';c.lineWidth=3;c.beginPath();c.ellipse(W/2,H*.7+1.6,rx,ry,0,Math.PI,TAU);c.stroke();
    c.strokeStyle='rgba(120,145,215,.18)';c.lineWidth=1;c.beginPath();c.ellipse(W/2,H*.7,rx,ry,0,Math.PI,TAU);c.stroke()}
  c.strokeStyle='rgba(110,135,205,.07)';c.lineWidth=1;for(let k=-7;k<=7;k++){if(!k)continue;c.beginPath();c.moveTo(W/2+k*W*.012,-H*.3);c.quadraticCurveTo(W/2+k*W*.07,H*.25,W/2+k*W*.09,H*.75);c.stroke()}
  asSkin(c,s0,s0[5]+10,g.H,0);asSkin(c,s1,s1[5]+20,g.H+10,1);
  c.save();asBlob(c,s1);c.clip();asBlur(c,1.2);c.strokeStyle='rgba(190,215,255,.34)';c.lineWidth=1.2;c.translate(0,2.5);asBlob(c,s1);c.stroke();c.restore();
  asFloor(c,g);
  asSheen(c,g.W*.33,s1[5]+62,g.W*.16,g.H*.02,-.08,.08);asSheen(c,g.W*.71,s1[5]+84,g.W*.13,g.H*.018,.1,.06);
  for(const b of g.bay)asHollow(c,b.x,b.y,b.r*1.6,b.r*1.25);
  for(const b of g.bay)asWell(c,b.x,b.y,b.r);
  asSlot(c,g.tr);
  /* each crystal stands on the deck: a soft dark foot under it */
  c.save();asBlur(c,2.5);c.fillStyle='rgba(0,0,0,.7)';for(const k of g.cry){c.beginPath();c.ellipse(k.x+1.5,k.y+2,k.w*.8,k.w*.24,0,0,TAU);c.fill()}c.restore();
  asPed(c,q);
  /* the glass plate of the emitters, floating over the reactor: it has a thickness, a lit rim and a scale round its edge */
  {const e=g.em,th=3;c.save();asBlur(c,6);c.fillStyle='rgba(99,204,255,.08)';c.beginPath();c.ellipse(e.x,e.y+th+6,e.rx*.9,e.ry*.9,0,0,TAU);c.fill();c.restore();
    c.beginPath();c.moveTo(e.x-e.rx,e.y);c.lineTo(e.x-e.rx,e.y+th);c.ellipse(e.x,e.y+th,e.rx,e.ry,0,Math.PI,0,true);c.lineTo(e.x+e.rx,e.y);c.ellipse(e.x,e.y,e.rx,e.ry,0,0,Math.PI,false);c.closePath();
    gr=c.createLinearGradient(e.x-e.rx,0,e.x+e.rx,0);gr.addColorStop(0,'rgba(150,205,255,.10)');gr.addColorStop(.3,'rgba(175,225,255,.42)');gr.addColorStop(.6,'rgba(120,180,255,.14)');gr.addColorStop(1,'rgba(150,205,255,.24)');c.fillStyle=gr;c.fill();
    c.beginPath();c.ellipse(e.x,e.y,e.rx,e.ry,0,0,TAU);gr=c.createRadialGradient(e.x-e.rx*.3,e.y-e.ry*.5,4,e.x,e.y,e.rx);gr.addColorStop(0,'rgba(150,205,255,.17)');gr.addColorStop(1,'rgba(50,90,170,.05)');c.fillStyle=gr;c.fill();
    c.lineWidth=1;c.strokeStyle='rgba(165,215,255,.55)';c.stroke();
    c.strokeStyle='rgba(150,205,255,.15)';c.lineWidth=.7;c.beginPath();c.ellipse(e.x,e.y,e.rx*.5,e.ry*.5,0,0,TAU);c.moveTo(e.x-e.rx,e.y);c.lineTo(e.x+e.rx,e.y);c.moveTo(e.x,e.y-e.ry);c.lineTo(e.x,e.y+e.ry);c.stroke();
    c.strokeStyle='rgba(165,215,255,.4)';c.beginPath();for(let i=0;i<32;i++){const a=i/32*TAU,k=i%4?.95:.9;c.moveTo(e.x+Math.cos(a)*e.rx*k,e.y+Math.sin(a)*e.ry*k);c.lineTo(e.x+Math.cos(a)*e.rx,e.y+Math.sin(a)*e.ry)}c.stroke()}
  asDome(c,q);
  /* the hologram's stage: a ring that throws it up, faint scan lines where it stands */
  c.strokeStyle='rgba(99,204,255,.26)';c.lineWidth=1;c.beginPath();c.ellipse(g.hr.x,g.hr.y,g.hr.rx,g.hr.ry,0,0,TAU);c.stroke();
  c.strokeStyle='rgba(99,204,255,.10)';c.beginPath();c.ellipse(g.hr.x,g.hr.y,g.hr.rx*.62,g.hr.ry*.62,0,0,TAU);c.stroke();
  {const h=g.ho;gr=c.createLinearGradient(h.x,0,h.x+h.w,0);gr.addColorStop(0,'rgba(99,204,255,0)');gr.addColorStop(.5,'rgba(99,204,255,.055)');gr.addColorStop(1,'rgba(99,204,255,0)');c.fillStyle=gr;for(let y=h.y+3;y<h.y+h.h;y+=3)c.fillRect(h.x,y,h.w,.6)}
  asStripStill(c,g.tx);
  /* the pull's lamp under the roof and the edge of its cone */
  {const o=g.co;c.strokeStyle='rgba(99,204,255,.16)';c.lineWidth=1;c.setLineDash([2,4]);c.beginPath();c.moveTo(o.x-3,o.y+3);c.lineTo(o.x-o.w*.32,o.y+o.h);c.moveTo(o.x+3,o.y+3);c.lineTo(o.x+o.w*.32,o.y+o.h);c.stroke();c.setLineDash([]);
    gr=c.createLinearGradient(0,o.y,0,o.y+6);gr.addColorStop(0,'#3a4668');gr.addColorStop(1,'#0c0f18');c.fillStyle=gr;c.beginPath();c.ellipse(o.x,o.y+2,11,4,0,0,TAU);c.fill();c.strokeStyle='rgba(150,190,255,.4)';c.lineWidth=.7;c.stroke();
    c.fillStyle='rgba(170,230,255,.7)';c.beginPath();c.ellipse(o.x,o.y+3.4,5,1.5,0,0,TAU);c.fill()}
  for(const s of g.sec)asSec(c,s[0],s[1],s[2],s[3]);
  /* plain words (the bay names are buttons and are drawn with the controls) */
  for(const k of g.kn)asLab(c,asShort(k.id),k.x,k.y+g.kr+14);
  for(const k of g.sw)asLab(c,asShort(k.id),k.x,k.y+18);
  for(const k of g.cry)asLab(c,asShort(k.id),k.lx||k.x,k.ly||k.y+(g.cp?11:12),k.al);
  for(let i=0;i<6;i++)asLab(c,AS_MODES[i],g.md[i].x,g.md[i].y+g.md[i].r+(g.cp?9:10));
  asLab(c,'Abduct',g.ab.x,g.ab.y+g.ab.r+(g.cp?9:10))}
//@@ function asDrawCt( @@ function asCtl(
function asDrawCt(c,o){const g=G,id=o.id;
  switch(o.kind){
  case 'rt':{const p=asRt[o.k];asRoute(o.k,p);c.strokeStyle=AC[o.k];c.globalAlpha=asAct(o.k)?.2:.05;c.lineWidth=.8;c.beginPath();c.moveTo(p[0],p[1]);c.lineTo(p[2],p[3]);c.lineTo(p[4],p[5]);c.lineTo(p[6],p[7]);c.stroke();c.globalAlpha=1;break}
  case 'cry':asCry(c,o.q.x,o.q.y,o.q.w,o.q.h,asN(id),asIsHot(id));break;
  case 'kn':asKnob(c,o.cx,o.cy,o.r,asN(id),asIsHot(id),AS_P[id][1]<0&&AS_P[id][2]>0&&AS_P[id][1]===-AS_P[id][2]);if(o.lab)asLab(c,asShort(id),o.cx,o.cy+o.r+13);break;
  case 'sw':case 'ch':{const cd=AS_C[id];asPill(c,o.cx,o.cy,o.pw,15,cd[1]?o.kind==='sw'&&P[id]===1&&id!=='config':P[id]===1,asHot===id,cd[1]?(id==='iso'&&P.iso===AS_ISO?'Sample':cd[1][P[id]]):'');if(o.lab)asLab(c,asShort(id),o.cx,o.cy+o.r+13);break}
  case 'aim':{const l=P[id],t=l.length?asShort(l[0]).slice(0,9)+(l.length>1?' +'+(l.length-1):''):'none';asPill(c,o.cx,o.cy,o.pw,15,l.length>0,asHot===id,t);
    c.fillStyle=BLUE;c.beginPath();c.arc(o.cx-o.pw/2+1,o.cy,2.2,0,TAU);c.fill();asLab(c,asShort(id),o.cx,o.cy+o.r+13);break}
  case 'btn':asPill(c,o.cx,o.cy,o.pw,15,0,asHot===id,o.t);if(o.lab)asLab(c,o.lab,o.cx,o.cy+o.r+13);break;
  case 'tab':{const on=asStn===o.k,s=AS_ST[o.k];if(!g.cp){c.globalAlpha=on?1:.5;c.drawImage(asAtlas,s.g*48,0,48,48,o.x+2,o.cy-6,12,12);c.globalAlpha=1}
    asLab(c,g.cp&&s.s?s.s:s.n,g.cp?o.cx:o.x+17,o.cy,g.cp?'center':'left',on?'#bfeaff':MUT);if(on){c.fillStyle=BLUE;c.fillRect(o.x+2,o.cy+7,o.w-4,1.2)}
    if(asHot==='tab'+o.k){c.strokeStyle=BLUE;c.lineWidth=.8;asCaps(c,o.x,o.y,o.w,o.h);c.stroke()}break}
  case 'bay':{const b=g.bay[o.k];c.globalAlpha=asAct(o.k)?1:.35;if(o.k===0)asBendStill(c,b);else if(o.k===1)asLatStill(c,b);else asSweepStill(c,b);c.globalAlpha=1;
    if(asHot===id||asHot===o.id2){c.strokeStyle=BLUE;c.lineWidth=1.4;c.beginPath();c.arc(b.x,b.y,b.r-.8,0,TAU);c.stroke()}break}
  case 'bsel':{const on=asAct(o.k);asLab(c,AS_BN[o.k],o.lx,o.cy,o.al,asHot===o.id?'#ffffff':on?AC[o.k]:MUT);if(P.config===0&&on){c.fillStyle=AC[o.k];c.fillRect(o.x+2,o.cy+7,o.w-4,1.2)}break}
  case 'dome':{/* Element 115: a three-sided rod of fuel sinks point first into the reactor as the value rises; above 100 % it is white hot (critical) */
    const r=g.re,d=P.e115/150,ty=r.y-r.r*1.02+d*r.r*.62,w=r.r*.15,h=r.r*.36,cr=P.e115>100;
    if(asHot==='half'||asHot==='charge'||asHot==='e115'){c.strokeStyle=BLUE;c.lineWidth=1.4;c.globalAlpha=.9;c.beginPath();c.arc(r.x,r.y,r.r-.7,Math.PI,0);c.stroke();c.globalAlpha=1}
    c.globalAlpha=.25+.55*d;c.drawImage(asSp[cr?6:5],r.x-h,ty-h*1.2,h*2,h*2);c.globalAlpha=1;
    let gr=c.createLinearGradient(0,ty-h,0,ty);gr.addColorStop(0,cr?'rgba(255,214,160,.7)':'rgba(255,150,70,.45)');gr.addColorStop(1,cr?'#ffffff':'#ffc089');c.fillStyle=gr;c.beginPath();c.moveTo(r.x-w,ty-h);c.lineTo(r.x+w*.15,ty-h+w*.4);c.lineTo(r.x,ty);c.closePath();c.fill();
    gr=c.createLinearGradient(0,ty-h,0,ty);gr.addColorStop(0,cr?'rgba(255,170,100,.55)':'rgba(205,92,28,.4)');gr.addColorStop(1,cr?'#ffe6c0':'#e2843f');c.fillStyle=gr;c.beginPath();c.moveTo(r.x+w*.15,ty-h+w*.4);c.lineTo(r.x+w,ty-h);c.lineTo(r.x,ty);c.closePath();c.fill();
    c.fillStyle=cr?'#fff6e4':'rgba(255,205,160,.8)';c.beginPath();c.moveTo(r.x-w,ty-h);c.lineTo(r.x+w,ty-h);c.lineTo(r.x+w*.15,ty-h+w*.4);c.closePath();c.fill();
    c.strokeStyle=asHot==='e115'?BLUE:cr?'#fff3d8':'rgba(255,200,150,.8)';c.lineWidth=cr?1.1:.7;c.beginPath();c.moveTo(r.x-w,ty-h);c.lineTo(r.x+w,ty-h);c.lineTo(r.x,ty);c.closePath();c.stroke();
    if(P.iso===AS_ISO){c.strokeStyle='rgba(140,215,255,.7)';c.lineWidth=.8;c.setLineDash([2,2]);c.beginPath();c.ellipse(r.x,r.y-2,r.r*.5,r.r*.07,0,0,TAU);c.stroke();c.setLineDash([])}break}
  case 'em':{/* an emitter is a small ball of light standing on the plate, with its glow lying on the glass under it */
    const k=o.k,act=asAct(k),hot=asHot===id||asHot===o.id2;asEm(k);c.globalAlpha=act?.55:.16;c.drawImage(asSp[k+2],asEx-11,asEy-5,22,13);
    c.globalAlpha=act?1:.45;const gr=c.createRadialGradient(asEx-1.3,asEy-3.7,.3,asEx,asEy-2,4.3);gr.addColorStop(0,'#ffffff');gr.addColorStop(.4,AC[k]);gr.addColorStop(1,'rgba(12,16,32,.85)');c.fillStyle=gr;c.beginPath();c.arc(asEx,asEy-2,4.1,0,TAU);c.fill();
    c.strokeStyle=hot?BLUE:'rgba(255,255,255,.7)';c.lineWidth=hot?1.4:.8;c.beginPath();c.ellipse(asEx,asEy+1.6,7.6,2.7,0,0,TAU);c.stroke();c.globalAlpha=1;break}
  case 'mode':{const m=g.md[o.k],on=P.mode===o.k;asCap(c,m.x,m.y,m.r,on,asHot===o.id);c.strokeStyle=c.fillStyle=on?'#f4fbff':'#b4bed8';c.lineWidth=1.3;c.lineCap='round';asModeShape(c,o.k,m.x,m.y,m.r*.5);break}
  case 'hold':{const a=g.ab,on=P.abd;asCap(c,a.x,a.y,a.r,on,asHot==='abd');c.strokeStyle=on?'#f4fbff':'rgba(170,225,255,.75)';c.lineWidth=1.1;c.lineCap='round';c.beginPath();c.ellipse(a.x,a.y+a.r*.3,a.r*.46,a.r*.16,0,0,TAU);c.stroke();
    c.beginPath();c.moveTo(a.x,a.y-a.r*.5);c.lineTo(a.x,a.y+a.r*.12);c.moveTo(a.x-a.r*.22,a.y-a.r*.26);c.lineTo(a.x,a.y-a.r*.5);c.lineTo(a.x+a.r*.22,a.y-a.r*.26);c.stroke();break}}}
//@@ /* the beams: out of each bay @@ function asZone(
/* task PCR: the light layer (l2). Everything in it is light added to the still picture, so the scene reacts to itself:
   - the reactor's light, as bright as the voice: a pool on the deck round the ring, the faces of the crystals that look at the reactor, the
     near edge of each bay's ring, the underside of the glass plate, the lights of the ring (amber-white above 100 % fuel);
   - the beams: out of each bay, through its crystal (which flares where the beam passes) and its emitter light, to the meeting point, where
     they burn together as one star. Focus moves only the Lattice's and the Beam's ends apart (Bend stays on the note); the pull draws the
     three lights to the top (Up) or the bottom (Down) of the plate;
   - sparks: a reactor that is not stable (Stability under 100 %) or over its fuel (Element 115 above 100 %) throws sparks from the dome to
     the crystals beside it, more the less stable it is. Not at the cheaper levels of detail or with reduced motion.
   One signature (two numbers) for the whole layer; it is cleared and drawn again only when that changes. */
let asBSig2=NaN,asLo=0;
function asBeams(force){const c=asC2,g=G,r=asRep,e=g.em,q=g.re,bc=document.body.classList;
  /* the extras of task PCR (sparks, plasma threads, flares, dust) rest at the cheaper levels of detail, in Lightest and in Live mode */
  asLo=asLod||(window.AS_PCR_FX===false||bc.contains('fxmin')||bc.contains('lvmL')||bc.contains('lvm3')?1:0);
  const a0=r.amp[0]>1?1:r.amp[0],a1=r.amp[1]>1?1:r.amp[1],a2=r.amp[2]>1?1:r.amp[2],env=r.env,crit=P.e115>100,un=1-asV('stab')/100+(crit?(P.e115-100)/100:0);
  const spark=!asLo&&!asCalm&&env>.04&&un>.04?1+Math.floor(asSt.t*20)%4000:0;
  const sig=(asGv%1000)*1e12+Math.round(r.abd*50)*1e10+Math.round(a0*40)*1e6+Math.round(a1*40)*1e4+Math.round(a2*40)*100+Math.round(r.ferr*60),sig2=Math.round(env*40)+(crit?64:0)+spark*128;
  if(sig===asBSig&&sig2===asBSig2&&!force)return;asBSig=sig;asBSig2=sig2;
  c.setTransform(asS,0,0,asS,asTx,asTy);c.clearRect(asCl[0],asCl[1],asCl[2],asCl[3]);
  if(env>.01){const sp=asSp[crit?5:0],col=crit?'#ffb070':BLUE,F=.3,cy=q.y+q.r*.12;c.globalCompositeOperation='lighter';
    c.globalAlpha=env*.55;c.drawImage(sp,q.x-q.r*3.2,cy-q.r*3.2*F,q.r*6.4,q.r*6.4*F);
    c.globalAlpha=env*.5;c.drawImage(sp,q.x-q.r*1.5,q.y-q.r*.2,q.r*3,q.r*.7);
    for(const k of g.cry){const d=Math.abs(k.x-q.x)/q.r,a=env*.5/(1+d*d*.12);if(a>.02)asCryLit(c,k,k.x>q.x,a,col)}
    c.strokeStyle=col;c.lineWidth=1.6;c.lineCap='round';for(const b of g.bay){const an=Math.atan2(q.y-b.y,q.x-b.x),d=Math.hypot(q.x-b.x,q.y-b.y)/q.r;c.globalAlpha=env*.9/(1+d*d*.06);c.beginPath();c.arc(b.x,b.y,b.r+1.7,an-.75,an+.75);c.stroke()}
    c.globalAlpha=env*.6;c.lineWidth=1.2;c.beginPath();c.ellipse(e.x,e.y+3,e.rx,e.ry,0,.5,Math.PI-.5);c.stroke();
    c.globalCompositeOperation='source-over'}
  const w=asLod?6:10,pull=r.abd*.8,ty=P.abdir?e.y+e.ry*.8:e.y-e.ry*.8;let sum=0;
  for(let k=0;k<3;k++){const a=k===0?a0:k===1?a1:a2,p=asRt[k];asRoute(k,p);if(pull>0)p[5]+=(ty-p[5])*pull;if(a<.01)continue;sum+=a;
    const ex=p[6]+AS_FO[k]*r.ferr*24,z=10+14*a;c.globalAlpha=a;
    for(let j=0;j<3;j++){const x0=p[j*2],y0=p[j*2+1],x1=j===2?ex:p[j*2+2],y1=p[j*2+3];asSeg(c,asBm[k],x0,y0,x1,y1,w)}
    c.setTransform(asS,0,0,asS,asTx,asTy);c.drawImage(asSp[k+2],p[4]-z,p[5]-z,z*2,z*2);
    /* the crystal the beam passes through flares in the beam's colour */
    if(!asLo){c.globalCompositeOperation='lighter';c.globalAlpha=a*.7;c.drawImage(asSp[k+2],p[2]-9,p[3]-9,18,18);
      c.globalAlpha=a;c.drawImage(asSp[6],ex-3-4*a,p[7]-3-4*a,6+8*a,6+8*a);c.globalCompositeOperation='source-over'}}
  if(sum>.02&&r.ferr<.2&&!asLo){const f=g.fp,z=(7+9*Math.min(1.5,sum))*(1-r.ferr*4);c.globalCompositeOperation='lighter';c.globalAlpha=Math.min(1,sum);c.drawImage(asSp[6],f.x-z,f.y-z,z*2,z*2);
    c.drawImage(asSp[6],f.x-z*2.6,f.y-1.2,z*5.2,2.4);c.drawImage(asSp[6],f.x-1,f.y-z*1.7,2,z*3.4);c.globalCompositeOperation='source-over'}
  if(spark){const n=asRand()<Math.min(.9,un*env*1.6)?(un>.6&&asRand()<.4?2:1):0;c.globalCompositeOperation='lighter';c.lineWidth=.9;c.lineJoin='round';
    for(let i=0;i<n;i++){const k=g.cry[(asRand()*4)|0],sd=k.x<q.x?-1:1,an=-Math.PI/2+sd*(.75+asRand()*.6),x0=q.x+Math.cos(an)*q.r,y0=q.y+Math.sin(an)*q.r,x1=k.x+.04*k.w,y1=k.y-k.h+1;
      c.strokeStyle=crit?'#ffe9c8':'#d6f1ff';c.globalAlpha=.5+.5*asRand();asBolt(c,x0,y0,x1,y1,13,7);c.globalAlpha*=.4;c.lineWidth=2.4;c.stroke();c.lineWidth=.9;
      c.globalAlpha=.9;c.drawImage(asSp[6],x1-5,y1-5,10,10);c.drawImage(asSp[6],x0-3,y0-3,6,6)}
    c.globalCompositeOperation='source-over'}
  c.globalAlpha=1;asDraws++}
//@@ function asZones( @@ function asLive(
function asZones(){const g=G,r=asRep,s=asSt;asZ.length=0;
  /* reactor: one light per emission of the cycle; a skipped one is an empty ring; Fission = more, smaller lights; Fusion shakes them;
     Charge = rings inside; Half-life = size; while it talks the light takes the vowel's shape; above 100 % fuel the wedge flares */
  {const q=g.re;asZone(q.x-q.r-1,q.y-q.r-1,q.r*2+2,q.r*1.2+3,()=>{let f=0;for(let k=0;k<r.nf;k++)f=f*2+r.flags[k];const fus=asV('fus');
      return ivtRadSig(P.e115,r.env,s.t,asLod,asCalm)+(Math.round(r.env*48)+f*64+r.nf*16384+(fus>0&&r.env>0?((asCalm?Math.floor(s.t*4):asFn)&1023)*131072:0)+Math.round(asV('half'))*1e9+Math.round(asN('charge')*40)*1e11+(P.mode===5||P.talk>0?r.syl%50:0)*1e13)+(r.env>0&&!asCalm&&!asLo?'|'+Math.floor(s.t*20)%4000:'')},
    c=>{const e=r.env;ivtRad(c,q,P.e115,e,s.t,asLod,asCalm,P.stab,asDomePath);if(e<=0){asGloss(c,q);return}const F=r.nf,fus=asV('fus')/100,cy=q.y-q.r*.36,sz=q.r*(.3+.75*asV('half')/100)/Math.sqrt(F),nr=Math.min(5,1+Math.round(Math.log2(asV('charge')*4)/1.4)),tk=P.mode===5||P.talk>0;
      const vx=tk?asClamp(.7+(r.f2-800)/1500*.8,.5,1.6):1,vy=tk?asClamp(.55+(r.f1-250)/500*.8,.5,1.6):1;
      c.save();asDomePath(c,q);c.clip();
      for(let k=0;k<F;k++){let x=q.x+((k+.5)/F-.5)*q.r*1.25,y=cy;
        if(r.flags[k]){if(fus>0){x+=(asRand()-.5)*fus*q.r*.5;y+=(asRand()-.5)*fus*q.r*.4}
          c.globalAlpha=e;c.drawImage(asSp[0],x-sz*vx,y-sz*vy,sz*2*vx,sz*2*vy);
          /* task PCR: threads of plasma from the light to the glass, as in a plasma globe: more of them the higher the Charge, new ones 20 times a second */
          if(!asLo&&!asCalm){const nb=2+Math.round(asN('charge')*3),hot=P.e115>100;c.globalCompositeOperation='lighter';c.strokeStyle=hot?'#ffe9c8':'#cfeeff';c.lineWidth=.7;
            for(let j=0;j<nb;j++){const a=-Math.PI*(.06+.88*asRand()),ex=q.x+Math.cos(a)*q.r*.95,ey=q.y+Math.sin(a)*q.r*.95;c.globalAlpha=e*(.3+.55*asRand());asBolt(c,x,y,ex,ey,q.r*.24,5);c.drawImage(asSp[6],ex-2.5,ey-2.5,5,5)}
            c.globalCompositeOperation='source-over'}
          if(!asLo){c.strokeStyle=BLUE;c.lineWidth=.7;c.globalAlpha=e*.6;for(let j=1;j<=nr;j++){c.beginPath();c.ellipse(x,y,sz*.75*j/nr*vx,sz*.75*j/nr*vy,0,0,TAU);c.stroke()}
            if(fus>.3&&!asCalm)for(let j=0;j<4;j++){const a=asRand()*TAU,d=sz*(.6+asRand()*fus);c.globalAlpha=e*fus;c.drawImage(asSp[6],x+Math.cos(a)*d-2,y+Math.sin(a)*d-2,4,4)}}}
        else{c.globalAlpha=.55*e+.35;c.strokeStyle='#e6dcff';c.lineWidth=1;c.setLineDash([2,3]);c.beginPath();c.arc(x,y,Math.max(4,sz*.55),0,TAU);c.stroke();c.setLineDash([]);
          c.lineWidth=.8;c.beginPath();c.moveTo(x-2.5,y-2.5);c.lineTo(x+2.5,y+2.5);c.moveTo(x+2.5,y-2.5);c.lineTo(x-2.5,y+2.5);c.stroke()}}
      if(P.e115>100){const d=P.e115/150,ty=q.y-q.r*1.02+d*q.r*.62,z=q.r*(.3+.5*e*(P.e115-100)/50);c.globalAlpha=e;c.drawImage(asSp[5],q.x-z,ty-z,z*2,z*2);
        c.globalAlpha=e*.7;c.strokeStyle=AMB;c.lineWidth=2.4;c.beginPath();c.arc(q.x,q.y,q.r-1.2,Math.PI,0);c.stroke()}
      c.restore();asGloss(c,q)})}
  /* the three bays, lit by their amplifier: the bent line, the ringing lattice points, the ray swinging back from its sweep */
  for(let k=0;k<3;k++){const b=g.bay[k];asZone(b.x-b.r,b.y-b.r,b.r*2,b.r*2,
    k===0?()=>Math.round(r.amp[0]*40)+Math.round((asMo.lens||0)*200+(asMo.a1amt||0)*200)*100:k===1?()=>Math.round(r.amp[1]*40)+(r.amp[1]>.01&&!asCalm?Math.floor(s.t*(asLod?15:30))%1000*100:0):()=>Math.round(r.amp[2]*40)+Math.round(r.benv*80)*100,
    c=>{const a=r.amp[k];if(a<.01)return;c.save();c.beginPath();c.arc(b.x,b.y,b.r-2,0,TAU);c.clip();
      if(k===0){asBendLine(c,b,a,'#e2ccff');if(!asLo){c.lineWidth=3.5;c.globalAlpha=a*.3;c.stroke()}}
      else if(k===1){const R=b.r*.9;c.globalAlpha=a;for(let i=0;i<12;i++){asLat(i);const z=3+5*a*(asCalm?.8:.55+.45*Math.sin(s.t*31*(1+i*.37)));c.drawImage(asSp[3],b.x+asLx*R-z,b.y+asLy*R-z,z*2,z*2)}}
      else{const px=b.x,py=b.y+b.r*.6,th=asV('bsweep')/5*1.25*r.benv,L=b.r*1.35;c.globalAlpha=a;asSeg(c,asBm[2],px,py,px+Math.sin(th)*L,py-Math.cos(th)*L,asLod?5:8);c.setTransform(asS,0,0,asS,asTx,asTy)}
      c.restore()})}
  /* hologram: the real cycle of the wave; one sharp line at full Focus, three ghosts as it falls */
  {const h=g.ho,px=h.w*.06+5;asZone(h.x-px,h.y-4,h.w+px*2,h.h+8,()=>{let q=0;for(let i=0;i<256;i+=8)q+=r.wave[i]*(1+(i>>3)*(i>>3)%13);return Math.round(q*90)+Math.round(r.ferr*80)*1e6+Math.round(Math.min(1,r.env*1.5)*24)*1e9},
    c=>{const st=asLod?4:2,fe=r.ferr,al=.3+.7*Math.min(1,r.env*1.5),n=fe<.012?1:3,sx=h.w/256,sy=h.h*.34;c.lineJoin='bevel';c.lineCap='butt';
      for(let k=0;k<n;k++){const o=n===1?0:AS_FO[k],dx=h.x+o*fe*h.w*.06,my=h.y+h.h/2+o*fe*h.h*.14;c.strokeStyle=n===1?'#a8e4ff':AC[k];c.beginPath();
        for(let i=0;i<=256;i+=st){const y=my-r.wave[i&255]*sy;i?c.lineTo(dx+i*sx,y):c.moveTo(dx+i*sx,y)}
        /* one path, a soft wide stroke under a thin bright one (the cheaper level: the thin one alone) */
        if(!asLo){c.globalAlpha=al*.3;c.lineWidth=3.2;c.stroke()}c.globalAlpha=n===1?al:al*.85;c.lineWidth=1.1;c.stroke()}
      c.lineJoin='round';c.lineCap='round'})}
  /* transmission: one glyph per syllable, the one being spoken bright */
  {const t=g.tx,cs=t.h*.78,n=Math.floor((t.w-t.h*.6)/cs),mid=n>>1,x0=t.x+(t.w-n*cs)/2;
    asZone(t.x,t.y,t.w,t.h,()=>{const talk=(P.mode===5||P.talk>0)&&r.env>0;return r.syl+(talk?Math.round(Math.max(0,1-s.age/.07)*8)*1e4+Math.round(r.env*10)*1e6:0)+asSyl.length*1e8+asSyl[0]*1e10},
    c=>{const L=asSyl.length,talk=(P.mode===5||P.talk>0)&&r.env>0,sh=talk?Math.max(0,1-s.age/.07)*cs*.5:0;c.save();asCaps(c,t.x+1,t.y+1,t.w-2,t.h-2);c.clip();
      for(let i=0;i<n;i++){const gi=asSyl[(((r.syl-mid+i)%L)+L)%L];c.globalAlpha=i===mid?(talk?.55+.45*r.env:.75):.32;if(gi>=0)c.drawImage(asAtlas,gi*48,0,48,48,x0+i*cs+sh,t.y+(t.h-cs)/2,cs,cs)}c.restore()})}
  /* abduction (task PCR): the lamp under the roof throws a cone of light that tightens with the pull and sways at the wobble's rate. Rings of
     light travel through it the way it pulls (up, or down), faster the harder it pulls, and specks of dust are carried along with them. */
  {const o=g.co;asZone(o.x-o.w*.68,o.y,o.w*1.36,o.h,()=>r.abd<=.004?0:1+Math.round(r.abd*200)+Math.round(asWob()*r.abd*P.abwob*.3)*1e4+(asCalm?0:Math.floor(s.t*(asLod?15:30))%4000*1e7),
    c=>{const a=r.abd;if(a<=.004)return;const wb=asWob()*a*P.abwob/100,w=o.w*(1.3-.95*a),sx=wb*o.w*.2,up=!P.abdir,sp=s.t*(.5+a*1.3);c.globalAlpha=.25+.75*a;c.drawImage(asConeSp,o.x-w/2+sx,o.y,w,o.h);
      if(asCalm)return;c.strokeStyle='#dff5ff';c.lineWidth=1;
      for(let i=0;i<4;i++){const ph=(sp+i/4)%1,t=up?1-ph:ph,hw=3+(w*.46-3)*t,f=1-Math.abs(t-.5)*2;c.globalAlpha=a*f*.85;c.beginPath();c.ellipse(o.x+sx*.4,o.y+4+(o.h-8)*t,hw,hw*.24,0,0,TAU);c.stroke()}
      if(!asLo)for(let i=0;i<7;i++){const ph=(sp*(.7+i*.09)+i*.37)%1,t=up?1-ph:ph,hw=(3+(w*.46-3)*t)*.8,x=o.x+sx*.4+Math.sin(i*2.4+s.t*(2+i*.3))*hw,z=1.6+t*2.2;c.globalAlpha=a*Math.min(1,t*3)*(1-t*.2);c.drawImage(asSp[6],x-z,o.y+4+(o.h-8)*t-z,z*2,z*2)}})}
  /* a crystal that a Wave or the second envelope moves: a clear blue line rides at the moved value */
  for(const q of g.cry){const id=q.id;asZone(q.x-q.w*.5,q.y-q.h-1,q.w,q.h+2,()=>asMo[id]?Math.round((asN(id)+asMo[id])*80)+1:0,
    c=>{const o=asMo[id];if(!o)return;let v=asN(id)+o;v=v<0?0:v>1?1:v;const y=q.y-q.h*v;c.globalAlpha=.9;c.fillStyle='#dff4ff';c.fillRect(q.x-q.w*.4,y-.7,q.w*.8,1.4);c.globalAlpha=.7;c.drawImage(asSp[0],q.x-q.w*.5,y-5,q.w,10)})}
}
