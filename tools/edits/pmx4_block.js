/* task PMX4 (Ilja, 10 Dec 19:43; replaces PMX3b's Pan & Send toggle): Volume opens and closes the Mixer, and the Push goes into mixer mode
   with the knobs on the 8 volumes. While the Mixer is open, Pan & Send switches the knobs to the pans; pressed again to the sends (one return
   after the other, then back to the pans); it always starts at the pans. Volume goes back to the volumes, and Volume again in volume mode
   closes the Mixer. The button of the current mode (Volume, or Pan & Send for pan and sends) glows smoothly, the other one is steady; with the
   Mixer closed Pan & Send is dark. Opening or closing the Mixer in the app does the same on the Push. Shift + Pan & Send passes through. */
PMX.VOL=114;PMX.PAN=115;PMX.COLS=PMX.COLS.filter(r=>!r.includes(PMX.VOL));
Object.defineProperty(PMX,'TAP',{configurable:true,get(){return PMX.tp.cc||PMX.VOL},set(v){}});
const pmxRet=b=>{const R=RETN();if(!R.length)return null;return R.find(r=>r.id===b.sret)||R[0]};
const pmxSndId=(t,r)=>t&&r?'mx:'+t.id+':s:'+r.id:'';
const pmxSndGet=(t,r)=>+((t&&r&&t.sends||{})[r.id])||0;
function pmxSndSet(t,r,v){v=clamp(v,0,1);t.sends=t.sends||{};if(v>0)t.sends[r.id]=v;else delete t.sends[r.id];try{sgSoon()}catch(e){}changed(false)}
const pmxSndTxt=v=>{try{if(typeof SPEC_SEND!=='undefined'&&SPEC_SEND.f)return p1bA(SPEC_SEND.f(v)).replace(/\s*dB$/i,'').replace(/\s+/g,'')}catch(e){}return Math.round(v*100)+'%'};
/* the mapping's own wave (P1M.wv) must not also drive Volume or Pan & Send while the glow runs */
function pmxWvOff(){try{if(P1M.wv&&P1M.wv.some(w=>w.num===PMX.VOL||w.num===PMX.PAN))P1M.wv=P1M.wv.filter(w=>w.num!==PMX.VOL&&w.num!==PMX.PAN)}catch(e){}}
function pmxRx(d,cc,v){const st=d.p1;st.btn.set(cc,v);PMX.raw=1;try{p1Raw(d,[0xB0,cc,v])}finally{PMX.raw=0}}
/* the glow: Volume in volume mode, Pan & Send in pan or sends mode; the other one steady */
pmxTapTick=function(){const T=PMX.tp;T.tm=0;const d=pmxDevs()[0]||null;
  const on=!!(d&&pmxMix()&&pmxOn(d)&&!(typeof p1fMapped==='function'&&(p1fMapped(d,'cc',0,PMX.VOL,true)||p1fMapped(d,'cc',0,PMX.PAN,true))));
  if(!on){const o=T.d;T.d=null;T.sent=-1;T.cc=0;if(o&&o.p1&&CTL.devs.get(o.id)===o&&!ctlOff(o)){try{P1M.sent={};p1Btns(o)}catch(e){}}return}
  const em=p1b(d).em,A=em==='pan'||em==='snd'?PMX.PAN:PMX.VOL,B=A===PMX.VOL?PMX.PAN:PMX.VOL;
  if(T.d!==d||T.cc!==A){T.d=d;T.cc=A;T.sent=-1;T.t0=performance.now()}
  const ph=((performance.now()-T.t0)/1600)%1,g=(1-Math.cos(2*Math.PI*ph))/2,v=g>.62?127:g>.22?4:1;
  pmxWvOff();if(T.sent!==v){T.sent=v;pmxRx(d,A,v)}if(d.p1.btn.get(B)!==4)pmxRx(d,B,4);
  T.tm=setTimeout(pmxTapTick,60)};
/* other light code: Volume and Pan & Send are held back while the glow runs; with the Mixer closed Pan & Send is dark */
{const _s=ctlSend;ctlSend=function(d,bytes){if(bytes&&bytes.length===3&&bytes[0]===0xB0&&(bytes[1]===PMX.VOL||bytes[1]===PMX.PAN)&&d&&d===PMX.tp.d&&PMX.tp.tm)return true;return _s.apply(this,arguments)}}
{const _b=p1Btns;p1Btns=function(d){const r=_b.apply(this,arguments);try{if(d&&d.p1&&!ctlOff(d)){const T=PMX.tp;
  if(T.tm&&T.d===d){pmxWvOff();const B=T.cc===PMX.VOL?PMX.PAN:PMX.VOL;P1M.sent[B]=4;pmxRx(d,B,4)}
  else if(!pmxMix()&&!(typeof p1fMapped==='function'&&p1fMapped(d,'cc',0,PMX.PAN,true))){P1M.sent[PMX.PAN]=0;if(d.p1.btn.get(PMX.PAN)!==0)pmxRx(d,PMX.PAN,0)}}}catch(e){}return r}}
/* the knobs in sends mode */
{const _e=p1bEnc;p1bEnc=function(d,i,raw){const b=p1b(d);if(!(pmxOn(d)&&b.em==='snd'))return _e.apply(this,arguments);
  const dl=raw<64?raw:raw-128,dn=dl/127*(b.shift?.1:1),t=p1bRow(d)[i],R=pmxRet(b);if(t&&R&&t.kind!=='return'){const id=pmxSndId(t,R);if(CT.has(id))p1bNudge(d,id,dn);else pmxSndSet(t,R,pmxSndGet(t,R)+dn)}p1Disp(d)}}
/* the display in sends mode: names, send level, its bar, which return */
{const _d=pmxDisp;pmxDisp=function(d){const b=p1b(d);if(b.em!=='snd')return _d.apply(this,arguments);const r=pmxRet(b);if(!r){b.em='pan';return _d.apply(this,arguments)}
  if(selT!==b.sel){b.sel=selT;const k=S.tracks.findIndex(t=>t.id===selT);if(k>=0&&(k<b.tb||k>=b.tb+8))b.tb=Math.floor(k/8)*8}
  const row=p1bRow(d),val=id=>{const C=CT.get(id);if(!C)return'';try{return p1bA(C.spec.f(C.get())).replace(/\s*dB$/i,'').replace(/\s+/g,'')}catch(e){return''}};
  p1Line(d,0,p1Cell8(p1b8(row.map(x=>p1Nm(p1bA(x.name),x.id===selT)))));
  p1Line(d,1,p1Cell8(p1b8(row.map(x=>x.kind==='return'?'':pmxSndTxt(pmxSndGet(x,r))))));
  p1Line(d,2,p1Cell8(p1b8(row.map(x=>x.kind==='return'?'':p1Bar(pmxSndGet(x,r),false)))));
  p1Line(d,3,p1Cell8(p1b8(row.map((x,i)=>i?'':(/^return\s+/i.test(r.name)?p1bA(r.name).replace(/^return\s+/i,'Send '):'Send '+p1bA(r.name)).slice(0,8)))))}}
function pmxMode(d,em){const b=p1b(d);b.em=em;if(em==='pan'||em==='vol')b.sret=null;try{p1Disp(d);P1M.sent={};p1Btns(d)}catch(e){}PMX.tp.t0=performance.now();PMX.tp.sent=-1;pmxTap()}
function pmxClose(){const w=document.getElementById('mixWin'),x=w&&w.querySelector('.fwc');if(x)x.click();else if(w)w.hidden=true}
{const pf=CTL.profs.find(p=>p.id==='push1'),_m=pf.msg;
  pf.msg=function(d,a){const st=d&&d.p1;if(!st||ML.on||(a[0]&0xf0)!==0xB0||(a[1]!==PMX.VOL&&a[1]!==PMX.PAN)||ctlOff(d))return _m.apply(this,arguments);
    const n=a[1],ms=ctlIndex().byM.get(ctlKey('cc',a[0]&15,n));if(ms&&ms.some(m=>m.dev==='*'||m.dev===d.name))return _m.apply(this,arguments);
    if(typeof p1fMapped==='function'&&p1fMapped(d,'cc',a[0]&15,n,true))return _m.apply(this,arguments);
    const b=p1b(d);if(b.shift&&n===PMX.PAN)return _m.apply(this,arguments);
    if(a[2]===0)return;
    if(n===PMX.VOL){
      if(!pmxMix()){if(!pmxUse()){UI.p1mx=true;saveUI()}st.pmxOut=false;b.em='vol';openMixer();setTimeout(()=>{try{pmxSync();pmxMode(d,'vol')}catch(e){}},0);return}
      if(!pmxOn(d)){st.pmxOut=false;if(!pmxUse()){UI.p1mx=true;saveUI()}b.em='vol';pmxSync();pmxMode(d,'vol');return}
      if(b.em!=='vol'){pmxMode(d,'vol');return}
      pmxClose();setTimeout(()=>{try{pmxSync()}catch(e){}},0);return}
    /* Pan & Send */
    if(!pmxMix())return;/* dark and does nothing while the Mixer is closed */
    if(!pmxOn(d)){st.pmxOut=false;if(!pmxUse()){UI.p1mx=true;saveUI()}pmxSync();pmxMode(d,'pan');return}
    if(b.em!=='pan'&&b.em!=='snd'){pmxMode(d,'pan');return}
    const R=RETN();if(!R.length){pmxMode(d,'pan');return}
    if(b.em==='pan'){b.sret=R[0].id;pmxMode(d,'snd');return}
    const i=R.findIndex(r=>r.id===b.sret);if(i>=0&&i<R.length-1){b.sret=R[i+1].id;pmxMode(d,'snd');return}
    pmxMode(d,'pan')}}
/* the Mixer opened in the app: volume mode first */
{const _o=pmxSync;pmxSync=function(){const was=PMX.mo;const r=_o.apply(this,arguments);try{if(PMX.mo&&!was)for(const d of pmxDevs()){const b=p1b(d);if(b.em==='pan'||b.em==='snd'){b.em='vol';b.sret=null}}}catch(e){}return r}}
/* PMX5 (Ilja, 10 Dec 23:48): with the Mixer closed Volume must not pulse: the mapping's own "on" for Volume / Pan & Send only counts while the Mixer
   mode is active (then the glow above drives them); otherwise both stay steady (Pan & Send dark) */
{const _on=P1M.on;P1M.on=function(d,c,a){if((a==='m_volume'||a==='m_pan')&&!pmxOn(d))return false;return _on.apply(this,arguments)}}
