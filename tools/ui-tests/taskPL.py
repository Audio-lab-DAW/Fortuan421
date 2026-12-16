#!/usr/bin/env python3
"""Task PL: planet animation changes (the user, 4 Dec 2026).
   python3 tools/ui-tests/taskPL.py [index.html]
Checks: the Settings mark's timings (hover tilt 250 ms, quick lap 800 ms, light on 400 ms ease-in-out, zoom in 450 ms, light off 300 ms, zoom out 350 ms, zoom 0.85 of
the bar height) with reduced motion off, and no movement with reduced motion on; the eclipse maths (the shared helper against an independent Python version), an
eclipse case in the Settings mark, the splash and About (the inner moon between the sun and the middle moon darkens the middle moon's facing side by the computed
fraction, measured in pixels too); About's tilt 10 degrees further than the splash's; the splash stays 2 s after loading is done."""
# for: task PL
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
# an independent version of the light at a point: the share of the extended sun's disc not hidden by the bodies
def lens(a, b, d):
    if d >= a + b: return 0.0
    if d <= abs(a - b): return math.pi * min(a, b) ** 2
    x = (d * d + a * a - b * b) / (2 * d * a); y = (d * d + b * b - a * a) / (2 * d * b)
    return a * a * math.acos(x) + b * b * math.acos(y) - 0.5 * math.sqrt((-d + a + b) * (d + a - b) * (d - a + b) * (d + a + b))
def lit(p, occ, Rs):
    dp = math.dist(p, (0, 0, 0)); aS = math.asin(Rs / dp); hid = 0
    for c, r in occ:
        w = [c[i] - p[i] for i in range(3)]; dw = math.hypot(*w)
        cs = sum(-p[i] / dp * w[i] / dw for i in range(3))
        if cs <= 0 or dw >= dp: continue
        hid += lens(aS, math.asin(r / dw), math.acos(min(1, cs)))
    return max(0.0, 1 - hid / (math.pi * aS * aS))
def sub(R_, rr, th, others, Rs):  # the middle of the side facing the sun of a moon at angle th on orbit R_
    C = (R_ * math.cos(th), -R_ * math.sin(th), 0); k = 1 - rr / R_
    return lit((C[0] * k, C[1] * k, 0), others, Rs)
RM, rm, Rs = [3, 5, 7], [.5, .56, .72], .9
def mark(phi):  # the Settings mark's moons at the clock phi: the middle moon's facing side
    a = [math.radians(4 * phi), math.radians(240 + 2 * phi), math.radians(120 + phi)]
    occ = [((RM[j] * math.cos(a[j]), -RM[j] * math.sin(a[j]), 0), rm[j]) for j in (0, 2)]
    return sub(RM[1], rm[1], a[1], occ, Rs)
# a penumbra case: the inner moon slightly off the sun-middle moon line (phi 120 is exact alignment)
PH = None
for i in range(1, 400):
    v = mark(120 + i * 0.01)
    if 0.35 < v < 0.65: PH = 120 + i * 0.01; break
with sync_playwright() as p:
    b, pg, logs, R = boot(p, SRC); pg.bring_to_front()
    R("document.hasFocus=()=>true;window.dispatchEvent(new Event('focus'))")
    K = J(R, "SM_HOOKS.K")
    ok((K['tilt'], K['lap'], K['litOn'], K['zIn'], K['litOff'], K['zOut'], K['pIn'], K['pOut'], K['fill']) == (250, 800, 400, 450, 300, 350, 60, 160, 0.85), 'timings: tilt 250, lap 800, light on 400, zoom in 450, light off 300, zoom out 350 ms, press unchanged, zoom 0.85', K)
    io = J(R, "[.25,.5,.75].map(smIO)"); ok(abs(io[0] - .0625) < 1e-12 and abs(io[1] - .5) < 1e-12 and abs(io[2] - .9375) < 1e-12, 'the light glows up ease-in-out (slow start, slow end)', io)
    so = J(R, "SM_HOOKS.state()"); g = so['geo']; ok(abs(g['hh'] * g['u1'] * 2 - .85 * so['H']) < 1e-6, 'open zoom: the tilted outer orbit is 0.85 times the bar height', g)
    # timings measured: open with the light half-way at 200 ms, the zoom still running at 300 ms, all done by 600 ms
    R("SM_HOOKS.hold(1);SM_HOOKS.setPhi(10)"); pg.wait_for_timeout(100)
    tw = J(R, "(()=>{SM_HOOKS.toggle();smOpen();const L=SM.tw.L,z=SM.tw.z,k=SM.tw.k,o={Ld:L.d,Lio:L.io,zd:z.d,zio:z.io};o.L100=smV('L',L.t0+100);o.L200=smV('L',L.t0+200);o.z300=smV('z',z.t0+300);return o})()")
    ok(tw['Ld'] == 400 and tw['Lio'] and tw['zd'] == 450 and abs(tw['L100'] - .0625) < 1e-9 and abs(tw['L200'] - .5) < 1e-9 and tw['zio'] == 2 and abs(tw['z300'] - (1 - (1 - 300 / 450) ** 3)) < 1e-9, 'open: the light glows up slowly over 400 ms (1/16 at 100 ms, half at 200 ms), the zoom takes 450 ms', tw)
    pg.wait_for_timeout(700); s2 = J(R, "SM_HOOKS.state()"); ok(s2['L'] == 1 and s2['z'] == 1, 'open: light on and zoomed when done', s2)
    # the eclipse in the Settings mark: inner moon between the sun and the middle moon
    for ph, name in ((120, 'exact alignment (umbra)'), (PH, 'penumbra case')):
        R("SM_HOOKS.setPhi(%r)" % ph); pg.wait_for_timeout(150); e = J(R, "SM_HOOKS.ecl()"); want = mark(ph)
        ok(abs(e[1] - want) < 1e-9 and e[0] == 1 and e[2] == 1, 'Settings mark, %s at phi %.2f: the middle moon\'s facing side gets %.4f of the sun' % (name, ph, want), e)
    ok(mark(120) == 0, 'exact alignment: the facing side is in the umbra (no sun left)', mark(120))
    R("SM_HOOKS.toggle()"); pg.wait_for_timeout(120); s3 = J(R, "SM_HOOKS.state()"); pg.wait_for_timeout(500); s4 = J(R, "SM_HOOKS.state()")
    ok(0 < s3['L'] < 1 and 0 < s3['z'] < 1 and s4['L'] == 0 and s4['z'] == 0, 'close: light off in 300 ms, zoom out in 350 ms', (s3['L'], s3['z'], s4['L'], s4['z']))
    # the helper against the Python version, and the darkening in pixels (a big disc, tilted view)
    e = J(R, "(()=>{const c=.42,s=Math.sqrt(1-c*c),out=[];const th=(240+2*%r)*Math.PI/180,a0=4*%r*Math.PI/180,a2=(120+%r)*Math.PI/180;" % (PH, PH, PH) +
          "const C=[5*Math.cos(th),-5*Math.sin(th),0],occ=[{c:[3*Math.cos(a0),-3*Math.sin(a0),0],r:.5},{c:[7*Math.cos(a2),-7*Math.sin(a2),0],r:.72}];"
          "const cv=document.createElement('canvas');cv.width=cv.height=240;const g=cv.getContext('2d');g.fillStyle='rgb(200,200,200)';g.fillRect(0,0,240,240);"
          "const f=PL_HOOKS.draw(g,120,120,100,C,.56,[1,0,0],[0,c,-s],[0,s,c],occ,.9,[0,0,0],1,1);const d=Math.hypot(C[0],C[1]),sx=-C[0]/d,sy=-C[1]/d;"
          "const x=120+100*sx,y=120+100*c*sy,px=g.getImageData(Math.round(x),Math.round(y),1,1).data;return{f,px:[px[0],px[1],px[2]],x,y,lit:PL_HOOKS.lit([C[0]*(1-.56/d),C[1]*(1-.56/d),0],occ,.9)}})()")
    ok(abs(e['f'] - mark(PH)) < 1e-9 and abs(e['lit'] - mark(PH)) < 1e-9, 'the shared helper gives the same light as the independent maths', (e['f'], mark(PH)))
    ok(abs(e['px'][0] / 200 - e['f']) < 0.06, 'the facing side is darkened by the computed fraction (pixel %d of 200, light %.3f)' % (e['px'][0], e['f']), e)
    # the splash (W1 at t = phi/15) and About (the same drawing, tilted further): the same eclipse, the same maths
    sp = J(R, "(()=>{const cv=document.createElement('canvas');cv.width=1280;cv.height=720;const g=cv.getContext('2d'),d={dpr:1},e={dpr:1,q:PL_ABQ};SPLBG.FN.fw1(g,1280,720,%r/15,SPLBG.PAL.fw1,d);" % PH +
           "g.clearRect(0,0,1280,720);SPLBG.FN.fw1(g,1280,720,%r/15,SPLBG.PAL.fw1,e);return{s:d.ecl,a:e.ecl}})()" % PH)
    U = 29
    def splash(ph):
        a = [math.radians(4 * ph), math.radians(240 + 2 * ph), math.radians(120 + ph)]; R_ = [3 * U, 5 * U, 7 * U]; z = [.5 * U, .56 * U, .72 * U]
        return sub(R_[1], z[1], a[1], [((R_[j] * math.cos(a[j]), -R_[j] * math.sin(a[j]), 0), z[j]) for j in (0, 2)], .85 * U)
    ok(sp['s'] and abs(sp['s'][1] - splash(PH)) < 1e-9 and sp['s'][0] == 1, 'splash: the middle moon in the inner moon\'s penumbra by the same maths (%.4f)' % splash(PH), sp)
    ok(sp['a'] and abs(sp['a'][1] - splash(PH)) < 1e-9, 'About: the same eclipse (the light does not depend on the view)', sp['a'])
    # About tilted 10 degrees further down
    ok(abs(R("PL_HOOKS.aboutDeg()-PL_HOOKS.splashDeg()") - 10) < 1e-9, 'About: the planets seen 10 degrees more obliquely than the splash', R("PL_HOOKS.aboutDeg()"))
    R("UI.abaX=false;showAbout()"); pg.wait_for_timeout(1500); ab = J(R, "PL_HOOKS.about()")
    ok(ab and abs(ab['q'] - math.cos(math.acos(.42) + math.radians(10))) < 1e-12, 'About draws with that tilt', ab)
    R("try{hideSplash()}catch(e){}"); pg.wait_for_timeout(500)
    # the splash stays 2 s after loading is done, then closes
    ok(R("PL_HOOKS.hold()") == 2000 and R("SP1.hold") == 2000, 'the splash holds 2000 ms after loading', R("SP1.hold"))
    tm = J(R, "(()=>{const el=document.createElement('div');document.body.appendChild(el);SP1.h=SP1.hold;SP1.busy=el;window.__sp=el;sp1Ready(el);return{rdy:SP1.rdy===el}})()")
    pg.wait_for_timeout(1700); mid = R("SP1.rdy===__sp"); pg.wait_for_timeout(600); end = R("SP1.rdy===null")
    ok(tm['rdy'] and mid and end, 'after loading the splash stays 2 s (still there at 1.7 s, gone by 2.3 s)', (tm, mid, end))
    ok(not logs, 'no console errors', logs[:3]); b.close()
    # reduced motion: no movement (the mark, About)
    b, pg, logs, R = boot(p, SRC, reduce=True); pg.bring_to_front()
    img = lambda: R("document.getElementById('smC').toDataURL()")
    a0 = img(); R("SM_HOOKS.toggle()"); pg.wait_for_timeout(300); a1 = img(); pg.wait_for_timeout(800); a2 = img(); s = J(R, "SM_HOOKS.state()")
    ok(s['still'] and s['phi'] == 0 and a1 == a2 and s['L'] == 1, 'reduced motion: the mark opens by a fade and does not move', s['phi'])
    R("SM_HOOKS.toggle();UI.abaX=false;showAbout()"); pg.wait_for_timeout(1200)
    c0 = R("(()=>{const c=document.querySelector('canvas.fbmAb');return c?c.toDataURL():''})()"); pg.wait_for_timeout(800); c1 = R("(()=>{const c=document.querySelector('canvas.fbmAb');return c?c.toDataURL():''})()")
    ok(c0 and c0 == c1, 'reduced motion: About stands still')
    ok(not logs, 'no console errors (reduced motion)', logs[:3]); b.close()
print('\n%d/%d passed' % (N[0] - len(FAIL), N[0]))
sys.exit(1 if FAIL else 0)
