# for: task PWB
"""task PWB headless test: in the preset wheel the mouse only browses, only the keyboard Up/Down loads.
Run: python3 tools/edits/pwb/pwb_test.py [index.html]   (needs `pip install playwright`, Chrome at /usr/bin/google-chrome)"""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../remake'))
import alab
from playwright.sync_api import sync_playwright
_launch = None
class AL(alab.AudioLab):
    def start(self):
        orig = sync_playwright
        def sp():
            ctx = orig()
            class W:
                def start(s):
                    p = ctx.start(); l = p.chromium.launch
                    p.chromium.launch = lambda **k: l(executable_path=os.environ.get('AL_CHROME', '/usr/bin/google-chrome'), **k)
                    return p
            return W()
        alab.sync_playwright = sp
        return super().start()

al = AL(sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '../../../index.html')).start()
pg = al.page
fails = []
def ok(c, m):
    print(('PASS ' if c else 'FAIL ') + m)
    if not c: fails.append(m)

CASES = [('Kick & Bass', 'select[data-x="pre"]'), ('Bass', 'select[data-s="ipre"]'), ('Lead', 'select[data-s="ipre"]'), ('Snare', 'select[data-s="ipre"]')]
def setup(name):
    h = pg.evaluate("""n=>{const e=[...document.querySelectorAll('*')].filter(e=>e.offsetParent&&!e.children.length&&e.textContent.trim()===n);const b=e.find(x=>{const r=x.getBoundingClientRect();return r.x<215&&r.y>60});if(!b)return null;b.scrollIntoView({block:'center'});const r=b.getBoundingClientRect();return [r.x+r.width/2,r.y+r.height/2]}""", name)
    if h: pg.mouse.click(*h); pg.wait_for_timeout(300)
    if not pg.evaluate("()=>[...document.querySelectorAll('.dev')].some(d=>d.offsetParent&&d.getBoundingClientRect().height>40)"):
        b = pg.evaluate("""()=>{const b=[...document.querySelectorAll('button,div')].find(e=>e.offsetParent&&e.textContent.trim().startsWith('Devices')&&e.children.length<4&&e.getBoundingClientRect().width<160);if(!b)return null;const r=b.getBoundingClientRect();return [r.x+r.width/2,r.y+r.height/2]}""")
        if b: pg.mouse.click(*b); pg.wait_for_timeout(600)
    return h

def val(q): return pg.evaluate("q=>{const s=[...document.querySelectorAll(q)].find(s=>s.offsetParent&&s.options.length>3);return s?s.value:null}", q)
def openw(q):
    pg.evaluate("q=>{const s=[...document.querySelectorAll(q)].find(s=>s.offsetParent&&s.options.length>3);s.scrollIntoView({block:'center'})}", q)
    box = pg.evaluate("q=>{const s=[...document.querySelectorAll(q)].find(s=>s.offsetParent&&s.options.length>3);const r=s.getBoundingClientRect();return [r.x+r.width/2,r.y+r.height/2]}", q)
    pg.mouse.move(*box); pg.mouse.down(); pg.mouse.up(); pg.wait_for_timeout(150)
    return pg.evaluate("()=>!!document.getElementById('dsmenu')")
def center(sel):
    r = pg.evaluate("s=>{const e=document.querySelector(s);const r=e.getBoundingClientRect();return [r.x+r.width/2,r.y+r.height/2]}", sel); return r
def hl(): return pg.evaluate("()=>{const e=document.querySelector('#dsmenu .dsmV .dsmw.mid');return e&&e.textContent}")
def grp(): return pg.evaluate("()=>{const e=document.querySelector('#dsmenu .dsmH .dsmw.mid');return e&&e.textContent}")

al.run("typeof openDemoFractals==='function'?openDemoFractals():0"); pg.wait_for_timeout(2500)
for kind, (name, q) in enumerate(CASES):
    print('--', name, q); setup(name); pg.wait_for_timeout(500)
    v0 = val(q)
    if v0 is None: pg.screenshot(path=f'/tmp/pwbfail_{kind}.png'); ok(False, f'{q}: no visible preset box'); continue
    ok(openw(q), f'{q}: wheel opens')
    h0 = hl()
    ok(pg.evaluate("()=>!!document.querySelector('#dsmenu .dsmV .dsmw.mid.on')"), f'{q}: playing preset marked with a dot on open')
    x, y = center('#dsmenu .dsmV')
    pg.mouse.move(x, y)
    for _ in range(3): pg.mouse.wheel(0, 40); pg.wait_for_timeout(60)
    pg.wait_for_timeout(200)
    ok((hl() != h0 or pg.evaluate("()=>document.querySelectorAll('#dsmenu .dsmV .dsmw').length<2")) and val(q) == v0, f'{q}: mouse wheel moves highlight ({h0} -> {hl()}), preset unchanged')
    pg.mouse.click(*center('#dsmenu .dsmd')); pg.wait_for_timeout(200)
    ok(val(q) == v0, f'{q}: ▼ button browses only')
    g0 = grp()
    if pg.evaluate("()=>!document.getElementById('dsmenu').classList.contains('one')"):
        pg.mouse.click(*center('#dsmenu .dsmrow .dsma[data-a="right"]')); pg.wait_for_timeout(200)
        ok(grp() != g0 and val(q) == v0, f'{q}: group arrow ({g0} -> {grp()}) browses only')
        pg.keyboard.press('Shift'); pg.mouse.move(x, y); pg.keyboard.down('Shift'); pg.mouse.wheel(0, 40); pg.keyboard.up('Shift'); pg.wait_for_timeout(200)
        ok(val(q) == v0, f'{q}: Shift+wheel group change browses only')
    pg.keyboard.press('ArrowDown'); pg.wait_for_timeout(250)
    v1 = val(q)
    ok(v1 != v0, f'{q}: ArrowDown loads live ({v0} -> {v1})')
    pg.keyboard.press('ArrowRight'); pg.wait_for_timeout(250)
    ok(val(q) == v1, f'{q}: ArrowRight changes group without loading')
    pg.keyboard.press('ArrowUp'); pg.wait_for_timeout(250)
    v2 = val(q); ok(v2 != v1, f'{q}: ArrowUp loads live ({v1} -> {v2})')
    pg.mouse.move(x, y); pg.mouse.wheel(0, 40); pg.wait_for_timeout(200)
    pg.mouse.click(5, 5); pg.wait_for_timeout(250)
    ok(not pg.evaluate("()=>!!document.getElementById('dsmenu')") and val(q) == v2, f'{q}: click outside after browsing keeps the playing preset')
    openw(q); pg.keyboard.press('ArrowDown'); pg.keyboard.press('ArrowDown'); pg.mouse.move(x, y); pg.mouse.wheel(0, 40); pg.mouse.click(5, 5); pg.wait_for_timeout(250)
    v3 = val(q); ok(v3 != v2, f'{q}: quick keys then close: last key load still lands ({v2} -> {v3})')
    openw(q); pg.mouse.click(*center('#dsmenu .dsmV .dsmw[data-rel="1"]')); pg.wait_for_timeout(250)
    v4 = val(q); ok(v4 != v3 and pg.evaluate("()=>!!document.getElementById('dsmenu')"), f'{q}: click on a row loads it, wheel stays open ({v3} -> {v4})')
    pg.mouse.click(*center('#dsmenu .dsmV .dsmw.mid')); pg.wait_for_timeout(250)
    ok(not pg.evaluate("()=>!!document.getElementById('dsmenu')") and val(q) == v4, f'{q}: click on the middle row keeps it and closes')
    openw(q); pg.keyboard.press('ArrowDown'); pg.wait_for_timeout(200); pg.keyboard.press('Escape'); pg.wait_for_timeout(250)
    ok(val(q) == v4, f'{q}: Esc puts the old preset back')
    pg.screenshot(path=f'/tmp/pwb_{kind}.png')
ok(not al.errors, 'no page errors ' + str(al.errors[-1:] if al.errors else ''))
al.stop()
print('FAILED' if fails else 'ALL PASS', len(fails))
sys.exit(1 if fails else 0)
