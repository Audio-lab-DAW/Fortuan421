# for: task ASM20
# Automation editor: a range switch keeps the edit only on the new range; picking another clip stashes the old clip's work and picking it again brings it back.
# usage: python3 tools/edits/asm/asm20_headless_test.py [repo]   (builds /tmp/asm20/site, port 8797)
import subprocess,time,sys,os,shutil,json
from playwright.sync_api import sync_playwright
root=sys.argv[1] if len(sys.argv)>1 else os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','..')
site='/tmp/asm20/site';shutil.rmtree('/tmp/asm20',ignore_errors=True);shutil.copytree(root,site,ignore=shutil.ignore_patterns('.git','native','desktop','out','*.png'))
h=open(site+'/index.html',encoding='utf-8').read().replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1);open(site+'/index.html','w',encoding='utf-8').write(h)
subprocess.run('pkill -f "http.server 8797"',shell=True);srv=subprocess.Popen(['python3','-m','http.server','8797','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[];fails=[]
def ok(c,m):
  print(('PASS ' if c else 'FAIL ')+m)
  if not c:fails.append(m)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox'])
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8797/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  J=lambda c:json.loads(ev("JSON.stringify("+c+")"))
  ev("""(()=>{window.__H={set:(k,v)=>{const s=document.querySelector('#asmWin [data-ag='+k+']');s.value=v;s.dispatchEvent(new Event('input',{bubbles:true}));s.dispatchEvent(new Event('change',{bubbles:true}))},
    rg:k=>document.querySelector('#asmWin [data-ar='+k+']').click(),env:c=>JSON.stringify((c.env.vol||[]).map(q=>[+q.b.toFixed(3),+q.v.toFixed(3)]))};
    const t=mkTrack('inst',Object.keys(PRESETS)[0]);S.tracks.push(t);window.__t=t;const mk=(n,s)=>({id:rid(),start:s,len:8,name:n,notes:[{s:0,p:60+s,l:1,v:100}],env:{vol:[{b:0,v:.5},{b:4,v:.5},{b:8,v:.5}]}});
    window.__A=mk('Clip A',0);window.__B=mk('Clip B',8);window.__C=mk('Clip C',16);t.clips.push(__A,__B,__C);selC=__A.id;renderHeaders();layoutRows();
    window.__O={A:__H.env(__A),B:__H.env(__B),C:__H.env(__C)};openEnvEditor(t,__A,'vol');return 1})()""")
  st=lambda:J("{A:__H.env(__A)===__O.A,B:__H.env(__B)===__O.B,C:__H.env(__C)===__O.C}")
  # (1) Whole lane + Ramp 70 -> every clip changes; back to Clip -> only A keeps it
  ev("__H.rg('all');__H.set('t_tilt',70)");s=st();ok(not s['A'] and not s['B'] and not s['C'],'whole lane ramp changes all clips %s'%s)
  ev("__H.rg('clip')");pg.wait_for_timeout(100);s=st();ok((not s['A']) and s['B'] and s['C'],'clip range: other clips back to original %s'%s)
  a_clip=ev("__H.env(__A)");ok(J("ASM.w.tl.tilt")==70,'ramp control stays at 70')
  ev("__H.rg('all')");s=st();ok(not s['B'] and not s['C'],'whole lane again: ramp re-made on all %s'%s)
  ev("__H.rg('clip')");ok(ev("__H.env(__A)")==a_clip and st()['B'],'clip again: same result')
  # editor undo brings the whole-lane state back
  ev("document.querySelector('#asmWin [data-ah=u]').click()");pg.wait_for_timeout(50);s=st();ok(not s['B'] and J("ASM.w.rk")=='all','editor undo restores whole lane edit and range %s %s'%(s,J("ASM.w.rk")))
  ev("document.querySelector('#asmWin [data-ah=r]').click()");pg.wait_for_timeout(50);s=st();ok(s['B'] and J("ASM.w.rk")=='clip','editor redo back to clip range %s'%s)
  # (2) click clip B on the arrangement: A goes back, its work is stashed; the editor follows B with fresh controls
  ev("selC=__B.id");pg.wait_for_timeout(200);s=st()
  ok(J("ASM.w.ec===__B")and s['A'] and s['B'],'select B: editor on B, A back to original %s'%s)
  ok(J("ASM.w.tl.tilt")==0,'fresh controls on B')
  ok(J("!!document.querySelector('#asmWin [data-a20]')"),'back button shows')
  ev("__H.set('t_off',30)");s=st();ok(s['A'] and not s['B'],'B edited, A untouched %s'%s);b_edit=ev("__H.env(__B)")
  # pencil of clip A while the editor is open: back to A, its work returns; B is stashed
  ev("asmOpenEnv(__t,__A,'vol')");pg.wait_for_timeout(100);s=st()
  ok(J("ASM.w.ec===__A") and ev("__H.env(__A)")==a_clip and s['B'] and J("ASM.w.tl.tilt")==70,'back to A: work restored, B back to original %s'%s)
  # back button to B
  ev("document.querySelector('#asmWin [data-a20]').click()");pg.wait_for_timeout(100)
  ok(J("ASM.w.ec===__B") and ev("__H.env(__B)")==b_edit and st()['A'] and J("ASM.w.tl.off")==30,'back button: B work restored')
  # accidental click on C then back to B
  ev("selC=__C.id");pg.wait_for_timeout(150);ok(J("ASM.w.ec===__C") and st()['B'],'C picked, B stashed')
  ev("selC=__B.id");pg.wait_for_timeout(150);ok(ev("__H.env(__B)")==b_edit,'B again: work back')
  # Apply keeps exactly what is shown (B edited, A and C original)
  ev("document.querySelector('#asmWin [data-aa=apply]').click()");pg.wait_for_timeout(100);s=st()
  ok(J("ASM.w")is None and ev("__H.env(__B)")==b_edit and s['A'] and s['C'],'apply keeps only B %s'%s)
  # global undo puts B back
  ev("undo()");pg.wait_for_timeout(100);ok(J("__H.env(S.tracks.flatMap(t=>t.clips).find(c=>c.id===__B.id))===__O.B"),'global undo restores B')
  ev("for(const k of ['A','B','C']){window['__'+k]=S.tracks.flatMap(t=>t.clips).find(c=>c.id===window['__'+k].id)};window.__t=S.tracks.find(t=>t.clips.includes(__A))")
  # (3) parameter lane: Whole lane ramp then Clip range -> dots outside the clip back to original
  ev("""(()=>{const t=__t,id='t:'+t.id+':vol';window.__id=id;S.pauto=S.pauto||{};const P=[];for(let b=0;b<=24;b+=1)P.push({b,v:.5});S.pauto[id]=P;t.lanes=['p:'+id];window.__P0=JSON.stringify(P);selC=__B.id;renderHeaders();layoutRows();asmOpen(t,id,300,300);return 1})()""")
  ev("__H.rg('all');__H.set('t_tilt',70)");out=lambda:J("(()=>{const L=S.pauto[__id],O=JSON.parse(__P0);const f=(a,b)=>JSON.stringify(L.filter(q=>q.b<a-1e-6||q.b>b+1e-6).map(q=>[+q.b.toFixed(3),+q.v.toFixed(3)]))===JSON.stringify(O.filter(q=>q.b<a-1e-6||q.b>b+1e-6).map(q=>[+q.b.toFixed(3),+q.v.toFixed(3)]));const ins=L.filter(q=>q.b>8.001&&q.b<15.999).some(q=>Math.abs(q.v-.5)>.01);return{out:f(8,16),ins}})()")
  ok(not out()['out'],'p lane whole: outside clip changed')
  ev("__H.rg('clip')");pg.wait_for_timeout(50);o=out();ok(o['out'] and o['ins'],'p lane clip range: outside back, inside edited %s'%o)
  # pick clip C on the arrangement: B's work stashed, lane back to original; pick B again: back
  bl=ev("JSON.stringify(S.pauto[__id])");ev("selC=__C.id");pg.wait_for_timeout(150)
  ok(ev("JSON.stringify(S.pauto[__id].map(q=>({b:q.b,v:q.v})))")==ev("__P0"),'p lane: other clip picked, lane back to original')
  ev("selC=__B.id");pg.wait_for_timeout(150);ok(ev("JSON.stringify(S.pauto[__id])")==bl,'p lane: B picked again, work back')
  ev("document.querySelector('#asmWin .fwc').click()");pg.wait_for_timeout(50);ok(ev("JSON.stringify(S.pauto[__id].map(q=>({b:q.b,v:q.v})))")==ev("__P0"),'X closes and reverts everything')
  b.close()
srv.kill()
print('errors',errs)
if errs:fails.append('page errors')
print('ALL PASS' if not fails else 'FAILED: %d'%len(fails));sys.exit(1 if fails else 0)
