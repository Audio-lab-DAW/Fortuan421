# task P1A (Ilja, 10 Dec 2026): the Push 1 Accent button turns accent on or off. While on it pulses like every other
# button that is on, and every pad plays at full velocity (127) however hard it is hit. Off: normal velocity again.
import sys,re
p=sys.argv[1];s=open(p,encoding='utf-8').read()
def rep(a,b):
    global s
    assert s.count(a)==1,a[:70]
    s=s.replace(a,b)
# 1. velocity: full while the Push's accent is on (P1.accNow is set only while a Push 1 pad press is handled)
rep("const p1Vel=(v,o)=>{const x=v/127;","const p1Vel=(v,o)=>{if(P1.accNow)return 1;const x=v/127;")
# 2. the P1M light: Accent is "on" while accent is on (its on look is the quick wave every other on button has)
rep("case'shift':return!!b.shift;case'row_mute'","case'shift':return!!b.shift;case'accent':return!!(d.p1&&d.p1.accent);case'row_mute'")
# 3. Settings text: Accent is used now
rep("Repeat, Accent, Automation,","Repeat, Automation,")
# 4. the button and the pads (outermost Push 1 wrapper, after the P1M block)
anchor="{const _p=ctlPagePaint;ctlPagePaint=function(){const r=_p.apply(this,arguments);try{p1mBox()}catch(e){console.error('Fortuan 4:2:1 Push 1 mapping',e)}return r}}"
blk=r"""
/* task P1A (Ilja, 10 Dec 2026): Accent on the Push 1. A press turns accent on or off; while on, the button pulses like every button that is on
   and every pad (notes, drum pads) plays at full velocity, 127, however hard it is hit. A learned mapping on the button, or another action
   given to it in the Push 1 editor mapping, wins. Without the editor mapping (P1M off) the pulse is drawn here. */
const P1A={iv:0,d:null,sent:-1};
function p1aMine(d,ch){if(p1fMapped(d,'cc',ch,P1.CC.accent,true))return false;if(P1M.use()){const e=P1M.get('accent');if(e&&e.a!=='accent')return false}return true}
function p1aLight(d){if(!d||!d.p1)return;const on=!!d.p1.accent&&!ctlOff(d)&&!P1M.use();
  if(on&&!P1A.iv){P1A.d=d;P1A.sent=-1;P1A.iv=setInterval(p1aTick,30)}
  if(!on&&P1A.iv&&P1A.d===d){clearInterval(P1A.iv);P1A.iv=0;if(!ctlOff(d)&&!P1M.use()){d.p1.btn.set(P1.CC.accent,1);p1Raw(d,[0xB0,P1.CC.accent,p1gLed(d,P1.CC.accent,1)])}}}
function p1aTick(){const d=P1A.d;if(!d||!d.p1||!d.p1.accent||ctlOff(d)||P1M.use()||CTL.devs.get(d.id)!==d){clearInterval(P1A.iv);P1A.iv=0;return}
  const per=P1M.WSEC[4],ph=(1-Math.cos(2*Math.PI*(performance.now()/1000)/per))/2,L=[0,1,127],v=L[Math.min(2,Math.floor(ph*3))];
  if(P1A.sent!==v){P1A.sent=v;p1Raw(d,[0xB0,P1.CC.accent,v])}}
{const _b=p1Btns;p1Btns=function(d){const r=_b.apply(this,arguments);try{p1aLight(d)}catch(e){console.error('Fortuan 4:2:1 Push 1 accent',e)}return r}}
{const pf=CTL.profs.find(p=>p.id==='push1'),_m=pf.msg;
  pf.msg=function(d,a){const st=d.p1,s=a[0],c=s&0xf0;if(!st||s>=0xF0||ML.on)return _m.apply(this,arguments);
    if(c===0xB0&&a[1]===P1.CC.accent&&p1aMine(d,s&15)){if(a[2]>0){st.accent=!st.accent;P1M.sent={};p1Btns(d)}return}
    if(c===0x90&&a[2]>0&&st.accent&&a[1]>=36&&a[1]<=99){P1.accNow=true;try{return _m.call(this,d,[a[0],a[1],127])}finally{P1.accNow=false}}
    return _m.apply(this,arguments)}}"""
rep(anchor,anchor+blk)
v=re.search(r"const VERSION='0\.(\d+)'",s);nv='0.%03d'%(int(v.group(1))+1);s=s.replace(v.group(0),"const VERSION='"+nv+"'",1);print('version',nv)
open(p,'w',encoding='utf-8').write(s);print('ok')
