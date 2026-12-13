#!/usr/bin/env python3
# task PQZ 6 (Ilja, 13 Dec 2026): the live quantize dial. One amount per MIDI clip (c.lq, 0 to 100), set with a slider in the
# piano roll header and with knob 1 while Quantize is held on the Push 1. It moves the clip's notes from their played
# positions (n.qo keeps them), so both engines play it and 0 gives the played timing back.
import os
p=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','index.html');s=open(p,encoding='utf-8').read()
def rep(a,b,n=1):
    global s
    assert s.count(a)==n,('anchor',a[:90],s.count(a))
    s=s.replace(a,b)
rep("p1Line(d,0,p1Cell8(['Grid','Strength','Swing','Pocket','OffBeats','LeaveCls','To','Record']));",
    "p1Line(d,0,p1Cell8(['Live','Grid','Strength','Swing','Pocket','OffBeats','To','Record']));const lq=k&&k.o.c.lq||0;")
rep("p1Line(d,1,p1Cell8([(O.g?'':'Snp ')+pqzName().replace(' triplet','T').replace(' dotted','.'),O.str+'%',O.sw+'%',O.pk+'%',O.ob+'%',O.rg+'%',T[ti][2],",
    "p1Line(d,1,p1Cell8([k?(lq?lq+'%':'Off'):'-',(O.g?'':'Snp ')+pqzName().replace(' triplet','T').replace(' dotted','.'),O.str+'%',O.sw+'%',O.pk+'%',O.ob+'%',T[ti][2],")
rep("p1Line(d,2,p1Cell8([p1Bar(gi/(G.length-1)),p1Bar(O.str/100),p1Bar((O.sw-50)/25),p1Bar(O.pk/100),p1Bar(O.ob/100),p1Bar(O.rg/90),",
    "p1Line(d,2,p1Cell8([p1Bar(lq/100),p1Bar(gi/(G.length-1)),p1Bar(O.str/100),p1Bar((O.sw-50)/25),p1Bar(O.pk/100),p1Bar(O.ob/100),")
rep("  if(i===0){const q=st();if(q){const G=pqpGrids(),",
    "  if(i===0){const k=pqpClip();if(k)pqlSet(k.o,(k.o.c.lq||0)+dl)}\n  else if(i===1){const q=st();if(q){const G=pqpGrids(),")
rep("  else if(i===1)num('str',0,100);else if(i===2)num('sw',50,75);else if(i===3)num('pk',0,100);else if(i===4)num('ob',0,100);else if(i===5)num('rg',0,90);",
    "  else if(i===2)num('str',0,100);else if(i===3)num('sw',50,75);else if(i===4)num('pk',0,100);else if(i===5)num('ob',0,100);")
rep("hold it and the knobs set grid, strength, swing, pocket, off-bea","hold it and the knobs set the live amount of the clip, grid, strength, swing, pocket, off-bea")
# Ilja (13 Dec, 06:46): Quantize turns its page on like Repeat and Scales (no holding); a second press turns it off.
# On the page: the first two buttons under the screen quantize now, the next two put the notes back to the played timing,
# the last two switch record quantize. Holding stays free for an extra menu that Ilja picks later.
rep("const pqpShown=d=>!!(d&&d.p1&&PQP.h&&PQP.h.d===d&&!ctlOff(d));","const pqpShown=d=>!!(d&&d.p1&&PQP.h&&PQP.h.d===d&&!d.p1.scales&&!d.p1.br&&!ctlOff(d));")
rep("p1Line(d,3,p1Cell(['Quantize',k?p1bA(k.o.c.name||k.o.t.name):'No MIDI clip',PQP.h&&PQP.h.used?'Release: keep':'Release: quantize','Shift: record '+(O.rec?'on':'off')]))}",
    "p1Line(d,3,p1Cell(['Quantize now','Back to played',k?p1bA(k.o.c.name||k.o.t.name):'No MIDI clip','Record Q: '+(O.rec?'On':'Off')]))}")
rep("function pqpLight(d){if(!d||!d.p1||ctlOff(d)||P1M.use())return;const n=P1B.CC.quant,v=PQZ.o.rec?4:1;if(d.p1.btn.get(n)!==v){d.p1.btn.set(n,v);p1Raw(d,[0xB0,n,v])}}",
    "function pqpLight(d){if(!d||!d.p1||ctlOff(d))return;const sh=pqpShown(d),set=(n,v)=>{if(d.p1.btn.get(n)!==v){d.p1.btn.set(n,v);p1Raw(d,[0xB0,n,v])}};\n  if(sh)for(let k=0;k<8;k++)set(P1B.ROW1+k,k===4||k===5?0:k>5&&!PQZ.o.rec?1:4);\n  if(!P1M.use())set(P1B.CC.quant,sh?4:1)}\nfunction pqpPage(d,on){PQP.h=on?{d}:null;PQP.acc=[];PQL.u=false;P1M.sent={};try{p1Btns(d);p1Disp(d)}catch(e){}}")
rep("{const _on=P1M.on;P1M.on=function(d,c,a){if(a==='quantize'||a==='quantstr')return!!PQZ.o.rec;return _on.apply(this,arguments)}}",
    "{const _on=P1M.on;P1M.on=function(d,c,a){if(a==='quantize'||a==='quantstr')return pqpShown(d);return _on.apply(this,arguments)}}")
rep("""        PQP.h={d,t:performance.now(),used:false};PQP.acc=[];p1Disp(d);return}
      const h=PQP.h;PQP.h=null;if(h){if(h.used)pqzSave();else if(performance.now()-h.t<700)pqpApply()}try{p1Disp(d)}catch(e){}return}
    if(pqpShown(d)){const e=c===0xB0?P1.ENC.indexOf(n):-1;if(e>=0){PQP.h.used=true;pqpEnc(d,e,a[2]);return}if((c===0x90||c===0x80)&&n<=7)return}""",
"""        pqpPage(d,!pqpShown(d));return}return}
    if(pqpShown(d)){const e=c===0xB0?P1.ENC.indexOf(n):-1;if(e>=0){pqpEnc(d,e,a[2]);pqzSave();return}
      if(c===0x90&&n===0&&on)PQL.u=false;if((c===0x90||c===0x80)&&n<=7)return;
      if(c===0xB0&&n>=P1B.ROW1&&n<P1B.ROW1+8){if(on){const k=n-P1B.ROW1;if(k<2)pqpApply();else if(k<4){const q=pqpClip();if(q){if(q.pr)pqzPlayed();else{PQZ.tc=q.o;try{pqzPlayed()}finally{PQZ.tc=null}}}}else if(k>5){PQZ.o.rec=!PQZ.o.rec;pqzSave();P1M.sent={};p1Btns(d)}p1Disp(d)}return}
      if(c===0xB0&&on&&(PRP.MODE.includes(n)||n===PRP.CC||n===P1.CC.scales)){const arp=n===PRP.CC&&PRP.on&&PRP.d===d&&PRP.pg;PQP.h=null;P1M.sent={};try{p1Btns(d)}catch(er){}if(arp){p1Disp(d);return}const r=_m.apply(this,arguments);try{p1Disp(d)}catch(er){}return r}}""")
rep("h.textContent+=' Quantize: a press quantizes the clip with the piano roll\\'s Quantize settings; hold it and the knobs set",
    "h.textContent+=' Quantize: a press turns the quantize page on (again turns it off); the buttons under the screen quantize now, go back to the played timing or switch record quantize, and the knobs set")
rep(" '#prQz':'Quantize (Q)|"," '#prQl':'Live quantize|How far this clip is pulled to the grid, from 0 (as played) to 100%. Slide it while the song plays and hear it move. It uses the Quantize settings and always starts from the played timing, so 0 gives your timing back. Double-click for off.',\n '#prQz':'Quantize (Q)|")
BLOCK=r"""/* ===== task PQZ 6 (Ilja, 13 Dec 2026): the live quantize dial. One amount per clip (c.lq, 0 to 100) that moves the notes from their
   played positions (n.qo) with the Quantize settings, so the web engine and 421Thalamus both play it and 0 is the played timing.
   A plain slider in the piano roll header and knob 1 while Quantize is held on the Push. No loop, no timer: it runs on input. ===== */
const PQL={u:true};
function pqlSync(){const el=$('#prQl');if(!el)return;const o=PR.open&&prClip(),v=o&&o.c.notes&&o.c.lq||0,i=el.querySelector('input');if(+i.value!==v)i.value=v;el.querySelector('b').textContent=v?v+'%':'Off';el.classList.toggle('on',!!v)}
function pqlSet(o,v){const c=o&&o.c;if(!c||!c.notes)return;v=clamp(Math.round(v),0,100);if(v===(c.lq||0))return;pqzRestore();if(!PQL.u){pushUndo();PQL.u=true}
  const O=PQZ.o,ws=O.str,wt=O.st;O.str=v;O.st=true;PQZ.rc=c;try{pqzDo(c.notes)}finally{O.str=ws;O.st=wt;PQZ.rc=null}
  if(v)c.lq=v;else delete c.lq;fitClip(c);changed(false);PQZ.vs=null;dirty=true;pqlSync()}
{const st=document.createElement('style');st.textContent='body #pr #prQl{flex:none;display:inline-flex;align-items:center;gap:6px;padding:0 9px!important;margin-right:4px;white-space:nowrap;cursor:default}#prQl input{width:74px;margin:0;accent-color:#7da6ff}#prQl b{font-weight:500;min-width:30px;text-align:right;font-variant-numeric:tabular-nums;opacity:.75}#prQl.on{border-color:#5b8cff}#prQl.on b{opacity:1}body #pr.prcmp #prQl span{display:none}body #pr.prcmp #prQl input{width:48px}';document.head.appendChild(st);
  const q=$('#prQz');if(q&&!$('#prQl')){q.insertAdjacentHTML('afterend','<label id="prQl" class="prsel"><span>Live</span><input type="range" min="0" max="100" step="1" value="0" aria-label="Live quantize amount"><b>Off</b></label>');
    const el=$('#prQl'),i=el.querySelector('input'),set=v=>{const o=PR.open&&prClip();if(!o||!o.c.notes){pqlSync();return}pqlSet(o,v)};
    i.addEventListener('pointerdown',()=>{PQL.u=false});i.addEventListener('keydown',()=>{PQL.u=false});i.addEventListener('input',()=>set(+i.value));
    el.addEventListener('dblclick',e=>{e.preventDefault();PQL.u=false;set(0)});el.addEventListener('pointerenter',pqlSync)}
  const _o=openPR;openPR=function(){const r=_o.apply(this,arguments);try{pqlSync()}catch(e){}return r}}
"""
rep("function pqpLight(d){",BLOCK+"function pqpLight(d){")
open(p,'w',encoding='utf-8').write(s);print('ok')
