# for: task WCE
# Headless test of task WCE 2 (the window tab on the tool windows). Usage: python3 tools/edits/wce1/wce2_test.py [out_dir]
# Opens each tool window of WCE.win (phases 1-3), checks the tab is a notch inside the corner, the row that keeps clear of it, the menu, pin and drag; one light-theme shot.
import sys,os,json,pathlib
R=str(pathlib.Path(__file__).resolve().parents[3]);sys.path.insert(0,R+'/tools/test-songs')
from alsong import alsong
from playwright.sync_api import sync_playwright
O=(sys.argv[1] if len(sys.argv)>1 else '/tmp/wce2')+'/';os.makedirs(O,exist_ok=True)
src=open(R+'/index.html',encoding='utf8').read()
OPEN={'cmbWin':'cmbOpen()','fhWin':'fhOpen()','ftcoWin':'ftcoOpen()','ft27Win':'ftF27Open()','ftsnWin':'ftsnOpen()','niMap':'NI_mapOpen()','niMono':'NI_mlOpen()','niJour':'NI_jourOpen()','niHp':'NI_hpOpen()','niGain':'NI_gsOpen()','xtWs':'xtWsOpen()','bncWin':'bounce(T,C)','audWin':'audDevOpen()','ftphWin':'ftphOpen()','wtuWin':'wtuEOpen(T)','gridWin':'openGridWin(T)','vnWin':'vnWinOpen(T)','cdmWin':'cdmStripOpen(TA,CA)','vizWin':"UI.vizDock='float';UI.viz=true;vizApply()",'asmWin':'asmMake(T)','asmLib':'asmLibOpen()'}
RUN="(()=>{const ts=S.tracks||[];const T=ts.find(t=>(t.clips||[]).length)||ts[0];const C=T&&(T.clips||[])[0];const TA=ts.find(t=>(t.clips||[]).some(c=>c.buf||c.audio||c.smp))||T;const CA=TA&&(TA.clips||[])[0];try{%s;return 'ok'}catch(e){return 'ERR '+e.message}})()"
GEO="id=>{const w=document.getElementById(id);if(!w||w.hidden)return null;w.style.zIndex=99999;const r=w.getBoundingClientRect(),h=w.querySelector(':scope>.fwh').getBoundingClientRect(),row=w.querySelector('[data-wcerow]');let hit=0;if(row)for(const e of row.querySelectorAll('button,input,select,label,span')){const q=e.getBoundingClientRect();if(q.width&&q.right>h.left+1&&q.bottom>h.top&&q.top<h.bottom-1)hit++}return {on:w.classList.contains('wceOn'),w:[r.left,r.top,r.right,r.bottom],h:[h.left,h.top,h.width,h.height],hit}}"
with sync_playwright() as p:
    b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox','--use-angle=swiftshader','--enable-unsafe-swiftshader'])
    cx=b.new_context(viewport={'width':1728,'height':1000},device_scale_factor=2);cx.add_init_script('window.LSP_DPR=1')
    pg=cx.new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]));pg.on('console',lambda m:errs.append(m.text[:200]) if 'task WCE' in m.text else None)
    pg.route('https://app.test/**',alsong(lambda r:r.fulfill(body=src,content_type='text/html')))
    pg.goto('https://app.test/');pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version',timeout=180000);pg.wait_for_timeout(6000)
    pg.evaluate("AudioLab.run('try{openDemoFractals()}catch(e){}')");pg.wait_for_timeout(4000)
    pg.add_style_tag(content='.ovnt,.ovn,[class*=toast],[class*=notif]{display:none!important}')
    pg.evaluate("()=>document.querySelectorAll('body>*').forEach(e=>{if(/trouble with full glass|change it under Performance/.test(e.textContent)&&e.textContent.length<300)e.remove()})")
    errs.clear()
    for wid,code in OPEN.items():
        pg.evaluate('c=>AudioLab.run(c)',RUN%code);pg.wait_for_timeout(700)
        if wid=='asmWin':continue  # the Automation editor hosts Shapes; its own tab comes in phase 3
        g=pg.evaluate(GEO,wid);print(wid,json.dumps(g))
        assert g and g['on'], wid+' has the tab'
        assert abs(g['h'][3]-30)<1 and g['h'][1]>=g['w'][1]-1.5 and abs(g['h'][0]+g['h'][2]-g['w'][2])<2, wid+' notch inside the top-right corner'
        assert g['hit']==0, wid+': the first row keeps clear of the tab'
        if wid=='vizWin':pg.evaluate("()=>AudioLab.run(`UI.vizDock='bottom';UI.viz=false;vizApply()`)")
        elif wid=='asmLib':pg.evaluate("()=>{for(const i of ['asmLib','asmWin']){const w=document.getElementById(i);if(w)w.hidden=true}}")
        elif wid!='niMono':pg.evaluate("id=>{document.getElementById(id).hidden=true}",wid)
    # phase 3: Push notch in its status row, Automation editor band, Devices spine
    for wid,code,kind in [('p1pWin','p1pOpen()','notch'),('asmWin','asmMake(T)','band'),('devWin','devPop(true)','spine')]:
        pg.evaluate('c=>AudioLab.run(c)',RUN%code);pg.wait_for_timeout(900)
        g=pg.evaluate(GEO,wid);print(wid,kind,json.dumps(g));assert g and g['on'],wid+' has the tab'
        W=g['w'][2]-g['w'][0]
        if kind=='notch':assert 15<g['h'][3]<=27 and g['hit']==0,wid+' smaller notch (scales with the panel)'
        if kind=='band':assert g['h'][2]>W-4 and abs(g['h'][1]-g['w'][1])<2,wid+' band across the top'
        if kind=='spine':assert abs(g['h'][2]-30)<1 and g['h'][3]>80,wid+' spine down the right edge'
        pg.mouse.move(2,990);pg.wait_for_timeout(250);pg.screenshot(path=O+wid+'.png',clip={'x':max(0,g['w'][2]-520),'y':max(0,g['w'][1]-6),'width':526,'height':200})
        if wid=='p1pWin':
            pg.evaluate("()=>{const h=document.querySelector('#p1pWin>.fwh .wceN').getBoundingClientRect();window.__p=[h.left+5,h.top+5]}");q=pg.evaluate('window.__p')
            pg.mouse.click(q[0],q[1],button='right');pg.wait_for_timeout(300);rows=pg.evaluate("()=>[...document.querySelectorAll('#ctxm button')].map(e=>e.textContent.trim().slice(0,20))");print('push menu',rows);assert any(r.startswith('Push settings') for r in rows) and any(r.startswith('Open by itself') for r in rows);pg.keyboard.press('Escape')
        pg.evaluate("id=>{document.getElementById(id).hidden=true}",wid)
    # menu of a window with its own rows
    h=pg.evaluate("()=>{const r=document.querySelector('#niMono>.fwh .wceN').getBoundingClientRect();return [r.left+r.width/2,r.top+r.height/2]}")
    pg.mouse.click(h[0],h[1],button='right');pg.wait_for_timeout(300)
    rows=pg.evaluate("()=>[...document.querySelectorAll('#ctxm .ovr,#ctxm [data-i],#ctxm .r,#ctxm button,#ctxm .ovh')].map(e=>e.textContent.trim().split('\\n')[0].slice(0,24)).filter(Boolean)")
    print('menu',rows);pg.screenshot(path=O+'menu.png',clip={'x':max(0,h[0]-300),'y':h[1]-30,'width':420,'height':320})
    assert any('Measure again' in r for r in rows) and any(r.startswith('Pin') for r in rows) and any(r.startswith('Close') for r in rows), 'menu rows'
    pg.keyboard.press('Escape');pg.wait_for_timeout(200)
    # pin: the tab hides at rest, shows on hover
    pg.evaluate("()=>AudioLab.run(`WCE_HOOKS.pin(document.getElementById('niMono'),true)`)");pg.mouse.move(5,990);pg.wait_for_timeout(700)
    op=pg.evaluate("()=>getComputedStyle(document.querySelector('#niMono>.fwh')).opacity");pg.mouse.move(h[0],h[1]);pg.wait_for_timeout(600)
    op2=pg.evaluate("()=>getComputedStyle(document.querySelector('#niMono>.fwh')).opacity");print('pinned opacity rest/hover',op,op2);assert op=='0' and op2=='1'
    pg.evaluate("()=>AudioLab.run(`WCE_HOOKS.pin(document.getElementById('niMono'),false)`)")
    # drag by the tab
    a=pg.evaluate("()=>document.getElementById('niMono').getBoundingClientRect().top")
    pg.mouse.move(h[0],h[1]);pg.mouse.down();pg.mouse.move(h[0]-30,h[1]+40,steps=6);pg.mouse.up();pg.wait_for_timeout(200)
    a2=pg.evaluate("()=>document.getElementById('niMono').getBoundingClientRect().top");print('moved by',round(a2-a));assert abs(a2-a-40)<3
    g=pg.evaluate(GEO,'niMono');pg.mouse.move(5,990);pg.wait_for_timeout(300)
    pg.screenshot(path=O+'dark.png',clip={'x':g['w'][2]-560,'y':g['w'][1]-6,'width':566,'height':140})
    # light theme
    pg.evaluate("()=>AudioLab.run(`tmApply('chart')`)");pg.wait_for_timeout(2500)
    pg.screenshot(path=O+'light.png',clip={'x':g['w'][2]-560,'y':g['w'][1]-6,'width':566,'height':140})
    we=[e for e in errs if 'WCE' in e];print('WCE errors',we);assert not we
    b.close()
print('task WCE 2 test passed')
