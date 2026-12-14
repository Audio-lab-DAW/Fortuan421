# for: task PEQ
"""Pro EQ menu as one compact panel: band tiles add a band, analyser switches change f.p.eqs and stay open, '…' button opens
the analyser part only, panel is solid. Usage: python3 taskPEQ.py <repo> [shot-dir]  (needs playwright + /usr/bin/google-chrome)"""
import subprocess,time,sys,os
from playwright.sync_api import sync_playwright
repo=sys.argv[1] if len(sys.argv)>1 else '.';shots=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/peq/site';os.makedirs(site,exist_ok=True)
s=open(os.path.join(repo,'index.html'),encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8798'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8798','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[];fail=[];R={}
def ok(c,m):
  if not c: fail.append(m)
SETUP=r"""(()=>{ensureCtx();const t=mkTrack('audio',null,'A','#7ad');const f=mkFx('eq');f.p.bands=[];t.fx=[f];S.tracks.push(t);selectTrack(t.id);renderFx();window.__f=f;return f.id})()"""
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--autoplay-policy=no-user-gesture-required'])
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8798/index.html');pg.wait_for_timeout(6000)
  R['id']=pg.evaluate("c=>__E(c)",SETUP);pg.wait_for_timeout(500)
  cb=pg.evaluate("()=>{const c=document.querySelector('.dev[data-id=\"'+__f.id+'\"] canvas.eqv')||document.querySelector('canvas.eqv');if(!c)return null;c.scrollIntoView();const r=c.getBoundingClientRect();return[r.left,r.top,r.width,r.height]}")
  ok(cb,'eq canvas');
  if cb:
    x,y=cb[0]+cb[2]*.5,cb[1]+cb[3]*.35
    pg.mouse.click(x,y,button='right');pg.wait_for_timeout(300)
    R['open']=pg.evaluate("()=>{const m=document.getElementById('ctxm'),r=m.getBoundingClientRect(),cs=getComputedStyle(m);return{hid:m.hidden,peq:!!m.querySelector('.peq'),tiles:m.querySelectorAll('.peqt').length,h:Math.round(r.height),w:Math.round(r.width),bg:cs.backgroundColor,bf:cs.backdropFilter,set:!m.querySelector('.peqset').hidden}}")
    o=R['open'];ok(not o['hid'] and o['peq'] and o['tiles']==8,'panel with 8 tiles');ok(o['h']<420,'compact height %s'%o['h']);ok('rgba' not in o['bg'] or o['bg'].endswith(', 1)'),'solid bg '+o['bg'])
    if shots: pg.screenshot(path=shots+'/peq-open.png',clip={'x':max(0,x-40),'y':max(0,y-40),'width':400,'height':min(500,o['h']+80)})
    # change speed: stays open, value saved
    pg.click('#ctxm .peqs button[data-peqk="sp"][data-peqv="f"]');pg.wait_for_timeout(100)
    pg.click('#ctxm .peqs button[data-peqk="rng"][data-peqv="120"]');pg.click('#ctxm .peqs button[data-peqk="tilt"][data-peqv="3"]');pg.click('#ctxm .peqs button[data-peqk="pk"][data-peqv="hold"]');pg.wait_for_timeout(100)
    R['eqs']=pg.evaluate("()=>JSON.stringify(__f.p.eqs)");ok(pg.evaluate("()=>{const c=__f.p.eqs;return c.sp==='f'&&c.rng===120&&c.tilt===3&&c.pk==='hold'}"),'settings saved '+R['eqs'])
    ok(pg.evaluate("()=>!document.getElementById('ctxm').hidden&&document.querySelector('#ctxm .peqs button[data-peqv=\"f\"]').classList.contains('on')"),'stays open, marked on')
    ok(pg.evaluate("()=>document.querySelector('#ctxm .peqr0').getAttribute('aria-disabled')==='false'"),'reset enabled with hold')
    # spectrum off hides rows
    pg.click('#ctxm .peqs button[data-peqk="an"][data-peqv="off"]');pg.wait_for_timeout(200)
    ok(pg.evaluate("()=>__f.p.an==='off'&&document.querySelector('#ctxm .peqset').hidden"),'off hides rows')
    pg.click('#ctxm .peqs button[data-peqk="an"][data-peqv="post"]');pg.wait_for_timeout(200)
    if shots: pg.screenshot(path=shots+'/peq-changed.png',clip={'x':max(0,x-40),'y':max(0,y-40),'width':400,'height':min(500,o['h']+80)})
    # add a band from a tile
    n0=pg.evaluate("()=>__f.p.bands.length");pg.click('#ctxm .peqt[data-peqb="lowshelf"]');pg.wait_for_timeout(200)
    R['band']=pg.evaluate("()=>[__f.p.bands.length,(__f.p.bands.at(-1)||{}).t,document.getElementById('ctxm').hidden]")
    ok(R['band'][0]==n0+1 and R['band'][1]=='lowshelf' and R['band'][2],'tile adds band and closes '+str(R['band']))
    # other menus lose the class
    pg.evaluate("()=>__E('openMenu(200,200,[{label:`x`,act:()=>{}}])')");ok(pg.evaluate("()=>!document.getElementById('ctxm').classList.contains('peqM')"),'class removed for other menus');pg.evaluate("()=>__E('closeMenu()')")
    # the ... button: analyser only
    pg.evaluate("()=>__E('eqsMenu(__f,300,300)')");pg.wait_for_timeout(200)
    ok(pg.evaluate("()=>{const m=document.getElementById('ctxm');return !m.hidden&&getComputedStyle(m.querySelector('.peqg')).display==='none'&&!m.querySelector('.peqset').hidden}"),'… opens analyser only')
    if shots: pg.screenshot(path=shots+'/peq-analyser.png',clip={'x':260,'y':260,'width':380,'height':300})
    pg.keyboard.press('Escape');pg.wait_for_timeout(100)
    # off switch
    pg.evaluate("()=>__E('closeMenu();UI.peqX=false')");pg.mouse.click(x,y,button='right');pg.wait_for_timeout(200)
    ok(pg.evaluate("()=>!document.querySelector('#ctxm .peq')&&document.querySelectorAll('#ctxm button[data-i]').length>8"),'UI.peqX=false: old list')
  b.close()
srv.terminate()
print(R);print('errors:',errs[:5]);print('FAIL' if fail or errs else 'PASS',fail)
