#!/usr/bin/env python3
# for: task QS3
"""Task QS3 Q4c: QS1's 16 presets (docs/quasar-presets.json) in Quasar's preset menu. 'Init: Merge' plus the 16, grouped by kind
   (Real numbers, Kicks, Stabs, Plucks, ...), each option's tooltip is QS1's words and how to play it; choosing one sets every value
   of the json (the values they were measured on, then the preset's own), State B where the json has one (Morph goes there); every
   id reaches the engine message; saved as .421 and reopened keeps the preset's values; Init gives the contract defaults back;
   no console errors; screenshot of the open menu's panel at 2194x1139 at 1.75x (dark).
   python3 tools/ui-tests/taskQS3_4c.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
JS = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'docs', 'quasar-presets.json'), encoding='utf-8'))
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R("UI.qsFold={};runCommand('inst.quasar.add');renderFx()"); pg.wait_for_timeout(300)
    M = J("(()=>{const s=fxin.querySelector('.qsd select[data-s=ipre]');if(!s)return null;return{g:[...s.querySelectorAll('optgroup')].map(o=>[o.label,[...o.querySelectorAll('option')].map(x=>[x.value,x.textContent,x.title])]),v:s.value}})()")
    ok(M is not None, 'the panel has the preset menu')
    names = [o[1] for g in (M or {'g': []})['g'] for o in g[1]]
    ok(names[:1] == ['Init: Merge'] and names[1:] == [p['name'] for p in JS['presets']], 'Init plus the 16 presets in the json order', names)
    gl = [g[0] for g in (M or {'g': []})['g']]
    ok(gl[:3] == ['Init', 'Real numbers', 'Kicks'] and 'Strange effects' in gl, 'grouped by kind', gl)
    tips = {o[1]: o[2] for g in (M or {'g': []})['g'] for o in g[1]}
    bad = [p['name'] for p in JS['presets'] if not tips.get(p['name'], '').startswith(p['words'][:40]) or p.get('play', '')[:20] not in tips.get(p['name'], '')]
    ok(not bad, "each option's tooltip is QS1's words and how to play it", bad[:3])
    keys = {o[1]: o[0] for g in (M or {'g': []})['g'] for o in g[1]}
    D = {k: v for k, v in JS['defaults'].items() if k != 'b'}
    wrong, bwrong = [], []
    for p in JS['presets']:
        R("(()=>{const s=fxin.querySelector('.qsd select[data-s=ipre]');s.value=%s;s.dispatchEvent(new Event('change',{bubbles:true}))})()" % json.dumps(keys[p['name']]))
        pg.wait_for_timeout(60)
        I = J("S.tracks[1].inst")
        want = dict(D); want.update(p['p'])
        for k, v in want.items():
            if k in I and json.dumps(I[k]) != json.dumps(v) and not (isinstance(v, (int, float)) and isinstance(I[k], (int, float)) and abs(I[k] - v) < 1e-9):
                wrong.append((p['name'], k, I[k], v))
        if p.get('b'):
            for k, v in p['b'].items():
                if json.dumps((I.get('b') or {}).get(k)) != json.dumps(v): bwrong.append((p['name'], k))
            if (I.get('b') or {}).get('fate') != p['p'].get('fate', D['fate']): bwrong.append((p['name'], 'B keeps the rest of the preset'))
        elif I.get('b'): bwrong.append((p['name'], 'B should be empty'))
    ok(not wrong, 'every preset sets every value of the json', wrong[:4])
    ok(not bwrong, "State B where the json has one (and the rest of the preset in B), none elsewhere", bwrong[:4])
    # Accretion Pad with B: every id reaches the engine message
    R("(()=>{const s=fxin.querySelector('.qsd select[data-s=ipre]');s.value=%s;s.dispatchEvent(new Event('change',{bubbles:true}))})()" % json.dumps(keys['Accretion Pad']))
    pg.wait_for_timeout(80)
    want = J("S.tracks[1].inst")
    E = J("nbScene(true).scene.nodes.find(n=>n.id===String(S.tracks[1].id)).inst")
    miss = [k for k in want if k not in ('ipk',) and json.dumps(E.get(k), sort_keys=True) != json.dumps(want[k], sort_keys=True)]
    ok(E and not miss, 'every value of the preset reaches the engine message (nbScene)', miss[:6])
    r = R("""(async()=>{const p={id:'qs3c',name:'qs3c',S:JSON.parse(JSON.stringify(S)),view:null};const{blob}=await pfPack(p);
      const K=await unpackProject(new File([blob],'qs3c.421'));const t=K.project.tracks.find(x=>x.inst&&x.inst.preset==='quasar');return t?t.inst:null})()""")
    diff = [k for k in want if json.dumps(want[k], sort_keys=True) != json.dumps((r or {}).get(k), sort_keys=True)]
    ok(r and not diff, 'saved as .421 and reopened: the preset and its State B come back', diff[:6])
    R("(()=>{const s=fxin.querySelector('.qsd select[data-s=ipre]');s.value='init';s.dispatchEvent(new Event('change',{bubbles:true}))})()")
    pg.wait_for_timeout(60)
    ok(J("(()=>{const I=S.tracks[1].inst,D=qsParams('init');return Object.keys(D).every(k=>JSON.stringify(I[k])===JSON.stringify(D[k]))})()") and J("S.tracks[1].inst.shift") == J("BH4.p.shift[2]"),
       'Init gives the contract defaults back (the hole as the effect starts it)')
    c2 = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75); p2 = c2.new_page()
    p2.route('https://app.test/**', alsong(lambda rq: rq.fulfill(status=200, content_type='text/html', body=SRC) if rq.request.url.endswith('.html') else rq.fulfill(status=404, body='')))
    p2.add_init_script(INIT); p2.goto('https://app.test/index.html'); p2.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); p2.wait_for_timeout(3000)
    p2.evaluate("()=>{for(const i of['splash','liteNote']){const s=document.getElementById(i);if(s)s.remove()}}")
    p2.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
    p2.evaluate("c=>AudioLab.run(c)", "UI.qsFold={};runCommand('inst.quasar.add');renderFx()")
    p2.wait_for_timeout(400)
    p2.evaluate("c=>AudioLab.run(c)", "(()=>{const s=fxin.querySelector('.qsd select[data-s=ipre]');s.value=%s;s.dispatchEvent(new Event('change',{bubbles:true}))})()" % json.dumps(keys['Accretion Pad']))
    p2.wait_for_timeout(500)
    bx = p2.evaluate("()=>{const r=document.querySelector('#fxin .qsd').getBoundingClientRect();return[r.x,r.y,r.width,r.height]}")
    path = os.path.join(OUT, 'qs3_q4c_dark.png'); p2.screenshot(path=path, clip={'x': max(0, bx[0] - 4), 'y': max(0, bx[1] - 4), 'width': min(2190, bx[2] + 8), 'height': bx[3] + 8})
    c2.close()
    ok(os.path.exists(path), 'screenshot at 2194x1139 at 1.75x (Accretion Pad)', path)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
