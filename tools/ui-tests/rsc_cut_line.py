# for: task RSC
import sys, os, json
REPO=os.environ.get('REPO',os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..'))
sys.path.insert(0, os.path.join(REPO,'tools/test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
SRC=open(REPO+'/index.html',encoding='utf-8').read()
with sync_playwright() as p:
    b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=["--use-angle=swiftshader","--enable-unsafe-swiftshader"])
    pg=b.new_context(viewport={'width':1600,'height':1000}).new_page(); errs=[]
    pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
    pg.route('https://app.test/**',alsong(lambda r:r.fulfill(status=200,content_type='text/html',body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404,body='')))
    pg.add_init_script("if(!localStorage.getItem('audiolab-ui'))localStorage.setItem('audiolab-ui',JSON.stringify({splash:false}))")
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version",timeout=90000); pg.wait_for_timeout(3000)
    R=lambda c:pg.evaluate("c=>AudioLab.run(c)",c)
    R("openDemoFractals()"); pg.wait_for_timeout(4000)
    # find a clip: its screen rect
    info=json.loads(R("JSON.stringify((()=>{const a=arr.getBoundingClientRect();let best=null;S.tracks.forEach((t,i)=>{for(const c of t.clips){if(c.len>=4&&!best)best={i,id:c.id,s:c.start,l:c.len,n:t.clips.length,x:a.left+X0+(c.start+c.len/2-V.x)*V.ppb,y:a.top+AY+TRY[i]-V.y+V.th/2,ppb:V.ppb,tn:i}}});return{best,X0,AY}})())"))
    c=info['best']; print(c)
    nclips=lambda:R("S.tracks[%d].clips.length"%c['i'])
    n0=nclips()
    # 1) cutting line outside clips stays: far right empty area
    st=lambda:R("JSON.stringify({selr:!!SELR,narrow:SELR?rsNarrow(SELR):null})")
    # draw a line over the clip with Ctrl held: right-drag a few px
    x,y=c['x'],c['y']
    pg.keyboard.down('Control'); pg.mouse.move(x,y); pg.mouse.down(button='right'); pg.mouse.move(x+8,y+2,steps=3); pg.mouse.move(x,y+2,steps=2); print('mid',st()); pg.mouse.up(button='right'); pg.keyboard.up('Control'); pg.wait_for_timeout(300)
    n1=nclips(); print('clips',n0,'->',n1,'after cut',st(), 'fx',R('!!CUTFX'))
    assert n1==n0+1 and not json.loads(st())['selr']
    # 2) box with corner stretch: ctrl box over the new clips
    pg.keyboard.down('Control'); pg.mouse.move(x-120,y-4); pg.mouse.down(button='right'); pg.mouse.move(x+80,y+4,steps=6); pg.mouse.up(button='right'); pg.keyboard.up('Control'); pg.wait_for_timeout(200)
    r=json.loads(R("JSON.stringify((()=>{const a=arr.getBoundingClientRect(),R=SELR;if(!R)return null;const r0=Math.min(R.r0,R.r1),r1=Math.max(R.r0,R.r1);return{xb:a.left+X0+(R.b1-V.x)*V.ppb,yb:a.top+AY+TRY[r1]+V.th-V.y,L:R.b1-R.b0,lens:rowsOf(r0,r1).flatMap(t=>t.clips.filter(c=>c.start>=R.b0-1e-6&&c.start+c.len<=R.b1+1e-6).map(c=>c.len))}})())"))
    print(r); assert r
    pg.mouse.move(r['xb'],r['yb']); pg.mouse.down(); pg.mouse.move(r['xb']+60,r['yb'],steps=4); pg.mouse.up(); pg.wait_for_timeout(200)
    r2=json.loads(R("JSON.stringify((()=>{const R=SELR,r0=Math.min(R.r0,R.r1),r1=Math.max(R.r0,R.r1);return{L:R.b1-R.b0,lens:rowsOf(r0,r1).flatMap(t=>t.clips.filter(c=>c.start>=R.b0-1e-6&&c.start+c.len<=R.b1+1e-6).map(c=>c.len))}})())"))
    print(r2); f=r2['L']/r['L']; assert f>1.01 and sum(1 for l in r2['lens'] if abs(l-16*f)<.05)>=2
    assert not errs, errs; print('PASS')
