# for: task WCE
# Headless test of task WCE 1 (Mixer notch tab + name menu). Usage: python3 tools/edits/wce1/wce1_test.py [out_dir]
import sys,os,json,pathlib,re
R=str(pathlib.Path(__file__).resolve().parents[3]);sys.path.insert(0,R+'/tools/test-songs')
from alsong import alsong
from playwright.sync_api import sync_playwright
O=(sys.argv[1] if len(sys.argv)>1 else '/tmp/wce1')+'/';os.makedirs(O,exist_ok=True)
src=open(R+'/index.html',encoding='utf8').read()
with sync_playwright() as p:
    b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox','--use-angle=swiftshader','--enable-unsafe-swiftshader'])
    cx=b.new_context(viewport={'width':1728,'height':1000},device_scale_factor=2);cx.add_init_script('window.LSP_DPR=1')
    pg=cx.new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
    pg.route('https://app.test/**',alsong(lambda r:r.fulfill(body=src,content_type='text/html')))
    pg.goto('https://app.test/');pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version',timeout=180000);pg.wait_for_timeout(6000)
    pg.evaluate("AudioLab.run('try{openDemoFractals()}catch(e){}')");pg.wait_for_timeout(4000)
    pg.evaluate("()=>document.querySelectorAll('body>*').forEach(e=>{if(/trouble with full glass/.test(e.textContent)&&e.textContent.length<300)e.remove()})")
    pg.evaluate('c=>AudioLab.run(c)',"openMixer()");pg.wait_for_timeout(1800)
    box=lambda: pg.evaluate("()=>{const w=document.getElementById('mixWin');w.style.zIndex=99990;const r=w.getBoundingClientRect(),h=w.querySelector(':scope>.fwh').getBoundingClientRect();return {w:[r.left,r.top,r.right,r.bottom],h:[h.left,h.top,h.width,h.height]}}")
    q=box();print('tab',q)
    assert q['h'][3]<=20.5 and q['h'][1]>=q['w'][1]-1, 'tab is a notch inside the corner'
    shot=lambda n,hh=260: pg.screenshot(path=O+n,clip={'x':q['w'][2]-560,'y':q['w'][1]-20,'width':566,'height':hh})
    shot('1-mixer-tab.png')
    vis=pg.evaluate("()=>[...document.querySelectorAll('#mixWin>.fwh button,#mixWin>.fwh .fwt')].filter(e=>e.offsetWidth).map(e=>e.className||e.tagName)");print('visible on tab',vis)
    t=pg.locator('#mixWin>.fwh .fwt');tb=t.bounding_box()
    t.click(button='right');pg.wait_for_timeout(250)
    labels=pg.evaluate("()=>[...document.querySelectorAll('#ctxm .mlab,#ctxm .mh')].map(e=>e.firstChild&&e.firstChild.textContent.trim())");print('menu',labels)
    assert 'Mixer settings…' in labels and 'Cables' in labels and 'Keep on the tab' in labels
    m=pg.locator('#ctxm').bounding_box();pg.screenshot(path=O+'2-name-menu.png',clip={'x':m['x']-300,'y':q['w'][1]-20,'width':m['width']+320,'height':max(m['y']+m['height']-q['w'][1]+30,200)})
    cab0=pg.evaluate("document.getElementById('mxCab').classList.contains('on')")
    pg.locator('#ctxm button',has_text='Cables').first.click();pg.wait_for_timeout(300)
    cab1=pg.evaluate("document.getElementById('mxCab').classList.contains('on')");print('cables',cab0,'->',cab1);assert cab0!=cab1
    pg.locator('#ctxm button',has_text='Keep on the tab').first.click();pg.wait_for_timeout(200)
    pg.locator('#ctxm .ovfly button',has_text='Cables').first.click();pg.wait_for_timeout(200)
    pg.keyboard.press('Escape');pg.keyboard.press('Escape');pg.wait_for_timeout(200)
    st=pg.evaluate("()=>{const b=document.getElementById('mxCab');return [b.classList.contains('wceS'),b.offsetWidth]}");print('cables starred on tab',st);assert st[0] and st[1]>0
    q=box();shot('3-tab-with-star.png',120)
    # view from the submenu
    t.click(button='right');pg.wait_for_timeout(300);pg.locator('#ctxm button',has_text=re.compile('^Channels show')).first.click();pg.wait_for_timeout(300)
    pg.locator('#ctxm .ovfly button',has_text='Level meters').first.click(timeout=5000);pg.wait_for_timeout(300);print('view',pg.evaluate("AudioLab.run('UI.mxView')"))
    # pin: tab tucks away, comes back on hover
    pg.locator('#mixWin .wcePin').click();pg.mouse.move(5,5);pg.wait_for_timeout(700)
    op=pg.evaluate("+getComputedStyle(document.querySelector('#mixWin>.fwh')).opacity");shot('4-pinned.png',120)
    pg.mouse.move(tb['x']+10,tb['y']+6);pg.wait_for_timeout(400);op2=pg.evaluate("+getComputedStyle(document.querySelector('#mixWin>.fwh')).opacity");print('pinned opacity rest/hover',op,op2);assert op==0 and op2==1
    pg.locator('#mixWin .wcePin').click()
    # drag by the name moves the window
    tb=t.bounding_box();b0=box()['w'];pg.mouse.move(tb['x']+10,tb['y']+6);pg.mouse.down();pg.mouse.move(tb['x']-90,tb['y']+46,steps=6);pg.mouse.up();pg.wait_for_timeout(200)
    b1=box()['w'];print('moved by',round(b1[0]-b0[0]),round(b1[1]-b0[1]));assert abs(b1[0]-b0[0])+abs(b1[1]-b0[1])>30
    # off switch: today's tab back
    pg.evaluate('c=>AudioLab.run(c)',"UI.wceX=false;WCE_HOOKS.mix()");pg.wait_for_timeout(300);q=box();print('off tab',q['h']);shot('5-off.png',140)
    assert q['h'][3]>30
    pg.evaluate('c=>AudioLab.run(c)',"delete UI.wceX;UI.wceStar={};WCE_HOOKS.mix();saveUI()")
    print('errors',errs);assert not [e for e in errs if 'WCE' in e or 'wce' in e]
    b.close()
