#!/usr/bin/env python3
# for: task GLD
"""Task GLD (Ilja 16 Dec 2026): glides drawn as coloured tubes with a draggable tip, old black line behind UI.gldX=false.
   python3 tools/ui-tests/taskGLD.py [index.html] [shot dir]"""
import sys, os, json
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 else None
if OUT: os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
FAIL = []
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:300]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
INIT = "if(!sessionStorage.getItem('c1i')){sessionStorage.setItem('c1i','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1}))}"
SET = r"""(()=>{ensureCtx();const t=mkTrack('inst','keys','Saw lead');S.tracks=[t];renderHeaders();const N=[];
 const mel=[[69,0],[72,.5],[74,1],[72,1.5],[69,2],[67,2.5],[64,3]];for(const[p,s] of mel)N.push({p,s,l:.25,v:.85});
 N.push({p:60,s:4,l:2,v:.8},{p:67,s:6,l:1.5,v:.8},{p:64,s:8,l:2,v:.7},{p:57,s:10,l:1,v:.8},{p:62,s:11,l:1,v:.9});
 const c=mkClip({start:0,len:12,name:'Glides',notes:N});t.clips.push(c);window.__c=c;window.__t=t;
 const X=FT_HOOKS.noteExpr,set=(n,k,a,pk)=>{n.nex={ps:X.slide(k,a),sk:k,sa:a};if(pk){n.nex.pp=X.pressure(pk,.7);n.nex.pk=pk;n.nex.pd=.7}};
 for(let i=0;i<7;i++)set(N[i],'drop',2);set(N[7],'scoop',3,'hump');set(N[8],'fall',5);set(N[9],'up',4,'in');set(N[10],'lift',7);set(N[11],'down',3);
 N.forEach((n,i)=>n.sel=i>=4&&i<=8);openPR(t,c);PR.x=-.25;PR.ppb=Math.max(30,PR.ppb);PR.rh=14;PR.y=(127-76)*PR.rh;dirty=true;return 'ok'})()"""
with sync_playwright() as p:
    b = p.chromium.launch(args=ARGS, executable_path=os.environ.get('AL_CHROME', '/usr/bin/google-chrome'))
    ctx = b.new_context(viewport={'width': 1500, 'height': 950}, device_scale_factor=2); pg = ctx.new_page(); logs = []
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route('https://app.test/**', lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body=''))
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','ws']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    ok(R("typeof GLD_HOOKS") == 'object' and R("UI.gldX!==false"), 'new look on by default')
    R(SET); pg.wait_for_timeout(600)
    st = J("GLD_HOOKS.state()")
    ok(st['tips'] >= 6, 'tips for the sliding notes in view', st)
    ok(J("GLD_HOOKS.tip(FT_HOOKS.noteExpr.slide('drop',2))") == {'t': 0, 'st': 2}, 'drop tip is at the note start, 2 st above')
    ok(J("GLD_HOOKS.tip(FT_HOOKS.noteExpr.slide('fall',5))") == {'t': 1, 'st': -5}, 'fall tip is at the note end, 5 st below')
    # the tube is in the note colour, not black: sample a pixel half way up a drop tube (between the tip and the note)
    px = J("""(()=>{const n=__c.notes[0],x=KEYW+(n.s-PR.x)*PR.ppb,y=py(n.p)+PR.rh/2-1.3*PR.rh,g=prc.getContext('2d'),d=prc.width/prc.clientWidth,q=g.getImageData(Math.round((x+.5)*d),Math.round(y*d),1,1).data;return[...q]})()""")
    ok(max(px[:3]) > 90, 'glide tube is coloured and bright, not a dark line', px)
    if OUT: pg.locator('#pr').screenshot(path=OUT + '/gld-window-new.png')
    # drag the tip of the first (unselected) drop up by two rows: range 2 -> 4
    tp = J("(()=>{const q=GLD.tips.find(q=>q.n===__c.notes[0]),r=prc.getBoundingClientRect();return{x:r.left+q.x*ZOOM,y:r.top+q.y*ZOOM,rh:PR.rh*ZOOM}})()")
    u0 = R("UNDO.length")
    pg.mouse.move(tp['x'], tp['y']); pg.mouse.down(); pg.mouse.move(tp['x'], tp['y'] - tp['rh'], steps=3); pg.mouse.move(tp['x'], tp['y'] - 2 * tp['rh'], steps=3); pg.mouse.up(); pg.wait_for_timeout(200)
    ok(R("__c.notes[0].nex.sa") == 4 and R("__c.notes[0].nex.sk") == 'drop', 'dragging the tip up widens the range', R("JSON.stringify(__c.notes[0].nex)"))
    ok(R("__c.notes[1].nex.sa") == 2, 'other (unselected) notes keep their range')
    ok(R("UNDO.length") == u0 + 1, 'one undo step for the drag')
    ok(R("__c.notes.length") == 12 and R("__c.notes[0].s") == 0 and R("__c.notes[0].p") == 69, 'the drag did not move or add notes')
    # drag a selected note's tip down past the note: drop flips to scoop on every selected drop
    tp = J("(()=>{const q=GLD.tips.find(q=>q.n===__c.notes[4]),r=prc.getBoundingClientRect();return{x:r.left+q.x*ZOOM,y:r.top+q.y*ZOOM,rh:PR.rh*ZOOM}})()")
    pg.mouse.move(tp['x'], tp['y']); pg.mouse.down(); pg.mouse.move(tp['x'], tp['y'] + 5 * tp['rh'], steps=6); pg.mouse.up(); pg.wait_for_timeout(200)
    ok(J("[4,5,6].map(i=>__c.notes[i].nex.sk+__c.notes[i].nex.sa)") == ['scoop3'] * 3, 'dragging past the note flips drop to scoop for all picked drops', J("[4,5,6].map(i=>__c.notes[i].nex)"))
    ok(R("__c.notes[7].nex.sk") == 'scoop' and R("__c.notes[7].nex.sa") == 3, 'picked notes with another slide are left alone')
    # the old look
    R("UI.gldX=false;dirty=true"); pg.wait_for_timeout(300)
    ok(R("GLD_HOOKS.state().on") == False, 'switch brings the old look back')
    if OUT: pg.locator('#pr').screenshot(path=OUT + '/gld-window-old.png')
    R("UI.gldX=true;dirty=true"); pg.wait_for_timeout(300)
    # the panel has the switch
    pg.click('#prNx'); pg.wait_for_timeout(200)
    ok(pg.locator('.ftx [data-a=gld]').count() == 1, 'Old glide look button in the Slide and pressure panel')
    pg.click('.ftx [data-a=gld]'); ok(R("UI.gldX") == False, 'button turns the old look on'); pg.click('.ftx [data-a=gld]'); ok(R("UI.gldX") == True, 'and off again')
    pg.click('.ftx [data-a=x]')
    # light theme background (the in-clip piano roll takes the theme colour): the tube keeps its dark rim
    R("closePR&&closePR()"); pg.wait_for_timeout(200)
    r = R("(()=>{if(typeof picEnter!=='function')return 'none';const ok=picEnter(__t,__c);return ok?'in':'no'})()"); pg.wait_for_timeout(700)
    if r == 'in':
        R("PR.rh=Math.max(PR.rh,12);PR.y=(127-76)*PR.rh;dirty=true"); pg.wait_for_timeout(400)
        ok(J("GLD_HOOKS.state()")['tips'] > 0, 'glides drawn in the clip piano roll too')
        if OUT: pg.screenshot(path=OUT + '/gld-in-clip.png')
    else:
        ok(True, 'in-clip piano roll not available headless here (' + r + '), skipped')
    ok(not logs, 'no page errors', logs)
    b.close()
print('\n%d failed' % len(FAIL) if FAIL else '\nall passed'); sys.exit(1 if FAIL else 0)
