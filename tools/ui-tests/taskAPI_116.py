#!/usr/bin/env python3
# for: task API-116
"""Task API-116: 'Bounce to new audio track' on a track whose device listens to another track: the Ducker's style key (f.p.src) and lane K's
   sidechain row (f.p.sc.src): the new audio track gets live copies of that device and the ones after it (fresh ids, the same key), the
   original keeps its chain and is muted; no key: the new track has no devices (all recorded); one Undo takes the bounce back.
   python3 tools/ui-tests/taskAPI_116.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Kick', 'preset': 'acid', 'clips': [{'start': 0, 'len': 2, 'notes': [{'p': 36, 's': 0, 'l': 1, 'v': .9}]}]},
                                                     {'name': 'Pad', 'preset': 'acid', 'clips': [{'start': 0, 'len': 2, 'notes': [{'p': 48, 's': 0, 'l': 1, 'v': .8}]}]}]})
    pg.wait_for_timeout(600)
    def bounce(chain):
        R("(()=>{while(S.tracks.length>2)S.tracks.pop();const [k,p]=S.tracks;p.mute=false;p.fx=[];for(const [ty,how] of %s){const f=mkFx(ty);if(how==='sc')f.p.sc=Object.assign({},f.p.sc||{},{src:k.id,on:true});if(how==='src')f.p.src=k.id;p.fx.push(f)}changed(false)})()" % json.dumps(chain))
        R("window.APDONE=0;bounceTrack(S.tracks[1]).then(()=>APDONE=1,e=>APDONE=String(e))")
        pg.wait_for_function("window.APDONE!==0", timeout=240000)
        return J("(()=>{const [k,p,n]=S.tracks;return[S.tracks.length,n&&n.kind,n&&n.fx.map(f=>[f.type,(f.p.sc&&f.p.sc.src===k.id)||f.p.src===k.id,p.fx.some(g=>g.id===f.id)]),p.fx.map(f=>f.type),p.mute]})()")
    r = bounce([['eq', ''], ['duck', 'src'], ['delay', '']])
    ok(r == [3, 'audio', [['duck', True, False], ['delay', False, False]], ['eq', 'duck', 'delay'], True], "a Ducker keyed on Kick: the new track gets live copies of the Ducker and the Delay; the original keeps its chain, muted", r)
    r = bounce([['eq', ''], ['comp', 'sc'], ['delay', '']])
    ok(r == [3, 'audio', [['comp', True, False], ['delay', False, False]], ['eq', 'comp', 'delay'], True], "a Compressor keyed by lane K's row: the same", r)
    r = bounce([['eq', ''], ['comp', ''], ['delay', '']])
    ok(r == [3, 'audio', [], ['eq', 'comp', 'delay'], True], 'no key: everything recorded, the new track has no devices', r)
    r = bounce([['comp', 'sc'], ['eq', '']])
    R("undo()"); pg.wait_for_timeout(300)
    ok(J("[S.tracks.length,S.tracks[1].mute,S.tracks[1].fx.map(f=>f.type)]") == [2, False, ['comp', 'eq']], 'one Undo takes the bounce back', J("[S.tracks.length,S.tracks[1].mute]"))
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
