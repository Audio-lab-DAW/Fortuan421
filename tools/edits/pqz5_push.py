# task PQZ 5 (Ilja, 13 Dec 2026): Quantize on the Push 1. Press = quantize the clip with the piano roll's Quantize settings, hold =
# the settings on the 8 knobs and the display, Shift + Quantize = quantize while recording on / off (the button lights while it is on).
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task PQZ 5' in s: sys.exit('already applied')
def rep(a,b,n=1):
    global s
    assert s.count(a)==n,('anchor',a[:90],s.count(a))
    s=s.replace(a,b)
rep("function pqzTargets(){const o=prClip();if(!o)return null;const sel=o.c.notes.filter(n=>n.sel);",
    "function pqzTargets(){const o=PQZ.tc||prClip();if(!o)return null;const sel=PQZ.tc?[]:o.c.notes.filter(n=>n.sel);")
BLOCK=r"""
/* ===== task PQZ 5 (Ilja, 13 Dec 2026): Quantize on the Push 1, with the piano roll's own settings (PQZ.o). A short press quantizes the
   open piano roll clip (its selection, else all notes) or the selected MIDI clip. Holding the button puts the settings on the 8 knobs
   and the display; turning a knob while holding changes the setting and the release then only keeps it. Shift + Quantize switches
   quantize while recording. Nothing runs unless a button or knob moves (no timer). ===== */
const PQP={h:null,acc:[]};
const pqpShown=d=>!!(d&&d.p1&&PQP.h&&PQP.h.d===d&&!ctlOff(d));
const pqpMine=(d,ch,n)=>{if(p1fMapped(d,'cc',ch,n,true))return false;if(P1M.use()){const e=P1M.get('quantize');return!e||/^quant/.test(e.a)}return true};
function pqpClip(){const o=PR.open&&prClip();if(o)return{o,pr:true};const f=selC&&findClip(selC);return f&&f.c.notes?{o:{t:f.t,c:f.c},pr:false}:null}
function pqpApply(){const k=pqpClip();if(!k){toast('Select a MIDI clip or open it in the piano roll, then press Quantize.');return}if(k.pr){pqzApply();return}PQZ.tc=k.o;PQZ.rc=k.o.c;try{pqzApply()}finally{PQZ.tc=null;PQZ.rc=null}}
function pqpGrids(){const L=[[0,'s']];for(const m of['s','t','d'])for(const[g] of PQZG)L.push([g,m]);return L}
function pqpTo(){const L=[['grid','','Grid']];feelGrooves().forEach((g,i)=>L.push(['groove',i,g[0]]));for(const t of pqzTracks())L.push(['track',t.id,t.name]);return L}
function pqpDisp(d){const O=PQZ.o,k=pqpClip(),T=pqpTo(),ti=Math.max(0,T.findIndex(x=>x[0]===O.src&&(x[0]==='grid'||x[1]===(x[0]==='groove'?O.gv:O.tk)))),G=pqpGrids(),gi=Math.max(0,G.findIndex(x=>x[0]===O.g&&(!x[0]||x[1]===O.mod)));
  p1Line(d,0,p1Cell8(['Grid','Strength','Swing','Pocket','OffBeats','LeaveCls','To','Record']));
  p1Line(d,1,p1Cell8([(O.g?'':'Snp ')+pqzName().replace(' triplet','T').replace(' dotted','.'),O.str+'%',O.sw+'%',O.pk+'%',O.ob+'%',O.rg+'%',T[ti][2],O.rec?'On':'Off'].map(x=>p1Short(x,8))));
  p1Line(d,2,p1Cell8([p1Bar(gi/(G.length-1)),p1Bar(O.str/100),p1Bar((O.sw-50)/25),p1Bar(O.pk/100),p1Bar(O.ob/100),p1Bar(O.rg/90),p1Bar(T.length>1?ti/(T.length-1):0),p1Bar(O.rec?1:0)]));
  p1Line(d,3,p1Cell(['Quantize',k?p1bA(k.o.c.name||k.o.t.name):'No MIDI clip',PQP.h&&PQP.h.used?'Release: keep':'Release: quantize','Shift: record '+(O.rec?'on':'off')]))}
function pqpEnc(d,i,raw){const dl=raw<64?raw:raw-128;if(!dl)return;const O=PQZ.o,st=()=>{PQP.acc[i]=(PQP.acc[i]||0)+dl;if(Math.abs(PQP.acc[i])<3)return 0;const q=Math.sign(PQP.acc[i]);PQP.acc[i]=0;return q},num=(k,a,b)=>{O[k]=clamp(Math.round(O[k]+dl),a,b)};
  if(i===0){const q=st();if(q){const G=pqpGrids(),j=Math.max(0,G.findIndex(x=>x[0]===O.g&&(!x[0]||x[1]===O.mod))),n=G[clamp(j+q,0,G.length-1)];O.g=n[0];O.mod=n[1]}}
  else if(i===1)num('str',0,100);else if(i===2)num('sw',50,75);else if(i===3)num('pk',0,100);else if(i===4)num('ob',0,100);else if(i===5)num('rg',0,90);
  else if(i===6){const q=st();if(q){const T=pqpTo(),j=Math.max(0,T.findIndex(x=>x[0]===O.src&&(x[0]==='grid'||x[1]===(x[0]==='groove'?O.gv:O.tk)))),n=T[clamp(j+q,0,T.length-1)];O.src=n[0];if(n[0]==='groove')O.gv=n[1];if(n[0]==='track')O.tk=n[1]}}
  else if(i===7){const q=st();if(q)O.rec=q>0}
  PQZ.vs=null;dirty=true;if($('#feelP')&&FEEL.tab==='quant'){pqzRestore();feelDraw()}p1Disp(d)}
function pqpLight(d){if(!d||!d.p1||ctlOff(d)||P1M.use())return;const n=P1B.CC.quant,v=PQZ.o.rec?4:1;if(d.p1.btn.get(n)!==v){d.p1.btn.set(n,v);p1Raw(d,[0xB0,n,v])}}
{const _d=p1Disp;p1Disp=function(d){if(pqpShown(d)){try{pqpDisp(d);return}catch(e){console.error('Fortuan 4:2:1 Push quantize',e);PQP.h=null}}return _d.apply(this,arguments)}}
{const _b=p1Btns;p1Btns=function(d){const r=_b.apply(this,arguments);try{pqpLight(d)}catch(e){}return r}}
{const _on=P1M.on;P1M.on=function(d,c,a){if(a==='quantize'||a==='quantstr')return!!PQZ.o.rec;return _on.apply(this,arguments)}}
{const pf=CTL.profs.find(p=>p.id==='push1'),_m=pf.msg,_y=pf.bye;
  pf.bye=function(d){if(PQP.h&&PQP.h.d===d)PQP.h=null;return _y.apply(this,arguments)};
  pf.msg=function(d,a){const st=d&&d.p1,s=a&&a[0],c=s&0xf0;if(!st||s>=0xF0||ML.on)return _m.apply(this,arguments);const n=a[1],on=a[2]>0;
    if(c===0xB0&&n===P1B.CC.quant&&pqpMine(d,s&15,n)){AQO.g=performance.now();
      if(on){if(p1b(d).shift){PQZ.o.rec=!PQZ.o.rec;pqzSave();toast('Quantize while recording: '+(PQZ.o.rec?'on. New takes land on '+pqzSrcName()+'.':'off.'));P1M.sent={};try{p1Btns(d)}catch(e){}if($('#feelP')&&FEEL.tab==='quant')feelDraw();return}
        PQP.h={d,t:performance.now(),used:false};PQP.acc=[];p1Disp(d);return}
      const h=PQP.h;PQP.h=null;if(h){if(h.used)pqzSave();else if(performance.now()-h.t<700)pqpApply()}try{p1Disp(d)}catch(e){}return}
    if(pqpShown(d)){const e=c===0xB0?P1.ENC.indexOf(n):-1;if(e>=0){PQP.h.used=true;pqpEnc(d,e,a[2]);return}if((c===0x90||c===0x80)&&n<=7)return}
    return _m.apply(this,arguments)}}
{const _p=ctlPagePaint;ctlPagePaint=function(){const r=_p.apply(this,arguments);try{const w=CTL.host&&CTL.host.querySelector('.p1set'),h=w&&w.querySelector('.p1help');
  if(h&&!h.dataset.pqp){h.dataset.pqp=1;h.textContent+=' Quantize: a press quantizes the clip with the piano roll\'s Quantize settings; hold it and the knobs set grid, strength, swing, pocket, off-beats, leave close notes, what to quantize to and record quantize; Shift + Quantize switches quantize while recording.'}}catch(e){}return r}}
"""
# most of the app sits inside one big block: the Push names (P1M, P1B) only exist in there
ANCH="/* ===== end task SF2 ===== */\n}\n"
assert s.count(ANCH)==1
s=s.replace(ANCH,"/* ===== end task SF2 ===== */\n"+BLOCK.strip('\n')+"\n}\n",1)
open(p,'w',encoding='utf-8').write(s);print('ok')
