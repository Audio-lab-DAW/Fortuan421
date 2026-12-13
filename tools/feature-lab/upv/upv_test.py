# for: task UPV
# task UPV headless test: pip install playwright; python3 tools/feature-lab/upv/upv_test.py (uses /usr/bin/google-chrome).
# Stubs the desktop bridge (a full update with a newer UI on offer) and GitHub (update notes + commits), then checks:
# a UI update gives way to the full one, short "New since" points, the check after a restart (ok and failed), exact MB sizes.
import asyncio, json, sys, threading, http.server, functools, pathlib
from playwright.async_api import async_playwright
ROOT = str(pathlib.Path(__file__).resolve().parents[3])
class Q(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *a): pass
srv = http.server.ThreadingHTTPServer(('127.0.0.1', 8793), functools.partial(Q, directory=ROOT)); threading.Thread(target=srv.serve_forever, daemon=True).start()
INIT = r"""
window.__log=[];window.__page=localStorage.getItem('t-page')||'9.900';
window.audiolabDesktop={platform:'darwin',version:async()=>localStorage.getItem('t-shell')||'1.275.0',
 nativeUpdateCheck:async(o)=>{__log.push('check');return{nativeTest:true,installed:{page:'1.316',engineVersion:'1.40',protocol:1,shell:'1.275.0'},feed:{status:'ok'},
   offered:{version:__page,page:__page,engineVersion:'1.40',protocol:1,shell:__page+'.0',tag:'native-app-277',sha256:'a'.repeat(64),size:156917323,notes:'x'},
   decision:{kind:'full',label:'FULL'},lines:[],canInstall:true,previous:null,appSize:301234567,lastInstall:localStorage.getItem('t-fail')?{kind:'full',at:Date.now(),result:'fail: macOS did not let the app be moved (own busy)'}:null}},
 nativeUpdateInstall:async(o)=>({ok:true,stage:'ready'}),nativeUpdateRestart:async(o)=>{__log.push('restart');return{ok:true,stage:'restart'}},
 nativeUpdateCancel:async()=>true,onNativeUpdate:(f)=>()=>{},
 applyUpdate:async()=>{__log.push('applyPage');return true},updateCheck:async()=>({status:'current'}),updateStatus:async()=>({status:'current'})};
"""
NOTES = "v9.990 Warp several audio clips together: pick them and press W. They share one set of markers.\nv9.989 Spectral editor opens inside the piano roll window.\nv1.350 Audio Clip device: new dark picture with a gain fader. More text.\nv1.001 old one\n"
COMMITS = [{"commit": {"message": "task CPT: Pitch tool right on the clip, dark piano roll look (v9.988) (#530)"}}, {"commit": {"message": "task X: no version here (#1)"}},
           {"commit": {"message": "task CDD: Audio Clip device look (v9.987) (#526)"}}, {"commit": {"message": "task Q: quiet warp view (v9.986) (#524)"}}, {"commit": {"message": "task R: repair devices (v9.985) (#523)"}}]
ok = 0; bad = 0
def check(name, cond, info=''):
    global ok, bad
    if cond: ok += 1; print('ok   ' + name)
    else: bad += 1; print('FAIL ' + name + ' ' + str(info)[:300])
async def page(b, ls):
    ctx = await b.new_context(service_workers='block', viewport={'width': 1400, 'height': 900}); pg = await ctx.new_page(); errs = []; pg.on('pageerror', lambda e: errs.append(str(e)))
    await pg.route('https://raw.githubusercontent.com/**/update-notes.txt', lambda r: r.fulfill(status=200, body=NOTES))
    await pg.route('https://api.github.com/**', lambda r: r.fulfill(status=200, body=json.dumps(COMMITS), content_type='application/json'))
    await pg.add_init_script('(' + json.dumps(ls) + ')&&Object.entries(' + json.dumps(ls) + ').forEach(([k,v])=>{if(!sessionStorage.getItem("t-set-"+k)){sessionStorage.setItem("t-set-"+k,1);localStorage.setItem(k,v)}});' + INIT)
    await pg.goto('http://127.0.0.1:8793/index.html'); await pg.wait_for_timeout(6500)
    return pg, errs
async def main():
    async with async_playwright() as p:
        b = await p.chromium.launch(executable_path='/usr/bin/google-chrome')
        # 1. the UI update at start gives way to the full update that brings a newer UI
        pg, errs = await page(b, {})
        V = await pg.evaluate('UPV_HOOKS.ver()'); await pg.evaluate("localStorage.removeItem('al-upd-later')")
        await pg.evaluate("audiolabHost.updateReady('1.316','')"); await pg.wait_for_timeout(2500)
        k = await pg.evaluate("UPV_HOOKS.kind()"); check('UI update gives way to the full update', k == 'full', k)
        await pg.evaluate("window.__page='9.990'; ASU_HOOKS.check(true)"); await pg.wait_for_timeout(300)
        await pg.evaluate("UPV_HOOKS.uyw({page:'9.990'})"); await pg.wait_for_timeout(300)
        t = await pg.evaluate("(document.querySelector('#uywM .uywsc')||{}).innerText||''")
        check('full window lists whole sentences since ' + V, 'New since' in t and 'They share one set of markers' in t and 'task CPT' not in t and '…' not in t, t)
        check('every change a full point, no "more" line', 'more change' not in t and 'Spectral editor' in t, t)
        await pg.screenshot(path='/tmp/upv-1-full.png')
        # Updates window: short points and exact sizes
        await pg.evaluate("uywClose(); updOpen()"); await pg.wait_for_timeout(2500)
        sz = await pg.evaluate("(document.querySelector('#updDlg .updsz')||{}).textContent||''")
        check('exact sizes in MB with two decimals', '156.92 MB' in sz and '301.23 MB' in sz, sz)
        n = await pg.evaluate("(document.querySelector('#updDlg .updn')||{}).innerText||''")
        check('Updates window lists short points', 'New since' in n and 'Pitch tool right on the clip' in n, n)
        sc = await pg.evaluate("(()=>{const u=document.querySelector('#updDlg .upvl');if(!u)return null;const cs=getComputedStyle(u);return{ov:cs.overflowY,mask:cs.maskImage||cs.webkitMaskImage,n:u.children.length}})()")
        check('Updates list scrolls with faded edges, one point per change', sc and sc['ov'] == 'auto' and 'gradient' in sc['mask'] and sc['n'] == 6, sc)
        await pg.screenshot(path='/tmp/upv-2-updates.png')
        check('no page errors', not errs, errs[:3]); await pg.close()
        # 2. a UI update newer than the full one is still offered as a UI update
        pg, errs = await page(b, {'t-page': '1.300'})
        await pg.evaluate("localStorage.removeItem('al-upd-later')")
        await pg.evaluate("audiolabHost.updateReady(String(+UPV_HOOKS.ver()+0.001),'')"); await pg.wait_for_timeout(2500)
        k = await pg.evaluate("UPV_HOOKS.kind()"); check('newer UI update than the full one stays a UI update', k == 'ota', k); await pg.close()
        # 3. after a full update that worked
        pg, errs = await page(b, {'al-upv-exp': json.dumps({'to': '1.300', 'shell': '1.352', 'engine': '1.40', 'from': '1.300', 't': 9e15}), 't-shell': '1.352.0'})
        c = await pg.evaluate("(document.getElementById('updCard')||{}).innerText||''")
        check('after restart: "now version" card with points', 'is now version' in c and 'New since 1.300' in c and 'Audio Clip device' in c and 'More text' in c, c)
        await pg.screenshot(path='/tmp/upv-3-ok.png'); await pg.close()
        # 4. after a full update that did not apply
        pg, errs = await page(b, {'al-upv-exp': json.dumps({'to': '1.352', 'shell': '1.352', 'engine': '1.40', 'from': '1.316', 't': 9e15}), 't-shell': '1.275.0', 't-fail': '1'})
        c = await pg.evaluate("(document.getElementById('updCard')||{}).innerText||''")
        check('after restart: "did not apply" card with the reason', 'did not apply' in c and '1.275' in c and 'own busy' in c, c)
        await pg.screenshot(path='/tmp/upv-4-fail.png'); await pg.close()
        await b.close()
    print('PASSED %d/%d' % (ok, ok + bad)); sys.exit(1 if bad else 0)
asyncio.run(main())
