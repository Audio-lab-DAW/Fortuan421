# for: task HCF
# Track header top strip (#hdrcol .cap): the "Tracks" label and every button in it must sit fully inside the strip
# at every window size and scaling. python3 tools/ui-tests/hdr_cap_fit.py [index.html]
import sys,os
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'../test-songs'))
from alsong import alsong
from playwright.sync_api import sync_playwright
f=sys.argv[1] if len(sys.argv)>1 else 'index.html'
src=open(f,encoding='utf-8').read()
JS="""(()=>{const cap=document.querySelector('#hdrcol .cap');const c=cap.getBoundingClientRect();const bad=[];
const chk=(n,r)=>{if(r.width>0&&(r.top<c.top-.5||r.bottom>c.bottom+.5||r.left<c.left-.5||r.right>c.right+.5))bad.push(n+' '+[r.left-c.left,r.top-c.top,r.right-c.left,r.bottom-c.top].map(Math.round))};
for(const e of cap.children){if(getComputedStyle(e).display!=='none')chk(e.id||e.tagName,e.getBoundingClientRect())}
for(const n of cap.childNodes){if(n.nodeType===3&&n.textContent.trim()){const g=document.createRange();g.selectNodeContents(n);chk('text',g.getBoundingClientRect())}}
return JSON.stringify({h:Math.round(c.height),n:cap.children.length,bad})})()"""
fail=0
with sync_playwright() as p:
    for w,h,s in [(1920,1080,1),(1600,1000,1),(1280,800,1),(1100,700,1),(1512,900,2),(1280,720,1.25),(1024,640,1.5)]:
        b=p.chromium.launch(executable_path=os.environ.get('CHROME','/usr/bin/google-chrome'),args=['--no-sandbox']);pg=b.new_page(viewport={'width':w,'height':h},device_scale_factor=s)
        pg.route('https://app.test/**',alsong(lambda r:r.fulfill(status=200,content_type='text/html',body=src.encode()) if r.request.url.endswith('.html') else r.fulfill(status=404,body=b'')))
        pg.add_init_script("if(!localStorage.getItem('audiolab-ui'))localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1}))")
        pg.goto('https://app.test/index.html');pg.wait_for_timeout(9000)
        r=pg.evaluate("c=>window.AudioLab.run(c)",JS);ok='"bad":[]' in r
        print(w,h,s,'OK' if ok else 'CLIPPED',r);fail+=0 if ok else 1;b.close()
print('PASS' if not fail else 'FAIL');sys.exit(1 if fail else 0)
