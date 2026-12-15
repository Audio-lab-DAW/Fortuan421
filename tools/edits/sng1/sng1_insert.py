"""task SNG1: Sing to notes on the Cortex Live tracker. Puts sngCore (sng_core.js) and the worklet / page glue (sng1_tail.js) into
index.html right after Sing to notes (FT_HOOKS.singToNotes), and adds five small calls inside Sing to notes (ftvcStart, ftvcRec,
ftvcRecStop, ftvcCfgSend, ftvcStop). UI.sngOld=true goes back to the old YIN path. Re-running replaces the block; the calls are skipped
when already there.
  python3 tools/edits/sng1/sng1_insert.py [index.html]"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
IDX = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
core = open(os.path.join(HERE, 'sng_core.js'), encoding='utf-8').read()
core = core[core.index('/* ===== task SNG1 core'):].rstrip('\n') + '\n'
core = core.replace('/* ===== task SNG1 core', '/* ===== task SNG1 (', 1)
BLK = core + open(os.path.join(HERE, 'sng1_tail.js'), encoding='utf-8').read().rstrip('\n') + '\n'
s = open(IDX, encoding='utf-8').read()
A, Z = '/* ===== task SNG1 (', '/* ===== end task SNG1 ===== */\n'
if A in s:
    i = s.index(A); j = s.index(Z, i) + len(Z); s = s[:i] + s[j:]
ANCH = "FT_HOOKS.singToNotes={open:ftvcOpen,close:ftvcClose2,start:ftvcStart,stop:ftvcStop,record:ftvcRec,frame:ftvcFrame,state:FTVC,classify:ftvcCls,chord:ftvcChord};\n"
assert s.count(ANCH) == 1, 'anchor'
s = s.replace(ANCH, ANCH + BLK)
EDITS = [
 ("if(!ctx._ftvc){const u=URL.createObjectURL(new Blob([FTVCWL],{type:'application/javascript'}));ctx._ftvc=ctx.audioWorklet.addModule(u)}await ctx._ftvc;",
  "if(!ctx._ftvc){const u=URL.createObjectURL(new Blob([FTVCWL],{type:'application/javascript'}));ctx._ftvc=ctx.audioWorklet.addModule(u)}await ctx._ftvc;if(sngOn()&&!ctx._sng){const u=URL.createObjectURL(new Blob([SNGWL],{type:'application/javascript'}));ctx._sng=ctx.audioWorklet.addModule(u)}if(sngOn())await ctx._sng;/* task SNG1 */"),
 ("nd=new AudioWorkletNode(ctx,'al-vc',", "nd=new AudioWorkletNode(ctx,sngOn()?'al-sng':'al-vc',"),
 ("nd.port.onmessage=e=>{try{ftvcFrame(e.data)}catch(err){}};", "nd.port.onmessage=e=>{try{sngFrame(e.data)}catch(err){}};"),
 ("FTVC.rec=true;FTVC.prevB=null;if(!play.on)", "FTVC.rec=true;FTVC.prevB=null;sngTakeStart();if(!play.on)"),
 ("for(const k of[...FTVC.held.keys()])ftvcClose(k,tf);FTVC.rec=false;", "for(const k of[...FTVC.held.keys()])ftvcClose(k,tf);try{sngTakeEnd()}catch(e){console.warn('Sing take',e)}FTVC.rec=false;"),
 ("FTVC.node.port.postMessage({fmin:v[0],fmax:v[1],thr:.15})}", "FTVC.node.port.postMessage({fmin:v[0],fmax:v[1],thr:.15});sngCfgSend()}"),
 ("FTVC.on=false;FTVC.cand=null;FTVC.cur=null;FTVC.prevB=null;FTVC.trace=[];ftvcPaint()}", "FTVC.on=false;FTVC.cand=null;FTVC.cur=null;FTVC.prevB=null;FTVC.trace=[];SNG.S=null;ftvcPaint()}"),
]
for old, new in EDITS:
    if new in s: continue
    assert s.count(old) == 1, old[:60]
    s = s.replace(old, new)
open(IDX, 'w', encoding='utf-8').write(s)
print('task SNG1 block inserted')
