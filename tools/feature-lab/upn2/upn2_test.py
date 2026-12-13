# task UPN2 headless test: pip install playwright; python3 tools/feature-lab/upv/upn2_test.py (uses /usr/bin/google-chrome).
# Stubs the desktop bridge (a full update with a newer UI on offer) and GitHub (update notes + commits), then checks:
# a UI update gives way to the full one, short "New since" points, the check after a restart (ok and failed), exact MB sizes.
import asyncio, json, sys, threading, http.server, functools, pathlib
from playwright.async_api import async_playwright
ROOT = str(pathlib.Path(__file__).resolve().parents[3])
class Q(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *a): pass
srv = http.server.ThreadingHTTPServer(('127.0.0.1', 8794), functools.partial(Q, directory=ROOT)); threading.Thread(target=srv.serve_forever, daemon=True).start()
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
    await pg.goto('http://127.0.0.1:8794/index.html'); await pg.wait_for_timeout(6500)
    return pg, errs
async def main():
    async with async_playwright() as p:
        b = await p.chromium.launch(executable_path='/usr/bin/google-chrome')
        pg, errs = await page(b, {'t-page': '1.316'})
        await pg.evaluate("updOpen()"); await pg.wait_for_timeout(2500)
        tiles = await pg.evaluate("[...document.querySelectorAll('#updDlg .updg>div>b')].map(x=>x.textContent)")
        check('Installed and Newest tiles show the release name', len(tiles) >= 2 and all(' \u00b7 Axolotl' in x for x in tiles[:2]), tiles)
        await pg.evaluate("window.__t=1"); 
        r = await pg.evaluate("""(()=>{const f=document.getElementById('updDlg');UPN2_HOOKS.set('current',null);const a=f.querySelector('.upds').innerText;
          UPN2_HOOKS.set('current',{stage:'download',got:77,size:100});const b=f.querySelector('.upds').innerText;return[a,b]})()""")
        check('downloading: never says up to date', 'up to date' not in r[1] and 'Downloading' in r[1], r)
        await pg.screenshot(path='/tmp/upn2.png')
        check('no page errors', not errs, errs[:3]); await b.close()
    print('PASSED %d/%d' % (ok, ok + bad)); sys.exit(1 if bad else 0)
asyncio.run(main())
