#!/usr/bin/env python3
"""Task PM1: paTick by subscription. The parameter list is reused between ticks and rebuilt when the song's structure changes:
   the list always equals paEnum's; a new device's parameters, a rename and a removed track show at the next tick; recording
   (an armed track) and automation playback still work; idle ticks no longer rebuild the list every 33 ms; meters move while
   playing and settle when stopped.
   python3 tools/ui-tests/taskPM_1.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task PM
SAME = "(()=>{const a=paEnum().map(e=>e.id+'|'+e.label).sort().join('\\n'),b=[...PAREG.values()].map(e=>e.id+'|'+e.label).sort().join('\\n');return a===b})()"
TICK = "(()=>{PAT=0;paTick(performance.now()+1);return 1})()"
with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    ok(R("typeof pmScan==='function'&&typeof pmSig==='function'&&/pmScan\\(/.test(String(paTick.__ltp||paTick))"), 'paTick reads through pmScan')
    R(TICK); ok(R(SAME), 'the reused list equals paEnum (ids and labels)')
    n = R("PAREG.size")
    R("(()=>{const t=S.tracks[0];t.fx=t.fx||[];const m=mkFx('delay');t.fx.push(m);window.__m=m;window.__t=t;return 1})()"); R(TICK)
    ok(R("[...PAREG.keys()].some(k=>k.startsWith('f:'+__t.id+':'+__m.id+':'))"), 'a new device\'s parameters are in the list at the next tick', n)
    ok(R(SAME), 'still equals paEnum after adding a device')
    R("__t.name='PM renamed'"); R(TICK)
    ok(R("PAREG.get('t:'+__t.id+':vol').label.startsWith('PM renamed')"), 'a rename shows at the next tick')
    R("(()=>{__t.fx=__t.fx.filter(m=>m!==__m);changed(true);return 1})()"); R(TICK)
    ok(R("![...PAREG.keys()].some(k=>k.includes(__m.id))") and R(SAME), 'a removed device leaves the list')
    # recording: an armed track's moved volume becomes an automation point
    R("(()=>{S.pauto=S.pauto||{};delete S.pauto['t:'+__t.id+':vol'];__t.autoArm=true;return 1})()"); R(TICK)
    R("__t.vol=Math.min(1,(__t.vol||.8)*.5+.05)"); R(TICK)
    ok(R("((S.pauto||{})['t:'+__t.id+':vol']||[]).length>=1"), 'an armed track records a moved volume')
    R("(()=>{__t.autoArm=false;delete S.pauto['t:'+__t.id+':vol'];__t.lanes=(__t.lanes||[]).filter(k=>k!=='p:t:'+__t.id+':vol');return 1})()")
    # playback: a lane drives the volume while playing
    R("(()=>{const u=S.tracks[1]||__t;window.__u=u;S.pauto['t:'+u.id+':pan']=[{b:0,v:.1},{b:4096,v:.1}];return 1})()")
    R("(()=>{if(!play.on)document.getElementById('bPlay')?.click();return 1})()"); pg.wait_for_timeout(1500)
    pan = R("PAREG.get('t:'+__u.id+':pan').spec.n(__u.pan)")
    ok(R("play.on") and abs(pan - .1) < .01, 'an automation lane drives its parameter while playing', pan)
    # meters move while playing, settle when stopped (the header meters' bars)
    MS = "[...document.querySelectorAll('.hdr .vm b')].map(b=>b.style.cssText).join('|')"
    m1 = R(MS); pg.wait_for_timeout(400); m2 = R(MS)
    ok(R("play.on") and len(m1) > 0 and m1 != m2, 'meters move while playing', len(m1))
    R("(()=>{document.getElementById('bPlay')?.click();return 1})()"); pg.wait_for_timeout(5500)
    ok(not R("play.on"), 'stopped')
    m3 = R(MS); pg.wait_for_timeout(1000); m4 = R(MS)
    ok(m3 == m4, 'meters settle when stopped')
    R("delete S.pauto['t:'+__u.id+':pan']")
    # idle: the list is not rebuilt every tick any more (only the one-second safety rebuild)
    n0 = R("PM1.n"); pg.wait_for_timeout(3000); dn = R("PM1.n") - n0
    ok(dn <= 5, 'idle: at most a few rebuilds in 3 s (was about 90)', dn)
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
