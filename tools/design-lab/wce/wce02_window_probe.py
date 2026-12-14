# for: task WCE
# Opens every fwin() window in the headless app and measures what sits in its top right corner. Usage: python3 wce02_window_probe.py (needs playwright, /usr/bin/google-chrome; writes to the current folder)
import sys,os,json
import pathlib;R=str(pathlib.Path(__file__).resolve().parents[3]);sys.path.insert(0,R+'/tools/test-songs')
from alsong import alsong
from playwright.sync_api import sync_playwright
src=open(R+'/index.html',encoding='utf8').read()
OPEN={'mixWin':'openMixer()','devWin':'devPop(true)','p1pWin':'p1pOpen()','envWin':'openEnvEditor(T,C)','cdmWin':'cdmStripOpen(TA,CA)','bncWin':'bounce(T,C)','gridWin':'openGridWin(T)','vizWin':'UI.viz=true;vizApply()','audWin':'audDevOpen()','niMap':'NI_mapOpen()','niJour':'NI_jourOpen()','niMono':'NI_mlOpen()','niHp':'NI_hpOpen()','niGain':'NI_gsOpen()','xtWs':'xtWsOpen()','ctlWin':'ctlPage()','cmbWin':'cmbOpen()','fhWin':'fhOpen()','ftcoWin':'ftcoOpen()','ftphWin':'ftphOpen()','ft27Win':'ftF27Open()','ftsnWin':'ftsnOpen()','wtuWin':'wtuEOpen(T)','vnWin':'vnWinOpen(T)','asmWin':'asmMake(T)','asmLib':'asmLibOpen()'}
MEAS=r'''(id)=>{const w=document.getElementById(id);if(!w||w.hidden)return null;const z=+getComputedStyle(document.body).zoom||1;const r=w.getBoundingClientRect();const h=w.querySelector(':scope>.fwh');const hr=h?h.getBoundingClientRect():null;
 const bar=hr&&hr.top>=r.top-2&&hr.width>r.width*.8;const top=bar?hr.bottom:r.top;
 const busy=(x,y)=>{const e=document.elementFromPoint(x,y);if(!e||!w.contains(e)||(h&&h.contains(e)))return 0;if(e.closest('button,input,select,textarea,canvas,svg,a,label,[role],[draggable=true],[contenteditable],.k'))return 1;for(const n of e.childNodes)if(n.nodeType===3&&n.textContent.trim()){const rg=document.createRange();rg.selectNodeContents(n);const q=rg.getBoundingClientRect();if(x>=q.left-2&&x<=q.right+2&&y>=q.top-1&&y<=q.bottom+1)return 1}return 0};
 const frac=(x0,y0,x1,y1)=>{let n=0,b=0;for(let x=x0+2;x<x1;x+=5)for(let y=y0+2;y<y1;y+=4){n++;b+=busy(x,y)}return n?+(b/n).toFixed(2):null};
 const TW=96,TH=19;
 let run=0,best=0,bestEnd=0;for(let x=r.left+4;x<r.right-2;x+=4){let b=0;for(let y=top+3;y<top+TH;y+=4)b+=busy(x,y);if(!b){run+=4;if(run>best){best=run;bestEnd=x}}else run=0}
 const hx=h?[...h.children].filter(e=>e.offsetWidth&&!e.matches('.fwt,.fwc,.fwx')).map(e=>(e.className||e.tagName)+':'+(e.textContent||'').trim().slice(0,30)):[];
 return {id,w:Math.round(r.width),h:Math.round(r.height),hdr:hr?(bar?'bar ':'tab ')+Math.round(hr.height):'none',title:(w.querySelector('.fwt')||{}).textContent,corner:frac(r.right-TW-2,top+1,r.right-2,top+TH),toprow:frac(r.left+2,top+1,r.right-2,top+TH),freeRun:best,freeRunFromRight:Math.round(r.right-bestEnd),spine:frac(r.right-20,top+1,r.right-2,Math.min(r.bottom,top+220)),leftcol:frac(r.left+2,top+1,r.left+20,Math.min(r.bottom,top+220)),hx,clip:[Math.max(0,r.right-330),Math.max(0,(hr?Math.min(hr.top,r.top):r.top)-4),334,110]}}'''
out=[]
with sync_playwright() as p:
    b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox','--use-angle=swiftshader','--enable-unsafe-swiftshader'])
    pg=b.new_page(viewport={'width':1728,'height':1000});errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
    pg.route('https://app.test/**',alsong(lambda r:r.fulfill(body=src,content_type='text/html')))
    pg.goto('https://app.test/');pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version',timeout=180000);pg.wait_for_timeout(6000)
    print('version',pg.evaluate('AudioLab.version'))
    pg.evaluate("AudioLab.run('try{openDemoFractals()}catch(e){}')");pg.wait_for_timeout(5000)
    pg.evaluate("document.querySelectorAll('#ws,.ws,#splash').forEach(e=>e.remove&&0)")
    info=pg.evaluate("AudioLab.run(`(()=>{const ts=S.tracks||[];return JSON.stringify({n:ts.length,kinds:ts.map(t=>(t.type||t.kind||'')+':'+((t.clips||[]).length)).slice(0,14)})})()`)");print(info)
    for wid,code in OPEN.items():
        js="(()=>{const ts=S.tracks||[];const T=ts.find(t=>(t.clips||[]).length)||ts[0];const C=T&&(T.clips||[])[0];const TA=ts.find(t=>(t.clips||[]).some(c=>c.buf||c.audio||c.smp))||T;const CA=TA&&(TA.clips||[])[0];try{"+code+";return 'ok'}catch(e){return 'ERR '+e.message}})()"
        try: r=pg.evaluate('c=>AudioLab.run(c)',js)
        except Exception as e: r='EX '+str(e)[:120]
        pg.wait_for_timeout(700)
        m=pg.evaluate(MEAS,wid)
        if m:
            pg.evaluate("id=>{const w=document.getElementById(id);w.style.zIndex=99999}",wid);pg.wait_for_timeout(150)
            c=m.pop('clip');
            try: pg.screenshot(path=f'{wid}.png',clip={'x':c[0],'y':c[1],'width':min(c[2],1728-c[0]),'height':c[3]})
            except Exception as e: print('shot fail',wid,e)
            out.append(m);print(json.dumps(m))
            pg.evaluate("id=>{const w=document.getElementById(id);w.hidden=true}",wid)
        else: print(wid,'NOT OPEN',r)
    json.dump(out,open('out.json','w'),indent=1);print('errs',errs[:5])
    b.close()
