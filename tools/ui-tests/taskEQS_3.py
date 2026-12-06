#!/usr/bin/env python3
# for: task EQS S3
"""Task EQS S3: the analyser's settings. Fractals, a Pro EQ (Post) on the selected track, the devices panel shown: the '...' button at
   the end of the analyser switch has its control id and opens the menu (Speed, Resolution, Tilt, Range, Peak line) with the defaults
   ticked (Medium, Medium, 4.5, 90, Off); a pick is saved in the EQ (f.p.eqs) and undone by Undo; right-click on the empty graph keeps
   'Add band' and adds the same settings below; the settings survive saving and reopening the project; no console errors.
   python3 tools/ui-tests/taskEQS_3.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    ok(R("typeof eqsMenuItems==='function'&&typeof EQS_HOOKS.menu==='function'"), 'the block is in the page (eqsMenuItems, EQS_HOOKS.menu)')
    tid = J("(S.tracks.find(t=>t.inst&&t.kind!=='group'&&t.kind!=='return')||{}).id")
    fid = J("(()=>{const t=trkById(" + json.dumps(tid) + ");pushUndo();const f=mkFx('eq');f.p.an='post';t.fx.unshift(f);selectTrack(" + json.dumps(tid) + ");changed(true);renderFx();return f.id})()")
    F = "trkById(" + json.dumps(tid) + ").fx.find(x=>x.id===" + json.dumps(fid) + ")"
    pg.wait_for_timeout(1200); R("document.getElementById('fx').style.display=''")
    btn = J("(()=>{const d=document.querySelector('#fxin .dev[data-id=\"" + str(fid) + "\"]'),b=d&&d.querySelector('[data-eqsm]');return b?{al:b.dataset.al,inAn:!!b.closest('.eqan')}:null})()")
    ok(btn and btn['al'] == 'device.eq.analyserMenu' and btn['inAn'], "the '...' button sits in the analyser switch with its control id", btn)
    R("document.querySelector('#fxin .dev[data-id=\"" + str(fid) + "\"] [data-eqsm]').click()"); pg.wait_for_timeout(300)
    m = J("(()=>({open:!ctxm.hidden,items:MENU.map(o=>o==='-'?'-':o.head?'#'+o.head:(o.check?'*':'')+o.label)}))()")
    print('menu:', m['items'])
    it = m['items']
    ok(m['open'] and all(x in it for x in ['#Analyser speed', '#Resolution', '#Tilt', '#Range', '#Peak line', 'Slow', 'Very fast', 'Maximum', '6 dB an octave', '120 dB', 'Freeze']), 'the button opens the menu with every choice', it)
    ok(all(x in it for x in ['*Medium', '*4.5 dB an octave', '*90 dB', '*Off']) and it.count('*Medium') == 2, 'the defaults are ticked: Medium, Medium, 4.5, 90, Off', it)
    R("ctxm.querySelector('button[data-i=\"'+MENU.findIndex(o=>o&&o.label==='Very fast')+'\"]').click()"); pg.wait_for_timeout(200)
    R("eqsMenu(" + F + ",100,100)"); R("ctxm.querySelector('button[data-i=\"'+MENU.findIndex(o=>o&&o.label==='120 dB')+'\"]').click()"); pg.wait_for_timeout(200)
    p1 = J("(" + F + ").p.eqs||null")
    ok(p1 and p1.get('sp') == 'v' and p1.get('rng') == 120, 'a pick is kept in the EQ (f.p.eqs)', p1)
    R("undo()"); pg.wait_for_timeout(300)
    p2 = J("((trkById(" + json.dumps(tid) + ").fx.find(x=>x.id===" + json.dumps(fid) + ")||{}).p||{}).eqs||null")
    ok(p2 and p2.get('sp') == 'v' and p2.get('rng') != 120, 'Undo takes the last pick back', p2)
    R("(" + F + ").p.eqs={sp:'v',rng:120,tilt:3,res:'h',pk:'freeze'}")
    # right-click on the empty graph: 'Add band' and the analyser below
    R("closeMenu()")
    rc = J("(()=>{const cv=document.querySelector('#fxin .dev[data-id=\"" + str(fid) + "\"] canvas.eqv');if(!cv)return null;const r=cv.getBoundingClientRect();if(!r.width)return {w:0};cv.dispatchEvent(new MouseEvent('contextmenu',{bubbles:true,cancelable:true,clientX:r.left+r.width*.08,clientY:r.top+r.height*.12}));return{open:!ctxm.hidden,items:MENU.map(o=>o==='-'?'-':o.head?'#'+o.head:(o.check?'*':'')+o.label)}})()")
    print('right-click:', rc)
    ok(rc and rc.get('open') and rc['items'][0] == '#Add band' and '#Analyser speed' in rc['items'] and '*Very fast' in rc['items'] and '*Freeze' in rc['items'] and 'Reset the peak line' in rc['items'], "right-click keeps 'Add band' and adds the analyser's settings", rc)
    R("closeMenu()")
    # saved and reopened
    back = json.loads(R("(async()=>{const bl=await packProject({id:PJ.cur,name:'eqs3'});const J2=await unpackProject(new File([bl],'eqs3.audiolab'));const t=J2.project.tracks.find(x=>x.id===" + json.dumps(tid) + ");const f=t&&t.fx.find(x=>x.id===" + json.dumps(fid) + ");return JSON.stringify(f&&f.p.eqs||null)})()"))
    ok(back == {'sp': 'v', 'rng': 120, 'tilt': 3, 'res': 'h', 'pk': 'freeze'}, 'the settings survive saving and reopening', back)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
