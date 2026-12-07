#!/usr/bin/env python3
# for: task UP
"""Task UP7 (lane U, polish pass area 7): About, the start screen, the update window, notifications, dialogs, menus and the command
   palette at 2194x1139 at 1.75x, dark and Light.
   Pins: no enabled text under AA or cut off in About, the start screen, the update window, notifications, the Ask dialogs, the Quick actions
   and track menus; the start screen's recent row shows the whole project name; its "4 : 2 : 1" is amber on a light-ink header and dark
   orange on a dark-ink one; no command name in the palette is cut; no page errors.
   python3 tools/ui-tests/taskUP_7.py [index.html] [out dir]"""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(H, '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
CON = open(os.path.join(H, '../feature-lab/up/up_contrast.js'), encoding='utf-8').read().split('*/', 1)[1]
FAIL = []
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:400]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
# for: task API-UP15b (7 Dec): the start-up glass check (fps < 45 on a slow runner) switches to light glass and shows a notice mid-test: mark it done
# for: task API-UP15c (7 Dec): the app reads saved UI only when it has a 4-entry 'order', so glassChecked needs it (default order)
INIT = "if(!sessionStorage.getItem('c1i')){sessionStorage.setItem('c1i','1');localStorage.setItem('audiolab-ui',JSON.stringify({order:['arr','fx','tr','map'],splash:false,lat3:1,glassChecked:1}))}"
LIGHT = "lfTmPick(TM_HOOKS.list().find(x=>x.modes.includes('light')).id,'light')"
DIS = "[...document.querySelectorAll('#ctxm button:disabled, #ctxm [aria-disabled=true]')].map(b=>[...b.querySelectorAll('*')].concat(b)).flat().map(e=>[...e.childNodes].filter(n=>n.nodeType===3&&n.textContent.trim()).map(n=>n.textContent.trim()).join(' ').slice(0,28)).filter(Boolean)"
STATES = [
    ('About', "showAbout()", '#splash', 1500, "document.getElementById('splash')&&document.getElementById('splash').remove()"),
    ('start screen', "wsOpen()", '#wsS', 1200, "wsClose&&wsClose()"),
    ('update window', "updOpen()", '#updDlg', 1200, "updClose()"),
    ('notifications', "(notify({text:'Saved Project 1',kind:'done'}),notify({text:'Disk almost full: 2 GB left.',kind:'warn'}),notify({text:'The audio device stopped.',kind:'error'}),1)", '#ovNt', 600, "1"),
    ('rename dialog', "(askText('Rename track','Bass line'),1)", '#dlg', 400, "dlgClose(null)"),
    ('choice dialog', "(askChoice('Delete 3 clips?','They can be brought back with Undo.',[{label:'Cancel'},{label:'Delete',cls:'danger'}]),1)", '#cdlg', 400, "document.getElementById('cdlg').querySelector('[data-i]').click()"),
    ('Quick actions menu', "(document.getElementById('bLogo').dispatchEvent(new MouseEvent('contextmenu',{bubbles:true,clientX:20,clientY:20})),1)", '#ctxm', 1500, "closeMenu()"),
    ('track menu', "(trackMenu(400,300,S.tracks[0],0),1)", '#ctxm', 500, "closeMenu()"),
]
with sync_playwright() as p:
    b = p.chromium.launch(args=["--use-angle=swiftshader", "--enable-unsafe-swiftshader"])
    pg = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75).new_page(); logs = []
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    # for: task API-67: the menu's fades (open, item colour) outlast the waits on a slow runner (ratio 1.00 / 3.45 mid-fade); the test reads final colours
    pg.add_style_tag(content='#ctxm,#ctxm *{transition:none!important;animation:none!important}')
    ok(R("!!document.getElementById('upCss7')"), 'the UP7 block is in')
    for m in ('dark', 'light'):
        if m == 'light': R(LIGHT); pg.wait_for_timeout(700)
        for name, op, sel, w, close in STATES:
            R(op); pg.wait_for_timeout(w)
            # for: task API-UP7b: menus fade in; on a slow runner 1.5 s is not always enough (ratio 1.00 = still transparent)
            if sel == '#ctxm':
                try: pg.wait_for_function("()=>{let e=document.querySelector('#ctxm *')||document.querySelector('#ctxm');for(;e;e=e.parentElement)if(+getComputedStyle(e).opacity<.99)return false;return true}", timeout=8000)
                except Exception: pass
                # for: task API-UP7c: a focused or hovered item fades its text to white; read it after its transition ends
                try: pg.wait_for_function("()=>{const m=document.getElementById('ctxm');return !m||!document.getAnimations().some(a=>a.playState==='running'&&a.effect&&a.effect.target&&m.contains(a.effect.target))}", timeout=5000)
                except Exception: pass
            dis = R(DIS) if sel == '#ctxm' else []
            bad = [x for x in pg.evaluate(CON, sel) if x[0] not in dis]
            # the start screen's logo sits on the header's drawing (a canvas the finder cannot see); its ink is checked below
            if name == 'start screen': bad = [x for x in bad if x[1] not in ('ovLgT', 'ovLgP')]
            ok(not bad, '%s: %s: text AA, not cut off' % (m, name), bad[:4])
            if name == 'start screen':
                c = R("[...document.querySelectorAll('#wsS .wsN b')].map(e=>[e.textContent,e.scrollWidth-e.clientWidth])")
                ok(c and all(d <= 1 for _, d in c), m + ': recent rows show the whole name', c)
                pg.screenshot(path=os.path.join(OUT, 'up7_%s_start.png' % m), timeout=120000)
            try: R(close)
            except Exception: pass
            pg.wait_for_timeout(250)
        R("(ovPalOpen(),1)"); pg.wait_for_timeout(500)
        cut = R("[...OV_K1.el.querySelectorAll('.ovr .ovl')].filter(e=>e.scrollWidth>e.clientWidth+1).map(e=>e.textContent)")
        n = R("OV_K1.el.querySelectorAll('.ovr .ovl').length")
        ok(n > 50 and not cut, m + ': command palette: no command name cut (%d commands)' % n, cut[:4])
        R("ovPalClose()")
    # for: task API-UP7c: the ink's colour change can still be fading when read; read it 450 ms after up7WsInk
    # the start screen's "4 : 2 : 1" follows its header's ink (the drawing), not the theme
    r = R("(async()=>{const o={};for(let i=0;i<40&&Object.keys(o).length<2;i++){wsOpen();await new Promise(r=>setTimeout(r,420));up7WsInk();await new Promise(r=>setTimeout(r,450));const el=document.getElementById('wsS'),ink=getComputedStyle(el).getPropertyValue('--wsink').trim(),dk=el.classList.contains('up7dk'),c=getComputedStyle(el.querySelector('.wsLogo .ovLgP')).color;o[dk?'dark':'light']=[WS.kind,ink,c];WS.on=false}try{wsClose()}catch(e){}return o})()")
    ok(r.get('light', [0, 0, ''])[2] == 'rgb(255, 181, 71)', 'light-ink header: amber 4 : 2 : 1', r)
    ok('dark' not in r or r['dark'][2] == 'rgb(154, 72, 0)', 'dark-ink header: dark orange 4 : 2 : 1', r)
    ok(not logs, 'no page errors', logs[:3])
    b.close()
print('%d failed' % len(FAIL) if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
