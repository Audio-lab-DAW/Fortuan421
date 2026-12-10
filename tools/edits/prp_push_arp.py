# task PRP (Ilja, 10 Dec 2026): the Repeat button on the Push 1 = an arpeggiator for the pads, shown on the Push display.
# python3 tools/edits/prp_push_arp.py index.html   (re-runnable after a rebase: it stops if the block is already there)
import sys
p=sys.argv[1];s=open(p,encoding='utf-8').read()
if 'task PRP (Ilja' in s: print('already there');sys.exit(0)
anchor="\n/* the Push 1 block on the page: the brightness sliders, grouped */"
assert s.count(anchor)==1,'anchor'
blk=r"""
/* task PRP (Ilja, 10 Dec 2026): Repeat on the Push 1 turns the arpeggiator on. While it is on the button pulses like every button that is on,
   and the Push display shows the arpeggiator (names over the knobs, value, bar; the bottom line says what it plays). Held pads (Note mode,
   or the drum pads) are not played directly: the arpeggiator plays them in time, on the song's beat while playing, freely at the tempo
   when stopped (the first note at once). The buttons right of the pads (1/4, 1/4t ... 1/32t) set the rate. Knobs: Style, Rate, Octaves, Gate,
   Swing, Hold (notes go on after you let go, until new pads are pressed), Velocity. Repeat again turns it off; after another mode button
   took the display, Repeat brings the arpeggiator back first. Played notes go through LIVE, so they record like pad notes.
   Settings are kept in UI.p1arp. PRP.lis = listeners (the app's Push panel). A learned mapping, or another action in the editor mapping, wins. */
const PRP={CC:56,RATES:[['1/4',1],['1/4t',2/3],['1/8',.5],['1/8t',1/3],['1/16',.25],['1/16t',1/6],['1/32',.125],['1/32t',1/12]],
  STY:[['up','Up'],['down','Down'],['updown','Up-down'],['downup','Down-up'],['conv','Converge'],['div','Diverge'],['order','As played'],['rand','Random'],['chord','Repeat'],['thumb','Thumb'],['pinky','Pinky']],
  VEL:[['hit','As hit'],['fixed','Fixed'],['beat','Beat accent'],['ramp','Ramp up']],
  MODE:[110,111,112,113,114,115,50,51,52,53,59],
  on:false,pg:false,d:null,cur:null,pad:new Map(),held:new Map(),down:new Set(),out:new Map(),iv:0,k:-1,cnt:0,ft0:0,ser:0,ord:0,acc:[],now:[],nowT:0,lis:new Set(),lt:{iv:0,sent:-1}};
window.PRP=PRP;
const prpS=()=>{const d={style:'up',rate:4,oct:1,gate:60,swing:0,hold:false,vel:'hit'};const u=UI.p1arp&&typeof UI.p1arp==='object'?UI.p1arp:{};for(const k in d)if(u[k]!==undefined)d[k]=u[k];return d};
function prpChg(){for(const f of PRP.lis){try{f()}catch(e){console.error('Fortuan 4:2:1 Push arpeggiator',e)}}}
function prpSet(k,v){UI.p1arp=Object.assign({},prpS(),{[k]:v});saveUIq();if(k==='hold'&&!v)for(const x of[...PRP.held.keys()])if(!PRP.down.has(x))PRP.held.delete(x);
  if(k==='rate')PRP.k=-1e9;prpRepaint();prpChg()}
const prpNm=p=>{const m=p+24;return P1.NN[((m%12)+12)%12]+(Math.floor(m/12)-2)};
const prpStyle=o=>(PRP.STY.find(x=>x[0]===o.style)||PRP.STY[0]);
const prpVelN=o=>(PRP.VEL.find(x=>x[0]===o.vel)||PRP.VEL[0]);
/* the clock in beats: the song's beat while playing, else a free clock at the tempo that starts with the first held pad */
function prpBeat(){try{if(play.on&&!play.counting){const b=curDisp();if(isFinite(b))return b}}catch(e){}return(performance.now()-PRP.ft0)/60000*(S.bpm||120)}
function prpStart(){const o=prpS(),r=PRP.RATES[o.rate|0][1];PRP.cnt=0;PRP.ft0=performance.now();PRP.k=Math.floor(prpBeat()/r+1e-6)-1;
  if(!PRP.iv)PRP.iv=setInterval(prpTick,4)}
function prpTick(){const now=performance.now();
  for(const[k,t] of PRP.out)if(now>=t){PRP.out.delete(k);noteOff(k)}
  if(!PRP.on||!PRP.held.size){if(!PRP.out.size){clearInterval(PRP.iv);PRP.iv=0}if(PRP.now.length&&now-PRP.nowT>250){PRP.now=[];prpLine4();prpChg()}return}
  const o=prpS(),r=PRP.RATES[o.rate|0][1],b=prpBeat();let nk=PRP.k+1;
  if(b<PRP.k*r-1e-6||b>(nk+2)*r){PRP.k=Math.floor(b/r+1e-6)-1;nk=PRP.k+1}/* a loop jump, a tempo or rate change: back on the grid */
  const sw=(nk&1)?clamp(+o.swing||0,0,75)/100*r*.5:0;
  if(b+1e-6>=nk*r+sw){PRP.k=nk;prpStep(o,r);if(b>=(nk+1)*r)PRP.k=Math.floor(b/r+1e-6)}}/* late after a stall: no burst of catch-up notes */
function prpStep(o,r){const H=[...PRP.held.values()].sort((a,c)=>a.n-c.n);if(!H.length)return;
  const drum=H.every(h=>h.drum),oct=drum?1:clamp(o.oct|0,1,4),ps=H.map(h=>h.p),hv=Math.max(...H.map(h=>h.v||.8));
  const seq=o.style==='chord'?ps:arSeq(ps,o.style,oct,Math.random);if(!seq.length)return;
  const ns=o.style==='chord'?seq:[seq[PRP.cnt%seq.length]],pos=o.style==='chord'?0:(PRP.cnt%seq.length)/Math.max(1,seq.length-1);
  let v=hv;if(o.vel==='fixed')v=100/127;else if(o.vel==='beat'){const bt=PRP.k*r;v=hv*(Math.abs(bt-Math.round(bt))<1e-6?1:.68)}else if(o.vel==='ramp')v=hv*(.5+.5*pos);v=clamp(v,.05,1);
  const ms=Math.max(15,r*clamp(+o.gate||60,5,200)/100*60000/(S.bpm||120)),now=performance.now(),pb=play.on&&!play.counting?curDisp():null;
  for(const p of ns){const src=H.find(h=>((p-h.p)%12+12)%12===0)||H[0],ts=src.ts.filter(t=>S.tracks.includes(t));if(!ts.length)continue;
    const key='prp:'+(++PRP.ser),hs=ts.map(t=>({t,h:voiceOn(t,clamp(p,0,127),v)}));LIVE.set(key,{p,v,hs,b:pb});PRP.out.set(key,now+ms)}
  PRP.cnt++;PRP.now=ns.slice();PRP.nowT=now;try{flashArm()}catch(e){}prpLine4();prpChg()}
/* a pad pressed (from the Push) while the arpeggiator is on: held, not played */
function prpHold(key,p,v,ts,drum){const o=prpS();if(o.hold&&!PRP.down.size)PRP.held.clear();const first=!PRP.held.size;
  PRP.down.add(key);PRP.held.set(key,{p,v,ts,drum,n:++PRP.ord});if(first)prpStart();prpTick();prpChg()}
function prpRel(key){PRP.down.delete(key);if(!prpS().hold)PRP.held.delete(key);if(!PRP.held.size)PRP.cnt=0;prpChg()}
function prpStop(){PRP.held.clear();PRP.down.clear();PRP.pad.clear();for(const k of[...PRP.out.keys()])noteOff(k);PRP.out.clear();PRP.now=[]}
const prpShown=d=>!!(d&&d.p1&&PRP.on&&PRP.pg&&PRP.d===d&&!d.p1.scales&&!d.p1.br&&!ctlOff(d));
function prpOnOff(d,on){PRP.on=!!on;PRP.pg=!!on;PRP.d=d;if(!on)prpStop();P1M.sent={};PRP.lt.sent=-1;try{p1Btns(d);p1Disp(d)}catch(e){}prpChg()}
function prpRepaint(){const d=PRP.d;if(d&&prpShown(d))p1Disp(d)}
/* the display: 8 boxes (name / value / bar), the bottom line says what is going on */
function prpDisp(d){const o=prpS(),Rn=PRP.RATES.length,sty=PRP.STY.findIndex(x=>x[0]===o.style),vl=PRP.VEL.findIndex(x=>x[0]===o.vel);
  p1Line(d,0,p1Cell8(['Style','Rate','Octaves','Gate','Swing','Hold','Velocity','']));
  p1Line(d,1,p1Cell8([prpStyle(o)[1],PRP.RATES[o.rate|0][0],String(o.oct|0),Math.round(o.gate)+'%',Math.round(o.swing)+'%',o.hold?'On':'Off',prpVelN(o)[1],''].map(x=>p1Short(x,8))));
  p1Line(d,2,p1Cell8([p1Bar(Math.max(0,sty)/(PRP.STY.length-1)),p1Bar((o.rate|0)/(Rn-1)),p1Bar(((o.oct|0)-1)/3),p1Bar((o.gate-5)/195),p1Bar(o.swing/75),p1Bar(o.hold?1:0),p1Bar(Math.max(0,vl)/(PRP.VEL.length-1)),'']));
  prpLine4(d,true)}
function prpLine4(d,force){d=d||PRP.d;if(!d||!prpShown(d))return;const t=p1Track()[0],nn=PRP.now.length?PRP.now.slice(0,3).map(prpNm).join(' '):'';
  p1Line(d,3,p1Cell(['Arpeggiator',t?p1bA(t.name):'No instrument',PRP.held.size?(nn?'> '+nn:'...'):'Hold pads to play','Repeat: off']))}
function prpEnc(d,i,raw){const dl=raw<64?raw:raw-128;if(!dl)return;const o=prpS();
  const st=()=>{PRP.acc[i]=(PRP.acc[i]||0)+dl;if(Math.abs(PRP.acc[i])<3)return 0;const s=Math.sign(PRP.acc[i]);PRP.acc[i]=0;return s};
  const lst=(k,L)=>{const s=st();if(!s)return;const j=Math.max(0,L.findIndex(x=>x[0]===o[k]));prpSet(k,L[clamp(j+s,0,L.length-1)][0])};
  if(i===0)lst('style',PRP.STY);else if(i===1){const s=st();if(s)prpSet('rate',clamp((o.rate|0)+s,0,PRP.RATES.length-1))}
  else if(i===2){const s=st();if(s)prpSet('oct',clamp((o.oct|0)+s,1,4))}else if(i===3)prpSet('gate',clamp(Math.round(o.gate+dl),5,200));
  else if(i===4)prpSet('swing',clamp(Math.round(o.swing+dl),0,75));else if(i===5){const s=st();if(s)prpSet('hold',s>0)}else if(i===6)lst('vel',PRP.VEL)}
const prpMine=(d,ch)=>{if(p1fMapped(d,'cc',ch,PRP.CC,true))return false;if(P1M.use()){const e=P1M.get('repeat');if(e&&e.a!=='repeat')return false}return true};
const prpRateMine=(d,ch,n)=>{if(d.p1.ses||p1fMapped(d,'cc',ch,n,true))return false;if(P1M.use()){const e=P1M.get('sc'+n);return!!e&&e.a==='rate'}return true};
/* lights without the editor mapping: Repeat pulses while on (as Accent does), the selected rate is bright, the others dim */
function prpLight(d){if(!d||!d.p1||ctlOff(d)||P1M.use())return;const L=PRP.lt,on=PRP.on&&PRP.d===d;
  if(on&&!L.iv){L.sent=-1;L.iv=setInterval(()=>{const D=PRP.d;if(!PRP.on||!D||!D.p1||ctlOff(D)||P1M.use()){clearInterval(L.iv);L.iv=0;return}
    const ph=(1-Math.cos(2*Math.PI*(performance.now()/1000)/P1M.WSEC[4]))/2,v=[0,1,127][Math.min(2,Math.floor(ph*3))];if(L.sent!==v){L.sent=v;p1Raw(D,[0xB0,PRP.CC,v])}},30)}
  if(!on){if(L.iv){clearInterval(L.iv);L.iv=0}d.p1.btn.set(PRP.CC,1);p1Raw(d,[0xB0,PRP.CC,p1gLed(d,PRP.CC,1)])}
  if(!d.p1.ses){const r=prpS().rate|0;for(let k=0;k<8;k++){const n=43-k,v=k===r?(on?22:19):(on?19:0);if(d.p1.btn.get(n)!==v){d.p1.btn.set(n,v);p1Raw(d,[0xB0,n,v])}}}}
{const _b=p1Btns;p1Btns=function(d){const r=_b.apply(this,arguments);try{prpLight(d)}catch(e){console.error('Fortuan 4:2:1 Push arpeggiator',e)}return r}}
{const _on=P1M.on;P1M.on=function(d,c,a){if(a==='repeat')return PRP.on&&PRP.d===d;if(a==='rate')return(prpS().rate|0)===(c&&c.idx);return _on.apply(this,arguments)}}
{const _d=p1Disp;p1Disp=function(d){if(prpShown(d)){try{prpDisp(d);return}catch(e){console.error('Fortuan 4:2:1 Push arpeggiator',e)}}return _d.apply(this,arguments)}}
/* pads: while the arpeggiator is on, a pad from the Push is held by it instead of played */
{const _o=p1On;p1On=function(m,v){if(PRP.on&&PRP.cur&&PRP.cur===PRP.d){const ts=p1Track();if(!ts.length)return;prpHold('p1:'+m,m-24,v,ts,false);return}return _o.apply(this,arguments)}}
{const _o=p1bDOn;p1bDOn=function(t,p,v){if(PRP.on&&PRP.cur&&PRP.cur===PRP.d&&t){prpHold('p1d:'+p,p,v,[t],true);return}return _o.apply(this,arguments)}}
{const _n=noteOff;noteOff=function(key){if(PRP.down.size&&typeof key==='string'&&PRP.down.has(key)){prpRel(key);return}return _n.apply(this,arguments)}}
{const pf=CTL.profs.find(p=>p.id==='push1'),_m=pf.msg,_y=pf.bye;
  pf.bye=function(d){try{if(PRP.d===d){prpStop();PRP.on=false;PRP.pg=false;PRP.d=null;clearInterval(PRP.lt.iv);PRP.lt.iv=0;prpChg()}}catch(e){}return _y.apply(this,arguments)};
  pf.msg=function(d,a){const st=d.p1,s=a[0],c=s&0xf0;if(!st||s>=0xF0||ML.on)return _m.apply(this,arguments);const ch=s&15,n=a[1],on=a[2]>0;
    if(c===0xB0&&n===PRP.CC&&prpMine(d,ch)){if(on){if(!PRP.on||PRP.d!==d)prpOnOff(d,true);else if(!prpShown(d)&&!st.scales&&!st.br){PRP.pg=true;p1Disp(d);prpChg()}else prpOnOff(d,false)}return}
    if(c===0xB0&&n>=36&&n<=43&&prpRateMine(d,ch,n)){if(on)prpSet('rate',43-n);P1M.sent={};try{p1Btns(d)}catch(e){}return}
    if(prpShown(d)){const e=c===0xB0?P1.ENC.indexOf(n):-1;
      if(e>=0){prpEnc(d,e,a[2]);return}
      if((c===0x90||c===0x80)&&n<=7)return;/* knob touches: the arpeggiator stays on the display */
      if(c===0xB0&&on&&PRP.MODE.includes(n)){PRP.pg=false;const r=_m.apply(this,arguments);try{p1Disp(d)}catch(er){}prpChg();return r}}
    if((c===0x90||c===0x80)&&n>=36&&n<=99){const pk=PRP.pad.get(n);/* the pad's keys, remembered at the press (task P1F answers a release only with the keys it saw made) */
      if(pk&&(c===0x80||!on||!PRP.on)){PRP.pad.delete(n);for(const k of pk)if(PRP.down.has(k))prpRel(k)}
      if(PRP.on&&PRP.d===d&&c===0x90&&on){const o=PRP.cur,D0=new Set(PRP.down);PRP.cur=d;try{return _m.apply(this,arguments)}finally{PRP.cur=o;const nk=[...PRP.down].filter(k=>!D0.has(k));if(nk.length)PRP.pad.set(n,nk)}}}
    return _m.apply(this,arguments)}}
{const _p=ctlPagePaint;ctlPagePaint=function(){const r=_p.apply(this,arguments);try{const w=CTL.host&&CTL.host.querySelector('.p1set'),h=w&&w.querySelector('.p1help');
  if(h&&!h.dataset.prp){h.dataset.prp=1;h.textContent+=' Repeat: the arpeggiator. Hold pads and it plays them in time; the buttons right of the pads set the rate (1/4 to 1/32t), the knobs set style, octaves, gate, swing, hold and velocity. Repeat again turns it off.'}}catch(e){}return r}}
"""
s=s.replace(anchor,blk+anchor)
open(p,'w',encoding='utf-8').write(s);print('ok')
