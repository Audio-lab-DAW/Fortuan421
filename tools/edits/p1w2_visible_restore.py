#!/usr/bin/env python3
"""task P1W2 (Ilja, 10 Dec 2026, photo of the real Push): the cues were too faint on white pads (dim greys over white read as nothing),
and the dark staircase at the top of the grid (notes above 127 at high octaves, correct) looked like a stuck wave.
Now: the cue light is a colour (the track colour, or cyan without an instrument track), full colour at the crest; after every cue every pad
is repainted from scratch twice (at the end and 150 ms later); a device that went away mid-cue gets a full repaint when it is back.
Run: python3 tools/edits/p1w2_visible_restore.py index.html"""
import sys
p = sys.argv[1]
s = open(p, encoding='utf-8').read()
if 'task P1W2' in s:
    print('already applied'); sys.exit(0)
def rep(old, new):
    global s
    assert s.count(old) == 1, old[:60]
    s = s.replace(old, new)
rep("""function p1wCol(d,i){if(!(i>0.12))return null;const t=p1Track()[0],c=p1Col(t&&t.color);
  if(c>=4&&c<=63){const g=c-((c-4)%4);return i>0.55?g+2:g+3}return i>0.55?2:1}""",
"""function p1wCol(d,i){if(!(i>0.12))return null;const t=p1Track()[0];let c=p1Col(t&&t.color);if(!(c>=4&&c<=63))c=33;/* task P1W2: always a colour (cyan without an instrument track): greys over white pads could not be seen */
  const g=c-((c-4)%4);return i>0.5?g+1:g+2}""")
rep("""function p1wEnd(gone){clearInterval(P1W.iv);P1W.iv=0;const d=P1W.d;
  if(!gone&&d&&d.p1&&!ctlOff(d))for(const n of P1W.sh.keys())p1wSend(d,n,d.p1.led.has(n)?d.p1.led.get(n):0);
  P1W.sh.clear();P1W.fx=null;P1W.d=null}""",
"""function p1wEnd(gone){clearInterval(P1W.iv);P1W.iv=0;const d=P1W.d;P1W.sh.clear();P1W.fx=null;P1W.d=null;
  if(!gone&&d)p1wFull(d);else if(d&&d.p1)d.p1.led.clear()/* repainted in full when the device is back */;
  clearTimeout(P1W.rt);P1W.rt=gone?0:setTimeout(()=>{P1W.rt=0;if(!P1W.fx&&d&&CTL.devs.get(d.id)===d)p1wFull(d)},150)}
/* task P1W2: every pad from scratch (forget what was sent, paint again): a cue can never leave a pad behind */
function p1wFull(d){if(!d||!d.p1||ctlOff(d))return;for(let n=36;n<100;n++)d.p1.led.delete(n);try{p1Pads(d)}catch(e){console.error('Fortuan 4:2:1 Push 1 waves',e)}}""")
# a new cue cancels the 150 ms safety repaint of the last one
rep("""if(P1W.fx&&P1W.d&&P1W.d!==d)p1wEnd();P1W.d=d;""", """if(P1W.fx&&P1W.d&&P1W.d!==d)p1wEnd();clearTimeout(P1W.rt);P1W.rt=0;P1W.d=d;""")
rep("const P1W={T:25,CAP:64,fx:null,iv:0,d:null,", "const P1W={T:25,CAP:64,fx:null,iv:0,rt:0,d:null,")
rep("const ms=performance.now()-(fx?fx.t0:0),done=!fx||ms>=fx.ms;let sent=0;", "const ms=performance.now()-(fx?fx.t0:0),done=!fx||ms>=fx.ms;let sent=0;if(done){p1wEnd();return}/* task P1W2: the end is a full repaint */")
open(p, 'w', encoding='utf-8').write(s)
print('ok')
