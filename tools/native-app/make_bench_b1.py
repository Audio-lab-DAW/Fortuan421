#!/usr/bin/env python3
# task NBM: remakes native/app/bench/b1/bench-B1-{light,normal,heavy}.421 with the web app itself (bmkMake + pfPack).
#   python3 tools/native-app/make_bench_b1.py native/app/bench/b1     (needs: pip install playwright, /usr/bin/google-chrome)
import sys, os, base64
ROOT=os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
sys.path.insert(0, os.path.join(ROOT,'tools','test-songs'))
from alsong import alsong
from playwright.sync_api import sync_playwright
src=open(os.path.join(ROOT,'index.html'),encoding='utf-8').read()
out=sys.argv[1]
with sync_playwright() as pw:
  b=pw.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--autoplay-policy=no-user-gesture-required','--use-angle=swiftshader','--enable-unsafe-swiftshader'],headless=True)
  for size in ('light','normal','heavy'):
    pg=b.new_context(viewport={'width':1600,'height':950}).new_page()
    pg.on('pageerror',lambda e:print('ERR',str(e)[:200]))
    pg.route('https://app.test/**',alsong(lambda r:r.fulfill(body=src,content_type='text/html')))
    pg.goto('https://app.test/');pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version',timeout=180000);pg.wait_for_timeout(4000)
    r=pg.evaluate('''async (s)=>{await BMK_HOOKS.open(s);await new Promise(r=>setTimeout(r,3000));const {blob}=await AudioLab.run('pfPack(PJ.list.find(x=>x.id===PJ.cur),{})');const u=new Uint8Array(await blob.arrayBuffer());let t='';for(let i=0;i<u.length;i+=32768)t+=String.fromCharCode.apply(null,u.subarray(i,i+32768));
      return {b:btoa(t),n:BMK_HOOKS.song().tracks.length,ver:BMK_HOOKS.state().VER,app:AudioLab.version}}''',size)
    open(os.path.join(out,f'bench-{r["ver"]}-{size}.421'),'wb').write(base64.b64decode(r['b']))
    print(size,r['n'],r['ver'],r['app'],len(r['b']))
    pg.close()
