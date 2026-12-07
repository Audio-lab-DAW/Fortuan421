#!/usr/bin/env python3
# for: task API-115
"""Task API-115: Freeze on a track whose device listens to another track through lane K's sidechain row (f.p.sc.src): the freeze stops
   before that device, so it and everything after it stay live (the key keeps working); the Ducker's style key (f.p.src) as before;
   a keyed device first in the chain: freeze without effects; a track without keys: everything recorded; Unfreeze gives the chain back.
   python3 tools/ui-tests/taskAPI_115.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Kick', 'preset': 'acid', 'clips': [{'start': 0, 'len': 2, 'notes': [{'p': 36, 's': 0, 'l': 1, 'v': .9}]}]},
                                                     {'name': 'Pad', 'preset': 'acid', 'clips': [{'start': 0, 'len': 2, 'notes': [{'p': 48, 's': 0, 'l': 1, 'v': .8}]}]}]})
    pg.wait_for_timeout(600)
    def frz(chain, mode="'post'"):
        R("(()=>{const [k,p]=S.tracks;if(p.frz){p.clips=p.frz.clips;p.fx=p.frz.fx;delete p.frz}p.fx=[];for(const [ty,how] of %s){const f=mkFx(ty);if(how==='sc')f.p.sc=Object.assign({},f.p.sc||{},{src:k.id,on:true});if(how==='src')f.p.src=k.id;p.fx.push(f)}changed(false)})()" % json.dumps(chain))
        R("window.APDONE=0;freezeTrack(S.tracks[1],%s).then(()=>APDONE=1,e=>APDONE=String(e))" % mode)
        pg.wait_for_function("window.APDONE!==0", timeout=240000)
        return J("[!!S.tracks[1].frz,S.tracks[1].fx.map(f=>f.type),S.tracks[1].frz&&S.tracks[1].frz.mode]")
    r = frz([['eq', ''], ['comp', 'sc'], ['delay', '']])
    ok(r == [True, ['comp', 'delay'], 'post'], "a Compressor keyed by lane K's row: frozen up to it, it and the Delay stay live", r)
    r = frz([['eq', ''], ['duck', 'src'], ['delay', '']])
    ok(r == [True, ['duck', 'delay'], 'post'], "the Ducker's style key: as before (stays live)", r)
    r = frz([['gate', 'sc'], ['eq', '']])
    ok(r == [True, ['gate', 'eq'], 'pre'], 'a keyed Gate first in the chain: frozen without effects, all stay live', r)
    r = frz([['eq', ''], ['comp', ''], ['delay', '']])
    ok(r == [True, [], 'post'], 'no key: every effect is recorded', r)
    r = frz([['eq', ''], ['comp', 'sc'], ['delay', '']], "{upTo:S.tracks[1].fx[2].id}")
    ok(r == [True, ['comp', 'delay'], 'post'], "'up to the Delay' past a keyed Compressor: still stops before the Compressor", r)
    R("window.APDONE=0;freezeTrack(S.tracks[1]).then(()=>APDONE=1)"); pg.wait_for_function("window.APDONE!==0")
    ok(J("[!!S.tracks[1].frz,S.tracks[1].fx.map(f=>f.type)]") == [False, ['eq', 'comp', 'delay']], 'Unfreeze gives the whole chain back', J("S.tracks[1].fx.map(f=>f.type)"))
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
