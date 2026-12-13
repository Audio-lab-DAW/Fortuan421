/* ===== task PHM (Ilja, 13 Dec 2026): a short press and a hold are two different things on the Push 1's Repeat, Scales and Quantize buttons.
   Before, a hold was read as a press and turned the feature off. Now:
     press     the screen and the button light show the switched state at once (a preview: only the drawing, nothing real changes);
     let go    before the button's hold time: the real switch happens now, through the same code as before (the press is handed on);
     hold      still down at the hold time: the preview snaps back, nothing was switched, and the button's hold page takes the screen
               until you let go. Letting go never switches the feature. While held, a button whose feature is on blinks fast;
               one whose feature is off stays steady and dim (a blink would read as on).
   One hold time per button (PHM_REPEAT_MS, PHM_SCALES_MS, PHM_QUANT_MS); Settings > Push 1 > Hold can set another one for all three.
   Policy per button (PHM.B): defer = the real switch waits for the release (Repeat, Scales: holding to look at settings while playing live
   never stops the arpeggiator or changes Scales); imm = the press acts at once and a hold undoes it (Quantize: its press only opens a page,
   nothing you hear; Quantize now, the pads and the knobs are never delayed). Shift + button, a learned or remapped button, MIDI learn and a
   stopped controller go straight through as before. The time is measured from the MIDI messages' own times, so a late timer or a busy screen cannot turn a tap into a hold.
   The hold pages are placeholders: another task fills them through PHM_HOOKS.page(key,{disp(d),enc(d,i,raw),btn(d,k,on)}); a page writes its lines with PHM_HOOKS.line(d,i,txt).
   No loop: one timer per press, cleared at the release. ===== */
const PHM_REPEAT_MS=180,PHM_SCALES_MS=180,PHM_QUANT_MS=180;
const PHM={p:null,h:null,dr:false,pages:{},lis:new Set(),n:{tap:0,hold:0},OPT:[[0,'Normal'],[100,'Very short (100 ms)'],[140,'Short (140 ms)'],[250,'Long (250 ms)'],[350,'Very long (350 ms)']],
  B:{repeat:{cc:PRP.CC,name:'Repeat',ms:PHM_REPEAT_MS,defer:true,mine:(d,ch)=>prpMine(d,ch),isOn:d=>!!(PRP.on&&PRP.d===d)},
     scales:{cc:P1.CC.scales,name:'Scales',ms:PHM_SCALES_MS,defer:true,mine:(d,ch)=>!p1fMapped(d,'cc',ch,P1.CC.scales,true)&&!(P1M.use()&&P1M.get('scales')&&P1M.get('scales').a!=='m_scales'),isOn:d=>!!(d.p1.scales||d.p1.scOn)},
     quant:{cc:P1B.CC.quant,name:'Quantize',ms:PHM_QUANT_MS,defer:false,mine:(d,ch)=>pqpMine(d,ch,P1B.CC.quant),isOn:d=>pqpShown(d)}}};
window.PHM=PHM;
/* the time of the MIDI message itself where the browser gives it (LT.miT, task LT): a busy screen then cannot stretch a tap into a hold */
const phmNow=()=>{let t=0;try{t=+LT.miT}catch(e){}return t>0?t:performance.now()};
const phmMs=b=>{const u=+UI.p1hold;return u>=60&&u<=600?u:b.ms};
const phmKey=n=>n===PHM.B.repeat.cc?'repeat':n===PHM.B.scales.cc?'scales':n===PHM.B.quant.cc?'quant':'';
function phmChg(){for(const f of PHM.lis){try{f()}catch(e){console.error('Fortuan Push hold',e)}}}
function phmPaint(d){try{if(!d||!d.p1||ctlOff(d))return;P1M.sent={};for(const k in PHM.B)d.p1.btn.delete(PHM.B[k].cc);p1Btns(d);p1Disp(d)}catch(e){console.error('Fortuan Push hold',e)}}
/* the preview: the state a press would give is set only while the lights and the display are drawn, then put back. Nothing else runs in
   between (drawing is one synchronous step), so the arpeggiator, the pads and the engine never see it. */
function phmPreview(d,key){const st=d.p1,sv=[PRP.on,PRP.pg,PRP.d,st.scales,st.scOn,PQP.h],q=pqpShown(d),mine=PRP.on&&PRP.d===d;let on=false;
  try{if(key==='repeat'){if(q)PQP.h=null;
      if(q&&mine&&PRP.pg)on=true;
      else if(st.scales&&mine){st.scales=false;PRP.pg=true;on=true}
      else if(!mine){st.scales=false;PRP.on=true;PRP.pg=true;PRP.d=d;on=true}
      else if(!prpShown(d)&&!st.scales&&!st.br){PRP.pg=true;on=true}
      else{PRP.on=false;PRP.pg=false}}
    else if(key==='scales'){if(q)PQP.h=null;st.scales=!st.scales;st.scOn=st.scales;on=st.scales}
    P1M.sent={};p1Btns(d);p1Disp(d)}
  catch(e){console.error('Fortuan Push hold',e)}
  finally{PRP.on=sv[0];PRP.pg=sv[1];PRP.d=sv[2];st.scales=sv[3];st.scOn=sv[4];PQP.h=sv[5]}
  if(!P1M.use()){const n=PHM.B[key].cc;st.btn.delete(n);p1Raw(d,[0xB0,n,on?4:1])}}
/* the hold page. A filled page draws itself; the placeholder says where you are and that the feature was left alone. Its lines are
   written straight to the display (phmLine = the plain line writer), so the page under it cannot draw its own marks into them. */
function phmLine(d,i,txt){const s=String(txt||'').replace(/[^\x00-\x7F]/g,'?').padEnd(68).slice(0,68),st=d.p1;if(st.disp[i]===s||!CTL.sysex)return;
  st.disp[i]=s;if(!s.trim()){p1Send(d,P1.SX.concat([0x1C+i,0,0,0xF7]));return}p1Send(d,P1.SX.concat([0x18+i,0,69,0],[...s].map(c=>c.charCodeAt(0)),[0xF7]))}
function phmDisp(d){const h=PHM.h,b=PHM.B[h.key],pg=PHM.pages[h.key];PHM.dr=true;
  try{if(pg&&typeof pg.disp==='function'){pg.disp(d);return}
    phmLine(d,0,p1Cell([b.name,'Hold menu','','']));phmLine(d,1,p1Cell(['More settings','come here soon','','']));phmLine(d,2,'');
    phmLine(d,3,p1Cell(['Holding '+b.name,'It stays '+(b.isOn(d)?'on':'off'),'','Let go: back']))}
  finally{PHM.dr=false}}
function phmLight(d){const h=PHM.h;if(!h||h.d!==d||!d.p1||ctlOff(d)||!P1M.use())return;const b=PHM.B[h.key],n=b.cc,v=b.isOn(d)?6:1;
  /* the held button shows you are in its hold page. Feature on: it blinks fast. Feature off: a steady dim light, never a blink
     (Ilja, 13 Dec 07:33: a blinking button reads as on). */
  if(P1M.wv&&P1M.wv.some(w=>w.num===n))P1M.wv=P1M.wv.filter(w=>w.num!==n);if(P1M.sent[n]!==v){P1M.sent[n]=v;p1Raw(d,[0xB0,n,v])}}
/* Shift has no on and off, so holding it never pulses: its light stays steady (Ilja, 13 Dec 07:33) */
{const _on=P1M.on;P1M.on=function(d,c,a){if(a==='shift')return false;return _on.apply(this,arguments)}}
function phmOpen(d,key){PHM.h={d,key,acc:[]};PHM.n.hold++;phmPaint(d);phmChg()}
function phmClose(){const h=PHM.h;if(!h)return;PHM.h=null;phmPaint(h.d);phmChg()}
function phmDrop(d){const p=PHM.p;if(p&&(!d||p.d===d)){clearTimeout(p.tm);PHM.p=null}if(PHM.h&&(!d||PHM.h.d===d))PHM.h=null}
{const _d=p1Disp;p1Disp=function(d){if(PHM.h&&PHM.h.d===d&&d.p1&&!ctlOff(d)){try{phmDisp(d);return}catch(e){console.error('Fortuan Push hold',e);PHM.h=null}}return _d.apply(this,arguments)}}
{const _b=p1Btns;p1Btns=function(d){const r=_b.apply(this,arguments);try{phmLight(d)}catch(e){}return r}}
/* while a hold page is up nothing else writes on the display (the arpeggiator's playing line, a knob read-out) */
{const _l=p1Line;p1Line=function(d,i,txt){if(PHM.h&&PHM.h.d===d&&!PHM.dr)return;return _l.apply(this,arguments)}}
{const pf=CTL.profs.find(p=>p.id==='push1'),_m=pf.msg,_y=pf.bye,_dt=pf.detach;
  pf.bye=function(d){phmDrop(d);return _y.apply(this,arguments)};
  if(typeof _dt==='function')pf.detach=function(d){phmDrop(d);return _dt.apply(this,arguments)};
  /* the press that was kept back is handed on now: the real switch, by the code that always did it */
  const commit=()=>{const p=PHM.p;if(!p)return;PHM.p=null;clearTimeout(p.tm);PHM.n.tap++;if(p.b.defer){try{_m.call(pf,p.d,p.a)}catch(e){console.error('Fortuan Push hold',e)}phmPaint(p.d)}};
  /* still down at the hold time: back to how it was, then the hold page */
  const hold=()=>{const p=PHM.p;if(!p)return;PHM.p=null;clearTimeout(p.tm);const d=p.d;if(!d.p1||CTL.devs.get(d.id)!==d)return;if(!p.b.defer&&p.snap)try{p.snap()}catch(e){}phmOpen(d,p.key)};
  pf.msg=function(d,a){const st=d&&d.p1,s=a&&a[0],c=s&0xf0;if(!st||!a||s>=0xF0)return _m.apply(this,arguments);const n=a[1],on=a[2]>0,key=c===0xB0?phmKey(n):'',p=PHM.p,h=PHM.h;
    if(h&&h.d===d){/* in a hold page */
      if(key===h.key){if(!on)phmClose();else{phmClose();return _m.apply(this,arguments)}return}/* let go: back, nothing switched. (A second press without a release = the release was lost: act as a plain press.) */
      const pg=PHM.pages[h.key],e=c===0xB0?P1.ENC.indexOf(n):-1;
      if(e>=0){if(pg&&typeof pg.enc==='function'){try{pg.enc(d,e,a[2]);p1Disp(d)}catch(er){console.error('Fortuan Push hold',er)}}return}
      if((c===0x90||c===0x80)&&n<=10)return;/* knob touches: the hold page stays */
      if(c===0xB0&&((n>=P1B.ROW1&&n<P1B.ROW1+8)||(n>=P1B.ROW2&&n<P1B.ROW2+8))){if(pg&&typeof pg.btn==='function'){try{pg.btn(d,n>=P1B.ROW2&&n<P1B.ROW2+8?8+n-P1B.ROW2:n-P1B.ROW1,on);p1Disp(d)}catch(er){console.error('Fortuan Push hold',er)}}return}
      if(c===0xB0&&on&&(key||PRP.MODE.includes(n)))phmClose();/* safety net: another of the three, or a mode button, always leaves the hold page */
      else return _m.apply(this,arguments)}/* pads, transport, every other button: as always */
    if(p&&p.d===d&&key===p.key){/* the pressed button again */
      if(on){commit();return _m.apply(this,arguments)}/* a press with no release in between: the first counts as a tap */
      const el=phmNow()-p.t0;
      if(el<p.ms){commit();return _m.apply(this,arguments)}/* a tap: the real switch now (defer), then the release as always */
      hold();phmClose();return}/* the timer was late (window in the background): it was a hold, and it is over */
    if(p&&key&&on)commit();/* another of the three: the first one counts as a tap, then this one starts */
    if(!key||!on||ML.on||ctlOff(d)||st.br||p1b(d).shift)return _m.apply(this,arguments);
    const b=PHM.B[key];let mine=false;try{mine=b.mine(d,s&15)}catch(e){}if(!mine)return _m.apply(this,arguments);
    if(PHM.p)commit();AQO.g=performance.now();
    const np={d,key,b,a:Array.from(a),t0:phmNow(),ms:phmMs(b),tm:0,snap:null};
    if(b.defer){PHM.p=np;phmPreview(d,key)}
    else{const q=PQP.h;np.snap=()=>{PQP.h=q&&q.d===d?q:null;PQP.acc=[]};PHM.p=np;try{_m.apply(this,arguments)}catch(e){console.error('Fortuan Push hold',e)}}
    np.tm=setTimeout(()=>{if(PHM.p===np)hold()},np.ms);return}}
/* task PHM 3 (Ilja, 13 Dec 08:40: "sometimes it gets stuck" in the hold page). The cause: the controller guard (ctlGuard, task HF1) drops a
   message that equals one Fortuan sent in the last 50 ms, as an echo. A pulsing button light sends [CC, button, 0] on every pulse, which is
   exactly the button's release. A release that came right after such a light step was thrown away, the hold time ran out with no finger on
   the button, and the hold page stayed. For these three buttons a press or release is never an echo (the Push does not send lights back). */
{const _g=ctlGuard;ctlGuard=function(d,a){try{if(d&&d.p1&&a&&a.length===3&&(a[0]&0xf0)===0xB0&&phmKey(a[1])&&CTL.echo)CTL.echo.delete(ctlEK(a))}catch(e){}return _g.apply(this,arguments)}}
window.PHM_HOOKS={page(key,o){if(PHM.B[key]&&o&&typeof o==='object'){PHM.pages[key]=o;if(PHM.h&&PHM.h.key===key)try{p1Disp(PHM.h.d)}catch(e){}}},held:()=>PHM.h?PHM.h.key:'',line:(d,i,txt)=>phmLine(d,i,txt),buttons:()=>Object.keys(PHM.B)};
/* Settings > Push 1: the hold time, and a line in the help text */
{const _p=ctlPagePaint;ctlPagePaint=function(){const r=_p.apply(this,arguments);try{const w=CTL.host&&CTL.host.querySelector('.p1set .cbar');
  if(w&&!w.querySelector('[data-phm]')){const tip='How long Repeat, Scales or Quantize must stay down before it counts as a hold (its hold page) and not as a press. Normal is '+PHM_REPEAT_MS+' ms.';
    const l=document.createElement('label');l.title=tip;l.innerHTML='Hold <select data-phm="1" title="'+tip+'">'+PHM.OPT.map(([v,t])=>'<option value="'+v+'"'+((+UI.p1hold||0)===v?' selected':'')+'>'+t+'</option>').join('')+'</select>';w.appendChild(l);
    l.querySelector('select').addEventListener('change',e=>{e.stopPropagation();const v=+e.target.value;if(v)UI.p1hold=v;else delete UI.p1hold;saveUIq()})}
  const h=CTL.host&&CTL.host.querySelector('.p1set .p1help');if(h&&!h.dataset.phm){h.dataset.phm=1;h.textContent+=' Repeat, Scales and Quantize: a short press switches them as before; holding one shows its hold page and switches nothing.'}}catch(e){}return r}}
/* ===== end task PHM ===== */
