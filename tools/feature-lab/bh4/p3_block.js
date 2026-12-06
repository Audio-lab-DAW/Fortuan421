/* ===== task BH4 P3: Black Hole's first display, drawn from 421Thalamus's report (the meter line's "dr" under the device's fx id:
   [n, 56 numbers] or the 56 numbers alone; order as docs/lanes/bh3-next.md: 0..23 band levels dB (lows first), 24..47 band radii
   0..1 (1 = in place, 0 = at the horizon), 48 attack flash 0..1, 49 spin phase 0..1, 50 orbit phase 0..1, 51 orbit level dB,
   52 Hawking level dB, 53 freeze 0..1, 54 redshift now (st), 55 triggers counted). Until BH3's drawing comes in (P4): the shadow
   sized by Mass, the photon ring flashing on attacks, the disk edge-on as 24 lanes (far half behind the shadow, near half in front,
   the approaching side brighter) moving inward and reddening as they fall, Hawking dots, the Orbit dot, read-outs in the corners.
   Cost: the picture is painted into a cached canvas only when the report or a shown knob changed; every other frame only copies it
   (one drawImage). No loop of its own: the device frame (drawViz) calls it only while the display is shown. The frame scheduler
   (PX_HOOKS.busy) keeps frames only while reports arrive for a display drawn in the last half second. ===== */
const BHP3={st:new Map(),ix:new Set(),ixAt:-1e9,cache:new WeakMap(),last:-1e9,drawnAt:-1e9,vt:-1e9,lines:0,fed:0,paints:0,blits:0,pms:0,bms:0,col:null,colK:''};
/* the report of one device (made on first use) */
function bhp3Rep(id){let s=BHP3.st.get(id);if(!s){s={v:new Float32Array(56),seq:0,at:-1e9};BHP3.st.set(id,s)}return s}
/* is this fx id a Black Hole? (the set is rebuilt at most twice a second, when an id is unknown) */
function bhp3Is(id){if(BHP3.ix.has(id))return true;const now=performance.now();if(now-BHP3.ixAt<500)return false;BHP3.ixAt=now;BHP3.ix.clear();
  try{for(const t of S.tracks)for(const f of t.fx||[])if(f&&f.type==='bhole')BHP3.ix.add(String(f.id))}catch(e){}return BHP3.ix.has(id)}
/* one report in (from the meter line or a stand-in): copied, never kept as the array it came in */
function bhp3Feed(id,a){if(!a||typeof a.length!=='number')return false;const o=a.length>=57?1:0;if(a.length-o<56)return false;const s=bhp3Rep(String(id)),v=s.v;
  for(let i=0;i<56;i++){const x=+a[i+o];v[i]=Number.isFinite(x)?x:0}s.seq++;s.at=BHP3.last=performance.now();BHP3.fed++;return true}
function bhp3In(dr){BHP3.lines++;for(const id in dr)if(bhp3Is(id))bhp3Feed(id,dr[id])}
{const _mi=nbMIn;nbMIn=function(e){const r=_mi.apply(this,arguments);try{if(e&&e.dr)bhp3In(e.dr)}catch(err){}return r}}
/* frames are wanted only while reports arrive for a display that the last device frame drew (hidden or folded: drawViz skips it,
   so BHP3.vt moves on without BHP3.drawnAt and nothing is kept awake) */
function bhp3Busy(now){return now-BHP3.last<400&&BHP3.vt-BHP3.drawnAt<50}
try{if(typeof drawViz==='function'){const _dv=drawViz;drawViz=function(){BHP3.vt=performance.now();return _dv.apply(this,arguments)}}}catch(e){console.warn('task BH4 P3',e)}
setTimeout(()=>{try{if(typeof PX_HOOKS==='object'&&PX_HOOKS&&PX_HOOKS.busy&&!PX_HOOKS.busy.includes(bhp3Busy))PX_HOOKS.busy.push(bhp3Busy)}catch(e){console.error('task BH4 P3',e)}},0);
/* colours: the theme's display ink mixed toward red (Redshift) or blue (Blueshift) in 9 steps, made once a theme */
function bhp3Rgb(c,d){const m=/^#([0-9a-f]{6})$/i.exec(String(c||'').trim());if(!m)return d;const n=parseInt(m[1],16);return[n>>16&255,n>>8&255,n&255]}
function bhp3Cols(ink,unit){const k=ink+'|'+unit;if(BHP3.colK===k)return BHP3.col;const a=bhp3Rgb(ink,[236,236,241]),R=[255,96,78],B=[96,168,255],mk=(t)=>{const r=[],b=[];
  for(let i=0;i<9;i++){const u=i/8;r.push('rgb('+a.map((x,j)=>Math.round(x+(R[j]-x)*u)).join(',')+')');b.push('rgb('+a.map((x,j)=>Math.round(x+(B[j]-x)*u)).join(',')+')')}return t?b:r};
  BHP3.col={red:mk(0),blue:mk(1),unit};BHP3.colK=k;return BHP3.col}
const bhp3Lv=d=>{const x=(d+60)/60;return x<0?0:x>1?1:x};
/* paints the whole picture (cached canvas, device pixels through the transform); v = the report or null (resting) */
function bhp3Paint(g,w,h,f,v,sc){const p=f.p||{},L=window.LOOK||{},T=L.tm||{},ink=T.inkD||L.ink||'#ececf1',mut=L.mut||'#9f9fab',un=L.unit||'#e8a255',PI=Math.PI;
  const hr=typeof L.hair==='function'?L.hair(sc):1/sc,C=bhp3Cols(ink,un),pal=p.blue||p.pol==='White'?C.blue:C.red;
  vbg(g,w,h,T.display||'#07080c');const cx=w/2,cy=h/2+4,R=Math.min(w*.18,h*.3)*(.45+.55*Math.min(1.5,(+p.mass||0)/100)/1.5),
    Ri=R*1.32,Ro=Math.max(Ri+8,Math.min(w*.47,R*4.4)),K=.2,dir=p.sdir==='Left'?-1:p.sdir==='Both'?0:1,dp=(+p.dopp||0)/100;
  /* lane i: its radius (lows outside), how bright, how red */
  const lane=new Float32Array(72);let swal=0;
  for(let i=0;i<24;i++){const r=v?Math.max(0,Math.min(1,v[24+i])):1,lv=v?bhp3Lv(v[i]):(i%3===1?.32:0),home=1-i/23*.92;
    lane[i*3]=Ri+(Ro-Ri)*home*r;lane[i*3+1]=lv;lane[i*3+2]=1-r;if(v&&r<.05)swal++}
  const half=(far)=>{for(let i=0;i<24;i++){const a=lane[i*3+1];if(a<.02)continue;const rx=lane[i*3],ry=rx*K,c=pal[Math.min(8,Math.round(lane[i*3+2]*8))];g.strokeStyle=c;
      if(far){g.globalAlpha=a*.55;g.beginPath();g.ellipse(cx,cy,rx,ry,0,PI,2*PI);g.stroke()}
      else{const near=a*(1+.45*dp),away=a*(1-.55*dp);/* the approaching side (Direction) is brighter: Doppler */
        g.globalAlpha=Math.min(1,dir>0?near:dir<0?away:a);g.beginPath();g.ellipse(cx,cy,rx,ry,0,0,PI/2);g.stroke();
        g.globalAlpha=Math.min(1,dir<0?near:dir>0?away:a);g.beginPath();g.ellipse(cx,cy,rx,ry,0,PI/2,PI);g.stroke()}}};
  g.save();g.lineWidth=hr;g.strokeStyle=mut;g.globalAlpha=.22;g.beginPath();g.ellipse(cx,cy,Ro,Ro*K,0,0,2*PI);g.stroke();
  g.globalAlpha=1;g.lineWidth=Math.max(hr,1/sc);half(true);
  /* the shadow and the photon ring (brighter on an attack; Orbits as fainter rings outside it) */
  g.globalAlpha=1;g.fillStyle='#000';g.beginPath();g.arc(cx,cy,R,0,2*PI);g.fill();
  const fl=v?Math.max(0,Math.min(1,v[48])):0,no=Math.max(0,Math.min(6,Math.round(+p.orbits||0)));g.strokeStyle=un;
  for(let k=no;k>=1;k--){g.globalAlpha=.16+.22*fl;g.lineWidth=hr;g.beginPath();g.arc(cx,cy,R*(1.06+.045*k),0,2*PI);g.stroke()}
  g.globalAlpha=.6+.4*fl;g.lineWidth=hr*(1.5+2*fl);g.beginPath();g.arc(cx,cy,R*1.06,0,2*PI);g.stroke();
  g.lineWidth=Math.max(hr,1/sc);half(false);
  if(v){/* Spin: a tick on the outer lane at the spin phase */
    const sp=v[49]*2*PI*(dir<0?-1:1),ox=lane[0]||Ro;g.globalAlpha=.75;g.fillStyle=ink;g.fillRect(cx+Math.cos(sp)*ox-1,cy+Math.sin(sp)*ox*K-1,2,2);
    /* Hawking: dots leaving outward, as many as its level allows */
    const hk=bhp3Lv(v[52]),nh=Math.round(hk*14);if(nh){g.fillStyle=un;for(let k=0;k<nh;k++){const a=(k*2.399+v[55]*.7)%(2*PI),d=R*(1.25+((k*.37+v[49]*3)%1)*1.6);
      g.globalAlpha=.35+.5*hk;g.fillRect(cx+Math.cos(a)*d-1,cy+Math.sin(a)*d*.62-1,2,2)}}
    /* Orbit: one dot circling, its path shrinking with Inspiral */
    const ol=bhp3Lv(v[51]);if(ol>.02){const a=v[50]*2*PI,d=R*(2.1-1.0*Math.min(1,(+p.insp||0)/100));g.globalAlpha=.35;g.strokeStyle=mut;g.lineWidth=hr;g.beginPath();g.ellipse(cx,cy,d,d*.36,0,0,2*PI);g.stroke();
      g.globalAlpha=.5+.5*ol;g.fillStyle=ink;g.beginPath();g.arc(cx+Math.cos(a)*d,cy+Math.sin(a)*d*.36,2.4,0,2*PI);g.fill()}}
  g.restore();
  const hs=String(p.hsync||'Free')==='Free'?Math.round(+p.hor||180)+' ms':(p.hnote||'1/8')+(p.hsync==='Dotted'?' dotted':p.hsync==='Triplet'?' triplet':'');
  txt(g,'Horizon '+hs,10,16,ink,10);txt(g,'Mass '+Math.round(+p.mass||0)+' %',w-10,16,ink,10,'right');
  if(v){const rs=v[54];txt(g,'Redshift '+(Math.abs(rs)<.05?'0.0':(rs>0?'-':'+')+Math.abs(rs).toFixed(1))+' st',10,h-8,ink,10);
    txt(g,'Swallowed '+swal+' of 24 bands',w-10,h-8,ink,10,'right');if(v[53]>.01)txt(g,'Frozen '+Math.round(Math.min(1,v[53])*100)+' %',w/2,16,un,10,'center')}
  else if(+p.morph>0)txt(g,'Morph '+Math.round(+p.morph)+' % to B',10,h-8,mut,9);
  if(!bhNative()){g.fillStyle='rgba(7,8,12,.74)';g.fillRect(0,h/2-22,w,40);txt(g,'Black Hole plays in 421Thalamus only',w/2,h/2-6,'rgba(255,255,255,.88)',12,'center');
    txt(g,nbApi()?'Turn it on in View > Play Through 421Thalamus. Until then the sound passes through.':'It plays in the Fortuan 4:2:1 desktop app with 421Thalamus. Here the sound passes through.',w/2,h/2+10,'rgba(255,255,255,.6)',10,'center')}
  else if(!v)txt(g,'Waiting for sound',w/2,h-8,mut,9,'center')}
/* the device frame's call: repaint the cache only when something shown changed, else copy it */
function bhp3Draw(g,w,h,f){const t0=performance.now(),cv=g.canvas,sc=cv.width/Math.max(1,w),s=BHP3.st.get(String(f.id)),nat=bhNative(),live=!!(nat&&s&&t0-s.at<1500);
  BHP3.drawnAt=t0;const p=f.p||{},L=window.LOOK||{},T=L.tm||{};
  const key=cv.width+'x'+cv.height+'|'+w+'|'+(T.display||'')+(T.inkD||L.ink||'')+(L.unit||'')+'|'+p.mass+'|'+p.hor+p.hsync+p.hnote+'|'+p.morph+'|'+p.pol+p.blue+p.sdir+p.dopp+p.orbits+p.insp+'|'+nat+'|'+(live?s.seq:-1);
  let c=BHP3.cache.get(cv);if(!c){const o=typeof OffscreenCanvas==='function'?new OffscreenCanvas(1,1):document.createElement('canvas');c={o,g:o.getContext('2d'),k:''};BHP3.cache.set(cv,c)}
  const fresh=c.k!==key;if(fresh){if(c.o.width!==cv.width||c.o.height!==cv.height){c.o.width=cv.width;c.o.height=cv.height}const q=c.g;q.setTransform(1,0,0,1,0,0);q.clearRect(0,0,cv.width,cv.height);q.setTransform(sc,0,0,sc,0,0);
    bhp3Paint(q,w,h,f,live?s.v:null,sc);c.k=key}
  const t1=performance.now();g.save();g.setTransform(1,0,0,1,0,0);g.drawImage(c.o,0,0);g.restore();
  /* counted apart: a paint (with its first copy, which also rasters it) and a copy alone */
  if(fresh){BHP3.paints++;BHP3.pms+=performance.now()-t0}else{BHP3.blits++;BHP3.bms+=performance.now()-t1}}
try{if(typeof VIZX==='object'&&FXDEF.bhole)VIZX.bhole=(g,w,h,f)=>{try{bhp3Draw(g,w,h,f)}catch(e){if(!BHP3.err){BHP3.err=1;console.warn('Black Hole display',e)}}}}catch(e){console.warn('task BH4 P3',e)}
/* for tests and the scheduling chat: feed a stand-in report, read the counters */
window.BH_HOOKS=Object.assign(window.BH_HOOKS||{},{feed:bhp3Feed,stat:()=>({lines:BHP3.lines,fed:BHP3.fed,paints:BHP3.paints,blits:BHP3.blits,paintMs:BHP3.paints?BHP3.pms/BHP3.paints:0,blitMs:BHP3.blits?BHP3.bms/BHP3.blits:0})});
/* ===== end task BH4 P3 ===== */
