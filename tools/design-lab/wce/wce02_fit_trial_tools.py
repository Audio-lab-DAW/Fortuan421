# for: task WCE
# Trial in the headless app: the notch in the corner of every tool window with the first row reserving its width. Writes T_*.png and trial.json to the current folder.
import sys,json
import pathlib;R=str(pathlib.Path(__file__).resolve().parents[3]);sys.path.insert(0,R+'/tools/test-songs')
from alsong import alsong
from playwright.sync_api import sync_playwright
src=open(R+'/index.html',encoding='utf8').read()
CSS=r'''
.wceT{position:absolute;right:-1px;top:-1px;z-index:50;display:inline-flex;align-items:center;gap:3px;height:19px;padding:0 3px;background:#0e0f14;border:1px solid rgba(255,255,255,.22);border-top:0;border-right:0;border-radius:0 0 0 8px;box-sizing:border-box;cursor:grab;font-family:Inter,system-ui,sans-serif}
.wceT i,.wceT b{box-sizing:border-box;display:grid;place-items:center;height:13px;border-radius:3.5px;background:linear-gradient(180deg,rgba(0,0,0,.62),rgba(0,0,0,.4) 5px);border:1px solid;border-color:rgba(0,0,0,.8) rgba(0,0,0,.5) rgba(255,255,255,.12) rgba(0,0,0,.5);font:600 8.5px/1 Inter,system-ui,sans-serif;letter-spacing:.09em;text-transform:uppercase;color:#b9bdc9;white-space:nowrap;font-style:normal}
.wceT i{padding:0 5px}.wceT b{width:13px}.wceT u{width:13px;height:13px;display:grid;place-items:center;color:#8f94a3;text-decoration:none}
.wceT svg{display:block}
.wceT.v{flex-direction:column;height:auto;width:19px;padding:3px 0}.wceT.v i{writing-mode:vertical-rl;padding:5px 0;width:13px;height:auto}
.wceT.band{position:static;border:0;background:none;margin-left:6px;flex:none}
.wceNoBar>.fwh{display:none!important}
'''
TAB=r'''(name,v)=>{const x='<b><svg width="7" height="7" viewBox="0 0 8 8"><path d="M1 1l6 6M7 1l-6 6" stroke="#aeb3c1" stroke-width="1.35" stroke-linecap="round"/></svg></b>',p='<u><svg width="9" height="9" viewBox="0 0 10 10"><g transform="rotate(40 5 5)"><path d="M3.6 1h2.8l-.5 3 1.8 1.6v1H2.3v-1L4.1 4z" fill="none" stroke="currentColor"/><path d="M5 6.6V9.6" stroke="currentColor" stroke-width="1.1"/></g></svg></u>',n='<i>'+name+'</i>';const d=document.createElement('div');d.className='wceT'+(v?' v':'');d.innerHTML=v?x+p+n:n+p+x;return d}'''
ROW=r'''(id)=>{const mk=eval(%s);const w=document.getElementById(id);const b=w.querySelector(':scope>.fwb');const title=(w.querySelector('.fwt')||{textContent:id}).textContent.split('·')[0].trim();
 const h0=b.scrollHeight;w.classList.add('wceNoBar');const t=mk(title);w.appendChild(t);const tr=t.getBoundingClientRect(),br=b.getBoundingClientRect();
 const leafHits=()=>{const tr=t.getBoundingClientRect();return [...b.querySelectorAll('button,input,select,canvas,span,small,label,a,b')].filter(e=>{const q=e.getBoundingClientRect();if(!q.width||!q.height)return false;if(e.tagName==='SPAN'&&!e.textContent.trim())return false;return q.right>tr.left+1&&q.left<tr.right&&q.bottom>tr.top&&q.top<tr.bottom-1}).map(e=>e.tagName+'.'+(e.className||'').toString().slice(0,14))};
 const before=leafHits();let row=null;
 for(const e of b.querySelectorAll('*')){const q=e.getBoundingClientRect(),c=getComputedStyle(e);if(q.top-br.top<16&&q.height<=50&&q.height>=18&&br.right-q.right<24&&q.width>br.width*.5&&(c.display.includes('flex')||c.display==='block'||c.display==='grid')){row=e;break}}
 let res='no row',grow=0;if(row){const q=row.getBoundingClientRect(),c=getComputedStyle(row);const hh=q.height;row.style.paddingRight=(parseFloat(c.paddingRight)+tr.width+4-(br.right-q.right))+'px';row.style.boxSizing='border-box';grow=Math.round(row.getBoundingClientRect().height-hh);res=row.className+' h'+Math.round(hh)}
 return {id,title,tabW:Math.round(tr.width),before,row:res,grow,after:leafHits(),clip:[Math.max(0,br.right-360),Math.max(0,w.getBoundingClientRect().top-6),366,96]}}'''%json.dumps(TAB)
OPEN={'bncWin':'bounce(T,C)','gridWin':'openGridWin(T)','audWin':'audDevOpen()','niMap':'NI_mapOpen()','niJour':'NI_jourOpen()','niMono':'NI_mlOpen()','niHp':'NI_hpOpen()','niGain':'NI_gsOpen()','xtWs':'xtWsOpen()','cmbWin':'cmbOpen()','fhWin':'fhOpen()','ftcoWin':'ftcoOpen()','ftphWin':'ftphOpen()','ft27Win':'ftF27Open()','ftsnWin':'ftsnOpen()','wtuWin':'wtuEOpen(T)','vnWin':'vnWinOpen(T)','asmWin':'asmMake(T)','asmLib':'asmLibOpen()'}
with sync_playwright() as p:
    b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox','--use-angle=swiftshader','--enable-unsafe-swiftshader'])
    pg=b.new_page(viewport={'width':1728,'height':1000},device_scale_factor=2)
    pg.route('https://app.test/**',alsong(lambda r:r.fulfill(body=src,content_type='text/html')))
    pg.goto('https://app.test/');pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version',timeout=180000);pg.wait_for_timeout(6000)
    pg.evaluate("AudioLab.run('try{openDemoFractals()}catch(e){}')");pg.wait_for_timeout(5000)
    pg.add_style_tag(content=CSS)
    hide="()=>document.querySelectorAll('body>*').forEach(e=>{if(/trouble with full glass/.test(e.textContent)&&e.textContent.length<300)e.remove()})"
    out=[]
    for wid,code in OPEN.items():
        js="(()=>{const ts=S.tracks||[];const T=ts.find(t=>(t.clips||[]).length)||ts[0];const C=T&&(T.clips||[])[0];try{"+code+";return 'ok'}catch(e){return 'ERR '+e.message}})()"
        pg.evaluate('c=>AudioLab.run(c)',js);pg.wait_for_timeout(700)
        try:
            pg.evaluate("id=>{document.getElementById(id).style.zIndex=99999}",wid)
            m=pg.evaluate(ROW,wid);c=m.pop('clip');pg.wait_for_timeout(250);pg.screenshot(path=f'T_{wid}.png',clip={'x':c[0],'y':c[1],'width':min(c[2],1728-c[0]),'height':c[3]});out.append(m);print(json.dumps(m))
        except Exception as e: print(wid,'fail',str(e)[:200])
        pg.evaluate("id=>{const w=document.getElementById(id);if(w)w.hidden=true}",wid)
    # Mixer: notch + master strip steps down
    pg.evaluate('c=>AudioLab.run(c)',"openMixer()");pg.wait_for_timeout(1500);pg.evaluate(hide)
    r=pg.evaluate("""(mk)=>{mk=eval(mk);const w=document.getElementById('mixWin');w.style.zIndex=99999;w.classList.add('wceNoBar');const t=mk('Mixer');w.appendChild(t);const pin=w.querySelector('.mxpin');let s=pin;const chain=[];while(s&&!s.classList.contains('fwb')){chain.push(s.className+' '+Math.round(s.getBoundingClientRect().width)+'x'+Math.round(s.getBoundingClientRect().height)+' '+getComputedStyle(s).position);s=s.parentElement}
      const tr=t.getBoundingClientRect();const strips=[...w.querySelectorAll('.mxs>*')].filter(e=>{const q=e.getBoundingClientRect();return q.width>40&&q.right>tr.left&&q.left<tr.right}).map(e=>e.className+' '+Math.round(e.getBoundingClientRect().left)+'..'+Math.round(e.getBoundingClientRect().right));
      const r=w.getBoundingClientRect();return {chain,strips,tab:[tr.left,tr.right],clip:[r.right-520,r.top-8,526,230]}}""",TAB)
    print(json.dumps(r));c=r['clip'];pg.screenshot(path='T_mix_a.png',clip={'x':c[0],'y':c[1],'width':c[2],'height':c[3]})
    json.dump(out,open('trial.json','w'),indent=1)
    b.close()
