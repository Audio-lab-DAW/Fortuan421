# for: task WCE
# Headless check of the WCE 0 mock page: interactions + screenshots.
# Usage: python3 tools/design-lab/wce/wce0_check.py [out_dir]   (needs playwright + /usr/bin/google-chrome)
import asyncio,sys,os,pathlib
from playwright.async_api import async_playwright
P=pathlib.Path(__file__).resolve().with_name('window-chrome-mock.html').as_uri()
O=(sys.argv[1] if len(sys.argv)>1 else '/tmp/wce0')+'/';os.makedirs(O,exist_ok=True)
async def main():
  async with async_playwright() as p:
    b=await p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox'])
    pg=await b.new_page(viewport={'width':1300,'height':900},device_scale_factor=2)
    errs=[];pg.on('pageerror',lambda e:errs.append(str(e)));pg.on('console',lambda m:m.type=='error' and errs.append(m.text))
    await pg.goto(P);await pg.wait_for_timeout(300)
    async def sec(i,name,hover=None):
      r=await pg.evaluate(f"(()=>{{const s=document.querySelectorAll('section')[{i}];scrollTo(0,s.getBoundingClientRect().top+scrollY-8);const q=s.getBoundingClientRect();return [q.left,q.top,q.width,q.height]}})()")
      await pg.wait_for_timeout(150);await pg.screenshot(path=O+name,clip={'x':r[0]-10,'y':max(0,r[1]-6),'width':r[2]+20,'height':min(r[3]+12,890)})
    await sec(0,'0-size.png');await sec(1,'A-grips.png');await sec(2,'B-x.png');await sec(3,'C-pin.png')
    # D: hover dynamic halo
    dyn=pg.locator('#gT .t-dyn .halo')
    await dyn.scroll_into_view_if_needed();bb=await dyn.bounding_box()
    await sec(4,'D-layouts.png');bb=await dyn.bounding_box()
    await pg.mouse.move(bb['x']+bb['width']/2,bb['y']+bb['height']/2);await pg.wait_for_timeout(300)
    card=pg.locator('#gT .card').nth(3);await pg.screenshot(path=O+'D4-dynamic-revealed.png',clip=await card.bounding_box())
    await pg.mouse.move(5,5);await pg.wait_for_timeout(300);await pg.screenshot(path=O+'D4-dynamic-hidden.png',clip=await card.bounding_box())
    await sec(5,'E-headers.png')
    # playground
    st=pg.locator('#stage');await st.scroll_into_view_if_needed();await pg.wait_for_timeout(200)
    await st.screenshot(path=O+'F-playground.png')
    # drag Capture tab toward Mixer's left edge for snap
    await pg.evaluate("document.querySelectorAll('.pw').forEach(e=>e.classList.add('show'))");await pg.wait_for_timeout(400)
    await pg.evaluate("WCE_MOCK.W[1].x=40;WCE_MOCK.W[1].el.style.left='40px'")
    tb=await pg.locator('#pw-cap .wc-g').bounding_box();mx=await pg.locator('#pw-mix').bounding_box();capw=await pg.locator('#pw-cap').bounding_box()
    await pg.mouse.move(tb['x']+3,tb['y']+4);await pg.mouse.down()
    tx=tb['x']+3+(mx['x']-(capw['x']+capw['width']))+4
    await pg.mouse.move(tx,tb['y']+64,steps=8);await pg.wait_for_timeout(100)
    gv=await pg.evaluate("getComputedStyle(document.getElementById('gv')).display")
    await st.screenshot(path=O+'F-snap-guide.png')
    await pg.mouse.up()
    cap=await pg.locator('#pw-cap').bounding_box();mx=await pg.locator('#pw-mix').bounding_box()
    print('snap guide',gv,'gap',round(mx['x']-(cap['x']+cap['width']),2))
    # pin via grip dot on Mixer
    await pg.locator('#pw-mix .pd').click();print('mix pinned',await pg.evaluate("WCE_MOCK.W[0].pin"))
    # dblclick shade Capture
    await pg.locator('#pw-cap .wc-g').dblclick();print('cap shaded',await pg.evaluate("WCE_MOCK.W[1].sh"))
    # keyboard cycle + esc
    await pg.keyboard.press('Control+Backquote');f=await pg.evaluate("document.querySelector('.wl .front')?.textContent");print('front after ctrl+`',f)
    # dock push 1 to the right edge
    tb=await pg.locator('#pw-p1 .wc-g').bounding_box();sb=await st.bounding_box()
    await pg.mouse.move(tb['x']+3,tb['y']+4);await pg.mouse.down();await pg.mouse.move(sb['x']+sb['width']-2,tb['y']+40,steps=10);await pg.mouse.up()
    print('p1 docked',await pg.evaluate("WCE_MOCK.W[2].closed"),await pg.locator('.stub').count())
    # hold for grid on Mixer grip
    tb=await pg.locator('#pw-mix .wc-g').bounding_box();await pg.mouse.move(tb['x']+3,tb['y']+4);await pg.mouse.down();await pg.wait_for_timeout(650)
    vis=await pg.evaluate("getComputedStyle(document.getElementById('sgrid')).display");cell=await pg.locator('#sgrid b').nth(0).bounding_box()
    await pg.mouse.move(cell['x']+5,cell['y']+5,steps=3);await st.screenshot(path=O+'F-hold-grid.png');await pg.mouse.up()
    print('grid',vis,'mix pos',await pg.evaluate("[WCE_MOCK.W[0].x,WCE_MOCK.W[0].y]"))
    await st.screenshot(path=O+'F-after.png')
    # size M
    await pg.goto(P+'?m=1');await pg.wait_for_timeout(300);await sec(0,'0-size-M.png')
    print('errors',errs)
    assert not errs
    await b.close()
asyncio.run(main())
