/* v0.000 (task NP 22, lane V): MIDI clock and MIDI time code (FT-F39a) in step with 421Brain's sound. The page sends the clock
   and the time code ahead with Web MIDI time stamps placed by the web audio clock's output time (ftF39Perf); while 421Thalamus
   plays, the sound comes out of 421Thalamus's own device, later or earlier than that by its head start, its quanta and its
   output latency (tens of ms), so drum machines and time code readers ran off by that much. Now, while 421Thalamus plays and
   the clock or time code is sent (or followed), the page asks it every 100 to 250 ms which second of the song comes out now
   (alengine 0.71, new command 'where'; the shell passes it); the time of the answer is the middle of its round trip (answers
   slower than 12 ms are dropped). The difference to the web clock's own idea of that second (folded by the loop's length) is
   kept as the median of the last seven answers (NPMC.D), and every time stamp ftF39Perf gives moves by it; the follow side's
   head start (ftF39Lead) moves by it too. The timing offset field still moves everything by hand on top. 421Thalamus off, or
   nothing sent or followed: nothing changes (ftF39Perf and ftF39Lead return what they did, bit for bit). The web engine is
   unchanged. The MIDI sync window's status line says "in step with 421Thalamus" with the measured shift. Names npMc..., NPMC. */
const NPMC={D:null,S:[],busy:false,at:0,key:-1,n:0,drop:0,far:0,rt:0,last:null,perf0:null,lead0:null};
function npMcOn(){try{if(!(typeof NBE==='object'&&NBE.on&&NBE.ready&&play.on&&ctx))return false;const c=ftF39Cfg();return !!(FT39.o||(c.ik!=='off'&&c.id))}catch(e){return false}}
/* the second of the song the web clock says is heard at page time p (ms) */
function npMcWebSec(p){const ofs=(+ftF39Cfg().ofs||0),t1=ctx.currentTime,p1=NPMC.perf0(t1)-ofs,t=t1+(p-p1)/1000;
  return secOf(play.b0)+(t-play.t0)}
/* the web second minus the heard one, folded by the loop's length while a loop plays */
function npMcDiff(web,heard){let d=web-heard;try{if(S.loop&&!play.past){const L=secOf(loopB())-secOf(loopA());if(L>.05)d-=L*Math.round(d/L)}}catch(e){}return d}
function npMcTake(d){const S2=NPMC.S;S2.push(d);if(S2.length>7)S2.shift();const s=S2.slice().sort((a,b)=>a-b);NPMC.D=s[s.length>>1];NPMC.n++}
async function npMcPoll(){if(NPMC.busy)return;if(!npMcOn()){NPMC.key=-1;return}const A=typeof nbApi==='function'&&nbApi();if(!A||!A.cmd)return;
  if(NPMC.key!==NBE.starts){NPMC.key=NBE.starts;NPMC.S=[]}
  NPMC.busy=true;try{const p0=performance.now(),r=await A.cmd('where'),p1=performance.now();NPMC.rt=p1-p0;NPMC.last=r;
    if(!r||r.ok===false||r.heard==null||!isFinite(+r.heard)||!npMcOn())return;
    if(p1-p0>12){NPMC.drop++;return}
    const d=npMcDiff(npMcWebSec((p0+p1)/2),+r.heard);if(!isFinite(d)||Math.abs(d)>2){NPMC.far++;return}
    npMcTake(d)}catch(e){}finally{NPMC.busy=false}}
setInterval(()=>{const now=performance.now();if(now-NPMC.at<(NPMC.S.length<3?90:240))return;NPMC.at=now;npMcPoll()},50);
/* the time stamps: the web clock's, moved by the measured shift while 421Thalamus plays */
NPMC.perf0=ftF39Perf;
ftF39Perf=function(t){const r=NPMC.perf0.apply(this,arguments);if(NPMC.D!=null&&npMcOn())return r+NPMC.D*1000;return r};
NPMC.lead0=ftF39Lead;
ftF39Lead=function(){const r=NPMC.lead0.apply(this,arguments);try{if(NPMC.D!=null&&typeof NBE==='object'&&NBE.on&&NBE.ready)return r+NPMC.D}catch(e){}return r};
{const _st=ftF39State;ftF39State=function(){const s=_st.apply(this,arguments);try{if(s&&NPMC.D!=null&&NPMC.S.length&&npMcOn()&&FT39.o){const ms=Math.round(NPMC.D*1000);s.text=(s.text?s.text+' · ':'')+'In step with 421Thalamus ('+(ms>=0?'+':'')+ms+' ms)'}}catch(e){}return s}}
/* end of task NP 22 */
