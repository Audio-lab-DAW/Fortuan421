# for: task WCE
# Headless test of task WCE 2d: a window moves when dragged by an empty spot (Push top row gap, a tool window's body, the assistant window);
# a plain click there does not move it, and dragging a control does not move the window. Usage: python3 tools/edits/wce1/wce2d_test.py
import sys,os,json,pathlib
R=str(pathlib.Path(__file__).resolve().parents[3]);sys.path.insert(0,R+'/tools/test-songs')
from alsong import alsong
from playwright.sync_api import sync_playwright
src=open(R+'/index.html',encoding='utf8').read()
FIND=r'''([id,zone])=>{const w=document.getElementById(id);w.style.zIndex=99999;const z=zone?w.querySelector(zone):(w.querySelector(':scope>.fwb')||w);const r=z.getBoundingClientRect();
 for(let y=r.top+4;y<r.bottom-2;y+=3)for(let x=r.left+4;x<r.right-4;x+=3){const e=document.elementFromPoint(x,y);if(!e||!w.contains(e)||e.closest('.fwh'))continue;if(id==='aip'&&(e.closest('.aim>*:not(.aiw),.asset,.axcSp,.axsMenu,.aiq')||[...e.childNodes].some(n=>n.nodeType===3&&n.textContent.trim())))continue;
  if(!e.closest('button,a,input,select,textarea,label,option,canvas,svg,video,img,iframe,[role],[contenteditable],[draggable="true"],[tabindex],[data-a],[data-k],[data-i],[data-h],[data-vz],[data-lb],[title],.rzh,.fwh,.k,.kn,.seg,.wceS,.lspL')&&!(e.scrollHeight>e.clientHeight+1))return [x,y,e.tagName+'.'+e.className]}return null}'''
POS="id=>{const r=document.getElementById(id).getBoundingClientRect();return [r.left,r.top]}"
with sync_playwright() as p:
    b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox','--use-angle=swiftshader','--enable-unsafe-swiftshader'])
    cx=b.new_context(viewport={'width':1728,'height':1000});cx.add_init_script('window.LSP_DPR=1')
    pg=cx.new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
    pg.route('https://app.test/**',alsong(lambda r:r.fulfill(body=src,content_type='text/html')))
    pg.goto('https://app.test/');pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version',timeout=180000);pg.wait_for_timeout(6000)
    pg.evaluate("AudioLab.run('try{openDemoFractals()}catch(e){}')");pg.wait_for_timeout(4000)
    pg.evaluate("()=>document.querySelectorAll('body>*').forEach(e=>{if(/trouble with full glass|change it under Performance/.test(e.textContent)&&e.textContent.length<300)e.remove()})")
    for wid,code,zone in [('niMono','NI_mlOpen()',None),('p1pWin','p1pOpen()','.p1pTop'),('aip','aiOpen(true)',None)]:
        pg.evaluate('c=>AudioLab.run(c)',code);pg.wait_for_timeout(1500)
        pt=pg.evaluate(FIND,[wid,zone]);print(wid,'empty spot',pt);assert pt,wid+': an empty spot'
        a=pg.evaluate(POS,wid);pg.mouse.move(pt[0],pt[1]);pg.mouse.down();pg.mouse.up();pg.wait_for_timeout(200)
        a1=pg.evaluate(POS,wid);assert abs(a1[0]-a[0])+abs(a1[1]-a[1])<1,wid+': a click does not move'
        pg.mouse.move(pt[0],pt[1]);pg.mouse.down();pg.mouse.move(pt[0]-20,pt[1]+15,steps=4);pg.mouse.move(pt[0]-40,pt[1]+30,steps=4);pg.mouse.up();pg.wait_for_timeout(300)
        a2=pg.evaluate(POS,wid);print(wid,'moved',round(a2[0]-a[0]),round(a2[1]-a[1]));assert abs(a2[0]-a[0]+40)<4 and abs(a2[1]-a[1]-30)<4,wid+': drag by empty spot moves the window'
        if wid!='aip':pg.evaluate("id=>{document.getElementById(id).hidden=true}",wid)
        else:print('aip saved',pg.evaluate("()=>AudioLab.run('JSON.stringify(UI.wceAiPos)')"))
    # dragging a control does not move the window: the Mono loss Measure again button
    pg.evaluate('c=>AudioLab.run(c)','NI_mlOpen()');pg.wait_for_timeout(800)
    bt=pg.evaluate("()=>{const b=[...document.querySelectorAll('#niMono .fwb button')].find(b=>b.offsetWidth);const r=b.getBoundingClientRect();return [r.left+r.width/2,r.top+r.height/2]}")
    a=pg.evaluate(POS,'niMono');pg.mouse.move(*bt);pg.mouse.down();pg.mouse.move(bt[0]+40,bt[1]+30,steps=6);pg.mouse.up();pg.wait_for_timeout(200)
    a2=pg.evaluate(POS,'niMono');print('button drag moved',a2[0]-a[0],a2[1]-a[1]);assert abs(a2[0]-a[0])+abs(a2[1]-a[1])<1
    print('errors',[e for e in errs if 'WCE' in e or 'wce' in e])
    b.close()
print('task WCE 2d test passed')
