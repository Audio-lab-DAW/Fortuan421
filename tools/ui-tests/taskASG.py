"""Task ASG: the assistant knows 18 ways to sidechain and 16 ways to glue, builds several as a compare set and switches them (A/B).
python3 tools/ui-tests/taskASG.py [index.html]   (AL_CHROME=/usr/bin/google-chrome locally)"""
# for: task ASG
import sys,os
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','remake'))
if os.environ.get('AL_CHROME'):
    from playwright.sync_api._generated import BrowserType
    _l=BrowserType.launch
    BrowserType.launch=lambda self,**k:_l(self,executable_path=os.environ['AL_CHROME'],**k)
from alab import AudioLab
al=AudioLab(sys.argv[1] if len(sys.argv)>1 else 'index.html');al.start()
kick=[{'p':36,'s':b,'l':.25,'v':.9} for b in range(16)]
al.build({'bpm':126,'tracks':[{'name':'Kick','preset':'kick','clips':[{'start':0,'len':16,'notes':kick}]},
 {'name':'Snare','preset':'drums','clips':[{'start':0,'len':16,'notes':[{'p':38,'s':b+1,'l':.25,'v':.8} for b in range(0,16,2)]}]},
 {'name':'Bass','preset':'bass','clips':[{'start':0,'len':16,'notes':[{'p':33,'s':b+.5,'l':.4,'v':.8} for b in range(16)]}]},
 {'name':'Pad','preset':'pad','clips':[{'start':0,'len':16,'notes':[{'p':57,'s':0,'l':16,'v':.7}]}]},
 {'name':'Vocal','preset':'keys','clips':[{'start':0,'len':16,'notes':[{'p':64,'s':2,'l':4,'v':.7}]}]}]})
R=al.run;W=al.page.wait_for_timeout;bad=[]
def ok(name,cond,info=''):
    print(('ok    ' if cond else 'FAIL  ')+name+(('  '+str(info)) if info else ''))
    if not cond:bad.append(name)
ok('skill registered first in the registry',R("typeof ASG_HOOKS==='object'&&AIS.list[0].id==='asg'&&AIS.list.some(x=>x.id==='apx')"))
ok('recipes: 18 sidechain + 16 glue',R("[ASG_RX.filter(r=>r.k==='sc').length,ASG_RX.filter(r=>r.k==='glue').length]")==[18,16])
ok('AI tools listed',R("['list_mix_recipes','sidechain','glue','compare','set_sidechain_source','add_return','set_send','group_tracks'].every(n=>AITOOLS.some(t=>t.name===n)&&typeof AIT[n]==='function')"))
ok('system prompt mentions sidechain tools',R("AISYS().includes('list_mix_recipes')"))
ok('kick on every beat is regular',R("ASG_HOOKS.kickRegular(S.tracks.find(t=>t.name==='Kick'))"))
n0=R("S.tracks.map(t=>t.fx.length).join(',')")
r=R("aiLocal('sidechain the bass to the kick, 3 ways')")
ok('rule builds three sidechain variants',isinstance(r,str) and r.startswith('Sidechain: A ') and ' B ' in r and ' C ' in r,r[:220])
st=R("(()=>{const C=S.cmp[S.cmp.length-1],b=S.tracks.find(t=>t.name==='Bass');return{v:C.vars.map(v=>v.id),cur:C.cur,on:b.fx.filter(f=>f.asg===C.id).map(f=>[f.type,f.on]),keys:b.fx.filter(f=>f.asg===C.id&&mxKeySrcId(f)).map(f=>trkById(mxKeySrcId(f)).name)}})()")
ok('variant A on, others off, keyed from the kick',st['cur']==0 and sum(1 for x in st['on'] if x[1])>=1 and all(k=='Kick' for k in st['keys']) and len(st['keys'])>=2,st)
r=R("aiLocal('switch to B')")
ok('switch to B',isinstance(r,str) and ': B ' in r and R("S.cmp[S.cmp.length-1].cur")==1,r)
fl=R("(()=>{const C=S.cmp[S.cmp.length-1];return C.vars.map((v,i)=>v.fx.every(id=>abxFind(id).f.on===(i===C.cur)))})()")
ok('only B devices on',all(fl),fl)
ok('undo restores A',R("(()=>{undo();const C=S.cmp[S.cmp.length-1];return C.cur===0&&C.vars[0].fx.every(id=>abxFind(id).f.on)})()"))
R("aiLocal('switch to B')")
# chips in the chat
R("(()=>{const b=document.getElementById('bAI');if(b)b.click();else aiOpen();return 1})()");W(300)
ch=R("[...document.querySelectorAll('#aip .aiq .asgB')].map(b=>b.textContent)")
ok('compare chips in the chat',len(ch)>=4 and ch[0].startswith('A ') and 'Off' in ch,ch)
R("document.querySelector('#aip .aiq .asgB[data-asg=\"p0\"]').click();1");W(100)
ok('chip switches at once (no AI)',R("S.cmp[S.cmp.length-1].cur")==0 and R("AI.msgs.length>0&&/A /.test(AI.msgs[AI.msgs.length-1].t)"))
ok('compare off',R("aiLocal('compare off')").endswith('(the dry sound).') and R("S.cmp[S.cmp.length-1].vars.every(v=>v.fx.every(id=>!abxFind(id).f.on))"))
r=R("aiLocal('keep C')")
ok('keep C removes the others',isinstance(r,str) and r.startswith('Kept C') and R("S.cmp.length")==0 and R("S.tracks.find(t=>t.name==='Bass').fx.filter(f=>mxKeySrcId(f)).length")==1,r)
ok('get_song lists the sidechain',R("(()=>{const o=AIT.get_song();return o.routing&&o.routing.sidechains.length===1&&o.routing.sidechains[0].listens_to===S.tracks.find(t=>t.name==='Kick').id})()"))
# every buildable sidechain recipe on the pad
ids=R("ASG_RX.filter(r=>r.k==='sc'&&!r.info&&!r.ret).map(r=>r.id)")
res=R("(()=>{const out={};for(const id of %s){const before=JSON.stringify(S.tracks.map(t=>t.fx.length));let r;try{r=AIT.sidechain({target_ids:['Pad'],trigger_id:'Kick',recipes:[id]})}catch(e){r='ERR '+e.message}const C=S.cmp[S.cmp.length-1];out[id]={ok:!!C&&C.vars.length===1&&C.vars[0].id===id,txt:String(r).slice(0,90)};if(C)ASG_HOOKS.remove(C)}return out})()"%str(ids).replace("'",'"'))
keyed=R("({S9:!!MXSCT.reson,S10:!!MXSCT.trans})")
for k,v in res.items():
    if k in keyed and not keyed[k]: ok('sidechain recipe '+k+' is refused until its device has a key input',not v['ok'] and 'has no sidech' in v['txt'],v['txt'])
    else: ok('sidechain recipe '+k+' builds and removes cleanly',v['ok'],v['txt'] if not v['ok'] else '')
ok('remove leaves no assistant devices',R("S.tracks.every(t=>t.fx.every(f=>!f.asg))&&!S.tracks.some(t=>t.name==='Ghost trigger')"))
# reverb ducking
R("(()=>{const r=retNew('hall');r.name='Verb';S.tracks.find(t=>t.name==='Vocal').sends={[r.id]:.3};return 1})()")
r=R("aiLocal('duck the reverb under the vocal')")
ok('duck the reverb under the vocal',isinstance(r,str) and 'Reverb and delay ducking' in r and R("(()=>{const v=S.tracks.find(t=>t.name==='Verb');return v.fx.some(f=>f.type==='duck'&&f.on&&f.p.src===S.tracks.find(t=>t.name==='Vocal').id)})()"),r[:160])
R("ASG_HOOKS.remove(S.cmp[S.cmp.length-1]);1")
# glue
r=R("aiLocal('glue the drums with a room')")
ok('glue the drums: group + variants + room',isinstance(r,str) and (r.startswith('Glue: A Gentle bus compression') or r.startswith('Glue: A Drum bus punch')) and 'One shared room' in r,r[:220])
g=R("(()=>{const g=S.tracks.find(t=>t.kind==='group');const C=S.cmp[S.cmp.length-1];return g?{name:g.name,members:S.tracks.filter(t=>t.grp===g.id).map(t=>t.name),fx:g.fx.map(f=>[f.type,f.on]),room:S.tracks.some(t=>t.name==='Glue room'),vars:C.vars.length}:null})()")
ok('drum bus with the kick and snare, one comp on',g and g['name']=='Drum bus' and set(g['members'])>={'Kick','Snare'} and sum(1 for x in g['fx'] if x[1])==1 and g['room'] and g['vars']==4,g)
R("aiLocal('switch to D')")
ok('room variant turns the sends on, others off',R("(()=>{const r=S.tracks.find(t=>t.name==='Glue room'),k=S.tracks.find(t=>t.name==='Kick');return k.sends[r.id]>0&&S.tracks.find(t=>t.kind==='group').fx.every(f=>!f.on)})()"))
R("aiLocal('switch to A')")
ok('back to A: sends off',R("(()=>{const r=S.tracks.find(t=>t.name==='Glue room'),k=S.tracks.find(t=>t.name==='Kick');return!(k.sends[r.id]>0)})()"))
r=R("aiLocal('remove the compare')")
ok('remove the glue test: group and room gone',isinstance(r,str) and R("!S.tracks.some(t=>t.kind==='group'||t.name==='Glue room')&&S.tracks.find(t=>t.name==='Kick').grp==null"),r)
# glue recipes one by one on the bass and pad
n0=R("S.tracks.map(t=>t.fx.length).join(',')")
gids=R("ASG_RX.filter(r=>r.k==='glue'&&!r.info).map(r=>r.id)")
res=R("(()=>{const out={};for(const id of %s){let r;try{r=AIT.glue({track_ids:['Bass','Pad'],recipes:[id],trigger_id:id==='G15'?'Snare':'Kick'})}catch(e){r='ERR '+e.message}const C=S.cmp[S.cmp.length-1];out[id]={ok:!!C&&C.vars.length===1,txt:String(r).slice(0,100)};if(C)ASG_HOOKS.remove(C)}return out})()"%str(gids).replace("'",'"'))
for k,v in res.items():ok('glue recipe '+k+' builds and removes cleanly',v['ok'],v['txt'] if not v['ok'] else '')
# task GDB devices in the glue recipes: G1/G2/G14 use the Glue Compressor, G16 the Drum Bus
dv=R("(()=>{const o={};for(const id of ['G1','G2','G14','G16']){AIT.glue({track_ids:['Bass','Pad'],recipes:[id]});const C=S.cmp[S.cmp.length-1];o[id]=C.vars[0].fx.map(x=>{const r=asgFxById(x);return r&&r.f.type+':'+(r.f.p.pre||'')}).join(',');ASG_HOOKS.remove(C)}return o})()")
ok('G1 = Glue Compressor gentle',dv.get('G1')=='glue:gentle',dv)
ok('G2 = Glue Compressor drum punch',dv.get('G2')=='glue:punch',dv)
ok('G14 = Glue Compressor master + saturation',str(dv.get('G14','')).startswith('glue:master'),dv)
ok('G16 = Drum Bus warm',dv.get('G16')=='dbus:warm',dv)
r=R("aiLocal('glue the drums with a drum bus')");C=R("(()=>{const C=S.cmp[S.cmp.length-1];return C?C.vars.map(v=>v.id||v.rx||v.n).join(','):''})()")
ok('"glue the drums with a drum bus" builds G16',isinstance(r,str) and 'G16' in str(R("JSON.stringify(S.cmp[S.cmp.length-1])")),r)
R("(()=>{const C=S.cmp[S.cmp.length-1];if(C)ASG_HOOKS.remove(C)})()")
ok('song back to its devices',R("S.tracks.map(t=>t.fx.length).join(',')")==n0 and R("!(S.mfx||[]).some(f=>f.asg)"),R("S.tracks.map(t=>t.name+':'+t.fx.length).join(',')"))
# building blocks
r=R("AIT.add_return({effect:'delay',name:'Echo'})");rid=R("S.tracks.find(t=>t.name==='Echo').id")
ok('add_return and set_send',R("AIT.set_send({track_id:'Pad',return_id:'%s',level:.2})"%rid).startswith('Send from Pad') and R("S.tracks.find(t=>t.name==='Pad').sends['%s']"%rid)==.2)
R("(()=>{const p=S.tracks.find(t=>t.name==='Pad');p.fx.push(Object.assign(mkFx('trans'),{id:'tTr'}));return 1})()")
r=R("(()=>{try{return AIT.set_sidechain_source({track_id:'Pad',effect_id:'tTr',source_id:'Kick'})}catch(e){return e.message}})()")
ok('set_sidechain_source on the Transient Shaper (keys it once task ASG2 is in, else says why)',r.startswith('Transient Shaper on Pad now listens to Kick') if R("!!MXSCT.trans") else 'has no sidechain input' in r,r)
r=R("(()=>{const p=S.tracks.find(t=>t.name==='Pad');p.fx.push(Object.assign(mkFx('comp'),{id:'tCo'}));try{return AIT.set_sidechain_source({track_id:'Pad',effect_id:'tCo',source_id:'Kick',tap:'pre'})}catch(e){return e.message}})()")
ok('set_sidechain_source on a Compressor',r.startswith('Compressor on Pad now listens to Kick') and R("S.tracks.find(t=>t.name==='Pad').fx.find(f=>f.id==='tCo').p.sc.tap")=='pre',r)
ok('old rules still work',R("aiLocal('tempo 128')").startswith('Tempo set'))
ok('mixing rules still reachable',isinstance(R("typeof aiLocal('make a warm pad')"),str))
print('taskASG: %s'%('PASS' if not bad else 'FAIL '+', '.join(bad)))
al.stop();sys.exit(1 if bad else 0)
