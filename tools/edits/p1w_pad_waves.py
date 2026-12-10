#!/usr/bin/env python3
"""task P1W (Ilja, 10 Dec 2026): short light cues on the Push 1 pads.
Octave up: a fast soft wave from bottom left to top right; octave down: top right to bottom left.
Accent on: one soft flash over all pads. Scales on: one soft flash on every other row, rising like stairs.
The Scales button pulses while Scales is on (P1M's m_scales light now follows the real Scales state).
Run: python3 tools/edits/p1w_pad_waves.py index.html"""
import sys
p = sys.argv[1]
s = open(p, encoding='utf-8').read()
if 'task P1W' in s:
    print('already applied'); sys.exit(0)

old = "case'm_track':case'm_clip':case'm_browse':case'm_scales':return s.km==={m_track:'track',m_clip:'clip',m_browse:'browse',m_scales:'scales'}[a];"
new = "case'm_scales':return!!(d.p1&&d.p1.scales);/* task P1W: the real Scales state, not the last knob mode */\n    case'm_track':case'm_clip':case'm_browse':return s.km==={m_track:'track',m_clip:'clip',m_browse:'browse'}[a];"
assert s.count(old) == 1, 'P1M.on m_scales'
s = s.replace(old, new)

anchor = "\n/* the Push 1 block on the page: the brightness sliders, grouped */"
assert s.count(anchor) == 1, 'anchor'
block = r"""
/* task P1W (Ilja, 10 Dec 2026): short, soft light cues on the Push 1 pads, so changing octave, accent or scales can be felt.
   Octave up: a fast wave from the bottom left pad to the top right one; octave down: the other way. Accent turned on: one soft flash
   over every pad. Scales turned on: one soft flash on every other row, rising row by row like stairs. Each cue lasts about 0.2 to 0.3 s,
   uses the dim and middle shades of the track colour (never full brightness), then every pad gets its real colour back.
   It runs on its own timer (pads keep playing; a pad lit by playing during a cue is held back and shown right after), sends only
   changed pads and at most P1W.CAP messages per 25 ms frame. While Scales is on, its button pulses like every other button that is on. */
const P1W={T:25,CAP:64,fx:null,iv:0,d:null,sh:new Map(),own:false,n:0,sc:{iv:0,d:null,sent:-1}};
/* the overlay colour of a pad at strength i (0..1): null = its real colour */
function p1wCol(d,i){if(!(i>0.12))return null;const t=p1Track()[0],c=p1Col(t&&t.color);
  if(c>=4&&c<=63){const g=c-((c-4)%4);return i>0.55?g+2:g+3}return i>0.55?2:1}
/* strength of a pad (x, y: 0,0 bottom left) at time ms into the cue */
function p1wAt(fx,x,y,ms){const tri=(u)=>u<=0||u>=1?0:u<.35?u/.35:(1-u)/.65;
  if(fx.k==='up'||fx.k==='dn'){const s=fx.k==='up'?(x+y)/14:(14-x-y)/14,w=.24,f=-w+(1+2*w)*ms/fx.ms;return Math.max(0,1-Math.abs(s-f)/w)}
  if(fx.k==='acc')return tri(ms/fx.ms);
  if(fx.k==='sc'){if(y%2)return 0;return tri((ms-(y>>1)*28)/(fx.ms-84))}
  return 0}
function p1wStart(d,k){if(!d||!d.p1||ctlOff(d))return;if(UI.p1&&UI.p1.nowave)return;
  if(P1W.fx&&P1W.d&&P1W.d!==d)p1wEnd();P1W.d=d;P1W.fx={k,t0:performance.now(),ms:k==='acc'?200:k==='sc'?260:230};P1W.n++;
  p1wTick();if(!P1W.iv)P1W.iv=setInterval(p1wTick,P1W.T)}
function p1wSend(d,n,c){P1W.own=true;try{p1Send(d,[0x90,n,c])}finally{P1W.own=false}}
function p1wTick(){const d=P1W.d,fx=P1W.fx;if(!d||!d.p1||ctlOff(d)||CTL.devs.get(d.id)!==d){p1wEnd(true);return}
  const ms=performance.now()-(fx?fx.t0:0),done=!fx||ms>=fx.ms;let sent=0;
  for(let y=0;y<8;y++)for(let x=0;x<8;x++){const n=36+y*8+x,want=done?null:p1wCol(d,p1wAt(fx,x,y,ms)),has=P1W.sh.has(n)?P1W.sh.get(n):null;
    if(want===has)continue;if(sent>=P1W.CAP)continue;sent++;
    if(want==null){P1W.sh.delete(n);p1wSend(d,n,d.p1.led.has(n)?d.p1.led.get(n):0)}else{P1W.sh.set(n,want);p1wSend(d,n,want)}}
  if(done&&!P1W.sh.size)p1wEnd()}
/* stop: give every pad still covered its real colour (unless the device is gone) */
function p1wEnd(gone){clearInterval(P1W.iv);P1W.iv=0;const d=P1W.d;
  if(!gone&&d&&d.p1&&!ctlOff(d))for(const n of P1W.sh.keys())p1wSend(d,n,d.p1.led.has(n)?d.p1.led.get(n):0);
  P1W.sh.clear();P1W.fx=null;P1W.d=null}
/* while a pad is covered, the pad painters' real colour waits (it is in d.p1.led and goes out when the cover leaves) */
{const _s=ctlSend;ctlSend=function(d,bytes){if(!P1W.own&&P1W.sh.size&&d===P1W.d&&bytes&&bytes.length===3&&(bytes[0]&0xF0)===0x90&&P1W.sh.has(bytes[1]))return true;return _s.apply(this,arguments)}}
/* the Scales button pulses while Scales is on; with the editor mapping on, P1M draws it (P1M.on 'm_scales') */
function p1wScLight(d){if(!d||!d.p1)return;const S0=P1W.sc,on=!!d.p1.scales&&!ctlOff(d)&&!P1M.use()&&!p1fMapped(d,'cc',0,P1.CC.scales,true);
  if(on&&!S0.iv){S0.d=d;S0.sent=-1;S0.iv=setInterval(p1wScTick,30)}
  if(!on&&S0.iv&&S0.d===d){clearInterval(S0.iv);S0.iv=0;if(!ctlOff(d)&&!P1M.use()){d.p1.btn.delete(P1.CC.scales);p1Send(d,[0xB0,P1.CC.scales,d.p1.scales?4:1])}}}
function p1wScTick(){const S0=P1W.sc,d=S0.d;if(!d||!d.p1||!d.p1.scales||ctlOff(d)||P1M.use()||CTL.devs.get(d.id)!==d){clearInterval(S0.iv);S0.iv=0;return}
  const per=P1M.WSEC[4],ph=(1-Math.cos(2*Math.PI*(performance.now()/1000)/per))/2,L=[0,1,127],v=L[Math.min(2,Math.floor(ph*3))];
  if(S0.sent!==v){S0.sent=v;p1Raw(d,[0xB0,P1.CC.scales,v])}}
{const _b=p1Btns;p1Btns=function(d){const r=_b.apply(this,arguments);try{p1wScLight(d)}catch(e){console.error('Fortuan 4:2:1 Push 1 waves',e)}return r}}
/* outside every other Push wrapper: compare octave, accent and scales before and after a button or knob message */
{const pf=CTL.profs.find(p=>p.id==='push1'),_m=pf.msg,_y=pf.bye,_dt=pf.detach;
  pf.bye=function(d){if(P1W.d===d)p1wEnd(true);if(P1W.sc.d===d){clearInterval(P1W.sc.iv);P1W.sc.iv=0}return _y.apply(this,arguments)};
  pf.detach=function(d){if(P1W.d===d)p1wEnd(true);if(P1W.sc.d===d){clearInterval(P1W.sc.iv);P1W.sc.iv=0}return _dt.apply(this,arguments)};
  pf.msg=function(d,a){const st=d&&d.p1;if(!st||(a[0]&0xF0)!==0xB0)return _m.apply(this,arguments);
    const o0=p1S().oct,a0=!!st.accent,s0=!!st.scales,r=_m.apply(this,arguments);
    try{const o1=p1S().oct;if(!!st.scales&&!s0)p1wStart(d,'sc');else if(!!st.accent&&!a0)p1wStart(d,'acc');else if(o1!==o0)p1wStart(d,o1>o0?'up':'dn')}catch(e){console.error('Fortuan 4:2:1 Push 1 waves',e)}
    return r}}
"""
s = s.replace(anchor, block + anchor)
open(p, 'w', encoding='utf-8').write(s)
print('ok')
