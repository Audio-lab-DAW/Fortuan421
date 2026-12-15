/* ===== task CX-U2 (Ilja, 15 Dec 2026: "keep going until the whole device is finished"): the Cortex display driven by the engine's report, and the
   deep section made honest. Report layout: docs/cortex-engine.md 'The display report' (64 numbers in "di" for the instrument, "dr" for the effect;
   the page keeps the newest in PHYI.st / PHY.st because the Cortex device registers rep:64). Two views drawn in the device display's own canvas:
   Map (the models' weights, the blend dot, the 24 report units) and Harmonics (64 harmonic bars, 16 noise bands, layer badges). The view is
   t.inst.dview / fx.p.dview ('Map' or 'Harmonics', saved with the project, switched by the two small tabs drawn in the picture). No loop, timer or
   canvas of its own: the paint runs from the frame batch (phiTick / the device draw), only when the report changed (the engine sends at most 30
   a second while a voice sounds and nothing when idle) and never while the picture is scrolled away (cvVis). Off: UI.crxOn=false. ===== */
const CRXD={ok:false,n:0,st:0,f0:0,ld:-100,lat:0,morph:0,harm:64,H:new Float32Array(64),N:new Float32Array(16),A:new Float32Array(24),fl:0,wdb:-100,sdb:-100,W:[1,0,0,0]};
/* the report -> CRXD (in place, no garbage): bytes are packed 3 to a number (b0 + 256 b1 + 65536 b2), 0..255 */
function crxDecode(v){const D=CRXD;D.ok=false;if(!v||v.length<51||v[0]!==1)return null;const B=i=>((v[i]|0)&16777215);
  D.n=v[2]|0;D.st=v[1]|0;D.f0=+v[3]||0;D.ld=+v[4];D.lat=+v[5]||0;D.morph=+v[6]||0;D.harm=Math.max(0,Math.min(64,v[7]|0));
  for(let i=0;i<64;i++)D.H[i]=((B(8+(i/3|0))>>(8*(i%3)))&255)/255;
  for(let i=0;i<16;i++)D.N[i]=((B(30+(i/3|0))>>(8*(i%3)))&255)/255;
  for(let i=0;i<24;i++)D.A[i]=((B(36+(i/3|0))>>(8*(i%3)))&255)/255;
  D.fl=v[44]|0;D.wdb=+v[45];D.sdb=+v[46];for(let i=0;i<4;i++)D.W[i]=Math.max(0,+v[47+i]||0);D.ok=true;return D}
const CRXNN=['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'];
function crxNote(f){if(!(f>20))return'';const x=69+12*Math.log2(f/440),m=Math.round(x),c=Math.round((x-m)*100);return CRXNN[((m%12)+12)%12]+(Math.floor(m/12)-1)+' '+(c>=0?'+':'')+c+'c'}
const CRXTAB={w:300,h:172,r:[[0,0,0,0],[0,0,0,0]]};
function crxKey2(p){p=p||{};return crxKey(p)+','+(p.dview==='Harmonics'?1:0)+','+(CRX.cap?(CRX.cap.cortexIn?1:0)+''+(CRX.cap.cortexV2?1:0)+(CRX.cap.cortexBody?1:0):'x')}
function crxPaint2(g,w,h,f,v,sc){const p=f.p||{},L=window.LOOK||{},T=L.tm||{},ink=T.inkD||L.ink||'#ececf1',mut=L.mut||'#9f9fab',un=L.unit||'#e8a255',pk='#ff7ab6',PI=Math.PI;
  vbg(g,w,h,T.display||'#07080c');if(UI.crxOn===false)return;
  const ready=crxReady(),D=ready?crxDecode(v):null,live=!!(D&&D.n>0),view=p.dview==='Harmonics'?1:0,top=26,bot=h-(ready?36:44),mh=bot-top,mx=10;
  const ids=[p.ma,p.mb,p.mc,p.md],name=ids.map(i=>(!i||i==='none')?'':crxName(i)),act=ids.filter(i=>i&&i!=='none');
  /* header: title, then the two view tabs (the hit boxes are kept for the click) */
  txt(g,'Cortex · '+(act.length?name.filter(Boolean).slice(0,2).join(' + ')+(act.length>2?' +'+(act.length-2):''):'no model'),mx,14,ink,10);
  {const lab=['Map','Harmonics'],wd=[30,56];let x=w-8;for(let k=1;k>=0;k--){x-=wd[k];CRXTAB.r[k]=[x,3,x+wd[k],19];
    g.save();g.globalAlpha=k===view?.95:.35;g.strokeStyle=k===view?pk:ink;g.lineWidth=1;g.beginPath();g.roundRect(x+.5,3.5,wd[k]-1,15,7);g.stroke();if(k===view){g.globalAlpha=.14;g.fillStyle=pk;g.fill()}g.restore();
    txt(g,lab[k],x+wd[k]/2,14,k===view?ink:mut,9,'center');x-=4}CRXTAB.w=w;CRXTAB.h=h}
  /* weights of the four models: from the report, or worked out from the values (Morph, or the map when a third or fourth model is on it) */
  const W=[1,0,0,0];if(D){for(let i=0;i<4;i++)W[i]=D.W[i]}else{const four=(p.mc&&p.mc!=='none')||(p.md&&p.md!=='none'),mxv=four?(+p.mapx||0)/100:(+p.morph||0)/100,myv=four?(+p.mapy||0)/100:0;
    W[0]=(1-mxv)*(1-myv);W[1]=mxv*(1-myv);W[2]=(1-mxv)*myv;W[3]=mxv*myv}
  if(!view){
    const mw=Math.round(w*.62),Wd=mw-20,pos=[[0,0],[1,0],[0,1],[1,1]];
    g.save();g.strokeStyle=ink;g.globalAlpha=.16;g.lineWidth=1;g.strokeRect(mx+.5,top+.5,Wd,mh);
    for(let i=1;i<4;i++){const x=mx+Wd*i/4,y=top+mh*i/4;g.beginPath();g.moveTo(x,top);g.lineTo(x,top+mh);g.moveTo(mx,y);g.lineTo(mx+Wd,y);g.stroke()}g.restore();
    const P=pos.map(q=>[mx+8+(Wd-16)*q[0],top+10+(mh-20)*q[1]]);let bx=0,by=0,sw=0;
    g.save();for(let i=0;i<4;i++){const id=ids[i];if(!id||id==='none')continue;const X=P[i][0],Y=P[i][1],wt=W[i];
      for(let r=1;r<=3;r++){g.globalAlpha=(.12+.3*wt)/r;g.strokeStyle=pk;g.beginPath();g.arc(X,Y,6+r*9,0,2*PI);g.stroke()}
      g.globalAlpha=.4+.55*wt;g.fillStyle=pk;g.beginPath();g.arc(X,Y,3.5+2.5*wt,0,2*PI);g.fill();
      const nm=crxName(id);txt(g,'ABCD'[i]+' '+(nm.length>14?nm.slice(0,13)+'…':nm)+(D&&wt>0?' '+Math.round(wt*100)+'%':''),X+(pos[i][0]?-8:8),Y+(pos[i][1]?-9:15),ink,9,pos[i][0]?'right':'left')}g.restore();
    for(let i=0;i<4;i++){if(!ids[i]||ids[i]==='none')continue;bx+=P[i][0]*W[i];by+=P[i][1]*W[i];sw+=W[i]}
    if(sw>0){bx/=sw;by/=sw;g.save();g.globalAlpha=.9;g.strokeStyle=un;g.lineWidth=1.5;g.beginPath();g.arc(bx,by,7,0,2*PI);g.stroke();g.fillStyle=un;g.beginPath();g.arc(bx,by,2.5,0,2*PI);g.fill();g.restore()}
    /* the 24 report units: 3 columns of 8, size and glow by activation; dim and still until a note sounds */
    const nx=mw+16,nw=w-nx-14;g.save();g.fillStyle=live?pk:ink;
    for(let c=0;c<3;c++)for(let r=0;r<8;r++){const a=D?D.A[c*8+r]:0,X=nx+nw*c/2,Y=top+8+(mh-16)*(r+.5)/8;g.globalAlpha=live?.18+.82*a:.2;g.beginPath();g.arc(X,Y,1.6+(live?2.4*a:.6),0,2*PI);g.fill()}g.restore();
    txt(g,'units',nx+nw/2,top+mh+9,mut,8,'center');
  }else{
    const x0=mx,x1=w-mx,bw=(x1-x0)/64,hh=Math.round(mh*.66),nh=mh-hh-14,yb=top+hh;
    txt(g,'Harmonics',x0,top-1,mut,8);if(live)txt(g,D.harm+' in use',x1,top-1,mut,8,'right');
    g.save();g.strokeStyle=ink;g.globalAlpha=.14;g.lineWidth=1;g.beginPath();g.moveTo(x0,yb+.5);g.lineTo(x1,yb+.5);g.stroke();g.restore();
    g.save();for(let i=0;i<64;i++){const a=live?D.H[i]:0,hgt=Math.max(1,a*(hh-3));g.globalAlpha=live?(i<D.harm?.9:.3):.16;g.fillStyle=live?(i%2===0?pk:'#ffa3cf'):ink;g.fillRect(x0+i*bw+.5,yb-hgt,Math.max(1,bw-1),hgt)}g.restore();
    txt(g,'Noise',x0,yb+11,mut,8);const nb=(x1-x0)/16;
    g.save();for(let i=0;i<16;i++){const a=live?D.N[i]:0,hgt=Math.max(1,a*(nh-2));g.globalAlpha=live?.85:.16;g.fillStyle=live?un:ink;g.fillRect(x0+i*nb+1,yb+14+nh-hgt,Math.max(1,nb-2),hgt)}g.restore();
    if(!live)txt(g,ready?'Play a note to see its harmonics':'Harmonics show here when a note sounds',w/2,top+hh*.45,mut,9.5,'center')}
  /* read-outs: pitch and loudness of the newest voice, the layer badges, the delay */
  const src=p.src||'MIDI',lat=live&&D.lat>0?D.lat.toFixed(1)+' ms':(src==='MIDI'?'none (MIDI)':(p.lat==='Studio'?'about 50 ms':(p.low==='On'?'9 to 29 ms':'9 to 15 ms')));
  const y1=h-(ready?14:30);
  txt(g,live&&D.f0>0?'f0 '+D.f0.toFixed(1)+' Hz  '+crxNote(D.f0)+'   '+(D.ld>-99?D.ld.toFixed(0)+' dB':''):'f0 —   loudness —',mx,y1,live?ink:mut,9);
  txt(g,'delay '+lat,w-mx,y1,mut,9,'right');
  if(ready){let b='';if(D){if(D.fl&1)b+='v2  ';if(D.fl&2)b+='performer  ';if(D.fl&4)b+='wave '+Math.round(D.wdb)+' dB  ';if(D.fl&8)b+='shaper '+Math.round(D.sdb)+' dB'}
    txt(g,b||(src==='MIDI'?'Input MIDI':'Input '+src),mx,h-3,mut,8.5)}
  if(!ready){g.fillStyle='rgba(7,8,12,.78)';g.fillRect(0,h-26,w,26);txt(g,'Cortex plays in 421Thalamus only: no sound here',w/2,h-14,'rgba(255,255,255,.9)',10.5,'center');txt(g,'The panel and its values are saved with the project.',w/2,h-4,'rgba(255,255,255,.6)',8.5,'center')}}
/* take the new paint and key over: the instrument panel (CRXR) and the device (PHY.reg, which the frame batch reads) */
CRXR.paint=crxPaint2;CRXR.key=I=>crxKey2(I);try{const q=PHY.reg.cortex;if(q){q.paint=crxPaint2;q.key=f=>{const p=f&&f.p&&typeof f.p==='object'?f.p:(f||{});return crxKey2(p)+'|'+p.mix};q.rep=64}}catch(e){console.warn('task CX-U2',e)}
CRX_HOOKS.report=()=>CRXD.ok?CRXD:null;
/* the two view tabs: a press on the picture inside a tab's box switches the view (event only, nothing runs between presses) */
fxin.addEventListener('pointerdown',e=>{if(e.button||UI.crxOn===false)return;const cv=e.target.closest&&e.target.closest('canvas');if(!cv)return;let I=null;
  if(cv.classList.contains('phiviz')){const t=S.tracks.find(x=>String(x.id)===cv.dataset.pht);if(t&&phiOK(t.inst,'cortex'))I=t.inst}
  else{const D=cv.closest('.dev.phdev'),f=D&&phyOfD(D);if(f&&f.type==='cortex')I=f.p}
  if(!I)return;if(!cv.clientWidth||!cv.clientHeight)return;const x=e.offsetX/cv.clientWidth*CRXTAB.w,y=e.offsetY/cv.clientHeight*CRXTAB.h;
  for(let k=0;k<2;k++){const b=CRXTAB.r[k];if(x>=b[0]&&x<=b[2]&&y>=b[1]&&y<=b[3]){e.preventDefault();e.stopPropagation();const nv=k?'Harmonics':'Map';if((I.dview||'Map')!==nv){I.dview=nv;changed(false)}return}}},true);
/* ===== end task CX-U2 ===== */
