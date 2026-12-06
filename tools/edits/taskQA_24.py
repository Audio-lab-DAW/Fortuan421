# task QA 24 (lane A, in lane J's LT-3a block): after an engine restart (H26's buffer switch, a device change, the watchdog) the fast MIDI
# targets still pointed at nodes of the closed context until the next pointerup/keyup; drop them and set them up again on the new context.
import sys
p = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(p, encoding='utf-8').read()
if 'task QA 24' in s: print('already'); sys.exit(0)
a = "LT_HOOKS.fastNotes=()=>({on:ltFastOK(),"
assert s.count(a) == 1, 'anchor'
b = ("/* task QA 24 (lane A, for lane J): an engine restart replaces ctx; the fast MIDI targets of the old context are dropped and set up again */\n"
     "{const _r=restartAudio;restartAudio=function(){const r=_r.apply(this,arguments);try{if(LTF.ctx!==ctx){LTF.tgt.clear();LTF.ctx=null;LTF.chan=0;LTF.cfg=''}ltFastSoon()}catch(e){}return r}}\n")
s = s.replace(a, b + a)
open(p, 'w', encoding='utf-8').write(s); print('ok')
