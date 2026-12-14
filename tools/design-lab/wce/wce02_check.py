# for: task WCE
# Headless check of the WCE 0.2 mock page (notch / chip / spine with lit wells): interactions + screenshots.
# Usage: python3 tools/design-lab/wce/wce02_check.py [out_dir]   (needs playwright + /usr/bin/google-chrome)
import asyncio,sys,os,pathlib
from playwright.async_api import async_playwright
P=pathlib.Path(__file__).resolve().with_name('window-chrome-mock-2.html').as_uri()
O=(sys.argv[1] if len(sys.argv)>1 else '/tmp/wce02')+'/';os.makedirs(O,exist_ok=True)
async def main():
  async with async_playwright() as p:
    b=await p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox'])
    pg=await b.new_page(viewport={'width':1300,'height':900},device_scale_factor=2)
    errs=[];pg.on('pageerror',lambda e:errs.append(str(e)));pg.on('console',lambda m:m.type=='error' and errs.append(m.text))
    await pg.goto(P);await pg.wait_for_timeout(400)
    async def sec(i,name):
      r=await pg.evaluate(f"(()=>{{const s=document.querySelectorAll('section')[{i}];scrollTo(0,s.getBoundingClientRect().top+scrollY-8);const q=s.getBoundingClientRect();return [q.left,q.top,q.width,q.height]}})()")
      await pg.wait_for_timeout(150);await pg.screenshot(path=O+name,clip={'x':r[0]-10,'y':max(0,r[1]-6),'width':r[2]+20,'height':min(r[3]+12,890)})
    async def op(sel):return float(await pg.evaluate(f"getComputedStyle(document.querySelector('{sel}')).opacity"))
    await pg.mouse.move(5,5)
    await sec(0,'1-three.png')
    # chip: hidden at rest, shown near the corner
    a=await op('#g1 .t-chip>.wc-tab');bb=await pg.locator('#g1 .t-chip').bounding_box()
    await pg.mouse.move(bb['x']+bb['width']-30,bb['y']+14);await pg.wait_for_timeout(300);c=await op('#g1 .t-chip>.wc-tab')
    await pg.screenshot(path=O+'1-chip-shown.png',clip=await pg.locator('#g1 .card').nth(1).bounding_box())
    print('chip rest/near',a,c);assert a==0 and c==1
    # lamp drag relights a well
    v0=await pg.evaluate("document.querySelector('#g1 .t-notch .wn').style.getPropertyValue('--t')")
    lp=await pg.locator('#g1 .card').nth(0).locator('.lamp').bounding_box();nb=await pg.locator('#g1 .t-notch .wn').bounding_box()
    await pg.mouse.move(lp['x']+5,lp['y']+5);await pg.mouse.down();await pg.mouse.move(nb['x']+nb['width']/2,nb['y']+34,steps=6);await pg.mouse.up();await pg.wait_for_timeout(120)
    v1=await pg.evaluate("document.querySelector('#g1 .t-notch .wn').style.getPropertyValue('--t')")
    print('name well top wall before/after lamp',v0,'|',v1);assert v1.startswith('rgba') and v0!=v1
    await pg.screenshot(path=O+'1-notch-lit.png',clip=await pg.locator('#g1 .card').nth(0).bounding_box())
    await pg.mouse.move(5,5);await sec(1,'2-wells.png')
    # pinned modes
    await sec(2,'3-pinned-before.png')
    for i in range(4):await pg.locator('#g3 .card').nth(i).locator('.wc-pin').click()
    await pg.mouse.move(5,5);await pg.wait_for_timeout(450);await sec(2,'3-pinned-after.png')
    print('H1 tab hidden',await op('#g3 .hm-tuck>.wc-tab'),'H3 hidden',await op('#g3 .hm-lamp>.wc-tab'),'H4 tx',await pg.evaluate("document.querySelector('#g3 .hm-edge').style.getPropertyValue('--tx')"))
    bb=await pg.locator('#g3 .hm-tuck').bounding_box();await pg.mouse.move(bb['x']+bb['width']-40,bb['y']+12);await pg.wait_for_timeout(300)
    h1=await op('#g3 .hm-tuck>.wc-tab');print('H1 near',h1);assert h1==1
    await pg.screenshot(path=O+'3-H1-near.png',clip=await pg.locator('#g3 .card').nth(0).bounding_box())
    await pg.locator('#g3 .hm-lamp>.pm').click();print('H3 unpinned by lamp',await pg.evaluate("!document.querySelector('#g3 .hm-lamp').classList.contains('pon')"))
    await pg.mouse.move(5,5);await sec(3,'4-ideas.png')
    await pg.locator('#g4 .menu .wn').click();await pg.locator('#g4 .grp .wn').nth(1).click();await pg.locator('[data-flip]').click()
    bb=await pg.locator('#g4 .grow').bounding_box();await pg.mouse.move(bb['x']+bb['width']-30,bb['y']+10);await pg.wait_for_timeout(400);await sec(3,'4-ideas-used.png')
    await pg.mouse.move(5,5);await sec(4,'5-fits.png')
    # playground
    st=pg.locator('#stage');await st.scroll_into_view_if_needed();await pg.mouse.move(5,5);await pg.wait_for_timeout(300);await st.screenshot(path=O+'5-playground.png')
    nb=await pg.locator('#pw-p1 .wn').bounding_box();sb=await st.bounding_box()
    await pg.mouse.move(nb['x']+4,nb['y']+10);await pg.mouse.down();await pg.mouse.move(sb['x']+sb['width']+40,nb['y']+40,steps=8);await pg.mouse.up();await pg.wait_for_timeout(300)
    print('spine flipped at the edge',await pg.evaluate("document.getElementById('pw-p1').classList.contains('spL')"))
    await pg.locator('#pw-mix .wc-pin').click();await pg.mouse.move(sb['x']+5,sb['y']+5);await pg.wait_for_timeout(350)
    print('mix pinned',await pg.evaluate("WCE2.W[0].pin"),'tab opacity',await op('#pw-mix>.wc-tab'));await st.screenshot(path=O+'5-playground-pinned.png')
    await pg.select_option('#cH','edge');await pg.wait_for_timeout(400);await st.screenshot(path=O+'5-playground-edge.png')
    await pg.select_option('#cH','tuck');await pg.select_option('#cW','w3');await pg.select_option('#cT','notch');await pg.wait_for_timeout(300);await st.screenshot(path=O+'5-playground-w3-notch.png')
    await pg.locator('#pw-env [data-wc=x]').click();print('env closed',await pg.evaluate("WCE2.W[3].shut"))
    # name menu (section 8): right-click MIXER, switch settings, star one
    await pg.mouse.move(5,5);await sec(6,'8-name-menu.png')
    n=pg.locator('#mxNew .wn');await n.click(button='right');await pg.wait_for_timeout(150)
    print('menu open',await pg.evaluate("document.getElementById('nmx').classList.contains('open')"))
    await pg.locator('#nmx .seg[data-k=view] button[data-v=m]').click();await pg.locator('#nmx .tg[data-k=cab]').click();await pg.locator('#nmx .star[data-star=cab]').click()
    await pg.locator('#nmx .seg[data-k=size] button[data-v=c]').click()
    mb=await pg.locator('#mxNew').bounding_box();nb=await pg.locator('#nmx').bounding_box()
    await pg.screenshot(path=O+'8-name-menu-open.png',clip={'x':mb['x']-10,'y':min(mb['y'],nb['y'])-10,'width':max(mb['width'],nb['x']+nb['width']-mb['x'])+20,'height':max(mb['height'],nb['y']+nb['height']-mb['y'])+20})
    cls=await pg.evaluate("document.getElementById('mxNew').className");ti=await pg.locator('#mxNew .ti').count()
    print('mixer classes',cls,'starred icons on tab',ti);assert 'vw-m' in cls and 'cab-on' in cls and 'cmp' in cls and ti==1
    await pg.keyboard.press('Escape');print('menu closed',not await pg.evaluate("document.getElementById('nmx').classList.contains('open')"))
    await pg.locator('#g8 .wn').first.click(button='right');await pg.wait_for_timeout(100);print('push menu',await pg.evaluate("document.querySelector('#nmx .hd b').textContent"));await pg.keyboard.press('Escape')
    await pg.goto(P+'?m=1');await pg.wait_for_timeout(300);await sec(0,'1-three-M.png')
    print('errors',errs);assert not errs
    await b.close()
asyncio.run(main())
