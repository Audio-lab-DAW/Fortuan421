# task PSN (Ilja, 10 Dec 2026, 02:21): Session and Note are one pair on the Push 1. Re-run safe.
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
A='/* ===== task PSN';Z='/* ===== end of task PSN ===== */\n'
if A in s:
    i=s.index(A);j=s.index(Z,i)+len(Z);s=s[:i]+s[j:]
anchor='/* ===== end of task PMX ===== */\n'
k=s.index(anchor)+len(anchor)
blk=r'''/* ===== task PSN (Ilja, 10 Dec 2026, 02:21): "When you're in session mode and you press session again, it should go out of session and go
   back into note ... Only one or the other is on." Session already toggles back to Note; the lights did not follow: with the editor mapping
   on, Session's light read the mapping's own mode memory (set on the first Session press, never cleared), so it kept glowing in Note mode,
   and without it Note stayed lit in Session mode. Now Session is lit only while Session mode is on and Note only while it is off. ===== */
const psnSes=d=>!!(d&&d.p1&&d.p1.ses);
{const _on=P1M.on;P1M.on=function(d,c,a){if(a==='m_session')return psnSes(d);if(a==='m_note')return!psnSes(d);return _on.apply(this,arguments)}}
{const _b=p1Btns;p1Btns=function(d){const r=_b.apply(this,arguments);try{if(d&&d.p1&&!ctlOff(d)){const st=d.p1;
    if(P1M.st&&P1M.st.pm!=='drum'){const pm=st.ses?'session':'note';if(P1M.st.pm!==pm)P1M.st.pm=pm}
    if(!P1M.use()){const set=(cc,v)=>{if(p1fMapped(d,'cc',0,cc,true))return;if(st.btn.get(cc)!==v){st.btn.set(cc,v);p1Send(d,[0xB0,cc,v])}};
      set(P1.CC.note,st.ses?1:4);set(P1C.SES,st.ses?4:1)}}}catch(e){console.error('Fortuan 4:2:1 Push Session/Note',e)}return r}}
/* task PHB (Ilja, 10 Dec 02:22): with the pad brightness on Low or Medium, a pad you press (or a pad lit by the note you play, in Note mode;
   a hit kit pad in Drum mode) now lights at the full shade, so it is always clearly brighter than the dimmed idle pads. Full: as before. */
function phbHot(d,n){const st=d.p1;if(!st||st.pmxA||st.br||st.ses)return false;const x=(n-36)%8,y=(n-36)>>3;
  const dt=typeof p1bDT==='function'?p1bDT():null;if(dt&&!st.scales)return x<4&&y<4&&p1b(d).dh.has(y*4+x);
  try{return st.held.has(p1Pad(x,y).m)}catch(e){return false}}
{const _s=ctlSend;ctlSend=function(d,bytes){try{if(d&&d.p1&&d.prof&&d.prof.id==='push1'&&bytes&&bytes.length===3&&(bytes[0]&0xF0)===0x90&&bytes[1]>=36&&bytes[1]<=99&&bytes[2]>0&&!ctlOff(d)&&p1gLv('pad')<2&&phbHot(d,bytes[1])){
    p1Raw(d,bytes);if(typeof kbpSoon==='function'&&UI.kbMode==='push')kbpSoon();return true}}catch(e){}return _s.apply(this,arguments)}}
/* ===== end of task PSN ===== */
'''
s=s[:k]+blk+s[k:]
open(p,'w',encoding='utf-8').write(s);print('ok')
