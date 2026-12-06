#!/usr/bin/env python3
# for: task QS3
"""Task QS3 Q2: Quasar's panel. Fate comes first with a plain line saying what the chosen Fate does; Event and One-shot beside it;
   the voice, the five generators each starting with its level, the hole (the Black Hole's sections from BH4P, folded as the effect's
   are the first time, each folding on its own and kept in UI.qsFold), the global row last (Level, Morph, Set B, A/B, Render,
   Solar masses, Real scale and its read-out). Every knob and switch has the plain tooltip (real black hole and what you hear);
   a note picker shows only when its Sync is not Free; the panel's text is AA on its background; no errors.
   Screenshots at 2194x1139 at 1.75x, dark and Light (hole closed and open), go to the out dir.
   python3 tools/ui-tests/taskQS3_2.py [index.html] [out dir]"""
import sys, os, json, re
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.QSC=[];const QSAPI={live(){},cmd(c,o){QSC.push([c,o]);return Promise.resolve({ok:true,lanes:1})},monitor(){return Promise.resolve({ok:true})},
  on(f){return()=>{}},project(scene,bufs){QSC.push(['project',scene]);return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=QSAPI;"""
LUM = """(()=>{const L=c=>{const m=c.match(/[\\d.]+/g).map(Number);if(c.startsWith('color('))for(let i=0;i<3;i++)m[i]*=255;const f=x=>{x/=255;return x<=.03928?x/12.92:Math.pow((x+.055)/1.055,2.4)};return[.2126*f(m[0])+.7152*f(m[1])+.0722*f(m[2]),m[3]===undefined?1:m[3]]};
  const bgOf=e=>{for(let n=e;n;n=n.parentElement){const c=getComputedStyle(n).backgroundColor;const m=c.match(/[\\d.]+/g);if(m&&(m[3]===undefined||+m[3]>.5))return c}return'rgb(0,0,0)'};
  const bad=[];for(const e of document.querySelectorAll('#fxin .qsd .qsbody *')){if(!e.childNodes.length||![...e.childNodes].some(n=>n.nodeType===3&&n.textContent.trim()))continue;if(e.closest('select'))continue;
    const r=e.getBoundingClientRect();if(!r.width)continue;const[fg,a]=L(getComputedStyle(e).color),[bg]=L(bgOf(e));const op=parseFloat(getComputedStyle(e.closest('.kn')||e).opacity);if(op<.9)continue;
    const fgm=a<1?fg*a+bg*(1-a):fg;const cr=(Math.max(fgm,bg)+.05)/(Math.min(fgm,bg)+.05);const big=parseFloat(getComputedStyle(e).fontSize)>=18.6;if(cr<(big?3:4.5))bad.push([e.textContent.trim().slice(0,20),+cr.toFixed(2)])}return bad})()"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R("UI.qsFold={};runCommand('inst.quasar.add');renderFx()")
    O = J("[...fxin.querySelectorAll('.qsd .qsbody>section')].map(s=>s.dataset.qsec||s.className)")
    ok(O and 'qsfate' in O[0] and O[1:7] == ['voice', 'gbin', 'grng', 'gdrn', 'gdsk', 'gmat'] and O[7] == 'hole' and O[-1] == 'glob', 'Fate first, the voice, the five generators, the hole, the global row last', O)
    lv = J("['bin','rng','drn','dsk','mat'].map(k=>{const s=fxin.querySelector('[data-qsec=\"g'+k+'\"] .qsk');return s&&s.firstElementChild&&s.firstElementChild.dataset.c})")
    ok(lv == ['fx:qs:bin', 'fx:qs:rng', 'fx:qs:drn', 'fx:qs:dsk', 'fx:qs:mat'], 'each generator starts with its level', lv)
    w0 = J("fxin.querySelector('.qswhat').textContent"); R("fxin.querySelector('[data-qsb=\"fate:Orbit\"]').click()"); w1 = J("fxin.querySelector('.qswhat').textContent")
    ok(w0.startswith('Merge:') and w1.startswith('Orbit:') and J("S.tracks[1].inst.fate") == 'Orbit', 'a Fate click sets it and the plain line says what it does', (w0[:30], w1[:30]))
    R("S.tracks[1].inst.fate='Event';S.tracks[1].inst.event='Jet';renderFx()")
    ok(J("fxin.querySelector('.qswhat').textContent").startswith('Jet:'), 'with Fate Event the line says what the chosen Event does')
    R("S.tracks[1].inst.fate='Merge';renderFx()")
    ok(not J("!!fxin.querySelector('select[data-qss=\"bnote\"]')") and not J("fxin.querySelector('[data-c=\"fx:qs:btime\"]').classList.contains('qsoff')"), 'Spiral sync Free: no note picker, Spiral time live')
    R("const s=fxin.querySelector('select[data-qss=\"bsync\"]');s.value='Note';s.dispatchEvent(new Event('change',{bubbles:true}))")
    ok(J("S.tracks[1].inst.bsync") == 'Note' and J("!!fxin.querySelector('select[data-qss=\"bnote\"]')") and J("fxin.querySelector('[data-c=\"fx:qs:btime\"]').classList.contains('qsoff')"), 'Spiral sync Note: the note picker shows and Spiral time dims')
    n0 = J("fxin.querySelectorAll('.qsd [data-c^=\"fx:qs:\"]').length")
    R("fxin.querySelector('[data-qsb=\"fold:hole\"]').click()")
    H = J("[...fxin.querySelectorAll('.qsd section[data-qsec^=\"h\"]')].filter(s=>s.dataset.qsec!=='hole').map(s=>[s.dataset.qsec.slice(1),s.classList.contains('qsf')])")
    want = J("BH4P.sec.map(s=>[s[0],BH4P.fold0.includes(s[0])])")
    ok(H == want and J("UI.qsFold.hole") is True, 'the hole opens to the Black Hole\'s sections, folded as the effect\'s are the first time', H)
    R("fxin.querySelector('[data-qsb=\"fold:hSpace\"]').click()")
    ok(J("!!fxin.querySelector('[data-c=\"fx:qs:loop\"]')") and J("UI.qsFold.hSpace") is True, 'a folded section (Space) opens on its own and the choice is kept')
    R("fxin.querySelector('[data-qsb=\"fold:hMass\"]').click()")
    ok(not J("!!fxin.querySelector('[data-c=\"fx:qs:mass\"]')") and J("UI.qsFold.hMass") is False, 'an open section (Mass) folds')
    T = J("[...fxin.querySelectorAll('.qsd .qsbody [data-c^=\"fx:qs:\"],.qsd .qsbody [data-qsb],.qsd .qsbody label.qssel')].map(e=>[e.dataset.c||e.dataset.qsb||e.querySelector('select').dataset.qss,e.title||''])")
    nod = [k for k, t in T if not t or re.search(r': drag up/down', t) or (len(t) < 22 and not k.startswith('fold'))]
    ok(len(T) > 60 and not nod, 'every knob, switch and choice has its plain tooltip (%d)' % len(T), nod[:8])
    ok('rings longer' in J("fxin.querySelector('[data-c=\"fx:qs:rspin\"]').title"), 'Hole spin says what it is and what you hear')
    R("fxin.querySelector('[data-qsb=\"real\"]').click()")
    ro = J("fxin.querySelector('.qsglob .qsro').textContent")
    ok(J("S.tracks[1].inst.real") == 1 and re.fullmatch(r'(raised \d+ octaves?|lowered \d+ octaves?|real pitch), ring: [0-9.]+ k?Hz', ro), 'Real scale turns on and the read-out says how many octaves it is raised', ro)
    G = J("[...fxin.querySelectorAll('.qsglob [data-c],.qsglob [data-qsb]')].map(e=>e.dataset.c||e.dataset.qsb)")
    ok(all(x in G for x in ['fx:qs:level', 'fx:qs:morph', 'fx:qs:msun', 'setb', 'ab', 'render', 'real']), 'the global row: Level, Morph, Solar masses, Set B, A/B, Render, Real scale', G)
    R(STUB + "NBE.on=true;NBE.ready=true")
    M = J("nbScene(true).scene.nodes.find(n=>n.id===String(S.tracks[1].id)).inst")
    ok(M and M.get('bcurve') == 0 and M.get('bsync') == 'Note' and M.get('real') == 1, 'Curve (new in the contract) and the panel\'s changes reach the engine message')
    shots = []
    for mode in ('dark', 'light'):
        c2 = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75); p2 = c2.new_page()
        p2.route('https://app.test/**', alsong(lambda rq: rq.fulfill(status=200, content_type='text/html', body=SRC) if rq.request.url.endswith('.html') else rq.fulfill(status=404, body='')))
        p2.add_init_script(INIT); p2.goto('https://app.test/index.html'); p2.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); p2.wait_for_timeout(3000)
        p2.evaluate("()=>{for(const i of['splash','liteNote']){const s=document.getElementById(i);if(s)s.remove()}}")
        p2.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
        R2 = lambda c: p2.evaluate("c=>AudioLab.run(c)", c)
        if mode == 'light': R2("(()=>{const l=(window.TM_HOOKS&&TM_HOOKS.list?TM_HOOKS.list():[]).find(x=>x.modes&&x.modes.includes('light'));if(l)tmApply(l.id)})()")
        R2("UI.qsFold={};runCommand('inst.quasar.add');S.tracks[1].inst.dspots=3;renderFx()"); p2.wait_for_timeout(1200)
        bad = p2.evaluate("()=>" + LUM)
        ok(not bad, 'AA text in the panel (%s)' % mode, bad[:6])
        for st in ('closed', 'open'):
            if st == 'open': R2("UI.qsFold={hole:true};renderFx()"); p2.wait_for_timeout(800)
            path = os.path.join(OUT, 'qs3_q2_%s_%s.png' % (mode, st)); p2.screenshot(path=path); shots.append(path)
            if st == 'open': R2("fxin.scrollLeft=fxin.scrollWidth"); p2.wait_for_timeout(400); path = os.path.join(OUT, 'qs3_q2_%s_end.png' % mode); p2.screenshot(path=path, clip={'x': 0, 'y': 640, 'width': 2194, 'height': 300}); shots.append(path)
            if mode == 'dark' and st == 'closed':
                print('layout', p2.evaluate("()=>JSON.stringify({fx:fxin.getBoundingClientRect().toJSON(),dev:document.querySelector('#fxin .qsd').getBoundingClientRect().toJSON(),secs:[...document.querySelectorAll('#fxin .qsd .qsbody>section')].map(s=>[s.dataset.qsec||'f',Math.round(s.getBoundingClientRect().left),Math.round(s.getBoundingClientRect().width),Math.round(s.getBoundingClientRect().height)]),sw:fxin.scrollWidth,cw:fxin.clientWidth})"))
        c2.close()
    ok(all(os.path.exists(x) for x in shots), 'screenshots at 2194x1139 at 1.75x, dark and Light, hole closed and open', shots)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
