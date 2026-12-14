"""Task AXS: assistant settings sheet (several AIs at once with their own keys and models, Use, quick switcher, your own AI with Test,
fallback order, answers/cards/targets/advanced keys on UI, AISYS text, targets into the APX rules, reset, no sideways scroll).
Two runs: a fake desktop shell (window.audiolabAssistant stub, no real provider is ever called) and a plain browser with a stubbed fetch.
python3 tools/ui-tests/taskAXS.py [index.html] [shot-prefix]   (AL_CHROME=/usr/bin/google-chrome locally)"""
# for: task AXS
import sys,os,json
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','remake'))
from playwright.sync_api._generated import BrowserType,Browser
if os.environ.get('AL_CHROME'):
    _l=BrowserType.launch
    BrowserType.launch=lambda self,**k:_l(self,executable_path=os.environ['AL_CHROME'],**k)
STUB=r"""(()=>{const P={claude:{name:'Claude (Anthropic API)',key:true,model:'claude-sonnet-5-5',models:['claude-sonnet-5-5','claude-haiku-5-5']},
 gemini:{name:'Google Gemini (free key)',key:true,free:true,model:'gemini-2.5-flash',models:['gemini-2.5-flash','gemini-2.5-pro']},
 groq:{name:'Groq (free key, Llama)',key:true,free:true,model:'llama-3.3-70b-versatile',models:['llama-3.3-70b-versatile']},
 openrouter:{name:'OpenRouter (free models)',key:true,free:true,model:'x:free',models:['x:free']},
 ollama:{name:'Ollama (free, offline on this Mac)',key:false,free:true,model:'llama3.1:8b',models:['llama3.1:8b']},
 openai:{name:'ChatGPT (OpenAI API, paid)',key:true,model:'gpt-5-mini',models:['gpt-5-mini']},
 custom:{name:'Other (OpenAI-compatible address)',key:'optional',free:true,model:'',models:[]}};
 const F=window.__axsF={s:{provider:'claude',model:'claude-sonnet-5-5',pmodels:{},customBase:'',stopUsd:200,touchId:false,maxTokens:2048},keys:{claude:'sk-ant-FAKEKEYzzzzzzzzzzzzzzzz9911'},sends:[],fail:{},cb:[]};
 const mdl=id=>id==='claude'?F.s.model:(F.s.pmodels[id]||P[id].model);
 const status=async()=>({supported:true,where:'memory (test)',hasKey:P[F.s.provider].key===true?!!F.keys[F.s.provider]:true,keySaved:!!F.keys[F.s.provider],model:mdl(F.s.provider),stopUsd:F.s.stopUsd,touchId:F.s.touchId,maxTokens:F.s.maxTokens,
   models:P[F.s.provider].models.slice(),month:{usd:0,in:0,out:0,calls:F.sends.length},over:false,provider:F.s.provider,customBase:F.s.customBase,
   providers:Object.keys(P).map(k=>({id:k,name:P[k].name,key:P[k].key,free:!!P[k].free,keySaved:!!F.keys[k],model:mdl(k)}))});
 let taken=false;window.audiolabAssistant={claim:()=>{if(taken)return null;taken=true;return{status,
  set:async p=>{if(p.provider&&P[p.provider])F.s.provider=p.provider;if(typeof p.model==='string'){if(F.s.provider==='claude')F.s.model=p.model;else F.s.pmodels[F.s.provider]=p.model}
    if(typeof p.customBase==='string')F.s.customBase=p.customBase.replace(/\/+$/,'');if(p.stopUsd!=null)F.s.stopUsd=+p.stopUsd;if(p.touchId!=null)F.s.touchId=!!p.touchId;if(p.maxTokens!=null)F.s.maxTokens=+p.maxTokens;return status()},
  keyWindow:async pr=>{F.keys[pr]='fakekey-'+pr+'-abcdefgh7788';return{ok:true}},remove:async pr=>{delete F.keys[pr];return{ok:true}},
  test:async()=>({ok:true,models:P[F.s.provider].models.concat(['extra-'+F.s.provider])}),unlock:async()=>({ok:true}),
  send:async req=>{const pr=F.s.provider;F.sends.push({pr,model:mdl(pr),sys:String(req.system||'').length});const c=F.fail[pr];if(c)return{ok:false,code:c,error:'fake '+c,providerName:P[pr].name};
    return{ok:true,content:[{type:'text',text:'answer from '+pr}],stopReason:'end_turn',usage:{in:10,out:5},usd:0,free:true,providerName:P[pr].name,model:mdl(pr)}},
  stop:()=>true,onChunk:cb=>{F.cb.push(cb);return()=>{}}}}}})()"""
_np=Browser.new_page
MODE={'stub':True}
def np(self,**k):
    k['device_scale_factor']=2
    pg=_np(self,**k)
    if MODE['stub']:pg.add_init_script(STUB)
    return pg
Browser.new_page=np
from alab import AudioLab
IDX=sys.argv[1] if len(sys.argv)>1 else 'index.html'
SHOT=sys.argv[2] if len(sys.argv)>2 else None
bad=[];cnt=[0]
def ok(name,cond,info=''):
    cnt[0]+=1
    print(('ok    ' if cond else 'FAIL  ')+name+(('  '+str(info)[:300]) if info else ''))
    if not cond:bad.append(name)
def shot(al,path):
    if not path:return
    r=al.run("(()=>{const r=document.getElementById('aip').getBoundingClientRect();return[r.x,r.y,r.width,r.height]})()")
    al.page.screenshot(path=path,clip={'x':r[0],'y':r[1],'width':r[2],'height':r[3]})
NOSIDE="(()=>{const w=document.getElementById('aip'),r=w.getBoundingClientRect(),bad=[];for(const el of w.querySelectorAll('.aih,.asset,.axsS,.axsF,.axsRows,.axsR,.axsMenu'))if(el.scrollWidth>el.clientWidth+1)bad.push(el.className);return{w:r.width,bad}})()"
# ---------------- run 1: the fake desktop shell ----------------
al=AudioLab(IDX);al.start();R=al.run;pg=al.page;W=pg.wait_for_timeout
def idle():
    for _ in range(300):
        if not R("AI.busy"):return
        W(100)
R("aiOpen(true);AI.msgs=[];aiRender();1");W(300)
ok('shell stub claimed',R("!!AS.api"))
ok('quick switcher next to the gear',R("(()=>{const b=document.querySelector('#aip .aih .axsSw'),g=document.querySelector('#aip .aih [data-asset]');return!!b&&b.nextElementSibling===g&&b.textContent.startsWith('Claude')})()"))
ok('header fits 380 px',R("(()=>{const h=document.querySelector('#aip .aih');return h.scrollWidth<=h.clientWidth&&document.getElementById('aip').getBoundingClientRect().width<=380})()"))
pg.click('#aip [data-asset]');W(400)
rows=R("[...document.querySelectorAll('#aip .axsR')].map(r=>r.dataset.axsrow+':'+(r.querySelector('.axsDot.on')?1:0)+':'+(r.classList.contains('act')?1:0))")
ok('one row per provider plus the rules',len(rows)==8 and rows[0]=='claude:1:1',rows)
ok('gemini not connected yet',any(x.startswith('gemini:0') for x in rows),rows)
ok('sections',R("[...document.querySelectorAll('#aip .axsS h4')].map(h=>h.textContent).join('|')")=='AI connections|Answers|Cards|Targets|Advanced')
ok('no key text anywhere',R("!document.getElementById('aip').innerHTML.includes('FAKEKEY')&&!document.getElementById('aip').innerHTML.includes('abcdefgh7788')"))
# keys and models per provider
pg.click('#aip [data-axsexp="gemini"]');W(250)
pg.click('#aip [data-axskey="gemini"]');W(300)
ok('gemini connected after Set key',R("!!document.querySelector('#aip .axsR[data-axsrow=gemini] .axsDot.on')"))
pg.fill('#aip [data-axsm="gemini"]','gemini-2.5-pro');pg.press('#aip [data-axsm="gemini"]','Tab');W(300)
F=R("JSON.parse(JSON.stringify(__axsF.s))")
ok('gemini keeps its own model, claude untouched, claude still active',F['pmodels'].get('gemini')=='gemini-2.5-pro' and F['model']=='claude-sonnet-5-5' and F['provider']=='claude',F)
ok('keys kept separately',R("Object.keys(__axsF.keys).sort().join()")=='claude,gemini')
pg.click('#aip [data-axstest="gemini"]');W(400)
ok('test on a non-active row lists its models and puts claude back',R("__axsF.s.provider")=='claude' and 'models found' in R("document.querySelector('#aip .axsR[data-axsrow=gemini]+.axsD .axsMsg').textContent"))
pg.click('#aip [data-axsuse="gemini"]');W(300)
ok('Use switches the active AI',R("__axsF.s.provider")=='gemini' and R("document.querySelector('#aip .axsSw').textContent").startswith('Gemini'))
# switcher
pg.click('#aip .axsSw');W(300)
mi=R("[...document.querySelectorAll('#aip .axsMenu [data-axsmi]')].map(b=>b.dataset.axsmi)")
ok('switcher lists connected AIs',mi==['claude','gemini','rules'],mi)
ok('switcher lists models of the active AI',R("[...document.querySelectorAll('#aip .axsMenu [data-axsmm]')].map(b=>b.dataset.axsmm).includes('gemini-2.5-flash')"))
shot(al,SHOT+'-switcher.png' if SHOT else None)
pg.click('#aip .axsMenu [data-axsmm="gemini-2.5-flash"]');W(300)
ok('switcher model pick',R("__axsF.s.pmodels.gemini")=='gemini-2.5-flash' and not R("!!document.querySelector('#aip .axsMenu')"))
pg.click('#aip .axsSw');W(200);pg.click('#aip .axsMenu [data-axsmi="claude"]');W(300)
ok('switcher AI pick',R("__axsF.s.provider")=='claude' and R("document.querySelector('#aip .axsSw').textContent").startswith('Claude'))
# custom endpoint in the shell
pg.click('#aip [data-axsexp="custom"]');W(250)
pg.fill('#aip [data-axsf="customBase"]','http://localhost:1234/v1');pg.press('#aip [data-axsf="customBase"]','Tab');W(300)
ok('own AI address goes to the shell',R("__axsF.s.customBase")=='http://localhost:1234/v1')
# fallback
R("__axsF.fail.claude='rate';1")
R("UI.axsFb=false;AI.msgs=[];aiSend('hello there');1");W(200);idle()
t=R("AI.msgs[AI.msgs.length-1].t");ok('no fallback when off',R("__axsF.sends.map(x=>x.pr).join()")=='claude' and 'answered by' not in t,t)
R("__axsF.sends=[];AI.msgs=[];aiRender();asSetRender();1");W(300)
pg.click('#aip [data-axsb="axsFb"]');W(300)
ok('fallback switch saves UI.axsFb',R("UI.axsFb===true"))
R("aiSend('hello again');1");W(200);idle()
t=R("AI.msgs[AI.msgs.length-1].t")
ok('fallback answers with the next connected AI and says so',R("__axsF.sends.map(x=>x.pr).join()")=='claude,gemini' and 'answered by Gemini' in t and 'answer from gemini' in t,t)
ok('active AI put back after the fallback',R("__axsF.s.provider")=='claude')
R("__axsF.sends=[];UI.axsOrder=null;1");pg.click('#aip [data-axsexp="custom"]');W(150);pg.click('#aip [data-axsexp="gemini"]');W(200);pg.click('#aip [data-axsup="gemini"]');W(300)
ok('Move up changes the order',R("UI.axsOrder.indexOf('gemini')<UI.axsOrder.indexOf('claude')"),R("UI.axsOrder"))
R("__axsF.fail={};1")
# every control writes its UI key and survives a re-render
segs=R("[...new Set([...document.querySelectorAll('#aip [data-axsk]')].map(b=>b.dataset.axsk))]")
for k in segs:
    vals=R("[...document.querySelectorAll('#aip [data-axsk=\"%s\"]')].map(b=>b.dataset.axsv)"%k)
    v=vals[0] if R("document.querySelector('#aip [data-axsk=\"%s\"].on')?.dataset.axsv"%k)!=vals[0] else vals[-1]
    pg.click('#aip [data-axsk="%s"][data-axsv="%s"]'%(k,v));W(250)
    got=R("__axsF.s.maxTokens") if k=='maxTokens' else R("UI['%s']"%k)
    R("asSetRender();1");W(250)
    on=R("document.querySelector('#aip [data-axsk=\"%s\"].on')?.dataset.axsv"%k)
    try: exp=json.loads(v)
    except Exception: exp=v
    ok('control %s -> %s saved and shown after re-render'%(k,v),(got==exp or str(got)==v) and on==v,(got,on))
ok('every segmented control has a title',R("[...document.querySelectorAll('#aip .asset .axsF')].every(f=>f.title||f.querySelector('[title]'))"))
for k in ['axsNames','teach']:
    before=R("document.querySelector('#aip [data-axsb=\"%s\"]').getAttribute('aria-checked')==='true'"%k)
    pg.click('#aip [data-axsb="%s"]'%k);W(300);R("asSetRender();1");W(250)
    after=R("document.querySelector('#aip [data-axsb=\"%s\"]').getAttribute('aria-checked')==='true'"%k)
    ok('switch %s flips and survives re-render'%k,after!=before and (R("UI.axsNames")==after if k=='axsNames' else R("AIS.teach")==after))
pg.fill('#aip [data-axsnote]','I mix techno on Genelecs');pg.press('#aip [data-axsnote]','Tab');W(250)
ok('notes saved',R("UI.axsNote")=='I mix techno on Genelecs')
ok('cards density class',R("document.getElementById('aip').classList.contains('axs-roomy')")==(R("UI.axsDense")==False))
ns=R(NOSIDE);ok('no sideways scroll in the sheet',not ns['bad'] and ns['w']<=380,ns)
R("AXS.open=null;asSetRender();document.querySelector('#aip .asset').scrollTop=0;1");W(300)
shot(al,SHOT+'-sheet.png' if SHOT else None)
R("document.querySelector('#aip .asset').scrollTop=99999;1");W(200)
shot(al,SHOT+'-answers.png' if SHOT else None)
# AISYS
R("S.tracks.push(mkTrack('inst','pad','Moonlight Pad'));selT=S.tracks[S.tracks.length-1].id;1")
def sys_():return R("AISYS()")
R("UI.axsMode='simple';UI.axsLen='brief';UI.axsScope='sel';UI.axsLufs=-11;UI.axsTp=-0.3;UI.axsPeak=-9;UI.axsBars=8;UI.axsConfirm='big';UI.axsNames=true;1")
s=sys_()
ok('AISYS simple, brief, selected scope',"SIMPLE" in s and 'BRIEF' in s and 'act only on the selected track (now Moonlight Pad)' in s)
ok('AISYS targets',"-11 LUFS" in s and '-0.3 dBTP' in s and '-9 dBFS' in s and '8 bars' in s)
ok('AISYS confirm big edits','wait until the user says go' in s)
ok('AISYS notes','Genelecs' in s)
R("UI.axsMode='advanced';UI.axsLen='detailed';UI.axsScope='song';UI.axsConfirm='off';UI.axsNames=false;1");s=sys_()
ok('AISYS advanced, detailed, whole song','ADVANCED' in s and 'DETAILED' in s and 'whole song' in s and 'says go' not in s)
ok('AISYS hides track names',"Moonlight Pad" not in s and 'Track %d'%R("S.tracks.length") in s)
r=R("AXS.inModel=true;axsWrapTools();const x=JSON.stringify(AIT.get_song());AXS.inModel=false;x")
ok('get_song anonymised for the model','Moonlight Pad' not in r)
ok('get_song untouched for the local rules','Moonlight Pad' in R("JSON.stringify(AIT.get_song())"))
R("UI.axsNames=true;1")
# reload: UI keys persist
R("UI.axsMode='simple';UI.axsLen='brief';saveUINow&&saveUINow();1");W(200)
pg.reload();pg.wait_for_function("() => window.AudioLab && window.AudioLab.version",timeout=60000);W(2500)
ok('settings survive a reload',R("UI.axsMode")=='simple' and R("UI.axsLen")=='brief' and R("UI.axsFb")==True)
R("aiOpen(true);document.querySelector('#aip .asset').hidden=false;asSetRender();1");W(400)
ok('sheet shows saved values after reload',R("document.querySelector('#aip [data-axsk=axsMode].on').dataset.axsv")=='simple')
pg.click('#aip [data-axsreset]');W(300)
rs=R("[UI.axsMode,UI.axsLen,UI.axsFb,document.querySelector('#aip [data-axsk=axsMode].on').dataset.axsv,__axsF.s.customBase]");ok('reset',rs[:3]==[None,None,None] and rs[3]=='advanced',rs)
ok('no page errors (shell run)',not al.errors,al.errors[:3])
al.stop()
# ---------------- run 2: plain browser, own AI from the page, targets into the rules ----------------
MODE['stub']=False
al=AudioLab(IDX);al.start();R=al.run;pg=al.page;W=pg.wait_for_timeout
R("""window.__axsReq=[];window.__axsMode='tool';window.fetch=async(u,o)=>{o=o||{};window.__axsReq.push({u:String(u),m:o.method||'GET',h:o.headers||{},b:o.body?JSON.parse(o.body):null});
 const J=(x,s)=>new Response(JSON.stringify(x),{status:s||200,headers:{'content-type':'application/json'}});
 if(/\\/models$/.test(u))return J({data:[{id:'qwen2.5-7b'},{id:'llama-3.1-8b'}]});
 if(window.__axsMode==='fail')return J({error:{message:'boom'}},500);
 const b=JSON.parse(o.body),last=b.messages[b.messages.length-1];
 if(window.__axsMode==='tool'&&last.role!=='tool')return J({choices:[{message:{role:'assistant',content:null,tool_calls:[{id:'c1',type:'function',function:{name:'get_song',arguments:'{}'}}]}}],usage:{prompt_tokens:50,completion_tokens:5}});
 return J({choices:[{message:{role:'assistant',content:'Own AI says hi'}}],usage:{prompt_tokens:60,completion_tokens:4}})};1""")
R("aiOpen(true);AI.msgs=[];aiRender();document.querySelector('#aip .asset').hidden=false;asSetRender();1");W(400)
rows=R("[...document.querySelectorAll('#aip .axsR')].map(r=>r.dataset.axsrow)")
ok('browser rows: own AI and rules',rows[-2:]==['web','rules'],rows)
ok('rules in use by default',R("axsActive()")=='rules' and R("document.querySelector('#aip .axsSw').textContent").startswith('Rules'))
pg.click('#aip [data-axsuse="web"]');W(300)
ok('Use without an address opens the row and says what is missing',R("UI.axsAct")!='web' and 'address' in R("document.querySelector('#aip .axsR[data-axsrow=web]+.axsD .axsMsg').textContent"))
pg.fill('#aip [data-axsw="base"]','http://llm.test/v1/');pg.press('#aip [data-axsw="base"]','Tab');W(300)
pg.click('#aip [data-axstest="web"]');W(400)
ok('Test connection lists the models',R("__axsReq.some(r=>r.u==='http://llm.test/v1/models')") and 'qwen2.5-7b' in R("document.querySelector('#aip .axsR[data-axsrow=web]+.axsD .axsMsg').textContent"))
pg.fill('#aip [data-axsw="model"]','qwen2.5-7b');pg.press('#aip [data-axsw="model"]','Tab');W(300)
pg.fill('#aip [data-axswk]','sk-localFAKEkey123456wxyz');pg.press('#aip [data-axswk]','Tab');W(300)
html=R("document.getElementById('aip').innerHTML")
ok('own AI key shown as its last 4 only','sk-localFAKEkey123456wxyz' not in html and '•••• wxyz' in html)
ok('own AI key not saved',R("JSON.stringify(UI).includes('FAKEkey')")==False and R("localStorage.getItem('audiolab-ui')||''").find('FAKEkey')<0)
pg.click('#aip [data-axsuse="web"]');W(300)
ok('own AI in use',R("UI.axsAct")=='web' and R("document.querySelector('#aip .axsSw').textContent").startswith('Own AI'))
R("UI.axsTemp=0.2;__axsReq=[];AI.msgs=[];aiSend('what is in my song');1");W(300)
for _ in range(100):
    if not R("AI.busy"):break
    W(100)
Q=R("__axsReq.filter(r=>/chat\\/completions$/.test(r.u))")
ok('own AI request shape',len(Q)==2 and Q[0]['m']=='POST' and Q[0]['u']=='http://llm.test/v1/chat/completions' and Q[0]['b']['model']=='qwen2.5-7b' and Q[0]['b']['messages'][0]['role']=='system' and isinstance(Q[0]['b'].get('tools'),list) and Q[0]['b']['temperature']==0.2 and Q[0]['h'].get('authorization')=='Bearer sk-localFAKEkey123456wxyz',json.dumps(Q[:1])[:300])
ok('tool result went back as role tool',Q[1]['b']['messages'][-1]['role']=='tool' and 'bpm' in Q[1]['b']['messages'][-1]['content'])
ok('own AI answer shown',R("AI.msgs[AI.msgs.length-1].t")=='Own AI says hi')
ok('key only sent to its own address',all(r['u'].startswith('http://llm.test/v1/') for r in R("__axsReq")))
R("window.__axsMode='fail';AI.msgs=[];aiSend('hi');1");W(300)
for _ in range(100):
    if not R("AI.busy"):break
    W(100)
ok('own AI failure shown plainly',"boom" in R("AI.msgs[AI.msgs.length-1].t"))
R("UI.axsAct='rules';AI.msgs=[];1")
# targets into the rules
al.build({'bpm':124,'tracks':[{'name':'Drums','preset':'drums','clips':[{'start':0,'len':16,'notes':[{'p':36,'s':b,'l':.25,'v':.95} for b in range(16)]}]},
 {'name':'Bass','preset':'sub','clips':[{'start':0,'len':16,'notes':[{'p':33,'s':b+.5,'l':.4,'v':.9} for b in range(16)]}]}]})
r=R("UI.axsBars=4;AMX_HOOKS.analyze({force:true}).then(R=>R.bars)")
ok('analysis window reaches the analyser',r==4,r)
r=R("UI.axsPeak=-12;apxGainStage({})")
ok('gain staging target reaches the rule','-12 dBFS' in r,r)
r=R("UI.axsLufs=-11;UI.axsTp=-2;apxMaster({q:'master it'}).then(x=>{const m=S.mfx.find(f=>f.type==='measure'&&f.apx),l=S.mfx.find(f=>f.type==='limit'&&f.apx);return[m&&m.p.tlufs,l&&l.p.ceil,x]})")
ok('loudness and true-peak targets reach mastering',r[0]==-11 and r[1]==-2,r)
r=R("S.mfx=S.mfx.filter(f=>!f.apx);apxMaster({q:'master for spotify',streaming:true}).then(()=>{const m=S.mfx.find(f=>f.type==='measure'&&f.apx);return m&&m.p.tlufs})")
ok('a streaming request still means -14',r==-14,r)
ns=R(NOSIDE);ok('no sideways scroll (browser run)',not ns['bad'],ns)
ok('no page errors (browser run)',not al.errors,al.errors[:3])
al.stop()
print('%d checks, %d failed'%(cnt[0],len(bad)))
sys.exit(1 if bad else 0)
