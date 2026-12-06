#!/usr/bin/env python3
# for: task BH4
"""Task BH4 P2: Black Hole's panel. At 2194x1139 points (1.75x): every contract id has exactly one control in the panel, in its
   named section; the sections fold and open by their name and the folds are kept after the panel is drawn again; every
   control has a plain tooltip; a note picker shows only when its Sync is not Free and Grid only when Trigger uses the grid;
   a switch changed in the panel reaches the engine message (stand-in 421Thalamus); nothing sticks out of the device; the
   device fits the window with the first-time folds; no console errors.
   python3 tools/ui-tests/taskBH4_2.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.BHC=[];const BHAPI={live(){},cmd(c,o){BHC.push([c,o]);return Promise.resolve({ok:true})},monitor(){return Promise.resolve({ok:true})},
  on(f){return()=>{}},project(scene,bufs){BHC.push(['project',scene]);return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=BHAPI;"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync, dsf=1.75)
    pg.set_viewport_size({'width': 2194, 'height': 1139})
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': [], 'fx': [{'type': 'bhole'}]}]})
    pg.wait_for_timeout(600)
    R("delete UI.bhFold;selT=S.tracks[0].id;renderFx()"); pg.wait_for_timeout(400)
    R("document.querySelector('#fxin .bhdev').scrollIntoView({inline:'end'})"); pg.wait_for_timeout(200)
    ok(J("!!document.querySelector('#fxin .bhdev .bhsecs')"), 'the Black Hole panel is laid out in sections')
    names = J("[...document.querySelectorAll('#fxin .bhdev .bhs')].map(s=>s.dataset.s)")
    want = ['Black Hole', 'Mass', 'Horizon', 'Freeze', 'Redshift', 'Tidal', 'Spin', 'Disk', 'Photon ring', 'Hawking', 'Orbit', 'Space']
    ok(names == want, 'the global row, then the contract sections in order', names)
    ids = J("Object.keys(BH4.p).concat(Object.keys(BH4.init).filter(k=>k!=='b'),['setb','ab'])")
    cnt = J("(()=>{const o={};for(const e of document.querySelectorAll('#fxin .bhdev .bhsecs [data-bk]'))o[e.dataset.bk]=(o[e.dataset.bk]||0)+1;return o})()")
    bad = [k for k in ids if cnt.get(k) != 1]
    ok(not bad and len(ids) >= 70, 'every contract id has exactly one control in the panel (%d)' % len(ids), bad[:8])
    sec = J("(()=>{const o={};for(const e of document.querySelectorAll('#fxin .bhdev .bhsecs [data-bk]'))o[e.dataset.bk]=e.closest('.bhs').dataset.s;return o})()")
    ok(sec.get('mass') == 'Mass' and sec.get('trig') == 'Horizon' and sec.get('shift') == 'Redshift' and sec.get('tear') == 'Tidal' and sec.get('hawk') == 'Hawking' and sec.get('morph') == 'Black Hole' and sec.get('place') == 'Space',
       'controls sit in their contract section', {k: sec.get(k) for k in ('mass', 'trig', 'shift', 'tear', 'hawk', 'morph', 'place')})
    notip = J("[...document.querySelectorAll('#fxin .bhdev .bhsecs [data-bk]')].filter(e=>!(e.title||'').length||(e.title||'').length<24).map(e=>e.dataset.bk)")
    ok(not notip, 'every control has a plain tooltip', notip[:6])
    ok('pitch of the dying tail sinks' in J("document.querySelector('#fxin .bhdev [data-bk=shift]').title"), 'Redshift says what it does in sound terms')
    folded = J("[...document.querySelectorAll('#fxin .bhdev .bhs.bhf')].map(s=>s.dataset.s)")
    ok(folded == ['Disk', 'Photon ring', 'Hawking', 'Orbit', 'Space'], 'the first time, the last five sections are folded', folded)
    box = J("(()=>{const D=document.querySelector('#fxin .bhdev'),r=D.getBoundingClientRect();let out=[];for(const e of D.querySelectorAll('.bhsecs [data-bk]')){const q=e.getBoundingClientRect();if(q.width&&(q.bottom>r.bottom+.5||q.right>r.right+.5))out.push(e.dataset.bk)}return {w:r.width,out}})()")
    ok(box['w'] <= 2150 and not box['out'], 'the device fits 2194 points and nothing sticks out of it', box)
    # fold and open by the name; kept after a redraw
    R("document.querySelector('#fxin .bhdev .bhs[data-s=Space]>.bhh').click()"); pg.wait_for_timeout(100)
    R("document.querySelector('#fxin .bhdev .bhs[data-s=Mass]>.bhh').click()"); pg.wait_for_timeout(100)
    R("renderFx()"); pg.wait_for_timeout(300)
    st = J("[!!document.querySelector('#fxin .bhdev .bhs[data-s=Space]:not(.bhf)'),!!document.querySelector('#fxin .bhdev .bhs[data-s=Mass].bhf'),UI.bhFold.Space,UI.bhFold.Mass]")
    ok(st == [True, True, False, True], 'a click on the name opens or folds a section, kept after the panel is drawn again', st)
    vis = J("(()=>{const D=document.querySelector('#fxin .bhdev'),r=D.getBoundingClientRect(),out=[];for(const e of D.querySelectorAll('.bhs[data-s=Space] [data-bk]')){const q=e.getBoundingClientRect();if(q.width&&q.bottom>r.bottom+.5)out.push(e.dataset.bk)}return out})()")
    ok(not vis, 'Space opened: its ten knobs and switches fit the height', vis)
    # sync and grid pickers
    hid = lambda k: J("document.querySelector('#fxin .bhdev [data-bk=%s]').hidden" % k)
    ok(hid('hnote') and hid('gnote') and J("document.querySelector('#fxin .bhdev [data-bk=hor]').classList.contains('bhoff')") is False, 'Free: no note picker; Onsets: no grid picker')
    R(STUB + "NBE.on=true;NBE.ready=true")
    R("(()=>{const s=document.querySelector('#fxin .bhdev select[data-x=hsync]');s.value='Note';s.dispatchEvent(new Event('change',{bubbles:true}));const t=document.querySelector('#fxin .bhdev select[data-x=trig]');t.value='Grid';t.dispatchEvent(new Event('change',{bubbles:true}))})()")
    pg.wait_for_timeout(300)
    ok(not hid('hnote') and not hid('gnote'), 'Sync on Note shows the note picker; Trigger on Grid shows Grid')
    box = J("(()=>{const D=document.querySelector('#fxin .bhdev'),r=D.getBoundingClientRect(),out=[];for(const e of D.querySelectorAll('.bhsecs [data-bk]')){const q=e.getBoundingClientRect();if(q.width&&q.bottom>r.bottom+.5)out.push(e.dataset.bk)}return out})()")
    ok(not box, 'with every Horizon picker shown, nothing sticks out at the bottom', box)
    M = J("nbFx(S.tracks[0].fx).find(x=>x.type==='bhole').p")
    ok(M.get('hsync') == 'Note' and M.get('trig') == 'Grid', 'switches changed in the panel reach the engine message', (M.get('hsync'), M.get('trig')))
    pg.screenshot(path=os.path.join(OUT, 'taskBH4_2.png'))
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
