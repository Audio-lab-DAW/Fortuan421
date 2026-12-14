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
    pg=cx.new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]));pg.on('console',lambda m:print(m.text[:200]) if 'WCEDBG' in m.text else None)
    pg.route('https://app.test/**',alsong(lambda r:r.fulfill(body=src,content_type='text/html')))
    pg.goto('https://app.test/');pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version',timeout=180000);pg.wait_for_timeout(6000)
    pg.evaluate("AudioLab.run('try{openDemoFractals()}catch(e){}')");pg.wait_for_timeout(4000)
    pg.evaluate("()=>document.querySelectorAll('body>*').forEach(e=>{if(/trouble with full glass|change it under Performance/.test(e.textContent)&&e.textContent.length<300)e.remove()})")
    pg.evaluate('c=>AudioLab.run(c)',"openMixer()");pg.wait_for_timeout(1800)
    pg.add_style_tag(content='.ovnt,.ovn,[class*=toast],[class*=notif]{display:none!important}')
    pg.evaluate("()=>document.querySelectorAll('body *').forEach(e=>{if(/change it under Performance/.test(e.textContent)&&e.textContent.length<300&&!e.closest('#mixWin'))e.style.display='none'})")
    box=lambda: pg.evaluate("()=>{const w=document.getElementById('mixWin');w.style.zIndex=99990;const r=w.getBoundingClientRect(),h=w.querySelector(':scope>.fwh').getBoundingClientRect();return {w:[r.left,r.top,r.right,r.bottom],h:[h.left,h.top,h.width,h.height]}}")
    q=box();print('tab',q)
    assert q["h"][3]<=28.5 and q['h'][1]>=q['w'][1]-1, 'tab is a notch inside the corner'
    shot=lambda n,hh=260: pg.screenshot(path=O+n,clip={'x':q['w'][2]-560,'y':q['w'][1]-20,'width':566,'height':hh})
    shot('1-mixer-tab.png')
    # WCE 1c: name, gear dot and X centred in their wells (ink measured in a 4x shot)
    import io
    from PIL import Image
    rs=pg.evaluate("()=>{const h=document.querySelector('#mixWin>.fwh'),f=e=>{const r=e.getBoundingClientRect();return [r.left,r.top,r.width,r.height]};return {h:f(h),t:f(h.querySelector('.fwt')),g:f(h.querySelector('.wceGear')),x:f(h.querySelector('.fwc'))}}")
    pg.mouse.move(5,500);pg.wait_for_timeout(300)
    H=rs['h'];im=Image.open(io.BytesIO(pg.screenshot(clip={'x':H[0],'y':H[1],'width':H[2],'height':H[3]}))).convert('L');im.save(O+'0-tab.png');k=im.width/H[2]
    def ink(r,x0=None,x1=None):
        L=int((r[0]-H[0]+1)*k);T=int((r[1]-H[1]+1)*k);Rr=int((r[0]+r[2]-H[0]-1)*k);B=int((r[1]+r[3]-H[1]-1)*k)
        if x0 is not None:L,Rr=int((x0-H[0])*k),int((x1-H[0])*k)
        ys=[y for y in range(T,B) for x in range(L,Rr) if im.getpixel((x,y))>95];xs=[x for y in range(T,B) for x in range(L,Rr) if im.getpixel((x,y))>95]
        return ((min(ys)+max(ys))/2/k+H[1],(min(xs)+max(xs))/2/k+H[0])
    wc=lambda r:(r[1]+r[3]/2,r[0]+r[2]/2)
    nm=ink(rs['t'],rs['t'][0]+2,rs['g'][0]-1);ge=ink(rs['g'],rs['g'][0],rs['g'][0]+rs['g'][2]);xx=ink(rs['x'])
    off={'name':round(nm[0]-wc(rs['t'])[0],2),'gear':round(ge[0]-wc(rs['t'])[0],2),'gear x in its box':round(ge[1]-wc(rs['g'])[1],2),'X':round(xx[0]-wc(rs['x'])[0],2),'X x':round(xx[1]-wc(rs['x'])[1],2),'X well w/h':[rs['x'][2],rs['x'][3]]}
    print('centring (px off centre)',off);assert all(abs(v)<=0.6 for kk,v in off.items() if kk!='X well w/h') and rs['x'][2]==rs['x'][3]
    # WCE 1f: a lit strip button near the tab lights the tab's sides (light-engine hook room.ext)
    n0=pg.evaluate("document.querySelectorAll('#mixWin>.fwh .lspL *').length")
    lit=pg.evaluate('''()=>{const m=document.querySelector('#mixWin .mx.master'),h=document.querySelector('#mixWin>.fwh').getBoundingClientRect(),r=m.getBoundingClientRect(),b=document.createElement('button');b.className='on wceTestLamp';b.textContent='LIT';b.style.cssText='position:absolute;z-index:5;top:'+(h.bottom-r.top+14)+'px;left:'+(h.left-r.left+10)+'px;width:50px;height:18px;background:rgb(70,150,255)!important;border:0;border-radius:5px';m.appendChild(b);return [b.className,14]}''')
    pg.keyboard.press('Shift');pg.wait_for_timeout(1200);n1=pg.evaluate("document.querySelectorAll('#mixWin>.fwh .lspL *').length");print('lamp near the tab',lit,'tab light pieces',n0,'->',n1)
    pg.screenshot(path=O+'1e-side-light.png',clip={'x':H[0]-160,'y':H[1]-10,'width':H[2]+170,'height':H[3]+90})
    assert n1>n0,'the strip lamp lights the tab'
    pg.evaluate("()=>document.querySelectorAll('.wceTestLamp').forEach(b=>b.remove())")
    # hover lights the button (class for the light engine) and the gear opens the settings under itself
    g=pg.locator('#mixWin .wceGear');g.hover();pg.wait_for_timeout(900);shot('1b-gear-hover.png',120)
    pg.screenshot(path=O+'1b-gear-zoom.png',clip={'x':H[0],'y':H[1],'width':H[2],'height':H[3]})
    assert pg.evaluate("document.querySelector('#mixWin .wceGear').classList.contains('wceHot')")
    pg.locator('#mixWin>.fwh .fwc').hover();pg.wait_for_timeout(900);shot('1c-x-hover.png',120)
    pg.screenshot(path=O+'1c-x-zoom.png',clip={'x':H[0],'y':H[1],'width':H[2],'height':H[3]})
    lamps=pg.evaluate("()=>document.querySelectorAll('#mixWin>.fwh .lspH,#mixWin>.fwh i[class^=lsp],#mixWin .lspH').length");print('light pieces in the tab',lamps)
    print('at X',pg.evaluate("()=>{const r=document.querySelector('#mixWin>.fwh .fwc').getBoundingClientRect(),e=document.elementFromPoint(r.left+r.width/2,r.top+r.height/2);return [e.tagName,e.className,JSON.stringify(r)]}"));print('hot after X hover',pg.evaluate("[...document.querySelectorAll('#mixWin>.fwh .wceHot')].map(e=>e.className)"),errs[:3]);assert pg.evaluate("!document.querySelector('#mixWin .wceGear').classList.contains('wceHot')&&document.querySelector('#mixWin>.fwh .fwc').classList.contains('wceHot')")
    pg.mouse.move(rs['t'][0]+18,rs['t'][1]+rs['t'][3]/2);pg.wait_for_timeout(900);pg.screenshot(path=O+'1f-name-zoom.png',clip={'x':H[0],'y':H[1],'width':H[2],'height':H[3]})
    pg.screenshot(path=O+'1g-fillets.png',clip={'x':H[0]-20,'y':H[1]-6,'width':H[2]+26,'height':H[3]+20})
    g.click();pg.wait_for_timeout(400);pp=pg.evaluate("()=>{const p=document.getElementById('mxsPop'),g=document.querySelector('#mixWin .wceGear').getBoundingClientRect();if(!p||p.hidden)return null;const r=p.getBoundingClientRect();return [r.top-g.bottom,r.right-g.right]}");print('settings under gear',pp)
    assert pp and 0<pp[0]<20;shot('1d-settings.png',300)
    g.click();pg.wait_for_timeout(300);assert pg.evaluate("document.getElementById('mxsPop').hidden"),'gear closes it again'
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
    t.click(button='right');pg.wait_for_timeout(250);pg.locator('#ctxm button',has_text=re.compile('^Pin')).first.click();pg.keyboard.press('Escape');pg.mouse.move(5,5);pg.wait_for_timeout(700)
    op=pg.evaluate("+getComputedStyle(document.querySelector('#mixWin>.fwh')).opacity");shot('4-pinned.png',120)
    pg.mouse.move(tb['x']+10,tb['y']+6);pg.wait_for_timeout(400);op2=pg.evaluate("+getComputedStyle(document.querySelector('#mixWin>.fwh')).opacity");print('pinned opacity rest/hover',op,op2);assert op==0 and op2==1
    pg.evaluate('c=>AudioLab.run(c)',"WCE_HOOKS.pin(document.getElementById('mixWin'),false)")
    # drag by the name moves the window
    tb=t.bounding_box();b0=box()['w'];pg.mouse.move(tb['x']+10,tb['y']+6);pg.mouse.down();pg.mouse.move(tb['x']-90,tb['y']+46,steps=6);pg.mouse.up();pg.wait_for_timeout(200)
    b1=box()['w'];print('moved by',round(b1[0]-b0[0]),round(b1[1]-b0[1]));assert abs(b1[0]-b0[0])+abs(b1[1]-b0[1])>30
    # off switch: today's tab back
    pg.evaluate('c=>AudioLab.run(c)',"UI.wceX=false;WCE_HOOKS.mix()");pg.wait_for_timeout(300);q=box();print('off tab',q['h']);shot('5-off.png',140)
    assert q['h'][3]>30
    pg.evaluate('c=>AudioLab.run(c)',"delete UI.wceX;UI.wceStar={};WCE_HOOKS.mix();saveUI()")
    print('errors',errs);assert not [e for e in errs if 'WCE' in e or 'wce' in e]
    b.close()
