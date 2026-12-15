# task WFX stage 2 (Ilja 15 Dec 2026, warp audit R4-R6): newest edit wins in the warp renders, other clips' hits wait for the opened clip,
# a right press on a marker removes it at once, the Warp row's switch opens the view, other tools leave the warped clip alone,
# closing an untouched view says nothing.   python3 tools/edits/wfx/wfx2_edit.py index.html  (after wfx1_edit.py)
import sys,os
p=sys.argv[1] if len(sys.argv)>1 else 'index.html';s=open(p,encoding='utf-8').read()
assert 'task WFX stage 1' in s
if 'task WFX stage 2' in s:print('already applied');sys.exit(0)
def rep(a,b):
  global s
  n=s.count(a);assert n==1,(n,a[:120]);s=s.replace(a,b,1)
# WFX is read by warpSync/warpRun, which can run before the block: var (hoisted) + typeof guards
rep("const WFX={ms:.010,px:4,gs:.002,made:0};","var WFX={ms:.010,px:4,gs:.002,made:0,run:new Map(),wait:new Set(),nb:new Set()};")
rep("if(UI.wfxX!==false&&!wfxBusy(c))wrpNorm(c);","if(typeof WFX==='object'&&UI.wfxX!==false&&!wfxBusy(c))wrpNorm(c);")
rep("function wzBegin(c){if(UI.wfxX!==false)wrpNorm(c);","function wzBegin(c){if(typeof WFX==='object'&&UI.wfxX!==false)wrpNorm(c);")
# R4: at most one render per clip in the worker; a newer edit waits and replaces older waiting ones
rep("const k=warpKey(c);if(WARPBUF.has(k)||WARPQ.jobs.has(k))return;\n",
    "const k=warpKey(c);if(WARPBUF.has(k)||WARPQ.jobs.has(k))return;if(typeof WFX==='object'&&UI.wfxX!==false&&wfxRunning(c.id)){WFX.wait.add(c.id);return}\n")
rep("id=++WARPQ.seq;WARPQ.jobs.set(k,id);","id=++WARPQ.seq;WARPQ.jobs.set(k,id);if(typeof WFX==='object')WFX.run.set(c.id,{id,t:performance.now()});")
rep("if(WARPQ.jobs.get(d.key)===d.id)WARPQ.jobs.delete(d.key);","if(WARPQ.jobs.get(d.key)===d.id)WARPQ.jobs.delete(d.key);if(typeof WFX==='object')wfxDone(d);")
# the opened clip renders first; the hits of the clips around it are asked for after
rep("if(q!==c&&!q.notes&&q.buf&&q.start<c.start+c.len+16&&q.start+q.len>c.start-16)wrpOns(q)}",
    "if(q!==c&&!q.notes&&q.buf&&q.start<c.start+c.len+16&&q.start+q.len>c.start-16){if(typeof WFX==='object'&&UI.wfxX!==false)WFX.nb.add(q);else wrpOns(q)}}")
rep("setInterval(()=>warpSync(false),1000);","setInterval(()=>{warpSync(false);if(typeof WFX==='object')wfxFlush()},1000);")
# R6: the switch of the Warp row opens the warp view when it turns warp on
rep("if(c.warp&&c.warp.on){if(WZ.on&&WZ.c===c)wzLeave();if(c.warp&&c.warp.on)warpToggle(c)}else warpToggle(c);",
    "if(c.warp&&c.warp.on){if(WZ.on&&WZ.c===c)wzLeave();if(c.warp&&c.warp.on)warpToggle(c)}else if(UI.wfxX!==false){closeMenu();wzEnter(c);dirty=true;return}else warpToggle(c);")
rep("'Open the warp view · the switch only turns warp on'","'Open the warp view and warp right on the clip'")
# closing a view in which nothing was edited: the clip goes back as it was, no "Warp not applied"
rep("function wzPark(c){const o=WZ.org.get(c.id),now=wzSig(c.warp);if(o==null||o===now)return 0;",
    "function wzPark(c){const o=WZ.org.get(c.id),now=wzSig(c.warp);if(o==null||o===now)return 0;if(UI.wfxX!==false&&wfxUntouched(o,c.warp)){const w=JSON.parse(o);if(w)c.warp=w;else delete c.warp;WZ.org.delete(c.id);changed(false);dirty=true;return 0}")
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'wfx2_block.js'),encoding='utf-8').read()
rep("/* a marker just made by a press-drag on the wave that was let go","/* task WFX stage 2 */\n"+blk+"/* a marker just made by a press-drag on the wave that was let go")
open(p,'w',encoding='utf-8').write(s);print('ok')
