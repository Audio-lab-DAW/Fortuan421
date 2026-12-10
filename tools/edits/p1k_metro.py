# task P1K (Ilja, 10 Dec 2026): the Push 1 Metronome button light. Off = dim; on = one smooth glow per beat at the song's tempo,
# free-running at the BPM while stopped, locked to the beat while playing. Run from the repository root: python3 tools/edits/p1k_metro.py
import re, sys
p = 'index.html'
s = open(p, encoding='utf-8').read()
if 'const P1K=' in s:
    print('already applied'); sys.exit(0)

# 1) the editor-mapping layer (P1M) leaves the Metronome light to P1K while P1K owns it
a = "for(const c of Object.values(P1M.by.id)){if(c.k!=='b')continue;const e=P1M.get(c.id);const num=c.num,st=0xB0;"
assert s.count(a) == 1, 'P1M anchor'
s = s.replace(a, a + "if(c.id==='metro'&&p1kOwn(d))continue;/* task P1K draws the Metronome light */")

# 2) the P1K block, right after the Accent block
b = "{const _b=p1Btns;p1Btns=function(d){const r=_b.apply(this,arguments);try{p1aLight(d)}catch(e){console.error('Fortuan 4:2:1 Push 1 accent',e)}return r}}"
assert s.count(b) == 1, 'P1A anchor'
blk = r"""
/* task P1K (Ilja, 10 Dec 2026): the Metronome button. Off = dim (not bright). On = one smooth glow per beat at the song's tempo:
   a quick rise into the beat and a long soft fade out of it, never a hard on/off flash. While stopped it runs freely at the BPM; while
   playing it follows the song's beat (and tempo changes). A one-colour Push 1 button has only the shades 1 (dim), 4 and 127 (bright),
   so the glow steps 1 -> 4 -> 127 -> 4 -> 1, about 4 messages per beat, sent only when the shade changes. Another action or a learned
   mapping on the button wins (then the normal light code draws it). UI.p1.nometro = the old light. */
const P1K={d:null,tm:0,sent:-1,ph:0,t:0,own:false};
function p1kOwn(d){if(!d||!d.p1||ctlOff(d)||(UI.p1&&UI.p1.nometro))return false;if(p1fMapped(d,'cc',0,P1B.CC.metro,true))return false;
  if(P1M.use()){const e=P1M.get('metro');if(!e||e.a!=='metro')return false}return true}
/* beat phase 0..1: the song's beat while playing, else a free clock at the tempo (it carries on from where the song stopped) */
function p1kPhase(){const now=performance.now()/1000,dt=Math.min(.2,Math.max(0,now-(P1K.t||now)));P1K.t=now;
  try{if(play.on&&!play.counting){const b=curDisp();if(isFinite(b)){P1K.ph=b;return((b%1)+1)%1}}}catch(e){}
  let bpm=120;try{bpm=bpmAt(typeof pos==='number'?pos:0)||S.bpm||120}catch(e){bpm=S.bpm||120}
  P1K.ph+=dt*bpm/60;return((P1K.ph%1)+1)%1}
/* glow 0..1 for a beat phase: rise over the last 12 % of a beat, peak on the beat, cosine fade over the next 60 % */
function p1kGlow(f){if(f>=.88){const x=(f-.88)/.12;return x*x*(3-2*x)}if(f<.6)return(1+Math.cos(Math.PI*f/.6))/2;return 0}
function p1kVal(on,f){if(!on)return 1;const g=p1kGlow(f);return g>.55?127:g>.18?4:1}
function p1kTick(){P1K.tm=0;const d=P1K.d;if(!d||CTL.devs.get(d.id)!==d||!p1kOwn(d)){P1K.own=false;P1K.d=null;P1K.sent=-1;return}
  const on=!!S.click,v=p1kVal(on,on?p1kPhase():0);if(!on)P1K.t=0;
  if(P1K.sent!==v){P1K.sent=v;P1K.own=true;try{d.p1.btn.set(P1B.CC.metro,v)}catch(e){}p1Raw(d,[0xB0,P1B.CC.metro,v])}
  P1K.tm=setTimeout(p1kTick,on?20:60)}
function p1kLight(d){if(!d||!d.p1)return;if(!p1kOwn(d)){if(P1K.d===d&&P1K.own){P1K.own=false;P1K.sent=-1}return}
  if(P1K.d!==d){P1K.d=d;P1K.sent=-1}if(!P1K.tm)p1kTick()}
{const _b=p1Btns;p1Btns=function(d){const r=_b.apply(this,arguments);try{p1kLight(d)}catch(e){console.error('Fortuan 4:2:1 Push 1 metronome',e)}return r}}
/* while P1K owns the light, the older light code's Metronome messages are dropped (they would flash it bright) */
{const _s=ctlSend;ctlSend=function(d,bytes){if(bytes&&bytes.length===3&&bytes[0]===0xB0&&bytes[1]===P1B.CC.metro&&d&&d===P1K.d&&P1K.own&&p1kOwn(d))return true;return _s.apply(this,arguments)}}
{const pf=CTL.profs.find(p=>p.id==='push1'),_a=pf.attach,_y=pf.bye;
  pf.attach=function(d){if(P1K.d===d)P1K.sent=-1;return _a.apply(this,arguments)};
  pf.bye=function(d){if(P1K.d===d){clearTimeout(P1K.tm);P1K.tm=0;P1K.d=null;P1K.own=false;P1K.sent=-1}return _y.apply(this,arguments)}}"""
s = s.replace(b, b + blk)
open(p, 'w', encoding='utf-8').write(s)
print('ok')
