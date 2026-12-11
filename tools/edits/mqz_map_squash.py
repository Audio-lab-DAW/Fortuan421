"""Task MQZ (11 Dec): the Map squashed into a thin band at the top. Re-runnable anchor edit on index.html."""
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task MQZ' in s: print('already applied');sys.exit(0)
A='/* ===== end task MWG ===== */\n'
assert s.count(A)==1
B=r'''/* ===== task MQZ (11 Dec 2026, Ilja: "the map ... is all the way compressed to the top. Should be able to see the whole map at all
   times"). With the automation strip on (#mapw.lfauOn) the Map canvas had height:auto. A canvas is a replaced element, so an auto
   height is its own backing size, not the box: the Map was exactly as tall as its last drawing, and once one drawing came out small
   (a resize, the strip hidden or re-laid out at that moment) it stayed small for good, the whole Map squashed into the top band.
   The automation strip also sat at the top (a top:0 rule won over bottom:0) instead of under the Map.
   Now the Map's height comes from its box (top 0, 26 px left for the strip at the bottom), and a check twice a second redraws the
   Map at its real size if its picture and its box ever differ. ===== */
{const st=document.createElement('style');st.textContent='html body #mapw.lfauOn .cv>#map{top:0!important;bottom:26px!important;height:calc(100% - 26px)!important}'+
 'html body #mapw.lfauOn .cv>#lfAu{top:auto!important;bottom:0!important;height:26px!important}';document.head.appendChild(st)}
const MQZ={heal:0,sig:'',n:0};
function mqzCheck(){try{const m=document.getElementById('map');if(!m||!m.isConnected)return;const cv=m.parentElement,mw=document.getElementById('mapw');if(!cv||!mw||mw.hidden)return;
  const ch=m.clientHeight,cw=m.clientWidth;if(!ch||!cw||!cv.clientHeight)return;const d=(window.devicePixelRatio||1)*ZOOM,
   want=cv.clientHeight-(mw.classList.contains('lfauOn')?26:0),bad=Math.abs(ch-want)>2||Math.abs(m.height-ch*d)>2+d||Math.abs(m.width-cw*d)>2+d;
  if(!bad){MQZ.sig='';return}const sg=[ch,cw,m.height,m.width,want].join();if(sg===MQZ.sig&&MQZ.n>=2)return;/* the same mismatch: try twice, then leave it (no endless refits) */MQZ.n=sg===MQZ.sig?MQZ.n+1:1;MQZ.sig=sg;MQZ.heal++;FITV++;MAPK='';dirty=true}catch(e){}}
setInterval(mqzCheck,500);
window.MQZ_HOOKS={st:MQZ,check:mqzCheck};
/* ===== end task MQZ ===== */
'''
s=s.replace(A,A+B)
open(p,'w',encoding='utf-8').write(s);print('ok')
