# for: task PRX
"""Closing the piano roll in window mode (floating or full screen) must hide it at once: no height slide, no frame at the docked position. (Docked mode is no longer reachable from the UI; its CSS transition is untouched.)
  python3 tools/ui-tests/pr_close_instant.py [repo dir]"""
import sys,os,mimetypes,json
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'../test-songs'));from alsong import alsong
from playwright.sync_api import sync_playwright
ROOT=os.path.abspath(sys.argv[1] if len(sys.argv)>1 else '.')
def serve(route):
    p=route.request.url.split('https://app.test/',1)[1].split('?')[0] or 'index.html';f=os.path.join(ROOT,p)
    if p.endswith('coi-serviceworker.js') or not os.path.isfile(f):return route.fulfill(status=404,body=b'')
    route.fulfill(status=200,body=open(f,'rb').read(),content_type=mimetypes.guess_type(f)[0] or 'application/octet-stream')
JS="""async(mode)=>{const pr=document.getElementById('pr');
 const t=S.tracks.find(t=>t.clips&&t.clips.some(c=>c.notes));const c=t.clips.find(c=>c.notes);
 openPR(t,c);if(mode)prMode(mode);await new Promise(r=>setTimeout(r,400));
 const seen=[];const mo=()=>{const r=pr.getBoundingClientRect();seen.push([r.height,pr.classList.contains('float'),pr.style.transition||getComputedStyle(pr).transitionProperty])};
 closePR();mo();const anim=getComputedStyle(pr).transitionDuration;
 await new Promise(r=>requestAnimationFrame(()=>r()));mo();await new Promise(r=>requestAnimationFrame(()=>r()));mo();
 return {h:seen.map(s=>s[0]),anim,leftover:pr.classList.contains('prnoanim')}}"""
with sync_playwright() as p:
    b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME') or None,args=['--autoplay-policy=no-user-gesture-required']);c=b.new_context(viewport={'width':1500,'height':950});pg=c.new_page();errs=[]
    pg.on('pageerror',lambda e:errs.append(str(e)[:300]));pg.route('https://app.test/**',alsong(serve))
    pg.add_init_script("localStorage.setItem('audiolab-ui',JSON.stringify(%s))"%json.dumps({'splash':False,'lat3':1}))
    pg.goto('https://app.test/index.html')
    try: pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version",timeout=60000)
    except Exception: print('LOADERR',errs); raise;pg.wait_for_timeout(2500)
    pg.evaluate("()=>AudioLab.run('openDemoFractals')");pg.wait_for_timeout(3000)
    for m in ['float','full']:
        r=pg.evaluate("([js,m])=>AudioLab.run('('+js+')('+JSON.stringify(m)+')')",[JS,m]);print(m or 'docked',r)
        assert all(h==0 for h in r['h']),'window close not instant: %s'%r['h']
    assert not errs,errs;print('PASS')
