/* the automation strip under the Map (task AOV, 13 Dec 2026, Ilja: "the lines look like they're doing different things", "it keeps going when you press pause, it should be baked in like the WAV scrolling").
   It used to be a 20 s history of live knob values (modulators included), a different picture from the lanes and unrelated to song time. Now it is drawn
   from the lane data itself: the same song window as the arrangement (V.x .. V.x+arrW/V.ppb), every automated parameter lane (not switched off) and every
   clip envelope (box, loop, bends and shapes, layers as already worked out in c.env), in the lane's own colour, with the playhead. It follows the scrolling
   and zooming of the arrangement and stops exactly when the view and the playhead stop. Zero cost at rest: it redraws only when the view, the
   playhead pixel, the window size or the arrangement drawing changed (at most 30 a second). Hidden (nothing drawn, canvas emptied) when the Map bar is thinner than LFAU_MIN px. */
const LFAU={ids:[],t:0,dirty:true,on:false,vx:NaN,pp:NaN,pw:0,ph:0,px:NaN,draws:0,lanes:0};const LFAU_MIN=96;
function lfAuIds(){const o=S.pauto||{};let n=Object.keys(o).filter(id=>o[id]&&o[id].length&&!aqoOff(id)&&PAREG.get(id)).length;if(!n)for(const t of S.tracks){for(const c of t.clips||[]){if(c.env)for(const k in c.env){if(c.env[k]&&c.env[k].length&&!(c.envOff&&c.envOff[k])){n++;break}}if(n)break}if(n)break}return n?['_']:[]}
/* every line to draw: {col, pts, off (clip start in beats), a, z (song range it speaks for), loop} */
function lfAuLanes(){const L=[],o=S.pauto||{};
  for(const id of Object.keys(o)){const p=o[id];if(!p||!p.length||aqoOff(id)||!PAREG.get(id))continue;let ow=null;try{ow=paOwner(id)}catch(e){}if(!ow)continue;L.push({col:dsAutoCol('p:'+id)||'#7fb0ff',pts:p,off:0,a:-1e9,z:1e9,loop:0,hold:true})}
  for(const t of S.tracks)for(const c of t.clips||[]){if(!c.env)continue;for(const k in c.env){const p=c.env[k];if(!p||!p.length||(c.envOff&&c.envOff[k]))continue;const B=tlBox(c,k);if(!B)continue;
    let col=null;try{col=k.startsWith('e:')?dsAutoCol('p:'+k.slice(2)):dsAutoCol(k)}catch(e){}const Lp=c.envLoop&&+c.envLoop[k];
    L.push({col:col||'#9aa0aa',pts:p,off:c.start,a:c.start+Math.max(0,B.s),z:c.start+Math.min(c.len,B.e),loop:Lp>0&&Lp<c.len?Lp:0,hold:false})}}
  return L}
/* the value between two dots, bends and shapes as the lanes and the engine have them */
function lfAuSeg(a,z,t){return a.v+(z.v-a.v)*tlF(t,a)}
function lfAuPath(g,Q,b0,b1,w,h,pd){/* one line over the window [b0,b1]; each pass of the dots is stroked inside its own song range */
  const wb=b1-b0,X=b=>(b-b0)/wb*w,Y=v=>pd+(1-clamp(v,0,1))*(h-2*pd),pts=Q.pts,n=pts.length;let drew=false;
  const pass=(sh,lo,hi)=>{if(hi<=lo)return;g.save();g.beginPath();g.rect(X(lo),0,X(hi)-X(lo),h);g.clip();g.beginPath();let first=true;
    const to=(x,y)=>{if(first){g.moveTo(x,y);first=false}else g.lineTo(x,y)};
    if(Q.hold)to(-4,Y(pts[0].v));
    for(let i=0;i<n;i++){const q=pts[i],qb=q.b+sh;
      if(i>0){const p=pts[i-1],pb=p.b+sh;if(pb>b1)break;
        if((p.c||p.s)&&qb>=b0){const dx=(qb-pb)/wb*w,m=Math.max(2,Math.min(48,Math.ceil(dx/3)));for(let k=1;k<m;k++){const bb=pb+(qb-pb)*k/m;to(X(bb),Y(lfAuSeg(p,q,k/m)))}}}
      to(X(qb),Y(q.v))}
    if(Q.hold)to(w+4,Y(pts[n-1].v));g.strokeStyle=Q.col;g.stroke();g.restore();drew=true};
  const lo=Math.max(Q.a,b0),hi=Math.min(Q.z,b1);if(hi<=lo)return false;
  if(Q.loop){for(let k=Math.max(0,Math.floor((lo-Q.off)/Q.loop)),c=0;c<300;k++,c++){const sh=Q.off+k*Q.loop;if(sh>=hi)break;pass(sh,Math.max(lo,sh),Math.min(hi,sh+Q.loop))}}
  else pass(Q.off,lo,hi);
  return drew}
function lfAuChk(){if(!LFAU.on)return;const s=lfAuSig();if(s!==LFAU.sg){LFAU.sg=s;LFAU.dirty=true}}/* 4 a second, from the Map's size check: catches edits that came without an arrangement drawing */
function lfAuFrame(now){if(!LFAU.on)return;const cv=document.getElementById('lfAu');if(!cv)return;
  const b=curDisp(),wb=Math.max(1e-6,arrW/V.ppb),px=Math.round((b-V.x)/wb*(cv.clientWidth||1)*(window.devicePixelRatio||1));
  if(!LFAU.dirty&&cv.width===LFAU.cw&&cv.height===LFAU.ch&&V.x===LFAU.vx&&V.ppb===LFAU.pp&&arrW===LFAU.pw&&px===LFAU.px)return;/* nothing moved: nothing drawn */
  if(now-LFAU.t<33)return;LFAU.t=now;LFAU.dirty=false;LFAU.vx=V.x;LFAU.pp=V.ppb;LFAU.pw=arrW;LFAU.px=px;LFAU.draws++;
  const{g,w,h}=fit(cv),pd=3,b0=V.x,b1=V.x+wb;LFAU.cw=cv.width;LFAU.ch=cv.height;g.clearRect(0,0,w,h);g.fillStyle='rgba(255,255,255,.07)';g.fillRect(0,h/2,w,1);
  const lanes=lfAuLanes();LFAU.lanes=lanes.length;g.lineWidth=1.3;g.lineJoin='round';
  for(const Q of lanes){if(Q.z<b0||Q.a>b1)continue;lfAuPath(g,Q,b0,b1,w,h,pd)}
  if(b>=b0&&b<=b1){const x=Math.round((b-b0)/wb*w)+.5;g.fillStyle='rgba(255,255,255,.55)';g.fillRect(x-.5,0,1,h)}
  if(h>=22){g.font='7px ui-monospace,Menlo,monospace';g.textAlign='left';g.fillStyle='rgba(255,255,255,.4)';g.fillText('AUTOMATION',4,8)}}
/* the lines' data as one number (dots, bends, shapes, clip positions, loops, on/off): the picture is redrawn only when it changes */
function lfAuSig(){let h=0;const m=(a,b)=>{h=(h*31+a*1.7+b)%1e9};const o=S.pauto||{};for(const id in o){const p=o[id];if(!p)continue;m(p.length,(aqoOff(id)?1:2)+(PAREG.get(id)?10:0));for(const q of p)m(q.b,q.v*7+(q.c||0)*3+(q.s?1:0))}
  for(const t of S.tracks)for(const c of t.clips||[]){if(!c.env)continue;m(c.start,c.len);for(const k in c.env){const p=c.env[k];if(!p)continue;m(p.length,(c.envOff&&c.envOff[k]?1:2)+(c.envLoop&&c.envLoop[k]||0));for(const q of p)m(q.b,q.v*7+(q.c||0)*3+(q.s?1:0))}}return h}
{const _o=drawArr;drawArr=function(){if(LFAU.on){const s=lfAuSig();if(s!==LFAU.sg){LFAU.sg=s;LFAU.dirty=true}}return _o.apply(this,arguments)}}
