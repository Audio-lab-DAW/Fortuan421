# for: task P1V (10 Dec 2026, Ilja): Push 1 knobs.
#  - the knob right of Tempo (CC 15, was song position) = the selected track's volume; Shift + it = master volume.
#  - the Tempo knob (CC 14, clicky) = song position, one beat per click, moved at once (also while playing, no wait for the next beat);
#    Shift + it = tempo (1 BPM per click).
#  - the rightmost top knob (CC 79, was master volume) = a 9th parameter: the next one after the 8 on screen (device mode: the next
#    parameter of the device; Volume/Pan mode: the 9th track). While touched or turned it shows in the screen's last cell.
import sys
p = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(p, encoding='utf-8').read()
def rep(a, b):
    global s
    assert s.count(a) == 1, ('anchor count', s.count(a), a[:80])
    s = s.replace(a, b)
if 'function p1vId(' in s:
    print('already applied'); sys.exit(0)
rep("function p1bCc(d,n,v){",
    "/* task P1V: the knob right of Tempo = the selected track's volume (its tracks-view slider control, so every view follows); Shift, or the Master selected = master volume */\n"
    "function p1vId(d){const b=p1b(d);if(b.shift||!selT||selT==='__m')return'ms';for(const id of['hd:'+selT,'mx:'+selT+':vol'])if(CT.get(id))return id;return'ms'}\n"
    "function p1vVol(d,v){const dl=v<64?v:v-128,id=p1vId(d);if(dl)p1bNudge(d,id,dl/127);p1gTurn(d,'tvol')}\n"
    "/* task P1V: the rightmost top knob = the parameter after the 8 on screen */\n"
    "function p1vNinth(d){const b=p1b(d);if(b.em==='dev'){const P=p1bParams(d);if(P.i<0)return null;const id=P.devs[P.i].ids[P.bank*8+8];return id&&CT.get(id)?id:null}const t=S.tracks[b.tb+8],id=t&&(b.em==='pan'?'hp:':'hd:')+t.id;return id&&CT.get(id)?id:null}\n"
    "function p1vKnob(d){const id=p1vNinth(d),C=id&&CT.get(id);if(!C)return{name:'Knob 9',val:'nothing',n:null};let n=null;try{n=C.spec.n?clamp(C.spec.n(C.get()),0,1):null}catch(e){}\n"
    "  const b=p1b(d),t=b.em!=='dev'&&S.tracks[b.tb+8];return{name:t?p1bA(t.name):p1bA(C.label),val:p1bA(C.spec.f(C.get())),n,bi:!!(C.spec&&C.spec.bi)}}\n"
    "/* task P1V: the Tempo knob = song position, one beat per click, at once (Shift = tempo) */\n"
    "function p1vPos(d,v){const b=p1b(d),G=p1gS(d),dir=Math.sign(v<64?v:v-128);if(!dir)return;\n"
    "  if(b.shift){p1bTempo(b,S.bpm+dir);p1gTurn(d,'pos');return}\n"
    "  if(G.q){clearTimeout(G.qT);G.qT=0;G.q=null}\n"
    "  if(!play.on){pos=p1gStep(pos,dir,false);dirty=true}else{const to=p1gStep(curBeat(),dir,false);P1G.n.jump++;stop();pos=to;start();dirty=true}p1gTurn(d,'pos')}\n"
    "function p1bCc(d,n,v){")
rep("  if(n===P1B.MASTER){const dl=v<64?v:v-128;p1bNudge(d,'ms',dl/127*(b.shift?.1:1));return true}",
    "  if(n===P1B.MASTER){const dl=v<64?v:v-128,id=p1vNinth(d);if(id&&dl)p1bNudge(d,id,dl/127*(b.shift?.1:1));return true}")
rep("b.shift=a[2]>0;if(p1fMapped(d,'cc',ch,a[1],false))return _m.apply(this,arguments);p1Btns(d);return}",
    "b.shift=a[2]>0;if(p1fMapped(d,'cc',ch,a[1],false))return _m.apply(this,arguments);p1Btns(d);try{const k=p1gAct(d);if(k==='tvol'||k==='pos')p1Disp(d)}catch(e){}return}")
rep("const p1gTk=n=>n<8?'e'+n:n===8?'master':n===9?'pos':'tempo';",
    "const p1gTk=n=>n<8?'e'+n:n===8?'master':n===9?'tvol':'pos';")
rep("  if(k==='pos'){const G=d.p1g,q=G&&G.q;return box(0,i===0?P1GL.sel+'Position':i===1?p1gBB(play.on?curBeat():pos):q?'Jump to '+p1gBB(q.to):'Shift: bars')}",
    "  if(k==='pos'){if(p1b(d).shift)return box(0,i===0?P1GL.sel+'Tempo':i===1?(+S.bpm).toFixed(2)+' BPM':'Turn: 1 BPM');return box(0,i===0?P1GL.sel+'Position':i===1?p1gBB(play.on?curBeat():pos):'Shift: tempo')}")
rep("  if(k==='master'){const C=CT.get('ms');return box(3,i===0?P1GL.sel+'Master':i===1?(C?p1bA(C.spec.f(C.get())):''):C?p1BarOf('ms'):'')}",
    "  if(k==='tvol'){const id=p1vId(d),C=CT.get(id),t=id==='ms'?null:S.tracks.find(x=>x.id===selT);return box(0,i===0?P1GL.sel+(t?p1bA(t.name).slice(0,15):'Master'):i===1?(C?p1bA(C.spec.f(C.get())):''):C?p1BarOf(id):'')}\n"
    "  if(k==='master'){const K=p1vKnob(d),c=x=>put(txt,P1G.O[7],String(x).slice(0,8).padEnd(8));return i===0?c(p1Short(K.name,8).toUpperCase()):i===1?c(K.val):i===2?(K.n==null?txt:c(p1Bar(K.n,K.bi))):txt}")
rep("    if(c===0xB0&&a[1]===15&&!p1fMapped(d,'cc',ch,15,true)){p1gPos(d,a[2]);return}",
    "    if(c===0xB0&&a[1]===15&&!p1fMapped(d,'cc',ch,15,true)){p1vVol(d,a[2]);return}\n"
    "    if(c===0xB0&&a[1]===14&&!p1fMapped(d,'cc',ch,14,true)){p1vPos(d,a[2]);return}")
open(p, 'w', encoding='utf-8').write(s)
print('ok')
