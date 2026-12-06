/* ===== task QS3 Q3: Quasar's display, drawn from 421Thalamus's instrument report (the meter line's "di" under the track id:
   [n, 14 numbers]: 0 voices, 1 peak, 2 binary orbit phase 0..1, 3 separation 0..1 (1 at the note-on, 0 after the merge), 4 ring
   level, 5 drone scan angle 0..1, 6 jet level, 7 Real scale's octaves up, 8..13 hot spot phases 0..1). The hole as the Black Hole
   display draws it (shadow sized by Mass, photon ring, the disk edge-on, BH4's colours bhp3Cols and levels), plus Quasar's own
   parts: the second hole circling in (its distance from the report, its size from Ratio), spiral wave fronts running outward,
   the merge flash with a ring that fades, the hot spots as dots on the disk (the side coming toward you brighter), the drone's
   scan line, the jet as two thin lines, read-outs. Cost: the still part (background, disk, shadow, read-outs) is painted into a
   cached canvas when a shown knob or the theme changes; the moving part is drawn over one copy of it only when a new report came
   in. Nothing is drawn while the report and the knobs stay the same, nor while the panel is hidden or the canvas off screen. The
   frame scheduler (PX_HOOKS.busy) keeps frames only while reports arrive for a display checked in the last half second. ===== */
const QSV={st:new Map(),ix:new Set(),ixAt:-1e9,cache:new WeakMap(),last:-1e9,drawnAt:-1e9,vt:-1e9,gen:0,seen:-1,cv:[],scanAt:-1e9,lines:0,fed:0,paints:0,stills:0,pms:0,skips:0};
/* the report of one Quasar track (made on first use) */
function qsvRep(id){let s=QSV.st.get(id);if(!s){s={v:new Float32Array(15),seq:0,at:-1e9,mergeAt:-1e9,sep:0};QSV.st.set(id,s)}return s}
/* is this track id a Quasar? (rebuilt at most twice a second, when an id is unknown) */
function qsvIs(id){if(QSV.ix.has(id))return true;const now=performance.now();if(now-QSV.ixAt<500)return false;QSV.ixAt=now;QSV.ix.clear();
  try{for(const t of S.tracks)if(qsOK(t.inst))QSV.ix.add(String(t.id))}catch(e){}return QSV.ix.has(id)}
/* one report in (from the meter line or a stand-in): copied; the merge is noted when the separation drops to 0 with the ring on */
function qsvFeed(id,a){if(!a||typeof a.length!=='number')return false;const o=a.length>=15?1:0;if(a.length-o<8)return false;const s=qsvRep(String(id)),v=s.v,now=performance.now();
  for(let i=0;i<15;i++){const x=+a[i+o];v[i]=i+o<a.length&&Number.isFinite(x)?x:0}
  if(s.sep>.001&&v[3]<=.001&&v[4]>.002)s.mergeAt=now;s.sep=v[3];s.seq++;s.at=QSV.last=now;QSV.fed++;return true}
function qsvIn(di){QSV.lines++;for(const id in di)if(qsvIs(id))qsvFeed(id,di[id])}
{const _mi=nbMIn;nbMIn=function(e){const r=_mi.apply(this,arguments);try{if(e&&e.di)qsvIn(e.di)}catch(err){}return r}}
function qsvBusy(now){return now-QSV.last<400&&QSV.vt-QSV.drawnAt<50}
setTimeout(()=>{try{if(typeof PX_HOOKS==='object'&&PX_HOOKS&&PX_HOOKS.busy&&!PX_HOOKS.busy.includes(qsvBusy))PX_HOOKS.busy.push(qsvBusy)}catch(e){console.error('task QS3 Q3',e)}},0);
/* the display's canvas in the panel (the instrument browser's thumbnails keep the still picture qsPic) */
function qsvHtml(t,I){return`<canvas class="qsviz" data-qst="${esc(String(t.id))}" role="img" aria-label="Quasar's display: the black hole, its disk, the second hole and the jet, moving with the sound"></canvas>`}
/* the still part's key: everything shown that is not the report */
function qsvKey(I,nat){return[I.mass,I.bin,I.bratio,I.rng,I.drn,I.dsk,I.din,I.dout,I.dspots,I.btilt,I.fate,I.event,I.real,I.msun,I.level,I.pol,I.blue,I.sdir,I.dopp,I.orbits,I.hor,I.hsync,I.hnote,I.shift,I.bend,I.pgap,I.pfade,nat?1:0].join('|')}
const qsvDb=v=>v>-89.95;
/* geometry shared by the still and the moving part */
/* the Black Hole's own still picture (BH4's BH_HOOKS.hole, bhDisplay look A) when it is there; its centre and shadow follow bhDisplay */
function qsvBH(){return!!(window.BH_HOOKS&&typeof BH_HOOKS.hole==='function'&&typeof bhDisplay==='function')}
function qsvGeo(w,h,I,bg){const bh=qsvBH(),gb=!!(bg&&Number.isFinite(bg.cx)&&bg.shadow>0),cx=gb?bg.cx:w/2,cy=gb?bg.cy:bh?h/2:h/2+6,R=gb?bg.shadow:bh?Math.min(w*.5,h*.82)*(.075+.14*Math.pow(Math.min(1.5,Math.max(0,(+I.mass||0)/150)),.7)):Math.min(w*.11,h*.2)*(.45+.55*Math.min(1.5,(+I.mass||0)/100)/1.5),din=Math.max(1,+I.din||3),dout=Math.max(din+1,+I.dout||40),
  Ri=R*(1.25+.06*Math.min(12,din)),Ro=Math.max(Ri+10,Math.min(w*.47,R*(2.6+Math.log2(dout/din)*.55))),K=.22;return{cx,cy,R,Ri,Ro,K,top:gb?bg.top:18,bottom:gb?bg.bottom:h-20}}
/* the still part: background, the disk's lanes (bright inside, as the real heat profile), the far half behind the shadow, the
   shadow, the photon ring at rest, the near half, read-outs and the 421Thalamus note */
function qsvStill(g,w,h,I,sc,nat){const L=window.LOOK||{},T=L.tm||{},ink=T.inkD||L.ink||'#ececf1',mut=L.mut||'#9f9fab',un=L.unit||'#e8a255',PI=Math.PI,
  hr=typeof L.hair==='function'?L.hair(sc):1/sc,C=bhp3Cols(ink,un),pal=+I.blue||I.pol==='White'?C.blue:C.red,dsk=qsvDb(+I.dsk);
  vbg(g,w,h,T.display||'#07080c');
  let bhOk=false,bg=null;if(qsvBH()){try{/* BH4 P6: the bare hole (no read-out rows, Quasar writes its own) and its centre and shadow in points */bg=BH_HOOKS.hole(g,w,h,I,sc,{bare:true});bhOk=true;QSV.bh=(QSV.bh||0)+1}catch(e){if(!QSV.bherr){QSV.bherr=1;console.warn('Quasar display: the Black Hole picture',e)}}}
  const G=qsvGeo(w,h,I,bg),{cx,cy,R,Ri,Ro,K}=G;
  const lanes=dsk?9:4,half=(far)=>{for(let i=0;i<lanes;i++){const u=i/(lanes-1),rx=Ri+(Ro-Ri)*u,a=(dsk?.75:.28)*(1-.7*u);g.strokeStyle=pal[Math.round((1-u)*4)];
      g.globalAlpha=far?a*.55:a;g.beginPath();g.ellipse(cx,cy,rx,rx*K,0,far?PI:0,far?2*PI:PI);g.stroke()}};
  if(!bhOk){g.save();g.lineWidth=hr;g.strokeStyle=mut;g.globalAlpha=.18;g.beginPath();g.moveTo(cx,cy-R*.9);g.lineTo(cx,6);g.moveTo(cx,cy+R*.9);g.lineTo(cx,h-6);g.stroke();
  g.lineWidth=Math.max(hr,1/sc);half(true);g.globalAlpha=1;g.fillStyle='#000';g.beginPath();g.arc(cx,cy,R,0,2*PI);g.fill();
  const no=Math.max(0,Math.min(6,Math.round(+I.orbits||0)));g.strokeStyle=un;for(let k=no;k>=1;k--){g.globalAlpha=.16;g.lineWidth=hr;g.beginPath();g.arc(cx,cy,R*(1.06+.045*k),0,2*PI);g.stroke()}
  g.globalAlpha=.6;g.lineWidth=hr*1.5;g.beginPath();g.arc(cx,cy,R*1.06,0,2*PI);g.stroke();g.lineWidth=Math.max(hr,1/sc);half(false);g.restore()}
  const fl=I.fate==='Event'?(I.event||'Merge'):(I.fate||'Merge');txt(g,'Fate '+fl,10,16,ink,10);
  txt(g,+I.real?qsSun(I.msun):'Mass '+Math.round(+I.mass||0)+' %',w-10,16,ink,10,'right');
  if(!nat){g.fillStyle='rgba(7,8,12,.74)';g.fillRect(0,h/2-22,w,40);txt(g,'Quasar plays in 421Thalamus only',w/2,h/2-6,'rgba(255,255,255,.88)',12,'center');
    txt(g,typeof nbApi==='function'&&nbApi()?'Turn it on in View > Play Through 421Thalamus.':'It plays in the Fortuan 4:2:1 desktop app.',w/2,h/2+10,'rgba(255,255,255,.6)',10,'center')}
  return G}
/* the moving part over the still one; v = the report or null (resting: the second hole parked where Binary would start) */
function qsvMove(g,w,h,I,sc,v,s,now,G0){const L=window.LOOK||{},T=L.tm||{},ink=T.inkD||L.ink||'#ececf1',mut=L.mut||'#9f9fab',un=L.unit||'#e8a255',PI=Math.PI,
  hr=typeof L.hair==='function'?L.hair(sc):1/sc,G=G0||qsvGeo(w,h,I),{cx,cy,R,Ri,Ro,K}=G,bin=qsvDb(+I.bin),r2=R*Math.max(.25,Math.min(1,+I.bratio||.8))*.55;
  g.save();g.lineWidth=Math.max(hr,1/sc);
  const sep=v?Math.max(0,Math.min(1,v[3])):(bin?1:0),ph=v?v[2]:.12;
  if(sep>.001){/* the second hole and the spiral wave fronts: two arms, wound by the orbit phase, running outward */
    const d=R*(1.15+2.1*sep),a=ph*2*PI,x2=cx+Math.cos(a)*d,y2=cy+Math.sin(a)*d*.5;
    if(v){g.strokeStyle=un;for(let arm=0;arm<2;arm++){g.beginPath();for(let j=0;j<=40;j++){const u=j/40,rr=d*.7+u*(w*.5-d*.7),th=a+arm*PI-u*(2.2+3.4*(1-sep));
        const x=cx+Math.cos(th)*rr,y=cy+Math.sin(th)*rr*.5;j?g.lineTo(x,y):g.moveTo(x,y)}g.globalAlpha=.18+.3*(1-sep);g.stroke()}}
    g.globalAlpha=1;g.fillStyle='#000';g.strokeStyle=un;g.beginPath();g.arc(x2,y2,r2,0,2*PI);g.fill();g.globalAlpha=.8;g.lineWidth=hr*1.3;g.stroke();g.lineWidth=Math.max(hr,1/sc);
    if(!v){g.globalAlpha=.35;g.strokeStyle=mut;g.setLineDash([2,3]);g.beginPath();g.ellipse(cx,cy,d,d*.5,0,a-1.2,a-.15);g.stroke();g.setLineDash([])}}
  if(v){const rl=Math.max(0,Math.min(1,v[4]*2)),age=(now-s.mergeAt)/1000;
    if(rl>.01){g.globalAlpha=.5+.5*rl;g.strokeStyle=un;g.lineWidth=hr*(1.5+3*rl);g.beginPath();g.arc(cx,cy,R*1.06,0,2*PI);g.stroke();g.lineWidth=Math.max(hr,1/sc)}
    if(age>=0&&age<.7){/* the merge: one flash, then a ring running out and fading */const u=age/.7;g.globalAlpha=(1-u)*.9;g.strokeStyle=ink;g.beginPath();g.arc(cx,cy,R*(1.1+3.2*u),0,2*PI);g.stroke();
      if(age<.12){g.globalAlpha=1-age/.12;g.fillStyle=ink;g.beginPath();g.arc(cx,cy,R*.55,0,2*PI);g.fill()}}
    if(qsvDb(+I.drn)){/* the drone's scan: a faint line on the disk's plane, turning */const a=v[5]*2*PI;g.globalAlpha=.32;g.strokeStyle=mut;g.beginPath();g.moveTo(cx+Math.cos(a)*R*1.1,cy+Math.sin(a)*R*1.1*K);g.lineTo(cx+Math.cos(a)*Ro,cy+Math.sin(a)*Ro*K);g.stroke()}
    const ns=qsvDb(+I.dsk)?Math.max(0,Math.min(6,Math.round(+I.dspots||0))):0,tl=Math.max(0,Math.min(90,+I.btilt||0))/90;
    for(let k=0;k<ns;k++){/* hot spot k orbits where its rate is the note / (k + 1) (Kepler: radius as (k + 1)^(2/3)); the side coming toward you brighter */
      const a=v[8+k]*2*PI,rr=Math.min(Ro,Ri*Math.pow(k+1,2/3)),x=cx+Math.cos(a)*rr,y=cy+Math.sin(a)*rr*K,toward=Math.cos(a);if(Math.sin(a)<0&&Math.abs(x-cx)<R)continue;
      g.globalAlpha=Math.max(.25,Math.min(1,.65+.35*toward*(.3+.7*tl)));g.fillStyle=un;g.beginPath();g.arc(x,y,1.6+.8*(1+toward*tl),0,2*PI);g.fill()}
    const jl=Math.max(0,Math.min(1,v[6]*2));if(jl>.01){/* the jet: two thin lines along the axis */g.strokeStyle=un;g.globalAlpha=.35+.65*jl;g.lineWidth=hr*(1+1.5*jl);g.beginPath();
      g.moveTo(cx,cy-R*1.1);g.lineTo(cx,cy-R*1.1-(cy-R*1.1-4)*jl);g.moveTo(cx,cy+R*1.1);g.lineTo(cx,cy+R*1.1+(h-4-cy-R*1.1)*jl*.8);g.stroke()}}
  g.restore();
  if(v){const n=Math.round(v[0]);txt(g,n?n+(n>1?' voices':' voice'):'Silent',10,h-8,n?ink:mut,10);
    if(+I.real){txt(g,qsRealTxt(I,v[7]),w-10,h-8,ink,10,'right');const sp=qsSpTxt(I,v[14]);if(sp)txt(g,sp,w-10,h-21,mut,9,'right')}else if(+I.morph>0)txt(g,'Morph '+Math.round(+I.morph)+' % to B',w-10,h-8,mut,9,'right')}
  else if(qsNative())txt(g,'Play a note',w/2,h-8,mut,9,'center')}
/* one canvas: nothing to do when the report and the knobs are as last drawn; else the still part from its cache and the moving part */
function qsvOne(cv,t){const I=t.inst,now=performance.now(),nat=qsNative(),s=QSV.st.get(String(t.id)),live=!!(nat&&s&&now-s.at<1500),r=fitRect(cv);
  if(!r.width||!r.height)return;const T=(window.LOOK&&LOOK.tm)||{},sk=qsvKey(I,nat)+'|'+r.width+'x'+r.height+'|'+ZOOM+'|'+(window.devicePixelRatio||1)+'|'+(T.display||'')+(T.inkD||'')+((window.LOOK&&LOOK.unit)||''),
    flash=live&&now-s.mergeAt<700,key=sk+'|'+(live?s.seq:-1)+(flash?'f'+Math.floor(now/33):'');
  if(cv._qsk===key){QSV.skips++;return}const t0=performance.now(),{g,w,h}=fit(cv),sc=cv.width/Math.max(1,w);
  let c=QSV.cache.get(cv);if(!c){const o=typeof OffscreenCanvas==='function'?new OffscreenCanvas(1,1):document.createElement('canvas');c={o,g:o.getContext('2d'),k:''};QSV.cache.set(cv,c)}
  if(c.k!==sk){if(c.o.width!==cv.width||c.o.height!==cv.height){c.o.width=cv.width;c.o.height=cv.height}const q=c.g;q.setTransform(1,0,0,1,0,0);q.clearRect(0,0,cv.width,cv.height);q.setTransform(sc,0,0,sc,0,0);
    const ts=performance.now();c.geo=qsvStill(q,w,h,I,sc,nat);c.k=sk;QSV.stills++;QSV.sms=(QSV.sms||0)+performance.now()-ts}
  g.save();g.setTransform(1,0,0,1,0,0);g.drawImage(c.o,0,0);g.restore();if(nat)qsvMove(g,w,h,I,sc,live?s.v:null,s||qsvRep(String(t.id)),now,c.geo);
  cv._qsk=key;QSV.paints++;QSV.pms+=performance.now()-t0}
/* the panel's canvases, found again only after the panel was rebuilt (or one left the page), never searched per frame */
function qsvList(){if(QSV.seen!==QSV.gen||QSV.cv.some(c=>!c.isConnected)){QSV.seen=QSV.gen;QSV.cv=[...document.querySelectorAll('canvas.qsviz')]}return QSV.cv}
function qsvTick(){QSV.vt=performance.now();if(QSV.seen===QSV.gen&&!QSV.cv.length)return;const L=qsvList();if(!L.length)return;
  for(const cv of L){if(!cvVis(cv))continue;const t=S.tracks.find(x=>String(x.id)===cv.dataset.qst);if(!t||!qsOK(t.inst))continue;QSV.drawnAt=QSV.vt;
    try{qsvOne(cv,t)}catch(e){if(!QSV.err){QSV.err=1;console.warn('Quasar display',e)}}}}
{const _d=drawIV;drawIV=function(){const r=_d.apply(this,arguments);if(!IBCTX)qsvTick();return r}}
{const _r=renderFx;renderFx=function(){const r=_r.apply(this,arguments);QSV.gen++;return r}}
{const st=document.createElement('style');st.textContent=`.qsd canvas.qsviz{display:block;width:320px;height:172px;border-radius:7px}`;document.head.appendChild(st)}
/* for tests and the scheduling chat: feed a stand-in report, read the counters */
window.QS_HOOKS=Object.assign(window.QS_HOOKS||{},{feed:qsvFeed,tick:qsvTick,stat:()=>({lines:QSV.lines,fed:QSV.fed,paints:QSV.paints,stills:QSV.stills,skips:QSV.skips,paintMs:QSV.paints?QSV.pms/QSV.paints:0,stillMs:QSV.stills?(QSV.sms||0)/QSV.stills:0,moveMs:QSV.paints?(QSV.pms-(QSV.sms||0))/QSV.paints:0,bh:QSV.bh||0})});
/* ===== end task QS3 Q3 ===== */
