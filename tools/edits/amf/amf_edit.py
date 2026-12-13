import sys
p=sys.argv[1];s=open(p).read()
a=s.index("function lfAuFrame(now){");b=s.index("/* the lines' data as one number",a)
new='''/* task AMF (13 Dec 2026, Ilja: "the automation map at the bottom looks frozen. It's not scrolling with the playhead. It's not playing when you press play"):
   the strip used the arrangement's window, which stands still when Follow is off or the arrangement is zoomed out, so only a thin line crossed it.
   Now it scrolls like the Map's wave view: same playhead place (lfSgAx: end/middle/start), same zoom (UI.lfWv.z, 90 px a second at 1x), same Follow switch,
   moving in whole device pixels. It draws only when that offset, the zoom, the size or the data changed: while playing at the Map loop's rate, at rest nothing. UI.amf=false = the old window. */
function amfWin(w){const z=clamp((UI.lfWv||{}).z||1,.08,60),bpp=lfSgBpp(z),pb=curDisp(),A=lfSgFol()?pb+(LFMV.so||0):(LFMV.sa!=null?LFMV.sa:pb),ax=Math.round(w*lfSgAx()),d=(window.devicePixelRatio||1)*ZOOM,D=Math.round(A/bpp*d),b0=(D/d-ax)*bpp;return{bpp,pb,b0,b1:b0+w*bpp,key:D+'|'+bpp+'|'+ax}}
function lfAuFrame(now){if(!LFAU.on)return;const cv=document.getElementById('lfAu');if(!cv)return;
  const amf=UI.amf!==false,cw=cv.clientWidth||1,W=amf?amfWin(cw):null,b=amf?W.pb:curDisp(),wb=amf?W.b1-W.b0:Math.max(1e-6,arrW/V.ppb),px=amf?W.key:Math.round((b-V.x)/wb*cw*(window.devicePixelRatio||1)),vx=amf?0:V.x;
  if(!LFAU.dirty&&cv.width===LFAU.cw&&cv.height===LFAU.ch&&vx===LFAU.vx&&V.ppb===LFAU.pp&&arrW===LFAU.pw&&px===LFAU.px)return;/* nothing moved: nothing drawn */
  if(now-LFAU.t<(amf?12:33))return;/* task AMF: the Map loop already runs at most ~32 a second; a 33 ms gate on top of it dropped every other scroll step */LFAU.t=now;LFAU.dirty=false;LFAU.vx=vx;LFAU.pp=V.ppb;LFAU.pw=arrW;LFAU.px=px;LFAU.draws++;
  const{g,w,h}=fit(cv),pd=3,b0=amf?W.b0:V.x,b1=b0+wb;LFAU.cw=cv.width;LFAU.ch=cv.height;LFAU.b0=b0;LFAU.b1=b1;g.clearRect(0,0,w,h);g.fillStyle='rgba(255,255,255,.07)';g.fillRect(0,h/2,w,1);
  const lanes=lfAuLanes();LFAU.lanes=lanes.length;g.lineWidth=1.3;g.lineJoin='round';
  for(const Q of lanes){if(Q.z<b0||Q.a>b1)continue;lfAuPath(g,Q,b0,b1,w,h,pd)}
  if(b>=b0&&b<=b1){const x=(b-b0)/wb*w;LFAU.phx=x;if(amf){if(lfPhKey()!=='off')mphDraw(g,x,h,1)}else{g.fillStyle='rgba(255,255,255,.55)';g.fillRect(Math.round(x),0,1,h)}}else LFAU.phx=null;
  if(h>=22){g.font='7px ui-monospace,Menlo,monospace';g.textAlign='left';g.fillStyle='rgba(255,255,255,.4)';g.fillText('AUTOMATION',4,8)}}
/* task AMF: the strip's box. '.cv>canvas{width:100%}' plus 'left:var(--lfmw)' made it the whole bar wide but shifted right, so most of it (often the playhead too) was cut off
   past the right edge; and with the analysers off, a stale --lfmw shifted it. Now exactly under the Map, like the Map's own rule. */
{const st=document.createElement('style');st.textContent='html body #mapw.lfauOn .cv>#lfAu{left:0!important;right:auto!important;width:100%!important}html body #mapw.lfauOn.lfmvOn .cv>#lfAu{left:var(--lfmw,0px)!important;width:calc(100% - var(--lfmw,0px))!important}';document.head.appendChild(st)}
'''
s=s[:a]+new+s[b:]
s=s.replace("au.title='Automation history: the live value of every automated parameter, newest on the right'","au.title='Automation: every automated parameter and clip envelope, scrolling with the playhead like the wave view'",1)
open(p,'w').write(s)
