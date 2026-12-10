# task PPR (Ilja, 10 Dec 2026): double-press Play on the Push 1 = stop and go back to where playback started (or the song start). Re-run safe.
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
A='/* ===== task PPR'
Z='/* ===== end of task PPR ===== */\n'
if A in s:
    i=s.index(A);j=s.index(Z,i)+len(Z);s=s[:i]+s[j:]
anchor='/* ===== end of task PMX ===== */\n'
k=s.index(anchor)+len(anchor)
blk=r'''/* ===== task PPR (Ilja, 10 Dec 2026): "double press the play button on the Ableton Push and that will return you all the way back to your
   previous position or to the beginning of the song". Two Play presses within 0.45 s (a third within 0.45 s of the second goes to the song start): the first one behaves as always (starts or pauses); the
   second is swallowed and stops playback and moves the position back to where the first press started playing, or to the song start when the
   first press paused or no start position is known. Shift + Play (loop) is untouched. ===== */
const PPR={t:-1e9,n:0,ret:null,win:450};
{const pf=CTL.profs.find(p=>p.id==='push1'),_m=pf.msg;
  pf.msg=function(d,a){if(!d||!d.p1||ML.on||a[0]!==0xB0||a[1]!==85||!(a[2]>0)||p1b(d).shift)return _m.apply(this,arguments);
    const now=performance.now();
    if(now-PPR.t<PPR.win&&PPR.n>=1){PPR.n++;PPR.t=now;const to=PPR.n>=3?0:(PPR.ret==null?0:PPR.ret);
      try{if(play.on)stop();pos=Math.max(0,to);V.x=to===0?0:Math.min(V.x,pos);dirty=true;if(typeof toast==='function')toast(to>0?'Back to where you pressed Play':'Back to the start')}catch(e){console.error('Fortuan 4:2:1 Push 1 play return',e)}
      if(PPR.n>=3)PPR.n=0;return}
    PPR.t=now;PPR.n=1;const was=!!play.on,at=was?null:pos;const r=_m.apply(this,arguments);
    PPR.ret=(!was&&play.on)?(at>0?at:0):null;return r}}
/* ===== end of task PPR ===== */
'''
s=s[:k]+blk+s[k:]
open(p,'w',encoding='utf-8').write(s)
