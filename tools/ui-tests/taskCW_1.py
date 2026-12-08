#!/usr/bin/env python3
# for: task CW-1
"""Task CW-1 (polish round 18, newest part): task UPDQ's "Save and restart now?" question (v0.920) over the update window,
   at 2194x1139 at 1.75x, dark and Light. It had no page test.
   Pins: with a song that has unsaved changes, a restart asks one question; it sits above the update window, on a solid box
   (not see-through), with a dimmed backdrop; its three answers (Cancel, Restart without saving, Save and restart) show whole inside the
   box and the window; its text passes AA and is not cut off; Cancel leaves the update ready ('later') without restarting; no page errors.
   python3 tools/ui-tests/taskCW_1.py [index.html] [out dir]"""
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
INIT = "if(!sessionStorage.getItem('c1i')){sessionStorage.setItem('c1i','1');localStorage.setItem('audiolab-ui',JSON.stringify({order:['arr','fx','tr','map'],splash:false,lat3:1,glassChecked:1}))}"
LIGHT = "lfTmPick(TM_HOOKS.list().find(x=>x.modes.includes('light')).id,'light')"
GEO = """(()=>{const c=document.getElementById('cdlg'),s=c&&c.querySelector('.sheet'),u=document.getElementById('updDlg');if(!c||!s)return null;
 const P=x=>(x.match(/[\\d.]+/g)||[]).map(Number),sr=s.getBoundingClientRect(),cs=getComputedStyle(c),ss=getComputedStyle(s),bg=P(ss.backgroundColor);
 const bt=[...c.querySelectorAll('.cdb button')].filter(b=>b.offsetWidth).map(b=>{const r=b.getBoundingClientRect();return[b.textContent.trim(),
   r.left>=sr.left-1&&r.right<=sr.right+1&&r.top>=sr.top-1&&r.bottom<=sr.bottom+1&&r.right<=innerWidth&&r.bottom<=innerHeight,b.scrollWidth<=b.clientWidth+1]});
 return{top:c.classList.contains('updzTop'),shown:!c.hidden&&cs.display!=='none'&&sr.width>0,z:+cs.zIndex,uz:u?+getComputedStyle(u).zIndex:0,
   bgA:bg.length>3?bg[3]:1,op:+ss.opacity,dim:(P(cs.backgroundColor)[3]||0),bt,st:UPD_HOOKS.state().st}})()"""
with sync_playwright() as p:
    b = p.chromium.launch(args=["--use-angle=swiftshader", "--enable-unsafe-swiftshader"])
    pg = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75).new_page(); logs = []
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    pg.add_style_tag(content='#cdlg,#cdlg *,#updDlg,#updDlg *{transition:none!important;animation:none!important}')
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    for m in ('dark', 'light'):
        if m == 'light': R(LIGHT); pg.wait_for_timeout(700)
        R("(window.__cwRan=0,updOpen(),1)"); pg.wait_for_timeout(800)
        # a song with unsaved changes; the restart's run() only counts that it was called (no real restart)
        R("(PJ.list.forEach(p=>p.dirty=false),PJ.list.find(p=>p.id===PJ.cur).dirty=true,updzDirty=(o=>function(){const r=o.apply(this,arguments);return r.length?r:PJ.list.filter(p=>p.id===PJ.cur)})(updzDirty),1)")
        R("(updzRestart('page','9.999',async()=>{window.__cwRan++;return{ok:false}}),1)"); pg.wait_for_timeout(900)
        g = R(GEO)
        ok(g and g['shown'] and g['top'], m + ': the question shows, marked above the update window', g)
        ok(g and g['z'] > g['uz'], m + ': it sits above the update window (z-index)', g and [g['z'], g['uz']])
        ok(g and g['bgA'] >= .99 and g['op'] >= .99, m + ': its box is solid, not see-through', g and [g['bgA'], g['op']])
        ok(g and g['dim'] > .3, m + ': the backdrop is dimmed', g and g['dim'])
        names = [x[0] for x in (g['bt'] if g else [])]
        ok(len(names) == 3 and any('without' in n.lower() for n in names), m + ': three answers incl. Restart without saving', names)
        ok(g and all(x[1] and x[2] for x in g['bt']), m + ': every answer whole, inside the box and the window', g and g['bt'])
        bad = pg.evaluate(CON, '#cdlg .sheet')
        ok(not bad, m + ': the question text passes AA, nothing cut off', bad[:4])
        pg.screenshot(path=os.path.join(OUT, 'cw1_%s.png' % m), timeout=240000, animations='disabled', scale='css')
        R("(()=>{const bs=[...document.querySelectorAll('#cdlg .cdb button')].filter(b=>b.offsetWidth);const c=bs.find(b=>/^cancel$/i.test(b.textContent.trim()));(c||bs[0]).click();return 1})()")
        pg.wait_for_timeout(500)
        st = R("[UPD_HOOKS.state().st,window.__cwRan]")
        ok(st[0] == 'later' and st[1] == 0, m + ': Cancel keeps the update ready, no restart', st)
        R("(updClose(),UPDZ.st='',1)"); pg.wait_for_timeout(300)
    ok(not logs, 'no page errors', logs[:3])
    b.close()
print('%d failed' % len(FAIL) if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
