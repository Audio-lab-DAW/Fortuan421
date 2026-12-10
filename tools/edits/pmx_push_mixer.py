# task PMX (Ilja, 10 Dec 2026): Push 1 mixer mode while the Mixer is open. Re-run safe: replaces an older PMX block.
import sys,re
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
A='/* ===== task PMX'
Z='/* ===== end of task PMX ===== */\n'
if A in s:
    i=s.index(A);j=s.index(Z,i)+len(Z);s=s[:i]+s[j:]
anchor='/* ===== end of task LNV ===== */\n'
k=s.index(anchor)+len(anchor)
blk=r'''/* ===== task PMX (Ilja, 10 Dec 2026): the Push 1 in mixer mode while the Mixer is open. "When you open the mixer and your Ableton Push is
   connected, it should go into mixer mode and give visual feedback." The 64 pads are 8 level meters (one column a track, the same 8-track bank
   as the button rows, filled from the bottom by the track's live level, green-yellow-red, smooth fall); the display shows each column's track
   name (► selected), volume (Pan & Send: pan), its bar, and pan (or volume) with M S R for mute, solo, armed; the 8 knobs move volume or pan.
   The 8 buttons right of the pads (1/32t at the bottom to 1/4 at the top, CC 36-43) are the master level meter, Master lights just under
   clipping (-0.5 dB) and the red Stop while the master clips (held 1.5 s); otherwise both are dark. The two button columns on the right (Select/Shift at the bottom up to Volume/Pan & Send) stay dark and
   light as a line going up and down while a mixer parameter moves. Pressing a pad selects that column's track; Left/Right move the bank by
   one track. Note, Session, Scales, Device, Browse, Repeat, Add Effect, Add Track leave mixer mode (Volume brings it back while the Mixer is open).
   The Mixer gets the blue Push focus box (task PFB's layer) and a Push button left of its grab handle that turns mixer mode off and on (remembered in UI.p1mx, on by
   default). Cheap: one 25-per-second timer only while a Push is in mixer mode, reading the analysers the meters already use, sending only
   the pad and button lights that changed. ===== */
const PMX={iv:0,n:0,raw:0,mo:false,lv:new Map(),m:-90,clipT:-1e9,pv:null,buf:new Map(),
  THR:[-48,-36,-27,-20,-14,-9,-5,-1.5],PADC:[0,21,21,21,21,13,9,5],SCC:[22,22,22,22,22,16,10,4],
  COLS:[[48,49],[50,51],[52,53],[54,55],[56,57],[58,59],[60,61],[62,63],[110,111],[112,113],[114,115]],
  LEAVE:[50,51,58,110,111,52,53,56],OWN:new Set([28,29,36,37,38,39,40,41,42,43]),sends:0};
for(const r of PMX.COLS)for(const c of r)PMX.OWN.add(c);
window.PMX=PMX;
const pmxMix=()=>{const w=document.getElementById('mixWin');return!!(w&&w.isConnected&&!w.hidden)};
const pmxUse=()=>UI.p1mx!==false;
const pmxOn=d=>!!(d&&d.p1&&d.p1.pmxA);
const pmxDevs=()=>[...CTL.devs.values()].filter(d=>d.prof&&d.prof.id==='push1'&&d.p1&&!ctlOff(d));
function pmxWant(d){const st=d.p1;return pmxUse()&&pmxMix()&&!st.pmxOut&&!st.scales&&!st.br&&!ctlOff(d)}
/* while in mixer mode, the pads, the right-hand meters and the two button columns are this block's: other layers' writes to them are held back */
function pmxBlock(d,a){if(PMX.raw||(typeof P1W!=='undefined'&&P1W.own)||!d.p1||!d.p1.pmxA||!a||a.length<3)return false;const c=a[0]&0xF0;
  if((c===0x90||c===0x80)&&a[1]>=36&&a[1]<=99)return true;return c===0xB0&&PMX.OWN.has(a[1])}
function pmxHook(d){const o=d&&d.out;if(!o||o.__pmx)return;const f=o.send;o.send=function(a){if(pmxBlock(d,a))return;return f.apply(this,arguments)};o.__pmx=1}
const pmxTx=(d,a)=>{PMX.raw=1;try{p1Send(d,a);PMX.sends++}finally{PMX.raw=0}};
function pmxPad(d,n,c){const st=d.p1;if(st.led.get(n)===c)return 0;st.led.set(n,c);pmxTx(d,[0x90,n,c]);return 1}
function pmxBtn(d,cc,v){const st=d.p1;if(st.btn.get(cc)===v)return;st.btn.set(cc,v);pmxTx(d,[0xB0,cc,v])}
/* task PMX3: one-colour buttons (Master, Stop, the two right columns) go out raw: the brightness settings (P1G) turn a 0 into dim there */
function pmxBtnR(d,cc,v){const st=d.p1;if(st.btn.get(cc)===v)return;st.btn.set(cc,v);PMX.raw=1;try{p1Raw(d,[0xB0,cc,v]);PMX.sends++}finally{PMX.raw=0}}
/* the loudest sample the analyser holds (421Thalamus's levels come through the same call); 0 when there is none */
function pmxPk(an){if(!an||!an.getFloatTimeDomainData)return 0;const n=an.fftSize|0;if(!n)return 0;let b=PMX.buf.get(n);if(!b){b=new Float32Array(n);PMX.buf.set(n,b)}
  try{an.getFloatTimeDomainData(b)}catch(e){return 0}let m=0;for(let i=0;i<n;i++){const v=b[i]<0?-b[i]:b[i];if(v>m)m=v}return m}
const pmxDb=x=>x>1e-6?20*Math.log10(x):-90;
/* enter / leave, the Mixer's box and button, the timer */
function pmxSync(){pmxWatch();const mo=pmxMix();if(mo&&!PMX.mo)for(const d of pmxDevs())d.p1.pmxOut=false;if(mo!==PMX.mo&&PMX.ready)pmxCue(mo);PMX.mo=mo;PMX.ready=1;let any=false;
  for(const d of pmxDevs()){const st=d.p1,want=pmxWant(d),b=p1b(d);
    if(want&&!st.pmxA){st.pmxA=1;st.pmxEm=b.em;if(b.em==='dev')b.em='vol';pmxHook(d);PMX.n++;p1Paint(d)}
    else if(!want&&st.pmxA)pmxLeave(d);
    if(st.pmxA)any=true}
  for(const d of CTL.devs.values())if(d.p1&&d.p1.pmxA&&(ctlOff(d)||!(d.prof&&d.prof.id==='push1')))d.p1.pmxA=0;
  if(any&&!PMX.iv)PMX.iv=setInterval(pmxTick,40);else if(!any&&PMX.iv){clearInterval(PMX.iv);PMX.iv=0}
  pmxUi(any);if(mo&&typeof pmxTap==='function')pmxTap()}
function pmxLeave(d){const st=d.p1,b=p1b(d);st.pmxA=0;if(st.pmxEm==='dev')b.em='dev';st.pmxEm=null;
  for(const c of PMX.OWN)if(st.btn.get(c))p1Send(d,[0xB0,c,0]);for(let n=36;n<100;n++)st.led.delete(n);for(const c of PMX.OWN)st.btn.delete(c);try{if(typeof P1M!=='undefined'&&P1M)P1M.sent={}}catch(e){}p1Paint(d)}
function pmxUi(any){const w=document.getElementById('mixWin');if(!w)return;const h=w.querySelector('.fwh');if(!h)return;let bt=h.querySelector('#p1mxB');
  if(!bt){bt=document.createElement('button');bt.id='p1mxB';bt.className='mvi mvspo p1mxb';bt.type='button';
    bt.title='Push mixer mode: while the Mixer is open your Ableton Push shows the track levels on its pads, the master level on the buttons right of the pads, and its knobs move the volumes. Click to turn it off or on.';
    bt.setAttribute('aria-label','Push mixer mode');bt.innerHTML=(typeof KBP!=='undefined'&&KBP.ICON?KBP.ICON:'')+'<span>Push</span>';
    bt.onclick=e=>{e.stopPropagation();UI.p1mx=!pmxUse();saveUI();if(UI.p1mx)for(const d of pmxDevs())d.p1.pmxOut=false;pmxSync()};
    bt.addEventListener('pointerdown',e=>e.stopPropagation());h.insertBefore(bt,h.firstChild)}
  const has=pmxDevs().length>0;if(bt.hidden===has)bt.hidden=!has;bt.classList.toggle('on',pmxUse());bt.setAttribute('aria-pressed',pmxUse()?'true':'false');
  if(w.classList.contains('p1mxOn')!==any)w.classList.toggle('p1mxOn',any)}
function pmxWatch(){const w=document.getElementById('mixWin');if(!w||w._pmxW)return;w._pmxW=1;new MutationObserver(()=>{try{pmxSync()}catch(e){}}).observe(w,{attributes:true,attributeFilter:['hidden']})}
/* the display: names, volume (or pan) value and bar, then pan (or volume) and M S R */
function pmxDisp(d){const b=p1b(d),T=S.tracks;if(selT!==b.sel){b.sel=selT;const k=T.findIndex(t=>t.id===selT);if(k>=0&&(k<b.tb||k>=b.tb+8))b.tb=Math.floor(k/8)*8}
  const row=p1bRow(d),pan=b.em==='pan',pre=pan?'hp:':'hd:',alt=pan?'hd:':'hp:',val=id=>{const C=CT.get(id);if(!C)return'';try{return p1bA(C.spec.f(C.get())).replace(/\s*dB$/i,'').replace(/\s+/g,'')}catch(e){return''}};
  p1Line(d,0,p1Cell8(p1b8(row.map(x=>p1Nm(p1bA(x.name),x.id===selT)))));
  p1Line(d,1,p1Cell8(p1b8(row.map(x=>val(pre+x.id)))));
  p1Line(d,2,p1Cell8(p1b8(row.map(x=>p1BarOf(pre+x.id)))));
  p1Line(d,3,p1Cell8(p1b8(row.map(x=>{const f=(x.mute?'M':'')+(x.solo?'S':'')+(x.arm?'R':'');return(val(alt+x.id).slice(0,f?7-f.length:8)+(f?' '+f:'')).slice(0,8)}))))}
/* one frame: the 8 track meters on the pads, the master on the scene buttons, Stop on a clip, the parameter line */
function pmxFrame(d){const st=d.p1,row=p1bRow(d),now=performance.now(),T=PMX.THR;let ch=0;
  for(let x=0;x<8;x++){const t=row[x];let db=-90;
    if(t){const N=typeof NODES!=='undefined'&&NODES.get(t.id),pk=N?Math.max(pmxPk(N.aL||N.an),pmxPk(N.aR)):0;db=Math.max(pmxDb(pk),(PMX.lv.has(t.id)?PMX.lv.get(t.id):-90)-1.2);PMX.lv.set(t.id,db)}
    const tc=t?p1Col(t.color):0,g=tc>=4&&tc<64?tc-((tc-4)%4):-1,sel=t&&t.id===selT;
    for(let y=0;y<8;y++){let c=0;if(t){const lit=db>=T[y];
        if(y===0)c=lit?(g>=0?g+1:3):sel?(g>=0?g:2):(g>=0?g+3:1);else c=lit?PMX.PADC[y]:0}
      ch+=pmxPad(d,36+y*8+x,c)}}
  const mp=Math.max(pmxPk(typeof anL!=='undefined'?anL:null),pmxPk(typeof anR!=='undefined'?anR:null));if(mp>=.999)PMX.clipT=now;
  PMX.m=Math.max(pmxDb(mp),PMX.m-1.2);for(let i=0;i<8;i++)pmxBtn(d,36+i,PMX.m>=T[i]?PMX.SCC[i]:0);
  pmxBtnR(d,28,PMX.m>=-.5?127:0);/* Master: the very top of the meter, just under clipping */
  pmxBtnR(d,P1B.CC.stop,now-PMX.clipT<1500?127:0);/* Stop: clipping, held 1.5 s */
  const pv=PMX.pv,on=pv&&now-pv.at<1200,k=on?Math.round(clamp(pv.n,0,1)*(PMX.COLS.length-1)):-1;
  PMX.COLS.forEach((r,i)=>{const v=!on?0:i===k?127:i<k?1:0;for(const c of r)pmxBtnR(d,c,v)});
  if(ch&&typeof p1pSoon==='function')try{p1pSoon()}catch(e){}
  PMX.tk=(PMX.tk|0)+1;if(PMX.tk%6===0)pmxDisp(d)}
function pmxTick(){try{pmxSync();if(!PMX.iv)return;for(const d of pmxDevs())if(d.p1.pmxA)pmxFrame(d)}catch(e){console.error('Fortuan 4:2:1 Push mixer mode',e)}}
/* a mixer parameter moved (Push knob, mouse, MIDI): remember its position for the line on the button columns */
const pmxIsMx=id=>/^(hd|hp|mx):|^ms$|^fx:(vol|pan)$/.test(String(id));
function pmxWrap(id){if(!pmxIsMx(id))return;const C=CT.get(id);if(!C||C._pmx||typeof C.set!=='function')return;const s0=C.set;C._pmx=1;
  C.set=function(v){const r=s0.apply(this,arguments);try{if(PMX.iv&&C.spec&&C.spec.n)PMX.pv={n:+C.spec.n(C.get())||0,at:performance.now(),id}}catch(e){}return r}}
{const _c=ctl;ctl=function(kind,id){const r=_c.apply(this,arguments);try{pmxWrap(id)}catch(e){}return r}}
try{for(const id of CT.keys())pmxWrap(id)}catch(e){}
/* the painters: mixer mode first (outermost) */
{const _d=p1Disp;p1Disp=function(d){if(pmxOn(d))return pmxDisp(d);return _d.apply(this,arguments)}}
{const _p=p1Pads;p1Pads=function(d){if(pmxOn(d)){pmxFrame(d);return}return _p.apply(this,arguments)}}
/* the Push's messages in mixer mode */
{const pf=CTL.profs.find(p=>p.id==='push1'),_m=pf.msg,_a=pf.attach,_dt=pf.detach,_y=pf.bye;
  pf.msg=function(d,a){const st=d&&d.p1,s=a[0],c=s&0xf0;if(!st||s>=0xF0||ML.on)return _m.apply(this,arguments);
    if(!st.pmxA){if(c===0xB0&&a[1]===P1B.CC.vol&&a[2]>0&&st.pmxOut&&pmxMix()&&pmxUse()){st.pmxOut=false;const r=_m.apply(this,arguments);pmxSync();return r}return _m.apply(this,arguments)}
    if((c===0x90||c===0x80)&&a[1]>=36&&a[1]<=99){if(c===0x90&&a[2]>0){const t=p1bRow(d)[(a[1]-36)%8];if(t&&t.id!==selT)selectTrack(t.id)}return}
    if(c===0xA0&&a[1]>=36&&a[1]<=99)return;
    if(c===0xB0){const n=a[1],v=a[2],on=v>0,b=p1b(d);
      const ms=ctlIndex().byM.get(ctlKey('cc',s&15,n));if(ms&&ms.some(m=>m.dev==='*'||m.dev===d.name))return _m.apply(this,arguments);
      if(n>=36&&n<=43)return;
      if(P1.ENC.includes(n)){AQO.g=performance.now();p1bEnc(d,P1.ENC.indexOf(n),v);return}
      if(n===P1B.CC.left||n===P1B.CC.right){if(on){b.tb=clamp(b.tb+(n===P1B.CC.right?1:-1),0,Math.max(0,S.tracks.length-8));p1All()}return}
      if(PMX.LEAVE.includes(n)){if(!on)return _m.apply(this,arguments);st.pmxOut=true;pmxSync();
        if(n===P1B.CC.dev)b.em='vol';/* so Device goes to Device mode (not its browser) */
        if(n===51&&st.ses)return p1Paint(d);/* Session was on behind the meters: show it */
        return _m.apply(this,arguments)}
      return _m.apply(this,arguments)}
    return _m.apply(this,arguments)};
  pf.attach=function(d){const r=_a.apply(this,arguments);setTimeout(()=>{try{pmxSync()}catch(e){}},0);return r};
  pf.detach=function(d){if(d&&d.p1)d.p1.pmxA=0;const r=_dt.apply(this,arguments);setTimeout(()=>{try{pmxSync()}catch(e){}},0);return r};
  pf.bye=function(d){if(d&&d.p1)d.p1.pmxA=0;const r=_y.apply(this,arguments);setTimeout(()=>{try{pmxSync()}catch(e){}},0);return r}}
{const _o=openMixer;openMixer=function(){const r=_o.apply(this,arguments);try{pmxWatch();pmxSync()}catch(e){}return r}}
{const _p=ctlPagePaint;ctlPagePaint=function(){const r=_p.apply(this,arguments);try{pmxSync()}catch(e){}return r}}
setTimeout(()=>{try{pmxWatch();pmxSync()}catch(e){}},0);
/* the blue Push focus box (task PFB's layer): around the whole Mixer, and around the 8 strips the pads show */
if(typeof pfbPlan==='function'&&typeof pfbKey==='function'){const _pl=pfbPlan,_k=pfbKey;
  /* (task PFB v3, Ilja 10 Dec 06:46: only the 8 strips the Push works on, plus the track header box; no box round the whole Mixer) */
  pfbPlan=function(d){if(!pmxOn(d))return _pl.apply(this,arguments);const T=(_pl.apply(this,arguments)||[]).filter(x=>x&&x.under!==undefined&&x.els&&x.els[0]&&x.els[0].matches&&x.els[0].matches('#hdrin .hdr')).slice(0,1);
    const m=p1bRow(d).map(x=>pfbMix(x.id)).filter(Boolean);if(m.length)T.push({els:m,clip:document.querySelector('#mixWin .mxs'),stop:document.querySelector('#mixWin .mx.master')});return T};
  pfbKey=function(d){return _k.apply(this,arguments)+'|pmx'+(pmxOn(d)?1:0)}}
{const st=document.createElement('style');st.textContent=(typeof pfbPlan==='function'?'':'#mixWin.p1mxOn{outline:1.5px solid #3d8bff;outline-offset:1px}')+
  '#mixWin>.fwh #p1mxB{order:-1;margin-right:6px;gap:5px}#mixWin>.fwh #p1mxB svg{width:14px;height:14px}#mixWin>.fwh #p1mxB.on{color:#7fb8ff}#mixWin>.fwh #p1mxB[hidden]{display:none!important}';document.head.appendChild(st)}
/* task PMX2 (Ilja, 10 Dec 02:15): Tap Tempo opens and closes the Mixer (Shift + Tap Tempo taps the tempo). Opening plays a pad wave from
   the top left to the bottom right, closing a different one: the pads close in from the outside to the middle (both through task P1W's cue
   timer, also when the Mixer opens or closes in the app). While the Mixer is open, Tap Tempo glows smoothly on and almost off (shades
   1 -> 4 -> 127, a 1.6 s cosine, sent only when the shade changes); closed it is dim as before. */
PMX.TAP=3;PMX.tp={tm:0,sent:-1,d:null,t0:0};
function pmxCue(open){if(typeof P1W==='undefined'||!P1W.cue)return;for(const d of pmxDevs())P1W.cue(d,open?'mxo':'mxc');pmxTap()}
{const _at=p1wAt;p1wAt=function(fx,x,y,ms){
  if(fx.k==='mxo'){const s0=x+(7-y),f=-1.5+17*ms/fx.ms,dd=Math.abs(s0-f);return dd<.5?1:dd<1.5?.4:0}
  if(fx.k==='mxc'){const r=Math.max(Math.abs(x-3.5),Math.abs(y-3.5)),f=4.5-5*ms/fx.ms,dd=Math.abs(r-f);return dd<.5?1:dd<1.1?.4:0}
  return _at.apply(this,arguments)}}
{const _st=p1wStart;p1wStart=function(d,k){const r=_st.apply(this,arguments);if((k==='mxo'||k==='mxc')&&P1W.fx&&P1W.fx.k===k)P1W.fx.ms=k==='mxo'?300:280;return r}}
function pmxTapOwn(d){return!!(d&&d.p1&&!ctlOff(d)&&pmxMix()&&!(typeof p1fMapped==='function'&&p1fMapped(d,'cc',0,PMX.TAP,true)))}
function pmxTapTick(){const T=PMX.tp;T.tm=0;const d=pmxDevs()[0]||null;
  if(!d||!pmxTapOwn(d)){if(T.d&&T.d.p1&&CTL.devs.get(T.d.id)===T.d&&!ctlOff(T.d)){T.d.p1.btn.set(PMX.TAP,1);p1Raw(T.d,[0xB0,PMX.TAP,1])}T.d=null;T.sent=-1;return}
  if(T.d!==d){T.d=d;T.sent=-1;T.t0=performance.now()}
  const ph=((performance.now()-T.t0)/1600)%1,g=(1-Math.cos(2*Math.PI*ph))/2,v=g>.62?127:g>.22?4:1;
  if(T.sent!==v){T.sent=v;d.p1.btn.set(PMX.TAP,v);p1Raw(d,[0xB0,PMX.TAP,v])}T.tm=setTimeout(pmxTapTick,60)}
function pmxTap(){if(!PMX.tp.tm)pmxTapTick()}
/* while it glows, the older light code's Tap Tempo messages are dropped */
{const _s=ctlSend;ctlSend=function(d,bytes){if(bytes&&bytes.length===3&&bytes[0]===0xB0&&bytes[1]===PMX.TAP&&d&&d===PMX.tp.d&&PMX.tp.tm)return true;return _s.apply(this,arguments)}}
{const pf=CTL.profs.find(p=>p.id==='push1'),_m=pf.msg;
  pf.msg=function(d,a){const st=d&&d.p1;if(!st||ML.on||a[0]!==0xB0||a[1]!==PMX.TAP)return _m.apply(this,arguments);
    const ms=ctlIndex().byM.get(ctlKey('cc',0,PMX.TAP));if(ms&&ms.some(m=>m.dev==='*'||m.dev===d.name))return _m.apply(this,arguments);
    if(p1b(d).shift)return _m.apply(this,arguments);/* Shift + Tap Tempo: tap the tempo */
    if(a[2]>0){if(pmxMix()){const w=document.getElementById('mixWin'),x=w&&w.querySelector('.fwc');if(x)x.click();else if(w)w.hidden=true}else openMixer();setTimeout(()=>{try{pmxSync()}catch(e){}},0)}
    return}}
/* ===== end of task PMX ===== */
'''
s=s[:k]+blk+s[k:]
open(p,'w',encoding='utf-8').write(s);print('ok')
