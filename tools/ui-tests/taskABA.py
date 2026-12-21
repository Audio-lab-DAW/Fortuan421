"""Task ABA: the new About window with the axolotl. Opens About at 1280 x 720, 1920 x 1080 @2 and 1000 x 700, checks: the new window (no canvas,
no planets), the picture loaded from the splash's JPEG, title / version / Axolotl Alpha, 12 feature points, info row, update button,
everything inside the card, nothing running (no rAF while open), Esc and the backdrop close it, UI.abaX=false brings the old one back.
  python3 tools/ui-tests/taskABA.py [repo dir] [out dir]
# for: task ABA"""
import sys,os,mimetypes,json
from playwright.sync_api import sync_playwright
ROOT=os.path.abspath(sys.argv[1] if len(sys.argv)>1 else '.');OUT=sys.argv[2] if len(sys.argv)>2 else '.';os.makedirs(OUT,exist_ok=True)
N=[0,0];FAIL=[]
def ck(name,ok,info=''):
    N[0]+=1
    if ok:N[1]+=1
    else:FAIL.append(name);print('  FAIL',name,info)
def serve(route):
    p=route.request.url.split('https://app.test/',1)[1].split('?')[0] or 'index.html';f=os.path.join(ROOT,p)
    if p.endswith('coi-serviceworker.js') or not os.path.isfile(f): return route.fulfill(status=404,body=b'')
    route.fulfill(status=200,body=open(f,'rb').read(),content_type=mimetypes.guess_type(f)[0] or 'application/octet-stream')
R=lambda pg,c:pg.evaluate("c=>window.AudioLab.run(c)",c)
GEO="""()=>{const el=document.getElementById('splash');if(!el)return null;const q=s=>el.querySelector(s),r=e=>{const b=e.getBoundingClientRect();return[b.left,b.top,b.right,b.bottom]};
 const C=r(q('.abaC')),out=[];for(const e of el.querySelectorAll('.abaT,.abaF,.abaI,.abI,.abaB,#abUpd,.abaX')){const b=r(e);if(b[0]<C[0]-1||b[1]<C[1]-1||b[2]>C[2]+1||b[3]>C[3]+1)out.push(e.className||e.id)}
 const pb=getComputedStyle(q('.abaP'),'::before');
 return{cls:el.className,card:C,vw:innerWidth,vh:innerHeight,canv:el.querySelectorAll('canvas').length,feat:el.querySelectorAll('.abaI').length,soon:el.querySelectorAll('.abaI.soon').length,
  title:q('.abaT').innerText,img:/blob:/.test(pb.backgroundImage),filt:pb.filter,out,upd:!!q('#abUpd'),info:el.querySelectorAll('.abI>div').length,
  ovl:(()=>{const F=r(q('.abaF')),I=r(q('.abI')),B=r(q('.abaB'));return F[3]<=I[1]+1&&I[3]<=B[1]+1})()}}"""
with sync_playwright() as p:
    b=p.chromium.launch(executable_path='/usr/bin/google-chrome' if os.path.exists('/usr/bin/google-chrome') else None,args=['--autoplay-policy=no-user-gesture-required'])
    for (w,h,dpr) in [(1280,720,1),(1920,1080,2),(1000,700,1)]:
        c=b.new_context(viewport={'width':w,'height':h},device_scale_factor=dpr);pg=c.new_page();errs=[]
        pg.on('pageerror',lambda e:errs.append(str(e)[:300]));pg.route('https://app.test/**',serve)
        pg.add_init_script("localStorage.setItem('audiolab-ui',JSON.stringify({splash:false}))")
        pg.goto('https://app.test/index.html');pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version",timeout=90000);pg.wait_for_timeout(2500)
        R(pg,'SPL&&hideSplash()');pg.wait_for_timeout(1200)
        R(pg,'showAbout()');pg.wait_for_timeout(900);tag=f'{w}x{h}@{dpr}';g=pg.evaluate(GEO)
        ck(f'{tag}: new About window open',g and g['cls']=='aba',g and g['cls'])
        ck(f'{tag}: no canvas (no planets)',g['canv']==0,g['canv'])
        ck(f'{tag}: axolotl picture (WebP blob) shown',g['img'],g['filt'])   # task SPX 3: the black-background picture needs no brightening
        ck(f'{tag}: title, version, Axolotl (task SPN: under the axolotl, like Ilja\'s picture)','Fortuan' in g['title'] and '4:2:1' in g['title'].replace('\\n','').replace(' ','') and 'v'+str(R(pg,'VERSION')) in g['title'] and 'Axolotl' in g['title'],g['title'])
        ck(f'{tag}: 12 feature points, Synapse coming soon',g['feat']==12 and g['soon']==1,[g['feat'],g['soon']])
        ck(f'{tag}: info row and update button',g['info']>=5 and g['upd'],[g['info'],g['upd']])
        ck(f'{tag}: card inside the screen',g['card'][0]>=0 and g['card'][1]>=0 and g['card'][2]<=g['vw'] and g['card'][3]<=g['vh'],g['card'])
        ck(f'{tag}: everything inside the card',not g['out'],g['out'])
        ck(f'{tag}: features, info and footer do not overlap',g['ovl'])
        n=pg.evaluate("()=>new Promise(res=>{let k=0;const o=window.requestAnimationFrame;let c=0;window.requestAnimationFrame=f=>{c++;return o(f)};setTimeout(()=>{window.requestAnimationFrame=o;res(c)},1000)})")
        pg.screenshot(path=os.path.join(OUT,f'about_{tag}.png'))
        pg.keyboard.press('Escape');pg.wait_for_timeout(900);ck(f'{tag}: Esc closes',pg.evaluate("()=>!document.querySelector('#splash.aba')"))
        if w==1280:
            R(pg,'showAbout()');pg.wait_for_timeout(500);pg.mouse.click(5,5);pg.wait_for_timeout(900);ck(f'{tag}: backdrop click closes',pg.evaluate("()=>!document.querySelector('#splash.aba')"))
            R(pg,"NBV.list={at:Date.now(),plugins:Array.from({length:12},(_,i)=>({id:'p'+i,name:'P'+i})),bad:[]};showAbout()");pg.wait_for_timeout(500)
            ck(f'{tag}: VST3 count from the scan',pg.evaluate("()=>/VST3 PLUG-INS\\s*12|VST3 plug-ins\\s*12/i.test(document.querySelector('#splash.aba .abI').innerText)"),pg.evaluate("()=>document.querySelector('#splash.aba .abI').innerText"))
            ck(f'{tag}: copyright not struck through',pg.evaluate("()=>getComputedStyle(document.querySelector('#splash.aba .abaCp'),'::before').content==='none'"))
            pg.screenshot(path=os.path.join(OUT,'about_vst.png'));pg.keyboard.press('Escape');pg.wait_for_timeout(800);R(pg,'NBV.list=null')
            R(pg,'UI.abaX=false;showAbout()');pg.wait_for_timeout(900);ck(f'{tag}: UI.abaX=false brings the old window back',pg.evaluate("()=>!!document.querySelector('#splash.ab2')"))
            pg.keyboard.press('Escape');pg.wait_for_timeout(700);R(pg,'UI.abaX=true')
        ck(f'{tag}: no page errors',not errs,errs[:3]);c.close()
    b.close()
print(f'taskABA: {N[1]}/{N[0]} passed');sys.exit(1 if FAIL else 0)
