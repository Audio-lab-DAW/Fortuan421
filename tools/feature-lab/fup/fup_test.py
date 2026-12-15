# task FUP headless test: python3 tools/feature-lab/fup/fup_test.py (playwright + chrome). Stubs the desktop bridge.
import asyncio, sys, threading, http.server, functools, pathlib
from playwright.async_api import async_playwright
ROOT=str(pathlib.Path(__file__).resolve().parents[3])
class Q(http.server.SimpleHTTPRequestHandler):
    def log_message(self,*a): pass
srv=http.server.ThreadingHTTPServer(('127.0.0.1',8793),functools.partial(Q,directory=ROOT)); threading.Thread(target=srv.serve_forever,daemon=True).start()
INIT=r"""
window.__full=%s;
window.audiolabDesktop={platform:'darwin',version:async()=>'1.479.0',
 nativeUpdateCheck:async(o)=>({nativeTest:true,installed:{page:'1.479',engineVersion:'1.49',protocol:1,shell:'1.479.0'},feed:{status:'ok'},
   offered:__full?{version:'1.516',page:'1.516',engineVersion:'1.49',protocol:1,shell:'1.516.0',tag:'native-app-441',sha256:'a'.repeat(64),size:158222924,notes:'x'}:null,
   decision:__full?{kind:'full',label:'FULL',pageOnly:false}:{kind:'none'},lines:[],canInstall:true,previous:null,lastInstall:null}),
 nativeUpdateInstall:async()=>({ok:true}),nativeUpdateRestart:async()=>({ok:true}),nativeUpdateCancel:async()=>true,onNativeUpdate:()=>()=>{},
 applyUpdate:async()=>true,updateCheck:async()=>({status:'%s',installed:'1.479',latest:'1.479'}),updateStatus:async()=>({status:'current'})};
"""
async def run(b,full,status,ready):
    pg=await b.new_page(viewport={'width':1400,'height':900}); errs=[]; pg.on('pageerror',lambda e:errs.append(str(e)))
    await pg.add_init_script(INIT%('true' if full else 'false',status)); await pg.goto('http://127.0.0.1:8793/index.html'); await pg.wait_for_timeout(5000)
    out={}
    if ready:
        await pg.evaluate("audiolabHost.updateReady('1.520','n')"); await pg.wait_for_timeout(1500)
        out['uyw']=await pg.evaluate("UPV_HOOKS.kind()||null"); out['fup']=await pg.evaluate('FUP_HOOKS.state()')
    else:
        await pg.evaluate('updOpen()'); await pg.wait_for_timeout(2500)
        out['msg']=await pg.evaluate("document.querySelector('#updDlg .upds').innerText"); out['btns']=await pg.evaluate("[...document.querySelectorAll('#updDlg .cdb button')].map(b=>b.dataset.up)")
    out['errs']=errs[:3]; await pg.close(); return out
async def main():
    async with async_playwright() as p:
        b=await p.chromium.launch(executable_path='/usr/bin/google-chrome')
        A=await run(b,True,'current',False); print('full on offer, "current":',A)
        assert 'up to date' not in A['msg'].lower() and 'go' not in A['btns'] and 'nbfull' in A['btns'], A
        B=await run(b,False,'available',False); print('page only, no build:',B)
        assert 'go' not in B['btns'] and 'again' in B['btns'], B
        C=await run(b,False,'current',True); print('page update arrives, no build:',C)
        assert C['uyw'] is None and C['fup']['timer'], C
        D=await run(b,True,'current',True); print('page update arrives, full there:',D)
        assert D['uyw']=='full', D
        assert not any(x['errs'] for x in (A,B,C,D))
        print('ALL OK'); await b.close()
asyncio.run(main())
