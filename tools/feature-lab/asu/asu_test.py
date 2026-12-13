# task ASU headless test: pip install playwright; python3 tools/feature-lab/asu/asu_test.py (uses /usr/bin/google-chrome). Stubs the desktop bridge with a full update on offer.
import asyncio, json, sys, threading, http.server, functools
from playwright.async_api import async_playwright
import pathlib; ROOT=str(pathlib.Path(__file__).resolve().parents[3])
H=functools.partial(http.server.SimpleHTTPRequestHandler, directory=ROOT)
class Q(H.func): 
    def log_message(self,*a): pass
srv=http.server.ThreadingHTTPServer(('127.0.0.1',8791),functools.partial(Q,directory=ROOT)); threading.Thread(target=srv.serve_forever,daemon=True).start()
INIT=r"""
window.__log=[];let cb=null;
window.audiolabDesktop={platform:'darwin',version:async()=>'1.250.0',
 nativeUpdateCheck:async(o)=>{__log.push('check');return{nativeTest:true,installed:{page:'1.263',engineVersion:'1.40',protocol:3,shell:'1.250.0'},feed:{status:'ok'},
   offered:{version:'1.264',page:'1.264',engineVersion:'1.41',protocol:3,shell:'1.264.0',tag:'native-app-186',sha256:'a'.repeat(64),size:300*1048576,notes:'New shell'},
   decision:{kind:'full',label:'FULL'},lines:[],canInstall:true,previous:null,lastInstall:null}},
 nativeUpdateInstall:async(o)=>{__log.push('install:'+JSON.stringify(o));for(let i=1;i<=4;i++){await new Promise(r=>setTimeout(r,150));cb&&cb({type:'progress',stage:'download',got:i*75*1048576,size:300*1048576})}
   cb&&cb({stage:'ready'});return{ok:true,stage:'ready'}},
 nativeUpdateRestart:async(o)=>{__log.push('restart:'+JSON.stringify(o));return{ok:true,stage:'restart'}},
 nativeUpdateCancel:async()=>true,
 onNativeUpdate:(f)=>{const p=cb;cb=(x)=>{p&&p(x);f(x)};return()=>{}},
 applyUpdate:async()=>true,updateCheck:async()=>({status:'current'}),updateStatus:async()=>({status:'current'})};
"""
async def main():
  async with async_playwright() as p:
    b=await p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--autoplay-policy=no-user-gesture-required'])
    pg=await b.new_page(viewport={'width':1400,'height':900})
    errs=[]; pg.on('pageerror',lambda e:errs.append(str(e)))
    await pg.add_init_script(INIT)
    await pg.goto('http://127.0.0.1:8791/index.html'); await pg.wait_for_timeout(6000)
    print('asuOn', await pg.evaluate('ASU_HOOKS.on()'))
    await pg.evaluate('ASU_HOOKS.check(true)'); await pg.wait_for_timeout(1500)
    print('uyw', await pg.evaluate("(()=>{const m=document.getElementById('uywM');return m?m.querySelector('.uywbody').innerText:null})()"))
    await pg.screenshot(path='/tmp/asu-1-offer.png')
    await pg.click('#uywM [data-uy="full"]'); await pg.wait_for_timeout(350)
    print('mid', await pg.evaluate("document.querySelector('#uywM .uywsub').innerText"))
    await pg.screenshot(path='/tmp/asu-2-download.png')
    await pg.wait_for_timeout(2500)
    print('after', await pg.evaluate("(()=>{const m=document.getElementById('uywM');return m?m.querySelector('.uywsub').innerText:null})()"))
    await pg.screenshot(path='/tmp/asu-3-restart.png')
    print('log', await pg.evaluate('__log'))
    print('appUpdate redirect', await pg.evaluate("audiolabHost.appUpdate({version:'1.300',stage:'needed'})"))
    print('errors', errs[:5])
    await b.close()
asyncio.run(main())
