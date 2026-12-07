#!/usr/bin/env python3
# for: task AS4
"""Task AS4 C2: Proxima Centauri's complete plain panel. With every section open: every id of the contract has a control on the
   panel (a knob, a picker, a button, an emitter light, the text box or a Motion source); every control has a plain tooltip; the
   mode line says what the mode does; Config and Selected are buttons; note pickers show only when their Sync is on; the emitter
   lights move by drag and by arrow keys (and pull Belly first off); a Wave dragged onto a knob aims there, a tag removes it, the
   picker adds one; Abduct holds while pressed; every change reaches the engine message; no console errors. Screenshots at
   2194x1139 at 1.75x, dark and Light, with every section open.
   python3 tools/ui-tests/taskAS4_2.py [index.html] [out dir]"""
import sys, os, json, re
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
OPEN = "UI.as4View='plain';UI.as4Fold={mode:true,reactor:true,amps:true,focus:true,tx:true,abd:true,field:true,motion:true,env:true,global:true};"
STUB = """const AS4API={live(){},cmd(){return Promise.resolve({ok:true,lanes:1})},monitor(){return Promise.resolve({ok:true})},on(f){return()=>{}},project(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=AS4API;NBE.on=true;NBE.ready=true;"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R("runCommand('inst.acen.add');" + OPEN + "const I=S.tracks[1].inst;I.lsync='Note';I.absync='Free';I.tsync='Free';renderFx()"); pg.wait_for_timeout(300)
    have = J("""(()=>{const d=fxin.querySelector('.as4d'),o=new Set();for(const e of d.querySelectorAll('[data-c^="fx:acen:"]'))o.add(e.dataset.c.slice(8));
      for(const e of d.querySelectorAll('[data-as4s]'))o.add(e.dataset.as4s);for(const e of d.querySelectorAll('[data-as4b]'))o.add(e.dataset.as4b.split(':')[0]);
      for(const e of d.querySelectorAll('[data-as4e]'))o.add('e'+e.dataset.as4e+'x'),o.add('e'+e.dataset.as4e+'y');for(const e of d.querySelectorAll('[data-as4src]'))o.add(e.dataset.as4src);
      if(d.querySelector('[data-as4t]'))o.add('text');o.delete('cfg');if(d.querySelector('[data-as4b^="cfg:"]'))o.add('config');return[...o]})()""")
    ids = [k for k in J("Object.keys(AS4.p).concat(Object.keys(AS4.sw),Object.keys(AS4.init))") if k not in ('sname', 'abnote', 'w1note', 'w2note')]  # abnote shows when its Sync is on (checked below); w1note, w2note: taskAS4_4
    miss = [k for k in ids if k not in have]
    ok(not miss, 'every id of the contract has a control on the panel (%d ids)' % len(ids), miss)
    nt = J("[...fxin.querySelectorAll('.as4d [data-c^=\"fx:acen:\"],.as4d [data-as4s],.as4d [data-as4b]:not([data-as4b^=\"fold:\"]),.as4d [data-as4src],.as4d [data-as4e]')].filter(e=>{const t=e.getAttribute('title')||(e.closest('[title]')||{}).title||(e.querySelector&&e.querySelector('title')&&e.querySelector('title').textContent)||'';return t.length<12}).map(e=>e.dataset.c||e.dataset.as4s||e.dataset.as4b||e.dataset.as4src||e.dataset.as4e)")
    ok(not nt, 'every control has a plain tooltip', nt[:8])
    knt = J("[...fxin.querySelectorAll('.as4d [data-c^=\"fx:acen:\"]')].filter(e=>/drag up\\/down, shift for fine/.test(e.title)).map(e=>e.dataset.c)")
    ok(not knt, 'the knobs say what they do, not only how to drag', knt[:5])
    ok('tight psy bass' in J("fxin.querySelector('.as4d .as4what').textContent"), 'the mode line says what Pulse does')
    vis = J("({lnote:!!fxin.querySelector('[data-as4s=\"lnote\"]'),abnote:!!fxin.querySelector('[data-as4s=\"abnote\"]'),tstep:!!fxin.querySelector('[data-as4s=\"tstep\"]'),lenoff:fxin.querySelector('[data-c=\"fx:acen:len\"]').classList.contains('as4off')})")
    ok(vis == {'lnote': True, 'abnote': False, 'tstep': True, 'lenoff': True}, 'note pickers show only when their Sync is on; the replaced knob is dimmed', vis)
    R("fxin.querySelector('[data-as4b=\"cfg:Omicron\"]').click();fxin.querySelector('[data-as4b=\"asel:3\"]').click()")
    ok(J("[S.tracks[1].inst.config,S.tracks[1].inst.asel]") == ['Omicron', 3], 'Config and Selected are buttons')
    ok(J("fxin.querySelector('[data-c=\"fx:acen:a1amt\"]').classList.contains('as4off')&&!fxin.querySelector('[data-c=\"fx:acen:a3amt\"]').classList.contains('as4off')"), 'in Omicron the amplifiers not selected are dimmed')
    # emitters: drag and keys
    def box(sel, c='nearest', tries=3):
        # (API-38, 7 Dec) on the slow runner the scroll sometimes does not land (the light stayed at x 2832 of a 1600 wide page): try again
        # API (6 Dec): since the live fix 'the devices panel never scrolls by itself' a scroll counts only right after the user's wheel
        # slow runner: a frame can take longer than its 450 ms window, so the wheel is repeated while the scroll lands
        # (API, 7 Dec) instant: a smooth scroll still moving after the wheel stops is pulled back half-way by the panel's scroll guard
        J("(s=>{const w=()=>fxin.dispatchEvent(new WheelEvent('wheel',{bubbles:true}));w();const iv=setInterval(w,100);setTimeout(()=>clearInterval(iv),1500);document.querySelector(s).scrollIntoView({block:'%s',inline:'%s',behavior:'instant'});return 1})(%s)" % (c, c, json.dumps(sel))); pg.wait_for_timeout(1600)
        bb_ = pg.locator(sel).bounding_box()
        if tries > 1 and bb_ and not (0 <= bb_['x'] and bb_['x'] + bb_['width'] <= J("innerWidth") and 0 <= bb_['y'] and bb_['y'] + bb_['height'] <= J("innerHeight")):
            return box(sel, c, tries - 1)
        return bb_
    ok(J("S.tracks[1].inst.belly") == 1, 'Belly first starts on')
    db = box('#fxin .as4d [data-as4e="2"]', 'center'); pg.mouse.move(db['x'] + db['width'] / 2, db['y'] + db['height'] / 2); pg.mouse.down(); pg.wait_for_timeout(150); pg.mouse.up(); pg.wait_for_timeout(700)
    ok(J("S.tracks[1].inst.belly") == 0, 'touching a light turns Belly first off')
    db = box('#fxin .as4d [data-as4e="3"]', 'center'); bb = pg.locator('#fxin .as4d [data-as4emf]').bounding_box(); cx, cy = bb['x'] + bb['width'] / 2, bb['y'] + bb['height'] / 2
    pg.mouse.move(db['x'] + db['width'] / 2, db['y'] + db['height'] / 2); pg.mouse.down(); pg.wait_for_timeout(150); pg.mouse.move(cx - bb['width'] * .25, cy - bb['height'] * .2, steps=5); pg.mouse.up(); pg.wait_for_timeout(700)
    e2 = J("[S.tracks[1].inst.e3x,S.tracks[1].inst.e3y]")
    ok(e2[0] < -30 and e2[1] > 20 and J("S.tracks[1].inst.e1x") == 0 and J("S.tracks[1].inst.e2x") == 0, 'dragging light 3 (on top, smallest) left and up sets e3x (left) and e3y (bright) only', e2)
    pg.locator('#fxin .as4d [data-as4e="2"]').focus(); pg.keyboard.press('ArrowRight'); pg.keyboard.press('ArrowRight'); pg.keyboard.press('ArrowDown')
    ok(J("[S.tracks[1].inst.e2x,S.tracks[1].inst.e2y]") == [10, -5], 'arrow keys move a focused light')
    M = J("nbScene(true).scene.nodes.find(n=>n.id===String(S.tracks[1].id)).inst") if R(STUB + "true") else {}
    ok(M.get('e3x') == e2[0] and M.get('e2x') == 10 and M.get('belly') == 0, 'the emitters reach the engine message')
    R("NBE.on=false")
    # Motion: drag a Wave onto a knob
    # API 34 (7 Dec): Pitch snap, Snap time, Accent and Loop made the panel wider: the Wave is scrolled to the middle so Space is on screen too
    R("renderFx()")
    for _ in range(3):  # the slow runner's panel scroll guard can pull a scroll back: try again until both are on screen
        sb = box('#fxin .as4d [data-as4src="w1to"]', 'center'); kb = pg.locator('#fxin .as4d [data-c="fx:acen:space"]').bounding_box()
        if 0 < kb['x'] < 1600 and 0 < sb['x'] < 1600: break
    ok(0 < kb['x'] < 1600 and 0 < sb['x'] < 1600, 'the Wave and the Space knob are both on screen', (kb['x'], sb['x']))
    pg.mouse.move(sb['x'] + 10, sb['y'] + 8); pg.mouse.down(); pg.mouse.move(kb['x'] + kb['width'] / 2, kb['y'] + kb['height'] / 2, steps=8); pg.mouse.up(); pg.wait_for_timeout(200)
    ok(J("S.tracks[1].inst.w1to") == 'space', 'Wave 1 dragged onto Space aims at Space', J("S.tracks[1].inst.w1to"))
    ok(J("fxin.querySelector('[data-c=\"fx:acen:space\"]').classList.contains('as4mod')"), 'an aimed knob is marked')
    pg.select_option('#fxin .as4d select[data-as4a="w1to"]', 'half'); pg.wait_for_timeout(150)
    ok(J("S.tracks[1].inst.w1to") == 'space,half', 'the picker adds an aim from the keyboard', J("S.tracks[1].inst.w1to"))
    R("fxin.querySelector('[data-as4x=\"w1to:space\"]').click()")
    ok(J("S.tracks[1].inst.w1to") == 'half', 'a tag removes its aim')
    # Abduct holds while pressed
    a = box('#fxin .as4d [data-as4b="abd"]')
    pg.mouse.move(a['x'] + 20, a['y'] + 20); pg.mouse.down(); h1 = J("S.tracks[1].inst.abd"); pg.mouse.up(); pg.wait_for_timeout(100); h2 = J("S.tracks[1].inst.abd")
    ok(h1 == 1 and h2 == 0, 'Abduct pulls while held and lets go', (h1, h2))
    # screenshots
    shots = []
    for mode in ('dark', 'light'):
        c2 = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75); p2 = c2.new_page()
        p2.route('https://app.test/**', alsong(lambda rq: rq.fulfill(status=200, content_type='text/html', body=SRC) if rq.request.url.endswith('.html') else rq.fulfill(status=404, body='')))
        p2.add_init_script(INIT); p2.goto('https://app.test/index.html'); p2.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); p2.wait_for_timeout(3000)
        p2.evaluate("()=>{for(const i of['splash','liteNote']){const s=document.getElementById(i);if(s)s.remove()}}")
        p2.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
        R2 = lambda c: p2.evaluate("c=>AudioLab.run(c)", c)
        if mode == 'light': R2("(()=>{const l=(window.TM_HOOKS&&TM_HOOKS.list?TM_HOOKS.list():[]).find(x=>x.modes&&x.modes.includes('light'));if(l)tmApply(l.id)})()")
        R2("runCommand('inst.acen.add');" + OPEN + "const I=S.tracks[1].inst;I.belly=0;I.e1x=-50;I.e1y=30;I.e3x=60;I.e3y=-20;I.text='hello';I.w1to='charge,a1amt';renderFx()"); p2.wait_for_timeout(1200)
        el = p2.query_selector('#fxin .as4d'); path = os.path.join(OUT, 'as4_c2_%s.png' % mode)
        p2.evaluate("()=>{const d=document.querySelector('#fxin .as4d .as4body');if(d){d.parentNode.scrollLeft=0}}")
        (el or p2).screenshot(path=path); shots.append(path)
        p2.evaluate("()=>{const d=document.querySelector('#fxin .as4d');const s=d&&[...document.querySelectorAll('#fxin *')].find(e=>e.scrollWidth>e.clientWidth+20&&getComputedStyle(e).overflowX!=='visible');if(s)s.scrollLeft=s.scrollWidth}")
        p2.wait_for_timeout(300); (el or p2).screenshot(path=os.path.join(OUT, 'as4_c2_%s_end.png' % mode)); c2.close()
    ok(all(os.path.exists(x) for x in shots), 'screenshots at 2194x1139 at 1.75x, dark and Light', shots)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
