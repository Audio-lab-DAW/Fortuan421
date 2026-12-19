# for: task VSB  (headless: python3 tools/edits/vsb/vsb_test.py index.html; needs pip playwright and /usr/bin/google-chrome)
import sys,json
from playwright.sync_api import sync_playwright
idx=sys.argv[1];src=open(idx,encoding='utf-8').read();assert src.count('window.UPD_HOOKS={')==1;src=src.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={')
INIT="""
window.__log=[];window.__subs=[];
window.audiolabDesktop={nativeEngine:{cmd:async(c,o)=>{__log.push([c,o&&o.action||'',o&&o.key||'']);if(c==='status')return{ok:true,plugins:[]};return{ok:true}},on:(f)=>{__subs.push(f);return()=>{}},project:async(sc,b)=>{__log.push(['project',JSON.stringify(sc),''] );return{ok:true}}}};
"""
with sync_playwright() as p:
    b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=["--autoplay-policy=no-user-gesture-required"])
    pg=b.new_page(viewport={"width":1600,"height":1000});errs=[]
    pg.on("pageerror",lambda e:errs.append(str(e)[:300]))
    pg.add_init_script(INIT)
    pg.route("https://app.test/**",lambda r:r.fulfill(body=src,content_type="text/html") if r.request.url.endswith('/') else r.fulfill(status=404,body=""))
    pg.goto("https://app.test/");pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version",timeout=90000);pg.wait_for_timeout(2500)
    E=lambda s,a=None:pg.evaluate('(a)=>__E("("+'+json.dumps(s)+'+")")'+('(a)' if s.lstrip().startswith(('()','(k)')) else ''),a)
    print('ver',E("AudioLab.version"))
    E("""()=>{NBV.list={plugins:[{name:'Atoms',vendor:'BABY Audio',path:'/L/Atoms.vst3',uid:'U1',instrument:true},{name:'Twin 3',vendor:'FabFilter',path:'/L/Twin3.vst3',uid:'U2',instrument:true}]};nbVbSync();
      NBE.on=true;NBE.ready=true;}""")
    keys=E("()=>NBVB.inst.slice()");print('keys',keys)
    k=keys[1]
    E("()=>{openBrowser(null)}");pg.wait_for_timeout(500)
    E("(k)=>{document.querySelector('#ibPlane .ibc[data-k=\"'+k+'\"]').click()}",k);pg.wait_for_timeout(500)
    a=E("()=>{const t=curT();window.__t=t;return{p:t.inst.preset,key:t.inst.vst3&&t.inst.vst3.key,name:t.name,n:S.tracks.length}}");print('add click',a)
    pg.dblclick('#ibPlane .ibc[data-k="%s"]'%k);pg.wait_for_timeout(500)
    b2=E("()=>({p:__t.inst.preset,key:__t.inst.vst3&&__t.inst.vst3.key,name:__t.name,n:S.tracks.length,hidden:$('#ib').hidden})");print('add dbl',b2,'same',a['key']==b2['key'])
    # change it, try Atoms, then Esc: Twin 3 back with its key
    E("()=>openBrowser(__t)");pg.wait_for_timeout(500)
    E("(k)=>{document.querySelector('#ibPlane .ibc[data-k=\"'+k+'\"]').click()}",keys[0]);pg.wait_for_timeout(400)
    mid=E("()=>__t.inst.vst3&&__t.inst.vst3.name");pg.keyboard.press('Escape');pg.wait_for_timeout(500)
    c=E("()=>({name:__t.inst.vst3&&__t.inst.vst3.name,key:__t.inst.vst3&&__t.inst.vst3.key,hidden:$('#ib').hidden})");print('trying',mid,'after Esc',c,'orig key back',c['key']==b2['key'])
    L=[l for l in E("__log") if l[0]=='project'];print('last project has Twin key',b2['key'] in L[-1][1],'has Atoms',"Atoms" in L[-1][1])
    print('errs',errs[:5])
