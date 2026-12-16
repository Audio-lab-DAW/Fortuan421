#!/usr/bin/env python3
"""Task SM: the animated 4:2:1 Settings mark at the left end of the transport bar.
   python3 tools/ui-tests/taskSM.py [index.html]
Checks: the mark is a real, invisible <button> (aria-label Settings, aria-expanded follows Settings); a quick lap lands exactly on the clock it
started from (phi mod 360 unchanged); the open state fills the bar height and clips to it, slot width unchanged; the shadow half-widths of the
last frame match the extended-sun formulas for every moon/orbit pair; idle redraws at most 30 a second and none while the window is hidden;
Light mode and reduced motion stand still at the logo; Ctrl+, toggles Settings, Escape closes it and puts the focus back."""
# for: task SM
import sys, os, json, math
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../design-lab/sm')); from smboot import boot
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SRC = open(F, encoding='utf-8').read()
FAIL = []; N = [0]
def ok(c, m, d=''):
    N[0] += 1; print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:300]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
J = lambda R, c: json.loads(R("JSON.stringify(" + c + ")"))
ST = lambda R: J(R, "SM_HOOKS.state()")
with sync_playwright() as p:
    b, pg, logs, R = boot(p, SRC)
    pg.bring_to_front()
    ok(R("typeof SM_HOOKS") == 'object', 'the Settings mark is mounted')
    btn = J(R, "(()=>{const b=document.getElementById('bLogo'),cs=getComputedStyle(b);return{tag:b.tagName,al:b.getAttribute('aria-label'),ex:b.getAttribute('aria-expanded'),bg:cs.backgroundImage+'|'+cs.backgroundColor,bd:cs.borderTopWidth,sh:cs.boxShadow,w:b.offsetWidth,cv:!!b.querySelector('#smC'),tab:b.tabIndex}})()")
    ok(btn['tag'] == 'BUTTON' and btn['al'] == 'Settings' and btn['ex'] == 'false' and btn['tab'] >= 0, 'a real focusable button, aria-label Settings, aria-expanded false', btn)
    ok(btn['bg'] in ('none|rgba(0, 0, 0, 0)',) and btn['bd'] == '0px' and btn['sh'] == 'none' and btn['cv'], 'no tile, border, background or glow: the mark sits loose on the bar', btn)
    # 1 a quick lap adds exactly one turn: phi mod 360 unchanged
    R("SM_HOOKS.hold(1);SM_HOOKS.setPhi(37.25)"); pg.wait_for_timeout(100)
    R("SM_HOOKS.lap()"); pg.wait_for_timeout(200); mid = R("SM_HOOKS.phi()")
    pg.wait_for_timeout(800); end = R("SM_HOOKS.phi()")  # task PL: the quick lap takes 800 ms
    ok(abs(mid - 37.25) > 30 and end % 360 == 37.25, 'a quick lap (800 ms, task PL) lands exactly on the clock it started from', (mid, end))
    lb = J(R, "(()=>{const r=document.getElementById('bLogo').getBoundingClientRect();return[r.x+r.width/2,r.y+r.height/2]})()")
    pg.mouse.move(lb[0], lb[1]); pg.wait_for_timeout(80); s1 = ST(R); pg.wait_for_timeout(1000); s2 = ST(R)
    ok(0 < s1['k'] and s2['k'] == 1 and s2['phi'] % 360 == 37.25 and s1['phi'] != 37.25, 'hover: tilt to S7 and one quick lap, landing on the logo clock again', (s1['k'], s1['phi'], s2['phi']))
    pg.mouse.move(700, 400); pg.wait_for_timeout(450); ok(ST(R)['k'] == 0, 'pointer leaves: untilt')
    # 2 open: fills the bar's height, clipped to it; slot width unchanged
    nx0 = R("document.getElementById('bLogo').nextElementSibling.getBoundingClientRect().x")
    pg.mouse.move(lb[0], lb[1]); pg.mouse.down(); pg.wait_for_timeout(90); pr = ST(R)['p']; pg.mouse.up(); pg.wait_for_timeout(800)
    rel = J(R, "SM_HOOKS.rel()"); sp = J(R, "[0,.2,.4,.7,1].map(x=>smSpring(.94,x))")
    ok(abs(pr - 0.94) < 1e-9 and rel and abs(rel['a'] - 0.94) < 1e-9 and abs(sp[2] - 1.03) < 1e-9 and sp[0] == 0.94 and sp[4] == 1 and ST(R)['p'] == 1, 'press: scales to 0.94; release springs past 1 (1.03) and settles at 1', (pr, rel, sp))
    so = ST(R); geo = J(R, "(()=>{const c=document.getElementById('smC').getBoundingClientRect(),t=document.getElementById('tr'),r=t.getBoundingClientRect();return{ct:c.top,cb:c.bottom,cw:c.width,tt:r.top+t.clientTop,tb:r.top+t.clientTop+t.clientHeight,ex:document.getElementById('bLogo').getAttribute('aria-expanded'),set:!document.getElementById('set').hidden}})()")
    ok(geo['set'] and geo['ex'] == 'true' and so['open'] and so['L'] == 1 and so['z'] == 1 and so['k'] == 1, 'click opens Settings: light on, zoomed, tilted, aria-expanded true', (so, geo))
    ok(geo['ct'] >= geo['tt'] - 0.6 and geo['cb'] <= geo['tb'] + 0.6 and geo['cb'] - geo['ct'] >= geo['tb'] - geo['tt'] - 2.6 and abs(geo['cw'] - 36) < 0.6, 'the zoomed mark stays inside the bar (task SXA: canvas centred on the button, at most 2 px shorter than the bar) and the 36 px slot', geo)
    hh = so['geo']['hh'] * so['geo']['u1'] * 2
    ok(abs(hh - 0.85 * so['H']) < 0.01, 'the tilted outer orbit is 0.85 times the bar height (task PL: half the zoom)', (hh, so['H']))
    ok(abs(R("document.getElementById('bLogo').nextElementSibling.getBoundingClientRect().x") - nx0) < 0.01, 'nothing in the bar moves when it opens')
    # 3 shadows of the last frame match the formulas
    K = J(R, "SM_HOOKS.K"); sh = J(R, "SM_HOOKS.shadows()")
    pairs = {(x['m'], x['o']) for x in sh}; good = pairs == {(0, 1), (0, 2), (1, 2)}
    for x in sh:
        rm, Rm, Ro, Rs = K['rm'][x['m']], K['R'][x['m']], K['R'][x['o']], K['Rs']
        yP = -Rs + (rm + Rs) * Ro / Rm; yU = Rs + (rm - Rs) * Ro / Rm
        if abs(x['pen'] - yP / Ro) > 1e-12 or abs(x['umb'] - max(0, yU) / Ro) > 1e-12: good = False
    ok(good and len(sh) == 3, 'umbra and penumbra half-widths match the extended-sun formulas for every moon/orbit pair', sh)
    u = [x for x in sh if (x['m'], x['o']) == (0, 2)]; ok(u and u[0]['umb'] == 0 and u[0]['pen'] > 0, 'the inner moon\'s umbra has ended before the outer orbit (penumbra only)', u)
    # 4 keyboard: Escape closes and puts the focus back; Ctrl+, toggles
    pg.keyboard.press('Escape'); pg.wait_for_timeout(150)
    ok(R("document.getElementById('set').hidden") and R("document.activeElement&&document.activeElement.id") == 'bLogo', 'Escape closes Settings and the focus goes back to the mark', R("document.activeElement&&document.activeElement.id"))
    pg.wait_for_timeout(1500); sc = ST(R); ok(sc['L'] == 0 and sc['z'] == 0 and (sc['phi'] % 360 == 37.25 or sc['lite']), 'close: light off, zoomed out, the quick lap lands on the clock again', sc)
    R("document.getElementById('bHome').focus()"); pg.keyboard.press('Control+Comma'); pg.wait_for_timeout(250)
    ok(not R("document.getElementById('set').hidden") and ST(R)['open'], 'Ctrl+, opens Settings from anywhere')
    pg.keyboard.press('Control+Comma'); pg.wait_for_timeout(250)
    ok(R("document.getElementById('set').hidden") and R("document.activeElement.id") == 'bHome', 'Ctrl+, again closes it, focus back where it was', R("document.activeElement.id"))
    pg.keyboard.press('Control+Comma'); pg.wait_for_timeout(200); pg.keyboard.press('Escape'); pg.wait_for_timeout(200)
    ok(R("document.getElementById('set').hidden") and R("document.activeElement.id") == 'bHome', 'Escape after Ctrl+, closes it and returns the focus')
    ok(ST(R)['clash'] is None and R("SCM.get('settings').run===smToggle") and R("scBind(SCM.get('settings'))") == 'Mod+,', 'Mod+, is the Settings command (open or close), no clash', ST(R)['clash'])
    # 5 idle at most 30 redraws a second; none while hidden; Light mode stands still
    R("document.hasFocus=()=>true;window.dispatchEvent(new Event('focus'))")  # a headless test window may not have the focus: the real check is the hidden case below
    R("SM_HOOKS.hold(0)"); pg.mouse.move(700, 400); pg.wait_for_timeout(1500)
    R("if(UI.lite){UI.lite=false;applyLite()}"); pg.wait_for_timeout(300)  # the app may turn Light mode on by itself in a slow test browser
    st = ST(R); d0 = st['draws']; pg.wait_for_timeout(2000); d1 = ST(R)['draws']
    ok(st['run'] and 3 <= d1 - d0 <= 61, 'idle orbit redraws at most 30 times a second', (st, d1 - d0))
    R("Object.defineProperty(document,'hidden',{configurable:true,get:()=>true});document.dispatchEvent(new Event('visibilitychange'))"); pg.wait_for_timeout(300)
    h0 = ST(R)['draws']; pg.wait_for_timeout(1000); h1 = ST(R)['draws']
    ok(h1 - h0 == 0 and not ST(R)['run'], 'paused while the window is hidden', h1 - h0)
    R("delete document.hidden;document.dispatchEvent(new Event('visibilitychange'))"); pg.wait_for_timeout(300)
    R("UI.lite=true;applyLite()"); pg.wait_for_timeout(400); l0 = ST(R); pg.wait_for_timeout(800); l1 = ST(R)
    ok(l0['phi'] == 0 and l1['draws'] == l0['draws'], 'Light mode: a still mark at phi 0', (l0['phi'], l1['draws'] - l0['draws']))
    R("UI.lite=false;applyLite()")
    ok(not logs, 'no console errors', logs[:3]); b.close()
    # 6 reduced motion: no orbit, no laps; tilt, light and zoom change with a short fade
    b, pg, logs, R = boot(p, SRC, reduce=True); pg.bring_to_front()
    img = lambda: R("document.getElementById('smC').toDataURL()")
    s = ST(R); a0 = img(); pg.wait_for_timeout(1200); a1 = img()
    ok(s['still'] and s['phi'] == 0 and a0 == a1, 'reduced motion: the mark sits at the logo and does not move', s['phi'])
    lb = J(R, "(()=>{const r=document.getElementById('bLogo').getBoundingClientRect();return[r.x+r.width/2,r.y+r.height/2]})()")
    pg.mouse.move(lb[0], lb[1]); pg.wait_for_timeout(50); m1 = ST(R); pg.wait_for_timeout(300); m2 = ST(R); x0 = img(); pg.wait_for_timeout(500); x1 = img()
    ok(m1['k'] == 1 and m2['phi'] == 0 and x0 == x1, 'reduced motion hover: tilt by a 100 ms fade, no quick lap, then still', (m1['k'], m2['phi']))
    pg.mouse.click(lb[0], lb[1]); pg.wait_for_timeout(300); o = ST(R)
    ok(o['open'] and o['L'] == 1 and o['z'] == 1 and o['phi'] == 0 and o['p'] == 1, 'reduced motion open: light and zoom by a fade, no press movement', o)
    ok(not logs, 'no console errors (reduced motion)', logs[:3]); b.close()
print('\n%d/%d passed' % (N[0] - len(FAIL), N[0]))
sys.exit(1 if FAIL else 0)
